"""Native-tool (ast-grep + line-count) test-quality ratchet gate for `test/**/*.c`.

Enforces three shrink-only invariants across all first-party C test files:
  1. File line count <= 800 lines for new `test/**/*.c` files; pre-existing
     oversized files are locked in `file_line_waivers` (shrink-only, STALE error).
  2. Function length <= 120 lines via native `ast-grep` rule
     (`script/qa/ast_grep/test-function-definitions.yml`); pre-existing
     oversized functions are locked in `func_line_waivers` (shrink-only, STALE error).
  3. Zero 0-assertion test cases (`test_*` / `*_case_*`) via native `ast-grep` rule
     (`script/qa/ast_grep/test-zero-assertion-case.yml`); legacy cases are
     locked in `zero_assertion_waivers` (shrink-only, STALE error).
"""
from __future__ import annotations

import argparse
import concurrent.futures
from dataclasses import dataclass
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from typing import Any

REPO = Path(__file__).resolve().parents[2]
RULES_DIR = REPO / "script" / "qa" / "ast_grep"
DEFAULT_BASELINE = Path(__file__).resolve().with_name("test_quality_baseline.json")

MAX_FILE_LINES = 800
MAX_FUNC_LINES = 120
FUNC_DEF_RULE = "test-function-definitions.yml"
ZERO_ASSERT_RULE = "test-zero-assertion-case.yml"

_EXCLUDE_DIR_PARTS = frozenset({
    ".git",
    ".scratch",
    "build",
    "cmake-build",
    "__pycache__",
})
_ALLOW_RE = re.compile(r"//\s*vsf-qa:\s*allow-([a-z0-9-]+)\s*\(([^)]+)\)")


@dataclass(frozen=True)
class GateResult:
    passed: bool
    violations: tuple[str, ...]
    stale: tuple[str, ...]
    stats: dict[str, Any]


def find_ast_grep_bin() -> str:
    for name in ("ast-grep", "sg"):
        cand = shutil.which(name)
        if cand:
            return cand
    raise RuntimeError("ast-grep (or sg) binary not found on PATH")


def _require_ast_grep_for_pytest() -> str:
    try:
        return find_ast_grep_bin()
    except RuntimeError as exc:
        import pytest
        pytest.skip(str(exc))
        raise  # pragma: no cover


def _is_excluded(rel_parts: tuple[str, ...]) -> bool:
    return any(p in _EXCLUDE_DIR_PARTS or p.startswith(".cmake_build") for p in rel_parts[:-1])


def _norm_rel(raw_file: str, root: Path) -> str:
    p = Path(raw_file)
    if p.is_absolute():
        try:
            return p.resolve().relative_to(root.resolve()).as_posix()
        except ValueError:
            return p.as_posix()
    return raw_file.replace("\\", "/").lstrip("./")


def scan_test_file_lines(root: Path) -> dict[str, int]:
    tests_dir = root / "test"
    if not tests_dir.is_dir():
        return {}
    counts: dict[str, int] = {}
    for path in sorted(tests_dir.rglob("*.c")):
        if not path.is_file():
            continue
        rel = path.relative_to(root).as_posix()
        if _is_excluded(tuple(rel.split("/"))):
            continue
        counts[rel] = len(path.read_text(encoding="utf-8", errors="replace").splitlines())
    return counts


def _is_suppressed(file_path: Path, line_1based: int, rule_id: str, cache: dict[Path, list[str]]) -> bool:
    if file_path not in cache:
        try:
            cache[file_path] = file_path.read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError:
            cache[file_path] = []
    lines = cache[file_path]
    for idx in (line_1based - 1, line_1based - 2):
        if 0 <= idx < len(lines):
            for m in _ALLOW_RE.finditer(lines[idx]):
                if m.group(1) == rule_id and m.group(2).strip():
                    return True
    return False


def _run_ast_grep(ast_grep_bin: str, rule_path: Path, root: Path) -> list[dict[str, Any]]:
    tests_dir = root / "test"
    if not tests_dir.is_dir():
        return []
    proc = subprocess.run(
        [ast_grep_bin, "scan", "-r", str(rule_path), "--json=compact", "test"],
        cwd=str(root),
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )
    if proc.returncode not in (0, 1):
        raise RuntimeError(f"ast-grep failed (rc={proc.returncode}) for {rule_path.name}: {proc.stderr[:400]}")
    raw = proc.stdout.strip()
    if not raw:
        return []
    data = json.loads(raw)
    if not isinstance(data, list):
        raise RuntimeError(f"ast-grep returned non-list JSON for {rule_path.name}")
    return data


