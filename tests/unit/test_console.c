/*
 * Host unit tests for src/console.c, linked against the fake UART.
 *
 * Usage: test_console <suite label>
 *
 * Reading uses the same sentinel idea as the end-to-end tests: each case types its input plus
 * '~', and reads one character per expected output byte plus one for the '~'. Then:
 *   - every typed byte must have been consumed (nothing left over), and
 *   - console_read_char must never have needed more input than was typed.
 * Without the sentinel, a trailing "\r\n" couldn't be checked: the LF is only skipped by the
 * *next* read, which would block on real hardware.
 */
#include <stddef.h>
#include <string.h>

#include "check.h"
#include "console.h"
#include "fake_uart.h"

/* A string literal with its exact length, so cases can contain NUL bytes. */
#define BYTES(s) (s), (sizeof(s) - 1)

/* Type input + '~', read expected_len + 1 characters, and check them all. */
static void check_read(const char *input, size_t input_len,
                       const char *expected, size_t expected_len) {
    char got[64];
    fake_uart_type(input, input_len);
    fake_uart_type("~", 1);
    for (size_t i = 0; i < expected_len + 1 && i < sizeof got; i++) {
        got[i] = console_read_char();
    }
    size_t got_len = expected_len + 1 < sizeof got ? expected_len + 1 : sizeof got;

    char want[64];
    memcpy(want, expected, expected_len);
    want[expected_len] = '~';
    CHECK_BYTES(got, got_len, want, expected_len + 1);
    CHECK(fake_uart_input_left() == 0);
    CHECK(!fake_uart_read_past_end());
}

static void check_written(const char *expected, size_t expected_len) {
    size_t len;
    const char *out = fake_uart_output(&len);
    CHECK_BYTES(out, len, expected, expected_len);
}

/* ---- Input: CR, LF and CRLF each become one '\n' ---- */

static void read_cr(void)            { check_read(BYTES("\r"),         BYTES("\n")); }
static void read_crlf(void)          { check_read(BYTES("\r\n"),       BYTES("\n")); }
static void read_lf(void)            { check_read(BYTES("\n"),         BYTES("\n")); }
static void read_cr_cr(void)         { check_read(BYTES("\r\r"),       BYTES("\n\n")); }
static void read_crlf_crlf(void)     { check_read(BYTES("\r\n\r\n"),   BYTES("\n\n")); }
static void read_lf_cr(void)         { check_read(BYTES("\n\r"),       BYTES("\n\n")); }
/* Only the LF straight after a CR is dropped (NOTES.md: the lost-newline bug). */
static void read_crlf_lf(void)       { check_read(BYTES("\r\n\n"),     BYTES("\n\n")); }
static void read_crlf_lf_lf(void)    { check_read(BYTES("\r\n\n\n"),   BYTES("\n\n\n")); }
static void read_text_crlf(void)     { check_read(BYTES("ab\r\ncd"),   BYTES("ab\ncd")); }
static void read_cr_text_lf(void)    { check_read(BYTES("\rx\n"),      BYTES("\nx\n")); }
/* Bytes with no special meaning pass through unchanged, including NUL and bytes >= 0x80
 * (which are negative when char is signed: the suite is built both ways). */
static void read_nul(void)           { check_read(BYTES("a\0b"),       BYTES("a\0b")); }
static void read_high_bytes(void)    { check_read(BYTES("\x80\xff\x7f"), BYTES("\x80\xff\x7f")); }

/* console_init must forget a CR seen before it. Without the reset, the LF typed after it
 * would be swallowed as the second half of a CRLF. */
static void init_resets_cr_state(void) {
    fake_uart_type(BYTES("\r"));
    CHECK(console_read_char() == '\n');
    console_init();
    check_read(BYTES("\n"), BYTES("\n"));
}

/* ---- Output: '\n' is written as "\r\n" ---- */

static void write_lf(void)          { console_write_char('\n'); check_written(BYTES("\r\n")); }
static void write_cr(void)          { console_write_char('\r'); check_written(BYTES("\r")); }
static void write_plain(void)       { console_write_char('a');  check_written(BYTES("a")); }
static void write_string(void)      { console_write_string("a\nb\n"); check_written(BYTES("a\r\nb\r\n")); }
static void write_empty_string(void){ console_write_string("");      check_written(BYTES("")); }
static void write_high_byte(void)   { console_write_char('\xff'); check_written(BYTES("\xff")); }

/* Writing never reads input. */
static void write_reads_nothing(void) {
    fake_uart_type(BYTES("z"));
    console_write_string("hi\n");
    CHECK(fake_uart_input_left() == 1);
}

static void setup(void) {
    fake_uart_reset();
    console_init();
}

#define T(fn) { #fn, fn }
static const struct check_test tests[] = {
    T(read_cr), T(read_crlf), T(read_lf), T(read_cr_cr), T(read_crlf_crlf), T(read_lf_cr),
    T(read_crlf_lf), T(read_crlf_lf_lf), T(read_text_crlf), T(read_cr_text_lf),
    T(read_nul), T(read_high_bytes), T(init_resets_cr_state),
    T(write_lf), T(write_cr), T(write_plain), T(write_string), T(write_empty_string),
    T(write_high_byte), T(write_reads_nothing),
};

int main(int argc, char **argv) {
    const char *suite = argc > 1 ? argv[1] : "unit console";
    return check_run(suite, tests, sizeof tests / sizeof tests[0], setup) == 0 ? 0 : 1;
}
