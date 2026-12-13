# Test suite. Run with `make test` from the repo root (or `make -C tests`), inside the Docker
# image. See docs/TESTING.md.
#
# Each optimisation level is built by the project's own Makefile, run in the repo root with its
# build directory redirected: `make OUT=tests/build/O0 OPT=-O0`. So the tests check exactly what
# `make` produces, and the project's own build/ is never touched. The project Makefile decides
# what is out of date (including header changes, via its .d files), so it is always invoked.

ROOT    := ..
OPTS    := O0 O2
PY      := python3 -B
KERNELS := $(OPTS:%=build/%/kernel.elf)

# The tests need the ARM toolchain, QEMU, GDB, the host gcc and Python from the Docker image.
# Run on the Mac itself, the first missing tool would otherwise surface as a Python traceback.
TOOLS   := aarch64-linux-gnu-gcc aarch64-linux-gnu-readelf qemu-system-aarch64 gdb-multiarch gcc python3
MISSING := $(strip $(foreach t,$(TOOLS),$(if $(shell command -v $(t)),,$(t))))
ifneq ($(filter-out clean,$(or $(MAKECMDGOALS),all)),)
ifneq ($(MISSING),)
$(error Missing $(MISSING). Run the tests inside the Docker image: docker run --rm -v "$$PWD":/work baremetal-arm64 make test)
endif
endif

# Host unit tests: pure logic from src/ linked against fakes, built with the container's own gcc.
# - ASan/UBSan catch out-of-bounds accesses and undefined behaviour (and abort, so they FAIL);
# - each level is built with char signed AND unsigned: AArch64 makes char unsigned, x86-64
#   (e.g. CI runners) makes it signed, and the code must be right on both.
HOSTCC      := gcc
HOST_CFLAGS := -std=c11 -Wall -Wextra -Werror -Wstrict-prototypes -g \
               -fsanitize=address,undefined -fno-sanitize-recover=all \
               -Iharness -Ifakes -I$(ROOT)/src
UNIT_SRCS   := unit/test_console.c harness/check.c harness/check_host.c fakes/fake_uart.c \
               $(ROOT)/src/console.c
UNIT_DEPS   := $(UNIT_SRCS) $(wildcard harness/*.h fakes/*.h $(ROOT)/src/*.h)
CHARS       := signed unsigned
UNITS       := $(foreach o,$(OPTS),$(foreach c,$(CHARS),build/$(o)/test_console_$(c)))

.PHONY: all kernels units clean FORCE

all: kernels units
	@fail=0; \
	for o in $(OPTS); do \
	    for c in $(CHARS); do \
	        build/$$o/test_console_$$c "unit $$o $$c-char" || fail=1; \
	    done; \
	    $(PY) image/check_image.py build/$$o/kernel.elf $$o || fail=1; \
	    $(PY) gdb/bss_clear.py $$o build/$$o/gdb || fail=1; \
	    $(PY) e2e/serial.py build/$$o/kernel.elf e2e/console_cases.txt $$o || fail=1; \
	done; \
	if [ $$fail -eq 0 ]; then echo "==== ALL TESTS PASSED"; else echo "==== SOME TESTS FAILED"; fi; \
	exit $$fail

kernels: $(KERNELS)

units: $(UNITS)

build/%/test_console_signed: $(UNIT_DEPS)
	@mkdir -p $(@D)
	$(HOSTCC) $(HOST_CFLAGS) -$* -fsigned-char $(UNIT_SRCS) -o $@

build/%/test_console_unsigned: $(UNIT_DEPS)
	@mkdir -p $(@D)
	$(HOSTCC) $(HOST_CFLAGS) -$* -funsigned-char $(UNIT_SRCS) -o $@

# FORCE: always hand over to the project Makefile, which knows the real dependencies. Its output
# is kept quiet (the RWX linker warning is expected) and shown only if the build fails.
build/%/kernel.elf: FORCE
	@mkdir -p build/$*
	@echo "build -$*"
	@$(MAKE) -C $(ROOT) OUT=tests/build/$* OPT=-$* tests/build/$*/kernel.elf > build/$*/build.log 2>&1 \
	    || { cat build/$*/build.log; exit 1; }

FORCE:

clean:
	rm -rf build
