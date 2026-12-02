#!/usr/bin/env python3
"""
Quint ITF Trace -> Real C Driver Replay Runner.

Generates random execution traces from Quint specifications via `quint run --out-itf`,
translates state transitions in the ITF JSON into C driver API calls, and replays them
against the compiled C driver harness while asserting observable state equivalence.
"""
import argparse
import json
import os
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
            # Second segment submitted; in C driver, seg2 count is stored in bufCnt
            cnt2 = c_buf if c_buf > 0 else 1
            cmds.append(f"SUBMIT_SECOND {c_buf_rd} {cnt2}")
            cmds.append("CHECK 1")
        elif p_hw == "first" and c_hw == "second":
            # Transition from first -> second: write continuation uses HW_TX, read uses HW_CPL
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


def main():
    ap = argparse.ArgumentParser(description="Replay Quint ITF traces on real C HAL drivers.")
    ap.add_argument("--quint-bin", default="quint", help="Quint executable")
    ap.add_argument("--spec", default="test/quint/hal/i2c/mrequest_i2c.qnt", help="Quint spec file")
    ap.add_argument("--main", default="mrequest_i2c_fixed", help="Quint main module")
    ap.add_argument("--replay-bin", required=True, help="Compiled C replay binary")
    ap.add_argument("--traces", type=int, default=10, help="Number of ITF traces to generate and replay")
    ap.add_argument("--max-steps", type=int, default=100, help="Max steps per Quint trace")
    args = ap.parse_args()

    total_cmds = 0
    with tempfile.TemporaryDirectory(prefix="quint_itf_") as td:
        for seed in range(1, args.traces + 1):
            itf_path = os.path.join(td, f"trace_{seed}.itf.json")
            qcmd = [
                args.quint_bin, "run",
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

            cmds = translate_mrequest_i2c_itf(itf_data)
            payload = "\n".join(cmds) + "\n"
            rr = subprocess.run([args.replay_bin], input=payload, text=True, capture_output=True, timeout=15)
            if rr.returncode != 0:
                print(f"FAIL C replay seed={seed}: rc={rr.returncode}\n{rr.stdout}\n{rr.stderr}", file=sys.stderr)
                return 1
            total_cmds += len(cmds)
            print(f"[seed={seed:02d}] replayed {len(cmds)} commands -> {rr.stdout.strip()}")

    print(f"PASS Quint ITF -> C replay: {args.traces} traces, {total_cmds} commands verified with 0 divergences.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
