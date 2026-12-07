/*
 * Linker script for WCH CH32V003F4P6 (TSSOP-20)
 *   Flash: 16 KB (aliased at 0x00000000 for reset execution; physical 0x08000000)
 *   SRAM:   2 KB (0x20000000 - 0x200007FF)
 *
 * SPDX-License-Identifier: MIT
 */

ENTRY(InterruptVector)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 16K
    RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 2K
}

SECTIONS
{
    .init :
    {
        _sinit = .;
        . = ALIGN(4);
        KEEP(*(SORT_NONE(.init)))
        . = ALIGN(4);
        _einit = .;
    } >FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text.*)
        . = ALIGN(4);
        _etext = .;
    } >FLASH

    .rodata :
    {
        . = ALIGN(4);
        *(.rodata)
        *(.rodata.*)
        *(.srodata)
        *(.srodata.*)
        . = ALIGN(4);
        _erodata = .;
    } >FLASH

    .data :
    {
        . = ALIGN(4);
        _data_vma = .;
        *(.data)
        *(.data.*)
        . = ALIGN(4);
        PROVIDE(__global_pointer$ = . + 0x800);
        *(.sdata)
        *(.sdata.*)
        . = ALIGN(4);
        _edata = .;
    } >RAM AT>FLASH

    _data_lma = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.sbss)
        *(.sbss.*)
        *(.bss)
        *(.bss.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } >RAM

    PROVIDE(_end = _ebss);
    PROVIDE(_eusrstack = ORIGIN(RAM) + LENGTH(RAM));

    /* Ensure at least 512 bytes remain for stack */
    _stack_check = ASSERT((_eusrstack - _ebss) >= 512, "ERROR: Insufficient RAM remaining for stack (<512 B)");

    /DISCARD/ :
    {
        *(.eh_frame)
        *(.eh_frame_hdr)
        *(.comment)
        *(.note.*)
    }
}
