#!/usr/bin/env python3
"""HEAD^{tree}-attested verification evidence and required-boundary hard gate.

Fail-closed invariants:
  1. Derives required verification boundaries from `git diff --name-only <base>..HEAD`:
     - `source/` (or `vsf_private/`) -> UNIT + EOL_PRESERVATION + 3_PILLAR (or explicit exemption)
     - `source/component/usb/`, `source/component/ui/`, `source/kernel/`
       (and `vsf_private/component/{usb,ui}/`) -> ALSO INTEGRATION_OR_SYSTEM
     - `example/`, `board/`, `application.*/` -> ALSO RUNTIME_HARDWARE_OR_E2E
     - `script/`, `scripts/`, `tools/`, `test/`, `tests/` -> UNIT + EOL_PRESERVATION
     - Any modified path -> EOL_PRESERVATION
  2. Binds every attestation record strictly to exact `git rev-parse HEAD^{tree}`:
     - `record.tree_hash != head_tree_hash` -> STALE_EVIDENCE
     - `record.level == "BUILD_ONLY"` -> COMPILE_ONLY_NOT_VERIFIED
     - `record.exit_code != 0` -> FAILED_BOUNDARY
     - Unsatisfied required boundary -> MISSING_BOUNDARY
  3. `--promote-pr <N>` runs the gate FIRST and calls `gh pr ready <N>` ONLY on PASS,
     auto-suggesting `gh pr ready --undo <N>` on FAIL.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import datetime as dt
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
from typing import Any, Callable, Sequence

BOUNDARY_UNIT = "UNIT"
BOUNDARY_EOL_PRESERVATION = "EOL_PRESERVATION"
BOUNDARY_THREE_PILLAR = "3_PILLAR"
BOUNDARY_INTEGRATION_OR_SYSTEM = "INTEGRATION_OR_SYSTEM"
BOUNDARY_RUNTIME_HARDWARE_OR_E2E = "RUNTIME_HARDWARE_OR_E2E"

ALL_BOUNDARIES: tuple[str, ...] = (
    BOUNDARY_UNIT,
    BOUNDARY_EOL_PRESERVATION,
    BOUNDARY_THREE_PILLAR,
    BOUNDARY_INTEGRATION_OR_SYSTEM,
    BOUNDARY_RUNTIME_HARDWARE_OR_E2E,
)
EXEMPTABLE_BOUNDARIES: frozenset[str] = frozenset({BOUNDARY_THREE_PILLAR})

LEVEL_BUILD_ONLY = "BUILD_ONLY"
LEVEL_RUNTIME_VERIFIED = "RUNTIME_VERIFIED"
LEVEL_EXEMPT = "EXEMPT"
VALID_LEVELS: frozenset[str] = frozenset({LEVEL_BUILD_ONLY, LEVEL_RUNTIME_VERIFIED, LEVEL_EXEMPT})

REQUIRED_RECORD_FIELDS: tuple[str, ...] = (
    "tree_hash",
    "boundary",
    "level",
    "command",
    "exit_code",
    "timestamp",
    "log_sha256",
)

_HEX_HASH_RE = re.compile(r"^[0-9a-fA-F]{7,64}$")
_SHA256_HEX_RE = re.compile(r"^[0-9a-fA-F]{64}$")
_APP_DIR_RE = re.compile(r"^application\.[^/]+/")
_PLACEHOLDER_REASONS: frozenset[str] = frozenset(
    {"todo", "tbd", "n/a", "na", "none", "skip", "exempt", "pass", "waive", "-"}
)


@dataclass(frozen=True)
class GateViolation:
    code: str
    subject: str
    detail: str

    def render(self) -> str:
        return f"[{self.code}] {self.subject}: {self.detail}"


@dataclass(frozen=True)
class GateReport:
    passed: bool
    head_tree_hash: str
    base_ref: str
    target_ref: str
    changed_files: tuple[str, ...]
    required_boundaries: tuple[str, ...]
    boundary_reasons: dict[str, tuple[str, ...]]
    satisfied_boundaries: tuple[str, ...]
    records_checked: int
    violations: tuple[GateViolation, ...] = field(default_factory=tuple)

    def to_dict(self) -> dict[str, Any]:
        return {
            "passed": self.passed,
            "head_tree_hash": self.head_tree_hash,
            "base_ref": self.base_ref,
            "target_ref": self.target_ref,
            "changed_files": list(self.changed_files),
            "required_boundaries": list(self.required_boundaries),
            "boundary_reasons": {k: list(v) for k, v in sorted(self.boundary_reasons.items())},
            "satisfied_boundaries": list(self.satisfied_boundaries),
            "records_checked": self.records_checked,
            "violations": [
                {"code": v.code, "subject": v.subject, "detail": v.detail}
                for v in self.violations
            ],
        }


def _git_ro(repo_root: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", "--no-optional-locks", "-c", "core.quotepath=false", "-C", str(repo_root), *args],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )


def get_head_tree_hash(repo_root: Path, ref: str = "HEAD") -> str:
    res = _git_ro(repo_root, "rev-parse", "--verify", f"{ref}^{{tree}}")
    if res.returncode != 0:
        raise RuntimeError(f"git rev-parse {ref}^{{tree}} failed: {res.stderr.strip()}")
    return res.stdout.strip()


def resolve_default_base_ref(repo_root: Path, target_ref: str = "HEAD") -> str:
    for cand in ("upstream/master", "origin/master", "master", "origin/ds5-bh1098", "ds5-bh1098"):
        if _git_ro(repo_root, "rev-parse", "--verify", "--quiet", cand).returncode == 0:
            mb = _git_ro(repo_root, "merge-base", cand, target_ref)
            if mb.returncode == 0 and mb.stdout.strip():
                return mb.stdout.strip()
            return cand
    if _git_ro(repo_root, "rev-parse", "--verify", "--quiet", f"{target_ref}~1").returncode == 0:
        return f"{target_ref}~1"
    return target_ref


def get_changed_files(repo_root: Path, base_ref: str, target_ref: str = "HEAD") -> list[str]:
    rev_spec = base_ref if ".." in base_ref else f"{base_ref}..{target_ref}"
    res = _git_ro(repo_root, "diff", "--name-only", rev_spec)
    if res.returncode != 0:
        raise RuntimeError(f"git diff --name-only {rev_spec} failed: {res.stderr.strip()}")
    return [ln.strip().replace("\\", "/").lstrip("./") for ln in res.stdout.splitlines() if ln.strip()]


def is_worktree_dirty(repo_root: Path) -> list[str]:
    res = _git_ro(repo_root, "status", "--porcelain")
    if res.returncode != 0:
        return [f"git status failed: {res.stderr.strip()}"]
    dirty: list[str] = []
    for line in res.stdout.splitlines():
        if not line.strip():
            continue
        path_part = line[3:].strip().replace("\\", "/")
        if path_part == ".evidence" or path_part.startswith(".evidence/"):
            continue
        dirty.append(line.strip())
    return dirty


def _norm_path(path: str) -> str:
    p = path.strip().replace("\\", "/")
    while p.startswith("./"):
        p = p[2:]
    return p


def classify_required_boundaries_with_reasons(
    changed_files: Sequence[str],
) -> tuple[set[str], dict[str, list[str]]]:
    """Derive required verification boundaries and trigger paths from changed files."""
    required: set[str] = set()
    reasons: dict[str, set[str]] = {}

    def _add(boundary: str, path: str) -> None:
        required.add(boundary)
        reasons.setdefault(boundary, set()).add(path)

    for raw in changed_files:
        p = _norm_path(raw)
        if not p:
            continue
        _add(BOUNDARY_EOL_PRESERVATION, p)

        if p.startswith(("source/", "vsf_private/")) or "/source/" in p:
            _add(BOUNDARY_UNIT, p)
            _add(BOUNDARY_THREE_PILLAR, p)

        if (
            p.startswith(("source/component/usb/", "source/component/ui/", "source/kernel/"))
            or "/source/component/usb/" in p
            or "/source/component/ui/" in p
            or "/source/kernel/" in p
            or p.startswith(("vsf_private/component/usb/", "vsf_private/component/ui/"))
        ):
            _add(BOUNDARY_INTEGRATION_OR_SYSTEM, p)

        if p.startswith(("example/", "board/")) or _APP_DIR_RE.match(p):
            _add(BOUNDARY_RUNTIME_HARDWARE_OR_E2E, p)

        if p.startswith(("script/", "scripts/", "tools/", "test/", "tests/")):
            _add(BOUNDARY_UNIT, p)

    return required, {b: sorted(paths) for b, paths in sorted(reasons.items())}


def classify_required_boundaries(changed_files: Sequence[str]) -> set[str]:
    required, _ = classify_required_boundaries_with_reasons(changed_files)
    return required


def _is_valid_iso_timestamp(value: Any) -> bool:
    if not isinstance(value, str) or not value.strip():
        return False
    norm = value.strip()
    if norm.endswith("Z"):
        norm = norm[:-1] + "+00:00"
    try:
        dt.datetime.fromisoformat(norm)
        return True
    except ValueError:
        return False


def _validate_record(raw: Any, source: str) -> tuple[dict[str, Any] | None, list[GateViolation]]:
    if not isinstance(raw, dict):
        return None, [GateViolation("INVALID_RECORD", source, "record must be a JSON object")]

    missing = [k for k in REQUIRED_RECORD_FIELDS if k not in raw]
    if missing:
        return None, [
            GateViolation("INVALID_RECORD", source, f"missing required fields: {', '.join(missing)}")
        ]

    tree_hash = raw["tree_hash"]
    boundary = raw["boundary"]
    level = raw["level"]
    command = raw["command"]
    exit_code = raw["exit_code"]
    timestamp = raw["timestamp"]
    log_sha256 = raw["log_sha256"]

    violations: list[GateViolation] = []
    if not isinstance(tree_hash, str) or not _HEX_HASH_RE.fullmatch(tree_hash.strip()):
        violations.append(GateViolation("INVALID_RECORD", source, f"invalid tree_hash: {tree_hash!r}"))
    if boundary not in ALL_BOUNDARIES:
        violations.append(GateViolation("INVALID_RECORD", source, f"unknown boundary: {boundary!r}"))
    if level not in VALID_LEVELS:
        violations.append(GateViolation("INVALID_RECORD", source, f"invalid level: {level!r}"))
    if not isinstance(command, str) or not command.strip():
        violations.append(GateViolation("INVALID_RECORD", source, "command must be a non-empty string"))
    if isinstance(exit_code, bool) or not isinstance(exit_code, int):
        violations.append(GateViolation("INVALID_RECORD", source, f"exit_code must be an integer: {exit_code!r}"))
    if not _is_valid_iso_timestamp(timestamp):
        violations.append(GateViolation("INVALID_RECORD", source, f"invalid ISO-8601 timestamp: {timestamp!r}"))

    if level == LEVEL_EXEMPT:
        if boundary not in EXEMPTABLE_BOUNDARIES:
            violations.append(
                GateViolation("INVALID_EXEMPTION", f"{source} [{boundary}]", f"boundary {boundary} cannot be exempted")
            )
        reason = raw.get("exemption_reason")
        if (
            not isinstance(reason, str)
            or len(reason.strip()) < 8
            or reason.strip().lower() in _PLACEHOLDER_REASONS
        ):
            violations.append(
                GateViolation(
                    "INVALID_EXEMPTION",
                    f"{source} [{boundary}]",
                    "EXEMPT record requires a concrete exemption_reason (>= 8 chars, non-placeholder)",
                )
            )
        if not (isinstance(log_sha256, str) and (_SHA256_HEX_RE.fullmatch(log_sha256) or log_sha256.upper() == "EXEMPT")):
            violations.append(
                GateViolation("INVALID_RECORD", source, f"invalid log_sha256 for EXEMPT record: {log_sha256!r}")
            )
    else:
        if not isinstance(log_sha256, str) or not _SHA256_HEX_RE.fullmatch(log_sha256):
            violations.append(
                GateViolation("INVALID_RECORD", source, f"log_sha256 must be 64 hex chars: {log_sha256!r}")
            )

    if violations:
        return None, violations
    return raw, []


def _extract_records_from_file(path: Path) -> tuple[list[tuple[str, dict[str, Any]]], list[GateViolation]]:
    src = path.as_posix()
    try:
        payload = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return [], [GateViolation("INVALID_RECORD", src, f"failed to read JSON: {exc}")]

    if isinstance(payload, list):
        raw_items = payload
    elif isinstance(payload, dict):
        if "records" in payload and isinstance(payload["records"], list):
            raw_items = payload["records"]
        elif "attestations" in payload and isinstance(payload["attestations"], list):
            raw_items = payload["attestations"]
        else:
            raw_items = [payload]
    else:
        return [], [GateViolation("INVALID_RECORD", src, "JSON root must be object or array")]

    valid: list[tuple[str, dict[str, Any]]] = []
    violations: list[GateViolation] = []
    for idx, item in enumerate(raw_items):
        rec_src = f"{src}#{idx}"
        rec, errs = _validate_record(item, rec_src)
        if errs:
            violations.extend(errs)
        elif rec is not None:
            valid.append((rec_src, rec))
    return valid, violations


def _evaluate_loaded_records(
    loaded: list[tuple[str, dict[str, Any]]],
    parse_violations: list[GateViolation],
    head_tree_hash: str,
    required: set[str],
    reasons: dict[str, list[str]],
) -> tuple[set[str], list[GateViolation]]:
    violations: list[GateViolation] = list(parse_violations)
    satisfied: set[str] = set()
    attempted_current_failures: set[str] = set()

    for rec_src, rec in loaded:
        rec_tree = rec["tree_hash"].strip()
        boundary = rec["boundary"]
        level = rec["level"]
        exit_code = rec["exit_code"]

        if rec_tree != head_tree_hash:
            violations.append(
                GateViolation(
                    "STALE_EVIDENCE",
                    f"{boundary} ({rec_src})",
                    f"record tree_hash {rec_tree} != HEAD^{{tree}} {head_tree_hash}",
                )
            )
            continue

        if level == LEVEL_BUILD_ONLY:
            attempted_current_failures.add(boundary)
            violations.append(
                GateViolation(
                    "COMPILE_ONLY_NOT_VERIFIED",
                    f"{boundary} ({rec_src})",
                    "BUILD_ONLY evidence is rejected; runtime/gate verification is required",
                )
            )
            continue

        if exit_code != 0:
            attempted_current_failures.add(boundary)
            violations.append(
                GateViolation(
                    "FAILED_BOUNDARY",
                    f"{boundary} ({rec_src})",
                    f"verification exited with non-zero code {exit_code}",
                )
            )
            continue

        satisfied.add(boundary)

    for boundary in sorted(required):
        if boundary not in satisfied and boundary not in attempted_current_failures:
            triggers = ", ".join(reasons.get(boundary, [])[:5])
            violations.append(
                GateViolation(
                    "MISSING_BOUNDARY",
                    boundary,
                    f"required boundary not attested for HEAD^{{tree}} {head_tree_hash} (triggered by: {triggers})",
                )
            )

    return satisfied, violations


def evaluate_evidence_gate(
    repo_root: Path,
    *,
    base_ref: str | None = None,
    target_ref: str = "HEAD",
    evidence_paths: Sequence[Path] | None = None,
    changed_files: Sequence[str] | None = None,
    head_tree_hash: str | None = None,
    allow_dirty: bool = False,
) -> GateReport:
    """Evaluate required boundaries and strict HEAD^{tree} attestation records."""
    repo_root = repo_root.resolve()
    eff_target = target_ref or "HEAD"
    eff_base = base_ref or (resolve_default_base_ref(repo_root, eff_target) if changed_files is None else "HEAD~1")
    eff_tree = head_tree_hash or get_head_tree_hash(repo_root, eff_target)
    eff_changed = (
        [_norm_path(p) for p in changed_files if _norm_path(p)]
        if changed_files is not None
        else get_changed_files(repo_root, eff_base, eff_target)
    )

    required, reasons = classify_required_boundaries_with_reasons(eff_changed)

    pre_violations: list[GateViolation] = []
    if not allow_dirty and (repo_root / ".git").exists():
        dirty = is_worktree_dirty(repo_root)
        if dirty:
            pre_violations.append(
                GateViolation(
                    "DIRTY_WORKTREE",
                    str(repo_root),
                    f"uncommitted tracked changes invalidate HEAD^{{tree}} binding: {'; '.join(dirty[:5])}",
                )
            )

    explicit = list(evidence_paths or ())
    loaded: list[tuple[str, dict[str, Any]]] = []
    parse_violations: list[GateViolation] = []

    if explicit:
        files: list[Path] = []
        for p in explicit:
            resolved = p if p.is_absolute() else (repo_root / p)
            if resolved.is_dir():
                files.extend(sorted(resolved.glob("*.json")))
            else:
                files.append(resolved)
        for fp in files:
            recs, errs = _extract_records_from_file(fp)
            loaded.extend(recs)
            parse_violations.extend(errs)
        satisfied, eval_violations = _evaluate_loaded_records(
            loaded, parse_violations, eff_tree, required, reasons
        )
    else:
        ev_dir = repo_root / ".evidence"
        canonical = ev_dir / f"{eff_tree}.json"
        if canonical.is_file():
            recs, errs = _extract_records_from_file(canonical)
            loaded.extend(recs)
            parse_violations.extend(errs)
        satisfied, eval_violations = _evaluate_loaded_records(
            loaded, parse_violations, eff_tree, required, reasons
        )
        # If the canonical HEAD^{tree} receipt is missing or incomplete, also scan
        # sibling .evidence/*.json files so stale prior-tree evidence is surfaced.
        if (not canonical.is_file() or eval_violations) and ev_dir.is_dir():
            others = [p for p in sorted(ev_dir.glob("*.json")) if p.resolve() != canonical.resolve()]
            if others:
                for fp in others:
                    recs, errs = _extract_records_from_file(fp)
                    loaded.extend(recs)
                    parse_violations.extend(errs)
                satisfied, eval_violations = _evaluate_loaded_records(
                    loaded, parse_violations, eff_tree, required, reasons
                )

    all_violations = pre_violations + eval_violations
    return GateReport(
        passed=len(all_violations) == 0,
        head_tree_hash=eff_tree,
        base_ref=eff_base,
        target_ref=eff_target,
        changed_files=tuple(eff_changed),
        required_boundaries=tuple(sorted(required)),
        boundary_reasons={k: tuple(v) for k, v in reasons.items()},
        satisfied_boundaries=tuple(sorted(satisfied)),
        records_checked=len(loaded),
        violations=tuple(all_violations),
    )


def build_record(
    *,
    tree_hash: str,
    boundary: str,
    level: str,
    command: str,
    exit_code: int,
    log_sha256: str,
    timestamp: str | None = None,
    exemption_reason: str | None = None,
) -> dict[str, Any]:
    rec: dict[str, Any] = {
        "tree_hash": tree_hash,
        "boundary": boundary,
        "level": level,
        "command": command,
        "exit_code": exit_code,
        "timestamp": timestamp or dt.datetime.now(dt.timezone.utc).isoformat(),
        "log_sha256": log_sha256,
    }
    if exemption_reason is not None:
        rec["exemption_reason"] = exemption_reason
    _, errs = _validate_record(rec, "<record>")
    if errs:
        raise ValueError("; ".join(e.render() for e in errs))
    return rec


def upsert_evidence_record(evidence_file: Path, record: dict[str, Any]) -> Path:
    evidence_file.parent.mkdir(parents=True, exist_ok=True)
    existing: list[dict[str, Any]] = []
    if evidence_file.is_file():
        data = json.loads(evidence_file.read_text(encoding="utf-8"))
        if isinstance(data, list):
            existing = data
        elif isinstance(data, dict) and isinstance(data.get("records"), list):
            existing = list(data["records"])
        elif isinstance(data, dict):
            existing = [data]

    filtered = [
        r
        for r in existing
        if not (
            isinstance(r, dict)
            and r.get("tree_hash") == record["tree_hash"]
            and r.get("boundary") == record["boundary"]
        )
    ]
    filtered.append(record)
    evidence_file.write_text(json.dumps(filtered, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    return evidence_file


def promote_pr(
    pr_number: int,
    repo_root: Path,
    *,
    base_ref: str | None = None,
    target_ref: str = "HEAD",
    evidence_paths: Sequence[Path] | None = None,
    gh_repo: str | None = None,
    allow_dirty: bool = False,
    run_fn: Callable[..., subprocess.CompletedProcess[str]] = subprocess.run,
) -> tuple[GateReport, int]:
    """Run evidence gate FIRST; invoke `gh pr ready <N>` ONLY on PASS."""
    report = evaluate_evidence_gate(
        repo_root,
        base_ref=base_ref,
        target_ref=target_ref,
        evidence_paths=evidence_paths,
        allow_dirty=allow_dirty,
    )
    if not report.passed:
        return report, 1

    cmd = ["gh", "pr", "ready", str(pr_number)]
    if gh_repo:
        cmd.extend(["--repo", gh_repo])
    proc = run_fn(cmd, cwd=str(repo_root), capture_output=True, text=True, check=False)
    if proc.stdout:
        print(proc.stdout.rstrip())
    if proc.stderr:
        print(proc.stderr.rstrip(), file=sys.stderr)
    return report, proc.returncode


def _print_report(report: GateReport) -> None:
    status = "PASS" if report.passed else "FAIL"
    req = ",".join(report.required_boundaries) or "none"
    sat = ",".join(report.satisfied_boundaries) or "none"
    print(
        f"[evidence-gate] {status}: tree={report.head_tree_hash} "
        f"changed={len(report.changed_files)} required=[{req}] "
        f"satisfied=[{sat}] records={report.records_checked}"
    )
    for v in report.violations:
        print(f"  {v.render()}", file=sys.stderr)


def _handle_record_cli(args: argparse.Namespace) -> int:
    repo_root = args.root.resolve()
    tree_hash = args.tree_hash or get_head_tree_hash(repo_root, args.target)
    command = args.command
    exit_code = args.exit_code
    log_sha = args.log_sha256

    if args.run:
        if not command:
            print("error: --run requires --command", file=sys.stderr)
            return 2
        proc = subprocess.run(
            command,
            cwd=str(repo_root),
            shell=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
        )
        exit_code = proc.returncode
        log_sha = hashlib.sha256(proc.stdout).hexdigest()
        sys.stdout.buffer.write(proc.stdout)
    elif args.log_file:
        log_sha = hashlib.sha256(args.log_file.read_bytes()).hexdigest()

    if args.level == LEVEL_EXEMPT and not log_sha:
        log_sha = hashlib.sha256((args.exemption_reason or "").encode("utf-8")).hexdigest()

    if not command or exit_code is None or not log_sha:
        print(
            "error: --record requires --command, --exit-code, and --log-sha256/--log-file (or --run)",
            file=sys.stderr,
        )
        return 2

    rec = build_record(
        tree_hash=tree_hash,
        boundary=args.boundary,
        level=args.level,
        command=command,
        exit_code=exit_code,
        log_sha256=log_sha,
        exemption_reason=args.exemption_reason,
    )
    out_path = args.out or (repo_root / ".evidence" / f"{tree_hash}.json")
    upsert_evidence_record(out_path, rec)
    print(f"[evidence-gate] recorded {args.boundary} ({args.level}, exit={exit_code}) -> {out_path}")
    return 0 if exit_code == 0 else 1


def build_parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--root", type=Path, default=Path.cwd(), help="Git repository root")
    ap.add_argument("--base", default=None, help="Base git ref for changed files diff")
    ap.add_argument("--target", default="HEAD", help="Target git ref (default: HEAD)")
    ap.add_argument(
        "--evidence",
        action="append",
        default=[],
        type=Path,
        help="Explicit attestation JSON file or directory (repeatable)",
    )
    ap.add_argument("--allow-dirty", action="store_true", help="Allow uncommitted tracked changes")
    ap.add_argument("--show-boundaries", action="store_true", help="Print required boundaries for <base>..HEAD and exit 0")
    ap.add_argument("--json", action="store_true", help="Emit JSON report")
    ap.add_argument("--promote-pr", type=int, default=None, help="Run gate first; run `gh pr ready <N>` only on PASS")
    ap.add_argument("--gh-repo", default=None, help="Optional owner/repo passed to `gh pr ready --repo`")

    rec = ap.add_argument_group("record attestation")
    rec.add_argument("--record", action="store_true", help="Write an attestation record into .evidence/<tree_hash>.json")
    rec.add_argument("--boundary", choices=ALL_BOUNDARIES, help="Boundary name for --record")
    rec.add_argument("--level", choices=sorted(VALID_LEVELS), default=LEVEL_RUNTIME_VERIFIED)
    rec.add_argument("--command", default=None, help="Executed verification command")
    rec.add_argument("--exit-code", type=int, default=None, help="Command exit code")
    rec.add_argument("--log-file", type=Path, default=None, help="Log file to hash for log_sha256")
    rec.add_argument("--log-sha256", default=None, help="64-hex SHA-256 of command log")
    rec.add_argument("--tree-hash", default=None, help="Override HEAD^{tree} hash when recording")
    rec.add_argument("--exemption-reason", default=None, help="Concrete reason for 3_PILLAR EXEMPT")
    rec.add_argument("--run", action="store_true", help="Execute --command and record output hash + exit code")
    rec.add_argument("--out", type=Path, default=None, help="Output path for --record JSON")
    return ap


def main(argv: Sequence[str] | None = None) -> int:
    ap = build_parser()
    args = ap.parse_args(argv)

    if args.record:
        if not args.boundary:
            ap.error("--record requires --boundary")
        return _handle_record_cli(args)

    if args.show_boundaries:
        repo_root = args.root.resolve()
        eff_base = args.base or resolve_default_base_ref(repo_root, args.target)
        changed = get_changed_files(repo_root, eff_base, args.target)
        req, reasons = classify_required_boundaries_with_reasons(changed)
        payload = {
            "head_tree_hash": get_head_tree_hash(repo_root, args.target),
            "base_ref": eff_base,
            "target_ref": args.target,
            "changed_files": changed,
            "required_boundaries": sorted(req),
            "boundary_reasons": reasons,
        }
        if args.json:
            print(json.dumps(payload, indent=2))
        else:
            print(
                f"[evidence-gate] boundaries: tree={payload['head_tree_hash']} "
                f"changed={len(changed)} required=[{','.join(sorted(req)) or 'none'}]"
            )
        return 0

    if args.promote_pr is not None:
        report, rc = promote_pr(
            args.promote_pr,
            args.root,
            base_ref=args.base,
            target_ref=args.target,
            evidence_paths=args.evidence or None,
            gh_repo=args.gh_repo,
            allow_dirty=args.allow_dirty,
        )
        if args.json:
            print(json.dumps(report.to_dict(), indent=2))
        else:
            _print_report(report)
            if not report.passed:
                print(
                    f"[evidence-gate] blocked promotion of PR #{args.promote_pr}; "
                    f"if already marked Ready, run: gh pr ready --undo {args.promote_pr}",
                    file=sys.stderr,
                )
        return rc

    report = evaluate_evidence_gate(
        args.root,
        base_ref=args.base,
        target_ref=args.target,
        evidence_paths=args.evidence or None,
        allow_dirty=args.allow_dirty,
    )
    if args.json:
        print(json.dumps(report.to_dict(), indent=2))
    else:
        _print_report(report)
    return 0 if report.passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
