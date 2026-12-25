.syntax unified
.cpu cortex-a9
.arm
.section .text.boot,"ax"
.global _start
_start:
    cpsid if
    cps #0x12
    ldr sp, =__irq_top
    cps #0x1b
    ldr sp, =__und_top
    cps #0x17
    ldr sp, =__abt_top
    cps #0x11
    ldr sp, =__fiq_top
    cps #0x13
    ldr sp, =__stack_top
    ldr r0, =vectors
    mcr p15, 0, r0, c12, c0, 0
    mrc p15, 0, r0, c1, c0, 0
    bic r0, r0, #(1 << 13)
    mcr p15, 0, r0, c1, c0, 0
    isb
    ldr r0, =__bss_start
    ldr r1, =__bss_end
    mov r2, #0
1:
    cmp r0, r1
    strlo r2, [r0], #4
    blo 1b
    bl kernel_main
2:
    wfi
    b 2b

.balign 32
vectors:
    b _start
    b undefined
    b svc
    b prefetch
    b data_abort
    b reserved
    b irq
    b fiq

irq:
    sub lr, lr, #4
    @ 把返回地址和 CPSR 压到被打断线程的 SVC 栈。
    srsdb sp!, #0x13
    cps #0x13
    push {r0-r12, lr}
    mov r4, sp
    cps #0x12
    bl irq_dispatch
    mov r0, r4
    clrex
    bl schedule
    cps #0x13
    mov sp, r0
    pop {r0-r12, lr}
    rfeia sp!

// ARM state only. LR points 8 bytes past a data fault, 4 for UND.
.macro fault name, number, offset
\name:
    cpsid if
    mov r0, #\number
    sub r1, lr, #\offset
    mrs r2, spsr
    b panic
.endm
fault undefined, 1, 4
fault svc, 2, 4
fault prefetch, 3, 4
fault data_abort, 4, 8
fault reserved, 5, 4
fault fiq, 7, 4
