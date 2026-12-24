#!/usr/bin/env python3
"""
Official USB-IF Standard Quint ITF Trace -> Real USB/IP VSF C-Code Replay.

Generates live ITF traces from official USB-IF standard Quint specifications:
  - DFU 1.1:     test/spec/quint/component/usb/device/class/DFU/vsf_usbd_dfu_std.qnt
  - HID 1.11:    test/spec/quint/component/usb/device/class/HID/vsf_usbd_hid_std.qnt
  - MSC BOT 1.0: test/spec/quint/component/usb/device/class/MSC/vsf_usbd_msc_std.qnt

Feeds every control request and endpoint transfer over real USB/IP TCP loopback
to the compiled VSF USB/IP device binaries, comparing RET_SUBMIT status
(0 = ACK vs != 0 = STALL), returned bytes, and class state step-by-step against
the USB-IF Quint oracle.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
from dataclasses import dataclass, asdict
from pathlib import Path
from typing import Any


def itf_int(val: Any) -> int:
    if isinstance(val, int):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    return int(val)


def norm_state(st: dict[str, Any]) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for k, v in st.items():
        short = k.split("::")[-1]
        out[short] = v
    if "s" in out and isinstance(out["s"], dict):
        return out["s"]
    return out


def _u16le(b: bytes, off: int) -> int:
    return struct.unpack_from("<H", b, off)[0]


def _u32le(b: bytes, off: int) -> int:
    return struct.unpack_from("<I", b, off)[0]


@dataclass
class Divergence:
    protocol: str
    seed: int
    step: int
    bug_id: str
    summary: str
    expected: str
    actual: str
    request_desc: str


class UsbipReplayProc:
    def __init__(self, exe: str) -> None:
        self.exe = exe
        self.proc: subprocess.Popen[str] | None = None
        self.stderr_tail: list[str] = []

    def start(self) -> None:
        self.stop()
        self.proc = subprocess.Popen(
            [self.exe, "--itf-replay"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
            bufsize=1,
        )
        assert self.proc.stdout is not None
        ready = self.proc.stdout.readline().strip()
        if not ready.startswith("READY "):
            err = self._drain_stderr()
            raise RuntimeError(f"Failed to start {self.exe} --itf-replay: got {ready!r}\n{err}")

    def _drain_stderr(self) -> str:
        if self.proc is None or self.proc.stderr is None:
            return ""
        try:
            _, err = self.proc.communicate(timeout=1.0)
            return err.strip()
        except subprocess.TimeoutExpired:
            return ""

    def cmd(self, line: str, timeout_s: float = 10.0) -> str:
        if self.proc is None or self.proc.stdin is None or self.proc.stdout is None:
            raise RuntimeError("Process not running")
        if self.proc.poll() is not None:
            err = self._drain_stderr()
            raise ChildProcessError(f"Process exited rc={self.proc.returncode}: {err}")
        out_box: list[str] = []

        def _reader() -> None:
            assert self.proc is not None and self.proc.stdout is not None
            out_box.append(self.proc.stdout.readline())

        try:
            self.proc.stdin.write(line + "\n")
            self.proc.stdin.flush()
            t = threading.Thread(target=_reader, daemon=True)
            t.start()
            t.join(timeout_s)
            if t.is_alive():
                self.proc.kill()
                raise ChildProcessError(f"Command timed out after {timeout_s}s: {line}")
            resp = out_box[0] if out_box else ""
        except BrokenPipeError as exc:
            err = self._drain_stderr()
            raise ChildProcessError(f"Broken pipe ({exc}): {err}") from exc
        if not resp:
            rc = self.proc.wait(timeout=2.0)
            err = self.proc.stderr.read() if self.proc.stderr else ""
            raise ChildProcessError(f"EOF from target (rc={rc}): {err.strip()}")
        return resp.strip()

    def stop(self) -> None:
        if self.proc is not None:
            try:
                if self.proc.poll() is None and self.proc.stdin:
                    self.proc.stdin.write("QUIT\n")
                    self.proc.stdin.flush()
                    self.proc.wait(timeout=2.0)
            except Exception:
                self.proc.kill()
                self.proc.wait(timeout=2.0)
            finally:
                self.proc = None


def parse_res(resp: str) -> tuple[int, int, bytes]:
    m = re.match(r"^RES status=(-?\d+) len=(\d+) data=(\S+)$", resp)
    if not m:
        raise RuntimeError(f"Unexpected RES line: {resp!r}")
    status = int(m.group(1))
    length = int(m.group(2))
    data_hex = m.group(3)
    data = b"" if data_hex == "-" else bytes.fromhex(data_hex)
    return status, length, data


def parse_kv(resp: str, prefix: str) -> dict[str, int]:
    if not resp.startswith(prefix):
        raise RuntimeError(f"Expected {prefix!r}, got {resp!r}")
    out: dict[str, int] = {}
    for tok in resp[len(prefix):].strip().split():
        k, v = tok.split("=", 1)
        out[k] = int(v)
    return out


def classify_dfu_bug(prev: dict[str, Any], cur: dict[str, Any], actual_ack: bool,
                     state_map: dict[str, int] | None, resp_data: bytes) -> str:
    req = itf_int(cur["bRequest"])
    wl = itf_int(cur["wLength"])
    wv = itf_int(cur["wValue"])
    prev_st = itf_int(prev["bState"])
    if req == 1 and wl > 64 and actual_ack:
        return "dfu_oversize_dnload_accepted"
    if req == 1 and wl == 0 and prev_st == 2 and actual_ack:
        return "dfu_zero_dnload_in_dfuidle"
    if req == 1 and prev_st not in (2, 5) and actual_ack:
        return "dfu_dnload_in_invalid_state"
    if req == 2 and not actual_ack and bool(cur["expectAck"]):
        return "dfu_upload_unimplemented"
    if req == 4 and prev_st != 10 and actual_ack:
        return "dfu_clrstatus_in_non_error_state"
    if req == 6 and prev_st == 10 and actual_ack:
        return "dfu_abort_in_dfuerror"
    if req in (3, 5) and prev_st in (4, 7, 8) and actual_ack:
        return "dfu_status_or_state_in_busy_manifest"
    if req in (3, 4, 5, 6) and (wl != (6 if req == 3 else (1 if req == 5 else 0)) or wv != 0) and actual_ack:
        return "dfu_ignores_wvalue_wlength"
    if req == 3 and bool(cur["expectAck"]) and actual_ack and len(resp_data) == 6:
        exp_st = itf_int(cur["expectRespState"])
        if resp_data[4] != exp_st:
            return "dfu_stale_getstatus_response"
    if not bool(cur["expectAck"]) and not actual_ack and state_map is not None:
        if state_map.get("bState") != 10 or state_map.get("bStatus") != 15:
            return "dfu_stall_no_dfuerror_transition"
    if state_map is not None and state_map.get("block_idx") != itf_int(cur["blockIdx"]):
        return "dfu_abort_or_clrstatus_keeps_block_idx"
    if not bool(cur["expectAck"]) and actual_ack:
        return "dfu_unexpected_ack"
    if bool(cur["expectAck"]) and not actual_ack:
        return "dfu_unexpected_stall"
    return "dfu_state_mismatch"


def replay_dfu_trace(proc: UsbipReplayProc, states: list[dict[str, Any]], seed: int,
                     continue_on_bug: bool = True) -> tuple[int, list[Divergence]]:
    divs: list[Divergence] = []
    steps = 0
    state_diverged = False
    for idx in range(1, len(states)):
        prev = states[idx - 1]
        cur = states[idx]
        op = str(cur["opKind"])
        steps += 1
        if op == "CTRL":
            rt = itf_int(cur["bmRequestType"])
            req = itf_int(cur["bRequest"])
            wv = itf_int(cur["wValue"])
            wi = itf_int(cur["wIndex"])
            wl = itf_int(cur["wLength"])
            exp_ack = bool(cur["expectAck"])
            exp_len = itf_int(cur["expectDataLen"])
            exp_resp_st = itf_int(cur["expectRespState"])
            payload = ("a5" * min(wl, 256)) if ((rt & 0x80) == 0 and wl > 0) else "-"
            status, rlen, rdata = parse_res(proc.cmd(f"CTRL {rt:02x} {req:02x} {wv:04x} {wi:04x} {wl} {payload}"))
            st_map = parse_kv(proc.cmd("STATE"), "STATE")
            act_ack = (status == 0)
            req_desc = f"DFU CTRL rt=0x{rt:02x} req=0x{req:02x} wVal={wv} wLen={wl} (prev_bState={itf_int(prev['bState'])})"
            if not state_diverged and act_ack != exp_ack:
                bug_id = classify_dfu_bug(prev, cur, act_ack, st_map, rdata)
                divs.append(Divergence("dfu", seed, idx, bug_id, "EP0 ACK/STALL mismatch",
                                       f"ack={exp_ack}", f"ack={act_ack} (status={status})", req_desc))
                if not continue_on_bug:
                    return steps, divs
            elif req == 1 and wl > 64 and act_ack:
                divs.append(Divergence("dfu", seed, idx, "dfu_oversize_dnload_accepted",
                                       "EP0 ACK/STALL mismatch (oversize DFU_DNLOAD)",
                                       "ack=False", f"ack=True (status={status})", req_desc))
                if not continue_on_bug:
                    return steps, divs
            elif not state_diverged and exp_ack and (rt & 0x80) != 0 and rlen != exp_len:
                divs.append(Divergence("dfu", seed, idx, "dfu_data_len_mismatch", "EP0 IN length mismatch",
                                       f"len={exp_len}", f"len={rlen}", req_desc))
                if not continue_on_bug:
                    return steps, divs
            elif not state_diverged and exp_ack and exp_resp_st >= 0:
                got_st = rdata[4] if (req == 3 and len(rdata) >= 5) else (rdata[0] if len(rdata) >= 1 else -1)
                if got_st != exp_resp_st:
                    bug_id = classify_dfu_bug(prev, cur, act_ack, st_map, rdata)
                    divs.append(Divergence("dfu", seed, idx, bug_id, "DFU response bState mismatch",
                                           f"resp_bState={exp_resp_st}", f"resp_bState={got_st}", req_desc))
                    if not continue_on_bug:
                        return steps, divs
            if not state_diverged and (st_map["bState"] != itf_int(cur["bState"]) or st_map["block_idx"] != itf_int(cur["blockIdx"])):
                bug_id = classify_dfu_bug(prev, cur, act_ack, st_map, rdata)
                divs.append(Divergence(
                    "dfu", seed, idx, bug_id, "DFU internal state mismatch",
                    f"bState={itf_int(cur['bState'])},block={itf_int(cur['blockIdx'])}",
                    f"bState={st_map['bState']},bStatus={st_map['bStatus']},block={st_map['block_idx']}",
                    req_desc,
                ))
                state_diverged = True
                if not continue_on_bug:
                    return steps, divs
            if st_map["bState"] != itf_int(cur["bState"]):
                state_diverged = True
        elif op == "COMPLETE_OP":
            ok = 1 if itf_int(cur["wValue"]) != 0 else 0
            resp = proc.cmd(f"DFU_COMPLETE {ok}")
            if resp != "OK DFU_COMPLETE":
                raise RuntimeError(f"DFU_COMPLETE failed: {resp!r}")
            st_map = parse_kv(proc.cmd("STATE"), "STATE")
            if not state_diverged and st_map["bState"] != itf_int(cur["bState"]):
                divs.append(Divergence(
                    "dfu", seed, idx, "dfu_complete_state_mismatch", "DFU state mismatch after completeOp",
                    f"bState={itf_int(cur['bState'])}", f"bState={st_map['bState']}", f"DFU_COMPLETE ok={ok}",
                ))
                state_diverged = True
                if not continue_on_bug:
                    return steps, divs
    return steps, divs


def classify_hid_bug(cur: dict[str, Any], actual_ack: bool, rlen: int, rdata: bytes) -> str:
    req = itf_int(cur["bRequest"])
    wv = itf_int(cur["wValue"])
    wl = itf_int(cur["wLength"])
    exp_ack = bool(cur["expectAck"])
    if req == 0x02:
        if (wv >> 8) == 0 and wl == 1 and exp_ack and not actual_ack:
            return "hid_get_idle_rejects_standard_wvalue_hi0"
        if (wv >> 8) != 0 and not exp_ack and actual_ack:
            return "hid_get_idle_accepts_nonstandard_wvalue_hi"
    if req == 0x0B:
        if wl == 0 and wv in (0, 1) and exp_ack and not actual_ack:
            return "hid_set_protocol_rejects_standard_wlength0"
        if wl == 1 and not exp_ack and actual_ack:
            return "hid_set_protocol_accepts_nonstandard_wlength1"
    if req == 0x03 and exp_ack and actual_ack and rlen >= 1 and rdata[0] != itf_int(cur["expectByte0"]):
        return "hid_get_protocol_default_not_report"
    if req == 0x09 and wl > 16 and not exp_ack and actual_ack:
        return "hid_set_report_accepts_oversize_wlength"
    if req == 0x0A and wv & 0xFF not in (0, 1) and not exp_ack and actual_ack:
        return "hid_set_idle_accepts_unknown_report_id"
    if req in (0x01, 0x09) and wl == 0 and not exp_ack and actual_ack:
        return "hid_report_req_accepts_zero_wlength"
    if exp_ack and not actual_ack:
        return "hid_unexpected_stall"
    if not exp_ack and actual_ack:
        return "hid_unexpected_ack"
    return "hid_data_mismatch"


def replay_hid_trace(proc: UsbipReplayProc, states: list[dict[str, Any]], seed: int,
                     continue_on_bug: bool = True) -> tuple[int, list[Divergence]]:
    divs: list[Divergence] = []
    steps = 0
    for idx in range(1, len(states)):
        cur = states[idx]
        op = str(cur["opKind"])
        steps += 1
        if op == "CTRL":
            rt = itf_int(cur["bmRequestType"])
            req = itf_int(cur["bRequest"])
            wv = itf_int(cur["wValue"])
            wi = itf_int(cur["wIndex"])
            wl = itf_int(cur["wLength"])
            pbyte = itf_int(cur["payloadByte"])
            exp_ack = bool(cur["expectAck"])
            exp_len = itf_int(cur["expectDataLen"])
            exp_b0 = itf_int(cur["expectByte0"])
            exp_b1 = itf_int(cur["expectByte1"])
            payload = "-"
            if (rt & 0x80) == 0 and wl > 0:
                rid = wv & 0xFF
                buf = bytes([rid, pbyte] + [0] * max(0, wl - 2))[:wl]
                payload = buf.hex()
            status, rlen, rdata = parse_res(proc.cmd(f"CTRL {rt:02x} {req:02x} {wv:04x} {wi:04x} {wl} {payload}"))
            act_ack = (status == 0)
            req_desc = f"HID CTRL rt=0x{rt:02x} req=0x{req:02x} wVal=0x{wv:04x} wLen={wl}"
            if act_ack != exp_ack:
                bug_id = classify_hid_bug(cur, act_ack, rlen, rdata)
                divs.append(Divergence("hid", seed, idx, bug_id, "EP0 ACK/STALL mismatch",
                                       f"ack={exp_ack}", f"ack={act_ack} (status={status})", req_desc))
                if not continue_on_bug:
                    return steps, divs
            elif exp_ack and (rt & 0x80) != 0:
                if rlen != exp_len or (exp_b0 >= 0 and (rlen < 1 or rdata[0] != exp_b0)) or (
                        exp_b1 >= 0 and (rlen < 2 or rdata[1] != exp_b1)):
                    bug_id = classify_hid_bug(cur, act_ack, rlen, rdata)
                    divs.append(Divergence(
                        "hid", seed, idx, bug_id, "EP0 IN payload mismatch",
                        f"len={exp_len},b0={exp_b0},b1={exp_b1}",
                        f"len={rlen},data={rdata.hex()}", req_desc,
                    ))
                    if not continue_on_bug:
                        return steps, divs
        elif op == "INT_OUT":
            pbyte = itf_int(cur["payloadByte"])
            pkt = bytes([2, pbyte] + [0] * 14).hex()
            status, _, _ = parse_res(proc.cmd(f"EP_OUT 1 16 {pkt}"))
            if status != 0:
                divs.append(Divergence("hid", seed, idx, "hid_int_out_failed", "Interrupt OUT failed",
                                       "status=0", f"status={status}", f"INT_OUT pbyte=0x{pbyte:02x}"))
                return steps, divs
        elif op == "INT_IN":
            pbyte = itf_int(cur["payloadByte"])
            resp = proc.cmd(f"HID_TRIGGER_IN {pbyte}")
            if resp != "OK HID_TRIGGER_IN":
                raise RuntimeError(f"HID_TRIGGER_IN failed: {resp!r}")
            status, rlen, rdata = parse_res(proc.cmd("EP_IN 1 16"))
            if status != 0 or rlen != 16 or rdata[0] != 1 or rdata[1] != pbyte:
                divs.append(Divergence("hid", seed, idx, "hid_int_in_mismatch", "Interrupt IN mismatch",
                                       f"status=0,len=16,b0=1,b1={pbyte}", f"status={status},len={rlen},data={rdata.hex()}",
                                       f"INT_IN seq={pbyte}"))
                return steps, divs
    return steps, divs


def build_cbw(cur: dict[str, Any], disk_seed: int) -> tuple[bytes, bytes]:
    kind = str(cur["cbwKind"])
    cbw_len = itf_int(cur["cbwLen"])
    sig = 0x43425355 if bool(cur["cbwSigValid"]) else 0xDEADBEEF
    lun = itf_int(cur["cbwLun"])
    flags = itf_int(cur["cbwFlags"])
    cb_len = itf_int(cur["cbwCbLen"])
    tag = itf_int(cur["cbwTag"])
    xfer_len = itf_int(cur["xferLen"])
    cdb = bytearray(16)
    out_data = b""
    if kind == "INQUIRY":
        cdb[0] = 0x12
        cdb[4] = xfer_len & 0xFF
    elif kind == "WRITE10":
        cdb[0] = 0x2A
        cdb[5] = 1
        cdb[8] = 1
        out_data = bytes([(disk_seed ^ (i & 0xFF)) & 0xFF for i in range(512)])
    elif kind == "READ10":
        cdb[0] = 0x28
        cdb[5] = 1
        cdb[8] = 1
    else:
        cdb[0] = 0x00  # TEST UNIT READY
    full = struct.pack("<IIIBBB", sig, tag, xfer_len, flags, lun, cb_len) + bytes(cdb)
    return full[:cbw_len], out_data


def replay_msc_trace(proc: UsbipReplayProc, states: list[dict[str, Any]], seed: int) -> tuple[int, list[Divergence]]:
    divs: list[Divergence] = []
    steps = 0
    bot_unsynced = False
    for idx in range(1, len(states)):
        cur = states[idx]
        op = str(cur["opKind"])
        steps += 1
        try:
            if op == "CTRL":
                rt = itf_int(cur["bmRequestType"])
                req = itf_int(cur["bRequest"])
                wv = itf_int(cur["wValue"])
                wl = itf_int(cur["wLength"])
                exp_ack = bool(cur["expectAck"])
                payload = ("00" * wl) if ((rt & 0x80) == 0 and wl > 0) else "-"
                status, rlen, rdata = parse_res(proc.cmd(f"CTRL {rt:02x} {req:02x} {wv:04x} 0000 {wl} {payload}"))
                act_ack = (status == 0)
                req_desc = f"MSC CTRL rt=0x{rt:02x} req=0x{req:02x} wVal={wv} wLen={wl}"
                if act_ack != exp_ack:
                    if req == 0xFF and wv == 0 and wl == 0 and exp_ack and not act_ack:
                        bug_id = "msc_bot_reset_rejected"
                    elif req in (0xFE, 0xFF) and not exp_ack and act_ack:
                        bug_id = "msc_ctrl_accepts_invalid_args"
                    else:
                        bug_id = "msc_ctrl_mismatch"
                    divs.append(Divergence("msc", seed, idx, bug_id, "MSC EP0 ACK/STALL mismatch",
                                           f"ack={exp_ack}", f"ack={act_ack} (status={status})", req_desc))
                if exp_ack and req == 0xFE and (rlen != 1 or rdata[0] != 0):
                    divs.append(Divergence("msc", seed, idx, "msc_get_max_lun_bad_data", "GET_MAX_LUN bad payload",
                                           "len=1,max_lun=0", f"len={rlen},data={rdata.hex()}", req_desc))
                    return steps, divs
            elif op == "BOT_CMD":
                if bot_unsynced:
                    return steps, divs
                kind = str(cur["cbwKind"])
                cbw, out_data = build_cbw(cur, itf_int(cur["diskSeed"]))
                xfer_len = itf_int(cur["xferLen"])
                flags = itf_int(cur["cbwFlags"])
                tag = itf_int(cur["cbwTag"])
                req_desc = f"MSC BOT {kind} cbwLen={len(cbw)} lun={itf_int(cur['cbwLun'])} flags=0x{flags:02x} xfer={xfer_len}"
                st, _, _ = parse_res(proc.cmd(f"EP_OUT 1 {len(cbw)} {cbw.hex()}"))
                if st != 0:
                    divs.append(Divergence("msc", seed, idx, "msc_cbw_out_failed", "Bulk-OUT CBW failed",
                                           "status=0", f"status={st}", req_desc))
                    return steps, divs
                if bool(cur["expectStallResetRecovery"]):
                    st_in_ret, _, st_in = parse_res(proc.cmd("EP_STALL 81"))
                    st_out_ret, _, st_out = parse_res(proc.cmd("EP_STALL 01"))
                    if st_in_ret != 0 or st_out_ret != 0:
                        divs.append(Divergence(
                            "msc", seed, idx, "usbd_ep_get_status_rejects_in",
                            "USB 2.0 §9.4.5 GET_STATUS(ENDPOINT) stalled by vsf_usbd.c:549",
                            "status=0,len=2", f"ep_in_ret={st_in_ret},ep_out_ret={st_out_ret}", req_desc,
                        ))
                    st_map = parse_kv(proc.cmd("STATE"), "STATE")
                    if st_map.get("ep_in_stall", 0) != 1 or st_map.get("ep_out_stall", 0) != 1:
                        divs.append(Divergence(
                            "msc", seed, idx, "msc_invalid_cbw_no_dual_stall",
                            "BOT 1.0 §6.6.1 requires stalling Bulk-IN & Bulk-OUT on invalid CBW",
                            "ep_in_stall=1,ep_out_stall=1",
                            f"ep_in_stall={st_map.get('ep_in_stall')},ep_out_stall={st_map.get('ep_out_stall')}",
                            req_desc,
                        ))
                    bot_unsynced = True
                    continue
                if xfer_len > 0:
                    if (flags & 0x80) != 0:
                        st, dlen, ddata = parse_res(proc.cmd(f"EP_IN 1 {xfer_len}"))
                        exp_dlen = itf_int(cur["expectDataLen"])
                        if st != 0 or dlen != exp_dlen:
                            divs.append(Divergence("msc", seed, idx, "msc_data_in_mismatch", "Bulk-IN data mismatch",
                                                   f"status=0,len={exp_dlen}", f"status={st},len={dlen}", req_desc))
                            return steps, divs
                        if kind == "READ10" and itf_int(cur["lastWriteTag"]) > 0:
                            exp_b0 = itf_int(cur["diskSeed"])
                            if ddata[0] != exp_b0:
                                divs.append(Divergence("msc", seed, idx, "msc_read10_data_mismatch", "READ10 data mismatch",
                                                       f"byte0=0x{exp_b0:02x}", f"byte0=0x{ddata[0]:02x}", req_desc))
                                return steps, divs
                    else:
                        st, _, _ = parse_res(proc.cmd(f"EP_OUT 1 {len(out_data)} {out_data.hex()}"))
                        if st != 0:
                            divs.append(Divergence("msc", seed, idx, "msc_data_out_failed", "Bulk-OUT data failed",
                                                   "status=0", f"status={st}", req_desc))
                            return steps, divs
                if bool(cur["expectCsw"]):
                    st, clen, cdata = parse_res(proc.cmd("EP_IN 1 13"))
                    if st != 0 or clen != 13:
                        divs.append(Divergence("msc", seed, idx, "msc_csw_recv_failed", "CSW receive failed/timed out",
                                               "status=0,len=13", f"status={st},len={clen}", req_desc))
                        return steps, divs
                    csig = _u32le(cdata, 0)
                    ctag = _u32le(cdata, 4)
                    cres = _u32le(cdata, 8)
                    cst = cdata[12]
                    exp_cst = itf_int(cur["expectCswStatus"])
                    exp_res = itf_int(cur["expectResidue"])
                    if csig != 0x53425355 or ctag != tag or cres != exp_res or cst != exp_cst:
                        if cst == 0x80 and flags == 0x80 and xfer_len == 0:
                            bug_id = "msc_csw_status_aliased_to_cbw_flags"
                        elif cres != exp_res:
                            bug_id = "msc_csw_residue_mismatch"
                        else:
                            bug_id = "msc_csw_mismatch"
                        divs.append(Divergence(
                            "msc", seed, idx, bug_id, "CSW mismatch",
                            f"sig=0x53425355,tag={tag},res={exp_res},status={exp_cst}",
                            f"sig=0x{csig:08x},tag={ctag},res={cres},status={cst}", req_desc,
                        ))
        except ChildProcessError as exc:
            bug_id = "msc_oob_lun_crash" if str(cur.get("cbwKind")) == "BAD_LUN" else "msc_target_crash"
            divs.append(Divergence(
                "msc", seed, idx, bug_id, "Target process crashed (ASan/UBSan/assert) during BOT command",
                "clean execution", str(exc)[:300], f"MSC step={idx} kind={cur.get('cbwKind')} lun={cur.get('cbwLun')}",
            ))
            proc.stop()
            return steps, divs
    return steps, divs


SPECS = {
    "dfu": {
        "spec": "test/spec/quint/component/usb/device/class/DFU/vsf_usbd_dfu_std.qnt",
        "main": "vsf_usbd_dfu_std",
        "replay": replay_dfu_trace,
    },
    "hid": {
        "spec": "test/spec/quint/component/usb/device/class/HID/vsf_usbd_hid_std.qnt",
        "main": "vsf_usbd_hid_std",
        "replay": replay_hid_trace,
    },
    "msc": {
        "spec": "test/spec/quint/component/usb/device/class/MSC/vsf_usbd_msc_std.qnt",
        "main": "vsf_usbd_msc_std",
        "replay": replay_msc_trace,
    },
}


def run_protocol(proto: str, exe: str, quint_exe: str, repo_root: Path, traces: int, max_steps: int,
                 save_dir: Path | None, known_gaps: set[str] | None) -> tuple[int, list[Divergence], list[Divergence]]:
    cfg = SPECS[proto]
    spec_path = str(repo_root / cfg["spec"])
    replay_fn = cfg["replay"]
    proc = UsbipReplayProc(exe)
    total_steps = 0
    unexpected: list[Divergence] = []
    known: list[Divergence] = []

    with tempfile.TemporaryDirectory(prefix=f"usbd_std_{proto}_") as td:
        for seed in range(1, traces + 1):
            itf_path = Path(td) / f"{proto}_seed_{seed}.itf.json"
            qcmd = [
                quint_exe, "run", f"--main={cfg['main']}", f"--max-steps={max_steps}",
                "--max-samples=1", f"--seed={seed}", f"--out-itf={itf_path}", spec_path,
            ]
            r = subprocess.run(qcmd, text=True, capture_output=True)
            if r.returncode != 0 or not itf_path.exists():
                raise RuntimeError(f"quint run failed {proto} seed={seed}: {r.stdout}\n{r.stderr}")
            data = json.loads(itf_path.read_text(encoding="utf-8"))
            states = [norm_state(s) for s in data.get("states", [])]

            proc.start()
            n_steps, divs = replay_fn(proc, states, seed)
            proc.stop()
            total_steps += n_steps
            for d in divs:
                if save_dir is not None:
                    save_dir.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(itf_path, save_dir / f"{proto}_seed_{seed}_{d.bug_id}.itf.json")
                if known_gaps is not None and d.bug_id in known_gaps:
                    known.append(d)
                else:
                    unexpected.append(d)
    proc.stop()
    return total_steps, unexpected, known


def main() -> int:
    ap = argparse.ArgumentParser(description="USB-IF Standard Quint ITF -> Real USB/IP VSF Replay")
    ap.add_argument("--repo-root", type=Path, default=Path(__file__).resolve().parents[3])
    ap.add_argument("--quint-bin", default="quint")
    ap.add_argument("--dfu-bin", default=None)
    ap.add_argument("--hid-bin", default=None)
    ap.add_argument("--msc-bin", default=None)
    ap.add_argument("--traces", type=int, default=10)
    ap.add_argument("--max-steps", type=int, default=30)
    ap.add_argument("--known-gaps", type=Path, default=None,
                    help="JSON file of documented upstream compliance gaps (omit for --strict mode)")
    ap.add_argument("--save-counterexamples", type=Path, default=None)
    ap.add_argument("--report-json", type=Path, default=None)
    args = ap.parse_args()

    quint_exe = shutil.which(args.quint_bin) or args.quint_bin
    known_map: dict[str, set[str]] | None = None
    if args.known_gaps is not None:
        raw_gaps = json.loads(args.known_gaps.read_text(encoding="utf-8"))
        known_map = {p: set(raw_gaps.get(p, {}).keys()) for p in ("dfu", "hid", "msc")}

    targets = [("dfu", args.dfu_bin), ("hid", args.hid_bin), ("msc", args.msc_bin)]
    active = [(p, b) for p, b in targets if b]
    if not active:
        ap.error("Provide at least one of --dfu-bin, --hid-bin, --msc-bin")

    all_unexpected: list[Divergence] = []
    all_known: list[Divergence] = []
    total_steps = 0

    for proto, exe in active:
        gaps = known_map[proto] if known_map is not None else None
        steps, unexp, kn = run_protocol(
            proto, exe, quint_exe, args.repo_root, args.traces, args.max_steps, args.save_counterexamples, gaps
        )
        total_steps += steps
        all_unexpected.extend(unexp)
        all_known.extend(kn)
        print(f"[{proto.upper()}] traces={args.traces} steps={steps} unexpected_bugs={len(unexp)} known_upstream_bugs={len(kn)}")

    if args.report_json is not None:
        args.report_json.parent.mkdir(parents=True, exist_ok=True)
        args.report_json.write_text(
            json.dumps(
                {
                    "total_steps": total_steps,
                    "unexpected": [asdict(d) for d in all_unexpected],
                    "known": [asdict(d) for d in all_known],
                },
                indent=2,
            ),
            encoding="utf-8",
        )

    for d in all_unexpected:
        print(
            f"[BUG/{d.protocol.upper()}] seed={d.seed} step={d.step} id={d.bug_id}: {d.summary}\n"
            f"  req: {d.request_desc}\n  expected: {d.expected}\n  actual:   {d.actual}",
            file=sys.stderr,
        )
    if all_known:
        seen_ids: dict[str, int] = {}
        for d in all_known:
            seen_ids[d.bug_id] = seen_ids.get(d.bug_id, 0) + 1
        print(f"[KNOWN UPSTREAM GAPS CAUGHT] {len(all_known)} hits across {len(seen_ids)} distinct bugs: {seen_ids}")

    if all_unexpected:
        return 1
    print(f"PASS USB-IF ITF USB/IP replay: {total_steps} steps verified (known_upstream_gaps={len(all_known)}).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
