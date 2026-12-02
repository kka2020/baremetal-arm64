# Checked facts

These were checked by running the tools (Nov 2026, Ubuntu 24.04, QEMU 8.2.2, GCC 13 cross-compiler,
GDB 15.1), not recalled from memory. If the QEMU version changes, re-dump the device tree and
check again (`docs/SETUP.md` step 4).

## QEMU `virt` machine memory map (from `virt.dts`)

| Device | Device tree node | Address | Notes |
|---|---|---|---|
| RAM | `memory@40000000` | `0x40000000`, size `0x8000000` (128 MB) | The program must be linked into RAM |
| UART (PL011) | `pl011@9000000` | `0x09000000`, size `0x1000` | `interrupts = <0x00 0x01 0x04>`, i.e. SPI 1, level-triggered. Also the `stdout-path` |
| GIC distributor | `intc@8000000`, first `reg` entry | `0x08000000`, size `0x10000` | `compatible = "arm,cortex-a15-gic"`, which is **GICv2** |
| GIC CPU interface | `intc@8000000`, second `reg` entry | `0x08010000`, size `0x10000` | |
| Generic timer | `timer` | No MMIO, accessed through system registers | `interrupts` lists 4 PPIs: 13, 14, 11, 10 (secure physical, non-secure physical, virtual, hypervisor). Check which one you use in the ARM manual |
| Virtio-mmio | `virtio_mmio@a000000` and up | 32 slots from `0x0a000000`, each `0x200` | First slot: `interrupts = <0x00 0x10 0x01>`. Slots are empty unless a device is added on the QEMU command line |

Device tree interrupt numbers: the first cell is 0 for an SPI and 1 for a PPI. In the GIC's own
numbering, add 32 to SPI numbers and 16 to PPI numbers. Check this in the GIC specification.

## CPU state at start-up

- With `-machine virt -cpu cortex-a72 -kernel kernel.elf` (no firmware), QEMU starts the program at
  **EL1**, using `SP_EL1`. Checked in GDB: `cpsr = 0x400003c5`, so the mode bits are `0b0101`,
  which means EL1h.
- When given an ELF with `-kernel`, QEMU loads it at its linked addresses and jumps to its entry
  point. With a link address of `0x40080000`, GDB showed `pc = 0x40080000` at the first
  instruction.
- **Start of RAM is empty with an ELF `-kernel` boot** (checked Nov 2026, image linked at
  `0x40080000`): at the first instruction, `x/2wx 0x40000000` showed zeros (no device tree
  there) and `x0 = 0`. So under QEMU the `0x80000` offset isn't protecting anything; it's a
  convention borrowed from Linux's arm64 boot protocol.
