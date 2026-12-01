/* SPDX-License-Identifier: BSD-3-Clause */

.text
.global _start
_start:
    ldr x1, mmio_addr
    mrs x0, mpidr_el1
    and x0, x0, #0xff
    lsl x0, x0, #3
    add x1, x1, x0
    mov x0, #0
loop:
    str x0, [x1]
    add x0, x0, #1
    ldr x7, num_writes
    cmp x0, x7
    b.ne loop
end:
    wfi
    b end

.balign 8
mmio_addr: .quad 0
num_writes: .quad 0
