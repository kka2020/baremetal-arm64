CC = aarch64-linux-gnu-gcc
OPT = -O0 # change with: make -B OPT=-O2
CFLAGS = -ffreestanding -mgeneral-regs-only -g $(OPT) \
-fno-asynchronous-unwind-tables -fno-unwind-tables -Wall -Wextra -Wwrite-strings \
-Werror -Wstrict-prototypes -MMD -MP
LDFLAGS = -nostdlib -no-pie -Wl,--build-id=none

QEMU = qemu-system-aarch64
QEMU_FLAGS = -machine virt -cpu cortex-a72 -nographic
DEBUG_FLAGS = -s -S
GDB = gdb-multiarch

NAMES = start.o main.o uart.o console.o vector.o exceptions.o
OBJS = $(addprefix $(OUT)/,$(NAMES))
SCRIPT = $(SRC)/linker.ld

SRC = src
OUT ?= build

.PHONY: run debug clean gdb test

$(OUT)/kernel.elf: $(SCRIPT) $(OBJS)
	$(CC) $(LDFLAGS) -T $(SCRIPT) $(OBJS) -o $@

$(OUT)/%.o: $(SRC)/%.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/%.o: $(SRC)/%.S | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

run: $(OUT)/kernel.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $<

debug: $(OUT)/kernel.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $< $(DEBUG_FLAGS)

gdb:
	$(GDB) $(OUT)/kernel.elf -ex "target remote :1234"

test:
	$(MAKE) -C tests

clean:
	rm -rf $(OUT)

-include $(OBJS:.o=.d)
