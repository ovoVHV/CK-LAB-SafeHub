/*
 * Minimal RV32EC startup for WCH CH32V003F4P6 (QingKe V2A core).
 * Polling-based runtime: no nested interrupts required, ensuring strict
 * toolchain portability across vanilla riscv-none-elf-gcc, riscv32-esp-elf-gcc,
 * and MounRiver Studio GCC.
 *
 * SPDX-License-Identifier: MIT
 */

    .section .init, "ax", @progbits
    .global InterruptVector
    .align 2
InterruptVector:
    .option push
    .option norvc
    j handle_reset
    .option pop

    .align 2
    .global default_trap_handler
default_trap_handler:
    /* Spin safely until IWDG resets the MCU */
    j default_trap_handler

    .align 2
    .global handle_reset
handle_reset:
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop

    la sp, _eusrstack

    /* Disable machine interrupts (mstatus.MIE = 0) and point mtvec to safe trap */
    csrci mstatus, 8
    la t0, default_trap_handler
    csrw mtvec, t0

    /* Copy .data from Flash LMA to SRAM VMA */
    la a0, _data_lma
    la a1, _data_vma
    la a2, _edata
    bgeu a1, a2, 2f
1:
    lw t0, 0(a0)
    sw t0, 0(a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b
2:

    /* Zero-initialize .bss */
    la a0, _sbss
    la a1, _ebss
    bgeu a0, a1, 4f
3:
    sw zero, 0(a0)
    addi a0, a0, 4
    bltu a0, a1, 3b
4:

    /* Configure 48 MHz PLL & SysTick, then enter main() */
    call system_init
    call main

5:
    j 5b
