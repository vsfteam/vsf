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

ACSL_ROOT = Path(__file__).resolve().parent
DEFAULT_REPO_ROOT = ACSL_ROOT.parents[2]
SCRIPTS_DIR = Path(__file__).resolve().parents[1] / "scripts"
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from spec_autodiscover import (  # noqa: E402
    format_path_ref,
    is_excluded_rel,
    iter_c_tag_directives,
    normalize_defines,
    normalize_flag_values,
    parse_colon_mutant,
    resolve_candidate_path,
    split_csv_values,
    split_kv_line,
)

CPP_WRAPPER = SCRIPTS_DIR / "vsf_cpp_plooc.py"
SOURCE_SCAN_SUFFIXES = frozenset({".c", ".h", ".inc"})
EXCLUDED_DIR_PARTS = frozenset({"vendor", "3rd-party", "third_party", "raw"})
_KNOWN_ACSL_KEYS = frozenset({
    "unit", "name", "description", "mode", "timeout", "provers", "functions",
    "mutant", "mutants", "extra_cpp", "cpp_args", "defines", "wp_args",
    "extra_wp", "wp_model", "acsl", "files", "machdep",
})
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


def _apply_acsl_json_payload(payload: dict[str, Any], meta: dict[str, Any]) -> None:
    for k in ("unit", "name", "description", "mode", "provers", "machdep", "wp_model", "acsl"):
        if k in payload:
            meta[k] = payload[k]
    if "timeout" in payload:
        meta["timeout"] = int(payload["timeout"])
    if "functions" in payload:
        meta["functions"].extend(split_csv_values(payload["functions"]))
    for ck in ("extra_cpp", "cpp_args"):
        if ck in payload:
            meta["cpp_args"].extend(normalize_flag_values(payload[ck]))
    if "defines" in payload:
        meta["cpp_args"].extend(normalize_defines(payload["defines"]))
    for wk in ("wp_args", "extra_wp"):
        if wk in payload:
            meta["explicit_wp_args"] = True
            meta["wp_args"].extend(normalize_flag_values(payload[wk]))
    if "files" in payload:
        meta["files"].extend(split_csv_values(payload["files"]))
    for lk in ("eva_args", "expect_stdout"):
        if lk in payload:
            meta[lk] = list(payload[lk])
    mut_list = list(payload.get("mutants", []))
    if "mutant" in payload and isinstance(payload["mutant"], dict):
        mut_list.append(payload["mutant"])
    for m in mut_list:
        meta["mutants"].append({
            "name": m["name"],
            "file": m["file"],
            "old": m.get("old", m.get("find", "")),
            "new": m.get("new", m.get("replace", "")),
            **({"expect_stdout": m["expect_stdout"]} if "expect_stdout" in m else {}),
        })


def _new_acsl_meta() -> dict[str, Any]:
    return {
        "cpp_args": [],
        "wp_args": [],
        "functions": [],
        "mutants": [],
        "files": [],
        "explicit_wp_args": False,
    }


def _parse_acsl_metadata(text: str) -> list[dict[str, Any]]:
    """Parse top-of-file @acsl / @acsl-json directives into 1 or more unit metadata dicts."""
    base_meta = _new_acsl_meta()
    extra_units: list[dict[str, Any]] = []

    for kind, item in iter_c_tag_directives(text, "@acsl", "@acsl-json"):
        if kind == "json":
            if "units" in item and isinstance(item["units"], list):
                for u_payload in item["units"]:
                    u_meta = _new_acsl_meta()
                    _apply_acsl_json_payload(u_payload, u_meta)
                    extra_units.append(u_meta)
            else:
                _apply_acsl_json_payload(item, base_meta)
        else:
            for k, v in split_kv_line(item, _KNOWN_ACSL_KEYS):
                if k in ("unit", "name"):
                    base_meta["unit"] = v
                elif k in ("description", "mode", "provers", "machdep", "wp_model", "acsl"):
                    base_meta[k] = v
                elif k == "timeout":
                    base_meta["timeout"] = int(v)
                elif k == "functions":
                    base_meta["functions"].extend(split_csv_values(v))
                elif k in ("extra_cpp", "cpp_args"):
                    base_meta["cpp_args"].extend(normalize_flag_values(v))
                elif k == "defines":
                    base_meta["cpp_args"].extend(normalize_defines(v))
                elif k in ("wp_args", "extra_wp"):
                    base_meta["explicit_wp_args"] = True
                    base_meta["wp_args"].extend(normalize_flag_values(v))
                elif k == "files":
                    base_meta["files"].extend(split_csv_values(v))
                elif k in ("mutant", "mutants"):
                    base_meta["mutants"].append(parse_colon_mutant(v, find_key="old", replace_key="new"))

    if extra_units:
        return extra_units
    return [base_meta]


