    .section .crt0,"ax"
    .arm
    .global _start
_start:
    b   reset
    .space 0xBC            @ cabecalho preenchido por header.py
reset:
    mov r0, #0x12          @ modo IRQ
    msr cpsr_c, r0
    ldr sp, =0x03007FA0
    mov r0, #0x1F          @ modo System
    msr cpsr_c, r0
    ldr sp, =0x03007F00
    ldr r0, =__data_load
    ldr r1, =__data_start
    ldr r2, =__data_end
1:  cmp r1, r2
    ldrlo r3, [r0], #4
    strlo r3, [r1], #4
    blo 1b
    ldr r1, =__bss_start
    ldr r2, =__bss_end
    mov r3, #0
2:  cmp r1, r2
    strlo r3, [r1], #4
    blo 2b
    ldr r0, =main
    mov lr, pc
    bx  r0
3:  b 3b
    .pool
    .align 2
    .ascii "SRAM_V113\0\0\0"   @ faz o emulador criar o save
