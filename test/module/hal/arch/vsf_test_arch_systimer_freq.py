"""arch_systimer_freq scenario: verify systimer frequency via serial pulse markers.

Firmware prints its reported systimer frequency and a pulse_start marker carrying
the actual ``wait_ticks`` it will busy-wait, busy-waits that many ticks, then
prints pulse_end.  The host timestamps the wall-clock arrival of each marker via
``time.monotonic()`` and computes::

    measured_freq = actual_wait_ticks / (t1 - t0)

We verify BOTH:
  1. ``measured_freq`` matches ``reported_freq`` (hardware clock matches what
     firmware claims);
  2. When ``expected_freq_hz`` is configured, BOTH ``reported_freq`` and
     ``measured_freq`` match ``expected_freq_hz`` within tolerance (catching the
     case where hardware clock and firmware frequency constant are equally wrong).
"""
from __future__ import annotations

import re
import time

from vsf_bench import SerialInstrument, LogicAnalyzerInstrument, load_test_params

_REPORTED_FREQ_RE = re.compile(r"arch_systimer_freq:reported_freq=(\d+)")
_WAIT_TICKS_RE = re.compile(r"arch_systimer_freq:pulse_start[^\r\n]*\bwait_ticks=(\d+)")


def run(serial: SerialInstrument,
        la: LogicAnalyzerInstrument | None = None, test_params_yml=None) -> None:
    params = load_test_params(test_params_yml)
    scenario = params.get("arch_systimer_freq", {})
    host_cfg = scenario.get("host", {}) or {}
    raw_expected_freq = host_cfg.get("expected_freq_hz")
    expected_freq_hz = float(raw_expected_freq) if raw_expected_freq is not None else None
    tolerance_pct = float(host_cfg.get("tolerance_pct", 10.0))
    suite_timeout_s = float(scenario.get("suite_timeout_s", 15.0))

    rep_line = serial.expect(r"arch_systimer_freq:reported_freq=\d+", timeout=suite_timeout_s)
    if not rep_line:
        raise TimeoutError("arch_systimer_freq: missing reported_freq marker")
    rep_match = _REPORTED_FREQ_RE.search(rep_line)
    if not rep_match:
        raise AssertionError(f"arch_systimer_freq: invalid reported_freq line: {rep_line!r}")
    reported_freq_hz = float(rep_match.group(1))
    if reported_freq_hz <= 0.0:
        raise AssertionError(f"arch_systimer_freq: non-positive reported_freq={reported_freq_hz}")

    # Timestamp the arrival of the first pulse marker and parse actual wait_ticks
    start_line = serial.expect(r"arch_systimer_freq:pulse_start", timeout=suite_timeout_s)
    t0 = time.monotonic()
    if not start_line:
        raise TimeoutError("arch_systimer_freq: missing pulse_start marker")
    ticks_match = _WAIT_TICKS_RE.search(start_line)
    if not ticks_match:
        raise AssertionError(
            f"arch_systimer_freq: pulse_start missing wait_ticks=: {start_line!r}")
    actual_wait_ticks = float(ticks_match.group(1))
    if actual_wait_ticks <= 0.0:
        raise AssertionError(f"arch_systimer_freq: non-positive wait_ticks={actual_wait_ticks}")

    # Wait for the second marker (arrives after firmware busy-waits)
    end_line = serial.expect(r"arch_systimer_freq:pulse_end", timeout=suite_timeout_s)
    t1 = time.monotonic()
    if not end_line:
        raise TimeoutError("arch_systimer_freq: missing pulse_end marker")

    measured_interval_s = t1 - t0
    if measured_interval_s <= 0.0:
        raise AssertionError(
            f"arch_systimer_freq: non-positive measured_interval_s={measured_interval_s}")

    measured_freq_hz = actual_wait_ticks / measured_interval_s
    report_err_pct = (measured_freq_hz - reported_freq_hz) / reported_freq_hz * 100.0
    if abs(report_err_pct) > tolerance_pct:
        raise AssertionError(
            f"arch_systimer_freq: measured_freq={measured_freq_hz:.0f} Hz "
            f"!= reported_freq={reported_freq_hz:.0f} Hz "
            f"(err {report_err_pct:+.1f}% > +/-{tolerance_pct}%; "
            f"ticks={actual_wait_ticks:.0f}, interval={measured_interval_s * 1000:.0f} ms)")

    if expected_freq_hz is not None:
        if expected_freq_hz <= 0.0:
            raise AssertionError(
                f"arch_systimer_freq: non-positive expected_freq_hz={expected_freq_hz}")
        claimed_err_pct = (reported_freq_hz - expected_freq_hz) / expected_freq_hz * 100.0
        if abs(claimed_err_pct) > tolerance_pct:
            raise AssertionError(
                f"arch_systimer_freq: reported_freq={reported_freq_hz:.0f} Hz "
                f"!= expected={expected_freq_hz:.0f} Hz "
                f"(err {claimed_err_pct:+.1f}% > +/-{tolerance_pct}%)")
        expected_err_pct = (measured_freq_hz - expected_freq_hz) / expected_freq_hz * 100.0
        if abs(expected_err_pct) > tolerance_pct:
            raise AssertionError(
                f"arch_systimer_freq: measured_freq={measured_freq_hz:.0f} Hz "
                f"!= expected={expected_freq_hz:.0f} Hz "
                f"(err {expected_err_pct:+.1f}% > +/-{tolerance_pct}%)")

    print(f"[PASS] arch_systimer_freq: measured_freq={measured_freq_hz:.0f} Hz "
          f"reported={reported_freq_hz:.0f} Hz "
          f"(report_err {report_err_pct:+.1f}%, interval={measured_interval_s * 1000:.0f} ms)")

    # Remaining suite verdict from firmware trace
    serial.expect_test_summary("arch_systimer_freq", timeout=suite_timeout_s)