def _pair_sibling_acsl(wp_path: Path, wp_siblings: list[Path], acsl_siblings: list[Path]) -> list[Path]:
    if not acsl_siblings:
        return []
    if len(wp_siblings) == 1:
        return acsl_siblings
    stems = [s.name[: -len("_wp.c")] for s in wp_siblings]
    my_stem = wp_path.name[: -len("_wp.c")]
    paired: list[Path] = []
    for acsl in acsl_siblings:
        a_stem = acsl.stem
        matches = [st for st in stems if a_stem == st or a_stem.startswith(st + "_") or a_stem.startswith(st + ".")]
        if matches and max(matches, key=len) == my_stem:
            paired.append(acsl)
    return paired


def _default_zero_manifest_settings(spec_root: Path, source_root: Path, cfg_dir: Path) -> dict[str, Any]:
    cpp_args = ["-std=gnu11", "-fms-extensions", "-D__CPU_X64__", "-D__LINUX__"]
    if cfg_dir.is_dir():
        cpp_args.append(f"-I{format_path_ref(cfg_dir, source_root)}")
    elif (ACSL_ROOT / "cfg").is_dir():
        cpp_args.append(f"-I{format_path_ref(ACSL_ROOT / 'cfg', source_root)}")
    common_reg = source_root / "test/module/hal/common_regression"
    if common_reg.is_dir():
        cpp_args.append(f"-I{format_path_ref(common_reg, source_root)}")
    src_sub = source_root / "source"
    if src_sub.is_dir():
        cpp_args.append(f"-I{format_path_ref(src_sub, source_root)}")
    if source_root.is_dir() and (not src_sub.is_dir() or source_root != DEFAULT_REPO_ROOT):
        cpp_args.append(f"-I{source_root}")
    if source_root != DEFAULT_REPO_ROOT and (DEFAULT_REPO_ROOT / "source").is_dir():
        cpp_args.append(f"-I{DEFAULT_REPO_ROOT / 'source'}")
    return {
        "cpp_args": cpp_args,
        "machdep": "gcc_x86_64",
        "provers": "qed,alt-ergo,z3",
        "timeout": 10,
    }


