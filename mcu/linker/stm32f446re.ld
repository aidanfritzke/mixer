/*
 * STM32F446RE: 512 KB flash, 128 KB SRAM.
 * Flash sectors 0-6 (384 KB) hold the program. Sector 7 (128 KB at
 * 0x08060000) holds the persistent settings and is never linked into.
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH    (rx)  : ORIGIN = 0x08000000, LENGTH = 384K
    SETTINGS (r)   : ORIGIN = 0x08060000, LENGTH = 128K
    RAM      (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);
_min_stack_size = 0x1000;

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text .text*)
        *(.rodata .rodata*)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
    } > FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    } > FLASH

    .preinit_array : { KEEP(*(.preinit_array*)) } > FLASH
    .init_array    : { KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array*)) } > FLASH
    .fini_array    : { KEEP(*(SORT(.fini_array.*))) KEEP(*(.fini_array*)) } > FLASH

    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss .bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* Survives a watchdog or software reset; validated by magic and CRC. */
    .noinit (NOLOAD) :
    {
        . = ALIGN(4);
        *(.noinit .noinit*)
        . = ALIGN(4);
    } > RAM

    . = ALIGN(8);
    end = .;
    _end = .;

    /* Fails the link if less than _min_stack_size of RAM is left for the stack. */
    ._stack_reserve (NOLOAD) :
    {
        . = . + _min_stack_size;
    } > RAM
}
