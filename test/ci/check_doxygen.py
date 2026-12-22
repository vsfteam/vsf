#!/usr/bin/env python3
"""VSF 3-layer Doxygen CI checker (pure Python stdlib).

Layer 1: Clang `-Wdocumentation -Wdocumentation-pedantic` + bilingual mirror filter.
Layer 2: Clang AST + prototype `@return <C-type>:` drift (functions & wrapper macros),
         macro `@param` drift, and bilingual `\\~english`/`\\~chinese` consistency.
Layer 3: `doxygen` CLI check (broken `@ref` links & grouping errors).
"""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
from collections import Counter
from pathlib import Path
from typing import NamedTuple

DEFAULT_PATHS = ("source/kernel", "source/hal", "source/service", "source/utilities", "source/component")
EXCLUDED_DIRS = frozenset({"vendor", "3rd-party", "third_party", "raw"})
STUB_DIR = Path(__file__).resolve().parent / "doxygen_stub"

PRIMITIVE_TYPES = frozenset({
    "void", "bool", "_Bool", "char", "short", "int", "long", "float", "double",
    "signed", "unsigned", "size_t", "ssize_t", "ptrdiff_t", "intptr_t",
    "uintptr_t", "intmax_t", "uintmax_t",
})
QUALIFIERS = frozenset({"const", "volatile", "struct", "enum", "union", "restrict"})
TYPE_ALIASES = {
    "_Bool": "bool", "signed int": "int", "unsigned": "unsigned int",
    "long int": "long", "unsigned long int": "unsigned long",
    "short int": "short", "unsigned short int": "unsigned short",
}
CLANG_CATS = (
    ("not found in the function declaration", "param-not-found"),
    ("is already documented", "param-duplicate"),
    ("returning void", "void-return"),
    ("duplicated command", "doc-duplicate-command"),
    ("empty paragraph passed to", "doc-empty-paragraph"),
    ("not a Doxygen trailing comment", "doc-trailing-comment"),
    ("HTML", "doc-html"),
    ("tag", "doc-html"),
)

RE_CLANG = re.compile(r"^(?P<file>.+?):(?P<line>\d+):\d+:\s+(?P<sev>fatal error|warning|error|note):\s+(?P<msg>.+?)(?:\s+\[(?P<flag>-W[^\]]+)\])?$")
RE_DOX = re.compile(r"^(?P<file>.+?):(?P<line>\d+):\s+(?:warning|error):\s+(?P<msg>.+)$", re.I)
RE_STDINT = re.compile(r"^u?int(?:_fast|_least)?(?:8|16|32|64)_t$")
RE_TYPEDEF = re.compile(r"^[a-z][a-z0-9_]*_t$")
RE_RET_TAG = re.compile(r"(?:^|[\s*])[@\\]returns?\s+(?P<rest>.+)$")
RE_PARAM_TAG = re.compile(r"(?:^|[\s*])[@\\]param(?:\s*\[[^\]]*\])?\s+(?P<name>[A-Za-z_]\w*)")
RE_LANG = re.compile(r"\\~([A-Za-z0-9_-]*)")
RE_PROTO = re.compile(
    r"^(?:(?:extern|static|inline|__inline|__STATIC_INLINE|VSF_CAL_[A-Z0-9_]+(?:\([^)]*\))?)\s+)*"
    r"(?P<ret>(?:(?:const|volatile|struct|enum|union|unsigned|signed|long|short)\s+)*[A-Za-z_]\w*(?:\s*\*+)*)\s+"
    r"(?P<name>[A-Za-z_]\w*)\s*\("
)
RE_MACRO = re.compile(r"^#\s*define\s+(?P<name>[A-Za-z_]\w*)\((?P<params>[^)]*)\)\s*(?P<body>.*)$")
RE_CALL = re.compile(r"^(?P<callee>[A-Za-z_]\w*)\s*\(.*\)$")
RE_CAST = re.compile(r"^\(\s*(?P<cast>(?:(?:const|volatile|struct|enum|union|unsigned|signed|long|short)\s+)*[A-Za-z_]\w*(?:\s*\*+)*)\s*\)\s*\(")
KEYWORDS = frozenset({"if", "while", "for", "switch", "return", "sizeof", "defined"})


class Finding(NamedTuple):
    layer: str
    category: str
    severity: str
    file: str
    line: int
    symbol: str
    message: str


def normalize_c_type(raw: str) -> str:
    s = re.sub(r"\b(?:extern|static|inline|__inline|__STATIC_INLINE)\b", "", raw)
    s = re.sub(r"\bVSF_CAL_[A-Z0-9_]+(?:\([^)]*\))?", "", s)
    s = re.sub(r"\s*\*+\s*", lambda m: " " + "*" * m.group(0).count("*") + " ", s)
    return re.sub(r"\s+", " ", s).strip()


