// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_i2c_abstract_bus", "main": "i2c_abstract_bus", "expect": "pass", "invariants": ["invAbsValid"], "source": "test/spec/quint/hal/README.md §5.1", "smoke": true}]}
module i2c_abstract_bus_types {
  pure val MAX_COUNT = 2

  type AbsI2cState = {
    enabled: bool,
    bus: str,
    inFlight: bool,
    reqCount: int,
    transferred: int,
    outcome: str,
  }

  pure def absStateValid(s: AbsI2cState): bool = all {
    s.bus.in(Set("idle", "open", "unknown")),
    s.outcome.in(Set("none", "cpl", "err", "aborted")),
    0 <= s.reqCount and s.reqCount <= MAX_COUNT,
    0 <= s.transferred and s.transferred <= s.reqCount,
    not(s.enabled) implies not(s.inFlight),
    s.inFlight implies (s.outcome == "none"),
    (s.outcome == "cpl") implies (s.transferred == s.reqCount),
    (s.outcome == "none" and not(s.inFlight)) implies (s.reqCount == 0 and s.transferred == 0),
  }

  pure def absStepValid(p: AbsI2cState, q: AbsI2cState): bool = any {
    p == q,
    // Lifecycle enable
    all {
      not(p.enabled), not(p.inFlight),
      q.enabled, not(q.inFlight),
      q.bus == p.bus,
      q.reqCount == p.reqCount,
      q.transferred == p.transferred,
      q.outcome == p.outcome,
    },
    // Lifecycle disable (idle or aborting in-flight)
    all {
      p.enabled,
      not(q.enabled), not(q.inFlight),
      q.bus.in(Set("idle", "open", "unknown")),
      if (p.inFlight) (q.outcome.in(Set("aborted", "err")) and q.reqCount == p.reqCount and q.transferred == p.transferred)
      else (q.outcome == p.outcome and q.reqCount == p.reqCount and q.transferred == p.transferred),
    },
    // Async disable completion / bus release while disabled
    all {
      not(p.enabled), not(p.inFlight),
      not(q.enabled), not(q.inFlight),
      q.bus.in(Set("idle", "unknown")),
      q.reqCount == p.reqCount,
      q.transferred == p.transferred,
      q.outcome == p.outcome,
    },
    // Lifecycle init/fini reset when disabled
    all {
      not(p.enabled), not(p.inFlight),
      not(q.enabled), not(q.inFlight),
      q.bus.in(Set("idle", "open", "unknown")),
      q.reqCount == 0, q.transferred == 0, q.outcome == "none",
    },
    // Accept master_request
    all {
      p.enabled, not(p.inFlight),
      q.enabled, q.inFlight,
      q.bus == p.bus,
      0 <= q.reqCount and q.reqCount <= MAX_COUNT,
      q.transferred == 0,
      q.outcome == "none",
    },
    // Byte transfer progress while in-flight
    all {
      p.enabled, p.inFlight,
      q.enabled, q.inFlight,
      q.bus == p.bus,
      q.reqCount == p.reqCount,
      q.transferred == p.transferred + 1,
      q.transferred <= q.reqCount,
      q.outcome == "none",
    },
    // Normal completion
    all {
      p.enabled, p.inFlight,
      p.transferred == p.reqCount,
      q.enabled, not(q.inFlight),
      q.bus.in(Set("idle", "open")),
      q.reqCount == p.reqCount,
      q.transferred == p.transferred,
      q.outcome == "cpl",
    },
    // Master error completion (NACK / ARB_LOST)
    all {
      p.enabled, p.inFlight,
      q.enabled, not(q.inFlight),
      q.bus.in(Set("idle", "open", "unknown")),
      q.reqCount == p.reqCount,
      q.transferred == p.transferred,
      q.outcome == "err",
    },
  }
}

module i2c_abstract_bus {
  import i2c_abstract_bus_types.*

  var st: AbsI2cState

  action init = all {
    st' = {
      enabled: false,
      bus: "idle",
      inFlight: false,
      reqCount: 0,
      transferred: 0,
      outcome: "none",
    }
  }

  action step = {
    nondet nextEnabled = oneOf(Set(false, true))
    nondet nextBus = oneOf(Set("idle", "open", "unknown"))
    nondet nextInFlight = oneOf(Set(false, true))
    nondet nextReqCount = oneOf(0.to(MAX_COUNT))
    nondet nextTransferred = oneOf(0.to(MAX_COUNT))
    nondet nextOutcome = oneOf(Set("none", "cpl", "err", "aborted"))
    val q = {
      enabled: nextEnabled,
      bus: nextBus,
      inFlight: nextInFlight,
      reqCount: nextReqCount,
      transferred: nextTransferred,
      outcome: nextOutcome,
    }
    all {
      absStateValid(q),
      absStepValid(st, q),
      st' = q,
    }
  }

  // [ABS-I2C] 抽象 I2C 主机状态合法性
  invariant invAbsValid = absStateValid(st)

  // [WIT-ABS-CPL] 见证：正常完成可达
  invariant noWitAbsCpl = not(st.outcome == "cpl")
  // [WIT-ABS-ERR] 见证：错误终止可达
  invariant noWitAbsErr = not(st.outcome == "err")
  // [WIT-ABS-ABORT] 见证：中止可达
  invariant noWitAbsAborted = not(st.outcome == "aborted")
}
