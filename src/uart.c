#include <stdint.h>
#include <stdbool.h>

#include "uart.h"

#define UART_BASE 0x09000000
#define UARTDR_OFFSET 0x000
#define UARTFR_OFFSET 0x018

#define UARTFR_TXFF (1u << 5)
#define UARTFR_RXFE (1u << 4)

#define UARTDR ((volatile uint32_t*) (UART_BASE + UARTDR_OFFSET))
#define UARTFR ((volatile uint32_t*) (UART_BASE + UARTFR_OFFSET))

static bool transmit_full(void);
static bool receive_empty(void) ;

void uart_putc(char ch) {
    while (transmit_full()) {/* WAIT */}
    *UARTDR = (uint8_t) ch;
}

char uart_getc(void) {
    while (receive_empty()) {/* WAIT */}
    return (uint8_t) *UARTDR;
}

static bool transmit_full(void) {
    return (*UARTFR & UARTFR_TXFF) != 0;
}

static bool receive_empty(void) {
    return (*UARTFR & UARTFR_RXFE) != 0;
}