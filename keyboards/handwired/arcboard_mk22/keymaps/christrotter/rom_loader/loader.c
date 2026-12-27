// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// writes this half's flash with what comes in over the split pins, much faster than st's rom bootloader, which is what
// puts it in ram and starts it (rom_link.c, rom_fast.c). it isn't in the firmware's build: tools/rom-loader.py compiles
// it into rom_loader/blob.h, which is. run that after a change here or in protocol.h. claude-tools/loader-test runs
// that blob on a pretend chip
//
// it has no interrupts and no library, and touches nothing but its clock, usart1 and the flash from sector 4 on. it
// stays until it's told to reset or the power goes, so a flash that failed can be tried again

#include <stdbool.h>
#include <stddef.h>
#include "protocol.h"

#define REG(a) (*(volatile uint32_t *)(a))
#define RCC_CR REG(0x40023800)
#define RCC_PLLCFGR REG(0x40023804)
#define RCC_CFGR REG(0x40023808)
#define RCC_CIR REG(0x4002380C)
#define RCC_APB2RSTR REG(0x40023824)
#define RCC_AHB1ENR REG(0x40023830)
#define RCC_APB2ENR REG(0x40023844)
#define GPIOA_MODER REG(0x40020000)
#define GPIOA_OSPEEDR REG(0x40020008)
#define GPIOA_PUPDR REG(0x4002000C)
#define GPIOA_AFRH REG(0x40020024)
#define USART_SR REG(0x40011000)
#define USART_DR REG(0x40011004)
#define USART_BRR REG(0x40011008)
#define USART_CR1 REG(0x4001100C)
#define FLASH_ACR REG(0x40023C00)
#define FLASH_KEYR REG(0x40023C04)
#define FLASH_SR REG(0x40023C0C)
#define FLASH_CR REG(0x40023C10)
#define IWDG_KR REG(0x40003000)
#define SYSTICK_CTRL REG(0xE000E010)
#define NVIC_ICER ((volatile uint32_t *)0xE000E180)
#define NVIC_ICPR ((volatile uint32_t *)0xE000E280)
#define SCB_VTOR REG(0xE000ED08)
#define SCB_AIRCR REG(0xE000ED0C)
#define DEMCR REG(0xE000EDFC)
#define DWT_CTRL REG(0xE0001000)
#define DWT_CYCCNT REG(0xE0001004)
#define DBGMCU_IDCODE REG(0xE0042000)

#define CR_HSION (1u << 0)
#define CR_HSIRDY (1u << 1)
#define CR_HSEON (1u << 16)
#define CR_HSERDY (1u << 17)
#define CR_HSEBYP (1u << 18)
#define CR_CSSON (1u << 19)
#define CR_PLLON (1u << 24)
#define CR_PLLRDY (1u << 25)
#define CR_PLLI2SON (1u << 26)
#define SR_ERRORS 0x0Fu // parity, framing, noise, overrun
#define SR_RXNE (1u << 5)
#define SR_TC (1u << 6)
#define SR_TXE (1u << 7)
#define FLASH_BUSY (1u << 16)
#define FLASH_ERRORS 0xF2u // the write protection, alignment, parallelism, sequence and operation errors
#define FLASH_PG (1u << 0)
#define FLASH_SER (1u << 1)
#define FLASH_BY_WORD (2u << 8) // 32 bits at a time, for 2.7 V and up: this board has 3.3 V
#define FLASH_STRT (1u << 16)
#define FLASH_LOCK (1u << 31)

#define HSI_HZ 16000000u
// the crystal's 12 MHz / 12 * 336 / 8: fast enough to check a byte as it comes, slow enough for the bus as it is, and
// exactly 42 of its ticks to a bit at 1 Mbaud
#define PLL_HZ 42000000u
#define PLL_SETTINGS (12u | 336u << 6 | 3u << 16 | 1u << 22 | 7u << 24)

#define CLOCK_WAIT_MS 100
#define FLASH_WAIT_MS 8000 // 4 s is the most a 128 KB sector takes, at the slowest setting

extern uint32_t stack_top;
void            start(void);
static void     fault(void);

__attribute__((section(".vectors"), used)) static const void *const vectors[] = {
    &stack_top, start, fault, fault, fault, fault, fault,
};

static uint32_t hz, baud;
static uint32_t heard_at; // the last good request
static uint16_t uart_errors, bad_frames;
static uint8_t  flags;
static bool     faulted;
static uint8_t  request[LOADER_REQUEST_HEAD + LOADER_DATA_MAX + 4];

