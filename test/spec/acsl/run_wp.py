#!/usr/bin/env python3
"""Run declarative Frama-C WP and Eva verification units from a JSON manifest."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
from typing import Any

SCRIPTS_DIR = Path(__file__).resolve().parents[1] / "scripts"
CPP_WRAPPER = SCRIPTS_DIR / "vsf_cpp_plooc.py"
SOURCE_SCAN_SUFFIXES = frozenset({".c", ".h", ".inc"})
EXCLUDED_DIR_PARTS = frozenset({"vendor", "3rd-party", "third_party", "raw"})
NO_INLINE_C_PREFIXES = (
    "source/utilities/",
    "source/service/",
    "source/kernel/",
    "source/component/",
)
MAX_HEADER_ACSL_LINES = 6
RE_ACSL_BLOCK = re.compile(r"/\*@.*?\*/", re.DOTALL)
HYGIENE_RULES: tuple[tuple[str, re.Pattern[str]], ...] = (
    ("axiomatic block", re.compile(r"\baxiomatic\b")),
    ("inductive predicate", re.compile(r"\binductive\b")),
    ("axiom/lemma", re.compile(r"\b(axiom|lemma)\b")),
    ("loop annotation", re.compile(r"\bloop\s+(invariant|assigns|variant)\b")),
    ("in-body assert", re.compile(r"(?:/\*@|;|\n)\s*assert\b")),
)
RE_GHOST = re.compile(r"\bghost\b")


def _check_source_hygiene(repo_root: Path) -> list[str]:
    """Enforce Plan 2 ACSL hygiene: zero /*@ in non-HAL .c/.inc, concise contracts only in .h."""
    source_dir = repo_root / "source"
    if not source_dir.is_dir():
        return []
    violations: list[str] = []
    for path in sorted(source_dir.rglob("*")):
        if path.suffix not in SOURCE_SCAN_SUFFIXES or not path.is_file():
            continue
        if any(part in EXCLUDED_DIR_PARTS for part in path.relative_to(source_dir).parts):
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        if "/*@" not in text:
            continue
        rel = path.relative_to(repo_root).as_posix()
        in_hal = rel.startswith("source/hal/")
        for match in RE_ACSL_BLOCK.finditer(text):
            block = match.group(0)
            line = text.count("\n", 0, match.start()) + 1
            if path.suffix in {".c", ".inc"} and rel.startswith(NO_INLINE_C_PREFIXES):
                violations.append(
                    f"{rel}:{line}: forbidden inline /*@ annotation in non-HAL {path.suffix} file"
                )
                continue
            for label, pattern in HYGIENE_RULES:
                if pattern.search(block):
                    violations.append(f"{rel}:{line}: forbidden {label} in source/")
            if not in_hal and RE_GHOST.search(block):
                violations.append(f"{rel}:{line}: forbidden ghost annotation in source/")
            if not in_hal and path.suffix == ".h" and len(block.splitlines()) > MAX_HEADER_ACSL_LINES:
                violations.append(
                    f"{rel}:{line}: /*@ contract in .h exceeds {MAX_HEADER_ACSL_LINES} lines "
                    "(keep headers concise; put full specs in .acsl)"
                )
    return violations


def _resolve_repo_path(repo_root: Path, rel: str) -> Path:
    path = Path(rel)
    return path if path.is_absolute() else (repo_root / path)


def _prepare_mutant(
    repo_root: Path,
    mutant: dict[str, Any],
    cpp_args: list[str],
    files: list[str],
    tmp_dir: Path,
) -> tuple[list[str], list[str]]:
    rel_file = mutant["file"]
    src_path = _resolve_repo_path(repo_root, rel_file)
    text = src_path.read_text(encoding="utf-8")
    old, new = mutant["old"], mutant["new"]
    hits = text.count(old)
    if hits != 1:
        raise RuntimeError(f"Mutant {mutant['name']}: expected 1 occurrence in {rel_file}, found {hits}")
    mutated = text.replace(old, new, 1)

    override_root = tmp_dir / "override"
    rel_norm = Path(rel_file).as_posix()
    sub_rel = rel_norm[len("source/") :] if rel_norm.startswith("source/") else Path(rel_file).name
    sub_path = Path(sub_rel)
    dst_path = override_root / sub_path
    dst_path.parent.mkdir(parents=True, exist_ok=True)
    if rel_norm.startswith("source/"):
        for rel_dir in (sub_path.parent, *sub_path.parent.parents):
            if rel_dir == Path("."):
                continue
            src_dir = repo_root / "source" / rel_dir
            dst_dir = override_root / rel_dir
            if src_dir.is_dir():
                dst_dir.mkdir(parents=True, exist_ok=True)
                for entry in src_dir.iterdir():
                    target = dst_dir / entry.name
                    if entry.is_file():
                        shutil.copy2(entry, target)
                    elif entry.is_dir() and not target.exists():
                        try:
                            os.symlink(entry.resolve(), target, target_is_directory=True)
                        except OSError:
                            shutil.copytree(entry, target)
    dst_path.write_text(mutated, encoding="utf-8")

    new_cpp = [f"-I{override_root}", f"-I{src_path.parent}", *cpp_args]
    new_files = [str(dst_path) if Path(f).as_posix() == rel_norm else f for f in files]
    return new_cpp, new_files


def _build_framac_cmd(
    repo_root: Path,
    unit: dict[str, Any],
    defaults: dict[str, Any],
    cpp_args: list[str],
    files: list[str],
    report_json: Path | None,
) -> list[str]:
    mode = unit.get("mode", "wp")
    machdep = unit.get("machdep", defaults.get("machdep", "gcc_x86_64"))
    cpp_cmd = f"{sys.executable} {CPP_WRAPPER} --gcc gcc %1 %2 %args"
    extra_cpp = " ".join(cpp_args)
    cmd = [
        "frama-c",
        "-machdep", machdep,
        "-cpp-frama-c-compliant",
        "-cpp-command", cpp_cmd,
        f"-cpp-extra-args={extra_cpp}",
        "-kernel-warn-key", "CERT:MSC:38=feedback",
        "-kernel-warn-key", "pp:extra-args-std=inactive",
    ]
    if mode == "eva":
        cmd.extend(unit.get("eva_args", []))
    else:
        cmd.append("-wp")
        cmd.extend(unit.get("wp_args", []))
        functions = unit.get("functions", [])
        if functions:
            cmd.extend(["-wp-fct", ",".join(functions)])
        provers = unit.get("provers", defaults.get("provers", "qed,alt-ergo,z3"))
        timeout = str(unit.get("timeout", defaults.get("timeout", 10)))
        cmd.extend(["-wp-prover", provers, "-wp-timeout", timeout])
        if report_json is not None:
            cmd.extend(["-wp-report-json", str(report_json)])
    cmd.extend(str(_resolve_repo_path(repo_root, f)) for f in files)
    return cmd


def _run_wp_case(
    repo_root: Path,
    unit: dict[str, Any],
    defaults: dict[str, Any],
    cpp_args: list[str],
    files: list[str],
    report_json: Path,
    *,
    expect_kill: bool,
    label: str,
) -> str:
    cmd = _build_framac_cmd(repo_root, unit, defaults, cpp_args, files, report_json)
    proc = subprocess.run(
        cmd,
        cwd=repo_root,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
    )
    if proc.returncode != 0:
        raise RuntimeError(f"{label}: frama-c failed ({proc.returncode})\n{proc.stdout}")
    if not report_json.is_file():
        raise RuntimeError(f"{label}: missing WP JSON report {report_json}")

    goals = json.loads(report_json.read_text(encoding="utf-8"))
    if not goals:
        raise RuntimeError(f"{label}: WP report contains 0 goals")

    expected_fcts = set(unit.get("functions", []))
    covered_fcts = {g["function"] for g in goals}
    if expected_fcts and not expected_fcts <= covered_fcts:
        missing = sorted(expected_fcts - covered_fcts)
        raise RuntimeError(f"{label}: WP report missing functions {missing}")

    failed = [g for g in goals if g["verdict"] != "valid"]
    summary = f"{label}: {len(goals) - len(failed)}/{len(goals)} valid"
    if expect_kill:
        if not failed:
            raise RuntimeError(f"{label}: expected mutant to fail >= 1 goal, but all {len(goals)} passed")
        return summary + f" (killed: {len(failed)} failed)"
    if failed:
        details = "\n".join(f"  {g['function']}: {g['property']} ({g['verdict']})" for g in failed[:15])
        raise RuntimeError(f"{label}: {len(failed)}/{len(goals)} goals not valid\n{details}")
    return summary


def _run_eva_case(
    repo_root: Path,
    unit: dict[str, Any],
    defaults: dict[str, Any],
    cpp_args: list[str],
    files: list[str],
    expect_stdout: list[str],
    label: str,
) -> str:
    cmd = _build_framac_cmd(repo_root, unit, defaults, cpp_args, files, None)
    proc = subprocess.run(
        cmd,
        cwd=repo_root,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
    )
    if proc.returncode != 0:
        raise RuntimeError(f"{label}: frama-c Eva failed ({proc.returncode})\n{proc.stdout}")
    for marker in expect_stdout:
        if marker not in proc.stdout:
            raise RuntimeError(f"{label}: missing expected Eva output {marker!r}\n{proc.stdout}")
    return f"{label}: Eva checks passed"


def _run_unit(repo_root: Path, unit: dict[str, Any], defaults: dict[str, Any], work_root: Path) -> tuple[str, bool, float, str]:
    name = unit["name"]
    mode = unit.get("mode", "wp")
    unit_dir = work_root / name
    if unit_dir.exists():
        shutil.rmtree(unit_dir)
    unit_dir.mkdir(parents=True, exist_ok=True)
    cpp_args = [*defaults.get("cpp_args", []), *unit.get("cpp_args", [])]
    files = list(unit["files"])
    t0 = time.monotonic()
    logs: list[str] = []
    try:
        if mode == "eva":
            logs.append(_run_eva_case(
                repo_root, unit, defaults, cpp_args, files,
                unit.get("expect_stdout", []), name,
            ))
            for mutant in unit.get("mutants", []):
                m_dir = unit_dir / f"mutant_{mutant['name']}"
                m_cpp, m_files = _prepare_mutant(repo_root, mutant, cpp_args, files, m_dir)
                logs.append(_run_eva_case(
                    repo_root, unit, defaults, m_cpp, m_files,
                    mutant.get("expect_stdout", []), f"{name}/{mutant['name']}",
                ))
        elif mode == "wp":
            logs.append(_run_wp_case(
                repo_root, unit, defaults, cpp_args, files,
                unit_dir / "positive.json", expect_kill=False, label=name,
            ))
            for mutant in unit.get("mutants", []):
                m_dir = unit_dir / f"mutant_{mutant['name']}"
                m_cpp, m_files = _prepare_mutant(repo_root, mutant, cpp_args, files, m_dir)
                logs.append(_run_wp_case(
                    repo_root, unit, defaults, m_cpp, m_files,
                    m_dir / "report.json", expect_kill=True, label=f"{name}/{mutant['name']}",
                ))
        else:
            raise ValueError(f"{name}: unsupported mode {mode!r}")
        return name, True, time.monotonic() - t0, "; ".join(logs)
    except Exception as exc:  # noqa: BLE001
        return name, False, time.monotonic() - t0, str(exc)


def main() -> int:
    default_manifest = Path(__file__).resolve().with_name("manifest.json")
    default_repo = Path(__file__).resolve().parents[3]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=default_manifest, help="Path to ACSL manifest JSON")
    parser.add_argument("--repo-root", type=Path, default=default_repo, help="Repository root directory")
    parser.add_argument("--unit", action="append", default=[], help="Unit name to run (repeatable or comma-separated)")
    parser.add_argument("--filter", action="append", default=[], help="Substring filter on unit name or files (repeatable or comma-separated)")
    parser.add_argument("--list", action="store_true", help="List manifest units and exit")
    parser.add_argument("--hygiene-only", action="store_true", help="Run only the source/ ACSL hygiene check and exit")
    parser.add_argument("--jobs", type=int, default=max(1, min(4, os.cpu_count() or 1)), help="Parallel workers")
    args = parser.parse_args()

    manifest = json.loads(args.manifest.resolve().read_text(encoding="utf-8"))
    defaults = manifest.get("defaults", {})
    units = manifest.get("units", [])
    by_name = {u["name"]: u for u in units}

    if args.list:
        for u in units:
            print(f"{u['name']}\t{u.get('mode', 'wp')}\t{u.get('description', '')}")
        return 0

    if args.jobs < 1:
        parser.error("--jobs must be >= 1")

    requested = [part.strip() for item in args.unit for part in item.split(",") if part.strip()]
    filters = [part.strip().lower() for item in args.filter for part in item.split(",") if part.strip()]
    if requested:
        unknown = [n for n in requested if n not in by_name]
        if unknown:
            parser.error(f"unknown unit(s): {', '.join(unknown)}")
        selected = [by_name[n] for n in dict.fromkeys(requested)]
    else:
        selected = list(units)
    if filters:
        selected = [
            u for u in selected
            if any(
                flt in u["name"].lower() or any(flt in f.lower() for f in u.get("files", []))
                for flt in filters
            )
        ]
        if not selected:
            parser.error(f"no unit matched --filter: {', '.join(filters)}")

    repo_root = args.repo_root.resolve()
    violations = _check_source_hygiene(repo_root)
    if violations:
        print("[FAIL] source-hygiene - forbidden ACSL proof plumbing found in source/:", file=sys.stderr)
        for item in violations:
            print(f"  {item}", file=sys.stderr)
        print(
            "Hint: Keep only function-level API contracts (requires/assigns/ensures/behaviors) in source/. "
            "Move axiomatic/inductive/axiom/lemma blocks, loop annotations, in-body asserts, and ghost plumbing "
            "to external .acsl files under test/spec/acsl/ loaded via -acsl-import.",
            file=sys.stderr,
        )
        return 1
    if (repo_root / "source").is_dir():
        print("[PASS] source-hygiene - source/ contains only clean function-level ACSL contracts", flush=True)
    if args.hygiene_only:
        return 0
    t_all = time.monotonic()
    results: dict[str, tuple[bool, float, str]] = {}
    with tempfile.TemporaryDirectory(prefix="vsf-acsl-wp-") as tmp:
        work_root = Path(tmp)
        with ThreadPoolExecutor(max_workers=min(args.jobs, max(1, len(selected)))) as pool:
            futs = {pool.submit(_run_unit, repo_root, u, defaults, work_root): u["name"] for u in selected}
            for fut in as_completed(futs):
                name, ok, dt, msg = fut.result()
                results[name] = (ok, dt, msg)
                print(f"[{'PASS' if ok else 'FAIL'}] {name} ({dt:.2f}s) - {msg}", flush=True)

    passed = sum(1 for ok, _, _ in results.values() if ok)
    print(f"Summary: {passed}/{len(selected)} units passed in {time.monotonic() - t_all:.2f}s", flush=True)
    return 0 if passed == len(selected) else 1


if __name__ == "__main__":
    raise SystemExit(main())
