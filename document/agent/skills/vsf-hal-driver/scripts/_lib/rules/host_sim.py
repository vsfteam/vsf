#!/usr/bin/env python3
"""Host simulation track quality rules (PC virtual bus / Win / Linux HAL)."""

from __future__ import annotations

import re
from pathlib import Path

from ..checker import Finding, ScanLine

_FUNC_STATIC_RE = re.compile(r"^\s*static\s+(?!inline\b)(?!const\b)")
_FILE_STATIC_VAR_RE = re.compile(
    r"^static\s+(?!inline\b)(?!const\b)(?!struct\s+\w+\s*;)"
    r"(?:volatile\s+)?[A-Za-z_][A-Za-z0-9_\s\*]*\s+[A-Za-z_][A-Za-z0-9_]*\s*(?:\[[^\]]*\])?\s*(?:=|;)"
)
_SUPPRESS_RE = re.compile(r"//\s*quality:\s*allow-([a-z][a-z0-9-]*)")


def check_host_sim_func_static(
    funcs: list[dict], path: Path
) -> tuple[list[Finding], list[Finding]]:
    """Forbid mutable static variables inside functions in host_sim drivers."""
    errors: list[Finding] = []
    for func in funcs:
        for i, line in enumerate(func["lines"]):
            if i == 0:
                continue  # skip function signature line itself (`static void foo(...)`)
            stripped = line.strip()
            if stripped.startswith("//") or stripped.startswith("/*"):
                continue
            if "host-sim-mutable-global" in _SUPPRESS_RE.findall(line):
                continue
            if _FUNC_STATIC_RE.match(line):
                errors.append(Finding(
                    path,
                    func["start_line"] + i,
                    "host-sim-mutable-global",
                    f"mutable `static` variable inside `{func['name']}` — "
                    f"move per-instance state into the driver struct for dual-process isolation",
                    reference="Track C: host_sim zero mutable globals",
                ))
    return errors, []


def rule_host_sim_file_mutable_global(
    lines: list[ScanLine], path: Path
) -> list[Finding]:
    """Flag file-scope mutable static variables in host_sim drivers."""
    findings: list[Finding] = []
    brace_depth = 0
    for sl in lines:
        if sl.in_comment or sl.in_string_literal:
            continue
        txt = sl.text
        stripped = txt.strip()
        if brace_depth == 0 and not sl.in_imp_lv0:
            if (
                "host-sim-mutable-global" not in sl.suppress
                and not stripped.startswith("#")
                and "(" not in stripped.split("=")[0]  # exclude static function declarations
                and _FILE_STATIC_VAR_RE.match(stripped)
            ):
                findings.append(Finding(
                    path,
                    sl.lineno,
                    "host-sim-mutable-global",
                    "file-scope mutable `static` variable in host_sim driver — "
                    "hold runtime state inside driver instance struct",
                    reference="Track C: host_sim zero mutable globals",
                    severity="warn",
                ))
        brace_depth += txt.count("{") - txt.count("}")
        if brace_depth < 0:
            brace_depth = 0
    return findings
