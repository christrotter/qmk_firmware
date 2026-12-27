/* the loader is put here by the rom bootloader, whose own ram ends well below. its data and stack go after it */
ENTRY(start)
SECTIONS {
    . = 0x20010000;
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) . = ALIGN(4); }
    .bss (NOLOAD) : { __bss_start__ = .; *(.bss*) *(COMMON) __bss_end__ = .; }
    stack_top = 0x20014000;
    /DISCARD/ : { *(.data*) *(.ARM.*) *(.comment*) }
}
