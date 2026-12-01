/* SPDX-License-Identifier: BSD-3-Clause */

.text
.global _start
_start:
    ldr x10, mmio_addr
    ldr x11, gicd_base
    ldr x12, gicr_sgi_base
    ldr x13, uart_base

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
    mov x0, #(1 << 20)
    str w0, [x11, #0x88]
    str w0, [x11, #0x108]
    mov x0, #0
    str x0, [x11, #0x62a0]

    mov x0, #0x10
    str w0, [x13, #0x2c]
    str w0, [x13, #0x38]

    mov x0, #1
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
    ldr x7, uart_intid
    cmp x0, x7
    b.ne unexpected
    mov x1, #4
    str x1, [x10]
    ldr w1, [x13]
    ldr w7, expected_byte
    cmp w1, w7
    b.ne unexpected
    mov x1, #5
    str x1, [x10]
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
uart_base: .quad 0
uart_intid: .quad 0
expected_byte: .quad 0
