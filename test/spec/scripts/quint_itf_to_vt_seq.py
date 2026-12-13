#!/usr/bin/env python3
"""
Direct Quint ITF Trace -> `vt seq` Live Replay Driver for VSF HAL Specs.

Eliminates Spec-to-Test drift by driving `test_hal_spec_all --shell` (or any
real MCU hardware via `--cmd-bridge`) directly from `quint run --out-itf`
JSON traces generated from the authoritative `.qnt` contracts:
  - `test/spec/quint/hal/spi/spi_contract.qnt`   (spi_contract)
  - `test/spec/quint/hal/usart/usart_contract.qnt` (usart_contract)
  - `test/spec/quint/hal/dma/dma_contract.qnt`   (dma_contract)

Small symbolic counts in Quint (e.g. reqCount in {1, 2}) are concretized onto
real hardware boundary lengths ({1, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 65})
and unaligned buffer offsets ({0, 1, 2, 3}) with full Guard Canary checks.

Usage:
  python quint_itf_to_vt_seq.py --self-test --bin <path/to/test_hal_spec_all>
  python quint_itf_to_vt_seq.py --domain spi --inst spi0 --quint-spec <spi_contract.qnt> --main spi_contract --seeds 5 --bin <binary>
"""

import argparse
import json
import random
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple

_SCRIPT_DIR = Path(__file__).resolve().parent
if str(_SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPT_DIR))

from vsf_param_fuzzer import (  # noqa: E402
    SpecStep,
    format_vt_seq_commands,
    parse_cov_bitmap,
    run_vt_seq_on_binary,
    run_vt_seq_on_cmd,
)

BOUNDARY_LENGTHS = (1, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 65)


def itf_int(val: Any, default: int = 0) -> int:
    if isinstance(val, int):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    try:
        return int(val)
    except (TypeError, ValueError):
        return default


def norm_state(state: Dict[str, Any]) -> Dict[str, Any]:
    return {k.split("::")[-1]: v for k, v in state.items()}


def _pick_concrete_len(sym_cnt: int, rng: random.Random, max_len: int = 65) -> int:
    if sym_cnt <= 0:
        return 1
    candidates = [l for l in BOUNDARY_LENGTHS if l <= max_len]
    return rng.choice(candidates) if candidates else min(sym_cnt, max_len)


