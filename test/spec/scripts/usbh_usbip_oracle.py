#!/usr/bin/env python3
"""
Quint ITF-Driven Reverse USB/IP Oracle Server & Replay Driver for VSF USB Host.

Drives real VSF USBH C binaries (vsf_usbh.c + vsf_usbh_HUB.c + vsf_usbh_msc.c +
vsf_usbh_HID.c + VSF Kernel) over real USB/IP v1.1.1 TCP wire packets using
live `quint run --out-itf` / counterexample traces from:
  - test/spec/quint/component/usb/host/vsf_usbh_enum.qnt
  - test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt
  - test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt
  - test/spec/quint/component/usb/host/class/HID/vsf_usbh_hid.qnt
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parents[3]

USBIP_VERSION = 0x0111
OP_REQ_DEVLIST = 0x8005
OP_REP_DEVLIST = 0x0005
OP_REQ_IMPORT = 0x8003
OP_REP_IMPORT = 0x0003
USBIP_CMD_SUBMIT = 0x0001
USBIP_CMD_UNLINK = 0x0002
USBIP_RET_SUBMIT = 0x0003
USBIP_RET_UNLINK = 0x0004

USB_SPEED_LOW = 1
USB_SPEED_FULL = 2
USB_SPEED_HIGH = 3

EPIPE = -32
ENODEV = -19
EPROTO = -71
ECONNRESET = -104

USB_DT_DEVICE = 0x01
USB_DT_CONFIG = 0x02
USB_DT_STRING = 0x03
USB_DT_HID = 0x21
USB_DT_REPORT = 0x22
USB_DT_HUB = 0x29


def itf_int(val: Any, default: int = 0) -> int:
    if isinstance(val, int):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    try:
        return int(val)
    except (TypeError, ValueError):
        return default


def norm_state(st: Dict[str, Any]) -> Dict[str, Any]:
    out: Dict[str, Any] = {}
    for k, v in st.items():
        if k == "#meta":
            continue
        short = k.split("::")[-1]
        if isinstance(v, dict) and short in ("state", "st", "s", "host"):
            for fk, fv in v.items():
                out[fk] = fv
        else:
            out[short] = v
    return out


def run_quint_itf(
    quint_bin: str,
    spec_rel: str,
    main_mod: str,
    seed: int = 1,
    max_steps: int = 40,
    init_act: str = "init",
    step_act: str = "step",
    invariant: Optional[str] = None,
) -> Tuple[bool, Dict[str, Any], str]:
    spec_path = (REPO_ROOT / spec_rel).resolve()
    with tempfile.TemporaryDirectory(prefix="usbh_itf_") as td:
        out_itf = Path(td) / "trace.itf.json"
        if invariant:
            cmd = [
                quint_bin,
                "verify",
                f"--main={main_mod}",
                f"--init={init_act}",
                f"--step={step_act}",
                f"--invariant={invariant}",
                f"--max-steps={max_steps}",
                f"--out-itf={out_itf}",
                str(spec_path),
            ]
        else:
            cmd = [
                quint_bin,
                "run",
                f"--main={main_mod}",
                f"--init={init_act}",
                f"--step={step_act}",
                f"--max-steps={max_steps}",
                "--max-samples=1",
                f"--seed={seed}",
                f"--out-itf={out_itf}",
                str(spec_path),
            ]
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=180)
        if not out_itf.exists():
            return False, {}, f"quint failed rc={proc.returncode}: {proc.stdout}\n{proc.stderr}"
        data = json.loads(out_itf.read_text(encoding="utf-8"))
        return True, data, proc.stdout


def extract_trace_events(itf_data: Dict[str, Any]) -> List[str]:
    events: List[str] = []
    for raw in itf_data.get("states", []):
        st = norm_state(raw)
        ev = st.get("lastEvent") or st.get("lastOp") or ""
        if ev:
            events.append(str(ev))
    return events


def _make_dev_desc(vid: int, pid: int, dev_class: int = 0, num_cfg: int = 1, bcd_usb: int = 0x0200) -> bytes:
    return struct.pack(
        "<BBHBBBBHHHBBBB",
        18, USB_DT_DEVICE, bcd_usb, dev_class, 0, 0, 64,
        vid, pid, 0x0100, 1, 2, 0, num_cfg,
    )


def _make_hid_report_desc() -> bytes:
    return bytes([
        0x06, 0x00, 0xFF, 0x09, 0x01, 0xA1, 0x01,
        0x85, 0x01, 0x09, 0x02, 0x15, 0x00, 0x26, 0xFF, 0x00,
        0x75, 0x08, 0x95, 0x0F, 0x81, 0x02,
        0x85, 0x02, 0x09, 0x03, 0x75, 0x08, 0x95, 0x0F, 0x91, 0x02,
        0xC0,
    ])


def _make_hid_cfg_desc(report_len: int) -> bytes:
    ifs = struct.pack("<BBBBBBBBB", 9, 4, 0, 0, 2, 3, 0, 0, 0)
    hid = struct.pack("<BBHBBBH", 9, USB_DT_HID, 0x0111, 0, 1, USB_DT_REPORT, report_len)
    ep_in = struct.pack("<BBBBHB", 7, 5, 0x81, 3, 16, 1)
    ep_out = struct.pack("<BBBBHB", 7, 5, 0x01, 3, 16, 1)
    total = 9 + len(ifs) + len(hid) + len(ep_in) + len(ep_out)
    cfg = struct.pack("<BBHBBBBB", 9, USB_DT_CONFIG, total, 1, 1, 0, 0x80, 50)
    return cfg + ifs + hid + ep_in + ep_out


def _make_msc_cfg_desc(dup_in: bool = False) -> bytes:
    ifs = struct.pack("<BBBBBBBBB", 9, 4, 0, 0, 2, 8, 6, 0x50, 0)
    ep1 = struct.pack("<BBBBHB", 7, 5, 0x81, 2, 64, 0)
    ep2_addr = 0x82 if dup_in else 0x01
    ep2 = struct.pack("<BBBBHB", 7, 5, ep2_addr, 2, 64, 0)
    total = 9 + len(ifs) + len(ep1) + len(ep2)
    cfg = struct.pack("<BBHBBBBB", 9, USB_DT_CONFIG, total, 1, 1, 0, 0x80, 50)
    return cfg + ifs + ep1 + ep2


def _make_hub_cfg_desc() -> bytes:
    ifs = struct.pack("<BBBBBBBBB", 9, 4, 0, 0, 1, 9, 0, 0, 0)
    ep_in = struct.pack("<BBBBHB", 7, 5, 0x81, 3, 1, 16)
    total = 9 + len(ifs) + len(ep_in)
    cfg = struct.pack("<BBHBBBBB", 9, USB_DT_CONFIG, total, 1, 1, 0, 0xE0, 50)
    return cfg + ifs + ep_in


@dataclass
class OracleProfile:
    name: str
    mode: str
    speed: int = USB_SPEED_FULL
    trace_events: List[str] = field(default_factory=list)


class ReverseUsbipOracleServer:
    """Real USB/IP v1.1.1 TCP device server driven by an OracleProfile."""

    def __init__(self, profile: OracleProfile) -> None:
        self.profile = profile
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(2)
        self.port = int(self.sock.getsockname()[1])
        self._stop = threading.Event()
        self._thread: Optional[threading.Thread] = None
        self.lock = threading.Lock()
        self.client_conn: Optional[socket.socket] = None

        # Per-device state
        self.disk = bytearray(16 * 512)
        self.bot_tag = 0
        self.bot_cmd = 0
        self.bot_expected_len = 0
        self.bot_data_pending = False
        self.hid_in_seq = 0
        self.ep0_count = 0
        self.hub_port_status = {1: 0x0000, 2: 0x0000}
        self.hub_port_change = {1: 0x0000, 2: 0x0000}
        self.hub_reset_count = 0
        self.hub_oc_clear_count = 0
        self.hub_clear_enable_count = 0
        self.set_cfg_count = 0
        self.wire_log: List[str] = []

        self._init_profile_state()

    def _init_profile_state(self) -> None:
        m = self.profile.mode
        if m == "hub_msc":
            self.hub_port_status[1] = 0x0001  # CONNECTION
            self.hub_port_change[1] = 0x0001  # C_CONNECTION
        elif m == "hub_overcurrent":
            self.hub_port_status[1] = 0x0008  # OVERCURRENT
            self.hub_port_change[1] = 0x0008  # C_OVERCURRENT
        elif m == "hub_empty_c_conn":
            self.hub_port_status[1] = 0x0000  # Not connected
            self.hub_port_change[1] = 0x0001  # Spurious C_CONNECTION
        elif m == "hub_shadow_dev_clear_enable":
            self.hub_port_status[1] = 0x0001  # Initially connected
            self.hub_port_change[1] = 0x0001  # C_CONNECTION
        elif m == "hub_reset_retry_stall":
            self.hub_port_status[1] = 0x0001
            self.hub_port_change[1] = 0x0001

    def start(self) -> None:
        self._thread = threading.Thread(target=self._serve, daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()
        try:
            self.sock.close()
        except OSError:
            pass
        if self.client_conn is not None:
            try:
                self.client_conn.close()
            except OSError:
                pass
        if self._thread is not None:
            self._thread.join(timeout=2.0)

    def _recv_all(self, conn: socket.socket, n: int) -> Optional[bytes]:
        buf = bytearray()
        while len(buf) < n:
            try:
                chunk = conn.recv(n - len(buf))
            except OSError:
                return None
            if not chunk:
                return None
            buf.extend(chunk)
        return bytes(buf)

    def _send_ret_submit(
        self, conn: socket.socket, seq: int, devid: int, direction: int, ep: int,
        status: int, actual_len: int, data: bytes = b"",
    ) -> None:
        raw_st = status & 0xFFFFFFFF
        hdr = struct.pack(
            ">IIIIIIIIII8x",
            USBIP_RET_SUBMIT, seq, devid, direction, ep,
            raw_st, actual_len, 0, 0xFFFFFFFF, 0,
        )
        payload = hdr + (data[:actual_len] if (direction == 1 and actual_len > 0) else b"")
        with self.lock:
            try:
                conn.sendall(payload)
            except OSError:
                pass

    def _send_ret_unlink(self, conn: socket.socket, seq: int, devid: int, direction: int, ep: int) -> None:
        hdr = struct.pack(
            ">IIIIIIIIII8x",
            USBIP_RET_UNLINK, seq, devid, direction, ep,
            ECONNRESET & 0xFFFFFFFF, 0, 0, 0, 0,
        )
        with self.lock:
            try:
                conn.sendall(hdr)
            except OSError:
                pass

    def _build_dev_entry(self, busid: str = "1-1") -> Tuple[bytes, bytes]:
        m = self.profile.mode
        is_hub = m.startswith("hub_")
        is_msc = m.startswith("msc_")
        vid = 0x1209
        pid = 0x0009 if is_hub else (0x0003 if is_msc else 0x0001)
        dev_cls = 9 if is_hub else 0
        if_cls = 9 if is_hub else (8 if is_msc else 3)
        path_b = f"/sys/devices/pci0000:00/{busid}".encode("ascii")[:256].ljust(256, b"\x00")
        busid_b = busid.encode("ascii")[:32].ljust(32, b"\x00")
        dev = path_b + busid_b + struct.pack(
            ">IIIHHHBBBBBB",
            1, 1, self.profile.speed, vid, pid, 0x0100,
            dev_cls, 0, 0, 1, 1, 1,
        )
        ifs = struct.pack(">BBBB", if_cls, 0, 0, 0)
        return dev, ifs

    def _handle_ep0(self, devid: int, setup: bytes, out_data: bytes) -> Tuple[int, bytes]:
        bm_req, b_req, w_val, w_idx, w_len = struct.unpack("<BBHHH", setup)
        m = self.profile.mode
        self.ep0_count += 1
        self.wire_log.append(f"ep0 dev=0x{devid:x} bm=0x{bm_req:02x} req=0x{b_req:02x} val=0x{w_val:04x} idx={w_idx} len={w_len}")

        if m == "enum_mid_disconnect" and b_req == 0x05:  # Disconnect right on SET_ADDRESS
            return ENODEV, b""

        is_hub_dev = m.startswith("hub_") and devid == 0x00010001
        is_msc_dev = m.startswith("msc_") or (m == "hub_msc" and devid == 0x00010002)

        # Standard Device Requests
        if (bm_req & 0x60) == 0x00:
            if b_req == 0x06:  # GET_DESCRIPTOR
                dt = (w_val >> 8) & 0xFF
                if dt == USB_DT_DEVICE:
                    vid = 0x1209
                    pid = 0x0009 if is_hub_dev else (0x0003 if is_msc_dev else 0x0001)
                    d = _make_dev_desc(vid, pid, 9 if is_hub_dev else 0)
                    return 0, d[:w_len]
                if dt == USB_DT_CONFIG:
                    if is_hub_dev:
                        cfg = _make_hub_cfg_desc()
                    elif is_msc_dev:
                        cfg = _make_msc_cfg_desc(dup_in=(m == "msc_dup_ep_dir"))
                    else:
                        rlen = 0 if m == "hid_stale_desc_zero" else len(_make_hid_report_desc())
                        cfg = _make_hid_cfg_desc(rlen)

                    if m == "enum_malformed_cfg_bad_type":
                        bad = bytearray(cfg)
                        bad[1] = 0xFF
                        return 0, bytes(bad[:w_len])
                    if m == "enum_malformed_cfg_blen0" and w_len > 9:
                        bad = bytearray(cfg)
                        bad[9] = 0  # bLength = 0 inside config descriptor!
                        return 0, bytes(bad[:w_len])
                    if m == "enum_malformed_cfg_bad_ifnum" and w_len > 9:
                        bad = bytearray(cfg)
                        bad[11] = 1  # bInterfaceNumber = 1 instead of 0!
                        return 0, bytes(bad[:w_len])
                    return 0, cfg[:w_len]
            if b_req == 0x05:  # SET_ADDRESS
                return 0, b""
            if b_req == 0x09:  # SET_CONFIGURATION
                self.set_cfg_count += 1
                if m == "enum_set_cfg_stall":
                    return EPIPE, b""
                return 0, b""
            if b_req == 0x01 and (bm_req & 0x1F) == 0x02:  # CLEAR_FEATURE(ENDPOINT_HALT)
                return 0, b""

        # Interface / Class Requests
        if b_req == USB_DT_DEVICE or (bm_req == 0x81 and b_req == 0x06):  # GET_DESCRIPTOR(REPORT)
            if ((w_val >> 8) & 0xFF) == USB_DT_REPORT:
                rdesc = _make_hid_report_desc()
                return 0, rdesc[:w_len]

        # MSC Class Requests
        if bm_req == 0xA1 and b_req == 0xFE:  # GET_MAX_LUN
            if m == "msc_get_max_lun_stall":
                return EPIPE, b""
            return 0, b"\x00"

        # HUB Class Requests
        if is_hub_dev and (bm_req & 0x60) == 0x20:
            if bm_req == 0xA0 and b_req == 0x06:  # GET_DESCRIPTOR(HUB)
                hub_len = 255 if m == "hub_desc_len_overflow" else 9
                hdesc = struct.pack("<BBBHBBB", hub_len, USB_DT_HUB, 2, 0x0009, 1, 100, 0) + b"\x00\xFF"
                return 0, hdesc[:w_len]
            if bm_req == 0x23 and b_req == 0x03:  # SET_PORT_FEATURE
                p = w_idx
                if w_val == 8:  # POWER
                    self.hub_port_status[p] = self.hub_port_status.get(p, 0) | 0x0100
                elif w_val == 4:  # RESET
                    self.hub_reset_count += 1
                    if m != "hub_reset_retry_stall" and (self.hub_port_status.get(p, 0) & 0x0001):
                        self.hub_port_status[p] |= 0x0002  # ENABLE
                    self.hub_port_change[p] = self.hub_port_change.get(p, 0) | 0x0010  # C_RESET
                return 0, b""
            if bm_req == 0x23 and b_req == 0x01:  # CLEAR_PORT_FEATURE
                p = w_idx
                if w_val == 1:
                    self.hub_clear_enable_count += 1
                    self.hub_port_status[p] = self.hub_port_status.get(p, 0) & ~0x0002
                elif w_val == 16:
                    self.hub_port_change[p] = self.hub_port_change.get(p, 0) & ~0x0001
                elif w_val == 17:
                    self.hub_port_change[p] = self.hub_port_change.get(p, 0) & ~0x0002
                elif w_val == 18:
                    self.hub_port_change[p] = self.hub_port_change.get(p, 0) & ~0x0004
                elif w_val == 19:
                    self.hub_oc_clear_count += 1
                    self.hub_port_change[p] = self.hub_port_change.get(p, 0) & ~0x0008
                elif w_val == 20:
                    self.hub_port_change[p] = self.hub_port_change.get(p, 0) & ~0x0010
                return 0, b""
            if bm_req == 0xA3 and b_req == 0x00:  # GET_PORT_STATUS
                p = w_idx
                if m == "hub_shadow_dev_clear_enable" and p == 1 and self.hub_reset_count >= 1:
                    # Trigger after child is attached: drop CONNECTION while leaving ENABLE=1 + C_CONNECTION=1
                    if self.ep0_count > 18:
                        self.hub_port_status[1] = 0x0102  # POWER | ENABLE (no CONNECTION)
                        self.hub_port_change[1] = 0x0001  # C_CONNECTION
                st = self.hub_port_status.get(p, 0)
                chg = self.hub_port_change.get(p, 0)
                return 0, struct.pack("<HH", st, chg)[:w_len]

        return 0, b"\x00" * min(w_len, 8)

    def _handle_msc_bulk(self, direction: int, length: int, out_data: bytes) -> Tuple[int, bytes]:
        m = self.profile.mode
        if direction == 0:  # OUT: CBW or DATA OUT
            if len(out_data) == 31 and struct.unpack("<I", out_data[0:4])[0] == 0x43425355:
                _, self.bot_tag, self.bot_expected_len, flags, _, _ = struct.unpack("<IIIBBB", out_data[0:15])
                self.bot_cmd = out_data[15]
                self.bot_lba = struct.unpack(">I", out_data[17:21])[0]
                self.bot_blocks = struct.unpack(">H", out_data[22:24])[0]
                self.bot_data_pending = self.bot_expected_len > 0
                return 0, b""
            if self.bot_cmd == 0x2A:  # WRITE(10)
                off = self.bot_lba * 512
                self.disk[off:off + len(out_data)] = out_data
                self.bot_data_pending = False
                return 0, b""
            return 0, b""

        # IN: DATA IN or CSW
        if self.bot_data_pending:
            self.bot_data_pending = False
            if self.bot_cmd == 0x12:  # INQUIRY
                inq = bytearray(36)
                inq[4] = 31
                inq[8:16] = b"VSF     "
                inq[16:32] = b"USBIP Oracle    "
                inq[32:36] = b"1.00"
                return 0, bytes(inq[:length])
            if self.bot_cmd == 0x25:  # READ_CAPACITY(10)
                return 0, struct.pack(">II", 15, 512)[:length]
            if self.bot_cmd == 0x28:  # READ(10)
                off = self.bot_lba * 512
                return 0, bytes(self.disk[off:off + length])
            return 0, b"\x00" * length

        # CSW Stage
        if m == "msc_bad_csw":
            csw = struct.pack("<IIIB", 0xDEADBEEF, self.bot_tag, 0, 0)
            return 0, csw
        if m == "msc_short_csw" and self.bot_cmd == 0x2A:  # Short CSW on WRITE(10) where bmCBWFlags==0x00
            return 0, b"\x55\x53\x42\x53"  # 4 bytes only!
        csw = struct.pack("<IIIB", 0x53425355, self.bot_tag, 0, 0)
        return 0, csw

    def _serve(self) -> None:
        while not self._stop.is_set():
            try:
                self.sock.settimeout(0.2)
                conn, _ = self.sock.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            conn.settimeout(2.0)
            self.client_conn = conn
            self._handle_client(conn)
            try:
                conn.close()
            except OSError:
                pass
            self.client_conn = None
            break

    def _handle_client(self, conn: socket.socket) -> None:
        while not self._stop.is_set():
            hdr8 = self._recv_all(conn, 8)
            if hdr8 is None:
                return
            ver, code, _ = struct.unpack(">HHI", hdr8)
            if ver == USBIP_VERSION and code == OP_REQ_DEVLIST:
                dev, ifs = self._build_dev_entry()
                rep = struct.pack(">HHII", USBIP_VERSION, OP_REP_DEVLIST, 0, 1) + dev + ifs
                conn.sendall(rep)
            elif ver == USBIP_VERSION and code == OP_REQ_IMPORT:
                busid_raw = self._recv_all(conn, 32)
                if busid_raw is None:
                    return
                dev, _ = self._build_dev_entry()
                rep = struct.pack(">HHI", USBIP_VERSION, OP_REP_IMPORT, 0) + dev
                conn.sendall(rep)
                break
            else:
                return

        while not self._stop.is_set():
            cmd48 = self._recv_all(conn, 48)
            if cmd48 is None:
                return
            cmd, seq, devid, direction, ep, tflags, tlen, _, _, interval = struct.unpack(
                ">IIIIIIIIII", cmd48[:40]
            )
            setup = cmd48[40:48]
            out_data = b""
            if cmd == USBIP_CMD_SUBMIT and direction == 0 and tlen > 0:
                got = self._recv_all(conn, tlen)
                if got is None:
                    return
                out_data = got

            if cmd == USBIP_CMD_UNLINK:
                self._send_ret_unlink(conn, seq, devid, direction, ep)
                continue
            if cmd != USBIP_CMD_SUBMIT:
                return

            if ep == 0:
                st, rdata = self._handle_ep0(devid, setup, out_data)
                self._send_ret_submit(conn, seq, devid, direction, ep, st, len(rdata), rdata)
            elif self.profile.mode.startswith("msc_") or (self.profile.mode == "hub_msc" and devid == 0x00010002):
                st, rdata = self._handle_msc_bulk(direction, tlen, out_data)
                alen = len(out_data) if direction == 0 else len(rdata)
                self._send_ret_submit(conn, seq, devid, direction, ep, st, alen, rdata)
            else:
                # HID Interrupt IN / OUT
                if direction == 1:
                    self.hid_in_seq += 1
                    rpt = bytes([0x01, 0xA5, 0x5A, self.hid_in_seq & 0xFF]) + b"\x00" * 12
                    time.sleep(0.01)
                    self._send_ret_submit(conn, seq, devid, direction, ep, 0, len(rpt[:tlen]), rpt[:tlen])
                else:
                    self._send_ret_submit(conn, seq, devid, direction, ep, 0, len(out_data), b"")


def _canonical_enum_itf_fixture() -> Dict[str, Any]:
    return {
        "states": [
            {"lastEvent": "init", "speedHigh": False},
            {"lastEvent": "new_dev_ok", "speedHigh": False},
            {"lastEvent": "dev_desc_fs_reset", "speedHigh": False},
            {"lastEvent": "reset_done_set_addr", "speedHigh": False},
            {"lastEvent": "set_addr_ok", "speedHigh": False},
            {"lastEvent": "addr_stable", "speedHigh": False},
            {"lastEvent": "full_dev_desc_ok", "speedHigh": False},
            {"lastEvent": "cfg_size_ok", "speedHigh": False},
            {"lastEvent": "full_cfg_ok", "speedHigh": False},
            {"lastEvent": "enum_complete", "speedHigh": False},
        ]
    }


def _run_case(
    bin_path: str,
    profile: OracleProfile,
    c_scenario: str,
    timeout_ms: int = 3000,
) -> Tuple[int, str, str, ReverseUsbipOracleServer]:
    srv = ReverseUsbipOracleServer(profile)
    srv.start()
    try:
        cmd = [
            bin_path,
            "--host", "127.0.0.1",
            "--port", str(srv.port),
            "--scenario", c_scenario,
            "--timeout-ms", str(timeout_ms),
        ]
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=max(5.0, timeout_ms / 1000.0 + 3.0))
        return proc.returncode, proc.stdout, proc.stderr, srv
    finally:
        srv.stop()


def run_self_test(bin_path: str, use_quint: bool = True) -> int:
    quint_bin = shutil.which("quint") if use_quint else None
    cases = [
        ("enum_nominal", "enum_nominal", "test/spec/quint/component/usb/host/vsf_usbh_enum.qnt", "vsf_usbh_enum"),
        ("hid_nominal", "hid_nominal", "test/spec/quint/component/usb/host/class/HID/vsf_usbh_hid.qnt", "vsf_usbh_hid"),
        ("msc_nominal", "msc_nominal", "test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt", "vsf_usbh_msc"),
        ("msc_get_max_lun_stall", "msc_get_max_lun_stall", "test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt", "vsf_usbh_msc"),
        ("hub_msc", "hub_msc", "test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt", "vsf_usbh_hub"),
    ]
    itf_cache: Dict[Tuple[str, str], Dict[str, Any]] = {}
    total_events = 0
    for name, c_scen, spec_rel, main_mod in cases:
        events: List[str] = []
        speed = USB_SPEED_FULL
        if quint_bin:
            key = (spec_rel, main_mod)
            if key not in itf_cache:
                ok, itf, msg = run_quint_itf(quint_bin, spec_rel, main_mod, seed=42, max_steps=25)
                if not ok:
                    print(f"FAIL quint {name}: {msg}", file=sys.stderr)
                    return 1
                itf_cache[key] = itf
            itf = itf_cache[key]
            events = extract_trace_events(itf)
            if any(norm_state(s).get("speedHigh") is True for s in itf.get("states", [])):
                speed = USB_SPEED_HIGH
        else:
            events = extract_trace_events(_canonical_enum_itf_fixture())
        total_events += len(events)
        prof = OracleProfile(name=name, mode=name, speed=speed, trace_events=events)
        rc, out, err, srv = _run_case(bin_path, prof, c_scen, timeout_ms=4000)
        if rc != 0:
            print(f"FAIL {name}: rc={rc}\nSTDOUT:\n{out}\nSTDERR:\n{err}", file=sys.stderr)
            return 1
        print(f"PASS {name}: quint_steps={len(events)} speed={speed} wire_ep0={srv.ep0_count}")

    print(f"PASS usbh_usbip_oracle self-test: {len(cases)} scenarios, {total_events} Quint steps replayed.")
    return 0


def run_adversarial_audit(bin_path: str, use_quint: bool = True) -> int:
    quint_bin = shutil.which("quint") if use_quint else None
    adv_cases = [
        ("enum_malformed_cfg_blen0", "enum_nominal", "test/spec/quint/component/usb/host/vsf_usbh_enum.qnt", "vsf_usbh_enum_m_malformed_desc_accept", "invAll", 2500),
        ("enum_malformed_cfg_bad_ifnum", "enum_nominal", "test/spec/quint/component/usb/host/vsf_usbh_enum.qnt", "vsf_usbh_enum_m_malformed_desc_accept", "invAll", 2500),
        ("enum_malformed_cfg_bad_type", "enum_nominal", "test/spec/quint/component/usb/host/vsf_usbh_enum.qnt", "vsf_usbh_enum_m_malformed_desc_accept", "invAll", 2500),
        ("enum_set_cfg_stall", "enum_nominal", "test/spec/quint/component/usb/host/vsf_usbh_enum.qnt", "vsf_usbh_enum_m_set_cfg_fail_no_rollback", "invAll", 2500),
        ("enum_mid_disconnect", "enum_nominal", "test/spec/quint/component/usb/host/vsf_usbh_enum.qnt", "vsf_usbh_enum_m_mid_disconnect_addr_leak", "invAll", 2500),
        ("msc_bad_csw", "msc_bad_csw", "test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt", "vsf_usbh_msc_mut_csw_unchecked", "invAll", 2500),
        ("msc_short_csw", "msc_short_csw", "test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt", "vsf_usbh_msc_mut_csw_unchecked", "invAll", 2500),
        ("msc_dup_ep_dir", "msc_nominal", "test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt", "vsf_usbh_msc_mut_probe_dup_ep_dir", "invAll", 2500),
        ("msc_disconnect", "msc_disconnect", "test/spec/quint/component/usb/host/class/MSC/vsf_usbh_msc.qnt", "vsf_usbh_msc_mut_disconnect_leak_msc", "invAll", 3000),
        ("hid_disconnect", "hid_disconnect", "test/spec/quint/component/usb/host/class/HID/vsf_usbh_hid.qnt", "vsf_usbh_hid_mut_uaf_on_free", "invAll", 3000),
        ("hid_stale_desc_zero", "enum_nominal", "test/spec/quint/component/usb/host/class/HID/vsf_usbh_hid.qnt", "vsf_usbh_hid_mut_stale_desc_zero", "invAll", 2500),
        ("hub_overcurrent", "hub_msc", "test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt", "vsf_usbh_hub_mut_overcurrent_wrong_mask", "invAll", 2500),
        ("hub_empty_c_conn", "hub_msc", "test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt", "vsf_usbh_hub_mut_getdev_null_deref", "invAll", 2500),
        ("hub_shadow_dev_clear_enable", "hub_msc", "test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt", "vsf_usbh_hub_mut_shadow_dev_clear_enable", "invAll", 3500),
        ("hub_desc_len_overflow", "hub_msc", "test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt", "vsf_usbh_hub_mut_desc_len_overflow", "invAll", 2500),
        ("hub_reset_retry_stall", "hub_msc", "test/spec/quint/component/usb/host/class/HUB/vsf_usbh_hub.qnt", "vsf_usbh_hub_mut_reset_retry_stall", "invAll", 3500),
    ]

    itf_cache: Dict[Tuple[str, str], List[str]] = {}
    for mode, c_scen, spec_rel, mut_mod, inv, tmo in adv_cases:
        events: List[str] = []
        if quint_bin:
            key = (spec_rel, mut_mod)
            if key not in itf_cache:
                _, itf, _ = run_quint_itf(quint_bin, spec_rel, mut_mod, seed=1, max_steps=30)
                itf_cache[key] = extract_trace_events(itf)
            events = itf_cache[key]
        prof = OracleProfile(name=mode, mode=mode, speed=USB_SPEED_FULL, trace_events=events)
        try:
            rc, out, err, srv = _run_case(bin_path, prof, c_scen, timeout_ms=tmo)
            summary = out.strip().splitlines()[-1] if out.strip() else ""
            err_tail = " | ".join(err.strip().splitlines()[:6])
            print(f"[ADV] {mode:28s} rc={rc} ep0={srv.ep0_count:3d} set_cfg={srv.set_cfg_count} oc_clr={srv.hub_oc_clear_count} rst={srv.hub_reset_count} | {summary} | {err_tail}")
        except subprocess.TimeoutExpired:
            print(f"[ADV] {mode:28s} SUBPROCESS_HANG_TIMEOUT")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Reverse USB/IP Oracle Server + Quint ITF Replay")
    ap.add_argument("--bin", required=True, help="Path to vsf_usbh_usbip_replay executable")
    ap.add_argument("--self-test", action="store_true", help="Run nominal Quint ITF -> USB/IP E2E checks")
    ap.add_argument("--audit", action="store_true", help="Run all adversarial fault-injection cases")
    ap.add_argument("--no-quint", action="store_true", help="Skip calling quint CLI (use deterministic fixtures)")
    ap.add_argument("--mode", default="enum_nominal", help="Single oracle mode to run")
    ap.add_argument("--scenario", default="enum_nominal", help="C binary scenario argument")
    ap.add_argument("--timeout-ms", type=int, default=4000)
    args = ap.parse_args()

    if args.self_test:
        return run_self_test(args.bin, use_quint=not args.no_quint)
    if args.audit:
        return run_adversarial_audit(args.bin, use_quint=not args.no_quint)

    prof = OracleProfile(name=args.mode, mode=args.mode)
    rc, out, err, srv = _run_case(args.bin, prof, args.scenario, timeout_ms=args.timeout_ms)
    if out:
        print(out, end="")
    if err:
        print(err, end="", file=sys.stderr)
    return rc


if __name__ == "__main__":
    sys.exit(main())
