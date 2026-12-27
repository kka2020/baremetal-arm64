"""Layer 4: end-to-end serial tests. Boot the real kernel.elf in QEMU, type bytes into the
PL011 UART and check the exact bytes that come back.

Usage: serial.py <kernel.elf> <cases file> <label>

How a case runs (one fresh QEMU per case, so no state carries over between cases):
  1. Start QEMU with the UART on stdin/stdout (-serial stdio). No -nographic: its
     Ctrl-A escape handling would swallow some input bytes.
  2. Read until the banner arrives (or the deadline passes).
  3. Write the case's input, followed by a sentinel byte.
  4. Read until the sentinel comes back, then compare everything before it.

The sentinel ('~') makes the test deterministic without sleeps: we know the echo is
complete when the sentinel arrives, so extra bytes (e.g. a doubled newline) can't hide
after the comparison. Input can be written all at once because QEMU holds bytes back
while the guest's receive register is full (checked by the burst test).

A case that times out is a FAIL, never a hang: that's how a driver stuck polling a
flag shows up.
"""

import os
import select
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "pylib"))
from report import Report, escape  # noqa: E402

QEMU = ["qemu-system-aarch64", "-machine", "virt", "-cpu", "cortex-a72",
        "-display", "none", "-monitor", "none", "-serial", "stdio"]
SENTINEL = b"~"
TIMEOUT_S = 5.0


def decode(field: str) -> bytes:
    """Turn a cases-file field like 'ab\\r\\n' into bytes."""
    return field.encode("latin-1").decode("unicode_escape").encode("latin-1")


def load_cases(path):
    """Cases file: '#' comments, 'banner = ...', and 'name | input | expected' lines.

    Fields are stripped, so write a leading or trailing space as \\x20. In the expected field,
    {banner} stands for the banner (e.g. the prompt printed again after each line)."""
    banner, cases = None, []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            if line.startswith("banner ="):
                banner = decode(line.split("=", 1)[1].strip())
                continue
            name, inp, exp = (p.strip() for p in line.split("|"))
            cases.append((name, decode(inp), decode(exp).replace(b"{banner}", banner)))
    return banner, cases


def read_until(proc, marker: bytes, deadline: float) -> tuple[bytes, bool]:
    """Read QEMU's output until it contains marker. Returns (output, found)."""
    out = b""
    fd = proc.stdout.fileno()
    while marker not in out:
        left = deadline - time.monotonic()
        if left <= 0:
            return out, False
        ready, _, _ = select.select([fd], [], [], left)
        if ready:
            chunk = os.read(fd, 4096)
            if not chunk:          # QEMU exited
                return out, False
            out += chunk
    return out, True


def run_case(elf: str, banner: bytes, inp: bytes) -> tuple[bytes | None, str]:
    """Boot, type inp + sentinel, return (echo before the sentinel, error message)."""
    proc = subprocess.Popen(QEMU + ["-kernel", elf], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        deadline = time.monotonic() + TIMEOUT_S
        out, ok = read_until(proc, banner, deadline)
        if not ok:
            return None, f"no banner within {TIMEOUT_S}s, got '{escape(out)}'"
        after_banner = out.split(banner, 1)[1]
        proc.stdin.write(inp + SENTINEL)
        proc.stdin.flush()
        rest, ok = read_until(proc, SENTINEL, deadline)
        echo = after_banner + rest
        if not ok:
            return None, f"timed out after {TIMEOUT_S}s; echo so far '{escape(echo)}'"
        return echo.split(SENTINEL, 1)[0], ""
    finally:
        proc.kill()
        proc.wait()


def main() -> None:
    elf, cases_path, label = sys.argv[1], sys.argv[2], sys.argv[3]
    r = Report(f"e2e {label}")
    banner, cases = load_cases(cases_path)

    # Burst: 200 short lines typed in one go (about 2 KB). Each must come back as
    # "<line>\r\n" (the editor's echo), "<line>\r\n" (main's reply) and the prompt again,
    # with no byte lost or reordered. Here the banner is main's prompt.
    lines = [f"line {i:03d}".encode() for i in range(200)]
    burst_in = b"".join(l + b"\r" for l in lines)
    burst_out = b"".join(l + b"\r\n" + l + b"\r\n" + banner for l in lines)
    cases.append(("200-line burst echoed without loss", burst_in, burst_out))

    no_banner = False
    for name, inp, exp in cases:
        if no_banner:
            # The kernel didn't boot to its banner once; every other case would just wait
            # TIMEOUT_S for the same thing. Fail them straight away.
            r.check(name, False, "skipped: an earlier case got no banner")
            continue
        got, err = run_case(elf, banner, inp)
        if err:
            no_banner = err.startswith("no banner")
            r.check(name, False, err)
        else:
            r.check(name, got == exp, f"typed '{escape(inp)}', expected '{escape(exp)}', got '{escape(got)}'")
    r.finish()


if __name__ == "__main__":
    main()
