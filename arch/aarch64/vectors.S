.section .text.vectors, "ax"
.balign 2048
.global exception_vectors
.type exception_vectors, %function

// Each AArch64 vector slot is exactly 128 bytes.
// All entries converge on a terminal diagnostic handler.
.macro VECTOR_ENTRY number
    mov     x0, #\number
    b       exception_common
    .space  120
.endm

exception_vectors:
    // Current EL with SP0: synchronous, IRQ, FIQ, SError.
    VECTOR_ENTRY 0
    VECTOR_ENTRY 1
    VECTOR_ENTRY 2
    VECTOR_ENTRY 3

    // Current EL with SPx.
    VECTOR_ENTRY 4
    VECTOR_ENTRY 5
    VECTOR_ENTRY 6
    VECTOR_ENTRY 7

    // Lower EL using AArch64.
    VECTOR_ENTRY 8
    VECTOR_ENTRY 9
    VECTOR_ENTRY 10
    VECTOR_ENTRY 11

    // Lower EL using AArch32.
    VECTOR_ENTRY 12
    VECTOR_ENTRY 13
    VECTOR_ENTRY 14
    VECTOR_ENTRY 15

.size exception_vectors, . - exception_vectors

.type exception_common, %function
exception_common:
    // x0 = vector slot. Capture syndrome registers for the active EL.
    mrs     x1, CurrentEL
    cmp     x1, #0xC
    b.eq    3f
    cmp     x1, #0x8
    b.eq    2f

1:
    mrs     x2, ESR_EL1
    mrs     x3, ELR_EL1
    mrs     x4, FAR_EL1
    mrs     x5, SPSR_EL1
    b       4f

2:
    mrs     x2, ESR_EL2
    mrs     x3, ELR_EL2
    mrs     x4, FAR_EL2
    mrs     x5, SPSR_EL2
    b       4f

3:
    mrs     x2, ESR_EL3
    mrs     x3, ELR_EL3
    mrs     x4, FAR_EL3
    mrs     x5, SPSR_EL3

4:
    // Fatal handler does not return; the interrupted context is discarded.
    b       exception_panic

.size exception_common, . - exception_common