static uint32_t now(void) {
    return DWT_CYCCNT;
}

static bool passed(uint32_t since, uint32_t ms) {
    return now() - since >= hz / 1000 * ms;
}

// it runs only if an option byte says so, and then can't be stopped
static void still_here(void) {
    IWDG_KR = 0xAAAA;
}

static bool wait_for(volatile uint32_t *reg, uint32_t mask, uint32_t value, uint32_t ms) {
    const uint32_t since = now();
    while ((*reg & mask) != value) {
        still_here();
        if (passed(since, ms)) return false;
    }
    return true;
}

// a crash: a return from it that goes to start again, with a new stack
__attribute__((naked, used)) static void fault(void) {
    __asm__ volatile("ldr r0, =stack_top\n"
                     "sub r0, #32\n"
                     "ldr r1, =crashed\n"
                     "bic r1, #1\n"
                     "str r1, [r0, #24]\n"
                     "mov r1, #0x01000000\n"
                     "str r1, [r0, #28]\n"
                     "msr msp, r0\n"
                     "mvn lr, #6\n"
                     "bx lr\n"
                     ".ltorg\n");
}

static void clock_up(void) {
    hz        = HSI_HZ;
    // more wait states than any of its clocks needs, and no caches: what's written has to be read back from the flash
    FLASH_ACR = 5;
    FLASH_ACR = 5 | 3u << 11;
    FLASH_ACR = 5;
    RCC_CR |= CR_HSION;
    wait_for(&RCC_CR, CR_HSIRDY, CR_HSIRDY, CLOCK_WAIT_MS);
    RCC_CFGR = 0;
    wait_for(&RCC_CFGR, 3u << 2, 0, CLOCK_WAIT_MS);
    RCC_CR &= ~(CR_PLLON | CR_PLLI2SON | CR_CSSON | CR_HSEON);
    wait_for(&RCC_CR, CR_PLLRDY | CR_HSERDY, 0, CLOCK_WAIT_MS);
    RCC_CR &= ~CR_HSEBYP;
    RCC_CIR = 0;

    RCC_CR |= CR_HSEON;
    if (!wait_for(&RCC_CR, CR_HSERDY, CR_HSERDY, CLOCK_WAIT_MS)) return;
    RCC_PLLCFGR = PLL_SETTINGS;
    RCC_CR |= CR_PLLON;
    if (!wait_for(&RCC_CR, CR_PLLRDY, CR_PLLRDY, CLOCK_WAIT_MS)) return;
    RCC_CFGR = 2;
    if (!wait_for(&RCC_CFGR, 3u << 2, 2u << 2, CLOCK_WAIT_MS)) {
        RCC_CFGR = 0;
        return;
    }
    hz = PLL_HZ;
    flags |= LOADER_ON_CRYSTAL;
}

static void set_baud(uint32_t to) {
    baud      = to;
    USART_CR1 = 0;
    USART_BRR = (hz + to / 2) / to;
    // 8 bits and even parity, both ways
    USART_CR1 = 1u << 13 | 1u << 12 | 1u << 10 | 1u << 3 | 1u << 2;
    flags     = to == LOADER_BAUD_SLOW ? flags & ~LOADER_FAST : flags | LOADER_FAST;
}

static void uart_up(void) {
    RCC_AHB1ENR |= 1;
    RCC_APB2ENR |= 1u << 4;
    (void)RCC_APB2ENR;
    RCC_APB2RSTR |= 1u << 4;
    RCC_APB2RSTR &= ~(1u << 4);
    GPIOA_AFRH    = (GPIOA_AFRH & ~0xFF0u) | 0x770u;             // a9 and a10 to usart1
    GPIOA_OSPEEDR = (GPIOA_OSPEEDR & ~(0xFu << 18)) | 0xAu << 18; // fast
    GPIOA_PUPDR   = (GPIOA_PUPDR & ~(0xFu << 18)) | 0x5u << 18;   // pulled up
    GPIOA_MODER   = (GPIOA_MODER & ~(0xFu << 18)) | 0xAu << 18;
    set_baud(LOADER_BAUD_SLOW);
}

// the next byte, or -1: nothing came for that long, -2: it's damaged
static int get(uint32_t ms) {
    const uint32_t since = now();
    uint32_t       sr;
    while (!((sr = USART_SR) & (SR_RXNE | SR_ERRORS))) {
        still_here();
        if (passed(since, ms)) return -1;
    }
    const uint8_t byte = USART_DR; // which clears the errors too
    if (sr & SR_ERRORS) {
        if (uart_errors < UINT16_MAX) uart_errors++;
        return -2;
    }
    return byte;
}

