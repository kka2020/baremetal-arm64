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
#include <stdint.h>
#include <stdlib.h>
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

/* Hex is always "0x" plus 16 lower-case digits, most significant first. */
static void write_hex_zero(void)     { console_write_hex(0); check_written(BYTES("0x0000000000000000")); }
static void write_hex_all_ones(void) { console_write_hex(UINT64_MAX); check_written(BYTES("0xffffffffffffffff")); }
/* Every digit once, so a wrong digit, order or 9/a boundary shows up. */
static void write_hex_every_digit(void) {
    console_write_hex(0x0123456789abcdef);
    check_written(BYTES("0x0123456789abcdef"));
}

/* Writing never reads input. */
static void write_reads_nothing(void) {
    fake_uart_type(BYTES("z"));
    console_write_string("hi\n");
    CHECK(fake_uart_input_left() == 1);
}

/* ---- Line editor: console_read_line (contract in src/console.h) ---- */

/*
 * Type input + '~', call console_read_line with a buffer of exactly buf_size bytes, and check:
 *   - the return value and the stored line (expected), and that buf[len] is the NUL;
 *   - the exact echo written to the UART;
 *   - the line consumed exactly its own input: the next console_read_char() is the '~'
 *     (so a CRLF Enter counted as one line end, and nothing after Enter was eaten).
 * The buffer is a heap allocation of exactly buf_size bytes, so a write past its end is an
 * ASan heap-buffer-overflow. It starts filled with 0xaa, so a missing NUL is visible.
 */
static void check_line(size_t buf_size, const char *input, size_t input_len,
                       const char *expected, size_t expected_len,
                       const char *echo, size_t echo_len) {
    char *buf = malloc(buf_size);
    memset(buf, 0xaa, buf_size);
    fake_uart_type(input, input_len);
    fake_uart_type("~", 1);

    size_t len = console_read_line(buf, buf_size);

    CHECK(len == expected_len);
    CHECK_BYTES(buf, len < buf_size ? len : buf_size, expected, expected_len);
    CHECK(len < buf_size && buf[len] == '\0');
    check_written(echo, echo_len);
    CHECK(console_read_char() == '~');
    CHECK(fake_uart_input_left() == 0);
    CHECK(!fake_uart_read_past_end());
    free(buf);
}

/* Most cases use a roomy buffer; the "full" cases use a small one. */
#define LINE(input, expected, echo) check_line(32, BYTES(input), BYTES(expected), BYTES(echo))

static void line_basic(void)         { LINE("abc\r",            "abc", "abc\r\n"); }
static void line_ends_with_lf(void)  { LINE("abc\n",            "abc", "abc\r\n"); }
static void line_crlf_is_one_enter(void) { LINE("abc\r\n",      "abc", "abc\r\n"); }
static void line_empty(void)         { LINE("\r",               "",    "\r\n"); }

static void backspace_del(void)      { LINE("abx\x7f" "c\r",    "abc", "abx\b \bc\r\n"); }
static void backspace_bs(void)       { LINE("abx\x08" "c\r",    "abc", "abx\b \bc\r\n"); }
static void backspace_on_empty_line(void) { LINE("\x7f\x08" "ab\r", "ab", "ab\r\n"); }
static void backspace_past_start(void) {
    LINE("ab\x7f\x7f\x7f" "c\r", "c", "ab\b \b\b \bc\r\n");
}

/* Control characters below 0x20 (Tab, Escape, Ctrl-C, NUL) are neither stored nor echoed. */
static void control_chars_ignored(void) { LINE("a\tb\x1b\x03\0c\r", "abc", "abc\r\n"); }
/* Documented limitation: an arrow key's ESC is dropped, but "[A" is ordinary text. */
static void arrow_key_leaves_text(void) { LINE("\x1b[A\r",       "[A",  "[A\r\n"); }
/* Bytes >= 0x80 are not control characters, so they are stored. With a signed char they are
 * negative, so a plain `ch < 0x20` check would wrongly drop them (caught by the signed build). */
static void high_bytes_stored(void)  { LINE("\xe9\xff\r",       "\xe9\xff", "\xe9\xff\r\n"); }

/* A 4-byte buffer holds 3 characters. Extra ones are ignored: not stored, not echoed. */
static void full_buffer_ignores_extra(void) {
    check_line(4, BYTES("abcdef\r"), BYTES("abc"), BYTES("abc\r\n"));
}
static void full_buffer_exact_fit(void) {
    check_line(4, BYTES("abc\r"), BYTES("abc"), BYTES("abc\r\n"));
}
/* Backspace still works once full, and frees a slot for the next character. */
static void full_buffer_backspace_then_type(void) {
    check_line(4, BYTES("abcd\x7f" "e\r"), BYTES("abe"), BYTES("abc\b \be\r\n"));
}
/* buf_size 1 has room only for the NUL: every character is ignored. */
static void buffer_of_one(void) {
    check_line(1, BYTES("ab\r"), BYTES(""), BYTES("\r\n"));
}

/* Two lines in a row: the second call starts with an empty line. */
static void two_lines(void) {
    char buf[16];
    fake_uart_type(BYTES("one\rtwo\r\n"));
    CHECK(console_read_line(buf, sizeof buf) == 3);
    CHECK_BYTES(buf, 4, "one", 4);
    CHECK(console_read_line(buf, sizeof buf) == 3);
    CHECK_BYTES(buf, 4, "two", 4);
    check_written(BYTES("one\r\ntwo\r\n"));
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
    T(write_high_byte), T(write_hex_zero), T(write_hex_all_ones), T(write_hex_every_digit),
    T(write_reads_nothing),
    T(line_basic), T(line_ends_with_lf), T(line_crlf_is_one_enter), T(line_empty),
    T(backspace_del), T(backspace_bs), T(backspace_on_empty_line), T(backspace_past_start),
    T(control_chars_ignored), T(arrow_key_leaves_text), T(high_bytes_stored),
    T(full_buffer_ignores_extra), T(full_buffer_exact_fit), T(full_buffer_backspace_then_type),
    T(buffer_of_one), T(two_lines),
};

int main(int argc, char **argv) {
    const char *suite = argc > 1 ? argv[1] : "unit console";
    return check_run(suite, tests, sizeof tests / sizeof tests[0], setup) == 0 ? 0 : 1;
}
