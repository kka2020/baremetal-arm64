# Makefiles: a crash course

Just enough GNU Make to write this project's `Makefile`, starting from zero. The examples use a
made-up project (`boot.S`, `foo.c`, `layout.ld` → `prog.elf`) on purpose: they show the syntax,
not the answer.

Every behaviour described here was checked with the Docker image's GNU Make 4.3 in Dec 2026,
using throwaway files. The full reference is the GNU Make manual:
https://www.gnu.org/software/make/manual/

## 0. What `make` is for

`make` runs commands to build files, and **only reruns what's out of date**. You describe:
- **what** each file is built from;
- **how** to build it.

`make` then works out the order and skips anything already up to date. It decides what's out of
date by comparing **file modification times**: if a file is older than anything it's built from,
it gets rebuilt.

Run it as `make` (build the default target) or `make <target>` (e.g. `make run`). It reads the
file called `Makefile` in the current folder.

## 1. Rules: the one idea everything else builds on

```make
target: prerequisites
<TAB>recipe line 1
<TAB>recipe line 2
```

- **Target:** the file to build (or the name of a task, see section 6).
- **Prerequisites:** the files it's built from. If any is newer than the target, or the target
  doesn't exist, the recipe runs. `make` first builds any prerequisite that is itself a target.
- **Recipe:** shell commands. **Each line starts with a real tab character.**

With spaces instead of a tab, `make` stops:

```
Spaces.mk:9: *** missing separator.  Stop.
```

The number is the line to fix. To check for real tabs, run `cat -A Makefile` inside the
container: tabs show as `^I`.

**The first rule in the file is the default.** Plain `make` builds it, so put the rule for the
`.elf` first.

## 2. Watching it decide what to rebuild

With a rule saying `prog.elf` depends on `boot.o foo.o layout.ld`:

| What was done | What `make` ran |
|---|---|
| First `make` | Compiled `boot.S` and `foo.c`, then linked |
| `make` again, nothing changed | Nothing: `make: 'prog.elf' is up to date.` |
| Edited `foo.c` | Recompiled **only** `foo.c`, then linked |
| Edited `layout.ld` | **Only** the link step |

The last row is why the linker script belongs in the prerequisites. Without it, changing the
linker script wouldn't trigger a relink, and you'd be debugging an old `.elf` without realising.

## 3. Variables

```make
CC = aarch64-linux-gnu-gcc
CFLAGS = -ffreestanding -O0

foo.o: foo.c
	$(CC) $(CFLAGS) -c foo.c -o foo.o
```

- Define with `NAME = value`, and use with `$(NAME)`.
- Variables keep flags in one place: change `-O0` to `-O2` once instead of on every line.
- **Conventional names** (other people, and `make` itself, expect these):
  - `CC`: the C compiler;
  - `CFLAGS`: compile flags;
  - `LDFLAGS`: link flags.

  A variable for the QEMU command keeps `run` and `debug` in step.
- **`=` vs `:=`:** `=` is expanded when the variable is *used*, `:=` when it is *defined*.

  ```make
  A = one
  B = $(A)       # B = two   (looks up A when B is used, after A changed)
  C := $(A)      # C = one   (copied A's value at this line)
  A = two
  ```

  For a simple Makefile, either works. Just know they differ.

## 4. Automatic variables

Inside a recipe, `make` provides these, so you don't repeat file names:

| Variable | Means | In the test |
|---|---|---|
| `$@` | The target | `prog.elf` |
| `$<` | The **first** prerequisite | `boot.o` |
| `$^` | **All** prerequisites | `boot.o foo.o layout.ld` |

**Trap:** `$^` includes the linker script. If a link recipe uses `$^` for its inputs *and* passes
`-T layout.ld`, the linker gets the script twice: once as `-T`, and once as an input file.
Either list the `.o` files explicitly, or use `$(filter %.o,$^)`, which keeps only the `.o` names.

## 5. Pattern rules: one rule for many files

```make
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@
```

`%` matches any name, so the first rule means "to build `X.o`, compile `X.c`". `make` picked the
`.S` rule for `boot.o` and the `.c` rule for `foo.o` automatically.

Using `gcc` (`$(CC)`) for `.S` files, not `as`, means the C preprocessor runs, so `#define`s in
assembly keep working.

## 6. Phony targets: names for tasks, not files

`run`, `debug` and `clean` don't produce files with those names. They're named tasks. Tell
`make` so:

```make
.PHONY: run debug clean
```

**Why it matters:** with an empty file called `clean` in the folder and no `.PHONY`, `make clean`
said `make: 'clean' is up to date.` and **did nothing**, because the "target file" existed and
had no prerequisites. With `.PHONY`, the recipe ran.

A phony target can still have prerequisites. `run: prog.elf` means "build `prog.elf` if needed,
then run", so `make run` after an edit rebuilds first.

## 7. Small things you'll use

- **Comments:** start with `#`.
- **`@` at the start of a recipe line** stops `make` printing the command before running it. Use it
  for `echo` lines. Don't use it for compile lines, because seeing the exact command helps when
  something fails.
- **`make -n`:** a dry run. It prints what *would* run without running it. Use it to check a new
  rule.
- **`make -B`:** rebuild everything, ignoring times. Use it when you suspect something is stale.
- **Long lines:** end a line with `\` to continue it on the next. In a recipe, each continuation
  line still starts with a tab.
- **`clean`:** usually `rm -f` followed by the generated files. Use `-f` so it doesn't complain when
  they don't exist. **List only files the Makefile creates**, never a wildcard that could match
  your sources.

## 8. Running it

`make` runs inside the container, from `/work` (`docs/SETUP.md`):

```bash
make          # build
make run      # build if needed, then run QEMU (quit: Ctrl-A, then X)
make debug    # same, but paused, waiting for GDB on port 1234
make clean    # remove build output
```

The `LOAD segment with RWX permissions` linker warning appears on every link here, and is
harmless (`docs/FACTS.md`).

## Applying it to the `Makefile`

`docs/SETUP.md` step 5 lists what the `Makefile` must do. As questions:

1. **Variables:** what goes in `CC`, `CFLAGS` and `LDFLAGS`? The flags are:
   - `-ffreestanding -nostdlib -nostartfiles -mgeneral-regs-only -g -O0`;
   - `-fno-asynchronous-unwind-tables -fno-unwind-tables`;
   - `-Wall -Wextra -Wwrite-strings`;
   - `-T linker.ld -no-pie -Wl,--build-id=none`.

   Which are for compiling and which for linking? `-T`, `-no-pie` and `-Wl,...` are link flags.
   Look up the others if unsure.
2. **The default rule:** which files does `kernel.elf` depend on? Don't forget `linker.ld`, and
   watch out for `$^` (section 4).
3. **Compiling:** two pattern rules, one for `.c` and one for `.S`.
4. **`run` and `debug`:** what prerequisite do they need? The only difference between their QEMU
   commands is `-s -S`. How do you avoid writing the QEMU command twice?
5. **`clean`:** which exact files does the build create?
6. **`.PHONY`:** which targets?

**Done when:** `make` builds `kernel.elf`, a second `make` says it's up to date, `make run` prints
the message, and `make debug` plus GDB stops at `main`.
