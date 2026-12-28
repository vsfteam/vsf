#!/usr/bin/env python3
"""Run VSF bounded CBMC proof harnesses in parallel from a declarative manifest."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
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

from spec_autodiscover import (  # noqa: E402
    format_path_ref,
    is_excluded_rel,
    iter_c_tag_directives,
    iter_hash_tag_directives,
    normalize_defines,
    normalize_flag_values,
    parse_bool_flag,
    parse_colon_mutant,
    resolve_candidate_path,
    split_csv_values,
    split_kv_line,
)
from vsf_cpp_plooc import flatten_plooc_ms_anon, lower_plooc_ms_anon  # noqa: E402

CBMC_VERIFICATION_FAILED_RC = 10
_KNOWN_CBMC_KEYS = frozenset({
    "name", "case", "group", "cfg", "cfg_dir", "unwind", "defines",
    "flags", "extra_args", "sources", "lower_plooc", "flatten_plooc", "is_script", "mutant",
})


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
    flatten_plooc: bool = False
    is_script: bool = False
    mutants: tuple[MutantSpec, ...] = ()


def _parse_cbmc_metadata(text: str, *, is_python: bool = False) -> dict[str, object]:
    meta: dict[str, object] = {
        "flags": [],
        "sources": [],
        "mutants": [],
    }
    directives = (
        iter_hash_tag_directives(text, "@cbmc", "@cbmc-json")
        if is_python
        else iter_c_tag_directives(text, "@cbmc", "@cbmc-json")
    )
    meta["_has_directive"] = bool(directives)
    for kind, item in directives:
        if kind == "json":
            payload = item
            for k in ("name", "case", "group", "cfg", "cfg_dir", "unwind", "lower_plooc", "flatten_plooc", "is_script"):
                if k in payload:
                    meta[k] = payload[k]
            if "defines" in payload:
                meta["flags"].extend(normalize_defines(payload["defines"]))
            for fk in ("flags", "extra_args"):
                if fk in payload:
                    meta["flags"].extend(normalize_flag_values(payload[fk]))
            if "sources" in payload:
                meta["sources"].extend(split_csv_values(payload["sources"]))
            mut_list = list(payload.get("mutants", []))
            if "mutant" in payload and isinstance(payload["mutant"], dict):
                mut_list.append(payload["mutant"])
            for m in mut_list:
                meta["mutants"].append(MutantSpec(
                    name=m["name"],
                    file=m["file"],
                    find=m.get("find", m.get("old", "")),
                    replace=m.get("replace", m.get("new", "")),
                ))
        else:
            for k, v in split_kv_line(item, _KNOWN_CBMC_KEYS):
                if k in ("name", "case"):
                    meta["name"] = v
                elif k in ("group", "cfg", "cfg_dir"):
                    meta[k] = v
                elif k == "unwind":
                    meta["unwind"] = int(v)
                elif k in ("lower_plooc", "flatten_plooc", "is_script"):
                    meta[k] = parse_bool_flag(v)
                elif k == "defines":
                    meta["flags"].extend(normalize_defines(v))
                elif k in ("flags", "extra_args"):
                    meta["flags"].extend(normalize_flag_values(v))
                elif k == "sources":
                    meta["sources"].extend(split_csv_values(v))
                elif k == "mutant":
                    m = parse_colon_mutant(v, find_key="find", replace_key="replace")
                    meta["mutants"].append(MutantSpec(**m))
    return meta


def _resolve_discovered_source(raw: str, source_root: Path, harness_dir: Path, spec_root: Path) -> str:
    resolved = resolve_candidate_path(raw, (source_root, harness_dir, spec_root))
    cand = Path(resolved)
    return format_path_ref(cand, source_root) if cand.is_absolute() else resolved


def discover_cbmc_harnesses(spec_root: Path, source_root: Path) -> tuple[HarnessSpec, ...]:
    """Auto-discover **/*_cbmc.c and @cbmc-tagged **/run.py harnesses under spec_root."""
    spec_root_res = spec_root.resolve()
    specs: list[HarnessSpec] = []
    seen_names: set[str] = set()
    candidates = sorted(
        [*spec_root_res.rglob("*_cbmc.c"), *spec_root_res.rglob("run.py")],
        key=lambda p: p.relative_to(spec_root_res).as_posix(),
    )
    for path in candidates:
        if not path.is_file():
            continue
        rel = path.relative_to(spec_root_res)
        if is_excluded_rel(rel):
            continue
        is_py = path.suffix == ".py"
        text = path.read_text(encoding="utf-8", errors="replace")
        meta = _parse_cbmc_metadata(text, is_python=is_py)
        if is_py and not meta.get("_has_directive"):
            continue

        derived_name = path.name[: -len("_cbmc.c")] if not is_py else rel.parent.as_posix().replace("/", "_")
        explicit_name = meta.get("name") or meta.get("case")
        name = str(explicit_name) if explicit_name else derived_name
        if not explicit_name and name in seen_names:
            name = rel.with_suffix("").as_posix().replace("/", "_")
        seen_names.add(name)

        group = str(meta.get("group") or (rel.parts[0] if len(rel.parts) > 1 else "default"))
        primary_src = format_path_ref(path, source_root)
        extra_sources = [
            _resolve_discovered_source(s, source_root, path.parent, spec_root_res)
            for s in meta["sources"]
        ]
        sources = tuple(dict.fromkeys([primary_src, *extra_sources]))
        specs.append(HarnessSpec(
            name=name,
            group=group,
            sources=sources,
            flags=tuple(meta["flags"]),
            unwind=int(meta.get("unwind", 4)),
            cfg=str(meta.get("cfg", "")),
            cfg_dir=str(meta.get("cfg_dir", "")),
            lower_plooc=bool(meta.get("lower_plooc", False)),
            flatten_plooc=bool(meta.get("flatten_plooc", False)),
            is_script=bool(meta.get("is_script", is_py)),
            mutants=tuple(meta["mutants"]),
        ))
    return tuple(specs)


def load_harnesses(
    spec_root: Path,
    source_root: Path,
    manifest_path: Path | None = None,
    *,
    discover: bool = False,
    no_discover: bool = False,
) -> tuple[HarnessSpec, ...]:
    """Load harnesses from manifest.json and/or auto-discovery without duplicates."""
    specs: list[HarnessSpec] = []
    if manifest_path is not None:
        specs.extend(load_manifest(manifest_path))
        run_discover = discover and not no_discover
    else:
        default_manifest = spec_root / "manifest.json"
        if default_manifest.is_file():
            specs.extend(load_manifest(default_manifest))
            run_discover = not no_discover
        else:
            if no_discover:
                raise FileNotFoundError(f"CBMC manifest not found: {default_manifest}")
            run_discover = True

    if not run_discover:
        return tuple(specs)

    manifest_names = {s.name for s in specs}
    manifest_sources: set[Path] = set()
    for s in specs:
        for src in s.sources:
            manifest_sources.add(_resolve_path(source_root, src).resolve())
            manifest_sources.add(_resolve_path(spec_root, src).resolve())

    for cand in discover_cbmc_harnesses(spec_root, source_root):
        primary_resolved = _resolve_path(source_root, cand.sources[0]).resolve()
        if primary_resolved in manifest_sources or cand.name in manifest_names:
            continue
        specs.append(cand)
        manifest_names.add(cand.name)
    return tuple(specs)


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


def _resolve_cfg_dir(
    spec: HarnessSpec,
    repo_root: Path,
    spec_root: Path,
    cli_cfg_dir: Path | None = None,
) -> Path:
    if spec.cfg_dir:
        for base in (repo_root, spec_root):
            cand = _resolve_path(base, spec.cfg_dir)
            if cand.is_dir():
                return cand
        return _resolve_path(repo_root, spec.cfg_dir)
    base_cfg_dir = cli_cfg_dir if cli_cfg_dir is not None else (spec_root / "cfg")
    if spec.cfg:
        local_cfg = base_cfg_dir / spec.cfg
        if local_cfg.is_dir():
            return local_cfg
        fallback_cfg = CBMC_ROOT / "cfg" / spec.cfg
        if fallback_cfg.is_dir():
            return fallback_cfg
        return local_cfg
    if base_cfg_dir.is_dir():
        return base_cfg_dir
    return CBMC_ROOT / "cfg"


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
    spec_root: Path | None = None,
) -> tuple[list[Path], list[Path]]:
    """Apply a single-occurrence source mutation in tmp_dir preserving relative #includes."""
    src_path = _resolve_path(repo_root, mutant.file)
    if not src_path.is_file() and spec_root is not None:
        cand = _resolve_path(spec_root, mutant.file)
        if cand.is_file():
            src_path = cand
    if not src_path.is_file() and sources:
        cand = _resolve_path(sources[0].parent, mutant.file)
        if cand.is_file():
            src_path = cand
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

    src_resolved = src_path.resolve()
    repo_resolved = repo_root.resolve()
    try:
        sub_path = src_resolved.relative_to(repo_resolved)
        mirror_base = repo_root
    except ValueError:
        mirror_base = src_resolved.parent
        sub_path = Path(src_resolved.name)

    override_repo = tmp_dir / "override_repo"
    dst_path = _mirror_tree_for_override(mirror_base, override_repo, sub_path)
    dst_path.write_text(mutated, encoding="utf-8")
    extra_inc.append(dst_path.parent)
    if sub_path.parent != Path(".") and override_repo not in extra_inc:
        extra_inc.append(override_repo)
    try:
        cfg_rel = cfg_dir.resolve().relative_to(repo_resolved)
        if (override_repo / cfg_rel).is_dir():
            extra_inc.insert(0, override_repo / cfg_rel)
    except ValueError:
        pass

    base_resolved = mirror_base.resolve()
    new_sources = []
    for s in sources:
        try:
            rel_from_base = s.resolve().relative_to(base_resolved)
            cand = override_repo / rel_from_base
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
    inc_dirs: list[Path] = [*extra_inc, cfg_dir]
    if vsf_src.is_dir():
        inc_dirs.append(vsf_src)
    if repo_root.is_dir() and (not vsf_src.is_dir() or repo_root != DEFAULT_REPO_ROOT):
        inc_dirs.append(repo_root)
    default_vsf_src = DEFAULT_REPO_ROOT / "source"
    if repo_root != DEFAULT_REPO_ROOT and default_vsf_src.is_dir():
        inc_dirs.append(default_vsf_src)
    if common_inc.is_dir():
        inc_dirs.append(common_inc)
    inc_flags = [f"-I{p}" for p in dict.fromkeys(inc_dirs)]
    cpp = [
        compiler, "-E", "-std=c11", "-mcpu=cortex-m33", "-mthumb",
        *inc_flags, "-fms-extensions", *spec.flags,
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
        if spec.flatten_plooc:
            out.write_text(
                flatten_plooc_ms_anon(out.read_text(encoding="utf-8", errors="replace")),
                encoding="utf-8",
            )
        elif spec.lower_plooc:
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
    cli_cfg_dir: Path | None = None,
) -> tuple[str, str, str, float, str]:
    """Run either a clean harness or a single mutant negative-proof check."""
    t0 = time.monotonic()
    label = f"{spec.name}::{mutant.name}" if mutant is not None else spec.name
    kind = "mutant" if mutant is not None else "harness"

    if spec.is_script:
        if mutant is not None:
            return kind, label, "MUTANT_ERR", time.monotonic() - t0, "script harnesses do not support mutants"
        try:
            script_path = _resolve_path(repo_root, spec.sources[0])
            if not script_path.is_file():
                script_path = _resolve_path(manifest_dir, spec.sources[0])
            proc = subprocess.run(
                [sys.executable, str(script_path),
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

    cfg_dir = _resolve_cfg_dir(spec, repo_root, manifest_dir, cli_cfg_dir=cli_cfg_dir)
    sources = [_resolve_path(repo_root, rel) for rel in spec.sources]

    with tempfile.TemporaryDirectory(prefix=f"vsf-cbmc-{spec.name}-") as tmp:
        tmp_dir = Path(tmp)
        extra_inc: list[Path] = []
        if mutant is not None:
            try:
                extra_inc, sources = _prepare_mutant(
                    repo_root, cfg_dir, sources, mutant, tmp_dir, spec_root=manifest_dir
                )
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
    parser.add_argument("--manifest", type=Path, default=None, help="Path to CBMC manifest JSON (default: <root>/manifest.json if present)")
    parser.add_argument("--root", type=Path, default=CBMC_ROOT, help="CBMC spec root directory to scan/load (default: test/spec/cbmc)")
    parser.add_argument("--source-root", "--repo-root", dest="source_root", type=Path, default=DEFAULT_REPO_ROOT, help="Source repository root directory (default: VSF repo root)")
    parser.add_argument("--cfg-dir", type=Path, default=None, help="Config header root directory (default: <root>/cfg)")
    parser.add_argument("--discover", action="store_true", help="Enable auto-discovery of **/*_cbmc.c under --root (auto-enabled if manifest.json is absent)")
    parser.add_argument("--no-discover", action="store_true", help="Disable auto-discovery and require manifest.json")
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

    spec_root = args.root.resolve()
    if not spec_root.is_dir():
        parser.error(f"--root directory does not exist: {spec_root}")
    repo_root = args.source_root.resolve()
    manifest_path = args.manifest.resolve() if args.manifest is not None else None
    cli_cfg_dir = args.cfg_dir.resolve() if args.cfg_dir is not None else None
    all_harnesses = load_harnesses(
        spec_root,
        repo_root,
        manifest_path=manifest_path,
        discover=args.discover,
        no_discover=args.no_discover,
    )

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
                run_one, h, repo_root, spec_root,
                args.compiler, args.cbmc, args.timeout, mutant, cli_cfg_dir,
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
