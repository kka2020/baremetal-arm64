/*
 * A minimal test harness, shared by every C test.
 *
 * Output matches the Python layers (tests/pylib/report.py):
 *
 *     PASS <suite>: <test>
 *     FAIL <suite>: <test>: <file>:<line>: <what failed>
 *     ---- <suite>: <passed>/<total> passed (ok|FAILED)
 *
 * The core (check.c) uses no libc beyond what a freestanding build has, and prints only
 * through check_out(), which a back end provides. check_host.c prints with stdio. A Stage 2
 * back end can print through the UART instead, so the same tests can also run on the target.
 */
#ifndef CHECK_H
#define CHECK_H

#include <stdbool.h>
#include <stddef.h>

struct check_test {
    const char *name;
    void (*fn)(void);
};

/* Run every test in order: setup() (may be NULL) before each, then the test.
 * Prints one PASS/FAIL line per test and a summary. Returns the number of failed tests. */
int check_run(const char *suite, const struct check_test *tests, size_t count,
              void (*setup)(void));

/* Record a failed check. The test carries on, but is reported as FAIL with the first failure. */
void check_fail(const char *file, int line, const char *what);

/* Compare two byte strings. On a mismatch, the failure message shows both with control
 * characters escaped (\r, \n, \xNN), so CR/LF mistakes are readable. */
bool check_bytes_eq(const char *file, int line, const char *what,
                    const void *got, size_t got_len, const void *expected, size_t expected_len);

/* Back end: write a NUL-terminated string to the test output. */
void check_out(const char *s);

#define CHECK(cond) \
    do { if (!(cond)) check_fail(__FILE__, __LINE__, #cond); } while (0)

#define CHECK_BYTES(got, got_len, expected, expected_len) \
    check_bytes_eq(__FILE__, __LINE__, #got, (got), (got_len), (expected), (expected_len))

#endif /* CHECK_H */
