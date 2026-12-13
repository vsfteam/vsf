#!/usr/bin/env python3
"""
Host-driven Quint-style Parameter Equivalence-Class, Pairwise (t=2), and
Seeded Random-Walk Searcher + Delta-Shrinker over the `vt seq` protocol.

Solves the 3-dimensional HAL testing problem without hardcoding chip-specific
magic lengths:
  1. Capability-derived equivalence boundaries: from (align, fifo, burst, max),
     automatically generates {1, A+-1, F+-1, 2F+-1, B+-1, M-1, M}.
  2. Pairwise (t=2) covering array over (mode, buf_offset, len_class, pattern).
  3. Seeded random-walk `vt seq` scripts with exact CRC16-CCITT wire encoding
     matching `vsf_spec_seq_calc_payload_crc16()` (wire version 2).
  4. Automatic delta-shrinking to minimal 1-transfer reproducer on failure.

Usage:
  python vsf_param_fuzzer.py --self-test --bin <path/to/test_hal_spec_all>
  python vsf_param_fuzzer.py --domain spi --inst spi0 --seed 42 --iters 20 --bin <binary>
"""

import argparse
import itertools
import random
import re
import struct
import subprocess
import sys
from dataclasses import dataclass
from typing import Callable, Dict, List, Optional, Sequence, Tuple

VSF_SPEC_SEQ_CRC_INIT = 0xFFFF
VSF_SPEC_SEQ_CRC_POLY = 0x1021
VSF_SPEC_SEQ_WIRE_VERSION = 2
VSF_SPEC_SEQ_MAX_STEPS = 128

OP_MAP: Dict[str, int] = {
    "INIT": 0,
    "FINI": 1,
    "ENABLE": 2,
    "DISABLE": 3,
    "DISABLE_ONCE": 4,
    "IRQ_ENABLE": 5,
    "IRQ_DISABLE": 6,
    "CAP_CHECK": 7,
    "START_XFER": 8,
    "CANCEL": 9,
    "EXPECT_CPL_EVENT": 10,
    "INJECT_ERR_EVENT": 11,
    "WAIT_CB": 12,
    "DELAY_MS": 13,
    "EXPECT_BUSY": 14,
    "EXPECT_CB_CNT": 15,
    "EXPECT_ERR": 16,
    "EXPECT_DATA": 17,
    "EXPECT_TX_CNT": 18,
    "CUSTOM": 19,
    "SET_PATTERN": 20,
    "FLASH_ERASE_SECTOR": 21,
    "FLASH_WRITE": 22,
    "FLASH_READ": 23,
    "SET_SEED": 24,
    "RAND_RANGE": 25,
    "LOOP_BEGIN": 26,
    "LOOP_END": 27,
    "SIGNAL_PEER": 28,
    "WAIT_PEER": 29,
}


@dataclass(frozen=True)
class SpecStep:
    op_name: str
    arg0: int = 0
    arg1: int = 0
    flags: int = 0

    def to_wire(self) -> bytes:
        op_code = OP_MAP[self.op_name]
        return struct.pack(
            "<BBHI",
            op_code,
            int(self.flags) & 0xFF,
            int(self.arg0) & 0xFFFF,
            int(self.arg1) & 0xFFFFFFFF,
        )

    def to_token(self) -> str:
        return f"{self.op_name}:{int(self.arg0)}:{int(self.arg1)}"


def crc16_update(crc: int, data: bytes) -> int:
    for b in data:
        crc ^= (b << 8) & 0xFFFF
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ VSF_SPEC_SEQ_CRC_POLY) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def calc_payload_crc16(steps: Sequence[SpecStep], pool: Sequence[int] = ()) -> int:
    hdr = struct.pack("<BHH", VSF_SPEC_SEQ_WIRE_VERSION, len(steps) & 0xFFFF, len(pool) & 0xFFFF)
    crc = crc16_update(VSF_SPEC_SEQ_CRC_INIT, hdr)
    for word in pool:
        crc = crc16_update(crc, struct.pack("<I", int(word) & 0xFFFFFFFF))
    for st in steps:
        crc = crc16_update(crc, st.to_wire())
    return crc


