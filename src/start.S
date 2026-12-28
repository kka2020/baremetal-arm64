#define AFF_MASK 0xff00ffffff
.section .text.boot, "ax"

.global _start
.type _start, %function

_start:
    mrs x0, MPIDR_EL1
    // MPIDR_EL1 bit 31 is RES1 and MT/U sit between
    // affinity fields, so mask Aff0-Aff3 before
    // comparing with 0
    ldr x1, =AFF_MASK
    and x0, x0, x1

    // Sleep if not boot core
    // Core is boot core only if all AFF levels are 0
    cbnz x0, _sleep

    // Set up vector table
    ldr x0, =vector_table
    msr VBAR_EL1, x0
    isb // Ensure following instructions see this effect

    // Can't directly ldr into sp (treats 31 as xzr
    // instead of sp)
    ldr x0, =stack_top
    mov sp, x0

    // Zero-out bss
    ldr x0, =bss_start
    ldr x1, =bss_end
    b 2f
1:
    str xzr, [x0], #8
2:
    cmp x0, x1
    b.lo 1b

    bl main
    // If main returns, fall through to sleep

// Infinite sleep loop
_sleep:
    // wfe can return early, so loop
    wfe
    b _sleep
