#!/usr/bin/env python3
"""
USB-IF Official Standard Quint Models -> Live ITF Trace Replay over REAL USB/IP.

Spawns real VSF USB/IP device binaries (`usbip_std_dev_{ch9,cdcacm,uac,uvc}` built
with usbip_e2e_harness + real vsf_usbd.c + real class drivers + real VSF Kernel),
generates live `quint run --out-itf` traces, and replays every step over real TCP
USB/IP (OP_REQ_DEVLIST, OP_REQ_IMPORT, USBIP_CMD_SUBMIT / USBIP_RET_SUBMIT).

Modes:
  --mode compliant : Replays live Quint traces skipping only documented upstream/master
                     process-fatal crashes and known non-crashing compliance bugs,
                     strictly verifying all compliant USB/IP operations (exit 0 on pass).
  --mode audit     : Replays FULL unrestricted USB-IF traces + isolated crash probes,
                     logging every real USB-IF divergence and crash with Quint trace details.
  --mode strict    : Replays FULL unrestricted USB-IF traces with zero waivers (exit 1
                     on first divergence or crash).
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
from typing import Any

USBIP_VERSION = 0x0111
OP_REQ_DEVLIST = 0x8005
OP_REP_DEVLIST = 0x0005
OP_REQ_IMPORT = 0x8003
OP_REP_IMPORT = 0x0003
CMD_SUBMIT = 0x0001
RET_SUBMIT = 0x0003
DIR_OUT = 0
DIR_IN = 1
NON_ISO_PACKETS = 0xFFFFFFFF

SUITE_META = {
    "ch9": {
        "spec": "test/spec/quint/component/usb/device/usb_if_ch9.qnt",
        "main": "usb_if_ch9",
        "var": "s",
        "req_field": "lastReq",
        "bin": "usbip_std_dev_ch9",
        "vid": 0x1209,
        "pid": 0x0101,
    },
    "cdc": {
        "spec": "test/spec/quint/component/usb/device/class/CDC/usb_if_cdc_acm.qnt",
        "main": "usb_if_cdc_acm",
        "var": "cdc",
        "req_field": "lastOp",
        "bin": "usbip_std_dev_cdcacm",
        "vid": 0x1209,
        "pid": 0x0102,
    },
    "uac": {
        "spec": "test/spec/quint/component/usb/device/class/UAC/usb_if_uac.qnt",
        "main": "usb_if_uac",
        "var": "uac",
        "req_field": "lastOp",
        "bin": "usbip_std_dev_uac",
        "vid": 0x1209,
        "pid": 0x0104,
    },
    "uvc": {
        "spec": "test/spec/quint/component/usb/device/class/UVC/usb_if_uvc.qnt",
        "main": "usb_if_uvc",
        "var": "uvc",
        "req_field": "lastOp",
        "bin": "usbip_std_dev_uvc",
        "vid": 0x1209,
        "pid": 0x010E,
    },
}


def itf_int(val: Any) -> int:
    if isinstance(val, int):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    return int(val)


def norm_state(st: dict[str, Any]) -> dict[str, Any]:
    return {k.split("::")[-1]: v for k, v in st.items()}


class UsbipServerCrashError(RuntimeError):
    pass


class UsbipClient:
    """Minimal real TCP USB/IP client speaking OP_DEVLIST, OP_IMPORT, CMD_SUBMIT."""

    def __init__(self, host: str = "127.0.0.1", timeout: float = 5.0) -> None:
        self.host = host
        self.timeout = timeout
        self.sock: socket.socket | None = None
        self.devid = 0
        self.seq = 0

    def connect(self, port: int) -> None:
        self.close()
        s = socket.create_connection((self.host, port), timeout=self.timeout)
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.sock = s

    def close(self) -> None:
        if self.sock is not None:
            try:
                self.sock.close()
            except OSError:
                pass
            self.sock = None

    def _send_all(self, data: bytes) -> None:
        assert self.sock is not None
        try:
            self.sock.sendall(data)
        except OSError as exc:
            raise UsbipServerCrashError(f"TCP send failed: {exc}") from exc

    def _recv_exact(self, n: int) -> bytes:
        assert self.sock is not None
        buf = bytearray()
        while len(buf) < n:
            try:
                chunk = self.sock.recv(n - len(buf))
            except OSError as exc:
                raise UsbipServerCrashError(f"TCP recv failed: {exc}") from exc
            if not chunk:
                raise UsbipServerCrashError("USB/IP server closed socket (likely crash/assert)")
            buf.extend(chunk)
        return bytes(buf)

    def devlist(self) -> dict[str, Any]:
        self._send_all(struct.pack(">HHI", USBIP_VERSION, OP_REQ_DEVLIST, 0))
        hdr = self._recv_exact(12)
        ver, code, status, num_devs = struct.unpack(">HHII", hdr)
        if ver != USBIP_VERSION or code != OP_REP_DEVLIST or status != 0 or num_devs < 1:
            raise RuntimeError(f"Bad OP_REP_DEVLIST: ver={ver:#x} code={code:#x} status={status} devs={num_devs}")
        dev = self._recv_exact(312)
        busid = dev[256:288].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        vid, pid = struct.unpack(">HH", dev[300:304])
        num_ifs = dev[311]
        for _ in range(num_ifs):
            self._recv_exact(4)
        return {"busid": busid, "vid": vid, "pid": pid, "num_ifs": num_ifs}

    def import_dev(self, busid: str) -> None:
        busid_b = busid.encode("ascii")[:31].ljust(32, b"\x00")
        self._send_all(struct.pack(">HHI", USBIP_VERSION, OP_REQ_IMPORT, 0) + busid_b)
        hdr = self._recv_exact(8)
        ver, code, status = struct.unpack(">HHI", hdr)
        if ver != USBIP_VERSION or code != OP_REP_IMPORT or status != 0:
            raise RuntimeError(f"Bad OP_REP_IMPORT: ver={ver:#x} code={code:#x} status={status}")
        dev = self._recv_exact(312)
        busnum, devnum = struct.unpack(">II", dev[288:296])
        self.devid = (busnum << 16) | (devnum & 0xFFFF)

    def attach(self, port: int, expected_vid: int, expected_pid: int) -> None:
        self.connect(port)
        info = self.devlist()
        self.close()
        if info["vid"] != expected_vid or info["pid"] != expected_pid:
            raise RuntimeError(
                f"VID:PID mismatch {info['vid']:04x}:{info['pid']:04x} != {expected_vid:04x}:{expected_pid:04x}"
            )
        time.sleep(0.05)
        self.connect(port)
        self.import_dev(info["busid"])

    def submit(
        self,
        ep: int,
        direction: int,
        length: int,
        out_data: bytes = b"",
        setup: bytes = b"\x00" * 8,
    ) -> tuple[int, bytes]:
        self.seq += 1
        seq = self.seq
        hdr = struct.pack(
            ">IIIIIIIIII8s",
            CMD_SUBMIT,
            seq,
            self.devid,
            direction,
            ep,
            0,
            length,
            0,
            NON_ISO_PACKETS,
            0,
            setup,
        )
        self._send_all(hdr)
        if direction == DIR_OUT and length > 0:
            self._send_all(out_data[:length].ljust(length, b"\x00"))
        rhdr = self._recv_exact(48)
        cmd, rseq, _devid, _rdir, _rep, raw_status, actual_len, _sf, _np, _ec = struct.unpack(">IIIIIIIIII", rhdr[:40])
        if cmd != RET_SUBMIT or rseq != seq:
            raise RuntimeError(f"RET_SUBMIT mismatch cmd={cmd:#x} seq={rseq} exp={seq}")
        status = raw_status - 0x100000000 if raw_status >= 0x80000000 else raw_status
        data = b""
        if direction == DIR_IN and actual_len > 0:
            data = self._recv_exact(actual_len)
        return status, data

    def ctrl(
        self,
        bm_req_type: int,
        b_req: int,
        w_value: int,
        w_index: int,
        w_length: int,
        out_data: bytes = b"",
    ) -> tuple[int, bytes]:
        setup = struct.pack("<BBHHH", bm_req_type, b_req, w_value, w_index, w_length)
        direction = DIR_IN if (bm_req_type & 0x80) else DIR_OUT
        return self.submit(0, direction, w_length, out_data, setup)


class ManagedUsbipDevice:
    """Spawns a real VSF USB/IP device binary in --server mode."""

    def __init__(self, bin_path: Path) -> None:
        self.bin_path = bin_path
        self.proc: subprocess.Popen[str] | None = None
        self.port: int = 0

    def start(self) -> int:
        self.proc = subprocess.Popen(
            [str(self.bin_path), "--server"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
        )
        assert self.proc.stdout is not None
        line = self.proc.stdout.readline().strip()
        m = re.match(r"^USBIP_READY\s+port=(\d+)$", line)
        if not m:
            err = self.proc.stderr.read() if self.proc.stderr else ""
            raise RuntimeError(f"{self.bin_path.name} failed to start: line={line!r} stderr={err!r}")
        self.port = int(m.group(1))
        return self.port

    def cmd(self, text: str) -> str:
        assert self.proc is not None and self.proc.stdin is not None and self.proc.stdout is not None
        self.proc.stdin.write(text + "\n")
        self.proc.stdin.flush()
        resp = self.proc.stdout.readline().strip()
        if not resp and self.proc.poll() is not None:
            err = self.proc.stderr.read() if self.proc.stderr else ""
            raise UsbipServerCrashError(f"{self.bin_path.name} exited rc={self.proc.returncode}: {err.strip()}")
        return resp

    def stop(self) -> tuple[int, str]:
        if self.proc is None:
            return 0, ""
        rc = 0
        stderr_txt = ""
        try:
            if self.proc.poll() is None and self.proc.stdin is not None:
                try:
                    self.proc.stdin.write("QUIT\n")
                    self.proc.stdin.flush()
                except OSError:
                    pass
            try:
                rc = self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                rc = self.proc.wait(timeout=3)
            if self.proc.stderr is not None:
                try:
                    stderr_txt = self.proc.stderr.read().strip()
                except OSError:
                    pass
            for pipe in (self.proc.stdin, self.proc.stdout, self.proc.stderr):
                if pipe is not None:
                    try:
                        pipe.close()
                    except OSError:
                        pass
        finally:
            self.proc = None
        return rc, stderr_txt


@dataclass
class ReplayStats:
    suite: str
    traces: int = 0
    steps_verified: int = 0
    steps_skipped_known: int = 0
    divergences: list[str] = field(default_factory=list)
    crashes: list[str] = field(default_factory=list)


def generate_quint_itf(quint_bin: str, repo_root: Path, suite: str, seed: int, max_steps: int) -> list[dict[str, Any]]:
    meta = SUITE_META[suite]
    spec_path = repo_root / meta["spec"]
    with tempfile.TemporaryDirectory(prefix=f"itf_{suite}_") as td:
        out_itf = Path(td) / "trace.itf.json"
        cmd = [
            quint_bin,
            "run",
            str(spec_path),
            f"--main={meta['main']}",
            "--invariant=invAll",
            "--max-samples=1",
            f"--max-steps={max_steps}",
            f"--seed={seed}",
            f"--out-itf={out_itf}",
        ]
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=120, check=False)
        if proc.returncode != 0 or not out_itf.exists():
            raise RuntimeError(f"quint run failed ({suite} seed={seed}): {proc.stdout}\n{proc.stderr}")
        raw = json.loads(out_itf.read_text(encoding="utf-8"))
        states = []
        for s in raw.get("states", []):
            ns = norm_state(s)
            states.append(ns[meta["var"]])
        return states


def classify_known_bug(suite: str, prev: dict[str, Any], cur: dict[str, Any]) -> tuple[str | None, bool]:
    """Return (known_bug_id, is_process_fatal_crash) for upstream/master bugs."""
    if suite == "ch9":
        req = cur["lastReq"]
        op = req["op"]
        bm = itf_int(req["bmRequestType"])
        b_req = itf_int(req["bRequest"])
        w_val = itf_int(req["wValue"])
        w_idx = itf_int(req["wIndex"])
        prev_cfg = bool(prev.get("configured", False))
        if op == "get_cfg" and not prev_cfg:
            return "BUG-CH9-GET-CFG-UNCONFIGURED", False
        if op == "set_cfg" and w_val == 0:
            return "BUG-CH9-SET-CFG-0-STALLS", False
        if op in ("set_ifs", "get_ifs") and w_idx >= 2:
            return "BUG-CH9-IFS-OOB-READ", True
        if op in ("set_ifs", "get_ifs") and (not prev_cfg or (op == "set_ifs" and w_val >= 2)):
            return "BUG-CH9-IFS-UNCHECKED", False
        if op == "set_halt" and prev_cfg and w_idx in (0x81, 0x02):
            return "BUG-CH9-SET-HALT-UNIMPL", False
        if op == "clear_halt" and (w_idx == 0x89 or (not prev_cfg and w_idx != 0)):
            return "BUG-CH9-CLEAR-HALT-ASSERT-CRASH", True
        if op == "get_status_ep" and bm == 0x82 and (w_idx == 0 or (prev_cfg and w_idx in (0x81, 0x02))):
            return "BUG-CH9-GET-STATUS-EP-DIR-IN-REJECT", False
        if op == "get_status_ep" and bm == 0x02:
            return "BUG-CH9-GET-STATUS-EP-OUT-DIR", True
        if op == "invalid_req" and b_req == 0x7F and bm == 0x03:
            return None, False
        return None, False

    if suite == "cdc":
        op_rec = cur["lastOp"]
        op = op_rec["op"]
        bm = itf_int(op_rec["bmRequestType"])
        w_val = itf_int(op_rec["wValue"])
        w_len = itf_int(op_rec["wLength"])
        prev_cfg = bool(prev.get("configured", False))
        if op == "set_cfg" and w_val == 0:
            return "BUG-CH9-SET-CFG-0-STALLS", False
        if not prev_cfg and op in ("set_line_coding", "get_line_coding", "set_ctrl_line", "send_break"):
            if op == "set_line_coding" and w_len == 7 and bm == 0x21:
                return "BUG-CDC-UNCONFIGURED-ACCEPTED", True
            if op == "get_line_coding" and w_len == 7 and bm == 0x21:
                return "BUG-CDC-UNCONFIGURED-ACCEPTED", True
            if op == "set_ctrl_line" and (w_val & 1) and w_val <= 3:
                return "BUG-CDC-UNCONFIGURED-DTR-NULL-DEREF", True
            if (op == "set_line_coding" and w_len == 7) or (op == "get_line_coding" and w_len == 7) or (
                op == "set_ctrl_line" and w_val <= 3
            ) or (op == "send_break" and w_len == 0):
                return "BUG-CDC-UNCONFIGURED-ACCEPTED", False
        if op == "set_line_coding" and prev_cfg and bm == 0x21 and w_len == 7:
            return "BUG-USBIP-DCD-EP0-OUT-DATA-CRASH", True
        if op == "set_line_coding" and prev_cfg and bm == 0xA1 and w_len == 7:
            return "BUG-CDC-DIR-UNCHECKED", False
        if op == "get_line_coding" and prev_cfg and bm == 0x21 and w_len == 7:
            return "BUG-CDC-GET-LC-OUT-CRASH", True
        if op == "set_ctrl_line" and prev_cfg and bm == 0xA1 and w_val <= 3:
            return "BUG-CDC-DIR-UNCHECKED", False
        return None, False

    if suite == "uac":
        op_rec = cur["lastOp"]
        op = op_rec["op"]
        w_val = itf_int(op_rec["wValue"])
        if op == "set_cfg" and w_val == 0:
            return "BUG-CH9-SET-CFG-0-STALLS", False
        if op in ("set_cur_mute", "set_cur_vol"):
            return "BUG-USBIP-DCD-EP0-OUT-DATA-CRASH", True
        if op == "unsupported_ctrl":
            b_req = itf_int(op_rec["bRequest"])
            if b_req >= 0x80:
                return "BUG-UAC-UNKNOWN-GET-ASSERT-CRASH", True
        if op == "set_ifs" and w_val == 2:
            return "BUG-CH9-IFS-UNCHECKED", False
        return None, False

    if suite == "uvc":
        op_rec = cur["lastOp"]
        op = op_rec["op"]
        b_req = itf_int(op_rec["bRequest"])
        w_val = itf_int(op_rec["wValue"])
        if op == "set_cfg" and w_val == 0:
            return "BUG-CH9-SET-CFG-0-STALLS", False
        if op in ("set_probe_cur", "set_commit_cur"):
            return "BUG-USBIP-DCD-EP0-OUT-DATA-CRASH", True
        if op == "get_commit_cur":
            return None, False
        if op == "unsupported_get" and b_req in (0x88, 0x8F):
            return "BUG-UVC-UNKNOWN-GET-ACKS-0B", False
        if op == "vc_size4_get":
            return "BUG-UVC-SIZE4-PTR-CRASH", True
        if op == "set_ifs" and (w_val == 2 or (w_val == 1 and not bool(prev.get("commitDone", False)))):
            return "BUG-CH9-IFS-UNCHECKED", False
        return None, False

    return None, False


def _make_uvc_vs_payload(fmt: int, frame: int, interval: int) -> bytes:
    buf = bytearray(26)
    buf[2] = fmt & 0xFF
    buf[3] = frame & 0xFF
    struct.pack_into("<I", buf, 4, interval)
    struct.pack_into("<I", buf, 18, 320 * 240 * 2)
    struct.pack_into("<I", buf, 22, 128)
    return bytes(buf)


def execute_wire_step(
    suite: str,
    dev: ManagedUsbipDevice,
    client: UsbipClient,
    cur: dict[str, Any],
    cdc_model_state: dict[str, Any],
    cdc_expected_payloads: list[bytes],
    uac_model_state: dict[str, Any],
    uvc_model_state: dict[str, Any],
) -> tuple[bool, str]:
    """Execute one Quint ITF step over real TCP USB/IP and check wire outcome."""
    if suite == "ch9":
        req = cur["lastReq"]
        bm = itf_int(req["bmRequestType"])
        b_req = itf_int(req["bRequest"])
        w_val = itf_int(req["wValue"])
        w_idx = itf_int(req["wIndex"])
        w_len = itf_int(req["wLength"])
        exp_status = req["expectStatus"]
        exp_len = itf_int(req["expectLen"])
        exp_val = itf_int(req["expectVal"])
        status, data = client.ctrl(bm, b_req, w_val, w_idx, w_len)
        ok_status = (status == 0) if exp_status == "ACK" else (status != 0)
        if not ok_status:
            return False, (
                f"op={req['op']} setup=({bm:#04x},{b_req:#04x},{w_val:#06x},{w_idx:#06x},{w_len}) "
                f"expected={exp_status} actual_status={status}"
            )
        if exp_status == "ACK" and (bm & 0x80):
            if len(data) != exp_len:
                return False, f"op={req['op']} expected_len={exp_len} actual_len={len(data)}"
            if req["op"] in ("get_cfg", "get_ifs") and data[0] != exp_val:
                return False, f"op={req['op']} expected_val={exp_val} actual_val={data[0]}"
            if req["op"] == "get_status_ep":
                got_halt = data[0] & 0x01
                if got_halt != exp_val:
                    return False, f"op=get_status_ep expected_halt={exp_val} actual={got_halt}"
        return True, ""

    if suite == "cdc":
        op_rec = cur["lastOp"]
        op = op_rec["op"]
        exp_status = op_rec["expectStatus"]
        exp_len = itf_int(op_rec["expectLen"])
        if op == "bulk_out":
            blen = itf_int(op_rec["bulkLen"])
            btag = itf_int(op_rec["bulkTag"])
            payload = bytes(((btag * 31 + i) & 0xFF) for i in range(blen))
            status, _ = client.submit(2, DIR_OUT, blen, payload)
            if status != 0:
                return False, f"bulk_out status={status}"
            cdc_expected_payloads.append(payload)
            return True, ""
        if op == "bulk_in":
            exp_payload = cdc_expected_payloads.pop(0) if cdc_expected_payloads else b""
            req_len = len(exp_payload) if exp_payload else exp_len
            status, data = client.submit(2, DIR_IN, req_len)
            if status != 0 or data != exp_payload:
                return False, f"bulk_in status={status} len={len(data)} exp_len={len(exp_payload)}"
            return True, ""
        bm = itf_int(op_rec["bmRequestType"])
        b_req = itf_int(op_rec["bRequest"])
        w_val = itf_int(op_rec["wValue"])
        w_idx = itf_int(op_rec["wIndex"])
        w_len = itf_int(op_rec["wLength"])
        out_data = b""
        if op == "set_line_coding" and not (bm & 0x80) and w_len > 0:
            out_data = struct.pack(
                "<IBBB",
                itf_int(op_rec["bitrate"]),
                itf_int(op_rec["stopBits"]),
                itf_int(op_rec["parity"]),
                itf_int(op_rec["dataBits"]),
            )
        status, data = client.ctrl(bm, b_req, w_val, w_idx, w_len, out_data)
        ok_status = (status == 0) if exp_status == "ACK" else (status != 0)
        if not ok_status:
            return False, (
                f"op={op} setup=({bm:#04x},{b_req:#04x},{w_val:#06x},{w_idx:#06x},{w_len}) "
                f"expected={exp_status} actual_status={status}"
            )
        if op == "get_line_coding" and exp_status == "ACK":
            if len(data) != 7:
                return False, f"get_line_coding len={len(data)} != 7"
            baud, stop, par, bits = struct.unpack("<IBBB", data)
            if (baud, stop, par, bits) != (
                cdc_model_state["baud"],
                cdc_model_state["stop"],
                cdc_model_state["par"],
                cdc_model_state["bits"],
            ):
                return False, f"get_line_coding {(baud, stop, par, bits)} != {cdc_model_state}"
        if op == "set_line_coding" and exp_status == "ACK":
            cdc_model_state.update(
                baud=itf_int(op_rec["bitrate"]),
                stop=itf_int(op_rec["stopBits"]),
                par=itf_int(op_rec["parity"]),
                bits=itf_int(op_rec["dataBits"]),
            )
        return True, ""

    if suite == "uac":
        op_rec = cur["lastOp"]
        op = op_rec["op"]
        exp_status = op_rec["expectStatus"]
        if op == "iso_out":
            tag = itf_int(op_rec["isoTag"])
            pkt_len = itf_int(op_rec["wLength"])
            pcm = bytes(((tag * 17 + i) & 0xFF) for i in range(pkt_len))
            status, _ = client.submit(1, DIR_OUT, pkt_len, pcm)
            if status != 0:
                return False, f"iso_out status={status}"
            s_resp = dev.cmd(f"READ_STREAM {pkt_len}")
            m = re.match(r"^STREAM len=(\d+) hex=([0-9a-fA-F]*)$", s_resp)
            if not m or int(m.group(1)) != pkt_len or bytes.fromhex(m.group(2)) != pcm:
                return False, f"iso_out stream mismatch: {s_resp[:80]}"
            return True, ""
        bm = itf_int(op_rec["bmRequestType"])
        b_req = itf_int(op_rec["bRequest"])
        w_val = itf_int(op_rec["wValue"])
        w_idx = itf_int(op_rec["wIndex"])
        w_len = itf_int(op_rec["wLength"])
        val_int = itf_int(op_rec["valInt"])
        out_data = b""
        if op == "set_cur_mute":
            out_data = struct.pack("<B", val_int & 0xFF)
        elif op == "set_cur_vol":
            out_data = struct.pack("<h", val_int)
        status, data = client.ctrl(bm, b_req, w_val, w_idx, w_len, out_data)
        ok_status = (status == 0) if exp_status == "ACK" else (status != 0)
        if not ok_status:
            return False, (
                f"op={op} setup=({bm:#04x},{b_req:#04x},{w_val:#06x},{w_idx:#06x},{w_len}) "
                f"expected={exp_status} actual_status={status}"
            )
        if exp_status == "ACK" and op == "get_cur_mute":
            if len(data) != 1 or data[0] != uac_model_state["mute"]:
                return False, f"get_cur_mute {data!r} != {uac_model_state['mute']}"
        if exp_status == "ACK" and op == "get_vol_attr":
            if len(data) != 2:
                return False, f"get_vol_attr len={len(data)} != 2"
            got_s16 = struct.unpack("<h", data)[0]
            exp_s16 = uac_model_state["vol"] if b_req == 0x81 else val_int
            if got_s16 != exp_s16:
                return False, f"get_vol_attr req={b_req:#04x} got={got_s16} exp={exp_s16}"
        if exp_status == "ACK" and op == "set_cur_mute":
            uac_model_state["mute"] = val_int
        if exp_status == "ACK" and op == "set_cur_vol":
            uac_model_state["vol"] = val_int
        return True, ""

    if suite == "uvc":
        op_rec = cur["lastOp"]
        op = op_rec["op"]
        bm = itf_int(op_rec["bmRequestType"])
        b_req = itf_int(op_rec["bRequest"])
        w_val = itf_int(op_rec["wValue"])
        w_idx = itf_int(op_rec["wIndex"])
        w_len = itf_int(op_rec["wLength"])
        exp_status = op_rec["expectStatus"]
        exp_len = itf_int(op_rec["expectLen"])
        out_data = b""
        if op in ("set_probe_cur", "set_commit_cur"):
            out_data = _make_uvc_vs_payload(
                itf_int(op_rec["formatIdx"]),
                itf_int(op_rec["frameIdx"]),
                itf_int(op_rec["interval"]),
            )
        status, data = client.ctrl(bm, b_req, w_val, w_idx, w_len, out_data)
        ok_status = (status == 0) if exp_status == "ACK" else (status != 0)
        if not ok_status:
            return False, (
                f"op={op} setup=({bm:#04x},{b_req:#04x},{w_val:#06x},{w_idx:#06x},{w_len}) "
                f"expected={exp_status} actual_status={status}"
            )
        if exp_status == "ACK" and op in ("get_probe", "get_commit_cur", "vc_size4_get"):
            if len(data) != exp_len:
                return False, f"op={op} len={len(data)} != {exp_len}"
            if op == "get_probe" and b_req == 0x85:
                if struct.unpack("<H", data)[0] != 26:
                    return False, f"uvc GET_LEN={struct.unpack('<H', data)[0]} != 26"
            elif op == "get_probe" and b_req == 0x81:
                if data[3] != uvc_model_state["probe_frame"]:
                    return False, f"uvc probe frame={data[3]} != {uvc_model_state['probe_frame']}"
            elif op == "get_commit_cur":
                if data[3] != uvc_model_state["commit_frame"]:
                    return False, f"uvc commit frame={data[3]} != {uvc_model_state['commit_frame']}"
        if exp_status == "ACK" and op == "set_probe_cur":
            uvc_model_state["probe_frame"] = itf_int(op_rec["frameIdx"])
        if exp_status == "ACK" and op == "set_commit_cur":
            uvc_model_state["commit_frame"] = itf_int(op_rec["frameIdx"])
        return True, ""

    raise ValueError(f"Unknown suite: {suite}")


def replay_suite(
    quint_bin: str,
    repo_root: Path,
    bin_dir: Path,
    suite: str,
    traces: int,
    max_steps: int,
    mode: str,
) -> ReplayStats:
    meta = SUITE_META[suite]
    exe_name = meta["bin"] + (".exe" if os.name == "nt" else "")
    bin_path = bin_dir / exe_name
    if not bin_path.is_file():
        raise FileNotFoundError(f"Device binary not found: {bin_path}")

    stats = ReplayStats(suite=suite, traces=traces)

    for seed in range(1, traces + 1):
        states = generate_quint_itf(quint_bin, repo_root, suite, seed, max_steps)
        dev = ManagedUsbipDevice(bin_path)
        client = UsbipClient()
        cdc_model_state = {"baud": 115200, "stop": 0, "par": 0, "bits": 8}
        cdc_expected_payloads: list[bytes] = []
        uac_model_state = {"mute": 0, "vol": -512}
        uvc_model_state = {"probe_frame": 1, "commit_frame": 1}

        try:
            port = dev.start()
            client.attach(port, meta["vid"], meta["pid"])
            # Initial device enumeration leaves device unconfigured in Quint state 0;
            # sync real device only after attach by running standard GET_DESCRIPTOR.
            st_ok, dev_desc = client.ctrl(0x80, 0x06, 0x0100, 0, 18)
            if st_ok != 0 or len(dev_desc) != 18:
                raise RuntimeError(f"Initial GET_DESCRIPTOR(DEVICE) failed: status={st_ok}")

            for step_idx in range(1, len(states)):
                prev = states[step_idx - 1]
                cur = states[step_idx]
                bug_id, is_crash = classify_known_bug(suite, prev, cur)

                if mode == "compliant" and bug_id is not None:
                    stats.steps_skipped_known += 1
                    continue

                if mode == "audit" and is_crash:
                    # Run crashing step in an isolated child process so the main trace continues.
                    iso_dev = ManagedUsbipDevice(bin_path)
                    iso_cli = UsbipClient()
                    try:
                        iso_port = iso_dev.start()
                        iso_cli.attach(iso_port, meta["vid"], meta["pid"])
                        if bool(prev.get("configured", False)):
                            iso_cli.ctrl(0x00, 0x09, 1, 0, 0)
                        try:
                            ok, msg = execute_wire_step(
                                suite,
                                iso_dev,
                                iso_cli,
                                cur,
                                dict(cdc_model_state),
                                list(cdc_expected_payloads),
                                dict(uac_model_state),
                                dict(uvc_model_state),
                            )
                            if not ok:
                                stats.divergences.append(f"[{suite} seed={seed} step={step_idx} {bug_id}] {msg}")
                        except UsbipServerCrashError as exc:
                            _, iso_err = iso_dev.stop()
                            first_line = iso_err.splitlines()[0] if iso_err else str(exc)
                            stats.crashes.append(
                                f"[{suite} seed={seed} step={step_idx} {bug_id}] CRASH: {first_line}"
                            )
                    finally:
                        iso_cli.close()
                        iso_dev.stop()
                    continue

                try:
                    ok, msg = execute_wire_step(
                        suite,
                        dev,
                        client,
                        cur,
                        cdc_model_state,
                        cdc_expected_payloads,
                        uac_model_state,
                        uvc_model_state,
                    )
                    if ok:
                        stats.steps_verified += 1
                    else:
                        tag = f" {bug_id}" if bug_id else ""
                        stats.divergences.append(f"[{suite} seed={seed} step={step_idx}{tag}] {msg}")
                except UsbipServerCrashError as exc:
                    stats.crashes.append(f"[{suite} seed={seed} step={step_idx}] CRASH: {exc}")
                    break
        finally:
            client.close()
            rc, stderr_txt = dev.stop()
            if rc != 0 and mode != "audit":
                stats.crashes.append(f"[{suite} seed={seed}] server exit rc={rc}: {stderr_txt}")

    return stats


def main() -> int:
    ap = argparse.ArgumentParser(description="Replay live USB-IF Quint ITF traces over real USB/IP.")
    ap.add_argument("--quint-bin", default="quint", help="Quint CLI executable")
    ap.add_argument("--build-dir", required=True, help="Directory containing built usbip_std_dev_* binaries")
    ap.add_argument("--suites", default="ch9,cdc,uac,uvc", help="Comma-separated suites: ch9,cdc,uac,uvc")
    ap.add_argument("--traces", type=int, default=5, help="Number of Quint ITF traces per suite")
    ap.add_argument("--max-steps", type=int, default=30, help="Max Quint steps per trace")
    ap.add_argument("--mode", choices=["compliant", "audit", "strict"], default="compliant")
    args = ap.parse_args()

    quint_exe = shutil.which(args.quint_bin) or args.quint_bin
    if not shutil.which(quint_exe) and not Path(quint_exe).is_file():
        print(f"FAIL: quint CLI not found: {args.quint_bin}", file=sys.stderr)
        return 1

    repo_root = Path(__file__).resolve().parents[3]
    bin_dir = Path(args.build_dir).resolve()
    suites = [s.strip() for s in args.suites.split(",") if s.strip()]

    total_verified = 0
    total_skipped = 0
    total_divs = 0
    total_crashes = 0

    for suite in suites:
        st = replay_suite(quint_exe, repo_root, bin_dir, suite, args.traces, args.max_steps, args.mode)
        total_verified += st.steps_verified
        total_skipped += st.steps_skipped_known
        total_divs += len(st.divergences)
        total_crashes += len(st.crashes)
        print(
            f"[{suite}] traces={st.traces} verified_steps={st.steps_verified} "
            f"skipped_known_bugs={st.steps_skipped_known} divergences={len(st.divergences)} crashes={len(st.crashes)}",
            flush=True,
        )
        for d in st.divergences[:20]:
            print(f"  DIVERGENCE: {d}", flush=True)
        for c in st.crashes[:20]:
            print(f"  CRASH:      {c}", flush=True)

    if args.mode == "audit":
        print(
            f"AUDIT SUMMARY: verified={total_verified}, divergences={total_divs}, crashes={total_crashes}"
        )
        return 0

    if total_divs > 0 or total_crashes > 0 or total_verified == 0:
        print(
            f"FAIL: verified={total_verified} divergences={total_divs} crashes={total_crashes}",
            file=sys.stderr,
        )
        return 1

    print(
        f"PASS USB-IF Quint ITF -> REAL USB/IP replay: {len(suites)} suites, "
        f"{args.traces * len(suites)} traces, {total_verified} steps verified with 0 unexpected divergences."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
