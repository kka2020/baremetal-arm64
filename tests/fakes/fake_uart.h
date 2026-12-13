/*
 * A fake UART for host tests. It implements uart_putc/uart_getc (src/uart.h) with plain
 * memory instead of PL011 registers:
 *
 *   - input:  bytes queued with fake_uart_type() are returned by uart_getc() in order;
 *   - output: every uart_putc() byte is captured, and read back with fake_uart_output().
 *
 * Linking this file instead of src/uart.c is the "link-time seam": console.c is compiled
 * unchanged, and only the layer below it is swapped.
 */
#ifndef FAKE_UART_H
#define FAKE_UART_H

#include <stdbool.h>
#include <stddef.h>

/* Clear the input queue, the captured output and the error flag. */
void fake_uart_reset(void);

/* Queue len bytes of input (they may include NUL bytes). */
void fake_uart_type(const void *bytes, size_t len);

/* Captured output so far, and its length. */
const char *fake_uart_output(size_t *len);

/* Bytes queued but not yet read. */
size_t fake_uart_input_left(void);

/* True if uart_getc() was called with no input left. The real UART would block forever
 * there, so in a test it always means the code read more than it should have. */
bool fake_uart_read_past_end(void);

#endif /* FAKE_UART_H */
