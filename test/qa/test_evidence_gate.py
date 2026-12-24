"""Unit and retroactive negative self-tests for script/qa/evidence_gate.py."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

REPO_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "script" / "qa"))
import evidence_gate as eg  # noqa: E402

_DUMMY_SHA256 = hashlib.sha256(b"verified-log-output").hexdigest()


def _git(repo: Path, *args: str) -> str:
    proc = subprocess.run(
        ["git", "-c", "commit.gpgsign=false", "-c", "core.hooksPath=", *args],
        cwd=str(repo),
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=True,
    )
    return proc.stdout.strip()


def _init_repo(root: Path, files: dict[str, bytes]) -> str:
    _git(root, "init", "-q", "-b", "master")
    _git(root, "config", "user.name", "pytest")
    _git(root, "config", "user.email", "pytest@example.com")
    for rel, content in files.items():
        fp = root / rel
        fp.parent.mkdir(parents=True, exist_ok=True)
        fp.write_bytes(content)
    _git(root, "add", ".")
    _git(root, "commit", "-q", "-m", "chore: base")
    return _git(root, "rev-parse", "HEAD^{tree}")


def _commit_files(root: Path, files: dict[str, bytes], msg: str) -> str:
    for rel, content in files.items():
        fp = root / rel
        fp.parent.mkdir(parents=True, exist_ok=True)
        fp.write_bytes(content)
    _git(root, "add", ".")
    _git(root, "commit", "-q", "-m", msg)
    return _git(root, "rev-parse", "HEAD^{tree}")


def _rec(
    tree_hash: str,
    boundary: str,
    *,
    level: str = eg.LEVEL_RUNTIME_VERIFIED,
    exit_code: int = 0,
    command: str = "pytest -q",
    exemption_reason: str | None = None,
) -> dict:
    return eg.build_record(
        tree_hash=tree_hash,
        boundary=boundary,
        level=level,
        command=command,
        exit_code=exit_code,
        log_sha256=_DUMMY_SHA256,
        timestamp="2026-12-24T12:00:00+00:00",
        exemption_reason=exemption_reason,
    )


def test_boundary_classification_rules() -> None:
    assert eg.classify_required_boundaries(["source/service/fifo/vsf_fifo.c"]) == {
        eg.BOUNDARY_UNIT,
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_THREE_PILLAR,
    }
    assert eg.classify_required_boundaries(["source/component/usb/device/class/DFU/vsf_usbd_DFU.c"]) == {
        eg.BOUNDARY_UNIT,
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_THREE_PILLAR,
        eg.BOUNDARY_INTEGRATION_OR_SYSTEM,
    }
    assert eg.classify_required_boundaries(["source/component/ui/tgui/vsf_tgui.c"]) == {
        eg.BOUNDARY_UNIT,
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_THREE_PILLAR,
        eg.BOUNDARY_INTEGRATION_OR_SYSTEM,
    }
    assert eg.classify_required_boundaries(["source/kernel/vsf_eda.c"]) == {
        eg.BOUNDARY_UNIT,
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_THREE_PILLAR,
        eg.BOUNDARY_INTEGRATION_OR_SYSTEM,
    }
    assert eg.classify_required_boundaries(["example/cdc_ncm_wifi/main.c"]) == {
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_RUNTIME_HARDWARE_OR_E2E,
    }
    assert eg.classify_required_boundaries(["board/bh1098h/vsf_board.c"]) == {
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_RUNTIME_HARDWARE_OR_E2E,
    }
    assert eg.classify_required_boundaries(["application.e1/app.c"]) == {
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_RUNTIME_HARDWARE_OR_E2E,
    }


def test_pr423_stale_evidence_and_compile_only_miss(tmp_path: Path) -> None:
    """PR #423: example/cdc_ncm_wifi/ with old tree runtime record + new tree BUILD_ONLY MUST FAIL."""
    _init_repo(tmp_path, {"example/cdc_ncm_wifi/main.c": b"int main(void) { return 0; }\n"})
    _git(tmp_path, "checkout", "-q", "-b", "pr/423-wifi")

    old_tree = _commit_files(
        tmp_path,
        {"example/cdc_ncm_wifi/main.c": b"int main(void) { return 1; }\n"},
        "feat: v1 wifi",
    )
    eg.upsert_evidence_record(
        tmp_path / ".evidence" / f"{old_tree}.json",
        _rec(old_tree, eg.BOUNDARY_RUNTIME_HARDWARE_OR_E2E, command="board_e2e --run"),
    )

    new_tree = _commit_files(
        tmp_path,
        {"example/cdc_ncm_wifi/main.c": b"int main(void) { return 2; }\n"},
        "fix: edit 1 line after test",
    )
    assert new_tree != old_tree
    eg.upsert_evidence_record(
        tmp_path / ".evidence" / f"{new_tree}.json",
        _rec(
            new_tree,
            eg.BOUNDARY_RUNTIME_HARDWARE_OR_E2E,
            level=eg.LEVEL_BUILD_ONLY,
            command="cmake --build build",
        ),
    )

    report = eg.evaluate_evidence_gate(tmp_path, base_ref="master")
    assert not report.passed
    codes = {v.code for v in report.violations}
    assert "STALE_EVIDENCE" in codes, report.violations
    assert "COMPILE_ONLY_NOT_VERIFIED" in codes, report.violations
    assert "MISSING_BOUNDARY" in codes, report.violations


