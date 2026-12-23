#!/usr/bin/env python3
"""Run VSF bounded CBMC proof harnesses in parallel from a declarative manifest."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


CBMC_ROOT = Path(__file__).resolve().parent
DEFAULT_MANIFEST = CBMC_ROOT / "manifest.json"
DEFAULT_REPO_ROOT = CBMC_ROOT.parents[2]
SCRIPTS_DIR = CBMC_ROOT.parent / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from vsf_cpp_plooc import lower_plooc_ms_anon  # noqa: E402

CBMC_VERIFICATION_FAILED_RC = 10


@dataclass(frozen=True)
class MutantSpec:
    name: str
    file: str
    find: str
    replace: str


@dataclass(frozen=True)
class HarnessSpec:
    name: str
    group: str
    sources: tuple[str, ...]
    flags: tuple[str, ...]
    unwind: int
    cfg: str = ""
    cfg_dir: str = ""
    lower_plooc: bool = False
    is_script: bool = False
    mutants: tuple[MutantSpec, ...] = ()


def load_manifest(manifest_path: Path) -> tuple[HarnessSpec, ...]:
    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    specs = []
    for item in data.get("harnesses", []):
        mutants = tuple(
            MutantSpec(
                name=m["name"],
                file=m["file"],
                find=m["find"],
                replace=m["replace"],
            )
            for m in item.get("mutants", [])
        )
        specs.append(HarnessSpec(
            name=item["name"],
            group=item["group"],
            sources=tuple(item["sources"]),
            flags=tuple(item.get("flags", [])),
            unwind=int(item["unwind"]),
            cfg=item.get("cfg", ""),
            cfg_dir=item.get("cfg_dir", ""),
            lower_plooc=bool(item.get("lower_plooc", False)),
            is_script=bool(item.get("is_script", False)),
            mutants=mutants,
        ))
    return tuple(specs)


def _resolve_path(base: Path, rel: str) -> Path:
    p = Path(rel)
    return p if p.is_absolute() else (base / p)


def _resolve_cfg_dir(spec: HarnessSpec, repo_root: Path, manifest_dir: Path) -> Path:
    if spec.cfg_dir:
        return _resolve_path(repo_root, spec.cfg_dir)
    local_cfg = manifest_dir / "cfg" / spec.cfg
    return local_cfg if local_cfg.is_dir() else (CBMC_ROOT / "cfg" / spec.cfg)


def _mirror_tree_for_override(base_root: Path, override_root: Path, sub_path: Path) -> Path:
    """Copy files along sub_path's ancestor chain and symlink/copy sibling subdirs."""
    for rel_dir in (sub_path.parent, *sub_path.parent.parents):
        src_dir = base_root if rel_dir == Path(".") else (base_root / rel_dir)
        dst_dir = override_root if rel_dir == Path(".") else (override_root / rel_dir)
        if not src_dir.is_dir():
            continue
        dst_dir.mkdir(parents=True, exist_ok=True)
        for entry in src_dir.iterdir():
            target = dst_dir / entry.name
            if target.exists() or target.is_symlink():
                continue
            if entry.is_file():
                shutil.copy2(entry, target)
            elif entry.is_dir():
                try:
                    os.symlink(entry.resolve(), target, target_is_directory=True)
                except OSError:
                    shutil.copytree(entry, target)
    dst_path = override_root / sub_path
    dst_path.parent.mkdir(parents=True, exist_ok=True)
    return dst_path


