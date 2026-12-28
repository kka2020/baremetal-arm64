.section .text.vectors, "ax"

// Align table start
.balign 2048

.global vector_table

vector_table:
    b unexpected_exception // 0x000: current EL, SP_EL0, synchronous
    .balign 128
    b unexpected_exception // 0x080: current EL, SP_EL0, IRQ
    .balign 128
    b unexpected_exception // 0x100: current EL, SP_EL0, FIQ
    .balign 128
    b unexpected_exception // 0x180: current EL, SP_EL0, SError
    .balign 128
    b unexpected_exception // 0x200: current EL, SP_ELx, synchronous
    .balign 128
    b irq_handler          // 0x280: current EL, SP_ELx, IRQ
    .balign 128
    b unexpected_exception // 0x300: current EL, SP_ELx, FIQ
    .balign 128
    b unexpected_exception // 0x380: current EL, SP_ELx, SError
    .balign 128
    b unexpected_exception // 0x400: lower EL, AArch64, synchronous
    .balign 128
    b unexpected_exception // 0x480: lower EL, AArch64, IRQ
    .balign 128
    b unexpected_exception // 0x500: lower EL, AArch64, FIQ
    .balign 128
    b unexpected_exception // 0x580: lower EL, AArch64, SError
    .balign 128
    b unexpected_exception // 0x600: lower EL, AArch32, synchronous
    .balign 128
    b unexpected_exception // 0x680: lower EL, AArch32, IRQ
    .balign 128
    b unexpected_exception // 0x700: lower EL, AArch32, FIQ
    .balign 128
    b unexpected_exception // 0x780: lower EL, AArch32, SError
    .balign 128

unexpected_exception:
    mrs x0, ESR_EL1
    mrs x1, ELR_EL1
    mrs x2, FAR_EL1
    bl handle_unexpected_exception
_crash_halt:
    wfe
    b _crash_halt

irq_handler:
    b unexpected_exception

