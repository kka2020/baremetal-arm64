#include "fake_uart.h"
#include "uart.h"

#define FAKE_UART_CAP 4096

static char input[FAKE_UART_CAP];
static size_t input_len, input_pos;
static char output[FAKE_UART_CAP];
static size_t output_len;
static bool read_past_end;

void fake_uart_reset(void) {
    input_len = input_pos = output_len = 0;
    read_past_end = false;
}

void fake_uart_type(const void *bytes, size_t len) {
    const char *b = bytes;
    for (size_t i = 0; i < len && input_len < FAKE_UART_CAP; i++) {
        input[input_len++] = b[i];
    }
}

const char *fake_uart_output(size_t *len) {
    *len = output_len;
    return output;
}

size_t fake_uart_input_left(void) {
    return input_len - input_pos;
}

bool fake_uart_read_past_end(void) {
    return read_past_end;
}

void uart_putc(char ch) {
    if (output_len < FAKE_UART_CAP) {
        output[output_len++] = ch;
    }
}

char uart_getc(void) {
    if (input_pos == input_len) {
        /* Return a byte with no special meaning so the caller can't loop forever. */
        read_past_end = true;
        return 'X';
    }
    return input[input_pos++];
}