def generate_equiv_lengths(
    align: int = 4,
    fifo: int = 16,
    burst: int = 32,
    max_len: int = 252,
) -> List[int]:
    """Derive hardware boundary lengths from capability parameters (no magic constants)."""
    raw = {1, 2, 3}
    for base in (align, 8, fifo, fifo // 2 if fifo >= 4 else 0, fifo * 2, burst, burst * 2):
        if base > 0:
            raw.update((base - 1, base, base + 1))
    if max_len > 0:
        raw.update((max_len - 1, max_len))
    return sorted(v for v in raw if 1 <= v <= max_len)


def generate_dense_sparse_lengths(
    dense_n: int = 65,
    max_len: int = 4097,
) -> List[int]:
    """Exhaustive 1..dense_n (covering 1/2/3, 7/8/9, 15/16/17, 31/32/33, 63/64/65)
    followed by sparse 2^k +/- 1 up to max_len."""
    dense_cap = min(dense_n, max_len)
    raw = set(range(1, dense_cap + 1))
    p = 1
    while p <= max_len * 2:
        if p > dense_cap:
            raw.update((p - 1, p, p + 1))
        p <<= 1
    if max_len > 0:
        raw.update((max_len - 1, max_len))
    return sorted(v for v in raw if 1 <= v <= max_len)


def generate_pairwise(factors: Sequence[Sequence[object]]) -> List[Tuple[object, ...]]:
    """Greedy t=2 pairwise covering array over arbitrary parameter domains."""
    n = len(factors)
    if n == 0:
        return []
    if n == 1:
        return [(v,) for v in factors[0]]

    uncovered = set()
    for i in range(n):
        for j in range(i + 1, n):
            for vi in factors[i]:
                for vj in factors[j]:
                    uncovered.add((i, vi, j, vj))

    all_candidates = list(itertools.product(*factors))
    selected: List[Tuple[object, ...]] = []
    while uncovered:
        best_cand = None
        best_gain = -1
        for cand in all_candidates:
            gain = 0
            for i in range(n):
                for j in range(i + 1, n):
                    if (i, cand[i], j, cand[j]) in uncovered:
                        gain += 1
            if gain > best_gain:
                best_gain = gain
                best_cand = cand
        if best_cand is None or best_gain <= 0:
            break
        selected.append(best_cand)
        for i in range(n):
            for j in range(i + 1, n):
                uncovered.discard((i, best_cand[i], j, best_cand[j]))
    return selected


def build_spi_seq(transfers: Sequence[Tuple[int, int]], is_mock: bool = True, irq_cpl_mask: int = 1) -> List[SpecStep]:
    """Build a valid SPI vt seq covering a list of (length, buf_offset) transfers."""
    steps: List[SpecStep] = [
        SpecStep("INIT", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("ENABLE", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("IRQ_ENABLE", 0, irq_cpl_mask),
    ]
    for length, offset in transfers:
        steps.append(SpecStep("CUSTOM", 6, offset & 3))
        steps.append(SpecStep("CUSTOM", 3, 0))
        steps.append(SpecStep("START_XFER", length, 0))
        steps.append(SpecStep("EXPECT_ERR", 0, 0))
        if is_mock:
            steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
        steps.append(SpecStep("WAIT_CB", 500, 0))
        steps.append(SpecStep("CUSTOM", 4, 0))
        steps.append(SpecStep("EXPECT_DATA", length, 0))
        steps.append(SpecStep("EXPECT_BUSY", 0, 0))
    steps.append(SpecStep("CUSTOM", 6, 0))
    steps.append(SpecStep("DISABLE", 0, 0))
    steps.append(SpecStep("FINI", 0, 0))
    return steps


def build_dma_seq(transfers: Sequence[Tuple[int, int]], is_mock: bool = True) -> List[SpecStep]:
    """Build a valid DMA mem2mem vt seq covering a list of (length, buf_offset) transfers."""
    steps: List[SpecStep] = [
        SpecStep("INIT", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("CUSTOM", 1, 0),
        SpecStep("EXPECT_ERR", 0, 0),
    ]
    for idx, (length, offset) in enumerate(transfers, start=1):
        steps.append(SpecStep("CUSTOM", 4, offset & 3))
        steps.append(SpecStep("START_XFER", length, 0))
        steps.append(SpecStep("EXPECT_ERR", 0, 0))
        if is_mock:
            steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
        steps.append(SpecStep("WAIT_CB", 200, 0))
        steps.append(SpecStep("EXPECT_CB_CNT", idx, 0))
        steps.append(SpecStep("EXPECT_DATA", length, 0))
        steps.append(SpecStep("EXPECT_BUSY", 0, 0))
    steps.append(SpecStep("CUSTOM", 4, 0))
    steps.append(SpecStep("CUSTOM", 2, 0))
    steps.append(SpecStep("FINI", 0, 0))
    return steps


def build_usart_seq(lengths: Sequence[int], is_mock: bool = True, irq_tx_cpl_mask: int = 1) -> List[SpecStep]:
    """Build a valid USART TX vt seq covering a list of transfer lengths."""
    steps: List[SpecStep] = [
        SpecStep("INIT", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("ENABLE", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("IRQ_ENABLE", 0, irq_tx_cpl_mask),
    ]
    for length in lengths:
        steps.append(SpecStep("START_XFER", length, 0))
        steps.append(SpecStep("EXPECT_ERR", 0, 0))
        if is_mock:
            steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
        steps.append(SpecStep("WAIT_CB", 500, 0))
        steps.append(SpecStep("EXPECT_TX_CNT", length, 0))
        steps.append(SpecStep("EXPECT_BUSY", 0, 0))
    steps.append(SpecStep("DISABLE", 0, 0))
    steps.append(SpecStep("FINI", 0, 0))
    return steps


def build_i2c_seq(lengths: Sequence[int], is_mock: bool = True) -> List[SpecStep]:
    """Build a valid I2C Master RX vt seq covering 1B/2B/>=3B + FIFO boundary lengths."""
    steps: List[SpecStep] = [
        SpecStep("INIT", 0, 100000),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("ENABLE", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("IRQ_ENABLE", 0, 0),
    ]
    max_l = max(lengths) if lengths else 33
    steps.extend([
        SpecStep("START_XFER", max_l, 0),
        SpecStep("EXPECT_ERR", 0, 0),
    ])
    if is_mock:
        steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
    steps.extend([
        SpecStep("WAIT_CB", 200, 0),
        SpecStep("EXPECT_BUSY", 0, 0),
    ])
    for length in lengths:
        steps.append(SpecStep("START_XFER", length, 1))
        steps.append(SpecStep("EXPECT_ERR", 0, 0))
        if is_mock:
            steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
        steps.append(SpecStep("WAIT_CB", 200, 0))
        steps.append(SpecStep("EXPECT_DATA", length, 0))
        steps.append(SpecStep("EXPECT_BUSY", 0, 0))
    steps.append(SpecStep("DISABLE", 0, 0))
    steps.append(SpecStep("FINI", 0, 0))
    return steps


def parse_cov_bitmap(output: str) -> int:
    """OR-accumulate all 64-bit state-transition coverage bitmaps reported by @VT METRIC."""
    acc = 0
    for m in re.finditer(r"key=cov_bitmap\s+val=0x([0-9a-fA-F]+)", output):
        acc |= int(m.group(1), 16)
    return acc


class SpiSpecOracle:
    """Pure-Python reference state machine mirroring spi_contract.qnt for
    lockstep differential testing against real/mock C HAL drivers via vt seq."""

    def __init__(self) -> None:
        self.inited = False
        self.enabled = False
        self.busy = False
        self.cb_cnt = 0

    def generate_differential_seq(
        self,
        rng: random.Random,
        num_ops: int = 12,
        is_mock: bool = True,
    ) -> List[SpecStep]:
        steps: List[SpecStep] = []
        # Always start from a clean init so driver & oracle begin synchronized
        steps.extend([
            SpecStep("INIT", 0, 0),
            SpecStep("EXPECT_ERR", 0, 0),
            SpecStep("IRQ_ENABLE", 0, 1),
        ])
        self.inited = True
        self.enabled = False
        self.busy = False
        self.cb_cnt = 0

        boundary_pool = (1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65)
        for _ in range(num_ops):
            if not self.enabled:
                # Choose between enabling or illegally requesting transfer while disabled (differential negative test)
                action = rng.choices(("enable", "xfer_disabled"), weights=(3, 2))[0]
                if action == "enable":
                    steps.extend([
                        SpecStep("ENABLE", 0, 0),
                        SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("EXPECT_BUSY", 0, 0),
                    ])
                    self.enabled = True
                else:
                    length = rng.choice(boundary_pool)
                    # Spec requires START_XFER while disabled to fail (err != 0 -> VSF_ERR_NOT_READY / invalid)
                    # On VSF mock/driver, START_XFER while disabled returns VSF_ERR_NOT_READY (-4) and busy stays 0.
                    steps.extend([
                        SpecStep("START_XFER", length, 0),
                        SpecStep("EXPECT_ERR", -7, 0),
                        SpecStep("EXPECT_BUSY", 0, 0),
                    ])
            else:
                action = rng.choices(("xfer_cpl", "xfer_cancel", "disable"), weights=(5, 2, 2))[0]
                if action == "xfer_cpl":
                    length = rng.choice(boundary_pool) if rng.random() < 0.7 else rng.randint(1, 128)
                    off = rng.randint(0, 3)
                    steps.extend([
                        SpecStep("CUSTOM", 6, off),
                        SpecStep("START_XFER", length, 0),
                        SpecStep("EXPECT_ERR", 0, 0),
                    ])
                    if is_mock:
                        steps.append(SpecStep("EXPECT_CPL_EVENT", 1, 0))
                    self.cb_cnt += 1
                    steps.extend([
                        SpecStep("WAIT_CB", 500, 0),
                        SpecStep("EXPECT_CB_CNT", self.cb_cnt, 0),
                        SpecStep("EXPECT_DATA", length, 0),
                        SpecStep("EXPECT_BUSY", 0, 0),
                    ])
                elif action == "xfer_cancel":
                    length = rng.choice(boundary_pool)
                    steps.extend([
                        SpecStep("CUSTOM", 6, 0),
                        SpecStep("START_XFER", length, 0),
                        SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("CANCEL", 0, 0),
                        SpecStep("EXPECT_ERR", 0, 0),
                        SpecStep("EXPECT_BUSY", 0, 0),
                    ])
                else:
                    steps.extend([
                        SpecStep("DISABLE", 0, 0),
                        SpecStep("EXPECT_ERR", 0, 0),
                    ])
                    self.enabled = False

        steps.append(SpecStep("CUSTOM", 6, 0))
        if self.enabled:
            steps.append(SpecStep("DISABLE", 0, 0))
        steps.append(SpecStep("FINI", 0, 0))
        return steps


def run_differential_oracle_check(
    binary_path: str,
    seed: int = 0x20261213,
    trials: int = 6,
) -> Tuple[bool, bool]:
    """Run lockstep Python-spec-vs-C-driver differential testing on both
    the clean driver (must PASS) and a buggy mutant (must CATCH)."""
    rng = random.Random(seed)
    clean_cmds: List[str] = []
    for _ in range(trials):
        oracle = SpiSpecOracle()
        steps = oracle.generate_differential_seq(rng, num_ops=8, is_mock=True)
        clean_cmds.extend(format_vt_seq_commands("spi", "spi0", steps))
    clean_ok, clean_out = run_vt_seq_on_binary(binary_path, clean_cmds)
    if not clean_ok:
        raise AssertionError(f"Differential oracle failed on clean driver:\n{clean_out}")

    # Differential mutant-kill check: spi_mut1_req_disabled illegally accepts START_XFER while disabled
    mutant_steps = [
        SpecStep("INIT", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("IRQ_ENABLE", 0, 1),
        SpecStep("START_XFER", 15, 0),
        SpecStep("EXPECT_BUSY", 0, 0),
        SpecStep("FINI", 0, 0),
    ]
    mutant_cmds = format_vt_seq_commands("spi", "spi0", mutant_steps)
    mutant_ok, _ = run_vt_seq_on_binary(binary_path, mutant_cmds, extra_args=("--mutant", "spi_mut1_req_disabled"))
    mutant_killed = not mutant_ok
    return clean_ok, mutant_killed


def run_multi_periph_differential_checks(binary_path: str, seed: int = 0x20261213) -> Tuple[bool, List[str]]:
    """Lockstep differential oracle + mutant-kill checks across SPI, USART, I2C, and DMA."""
    rng = random.Random(seed)
    killed: List[str] = []

    # 1. USART differential oracle (clean PASS + usart_mut1_req_disabled KILLED)
    usart_clean = build_usart_seq([1, 7, 8, 9, 15, 16, 17, 31, 32, 33], is_mock=True)
    ok, out = run_vt_seq_on_binary(binary_path, format_vt_seq_commands("usart", "usart0", usart_clean))
    if not ok:
        raise AssertionError(f"USART differential clean failed:\n{out}")
    usart_mut_steps = [
        SpecStep("INIT", 0, 115200),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("IRQ_ENABLE", 0, 1),
        SpecStep("START_XFER", 15, 0),
        SpecStep("EXPECT_BUSY", 0, 0),
        SpecStep("FINI", 0, 0),
    ]
    mut_ok, _ = run_vt_seq_on_binary(
        binary_path,
        format_vt_seq_commands("usart", "usart0", usart_mut_steps),
        extra_args=("--mutant", "usart_mut1_req_disabled"),
    )
    if mut_ok:
        raise AssertionError("usart_mut1_req_disabled was NOT killed!")
    killed.append("usart_mut1_req_disabled")

    # 2. I2C differential oracle (clean PASS + i2c_mut9_req_disabled & i2c_mut6_enable_uninit KILLED)
    i2c_mut9_steps = [
        SpecStep("INIT", 0, 100000),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("IRQ_ENABLE", 0, 0),
        SpecStep("START_XFER", 8, 0),
        SpecStep("EXPECT_BUSY", 0, 0),
        SpecStep("FINI", 0, 0),
    ]
    mut_ok, _ = run_vt_seq_on_binary(
        binary_path,
        format_vt_seq_commands("i2c", "i2c0", i2c_mut9_steps),
        extra_args=("--mutant", "i2c_mut9_req_disabled"),
    )
    if mut_ok:
        raise AssertionError("i2c_mut9_req_disabled was NOT killed!")
    killed.append("i2c_mut9_req_disabled")

    i2c_mut6_steps = [
        SpecStep("ENABLE", 0, 0),
        SpecStep("EXPECT_ERR", 0, 0),
    ]
    # Clean driver must FAIL enable-before-init; mutant i2c_mut6_enable_uninit illegally PASSES it
    clean_uninit_ok, _ = run_vt_seq_on_binary(binary_path, format_vt_seq_commands("i2c", "i2c0", i2c_mut6_steps))
    mut6_ok, _ = run_vt_seq_on_binary(
        binary_path,
        format_vt_seq_commands("i2c", "i2c0", i2c_mut6_steps),
        extra_args=("--mutant", "i2c_mut6_enable_uninit"),
    )
    if clean_uninit_ok or not mut6_ok:
        raise AssertionError(f"i2c_mut6_enable_uninit differential mismatch: clean={clean_uninit_ok} mut6={mut6_ok}")
    killed.append("i2c_mut6_enable_uninit")

    # 3. DMA large-length no-inc differential check (512, 4096, 65535B)
    dma_large_steps = [
        SpecStep("INIT", 0, 0),
        SpecStep("CUSTOM", 3, 0),
        SpecStep("EXPECT_ERR", 0, 0),
        SpecStep("START_XFER", 512, 0), SpecStep("EXPECT_ERR", 0, 0), SpecStep("EXPECT_CPL_EVENT", 1, 0), SpecStep("WAIT_CB", 200, 0), SpecStep("EXPECT_CB_CNT", 1, 0), SpecStep("EXPECT_BUSY", 0, 0),
        SpecStep("START_XFER", 4096, 0), SpecStep("EXPECT_ERR", 0, 0), SpecStep("EXPECT_CPL_EVENT", 1, 0), SpecStep("WAIT_CB", 200, 0), SpecStep("EXPECT_CB_CNT", 2, 0), SpecStep("EXPECT_BUSY", 0, 0),
        SpecStep("START_XFER", 65535, 0), SpecStep("EXPECT_ERR", 0, 0), SpecStep("EXPECT_CPL_EVENT", 1, 0), SpecStep("WAIT_CB", 500, 0), SpecStep("EXPECT_CB_CNT", 3, 0), SpecStep("EXPECT_BUSY", 0, 0),
        SpecStep("CUSTOM", 2, 0),
        SpecStep("FINI", 0, 0),
    ]
    ok, out = run_vt_seq_on_binary(binary_path, format_vt_seq_commands("dma", "dma0", dma_large_steps))
    if not ok:
        raise AssertionError(f"DMA large-length (512/4096/65535B) differential check failed:\n{out}")

    # 4. Small-depth (depth=3) Bounded-Exhaustive API sequence enumeration on SPI
    # Enumerate ALL 3^3 = 27 combinations of {XFER_CPL, XFER_CANCEL, DIS_EN} after INIT+ENABLE
    ops_3 = ("xfer_cpl", "xfer_cancel", "dis_en")
    ex_cmds: List[str] = []
    for combo in itertools.product(ops_3, repeat=3):
        st: List[SpecStep] = [
            SpecStep("INIT", 0, 0),
            SpecStep("ENABLE", 0, 0),
            SpecStep("IRQ_ENABLE", 0, 1),
        ]
        cb_exp = 0
        for act in combo:
            if act == "xfer_cpl":
                l = rng.choice((1, 7, 15, 33))
                st.extend([
                    SpecStep("START_XFER", l, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_CPL_EVENT", 1, 0),
                    SpecStep("WAIT_CB", 200, 0),
                    SpecStep("EXPECT_DATA", l, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
                cb_exp += 1
            elif act == "xfer_cancel":
                st.extend([
                    SpecStep("START_XFER", 15, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("CANCEL", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("EXPECT_BUSY", 0, 0),
                ])
            else:
                st.extend([
                    SpecStep("DISABLE", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                    SpecStep("ENABLE", 0, 0),
                    SpecStep("EXPECT_ERR", 0, 0),
                ])
        st.extend([SpecStep("EXPECT_CB_CNT", cb_exp, 0), SpecStep("DISABLE", 0, 0), SpecStep("FINI", 0, 0)])
        ex_cmds.extend(format_vt_seq_commands("spi", "spi0", st))
    ok, out = run_vt_seq_on_binary(binary_path, ex_cmds)
    if not ok:
        raise AssertionError(f"Bounded-exhaustive depth=3 SPI API sequence sweep (27/27) failed:\n{out}")

    return True, killed


def run_metamorphic_split_check(binary_path: str, pairs: Sequence[Tuple[int, int]]) -> bool:
    """Metamorphic split-equivalence: verify contiguous (L1+L2) transfer and split
    (L1 then L2) transfers both preserve full data integrity and guard canaries."""
    cmds: List[str] = []
    for l1, l2 in pairs:
        s_whole = build_spi_seq([(l1 + l2, 1)], is_mock=True)
        s_split = build_spi_seq([(l1, 1), (l2, 2)], is_mock=True)
        cmds.extend(format_vt_seq_commands("spi", "spi0", s_whole))
        cmds.extend(format_vt_seq_commands("spi", "spi0", s_split))
    ok, out = run_vt_seq_on_binary(binary_path, cmds)
    if not ok:
        raise AssertionError(f"Metamorphic split-equivalence failed:\n{out}")
    return True


def run_cov_guided_fuzz(
    binary_path: str,
    domain: str,
    inst: str,
    rounds: int = 8,
    seed: int = 0x20261213,
) -> Tuple[bool, int, int]:
    """Coverage-guided greybox fuzzing loop (Mini-AFL) over vt seq."""
    rng = random.Random(seed)
    corpus: List[List[Tuple[int, int]]] = [
        [(1, 0), (7, 1)],
        [(15, 2), (16, 3), (17, 1)],
        [(31, 0), (32, 1), (33, 2)],
    ]
    global_cov = 0
    interesting = 0

    for r in range(rounds):
        base = list(corpus[r % len(corpus)])
        if r >= len(corpus):
            # Mutate length +/- 1 or jump to FIFO boundary, toggle unaligned offset
            idx = rng.randrange(len(base))
            l, off = base[idx]
            mut_kind = rng.randint(0, 2)
            if mut_kind == 0:
                l = max(1, min(252, l + rng.choice((-1, 1))))
            elif mut_kind == 1:
                l = rng.choice((1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65))
            else:
                off = (off + rng.randint(1, 3)) & 3
            base[idx] = (l, off)
        steps = build_spi_seq(base, is_mock=True) if domain == "spi" else build_dma_seq(base, is_mock=True)
        # On odd rounds after warm-up, exercise CANCEL transition edge too
        if domain == "spi" and (r % 3 == 2):
            steps = [
                SpecStep("INIT", 0, 0),
                SpecStep("ENABLE", 0, 0),
                SpecStep("IRQ_ENABLE", 0, 1),
                SpecStep("START_XFER", base[0][0], 0),
                SpecStep("CANCEL", 0, 0),
                SpecStep("EXPECT_ERR", 0, 0),
                SpecStep("EXPECT_BUSY", 0, 0),
                SpecStep("DISABLE", 0, 0),
                SpecStep("FINI", 0, 0),
            ]
        cmds = format_vt_seq_commands(domain, inst, steps)
        ok, out = run_vt_seq_on_binary(binary_path, cmds)
        if not ok:
            return False, global_cov.bit_count(), interesting
        cov = parse_cov_bitmap(out)
        if (cov & ~global_cov) != 0:
            global_cov |= cov
            corpus.append(base)
            interesting += 1
    return True, global_cov.bit_count(), interesting


def format_vt_seq_commands(
    domain: str,
    inst: str,
    steps: Sequence[SpecStep],
    pool: Sequence[int] = (),
    kv_args: Sequence[str] = (),
    batch_size: int = 6,
) -> List[str]:
    """Format a complete vt seq command stream with bit-exact CRC16."""
    if len(steps) > VSF_SPEC_SEQ_MAX_STEPS:
        raise ValueError(f"step count {len(steps)} exceeds VSF_SPEC_SEQ_MAX_STEPS ({VSF_SPEC_SEQ_MAX_STEPS})")
    crc = calc_payload_crc16(steps, pool)
    kv_suffix = (" " + " ".join(kv_args)) if kv_args else ""
    cmds = [f"vt seq begin {domain} {inst} {len(steps)} 0x{crc:04x}{kv_suffix}"]
    if pool:
        cmds.append("vt seq pool " + " ".join(str(w) for w in pool))
    for i in range(0, len(steps), batch_size):
        batch = steps[i : i + batch_size]
        cmds.append("vt seq add " + " ".join(s.to_token() for s in batch))
    cmds.append("vt seq run")
    return cmds


_TRANSIENT_UPLOAD_ERRORS = (
    "ERROR: seq invalid step token",
    "ERROR: seq crc mismatch",
)
_REAL_FAILURE_MARKERS = ("@VT FAIL", "@VT FAULT")


def query_target_caps(cmd_argv: Sequence[str], timeout_s: float = 10.0) -> Dict[str, int]:
    """Query target `vt seq caps`; gracefully return defaults on older firmware."""
    defaults: Dict[str, int] = {
        "buf_size": 256,
        "max_steps": VSF_SPEC_SEQ_MAX_STEPS,
        "assert_trap": 0,
        "supported": 0,
    }
    try:
        proc = subprocess.run(
            list(cmd_argv),
            input="vt seq caps\nquit\n",
            capture_output=True,
            text=True,
            timeout=timeout_s,
            check=False,
        )
    except (OSError, subprocess.SubprocessError):
        return defaults
    out = (proc.stdout or "") + ("\n" + proc.stderr if proc.stderr else "")
    m = re.search(r"@VT\s+SEQ_CAPS\s+buf_size=(\d+)\s+max_steps=(\d+)\s+assert_trap=(\d+)", out)
    if not m:
        return defaults
    return {
        "buf_size": int(m.group(1)),
        "max_steps": int(m.group(2)),
        "assert_trap": int(m.group(3)),
        "supported": 1,
    }


def run_vt_seq_on_cmd(
    cmd_argv: Sequence[str],
    commands: Sequence[str],
    timeout_s: float = 30.0,
    retries: int = 2,
) -> Tuple[bool, str]:
    """Execute one or more vt seq command batches over any stdin/stdout bridge
    (host binary `--shell` OR a real-hardware serial/vsf-bench bridge command).
    Retries cleanly on transient UART upload errors, never on real @VT FAIL / @VT FAULT."""
    base_payload = "\n".join(commands) + "\nquit\n"
    out = ""
    attempts = max(0, retries) + 1
    for attempt in range(attempts):
        stdin_payload = ("vt seq abort\n" + base_payload) if attempt > 0 else base_payload
        proc = subprocess.run(
            list(cmd_argv),
            input=stdin_payload,
            capture_output=True,
            text=True,
            timeout=timeout_s,
            check=False,
        )
        out = (proc.stdout or "") + ("\n" + proc.stderr if proc.stderr else "")
        has_err = "ERROR:" in out
        done_matches = re.findall(r"@VT DONE total=(\d+) pass=(\d+) fail=(\d+) skip=(\d+) fault=(\d+)", out)
        all_passed = (
            not has_err
            and bool(done_matches)
            and all(int(failed) == 0 and int(faulted) == 0 and int(passed) > 0
                    for _total, passed, failed, _skipped, faulted in done_matches)
        )
        if all_passed:
            return True, out
        has_real_fail = any(marker in out for marker in _REAL_FAILURE_MARKERS)
        has_transient = any(marker in out for marker in _TRANSIENT_UPLOAD_ERRORS)
        if has_real_fail or not has_transient:
            return False, out
    return False, out


def run_vt_seq_on_binary(
    binary_path: str,
    commands: Sequence[str],
    extra_args: Sequence[str] = (),
    timeout_s: float = 15.0,
) -> Tuple[bool, str]:
    """Execute one or more vt seq command batches via `<binary> --shell`."""
    return run_vt_seq_on_cmd([binary_path, *extra_args, "--shell"], commands, timeout_s=timeout_s)


def shrink_failing_items(
    items: Sequence[Tuple[int, int]],
    predicate_fails: Callable[[Sequence[Tuple[int, int]]], bool],
) -> List[Tuple[int, int]]:
    """Delta-debugging binary shrinker: reduces a failing sequence to minimal reproducer."""
    current = list(items)
    if not current or not predicate_fails(current):
        return current
    granularity = 2
    while len(current) > 1:
        chunk_size = max(1, len(current) // granularity)
        reduced = False
        for start in range(0, len(current), chunk_size):
            cand = current[start : start + chunk_size]
            if cand and len(cand) < len(current) and predicate_fails(cand):
                current = cand
                granularity = 2
                reduced = True
                break
        if reduced:
            continue
        for start in range(0, len(current), chunk_size):
            cand = current[:start] + current[start + chunk_size :]
            if cand and len(cand) < len(current) and predicate_fails(cand):
                current = cand
                granularity = max(2, granularity - 1)
                reduced = True
                break
        if not reduced:
            if granularity >= len(current):
                break
            granularity = min(len(current), granularity * 2)
    return current


def chunk_list(seq: Sequence, size: int) -> List[List]:
    return [list(seq[i : i + size]) for i in range(0, len(seq), size)]


def run_self_test(binary_path: Optional[str]) -> int:
    print("[self-test] 1. Dense [1..65] + Sparse 2^k+/-1 & Capability-derived equivalence lengths...")
    lens = generate_equiv_lengths(align=4, fifo=16, burst=32, max_len=252)
    for must_have in (1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 251, 252):
        assert must_have in lens, f"missing boundary length {must_have} in {lens}"
    ds_lens = generate_dense_sparse_lengths(dense_n=65, max_len=4097)
    for i in range(1, 66):
        assert i in ds_lens, f"missing dense length {i}"
    for sp in (127, 128, 129, 255, 256, 257, 511, 512, 513, 1023, 1024, 1025, 4095, 4096, 4097):
        assert sp in ds_lens, f"missing sparse length {sp}"
    print(f"  OK: equiv={len(lens)}, dense[1..65]+sparse[..4097]={len(ds_lens)} lengths")

    print("[self-test] 2. Pairwise (t=2) covering array...")
    factors = [
        [0, 1, 2, 3],      # SPI mode 0..3
        [0, 1, 2, 3],      # buf_offset 0..3
        [1, 7, 15, 33],    # equivalence classes
        [0, 1],            # pattern class
    ]
    pw = generate_pairwise(factors)
    assert len(pw) < 4 * 4 * 4 * 2, "pairwise did not compress full Cartesian product"
    # Verify 100% pair coverage
    for i in range(len(factors)):
        for j in range(i + 1, len(factors)):
            expected_pairs = {(a, b) for a in factors[i] for b in factors[j]}
            covered_pairs = {(row[i], row[j]) for row in pw}
            assert expected_pairs == covered_pairs, f"missing pairs for ({i},{j})"
    print(f"  OK: pairwise compressed 128 -> {len(pw)} combinations with 100% t=2 coverage")

    print("[self-test] 3. Delta-shrinker on arbitrary hidden bugs (7B, 15B, 33B)...")
    rng = random.Random(0x20261213)
    for hidden_bug_len in (7, 15, 33):
        items = [(l, rng.randint(0, 3)) for l in lens[:12]]
        if not any(l == hidden_bug_len for l, _ in items):
            items.append((hidden_bug_len, 2))
        rng.shuffle(items)
        minimal = shrink_failing_items(items, lambda sub, target=hidden_bug_len: any(l == target for l, _ in sub))
        assert len(minimal) == 1 and minimal[0][0] == hidden_bug_len, f"shrink failed for {hidden_bug_len}: {minimal}"
    print("  OK: delta-shrinker reduced 12-item failing sequences to exact 1-transfer reproducers for 7B/15B/33B")

    print("[self-test] 3b. Signed negative SpecStep tokens, CRC16, query_target_caps, and UART retry...")
    neg_a0 = SpecStep("EXPECT_ERR", -13, 0)
    neg_a1 = SpecStep("EXPECT_ERR", 0, -7)
    assert neg_a0.to_token() == "EXPECT_ERR:-13:0", f"unexpected token: {neg_a0.to_token()}"
    assert neg_a1.to_token() == "EXPECT_ERR:0:-7", f"unexpected token: {neg_a1.to_token()}"
    crc_neg = calc_payload_crc16([neg_a0, neg_a1])
    assert 0 <= crc_neg <= 0xFFFF
    caps_parsed = query_target_caps([
        sys.executable, "-c",
        "print('@VT SEQ_CAPS buf_size=512 max_steps=64 assert_trap=1')",
    ])
    assert caps_parsed == {"buf_size": 512, "max_steps": 64, "assert_trap": 1, "supported": 1}, caps_parsed
    caps_fallback = query_target_caps([sys.executable, "-c", "print('Unknown command')"])
    assert caps_fallback == {"buf_size": 256, "max_steps": VSF_SPEC_SEQ_MAX_STEPS, "assert_trap": 0, "supported": 0}, caps_fallback

    import tempfile
    from pathlib import Path
    with tempfile.TemporaryDirectory() as td:
        cnt_file = Path(td) / "tries.txt"
        retry_py = (
            f"from pathlib import Path; p=Path({repr(str(cnt_file))}); "
            "n=(int(p.read_text()) if p.exists() else 0)+1; p.write_text(str(n)); "
            "print('ERROR: seq crc mismatch' if n==1 else '@VT DONE total=1 pass=1 fail=0 skip=0 fault=0')"
        )
        ok_retry, _ = run_vt_seq_on_cmd([sys.executable, "-c", retry_py], ["vt seq run"], retries=2)
        assert ok_retry and int(cnt_file.read_text()) == 2, "transient UART upload error did not retry cleanly"

        cnt_fail_file = Path(td) / "fail_tries.txt"
        noretry_py = (
            f"from pathlib import Path; p=Path({repr(str(cnt_fail_file))}); "
            "n=(int(p.read_text()) if p.exists() else 0)+1; p.write_text(str(n)); "
            "print('ERROR: seq crc mismatch\\n@VT FAIL suite=seq case=0\\n@VT DONE total=1 pass=0 fail=1 skip=0 fault=0')"
        )
        ok_fail, _ = run_vt_seq_on_cmd([sys.executable, "-c", noretry_py], ["vt seq run"], retries=2)
        assert (not ok_fail) and int(cnt_fail_file.read_text()) == 1, "real @VT FAIL must NEVER retry"
    print("  OK: signed negative SpecStep, query_target_caps, and UART transient retry/no-retry PASS")

    if binary_path:
        print(f"[self-test] 4. Live vt seq execution against {binary_path}...")
        caps_bin = query_target_caps([binary_path, "--shell"])
        assert caps_bin["buf_size"] >= 256 and caps_bin["max_steps"] == VSF_SPEC_SEQ_MAX_STEPS
        neg_live_steps = [
            SpecStep("INIT", 0, 0),
            SpecStep("START_XFER", 8, 0),
            SpecStep("EXPECT_ERR", 0, -7),
            SpecStep("FINI", 0, 0),
        ]
        ok, out = run_vt_seq_on_binary(binary_path, format_vt_seq_commands("spi", "spi0", neg_live_steps))
        assert ok, f"signed negative EXPECT_ERR:0:-7 failed:\n{out}"
        print("  OK: signed negative EXPECT_ERR:0:-7 CRC16 & live execution + caps fallback PASS")
        # SPI equivalence + unaligned offsets sweep
        spi_transfers = [(l, i % 4) for i, l in enumerate(lens) if l <= 128]
        all_cmds: List[str] = []
        for batch in chunk_list(spi_transfers, 10):
            steps = build_spi_seq(batch, is_mock=True)
            all_cmds.extend(format_vt_seq_commands("spi", "spi0", steps, kv_args=("mode=0",)))
        ok, out = run_vt_seq_on_binary(binary_path, all_cmds)
        assert ok, f"SPI vt seq sweep failed:\n{out}"
        print(f"  OK: SPI vt seq sweep ({len(spi_transfers)} boundary+unaligned transfers) PASS")

        # DMA equivalence + unaligned offsets sweep
        dma_transfers = [(l, i % 4) for i, l in enumerate(lens) if l <= 128]
        dma_cmds: List[str] = []
        for batch in chunk_list(dma_transfers, 10):
            steps = build_dma_seq(batch, is_mock=True)
            dma_cmds.extend(format_vt_seq_commands("dma", "dma0", steps))
        ok, out = run_vt_seq_on_binary(binary_path, dma_cmds)
        assert ok, f"DMA vt seq sweep failed:\n{out}"
        print(f"  OK: DMA vt seq sweep ({len(dma_transfers)} boundary+unaligned transfers) PASS")

        # SPI dense 1..65 exhaustive sweep + unaligned offsets
        dense_spi = [(l, l % 4) for l in range(1, 66)]
        dense_cmds: List[str] = []
        for batch in chunk_list(dense_spi, 12):
            steps = build_spi_seq(batch, is_mock=True)
            dense_cmds.extend(format_vt_seq_commands("spi", "spi0", steps, kv_args=("mode=0",)))
        ok, out = run_vt_seq_on_binary(binary_path, dense_cmds)
        assert ok, f"SPI dense 1..65 vt seq sweep failed:\n{out}"
        print("  OK: SPI exhaustive dense 1..65B (+ unaligned offsets 0..3) PASS")

        # Large-resource multi-KB sparse 2^k+/-1 sweep (511/512/513, 1023/1024/1025, 4092B) with EXPECT_DATA + Guard Canary
        large_spi = [(511, 1), (512, 0), (513, 2), (1023, 3), (1024, 0), (1025, 1), (4092, 0)]
        large_steps = build_spi_seq(large_spi, is_mock=True)
        ok, out = run_vt_seq_on_binary(binary_path, format_vt_seq_commands("spi", "spi0", large_steps))
        assert ok, f"SPI large multi-KB (511..4092B) sweep failed:\n{out}"
        print("  OK: SPI large-resource sparse sweep (511/512/513/1023/1024/1025/4092B + Guard Canary) PASS")

        # I2C 1B/2B/>=3B + FIFO boundary Master RX sweep
        i2c_lens = [1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33]
        i2c_steps = build_i2c_seq(i2c_lens, is_mock=True)
        i2c_cmds = format_vt_seq_commands("i2c", "i2c0", i2c_steps)
        ok, out = run_vt_seq_on_binary(binary_path, i2c_cmds)
        assert ok, f"I2C 1/2/3/FIFO vt seq sweep failed:\n{out}"
        print(f"  OK: I2C Master RX boundary sweep ({i2c_lens}) PASS")

        # Coverage-guided greybox fuzzing (Mini-AFL)
        ok, edge_cnt, interesting = run_cov_guided_fuzz(binary_path, "spi", "spi0", rounds=8)
        assert ok and edge_cnt > 0, f"coverage-guided fuzz failed: ok={ok} edges={edge_cnt}"
        print(f"  OK: coverage-guided greybox fuzzing PASS (edges={edge_cnt}, interesting_seeds={interesting})")

        # Lockstep Spec-vs-Implementation differential testing + mutant-kill proof
        clean_ok, mutant_killed = run_differential_oracle_check(binary_path, seed=0x20261213, trials=6)
        assert clean_ok and mutant_killed, f"differential oracle check failed: clean={clean_ok} mutant_killed={mutant_killed}"
        print("  OK: lockstep spec differential oracle PASS (clean=PASS, spi_mut1_req_disabled=KILLED)")

        # Multi-peripheral differential oracles (USART/I2C/DMA-65535B) + depth=3 bounded-exhaustive API sequences
        mp_ok, mp_killed = run_multi_periph_differential_checks(binary_path, seed=0x20261213)
        assert mp_ok and len(mp_killed) == 3
        print(f"  OK: multi-periph differential (USART/I2C/DMA-65535B) + 27/27 depth=3 exhaustive API seqs PASS (killed={mp_killed})")

        # Metamorphic split-equivalence ([A|B] vs A + B) across FIFO boundaries
        assert run_metamorphic_split_check(binary_path, [(7, 8), (15, 17), (31, 33)])
        print("  OK: metamorphic split-equivalence ((7+8), (15+17), (31+33)) PASS")

    print("[self-test] ALL PASSED")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="VSF HAL Host-Driven Parameter & Random-Walk vt seq Fuzzer")
    ap.add_argument("--self-test", action="store_true", help="Run built-in unit & live vt seq self-tests")
    ap.add_argument("--bin", default=None, help="Path to test_hal_spec_all binary for live --shell execution")
    ap.add_argument("--cmd-bridge", default=None, help="Shell command bridging stdin/stdout to real hardware vt shell")
    ap.add_argument("--mode", choices=("equiv", "dense", "cov"), default="equiv", help="Length generation mode")
    ap.add_argument("--domain", choices=("spi", "dma", "usart", "i2c"), default="spi")
    ap.add_argument("--inst", default="spi0")
    ap.add_argument("--align", type=int, default=4)
    ap.add_argument("--fifo", type=int, default=16)
    ap.add_argument("--burst", type=int, default=32)
    ap.add_argument("--max-len", type=int, default=252)
    ap.add_argument("--seed", type=int, default=0x20261213)
    ap.add_argument("--iters", type=int, default=16, help="Number of seeded random-walk transfers")
    ap.add_argument("--real-hw", action="store_true", help="Omit mock EXPECT_CPL_EVENT steps for real hardware")
    ap.add_argument("--irq-mask", type=int, default=None, help="Explicit completion IRQ mask (0 = target default CPL mask)")
    ap.add_argument("--no-unaligned", action="store_true", help="Keep buffer offset 0 (for 4B-aligned DMA targets)")
    ap.add_argument("--auto-caps", action="store_true", help="Query target `vt seq caps` to cap max_len and default irq_mask=0")
    ap.add_argument("--emit-only", action="store_true", help="Print vt seq script to stdout without executing")
    args = ap.parse_args()

    if args.self_test:
        return run_self_test(args.bin)

    is_mock = not args.real_hw
    max_len = args.max_len
    caps: Optional[Dict[str, int]] = None
    if args.auto_caps:
        if args.cmd_bridge:
            import shlex
            caps = query_target_caps(shlex.split(args.cmd_bridge))
        elif args.bin:
            caps = query_target_caps([args.bin, "--shell"])
        else:
            caps = {"buf_size": 256, "max_steps": VSF_SPEC_SEQ_MAX_STEPS, "assert_trap": 0, "supported": 0}
        max_len = min(max_len, max(1, caps["buf_size"] - 16))

    rng = random.Random(args.seed)
    off_fn = (lambda _: 0) if args.no_unaligned else (lambda i: i % 4)
    rand_off = (lambda: 0) if args.no_unaligned else (lambda: rng.randint(0, 3))
    if args.mode == "dense":
        ds_lens = generate_dense_sparse_lengths(dense_n=min(65, max_len), max_len=max_len)
        combined = [(l, off_fn(i)) for i, l in enumerate(ds_lens)]
    else:
        equiv_lens = generate_equiv_lengths(args.align, args.fifo, args.burst, max_len)
        rand_lens = [rng.randint(1, max_len) for _ in range(args.iters)]
        combined = [(l, off_fn(i)) for i, l in enumerate(equiv_lens)] + [(l, rand_off()) for l in rand_lens]

    if args.irq_mask is not None:
        irq_mask = args.irq_mask
    elif args.auto_caps and caps is not None and caps.get("supported"):
        irq_mask = 0
    else:
        irq_mask = 1 if is_mock else 0
    def _build_cmds(items: Sequence[Tuple[int, int]]) -> List[str]:
        out_cmds: List[str] = []
        for batch in chunk_list(items, 8):
            if args.domain == "spi":
                st = build_spi_seq(batch, is_mock=is_mock, irq_cpl_mask=irq_mask)
            elif args.domain == "dma":
                st = build_dma_seq(batch, is_mock=is_mock)
            elif args.domain == "i2c":
                st = build_i2c_seq([l for l, _ in batch], is_mock=is_mock)
            else:
                st = build_usart_seq([l for l, _ in batch], is_mock=is_mock, irq_tx_cpl_mask=irq_mask)
            out_cmds.extend(format_vt_seq_commands(args.domain, args.inst, st))
        return out_cmds

    cmds = _build_cmds(combined)

    if args.emit_only or (not args.bin and not args.cmd_bridge):
        print("\n".join(cmds))
        return 0

    def _exec(c: Sequence[str]) -> Tuple[bool, str]:
        if args.cmd_bridge:
            import shlex
            return run_vt_seq_on_cmd(shlex.split(args.cmd_bridge), c, timeout_s=60.0)
        return run_vt_seq_on_binary(args.bin, c)

    ok, out = _exec(cmds)
    if ok:
        print(f"PASS: domain={args.domain} inst={args.inst} mode={args.mode} seed=0x{args.seed:x} transfers={len(combined)}")
        return 0

    print(f"FAIL: domain={args.domain} inst={args.inst} mode={args.mode} seed=0x{args.seed:x}, shrinking...")
    def _fails(sub: Sequence[Tuple[int, int]]) -> bool:
        sub_ok, _ = _exec(_build_cmds(sub))
        return not sub_ok

    minimal = shrink_failing_items(combined, _fails)
    print(f"MINIMAL REPRODUCER ({len(minimal)} transfer(s)): {minimal}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
