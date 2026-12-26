/* Copyright 2026 (c) Ilya Maslennikov aka xrip (https://xrip.ru) */
    .syntax unified
    .cpu cortex-m0plus
    .thumb

/* The wave index uses the old phase. Gain advances before the multiply.
 * ASRS rounds toward negative infinity before panning, as in the C mixer. */
.macro sample offset, stereo
    lsrs    r7, r4, #23
    lsls    r7, r7, #1
    ldrsh   r7, [r1, r7]
    adds    r4, r4, r5
    add     r6, ip
    muls    r7, r6
    asrs    r7, r7, #16
    ldr     r0, [r2, #\offset]
    adds    r0, r0, r7
    str     r0, [r2, #\offset]
.if \stereo
    mov     r0, lr
    muls    r7, r0
    asrs    r7, r7, #8
    ldr     r0, [r3, #\offset]
    adds    r0, r0, r7
    str     r0, [r3, #\offset]
.endif
.endm

.macro block stereo
1:
    sample  0, \stereo
    sample  4, \stereo
    sample  8, \stereo
    sample  12, \stereo
    adds    r2, #16
.if \stereo
    adds    r3, #16
.endif
    ldr     r0, [sp, #4]
    cmp     r2, r0
    bne     1b
.endm

    .section .time_critical.midi_melodic16_m0, "ax", %progbits
    .align 2
    .global midi_melodic16_m0
    .type midi_melodic16_m0, %function
    .thumb_func
/* r0 = voice, r1 = wave, r2 = mono or left, r3 = NULL or right.
 * The pan law leaves one side at unity. Keep that accumulator in r2. */
midi_melodic16_m0:
    push    {r0, r2, r4-r7, lr}
    ldr     r4, [r0, #16]
    ldr     r5, [r0, #20]
    ldr     r6, [r0, #24]
    ldr     r7, [r0, #28]
    mov     ip, r7
    cmp     r3, #0
    beq     .Lmono
    ldrh    r7, [r0, #8]
    cmp     r7, #255
    bls     .Lswap
    ldrh    r7, [r0, #10]
    b       .Lpan
.Lswap:
    movs    r0, r2
    movs    r2, r3
    movs    r3, r0
.Lpan:
    mov     lr, r7
    movs    r0, r2
    adds    r0, #64
    str     r0, [sp, #4]
    block   1
    b       .Ldone
.Lmono:
    movs    r0, r2
    adds    r0, #64
    str     r0, [sp, #4]
    block   0
.Ldone:
    ldr     r0, [sp]
    str     r4, [r0, #16]
    str     r6, [r0, #24]
    add     sp, #8
    pop     {r4-r7, pc}
    .size midi_melodic16_m0, .-midi_melodic16_m0