def scan_test_ast_metrics(
    root: Path,
    rules_dir: Path = RULES_DIR,
    ast_grep_bin: str | None = None,
) -> tuple[dict[str, int], dict[str, int], int]:
    """Return (func_lines_map, zero_assert_lines_map, suppressed_count)."""
    sg_bin = ast_grep_bin or find_ast_grep_bin()
    line_cache: dict[Path, list[str]] = {}
    suppressed = 0

    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        fut_defs = pool.submit(_run_ast_grep, sg_bin, rules_dir / FUNC_DEF_RULE, root)
        fut_zero = pool.submit(_run_ast_grep, sg_bin, rules_dir / ZERO_ASSERT_RULE, root)
        raw_defs = fut_defs.result()
        raw_zero = fut_zero.result()

    func_lines: dict[str, int] = {}
    for m in raw_defs:
        rel = _norm_rel(m.get("file", ""), root)
        if not rel.endswith(".c") or _is_excluded(tuple(rel.split("/"))):
            continue
        rng = m.get("range", {})
        start_line = int(rng.get("start", {}).get("line", 0)) + 1
        end_line = int(rng.get("end", {}).get("line", 0)) + 1
        span = end_line - start_line + 1
        fn = m.get("metaVariables", {}).get("single", {}).get("FN", {}).get("text", "")
        if not fn:
            continue
        if _is_suppressed(root / rel, start_line, "test-oversized-function", line_cache):
            suppressed += 1
            continue
        key = f"{rel}::{fn}"
        if span > func_lines.get(key, 0):
            func_lines[key] = span

    zero_asserts: dict[str, int] = {}
    for m in raw_zero:
        rel = _norm_rel(m.get("file", ""), root)
        if not rel.endswith(".c") or _is_excluded(tuple(rel.split("/"))):
            continue
        start_line = int(m.get("range", {}).get("start", {}).get("line", 0)) + 1
        fn = m.get("metaVariables", {}).get("single", {}).get("FN", {}).get("text", "")
        if not fn:
            continue
        if _is_suppressed(root / rel, start_line, "test-zero-assertion-case", line_cache):
            suppressed += 1
            continue
        zero_asserts[f"{rel}::{fn}"] = start_line

    return func_lines, zero_asserts, suppressed


def build_baseline(
    root: Path,
    rules_dir: Path = RULES_DIR,
    *,
    max_file_lines: int = MAX_FILE_LINES,
    max_func_lines: int = MAX_FUNC_LINES,
    ast_grep_bin: str | None = None,
) -> dict[str, Any]:
    file_lines = scan_test_file_lines(root)
    func_lines, zero_asserts, _ = scan_test_ast_metrics(root, rules_dir, ast_grep_bin=ast_grep_bin)
    return {
        "schema_version": 1,
        "policy": "shrink_only_strict_stale",
        "max_file_lines": max_file_lines,
        "max_func_lines": max_func_lines,
        "file_line_waivers": {
            rel: n for rel, n in sorted(file_lines.items()) if n > max_file_lines
        },
        "func_line_waivers": {
            key: n for key, n in sorted(func_lines.items()) if n > max_func_lines
        },
        "zero_assertion_waivers": sorted(zero_asserts.keys()),
    }


def _check_numeric_ratchet(
    label: str,
    actual_map: dict[str, int],
    waivers: dict[str, int],
    limit: int,
) -> tuple[list[str], list[str]]:
    violations: list[str] = []
    stale: list[str] = []
    for key, actual in sorted(actual_map.items()):
        if key in waivers:
            cap = int(waivers[key])
            if actual > cap:
                violations.append(f"waived {label} grew: {key} ({actual} > cap {cap})")
            elif actual < cap:
                stale.append(f"STALE {label} waiver: {key} (cap={cap}, actual={actual})")
        elif actual > limit:
            violations.append(f"new/unwaived {label} exceeds {limit} lines: {key} ({actual} lines)")
    for key, cap in sorted(waivers.items()):
        if key not in actual_map:
            stale.append(f"STALE {label} waiver (no longer present): {key} (cap={cap})")
    return violations, stale


