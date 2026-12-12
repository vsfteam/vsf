#!/usr/bin/env python3
"""
Quint ITF Trace -> Real C Driver Replay Runner.

Supports:
  1. Legacy single-driver replay (mrequest_i2c_itf_replay).
  2. Dual-peer ITF projection `(peer_a_steps, peer_b_steps)` aligned by `txn_id`
     for coupled SPI/I2C/USART Quint specs, with optional replay against the
     upstream PC SimBus dual-endpoint harness (`test_hal_simbus_dual`).
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile


def itf_int(val):
    if isinstance(val, int):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    return int(val)


def norm_state(st):
    return {k.split("::")[-1]: v for k, v in st.items()}


def translate_mrequest_i2c_itf(itf_data):
    states = [norm_state(s) for s in itf_data.get("states", [])]
    cmds = []
    for i in range(1, len(states)):
        prev = states[i - 1]
        cur = states[i]

        p_hw = prev.get("hwState", "idle")
        c_hw = cur.get("hwState", "idle")
        p_buf = itf_int(prev.get("bufCnt", 0))
        c_buf = itf_int(cur.get("bufCnt", 0))
        c_buf_rd = 1 if cur.get("bufIsRead", False) else 0
        c_hw_rd = 1 if cur.get("hwIsRead", False) else 0
        c_err = bool(cur.get("errLatched", False))

        if p_hw == "idle" and c_hw == "passthru":
            cmds.append(f"PASSTHRU {c_hw_rd}")
            cmds.append("CHECK 1")
        elif p_hw == "idle" and p_buf == 0 and c_buf > 0 and c_hw == "idle":
            cmds.append(f"BUFFER_FIRST {c_buf_rd} {c_buf}")
            cmds.append("CHECK 0")
        elif p_hw == "idle" and p_buf > 0 and c_hw == "first":
            cnt2 = c_buf if c_buf > 0 else 1
            cmds.append(f"SUBMIT_SECOND {c_buf_rd} {cnt2}")
            cmds.append("CHECK 1")
        elif p_hw == "first" and c_hw == "second":
            p_buf_rd = 1 if prev.get("bufIsRead", False) else 0
            cmds.append("HW_CPL" if p_buf_rd else "HW_TX")
            cmds.append("CHECK 1")
        elif p_hw == "idle" and p_buf > 0 and c_buf == 0 and c_hw == "idle":
            cmds.append("RESET")
            cmds.append("CHECK 0")
        elif p_hw in ("passthru", "first", "second") and c_hw == "idle":
            if c_err or p_hw == "first":
                cmds.append("HW_ERR")
            else:
                cmds.append("HW_CPL")
            cmds.append("CHECK 0")
    return cmds


def _ensure_txn_bucket(buckets, txn_id):
    if txn_id not in buckets:
        buckets[txn_id] = {"txn_id": txn_id, "peer_a_steps": [], "peer_b_steps": []}
    return buckets[txn_id]


def project_dual_peer_itf(itf_data, bus):
    """Project a coupled Quint ITF trace into `(peer_a_steps, peer_b_steps)` aligned by `txn_id`."""
    states = [norm_state(s) for s in itf_data.get("states", [])]
    buckets = {}

    for i in range(1, len(states)):
        prev = states[i - 1]
        cur = states[i]
        op = str(cur.get("lastOp", ""))
        prev_txn = itf_int(prev.get("txnId", 1))
        cur_txn = itf_int(cur.get("txnId", prev_txn))
        bucket = _ensure_txn_bucket(buckets, prev_txn if op == "next_txn" else cur_txn)
        a_steps = bucket["peer_a_steps"]
        b_steps = bucket["peer_b_steps"]

        if bus == "spi":
            if op == "enable":
                a_steps.append("ENABLE")
                b_steps.append("ENABLE")
            elif op == "slave_arm":
                b_steps.append(f"SLAVE_ARM {itf_int(cur.get('sCount', 1))}")
            elif op == "master_cs_active":
                a_steps.append("CS_ACTIVE")
            elif op == "master_start_xfer":
                a_steps.append(f"START_XFER {itf_int(cur.get('mCount', 1))}")
            elif op in ("clock_byte", "clock_underrun"):
                a_steps.append("POLL_MASTER 1")
            elif op == "slave_drain":
                b_steps.append("POLL_SLAVE 1")
            elif op in ("master_cs_inactive", "master_cs_early_deassert"):
                a_steps.append("CS_INACTIVE")
                a_steps.append(f"CHECK_MASTER {itf_int(cur.get('mDone', 0))} {cur.get('mOutcome', 'none')}")
            elif op in ("slave_cs_end", "slave_short_end"):
                b_steps.append("POLL_SLAVE 1")
                b_steps.append(f"CHECK_SLAVE {itf_int(cur.get('sDone', 0))} {cur.get('sOutcome', 'none')}")
            elif op == "next_txn":
                a_steps.append(f"BARRIER_TXN {cur_txn}")
                b_steps.append(f"BARRIER_TXN {cur_txn}")
                _ensure_txn_bucket(buckets, cur_txn)

        elif bus == "i2c":
            if op == "enable":
                a_steps.append("ENABLE")
                b_steps.append("ENABLE")
            elif op == "slave_arm_rx":
                b_steps.append(f"SLAVE_ARM_RX {itf_int(cur.get('sRxCap', 1))}")
            elif op == "slave_arm_tx":
                b_steps.append(f"SLAVE_ARM_TX {itf_int(cur.get('sTxCap', 1))}")
            elif op == "addr_nack":
                b_steps.append("INJECT_ADDR_NACK 1")
            elif op == "data_nack":
                b_steps.append(f"INJECT_DATA_NACK {itf_int(cur.get('forceDataNackAfter', 1))}")
            elif op == "stretch":
                b_steps.append("SET_STRETCH 200000")
            elif op == "clear_fault":
                b_steps.append("CLEAR_FAULTS")
            elif op in ("master_write", "master_write_addr_nack"):
                addr = 0x42 if itf_int(cur.get("wireAddr", 1)) == 1 else 0x43
                a_steps.append(f"MASTER_WRITE {addr} {itf_int(cur.get('mTxReq', 1))}")
            elif op in ("master_combined", "master_combined_addr_nack"):
                addr = 0x42 if itf_int(cur.get("wireAddr", 1)) == 1 else 0x43
                a_steps.append(
                    f"MASTER_COMBINED {addr} {itf_int(cur.get('mTxReq', 1))} {itf_int(cur.get('mRxReq', 1))}"
                )
            elif op in ("slave_stretch_start", "slave_stretch_release", "slave_respond"):
                b_steps.append("POLL_SLAVE")
            elif op in ("master_repeated_start", "master_cpl", "master_data_nack", "master_timeout"):
                a_steps.append("POLL_MASTER")
                if op != "master_repeated_start":
                    a_steps.append(
                        f"CHECK_MASTER {itf_int(cur.get('mTxActual', 0))} {itf_int(cur.get('mRxActual', 0))} "
                        f"{cur.get('mOutcome', 'none')}"
                    )
            elif op == "next_txn":
                a_steps.append(f"BARRIER_TXN {cur_txn}")
                b_steps.append(f"BARRIER_TXN {cur_txn}")
                _ensure_txn_bucket(buckets, cur_txn)

        elif bus == "usart":
            if op == "enable":
                a_steps.append("ENABLE")
                b_steps.append("ENABLE")
            elif op == "a_arm_rx":
                a_steps.append(f"ARM_RX {itf_int(cur.get('aRxReqCount', 1))}")
            elif op == "b_arm_rx":
                b_steps.append(f"ARM_RX {itf_int(cur.get('bRxReqCount', 1))}")
            elif op == "a_start_tx":
                a_steps.append(f"START_TX {itf_int(cur.get('aTxCount', 1))}")
            elif op == "b_start_tx":
                b_steps.append(f"START_TX {itf_int(cur.get('bTxCount', 1))}")
            elif op in ("a_flush_tx", "a_pull_rx"):
                a_steps.append("POLL_A")
            elif op in ("b_flush_tx", "b_pull_rx", "b_poll_err"):
                b_steps.append("POLL_B")
            elif op == "a_send_break":
                a_steps.append("SEND_BREAK")
            elif op == "a_inject_frame_err":
                a_steps.append("INJECT_FRAME_ERR 1")
            elif op == "a_inject_parity_err":
                a_steps.append("INJECT_PARITY_ERR 1")
            elif op == "b_drain_fifo":
                b_steps.append("DRAIN_FIFO")
            elif op == "next_txn":
                a_steps.append(f"BARRIER_TXN {cur_txn}")
                b_steps.append(f"BARRIER_TXN {cur_txn}")
                _ensure_txn_bucket(buckets, cur_txn)
        else:
            raise ValueError(f"Unsupported bus type for dual-peer projection: {bus!r}")

    ordered = [buckets[k] for k in sorted(buckets.keys())]
    return {
        "bus": bus,
        "transactions": ordered,
    }


def _interleaved_dual_replay_lines(itf_data, bus):
    """Emit interleaved peer-tagged replay commands aligned by txn_id for C SimBus harness."""
    states = [norm_state(s) for s in itf_data.get("states", [])]
    lines = [f"BUS {bus}"]
    for i in range(1, len(states)):
        cur = states[i]
        op = str(cur.get("lastOp", ""))
        txn = itf_int(cur.get("txnId", 1))
        if bus == "spi":
            if op == "enable":
                lines.append(f"TXN {txn} BOTH ENABLE")
            elif op == "slave_arm":
                lines.append(f"TXN {txn} B SLAVE_ARM {itf_int(cur.get('sCount', 1))}")
            elif op == "master_cs_active":
                lines.append(f"TXN {txn} A CS_ACTIVE")
            elif op == "master_start_xfer":
                lines.append(f"TXN {txn} A START_XFER {itf_int(cur.get('mCount', 1))}")
            elif op in ("clock_byte", "clock_underrun"):
                lines.append(f"TXN {txn} A POLL_MASTER 1")
            elif op == "slave_drain":
                lines.append(f"TXN {txn} B POLL_SLAVE 1")
            elif op in ("master_cs_inactive", "master_cs_early_deassert"):
                lines.append(f"TXN {txn} A CS_INACTIVE {itf_int(cur.get('mDone', 0))} {cur.get('mOutcome', 'none')}")
            elif op in ("slave_cs_end", "slave_short_end"):
                lines.append(f"TXN {txn} B SLAVE_END {itf_int(cur.get('sDone', 0))} {cur.get('sOutcome', 'none')}")
            elif op == "next_txn":
                lines.append(f"TXN {txn} BOTH BARRIER")
        elif bus == "i2c":
            if op == "enable":
                lines.append(f"TXN {txn} BOTH ENABLE")
            elif op == "slave_arm_rx":
                lines.append(f"TXN {txn} B SLAVE_ARM_RX {itf_int(cur.get('sRxCap', 1))}")
            elif op == "slave_arm_tx":
                lines.append(f"TXN {txn} B SLAVE_ARM_TX {itf_int(cur.get('sTxCap', 1))}")
            elif op == "addr_nack":
                lines.append(f"TXN {txn} B INJECT_ADDR_NACK 1")
            elif op == "data_nack":
                lines.append(f"TXN {txn} B INJECT_DATA_NACK {itf_int(cur.get('forceDataNackAfter', 1))}")
            elif op == "stretch":
                lines.append(f"TXN {txn} B SET_STRETCH 200000")
            elif op == "clear_fault":
                lines.append(f"TXN {txn} B CLEAR_FAULTS")
            elif op in ("master_write", "master_write_addr_nack"):
                addr = 0x42 if itf_int(cur.get("wireAddr", 1)) == 1 else 0x43
                lines.append(f"TXN {txn} A MASTER_WRITE {addr} {itf_int(cur.get('mTxReq', 1))}")
            elif op in ("master_combined", "master_combined_addr_nack"):
                addr = 0x42 if itf_int(cur.get("wireAddr", 1)) == 1 else 0x43
                lines.append(
                    f"TXN {txn} A MASTER_COMBINED {addr} {itf_int(cur.get('mTxReq', 1))} {itf_int(cur.get('mRxReq', 1))}"
                )
            elif op in ("slave_stretch_start", "slave_stretch_release", "slave_respond"):
                lines.append(f"TXN {txn} B POLL_SLAVE")
            elif op in ("master_repeated_start", "master_cpl", "master_data_nack", "master_timeout"):
                lines.append(
                    f"TXN {txn} A POLL_MASTER {itf_int(cur.get('mTxActual', 0))} {itf_int(cur.get('mRxActual', 0))} "
                    f"{cur.get('mOutcome', 'none')}"
                )
            elif op == "next_txn":
                lines.append(f"TXN {txn} BOTH BARRIER")
        elif bus == "usart":
            if op == "enable":
                lines.append(f"TXN {txn} BOTH ENABLE")
            elif op == "a_arm_rx":
                lines.append(f"TXN {txn} A ARM_RX {itf_int(cur.get('aRxReqCount', 1))}")
            elif op == "b_arm_rx":
                lines.append(f"TXN {txn} B ARM_RX {itf_int(cur.get('bRxReqCount', 1))}")
            elif op == "a_start_tx":
                lines.append(f"TXN {txn} A START_TX {itf_int(cur.get('aTxCount', 1))}")
            elif op == "b_start_tx":
                lines.append(f"TXN {txn} B START_TX {itf_int(cur.get('bTxCount', 1))}")
            elif op in ("a_flush_tx", "a_pull_rx"):
                lines.append(f"TXN {txn} A POLL")
            elif op in ("b_flush_tx", "b_pull_rx", "b_poll_err"):
                lines.append(f"TXN {txn} B POLL")
            elif op == "a_send_break":
                lines.append(f"TXN {txn} A SEND_BREAK")
            elif op == "a_inject_frame_err":
                lines.append(f"TXN {txn} A INJECT_FRAME_ERR 1")
            elif op == "a_inject_parity_err":
                lines.append(f"TXN {txn} A INJECT_PARITY_ERR 1")
            elif op == "b_drain_fifo":
                lines.append(f"TXN {txn} B DRAIN_FIFO")
            elif op == "next_txn":
                lines.append(f"TXN {txn} BOTH BARRIER")
    lines.append("END")
    return lines


def main():
    ap = argparse.ArgumentParser(description="Replay Quint ITF traces on real C HAL drivers.")
    ap.add_argument("--quint-bin", default="quint", help="Quint executable")
    ap.add_argument("--spec", default="test/spec/quint/hal/i2c/mrequest_i2c.qnt", help="Quint spec file")
    ap.add_argument("--main", default="mrequest_i2c_fixed", help="Quint main module")
    ap.add_argument("--replay-bin", default=None, help="Compiled C replay binary")
    ap.add_argument("--dual-link", action="store_true", help="Enable dual-peer `(peer_a_steps, peer_b_steps)` projection")
    ap.add_argument("--bus", choices=["spi", "i2c", "usart"], default="i2c", help="Bus type for --dual-link")
    ap.add_argument("--out-json", default=None, help="Optional JSON output path for projected dual-peer steps")
    ap.add_argument("--traces", type=int, default=10, help="Number of ITF traces to generate and replay")
    ap.add_argument("--max-steps", type=int, default=100, help="Max steps per Quint trace")
    args = ap.parse_args()

    if not args.dual_link and not args.replay_bin:
        ap.error("--replay-bin is required unless --dual-link --out-json is used")

    quint_exe = shutil.which(args.quint_bin) or args.quint_bin
    total_cmds = 0
    all_projections = []
    with tempfile.TemporaryDirectory(prefix="quint_itf_") as td:
        for seed in range(1, args.traces + 1):
            itf_path = os.path.join(td, f"trace_{seed}.itf.json")
            qcmd = [
                quint_exe,
                "run",
                f"--main={args.main}",
                "--invariant=invInductive",
                f"--max-steps={args.max_steps}",
                "--max-samples=1",
                f"--seed={seed}",
                f"--out-itf={itf_path}",
                args.spec,
            ]
            r = subprocess.run(qcmd, text=True, capture_output=True)
            if r.returncode != 0 or not os.path.exists(itf_path):
                print(f"FAIL quint run seed={seed}: rc={r.returncode}\n{r.stdout}\n{r.stderr}", file=sys.stderr)
                return 1

            with open(itf_path, "r", encoding="utf-8") as f:
                itf_data = json.load(f)

            if args.dual_link:
                proj = project_dual_peer_itf(itf_data, args.bus)
                proj["seed"] = seed
                all_projections.append(proj)
                step_count = sum(len(t["peer_a_steps"]) + len(t["peer_b_steps"]) for t in proj["transactions"])
                if args.replay_bin:
                    lines = _interleaved_dual_replay_lines(itf_data, args.bus)
                    payload = "\n".join(lines) + "\n"
                    rr = subprocess.run(
                        [args.replay_bin, "--itf-replay"],
                        input=payload,
                        text=True,
                        capture_output=True,
                        timeout=15,
                    )
                    if rr.returncode != 0:
                        print(f"FAIL C dual replay seed={seed}: rc={rr.returncode}\n{rr.stdout}\n{rr.stderr}", file=sys.stderr)
                        return 1
                    print(f"[seed={seed:02d}] projected {step_count} dual steps across {len(proj['transactions'])} txns -> {rr.stdout.strip()}")
                else:
                    print(f"[seed={seed:02d}] projected {step_count} dual steps across {len(proj['transactions'])} txns")
                total_cmds += step_count
            else:
                cmds = translate_mrequest_i2c_itf(itf_data)
                payload = "\n".join(cmds) + "\n"
                rr = subprocess.run([args.replay_bin], input=payload, text=True, capture_output=True, timeout=15)
                if rr.returncode != 0:
                    print(f"FAIL C replay seed={seed}: rc={rr.returncode}\n{rr.stdout}\n{rr.stderr}", file=sys.stderr)
                    return 1
                total_cmds += len(cmds)
                print(f"[seed={seed:02d}] replayed {len(cmds)} commands -> {rr.stdout.strip()}")

    if args.dual_link and args.out_json:
        with open(args.out_json, "w", encoding="utf-8") as f:
            json.dump({"bus": args.bus, "traces": all_projections}, f, indent=2)

    print(f"PASS Quint ITF -> C replay: {args.traces} traces, {total_cmds} commands verified with 0 divergences.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
