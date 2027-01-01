// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// flashing the other half over the split link (build-and-flash.md, "Flashing the other half over the split link").
// the stm32f407's rom bootloader (st's an2606) listens on usart1 at a9/a10, our split pins, and speaks st's an3155
// protocol. two requests from the host, both over _FIRMWARE (firmware.c checks their keys):
//
// FW_ROM_PROBE, the spike (5.13.0): everything short of touching flash
//   1. the master sends 'ROMB' in firmware.c's identity swap (RPC_ID_USER_FW_SYNC: qmk's 32 transactions are all
//      taken); the slave leaves a marker in ccm ram and resets
//   2. early in the slave's next boot (early_hardware_init_pre, before chibios sets the clocks), the marker sends it to
//      the rom bootloader. ccm ram keeps the marker over a reset but not a power cut, and tinyuf2 doesn't touch it
//   3. the master switches its usart to the rom bootloader's 8e1 at ROM_LINK_BAUD, syncs (0x7f), reads the chip id and
//      the bootloader's commands, writes a 24-byte stub to ram and reads it back
//   4. go to the stub, which resets the slave: it boots normally (the marker is gone) and the split link comes back
//   5. the master puts its usart back to qmk's split settings and answers the host with what it saw
//
// FW_FLASH_OTHER (5.14.0): the same way in, then the image the host staged on this half's spi flash
// (ROM_IMAGE_FILE, a 16-byte header then the bytes for ROM_APP_BASE) is checked against its crc, the other half's app
// sectors are erased (never tinyuf2's), and the image written 256 bytes at a time, each read back. the first chunk,
// which holds the vector table, goes last, so an image cut off part way has no reset vector and tinyuf2 stays in
// charge rather than running half a program. then go to the stub, as the probe. if the other half isn't running
// firmware (a flash failed after the erase), the flash still tries to sync: a half left in its rom bootloader takes a
// retry. its progress goes to the host every ROM_LINK_PROGRESS_BYTES
//
// with [10] of the request 1 (6.9.0) the image isn't staged: the usb half has the same build by then, so it sends its own
// program flash. and it does so through a loader of our own (rom_fast.c), which the rom bootloader only puts in the
// other half's ram: ~11 s in all, where the rom bootloader itself takes ~80. step by step: is the loader there already,
// from a try that failed? if not, the rom bootloader as before, the loader to its ram and read back, go to it. what the
// loader has erased it can write again for as long as it has power, so a retry doesn't need the rom bootloader. [11] 1
// does it the slow way: the rom bootloader alone, or the loader at 115200 if that's what's there
//
// both block the master's main loop (qmk's split transport takes a lock before every transaction, so nothing else
// can share the usart): the probe for under a second, the flash for ~45 s, its display showing DO NOT UNPLUG THE CABLE
// and its keys released first. if anything goes wrong the other half may stay in its rom bootloader, which never times
// out: unplugging the usb cable powers both halves down and clears the marker. after a failed flash, though, try again
// first: a power cut leaves a half-written half in tinyuf2, which then needs its own usb cable

#include QMK_KEYBOARD_H
#include <string.h>
#include "transactions.h"
#include "split_util.h"
#include "raw_hid.h"
#include "serial_usart.h"
#include "hid_functionality.h"
#include "storage_files.h"
#include "storage_fs.h"
#include "firmware.h"
#include "rom_link.h"
#include "rom_fast.h"
#include "stuck.h"
#include "rom_loader/blob.h"
#include "rom_loader/protocol.h"
#if defined(QUANTUM_PAINTER_ENABLE)
#    include "ui.h"
#endif

#define ROM_SYSTEM_MEMORY 0x1FFF0000u      // the f407's system memory: the rom bootloader's vector table
#define ROM_BOOT_MARKER ((volatile uint32_t *)0x1000FFFCu) // the last word of ccm ram, which the firmware doesn't use
#define ROM_BOOT_MAGIC 0x524F4D42u          // 'ROMB'
#define ROM_STUB_ADDR 0x20010000u           // above the rom bootloader's own ram (the first 12 KB or less)
#define ROM_CHIP_ID 0x0413                  // stm32f405/407
#define ROM_APP_BASE 0x08010000u            // the app, after tinyuf2's 64 KB (sectors 0-3, never erased here)
#define ROM_APP_END 0x08080000u             // the end of the 512 KB the linker script allows
#define ROM_CHUNK 256                       // bytes per write: an3155's most
#define ROM_IMAGE_MAGIC 0x41524657u         // 'ARFW', the staged image's header
#define ROM_IMAGE_HEADER 16                 // magic, address, length, crc-32, each big-endian
#define UI_TICK_MS 100                      // a long wait for an ack is sliced this fine, for the display
#define ROM_CHECK_REPORT_BYTES 32768        // a progress packet to the host this often while checking the staged image

// an3155
#define ROM_SYNC 0x7F
#define ROM_ACK 0x79
#define ROM_NACK 0x1F
#define ROM_CMD_GET 0x00
#define ROM_CMD_GET_ID 0x02
#define ROM_CMD_READ 0x11
#define ROM_CMD_GO 0x21
#define ROM_CMD_WRITE 0x31
#define ROM_CMD_EXT_ERASE 0x44

