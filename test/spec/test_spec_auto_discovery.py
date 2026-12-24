"""Tests for zero-manifest auto-discovery and external-repo --root support across CBMC, ACSL WP, and Quint runners."""

from __future__ import annotations

import importlib.util
import json
from pathlib import Path
import subprocess
import sys

import pytest

REPO_ROOT = Path(__file__).resolve().parents[2]
CBMC_RUNNER = REPO_ROOT / "test/spec/cbmc/run_all.py"
ACSL_RUNNER = REPO_ROOT / "test/spec/acsl/run_wp.py"
QUINT_RUNNER = REPO_ROOT / "test/spec/scripts/spec_regress.py"


def _load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    mod = importlib.util.module_from_spec(spec)
    sys.modules[name] = mod
    spec.loader.exec_module(mod)
    return mod


cbmc_mod = _load_module("vsf_cbmc_run_all", CBMC_RUNNER)
acsl_mod = _load_module("vsf_acsl_run_wp", ACSL_RUNNER)
quint_mod = _load_module("vsf_quint_spec_regress", QUINT_RUNNER)


def _run_cli(script: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(script), *args],
        cwd=REPO_ROOT,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
    )


# ---------------------------------------------------------------------------
# 1. Zero-manifest auto-discovery parity on real VSF test/spec/
# ---------------------------------------------------------------------------


def test_central_manifests_are_removed() -> None:
    assert not (REPO_ROOT / "test/spec/cbmc/manifest.json").exists()
    assert not (REPO_ROOT / "test/spec/acsl/manifest.json").exists()
    manifests_dir = REPO_ROOT / "test/spec/manifests"
    assert sorted(manifests_dir.glob("*.yml")) == []
    assert sorted(manifests_dir.glob("*_smoke.txt")) == []


def test_cbmc_zero_manifest_parity_list() -> None:
    loaded_specs = cbmc_mod.load_harnesses(REPO_ROOT / "test/spec/cbmc", REPO_ROOT)
    assert len(loaded_specs) >= 34
    by_name = {s.name: s for s in loaded_specs}
    assert len(by_name) == len(loaded_specs)
    assert {"vsf_eda", "vsf_hal_core_dispatch", "vsf_usbd_dfu", "service_heap_classes", "vsf_eda_queue", "vsf_mem_stream"} <= set(by_name)
    assert by_name["service_heap_classes"].is_script is True
    assert by_name["service_heap_classes"].unwind == 23
    assert len(by_name["vsf_eda_queue"].mutants) >= 2
    assert len(by_name["vsf_mem_stream"].mutants) >= 3

    proc = _run_cli(CBMC_RUNNER, "--list")
    assert proc.returncode == 0, proc.stderr
    lines = [ln for ln in proc.stdout.splitlines() if ln.strip()]
    assert len(lines) == len(loaded_specs)
    for line, spec in zip(lines, loaded_specs, strict=True):
        parts = line.split()
        assert parts[0] == spec.group
        assert parts[1] == spec.name
        assert f"unwind={spec.unwind}" in parts


def test_acsl_zero_manifest_parity_list_and_hygiene() -> None:
    _, units = acsl_mod.load_acsl_config(
        REPO_ROOT / "test/spec/acsl",
        REPO_ROOT,
        REPO_ROOT / "test/spec/acsl/cfg",
    )
    assert len(units) >= 55
    by_name = {u["name"]: u for u in units}
    assert len(by_name) == len(units)
    assert by_name["eva_rtc"]["mode"] == "eva"
    assert {"system_rtc", "service_mem_stream", "service_mem_stream_race"} <= set(by_name)
    assert {"hal_multiplex_rng", "hal_multiplex_rng_gen", "hal_multiplex_rng_init"} <= set(by_name)

    proc = _run_cli(ACSL_RUNNER, "--list")
    assert proc.returncode == 0, proc.stderr
    lines = [ln for ln in proc.stdout.splitlines() if ln.strip()]
    assert len(lines) == len(units)
    for line, unit in zip(lines, units, strict=True):
        cols = line.split("\t")
        assert cols[0] == unit["name"]
        assert cols[1] == unit.get("mode", "wp")

    hyg = _run_cli(ACSL_RUNNER, "--hygiene-only")
    assert hyg.returncode == 0, hyg.stderr
    assert "[PASS] source-hygiene" in hyg.stdout