def evaluate_test_quality(
    root: Path,
    baseline: dict[str, Any],
    rules_dir: Path = RULES_DIR,
    *,
    strict_stale: bool = True,
    ast_grep_bin: str | None = None,
) -> GateResult:
    max_file_lines = int(baseline.get("max_file_lines", MAX_FILE_LINES))
    max_func_lines = int(baseline.get("max_func_lines", MAX_FUNC_LINES))
    file_waivers = {k: int(v) for k, v in baseline.get("file_line_waivers", {}).items()}
    func_waivers = {k: int(v) for k, v in baseline.get("func_line_waivers", {}).items()}
    zero_waivers = set(baseline.get("zero_assertion_waivers", []))

    file_lines = scan_test_file_lines(root)
    func_lines, zero_asserts, suppressed = scan_test_ast_metrics(root, rules_dir, ast_grep_bin=ast_grep_bin)

    violations: list[str] = []
    stale: list[str] = []

    v_file, s_file = _check_numeric_ratchet("test file", file_lines, file_waivers, max_file_lines)
    v_func, s_func = _check_numeric_ratchet("test function", func_lines, func_waivers, max_func_lines)
    violations.extend(v_file)
    violations.extend(v_func)
    stale.extend(s_file)
    stale.extend(s_func)

    for key, line_no in sorted(zero_asserts.items()):
        if key not in zero_waivers:
            violations.append(f"new/unwaived 0-assertion test function: {key} (line {line_no})")
    for key in sorted(zero_waivers):
        if key not in zero_asserts:
            stale.append(f"STALE zero_assertion_waiver (no longer flagged): {key}")

    passed = (len(violations) == 0) and (not strict_stale or len(stale) == 0)
    stats = {
        "total_test_files": len(file_lines),
        "oversized_files": sum(1 for n in file_lines.values() if n > max_file_lines),
        "total_test_functions": len(func_lines),
        "oversized_functions": sum(1 for n in func_lines.values() if n > max_func_lines),
        "zero_assertion_cases": len(zero_asserts),
        "suppressed": suppressed,
        "violations": len(violations),
        "stale": len(stale),
    }
    return GateResult(passed=passed, violations=tuple(violations), stale=tuple(stale), stats=stats)


_UTF8_BOM = b"\xef\xbb\xbf"
_UTF8_3B_RE = re.compile(rb"[\xe0-\xef][\x80-\xbf]{2}")


def _git_ro(repo_root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", "--no-optional-locks", "-C", str(repo_root), *args],
        capture_output=True, text=True, encoding="utf-8", errors="replace", check=False,
    )


def _git_ro_bytes(repo_root: Path, *args: str, stdin: bytes | None = None) -> subprocess.CompletedProcess[bytes]:
    return subprocess.run(
        ["git", "--no-optional-locks", "-C", str(repo_root), *args],
        input=stdin, capture_output=True, check=False,
    )


def _read_git_blobs(repo_root: Path, shas: list[str]) -> dict[str, bytes]:
    uniq = [s for s in dict.fromkeys(shas) if s and set(s) != {"0"}]
    if not uniq:
        return {}
    r = _git_ro_bytes(repo_root, "cat-file", "--batch", stdin=("\n".join(uniq) + "\n").encode("ascii"))
    if r.returncode != 0:
        return {}
    blobs, buf, pos, n = {}, r.stdout, 0, len(r.stdout)
    while pos < n and (nl := buf.find(b"\n", pos)) != -1:
        parts = buf[pos:nl].decode("ascii", errors="replace").split()
        pos = nl + 1
        if len(parts) == 3 and parts[1] == "blob":
            sz = int(parts[2])
            blobs[parts[0]] = buf[pos : pos + sz]
            pos += sz + 1
    return blobs


def _classify_eol(data: bytes) -> str:
    crlf = data.count(b"\r\n")
    lf = data.count(b"\n") - crlf
    if crlf and not lf:
        return "pure_crlf"
    if lf and not crlf:
        return "pure_lf"
    return "mixed" if (crlf and lf) else "none"


def _is_utf8(data: bytes) -> bool:
    try:
        data.decode("utf-8")
        return True
    except UnicodeDecodeError:
        return False


def _is_mixed_or_corrupted_non_utf8(data: bytes) -> bool:
    if _UTF8_BOM in data[1:] or b"\xef\xbf\xbd" in data:
        return True
    lines = data.splitlines()
    has_bad = any(not ln.isascii() and not _is_utf8(ln) for ln in lines)
    if has_bad and any(_UTF8_3B_RE.search(ln) and _is_utf8(ln) for ln in lines):
        return True
    try:
        data.decode("gbk")
        return False
    except UnicodeDecodeError:
        return has_bad and any(not ln.isascii() and _is_utf8(ln) for ln in lines)