def test_pr436_pr452_unit_only_miss_for_usb_ui_kernel(tmp_path: Path) -> None:
    """PR #436 / #452: USB/UI/Kernel change with UNIT only and missing INTEGRATION_OR_SYSTEM MUST FAIL."""
    paths = (
        "source/component/usb/device/class/DFU/vsf_usbd_DFU.c",
        "source/component/ui/tgui/vsf_tgui.c",
        "source/kernel/vsf_eda.c",
    )
    for idx, rel in enumerate(paths):
        repo = tmp_path / f"case_{idx}"
        repo.mkdir()
        _init_repo(repo, {rel: b"void f(void) {}\n"})
        _git(repo, "checkout", "-q", "-b", "pr/unit-only")
        tree = _commit_files(repo, {rel: b"void f(void) { int x = 1; (void)x; }\n"}, "fix: change")

        ev = repo / ".evidence" / f"{tree}.json"
        for b in (eg.BOUNDARY_UNIT, eg.BOUNDARY_EOL_PRESERVATION, eg.BOUNDARY_THREE_PILLAR):
            eg.upsert_evidence_record(ev, _rec(tree, b))

        report = eg.evaluate_evidence_gate(repo, base_ref="master")
        assert not report.passed, rel
        assert any(
            v.code == "MISSING_BOUNDARY" and v.subject == eg.BOUNDARY_INTEGRATION_OR_SYSTEM
            for v in report.violations
        ), (rel, report.violations)


def test_pr365_eol_miss_missing_and_failed(tmp_path: Path) -> None:
    """PR #365: EOL_PRESERVATION missing or failed MUST FAIL."""
    repo = tmp_path / "eol_repo"
    repo.mkdir()
    _init_repo(repo, {"source/service/fifo/vsf_fifo.c": b"int fifo(void) { return 0; }\n"})
    _git(repo, "checkout", "-q", "-b", "pr/365-eol")
    tree = _commit_files(
        repo,
        {"source/service/fifo/vsf_fifo.c": b"int fifo(void) { return 1; }\n"},
        "fix: fifo",
    )
    ev = repo / ".evidence" / f"{tree}.json"
    eg.upsert_evidence_record(ev, _rec(tree, eg.BOUNDARY_UNIT))
    eg.upsert_evidence_record(ev, _rec(tree, eg.BOUNDARY_THREE_PILLAR))

    rep_missing = eg.evaluate_evidence_gate(repo, base_ref="master")
    assert not rep_missing.passed
    assert any(
        v.code == "MISSING_BOUNDARY" and v.subject == eg.BOUNDARY_EOL_PRESERVATION
        for v in rep_missing.violations
    ), rep_missing.violations

    eg.upsert_evidence_record(ev, _rec(tree, eg.BOUNDARY_EOL_PRESERVATION, exit_code=1))
    rep_failed = eg.evaluate_evidence_gate(repo, base_ref="master")
    assert not rep_failed.passed
    assert any(
        v.code == "FAILED_BOUNDARY" and eg.BOUNDARY_EOL_PRESERVATION in v.subject
        for v in rep_failed.violations
    ), rep_failed.violations


def test_positive_control_and_three_pillar_exemption(tmp_path: Path) -> None:
    """Positive control: all required boundaries attested on exact HEAD^{tree} -> PASS."""
    repo = tmp_path / "pos_repo"
    repo.mkdir()
    _init_repo(
        repo,
        {
            "source/component/usb/device/class/DFU/vsf_usbd_DFU.c": b"int a = 0;\n",
            "example/cdc_ncm_wifi/main.c": b"int b = 0;\n",
        },
    )
    _git(repo, "checkout", "-q", "-b", "pr/positive")
    tree = _commit_files(
        repo,
        {
            "source/component/usb/device/class/DFU/vsf_usbd_DFU.c": b"int a = 1;\n",
            "example/cdc_ncm_wifi/main.c": b"int b = 1;\n",
        },
        "feat: verified change",
    )
    ev = repo / ".evidence" / f"{tree}.json"
    for b in (
        eg.BOUNDARY_UNIT,
        eg.BOUNDARY_EOL_PRESERVATION,
        eg.BOUNDARY_THREE_PILLAR,
        eg.BOUNDARY_INTEGRATION_OR_SYSTEM,
        eg.BOUNDARY_RUNTIME_HARDWARE_OR_E2E,
    ):
        eg.upsert_evidence_record(ev, _rec(tree, b))

    rep = eg.evaluate_evidence_gate(repo, base_ref="master")
    assert rep.passed, rep.violations
    assert rep.violations == ()

    eg.upsert_evidence_record(
        ev,
        _rec(
            tree,
            eg.BOUNDARY_THREE_PILLAR,
            level=eg.LEVEL_EXEMPT,
            exemption_reason="board descriptor table tweak without stateful transitions",
        ),
    )
    rep_exempt = eg.evaluate_evidence_gate(repo, base_ref="master")
    assert rep_exempt.passed, rep_exempt.violations

    (repo / "example/cdc_ncm_wifi/main.c").write_bytes(b"int b = 2;\n")
    rep_dirty = eg.evaluate_evidence_gate(repo, base_ref="master")
    assert not rep_dirty.passed
    assert any(v.code == "DIRTY_WORKTREE" for v in rep_dirty.violations), rep_dirty.violations


