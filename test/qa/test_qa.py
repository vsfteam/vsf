#!/usr/bin/env python3
"""Self-test suite for VSF Clang AST QA Gate (path routing + positive/negative AST fixtures)."""

from __future__ import annotations

import json
import shutil
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "script" / "qa"))
import run_qa  # noqa: E402


def main() -> int:
    tidy_bin = shutil.which("clang-tidy") or sys.exit("ERROR: clang-tidy not found")
    query_bin = shutil.which("clang-query") or sys.exit("ERROR: clang-query not found")
    clang_bin = shutil.which("clang") or "clang"
    domains = run_qa.load_domains([REPO_ROOT / ".clang-qa.json"])

    # 1. Domain path routing (in-tree VSF + external standalone chip HAL layouts)
    probes = [
        (Path("source/hal/driver/common/i2c/mrequest_i2c.c"), ["hal_driver"]),
        (Path("SERIES/common/spi/spi.c"), ["hal_driver"]),
        (Path("SERIES/common/uart/uart.c"), ["hal_driver"]),
        (Path("SERIES/common/qspi/qspi.c"), ["hal_driver"]),
        (Path("SERIES/common/driver.c"), ["hal_driver"]),
        (Path("SERIES/common/__common.c"), ["hal_driver"]),
        (Path("SERIES/common/usb/usbhs_hcd/usbhs_hcd.c"), ["hal_driver"]),
        (Path("vsf_priv_hal/chip/common/usb/dc/usbd.c"), ["hal_driver"]),
        (Path("SERIES/common/vendor/sdk_spi.c"), []),
        (Path("source/shell/sys/linux/vsf_linux.c"), []),
        (Path("source/hal/driver/x86/win/uart/uart.c"), ["hal_driver"]),
        (Path("source/kernel/vsf_eda.c"), ["eda"]),
    ]
    for probe, expect in probes:
        got = run_qa.match_domains(probe, domains)
        if got != expect:
            sys.exit(f"FAIL: path match for {probe}: expected {expect}, got {got}")
    print(f"[PASS] domain path matching: {len(probes)}/{len(probes)}")

    # 2. Per-domain positive/negative fixtures
    expected_hal_rules = {
        "unbounded-wait": 7,
        "non-fifo-hw-wait": 2,
        "vla-forbidden": 1,
        "isr-blocking-rtos-api": 1,
        "silent-stub-return-none": 1,
        "hal-mutable-static": 2,
        "empty-conditional": 1,
        "extern-prototype-in-c": 1,
        "protect-region-escape": 1,
        "irq-clear-echo-mask": 1,
    }
    expected_eda_rules = {
        "eda-blocking-delay": 1,
        "eda-thread-primitive": 3,
        "eda-unbounded-wait": 1,
        "eda-vla-forbidden": 1,
        "eda-sync-nonnegative-success": 1,
        "eda-zero-tick-timer": 1,
        "eda-rtos-blocking-sync": 1,
        "eda-thread-no-vsf-linux-api": 4,
        "eda-async-stack-ptr-escape": 2,
        "eda-stack-instance": 1,
        "vsf-tick-direct-compare": 2,
    }
    expected_hal_tidy = ("vTaskDelay", "xTaskCreate", "malloc", "printf", "NullDereference", "bugprone-assert-side-effect")

    for dname, dcfg in domains.items():
        if not dcfg.get("selftest_dir"):
            continue
        sdir = Path(dcfg["selftest_dir"])
        goods, bads = sorted(sdir.glob("good_*.c")), sorted(sdir.glob("bad_*.c"))
        with tempfile.TemporaryDirectory() as tmp:
            tmp_dir = Path(tmp)
            cc = [{"directory": str(sdir), "command": f'"{clang_bin}" -std=c11 -Wall -Wextra -c "{f}"', "file": str(f)} for f in goods + bads]
            (tmp_dir / "compile_commands.json").write_text(json.dumps(cc, indent=2), encoding="utf-8")

            for gf in goods:
                ok, findings = run_qa.check_file(gf, [dname], domains, tmp_dir, tidy_bin, query_bin, [])
                if not ok or findings:
                    sys.exit(f"FAIL: {dname}/{gf.name} had unexpected findings:\n" + "\n".join(findings))
                print(f"[PASS] {dname}/{gf.name}: 0 findings")

            for bf in bads:
                ok, findings = run_qa.check_file(bf, [dname], domains, tmp_dir, tidy_bin, query_bin, [])
                joined = "\n".join(findings)
                if ok or not findings:
                    sys.exit(f"FAIL: {dname}/{bf.name} expected violations but passed")
                if dname == "hal_driver":
                    for tok in expected_hal_tidy:
                        if tok not in joined:
                            sys.exit(f"FAIL: hal_driver missed clang-tidy token '{tok}'\n{joined}")
                    for rid, min_n in expected_hal_rules.items():
                        got_n = sum(1 for x in findings if f"[{rid}]" in x)
                        if got_n < min_n:
                            sys.exit(f"FAIL: hal_driver rule [{rid}] expected >={min_n}, got {got_n}\n{joined}")
                elif dname == "eda":
                    for rid, min_n in expected_eda_rules.items():
                        got_n = sum(1 for x in findings if f"[{rid}]" in x)
                        if got_n < min_n:
                            sys.exit(f"FAIL: eda rule [{rid}] expected >={min_n}, got {got_n}\n{joined}")
                print(f"[PASS] {dname}/{bf.name}: caught {len(findings)} findings")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