enum {
    ROM_OK            = 0,
    ROM_BAD_KEY       = 2, // firmware.c's FW_BAD_KEY
    ROM_NOT_MASTER    = 3,
    ROM_LINK_DOWN     = 4, // probe: the other half didn't answer the identity swap carrying 'ROMB'
    ROM_NO_SYNC       = 5, // no answer to 0x7f in ROM_LINK_SYNC_WINDOW_MS
    ROM_NO_GET        = 6,
    ROM_NO_ID         = 7,
    ROM_WRITE_FAILED  = 8,
    ROM_READ_FAILED   = 9,
    ROM_READ_MISMATCH = 10,
    ROM_GO_FAILED     = 11,
    ROM_BUSY          = 12,
    ROM_NO_IMAGE      = 13, // flash: no staged image, or no storage
    ROM_BAD_IMAGE     = 14, // its header: magic, address or length
    ROM_IMAGE_CRC     = 15, // its bytes don't match the header's crc
    ROM_WRONG_CHIP    = 16, // not an f405/407, or the bootloader lacks extended erase or write
    ROM_ERASE_FAILED  = 17,
    ROM_FILE_FAILED   = 18, // reading the staged image failed part way
    ROM_NO_LOADER     = 19, // the fast loader was put there and started, and never answered. nothing is erased
    ROM_LOADER_LOST   = 20, // it stopped answering
    ROM_OTHER_LOADER  = 21, // the loader that's there is another version's
    ROM_WRONG_IMAGE   = 22, // all of it was written, but its crc is wrong
    ROM_IN_PROGRESS   = 0xFF,
};

// the command in firmware.c's fw_sync_t that sends the other half to its rom bootloader, so a stray sync can't
static const uint8_t rom_boot_key[4] = {'R', 'O', 'M', 'B'};

// the stub the master writes to the slave's ram and goes to: a vector table (stack, entry) then
// ldr r0, =SCB->AIRCR; ldr r1, =VECTKEY | SYSRESETREQ; str r1, [r0]; b .
static const uint8_t rom_stub[24] = {
    0x00, 0x01, 0x01, 0x20, // initial sp 0x20010100
    0x09, 0x00, 0x01, 0x20, // entry 0x20010008, thumb
    0x01, 0x48,             // ldr r0, [pc, #4]
    0x02, 0x49,             // ldr r1, [pc, #8]
    0x01, 0x60,             // str r1, [r0]
    0xFE, 0xE7,             // b .
    0x0C, 0xED, 0x00, 0xE0, // 0xe000ed0c, SCB->AIRCR
    0x04, 0x00, 0xFA, 0x05, // 0x05fa0004, VECTKEY | SYSRESETREQ
};

// slave: set by firmware.c's sync handler (serial thread), acted on by rom_link_task
static volatile bool boot_requested;
static uint32_t      boot_requested_at;

// master: a request the host made, and its type and id to echo
static uint8_t pending; // 0 none, else FW_ROM_PROBE or FW_FLASH_OTHER (data[3])
static uint8_t pending_head[3];
static uint8_t pending_how[6]; // [10..15]: whose image, how, and the crc that it has to have

// the slave's next boot, before chibios sets up the clocks: to the rom bootloader if the marker's there. the marker is
// cleared first, and read back, so a half can't come back to the bootloader on every reset
void early_hardware_init_pre(void) {
    if (*ROM_BOOT_MARKER != ROM_BOOT_MAGIC) return;
    *ROM_BOOT_MARKER = 0;
    if (*ROM_BOOT_MARKER != 0) return;

    __disable_irq();
    // tinyuf2 ran before this and may have left the pll on: back to the hsi alone, as after a reset
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {
    }
    RCC->CFGR = 0;
    while ((RCC->CFGR & RCC_CFGR_SWS) != 0) {
    }
    RCC->CR &= ~(RCC_CR_PLLON | RCC_CR_PLLI2SON | RCC_CR_HSEON | RCC_CR_CSSON);
    RCC->CIR = 0;

    SysTick->CTRL = 0;
    SysTick->VAL  = 0;
    SysTick->LOAD = 0;
    for (uint8_t i = 0; i < sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0]); i++) {
        NVIC->ICER[i] = 0xFFFFFFFF;
        NVIC->ICPR[i] = 0xFFFFFFFF;
    }

    const uint32_t *vectors = (const uint32_t *)ROM_SYSTEM_MEMORY;
    __set_CONTROL(0);
    __ISB();
    __set_MSP(vectors[0]);
    __enable_irq();
    ((void (*)(void))vectors[1])();
    while (true) {
    }
}

// slave, on the serial thread (firmware.c's sync handler): set a flag and return
void rom_link_command(const uint8_t command[4]) {
    if (!memcmp(command, rom_boot_key, sizeof(rom_boot_key))) boot_requested = true;
}

// MARK: the master's side of an3155, on the split usart

static SerialDriver *const link = &SERIAL_USART_DRIVER;
static const SerialConfig  rom_config   = {.speed = ROM_LINK_BAUD, .cr1 = USART_CR1_PCE | USART_CR1_M, .cr2 = 0, .cr3 = 0}; // 8e1
static const SerialConfig  split_config = {.speed = SERIAL_USART_SPEED, .cr1 = SERIAL_USART_CR1, .cr2 = SERIAL_USART_CR2, .cr3 = SERIAL_USART_CR3}; // as serial_usart.c

static int last_byte; // the last byte read, or -1 for none, for the reply

// what the other half sent while the master was syncing (issue 42: a failed sync reads a byte back every ~12 ms
// instead of silence): the first ROM_CAPTURE_FIRST bytes and the last, each with its ms from the window's start,
// reported by run_flash as step 10
#define ROM_CAPTURE_FIRST 4
static struct {
    bool     on;
    uint32_t since;
    uint16_t count;
    uint8_t  value[ROM_CAPTURE_FIRST + 1];
    uint16_t ms[ROM_CAPTURE_FIRST + 1];
} capture;