@pytest.mark.parametrize(
    ("suite", "min_total", "min_smoke"),
    [
        ("component", 383, 39),
        ("hal", 364, 27),
        ("kernel", 114, 27),
        ("service", 107, 19),
        ("shell", 27, 20),
        ("utilities", 23, 6),
    ],
)
def test_quint_zero_manifest_parity_suites_and_smoke(
    suite: str, min_total: int, min_smoke: int
) -> None:
    proc = _run_cli(QUINT_RUNNER, "--repo-root", ".", "--suite", suite, "--list")
    assert proc.returncode == 0, proc.stderr
    entry_lines = [ln for ln in proc.stdout.splitlines() if ln.strip() and not ln.startswith("#")]
    assert len(entry_lines) >= min_total
    entry_ids = [ln.split("\t")[0] for ln in entry_lines]
    assert len(entry_ids) == len(set(entry_ids))

    proc_smoke = _run_cli(QUINT_RUNNER, "--repo-root", ".", "--suite", suite, "--smoke", "--list")
    assert proc_smoke.returncode == 0, proc_smoke.stderr
    smoke_lines = [ln for ln in proc_smoke.stdout.splitlines() if ln.strip() and not ln.startswith("#")]
    assert len(smoke_lines) >= min_smoke
    smoke_ids = {ln.split("\t")[0] for ln in smoke_lines}
    assert smoke_ids <= set(entry_ids)


# ---------------------------------------------------------------------------
# 2. Zero-manifest auto-discovery on synthetic external temp repo directories
# ---------------------------------------------------------------------------