def is_c_type_expr(expr: str) -> bool:
    s = normalize_c_type(expr)
    if not s or re.search(r"[^A-Za-z0-9_\s*]", s):
        return False
    tokens = s.replace("*", " ").split()
    has_base = False
    for tok in tokens:
        if tok in QUALIFIERS:
            continue
        if tok in PRIMITIVE_TYPES or RE_STDINT.match(tok) or RE_TYPEDEF.match(tok):
            has_base = True
        else:
            return False
    return has_base


def extract_doc_return_type(rest: str) -> str | None:
    s = rest.strip()
    for pat in (r"^(?P<ty>[^:]{1,64}):(?:\s|$)", r"^\[(?P<ty>[^\]]{1,64})\](?:\s|$)"):
        m = re.match(pat, s)
        if m and is_c_type_expr(m.group("ty")):
            return normalize_c_type(m.group("ty"))
    return None


def types_compatible(doc_type: str, actual_type: str) -> bool:
    d = TYPE_ALIASES.get(normalize_c_type(doc_type), normalize_c_type(doc_type))
    a = TYPE_ALIASES.get(normalize_c_type(actual_type), normalize_c_type(actual_type))
    return d == a


def to_rel_posix(path: Path, root: Path) -> str | None:
    try:
        return path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return None


def in_scope(rel: str, prefixes: tuple[str, ...]) -> bool:
    return not (EXCLUDED_DIRS & set(Path(rel).parts)) and any(rel == p or rel.startswith(p + "/") for p in prefixes)


def iter_headers(root: Path, prefixes: tuple[str, ...]) -> list[Path]:
    out: list[Path] = []
    seen: set[Path] = set()
    for pref in prefixes:
        base = root / pref
        cands = [base] if base.is_file() and base.suffix == ".h" else sorted(base.rglob("*.h")) if base.is_dir() else []
        for h in cands:
            rel, rp = to_rel_posix(h, root), h.resolve()
            if rel and in_scope(rel, prefixes) and rp not in seen:
                seen.add(rp)
                out.append(h)
    return out


def line_lang_section(lines: list[str], line_no: int) -> tuple[int, str | None]:
    idx = min(max(line_no - 1, 0), len(lines) - 1)
    start = idx
    if lines[idx].lstrip().startswith(("//!", "///")):
        while start > 0 and lines[start - 1].lstrip().startswith(("//!", "///")):
            start -= 1
    else:
        while start >= 0 and "/**" not in lines[start] and "/*!" not in lines[start]:
            if "*/" in lines[start] and start != idx:
                return (-1, None)
            start -= 1
        if start < 0:
            return (-1, None)
    lang: str | None = None
    for i in range(start, idx + 1):
        for m in RE_LANG.finditer(lines[i]):
            lang = m.group(1).strip().lower() or None
    return (start + 1, lang)


def _clang_inc_args(root: Path) -> list[str]:
    return [
        "-I", str(STUB_DIR),
        "-I", str(root / "source"),
        "-I", str(root / "source" / "utilities" / "3rd-party" / "PLOOC" / "raw"),
    ]


def _collect_ast_funcs(node: dict, root: Path, out: dict[str, tuple[str, str, int]], cur_file: list[str]) -> None:
    loc = node.get("loc") or {}
    if isinstance(loc, dict):
        f = loc.get("file") or (loc.get("expansionLoc") or {}).get("file")
        if f:
            cur_file[0] = f
    if node.get("kind") == "FunctionDecl":
        name, qtype = node.get("name", ""), (node.get("type") or {}).get("qualType", "")
        if name and "(" in qtype and name not in out:
            ret = normalize_c_type(qtype.split("(", 1)[0])
            if ret:
                rel = to_rel_posix(Path(cur_file[0]), root) if cur_file[0] else ""
                out[name] = (ret, rel or cur_file[0], int(loc.get("line") or 0))
    for ch in node.get("inner") or ():
        if isinstance(ch, dict):
            _collect_ast_funcs(ch, root, out, cur_file)


