# Writing context for a new Claude session

Give this file to a Claude session that is writing up this project for Kavin: the README, the
CV entry, cover-letter paragraphs, NOTES.md entries or commit messages. It covers who he is, what
the project is, how he writes, and the facts and stories to draw on.

Before writing anything, read `CLAUDE.md`, `docs/PLAN.md`, `NOTES.md` and `docs/FACTS.md`, and run
`git log`. The status below is a snapshot (Dec 2026); the repo is the source of truth.

---

## 1. Who the writing is for and by

- **Kavin**, an MEng Computing student at Imperial College London. Use **British spelling**
  (optimise, behaviour, initialise, colour).
- He's applying for low-level, driver and embedded roles. The first target is Apple's Framebuffer
  Driver (GCA) internship in London.
- Related background: **PintOS** (an x86 teaching kernel: MLFQ scheduler, system calls with
  user-pointer validation, demand-paged virtual memory, in a team of four), and a **C++20 limit
  order book** (allocation-free hot path, differential testing, ASan/UBSan in CI, a careful
  benchmark write-up in `RESULTS.md`). He's currently taking Advanced Computer Architecture.
- This project shows **the hardware layer**, which PintOS didn't cover: drivers written from
  hardware specifications, boot code, exceptions and interrupts. It has no scheduler and no
  context switching, on purpose.

## 2. The project

Bare-metal device drivers for 64-bit ARM (AArch64), in C and AArch64 assembly, with no OS and
no libraries. It runs on QEMU's `virt` machine. **It runs only on QEMU and has never been tested
on real hardware.** Always say so.

| Stage | Contents | Status (Dec 2026) |
|---|---|---|
| 0 | Docker toolchain with a pinned Ubuntu base, a dev container | Done on the Mac; Windows build postponed |
| Smoke test | `start.S`, `linker.ld`, `main.c`, `Makefile`: prints over the UART, GDB stops at `main` | Done |
| 1 | PL011 UART driver (polled), console with CR/LF handling, line editor, `.bss` clearing | Done |
| 2 | Exception vector table, crash reports (`ESR_EL1`, `FAR_EL1`, `ELR_EL1`), GICv2, generic timer, interrupt-driven UART with a ring buffer | Planned |
| 3 | virtio-rng driver: virtio-mmio discovery, virtqueues, memory barriers | Stretch goal |
| Deliverables | Boot-time self-tests in CI on GitHub Actions, a README write-up | README covers Stage 1; CI planned |

Code layout: `src/` (`start.S`, `linker.ld`, `main.c`, `uart.c/.h` for PL011 register access
only, `console.c/.h` for CR/LF handling and the line editor, built on `uart_putc`/`uart_getc`),
plus `tests/`, which has four layers (see `docs/TESTING.md`):

- image checks on the ELF;
- end-to-end serial tests under QEMU at `-O0` and `-O2`;
- GDB-scripted tests, e.g. memory markers around `.bss`;
- host unit tests for `console.c` against a fake UART, with ASan/UBSan, built with `char` both
  signed and unsigned.

A pre-commit hook runs the suite.

Key facts, all taken from QEMU's device tree (see `docs/FACTS.md`):

| Device | Address | Notes |
|---|---|---|
| PL011 UART | `0x09000000` | SPI 1, level-triggered |
| GIC distributor | `0x08000000` | GICv2 |
| GIC CPU interface | `0x08010000` | |
| virtio-mmio | 32 slots from `0x0a000000`, each `0x200` | |

**Which tense to use:**

- **The README and NOTES.md describe the repo as it is when they're written.** Only describe
  code that exists, and give planned stages as "planned" or "next".
- **The CV entry:** Kavin has decided that it describes the finished project, because he intends
  to finish every stage before his interviews. Section 5 has the agreed text. If the repo is
  linked from the CV, its README should still match the code.

## 3. How Kavin writes

