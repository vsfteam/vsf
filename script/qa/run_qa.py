#!/usr/bin/env python3
"""Minimal multi-domain Clang AST QA runner (clang-tidy + clang-query)."""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
ROOT_TIDY = REPO_ROOT / ".clang-tidy"
ROOT_QUERY = REPO_ROOT / ".clang-query"
DIAG_RE = re.compile(r'^(?P<file>.+?):(?P<line>\d+):(?P<col>\d+):\s+note:\s+"(?P<rule>[^"]+)"\s+binds here')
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


def run_tidy(tidy_bin: str, tidy_cfg: Path, build_dir: Path, src: Path, extra_args: list[str]) -> tuple[bool, list[str]]:
    cmd = [tidy_bin, f"--config-file={tidy_cfg}", "-p", str(build_dir), *(f"--extra-arg={a}" for a in extra_args), str(src)]
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
    findings = [ln for ln in res.stdout.splitlines() if ": error:" in ln or ": warning:" in ln]
    return (res.returncode == 0 and not findings), findings


def run_query(query_bin: str, query_file: Path, build_dir: Path, src: Path, extra_args: list[str]) -> tuple[bool, list[str]]:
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

    findings, seen = [], set()
    for ln in res.stdout.splitlines():
        m = DIAG_RE.match(ln)
        if not m or m.group("rule") == "root":
            continue
        fp, line_no, col, rule = Path(m.group("file")), int(m.group("line")), int(m.group("col")), m.group("rule")
        key = (str(fp.resolve()), line_no, rule)
        if key in seen or is_suppressed(fp, line_no, rule):
            continue
        seen.add(key)
        msg = msgs.get(rule, f"AST rule violation: {rule}")
        findings.append(f"{fp}:{line_no}:{col}: error: [{rule}] {msg} (suppress with '// vsf-qa: allow-{rule} (<reason>)')")
    return (res.returncode == 0 and not findings), findings


def check_file(src: Path, doms: list[str], domains: dict[str, dict], build_dir: Path, tidy_bin: str, query_bin: str, extra_args: list[str]) -> tuple[bool, list[str]]:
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
        ok_t, f_t = run_tidy(tidy_bin, tc, build_dir, src, extra_args)
        ok_all = ok_all and ok_t
        findings.extend(f_t)
    for qf in qfiles:
        ok_q, f_q = run_query(query_bin, qf, build_dir, src, extra_args)
        ok_all = ok_all and ok_q
        findings.extend(f_q)
    return ok_all, findings


def main() -> int:
    ap = argparse.ArgumentParser(description="VSF Multi-Domain Clang AST QA Gate")
    ap.add_argument("-p", "--build-dir", type=Path, required=True, help="Directory containing compile_commands.json")
    ap.add_argument("--config", type=Path, default=REPO_ROOT / ".clang-qa.json", help="Base .clang-qa.json")
    ap.add_argument("--extra-config", action="append", default=[], type=Path, help="Extra project .clang-qa.json overlay(s)")
    ap.add_argument("--domain", action="append", default=[], help="Force QA domain(s) instead of path auto-detection")
    ap.add_argument("--git-diff", help="Check modified C files vs git ref (must exist in compile_commands.json)")
    ap.add_argument("--git-root", type=Path, default=REPO_ROOT, help="Git root for --git-diff")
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
    if args.git_diff:
        compiled = {Path(e["file"]).resolve() for e in json.loads(cc_path.read_text(encoding="utf-8"))}
        out = subprocess.check_output(["git", "-C", str(args.git_root), "diff", "--name-only", "--diff-filter=ACMR", args.git_diff], text=True, encoding="utf-8")
        targets.extend(p for rel in out.splitlines() if rel.endswith(".c") and (p := (args.git_root / rel).resolve()) in compiled)

    checked, failed = 0, 0
    for src in targets:
        doms = args.domain or match_domains(src, domains) or (["__baseline__"] if args.files else [])
        if not doms:
            continue
        checked += 1
        ok, findings = check_file(src, doms, domains, args.build_dir, tidy_bin, query_bin, args.extra_arg)
        print(f"[{'PASS' if ok else 'FAIL'}] ({','.join(doms)}) {src}")
        for ln in findings:
            print(f"  {ln}")
        failed += 0 if ok else 1

    print(f"\nVSF QA summary: {checked - failed}/{checked} files passed.")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