def test_promote_pr_gate_before_gh_ready(tmp_path: Path) -> None:
    """--promote-pr runs gate FIRST; invokes `gh pr ready <N>` ONLY on PASS."""
    repo = tmp_path / "prom_repo"
    repo.mkdir()
    _init_repo(repo, {"source/service/fifo/vsf_fifo.c": b"int x = 0;\n"})
    _git(repo, "checkout", "-q", "-b", "pr/452")
    tree = _commit_files(repo, {"source/service/fifo/vsf_fifo.c": b"int x = 1;\n"}, "fix: x")

    calls: list[list[str]] = []

    def fake_run(cmd: list[str], **_kwargs) -> subprocess.CompletedProcess[str]:
        calls.append(cmd)
        return subprocess.CompletedProcess(cmd, 0, stdout="Marked pull request #452 as ready\n", stderr="")

    rep_fail, rc_fail = eg.promote_pr(452, repo, base_ref="master", run_fn=fake_run)
    assert not rep_fail.passed and rc_fail == 1
    assert calls == []

    ev = repo / ".evidence" / f"{tree}.json"
    for b in (eg.BOUNDARY_UNIT, eg.BOUNDARY_EOL_PRESERVATION, eg.BOUNDARY_THREE_PILLAR):
        eg.upsert_evidence_record(ev, _rec(tree, b))

    rep_pass, rc_pass = eg.promote_pr(452, repo, base_ref="master", run_fn=fake_run)
    assert rep_pass.passed and rc_pass == 0
    assert calls == [["gh", "pr", "ready", "452"]]


def test_cli_record_run_creates_valid_attestation(tmp_path: Path) -> None:
    repo = tmp_path / "cli_repo"
    repo.mkdir()
    _init_repo(repo, {"script/qa/tool.py": b"print('base')\n"})
    _git(repo, "checkout", "-q", "-b", "pr/cli")
    tree = _commit_files(repo, {"script/qa/tool.py": b"print('ok')\n"}, "feat: tool")

    rc_u = eg.main(
        [
            "--root",
            str(repo),
            "--record",
            "--boundary",
            eg.BOUNDARY_UNIT,
            "--level",
            eg.LEVEL_RUNTIME_VERIFIED,
            "--command",
            f'"{sys.executable}" -c "print(123)"',
            "--run",
        ]
    )
    rc_e = eg.main(
        [
            "--root",
            str(repo),
            "--record",
            "--boundary",
            eg.BOUNDARY_EOL_PRESERVATION,
            "--level",
            eg.LEVEL_RUNTIME_VERIFIED,
            "--command",
            f'"{sys.executable}" -c "print(456)"',
            "--run",
        ]
    )
    assert rc_u == 0 and rc_e == 0
    data = json.loads((repo / ".evidence" / f"{tree}.json").read_text(encoding="utf-8"))
    assert len(data) == 2
    assert eg.main(["--root", str(repo), "--base", "master"]) == 0


def _run_selftest() -> int:
    with tempfile.TemporaryDirectory(prefix="vsf_evidence_gate_") as td:
        base = Path(td)
        test_boundary_classification_rules()
        for name, fn in (
            ("pr423", test_pr423_stale_evidence_and_compile_only_miss),
            ("pr436_452", test_pr436_pr452_unit_only_miss_for_usb_ui_kernel),
            ("pr365", test_pr365_eol_miss_missing_and_failed),
            ("positive", test_positive_control_and_three_pillar_exemption),
            ("promote_pr", test_promote_pr_gate_before_gh_ready),
            ("cli_record", test_cli_record_run_creates_valid_attestation),
        ):
            sub = base / name
            sub.mkdir()
            fn(sub)
    print("[evidence-gate] SELFTEST PASS (6/6 suites)")
    return 0


if __name__ == "__main__":
    if "--selftest" in sys.argv[1:]:
        raise SystemExit(_run_selftest())
    raise SystemExit(_run_selftest())
