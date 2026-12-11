CC = aarch64-linux-gnu-gcc
OPT = -O0 # change with: make -B OPT=-O2
CFLAGS = -ffreestanding -mgeneral-regs-only -g $(OPT) \
-fno-asynchronous-unwind-tables -fno-unwind-tables -Wall -Wextra -Wwrite-strings \
-Werror -Wstrict-prototypes
LDFLAGS = -nostdlib -no-pie -Wl,--build-id=none

QEMU = qemu-system-aarch64
QEMU_FLAGS = -machine virt -cpu cortex-a72 -nographic
DEBUG_FLAGS = -s -S
GDB = gdb-multiarch

OBJS = start.o main.o
SCRIPT = linker.ld

.PHONY: run debug clean gdb test

kernel.elf: $(SCRIPT) $(OBJS)
	$(CC) $(LDFLAGS) -T $(SCRIPT) $(OBJS) -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@

run: kernel.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $<

debug: kernel.elf
	$(QEMU) $(QEMU_FLAGS) -kernel $< $(DEBUG_FLAGS)

gdb:
	$(GDB) kernel.elf -ex "target remote :1234"

test:
	$(MAKE) -C tests

clean:
	rm -f kernel.elf $(OBJS)