- **Secondary cores (checked Nov 2026):** with `-smp 4 -kernel kernel.elf`, GDB showed four CPUs
  (`info threads`), all with `pc` at the entry point, but only CPU#0 was `running`. CPUs 1–3 were
  `halted` and never executed an instruction. (Probably QEMU keeps them powered off until a PSCI
  "CPU on" call, but that wasn't checked.) Without `-smp`, there is one core. The boot code should
  still park every core except core 0: other boot paths and real hardware can start them all.
- **`MPIDR_EL1` on core 0** read `0x80000000`: Aff0 (bits [7:0]) = 0, MT (bit 24) = 0, U (bit 30)
  = 0, and bit 31 = 1. Bit 31 is RES1 ("reserved, reads as 1"), so the raw value is never 0 and
  the core-number bits must be masked out before comparing.

## Toolchain and QEMU quirks

- **PL011 flag register (`UARTFR`, `0x09000018`)**, read in GDB (Dec 2026, QEMU 8.2.2):
  - idle, and straight after printing 13 characters: `0x90` (bit 7 TXFE + bit 4 RXFE). QEMU
    appears to send each character immediately, so TXFF never shows as set;
  - after one character arrives, with the FIFOs at their reset setting: `0xc0` (TXFE + bit 6
    RXFF). One character made the receive side "full", consistent with the FIFOs being disabled
    at reset (`UARTLCR_H`.FEN; check in the PL011 manual).
- **QEMU allowed an unaligned store with the MMU off.** `str x1, [x0]` with `x0 = buf + 1` simply
  completed (checked in GDB, Dec 2026). The architecture treats data accesses as Device memory
  while the MMU is off, and unaligned Device accesses should raise an alignment fault, so real
  hardware is likely to be stricter. (That's from the ARM manual's rules for "stage 1
  translation disabled"; check the section.) Keep loads and stores naturally aligned.
- **Reading `UARTDR` has side effects.** Reading it in GDB took the waiting character: the flags
  went back to `0x90`. And when the receive side is empty, QEMU's `UARTDR` reads as the **last
  character received** (`0x61` after typing `a`), or 0 if nothing has ever arrived. Don't `x` the
  data register in GDB unless you mean to take the character.

- With `-nographic`, the UART is connected to the terminal. **Quit with `Ctrl-A`, then `X`.**
- The GNU linker warns `kernel.elf has a LOAD segment with RWX permissions` for a single-segment
  bare-metal image. It's harmless here.
- QEMU's PL011 accepted writes to the data register without checking the flag register first.
  Real hardware won't, so Stage 1 must wait on the flag.
- **Ubuntu's GCC builds PIE by default** (`gcc -v` shows `--enable-default-pie`). PIE means
  position-independent executable. Linking a bare-metal image with only `-T linker.ld -nostdlib`
  pulled in dynamic-linking sections (`.interp`, `.dynamic`, `.got`, `.dynsym`), which make no
  sense without an OS. `-no-pie` or `-static` removed them (checked Nov 2026, GCC 13.3).
- **Orphan sections can end up before your boot code.** Sections the linker script doesn't
  mention (e.g. `.note.gnu.build-id`, `.eh_frame`) are placed wherever `ld` thinks best. With
  `-no-pie`, `.note.gnu.build-id` was put at `0x40080000` and `.text` moved to `0x40080028`, so
  the entry point moved too. Adding `-Wl,--build-id=none` put `.text` back at `0x40080000`.
  Always check with `objdump -h kernel.elf` that `.text` is first.
- **`.eh_frame` (stack-unwinding information) needs two flags to remove.** GCC 13 for AArch64 enables
  both `-fasynchronous-unwind-tables` and `-funwind-tables` by default. Only
  `-fno-asynchronous-unwind-tables -fno-unwind-tables` together stopped `.eh_frame` being emitted.
- **`*(.eh_frame*)` in a linker script breaks the link** with the unhelpful
  `final link failed: bad value`. The pattern also matches `.eh_frame_hdr`, a section the linker
  generates itself, which must not be merged into `.eh_frame`. `*(.eh_frame)` (exact) links.
- `gdb-multiarch` attached to QEMU's `-s` stub, stopped at the entry point, hit a breakpoint on
  `main` and stepped C lines correctly (with `-O0 -g`).
- **`finish` in `main` fails** with `"finish" not meaningful in the outermost frame`. GDB stops
  backtraces at `main` by default (`show backtrace past-main` is `off`). With it `on`, `bt` shows
  `_start` but then `Backtrace stopped: previous frame identical to this frame (corrupt stack?)`,
  because `start.S` has no unwind information (the stack isn't really corrupt), and `finish` still
  didn't stop. What works: `break _sleep` (or `tbreak *$x30`), then `continue`.
- GDB can't print system registers such as `$CurrentEL` or `$MPIDR_EL1` (they print `void`).
  Read the exception level from `$cpsr`, or `stepi` past an `mrs` and print its `x` register.
  `mrs x1, CurrentEL` gave `x1 = 0x4` (bits [3:2] = 1, i.e. EL1).

## Package names that worked (Ubuntu 24.04)

`make git gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu gdb-multiarch qemu-system-arm device-tree-compiler`

Tested on an x86-64 host. On an arm64 host (the Mac's container), `gcc-aarch64-linux-gnu` is the
native compiler and calls the plain `as` and `ld`, so **`binutils` must be installed too**.
Without it you get `cannot execute 'as'` (see `NOTES.md`, 2026-11-27). The Dockerfile installs it.

## Docker image (`Dockerfile`)

Checked on the Mac (M5, OrbStack, arm64 image) in Nov 2026:

- After adding `binutils`, the image compiles, assembles and links a test `.S` file.
- The image has the same versions as the manual setup: GCC 13.3.0, binutils 2.42, QEMU 8.2.2,
  GDB 15.1, dtc 1.7.0, Make 4.3, Git 2.43.0.
- The device tree dumped inside the image matches the memory map above (RAM, PL011, GIC, timer
  PPIs, 32 virtio-mmio slots).
- Under OrbStack, the bind-mounted `/work` shows as owned by UID 1000, the same as the container's
  `ubuntu` user. So Git's `safe.directory` setting isn't needed on the Mac. It's kept for other
  hosts, such as GitHub Actions.
- The image is about 2 GB on disk, mostly QEMU's recommended packages (GUI libraries and firmware).
- Dec 2026: the image also installs `gcc` (the native host compiler, GCC 13.3.0) and `python3`
  (3.12.3), for the tests in `tests/`. Without `gcc`, `gcc: command not found`: the cross-compiler
  package doesn't provide it. A test program built with `-fsanitize=address,undefined` ran.
  Python was already present as a `gdb-multiarch` dependency, but is now listed explicitly.
- `char` is **unsigned** by default in the arm64 image (`char c = -1; c < 0` is false), and
  `-fsigned-char` makes it signed. On x86-64 (e.g. GitHub Actions runners) the default is signed,
  so the host unit tests are built both ways.