static void capture_byte(uint8_t c) {
    if (!capture.on) return;
    const uint8_t  i  = capture.count < ROM_CAPTURE_FIRST ? capture.count : ROM_CAPTURE_FIRST;
    const uint32_t ms = timer_elapsed32(capture.since);
    capture.value[i]  = c;
    capture.ms[i]     = ms > UINT16_MAX ? UINT16_MAX : ms;
    if (capture.count < UINT16_MAX) capture.count++;
}

// the flash's progress on this half's display (ui_flashing_progress, which throttles itself), called from its loops and
// from a long wait for an ack. off for the probe
static struct {
    bool     on;
    uint8_t  step; // ui_flash_step_t
    uint32_t done, total;
} shown;

static void tick(void) {
    stuck_alive(); // the main loop waits here on purpose
#if defined(QUANTUM_PAINTER_ENABLE)
    if (shown.on) ui_flashing_progress(shown.step, shown.done, shown.total);
#endif
}

static void show(uint8_t step, uint32_t done, uint32_t total) {
    shown.step  = step;
    shown.done  = done;
    shown.total = total;
    tick();
}

static int rx(uint32_t ms) {
    const msg_t c = sdGetTimeout(link, TIME_MS2I(ms));
    last_byte     = c < 0 ? -1 : (int)(uint8_t)c;
    if (c >= 0) capture_byte(c);
    return last_byte;
}

static bool tx(const uint8_t *p, size_t n) {
    return sdWriteTimeout(link, p, n, TIME_MS2I(ROM_LINK_IO_MS)) == n;
}

static uint8_t flush(void) {
    uint8_t n = 0;
    msg_t c;
    while ((c = sdGetTimeout(link, TIME_IMMEDIATE)) >= 0) {
        capture_byte(c);
        if (n < UINT8_MAX) n++;
    }
    return n;
}

static bool ack_within(uint32_t ms) {
    return rx(ms) == ROM_ACK;
}

static bool ack(void) {
    return ack_within(ROM_LINK_ACK_MS);
}

static bool command(uint8_t c) {
    const uint8_t b[2] = {c, (uint8_t)~c};
    return tx(b, sizeof(b)) && ack();
}

static bool address(uint32_t a) {
    const uint8_t b[5] = {a >> 24, a >> 16, a >> 8, a, (uint8_t)((a >> 24) ^ (a >> 16) ^ (a >> 8) ^ a)};
    return tx(b, sizeof(b)) && ack();
}

// reads n bytes, false on a timeout
static bool rx_block(uint8_t *out, uint16_t n) {
    for (uint16_t i = 0; i < n; i++) {
        const int c = rx(ROM_LINK_ACK_MS);
        if (c < 0) return false;
        out[i] = c;
    }
    return true;
}

// n from 1 to 256
static bool write_memory(uint32_t a, const uint8_t *data, uint16_t n) {
    if (!command(ROM_CMD_WRITE) || !address(a)) return false;
    const uint8_t count = n - 1;
    uint8_t       sum   = count;
    for (uint16_t i = 0; i < n; i++) sum ^= data[i];
    return tx(&count, 1) && tx(data, n) && tx(&sum, 1) && ack();
}

static bool read_memory(uint32_t a, uint8_t *out, uint16_t n) {
    if (!command(ROM_CMD_READ) || !address(a)) return false;
    const uint8_t b[2] = {n - 1, (uint8_t)~(n - 1)};
    return tx(b, sizeof(b)) && ack() && rx_block(out, n);
}

// one sector, waiting up to ROM_LINK_ERASE_MS for it, in slices so the display keeps moving
static bool erase_sector(uint16_t sector) {
    if (!command(ROM_CMD_EXT_ERASE)) return false;
    const uint8_t b[5] = {0, 0, sector >> 8, sector, (uint8_t)((sector >> 8) ^ sector)}; // one sector, then its number
    if (!tx(b, sizeof(b))) return false;
    const uint32_t since = timer_read32();
    while (timer_elapsed32(since) < ROM_LINK_ERASE_MS) {
        const int c = rx(UI_TICK_MS);
        if (c >= 0) return c == ROM_ACK;
        tick();
    }
    return false;
}

