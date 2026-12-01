/* SPDX-License-Identifier: BSD-3-Clause */

.text
.global _start
_start:
    ldr x1, mmio_addr
    mrs x2, mpidr_el1
    and x2, x2, #0xff
    lsl x0, x2, #3
    add x1, x1, x0
    mov x0, #1
    str x0, [x1]
    cbz x2, busy
end:
    wfi
    b end
busy:
    add x3, x3, #1
    b busy

.balign 8
mmio_addr: .quad 0