def _prepare_mutant(
    repo_root: Path,
    cfg_dir: Path,
    sources: list[Path],
    mutant: MutantSpec,
    tmp_dir: Path,
) -> tuple[list[Path], list[Path]]:
    """Apply a single-occurrence source mutation in tmp_dir preserving relative #includes."""
    src_path = _resolve_path(repo_root, mutant.file)
    text = src_path.read_text(encoding="utf-8")
    hits = text.count(mutant.find)
    if hits != 1:
        raise RuntimeError(
            f"mutant '{mutant.name}': expected 1 occurrence in {mutant.file}, found {hits}"
        )
    mutated = text.replace(mutant.find, mutant.replace, 1)

    rel_norm = Path(mutant.file).as_posix()
    extra_inc: list[Path] = []
    if rel_norm.startswith("source/"):
        base_root = repo_root / "source"
        override_root = tmp_dir / "override_source"
        sub_path = Path(rel_norm[len("source/"):])
        dst_path = _mirror_tree_for_override(base_root, override_root, sub_path)
        dst_path.write_text(mutated, encoding="utf-8")
        extra_inc.append(override_root)
        base_resolved = base_root.resolve()
        new_sources: list[Path] = []
        for s in sources:
            try:
                rel_from_src = s.resolve().relative_to(base_resolved)
                cand = override_root / rel_from_src
                new_sources.append(cand if cand.exists() else s)
            except ValueError:
                new_sources.append(s)
        return extra_inc, new_sources

    override_repo = tmp_dir / "override_repo"
    sub_path = Path(rel_norm)
    dst_path = _mirror_tree_for_override(repo_root, override_repo, sub_path)
    dst_path.write_text(mutated, encoding="utf-8")
    extra_inc.append(dst_path.parent)
    try:
        cfg_rel = cfg_dir.resolve().relative_to(repo_root.resolve())
        if (override_repo / cfg_rel).is_dir():
            extra_inc.insert(0, override_repo / cfg_rel)
    except ValueError:
        pass

    repo_resolved = repo_root.resolve()
    new_sources = []
    for s in sources:
        try:
            rel_from_repo = s.resolve().relative_to(repo_resolved)
            cand = override_repo / rel_from_repo
            new_sources.append(cand if cand.exists() else s)
        except ValueError:
            new_sources.append(s)
    return extra_inc, new_sources


def _run_cbmc_pipeline(
    spec: HarnessSpec,
    repo_root: Path,
    cfg_dir: Path,
    sources: list[Path],
    extra_inc: list[Path],
    compiler: str,
    cbmc: str,
    timeout: int,
    tmp_dir: Path,
) -> tuple[str, int, str]:
    vsf_src = repo_root / "source"
    common_inc = CBMC_ROOT / "common"
    inc_flags = [f"-I{p}" for p in extra_inc]
    cpp = [
        compiler, "-E", "-std=c11", "-mcpu=cortex-m33", "-mthumb",
        *inc_flags, f"-I{cfg_dir}", f"-I{vsf_src}", f"-I{common_inc}",
        "-fms-extensions", *spec.flags,
    ]
    inputs = []
    for idx, src in enumerate(sources):
        out = tmp_dir / f"{idx}_{src.with_suffix('.i').name}"
        try:
            pp = subprocess.run(
                [*cpp, str(src), "-o", str(out)],
                cwd=repo_root,
                capture_output=True,
                text=True,
                errors="replace",
                timeout=timeout,
            )
        except subprocess.TimeoutExpired:
            return "TIMEOUT", -1, f"cpp timeout {timeout}s"
        if pp.returncode != 0:
            return "CPP_FAIL", pp.returncode, (pp.stderr or pp.stdout).strip()
        if spec.lower_plooc:
            out.write_text(
                lower_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")),
                encoding="utf-8",
            )
        inputs.append(str(out))

    cmd = [
        cbmc, "--arch", "armel", "--os", "linux", "--gcc", "--c11",
        "--unwind", str(spec.unwind),
        "--unwinding-assertions", "--slice-formula", "--sat-solver", "cadical",
        *inputs,
    ]
    try:
        res = subprocess.run(
            cmd,
            cwd=tmp_dir,
            capture_output=True,
            text=True,
            errors="replace",
            timeout=timeout,
        )
    except subprocess.TimeoutExpired:
        return "TIMEOUT", -1, f"cbmc timeout {timeout}s"

    detail = "\n".join((res.stdout + "\n" + res.stderr).splitlines()[-25:])
    if res.returncode == 0:
        return "OK", 0, ""
    if res.returncode == CBMC_VERIFICATION_FAILED_RC or "VERIFICATION FAILED" in res.stdout:
        return "FALSIFIED", res.returncode, detail
    return "CBMC_ERR", res.returncode, detail


