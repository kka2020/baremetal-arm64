#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"
#include "uart.h"

static char last_chr = '\0';

static bool is_ignored(char);
static bool is_backspace(char);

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

size_t console_read_line(char* buf, size_t buf_size) {
    if (buf_size == 0) {
        return 0;
    }

    size_t capacity = buf_size - 1;

    size_t curr_len = 0;
    while (true) {
        char ch = console_read_char();

        if (ch == '\n') {
            buf[curr_len] = '\0';
            console_write_string("\n");
            return curr_len;
        }

        if (is_backspace(ch)) {
            if (curr_len > 0) {
                curr_len--;
                console_write_string("\b \b");
            }
        } else if (!is_ignored(ch) && curr_len < capacity) {
            console_write_char(ch);
            buf[curr_len++] = ch;
        }
    }
}

static bool is_ignored(char ch) {
    return ((uint8_t) ch) < 0x20;
}

static bool is_backspace(char ch) {
    return ch == 0x7f || ch == 0x08;
}