The examples below are taken from his commit messages and NOTES.md. Much of the repo's prose was
drafted with help from Claude, so **if Kavin supplies a sample of his own writing (e.g. the
order book's `RESULTS.md`), match that over these notes.**

**Tone**
- Plain, precise and calm. He's an engineer explaining what happened, not selling it. No hype
  words ("robust", "cutting-edge", "seamless", "leveraged", "passionate").
- Honest about limits, and he says them directly: "QEMU is more forgiving than real hardware",
  "not tested on real hardware".
- First person in write-ups and bug stories ("I built the three-write test at `-O2` and read the
  disassembly"). No first person in CV bullets.

**Sentences**
- Short and direct. One idea per sentence. Use a full stop rather than chaining with semicolons
  or dashes.
- Define a term the first time it appears, briefly: "**dead-store elimination** keeps only the
  last write".
- Say *why*, not just *what*: "Reading `UARTDR` also *consumes* input, so the check would have
  stolen characters from `read_char` too."
- Concrete over abstract. Give the actual addresses, register names, instructions, GDB commands
  and values: "`x/1wx 0x09000000` returned `0x61` on every read".
- Code identifiers, registers, addresses, commands and file names go in backticks.
- Occasional bold for the key term or the surprising value, not for decoration.

**Structure**
- Bug stories follow **Symptom → How I found it → Cause → Fix → Lesson**. The lesson is a rule
  he'd apply next time, not a moral.
- A recurring theme, which he means: *correct output isn't proof*. Several bugs had no visible
  symptom and were caught by review, the disassembly, GDB markers or a second build
  configuration.
- Commit messages have a short subject ("Area: what changed"), then a bullet per file:
  `- file: what changed and why`. No AI attribution lines, ever.

**Phrases that sound like him**
- "none at run time, which is what made it dangerous"
- "Worked out from the flags, then confirmed by …"
- "Test a loop with zero iterations."
- "`volatile` only stops the *compiler* removing or merging accesses. It doesn't stop the *CPU*
  reordering them."

## 4. The bug stories (from NOTES.md, which has the full detail)

Use these for interviews, cover letters and other write-ups. **They don't go in the README**
(Kavin's decision, Dec 2026). Don't invent new ones, and don't embellish the ones there are.

1. **UART writes lost at `-O2`.** The register macro had no `volatile`, so dead-store
   elimination merged three writes into one `str`. Found in review and confirmed in `objdump`.
2. **Hang after any lower-case key.** `UARTFR` used the data register's offset. Every lower-case
   letter has bit 5 set, which is TXFF's position, so the code saw "transmit FIFO full" forever.
   Found with GDB `x/1wx` and a 400-dot test with input arriving.
3. **`.bss` clearing overran by 8 bytes when `.bss` was empty.** The loop stored before
   comparing. The first fix branched past the `cmp` and tested flags left over from reset
   (`cpsr` `0x3c5`). Caught by a GDB marker test.
4. **Line editor dropped bytes 0x80–0xff when `char` is signed.** Invisible on AArch64, where
   `char` is unsigned. Caught only by building the host unit tests with `-fsigned-char`.
5. **Boot-core mask left out Aff3.** An `lsr` by 8 instead of shifting the bits up by 32. Found
   by tracing register values through the instructions.
6. **Docker toolchain couldn't find `as` on arm64.** On an arm64 host, Ubuntu's
   `gcc-aarch64-linux-gnu` is the native compiler and runs the unprefixed binutils.

Stories 1–4 are the strongest for a driver role.

## 5. Agreed text

**CV entry** (choose 3–4 bullets to fit the space):

> **Bare-Metal ARM64 Device Drivers** (C, AArch64 assembly, QEMU, GDB, GitHub Actions)
> - Wrote device drivers from hardware specifications for a bare-metal AArch64 system on QEMU's
>   `virt` board, including a PL011 UART, GIC interrupt controller and ARM generic timer, with
>   no OS or libraries
> - Wrote the boot path from reset to C (boot-core selection, stack and `.bss` setup, custom
>   linker script) and an exception vector table that prints a crash report (`ESR_EL1`,
>   `FAR_EL1`, `ELR_EL1`) on faulting accesses
> - Built an interrupt-driven UART console with a ring buffer shared between interrupt and
>   normal context, and prevented races between them by masking interrupts around updates
> - Implemented a virtio-rng driver: device discovery across virtio-mmio slots, virtqueue
>   descriptor rings, and memory barriers to order device-visible memory accesses
> - Verified with boot-time self-tests and GDB-scripted tests, run in a reproducible Docker
>   toolchain on GitHub Actions; documented the register-level bugs found and fixed, such as
>   UART writes lost at `-O2` because a register pointer wasn't `volatile`

**README structure** (from `docs/PLAN.md`), written as a technical write-up in the spirit of the
order book's `RESULTS.md`:

1. What it is, and how to run it in two commands.
2. The memory map, citing QEMU's device tree as the source.
3. How boot works, from reset to `main`.
4. Design decisions: the UART/console split so the console can be tested on the host; masking
   interrupts around ring-buffer updates (only once Stage 2 exists). `volatile` for registers
   isn't a design decision, so it doesn't go here.
5. The test suite and what each layer catches.
6. Limitations: single core, QEMU `virt` only, not tested on real hardware, and QEMU is more
   forgiving than real hardware (e.g. it didn't fault on an unaligned store with the MMU off).

**Framing for display and GPU roles:** don't present this as display work. Present it as
writing drivers from specifications and debugging at the register level. Memory-mapped
registers, interrupts, descriptor rings shared with a device, and memory ordering are the same
skills a framebuffer driver needs.

## 6. Rules for the writing session

- **Don't invent anything.** That includes performance numbers, line counts, test counts, real
  hardware, users, or features that aren't in the repo or the plan. If a number would help,
  measure it or ask.
- Check device facts against `docs/FACTS.md` and code claims against `src/`.
- **Kavin must be able to defend every sentence in an interview.** If a claim needs knowledge
  he may not have yet, flag it for him rather than writing it in.
- Don't write project code (driver, boot or kernel). Kavin writes that himself.
- Keep it short. A reviewer should get the point from the first paragraph of the README and from
  each CV bullet on its own.
