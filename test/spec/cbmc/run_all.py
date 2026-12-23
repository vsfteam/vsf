#!/usr/bin/env python3
"""Run VSF bounded CBMC proof harnesses in parallel from a declarative manifest."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
import json
import os
from pathlib import Path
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


def load_manifest(manifest_path: Path) -> tuple[HarnessSpec, ...]:
    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    specs = []
    for item in data.get("harnesses", []):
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
        ))
    return tuple(specs)


def _resolve_path(base: Path, rel: str) -> Path:
    p = Path(rel)
    return p if p.is_absolute() else (base / p)


def run_one(
    spec: HarnessSpec,
    repo_root: Path,
    manifest_dir: Path,
    compiler: str,
    cbmc: str,
    timeout: int,
) -> tuple[str, str, float, str]:
    t0 = time.monotonic()
    if spec.is_script:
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
            return spec.name, status, dt, detail
        except subprocess.TimeoutExpired:
            return spec.name, "TIMEOUT", time.monotonic() - t0, f"exceeded {timeout}s"

    if spec.cfg_dir:
        cfg_dir = _resolve_path(repo_root, spec.cfg_dir)
    else:
        local_cfg = manifest_dir / "cfg" / spec.cfg
        cfg_dir = local_cfg if local_cfg.is_dir() else (CBMC_ROOT / "cfg" / spec.cfg)

    vsf_src = repo_root / "source"
    cpp = [
        compiler, "-E", "-std=c11", "-mcpu=cortex-m33", "-mthumb",
        f"-I{cfg_dir}", f"-I{vsf_src}", "-fms-extensions", *spec.flags,
    ]
    with tempfile.TemporaryDirectory(prefix=f"vsf-cbmc-{spec.name}-") as tmp:
        tmp_dir = Path(tmp)
        inputs = []
        for idx, rel in enumerate(spec.sources):
            src = _resolve_path(repo_root, rel)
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
                return spec.name, "TIMEOUT", time.monotonic() - t0, f"cpp timeout {timeout}s"
            if pp.returncode != 0:
                return spec.name, f"CPP_FAIL({pp.returncode})", time.monotonic() - t0, (pp.stderr or pp.stdout).strip()
            if spec.lower_plooc:
                out.write_text(lower_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")), encoding="utf-8")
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
            return spec.name, "TIMEOUT", time.monotonic() - t0, f"cbmc timeout {timeout}s"
        dt = time.monotonic() - t0
        if res.returncode == 0:
            return spec.name, "PASS", dt, ""
        detail = "\n".join((res.stdout + "\n" + res.stderr).splitlines()[-25:])
        return spec.name, f"FAIL({res.returncode})", dt, detail


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=DEFAULT_MANIFEST, help="Path to CBMC manifest JSON")
    parser.add_argument("--repo-root", type=Path, default=DEFAULT_REPO_ROOT, help="Repository root directory")
    parser.add_argument("--group", help="Comma-separated group names to run")
    parser.add_argument("--case", help="Comma-separated harness names to run")
    parser.add_argument("--list", action="store_true", help="List registered harnesses and exit")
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
            print(f"{h.group:12s} {h.name:28s} unwind={h.unwind}")
        return 0

    results = []
    t_all = time.monotonic()
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futs = {
            pool.submit(run_one, h, repo_root, manifest_path.parent, args.compiler, args.cbmc, args.timeout): h
            for h in selected
        }
        for fut in as_completed(futs):
            h = futs[fut]
            name, status, dt, detail = fut.result()
            results.append((h.group, name, status, dt, detail))
            print(f"[{status:10s}] {h.group:12s} {name:28s} ({dt:6.2f}s)", flush=True)

    order = {h.name: i for i, h in enumerate(selected)}
    results.sort(key=lambda r: order[r[1]])
    failed = [r for r in results if r[2] != "PASS"]
    print(f"\nSummary: {len(results) - len(failed)}/{len(results)} passed in {time.monotonic() - t_all:.2f}s")
    for group, name, status, dt, detail in failed:
        print(f"\n--- {group}/{name} {status} ({dt:.2f}s) ---\n{detail}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
