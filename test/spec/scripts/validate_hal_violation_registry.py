#!/usr/bin/env python3
"""Validate 182-entry stratified HAL violation registry against hal.yml."""

from __future__ import annotations

import argparse
import pathlib
import sys

import yaml

_HERE = pathlib.Path(__file__).resolve().parent
_REGISTRY_DIR = _HERE.parent / "registry"
_MANIFESTS = _HERE.parent / "manifests"
if str(_HERE) not in sys.path:
    sys.path.insert(0, str(_HERE))

import spec_regress as sr

EXPECTED_TIER_COUNTS = {
    "common_wrapper": 61,
    "debug_stream": 2,
    "cortex_m_systimer": 2,
    "periph_contract_conc": 84,
    "sdio_swi_usb_rng": 33,
}

EXPECTED_REACH_WITNESS_IDS = frozenset({
    "hal_f2r_usart_rx_cpl_witness",
    "hal_f2r_usart_rx_canceled_witness",
    "hal_swi_wit_retrig_consume",
    "hal_swi_mut3_wit_nested",
    "hal_usb_wit_cb_resub",
    "hal_usb_wit_reset_abort",
    "hal_usb_wit_ep0_ep1_coexist",
    "hal_swi_wit_oob",
})

PHASE_D1_LINK_PREFIXES = (
    "hal_spi_master_slave_link",
    "hal_i2c_master_slave_link",
    "hal_usart_duplex_link",
)

REQUIRED_FIELDS = (
    "id",
    "tier",
    "backend",
    "oracle_kind",
    "file",
    "main",
    "property",
    "replay_domain",
    "stimulus",
    "observable_assertion",
)


def validate_registry(
    registry_path: pathlib.Path | None = None,
    manifest_path: pathlib.Path | None = None,
) -> dict:
    reg_p = registry_path or (_REGISTRY_DIR / "hal_violation_registry.yml")
    reg_doc = yaml.safe_load(reg_p.read_text(encoding="utf-8"))
    if manifest_path is not None:
        man_p = manifest_path
        man_doc = sr.parse_manifest(str(man_p))
        man_entries = [sr.normalize_entry(e, man_doc.get("repo", "")) for e in man_doc.get("entries", [])]
    else:
        man_p = _HERE.parent / "quint" / "hal"
        all_entries = sr.load_entries_from_source(None, _HERE.parent / "quint", _HERE.parents[2])
        man_entries = [e for e in all_entries if e.get("suite") == "hal"]

    man_by_id = {e["id"]: e for e in man_entries}
    orig_viol_ids = {
        e["id"]
        for e in man_entries
        if e["expect"] == "violation" and not e["id"].startswith(PHASE_D1_LINK_PREFIXES)
    }
    if len(orig_viol_ids) != 182:
        raise AssertionError(f"Expected 182 original violation IDs in {man_p}, got {len(orig_viol_ids)}")

    reg_entries = reg_doc.get("entries", [])
    if len(reg_entries) != 182:
        raise AssertionError(f"Expected 182 registry entries, got {len(reg_entries)}")

    seen_ids: set[str] = set()
    dups: list[str] = []
    tier_counts: dict[str, int] = {}
    oracle_counts: dict[str, int] = {}
    witness_ids: set[str] = set()
    swi_mut3_entry = None

    for rec in reg_entries:
        for fld in REQUIRED_FIELDS:
            val = rec.get(fld)
            if not isinstance(val, str) or not val.strip():
                raise AssertionError(f"Entry {rec.get('id')!r} missing/empty required field {fld!r}")

        eid = rec["id"]
        if eid in seen_ids:
            dups.append(eid)
        seen_ids.add(eid)

        if eid not in man_by_id:
            raise AssertionError(f"Registry entry {eid!r} not found in {man_p}")
        man_e = man_by_id[eid]
        if man_e["expect"] != "violation":
            raise AssertionError(f"Registry entry {eid!r} has expect={man_e['expect']!r} in {man_p}")
        if rec["file"] != man_e["file"]:
            raise AssertionError(f"Entry {eid!r} file mismatch: {rec['file']!r} != {man_e['file']!r}")
        if rec["main"] != (man_e.get("main") or ""):
            raise AssertionError(f"Entry {eid!r} main mismatch: {rec['main']!r} != {man_e.get('main')!r}")

        tier = rec["tier"]
        tier_counts[tier] = tier_counts.get(tier, 0) + 1

        okind = rec["oracle_kind"]
        if okind not in ("mutant_detect", "reach_witness", "liveness_ce"):
            raise AssertionError(f"Entry {eid!r} invalid oracle_kind={okind!r}")
        oracle_counts[okind] = oracle_counts.get(okind, 0) + 1

        if okind == "reach_witness":
            witness_ids.add(eid)
        if eid == "hal_swi_mut3_wit_nested":
            swi_mut3_entry = rec

    if dups:
        raise AssertionError(f"Duplicate registry IDs: {dups}")

    missing = sorted(orig_viol_ids - seen_ids)
    extra = sorted(seen_ids - orig_viol_ids)
    if missing or extra:
        raise AssertionError(f"Registry ID mismatch: missing={missing}, extra={extra}")

    if tier_counts != EXPECTED_TIER_COUNTS:
        raise AssertionError(f"Tier breakdown mismatch: got {tier_counts}, expected {EXPECTED_TIER_COUNTS}")

    if witness_ids != EXPECTED_REACH_WITNESS_IDS:
        raise AssertionError(f"reach_witness set mismatch: got {sorted(witness_ids)}, expected {sorted(EXPECTED_REACH_WITNESS_IDS)}")

    if swi_mut3_entry is None:
        raise AssertionError("hal_swi_mut3_wit_nested missing")
    if swi_mut3_entry["oracle_kind"] != "reach_witness":
        raise AssertionError("hal_swi_mut3_wit_nested must have oracle_kind=reach_witness")
    if swi_mut3_entry["main"] != "swi_mut3_exit_clears_pend0":
        raise AssertionError(f"hal_swi_mut3_wit_nested main mismatch: {swi_mut3_entry['main']!r}")
    if swi_mut3_entry.get("mut_id") != 3 or swi_mut3_entry.get("force_baseline") is not False:
        raise AssertionError("hal_swi_mut3_wit_nested must bind mut_id=3 and force_baseline=False")

    return {
        "total": len(reg_entries),
        "tier_counts": tier_counts,
        "oracle_counts": oracle_counts,
        "reach_witness_ids": sorted(witness_ids),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Validate 182-entry HAL violation registry.")
    ap.add_argument("--registry", type=pathlib.Path, default=None)
    ap.add_argument("--manifest", type=pathlib.Path, default=None)
    args = ap.parse_args()
    summary = validate_registry(args.registry, args.manifest)
    print(
        f"PASS hal_violation_registry: {summary['total']}/182 entries "
        f"tiers={summary['tier_counts']} oracles={summary['oracle_counts']}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
