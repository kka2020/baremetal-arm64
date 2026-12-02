"""Shared PASS/FAIL reporting for the Python test layers (image checks, e2e serial tests).

The output format matches the C harness (tests/harness/check.h), so every layer prints
the same kind of line:

    PASS <suite>: <test>
    FAIL <suite>: <test>: <detail>

and ends with one summary line. The exit status is 1 if anything failed.
"""

import sys


def escape(data: bytes) -> str:
    """Show bytes readably, with control characters escaped: b'a\\r\\n' -> 'a\\r\\n'."""
    names = {0x0D: "\\r", 0x0A: "\\n", 0x08: "\\b", 0x09: "\\t", 0x5C: "\\\\"}
    out = []
    for b in data:
        if b in names:
            out.append(names[b])
        elif 0x20 <= b < 0x7F:
            out.append(chr(b))
        else:
            out.append(f"\\x{b:02x}")
    return "".join(out)


class Report:
    def __init__(self, suite: str):
        self.suite = suite
        self.passed = 0
        self.failed = 0

    def check(self, name: str, ok: bool, detail: str = "") -> bool:
        if ok:
            self.passed += 1
            print(f"PASS {self.suite}: {name}")
        else:
            self.failed += 1
            if len(detail) > 300:   # e.g. a 2000-byte burst echo
                detail = detail[:300] + f"... ({len(detail)} chars)"
            print(f"FAIL {self.suite}: {name}: {detail}")
        sys.stdout.flush()
        return ok

    def finish(self) -> None:
        total = self.passed + self.failed
        status = "ok" if self.failed == 0 else "FAILED"
        print(f"---- {self.suite}: {self.passed}/{total} passed ({status})")
        sys.exit(1 if self.failed else 0)