def discover_acsl_units(spec_root: Path, source_root: Path) -> list[dict[str, Any]]:
    """Auto-discover **/*_wp.c and **/*_eva.c units under spec_root and pair sibling *.acsl files."""
    spec_root_res = spec_root.resolve()
    harness_paths = [
        p for p in sorted(
            [*spec_root_res.rglob("*_wp.c"), *spec_root_res.rglob("*_eva.c")],
            key=lambda x: x.relative_to(spec_root_res).as_posix(),
        )
        if p.is_file() and not is_excluded_rel(p.relative_to(spec_root_res))
    ]
    by_dir: dict[Path, list[Path]] = {}
    for p in harness_paths:
        if p.name.endswith("_wp.c"):
            by_dir.setdefault(p.parent, []).append(p)

    units: list[dict[str, Any]] = []
    seen_names: set[str] = set()
    for wp_path in harness_paths:
        rel = wp_path.relative_to(spec_root_res)
        is_eva = wp_path.name.endswith("_eva.c")
        suffix = "_eva.c" if is_eva else "_wp.c"
        meta_list = _parse_acsl_metadata(wp_path.read_text(encoding="utf-8", errors="replace"))
        for meta in meta_list:
            derived_name = wp_path.name[: -len(suffix)]
            explicit_name = meta.get("unit") or meta.get("name")
            name = str(explicit_name) if explicit_name else derived_name
            if not explicit_name and name in seen_names:
                name = rel.as_posix()[: -len(suffix)].replace("/", "_")
            seen_names.add(name)

            primary_file = format_path_ref(wp_path, source_root)
            extra_files = [
                format_path_ref(Path(resolve_candidate_path(f, (source_root, wp_path.parent, spec_root_res))), source_root)
                for f in meta["files"]
            ]
            files = list(dict.fromkeys([primary_file, *extra_files]))

            mode = str(meta.get("mode", "eva" if is_eva else "wp"))
            wp_args = list(meta["wp_args"])
            if mode == "wp" and not meta.get("explicit_wp_args"):
                if "-acsl-import" not in wp_args:
                    acsl_override = meta.get("acsl")
                    paired: list[str] = []
                    if acsl_override is not None:
                        if str(acsl_override).strip().lower() != "none":
                            for tok in split_csv_values(str(acsl_override)):
                                resolved = resolve_candidate_path(tok, (wp_path.parent, spec_root_res, source_root))
                                paired.append(format_path_ref(Path(resolved), source_root) if Path(resolved).exists() else resolved)
                    else:
                        acsl_siblings = sorted(wp_path.parent.glob("*.acsl"))
                        paired_paths = _pair_sibling_acsl(wp_path, by_dir.get(wp_path.parent, [wp_path]), acsl_siblings)
                        paired = [format_path_ref(ap, source_root) for ap in paired_paths]
                    if paired:
                        wp_args = ["-acsl-import", ",".join(paired), *wp_args]

                if "-wp-rte" not in wp_args:
                    wp_args.append("-wp-rte")
                if "-wp-model" not in wp_args:
                    wp_args.extend(["-wp-model", str(meta.get("wp_model", "Typed"))])

            unit: dict[str, Any] = {
                "name": name,
                "description": str(meta.get("description") or f"Auto-discovered {mode.upper()} unit ({rel.as_posix()})"),
                "mode": mode,
                "files": files,
            }
            if mode == "wp" and wp_args:
                unit["wp_args"] = wp_args
            if meta["cpp_args"]:
                unit["cpp_args"] = list(meta["cpp_args"])
            if meta["functions"]:
                unit["functions"] = list(dict.fromkeys(meta["functions"]))
            for opt_key in ("timeout", "provers", "machdep", "eva_args", "expect_stdout"):
                if opt_key in meta:
                    unit[opt_key] = meta[opt_key]
            if meta["mutants"]:
                unit["mutants"] = list(meta["mutants"])
            units.append(unit)
    return units


def load_acsl_config(
    spec_root: Path,
    source_root: Path,
    cfg_dir: Path,
    manifest_path: Path | None = None,
    *,
    discover: bool = False,
    no_discover: bool = False,
) -> tuple[dict[str, Any], list[dict[str, Any]]]:
    """Load defaults + units from manifest.json and/or auto-discovery without duplicates."""
    defaults: dict[str, Any]
    units: list[dict[str, Any]] = []

    if manifest_path is not None:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        defaults = dict(manifest.get("defaults", {}))
        units.extend(manifest.get("units", []))
        run_discover = discover and not no_discover
    else:
        default_manifest = spec_root / "manifest.json"
        if default_manifest.is_file():
            manifest = json.loads(default_manifest.read_text(encoding="utf-8"))
            defaults = dict(manifest.get("defaults", {}))
            units.extend(manifest.get("units", []))
            run_discover = not no_discover
        else:
            if no_discover:
                raise FileNotFoundError(f"ACSL manifest not found: {default_manifest}")
            defaults = _default_zero_manifest_settings(spec_root, source_root, cfg_dir)
            run_discover = True

    if cfg_dir != ACSL_ROOT / "cfg" and cfg_dir.is_dir():
        cpp_args = list(defaults.get("cpp_args", []))
        cfg_flag = f"-I{cfg_dir}"
        if cfg_flag not in cpp_args:
            defaults["cpp_args"] = [cfg_flag, *cpp_args]

    if not run_discover:
        return defaults, units

    seen_names = {u["name"] for u in units}
    seen_files: set[Path] = set()
    for u in units:
        for f in u.get("files", []):
            seen_files.add(_resolve_repo_path(source_root, f).resolve())
            seen_files.add(_resolve_repo_path(spec_root, f).resolve())

    for cand in discover_acsl_units(spec_root, source_root):
        primary_resolved = _resolve_repo_path(source_root, cand["files"][0]).resolve()
        if primary_resolved in seen_files or cand["name"] in seen_names:
            continue
        units.append(cand)
        seen_names.add(cand["name"])

    return defaults, units


