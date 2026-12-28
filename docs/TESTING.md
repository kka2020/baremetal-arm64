# Testing

The test suite runs at every commit (through a pre-commit hook) and checks the kernel at both
`-O0` and `-O2`. Two of the project's early bugs (a missing `volatile`, and the dead-store
elimination it allowed) only showed at `-O2`.

## Running it

| From | Command |
|---|---|
| Inside the container | `make -C tests` |
| The Mac (or WSL2), in the repo | `docker run --rm -v "$PWD":/work baremetal-arm64 make -C tests` |

It prints one `PASS`/`FAIL` line per check, a summary per suite, and `==== ALL TESTS PASSED` or
`==== SOME TESTS FAILED`. The exit status is non-zero on any failure. The whole suite takes a few
seconds when everything passes. A hung driver costs 5 s per end-to-end case, because each one
times out and is reported as FAIL instead of hanging.

**Pre-commit hook.** Enable it once per clone:

```bash
git config core.hooksPath .githooks
```

From then on, `git commit` runs the suite on **the staged files only**. It copies them out with
`git checkout-index`, so unstaged edits can't affect the result. A failure blocks the commit and
prints the failing checks. The full log is in `tests/build/precommit.log`. To skip it once (for
example, to commit work in progress on purpose): `git commit --no-verify`.

## The layers, and what each one catches

Each layer catches bugs the others can't. The examples are real bugs from `NOTES.md`. Each layer
was checked by putting the bug back in a scratch copy and confirming the test fails.

| Layer | Files | How it works | Catches |
|---|---|---|---|
| **Image checks** | `tests/image/check_image.py` | Reads `kernel.elf` with `readelf`/`nm`. Entry point = `_start` = `0x40080000`; `.text` first; no unexpected loaded sections; `bss_start`/`bss_end` 8-aligned and matching `.bss`; `stack_top` 16-aligned, above `.bss`, inside RAM | Layout bugs that QEMU doesn't care about. Removing `ALIGN(8)` from `.bss` → `bss_start is 8-byte aligned` fails |
| **GDB tests** | `tests/gdb/bss_clear.py`, `bss_fixtures.c` | Builds `start.S` + `vector.S` + `linker.ld` with tiny fixture `main`s (empty, 3-byte and 100-byte `.bss`). Starts QEMU paused, plants markers in memory with GDB **before `_start` runs**, runs to `main`, then checks that `.bss` is zero and that the 16 bytes after `bss_end` are untouched | Boot-code bugs with no visible output. QEMU's RAM starts zeroed, so a check inside the kernel would pass even with no clearing loop at all. The store-before-compare loop and the jump-to-`b.lo` version both zero 8 bytes past `bss_end` → caught |
| **End-to-end serial** | `tests/e2e/serial.py`, `console_cases.txt` | Boots the real kernel (one fresh QEMU per case), waits for the banner (`main`'s prompt), types the input plus a sentinel byte (`~`), and reads until the sentinel echoes back. Compares the exact bytes. Cases are prompt-level: a line typed, echoed by the line editor, echoed back by `main`, then the prompt again; plus Backspace, CRLF, a line longer than `main`'s buffer, and a 200-line burst | Driver and integration bugs. Checked against the earlier echo-loop `main`: the `\r\n\n` lost-newline bug; `UARTFR` at the wrong offset (every case times out); `volatile` dropped (at `-O2` the banner lost its `\r`). The byte-level rules are now tested in detail by the unit tests |
| **Host unit tests** | `tests/unit/test_console.c`, `tests/harness/`, `tests/fakes/` | `src/console.c` compiled with the container's own `gcc` and linked against `fake_uart.c` instead of `src/uart.c` (the link-time seam). Built with ASan + UBSan, at `-O0` and `-O2`, with `char` both signed and unsigned. Reads use the same `~` sentinel as the end-to-end tests, and the fake UART flags any read past the typed input | Logic bugs, out-of-bounds accesses and `char`-signedness bugs. The lost-newline bug fails `read_crlf_lf`; a `console_init` that doesn't reset fails `init_resets_cr_state`; reading past a string's NUL is an ASan `global-buffer-overflow` |

### Why the sentinel instead of a delay

Waiting a fixed time and then reading would be slow and still flaky. Reading exactly as many
bytes as expected would miss *extra* output (a doubled newline). The sentinel is typed last, so
when it comes back, everything typed before it has been echoed, and any extra bytes are caught in
the comparison. Input can be written all at once, because QEMU holds input back while the
guest's receive register is full: the burst test checks that no byte is lost.

**Honest limitation:** that's QEMU being forgiving. A real PL011 with its FIFO disabled would
overrun at full speed, because a polling loop can't keep up. Stage 2's interrupt-driven UART is
the fix.

### What isn't tested yet, and why

- **Secondary cores parking in `_sleep`.** Under `-kernel`, QEMU keeps cores 1–3 powered off
  (`docs/FACTS.md`), so they never run `_start`, and the `MPIDR_EL1` check can't be exercised.
  It's covered by code review only.
- **Real hardware.** Everything runs on QEMU, which forgives unaligned accesses and UART overruns.

## Adding tests

- **New logic in `src/console.c`:** add a test function to `tests/unit/test_console.c` and list it
  in the `tests[]` table. Use `check_read()` for input cases and `check_written()` for output.
  A new pure-logic file (e.g. a ring buffer) gets its own `tests/unit/test_<name>.c` and a rule
  in `tests/Makefile` like the `test_console_*` ones.
- **The C harness** (`tests/harness/check.h`) prints the same `PASS`/`FAIL`/`----` lines as the
  Python layers. Its core uses no libc, and all output goes through `check_out()`, so in Stage 2
  the same tests can be built into a self-test kernel with a UART back end.
- **A new console behaviour seen end to end:** add a line to `tests/e2e/console_cases.txt`
  (`name | typed | expected`, with `\r`, `\n` and `\xNN` escapes). If the banner changes, update
  the `banner =` line.
- **New source files** need no test changes. `tests/Makefile` builds each level with the project's
  own `Makefile` (`make OUT=tests/build/O0 OPT=-O0`), so a file added to `NAMES` there is built
  for the tests too.
- **Planned for Stage 2:**
  - host unit tests for the ring buffer (empty, full, wrap-around) and ESR decoding;
  - a `-DSELFTEST` kernel build that prints `PASS`/`FAIL` lines from inside the kernel (timer
    interrupts arrive), with the same output format as these suites;
  - a separate boot whose expected output is a crash report (a deliberate bad access → EC
    `0x25`).

  How a self-test kernel should exit QEMU with a status (semihosting `SYS_EXIT`, or PSCI
  `SYSTEM_OFF`) is **not verified yet**.
- **CI** (deliverable 2): GitHub Actions runs the same `make -C tests` in the same image.
