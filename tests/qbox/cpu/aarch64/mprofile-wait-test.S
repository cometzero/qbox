/* SPDX-License-Identifier: BSD-3-Clause */

.syntax unified
.cpu cortex-m55
.thumb
.text
.word 0x0003f000, _start
.org 0x100
.global _start
.thumb_func
_start:
    /* An enabled masked IRQ wakes WFI. A disabled pending IRQ wakes
       WFE when SCR.SEVONPEND is set. */
    cpsid i
    ldr r4, =0x80000000
    ldr r5, =0xe000e280
    ldr r6, =0xe000e100
    movs r0, #1
    str r0, [r6]
    sev
    movs r0, #1
    str r0, [r4]
    wfi
    bl irq_released
    movs r0, #1
    str r0, [r5]
    wfe
    ldr r6, =0xe000ed10
    movs r0, #16
    str r0, [r6]
    movs r0, #2
    str r0, [r4]
    wfe
    bl irq_released
    movs r0, #2
    str r0, [r5]
    movs r0, #3
    str r0, [r4]
    wfe
    bl irq_released
    movs r0, #2
    str r0, [r5]
    sev
    movs r0, #4
    str r0, [r4]
    wfi
    movs r0, #5
    str r0, [r4]
done:
    b done
irq_released:
    ldr r0, [r4, #4]
    cmp r0, #0
    bne irq_released
    bx lr
