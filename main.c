#include <stdint.h>
#include <stdbool.h>

#define UART_BASE 0x09000000
#define UARTDR_OFFSET 0x000
#define UARTFR_OFFSET 0x018

#define UARTFR_TXFF (1u << 5)
#define UARTFR_RXFE (1u << 4)

#define UARTDR ((volatile uint32_t*) (UART_BASE + UARTDR_OFFSET))
#define UARTFR ((volatile uint32_t*) (UART_BASE + UARTFR_OFFSET))

static bool transmit_full(void) {
    return (*UARTFR & UARTFR_TXFF) != 0;
}

static bool receive_empty(void) {
    return (*UARTFR & UARTFR_RXFE) != 0;
}

static void write_char(char ch) {
    while (transmit_full()) {/* WAIT */}
    *UARTDR = (uint8_t) ch;
}

static void write_normalised_char(char ch) {
    if (ch == '\n') {
        write_char('\r');
    }

    write_char(ch);
}

static void write_string(const char* s) {
    while (*s != '\0') {
        write_normalised_char(*(s++));
    }
}

static char read_char(void) {
    while (receive_empty()) {/* WAIT */}
    return (uint8_t) *UARTDR;
}

static char read_normalised_char(void) {
    static char last_chr = '\0';

    // Keep reading until we hit a non-skipped character (currently just \n)
    char ch;
    bool skip;
    do {
        ch = read_char();
        skip = ch == '\n' && last_chr == '\r';
        last_chr = ch;
    } while (skip);

    if (ch == '\r') {
        ch = '\n';
    }

    return ch;
}

int main(void) {
    write_string("Echo test:\n");
    while (true) {
        char ch = read_normalised_char();
        write_normalised_char(ch);
    }
}
