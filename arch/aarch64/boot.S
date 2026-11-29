.section .text.boot, "ax"
.global _start
.type _start, %function

_start:
    // Keep asynchronous exceptions masked during early kernel bring-up.
    msr     daifset, #0xf

    // Establish the early boot stack.
    ldr     x0, =__stack_top
    mov     sp, x0

    // Clear the zero-initialized data region before entering C.
    ldr     x0, =__bss_start
    ldr     x1, =__bss_end
1:
    cmp     x0, x1
    b.hs    2f
    str     xzr, [x0], #8
    b       1b

2:
    // Install the vector table for the exception level QEMU entered.
    ldr     x0, =exception_vectors
    mrs     x1, CurrentEL
    cmp     x1, #0xC
    b.eq    4f
    cmp     x1, #0x8
    b.eq    3f

    msr     VBAR_EL1, x0
    b       5f
3:
    msr     VBAR_EL2, x0
    b       5f
4:
    msr     VBAR_EL3, x0
5:
    dsb     sy
    isb

    bl      kernel_main

6:
    wfe
    b       6b

.size _start, . - _start
