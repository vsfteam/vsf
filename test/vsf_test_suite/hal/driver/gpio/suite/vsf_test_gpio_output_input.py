"""gpio_output_input scenario: drive GP A high/low → read on GP B (loopback).

Usage:
    vsf-bench-test board/pico/hardware-map.yml \\
        --script vsf.demo/vsf/test/vsf_test/gpio/suite/vsf_test_gpio_output_input.py \\
        --suite gpio_output_input

Requires the GPIO loopback fixture: a jumper between GP4 and GP5 (or
whichever pins the case lists in application/component/vsf-test/gpio.yml).

The firmware asserts internally via VSF_TEST_ASSERT; this script just
waits for the test framework summary line and asserts all cases passed.
"""
from __future__ import annotations

from vsf_bench.capabilities.logic_analyzer import LogicAnalyzer
from pathlib import Path

from vsf_bench import load_test_params, read_framework_windows, LogicAnalyzerInstrument, SerialInstrument

def run(serial: SerialInstrument, test_params_yml=None):
    serial.expect_test_summary("gpio_output_input")

def decode(adapter: LogicAnalyzer, channels: dict, capture_path: Path,
           decode_start_ns: int | None = None,
           decode_end_ns: int | None = None,
           marker_baud: int = 115200, test_params_yml=None) -> None:
    params = load_test_params(test_params_yml)
    scenario = params.get("gpio_output_input", {})
    cases = scenario.get("cases", [])
    if not cases:
        return

    la_channel = cases[0].get("la_channel", "gp25")
    try:
        ch = channels.get(la_channel)
    except KeyError:
        print(f"[SKIP] gpio_output_input decode: no LA channel for '{la_channel}'")
        return

    windows = read_framework_windows(adapter, channels, capture_path, "gpio_output_input",
        decode_start_ns=decode_start_ns, decode_end_ns=decode_end_ns,
        marker_baud=marker_baud,
    )
    window_by_idx = {w.case_idx: w for w in windows}

    for case in cases:
        idx = int(case["idx"])
        assert idx in window_by_idx, f"CASE {idx}: window missing"
        w = window_by_idx[idx]
        edges = adapter.read_digital_edges(capture_path, ch, start_ns=w.start_ns, end_ns=w.end_ns)
        assert len(edges) > 0, f"CASE {idx}: no edges detected on {la_channel}"
        print(f"[PASS] CASE {idx}  gpio_output_input  edges={len(edges)}")