def _prepare_mutant(
    repo_root: Path,
    mutant: dict[str, Any],
    cpp_args: list[str],
    files: list[str],
    tmp_dir: Path,
) -> tuple[list[str], list[str]]:
    rel_file = mutant["file"]
    src_path = _resolve_repo_path(repo_root, rel_file)
    if not src_path.is_file() and files:
        cand = _resolve_repo_path(Path(files[0]).parent, rel_file)
        if cand.is_file():
            src_path = cand
    text = src_path.read_text(encoding="utf-8")
    old, new = mutant["old"], mutant["new"]
    hits = text.count(old)
    if hits != 1:
        raise RuntimeError(f"Mutant {mutant['name']}: expected 1 occurrence in {rel_file}, found {hits}")
    mutated = text.replace(old, new, 1)

    override_root = tmp_dir / "override"
    rel_norm = Path(rel_file).as_posix()
    if rel_norm.startswith("source/"):
        sub_rel = rel_norm[len("source/") :]
    else:
        try:
            sub_rel = src_path.resolve().relative_to(repo_root.resolve()).as_posix()
        except ValueError:
            sub_rel = Path(rel_file).name
    sub_path = Path(sub_rel)
    dst_path = override_root / sub_path
    dst_path.parent.mkdir(parents=True, exist_ok=True)
    if rel_norm.startswith("source/"):
        for rel_dir in (sub_path.parent, *sub_path.parent.parents):
            if rel_dir == Path("."):
                src_dir = repo_root / "source"
                dst_dir = override_root
            else:
                src_dir = repo_root / "source" / rel_dir
                dst_dir = override_root / rel_dir
            if src_dir.is_dir():
                dst_dir.mkdir(parents=True, exist_ok=True)
                for entry in src_dir.iterdir():
                    target = dst_dir / entry.name
                    if entry.is_file() and not target.exists():
                        shutil.copy2(entry, target)
                    elif entry.is_dir() and not target.exists():
                        try:
                            os.symlink(entry.resolve(), target, target_is_directory=True)
                        except OSError:
                            shutil.copytree(entry, target)
    dst_path.write_text(mutated, encoding="utf-8")

    src_resolved = src_path.resolve()
    new_cpp = [f"-I{override_root}", f"-I{dst_path.parent}", f"-I{src_path.parent}", *cpp_args]
    new_files = [
        str(dst_path) if _resolve_repo_path(repo_root, f).resolve() == src_resolved else f
        for f in files
    ]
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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, default=None, help="Path to ACSL manifest JSON (default: <root>/manifest.json if present)")
    parser.add_argument("--root", type=Path, default=ACSL_ROOT, help="ACSL spec root directory (default: test/spec/acsl)")
    parser.add_argument("--source-root", "--repo-root", dest="source_root", type=Path, default=DEFAULT_REPO_ROOT, help="Source repository root directory (default: VSF repo root)")
    parser.add_argument("--cfg-dir", type=Path, default=None, help="Config header directory (default: <root>/cfg)")
    parser.add_argument("--discover", action="store_true", help="Enable auto-discovery of **/*_wp.c under --root")
    parser.add_argument("--no-discover", action="store_true", help="Disable auto-discovery and require manifest.json")
    parser.add_argument("--unit", action="append", default=[], help="Unit name to run (repeatable or comma-separated)")
    parser.add_argument("--filter", action="append", default=[], help="Substring filter on unit name or files (repeatable or comma-separated)")
    parser.add_argument("--list", action="store_true", help="List manifest units and exit")
    parser.add_argument("--hygiene-only", action="store_true", help="Run only the source/ ACSL hygiene check and exit")
    parser.add_argument("--jobs", type=int, default=max(1, min(4, os.cpu_count() or 1)), help="Parallel workers")
    args = parser.parse_args()

    spec_root = args.root.resolve()
    if not spec_root.is_dir():
        parser.error(f"--root directory does not exist: {spec_root}")
    repo_root = args.source_root.resolve()
    cfg_dir = args.cfg_dir.resolve() if args.cfg_dir is not None else (spec_root / "cfg")
    manifest_path = args.manifest.resolve() if args.manifest is not None else None
    defaults, units = load_acsl_config(
        spec_root,
        repo_root,
        cfg_dir,
        manifest_path=manifest_path,
        discover=args.discover,
        no_discover=args.no_discover,
    )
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
