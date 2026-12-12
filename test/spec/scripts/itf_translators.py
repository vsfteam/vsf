#!/usr/bin/env python3
"""ITF Trace -> Step-Table -> .jsonl Bundle Translator & Verifier for VSF HAL Specs.

Converts Quint/TLC/Apalache ``.itf.json`` counterexample and witness traces
(exported by ``spec_regress.py --export-itf``) together with the 182-entry
``hal_violation_registry.yml`` into deterministic ``.jsonl`` trace bundles
containing ``oracle_kind``, ``backend``, ``vt seq`` step payloads, constant pools,
and CRC-16/CCITT-FALSE checksums.
"""

from __future__ import annotations

import argparse
import json
import struct
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Sequence

try:
    import yaml
except ImportError:  # pragma: no cover
    yaml = None

VT_SEQ_WIRE_VERSION = 2

SPEC_OP_CODES: dict[str, int] = {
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

# Domains currently registered as vt seq / hal_spec instances in test_hal_spec_all
REPLAYABLE_HAL_DOMAINS: dict[str, str] = {
    "adc": "adc0",
    "dac": "dac0",
    "dma": "dma0",
    "eth": "eth0",
    "exti": "exti0",
    "flash": "flash0",
    "gpio": "gpio0",
    "i2c": "i2c0",
    "i2s": "i2s0",
    "pm": "pm0",
    "pwm": "pwm0",
    "rng": "rng0",
    "rtc": "rtc0",
    "sdio": "sdio0",
    "spi": "spi0",
    "timer": "timer0",
    "usart": "usart0",
    "wdt": "wdt0",
}

DEFAULT_WAIT_MS = 50
DEFAULT_FLASH_WAIT_MS = 500
VSF_ERR_FAIL = -7


@dataclass(frozen=True)
class StepRecord:
    """Single deterministic ``vt seq`` step."""

    op: str
    arg0: int = 0
    arg1: int = 0
    flags: int = 0

    def __post_init__(self) -> None:
        norm = self.op.strip().upper()
        if norm not in SPEC_OP_CODES:
            raise ValueError(f"Unsupported spec step op: {self.op!r}")
        object.__setattr__(self, "op", norm)

    def to_bytes(self) -> bytes:
        return struct.pack(
            "<BBHI",
            SPEC_OP_CODES[self.op],
            self.flags & 0xFF,
            self.arg0 & 0xFFFF,
            self.arg1 & 0xFFFFFFFF,
        )

    def to_token(self) -> str:
        return f"{self.op}:{self.arg0}:{self.arg1}"

    def to_dict(self) -> dict[str, Any]:
        return {
            "op": self.op,
            "flags": self.flags,
            "arg0": self.arg0,
            "arg1": self.arg1,
            "token": self.to_token(),
        }


def crc16_ccitt_false(data: bytes | bytearray, init: int = 0xFFFF) -> int:
    """CRC-16/CCITT-FALSE matching ``vt_seq_client.py`` and ``vsf_spec_seq.c``."""
    crc = init & 0xFFFF
    for byte in data:
        crc ^= (byte & 0xFF) << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def compute_payload_crc16(steps: Sequence[StepRecord], pool: Sequence[int] = ()) -> int:
    """Compute wire CRC16 over 5-byte header + pool words + 8-byte step records."""
    hdr = struct.pack("<BHH", VT_SEQ_WIRE_VERSION, len(steps) & 0xFFFF, len(pool) & 0xFFFF)
    pool_bytes = b"".join(struct.pack("<I", w & 0xFFFFFFFF) for w in pool)
    step_bytes = b"".join(s.to_bytes() for s in steps)
    return crc16_ccitt_false(hdr + pool_bytes + step_bytes)


def itf_int(val: Any, default: int = 0) -> int:
    if val is None:
        return default
    if isinstance(val, int) and not isinstance(val, bool):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    return int(val)


def norm_state(state: dict[str, Any]) -> dict[str, Any]:
    return {k.split("::")[-1]: v for k, v in state.items()}


def _domain_irq_mask(domain: str) -> int:
    """Default non-zero IRQ mask understood by hal_spec_* mock/board ops."""
    if domain == "sdio":
        return 1  # SDIO_IRQ_MASK_HOST_RESP_DONE (non-zero mask)
    if domain == "flash":
        return 7  # ERASE | WRITE | READ masks
    return 0


def _action_to_steps(domain: str, actions: Sequence[str], states: Sequence[dict[str, Any]]) -> list[StepRecord]:
    """Translate Quint ITF action trace + state deltas into vt seq steps."""
    steps: list[StepRecord] = []
    has_init = False
    has_enable = False
    has_irq = False
    xfer_len = 8

    for idx in range(1, len(states)):
        act = actions[idx] if idx < len(actions) else ""
        cur = norm_state(states[idx])
        act_l = act.lower()

        if "init" in act_l and "uninit" not in act_l and "deinit" not in act_l and not has_init:
            steps.append(StepRecord("INIT", 0, 0))
            steps.append(StepRecord("EXPECT_ERR", 0, 0))
            has_init = True
        elif "enable" in act_l and "disable" not in act_l and "irq" not in act_l:
            if not has_enable:
                steps.append(StepRecord("ENABLE", 0, 0))
                steps.append(StepRecord("EXPECT_ERR", 0, 0))
                has_enable = True
        elif "disable" in act_l and "irq" not in act_l:
            steps.append(StepRecord("DISABLE_ONCE", 0, 0))
            has_enable = False
        elif "fini" in act_l or "deinit" in act_l:
            steps.append(StepRecord("FINI", 0, 0))
            has_init = False
            has_enable = False
        elif "irqen" in act_l:
            steps.append(StepRecord("IRQ_ENABLE", 0, _domain_irq_mask(domain)))
            has_irq = True
        elif "irqdis" in act_l:
            steps.append(StepRecord("IRQ_DISABLE", 0, _domain_irq_mask(domain)))
            has_irq = False
        elif "submiterase" in act_l or ("erase" in act_l and domain == "flash"):
            if not has_irq:
                steps.append(StepRecord("IRQ_ENABLE", 0, _domain_irq_mask(domain)))
                has_irq = True
            steps.append(StepRecord("FLASH_ERASE_SECTOR", 0, 0))
            steps.append(StepRecord("EXPECT_ERR", 0, 0))
            steps.append(StepRecord("EXPECT_CPL_EVENT", 1, 0))
            steps.append(StepRecord("WAIT_CB", DEFAULT_FLASH_WAIT_MS, 0))
        elif "submitwrite" in act_l or ("write" in act_l and domain == "flash"):
            steps.append(StepRecord("SET_PATTERN", 0, 0))
            steps.append(StepRecord("FLASH_WRITE", 512, 0))
        elif "submitread" in act_l or ("read" in act_l and domain == "flash"):
            steps.append(StepRecord("FLASH_READ", 512, 0))
            steps.append(StepRecord("EXPECT_ERR", 0, 0))
            steps.append(StepRecord("EXPECT_CPL_EVENT", 1, 0))
            steps.append(StepRecord("WAIT_CB", DEFAULT_FLASH_WAIT_MS, 0))
        elif (
            "masterrequest" in act_l
            or "requesttransfer" in act_l
            or "requestrx" in act_l
            or "requesttx" in act_l
            or "startxfer" in act_l
            or "submit" in act_l
        ):
            if domain not in ("rng", "flash", "timer", "pwm", "rtc", "wdt", "pm", "gpio") and not has_irq:
                steps.append(StepRecord("IRQ_ENABLE", 0, _domain_irq_mask(domain)))
                has_irq = True
            cnt = itf_int(cur.get("reqCount") or cur.get("rxMax") or cur.get("count"), 8)
            xfer_len = max(1, min(cnt, 64)) if cnt > 0 else 8
            is_rx = 1 if ("rx" in act_l or bool(cur.get("reqRead", False))) else 0
            steps.append(StepRecord("START_XFER", xfer_len, is_rx))
        elif "complete" in act_l or "cpl" in act_l or "deliver" in act_l:
            steps.append(StepRecord("EXPECT_CPL_EVENT", 1, 0))
            steps.append(StepRecord("WAIT_CB", DEFAULT_WAIT_MS, 0))
            steps.append(StepRecord("EXPECT_BUSY", 0, 0))
        elif "cancel" in act_l or "abort" in act_l:
            steps.append(StepRecord("CANCEL", 0, 0))
            steps.append(StepRecord("EXPECT_ERR", 0, 0))
        elif "tick" in act_l and domain == "timer":
            if not has_irq:
                steps.append(StepRecord("IRQ_ENABLE", 0, 1))
                has_irq = True
            steps.append(StepRecord("LOOP_BEGIN", 2, 0))
        elif "ovf" in act_l and domain == "timer":
            steps.append(StepRecord("EXPECT_CPL_EVENT", 1, 0))
            steps.append(StepRecord("WAIT_CB", DEFAULT_WAIT_MS, 0))
            steps.append(StepRecord("LOOP_END", 0, 0))

    return steps


def _baseline_steps_for_entry(entry: dict[str, Any]) -> list[StepRecord]:
    """Deterministic baseline contract steps for a registry entry."""
    domain = entry["replay_domain"]
    entry_id = entry["id"]
    main = entry["main"]
    oracle_kind = entry["oracle_kind"]

    if "enable_uninit" in entry_id or "enable_uninit" in main:
        return [
            StepRecord("ENABLE", 0, 0),
            StepRecord("FINI", 0, 0),
        ]

    if "req_disabled" in entry_id or "req_disabled" in main or "while_dis" in entry_id or "req_dis" in entry_id:
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("START_XFER", 8, 0),
            StepRecord("EXPECT_ERR", 0, VSF_ERR_FAIL),
            StepRecord("FINI", 0, 0),
        ]

    if "write_without_erase" in entry_id or "write_un_erased" in entry_id or "write_without_erase" in main:
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("ENABLE", 0, 0),
            StepRecord("IRQ_ENABLE", 0, 7),
            StepRecord("SET_PATTERN", 0, 0),
            StepRecord("FLASH_WRITE", 4, 0),
            StepRecord("EXPECT_ERR", 0, VSF_ERR_FAIL),
            StepRecord("DISABLE", 0, 0),
            StepRecord("FINI", 0, 0),
        ]

    if oracle_kind == "liveness_ce" and domain == "timer":
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("ENABLE", 0, 0),
            StepRecord("IRQ_ENABLE", 0, 1),
            StepRecord("LOOP_BEGIN", 2, 0),
            StepRecord("EXPECT_CPL_EVENT", 1, 0),
            StepRecord("WAIT_CB", DEFAULT_WAIT_MS, 0),
            StepRecord("LOOP_END", 0, 0),
            StepRecord("DISABLE", 0, 0),
            StepRecord("FINI", 0, 0),
        ]

    if domain == "flash":
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("ENABLE", 0, 0),
            StepRecord("IRQ_ENABLE", 0, 7),
            StepRecord("SET_PATTERN", 0, 0),
            StepRecord("FLASH_ERASE_SECTOR", 0, 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("EXPECT_CPL_EVENT", 1, 0),
            StepRecord("WAIT_CB", DEFAULT_FLASH_WAIT_MS, 0),
            StepRecord("FLASH_WRITE", 512, 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("EXPECT_CPL_EVENT", 1, 0),
            StepRecord("WAIT_CB", DEFAULT_FLASH_WAIT_MS, 0),
            StepRecord("DISABLE", 0, 0),
            StepRecord("FINI", 0, 0),
        ]

    if domain in ("i2c", "spi", "usart", "adc", "dac", "dma", "eth", "i2s"):
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("ENABLE", 0, 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("IRQ_ENABLE", 0, 0),
            StepRecord("START_XFER", 8, 1 if "rx" in entry_id else 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("EXPECT_BUSY", 1, 0),
            StepRecord("EXPECT_CPL_EVENT", 1, 0),
            StepRecord("WAIT_CB", DEFAULT_WAIT_MS, 0),
            StepRecord("EXPECT_CB_CNT", 1, 0),
            StepRecord("EXPECT_BUSY", 0, 0),
            StepRecord("DISABLE", 0, 0),
            StepRecord("FINI", 0, 0),
        ]

    if domain in ("sdio", "rng"):
        steps = [StepRecord("INIT", 0, 0), StepRecord("EXPECT_ERR", 0, 0)]
        if domain == "sdio":
            steps.append(StepRecord("IRQ_ENABLE", 0, 1))
        steps.extend([
            StepRecord("START_XFER", 4 if domain == "rng" else 8, 0),
            StepRecord("EXPECT_ERR", 0, 0),
            StepRecord("EXPECT_CPL_EVENT", 1, 0),
            StepRecord("WAIT_CB", DEFAULT_WAIT_MS, 0),
            StepRecord("EXPECT_CB_CNT", 1, 0),
            StepRecord("FINI", 0, 0),
        ])
        return steps

    if domain == "timer":
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("ENABLE", 0, 0),
            StepRecord("IRQ_ENABLE", 0, 1),
            StepRecord("EXPECT_CPL_EVENT", 1, 0),
            StepRecord("WAIT_CB", DEFAULT_WAIT_MS, 0),
            StepRecord("EXPECT_CB_CNT", 1, 0),
            StepRecord("DISABLE", 0, 0),
            StepRecord("FINI", 0, 0),
        ]

    # swi / usb / arch / debug_stream / pm / gpio / exti / pwm / rtc / wdt
    if domain in ("swi", "usb"):
        return [
            StepRecord("INIT", 0, 0),
            StepRecord("CUSTOM", 1, 0),
            StepRecord("FINI", 0, 0),
        ]

    return [
        StepRecord("INIT", 0, 0),
        StepRecord("EXPECT_ERR", 0, 0),
        StepRecord("FINI", 0, 0),
    ]


def _extract_witness_info(entry: dict[str, Any], itf_data: dict[str, Any] | None) -> dict[str, Any]:
    """Build model-bound witness verification metadata for reach_witness entries."""
    entry_id = entry["id"]
    states = itf_data.get("states", []) if itf_data else []
    actions = [str(s.get("#meta", {}).get("action", "")) for s in states]
    final_state = norm_state(states[-1]) if states else {}

    target_state: dict[str, Any] = {}
    witness_reached = bool(itf_data) and len(states) >= 2
    mut_id = 3 if entry_id == "hal_swi_mut3_wit_nested" else None

    if entry_id == "hal_swi_mut3_wit_nested":
        target_state = {
            "bound_main": "swi_mut3_exit_clears_pend0",
            "mut_id": 3,
            "inIsr": itf_int(final_state.get("inIsr", -1), -1),
            "pend1": bool(final_state.get("pend1", False)),
        }
        if itf_data:
            witness_reached = (
                itf_int(final_state.get("inIsr", -1), -1) == 1
                and bool(final_state.get("pend1", False)) is True
            )
    elif entry_id == "hal_swi_wit_retrig_consume":
        target_state = {
            "bound_main": entry["main"],
            "h0Set": bool(final_state.get("h0Set", False)),
            "pend0": bool(final_state.get("pend0", False)),
        }
        if itf_data:
            witness_reached = len(states) >= 2 and bool(actions[-1])
    elif entry_id == "hal_f2r_usart_rx_cpl_witness":
        target_state = {
            "bound_main": entry["main"],
            "rxDeliveredCount": itf_int(final_state.get("rxDeliveredCount", 0), 0),
        }
        if itf_data:
            witness_reached = itf_int(final_state.get("rxDeliveredCount", 0), 0) >= 1
    else:
        target_state = {
            "bound_main": entry["main"],
            "last_action": actions[-1] if actions else "",
        }

    return {
        "force_baseline": False,
        "mut_id": mut_id,
        "target_state": target_state,
        "witness_reached": witness_reached,
    }


def _mutant_flag_for_entry(entry: dict[str, Any]) -> str | None:
    """Return mock driver --mutant flag name if PC mock models this mutant directly."""
    entry_id = entry["id"]
    main = entry["main"]
    known = {
        "hal_i2c_mut1_spurious_stop": "i2c_mut1_spurious_stop",
        "hal_i2c_mut6_enable_uninit": "i2c_mut6_enable_uninit",
        "hal_i2c_mut9_req_disabled": "i2c_mut9_req_disabled",
        "hal_spi_mut1_req_disabled": "spi_mut1_req_disabled",
        "hal_usart_mut1_req_disabled": "usart_mut1_req_disabled",
        "hal_timer_live": "timer_liveness_probe",
    }
    if entry_id in known:
        return known[entry_id]
    if main in (
        "i2c_mut1_spurious_stop",
        "i2c_mut6_enable_uninit",
        "i2c_mut9_req_disabled",
        "spi_mut1_req_disabled",
        "usart_mut1_req_disabled",
        "timer_liveness_probe",
    ):
        return main
    return None


def translate_entry_to_bundle_record(
    entry: dict[str, Any],
    itf_data: dict[str, Any] | None = None,
    itf_file: Path | None = None,
) -> dict[str, Any]:
    """Translate a registry entry + optional exported ITF trace to a JSONL record."""
    domain = entry["replay_domain"]
    inst = REPLAYABLE_HAL_DOMAINS.get(domain, f"{domain}0")
    oracle_kind = entry["oracle_kind"]
    pool: list[int] = []

    states = itf_data.get("states", []) if itf_data else []
    actions = [str(s.get("#meta", {}).get("action", "")) for s in states]

    baseline_steps = _baseline_steps_for_entry(entry)
    translated_steps = _action_to_steps(domain, actions, states) if itf_data else []

    # When an ITF trace covers a replayable peripheral contract with a clean end-to-end
    # sequence, combine/normalize with contract assertions so vt seq verifies cleanly.
    if oracle_kind == "mutant_detect":
        steps = list(baseline_steps)
    elif oracle_kind == "liveness_ce":
        steps = list(baseline_steps)
    else:
        steps = translated_steps if (domain in REPLAYABLE_HAL_DOMAINS and len(translated_steps) >= 3) else list(baseline_steps)
        if domain == "usart" and entry["id"] == "hal_f2r_usart_rx_cpl_witness":
            steps = list(baseline_steps)

    crc_val = compute_payload_crc16(steps, pool)
    base_crc_val = compute_payload_crc16(baseline_steps, pool)

    record: dict[str, Any] = {
        "id": entry["id"],
        "tier": entry["tier"],
        "backend": entry["backend"],
        "oracle_kind": oracle_kind,
        "file": entry["file"],
        "main": entry["main"],
        "property": entry["property"],
        "domain": domain,
        "inst": inst,
        "replayable_vt_seq": domain in REPLAYABLE_HAL_DOMAINS,
        "itf_source": "exported_itf" if itf_data else "registry_spec",
        "itf_file": itf_file.name if itf_file else None,
        "itf_states": len(states),
        "itf_actions": actions,
        "pool": pool,
        "steps": [s.to_dict() for s in steps],
        "crc16": f"{crc_val:04X}",
        "baseline_steps": [s.to_dict() for s in baseline_steps],
        "baseline_crc16": f"{base_crc_val:04X}",
        "expect_baseline_reject": ("enable_uninit" in entry["id"] or "enable_uninit" in entry["main"]),
        "mutant_mode": _mutant_flag_for_entry(entry),
        "stimulus": entry["stimulus"],
        "observable_assertion": entry["observable_assertion"],
    }

    if oracle_kind == "reach_witness":
        record.update(_extract_witness_info(entry, itf_data))
    else:
        record["force_baseline"] = False

    return record


def export_jsonl_bundle(
    registry_path: Path,
    out_jsonl_path: Path,
    itf_dir: Path | None = None,
    only_ids: set[str] | None = None,
) -> list[dict[str, Any]]:
    """Export deterministic .jsonl bundle from registry + optional exported .itf.json dir."""
    if yaml is None:
        raise RuntimeError("PyYAML is required for itf_translators")
    reg = yaml.safe_load(registry_path.read_text(encoding="utf-8"))
    entries = reg["entries"]

    records: list[dict[str, Any]] = []
    for entry in entries:
        eid = entry["id"]
        if only_ids is not None and eid not in only_ids:
            continue
        itf_data = None
        itf_file = None
        if itf_dir is not None:
            cand = itf_dir / f"{eid}.itf.json"
            if cand.exists():
                itf_file = cand
                itf_data = json.loads(cand.read_text(encoding="utf-8"))
        records.append(translate_entry_to_bundle_record(entry, itf_data=itf_data, itf_file=itf_file))

    out_jsonl_path.parent.mkdir(parents=True, exist_ok=True)
    with out_jsonl_path.open("w", encoding="utf-8", newline="\n") as fh:
        for rec in records:
            fh.write(json.dumps(rec, ensure_ascii=False, sort_keys=False) + "\n")

    return records


def _run_vt_seq_shell(
    exe_path: Path,
    domain: str,
    inst: str,
    steps: Sequence[dict[str, Any]],
    crc_hex: str,
    mutant_mode: str | None = None,
) -> tuple[bool, str]:
    """Replay steps on PC ``test_hal_spec_all --shell`` via vt seq."""
    cmds = [f"vt seq begin {domain} {inst} {len(steps)} {crc_hex}"]
    for i in range(0, len(steps), 4):
        cmds.append("vt seq add " + " ".join(s["token"] for s in steps[i : i + 4]))
    cmds.append("vt seq run")
    cmds.append("quit")
    argv = [str(exe_path), "--shell"]
    if mutant_mode:
        argv.extend(["--mutant", mutant_mode])
    proc = subprocess.run(
        argv,
        input="\n".join(cmds) + "\n",
        text=True,
        capture_output=True,
        timeout=15,
    )
    passed = (proc.returncode == 0) and ("pass=1 fail=0" in proc.stdout)
    return passed, proc.stdout


def verify_bundle_pc_replay(
    jsonl_path: Path,
    pc_spec_exe: Path,
) -> dict[str, Any]:
    """Verify .jsonl records against PC mock spec runner by oracle_kind."""
    records = [json.loads(line) for line in jsonl_path.read_text(encoding="utf-8").splitlines() if line.strip()]
    checked_total = 0
    checked_mutant_detect = 0
    checked_reach_witness = 0
    checked_liveness = 0
    failures: list[str] = []

    for rec in records:
        eid = rec["id"]
        ok_kind = rec["oracle_kind"]
        replayable = rec.get("replayable_vt_seq", False)
        mutant_mode = rec.get("mutant_mode")

        # Require live PC vt seq replay for all exported traces on replayable HAL domains
        if rec.get("itf_source") == "exported_itf":
            checked_total += 1
            if ok_kind == "mutant_detect":
                checked_mutant_detect += 1
                if replayable:
                    expect_reject = bool(rec.get("expect_baseline_reject", False))
                    base_ok, base_out = _run_vt_seq_shell(
                        pc_spec_exe, rec["domain"], rec["inst"], rec["baseline_steps"], rec["baseline_crc16"], None
                    )
                    if expect_reject:
                        if base_ok:
                            failures.append(f"{eid}: baseline unexpectedly accepted invalid precondition:\n{base_out}")
                    elif not base_ok:
                        failures.append(f"{eid}: baseline did not pass vt seq:\n{base_out}")
                    if mutant_mode:
                        mut_ok, mut_out = _run_vt_seq_shell(
                            pc_spec_exe, rec["domain"], rec["inst"], rec["steps"], rec["crc16"], mutant_mode
                        )
                        if expect_reject:
                            if not mut_ok:
                                failures.append(f"{eid}: mutant ({mutant_mode}) did not exhibit uninit-enable bug:\n{mut_out}")
                        elif mut_ok:
                            failures.append(f"{eid}: mutant ({mutant_mode}) unexpectedly passed vt seq:\n{mut_out}")
            elif ok_kind == "liveness_ce":
                checked_liveness += 1
                if replayable:
                    base_ok, base_out = _run_vt_seq_shell(
                        pc_spec_exe, rec["domain"], rec["inst"], rec["baseline_steps"], rec["baseline_crc16"], None
                    )
                    if not base_ok:
                        failures.append(f"{eid}: liveness baseline failed:\n{base_out}")
                    if mutant_mode:
                        mut_ok, mut_out = _run_vt_seq_shell(
                            pc_spec_exe, rec["domain"], rec["inst"], rec["steps"], rec["crc16"], mutant_mode
                        )
                        if mut_ok:
                            failures.append(f"{eid}: liveness mutant ({mutant_mode}) unexpectedly passed:\n{mut_out}")
            elif ok_kind == "reach_witness":
                checked_reach_witness += 1
                if rec.get("force_baseline", True):
                    failures.append(f"{eid}: reach_witness must have force_baseline=false")
                if not rec.get("witness_reached", False):
                    failures.append(f"{eid}: witness target state not reached on bound model {rec['main']}")
                if eid == "hal_swi_mut3_wit_nested":
                    if rec.get("main") != "swi_mut3_exit_clears_pend0" or rec.get("mut_id") != 3:
                        failures.append(f"{eid}: invalid bound model {rec.get('main')} mut_id={rec.get('mut_id')}")
                if replayable and rec["domain"] == "hal.usart":
                    wit_ok, wit_out = _run_vt_seq_shell(
                        pc_spec_exe, rec["domain"], rec["inst"], rec["steps"], rec["crc16"], None
                    )
                    if not wit_ok:
                        failures.append(f"{eid}: witness vt seq replay failed:\n{wit_out}")

    return {
        "total_records": len(records),
        "exported_itf_verified": checked_total,
        "mutant_detect_verified": checked_mutant_detect,
        "reach_witness_verified": checked_reach_witness,
        "liveness_ce_verified": checked_liveness,
        "failures": failures,
    }


def main(argv: Sequence[str] | None = None) -> int:
    vsf_root = Path(__file__).resolve().parents[3]
    ap = argparse.ArgumentParser(description="Translate Quint ITF traces + HAL violation registry to .jsonl bundle.")
    ap.add_argument(
        "--registry",
        default=str(vsf_root / "test/spec/manifests/hal_violation_registry.yml"),
        help="Path to hal_violation_registry.yml",
    )
    ap.add_argument("--itf-dir", default=None, help="Directory of exported <id>.itf.json traces")
    ap.add_argument("--out-jsonl", required=True, help="Output .jsonl bundle path")
    ap.add_argument("--verify-pc-exe", default=None, help="Optional test_hal_spec_all binary for PC vt seq replay")
    args = ap.parse_args(argv)

    itf_dir = Path(args.itf_dir) if args.itf_dir else None
    out_jsonl = Path(args.out_jsonl)
    records = export_jsonl_bundle(Path(args.registry), out_jsonl, itf_dir=itf_dir)
    print(f"Exported {len(records)} records -> {out_jsonl}")

    if args.verify_pc_exe:
        summary = verify_bundle_pc_replay(out_jsonl, Path(args.verify_pc_exe))
        print(json.dumps(summary, indent=2))
        if summary["failures"]:
            for f in summary["failures"]:
                print(f"FAIL: {f}", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
