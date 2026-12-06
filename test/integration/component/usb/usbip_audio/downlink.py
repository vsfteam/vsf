# SPDX-License-Identifier: Apache-2.0
import argparse
import collections
from contextlib import contextmanager
import ctypes
from ctypes import wintypes
import os
import re
from pathlib import Path
import socket
import struct
import subprocess
import time
import uuid

IMPORT_REQUEST = 0x8003
IMPORT_REPLY = 0x0003
PROTOCOL_VERSION = 0x0111
SUBMIT = 1
SUBMIT_REPLY = 3
PACKET_SIZE = 384
INTERFACE = 1
ENDPOINT = 1
PACKETS_PER_SECOND = 1000
WINDOW = 8
REPLY_TIMEOUT = 8
HEARTBEAT = re.compile(r"USB/IP audio main ms=(\d+) packets=(\d+)")
kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.CreateEventW.argtypes = (ctypes.c_void_p, wintypes.BOOL, wintypes.BOOL, wintypes.LPCWSTR)
kernel32.CreateEventW.restype = wintypes.HANDLE
kernel32.CloseHandle.argtypes = (wintypes.HANDLE,)
kernel32.WaitForSingleObject.argtypes = (wintypes.HANDLE, wintypes.DWORD)
kernel32.WaitForSingleObject.restype = wintypes.DWORD
WAIT_OBJECT_0 = 0
WAIT_TIMEOUT = 258
tick_ms = kernel32.GetTickCount64
tick_ms.argtypes = ()
tick_ms.restype = ctypes.c_uint64


class AudioReplyTimeout(TimeoutError):
    pass


def heartbeats(path):
    return [(int(tick), int(packets)) for tick, packets in HEARTBEAT.findall(
        path.read_text(errors="replace"))]


def receive(sock, size):
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise ConnectionError(f"peer closed after {len(data)}/{size} bytes")
        data.extend(chunk)
    return data


def connect(port, server):
    deadline = time.monotonic() + 8
    while True:
        try:
            sock = socket.create_connection(("127.0.0.1", port), timeout=REPLY_TIMEOUT)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            return sock
        except ConnectionRefusedError:
            if server.poll() is not None or time.monotonic() >= deadline:
                raise
            time.sleep(0.02)


def submit(sock, seq, endpoint, direction, size, data=b"", setup=bytes(8)):
    header = struct.pack("!10I8s", SUBMIT, seq, 0, direction, endpoint,
                         0, size, 0, 0, 0, setup)
    sock.sendall(header)
    if data:
        sock.sendall(data)


def reply(sock):
    fields = struct.unpack("!5Ii4I8s", receive(sock, 48))
    command, seq, _, _, _, status, actual, *_ = fields
    if command != SUBMIT_REPLY or status:
        raise ValueError(f"seq={seq} command={command} status={status} length={actual}")
    return seq, actual


def control(sock, seq, request_type, request, value, index=0, length=0):
    setup = struct.pack("<BBHHH", request_type, request, value, index, length)
    submit(sock, seq, 0, request_type >> 7, length, setup=setup)
    if reply(sock) != (seq, length):
        raise ValueError(f"unexpected control reply for request {request:#x}")
    return receive(sock, length) if length else b""


def setup_device(sock):
    request = struct.pack("!HHI32s", PROTOCOL_VERSION, IMPORT_REQUEST, 0, b"0")
    sock.sendall(request)
    if struct.unpack("!HHI", receive(sock, 8)) != (PROTOCOL_VERSION, IMPORT_REPLY, 0):
        raise ValueError("USB/IP import failed")
    receive(sock, 312)
    time.sleep(0.2)
    descriptor = control(sock, 1, 0x80, 6, 0x0100, length=18)
    if descriptor[8:12] != bytes.fromhex("feca0100"):
        raise ValueError("USB/IP server did not export the test device")
    control(sock, 2, 0x00, 9, 1)
    control(sock, 3, 0x01, 11, 1, INTERFACE)


@contextmanager
def heap_events(enabled, env):
    events = {}
    try:
        if enabled:
            for phase in ("LOCKED", "ALLOCATING", "UNLOCKED"):
                name = f"Local\\vsf-usbip-{uuid.uuid4()}-{phase}"
                handle = kernel32.CreateEventW(None, True, False, name)
                if not handle:
                    raise ctypes.WinError(ctypes.get_last_error())
                events[phase] = handle
                env[f"VSF_USBIP_TEST_HEAP_{phase}"] = name
        yield events
    finally:
        for handle in events.values():
            kernel32.CloseHandle(handle)


def wait_event(events, event, timeout_ms):
    result = kernel32.WaitForSingleObject(events[event], timeout_ms)
    if result == WAIT_TIMEOUT:
        return False
    if result != WAIT_OBJECT_0:
        raise ctypes.WinError(ctypes.get_last_error())
    return True