def run_clang_layer(
    root: Path,
    prefixes: tuple[str, ...],
    clang_bin: str,
    dump_ast: bool = True,
) -> tuple[list[Finding], dict[str, tuple[str, str, int]], int]:
    """Layer 1: Clang -Wdocumentation (+ optional JSON AST FunctionDecl collection)."""
    inc = _clang_inc_args(root)
    res = subprocess.run(
        [clang_bin, "-fsyntax-only", "-Wdocumentation", "-Wdocumentation-pedantic",
         "-Wno-documentation-unknown-command", "-ferror-limit=0", *inc, "-x", "c", "-"],
        input="#include <hal/driver/common/template/vsf_template_usb.h>\n#include <vsf.h>\n", capture_output=True, text=True, encoding="utf-8", errors="replace",
    )
    diags, compile_errors = [], 0
    for ln in res.stderr.splitlines():
        m = RE_CLANG.match(ln)
        if not m:
            continue
        if m.group("sev") in ("error", "fatal error"):
            compile_errors += 1
        else:
            diags.append((m.group("file"), int(m.group("line")), m.group("sev"), m.group("msg"), m.group("flag") or ""))

    cache: dict[Path, list[str]] = {}
    findings: list[Finding] = []
    seen: set[tuple[str, int, str, str]] = set()
    for i, (fpath_s, line, sev, msg, flag) in enumerate(diags):
        if sev != "warning" or not flag.startswith("-Wdocumentation"):
            continue
        fpath = Path(fpath_s)
        rel = to_rel_posix(fpath, root)
        if not rel or not in_scope(rel, prefixes):
            continue
        cat = next((c for kw, c in CLANG_CATS if kw in msg), "doc-other")
        if cat in ("param-duplicate", "doc-duplicate-command"):
            lines = cache.setdefault(fpath.resolve(), fpath.read_text(encoding="utf-8", errors="replace").splitlines())
            blk, lang = line_lang_section(lines, line)
            prev = diags[i + 1] if i + 1 < len(diags) else None
            if prev and prev[2] == "note" and "previous" in prev[3].lower() and to_rel_posix(Path(prev[0]), root) == rel:
                pblk, plang = line_lang_section(lines, prev[1])
                if blk == pblk and lang and plang and lang != plang:
                    continue
            elif lang == "chinese" and blk > 0 and "\\~english" in "\n".join(lines[blk - 1 : line]):
                continue
        key = (rel, line, cat, msg)
        if key not in seen:
            seen.add(key)
            findings.append(Finding("clang", cat, "warning", rel, line, "", msg))

    ast_ret: dict[str, tuple[str, str, int]] = {}
    if dump_ast:
        ast_res = subprocess.run(
            [clang_bin, "-Xclang", "-ast-dump=json", "-fsyntax-only", "-Wno-everything", *inc, "-x", "c", "-"],
            input="#include <hal/driver/common/template/vsf_template_usb.h>\n#include <vsf.h>\n", capture_output=True, text=True, encoding="utf-8", errors="replace",
        )
        if ast_res.stdout.lstrip().startswith("{"):
            try:
                _collect_ast_funcs(json.loads(ast_res.stdout), root, ast_ret, [""])
            except json.JSONDecodeError:
                pass
    return findings, ast_ret, compile_errors


def _strip_parens(expr: str) -> str:
    s = expr.strip()
    while s.startswith("(") and s.endswith(")"):
        d = 0
        if any((d := d + (c == "(") - (c == ")")) == 0 and i < len(s) - 1 for i, c in enumerate(s)):
            break
        s = s[1:-1].strip()
    return s