def run_one(
    spec: HarnessSpec,
    repo_root: Path,
    manifest_dir: Path,
    compiler: str,
    cbmc: str,
    timeout: int,
    mutant: MutantSpec | None = None,
) -> tuple[str, str, str, float, str]:
    """Run either a clean harness or a single mutant negative-proof check."""
    t0 = time.monotonic()
    label = f"{spec.name}::{mutant.name}" if mutant is not None else spec.name
    kind = "mutant" if mutant is not None else "harness"

    if spec.is_script:
        if mutant is not None:
            return kind, label, "MUTANT_ERR", time.monotonic() - t0, "script harnesses do not support mutants"
        try:
            proc = subprocess.run(
                [sys.executable, str(_resolve_path(repo_root, spec.sources[0])),
                 "--compiler", compiler, "--cbmc", cbmc],
                cwd=repo_root,
                capture_output=True,
                text=True,
                errors="replace",
                timeout=timeout,
            )
            dt = time.monotonic() - t0
            status = "PASS" if proc.returncode == 0 else f"FAIL({proc.returncode})"
            detail = (proc.stderr or proc.stdout or "").strip()
            return kind, label, status, dt, detail
        except subprocess.TimeoutExpired:
            return kind, label, "TIMEOUT", time.monotonic() - t0, f"exceeded {timeout}s"

    cfg_dir = _resolve_cfg_dir(spec, repo_root, manifest_dir)
    sources = [_resolve_path(repo_root, rel) for rel in spec.sources]

    with tempfile.TemporaryDirectory(prefix=f"vsf-cbmc-{spec.name}-") as tmp:
        tmp_dir = Path(tmp)
        extra_inc: list[Path] = []
        if mutant is not None:
            try:
                extra_inc, sources = _prepare_mutant(repo_root, cfg_dir, sources, mutant, tmp_dir)
            except Exception as exc:  # noqa: BLE001
                return kind, label, "MUTANT_ERR", time.monotonic() - t0, str(exc)

        outcome, rc, detail = _run_cbmc_pipeline(
            spec, repo_root, cfg_dir, sources, extra_inc, compiler, cbmc, timeout, tmp_dir
        )
        dt = time.monotonic() - t0
        if mutant is None:
            if outcome == "OK":
                return kind, label, "PASS", dt, ""
            if outcome == "TIMEOUT":
                return kind, label, "TIMEOUT", dt, detail
            if outcome == "CPP_FAIL":
                return kind, label, f"CPP_FAIL({rc})", dt, detail
            return kind, label, f"FAIL({rc})", dt, detail

        if outcome == "FALSIFIED":
            return kind, label, "KILLED", dt, ""
        if outcome == "OK":
            return kind, label, "SURVIVED", dt, (
                f"Mutant '{mutant.name}' survived CBMC verification (expected CBMC failure)"
            )
        if outcome == "TIMEOUT":
            return kind, label, "TIMEOUT", dt, detail
        if outcome == "CPP_FAIL":
            return kind, label, f"CPP_FAIL({rc})", dt, detail
        return kind, label, f"CBMC_ERR({rc})", dt, detail


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=DEFAULT_MANIFEST, help="Path to CBMC manifest JSON")
    parser.add_argument("--repo-root", type=Path, default=DEFAULT_REPO_ROOT, help="Repository root directory")
    parser.add_argument("--group", help="Comma-separated group names to run")
    parser.add_argument("--case", help="Comma-separated harness names to run")
    parser.add_argument("--list", action="store_true", help="List registered harnesses and exit")
    parser.add_argument(
        "--verify-mutants",
        action="store_true",
        help="Also run manifest mutants and assert CBMC kills each mutant",
    )
    parser.add_argument("-j", "--jobs", type=int, default=min(12, os.cpu_count() or 4))
    parser.add_argument("--timeout", type=int, default=90)
    parser.add_argument("--compiler", default="arm-none-eabi-gcc")
    parser.add_argument("--cbmc", default="cbmc")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be >= 1")
    if args.timeout < 1:
        parser.error("--timeout must be >= 1")

    manifest_path = args.manifest.resolve()
    repo_root = args.repo_root.resolve()
    all_harnesses = load_manifest(manifest_path)

    selected = list(all_harnesses)
    if args.group is not None:
        groups = {g.strip() for g in args.group.split(",") if g.strip()}
        if not groups:
            parser.error("--group must specify at least one group name")
        known = {h.group for h in all_harnesses}
        unknown = groups - known
        if unknown:
            print(f"Unknown group(s): {', '.join(sorted(unknown))}. Known: {', '.join(sorted(known))}", file=sys.stderr)
            return 2
        selected = [h for h in selected if h.group in groups]
    if args.case is not None:
        cases = {c.strip() for c in args.case.split(",") if c.strip()}
        if not cases:
            parser.error("--case must specify at least one harness name")
        known = {h.name for h in all_harnesses}
        unknown = cases - known
        if unknown:
            print(f"Unknown case(s): {', '.join(sorted(unknown))}", file=sys.stderr)
            return 2
        selected = [h for h in selected if h.name in cases]
    if not selected:
        parser.error("No harnesses matched the requested filters")

    if args.list:
        for h in selected:
            mut_info = f" mutants={len(h.mutants)}" if h.mutants else ""
            print(f"{h.group:12s} {h.name:28s} unwind={h.unwind}{mut_info}")
        return 0

    tasks: list[tuple[HarnessSpec, MutantSpec | None]] = []
    for h in selected:
        tasks.append((h, None))
        if args.verify_mutants:
            for m in h.mutants:
                tasks.append((h, m))

    results = []
    t_all = time.monotonic()
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futs = {
            pool.submit(
                run_one, h, repo_root, manifest_path.parent,
                args.compiler, args.cbmc, args.timeout, mutant,
            ): (idx, h, mutant)
            for idx, (h, mutant) in enumerate(tasks)
        }
        for fut in as_completed(futs):
            idx, h, _ = futs[fut]
            kind, label, status, dt, detail = fut.result()
            results.append((idx, h.group, kind, label, status, dt, detail))
            print(f"[{status:10s}] {h.group:12s} {label:40s} ({dt:6.2f}s)", flush=True)

    results.sort(key=lambda r: r[0])
    harness_res = [r for r in results if r[2] == "harness"]
    mutant_res = [r for r in results if r[2] == "mutant"]
    failed = [
        r for r in results
        if not ((r[2] == "harness" and r[4] == "PASS") or (r[2] == "mutant" and r[4] == "KILLED"))
    ]

    elapsed = time.monotonic() - t_all
    h_pass = sum(1 for r in harness_res if r[4] == "PASS")
    if args.verify_mutants:
        m_kill = sum(1 for r in mutant_res if r[4] == "KILLED")
        print(
            f"\nSummary: {h_pass}/{len(harness_res)} harnesses passed, "
            f"{m_kill}/{len(mutant_res)} mutants killed in {elapsed:.2f}s"
        )
    else:
        print(f"\nSummary: {h_pass}/{len(harness_res)} passed in {elapsed:.2f}s")

    for _, group, _, label, status, dt, detail in failed:
        print(f"\n--- {group}/{label} {status} ({dt:.2f}s) ---\n{detail}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
