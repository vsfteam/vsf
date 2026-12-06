"""usart_tx_fifo_irq suite host harness.

Firmware asserts internally via VSF_TEST_ASSERT; this script waits for
the test framework summary line and asserts all cases passed.

TX side only.
"""
from __future__ import annotations

from vsf_bench.capabilities.logic_analyzer import LogicAnalyzer

from pathlib import Path

from vsf_bench import LogicAnalyzerInstrument, SerialInstrument
from vsf_bench.vsf_test.marker import read_framework_windows
from vsf_bench.utils import batch_decode_uart, parse_uart_csv, read_csv_rows

def run(serial: SerialInstrument, test_params_yml=None):
    serial.expect_test_summary("usart_tx_fifo_irq")

def decode(adapter: LogicAnalyzer, channels: dict, capture_path: Path,
           decode_start_ns: int | None = None,
           decode_end_ns: int | None = None) -> None:
    dut_ch = channels.get("uart1_tx") or channels.get("uart0_tx")
    out_dir = capture_path.parent

    windows = read_framework_windows(adapter, channels, capture_path, "usart_tx_fifo_irq",
        decode_start_ns=decode_start_ns, decode_end_ns=decode_end_ns,
    )
    if not windows:
        print(f"[SKIP] usart_tx_fifo_irq: no framework windows found")
        return
    w = windows[0]
    assert w.case_idx == 0

    batch_decode_uart(adapter, capture_path, [
        (dut_ch, 115200, decode_start_ns, decode_end_ns,
         out_dir / "tx_fifo_irq.csv", "none", 8, 1.0)
    ])

    rows = read_csv_rows(out_dir / "tx_fifo_irq.csv")
    got = bytes(b for t, b in rows if w.start_ns <= t < w.end_ns)

    if len(got) == 0:
        print(f"[SKIP] CASE 0: no data on 'uart1_tx'/'uart0_tx' (LA probe not wired)")
        return

    # C firmware sends: 0xAA 0x55 0xA5 0x5A marker + counter (i & 0xFF)
    MARKER = b'\xaa\x55\xa5\x5a'
    if got[:4] != MARKER:
        print(f"[WARN] CASE 0: marker mismatch, expected {MARKER.hex(' ')} got {got[:16].hex(' ')}...")
    ok = True
    for i in range(4, min(len(got), 256)):
        if got[i] != (i & 0xFF):
            ok = False
            break
    if ok:
        print(f"[PASS] CASE 0  len={len(got)}  {got[:32].hex(' ')}...")
    else:
        print(f"[FAIL] CASE 0: counter mismatch at offset {i}, expected {i & 0xFF:#04x} got {got[i]:#04x}")