def check_eol_encoding_pair(rel: str, base_bytes: bytes, target_bytes: bytes) -> list[str]:
    """Check EOL, UTF-8 BOM, and encoding preservation between base and target bytes."""
    if b"\x00" in base_bytes or b"\x00" in target_bytes:
        return []
    errs: list[str] = []
    b_eol, t_eol = _classify_eol(base_bytes), _classify_eol(target_bytes)
    if b_eol == "pure_crlf" and t_eol != "pure_crlf":
        errs.append(f"[EOL_PRESERVATION_VIOLATION] {rel}: base is pure CRLF; modified file must remain pure CRLF (got {t_eol})")
    elif b_eol == "pure_lf" and t_eol != "pure_lf":
        errs.append(f"[EOL_PRESERVATION_VIOLATION] {rel}: base is pure LF; modified file must remain pure LF (got {t_eol})")
    b_bom, t_bom = base_bytes.startswith(_UTF8_BOM), target_bytes.startswith(_UTF8_BOM)
    if b_bom != t_bom:
        tag = "ENCODING_BOM_ADDED" if t_bom else "ENCODING_BOM_REMOVED"
        errs.append(f"[{tag}] {rel}: {'added unexpected' if t_bom else 'removed existing'} UTF-8 BOM")
    b_u8, t_u8 = _is_utf8(base_bytes), _is_utf8(target_bytes)
    if b_u8 and not t_u8:
        errs.append(f"[ENCODING_UTF8_BROKEN] {rel}: base was valid UTF-8/ASCII; modified file is no longer valid UTF-8")
    elif not b_u8 and t_u8 and not target_bytes.isascii() and not _is_mixed_or_corrupted_non_utf8(base_bytes):
        errs.append(f"[ENCODING_NON_UTF8_REENCODED] {rel}: base was non-UTF-8; preserve existing encoding instead of re-encoding to UTF-8")
    return errs


def check_eol_encoding_preservation(
    root: Path, *, base_ref: str | None = None, target_ref: str | None = None, staged: bool = False
) -> tuple[int, list[str]]:
    """Verify EOL, UTF-8 BOM, and encoding preservation for modified existing text files."""
    if not (root / ".git").exists() or _git_ro(root, "rev-parse", "--verify", "--quiet", "HEAD").returncode != 0:
        return 0, []
    if staged:
        diff_args = ["diff", "--cached", "--ignore-submodules=all", "--no-abbrev", "--raw", "-z", "--diff-filter=M"]
    else:
        tgt = target_ref or "HEAD"
        if base_ref is not None:
            mb = _git_ro(root, "merge-base", base_ref, tgt)
            base = mb.stdout.strip() if mb.returncode == 0 and mb.stdout.strip() else base_ref
        else:
            base = tgt
            for cand in ("origin/master", "master"):
                if _git_ro(root, "rev-parse", "--verify", "--quiet", cand).returncode == 0:
                    mb = _git_ro(root, "merge-base", cand, tgt)
                    if mb.returncode == 0 and mb.stdout.strip():
                        base = mb.stdout.strip()
                        break
        diff_args = ["diff", "--ignore-submodules=all", "--no-abbrev", "--raw", "-z", "--diff-filter=M", base, *([target_ref] if target_ref else [])]

    r = _git_ro_bytes(root, *diff_args)
    if r.returncode != 0:
        return 0, [f"[EOL_ENCODING_GIT_ERROR] git diff failed (rc={r.returncode}): {r.stderr.decode('utf-8', 'replace').strip()}"]

    parts, entries, i = r.stdout.split(b"\x00"), [], 0
    while i + 1 < len(parts):
        if not parts[i]:
            i += 1
            continue
        fields = parts[i].decode("ascii", errors="replace").split()
        path = parts[i + 1].decode("utf-8", errors="replace")
        i += 2
        if len(fields) >= 4 and fields[0].lstrip(":") in {"100644", "100755"} and fields[1] in {"100644", "100755"}:
            entries.append((fields[2], fields[3], path))
    if not entries:
        return 0, []

    need_target_blob = staged or target_ref is not None
    blobs = _read_git_blobs(root, [s for o, n, _ in entries for s in ((o, n) if need_target_blob else (o,))])
    errors: list[str] = []
    for old_sha, new_sha, rel in entries:
        base_bytes = blobs.get(old_sha)
        target_bytes = blobs.get(new_sha) if need_target_blob else ((root / rel).read_bytes() if (root / rel).is_file() else None)
        if base_bytes is None:
            errors.append(f"[EOL_ENCODING_GIT_ERROR] {rel}: missing base blob {old_sha}")
        elif target_bytes is not None:
            errors.extend(check_eol_encoding_pair(rel, base_bytes, target_bytes))
        elif need_target_blob:
            errors.append(f"[EOL_ENCODING_GIT_ERROR] {rel}: missing target blob {new_sha}")
    return len(entries), errors


