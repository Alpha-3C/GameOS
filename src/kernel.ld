ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x60010000, LENGTH = 128M - 64K }
SECTIONS {
    .text : { KEEP(*(.text.boot)) *(.text*) } >RAM
    .rodata : { *(.rodata*) } >RAM
    .ARM.exidx : { *(.ARM.exidx*) } >RAM
    .data : { *(.data*) } >RAM
    .bss (NOLOAD) : {
        . = ALIGN(8);
        __bss_start = .;
        *(.bss* COMMON)
        . = ALIGN(8);
        __bss_end = .;
    } >RAM
    __stack_top = ORIGIN(RAM) + LENGTH(RAM);
    __irq_top = __stack_top - 768K;
    __und_top = __irq_top - 64K;
    __abt_top = __und_top - 64K;
    __fiq_top = __abt_top - 64K;
    __pages_end = __stack_top - 1M;
    __newlib_start = ALIGN(__bss_end, 4096);
    __newlib_limit = __newlib_start + (DEFINED(_sbrk) ? 48M : 0);
    __pages_start = __newlib_limit;
    ASSERT(__pages_start + 1M <= __pages_end, "No space for kernel heap")
}
