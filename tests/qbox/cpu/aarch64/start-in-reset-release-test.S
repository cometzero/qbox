/* SPDX-License-Identifier: BSD-3-Clause */

.text
.global _start
_start:
    ldr x1, mmio_addr
    adr x10, use_mmu
    ldr x9, [x10]
    cbz x9, 1f
    str xzr, [x10]              // Exercise the table walk on the initial primary boot.
    // The test MMIO target provides a 39-bit identity map of code, RAM and MMIO.
    msr ttbr0_el1, x1
    mov x9, #0xff00
    msr mair_el1, x9
    mov x9, #25
    msr tcr_el1, x9
    isb
    mrs x9, sctlr_el1
    orr x9, x9, #1
    msr sctlr_el1, x9
    isb
    mov x10, #0x4000
    ldr x9, [x10]               // Trigger a data page walk inside a translation block.
1:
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
use_mmu: .quad 0
