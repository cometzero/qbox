/* SPDX-License-Identifier: BSD-3-Clause */

.text
.global _start
_start:
    ldr x10, mmio_addr
    ldr x11, gicd_base
    ldr x12, gicr_sgi_base
    ldr x13, timer_frame

    // Wake the Redistributor before enabling interrupt delivery.
    sub x14, x12, #0x10000
    ldr w0, [x14, #0x14]
    bic w0, w0, #2
    str w0, [x14, #0x14]
wait_children_awake:
    ldr w0, [x14, #0x14]
    tst w0, #4
    b.ne wait_children_awake

    msr spsel, #1
    adr x0, vectors
    msr vbar_el1, x0

    mov x0, #1
    msr icc_sre_el1, x0
    isb
    mov x0, #0xff
    msr icc_pmr_el1, x0
    mov x0, #1
    msr icc_igrpen1_el1, x0

    mov x0, #2
    str w0, [x11]
    mov x0, #(1 << 17)
    str w0, [x11, #0x88]
    str w0, [x11, #0x108]
    mov x0, #0
    str x0, [x11, #0x6288]

    mov x0, #1
    str x0, [x10]

    ldr x0, timer_ticks
    cbz x0, idle
    str w0, [x13, #0x28]
    mov x0, #1
    str w0, [x13, #0x2c]
    mov x0, #4
    str x0, [x10]
    msr daifclr, #2
idle:
    wfi
    b idle

.balign 2048
vectors:
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b irq_handler
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected
.balign 128
    b unexpected

irq_handler:
    mrs x0, icc_iar1_el1
    ldr x7, timer_intid
    cmp x0, x7
    b.ne unexpected
    mov x1, #0
    str w1, [x13, #0x2c]
    mov x1, #2
    str x1, [x10]
    msr icc_eoir1_el1, x0
    eret

unexpected:
    mov x0, #3
    str x0, [x10]
    b unexpected

.balign 8
mmio_addr: .quad 0
gicd_base: .quad 0
gicr_sgi_base: .quad 0
timer_frame: .quad 0
timer_ticks: .quad 0
timer_intid: .quad 0