def _selftest_eol_encoding() -> int:
    with tempfile.TemporaryDirectory(prefix="vsf_eol_selftest_") as td:
        repo = Path(td)
        def _g(*a: str) -> None:
            subprocess.run(["git", "-c", "commit.gpgsign=false", "-c", "core.hooksPath=", *a], cwd=repo, check=True, capture_output=True)
        _g("init", "-q", "-b", "master")
        _g("config", "user.name", "selftest")
        _g("config", "user.email", "selftest@example.com")
        (repo / "crlf.c").write_bytes(b"int a = 1;\r\nint b = 2;\r\n")
        (repo / "lf.c").write_bytes(b"int a = 1;\nint b = 2;\n")
        (repo / "mixed.c").write_bytes(b"int a = 1;\r\nint b = 2;\n")
        (repo / "gbk.c").write_bytes("// 中文GBK注释\nint a = 1;\n".encode("gbk"))
        _g("add", ".")
        _g("commit", "-q", "-m", "base")
        _g("checkout", "-q", "-b", "pr/test")

        # Positive: preserve CRLF/LF/GBK and normalize mixed -> LF
        (repo / "crlf.c").write_bytes(b"int a = 1;\r\nint b = 3;\r\n")
        (repo / "lf.c").write_bytes(b"int a = 1;\nint b = 3;\n")
        (repo / "mixed.c").write_bytes(b"int a = 1;\nint b = 2;\n")
        (repo / "gbk.c").write_bytes("// 中文GBK注释\nint a = 2;\n".encode("gbk"))
        _g("add", ".")
        _g("commit", "-q", "-m", "good edits")
        cnt, errs = check_eol_encoding_preservation(repo, base_ref="master", target_ref="HEAD")
        assert cnt == 4 and not errs, (cnt, errs)

        # Negative checks via check_eol_encoding_pair + git CLI
        assert any("EOL_PRESERVATION_VIOLATION" in e for e in check_eol_encoding_pair("x.c", b"a\r\nb\r\n", b"a\nb\n"))
        assert any("EOL_PRESERVATION_VIOLATION" in e for e in check_eol_encoding_pair("x.c", b"a\nb\n", b"a\r\nb\r\n"))
        assert any("EOL_PRESERVATION_VIOLATION" in e for e in check_eol_encoding_pair("x.c", b"a\r\nb\r\n", b"a\r\nb\n"))
        assert not check_eol_encoding_pair("x.c", b"a\r\nb\n", b"a\r\nb\r\n")
        assert any("ENCODING_BOM_ADDED" in e for e in check_eol_encoding_pair("x.c", b"a\n", b"\xef\xbb\xbfa\n"))
        assert any("ENCODING_BOM_REMOVED" in e for e in check_eol_encoding_pair("x.c", b"\xef\xbb\xbfa\n", b"a\n"))
        assert any("ENCODING_UTF8_BROKEN" in e for e in check_eol_encoding_pair("x.c", b"// ok\n", "// 中文\n".encode("gbk")))
        assert any("ENCODING_NON_UTF8_REENCODED" in e for e in check_eol_encoding_pair("x.c", "// 中文GBK注释\n".encode("gbk"), "// 中文GBK注释\n".encode("utf-8")))
        assert not check_eol_encoding_pair("x.c", "// 混杂UTF8\n".encode("utf-8") + "// 混杂GBK\n".encode("gbk"), "// 统一UTF8\n".encode("utf-8"))

        (repo / "crlf.c").write_bytes(b"int a = 1;\nint b = 3;\n")
        _g("add", "crlf.c")
        _g("commit", "-q", "-m", "bad flip")
        _, bad_errs = check_eol_encoding_preservation(repo, base_ref="master", target_ref="HEAD")
        assert any("EOL_PRESERVATION_VIOLATION" in e and "crlf.c" in e for e in bad_errs), bad_errs
    print("[eol-encoding] SELFTEST PASS")
    return 0


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Native ast-grep + line-count test-quality ratchet gate")
    ap.add_argument("--root", type=Path, default=REPO)
    ap.add_argument("--rules-dir", type=Path, default=RULES_DIR)
    ap.add_argument("--baseline", type=Path, default=DEFAULT_BASELINE)
    ap.add_argument("--write-baseline", action="store_true")
    ap.add_argument("--no-strict-stale", action="store_true")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--check-eol-encoding", action="store_true", help="Check EOL/BOM/encoding preservation on modified existing text files")
    ap.add_argument("--base", default=None, help="Git base ref for --check-eol-encoding")
    ap.add_argument("--target", default=None, help="Git target ref for --check-eol-encoding (default: working tree)")
    ap.add_argument("--staged", action="store_true", help="Check staged modified files (--cached) in --check-eol-encoding")
    ap.add_argument("--selftest-eol-encoding", action="store_true", help="Run built-in EOL/encoding preservation self-test")
    args = ap.parse_args(argv)

    if args.selftest_eol_encoding:
        return _selftest_eol_encoding()

    if args.check_eol_encoding:
        checked, errs = check_eol_encoding_preservation(args.root, base_ref=args.base, target_ref=args.target, staged=args.staged)
        if args.json:
            print(json.dumps({"passed": not errs, "checked": checked, "violations": errs}, indent=2))
        else:
            print(f"[eol-encoding] {'PASS' if not errs else 'FAIL'}: checked={checked}, violations={len(errs)}")
            for item in errs:
                print(f"  [VIOLATION] {item}", file=sys.stderr)
        return 0 if not errs else 1

    if args.write_baseline:
        payload = build_baseline(args.root, args.rules_dir)
        args.baseline.parent.mkdir(parents=True, exist_ok=True)
        args.baseline.write_text(json.dumps(payload, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(
            f"[test-quality] wrote {args.baseline}: "
            f"file_waivers={len(payload['file_line_waivers'])} "
            f"func_waivers={len(payload['func_line_waivers'])} "
            f"zero_assert_waivers={len(payload['zero_assertion_waivers'])}"
        )
        return 0

    baseline = json.loads(args.baseline.read_text(encoding="utf-8"))
    res = evaluate_test_quality(
        args.root,
        baseline,
        args.rules_dir,
        strict_stale=not args.no_strict_stale,
    )
    if args.json:
        print(json.dumps({"passed": res.passed, "violations": res.violations, "stale": res.stale, "stats": res.stats}, indent=2))
    else:
        st = res.stats
        print(
            f"[test-quality] {'PASS' if res.passed else 'FAIL'}: "
            f"files={st['total_test_files']} (>800L: {st['oversized_files']}), "
            f"funcs={st['total_test_functions']} (>120L: {st['oversized_functions']}), "
            f"zero_assert={st['zero_assertion_cases']}, "
            f"violations={st['violations']}, stale={st['stale']}"
        )
        for item in res.violations:
            print(f"  [VIOLATION] {item}", file=sys.stderr)
        for item in res.stale:
            print(f"  [STALE]     {item}", file=sys.stderr)
    return 0 if res.passed else 1


# ---------------------------------------------------------------------------
# Pytest gate + positive / negative unit tests
# ---------------------------------------------------------------------------


def _write_test_c(root: Path, rel: str, content: str) -> Path:
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


def _pad_body(lines: int, body_stmt: str = "x++;") -> str:
    return "\n".join(f"    {body_stmt}" for _ in range(lines))


def test_committed_baseline_schema_and_monotonic_caps() -> None:
    assert DEFAULT_BASELINE.is_file(), f"Missing baseline: {DEFAULT_BASELINE}"
    data = json.loads(DEFAULT_BASELINE.read_text(encoding="utf-8"))
    assert data["schema_version"] == 1
    assert data["policy"] == "shrink_only_strict_stale"
    assert data["max_file_lines"] == 800
    assert data["max_func_lines"] == 120
    assert all(v > 800 for v in data["file_line_waivers"].values())
    assert all(v > 120 for v in data["func_line_waivers"].values())
    assert list(data["file_line_waivers"].keys()) == sorted(data["file_line_waivers"].keys())
    assert list(data["func_line_waivers"].keys()) == sorted(data["func_line_waivers"].keys())
    assert data["zero_assertion_waivers"] == sorted(data["zero_assertion_waivers"])


def test_real_repo_test_quality_ratchet_passes() -> None:
    sg_bin = _require_ast_grep_for_pytest()
    baseline = json.loads(DEFAULT_BASELINE.read_text(encoding="utf-8"))
    res = evaluate_test_quality(REPO, baseline, RULES_DIR, strict_stale=True, ast_grep_bin=sg_bin)
    assert res.passed, f"violations={res.violations}\nstale={res.stale}"


def test_catches_new_801_line_file_and_allows_800_line_file(tmp_path: Path) -> None:
    sg_bin = _require_ast_grep_for_pytest()
    _write_test_c(
        tmp_path,
        "test/unit/test_ok_800.c",
        "\n".join(["void test_ok(void) { assert(1); }"] + ["/* pad */"] * 799) + "\n",
    )
    base = build_baseline(tmp_path, RULES_DIR, ast_grep_bin=sg_bin)
    assert base["file_line_waivers"] == {}
    assert evaluate_test_quality(tmp_path, base, RULES_DIR, ast_grep_bin=sg_bin).passed

    _write_test_c(
        tmp_path,
        "test/unit/test_too_big_801.c",
        "\n".join(["void test_big(void) { assert(1); }"] + ["/* pad */"] * 800) + "\n",
    )
    res = evaluate_test_quality(tmp_path, base, RULES_DIR, ast_grep_bin=sg_bin)
    assert not res.passed
    assert any("test_too_big_801.c (801 lines)" in v for v in res.violations), res.violations


def test_catches_new_zero_assertion_test_and_ignores_fake_comments_or_strings(tmp_path: Path) -> None:
    sg_bin = _require_ast_grep_for_pytest()
    _write_test_c(
        tmp_path,
        "test/unit/test_good.c",
        "void test_has_vsf_assert(vsf_test_ctx_t *test) { VSF_TEST_ASSERT_EQ_CTX(test, 1, 1); }\n"
        "static void __mod_case_ok(void) { assert(1 == 1); }\n"
        "static void test_callback_helper(void *target, int evt) { (void)target; (void)evt; }\n"
        "// vsf-qa: allow-test-zero-assertion-case (intentional smoke)\n"
        "void test_suppressed_smoke(void) { do_init(); }\n",
    )
    base = build_baseline(tmp_path, RULES_DIR, ast_grep_bin=sg_bin)
    assert base["zero_assertion_waivers"] == []
    good_res = evaluate_test_quality(tmp_path, base, RULES_DIR, ast_grep_bin=sg_bin)
    assert good_res.passed and good_res.stats["suppressed"] == 1

    _write_test_c(
        tmp_path,
        "test/unit/test_bad_zero.c",
        "void test_smoke_no_assert(void) { do_work(); }\n"
        "static void __mod_case_smoke(vsf_test_ctx_t *test) { (void)test; do_work(); }\n"
        "void test_fake_comment_string(void) {\n"
        "    /* ASSERT(1); */\n"
        "    // EXPECT_EQ(1, 1);\n"
        "    puts(\"VSF_TEST_ASSERT(1)\");\n"
        "}\n"
        "static void *test_ptr_no_assert(void) { return 0; }\n",
    )
    bad_res = evaluate_test_quality(tmp_path, base, RULES_DIR, ast_grep_bin=sg_bin)
    assert not bad_res.passed
    joined = "\n".join(bad_res.violations)
    for name in ("test_smoke_no_assert", "__mod_case_smoke", "test_fake_comment_string", "test_ptr_no_assert"):
        assert name in joined, joined


def test_catches_new_121_line_function_and_allows_120_line_function(tmp_path: Path) -> None:
    sg_bin = _require_ast_grep_for_pytest()
    # 1 header line + 117 body lines + 1 assert line + 1 closing brace = 120 lines
    _write_test_c(
        tmp_path,
        "test/unit/test_fn_120.c",
        "void test_len_120(void) {\n    int x = 0;\n" + _pad_body(116) + "\n    assert(x >= 0);\n}\n",
    )
    base = build_baseline(tmp_path, RULES_DIR, ast_grep_bin=sg_bin)
    assert base["func_line_waivers"] == {}
    assert evaluate_test_quality(tmp_path, base, RULES_DIR, ast_grep_bin=sg_bin).passed

    _write_test_c(
        tmp_path,
        "test/unit/test_fn_121.c",
        "void test_len_121(void) {\n    int x = 0;\n" + _pad_body(117) + "\n    assert(x >= 0);\n}\n",
    )
    res = evaluate_test_quality(tmp_path, base, RULES_DIR, ast_grep_bin=sg_bin)
    assert not res.passed
    assert any("test_len_121 (121 lines)" in v for v in res.violations), res.violations


def test_ratchet_rejects_waiver_growth_and_stale_waivers(tmp_path: Path) -> None:
    sg_bin = _require_ast_grep_for_pytest()
    big_file = "test/unit/test_legacy.c"
    _write_test_c(
        tmp_path,
        big_file,
        "\n".join(
            [
                "void test_legacy_long(void) {",
                "    int x = 0;",
                _pad_body(125),
                "    assert(x >= 0);",
                "}",
                "void test_legacy_zero(void) { do_smoke(); }",
            ]
            + ["/* pad */"] * 700
        )
        + "\n",
    )
    base = build_baseline(tmp_path, RULES_DIR, ast_grep_bin=sg_bin)
    assert big_file in base["file_line_waivers"]
    assert f"{big_file}::test_legacy_long" in base["func_line_waivers"]
    assert f"{big_file}::test_legacy_zero" in base["zero_assertion_waivers"]
    assert evaluate_test_quality(tmp_path, base, RULES_DIR, strict_stale=True, ast_grep_bin=sg_bin).passed

    # 1. Growth is rejected
    _write_test_c(
        tmp_path,
        big_file,
        (tmp_path / big_file).read_text(encoding="utf-8") + "/* grew 1 line */\n",
    )
    grew_res = evaluate_test_quality(tmp_path, base, RULES_DIR, strict_stale=True, ast_grep_bin=sg_bin)
    assert not grew_res.passed
    assert any("waived test file grew" in v for v in grew_res.violations), grew_res.violations

    # 2. Shrinking / fixing without tightening baseline triggers STALE failure
    _write_test_c(
        tmp_path,
        big_file,
        "void test_legacy_long(void) { assert(1); }\nvoid test_legacy_zero(void) { assert(1); }\n",
    )
    stale_res = evaluate_test_quality(tmp_path, base, RULES_DIR, strict_stale=True, ast_grep_bin=sg_bin)
    assert not stale_res.passed
    assert any("STALE test file waiver" in s for s in stale_res.stale), stale_res.stale
    assert any("STALE test function waiver" in s for s in stale_res.stale), stale_res.stale
    assert any("STALE zero_assertion_waiver" in s for s in stale_res.stale), stale_res.stale


def test_eol_encoding_selftest_and_cli_roundtrip(tmp_path: Path) -> None:
    assert _selftest_eol_encoding() == 0
    assert main(["--root", str(REPO), "--check-eol-encoding", "--base", "HEAD"]) == 0


def test_eol_encoding_preservation_negative_and_positive(tmp_path: Path) -> None:
    import pytest
    def _g(*a: str) -> None:
        subprocess.run(["git", "-c", "commit.gpgsign=false", "-c", "core.hooksPath=", *a], cwd=tmp_path, check=True, capture_output=True)
    _g("init", "-q", "-b", "master")
    _g("config", "user.name", "pytest")
    _g("config", "user.email", "pytest@example.com")
    (tmp_path / "crlf.c").write_bytes(b"int a = 1;\r\nint b = 2;\r\n")
    (tmp_path / "lf.c").write_bytes(b"int a = 1;\nint b = 2;\n")
    (tmp_path / "mixed.c").write_bytes(b"int a = 1;\r\nint b = 2;\n")
    (tmp_path / "bom_ref.c").write_bytes(b"int a = 1;\n")
    _g("add", ".")
    _g("commit", "-q", "-m", "base")

    # Mixed -> LF passes, unexpected BOM / pure EOL flips fail
    (tmp_path / "mixed.c").write_bytes(b"int a = 1;\nint b = 2;\n")
    assert check_eol_encoding_preservation(tmp_path, base_ref="master")[1] == []

    (tmp_path / "crlf.c").write_bytes(b"int a = 1;\nint b = 2;\n")
    (tmp_path / "lf.c").write_bytes(b"int a = 1;\r\nint b = 2;\r\n")
    (tmp_path / "bom_ref.c").write_bytes(b"\xef\xbb\xbfint a = 1;\n")
    _, errs = check_eol_encoding_preservation(tmp_path, base_ref="master")
    assert any("crlf.c" in e and "EOL_PRESERVATION_VIOLATION" in e for e in errs), errs
    assert any("lf.c" in e and "EOL_PRESERVATION_VIOLATION" in e for e in errs), errs
    assert any("bom_ref.c" in e and "ENCODING_BOM_ADDED" in e for e in errs), errs
    assert main(["--root", str(tmp_path), "--check-eol-encoding", "--base", "master"]) == 1
    assert pytest is not None


if __name__ == "__main__":
    raise SystemExit(main())
