"""Layer 3: GDB tests for the .bss clearing loop in start.S.

QEMU's RAM starts out zeroed, so a check inside the kernel ("is this global 0?") would pass
even if start.S never cleared .bss. Instead, for each fixture kernel:

  1. start QEMU paused (-S) with a GDB server;
  2. before _start runs, fill [bss_start, bss_end) with 0xaa ("must be cleared") and the
     16 bytes after bss_end with 0x55 ("must survive");
  3. run to main and dump both regions.

This automates the marker test that found the empty-.bss bug (NOTES.md, 2026-12-02).

Usage: bss_clear.py <opt level, e.g. O0> <build dir>
"""

import os
import re
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "pylib"))
from report import Report  # noqa: E402

ROOT = os.path.join(HERE, "..", "..")
CC = "aarch64-linux-gnu-gcc"
# The project's essential compile and link flags (Makefile). Only start.S, vector.S (start.S
# needs its vector_table) and linker.ld come from the project here; main is a fixture.
CFLAGS = ["-ffreestanding", "-mgeneral-regs-only", "-g",
          "-fno-asynchronous-unwind-tables", "-fno-unwind-tables"]
LDFLAGS = ["-nostdlib", "-no-pie", "-Wl,--build-id=none", "-Wl,--no-warn-rwx-segments"]
FIXTURES = {"EMPTY": 0, "ODD": 3, "BIG": 100}   # name -> bytes of .bss the C code declares
GUARD = 16                                     # bytes after bss_end that must survive


def free_port() -> int:
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def build(fixture: str, opt: str, out_dir: str) -> str:
    elf = os.path.join(out_dir, f"bss_{fixture.lower()}.elf")
    subprocess.run([CC, *CFLAGS, f"-{opt}", f"-DFIXTURE_{fixture}", *LDFLAGS,
                    "-T", os.path.join(ROOT, "src", "linker.ld"),
                    os.path.join(ROOT, "src", "start.S"), os.path.join(ROOT, "src", "vector.S"),
                    os.path.join(HERE, "bss_fixtures.c"),
                    "-o", elf], check=True)
    return elf


def symbols(elf: str) -> dict:
    out = subprocess.run(["aarch64-linux-gnu-nm", elf], check=True,
                         capture_output=True, text=True).stdout
    return {p[2]: int(p[0], 16) for p in (l.split() for l in out.splitlines()) if len(p) == 3}


def dump(gdb_out: str, label: str) -> list[int]:
    """Bytes printed by `x/Nxb` after an `echo <label>\\n` marker line."""
    section = gdb_out.split(f"{label}\n", 1)[1].split("END\n", 1)[0]
    return [int(t, 16) for t in re.findall(r"\t(0x[0-9a-f]{2})", section)]


def run_fixture(elf: str, out_dir: str):
    syms = symbols(elf)
    start, end = syms["bss_start"], syms["bss_end"]
    size = end - start
    port = free_port()
    script = os.path.join(out_dir, os.path.basename(elf) + ".gdb")
    with open(script, "w") as f:
        f.write(f"target remote :{port}\n")
        for i in range(size):
            f.write(f"set {{unsigned char}}{start + i:#x} = 0xaa\n")
        for i in range(GUARD):
            f.write(f"set {{unsigned char}}{end + i:#x} = 0x55\n")
        f.write("break main\ncontinue\n")
        if size:
            f.write(f"echo BSS\\n\nx/{size}xb {start:#x}\necho END\\n\n")
        f.write(f"echo GUARD\\n\nx/{GUARD}xb {end:#x}\necho END\\n\n")
        f.write("kill\n")

    qemu = subprocess.Popen(["qemu-system-aarch64", "-machine", "virt", "-cpu", "cortex-a72",
                             "-display", "none", "-monitor", "none", "-serial", "null",
                             "-gdb", f"tcp:127.0.0.1:{port}", "-S", "-kernel", elf],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        # Wait for QEMU's GDB server to accept connections.
        deadline = time.monotonic() + 5
        while True:
            try:
                socket.create_connection(("127.0.0.1", port), timeout=0.2).close()
                break
            except OSError:
                if time.monotonic() > deadline:
                    return None, "QEMU's GDB server didn't start"
                time.sleep(0.05)
        try:
            gdb = subprocess.run(["gdb-multiarch", "-q", "-batch", "-nx", "-x", script, elf],
                                 capture_output=True, text=True, timeout=20)
        except subprocess.TimeoutExpired:
            return None, "GDB timed out (did the kernel reach main?)"
        out = gdb.stdout
        if "Breakpoint 1, main" not in out:
            return None, "never reached main: " + out[-300:].replace("\n", " | ")
        return (size, dump(out, "BSS") if size else [], dump(out, "GUARD")), ""
    finally:
        qemu.kill()
        qemu.wait()


def main() -> None:
    opt, out_dir = sys.argv[1], sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)
    r = Report(f"gdb {opt}")
    for fixture, declared in FIXTURES.items():
        elf = build(fixture, opt, out_dir)
        result, err = run_fixture(elf, out_dir)
        name = f".bss {fixture.lower()} ({declared} bytes declared)"
        if err:
            r.check(name, False, err)
            continue
        size, bss, guard = result
        if fixture == "EMPTY":
            r.check(f"{name}: bss_start == bss_end", size == 0, f"size {size}")
        r.check(f"{name}: every .bss byte cleared", all(b == 0 for b in bss),
                f"{size} bytes: " + " ".join(f"{b:02x}" for b in bss))
        r.check(f"{name}: {GUARD} bytes after bss_end untouched", all(b == 0x55 for b in guard),
                " ".join(f"{b:02x}" for b in guard))
    r.finish()


if __name__ == "__main__":
    main()
