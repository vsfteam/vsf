#!/usr/bin/env python3
"""Preprocess VSF C sources and lower PLOOC MS-extension anonymous members."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

_PLOOC_ANON_RE = re.compile(r"union\s*\{\s*([A-Za-z_]\w*)\s+([A-Za-z_]\w*)\s*;\s*\1\s*;\s*\}\s*;")
_PLOOC_ANON_REV_RE = re.compile(r"union\s*\{\s*([A-Za-z_]\w*)\s*;\s*\1\s+([A-Za-z_]\w*)\s*;\s*\}\s*;")
_PLOOC_BARE_ANON_RE = re.compile(r"(?<=;)\s*(vsf_pbuf_capability_t)\s*;")
_STRUCT_DEF_RE = re.compile(r"\b(struct|union)\s+([A-Za-z_]\w*)\s*\{")
_TYPEDEF_ALIAS_RE = re.compile(r"\btypedef\s+([A-Za-z_]\w*)\s+([A-Za-z_]\w*)\s*;")


def _extract_aggregate_defs(text: str) -> dict[str, tuple[str, str]]:
    defs: dict[str, tuple[str, str]] = {}
    for match in _STRUCT_DEF_RE.finditer(text):
        kind, name = match.group(1), match.group(2)
        start = match.end()
        depth = 1
        idx = start
        total = len(text)
        while idx < total and depth > 0:
            ch = text[idx]
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
            idx += 1
        if depth == 0:
            defs[name] = (kind, text[start : idx - 1])
    aliases = {m.group(2): m.group(1) for m in _TYPEDEF_ALIAS_RE.finditer(text)}
    for alias in aliases:
        target = aliases[alias]
        seen_aliases: set[str] = {alias}
        while target in aliases and target not in seen_aliases:
            seen_aliases.add(target)
            target = aliases[target]
        if target in defs:
            defs[alias] = defs[target]
    return defs


def lower_plooc_ms_anon(text: str) -> str:
    """Lower MS-extension `union { T use_as__T; T; };` to standard C11 anonymous blocks."""
    defs = _extract_aggregate_defs(text)
    if not defs:
        return text

    def _expand_body(body: str, seen: set[str]) -> str:
        def _repl(match: re.Match[str]) -> str:
            tname, alias = match.group(1), match.group(2)
            if tname in seen or tname not in defs:
                return match.group(0)
            kind, inner = defs[tname]
            expanded = _expand_body(inner, seen | {tname})
            return f"union {{ {tname} {alias}; {kind} {{ {expanded} }}; }};"

        def _repl_bare(match: re.Match[str]) -> str:
            tname = match.group(1)
            if tname in seen or tname not in defs:
                return match.group(0)
            kind, inner = defs[tname]
            expanded = _expand_body(inner, seen | {tname})
            return f" {kind} {{ {expanded} }};"

        out = _PLOOC_ANON_RE.sub(_repl, body)
        out = _PLOOC_ANON_REV_RE.sub(_repl, out)
        return _PLOOC_BARE_ANON_RE.sub(_repl_bare, out)

    return _expand_body(text, set())


def main(argv: list[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    compiler = "gcc"
    do_lower = True
    positional: list[str] = []
    extra: list[str] = []
    idx = 0
    while idx < len(args):
        arg = args[idx]
        if len(positional) < 2 and arg == "--gcc" and idx + 1 < len(args):
            compiler = args[idx + 1]
            idx += 2
        elif len(positional) < 2 and arg.startswith("--gcc="):
            compiler = arg.split("=", 1)[1]
            idx += 1
        elif len(positional) < 2 and arg == "--no-lower":
            do_lower = False
            idx += 1
        elif len(positional) < 2 and not arg.startswith("-"):
            positional.append(arg)
            idx += 1
        else:
            extra.append(arg)
            idx += 1

    if len(positional) != 2:
        sys.stderr.write("Usage: vsf_cpp_plooc.py [--gcc CC] [--no-lower] <in.c> <out.i> [cpp args...]\n")
        return 2

    src, dst = positional
    cmd = [compiler, "-E", "-C", *extra, src]
    proc = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    if proc.returncode != 0:
        if proc.stderr:
            sys.stderr.write(proc.stderr)
        if proc.stdout:
            sys.stderr.write(proc.stdout)
        return proc.returncode

    text = lower_plooc_ms_anon(proc.stdout) if do_lower else proc.stdout
    Path(dst).write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
