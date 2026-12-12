#!/usr/bin/env python3
"""
Deterministic check: VSF HAL driver anti-pattern detector (multi-track aware).

Scans one or more driver .c / .h files for convention violations across:
- baremetal   (register + NVIC + clock/reset + DMAMUX)
- rtos_hosted (SDK/RTOS wrappers such as ESP32 FreeRTOS)
- host_sim    (PC Win/Linux virtual bus HAL without REIMPLEMENT_TYPE or mutable globals)
- auto        (infer track per file from path and includes)

Each rule fires independently. Lines containing `// quality: allow-<rule-id>`
suppress that specific rule for that line.

Usage:
    quality.py [--arch-type {baremetal,rtos_hosted,host_sim,auto}] <file> [<file> ...]

Exit codes:
    0 = clean
    1 = at least one error finding (or script error)
    2 = warnings only (review and proceed)
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

# Bootstrap: ensure scripts/ is on sys.path so _lib is importable
_SCRIPTS_DIR = Path(__file__).parent.parent.resolve()
if str(_SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPTS_DIR))

from _lib.checker import (
    ARCH_TYPES,
    EXIT_PASS,
    EXIT_ERROR,
    EXIT_WARNING,
    Finding,
    detect_arch_type,
    extract_functions,
    preprocess,
    load_pattern_rules,
    check_pattern_rules,
    check_ast_pattern_rules,
)
from _lib.rules import get_pattern_rules, get_func_rules

_SCRIPT_DIR = Path(__file__).parent.resolve()
_PATTERN_RULES = load_pattern_rules(_SCRIPT_DIR.parent / "quality-rules.yml")


def filename_skip_rules(path: Path) -> set[str]:
    name = path.name.lower()
    skipped: set[str] = set()
    if name == "device.h":
        skipped |= {
            "hardcoded-instance-name",
            "hardcoded-irq",
            "hardcoded-reset",
            "hardcoded-clock",
            "chip-prefixed-define",
        }
    if name.startswith("vsf_board") or name == "board.c":
        skipped |= {"pinmux-in-driver", "chip-prefixed-define", "lv0-cross-periph-call"}
    if name == "driver.c":
        skipped |= {"hardcoded-reset", "hardcoded-clock", "lv0-cross-periph-call", "magic-reg-shift"}
    if path.suffix.lower() != ".c":
        skipped |= {"magic-reg-shift", "lv0-cross-periph-call"}
    if "/gpio/" in str(path).replace("\\", "/") or path.name.startswith("gpio."):
        skipped |= {"pinmux-in-driver"}
    if path.name.lower().startswith("startup_"):
        skipped |= {
            "hardcoded-irq",
            "hardcoded-instance-name",
            "hardcoded-reset",
            "hardcoded-clock",
            "magic-reg-shift",
            "lv0-cross-periph-call",
        }
    return skipped


def check_file(
    path: Path, arch_type: str = "auto"
) -> tuple[list[Finding], list[Finding], str]:
    text = path.read_text(encoding="utf-8", errors="replace")
    resolved_arch = detect_arch_type(path, text) if arch_type == "auto" else arch_type
    lines = preprocess(text)
    skip = filename_skip_rules(path)
    error_findings: list[Finding] = []
    warn_findings: list[Finding] = []

    ast_rules = [r for r in _PATTERN_RULES if r.get("node_type") or r.get("node_types")]
    line_rules = [r for r in _PATTERN_RULES if not (r.get("node_type") or r.get("node_types"))]

    for f in check_ast_pattern_rules(text, ast_rules, path, arch_type=resolved_arch):
        if f.rule_id in skip:
            continue
        if f.severity == "warn":
            warn_findings.append(f)
        else:
            error_findings.append(f)

    for f in check_pattern_rules(lines, line_rules, path, arch_type=resolved_arch):
        if f.rule_id in skip:
            continue
        if f.severity == "warn":
            warn_findings.append(f)
        else:
            error_findings.append(f)

    for rule in get_pattern_rules(resolved_arch):
        for f in rule(lines, path):
            if f.rule_id in skip:
                continue
            if not f.file or str(f.file) == ".":
                f.file = path
            if f.severity == "warn":
                warn_findings.append(f)
            else:
                error_findings.append(f)

    funcs = extract_functions(text)
    for checker in get_func_rules(resolved_arch):
        errs, warns = checker(funcs, path)
        error_findings.extend(e for e in errs if e.rule_id not in skip)
        warn_findings.extend(w for w in warns if w.rule_id not in skip)

    return error_findings, warn_findings, resolved_arch


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="VSF HAL driver anti-pattern detector (multi-track aware)."
    )
    parser.add_argument(
        "--arch-type",
        choices=(*ARCH_TYPES, "auto"),
        default="auto",
        help="Architecture track (baremetal, rtos_hosted, host_sim, auto). Default: auto.",
    )
    parser.add_argument("files", nargs="+", help="One or more driver .c/.h files")
    args = parser.parse_args(argv[1:])

    paths: list[Path] = []
    for raw in args.files:
        p = Path(raw)
        if not p.is_file():
            print(f"error: not a file: {raw}", file=sys.stderr)
            return EXIT_ERROR
        paths.append(p)

    all_errors: list[Finding] = []
    all_warns: list[Finding] = []
    tracks_seen: set[str] = set()
    for p in paths:
        errs, warns, resolved = check_file(p, arch_type=args.arch_type)
        tracks_seen.add(resolved)
        all_errors.extend(errs)
        all_warns.extend(warns)

    for f in all_errors + all_warns:
        print(f.render())

    track_info = ",".join(sorted(tracks_seen))
    if all_errors:
        print(f"\nFAIL [{track_info}]: {len(all_errors)} error(s), {len(all_warns)} warning(s)")
        return EXIT_ERROR
    elif all_warns:
        print(f"\nPASS [{track_info}]: {len(all_warns)} warning(s) (review and proceed)")
        return EXIT_WARNING
    print(f"PASS [{track_info}]: {len(paths)} file(s) clean")
    return EXIT_PASS


if __name__ == "__main__":
    sys.exit(main(sys.argv))
