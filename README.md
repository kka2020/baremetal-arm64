# Bare-metal ARM64 device drivers

Device drivers and boot code for 64-bit ARM (AArch64), written in C and AArch64 assembly with no
operating system and no libraries. It runs on QEMU's `virt` machine. **It has only been run on
QEMU, never on real hardware.**

So far it boots from reset to C, drives the PL011 UART by polling its registers, and runs a small
console that reads a line with basic editing and echoes it back. Every commit is checked by a
test suite that runs on the host, inside QEMU and under GDB.

| Stage | What it adds | Status |
|---|---|---|
| 1 | Boot code, linker script, PL011 UART driver, console with a line editor | Done |
| 2 | Exception vector table and crash reports, GIC, generic timer, interrupt-driven UART | Planned |
| 3 | virtio-rng driver | Stretch goal |

## Running it

Everything runs in a Docker image with a pinned toolchain, so the only requirement is Docker.

```bash
docker build -t baremetal-arm64 .
docker run --rm -it -v "$PWD":/work baremetal-arm64 make run
```

You get a prompt. Type a line and press Enter, and it's echoed back. Quit QEMU with `Ctrl-A`,
then `X`.

Other targets: `make test` runs the test suite, and `make debug` plus `make gdb` (in a second
shell) stops in GDB at the first instruction. `docs/SETUP.md` has the details.

## Memory map

Taken from QEMU's own device tree (`qemu-system-aarch64 -machine virt,dumpdtb=virt.dtb`, decoded
with `dtc`), not from memory. `docs/FACTS.md` records how each value was checked.

| Region | Address | Used for |
|---|---|---|
| PL011 UART | `0x09000000` (4 KB) | Console input and output |
| GICv2 distributor | `0x08000000` | Stage 2 |
| GICv2 CPU interface | `0x08010000` | Stage 2 |
| virtio-mmio | 32 slots from `0x0a000000`, `0x200` each | Stage 3 |
| RAM | `0x40000000` (128 MB) | The kernel is linked at `0x40080000` |

## How boot works

QEMU loads `kernel.elf` at its linked address and jumps to its entry point, `_start`, with no
firmware in between. The CPU starts at **EL1** (the exception level an OS kernel runs at), with
interrupts masked and the MMU off. From there:

1. **Only one core continues.** `_start` reads `MPIDR_EL1` and keeps its four affinity fields
   (Aff0–Aff3, mask `0xff00ffffff`). The other bits are dropped because bit 31 always reads as 1.
   If any affinity field is non-zero, this isn't the boot core, and it sleeps in a `wfe` loop.
   (Under QEMU's `-kernel` boot the other cores never start, but real boot paths can start them
   all.)
2. **A stack.** `sp` is set to `stack_top`, which `linker.ld` places 16 KB above `.bss`,
   16-byte aligned as the calling convention requires.
3. **`.bss` is zeroed.** C assumes global variables without an initial value start at zero, and
   nothing else guarantees that on bare metal. The loop stores 8 bytes at a time between
   `bss_start` and `bss_end`. The linker script aligns both to 8, and the loop checks before the
   first store, so an empty `.bss` is never written.
4. **`main` is called.** If it ever returns, the core falls through into the same `wfe` loop.

`linker.ld` puts the boot code (`.text.boot`) first at `0x40080000`, followed by the rest of the
code, read-only data, data, `.bss` and the stack.

## Design decisions

- **The driver and the console are separate layers.** `uart.c` only knows the PL011's registers:
  it waits on the flag register (`UARTFR`) before each write and read, and moves single bytes.
  `console.c` holds the terminal rules: CR, LF and CRLF all read as one line end, `\n` is written
  as `\r\n`, and the line editor. It calls only `uart_putc` and `uart_getc`. This is the same
  split as a Unix serial driver and its line discipline. It also means the console can be unit
  tested on the host, with a fake UART linked in place of the real one.
- **The line editor can't overflow, so it has no error case.** Once the buffer is full, further
  characters are ignored and not echoed, but Backspace and Enter still work. The user sees exactly
  what was stored.
- **Bytes are compared as unsigned.** Whether plain `char` is signed depends on the platform. It's
  unsigned on AArch64 and signed on x86-64, so checks like "below `0x20`" convert to `uint8_t`
  first.

## Testing

`make test` runs four layers, each at `-O0` and `-O2`. A pre-commit hook runs the suite on the
staged files and blocks the commit if anything fails. `docs/TESTING.md` has the details.

| Layer | What it checks |
|---|---|
| Host unit tests | `console.c` against a fake UART, with AddressSanitizer and UndefinedBehaviorSanitizer, built with `char` both signed and unsigned |
| Image checks | The linked ELF: the entry point, section order, no stray sections, and the alignment of `.bss` and the stack |
| GDB tests | The `.bss` loop. GDB plants marker bytes before `_start` runs, and checks that `.bss` was zeroed and nothing after it was touched |
| End to end | Boots the real kernel in QEMU, types into the UART and compares the exact bytes that come back |

Each test was checked by putting the bug it targets back into a copy of the code and confirming
that the test fails.

## Limitations

- **QEMU only.** Nothing has been run on real hardware.
- **QEMU is more forgiving than real hardware.** For example, an unaligned 8-byte store with the
  MMU off completed normally under QEMU, where the architecture says it should fault.
- **Single core.** The other cores are parked and never used.
- **Polled UART.** The receive FIFO is off, and the CPU waits in a loop for each byte. On real
  hardware, input arriving faster than it's read would probably be lost. QEMU holds input back
  instead. Stage 2's interrupt-driven UART is the fix.
- **A minimal console.** No arrow keys, history or commands yet.
