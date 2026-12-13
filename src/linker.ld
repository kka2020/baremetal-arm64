ENTRY(_start)

SECTIONS {
    . = 0x40080000;

    .text : {
        *(.text.boot)
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    .bss : ALIGN(8) {
        bss_start = .;
        *(.bss*)
        . = ALIGN(8);
        bss_end = .;
    }

    . = ALIGN(16);
    . = . + 16384;

    stack_top = .;
}