def translate_spi_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 1,
    allow_unaligned: bool = True,
) -> List[SpecStep]:
    """Translate a Quint `spi_contract.qnt` ITF trace into executable `vt seq` steps."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    steps: List[SpecStep] = []
    inited = False
    enabled = False
    active_len = 0
    irq_cpl_on = False

    for i in range(1, len(states)):
        if len(steps) >= max_steps - 10:
            break
        prev = states[i - 1]
        cur = states[i]
        p_life = str(prev.get("life", "uninit"))
        c_life = str(cur.get("life", "uninit"))
        p_rs = str(prev.get("reqState", "none"))
        c_rs = str(cur.get("reqState", "none"))

        # Lifecycle transitions
        if p_life == "uninit" and c_life == "inited":
            steps.extend([SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            inited = True
            enabled = False
            irq_cpl_on = False
            continue
        if p_life == "inited" and c_life == "uninit":
            if enabled:
                steps.append(SpecStep("DISABLE", 0, 0))
                enabled = False
            steps.append(SpecStep("FINI", 0, 0))
            inited = False
            irq_cpl_on = False
            continue
        if p_life != "enabled" and c_life == "enabled":
            if not inited:
                steps.extend([SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
                inited = True
            steps.extend([SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = True
            if not irq_cpl_on:
                steps.append(SpecStep("IRQ_ENABLE", 0, irq_mask))
                irq_cpl_on = True
            continue
        if p_life == "enabled" and c_life == "inited":
            if active_len > 0:
                steps.extend([SpecStep("CANCEL", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
                active_len = 0
            steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = False
            continue

        # Transfer start: non-active -> active
        if p_rs not in ("active", "cancelling") and c_rs == "active" and enabled:
            if active_len > 0:
                steps.extend([SpecStep("CANCEL", 0, 0), SpecStep("EXPECT_BUSY", 0, 0)])
                active_len = 0
            sym_cnt = itf_int(cur.get("reqCount", 1), 1)
            active_len = _pick_concrete_len(sym_cnt, rng, max_len=65)
            off = rng.randint(0, 3) if allow_unaligned else 0
            if not irq_cpl_on:
                steps.append(SpecStep("IRQ_ENABLE", 0, irq_mask))
                irq_cpl_on = True
            steps.extend([
                SpecStep("CUSTOM", 6, off),
                SpecStep("CUSTOM", 3, 0),
                SpecStep("START_XFER", active_len, 0),
                SpecStep("EXPECT_ERR", 0, 0),
            ])
            continue

        # Transfer end: active/cancelling -> done_cpl / cancelled / done_err / none
        if p_rs in ("active", "cancelling") and c_rs not in ("active", "cancelling") and active_len > 0:
            if c_rs == "done_cpl":
                if is_mock:
                    steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
                steps.extend([
                    SpecStep("WAIT_CB", 500, 0),
                    SpecStep("CUSTOM", 4, 0),
                    SpecStep("EXPECT_DATA", active_len, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            else:
                steps.extend([
                    SpecStep("CANCEL", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CUSTOM", 4, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            active_len = 0
            continue

    # Clean teardown so every replayed ITF trace leaves hardware idle
    if active_len > 0:
        steps.extend([SpecStep("CANCEL", 0, 0), SpecStep("EXPECT_BUSY", 0, 0)])
    if steps:
        steps.append(SpecStep("CUSTOM", 6, 0))
    if enabled:
        steps.append(SpecStep("DISABLE", 0, 0))
    if inited:
        steps.append(SpecStep("FINI", 0, 0))
    if not steps:
        steps = [SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0), SpecStep("FINI", 0, 0)]
    return steps


def translate_usart_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 0,
    allow_unaligned: bool = True,
) -> List[SpecStep]:
    """Translate a Quint `usart_contract.qnt` ITF trace into executable `vt seq` steps."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    steps: List[SpecStep] = []
    inited = False
    enabled = False
    tx_active_len = 0
    irq_on = False

    for i in range(1, len(states)):
        if len(steps) >= max_steps - 10:
            break
        prev = states[i - 1]
        cur = states[i]
        p_life = str(prev.get("life", "uninit"))
        c_life = str(cur.get("life", "uninit"))
        p_tx = bool(prev.get("txReqActive", False))
        c_tx = bool(cur.get("txReqActive", False))
        p_tr = itf_int(prev.get("txTransferred", 0))
        c_tr = itf_int(cur.get("txTransferred", 0))
        c_cnt = itf_int(cur.get("txReqCount", 0))

        if p_life == "uninit" and c_life == "inited":
            steps.extend([SpecStep("INIT", 0, 115200), SpecStep("EXPECT_ERR", 0, 0)])
            inited = True
            enabled = False
            irq_on = False
            continue
        if p_life == "inited" and c_life == "uninit":
            if enabled:
                steps.append(SpecStep("DISABLE", 0, 0))
                enabled = False
            steps.append(SpecStep("FINI", 0, 0))
            inited = False
            irq_on = False
            continue
        if p_life != "enabled" and c_life == "enabled":
            if not inited:
                steps.extend([SpecStep("INIT", 0, 115200), SpecStep("EXPECT_ERR", 0, 0)])
                inited = True
            steps.extend([SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = True
            if not irq_on:
                steps.append(SpecStep("IRQ_ENABLE", 0, irq_mask))
                irq_on = True
            continue
        if p_life == "enabled" and c_life == "inited":
            if tx_active_len > 0:
                steps.extend([SpecStep("CANCEL", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
                tx_active_len = 0
            steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = False
            continue

        if not p_tx and c_tx and enabled:
            tx_active_len = _pick_concrete_len(max(1, c_cnt), rng, max_len=65)
            if not irq_on:
                steps.append(SpecStep("IRQ_ENABLE", 0, irq_mask))
                irq_on = True
            steps.extend([SpecStep("START_XFER", tx_active_len, 0), SpecStep("EXPECT_ERR", 0, 0)])
            continue

        if p_tx and not c_tx and tx_active_len > 0:
            if c_tr >= c_cnt and c_tr > p_tr:
                if is_mock:
                    steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
                steps.extend([
                    SpecStep("WAIT_CB", 500, 0),
                    SpecStep("EXPECT_TX_CNT", tx_active_len, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            else:
                steps.extend([
                    SpecStep("CANCEL", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            tx_active_len = 0
            continue

    if tx_active_len > 0:
        steps.extend([SpecStep("CANCEL", 0, 0), SpecStep("EXPECT_BUSY", 0, 0)])
    if enabled:
        steps.append(SpecStep("DISABLE", 0, 0))
    if inited:
        steps.append(SpecStep("FINI", 0, 0))
    if not steps:
        steps = [SpecStep("INIT", 0, 115200), SpecStep("EXPECT_ERR", 0, 0), SpecStep("FINI", 0, 0)]
    return steps


def translate_dma_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 0,
    allow_unaligned: bool = True,
) -> List[SpecStep]:
    """Translate a Quint `dma_contract.qnt` ITF trace (ch0 projection) into `vt seq` steps."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    steps: List[SpecStep] = []
    inited = False
    acquired = False
    active_len = 0

    for i in range(1, len(states)):
        if len(steps) >= max_steps - 10:
            break
        prev = states[i - 1]
        cur = states[i]
        p_init = bool(prev.get("inited", False))
        c_init = bool(cur.get("inited", False))
        p_ch = prev.get("ch0", {}) if isinstance(prev.get("ch0"), dict) else {}
        c_ch = cur.get("ch0", {}) if isinstance(cur.get("ch0"), dict) else {}
        p_acq = bool(p_ch.get("acquired", False))
        c_acq = bool(c_ch.get("acquired", False))
        p_rs = str(p_ch.get("rState", "none"))
        c_rs = str(c_ch.get("rState", "none"))

        if not p_init and c_init:
            steps.extend([SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            inited = True
            acquired = False
            active_len = 0
            continue
        if p_init and not c_init:
            if active_len > 0:
                steps.append(SpecStep("CANCEL", 0, 0))
                active_len = 0
            if acquired:
                steps.append(SpecStep("CUSTOM", 2, 0))
                acquired = False
            steps.append(SpecStep("FINI", 0, 0))
            inited = False
            continue
        if not p_acq and c_acq and inited:
            steps.extend([SpecStep("CUSTOM", 1, 0), SpecStep("EXPECT_ERR", 0, 0)])
            acquired = True
            continue
        if p_acq and not c_acq and acquired:
            if active_len > 0:
                steps.append(SpecStep("CANCEL", 0, 0))
                active_len = 0
            steps.append(SpecStep("CUSTOM", 2, 0))
            acquired = False
            continue

        if p_rs != "running" and c_rs == "running" and acquired:
            sym_cnt = itf_int(c_ch.get("reqCount", 1), 1)
            active_len = _pick_concrete_len(sym_cnt, rng, max_len=65)
            off = rng.randint(0, 3)
            steps.extend([
                SpecStep("CUSTOM", 4, off),
                SpecStep("START_XFER", active_len, 0),
                SpecStep("EXPECT_ERR", 0, 0),
            ])
            continue
        if p_rs == "running" and c_rs == "done_cpl" and active_len > 0:
            if is_mock:
                steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            steps.extend([
                SpecStep("WAIT_CB", 200, 0),
                SpecStep("EXPECT_DATA", active_len, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
            ])
            active_len = 0
            continue
        if p_rs == "running" and c_rs == "cancelled" and active_len > 0:
            steps.extend([
                SpecStep("CANCEL", 0, 0),
                SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
            ])
            active_len = 0
            continue

    if active_len > 0:
        steps.extend([SpecStep("CANCEL", 0, 0), SpecStep("EXPECT_BUSY", 0, 0)])
    if steps:
        steps.append(SpecStep("CUSTOM", 4, 0))
    if acquired:
        steps.append(SpecStep("CUSTOM", 2, 0))
    if inited:
        steps.append(SpecStep("FINI", 0, 0))
    if not steps:
        steps = [SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0), SpecStep("FINI", 0, 0)]
    return steps


def generate_live_quint_itf(
    spec_path: Path,
    main_module: str,
    seed: int,
    max_steps: int = 24,
) -> Dict[str, Any]:
    """Invoke `quint run --out-itf` to produce a fresh ITF trace directly from the `.qnt` spec."""
    quint_bin = shutil.which("quint")
    if not quint_bin:
        raise FileNotFoundError("quint CLI not found on PATH")
    with tempfile.TemporaryDirectory() as td:
        out_itf = Path(td) / "trace.itf.json"
        cmd = [
            quint_bin,
            "run",
            str(spec_path),
            f"--main={main_module}",
            "--invariant=invInductive",
            "--max-samples=1",
            f"--max-steps={max_steps}",
            f"--seed={seed}",
            f"--out-itf={out_itf}",
        ]
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=30, check=False)
        if proc.returncode != 0 or not out_itf.exists():
            raise RuntimeError(f"quint run failed (rc={proc.returncode}): {proc.stdout}\n{proc.stderr}")
        return json.loads(out_itf.read_text(encoding="utf-8"))


def _canonical_spi_itf_fixture() -> Dict[str, Any]:
    """Built-in fallback ITF fixture matching `spi_contract.qnt` schema when `quint` CLI is absent."""
    return {
        "states": [
            {"life": "uninit", "reqState": "none", "reqCount": 0},
            {"life": "inited", "reqState": "none", "reqCount": 0},
            {"life": "enabled", "reqState": "none", "reqCount": 0},
            {"life": "enabled", "reqState": "active", "reqCount": 1},
            {"life": "enabled", "reqState": "done_cpl", "reqCount": 1},
            {"life": "enabled", "reqState": "active", "reqCount": 2},
            {"life": "enabled", "reqState": "cancelled", "reqCount": 2},
            {"life": "enabled", "reqState": "active", "reqCount": 1},
            {"life": "enabled", "reqState": "done_cpl", "reqCount": 1},
            {"life": "inited", "reqState": "none", "reqCount": 0},
            {"life": "uninit", "reqState": "none", "reqCount": 0},
        ]
    }


def _canonical_usart_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"life": "uninit", "txReqActive": False, "txReqCount": 0, "txTransferred": 0},
            {"life": "inited", "txReqActive": False, "txReqCount": 0, "txTransferred": 0},
            {"life": "enabled", "txReqActive": False, "txReqCount": 0, "txTransferred": 0},
            {"life": "enabled", "txReqActive": True, "txReqCount": 2, "txTransferred": 0},
            {"life": "enabled", "txReqActive": False, "txReqCount": 2, "txTransferred": 2},
            {"life": "enabled", "txReqActive": True, "txReqCount": 1, "txTransferred": 0},
            {"life": "enabled", "txReqActive": False, "txReqCount": 1, "txTransferred": 0},
            {"life": "inited", "txReqActive": False, "txReqCount": 0, "txTransferred": 0},
            {"life": "uninit", "txReqActive": False, "txReqCount": 0, "txTransferred": 0},
        ]
    }


def _canonical_dma_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"inited": False, "ch0": {"acquired": False, "rState": "none", "reqCount": 0}},
            {"inited": True, "ch0": {"acquired": False, "rState": "none", "reqCount": 0}},
            {"inited": True, "ch0": {"acquired": True, "rState": "none", "reqCount": 0}},
            {"inited": True, "ch0": {"acquired": True, "rState": "running", "reqCount": 1}},
            {"inited": True, "ch0": {"acquired": True, "rState": "done_cpl", "reqCount": 1}},
            {"inited": True, "ch0": {"acquired": True, "rState": "running", "reqCount": 2}},
            {"inited": True, "ch0": {"acquired": True, "rState": "cancelled", "reqCount": 2}},
            {"inited": True, "ch0": {"acquired": False, "rState": "cancelled", "reqCount": 2}},
            {"inited": False, "ch0": {"acquired": False, "rState": "none", "reqCount": 0}},
        ]
    }


def run_self_test(binary_path: str) -> int:
    vsf_root = _SCRIPT_DIR.parents[2]
    has_quint = shutil.which("quint") is not None
    specs = [
        ("spi", "spi0", vsf_root / "test/spec/quint/hal/spi/spi_contract.qnt", "spi_contract", translate_spi_itf, _canonical_spi_itf_fixture),
        ("usart", "usart0", vsf_root / "test/spec/quint/hal/usart/usart_contract.qnt", "usart_contract", translate_usart_itf, _canonical_usart_itf_fixture),
        ("dma", "dma0", vsf_root / "test/spec/quint/hal/dma/dma_contract.qnt", "dma_contract", translate_dma_itf, _canonical_dma_itf_fixture),
    ]

    total_traces = 0
    total_edges = 0
    for domain, inst, qnt_path, main_mod, translator, fixture_fn in specs:
        all_cmds: List[str] = []
        # Always replay canonical fixture (guarantees complete lifecycle + cpl + cancel coverage)
        fix_steps = translator(fixture_fn(), seed=101, is_mock=True)
        all_cmds.extend(format_vt_seq_commands(domain, inst, fix_steps))
        total_traces += 1

        # If quint CLI is installed, ALSO generate & replay 3 fresh live Quint ITF traces!
        live_cnt = 0
        if has_quint and qnt_path.exists():
            for s in (42, 1337, 2026):
                itf_data = generate_live_quint_itf(qnt_path, main_mod, seed=s, max_steps=20)
                st = translator(itf_data, seed=s, is_mock=True)
                all_cmds.extend(format_vt_seq_commands(domain, inst, st))
                live_cnt += 1
                total_traces += 1

        ok, out = run_vt_seq_on_binary(binary_path, all_cmds)
        if not ok:
            raise AssertionError(f"Quint ITF -> vt seq replay failed for {domain}:\n{out}")
        cov = parse_cov_bitmap(out).bit_count()
        total_edges += cov
        print(f"  OK: {domain} ITF->vt_seq replay PASS (fixture=1, live_quint={live_cnt}, cov_edges={cov})")

    print(f"[itf-replay] ALL PASSED (traces={total_traces}, live_quint={'yes' if has_quint else 'fallback'}, total_cov_edges={total_edges})")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Quint ITF Trace -> vt seq Live Replay Driver")
    ap.add_argument("--self-test", action="store_true", help="Replay SPI/USART/DMA ITF traces against --bin")
    ap.add_argument("--bin", default=None, help="Path to test_hal_spec_all binary")
    ap.add_argument("--cmd-bridge", default=None, help="Shell command bridging stdin/stdout to real hardware vt shell")
    ap.add_argument("--domain", choices=("spi", "usart", "dma"), default="spi")
    ap.add_argument("--inst", default="spi0")
    ap.add_argument("--itf", default=None, help="Path to existing .itf.json trace file")
    ap.add_argument("--quint-spec", default=None, help="Path to .qnt file to run live with `quint run --out-itf`")
    ap.add_argument("--main", default=None, help="Quint main module name")
    ap.add_argument("--seeds", type=int, default=3, help="Number of live Quint seeds to replay")
    ap.add_argument("--real-hw", action="store_true", help="Omit mock EXPECT_CPL_EVENT steps for real hardware")
    ap.add_argument("--irq-mask", type=int, default=None, help="Explicit completion IRQ mask (0 = target default)")
    ap.add_argument("--no-unaligned", action="store_true", help="Keep buffer offset 0 (for 4B-aligned DMA targets)")
    ap.add_argument("--emit-only", action="store_true", help="Print translated vt seq commands without executing")
    args = ap.parse_args()

    if args.self_test:
        if not args.bin:
            print("ERROR: --self-test requires --bin", file=sys.stderr)
            return 2
        return run_self_test(args.bin)

    translators = {"spi": translate_spi_itf, "usart": translate_usart_itf, "dma": translate_dma_itf}
    translator = translators[args.domain]
    is_mock = not args.real_hw
    irq_mask = args.irq_mask if args.irq_mask is not None else (1 if is_mock else 0)
    allow_unaligned = not args.no_unaligned
    cmds: List[str] = []

    if args.itf:
        itf_data = json.loads(Path(args.itf).read_text(encoding="utf-8"))
        st = translator(itf_data, seed=42, is_mock=is_mock, irq_mask=irq_mask, allow_unaligned=allow_unaligned)
        cmds.extend(format_vt_seq_commands(args.domain, args.inst, st))
    elif args.quint_spec:
        main_mod = args.main or f"{args.domain}_contract"
        for i in range(args.seeds):
            itf_data = generate_live_quint_itf(Path(args.quint_spec), main_mod, seed=100 + i, max_steps=20)
            st = translator(itf_data, seed=100 + i, is_mock=is_mock, irq_mask=irq_mask, allow_unaligned=allow_unaligned)
            cmds.extend(format_vt_seq_commands(args.domain, args.inst, st))
    else:
        print("ERROR: provide --itf, --quint-spec, or --self-test", file=sys.stderr)
        return 2

    if args.emit_only or (not args.bin and not args.cmd_bridge):
        print("\n".join(cmds))
        return 0

    if args.cmd_bridge:
        ok, out = run_vt_seq_on_cmd(shlex.split(args.cmd_bridge), cmds, timeout_s=60.0)
    else:
        ok, out = run_vt_seq_on_binary(args.bin, cmds)
    if not ok:
        print(f"FAIL: ITF replay failed for {args.domain}/{args.inst}:\n{out}", file=sys.stderr)
        return 1
    print(f"PASS: ITF replay succeeded for {args.domain}/{args.inst} (cov_edges={parse_cov_bitmap(out).bit_count()})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
