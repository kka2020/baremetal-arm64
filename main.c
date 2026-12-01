#include <stdint.h>

#define UART_BASE 0x09000000
#define UARTDR_OFFSET 0x000

#define UARTDR ((volatile uint32_t*) (UART_BASE + UARTDR_OFFSET))

static void write_char(char ch) {
    *UARTDR = (uint8_t) ch;
}

static void write_string(const char* s) {
    while (*s != '\0') {
        write_char(*(s++));
    }
}

int main(void) {
    write_string("Hello world!\n");
    return 0;
}
