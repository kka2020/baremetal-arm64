/*
 * Harness core: runs tests, records failures and formats output. No libc calls, so it can
 * be built freestanding for the target later; all printing goes through check_out().
 */
#include "check.h"

/* The first failure message of the test that is running ("" if it has passed so far). */
static char first_failure[600];
static bool current_failed;

/* Append s to buf (capacity cap), keeping it NUL-terminated and never overflowing. */
static void append(char *buf, size_t cap, const char *s) {
    size_t n = 0;
    while (n < cap - 1 && buf[n] != '\0') {
        n++;
    }
    while (n < cap - 1 && *s != '\0') {
        buf[n++] = *s++;
    }
    buf[n] = '\0';
}

static void append_uint(char *buf, size_t cap, unsigned long v) {
    char digits[24];
    size_t i = sizeof digits - 1;
    digits[i] = '\0';
    do {
        digits[--i] = (char) ('0' + v % 10);
        v /= 10;
    } while (v != 0);
    append(buf, cap, &digits[i]);
}

/* Append bytes with control characters escaped, e.g. "a\r\n\xff". */
static void append_escaped(char *buf, size_t cap, const unsigned char *p, size_t len) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        char tmp[5] = {0};
        unsigned char b = p[i];
        if (b == '\r') {
            tmp[0] = '\\'; tmp[1] = 'r';
        } else if (b == '\n') {
            tmp[0] = '\\'; tmp[1] = 'n';
        } else if (b == '\b') {
            tmp[0] = '\\'; tmp[1] = 'b';
        } else if (b == '\\') {
            tmp[0] = '\\'; tmp[1] = '\\';
        } else if (b >= 0x20 && b < 0x7f) {
            tmp[0] = (char) b;
        } else {
            tmp[0] = '\\'; tmp[1] = 'x'; tmp[2] = hex[b >> 4]; tmp[3] = hex[b & 0xf];
        }
        append(buf, cap, tmp);
    }
}

static void begin_failure(const char *file, int line) {
    current_failed = true;
    first_failure[0] = '\0';
    append(first_failure, sizeof first_failure, file);
    append(first_failure, sizeof first_failure, ":");
    append_uint(first_failure, sizeof first_failure, (unsigned long) line);
    append(first_failure, sizeof first_failure, ": ");
}

void check_fail(const char *file, int line, const char *what) {
    if (current_failed) {
        return;   /* report only the first failure; later ones are often consequences */
    }
    begin_failure(file, line);
    append(first_failure, sizeof first_failure, what);
}

bool check_bytes_eq(const char *file, int line, const char *what,
                    const void *got, size_t got_len, const void *expected, size_t expected_len) {
    const unsigned char *g = got;
    const unsigned char *e = expected;
    bool same = got_len == expected_len;
    for (size_t i = 0; same && i < got_len; i++) {
        same = g[i] == e[i];
    }
    if (same || current_failed) {
        return same;
    }
    begin_failure(file, line);
    append(first_failure, sizeof first_failure, what);
    append(first_failure, sizeof first_failure, ": expected '");
    append_escaped(first_failure, sizeof first_failure, e, expected_len);
    append(first_failure, sizeof first_failure, "', got '");
    append_escaped(first_failure, sizeof first_failure, g, got_len);
    append(first_failure, sizeof first_failure, "'");
    return false;
}

int check_run(const char *suite, const struct check_test *tests, size_t count,
              void (*setup)(void)) {
    size_t failed = 0;
    for (size_t i = 0; i < count; i++) {
        current_failed = false;
        first_failure[0] = '\0';
        if (setup != NULL) {
            setup();
        }
        tests[i].fn();

        check_out(current_failed ? "FAIL " : "PASS ");
        check_out(suite);
        check_out(": ");
        check_out(tests[i].name);
        if (current_failed) {
            failed++;
            check_out(": ");
            check_out(first_failure);
        }
        check_out("\n");
    }

    char summary[160] = "---- ";
    append(summary, sizeof summary, suite);
    append(summary, sizeof summary, ": ");
    append_uint(summary, sizeof summary, (unsigned long) (count - failed));
    append(summary, sizeof summary, "/");
    append_uint(summary, sizeof summary, (unsigned long) count);
    append(summary, sizeof summary, failed == 0 ? " passed (ok)\n" : " passed (FAILED)\n");
    check_out(summary);
    return (int) failed;
}
