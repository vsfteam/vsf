"""Shared stdlib helpers for zero-manifest spec auto-discovery and header directives."""

from __future__ import annotations

import json
from pathlib import Path
import re
from typing import Any

EXCLUDED_DISCOVERY_DIRS = frozenset({
    ".git",
    ".scratch",
    "build",
    "cmake-build",
    "__pycache__",
})


def is_excluded_rel(rel: Path) -> bool:
    """Return True if any parent component of rel is an excluded build/VCS directory."""
    return any(part in EXCLUDED_DISCOVERY_DIRS or part.startswith(".cmake_build") for part in rel.parts[:-1])


def extract_c_header_comments(text: str, max_lines: int = 120) -> list[str]:
    """Extract raw inner text of /* ... */ and // ... comments from the top of a C file."""
    head = "\n".join(text.splitlines()[:max_lines])
    comments: list[str] = []
    i = 0
    n = len(head)
    quote: str | None = None
    esc = False
    while i < n:
        ch = head[i]
        if quote is not None:
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == quote:
                quote = None
            i += 1
            continue
        if ch in ('"', "'"):
            quote = ch
            i += 1
            continue
        if head.startswith("/*", i):
            end = head.find("*/", i + 2)
            if end == -1:
                comments.append(head[i + 2 :])
                break
            comments.append(head[i + 2 : end])
            i = end + 2
            continue
        if head.startswith("//", i):
            end = head.find("\n", i + 2)
            if end == -1:
                comments.append(head[i + 2 :])
                break
            comments.append(head[i + 2 : end])
            i = end + 1
            continue
        i += 1
    return comments


def unwrap_outer_quotes(val: str) -> str:
    """Strip a single matching pair of outer quotes if it wraps the entire string."""
    if len(val) >= 2 and val[0] in ('"', "'") and val[-1] == val[0]:
        q = val[0]
        esc = False
        for i in range(1, len(val) - 1):
            ch = val[i]
            if esc:
                esc = False
                continue
            if ch == "\\" and q == '"':
                esc = True
                continue
            if ch == q:
                return val
        return val[1:-1]
    return val


def _split_ws_preserving_quotes(text: str) -> list[str]:
    tokens: list[str] = []
    cur: list[str] = []
    quote: str | None = None
    esc = False
    for ch in text:
        if esc:
            cur.append(ch)
            esc = False
            continue
        if quote is not None:
            cur.append(ch)
            if ch == "\\" and quote == '"':
                esc = True
            elif ch == quote:
                quote = None
            continue
        if ch in ('"', "'"):
            quote = ch
            cur.append(ch)
        elif ch.isspace():
            if cur:
                tokens.append("".join(cur))
                cur = []
        else:
            cur.append(ch)
    if cur:
        tokens.append("".join(cur))
    return tokens


def split_kv_line(text: str, known_keys: frozenset[str]) -> list[tuple[str, str]]:
    """Parse space-separated key=val directives while keeping unquoted multi-word values intact."""
    pairs: list[tuple[str, str]] = []
    for tok in _split_ws_preserving_quotes(text):
        if "=" in tok:
            k, v = tok.split("=", 1)
            if k in known_keys:
                pairs.append((k, unwrap_outer_quotes(v)))
                continue
        if pairs:
            prev_k, prev_v = pairs[-1]
            pairs[-1] = (prev_k, f"{prev_v} {tok}" if prev_v else tok)
    return [(k, unwrap_outer_quotes(v)) for k, v in pairs]


def parse_flag_list(val: str) -> list[str]:
    """Split compiler/WP flags separated by whitespace or commas between dashed options."""
    out: list[str] = []
    for tok in _split_ws_preserving_quotes(val):
        if "," in tok:
            parts = [p.strip() for p in tok.split(",") if p.strip()]
            if parts and all(p.startswith("-") for p in parts):
                out.extend(unwrap_outer_quotes(p) for p in parts)
                continue
        out.append(unwrap_outer_quotes(tok))
    return out


def parse_bool_flag(val: Any) -> bool:
    """Parse boolean directive values (bool or string)."""
    if isinstance(val, bool):
        return val
    return str(val).strip().lower() in {"1", "true", "yes", "on"}