static void put(uint8_t byte) {
    wait_for(&USART_SR, SR_TXE, SR_TXE, 10);
    USART_DR = byte;
}

static uint32_t crc_add(uint32_t crc, uint8_t byte) {
    static const uint32_t table[16] = {0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c, 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
    crc ^= byte;
    crc = (crc >> 4) ^ table[crc & 15];
    return (crc >> 4) ^ table[crc & 15];
}

static uint32_t get32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void answer(uint8_t status, uint32_t value, uint32_t ms) {
    const uint8_t out[LOADER_REPLY_SIZE - 4] = {
        'R', 'A', request[2], request[3], status, flags, uart_errors, uart_errors >> 8, bad_frames, bad_frames >> 8, value, value >> 8, value >> 16, value >> 24, ms, ms >> 8,
    };
    uint32_t crc = 0xFFFFFFFF;
    for (uint8_t i = 0; i < LOADER_REPLY_SIZE - 4; i++) {
        put(out[i]);
        if (i >= 2) crc = crc_add(crc, out[i]);
    }
    crc = ~crc;
    for (uint8_t i = 0; i < 4; i++) put(crc >> 8 * i);
    wait_for(&USART_SR, SR_TC, SR_TC, 10);
}

// one request into request. false if there's none yet, or it's damaged, which is answered if it was one at all
static bool take(uint16_t *length) {
    if (get(1) != 'A' || get(LOADER_GAP_MS) != 'R') return false;
    request[2] = request[3] = 0;
    uint32_t crc   = 0xFFFFFFFF;
    uint16_t size  = LOADER_REQUEST_HEAD; // up to the crc, once the length is known
    bool     whole = true;
    for (uint16_t at = 2; at < size + 4; at++) {
        const int byte = get(LOADER_GAP_MS);
        if (byte < 0) {
            whole = false;
            break;
        }
        request[at] = byte;
        if (at < size) crc = crc_add(crc, byte);
        if (at == LOADER_REQUEST_HEAD - 1) {
            *length = request[8] | request[9] << 8;
            if (*length > LOADER_DATA_MAX) {
                whole = false;
                break;
            }
            size += *length;
        }
    }
    if (whole && get32(&request[size]) == ~crc) return true;
    if (bad_frames < UINT16_MAX) bad_frames++;
    // the rest of it goes by first
    const uint32_t since = now();
    while (get(2) != -1 && !passed(since, 200)) {
    }
    answer(LOADER_BAD_FRAME, 0, 0);
    return false;
}

static uint32_t flash_wait(void) {
    const uint32_t since = now();
    while (FLASH_SR & FLASH_BUSY) {
        still_here();
        if (passed(since, FLASH_WAIT_MS)) return FLASH_BUSY;
    }
    return FLASH_SR & FLASH_ERRORS;
}

static bool flash_open(void) {
    flash_wait();
    if (FLASH_CR & FLASH_LOCK) {
        FLASH_KEYR = 0x45670123;
        FLASH_KEYR = 0xCDEF89AB;
    }
    FLASH_SR = FLASH_ERRORS;
    return !(FLASH_CR & FLASH_LOCK);
}

static uint8_t erase(uint32_t sector, uint32_t *value) {
    if (sector < LOADER_FIRST_SECTOR || sector > LOADER_LAST_SECTOR) return LOADER_BAD_REQUEST;
    const uint32_t from = sector == 4 ? 0x08010000u : 0x08020000u + (sector - 5) * 0x20000u;
    const uint32_t to   = sector == 4 ? 0x08020000u : from + 0x20000u;
    uint32_t       at   = from;
    while (at < to && REG(at) == 0xFFFFFFFF) at += 4;
    if (at == to) return LOADER_OK;

    if (!flash_open()) return LOADER_LOCKED;
    FLASH_CR = FLASH_BY_WORD | FLASH_SER | sector << 3;
    FLASH_CR |= FLASH_STRT;
    *value   = flash_wait();
    FLASH_CR = FLASH_LOCK;
    if (*value) return LOADER_ERASE_FAILED;
    for (at = from; at < to; at += 4) {
        if (REG(at) != 0xFFFFFFFF) {
            *value = at;
            return LOADER_NOT_EMPTY;
        }
    }
    return LOADER_OK;
}

static uint8_t write(uint32_t to, const uint8_t *data, uint16_t length, uint32_t *value) {
    if (length == 0 || length % 4 || to % 4 || to < LOADER_FLASH_START || to >= LOADER_FLASH_END || length > LOADER_FLASH_END - to) return LOADER_BAD_REQUEST;
    // a bit can only go from 1 to 0. what's there already is fine: it's the same request again, or one that was cut off
    for (uint16_t i = 0; i < length; i += 4) {
        const uint32_t word = get32(&data[i]);
        if ((REG(to + i) & word) != word) {
            *value = to + i;
            return LOADER_NOT_EMPTY;
        }
    }
    if (!flash_open()) return LOADER_LOCKED;
    FLASH_CR = FLASH_BY_WORD | FLASH_PG;
    for (uint16_t i = 0; i < length && !*value; i += 4) {
        const uint32_t word = get32(&data[i]);
        if (REG(to + i) == word) continue;
        REG(to + i) = word;
        __asm__ volatile("dsb");
        *value = flash_wait();
    }
    FLASH_CR = FLASH_LOCK;
    if (*value) return LOADER_WRITE_FAILED;
    for (uint16_t i = 0; i < length; i += 4) {
        if (REG(to + i) != get32(&data[i])) {
            *value = to + i;
            return LOADER_READ_BACK;
        }
    }
    return LOADER_OK;
}

static uint8_t check(uint32_t from, uint32_t length, uint32_t *value) {
    if (from < LOADER_FLASH_START || from >= LOADER_FLASH_END || length > LOADER_FLASH_END - from) return LOADER_BAD_REQUEST;
    uint32_t crc = 0xFFFFFFFF;
    for (uint32_t i = 0; i < length; i++) {
        crc = crc_add(crc, *(const volatile uint8_t *)(from + i));
        if (i % 1024 == 0) still_here();
    }
    *value = ~crc;
    return LOADER_OK;
}

static void run(uint16_t length) {
    const uint32_t argument = get32(&request[4]);
    const uint8_t *data     = &request[LOADER_REQUEST_HEAD];
    const uint32_t since    = now();
    uint32_t       value    = 0;
    uint8_t        status   = LOADER_BAD_REQUEST;
    switch (request[2]) {
        case LOADER_HELLO:
            status = LOADER_OK;
            value  = LOADER_VERSION | (DBGMCU_IDCODE & 0xFFF) << 16;
            break;
        case LOADER_TEST:
            status = LOADER_OK;
            break;
        case LOADER_BAUD:
            // 32 ticks a bit: at the chip's own clock it couldn't check the bytes as fast as 1 Mbaud brings them
            if (argument < LOADER_BAUD_SLOW || argument > hz / 32) break;
            answer(LOADER_OK, 0, 0);
            set_baud(argument);
            return;
        case LOADER_ERASE:
            status = erase(argument, &value);
            break;
        case LOADER_WRITE:
            status = write(argument, data, length, &value);
            break;
        case LOADER_CRC:
            if (length == 4) status = check(argument, get32(data), &value);
            break;
        case LOADER_RESET:
            if (argument != LOADER_RESET_KEY) break;
            answer(LOADER_OK, 0, 0);
            __asm__ volatile("dsb");
            SCB_AIRCR = 0x05FA0004;
            while (true) {
            }
    }
    answer(status, value, (now() - since) / (hz / 1000));
}

__attribute__((noreturn, used)) static void loader(void) {
    __asm__ volatile("cpsid i");
    SYSTICK_CTRL = 0;
    for (uint8_t i = 0; i < 3; i++) {
        NVIC_ICER[i] = 0xFFFFFFFF;
        NVIC_ICPR[i] = 0xFFFFFFFF;
    }
    SCB_VTOR = (uint32_t)vectors;
    DEMCR |= 1u << 24;
    DWT_CTRL |= 1;
    flags = faulted ? LOADER_FAULTED : 0;
    clock_up();
    uart_up();
    heard_at = now();
    while (true) {
        uint16_t length = 0;
        still_here();
        if (take(&length)) {
            run(length);
            heard_at = now();
        } else if (flags & LOADER_FAST) {
            if (passed(heard_at, LOADER_REVERT_MS)) set_baud(LOADER_BAUD_SLOW);
        }
    }
}

__attribute__((noreturn, used)) static void crashed(void) {
    faulted = true;
    loader();
}

// the ram after it holds whatever the rom bootloader or the firmware left there
__attribute__((noreturn)) void start(void) {
    extern uint8_t __bss_start__, __bss_end__;
    for (volatile uint8_t *p = &__bss_start__; p < &__bss_end__; p++) *p = 0;
    loader();
}
