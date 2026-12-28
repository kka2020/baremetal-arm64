/*
 * Fixture "main" files for the .bss clearing tests. Each kernel is src/start.S + src/vector.S +
 * src/linker.ld from the repo root, plus this file compiled with one of the FIXTURE_* macros:
 *
 *   FIXTURE_EMPTY: no zero-initialised globals, so .bss is empty (bss_start == bss_end).
 *   FIXTURE_ODD:   3 bytes of .bss, so the size isn't a multiple of the 8-byte store.
 *   FIXTURE_BIG:   100 bytes of .bss, so the loop runs many times.
 *
 * main only has to exist: the test stops at it and inspects memory. The globals are read so
 * the compiler keeps them.
 */

/* vector.S calls this on an unexpected exception. The real one (src/exceptions.c) prints through
 * the console, which these kernels leave out. This one just returns, and vector.S then sleeps. */
void handle_unexpected_exception(void) {}

#if defined(FIXTURE_ODD)
char a, b, c;
int main(void) { return a + b + c; }
#elif defined(FIXTURE_BIG)
char big[100];
int main(void) { return big[0] + big[99]; }
#else
int main(void) { return 0; }
#endif
