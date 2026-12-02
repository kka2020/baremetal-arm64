"""Layer 2: static checks on the linked kernel image.

These catch layout bugs that run fine under QEMU (which forgives unaligned accesses and
doesn't care where orphan sections land), using only readelf and nm on kernel.elf.

Usage: check_image.py <kernel.elf> <label>
"""

import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "pylib"))
from report import Report  # noqa: E402

LOAD_ADDR = 0x40080000                       # linker.ld start address (docs/FACTS.md)
RAM_START, RAM_END = 0x40000000, 0x48000000  # 128 MB at 0x40000000 (virt.dts)
# Allocated (loaded into memory) sections the linker script is expected to produce.
# Anything else with the A flag is an orphan or an unexpected section.
EXPECTED_ALLOC = {".text", ".rodata", ".data", ".bss"}


def run(*cmd: str) -> str:
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def main() -> None:
    elf, label = sys.argv[1], sys.argv[2]
    r = Report(f"image {label}")

    # Entry point, from the ELF header.
    m = re.search(r"Entry point address:\s+(0x[0-9a-f]+)", run("aarch64-linux-gnu-readelf", "-h", elf))
    entry = int(m.group(1), 16)

    # Symbols. nm prints "address type name".
    syms = {}
    for line in run("aarch64-linux-gnu-nm", elf).splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms[parts[2]] = int(parts[0], 16)

    # Allocated sections in address order: (name, address, size).
    alloc = []
    for line in run("aarch64-linux-gnu-readelf", "-SW", elf).splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\S+\s+(\S*)", line)
        if m and "A" in m.group(4):
            alloc.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16)))
    alloc.sort(key=lambda s: s[1])

    r.check("entry point is _start", entry == syms.get("_start"),
            f"entry {entry:#x}, _start {syms.get('_start', 0):#x}")
    r.check("entry point is the load address", entry == LOAD_ADDR, f"entry {entry:#x}")
    r.check(".text is the first loaded section at the load address",
            bool(alloc) and alloc[0][0] == ".text" and alloc[0][1] == LOAD_ADDR,
            f"first: {alloc[0][0]} at {alloc[0][1]:#x}" if alloc else "no loaded sections")

    unexpected = [name for name, _, _ in alloc if name not in EXPECTED_ALLOC]
    r.check("no unexpected loaded sections (orphans)", not unexpected, ", ".join(unexpected))

    for name in ("bss_start", "bss_end", "stack_top"):
        r.check(f"symbol {name} defined", name in syms, "missing from nm output")
    if all(n in syms for n in ("bss_start", "bss_end", "stack_top")):
        bs, be, st = syms["bss_start"], syms["bss_end"], syms["stack_top"]
        r.check("bss_start is 8-byte aligned", bs % 8 == 0, f"{bs:#x}")
        r.check("bss_end is 8-byte aligned", be % 8 == 0, f"{be:#x}")
        r.check("bss_start <= bss_end", bs <= be, f"{bs:#x} > {be:#x}")
        r.check("stack_top is 16-byte aligned", st % 16 == 0, f"{st:#x}")
        r.check("stack_top is above bss_end", st > be, f"stack_top {st:#x}, bss_end {be:#x}")
        bss = [s for s in alloc if s[0] == ".bss"]
        if bss:
            r.check("bss symbols match the .bss section",
                    bs == bss[0][1] and be == bss[0][1] + bss[0][2],
                    f".bss {bss[0][1]:#x}+{bss[0][2]:#x}, symbols {bs:#x}..{be:#x}")
        r.check("image and stack fit in RAM",
                RAM_START <= LOAD_ADDR and st <= RAM_END, f"stack_top {st:#x}")

    r.finish()


if __name__ == "__main__":
    main()
