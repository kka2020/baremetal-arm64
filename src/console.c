#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"
#include "uart.h"

static char last_chr = '\0';

static bool is_ignored(char);
static bool is_backspace(char);
static char hex_digit_to_char(uint8_t hex);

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

void console_write_hex(uint64_t x) {
    console_write_string("0x");

    for (int i = 15; i >= 0; i--) {
        // Extract current nibble
        uint8_t nibble = (x >> (i * 4)) & 0xf;
        // Convert to char and print
        char hex_ch = hex_digit_to_char(nibble);
        console_write_char(hex_ch);
    }
}

static char hex_digit_to_char(uint8_t hex) {
    if (hex <= 9) {
        return (char) hex + '0';
    } else {
        return (char) (hex - 10) + 'a';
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