def parse_colon_mutant(spec_str: str, *, find_key: str, replace_key: str) -> dict[str, str]:
    """Parse a `name:file:find->replace` mutant directive (supporting Windows drive paths)."""
    parts = spec_str.split(":", 3)
    if len(parts) < 3:
        raise ValueError(f"invalid mutant directive {spec_str!r}; expected name:file:find->replace")
    if (
        len(parts) == 4
        and len(parts[1]) == 1
        and parts[1].isalpha()
        and parts[2].startswith(("/", "\\"))
    ):
        m_name, m_file, rest = parts[0], f"{parts[1]}:{parts[2]}", parts[3]
    else:
        m_name, m_file, rest = spec_str.split(":", 2)
    if "->" not in rest:
        raise ValueError(f"invalid mutant directive {spec_str!r}; missing '->'")
    find_str, replace_str = rest.split("->", 1)
    return {
        "name": m_name.strip(),
        "file": m_file.strip(),
        find_key: find_str,
        replace_key: replace_str,
    }


def iter_c_tag_directives(
    text: str,
    tag: str,
    json_tag: str,
) -> list[tuple[str, Any]]:
    """Collect (`'json'`, dict) and (`'kv'`, line) directives in source order."""
    directives: list[tuple[str, Any]] = []

    for raw_comment in extract_c_header_comments(text):
        lines = []
        for ln in raw_comment.splitlines():
            s = ln.strip()
            if s.startswith("*"):
                s = s[1:].lstrip()
            lines.append(s)

        in_kv = False
        idx = 0
        while idx < len(lines):
            line = lines[idx]
            if not line:
                in_kv = False
                idx += 1
                continue
            if line.startswith(json_tag) and (
                len(line) == len(json_tag) or line[len(json_tag)].isspace() or line[len(json_tag)] == "{"
            ):
                in_kv = False
                rest = line[len(json_tag) :].strip()
                try:
                    payload = json.loads(rest)
                except json.JSONDecodeError:
                    rest_multi = "\n".join([rest, *lines[idx + 1 :]]).strip()
                    payload = json.loads(rest_multi)
                    idx = len(lines)
                if isinstance(payload, dict):
                    directives.append(("json", payload))
                idx += 1
                continue

            if line == tag or (line.startswith(tag) and line[len(tag)].isspace()):
                in_kv = True
                rest = line[len(tag) :].strip()
            elif in_kv:
                if line.startswith("@"):
                    in_kv = False
                    idx += 1
                    continue
                rest = line
            else:
                idx += 1
                continue

            if rest:
                directives.append(("kv", rest))
            idx += 1
    return directives


def iter_hash_tag_directives(
    text: str,
    tag: str,
    json_tag: str,
    max_lines: int = 80,
) -> list[tuple[str, Any]]:
    """Collect (`'json'`, dict) and (`'kv'`, line) directives from leading `#` comments."""
    directives: list[tuple[str, Any]] = []
    for raw_line in text.splitlines()[:max_lines]:
        s = raw_line.strip()
        if not s.startswith("#"):
            continue
        line = s[1:].strip()
        if line.startswith(json_tag) and (
            len(line) == len(json_tag) or line[len(json_tag)].isspace() or line[len(json_tag)] == "{"
        ):
            payload = json.loads(line[len(json_tag) :].strip())
            if isinstance(payload, dict):
                directives.append(("json", payload))
        elif line == tag or (line.startswith(tag) and line[len(tag)].isspace()):
            rest = line[len(tag) :].strip()
            if rest:
                directives.append(("kv", rest))
    return directives


def format_path_ref(path: Path, base: Path) -> str:
    """Format path relative to base when inside base, else as resolved POSIX path."""
    try:
        return path.resolve().relative_to(base.resolve()).as_posix()
    except ValueError:
        return path.resolve().as_posix()


def resolve_candidate_path(raw: str, bases: tuple[Path, ...]) -> str:
    """Resolve raw path against candidate base directories, returning the first existing match."""
    p = Path(raw)
    if p.is_absolute():
        return p.as_posix()
    for base in bases:
        cand = base / p
        if cand.exists():
            return cand.resolve().as_posix()
    return raw


def normalize_defines(raw_defs: Any) -> list[str]:
    """Convert comma-separated or iterable macro names into -D flags."""
    if isinstance(raw_defs, str):
        items = [d.strip() for d in raw_defs.split(",") if d.strip()]
    else:
        items = [str(d).strip() for d in raw_defs if str(d).strip()]
    return [d if d.startswith(("-D", "-U")) else f"-D{d}" for d in items]


def normalize_flag_values(raw_flags: Any) -> list[str]:
    """Normalize string or iterable flag lists."""
    if isinstance(raw_flags, str):
        return parse_flag_list(raw_flags)
    return [str(x) for x in raw_flags]


def split_csv_values(raw_vals: Any) -> list[str]:
    """Normalize comma-separated string or iterable into stripped non-empty strings."""
    if isinstance(raw_vals, str):
        return [x.strip() for x in re.split(r"[,]+", raw_vals) if x.strip()]
    return [str(x).strip() for x in raw_vals if str(x).strip()]
