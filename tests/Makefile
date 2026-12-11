# Test suite. Run from the repo root with `make -C tests` (or `make test`, once the top-level
# Makefile forwards to it), inside the Docker image. See docs/TESTING.md.
#
# Each optimisation level gets its own build directory: the project's sources and Makefile are
# copied there and built with the project's own Makefile, so the tests check exactly what
# `make` produces, without touching the build output in the repo root.

ROOT   := ..
OPTS   := O0 O2
PY     := python3 -B
# The project files a kernel build needs. Copied, not referenced, so each level builds separately.
SRCS   := $(wildcard $(ROOT)/*.c $(ROOT)/*.S $(ROOT)/*.h) $(ROOT)/linker.ld $(ROOT)/Makefile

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

.PHONY: all kernels clean

all: kernels
	@fail=0; \
	for o in $(OPTS); do \
	    $(PY) image/check_image.py build/$$o/kernel.elf $$o || fail=1; \
	    $(PY) gdb/bss_clear.py $$o build/$$o/gdb || fail=1; \
	    $(PY) e2e/serial.py build/$$o/kernel.elf e2e/console_cases.txt $$o || fail=1; \
	done; \
	if [ $$fail -eq 0 ]; then echo "==== ALL TESTS PASSED"; else echo "==== SOME TESTS FAILED"; fi; \
	exit $$fail

kernels: $(KERNELS)

# Rebuild a level's kernel whenever any project source changes. The build log is kept quiet
# (the RWX linker warning is expected) and shown only if the build fails.
build/%/kernel.elf: $(SRCS)
	@rm -rf build/$*
	@mkdir -p build/$*
	@cp $(SRCS) build/$*/
	@echo "build -$*"
	@$(MAKE) -C build/$* OPT=-$* kernel.elf > build/$*/build.log 2>&1 \
	    || { cat build/$*/build.log; exit 1; }

clean:
	rm -rf build
