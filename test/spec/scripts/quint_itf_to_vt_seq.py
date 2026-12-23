#!/usr/bin/env python3
"""
Direct Quint ITF Trace -> `vt seq` Live Replay Driver for VSF HAL Specs.

Eliminates Spec-to-Test drift by driving `test_hal_spec_all --shell` (or any
real MCU hardware via `--cmd-bridge`) directly from `quint run --out-itf`
JSON traces generated from the authoritative `.qnt` contracts:
  - `test/spec/quint/hal/spi/spi_contract.qnt`         (spi_contract)
  - `test/spec/quint/hal/usart/usart_contract.qnt`     (usart_contract)
  - `test/spec/quint/hal/dma/dma_contract.qnt`         (dma_contract)
  - `test/spec/quint/hal/i2c/i2c_master_contract.qnt`  (i2c_master_contract)
  - `test/spec/quint/hal/flash/flash_contract.qnt`       (flash_contract)
  - `test/spec/quint/hal/spi/spi_master_slave_link.qnt` (spi_master_slave_link)
  - `test/spec/quint/hal/i2c/i2c_master_slave_link.qnt` (i2c_master_slave_link)
  - `test/spec/quint/hal/usart/usart_duplex_link.qnt`  (usart_duplex_link)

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
I2C_BOUNDARY_LENGTHS = (1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 65)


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


def _pick_concrete_len(
    sym_cnt: int,
    rng: random.Random,
    max_len: int = 65,
    choices: Sequence[int] = BOUNDARY_LENGTHS,
) -> int:
    if sym_cnt <= 0:
        return 1
    candidates = [l for l in choices if l <= max_len]
    return rng.choice(candidates) if candidates else min(sym_cnt, max_len)


def _group_states_by_txn(states: Sequence[Dict[str, Any]]) -> List[Tuple[int, List[Dict[str, Any]]]]:
    groups: List[Tuple[int, List[Dict[str, Any]]]] = []
    for st in states:
        tid = itf_int(st.get("txnId", 1), 1)
        if not groups or groups[-1][0] != tid:
            groups.append((tid, [st]))
        else:
            groups[-1][1].append(st)
    return groups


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

        # Negative-domain parameter rejection from hardened Quint spec
        if not bool(prev.get("lastReject", False)) and bool(cur.get("lastReject", False)) and active_len == 0:
            steps.extend([SpecStep("CUSTOM", 11, 0), SpecStep("EXPECT_ERR", 0, 0)])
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
                ])
                if not is_mock:
                    steps.append(SpecStep("CUSTOM", 7, 20))
                steps.append(SpecStep("EXPECT_BUSY", 0, 0))
            else:
                steps.extend([
                    SpecStep("CANCEL", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                ])
                if not is_mock:
                    steps.append(SpecStep("CUSTOM", 7, 20))
                steps.append(SpecStep("EXPECT_BUSY", 0, 0))
            tx_active_len = 0
            continue

        # Negative-domain parameter rejection from hardened Quint spec
        if not bool(prev.get("lastReject", False)) and bool(cur.get("lastReject", False)) and tx_active_len == 0:
            steps.extend([SpecStep("CUSTOM", 94, 0), SpecStep("EXPECT_ERR", 0, 0)])
            continue

    if tx_active_len > 0:
        steps.append(SpecStep("CANCEL", 0, 0))
        if not is_mock:
            steps.append(SpecStep("CUSTOM", 7, 20))
        steps.append(SpecStep("EXPECT_BUSY", 0, 0))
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

        # Negative-domain parameter rejection from hardened Quint spec
        if not bool(prev.get("lastReject", False)) and bool(cur.get("lastReject", False)) and active_len == 0:
            steps.extend([SpecStep("CUSTOM", 6, 0), SpecStep("EXPECT_ERR", 0, 0)])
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


def translate_i2c_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 0,
    allow_unaligned: bool = True,
) -> List[SpecStep]:
    """Translate a Quint `i2c_master_contract.qnt` ITF trace into executable `vt seq` steps."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    steps: List[SpecStep] = []
    inited = False
    enabled = False
    active_len = 0
    active_read = False
    irq_on = False
    seeded_max_len = 0

    for i in range(1, len(states)):
        if len(steps) >= max_steps - 12:
            break
        prev = states[i - 1]
        cur = states[i]
        p_life = str(prev.get("life", "uninit"))
        c_life = str(cur.get("life", "uninit"))
        p_rs = str(prev.get("reqState", "none"))
        c_rs = str(cur.get("reqState", "none"))

        if p_life == "uninit" and c_life == "inited":
            steps.extend([SpecStep("INIT", 0, 100000), SpecStep("EXPECT_ERR", 0, 0)])
            inited = True
            enabled = False
            irq_on = False
            seeded_max_len = 0
            continue
        if p_life != "uninit" and c_life == "uninit":
            if enabled:
                steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
                enabled = False
                active_len = 0
            steps.append(SpecStep("FINI", 0, 0))
            inited = False
            irq_on = False
            seeded_max_len = 0
            continue
        if p_life != "enabled" and c_life == "enabled":
            if not inited:
                steps.extend([SpecStep("INIT", 0, 100000), SpecStep("EXPECT_ERR", 0, 0)])
                inited = True
            steps.extend([SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = True
            if not irq_on:
                steps.append(SpecStep("IRQ_ENABLE", 0, irq_mask))
                irq_on = True
            continue
        if enabled and c_life in ("disabling", "inited"):
            steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0), SpecStep("EXPECT_BUSY", 0, 0)])
            enabled = False
            active_len = 0
            continue

        if p_rs != "active" and c_rs == "active" and enabled and active_len == 0:
            active_read = bool(cur.get("reqRead", False))
            sym_cnt = itf_int(cur.get("reqCount", 1), 1)
            active_len = _pick_concrete_len(max(1, sym_cnt), rng, max_len=65, choices=I2C_BOUNDARY_LENGTHS)
            if not irq_on:
                steps.append(SpecStep("IRQ_ENABLE", 0, irq_mask))
                irq_on = True
            if active_read and is_mock and seeded_max_len < active_len:
                steps.extend([
                    SpecStep("START_XFER", 65, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_CPL_EVENT", 1, 0),
                    SpecStep("WAIT_CB", 200, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
                seeded_max_len = 65
            steps.extend([
                SpecStep("START_XFER", active_len, 1 if active_read else 0),
                SpecStep("EXPECT_ERR", 0, 0),
            ])
            continue

        if p_rs == "active" and c_rs != "active" and active_len > 0:
            if c_rs == "done_cpl":
                if is_mock:
                    steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
                steps.append(SpecStep("WAIT_CB", 200, 0))
                if active_read:
                    if is_mock:
                        steps.append(SpecStep("EXPECT_DATA", active_len, 0))
                else:
                    steps.append(SpecStep("EXPECT_TX_CNT", active_len, 0))
                    seeded_max_len = max(seeded_max_len, active_len)
                steps.append(SpecStep("EXPECT_BUSY", 0, 0))
            elif c_rs == "done_err" and is_mock:
                steps.extend([
                    SpecStep("INJECT_ERR_EVENT", 2, 0),
                    SpecStep("WAIT_CB", 200, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            else:
                steps.extend([
                    SpecStep("DISABLE", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("ENABLE", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            active_len = 0
            continue

        # Negative-domain parameter rejection from hardened Quint spec
        if not bool(prev.get("lastReject", False)) and bool(cur.get("lastReject", False)) and active_len == 0:
            steps.extend([SpecStep("CUSTOM", 12, 0), SpecStep("EXPECT_ERR", 0, 0)])
            continue

    if enabled:
        steps.append(SpecStep("DISABLE", 0, 0))
    if inited:
        steps.append(SpecStep("FINI", 0, 0))
    if not steps:
        steps = [SpecStep("INIT", 0, 100000), SpecStep("EXPECT_ERR", 0, 0), SpecStep("FINI", 0, 0)]
    return steps


def translate_flash_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 7,
    allow_unaligned: bool = True,
    sector_size: Optional[int] = None,
) -> List[SpecStep]:
    """Translate a Quint `flash_contract.qnt` ITF trace into executable `vt seq` steps."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    steps: List[SpecStep] = []

    FLASH_IRQ_ERASE = 1
    FLASH_IRQ_WRITE = 2
    FLASH_IRQ_READ = 4
    FLASH_IRQ_ERR = 0x38
    VSF_ERR_FAIL = -7
    VSF_ERR_INVALID_RANGE = -9

    eff_sector_size = sector_size if sector_size is not None else (4096 if is_mock else 2048)
    sec_erase_offs = (0, 0) if is_mock else (0, eff_sector_size)
    sec_write_bases = (0, 2048) if is_mock else (0, eff_sector_size)
    sec_write_caps = (2048, 2048) if is_mock else (eff_sector_size, eff_sector_size)
    write_lens = (512, 1024) if is_mock else (4, 8, 16, 64, 256)
    read_lens = (
        (512,)
        if is_mock
        else ((1, 3, 4, 7, 16, 65, 256) if allow_unaligned else (4, 16, 64, 256))
    )

    inited = False
    enabled = False
    cur_irq_bits = 0
    active_op: Optional[Tuple[str, int, int, int, int]] = None  # (op_type, cur_sec, end_sec, exp_data_len, cpl_mask)
    erased = [False, False]
    write_cursor = [0, 0]
    last_written: Optional[Tuple[int, int]] = None
    erase_count = 0
    neg_idx = 0

    def _ensure_irq(mask: int) -> None:
        nonlocal cur_irq_bits
        if not is_mock and irq_mask == 0:
            if cur_irq_bits == 0:
                steps.append(SpecStep("IRQ_ENABLE", 0, 0))
                cur_irq_bits = 1
            return
        missing = mask & ~cur_irq_bits
        if missing:
            steps.append(SpecStep("IRQ_ENABLE", 0, missing))
            cur_irq_bits |= missing

    def _wait_mask(mask: int) -> int:
        return mask if (is_mock or irq_mask != 0) else 0

    def _complete_active(is_err: bool = False) -> None:
        nonlocal active_op, last_written
        if active_op is None:
            return
        op_type, _cur_s, _end_s, exp_data_len, cpl_mask = active_op
        if is_err and is_mock:
            _ensure_irq(FLASH_IRQ_ERR)
            steps.extend([
                SpecStep("INJECT_ERR_EVENT", 2, 0),
                SpecStep("WAIT_CB", 500, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
            ])
        else:
            if is_mock:
                steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            steps.append(SpecStep("WAIT_CB", 500, _wait_mask(cpl_mask)))
            if op_type == "read" and exp_data_len > 0:
                steps.append(SpecStep("EXPECT_DATA", exp_data_len, 0))
            steps.append(SpecStep("EXPECT_BUSY", 0, 0))
        active_op = None

    def _emit_erase_sector(sec_idx: int, wait_done: bool = False) -> bool:
        nonlocal erase_count, last_written
        if erase_count >= 8:
            return False
        s_idx = 0 if is_mock else (sec_idx & 1)
        rel_off = sec_erase_offs[s_idx]
        _ensure_irq(FLASH_IRQ_ERASE)
        steps.extend([SpecStep("FLASH_ERASE_SECTOR", 0, rel_off), SpecStep("EXPECT_ERR", 0, 0)])
        if wait_done:
            if is_mock:
                steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            steps.extend([SpecStep("WAIT_CB", 500, _wait_mask(FLASH_IRQ_ERASE)), SpecStep("EXPECT_BUSY", 0, 0)])
        erase_count += 1
        if is_mock:
            erased[0] = True
            erased[1] = True
            write_cursor[0] = 0
            write_cursor[1] = 0
        else:
            erased[s_idx] = True
            write_cursor[s_idx] = 0
        last_written = None
        return True

    def _emit_write_sector(sec_idx: int, cross_sec: bool = False) -> bool:
        nonlocal last_written
        s_idx = sec_idx & 1
        if cross_sec and not is_mock and eff_sector_size >= 64:
            if not erased[0] and not _emit_erase_sector(0, wait_done=True):
                return False
            if not erased[1] and not _emit_erase_sector(1, wait_done=True):
                return False
            if write_cursor[0] <= eff_sector_size - 16 and write_cursor[1] == 0:
                rel_off = eff_sector_size - 16
                wlen = 32
                _ensure_irq(FLASH_IRQ_WRITE)
                steps.extend([
                    SpecStep("SET_PATTERN", 0, (seed + len(steps)) & 0xFF),
                    SpecStep("FLASH_WRITE", wlen, rel_off),
                    SpecStep("EXPECT_ERR", 0, 0),
                ])
                write_cursor[0] = eff_sector_size
                write_cursor[1] = 16
                last_written = (rel_off, wlen)
                return True

        if not erased[s_idx]:
            if not _emit_erase_sector(s_idx, wait_done=True):
                return False

        rem = sec_write_caps[s_idx] - write_cursor[s_idx]
        cands = [w for w in write_lens if w <= rem]
        if not cands:
            if not _emit_erase_sector(s_idx, wait_done=True):
                return False
            rem = sec_write_caps[s_idx] - write_cursor[s_idx]
            cands = [w for w in write_lens if w <= rem]
        if not cands:
            return False

        wlen = rng.choice(cands)
        rel_off = sec_write_bases[s_idx] + write_cursor[s_idx]
        _ensure_irq(FLASH_IRQ_WRITE)
        steps.extend([
            SpecStep("SET_PATTERN", 0, (seed + len(steps)) & 0xFF),
            SpecStep("FLASH_WRITE", wlen, rel_off),
            SpecStep("EXPECT_ERR", 0, 0),
        ])
        write_cursor[s_idx] += wlen
        last_written = (rel_off, wlen)
        return True

    def _emit_read_sector(sec_idx: int) -> int:
        s_idx = sec_idx & 1
        _ensure_irq(FLASH_IRQ_READ)
        if last_written is not None:
            r_off, r_len = last_written
            exp_len = r_len
        else:
            r_len = rng.choice(read_lens)
            u_off = rng.randint(0, 3) if (allow_unaligned and not is_mock) else 0
            r_off = sec_write_bases[s_idx] + u_off
            exp_len = 0
        steps.extend([SpecStep("FLASH_READ", r_len, r_off), SpecStep("EXPECT_ERR", 0, 0)])
        return exp_len

    def _emit_negative_check() -> None:
        nonlocal neg_idx
        kind = neg_idx % (5 if is_mock else 6)
        neg_idx += 1
        if kind == 0:
            steps.extend([SpecStep("FLASH_ERASE_SECTOR", 0, 0x10000), SpecStep("EXPECT_ERR", 0, VSF_ERR_INVALID_RANGE)])
        elif kind == 1:
            steps.extend([SpecStep("FLASH_ERASE_SECTOR", 0, 1), SpecStep("EXPECT_ERR", 0, VSF_ERR_INVALID_RANGE)])
        elif kind == 2:
            steps.extend([SpecStep("FLASH_WRITE", 4, 0x10000), SpecStep("EXPECT_ERR", 0, VSF_ERR_INVALID_RANGE)])
        elif kind == 3:
            steps.extend([SpecStep("FLASH_READ", 4, 0x10000), SpecStep("EXPECT_ERR", 0, VSF_ERR_INVALID_RANGE)])
        elif kind == 4 and not is_mock:
            steps.extend([SpecStep("FLASH_WRITE", 4, 1), SpecStep("EXPECT_ERR", 0, VSF_ERR_INVALID_RANGE)])
        else:
            unerased_off: Optional[int] = None
            if not erased[0] or write_cursor[0] >= 4:
                unerased_off = sec_write_bases[0]
            elif not erased[1] or write_cursor[1] >= 4:
                unerased_off = sec_write_bases[1]
            if unerased_off is not None:
                steps.extend([SpecStep("FLASH_WRITE", 4, unerased_off), SpecStep("EXPECT_ERR", 0, VSF_ERR_FAIL)])
            else:
                steps.extend([SpecStep("FLASH_WRITE", 4, 0x10000), SpecStep("EXPECT_ERR", 0, VSF_ERR_INVALID_RANGE)])

    for i in range(1, len(states)):
        if len(steps) >= max_steps - 16:
            break
        prev = states[i - 1]
        cur = states[i]
        p_life = str(prev.get("life", "uninit"))
        c_life = str(cur.get("life", "uninit"))
        p_os = str(prev.get("opState", "idle"))
        c_os = str(cur.get("opState", "idle"))
        p_cur_sec = itf_int(prev.get("opCurSec", 0), 0)
        c_cur_sec = itf_int(cur.get("opCurSec", 0), 0)
        c_end_sec = itf_int(cur.get("opEndSec", 1), 1)
        c_op_type = str(cur.get("opType", "none"))

        # Lifecycle transitions
        if p_life == "uninit" and c_life == "inited":
            steps.extend([SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            inited = True
            enabled = False
            cur_irq_bits = 0
            continue
        if p_life != "uninit" and c_life == "uninit":
            if active_op is not None:
                _complete_active(is_err=False)
            if enabled:
                steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
                enabled = False
            steps.append(SpecStep("FINI", 0, 0))
            inited = False
            cur_irq_bits = 0
            continue
        if p_life != "enabled" and c_life == "enabled":
            if not inited:
                steps.extend([SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
                inited = True
            steps.extend([SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = True
            if irq_mask:
                _ensure_irq(irq_mask)
            continue
        if enabled and c_life in ("disabling", "inited"):
            if active_op is not None:
                _complete_active(is_err=False)
            steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            enabled = False
            continue

        # Explicit IRQ enable/disable transitions while idle (bitmask portable in mock mode or explicit --irq-mask)
        if is_mock or irq_mask != 0:
            c_irq_bits = (
                (FLASH_IRQ_ERASE if bool(cur.get("irqErase", False)) else 0)
                | (FLASH_IRQ_WRITE if bool(cur.get("irqWrite", False)) else 0)
                | (FLASH_IRQ_READ if bool(cur.get("irqRead", False)) else 0)
                | (FLASH_IRQ_ERR if bool(cur.get("irqErr", False)) else 0)
            )
            if inited and active_op is None and c_irq_bits != cur_irq_bits:
                to_en = c_irq_bits & ~cur_irq_bits
                to_dis = cur_irq_bits & ~c_irq_bits
                if to_en:
                    steps.append(SpecStep("IRQ_ENABLE", 0, to_en))
                if to_dis:
                    steps.append(SpecStep("IRQ_DISABLE", 0, to_dis))
                cur_irq_bits = c_irq_bits

        # Operation start: non-active -> active
        if p_os != "active" and c_os == "active" and enabled and active_op is None:
            if c_op_type == "erase":
                if _emit_erase_sector(c_cur_sec):
                    active_op = ("erase", c_cur_sec, c_end_sec, 0, FLASH_IRQ_ERASE)
            elif c_op_type == "write":
                is_multi = (c_end_sec - c_cur_sec) > 1
                if _emit_write_sector(c_cur_sec, cross_sec=is_multi):
                    active_op = ("write", c_cur_sec, c_end_sec, 0, FLASH_IRQ_WRITE)
            elif c_op_type == "read":
                exp_len = _emit_read_sector(c_cur_sec)
                active_op = ("read", c_cur_sec, c_end_sec, exp_len, FLASH_IRQ_READ)
            continue

        # Multi-sector step continuation while active
        if p_os == "active" and c_os == "active" and active_op is not None and c_cur_sec > p_cur_sec:
            op_type, _prev_s, end_s, exp_data_len, cpl_mask = active_op
            if not is_mock and c_cur_sec < end_s:
                _complete_active(is_err=False)
                if op_type == "erase":
                    if _emit_erase_sector(c_cur_sec):
                        active_op = ("erase", c_cur_sec, end_s, 0, FLASH_IRQ_ERASE)
                elif op_type == "write":
                    if _emit_write_sector(c_cur_sec, cross_sec=False):
                        active_op = ("write", c_cur_sec, end_s, 0, FLASH_IRQ_WRITE)
                elif op_type == "read":
                    new_exp = _emit_read_sector(c_cur_sec)
                    active_op = ("read", c_cur_sec, end_s, new_exp, FLASH_IRQ_READ)
            continue

        # Operation completion / error
        if p_os == "active" and c_os != "active" and active_op is not None:
            _complete_active(is_err=(c_os == "done_err"))
            continue

        # Negative precondition rejection from hardened Quint spec (OOB / unaligned / write-without-erase)
        if not bool(prev.get("lastReject", False)) and bool(cur.get("lastReject", False)) and enabled and active_op is None:
            _emit_negative_check()
            continue

    if active_op is not None:
        _complete_active(is_err=False)
    if enabled:
        steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
    if inited:
        steps.append(SpecStep("FINI", 0, 0))
    if not steps:
        steps = [
            SpecStep("INIT", 0, 0),
            SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0),
            SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("DISABLE", 0, 0),
            SpecStep("FINI", 0, 0),
        ]
    return steps


def translate_dual_spi_link_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 0,
    allow_unaligned: bool = True,
) -> List[Tuple[List[SpecStep], List[SpecStep]]]:
    """Split a Quint `spi_master_slave_link.qnt` ITF trace into synchronized `(master_steps, slave_steps)` pairs."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    pairs: List[Tuple[List[SpecStep], List[SpecStep]]] = []

    for _txn_id, txn_states in _group_states_by_txn(states):
        m_started = any(bool(s.get("mActive")) or itf_int(s.get("mCount", 0)) > 0 or s.get("lastOp") == "master_start_xfer"
                        for s in txn_states)
        s_armed = any(bool(s.get("sReady")) or bool(s.get("sActive")) or itf_int(s.get("sCount", 0)) > 0
                      or s.get("lastOp") == "slave_arm" for s in txn_states)
        if not m_started and not s_armed:
            continue

        last = txn_states[-1]
        m_out = str(last.get("mOutcome", "none"))
        s_out = str(last.get("sOutcome", "none"))
        m_cnt_sym = max((itf_int(s.get("mCount", 0)) for s in txn_states), default=0)
        s_cnt_sym = max((itf_int(s.get("sCount", 0)) for s in txn_states), default=0)

        both_cpl = (m_out == "cpl" and s_out == "cpl")
        same_len = (m_started and s_armed and (both_cpl or m_cnt_sym == s_cnt_sym))
        m_len = _pick_concrete_len(max(1, m_cnt_sym), rng, max_len=65) if m_started else 0
        s_len = m_len if same_len else (_pick_concrete_len(max(1, s_cnt_sym), rng, max_len=65) if s_armed else 0)
        off = rng.randint(0, 3) if (allow_unaligned and both_cpl) else 0
        wait_ms = 500 if is_mock else 0

        m_steps: List[SpecStep] = [
            SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("IRQ_ENABLE", 0, irq_mask),
        ]
        if m_started:
            if off:
                m_steps.append(SpecStep("CUSTOM", 6, off))
            m_steps.extend([
                SpecStep("CUSTOM", 3, 0),
                SpecStep("START_XFER", m_len, 0),
                SpecStep("EXPECT_ERR", 0, 0),
            ])
            if m_out in ("cpl", "underrun"):
                if is_mock:
                    m_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
                m_steps.extend([
                    SpecStep("WAIT_CB", wait_ms, irq_mask),
                    SpecStep("CUSTOM", 4, 0),
                    SpecStep("EXPECT_TX_CNT", m_len, 0),
                ])
                if both_cpl:
                    m_steps.append(SpecStep("EXPECT_DATA", m_len, 0))
                m_steps.append(SpecStep("EXPECT_BUSY", 0, 0))
            else:
                m_steps.extend([
                    SpecStep("CANCEL", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CUSTOM", 4, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            if off:
                m_steps.append(SpecStep("CUSTOM", 6, 0))
        if s_armed and s_out != "cpl" and not is_mock:
            m_steps.append(SpecStep("SIGNAL_PEER", 0, 5))
        m_steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0)])

        s_steps: List[SpecStep] = [
            SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("IRQ_ENABLE", 0, irq_mask),
        ]
        if s_armed:
            if off:
                s_steps.append(SpecStep("CUSTOM", 6, off))
            s_steps.extend([
                SpecStep("START_XFER", s_len, 0),
                SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("CUSTOM", 2, 0),
            ])
            if s_out == "cpl":
                if is_mock:
                    s_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
                s_steps.extend([
                    SpecStep("WAIT_CB", wait_ms, irq_mask),
                    SpecStep("EXPECT_TX_CNT", s_len, 0),
                ])
                if both_cpl:
                    s_steps.append(SpecStep("EXPECT_DATA", s_len, 0))
                s_steps.append(SpecStep("EXPECT_BUSY", 0, 0))
            else:
                if not is_mock:
                    s_steps.append(SpecStep("WAIT_PEER", 0, 2000))
                s_steps.extend([
                    SpecStep("CANCEL", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            if off:
                s_steps.append(SpecStep("CUSTOM", 6, 0))
        s_steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0)])

        pairs.append((m_steps[:max_steps], s_steps[:max_steps]))

    if not pairs:
        idle = [
            SpecStep("INIT", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0),
        ]
        pairs.append((list(idle), list(idle)))
    return pairs


def translate_dual_i2c_link_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 0,
    allow_unaligned: bool = True,
) -> List[Tuple[List[SpecStep], List[SpecStep]]]:
    """Split a Quint `i2c_master_slave_link.qnt` ITF trace into synchronized `(master_steps, slave_steps)` pairs."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    pairs: List[Tuple[List[SpecStep], List[SpecStep]]] = []

    for _txn_id, txn_states in _group_states_by_txn(states):
        m_started = any(bool(s.get("mActive")) or str(s.get("mOutcome", "none")) != "none" for s in txn_states)
        if not m_started:
            continue

        last = txn_states[-1]
        m_out = str(last.get("mOutcome", "none"))
        m_comb = any(bool(s.get("mIsCombined")) for s in txn_states)
        m_tx_req = max((itf_int(s.get("mTxReq", 0)) for s in txn_states), default=0)
        m_rx_req = max((itf_int(s.get("mRxReq", 0)) for s in txn_states), default=0)

        tx_len = _pick_concrete_len(max(1, m_tx_req), rng, max_len=65, choices=I2C_BOUNDARY_LENGTHS)
        rx_len = _pick_concrete_len(max(1, m_rx_req), rng, max_len=65, choices=I2C_BOUNDARY_LENGTHS)
        if is_mock and m_comb and rx_len > tx_len:
            tx_len = rx_len

        m_addr = 0x43 if m_out == "addr_nack" else 0x42
        m_steps: List[SpecStep] = [
            SpecStep("CUSTOM", 5, m_addr),
            SpecStep("INIT", 0, 100000), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("IRQ_ENABLE", 0, irq_mask),
        ]
        s_steps: List[SpecStep] = [
            SpecStep("CUSTOM", 5, 0x42),
            SpecStep("INIT", 0, 100000), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("IRQ_ENABLE", 0, irq_mask),
        ]

        if m_out == "addr_nack":
            m_steps.extend([SpecStep("START_XFER", 0, 0), SpecStep("EXPECT_ERR", 0, 0)])
            if is_mock:
                m_steps.append(SpecStep("INJECT_ERR_EVENT", 2, 0))
            m_steps.extend([
                SpecStep("WAIT_CB", 1000, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
                SpecStep("CUSTOM", 6, 1),
                SpecStep("EXPECT_ERR", 0, 0),
            ])
            if not is_mock:
                m_steps.append(SpecStep("SIGNAL_PEER", 0, 5))
            s_steps.append(SpecStep("CUSTOM", 2, 0))
            if not is_mock:
                s_steps.append(SpecStep("WAIT_PEER", 0, 2500))
        elif m_comb and m_out == "cpl":
            m_steps.extend([SpecStep("START_XFER", tx_len, 4), SpecStep("EXPECT_ERR", 0, 0)])
            if is_mock:
                m_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            m_steps.extend([
                SpecStep("WAIT_CB", 1000, 0),
                SpecStep("CUSTOM", 4, 1), SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("EXPECT_TX_CNT", tx_len, 0),
                SpecStep("START_XFER", rx_len, 5), SpecStep("EXPECT_ERR", 0, 0),
            ])
            if is_mock:
                m_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            m_steps.extend([
                SpecStep("WAIT_CB", 1000, 0),
                SpecStep("CUSTOM", 4, 1), SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("EXPECT_DATA", rx_len, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
            ])
            if not is_mock:
                m_steps.append(SpecStep("SIGNAL_PEER", 0, 5))

            s_steps.extend([
                SpecStep("CUSTOM", 3, tx_len), SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("START_XFER", rx_len, 3), SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("CUSTOM", 2, 0),
            ])
            if not is_mock:
                s_steps.append(SpecStep("WAIT_PEER", 0, 2500))
            else:
                s_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            s_steps.append(SpecStep("WAIT_CB", 1000, 0))
            if not is_mock:
                s_steps.extend([
                    SpecStep("CUSTOM", 4, 2), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CUSTOM", 8, tx_len), SpecStep("EXPECT_ERR", 0, 0),
                ])
        elif m_out == "cpl":
            m_steps.extend([SpecStep("START_XFER", tx_len, 0), SpecStep("EXPECT_ERR", 0, 0)])
            if is_mock:
                m_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            m_steps.extend([
                SpecStep("WAIT_CB", 1000, 0),
                SpecStep("CUSTOM", 4, 1), SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("EXPECT_TX_CNT", tx_len, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
            ])
            s_steps.extend([
                SpecStep("START_XFER", tx_len, 2), SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("CUSTOM", 2, 0),
            ])
            if is_mock:
                s_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            s_steps.append(SpecStep("WAIT_CB", 2000, 0))
            if not is_mock:
                s_steps.extend([
                    SpecStep("CUSTOM", 4, 2), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_DATA", tx_len, 0),
                ])
        else:
            # data_nack, timeout, or mid-txn stop
            m_steps.extend([SpecStep("START_XFER", tx_len, 0), SpecStep("EXPECT_ERR", 0, 0)])
            if is_mock:
                if m_out in ("data_nack", "timeout"):
                    m_steps.append(SpecStep("INJECT_ERR_EVENT", 2, 0))
                else:
                    m_steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
            m_steps.extend([SpecStep("WAIT_CB", 1000, 0), SpecStep("EXPECT_BUSY", 0, 0)])
            if not is_mock:
                m_steps.append(SpecStep("SIGNAL_PEER", 0, 5))
            s_steps.append(SpecStep("CUSTOM", 2, 0))
            if not is_mock:
                s_steps.append(SpecStep("WAIT_PEER", 0, 2500))

        m_steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0)])
        s_steps.extend([SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0)])
        pairs.append((m_steps[:max_steps], s_steps[:max_steps]))

    if not pairs:
        idle = [
            SpecStep("CUSTOM", 5, 0x42),
            SpecStep("INIT", 0, 100000), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0),
        ]
        pairs.append((list(idle), list(idle)))
    return pairs


def translate_dual_usart_link_itf(
    itf_data: Dict[str, Any],
    *,
    seed: int = 1,
    is_mock: bool = True,
    max_steps: int = 110,
    irq_mask: int = 0,
    allow_unaligned: bool = True,
) -> List[Tuple[List[SpecStep], List[SpecStep]]]:
    """Split a Quint `usart_duplex_link.qnt` ITF trace into synchronized `(node_a_steps, node_b_steps)` pairs."""
    rng = random.Random(seed)
    states = [norm_state(s) for s in itf_data.get("states", [])]
    pairs: List[Tuple[List[SpecStep], List[SpecStep]]] = []

    def _build_node(tx_len: int, rx_len: int, is_initiator: bool, has_break: bool) -> List[SpecStep]:
        st: List[SpecStep] = [
            SpecStep("INIT", 0, 115200), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("IRQ_ENABLE", 0, irq_mask),
        ]
        if not is_mock:
            if has_break:
                if is_initiator:
                    st.extend([
                        SpecStep("SIGNAL_PEER", 0, 5),
                        SpecStep("CUSTOM", 3, 0), SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("CUSTOM", 7, 20), SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("DELAY_MS", 15, 0),
                    ])
                else:
                    st.extend([
                        SpecStep("WAIT_PEER", 0, 2500),
                        SpecStep("CUSTOM", 8, 2000), SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("CUSTOM", 5, 2), SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("DELAY_MS", 15, 0),
                    ])
            st.append(SpecStep("CUSTOM", 4, 0))
            if rx_len > 0:
                st.extend([SpecStep("CUSTOM", 1, rx_len), SpecStep("EXPECT_ERR", 0, 0)])
            if is_initiator:
                if not has_break:
                    st.extend([SpecStep("SIGNAL_PEER", 0, 5), SpecStep("WAIT_PEER", 0, 2500)])
                else:
                    st.append(SpecStep("WAIT_PEER", 0, 2500))
            else:
                if not has_break:
                    st.extend([SpecStep("WAIT_PEER", 0, 2500), SpecStep("DELAY_MS", 10, 0)])
                st.append(SpecStep("SIGNAL_PEER", 0, 5))

            if tx_len > 0 and rx_len > 0:
                st.extend([
                    SpecStep("START_XFER", tx_len, 2), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CUSTOM", 9, 2000), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CUSTOM", 7, 20), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CUSTOM", 5, 1), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_TX_CNT", tx_len, 0),
                    SpecStep("CUSTOM", 6, rx_len), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            elif tx_len > 0:
                st.extend([
                    SpecStep("START_XFER", tx_len, 0), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("WAIT_CB", 2000, 0),
                    SpecStep("CUSTOM", 7, 20), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_TX_CNT", tx_len, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            elif rx_len > 0:
                st.extend([
                    SpecStep("WAIT_CB", 2000, 0),
                    SpecStep("CUSTOM", 6, rx_len), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
        else:
            st.append(SpecStep("CUSTOM", 4, 0))
            if tx_len > 0 and rx_len > 0:
                st.extend([
                    SpecStep("CUSTOM", 1, rx_len), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("START_XFER", tx_len, 2), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_CPL_EVENT", 1, 0),
                    SpecStep("WAIT_CB", 500, 0),
                    SpecStep("EXPECT_TX_CNT", tx_len, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            elif tx_len > 0:
                st.extend([
                    SpecStep("START_XFER", tx_len, 0), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_CPL_EVENT", 1, 0),
                    SpecStep("WAIT_CB", 500, 0),
                    SpecStep("EXPECT_TX_CNT", tx_len, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            elif rx_len > 0:
                st.extend([
                    SpecStep("START_XFER", rx_len, 1), SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_CPL_EVENT", 1, 0),
                    SpecStep("WAIT_CB", 500, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            elif has_break and is_initiator:
                st.extend([SpecStep("CUSTOM", 3, 0), SpecStep("EXPECT_ERR", 0, 0)])
        st.extend([SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0)])
        return st[:max_steps]

    for _txn_id, txn_states in _group_states_by_txn(states):
        a_tx_sym = max((itf_int(s.get("aTxCount", 0)) for s in txn_states), default=0)
        b_tx_sym = max((itf_int(s.get("bTxCount", 0)) for s in txn_states), default=0)
        a_rx_sym = max((itf_int(s.get("aRxReqCount", 0)) for s in txn_states), default=0)
        b_rx_sym = max((itf_int(s.get("bRxReqCount", 0)) for s in txn_states), default=0)
        has_break = any(
            itf_int(s.get("dirABBreakPending", 0)) > 0
            or bool(s.get("bIrqBreak", False))
            or s.get("lastOp") == "a_send_break"
            for s in txn_states
        )
        if a_tx_sym == 0 and b_tx_sym == 0 and a_rx_sym == 0 and b_rx_sym == 0 and not has_break:
            continue

        ab_len = _pick_concrete_len(max(1, a_tx_sym, b_rx_sym), rng, max_len=65) if (a_tx_sym > 0 or b_rx_sym > 0) else 0
        ba_len = _pick_concrete_len(max(1, b_tx_sym, a_rx_sym), rng, max_len=65) if (b_tx_sym > 0 or a_rx_sym > 0) else 0
        a_tx_len = ab_len if a_tx_sym > 0 else 0
        b_rx_len = ab_len if b_rx_sym > 0 else 0
        b_tx_len = ba_len if b_tx_sym > 0 else 0
        a_rx_len = ba_len if a_rx_sym > 0 else 0

        a_steps = _build_node(a_tx_len, a_rx_len, True, has_break)
        b_steps = _build_node(b_tx_len, b_rx_len, False, has_break)
        pairs.append((a_steps, b_steps))

    if not pairs:
        idle = [
            SpecStep("INIT", 0, 115200), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("ENABLE", 0, 0), SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0),
        ]
        pairs.append((list(idle), list(idle)))
    return pairs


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


def _canonical_i2c_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"life": "uninit", "reqState": "none", "reqRead": False, "reqCount": 0, "transferred": 0, "lastEvent": "none"},
            {"life": "inited", "reqState": "none", "reqRead": False, "reqCount": 0, "transferred": 0, "lastEvent": "none"},
            {"life": "enabled", "reqState": "none", "reqRead": False, "reqCount": 0, "transferred": 0, "lastEvent": "none"},
            {"life": "enabled", "reqState": "active", "reqRead": False, "reqCount": 2, "transferred": 0, "lastEvent": "none"},
            {"life": "enabled", "reqState": "done_cpl", "reqRead": False, "reqCount": 2, "transferred": 2, "lastEvent": "cpl"},
            {"life": "enabled", "reqState": "active", "reqRead": True, "reqCount": 1, "transferred": 0, "lastEvent": "none"},
            {"life": "enabled", "reqState": "done_cpl", "reqRead": True, "reqCount": 1, "transferred": 1, "lastEvent": "cpl"},
            {"life": "enabled", "reqState": "active", "reqRead": False, "reqCount": 1, "transferred": 0, "lastEvent": "none"},
            {"life": "enabled", "reqState": "done_err", "reqRead": False, "reqCount": 1, "transferred": 0, "lastEvent": "addr_nack"},
            {"life": "disabling", "reqState": "aborted", "reqRead": False, "reqCount": 0, "transferred": 0, "lastEvent": "none"},
            {"life": "inited", "reqState": "aborted", "reqRead": False, "reqCount": 0, "transferred": 0, "lastEvent": "none"},
            {"life": "uninit", "reqState": "none", "reqRead": False, "reqCount": 0, "transferred": 0, "lastEvent": "none"},
        ]
    }


def _canonical_flash_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"life": "uninit", "sec0": "written", "sec1": "written", "opState": "idle", "opType": "none", "opCurSec": 0, "opEndSec": 0, "irqErase": False, "irqWrite": False, "irqRead": False, "irqErr": False, "lastReject": False},
            {"life": "inited", "sec0": "written", "sec1": "written", "opState": "idle", "opType": "none", "opCurSec": 0, "opEndSec": 0, "irqErase": False, "irqWrite": False, "irqRead": False, "irqErr": False, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "idle", "opType": "none", "opCurSec": 0, "opEndSec": 0, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "idle", "opType": "none", "opCurSec": 0, "opEndSec": 0, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": True},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "active", "opType": "erase", "opCurSec": 0, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "erased", "sec1": "written", "opState": "done_cpl", "opType": "erase", "opCurSec": 1, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "erased", "sec1": "written", "opState": "active", "opType": "write", "opCurSec": 0, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "done_cpl", "opType": "write", "opCurSec": 1, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "active", "opType": "read", "opCurSec": 0, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "done_cpl", "opType": "read", "opCurSec": 1, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "done_cpl", "opType": "read", "opCurSec": 1, "opEndSec": 1, "irqErase": False, "irqWrite": False, "irqRead": False, "irqErr": False, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "done_cpl", "opType": "read", "opCurSec": 1, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "enabled", "sec0": "written", "sec1": "written", "opState": "done_cpl", "opType": "read", "opCurSec": 1, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": True},
            {"life": "inited", "sec0": "written", "sec1": "written", "opState": "done_cpl", "opType": "read", "opCurSec": 1, "opEndSec": 1, "irqErase": True, "irqWrite": True, "irqRead": True, "irqErr": True, "lastReject": False},
            {"life": "uninit", "sec0": "written", "sec1": "written", "opState": "idle", "opType": "none", "opCurSec": 0, "opEndSec": 0, "irqErase": False, "irqWrite": False, "irqRead": False, "irqErr": False, "lastReject": False},
        ]
    }


def _canonical_dual_spi_link_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"txnId": 1, "lastOp": "init", "mEnabled": False, "sEnabled": False, "mActive": False, "sReady": False, "sActive": False, "mCount": 0, "sCount": 0, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 1, "lastOp": "enable", "mEnabled": True, "sEnabled": True, "mActive": False, "sReady": False, "sActive": False, "mCount": 0, "sCount": 0, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 1, "lastOp": "slave_arm", "mEnabled": True, "sEnabled": True, "mActive": False, "sReady": True, "sActive": True, "mCount": 0, "sCount": 2, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 1, "lastOp": "master_start_xfer", "mEnabled": True, "sEnabled": True, "mActive": True, "sReady": True, "sActive": True, "mCount": 2, "sCount": 2, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 1, "lastOp": "slave_cs_end", "mEnabled": True, "sEnabled": True, "mActive": False, "sReady": False, "sActive": False, "mCount": 2, "sCount": 2, "mOutcome": "cpl", "sOutcome": "cpl"},
            {"txnId": 2, "lastOp": "next_txn", "mEnabled": True, "sEnabled": True, "mActive": False, "sReady": False, "sActive": False, "mCount": 0, "sCount": 0, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 2, "lastOp": "slave_arm", "mEnabled": True, "sEnabled": True, "mActive": False, "sReady": True, "sActive": True, "mCount": 0, "sCount": 2, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 2, "lastOp": "master_start_xfer", "mEnabled": True, "sEnabled": True, "mActive": True, "sReady": True, "sActive": True, "mCount": 2, "sCount": 2, "mOutcome": "none", "sOutcome": "none"},
            {"txnId": 2, "lastOp": "slave_short_end", "mEnabled": True, "sEnabled": True, "mActive": False, "sReady": False, "sActive": False, "mCount": 2, "sCount": 2, "mOutcome": "short", "sOutcome": "short"},
        ]
    }


def _canonical_dual_i2c_link_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"txnId": 1, "lastOp": "init", "wireState": "idle", "mActive": False, "mIsCombined": False, "mTxReq": 0, "mRxReq": 0, "mOutcome": "none"},
            {"txnId": 1, "lastOp": "master_write", "wireState": "pending", "mActive": True, "mIsCombined": False, "mTxReq": 2, "mRxReq": 0, "mOutcome": "none"},
            {"txnId": 1, "lastOp": "master_cpl", "wireState": "idle", "mActive": False, "mIsCombined": False, "mTxReq": 2, "mRxReq": 0, "mOutcome": "cpl"},
            {"txnId": 2, "lastOp": "next_txn", "wireState": "idle", "mActive": False, "mIsCombined": False, "mTxReq": 0, "mRxReq": 0, "mOutcome": "none"},
            {"txnId": 2, "lastOp": "master_combined", "wireState": "pending", "mActive": True, "mIsCombined": True, "mTxReq": 1, "mRxReq": 2, "mOutcome": "none"},
            {"txnId": 2, "lastOp": "master_cpl", "wireState": "idle", "mActive": False, "mIsCombined": True, "mTxReq": 1, "mRxReq": 2, "mOutcome": "cpl"},
            {"txnId": 3, "lastOp": "next_txn", "wireState": "idle", "mActive": False, "mIsCombined": False, "mTxReq": 0, "mRxReq": 0, "mOutcome": "none"},
            {"txnId": 3, "lastOp": "master_write_addr_nack", "wireState": "idle", "mActive": False, "mIsCombined": False, "mTxReq": 1, "mRxReq": 0, "mOutcome": "addr_nack"},
        ]
    }


def _canonical_dual_usart_link_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"txnId": 1, "lastOp": "init", "aTxCount": 0, "bTxCount": 0, "aRxReqCount": 0, "bRxReqCount": 0, "dirABBreakPending": 0, "bIrqBreak": False},
            {"txnId": 1, "lastOp": "enable", "aTxCount": 0, "bTxCount": 0, "aRxReqCount": 0, "bRxReqCount": 0, "dirABBreakPending": 0, "bIrqBreak": False},
            {"txnId": 1, "lastOp": "a_start_tx", "aTxCount": 1, "bTxCount": 1, "aRxReqCount": 1, "bRxReqCount": 1, "dirABBreakPending": 0, "bIrqBreak": False},
            {"txnId": 2, "lastOp": "next_txn", "aTxCount": 0, "bTxCount": 0, "aRxReqCount": 0, "bRxReqCount": 0, "dirABBreakPending": 0, "bIrqBreak": False},
            {"txnId": 2, "lastOp": "a_send_break", "aTxCount": 1, "bTxCount": 1, "aRxReqCount": 1, "bRxReqCount": 1, "dirABBreakPending": 1, "bIrqBreak": True},
        ]
    }


def run_self_test(binary_path: Optional[str]) -> int:
    vsf_root = _SCRIPT_DIR.parents[2]
    has_quint = shutil.which("quint") is not None

    # Verify --real-hw USART shift-register drain guard: CUSTOM:7:20 right before EXPECT_BUSY(0) after WAIT_CB / CANCEL
    usart_real_steps = translate_usart_itf(_canonical_usart_itf_fixture(), seed=101, is_mock=False)
    busy_indices = [idx for idx, st in enumerate(usart_real_steps) if st == SpecStep("EXPECT_BUSY", 0, 0)]
    assert len(busy_indices) >= 2, f"expected >=2 EXPECT_BUSY steps in USART real-hw trace: {usart_real_steps}"
    for b_idx in busy_indices:
        assert b_idx > 0 and usart_real_steps[b_idx - 1] == SpecStep("CUSTOM", 7, 20), (
            f"missing CUSTOM:7:20 before EXPECT_BUSY at idx={b_idx}: {usart_real_steps}"
        )
    print("  OK: USART --real-hw emits CUSTOM:7:20 shift-register drain before EXPECT_BUSY(0)")

    specs = [
        ("spi", "spi0", vsf_root / "test/spec/quint/hal/spi/spi_contract.qnt", "spi_contract", translate_spi_itf, _canonical_spi_itf_fixture),
        ("usart", "usart0", vsf_root / "test/spec/quint/hal/usart/usart_contract.qnt", "usart_contract", translate_usart_itf, _canonical_usart_itf_fixture),
        ("dma", "dma0", vsf_root / "test/spec/quint/hal/dma/dma_contract.qnt", "dma_contract", translate_dma_itf, _canonical_dma_itf_fixture),
        ("i2c", "i2c0", vsf_root / "test/spec/quint/hal/i2c/i2c_master_contract.qnt", "i2c_master_contract", translate_i2c_itf, _canonical_i2c_itf_fixture),
        ("flash", "flash0", vsf_root / "test/spec/quint/hal/flash/flash_contract.qnt", "flash_contract", translate_flash_itf, _canonical_flash_itf_fixture),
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

        if binary_path:
            ok, out = run_vt_seq_on_binary(binary_path, all_cmds)
            if not ok:
                raise AssertionError(f"Quint ITF -> vt seq replay failed for {domain}:\n{out}")
            cov = parse_cov_bitmap(out).bit_count()
        else:
            cov = 0
        total_edges += cov
        print(f"  OK: {domain} ITF->vt_seq replay PASS (fixture=1, live_quint={live_cnt}, cov_edges={cov})")

    dual_specs = [
        ("spi", "spi0", vsf_root / "test/spec/quint/hal/spi/spi_master_slave_link.qnt", "spi_master_slave_link", translate_dual_spi_link_itf, _canonical_dual_spi_link_itf_fixture),
        ("i2c", "i2c0", vsf_root / "test/spec/quint/hal/i2c/i2c_master_slave_link.qnt", "i2c_master_slave_link", translate_dual_i2c_link_itf, _canonical_dual_i2c_link_itf_fixture),
        ("usart", "usart0", vsf_root / "test/spec/quint/hal/usart/usart_duplex_link.qnt", "usart_duplex_link", translate_dual_usart_link_itf, _canonical_dual_usart_link_itf_fixture),
    ]
    for domain, inst, qnt_path, main_mod, splitter, fixture_fn in dual_specs:
        all_cmds = []
        fix_pairs = splitter(fixture_fn(), seed=101, is_mock=True)
        assert len(fix_pairs) >= 1, f"{main_mod} fixture produced no pairs"
        real_pairs = splitter(fixture_fn(), seed=101, is_mock=False)
        assert len(real_pairs) >= 1
        for m_st, s_st in fix_pairs:
            all_cmds.extend(format_vt_seq_commands(domain, inst, m_st, kv_args=("role=master",)))
            all_cmds.extend(format_vt_seq_commands(domain, inst, s_st, kv_args=("role=slave",)))
        total_traces += 1

        live_cnt = 0
        pair_cnt = len(fix_pairs)
        if has_quint and qnt_path.exists():
            for s in (42, 1337, 2026):
                itf_data = generate_live_quint_itf(qnt_path, main_mod, seed=s, max_steps=24)
                pairs = splitter(itf_data, seed=s, is_mock=True)
                assert len(pairs) >= 1, f"{main_mod} live seed={s} produced no pairs"
                for m_st, s_st in pairs:
                    all_cmds.extend(format_vt_seq_commands(domain, inst, m_st, kv_args=("role=master",)))
                    all_cmds.extend(format_vt_seq_commands(domain, inst, s_st, kv_args=("role=slave",)))
                pair_cnt += len(pairs)
                live_cnt += 1
                total_traces += 1

        if binary_path:
            ok, out = run_vt_seq_on_binary(binary_path, all_cmds)
            if not ok:
                raise AssertionError(f"Dual-board Quint ITF -> vt seq replay failed for {main_mod}:\n{out}")
            cov = parse_cov_bitmap(out).bit_count()
        else:
            cov = 0
        total_edges += cov
        print(f"  OK: {main_mod} dual-link split+replay PASS (fixture=1, live_quint={live_cnt}, pairs={pair_cnt}, cov_edges={cov})")

    print(f"[itf-replay] ALL PASSED (traces={total_traces}, live_quint={'yes' if has_quint else 'fallback'}, total_cov_edges={total_edges})")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Quint ITF Trace -> vt seq Live Replay Driver")
    ap.add_argument("--self-test", action="store_true", help="Replay SPI/USART/DMA/I2C & dual-link ITF traces against --bin")
    ap.add_argument("--bin", default=None, help="Path to test_hal_spec_all binary")
    ap.add_argument("--cmd-bridge", default=None, help="Shell command bridging stdin/stdout to real hardware vt shell")
    ap.add_argument("--domain", choices=("spi", "usart", "dma", "i2c", "flash", "spi_link", "i2c_link", "usart_link"), default="spi")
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

    translators = {
        "spi": translate_spi_itf,
        "usart": translate_usart_itf,
        "dma": translate_dma_itf,
        "i2c": translate_i2c_itf,
        "flash": translate_flash_itf,
    }
    dual_translators = {
        "spi_link": ("spi", translate_dual_spi_link_itf),
        "i2c_link": ("i2c", translate_dual_i2c_link_itf),
        "usart_link": ("usart", translate_dual_usart_link_itf),
    }
    default_mains = {
        "spi": "spi_contract",
        "usart": "usart_contract",
        "dma": "dma_contract",
        "i2c": "i2c_master_contract",
        "flash": "flash_contract",
        "spi_link": "spi_master_slave_link",
        "i2c_link": "i2c_master_slave_link",
        "usart_link": "usart_duplex_link",
    }
    is_mock = (not args.real_hw) and (args.cmd_bridge is None)
    if args.irq_mask is not None:
        irq_mask = args.irq_mask
    elif args.domain == "flash" and is_mock:
        irq_mask = 7
    elif is_mock and args.domain == "spi":
        irq_mask = 1
    else:
        irq_mask = 0
    allow_unaligned = not args.no_unaligned
    cmds: List[str] = []

    def _append_trace(itf_data: Dict[str, Any], seed_val: int) -> None:
        if args.domain in dual_translators:
            target_domain, splitter = dual_translators[args.domain]
            for m_st, s_st in splitter(
                itf_data, seed=seed_val, is_mock=is_mock, irq_mask=irq_mask, allow_unaligned=allow_unaligned
            ):
                cmds.extend(format_vt_seq_commands(target_domain, args.inst, m_st, kv_args=("role=master",)))
                cmds.extend(format_vt_seq_commands(target_domain, args.inst, s_st, kv_args=("role=slave",)))
        else:
            translator = translators[args.domain]
            st = translator(itf_data, seed=seed_val, is_mock=is_mock, irq_mask=irq_mask, allow_unaligned=allow_unaligned)
            cmds.extend(format_vt_seq_commands(args.domain, args.inst, st))

    if args.itf:
        itf_data = json.loads(Path(args.itf).read_text(encoding="utf-8"))
        _append_trace(itf_data, 42)
    elif args.quint_spec:
        main_mod = args.main or default_mains[args.domain]
        quint_max_steps = 40 if args.domain == "flash" else 20
        for i in range(args.seeds):
            itf_data = generate_live_quint_itf(Path(args.quint_spec), main_mod, seed=100 + i, max_steps=quint_max_steps)
            _append_trace(itf_data, 100 + i)
    else:
        print("ERROR: provide --itf, --quint-spec, or --self-test", file=sys.stderr)
        return 2

    if args.emit_only or (not args.bin and not args.cmd_bridge):
        print("\n".join(cmds))
        return 0

    if args.cmd_bridge:
        ok, out = run_vt_seq_on_cmd(shlex.split(args.cmd_bridge), cmds, timeout_s=120.0)
    else:
        ok, out = run_vt_seq_on_binary(args.bin, cmds)
    if not ok:
        print(f"FAIL: ITF replay failed for {args.domain}/{args.inst}:\n{out}", file=sys.stderr)
        return 1
    print(f"PASS: ITF replay succeeded for {args.domain}/{args.inst} (cov_edges={parse_cov_bitmap(out).bit_count()})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
