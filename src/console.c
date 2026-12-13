#include <stdbool.h>

#include "console.h"
#include "uart.h"

static char last_chr = '\0';

void console_init(void) {
    last_chr = '\0';
}

void console_write_char(char ch) {
    if (ch == '\n') {
        uart_putc('\r');
    }

    uart_putc(ch);
}

void console_write_string(const char* s) {
    while (*s != '\0') {
        console_write_char(*(s++));
    }
}

char console_read_char(void) {
    // Keep reading until we hit a non-skipped character (currently just \n)
    char ch;
    bool skip;
    do {
        ch = uart_getc();
        skip = ch == '\n' && last_chr == '\r';
        last_chr = ch;
    } while (skip);

    if (ch == '\r') {
        ch = '\n';
    }

    return ch;
}