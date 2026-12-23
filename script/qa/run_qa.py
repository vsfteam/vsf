#!/usr/bin/env python3
"""Minimal multi-domain Clang AST QA runner (clang-tidy + clang-query)."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
ROOT_TIDY = REPO_ROOT / ".clang-tidy"
ROOT_QUERY = REPO_ROOT / ".clang-query"
DIAG_RE = re.compile(r'^(?P<file>.+?):(?P<line>\d+):(?P<col>\d+):\s+note:\s+"(?P<rule>[^"]+)"\s+binds here')
TIDY_LOC_RE = re.compile(r"^(?P<file>.+?):(?P<line>\d+):(?P<col>\d+):\s+(?:error|warning):")
DIFF_FILE_RE = re.compile(r"^\+\+\+ b/(.+)$")
DIFF_HUNK_RE = re.compile(r"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@")
ALLOW_RE = re.compile(r"//\s*vsf-qa:\s*allow-([a-z0-9-]+)\s*\(([^)]+)\)")
MSG_RE = re.compile(r"^#\s*rule-msg:\s*([a-z0-9-]+)\s*:\s*(.+)$")


def load_domains(paths: list[Path]) -> dict[str, dict]:
    merged: dict[str, dict] = {}
    for cfg_path in paths:
        base = cfg_path.resolve().parent
        raw = json.loads(cfg_path.read_text(encoding="utf-8")).get("domains", {})
        for name, cfg in raw.items():
            dst = merged.setdefault(name, {"paths": [], "exclude": [], "query_files": []})
            dst["paths"].extend(cfg.get("paths", []))
            dst["exclude"].extend(cfg.get("exclude", []))
            for k in ("query_files", "extra_query_files"):
                dst["query_files"].extend(str((base / p).resolve()) for p in cfg.get(k, []))
            for k in ("tidy_config", "selftest_dir"):
                if cfg.get(k):
                    dst[k] = str((base / cfg[k]).resolve())
    return merged


def match_glob(norm_path: str, pattern: str) -> bool:
    rx = "^" + re.escape(pattern.replace("\\", "/")).replace(r"\*\*/", "(?:.*/)?").replace(r"\*\*", ".*").replace(r"\*", "[^/]*") + "$"
    return re.match(rx, norm_path) is not None


def match_domains(filepath: Path, domains: dict[str, dict]) -> list[str]:
    norm = filepath.as_posix().lstrip("/")
    return [
        name for name, cfg in domains.items()
        if any(match_glob(norm, p) for p in cfg["paths"])
        and not any(match_glob(norm, p) for p in cfg["exclude"])
    ]


def is_suppressed(filepath: Path, line_no: int, rule: str) -> bool:
    try:
        lines = filepath.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return False
    for idx in (line_no - 1, line_no - 2):
        if 0 <= idx < len(lines):
            m = ALLOW_RE.search(lines[idx])
            if m and m.group(1) == rule and m.group(2).strip():
                return True
    return False


def is_macro_expanded_if(filepath: Path, line_no: int, col: int) -> bool:
    if col < 1 or line_no < 1:
        return False
    try:
        lines = filepath.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return False
    if line_no > len(lines):
        return False
    line_bytes = lines[line_no - 1].encode("utf-8", errors="replace")
    return re.match(rb"if\b", line_bytes[col - 1:]) is None


def parse_diff_lines(diff_text: str, git_root: Path) -> dict[Path, set[int]]:
    changed: dict[Path, set[int]] = {}
    cur_file: Path | None = None
    for ln in diff_text.splitlines():
        if fm := DIFF_FILE_RE.match(ln):
            cur_file = (git_root / fm.group(1)).resolve()
            changed.setdefault(cur_file, set())
        elif hm := DIFF_HUNK_RE.match(ln):
            if cur_file is not None:
                start = int(hm.group(1))
                count = int(hm.group(2)) if hm.group(2) is not None else 1
                if count > 0:
                    changed[cur_file].update(range(start, start + count))
    return changed


def parse_git_diff_lines(git_root: Path, git_ref: str) -> dict[Path, set[int]]:
    out = subprocess.check_output(
        ["git", "-c", "diff.noprefix=false", "-c", "diff.mnemonicPrefix=false",
         "-C", str(git_root), "diff", "-U0", "--diff-filter=ACMR", git_ref],
        text=True, encoding="utf-8", errors="replace",
    )
    return parse_diff_lines(out, git_root)


GCC_ONLY_FLAGS = (
    "-mlongcalls", "-fno-malloc-dce", "-fno-shrink-wrap", "-fno-tree-switch-conversion",
    "-fstrict-volatile-bitfields", "-mdisable-hardware-atomics", "-Wno-old-style-declaration",
)
GCC_ONLY_PREFIXES = ("-fzero-init-padding-bits=", "-mfix-esp32-", "-mabi=windowed", "-specs=", "--specs=")


def prepare_cdb(build_dir: Path) -> tuple[Path, list[str], tempfile.TemporaryDirectory | None]:
    cc_path = build_dir / "compile_commands.json"
    entries = json.loads(cc_path.read_text(encoding="utf-8"))
    if not entries:
        return build_dir, [], None
    first_cmd = entries[0].get("command", "")
    tokens = shlex.split(first_cmd, posix=False) if first_cmd else entries[0].get("arguments", [])
    compiler = Path(tokens[0].strip('"')).name.lower() if tokens else ""
    target_args: list[str] = []
    if "xtensa-" in compiler:
        target_args = ["--target=arm-none-eabi", "-D__XTENSA__"]
    elif "riscv32-" in compiler:
        target_args = ["--target=riscv32-unknown-elf"]
    elif "arm-none-eabi-" in compiler:
        target_args = ["--target=arm-none-eabi"]
    else:
        return build_dir, [], None

    gcc_bin = tokens[0].strip('"')
    picolibc_inc = Path(gcc_bin).resolve().parents[1] / "picolibc" / "include"
    if picolibc_inc.is_dir() and "esp_libc" in first_cmd:
        target_args.append(f"-isystem{picolibc_inc.as_posix()}")
    probe_flags = [t for t in tokens[1:] if t.startswith(("-specs=", "--sysroot="))]
    res = subprocess.run([gcc_bin, *probe_flags, "-E", "-x", "c", "-v", "-"], input="", stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8", errors="replace")
    in_inc = False
    for ln in res.stderr.splitlines():
        if "#include <...> search starts here:" in ln:
            in_inc = True
            continue
        if in_inc:
            if ln.startswith("End of search list."):
                break
            p = ln.strip()
            if p and Path(p).is_dir():
                rp = Path(p).resolve().as_posix()
                if "/lib/gcc/" not in rp:
                    target_args.append(f"-isystem{rp}")

    cleaned = []
    for e in entries:
        raw_toks = shlex.split(e["command"].replace("\\", "/"), posix=True) if "command" in e else list(e.get("arguments", []))
        toks: list[str] = []
        for t in raw_toks:
            if t.startswith("@") and Path(t[1:]).is_file():
                toks.extend(shlex.split(Path(t[1:]).read_text(encoding="utf-8").replace("\\", "/"), posix=True))
            else:
                toks.append(t)
        kept = [t for t in toks if t not in GCC_ONLY_FLAGS and not t.startswith(GCC_ONLY_PREFIXES)]
        ne = dict(e)
        ne.pop("command", None)
        ne["arguments"] = kept
        cleaned.append(ne)

    tmp = tempfile.TemporaryDirectory(prefix="vsf_qa_cdb_")
    (Path(tmp.name) / "compile_commands.json").write_text(json.dumps(cleaned), encoding="utf-8")
    return Path(tmp.name), target_args, tmp


def _filter_tidy_findings(
    lines: list[str],
    src: Path,
    changed_lines: set[int] | None,
    is_xtensa_shim: bool = False,
    prefix: str = "",
    ignore_macro_redef: bool = False,
) -> tuple[list[str], bool]:
    src_resolved = src.resolve()
    src_name = src.name
    findings: list[str] = []
    filtered_out = False
    for ln in lines:
        if ": error:" not in ln and ": warning:" not in ln and not ln.startswith("error:"):
            continue
        if ignore_macro_redef and "clang-diagnostic-macro-redefined" in ln:
            continue
        if is_xtensa_shim and "constraint" in ln and "in asm [clang-diagnostic-error]" in ln and src_name not in ln:
            continue
        if changed_lines is not None and (tm := TIDY_LOC_RE.match(ln)):
            fp = Path(tm.group("file")).resolve()
            ln_no = int(tm.group("line"))
            if (fp != src_resolved or ln_no not in changed_lines) and "[clang-diagnostic-error]" not in ln:
                filtered_out = True
                continue
        findings.append(f"{prefix}{ln}" if prefix else ln)
    return findings, filtered_out


def run_tidy(tidy_bin: str, tidy_cfg: Path, build_dir: Path, src: Path, extra_args: list[str], changed_lines: set[int] | None = None) -> tuple[bool, list[str]]:
    cmd = [tidy_bin, f"--config-file={tidy_cfg}", "-p", str(build_dir), *(f"--extra-arg={a}" for a in extra_args), str(src)]
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    is_xtensa_shim = "-D__XTENSA__" in extra_args
    findings, filtered_out = _filter_tidy_findings(res.stdout.splitlines(), src, changed_lines, is_xtensa_shim=is_xtensa_shim)
    ok = (not findings) and (
        res.returncode == 0
        or (changed_lines is not None and filtered_out)
        or (is_xtensa_shim and "in asm [clang-diagnostic-error]" in res.stdout)
    )
    return ok, findings


def run_query(query_bin: str, query_file: Path, build_dir: Path, src: Path, extra_args: list[str], changed_lines: set[int] | None = None) -> tuple[bool, list[str]]:
    cmds: list[str] = []
    msgs: dict[str, str] = {}
    for raw in query_file.read_text(encoding="utf-8").splitlines():
        s = raw.strip()
        if not s:
            continue
        if mm := MSG_RE.match(s):
            msgs[mm.group(1)] = mm.group(2).strip()
        elif not s.startswith("#"):
            if raw[0] in (" ", "\t") and cmds:
                cmds[-1] += " " + s
            else:
                cmds.append(s)

    with tempfile.NamedTemporaryFile("w", suffix=".qry", delete=False, encoding="utf-8") as tf:
        tf.write("\n".join(cmds) + "\n")
        tmp_qry = Path(tf.name)
    try:
        cmd = [query_bin, "-p", str(build_dir), "-f", str(tmp_qry), *(f"--extra-arg={a}" for a in extra_args), str(src)]
        res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    finally:
        tmp_qry.unlink(missing_ok=True)

    src_resolved = src.resolve()
    findings, seen = [], set()
    for ln in res.stdout.splitlines():
        m = DIAG_RE.match(ln)
        if not m or m.group("rule") == "root":
            continue
        fp, line_no, col, rule = Path(m.group("file")), int(m.group("line")), int(m.group("col")), m.group("rule")
        if changed_lines is not None and (fp.resolve() != src_resolved or line_no not in changed_lines):
            continue
        if rule == "empty-conditional" and is_macro_expanded_if(fp, line_no, col):
            continue
        key = (str(fp.resolve()), line_no, rule)
        if key in seen or is_suppressed(fp, line_no, rule):
            continue
        seen.add(key)
        msg = msgs.get(rule, f"AST rule violation: {rule}")
        findings.append(f"{fp}:{line_no}:{col}: error: [{rule}] {msg} (suppress with '// vsf-qa: allow-{rule} (<reason>)')")
    return (res.returncode == 0 and not findings), findings


def run_no_assert_tidy(tidy_bin: str, build_dir: Path, src: Path, extra_args: list[str], changed_lines: set[int] | None = None) -> tuple[bool, list[str]]:
    checks = "-*,clang-analyzer-core.NullDereference,clang-analyzer-core.DivideZero,clang-analyzer-security.ArrayBound"
    no_assert_args = [*extra_args, "-DNDEBUG", "-DVSF_ASSERT(...)=", "-DVSF_HAL_ASSERT(...)="]
    cmd = [
        tidy_bin,
        f"--checks={checks}",
        "--warnings-as-errors=*",
        "--header-filter=",
        "-p", str(build_dir),
        *(f"--extra-arg={a}" for a in no_assert_args),
        str(src),
    ]
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    findings, filtered_out = _filter_tidy_findings(
        res.stdout.splitlines(), src, changed_lines, prefix="[no-assert] ", ignore_macro_redef=True
    )
    ok = (not findings) and (res.returncode == 0 or (changed_lines is not None and filtered_out))
    return ok, findings


def check_file(src: Path, doms: list[str], domains: dict[str, dict], build_dir: Path, tidy_bin: str, query_bin: str, extra_args: list[str], no_assert_check: bool = False, changed_lines: set[int] | None = None) -> tuple[bool, list[str]]:
    ok_all, findings = True, []
    tidy_cfgs: list[Path] = []
    qfiles: list[Path] = [ROOT_QUERY] if ROOT_QUERY.is_file() else []
    for d in doms:
        cfg = domains.get(d, {})
        tc = Path(cfg["tidy_config"]) if cfg.get("tidy_config") else ROOT_TIDY
        if tc not in tidy_cfgs:
            tidy_cfgs.append(tc)
        for q in cfg.get("query_files", []):
            qp = Path(q)
            if qp not in qfiles:
                qfiles.append(qp)
    for tc in tidy_cfgs:
        ok_t, f_t = run_tidy(tidy_bin, tc, build_dir, src, extra_args, changed_lines=changed_lines)
        ok_all = ok_all and ok_t
        findings.extend(f_t)
    for qf in qfiles:
        ok_q, f_q = run_query(query_bin, qf, build_dir, src, extra_args, changed_lines=changed_lines)
        ok_all = ok_all and ok_q
        findings.extend(f_q)
    if no_assert_check:
        ok_na, f_na = run_no_assert_tidy(tidy_bin, build_dir, src, extra_args, changed_lines=changed_lines)
        ok_all = ok_all and ok_na
        findings.extend(f_na)
    return ok_all, findings


def main() -> int:
    ap = argparse.ArgumentParser(description="VSF Multi-Domain Clang AST QA Gate")
    ap.add_argument("-p", "--build-dir", type=Path, required=True, help="Directory containing compile_commands.json")
    ap.add_argument("--config", type=Path, default=REPO_ROOT / ".clang-qa.json", help="Base .clang-qa.json")
    ap.add_argument("--extra-config", action="append", default=[], type=Path, help="Extra project .clang-qa.json overlay(s)")
    ap.add_argument("--domain", action="append", default=[], help="Force QA domain(s) instead of path auto-detection")
    ap.add_argument("--git-diff", help="Check modified C files vs git ref (must exist in compile_commands.json)")
    ap.add_argument("--git-root", type=Path, default=REPO_ROOT, help="Git root for --git-diff")
    ap.add_argument("--all", action="store_true", help="Check all domain-matched C files in compile_commands.json")
    ap.add_argument("-j", "--jobs", type=int, default=1, help="Parallel worker count (0 = CPU count, default 1)")
    ap.add_argument("--no-assert-check", action="store_true", help="Extra pass with VSF_ASSERT/NDEBUG compiled out to verify graceful error handling")
    ap.add_argument("--extra-arg", action="append", default=[], help="Extra flag passed to clang-tidy/clang-query")
    ap.add_argument("files", nargs="*", type=Path, help="C files to check")
    args = ap.parse_args()

    tidy_bin = shutil.which("clang-tidy") or sys.exit("ERROR: clang-tidy not found in PATH")
    query_bin = shutil.which("clang-query") or sys.exit("ERROR: clang-query not found in PATH")
    cc_path = args.build_dir / "compile_commands.json"
    if not cc_path.is_file():
        sys.exit(f"ERROR: {cc_path} not found. Configure with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON.")

    domains = load_domains([args.config, *args.extra_config])
    targets = [f.resolve() for f in args.files]
    if args.all:
        seen_all: set[Path] = set(targets)
        for e in json.loads(cc_path.read_text(encoding="utf-8")):
            fp = Path(e["file"]).resolve()
            if fp.suffix == ".c" and fp.is_file() and fp not in seen_all and (args.domain or match_domains(fp, domains)):
                seen_all.add(fp)
                targets.append(fp)
    diff_lines: dict[Path, set[int]] | None = None
    if args.git_diff:
        compiled = {Path(e["file"]).resolve() for e in json.loads(cc_path.read_text(encoding="utf-8"))}
        diff_lines = parse_git_diff_lines(args.git_root, args.git_diff)
        seen_targets = set(targets)
        for p in diff_lines:
            if p.suffix == ".c" and p in compiled and p not in seen_targets:
                seen_targets.add(p)
                targets.append(p)

    eff_build_dir, auto_args, tmp_cdb = prepare_cdb(args.build_dir)
    all_extra = [*auto_args, *args.extra_arg]
    work_items = [
        (src, doms)
        for src in targets
        if (doms := args.domain or match_domains(src, domains) or (["__baseline__"] if args.files else []))
    ]
    jobs = (os.cpu_count() or 4) if args.jobs <= 0 else args.jobs

    def _run_one(item: tuple[Path, list[str]]) -> tuple[Path, list[str], bool, list[str]]:
        src, doms = item
        changed_lines = diff_lines.get(src.resolve()) if diff_lines is not None else None
        ok, findings = check_file(src, doms, domains, eff_build_dir, tidy_bin, query_bin, all_extra, args.no_assert_check, changed_lines=changed_lines)
        return src, doms, ok, findings

    try:
        checked, failed = 0, 0
        if jobs > 1 and len(work_items) > 1:
            with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
                results = list(ex.map(_run_one, work_items))
        else:
            results = [_run_one(it) for it in work_items]
        for src, doms, ok, findings in results:
            checked += 1
            print(f"[{'PASS' if ok else 'FAIL'}] ({','.join(doms)}) {src}")
            for ln in findings:
                print(f"  {ln}")
            failed += 0 if ok else 1
    finally:
        if tmp_cdb is not None:
            tmp_cdb.cleanup()

    print(f"\nVSF QA summary: {checked - failed}/{checked} files passed.")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