def reproduce_heap_preemption(sock, events, expected, log_path):
    setup_device(sock)
    block = struct.pack("<192h", *range(-96, 96))
    submit(sock, 4, ENDPOINT, 0, PACKET_SIZE, block)
    if reply(sock) != (4, PACKET_SIZE):
        raise ValueError("wrong reply for the initial audio packet")
    if not wait_event(events, "LOCKED", 5000):
        raise TimeoutError("the USB/IP TX worker did not lock the process heap")
    submit(sock, 5, ENDPOINT, 0, PACKET_SIZE, block)

    if expected == "completes":
        if not wait_event(events, "UNLOCKED", 5000):
            raise TimeoutError("the USB/IP TX worker did not release the process heap")
        if not wait_event(events, "ALLOCATING", 5000):
            raise TimeoutError("the second audio request did not reach the URB allocator")
        if reply(sock) != (5, PACKET_SIZE):
            raise ValueError("the second audio URB did not complete after the heap unlock")
        print("TX released the process heap before the second URB entered the allocator", flush=True)
        return

    if not wait_event(events, "ALLOCATING", 5000):
        raise TimeoutError("the second audio request did not reach the URB allocator")
    if wait_event(events, "UNLOCKED", 0):
        raise ValueError("the TX worker released the heap lock before preemption stalled the allocator")
    print("TX held the process heap while the second URB reached the allocator", flush=True)

    sock.settimeout(3)
    try:
        received = sock.recv(1)
    except TimeoutError:
        received = None
    if received is not None:
        raise ValueError("the thread scheduler returned data or closed the connection")
    if wait_event(events, "UNLOCKED", 0):
        raise ValueError("the TX worker was no longer holding the heap lock")
    now = tick_ms()
    samples = [sample for sample in heartbeats(log_path) if 0 <= now - sample[0] <= 2000]
    if len(samples) < 5 or now - samples[-1][0] > 1000 or any(packets != 1 for _, packets in samples):
        raise ValueError(f"the main loop did not keep running with exactly one audio packet: {samples}")
    print(f"observed expected reply timeout with main loop active, heartbeat samples={len(samples)}")


def play(sock, packets):
    setup_device(sock)
    pending = collections.deque()
    payload = struct.pack("<192h", *(range(-96, 96)))
    submitted = completed = 0
    started = time.monotonic()
    try:
        while completed < packets:
            if submitted < packets:
                wait = started + submitted / PACKETS_PER_SECOND - time.monotonic()
                if wait > 0:
                    time.sleep(wait)
                seq = submitted + 4
                submit(sock, seq, ENDPOINT, 0, PACKET_SIZE, payload)
                pending.append(seq)
                submitted += 1
            if len(pending) == WINDOW or submitted == packets:
                try:
                    seq, length = reply(sock)
                except TimeoutError as error:
                    raise AudioReplyTimeout(f"no reply for seq={pending[0]} after {completed} completions") from error
                if seq != pending[0] or length != PACKET_SIZE:
                    raise ValueError(f"expected seq={pending[0]} length={PACKET_SIZE}, got seq={seq} length={length}")
                pending.popleft()
                completed += 1
    finally:
        elapsed = time.monotonic() - started
        print(f"audio submitted={submitted} completed={completed} pending={list(pending)} elapsed={elapsed:.3f}s",
              flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("server", type=Path)
    parser.add_argument("--packets", type=int, default=6000)
    parser.add_argument("--heap-preemption", choices=("times-out", "completes"))
    args = parser.parse_args()
    if args.packets < WINDOW:
        parser.error(f"--packets must be at least {WINDOW}")

    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        port = listener.getsockname()[1]
    log_path = Path("usbip-audio-heap.log" if args.heap_preemption else "usbip-audio-server.log")
    env = dict(os.environ, VSF_USBIP_TEST_PORT=str(port))
    with heap_events(args.heap_preemption, env) as events, log_path.open("wb") as log:
        server = subprocess.Popen([str(args.server.resolve())], env=env, stdout=log,
                                  stderr=subprocess.STDOUT)
        try:
            with connect(port, server) as sock:
                if args.heap_preemption:
                    reproduce_heap_preemption(sock, events, args.heap_preemption, log_path)
                    if args.heap_preemption == "times-out":
                        return
                    args.packets = 2
                try:
                    if not args.heap_preemption:
                        play(sock, args.packets)
                except AudioReplyTimeout:
                    timeout_ms = tick_ms()
                    samples = [sample for sample in heartbeats(log_path) if 0 <= timeout_ms - sample[0] <= 2000]
                    active = len(samples) > 1 and timeout_ms - samples[-1][0] <= 500
                    print(f"audio reply timeout: main_active={active} timeout_ms={timeout_ms} "
                          f"main_samples_last_2s={len(samples)} last_samples={samples[-2:]}", flush=True)
                    raise
                deadline = time.monotonic() + 1
                while time.monotonic() < deadline:
                    samples = heartbeats(log_path)
                    if samples and samples[-1][1] == args.packets:
                        print(f"device consumed {args.packets} audio packets")
                        return
                    time.sleep(0.02)
                raise TimeoutError("device did not report consuming all acknowledged audio packets")
        finally:
            server.terminate()
            server.wait(timeout=5)
            print(log_path.read_text(errors="replace"), end="")


if __name__ == "__main__":
    main()