def test_cbmc_external_zero_manifest_auto_discovery(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    ext_spec = tmp_path / "ext_specs"
    ext_src = tmp_path / "ext_src"
    (ext_spec / "cfg/usb_ext").mkdir(parents=True)
    (ext_spec / "cfg/usb_ext/vsf_usr_cfg.h").write_text("#define EXT_CFG 1\n", encoding="utf-8")
    (ext_spec / "cfg/vsf_usr_cfg.h").write_text("#define EXT_DEFAULT_CFG 1\n", encoding="utf-8")
    (ext_src / "src").mkdir(parents=True)
    (ext_src / "src/driver.c").write_text(
        "int add_val(int a, int b) { return a + b; }\n"
        "int read_ptr(struct S *p) { return p->x; }\n",
        encoding="utf-8",
    )

    drv_dir = ext_spec / "usb" / "host"
    drv_dir.mkdir(parents=True)
    (drv_dir / "usb_host_cbmc.c").write_text(
        '/* @cbmc cfg=usb_ext unwind=10 defines=FOO=1,BAR extra_args="-std=gnu11 -Wall"\n'
        " * sources=src/driver.c\n"
        " * lower_plooc=true\n"
        " * mutant=bad_add:src/driver.c:a + b->a - b\n"
        " */\n"
        '// @cbmc-json {"mutants": [{"name": "ptr_mut", "file": "src/driver.c", "find": "p->x", "replace": "p->y"}]}\n'
        "int main(void) { return 0; }\n",
        encoding="utf-8",
    )
    (ext_spec / "top_level_cbmc.c").write_text("int main(void) { return 0; }\n", encoding="utf-8")
    # Non-*_cbmc.c helper must NOT be discovered
    (drv_dir / "helper.c").write_text("void helper(void) {}\n", encoding="utf-8")

    proc = _run_cli(
        CBMC_RUNNER,
        "--root", str(ext_spec),
        "--source-root", str(ext_src),
        "--cfg-dir", str(ext_spec / "cfg"),
        "--list",
    )
    assert proc.returncode == 0, proc.stderr
    assert "default      top_level                    unwind=4" in proc.stdout
    assert "usb          usb_host                     unwind=10 mutants=2" in proc.stdout
    assert "helper" not in proc.stdout

    specs = cbmc_mod.load_harnesses(ext_spec, ext_src)
    by_name = {s.name: s for s in specs}
    assert set(by_name) == {"top_level", "usb_host"}

    uh = by_name["usb_host"]
    assert uh.group == "usb"
    assert uh.cfg == "usb_ext"
    assert uh.unwind == 10
    assert uh.lower_plooc is True
    assert uh.flags == ("-DFOO=1", "-DBAR", "-std=gnu11", "-Wall")
    assert uh.sources[1] == "src/driver.c"
    assert len(uh.mutants) == 2
    assert uh.mutants[0].name == "bad_add"
    assert uh.mutants[0].find == "a + b"
    assert uh.mutants[1].name == "ptr_mut"
    assert uh.mutants[1].find == "p->x"

    # Verify cfg_dir resolution, mutant preparation, and pipeline invocation
    cfg_dir = cbmc_mod._resolve_cfg_dir(uh, ext_src, ext_spec, cli_cfg_dir=ext_spec / "cfg")
    assert cfg_dir == (ext_spec / "cfg/usb_ext").resolve()

    default_cfg_dir = cbmc_mod._resolve_cfg_dir(by_name["top_level"], ext_src, ext_spec, cli_cfg_dir=ext_spec / "cfg")
    assert default_cfg_dir == (ext_spec / "cfg").resolve()

    mut_tmp = tmp_path / "mut_tmp"
    mut_tmp.mkdir()
    extra_inc, mut_srcs = cbmc_mod._prepare_mutant(
        ext_src,
        cfg_dir,
        [cbmc_mod._resolve_path(ext_src, s) for s in uh.sources],
        uh.mutants[1],
        mut_tmp,
        spec_root=ext_spec,
    )
    mut_driver = mut_tmp / "override_repo/src/driver.c"
    assert mut_driver.is_file()
    assert "p->y" in mut_driver.read_text(encoding="utf-8")
    assert any(s.resolve() == mut_driver.resolve() for s in mut_srcs)
    assert (mut_tmp / "override_repo") in extra_inc

    recorded_cmds: list[list[str]] = []

    def _fake_run(cmd, **kwargs):
        recorded_cmds.append(list(cmd))
        for idx, tok in enumerate(cmd):
            if tok == "-o":
                Path(cmd[idx + 1]).write_text("int main(void) { return 0; }\n", encoding="utf-8")
        return subprocess.CompletedProcess(cmd, 0, stdout="VERIFICATION SUCCESSFUL\n", stderr="")

    monkeypatch.setattr(cbmc_mod.subprocess, "run", _fake_run)
    kind, label, status, _, detail = cbmc_mod.run_one(
        uh, ext_src, ext_spec, "arm-none-eabi-gcc", "cbmc", 30, cli_cfg_dir=ext_spec / "cfg"
    )
    assert (kind, label, status) == ("harness", "usb_host", "PASS"), detail
    cpp_cmds = [c for c in recorded_cmds if c[0] == "arm-none-eabi-gcc"]
    cbmc_cmds = [c for c in recorded_cmds if c[0] == "cbmc"]
    assert len(cpp_cmds) == 2 and len(cbmc_cmds) == 1
    assert f"-I{ext_spec / 'cfg/usb_ext'}" in cpp_cmds[0]
    assert f"-I{ext_src}" in cpp_cmds[0]
    assert "-DFOO=1" in cpp_cmds[0] and "-DBAR" in cpp_cmds[0]
    assert "--unwind" in cbmc_cmds[0] and "10" in cbmc_cmds[0]


def test_acsl_external_zero_manifest_auto_discovery(tmp_path: Path) -> None:
    ext_spec = tmp_path / "ext_acsl"
    ext_src = tmp_path / "ext_src"
    ext_cfg = tmp_path / "ext_cfg"
    ext_cfg.mkdir(parents=True)
    (ext_cfg / "vsf_usr_cfg.h").write_text("#define EXT_ACSL 1\n", encoding="utf-8")
    (ext_src / "src").mkdir(parents=True)
    (ext_src / "src/math_drv.c").write_text("int clamp(int x) { return x > 0 ? x : 0; }\n", encoding="utf-8")

    # Single _wp.c in directory: pairs ALL sibling *.acsl files
    drv_dir = ext_spec / "drv"
    drv_dir.mkdir(parents=True)
    (drv_dir / "alpha_contracts.acsl").write_text("/*@ requires x >= 0; */\n", encoding="utf-8")
    (drv_dir / "shared_helper.acsl").write_text("/*@ logic integer helper(integer v) = v; */\n", encoding="utf-8")
    (drv_dir / "alpha_wp.c").write_text(
        "/* @acsl\n"
        " * unit=custom_alpha\n"
        " * timeout=25\n"
        " * provers=qed,z3\n"
        " * functions=clamp,init_drv\n"
        " * extra_cpp=-DEXT_FLAG=1 -Iinclude\n"
        " */\n"
        '/* @acsl-json {"mutants": [{"name": "neg_clamp", "file": "src/math_drv.c", "old": "x > 0", "new": "x >= 0"}]} */\n'
        "int main(void) { return 0; }\n",
        encoding="utf-8",
    )

    # Multiple _wp.c in same directory: stem-matched pairing only
    multi_dir = ext_spec / "multi"
    multi_dir.mkdir(parents=True)
    (multi_dir / "beta_wp.c").write_text("/* @acsl functions=beta_fn */\n", encoding="utf-8")
    (multi_dir / "beta_calls.acsl").write_text("/* beta */\n", encoding="utf-8")
    (multi_dir / "gamma_wp.c").write_text("/* @acsl functions=gamma_fn */\n", encoding="utf-8")
    (multi_dir / "gamma_calls.acsl").write_text("/* gamma */\n", encoding="utf-8")

    proc = _run_cli(
        ACSL_RUNNER,
        "--root", str(ext_spec),
        "--source-root", str(ext_src),
        "--cfg-dir", str(ext_cfg),
        "--list",
    )
    assert proc.returncode == 0, proc.stderr
    assert "custom_alpha\twp\t" in proc.stdout
    assert "beta\twp\t" in proc.stdout
    assert "gamma\twp\t" in proc.stdout

    defaults, units = acsl_mod.load_acsl_config(ext_spec, ext_src, ext_cfg)
    by_name = {u["name"]: u for u in units}
    assert set(by_name) == {"custom_alpha", "beta", "gamma"}

    alpha = by_name["custom_alpha"]
    assert alpha["timeout"] == 25
    assert alpha["provers"] == "qed,z3"
    assert alpha["functions"] == ["clamp", "init_drv"]
    assert alpha["cpp_args"] == ["-DEXT_FLAG=1", "-Iinclude"]
    assert len(alpha["mutants"]) == 1
    assert alpha["mutants"][0]["name"] == "neg_clamp"

    # Check sibling .acsl pairing
    idx_imp = alpha["wp_args"].index("-acsl-import")
    imported_alpha = alpha["wp_args"][idx_imp + 1].split(",")
    assert len(imported_alpha) == 2
    assert any(p.endswith("alpha_contracts.acsl") for p in imported_alpha)
    assert any(p.endswith("shared_helper.acsl") for p in imported_alpha)

    beta_imp = by_name["beta"]["wp_args"][by_name["beta"]["wp_args"].index("-acsl-import") + 1]
    assert beta_imp.endswith("beta_calls.acsl") and "gamma_calls" not in beta_imp
    gamma_imp = by_name["gamma"]["wp_args"][by_name["gamma"]["wp_args"].index("-acsl-import") + 1]
    assert gamma_imp.endswith("gamma_calls.acsl") and "beta_calls" not in gamma_imp

    # Check Frama-C command line construction and external mutant preparation
    cpp_args = [*defaults["cpp_args"], *alpha["cpp_args"]]
    cmd = acsl_mod._build_framac_cmd(ext_src, alpha, defaults, cpp_args, alpha["files"], tmp_path / "rpt.json")
    cpp_extra = next(tok for tok in cmd if tok.startswith("-cpp-extra-args="))
    assert f"-I{ext_cfg}" in cpp_extra
    assert f"-I{ext_src}" in cpp_extra
    assert "-DEXT_FLAG=1" in cpp_extra
    assert "qed,z3" in cmd
    assert "25" in cmd

    mut_tmp = tmp_path / "acsl_mut"
    m_cpp, _ = acsl_mod._prepare_mutant(ext_src, alpha["mutants"][0], cpp_args, alpha["files"], mut_tmp)
    assert (mut_tmp / "override/src/math_drv.c").is_file()
    assert "x >= 0" in (mut_tmp / "override/src/math_drv.c").read_text(encoding="utf-8")
    assert any(arg.startswith(f"-I{mut_tmp / 'override'}") for arg in m_cpp)


def test_quint_external_directory_auto_discovery(tmp_path: Path) -> None:
    ext_spec = tmp_path / "ext_quint"
    ext_src = tmp_path / "ext_src"
    ext_spec.mkdir(parents=True)
    ext_src.mkdir(parents=True)

    (ext_spec / "proto.qnt").write_text(
        "// @quint module=proto_override expect=violation invariant=invCustom smoke=true\n"
        "// @quint module=proto_skip skip=true\n"
        "module proto_types {\n"
        "  type State = int\n"
        "}\n"
        "module proto_core {\n"
        "  const BAD: bool\n"
        "  var x: int\n"
        "  action init = { x' = 0 }\n"
        "  action step = { x' = if (BAD) -1 else x + 1 }\n"
        "  val invAll = x >= 0\n"
        "  val invCustom = x >= 0\n"
        "}\n"
        "module proto_ok {\n"
        "  import proto_core(BAD = false).*\n"
        "}\n"
        "module proto_mut_neg {\n"
        "  import proto_core(BAD = true).*\n"
        "}\n"
        "module proto_m_neg {\n"
        "  import proto_core(BAD = true).*\n"
        "}\n"
        "module mut_direct {\n"
        "  var y: int\n"
        "  action init = { y' = -1 }\n"
        "  action step = { y' = y }\n"
        "  invariant invNonNeg = y >= 0\n"
        "}\n"
        "module proto_override {\n"
        "  import proto_core(BAD = false).*\n"
        "}\n"
        "module proto_skip {\n"
        "  import proto_core(BAD = false).*\n"
        "}\n"
        "// @quint expect=pass invariant=invSmoke smoke=true\n"
        "module adj_smoke {\n"
        "  var z: int\n"
        "  action init = { z' = 1 }\n"
        "  action step = { z' = z }\n"
        "  val invSmoke = z == 1\n"
        "}\n",
        encoding="utf-8",
    )

    # 1. Positional directory argument
    proc_pos = _run_cli(QUINT_RUNNER, str(ext_spec), "--source-root", str(ext_src), "--list")
    assert proc_pos.returncode == 0, proc_pos.stderr
    # 2. --root flag
    proc_flag = _run_cli(QUINT_RUNNER, "--root", str(ext_spec), "--source-root", str(ext_src), "--list")
    assert proc_flag.returncode == 0, proc_flag.stderr
    assert proc_pos.stdout == proc_flag.stdout

    entries = quint_mod.load_entries_from_source(None, str(ext_spec), str(ext_src))
    by_main = {e["main"]: e for e in entries}
    assert set(by_main) == {"proto_ok", "proto_mut_neg", "proto_m_neg", "mut_direct", "proto_override", "adj_smoke"}
    assert "proto_core" not in by_main
    assert "proto_types" not in by_main
    assert "proto_skip" not in by_main

    assert by_main["proto_ok"]["expect"] == "pass"
    assert by_main["proto_ok"]["invariants"] == ["invAll"]
    assert by_main["proto_mut_neg"]["expect"] == "violation"
    assert by_main["proto_m_neg"]["expect"] == "violation"
    assert by_main["mut_direct"]["expect"] == "violation"
    assert by_main["mut_direct"]["invariants"] == ["invNonNeg"]
    assert by_main["proto_override"]["expect"] == "violation"
    assert by_main["proto_override"]["invariant"] == "invCustom"
    assert by_main["proto_override"]["smoke"] is True
    assert by_main["adj_smoke"]["expect"] == "pass"
    assert by_main["adj_smoke"]["invariant"] == "invSmoke"
    assert by_main["adj_smoke"]["smoke"] is True

    proc_smoke = _run_cli(QUINT_RUNNER, "--root", str(ext_spec), "--source-root", str(ext_src), "--smoke", "--list")
    assert proc_smoke.returncode == 0, proc_smoke.stderr
    smoke_lines = [ln for ln in proc_smoke.stdout.splitlines() if ln.strip() and not ln.startswith("#")]
    assert len(smoke_lines) == 2


# ---------------------------------------------------------------------------
# 3. Merging auto-discovered files alongside existing manifests without dups
# ---------------------------------------------------------------------------


def test_merge_with_existing_manifest_without_duplicates(tmp_path: Path) -> None:
    # --- CBMC merge ---
    cbmc_dir = tmp_path / "cbmc"
    (cbmc_dir / "grp").mkdir(parents=True)
    (cbmc_dir / "grp/already_cbmc.c").write_text("/* @cbmc unwind=99 */\nint main(void) { return 0; }\n", encoding="utf-8")
    (cbmc_dir / "grp/dropin_cbmc.c").write_text("/* @cbmc unwind=7 */\nint main(void) { return 0; }\n", encoding="utf-8")
    (cbmc_dir / "manifest.json").write_text(
        json.dumps({
            "harnesses": [
                {
                    "name": "custom_already",
                    "group": "grp",
                    "sources": ["grp/already_cbmc.c"],
                    "flags": [],
                    "unwind": 12,
                    "cfg": "",
                }
            ]
        }),
        encoding="utf-8",
    )

    for extra_flag in ([], ["--discover"]):
        proc = _run_cli(
            CBMC_RUNNER, "--root", str(cbmc_dir), "--source-root", str(cbmc_dir), *extra_flag, "--list"
        )
        assert proc.returncode == 0, proc.stderr
        lines = [ln for ln in proc.stdout.splitlines() if ln.strip()]
        assert len(lines) == 2
        assert "custom_already" in lines[0] and "unwind=12" in lines[0]
        assert "dropin" in lines[1] and "unwind=7" in lines[1]

    # --- ACSL WP merge ---
    acsl_dir = tmp_path / "acsl"
    (acsl_dir / "mod").mkdir(parents=True)
    (acsl_dir / "mod/already_wp.c").write_text("/* @acsl timeout=99 */\n", encoding="utf-8")
    (acsl_dir / "mod/dropin_wp.c").write_text("/* @acsl functions=fn_dropin */\n", encoding="utf-8")
    (acsl_dir / "mod/dropin.acsl").write_text("/*@ requires \\true; */\n", encoding="utf-8")
    (acsl_dir / "manifest.json").write_text(
        json.dumps({
            "defaults": {"cpp_args": [], "machdep": "gcc_x86_64", "provers": "qed", "timeout": 10},
            "units": [
                {
                    "name": "custom_existing_wp",
                    "description": "from manifest",
                    "mode": "wp",
                    "files": ["mod/already_wp.c"],
                    "functions": ["fn_existing"],
                }
            ],
        }),
        encoding="utf-8",
    )

    proc_acsl = _run_cli(ACSL_RUNNER, "--root", str(acsl_dir), "--source-root", str(acsl_dir), "--list")
    assert proc_acsl.returncode == 0, proc_acsl.stderr
    acsl_lines = [ln for ln in proc_acsl.stdout.splitlines() if ln.strip()]
    assert len(acsl_lines) == 2
    assert acsl_lines[0].startswith("custom_existing_wp\t")
    assert acsl_lines[1].startswith("dropin\t")

    _, acsl_units = acsl_mod.load_acsl_config(acsl_dir, acsl_dir, acsl_dir / "cfg")
    assert [u["name"] for u in acsl_units] == ["custom_existing_wp", "dropin"]
    assert "-acsl-import" in acsl_units[1]["wp_args"]

    # --- Quint merge ---
    q_dir = tmp_path / "quint"
    q_dir.mkdir(parents=True)
    (q_dir / "existing.qnt").write_text(
        "module existing_spec {\n"
        "  var x: int\n"
        "  action init = { x' = 0 }\n"
        "  action step = { x' = x }\n"
        "  val invAll = x == 0\n"
        "}\n",
        encoding="utf-8",
    )
    (q_dir / "dropin.qnt").write_text(
        "module dropin_spec {\n"
        "  var y: int\n"
        "  action init = { y' = 0 }\n"
        "  action step = { y' = y }\n"
        "  val invAll = y == 0\n"
        "}\n",
        encoding="utf-8",
    )
    q_manifest = q_dir / "manifest.yml"
    q_manifest.write_text(
        "repo: ext\n"
        "entries:\n"
        "  - id: custom_existing_id\n"
        "    file: existing.qnt\n"
        "    main: existing_spec\n"
        "    init: init\n"
        "    step: step\n"
        "    invariants: [invAll]\n"
        "    backend: tlc\n"
        "    expect: pass\n",
        encoding="utf-8",
    )

    proc_q = _run_cli(
        QUINT_RUNNER, str(q_manifest), "--root", str(q_dir), "--repo-root", str(q_dir), "--list"
    )
    assert proc_q.returncode == 0, proc_q.stderr
    q_lines = [ln for ln in proc_q.stdout.splitlines() if ln.strip() and not ln.startswith("#")]
    assert len(q_lines) == 2
    assert q_lines[0].startswith("custom_existing_id\t")
    assert q_lines[1].startswith("dropin_spec_init_step\t")