def _parse_prototypes(headers: list[Path], root: Path) -> dict[str, tuple[str, str, int]]:
    protos: dict[str, tuple[str, str, int]] = {}
    for h in headers:
        rel, in_blk = to_rel_posix(h, root) or h.as_posix(), False
        for lineno, raw in enumerate(h.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            s = raw.strip()
            if in_blk:
                in_blk = "*/" not in s
                continue
            if s.startswith("/*"):
                in_blk = "*/" not in s
                continue
            if not s or s.startswith(("//", "#", "typedef ")):
                continue
            m = RE_PROTO.match(s)
            if m and m.group("name") not in KEYWORDS and m.group("name") not in protos:
                ret = normalize_c_type(m.group("ret"))
                if is_c_type_expr(ret):
                    protos[m.group("name")] = (ret, rel, lineno)
    return protos


def _extract_blocks(lines: list[str]) -> list[tuple[int, int, list[str]]]:
    blocks, i, n = [], 0, len(lines)
    while i < n:
        s = lines[i].lstrip()
        if s.startswith(("/**", "/*!")) and not s.startswith(("/**<", "/*!<", "/***")):
            j = i if "*/" in s[3:] else next((k for k in range(i + 1, n) if "*/" in lines[k]), -1)
            if j < 0:
                break
            blocks.append((i + 1, j + 1, lines[i : j + 1]))
            i = j + 1
        else:
            i += 1
    return blocks


def _attached_decl(lines: list[str], end_line: int) -> tuple[str, str, str, int] | None:
    i, n = end_line, len(lines)
    while i < n:
        s = lines[i].strip()
        if not s or re.match(r"^(?:VSF_CAL_[A-Z0-9_]+(?:\([^)]*\))?|__attribute__\s*\(\(.*\)\))\s*$", s):
            i += 1
            continue
        if s.startswith(("//", "/*", "typedef ", "struct ", "enum ", "union ", "def_class", "dcl_class", "declare_class")):
            return None
        if s.startswith("#"):
            full, k = s, i
            while full.endswith("\\") and k + 1 < n:
                full, k = full[:-1].rstrip() + " " + lines[k + 1].strip(), k + 1
            m = RE_MACRO.match(full)
            return ("macro", m.group("name"), f"{m.group('params')}||{m.group('body').strip()}", i + 1) if m else None
        cand = s if "(" in s or i + 1 >= n else s + " " + lines[i + 1].strip()
        m = RE_PROTO.match(cand)
        if m and m.group("name") not in KEYWORDS and is_c_type_expr(m.group("ret")):
            return ("func", m.group("name"), normalize_c_type(m.group("ret")), i + 1)
        return None
    return None


def _resolve_macro_ret(body: str, funcs: dict[str, tuple[str, str, int]]) -> tuple[str | None, str]:
    expr = _strip_parens(body)
    if not expr or expr.startswith(("do ", "do{")) or ";" in expr:
        return (None, "")
    mc = RE_CAST.match(expr)
    if mc and is_c_type_expr(mc.group("cast")):
        ty = normalize_c_type(mc.group("cast"))
        return (ty, f"explicit cast `({ty})`")
    m = RE_CALL.match(expr)
    if m and m.group("callee") in funcs:
        ty, sf, sl = funcs[m.group("callee")]
        return (ty, f"calls `{m.group('callee')}()` returning `{ty}` ({sf}:{sl})")
    return (None, "")


def run_ast_layer(
    root: Path,
    prefixes: tuple[str, ...],
    ast_ret: dict[str, tuple[str, str, int]],
) -> list[Finding]:
    """Layer 2: AST/prototype `@return` drift, wrapper macro `@return`/`@param` drift, bilingual parity."""
    headers = iter_headers(root, prefixes)
    funcs = {**_parse_prototypes(headers, root), **ast_ret}
    findings: list[Finding] = []
    for h in headers:
        rel = to_rel_posix(h, root)
        if not rel:
            continue
        lines = h.read_text(encoding="utf-8", errors="replace").splitlines()
        for start, end, blk in _extract_blocks(lines):
            attached = _attached_decl(lines, end)
            lang, lret, lparam = "default", {}, {}
            for off, raw in enumerate(blk):
                if lm := RE_LANG.search(raw):
                    lang = lm.group(1).strip().lower() or "default"
                if (rm := RE_RET_TAG.search(raw)) and (ty := extract_doc_return_type(rm.group("rest"))):
                    lret.setdefault(lang, []).append((start + off, ty))
                if pm := RE_PARAM_TAG.search(raw):
                    lparam.setdefault(lang, []).append((start + off, pm.group("name")))

            if "english" in lret and "chinese" in lret:
                (el, et), (zl, zt) = lret["english"][0], lret["chinese"][0]
                if not types_compatible(et, zt):
                    findings.append(Finding(
                        "bilingual", "bilingual-return-drift", "error", rel, zl, attached[1] if attached else "",
                        f"bilingual @return mismatch: \\~english `{et}` (line {el}) vs \\~chinese `{zt}`",
                    ))
            if not attached:
                continue
            kind, name, payload, dline = attached
            if kind == "func":
                actual = ast_ret[name][0] if name in ast_ret else payload
                ev = f"prototype/AST `{name}()` returns `{actual}` (line {dline})"
                for lg, items in lret.items():
                    for ln, ty in items:
                        if not types_compatible(ty, actual):
                            findings.append(Finding("ast-return", "return-type-drift", "error", rel, ln, name, f"@return `{ty}` ({lg}) != {ev}"))
            else:
                pstr, body = payload.split("||", 1)
                mret, ev = _resolve_macro_ret(body, funcs)
                if mret:
                    for lg, items in lret.items():
                        for ln, ty in items:
                            if not types_compatible(ty, mret):
                                findings.append(Finding("ast-return", "return-type-drift", "error", rel, ln, name, f"@return `{ty}` ({lg}) for macro `{name}()` != {ev}"))
                if "..." not in pstr and "__VA_ARGS__" not in body:
                    pset = {p.strip() for p in pstr.split(",") if p.strip()}
                    aliases = {p.lstrip("_").lower() for p in pset}
                    for lg, items in lparam.items():
                        for ln, pn in items:
                            if pn not in pset and pn.lstrip("_").lower() not in aliases:
                                findings.append(Finding("ast-param", "macro-param-drift", "warning", rel, ln, name, f"@param `{pn}` ({lg}) not in macro `{name}({pstr.strip()})` (line {dline})"))
    return findings


def run_doxygen_layer(root: Path, prefixes: tuple[str, ...], dox_bin: str) -> list[Finding]:
    """Layer 3: Doxygen CLI via stdin (zero temp files)."""
    doxyfile = root / "test" / "ci" / "Doxyfile.ci"
    base_cfg = doxyfile.read_text(encoding="utf-8") if doxyfile.is_file() else ""
    inputs = " ".join(f'"{(root / p).as_posix()}"' for p in prefixes)
    cfg = f"{base_cfg}\nINPUT = {inputs}\nGENERATE_HTML = NO\nGENERATE_LATEX = NO\nWARNINGS = YES\nWARN_IF_DOC_ERROR = YES\n"
    res = subprocess.run([dox_bin, "-"], input=cfg, cwd=str(root), capture_output=True, text=True, encoding="utf-8", errors="replace")
    findings, seen = [], set()
    for raw in res.stderr.splitlines():
        m = RE_DOX.match(raw.strip())
        if not m:
            continue
        rel = to_rel_posix(Path(m.group("file")), root)
        if not rel or not in_scope(rel, prefixes):
            continue
        line, msg = int(m.group("line")), m.group("msg").strip()
        if (rel, line, msg) in seen:
            continue
        seen.add((rel, line, msg))
        low = msg.lower()
        cat = "doxygen-ref" if "reference" in low else ("doxygen-group" if "group" in low else "doxygen-warn")
        findings.append(Finding("doxygen", cat, "warning", rel, line, "", msg))
    return findings


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="VSF 3-layer Doxygen CI checker.")
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    ap.add_argument("--paths", nargs="+", default=list(DEFAULT_PATHS))
    ap.add_argument("--clang", default=None)
    ap.add_argument("--doxygen", default=None)
    ap.add_argument("--require-doxygen", action="store_true")
    ap.add_argument("--fail-on", choices=("none", "errors", "all"), default="errors")
    args = ap.parse_args(argv)

    root, prefixes = args.root.resolve(), tuple(p.replace("\\", "/").strip("/") for p in args.paths)
    findings, ast_ret, status, compile_errors = [], {}, {}, 0

    clang_bin = args.clang or shutil.which("clang")
    if clang_bin:
        l1, ast_ret, compile_errors = run_clang_layer(root, prefixes, clang_bin, dump_ast=True)
        findings.extend(l1)
        status["layer1_clang"] = f"ran (findings={len(l1)}, ast_funcs={len(ast_ret)}, compile_errors={compile_errors})"
    else:
        status["layer1_clang"] = "skipped (clang not found)"

    l2 = run_ast_layer(root, prefixes, ast_ret)
    findings.extend(l2)
    status["layer2_ast"] = f"ran (findings={len(l2)})"

    dox_bin = args.doxygen or shutil.which("doxygen")
    if dox_bin:
        l3 = run_doxygen_layer(root, prefixes, dox_bin)
        findings.extend(l3)
        status["layer3_doxygen"] = f"ran (findings={len(l3)})"
    elif args.require_doxygen:
        print("ERROR: --require-doxygen set, but `doxygen` not found in PATH.", file=sys.stderr)
        return 2
    else:
        status["layer3_doxygen"] = "skipped (doxygen not found)"

    findings.sort(key=lambda f: (f.file, f.line, f.layer, f.category))
    errs = sum(1 for f in findings if f.severity == "error")
    print("=== VSF Doxygen CI Check ===")
    for k, v in status.items():
        print(f"  {k}: {v}")
    print(f"Total: {len(findings)} (errors={errs}, warnings={len(findings) - errs}) {dict(Counter(f.category for f in findings))}")
    for f in findings:
        sym = f" [{f.symbol}]" if f.symbol else ""
        print(f"{f.file}:{f.line}: {f.severity}: [{f.layer}/{f.category}]{sym} {f.message}")
    return 1 if (args.fail_on == "all" and (findings or compile_errors)) or (args.fail_on == "errors" and (errs > 0 or compile_errors > 0)) else 0


if __name__ == "__main__":
    raise SystemExit(main())