static void put16(uint8_t *p, uint16_t v) {
    p[0] = v >> 8;
    p[1] = v;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// MARK: getting in and out

typedef struct {
    bool     rpc_sent; // the other half took 'ROMB'
    uint16_t first_sync_ms; // from the rpc to the first 0x7f
    uint8_t  attempts, sync_reply, stray, version, commands;
    uint16_t sync_ms, chip;
    uint8_t  command_codes[16];
} rom_session_t;

// sends the other half to its rom bootloader and syncs. the usart is on rom_config afterwards, whatever happened;
// rom_leave puts it back. need_rpc: fail if the other half doesn't take 'ROMB' (the probe); without it (the flash),
// a half that didn't answer is synced with anyway, in case it's already in its bootloader
static uint8_t rom_enter(rom_session_t *s, bool need_rpc) {
    const uint32_t rpc_at = timer_read32();
    const bool     sent   = firmware_send_command(rom_boot_key);
    s->rpc_sent           = sent;
    if (!sent && need_rpc) return ROM_LINK_DOWN;

    sdStop(link);
    sdStart(link, &rom_config);
    if (sent) wait_ms(ROM_LINK_BOOT_WAIT_MS);

    last_byte            = -1;
    bool     synced      = false;
    uint16_t stray       = 0;
    const uint32_t since = timer_read32();
    s->first_sync_ms     = timer_elapsed32(rpc_at);
    capture.on           = true;
    capture.since        = since;
    capture.count        = 0;
    while (!synced && timer_elapsed32(since) < ROM_LINK_SYNC_WINDOW_MS) {
        stray += flush();
        if (s->attempts < UINT8_MAX) s->attempts++;
        const uint8_t b = ROM_SYNC;
        if (!tx(&b, 1)) continue;
        // a nack still means the bootloader is listening: one already synced takes 0x7f as a command, and the next
        // one as its wrong complement, which also puts it back in step. any other byte is junk (the other half's line
        // while it resets): keep listening out the reply window rather than sending the next 0x7f at once, so the
        // bootloader gets one 0x7f per ROM_LINK_SYNC_REPLY_MS whatever the line does. a burst of them (one per junk
        // byte, ~0.3 ms apart) left it out of step for GET or on the wrong baud (issue 42)
        const uint32_t sent_at = timer_read32();
        while (!synced) {
            const uint32_t gone = timer_elapsed32(sent_at);
            if (gone >= ROM_LINK_SYNC_REPLY_MS) break;
            const int c = rx(ROM_LINK_SYNC_REPLY_MS - gone);
            if (c < 0) break;
            synced = c == ROM_ACK || c == ROM_NACK;
            if (synced) s->sync_reply = c;
            else if (stray < UINT16_MAX) stray++;
        }
        tick();
    }
    capture.on = false;
    s->sync_ms = timer_elapsed32(since);
    s->stray   = stray > UINT8_MAX ? UINT8_MAX : stray;
    return synced ? ROM_OK : ROM_NO_SYNC;
}

// GET and GET ID
static uint8_t rom_identify(rom_session_t *s) {
    uint8_t n;
    if (!command(ROM_CMD_GET) || !rx_block(&n, 1)) return ROM_NO_GET;
    uint8_t get[32];
    if (n >= sizeof(get) || !rx_block(get, n + 1) || !ack()) return ROM_NO_GET;
    s->version  = get[0];
    s->commands = n;
    memcpy(s->command_codes, &get[1], MIN(n, sizeof(s->command_codes)));

    uint8_t id[3];
    if (!command(ROM_CMD_GET_ID) || !rx_block(id, 3) || id[0] != 1 || !ack()) return ROM_NO_ID;
    s->chip = (uint16_t)id[1] << 8 | id[2];
    return ROM_OK;
}

static bool rom_has_command(const rom_session_t *s, uint8_t c) {
    for (uint8_t i = 0; i < MIN(s->commands, sizeof(s->command_codes)); i++) {
        if (s->command_codes[i] == c) return true;
    }
    return false;
}

// the stub to ram, read back, and go to it: the other half resets and boots whatever's in its flash
static uint8_t rom_reset_other(void) {
    if (!write_memory(ROM_STUB_ADDR, rom_stub, sizeof(rom_stub))) return ROM_WRITE_FAILED;
    uint8_t back[sizeof(rom_stub)];
    if (!read_memory(ROM_STUB_ADDR, back, sizeof(back))) return ROM_READ_FAILED;
    if (memcmp(back, rom_stub, sizeof(rom_stub))) return ROM_READ_MISMATCH;
    if (!command(ROM_CMD_GO) || !address(ROM_STUB_ADDR)) return ROM_GO_FAILED;
    return ROM_OK;
}

// back to qmk's split settings; the other half rejoins once it's rebooted
static void rom_leave(void) {
    sdStop(link);
    sdStart(link, &split_config);
#if defined(SPLIT_WATCHDOG_ENABLE)
    // the flash blocked our scans, so no failed scan ever marked the link down and qmk still thinks the other half
    // has had its watchdog ping; without a new one the reflashed half resets 3 s after boot, over and over (issue 45)
    split_watchdog_update(false);
#endif
}

// MARK: the probe

// reply [6] status, [7] the step reached (1 rpc, 2 sync, 3 get, 4 get id, 5 write, 6 read, 7 go, 8 done),
// [8] sync attempts, [9..10] ms to sync, [11] the sync reply (ack or nack), [12..13] chip id, [14] bootloader version,
// [15] its command count, [16] stray bytes before sync, [17] the last byte read (0xff none), [18..19] ms in all,
// [20] go: 0 none, 1 the stub, 2 the stub failed, [21..31] the first 11 command codes
static void run_probe(uint8_t *out) {
    const uint32_t start = timer_read32();
    rom_session_t  s     = {0};
    out[7]               = 1;
    out[17]              = 0xFF;
    if (!is_keyboard_master()) {
        out[6] = ROM_NOT_MASTER;
        return;
    }
    uint8_t status = rom_enter(&s, true);
    if (status != ROM_LINK_DOWN) {
        out[7] = 2;
        if (status == ROM_OK) {
            out[7] = 3;
            status = rom_identify(&s);
            if (status == ROM_NO_ID) out[7] = 4;
        }
        if (status == ROM_OK) {
            out[7]  = 7;
            out[20] = 2;
            status  = rom_reset_other();
            if (status == ROM_WRITE_FAILED) out[7] = 5;
            if (status == ROM_READ_FAILED || status == ROM_READ_MISMATCH) out[7] = 6;
            if (status == ROM_OK) {
                out[20] = 1;
                out[7]  = 8;
            }
        }
        rom_leave();
    }
    out[6]  = status;
    out[8]  = s.attempts;
    put16(&out[9], s.sync_ms);
    out[11] = s.sync_reply;
    put16(&out[12], s.chip);
    out[14] = s.version;
    out[15] = s.commands;
    out[16] = s.stray;
    memcpy(&out[21], s.command_codes, MIN(s.commands, 11));
    if (last_byte >= 0 && status != ROM_OK) out[17] = last_byte;
    put16(&out[18], timer_elapsed32(start));
}

// MARK: the flash

// this half's own program flash while that's what is sent, else NULL: the staged file
static const uint8_t *own_image;

// reads n bytes of the staged image (header included) at offset, through the file thread. false on any failure
static bool image_read(uint32_t offset, uint8_t *out, uint16_t n) {
    if (own_image) {
        memcpy(out, own_image + offset - ROM_IMAGE_HEADER, n);
        return true;
    }
    static uint8_t id;
    uint8_t        req[32], reply[32];
    while (n) {
        memset(req, 0, sizeof(req));
        req[2] = _FILES;
        req[3] = FILES_READ;
        req[4] = ++id;
        req[6] = offset >> 16;
        req[7] = offset >> 8;
        req[8] = offset;
        memcpy(&req[10], ROM_IMAGE_FILE, sizeof(ROM_IMAGE_FILE) - 1);
        if (!storage_fs_local_request(req, reply, ROM_LINK_FILE_MS) || reply[5] != FILES_OK) return false;
        const uint8_t len = MIN(reply[9], n);
        if (len == 0) return false; // the file ended early
        memcpy(out, &reply[10], len);
        out += len;
        offset += len;
        n -= len;
    }
    return true;
}

// the sector holding an address in the app area (sector 4 is 64 KB, 5 on 128 KB each)
static uint16_t app_sector(uint32_t a) {
    return a < 0x08020000u ? 4 : 5 + (a - 0x08020000u) / 0x20000u;
}

// writes, then reads back, one chunk of the image at payload offset at
static uint8_t write_chunk(uint32_t at, uint32_t length, uint8_t *buf, uint8_t *back) {
    const uint16_t n = MIN(ROM_CHUNK, length - at);
    if (!image_read(ROM_IMAGE_HEADER + at, buf, n)) return ROM_FILE_FAILED;
    const uint16_t padded = (n + 3) & ~3u; // whole words; the rest of the last one stays erased
    memset(&buf[n], 0xFF, padded - n);
    if (!write_memory(ROM_APP_BASE + at, buf, padded)) return ROM_WRITE_FAILED;
    if (!read_memory(ROM_APP_BASE + at, back, padded)) return ROM_READ_FAILED;
    return memcmp(buf, back, padded) ? ROM_READ_MISMATCH : ROM_OK;
}

// progress and the final reply: [6] status (0xff in progress), [7] step (1 header, 2 image crc, 3 sync, 4 identify,
// 5 erase, 6 write, 7 vector table, 8 go, 9 done), [8..11] bytes written, [12..15] the image's length,
// [16..19] its crc, [20..23] ms so far, [24..25] chip id, [26] bootloader version, [27] sectors erased,
// [28] the last byte read (0xff none), [29] sync attempts. in step 2, [8..11] is the bytes checked so far
static void flash_report(uint8_t *out, uint8_t status, uint8_t step, uint32_t done, uint32_t start) {
    out[6] = status;
    out[7] = step;
    put32(&out[8], done);
    put32(&out[20], timer_elapsed32(start));
    raw_hid_send(out, 32);
}

// after the sync, whatever it did, one progress packet with what the other half sent meanwhile (issue 42), its own
// buffer so the final reply's fields stay: [6] 0xff, [7] 10, [8] 1 the other half took the rpc, [9] the sync's
// reply (ack 0x79, nack 0x1f, 0 none), [10..11] ms from the rpc to the first 0x7f, [12..13] ms syncing,
// [14..15] bytes received while syncing, [16] how many entries follow (up to 5: the first 4 and the last),
// [17..31] each the byte and its ms from the first 0x7f (2 bytes)
static void flash_report_capture(const uint8_t *out, const rom_session_t *s) {
    uint8_t c[32] = {0};
    memcpy(c, out, 6);
    c[6] = ROM_IN_PROGRESS;
    c[7] = 10;
    c[8] = s->rpc_sent;
    c[9] = s->sync_reply;
    put16(&c[10], s->first_sync_ms);
    put16(&c[12], s->sync_ms);
    put16(&c[14], capture.count);
    const uint8_t n = capture.count < ROM_CAPTURE_FIRST + 1 ? capture.count : ROM_CAPTURE_FIRST + 1;
    c[16]           = n;
    for (uint8_t i = 0; i < n; i++) {
        c[17 + 3 * i] = capture.value[i];
        put16(&c[18 + 3 * i], capture.ms[i]);
    }
    raw_hid_send(c, 32);
}

// MARK: the fast loader

// for the host's log (arc-host's wire/src/other_half.rs reads them). like the capture, each is a progress packet
// ([6] 0xff) with a step of its own in [7]:
//   11 something happened: [8] rom_fast_event_kind_t, [9] the loader's command, [10] its status, [11..14] argument,
//      [15..16] ms it took, [17..20] ms since the start
//   12 how it ended: [8] 0 the rom bootloader alone, 1 the loader was put there, 2 it was there already, [9]
//      rom_fast_result_t, [10] rom_fast_phase_t, [11] the loader's last bad status, [12..15] its value, [16] its flags,
//      with 0x10 it fell back to the slow rate and 0x20 the flash was begun to be erased, [17..18] baud / 100, [19..20]
//      requests sent again, [21] of those with no answer, [22..23] damaged bytes and [24] requests the loader counted
//   13 the times, 2 bytes each, in ms: [8] until the rom bootloader or the loader answered, [10] putting the loader there,
//      [12] its hello, rate and test, [14] erasing, [16] writing, [18] checking, [20] the slowest block; [22..25] bytes written
enum { ROM_STEP_EVENT = 11, ROM_STEP_OUTCOME = 12, ROM_STEP_TIMES = 13 };

static struct {
    uint8_t         *out; // the flash's packet: its head, and what's known so far
    uint32_t         start, reported_at, reported;
    uint8_t          events, sectors, sectors_done;
    uint8_t          method;
    uint16_t         enter_ms, put_ms;
    rom_fast_stats_t stats;
    uint8_t          result;
} fast;

static void fast_packet(uint8_t c[32], uint8_t step) {
    memset(c, 0, 32);
    memcpy(c, fast.out, 6);
    c[6] = ROM_IN_PROGRESS;
    c[7] = step;
}

static bool fast_send(const uint8_t *p, uint16_t n) {
    return sdWriteTimeout(link, p, n, TIME_MS2I(ROM_LOADER_SEND_MS)) == n;
}

static int fast_receive(uint32_t ms) {
    const msg_t c = sdGetTimeout(link, TIME_MS2I(ms));
    return c < 0 ? -1 : (int)(uint8_t)c;
}

static void fast_set_baud(uint32_t baud) {
    static SerialConfig config; // the driver may keep it
    sdStop(link);
    config       = rom_config; // 8e1, as the rom bootloader
    config.speed = baud;
    sdStart(link, &config);
}

static uint32_t fast_now(void) {
    return timer_read32();
}

static uint8_t fast_step(uint8_t phase) {
    switch (phase) {
        case ROM_FAST_HELLO:
        case ROM_FAST_BAUD: return 4;
        case ROM_FAST_ERASING: return 5;
        case ROM_FAST_WRITING:
        case ROM_FAST_CHECKING: return 6;
        case ROM_FAST_VECTORS: return 7;
        case ROM_FAST_RESTARTING: return 8;
        default: return 9;
    }
}

static void fast_progress(rom_fast_phase_t phase, uint32_t done, uint32_t total) {
    const uint8_t step = fast_step(phase);
    if (step == 5) show(UI_FLASH_ERASING, fast.sectors_done, fast.sectors);
    if (step == 6 || step == 7) show(UI_FLASH_WRITING, done, total);
    if (step == 8) show(UI_FLASH_RESTARTING, total, total);
    // at once for a new step, then as it gets on, and a sign of life while it waits
    if (step != fast.out[7] || done - fast.reported >= ROM_LINK_PROGRESS_BYTES || timer_elapsed32(fast.reported_at) >= 1000) {
        fast.reported    = done;
        fast.reported_at = timer_read32();
        flash_report(fast.out, ROM_IN_PROGRESS, step, done, fast.start);
    }
}

static void fast_event(const rom_fast_event_t *event) {
    if (event->kind == ROM_FAST_EVENT_SECTOR) {
        fast.sectors_done++;
        fast.out[27]++;
    }
    if (fast.events >= ROM_LOADER_EVENTS_MAX) return; // the counts are in the outcome
    fast.events++;
    uint8_t c[32];
    fast_packet(c, ROM_STEP_EVENT);
    c[8]  = event->kind;
    c[9]  = event->command;
    c[10] = event->status;
    put32(&c[11], event->argument);
    put16(&c[15], event->ms);
    put32(&c[17], timer_elapsed32(fast.start));
    raw_hid_send(c, sizeof(c));
}

static rom_fast_io_t fast_io = {.send = fast_send, .receive = fast_receive, .set_baud = fast_set_baud, .now = fast_now, .progress = fast_progress, .event = fast_event};

static void fast_report(void) {
    const rom_fast_stats_t *s = &fast.stats;
    uint8_t                 c[32];
    fast_packet(c, ROM_STEP_OUTCOME);
    c[8]  = fast.method;
    c[9]  = fast.result;
    c[10] = s->phase;
    c[11] = s->status;
    put32(&c[12], s->value);
    c[16] = (s->flags & 0x0F) | (s->fell_back ? 0x10 : 0) | (s->has_erased ? 0x20 : 0);
    put16(&c[17], s->baud / 100);
    put16(&c[19], s->retries);
    c[21] = MIN(s->silent, UINT8_MAX);
    put16(&c[22], s->uart_errors);
    c[24] = MIN(s->bad_frames, UINT8_MAX);
    raw_hid_send(c, sizeof(c));

    fast_packet(c, ROM_STEP_TIMES);
    put16(&c[8], fast.enter_ms);
    put16(&c[10], fast.put_ms);
    put16(&c[12], s->hello_ms);
    put16(&c[14], s->erase_ms);
    put16(&c[16], s->write_ms);
    put16(&c[18], s->check_ms);
    put16(&c[20], s->slowest_ms);
    put32(&c[22], s->done);
    raw_hid_send(c, sizeof(c));
}

// the loader to the other half's ram, read back, and started. until that last bit the rom bootloader is still there
static bool fast_put(void) {
    static uint8_t back[ROM_CHUNK];
    for (uint16_t at = 0; at < sizeof(rom_loader); at += ROM_CHUNK) {
        const uint16_t n = MIN(ROM_CHUNK, sizeof(rom_loader) - at);
        if (!write_memory(ROM_LOADER_ADDR + at, &rom_loader[at], n) || !read_memory(ROM_LOADER_ADDR + at, back, n) || memcmp(back, &rom_loader[at], n)) return false;
        tick();
    }
    return true;
}

// with the loader there: all of the flash
static uint8_t fast_flash(uint8_t *step, uint32_t *done, uint32_t length) {
    fast.result = rom_fast_flash(&fast_io, own_image, length, &fast.stats);
    *step       = fast_step(fast.stats.phase);
    *done       = fast.stats.done;
    // the host goes by the step for what the half has left: from 5 on it's nothing that works. one that had the loader
    // already is from a try that got there
    if (*step < 5 && fast.method == 2) *step = 5;
    switch (fast.result) {
        case ROM_FAST_OK: return ROM_OK;
        case ROM_FAST_NO_HELLO: return ROM_NO_LOADER;
        case ROM_FAST_OTHER_LOADER: return ROM_OTHER_LOADER;
        case ROM_FAST_ERASE: return ROM_ERASE_FAILED;
        case ROM_FAST_WRITE: return ROM_WRITE_FAILED;
        case ROM_FAST_READ_BACK: return ROM_READ_MISMATCH;
        case ROM_FAST_CRC: return ROM_WRONG_IMAGE;
        default: return ROM_LOADER_LOST;
    }
}

// the end of a flash, however it went: the display back to normal and the final reply
static void flash_finish(uint8_t *out, uint8_t status, uint8_t step, uint32_t done, uint32_t start) {
#if defined(QUANTUM_PAINTER_ENABLE)
    if (shown.on) ui_flashing_end();
#endif
    shown.on = false;
    flash_report(out, status, step, done, start);
}

static void run_flash(uint8_t *out) {
    const uint32_t start = timer_read32();
    rom_session_t  s     = {0};
    out[28]              = 0xFF;
    if (!is_keyboard_master()) {
        flash_finish(out, ROM_NOT_MASTER, 1, 0, start);
        return;
    }

    // the main loop is blocked from here on: keys up first, so none is left held (and repeating) on the host; the host
    // hears at once that a flash is running (it holds its writes), and the display says so
    clear_keyboard();
    flash_report(out, ROM_IN_PROGRESS, 1, 0, start);
#if defined(QUANTUM_PAINTER_ENABLE)
    ui_flashing_begin();
    shown.on = true;
#endif

    // the image: its header, then every byte against the header's crc, before anything touches the other half
    const bool own = pending_how[0] == 1, slowly = pending_how[1] == 1;
    uint32_t   length, crc, base = ROM_APP_BASE;
    own_image = NULL;
    if (own) {
        const uint8_t *image;
        if (!firmware_image(&image, &length, &crc)) {
            flash_finish(out, ROM_NO_IMAGE, 1, 0, start);
            return;
        }
        base      = (uint32_t)image;
        own_image = image;
        // the build that the host means, which it says this half has
        if (crc != get32(&pending_how[2])) base = 0;
    } else {
        uint8_t header[ROM_IMAGE_HEADER];
        if (storage_fs_state() != STORAGE_FS_READY || !image_read(0, header, sizeof(header))) {
            flash_finish(out, ROM_NO_IMAGE, 1, 0, start);
            return;
        }
        length = get32(&header[8]);
        crc    = get32(&header[12]);
        base   = get32(&header[0]) == ROM_IMAGE_MAGIC ? get32(&header[4]) : 0;
    }
    put32(&out[12], length);
    put32(&out[16], crc);
    if (base != ROM_APP_BASE || length == 0 || length > ROM_APP_END - ROM_APP_BASE) {
        flash_finish(out, ROM_BAD_IMAGE, 1, 0, start);
        return;
    }
    static uint8_t buf[ROM_CHUNK], back[ROM_CHUNK];
    uint32_t       running = 0xffffffff;
    for (uint32_t at = 0; at < length; at += ROM_CHUNK) {
        const uint16_t n = MIN(ROM_CHUNK, length - at);
        if (!image_read(ROM_IMAGE_HEADER + at, buf, n)) {
            flash_finish(out, ROM_FILE_FAILED, 2, 0, start);
            return;
        }
        running = firmware_crc32_update(running, buf, n);
        show(UI_FLASH_CHECKING, at + n, length);
        if ((at + n) % ROM_CHECK_REPORT_BYTES < ROM_CHUNK) flash_report(out, ROM_IN_PROGRESS, 2, at + n, start);
    }
    if ((running ^ 0xffffffff) != crc) {
        flash_finish(out, ROM_IMAGE_CRC, 2, 0, start);
        return;
    }
    uint8_t  step = 3;
    uint32_t done = 0;
    memset(&fast, 0, sizeof(fast));
    fast.out          = out;
    fast.start        = start;
    fast.sectors      = app_sector(ROM_APP_BASE + length - 1) - app_sector(ROM_APP_BASE) + 1;
    fast_io.fast_baud = slowly ? 0 : ROM_LOADER_BAUD;
    flash_report(out, ROM_IN_PROGRESS, step, 0, start);
    const uint32_t enter_at = timer_read32();
    // only a half that's been silent for a while can have the loader: to one that runs, this would be noise
    if (own && !firmware_other_connected()) {
        fast_set_baud(LOADER_BAUD_SLOW);
        if (rom_fast_is_there(&fast_io)) fast.method = 2;
    }
    uint8_t status = ROM_OK;
    if (fast.method != 2) {
        status  = rom_enter(&s, false);
        out[29] = s.attempts;
        flash_report_capture(out, &s);
    }
    fast.enter_ms = MIN(timer_elapsed32(enter_at), UINT16_MAX);
    do {
        if (fast.method == 2) {
            status = fast_flash(&step, &done, length);
            break;
        }
        if (status != ROM_OK) break;
        step   = 4;
        status = rom_identify(&s);
        put16(&out[24], s.chip);
        out[26] = s.version;
        if (status != ROM_OK) break;
        if (s.chip != ROM_CHIP_ID || !rom_has_command(&s, ROM_CMD_EXT_ERASE) || !rom_has_command(&s, ROM_CMD_WRITE)) {
            status = ROM_WRONG_CHIP;
            break;
        }
        if (own && !slowly) {
            const uint32_t put_at = timer_read32();
            const bool     is_put = fast_put();
            fast.put_ms           = MIN(timer_elapsed32(put_at), UINT16_MAX);
            // once it's told to go there, the rom bootloader is gone, whatever its answer
            if (is_put && command(ROM_CMD_GO)) {
                fast.method   = 1;
                const bool ok = address(ROM_LOADER_ADDR);
                if (!ok) fast_event(&(rom_fast_event_t){.kind = ROM_FAST_EVENT_RETRY, .status = ROM_FAST_JUNK, .argument = ROM_LOADER_ADDR});
                wait_ms(ROM_LOADER_START_MS);
                status = fast_flash(&step, &done, length);
                break;
            }
            // it's still there, so it can do it itself. the outcome says that it did
            fast_event(&(rom_fast_event_t){.kind = ROM_FAST_EVENT_RETRY, .status = is_put ? ROM_FAST_SILENT : ROM_FAST_JUNK, .argument = ROM_LOADER_ADDR, .ms = fast.put_ms});
        }

        step = 5;
        flash_report(out, ROM_IN_PROGRESS, step, 0, start);
        const uint16_t first = app_sector(ROM_APP_BASE), last = app_sector(ROM_APP_BASE + length - 1);
        show(UI_FLASH_ERASING, 0, last - first + 1);
        for (uint16_t sector = first; sector <= last && status == ROM_OK; sector++) {
            if (!erase_sector(sector)) status = ROM_ERASE_FAILED;
            out[27]++;
            show(UI_FLASH_ERASING, sector - first + 1, last - first + 1);
            flash_report(out, status == ROM_OK ? ROM_IN_PROGRESS : status, step, 0, start);
        }
        if (status != ROM_OK) break;

        // every chunk but the first, then the first (the vector table)
        step              = 6;
        uint32_t reported = 0;
        for (uint32_t at = ROM_CHUNK; at < length && status == ROM_OK; at += ROM_CHUNK) {
            status = write_chunk(at, length, buf, back);
            done += MIN(ROM_CHUNK, length - at);
            show(UI_FLASH_WRITING, done, length);
            if (done - reported >= ROM_LINK_PROGRESS_BYTES) {
                reported = done;
                flash_report(out, ROM_IN_PROGRESS, step, done, start);
            }
        }
        if (status != ROM_OK) break;
        step   = 7;
        status = write_chunk(0, length, buf, back);
        if (status != ROM_OK) break;
        done = length;

        step   = 8;
        show(UI_FLASH_RESTARTING, length, length);
        status = rom_reset_other();
        if (status == ROM_OK) step = 9;
    } while (false);

    if (last_byte >= 0 && status != ROM_OK) out[28] = last_byte;
    rom_leave();
    if (own) fast_report();
    flash_finish(out, status, step, done, start);
}

// MARK: requests

void rom_link_request(const uint8_t *data) {
    if (pending) {
        uint8_t out[32] = {(uint8_t)(PRODUCT_ID >> 8), (uint8_t)(PRODUCT_ID & 0xFF), _FIRMWARE, data[3], data[4], data[5], ROM_BUSY};
        raw_hid_send(out, sizeof(out));
        return;
    }
    memcpy(pending_head, &data[3], sizeof(pending_head));
    memcpy(pending_how, &data[10], sizeof(pending_how));
    pending = data[3];
}

void rom_link_task(void) {
    // the host can ask as soon as this half is back from its own flash. the startup sequence first: the flash blocks
    // it, and the fins would stay as they are half way through it
    if (pending && timer_read32() >= ROM_LINK_SETTLE_MS) {
        uint8_t out[32] = {(uint8_t)(PRODUCT_ID >> 8), (uint8_t)(PRODUCT_ID & 0xFF), _FIRMWARE, pending_head[0], pending_head[1], pending_head[2]};
        if (pending == FW_FLASH_OTHER) {
            run_flash(out); // sends its own replies
        } else {
            run_probe(out);
            raw_hid_send(out, sizeof(out));
        }
        pending = 0;
    }

    if (boot_requested && !is_keyboard_master()) {
        if (!boot_requested_at) boot_requested_at = timer_read32() | 1;
        if (timer_elapsed32(boot_requested_at) >= ROM_LINK_RESET_DELAY_MS) {
            *ROM_BOOT_MARKER = ROM_BOOT_MAGIC;
            NVIC_SystemReset();
        }
    }
}
