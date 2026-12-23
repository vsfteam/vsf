#!/usr/bin/env python3
"""Differential check for vsf_json_set_string against Python json.loads (RFC 8259)."""

import json
import subprocess
import sys


EXPECTED_ESCAPES = {
    b'"': b'\\"',
    b"\\": b"\\\\",
    b"/": b"\\/",
    b"\b": b"\\b",
    b"\f": b"\\f",
    b"\n": b"\\n",
    b"\r": b"\\r",
    b"\t": b"\\t",
}


def main() -> int:
    if len(sys.argv) != 2:
        print(f"Usage: {sys.argv[0]} <test_json_exe>", file=sys.stderr)
        return 2

    proc = subprocess.run([sys.argv[1], "--dump-diff"], capture_output=True, text=True, check=True)
    lines = [line.rstrip("\r\n") for line in proc.stdout.splitlines() if line.rstrip("\r\n")]
    if len(lines) != 129:
        print(f"FAIL: expected 129 differential cases, got {len(lines)}", file=sys.stderr)
        return 1

    strict_checked = 0
    raw_ctrl_checked = 0
    for line in lines:
        in_hex, out_hex = line.split("\t")
        raw_in = bytes.fromhex(in_hex)
        raw_out = bytes.fromhex(out_hex)

        if len(raw_in) == 1 and raw_in[0] < 0x20 and raw_in not in EXPECTED_ESCAPES:
            expected_raw = b'"' + raw_in + b'"'
            if raw_out != expected_raw:
                print(f"FAIL: ctrl 0x{raw_in[0]:02x} got {raw_out!r}, expected {expected_raw!r}", file=sys.stderr)
                return 1
            decoded = json.loads(raw_out.decode("latin1"), strict=False)
            if decoded.encode("latin1") != raw_in:
                print(f"FAIL: ctrl 0x{raw_in[0]:02x} strict=False mismatch", file=sys.stderr)
                return 1
            raw_ctrl_checked += 1
            continue

        decoded = json.loads(raw_out.decode("latin1"), strict=True)
        if decoded.encode("latin1") != raw_in:
            print(
                f"FAIL: RFC 8259 mismatch for {raw_in!r}: out={raw_out!r}, decoded={decoded!r}",
                file=sys.stderr,
            )
            return 1
        if raw_in in EXPECTED_ESCAPES:
            expected_raw = b'"' + EXPECTED_ESCAPES[raw_in] + b'"'
            if raw_out != expected_raw:
                print(f"FAIL: escape mismatch for {raw_in!r}: got {raw_out!r}, expected {expected_raw!r}", file=sys.stderr)
                return 1
        strict_checked += 1

    print(
        f"PASS: vsf_json_set_string differential check "
        f"(strict_rfc8259={strict_checked}, raw_ctrl_0x01_0x1f={raw_ctrl_checked})"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
