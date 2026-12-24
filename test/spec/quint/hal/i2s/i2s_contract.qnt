// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["i2s_opt_disable_must_fini", "i2s_opt_disable_noop", "i2s_opt_implicit_init", "i2s_opt_start_before_enable", "i2s_opt_allow_odd_buf", "i2s_opt_no_epoch_guard"], "entries": [{"id": "hal_i2s_contract", "main": "i2s_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_live", "main": "i2s_contract", "expect": "pass", "temporal": "propTxToggles", "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_ind", "main": "i2s_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_mut1_start_disabled", "main": "i2s_mut1_start_disabled", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_mut2_tx_fini_kills_rx", "main": "i2s_mut2_tx_fini_kills_rx", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_mut3_leak_tx_buf", "main": "i2s_mut3_leak_tx_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_mut4_no_half_toggle", "main": "i2s_mut4_no_half_toggle", "expect": "violation", "invariants": ["invInductive"], "source": "HAL spec i2s_contract（68 生成 / 21 独立态命中反例）"}, {"id": "hal_i2s_prefix_fini_broken", "main": "i2s_prefix_legacy_fini_broken", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 4"}]}
// Contract note: default stub VSF_HAL_ASSERT(0) in *_template.inc is intentional in Debug builds; NDEBUG returns VSF_ERR_NOT_SUPPORT.
module i2s_abstract_types {
  type AbsI2sState = {
    enabled: bool,
    txInit: bool,
    txRun: bool,
    txHalf: int,
    rxInit: bool,
    rxRun: bool,
    rxHalf: int,
  }

  pure def absI2sValid(s: AbsI2sState): bool = all {
    s.txHalf.in(Set(0, 1)),
    s.rxHalf.in(Set(0, 1)),
    s.txRun implies (s.enabled and s.txInit),
    s.rxRun implies (s.enabled and s.rxInit),
    not(s.txInit) implies s.txHalf == 0,
    not(s.rxInit) implies s.rxHalf == 0,
  }

  pure def absI2sStepValid(p: AbsI2sState, q: AbsI2sState): bool = any {
    p == q,
    all {
      not(p.enabled), q.enabled,
      q.txInit == p.txInit, q.txRun == p.txRun, q.txHalf == p.txHalf,
      q.rxInit == p.rxInit, q.rxRun == p.rxRun, q.rxHalf == p.rxHalf,
    },
    all {
      p.enabled, not(q.enabled),
      not(q.txRun), not(q.rxRun),
      q.txInit == p.txInit, q.txHalf == p.txHalf,
      q.rxInit == p.rxInit, q.rxHalf == p.rxHalf,
    },
    all {
      not(p.enabled), not(q.enabled),
      not(q.txInit), not(q.txRun), q.txHalf == 0,
      not(q.rxInit), not(q.rxRun), q.rxHalf == 0,
    },
    all {
      not(p.txRun), q.txInit, not(q.txRun), q.txHalf == 0,
      q.enabled == p.enabled,
      q.rxInit == p.rxInit, q.rxRun == p.rxRun, q.rxHalf == p.rxHalf,
    },
    all {
      p.txInit, not(q.txInit), not(q.txRun), q.txHalf == 0,
      q.enabled == p.enabled,
      q.rxInit == p.rxInit, q.rxRun == p.rxRun, q.rxHalf == p.rxHalf,
    },
    all {
      p.enabled, q.enabled, p.txInit, not(p.txRun), q.txInit, q.txRun, q.txHalf == p.txHalf,
      q.rxInit == p.rxInit, q.rxRun == p.rxRun, q.rxHalf == p.rxHalf,
    },
    all {
      p.enabled, q.enabled, p.txRun, q.txInit, q.txRun,
      q.txHalf == (1 - p.txHalf),
      q.rxInit == p.rxInit, q.rxRun == p.rxRun, q.rxHalf == p.rxHalf,
    },
    all {
      not(p.rxRun), q.rxInit, not(q.rxRun), q.rxHalf == 0,
      q.enabled == p.enabled,
      q.txInit == p.txInit, q.txRun == p.txRun, q.txHalf == p.txHalf,
    },
    all {
      p.rxInit, not(q.rxInit), not(q.rxRun), q.rxHalf == 0,
      q.enabled == p.enabled,
      q.txInit == p.txInit, q.txRun == p.txRun, q.txHalf == p.txHalf,
    },
    all {
      p.enabled, q.enabled, p.rxInit, not(p.rxRun), q.rxInit, q.rxRun, q.rxHalf == p.rxHalf,
      q.txInit == p.txInit, q.txRun == p.txRun, q.txHalf == p.txHalf,
    },
    all {
      p.enabled, q.enabled, p.rxRun, q.rxInit, q.rxRun,
      q.rxHalf == (1 - p.rxHalf),
      q.txInit == p.txInit, q.txRun == p.txRun, q.txHalf == p.txHalf,
    },
  }
}

module i2s_contract_core {
  import i2s_abstract_types.*

  const P_DISABLE_MODE: str
  const P_TX_RX_NEEDS_INIT: bool
  const P_START_NEEDS_ENABLED: bool
  const P_EVEN_BUF_REQUIRED: bool
  const P_REENTER_START_REJECT: bool
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var life: str
  var inited: bool
  var txState: str
  var rxState: str
  var txHalf: int
  var rxHalf: int
  var txBufOwned: bool
  var rxBufOwned: bool
  var lastTxEv: str
  var lastRxEv: str
  var txEpoch: int
  var rxEpoch: int
  var staleDir: str
  var staleEpoch: int
  var lastReject: bool
  var lastTglResync: bool

  var bufViolation: bool
  var orderViolation: bool
  var formatViolation: bool
  var crossDirViolation: bool
  var staleViolation: bool
  var commonViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, ts: str, th: int, rs: str, rh: int): AbsI2sState = {
    enabled: (l == "enabled"),
    txInit: (ts != "uninit"),
    txRun: (ts == "running"),
    txHalf: th,
    rxInit: (rs != "uninit"),
    rxRun: (rs == "running"),
    rxHalf: rh,
  }

  def absView: AbsI2sState = mkAbs(life, txState, txHalf, rxState, rxHalf)

  action init = all {
    life' = "uninit",
    inited' = false,
    txState' = "uninit",
    rxState' = "uninit",
    txHalf' = 0,
    rxHalf' = 0,
    txBufOwned' = false,
    rxBufOwned' = false,
    lastTxEv' = "none",
    lastRxEv' = "none",
    txEpoch' = 0,
    rxEpoch' = 0,
    staleDir' = "none",
    staleEpoch' = 0,
    lastReject' = false,
    lastTglResync' = false,
    bufViolation' = false,
    orderViolation' = false,
    formatViolation' = false,
    crossDirViolation' = false,
    staleViolation' = false,
    commonViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    val nextAbs = mkAbs("inited", "uninit", 0, "uninit", 0)
    all {
      life.in(Set("uninit", "inited")),
      txState != "running", rxState != "running",
      life' = "inited", inited' = true,
      txState' = "uninit", rxState' = "uninit",
      txHalf' = 0, rxHalf' = 0,
      txBufOwned' = false, rxBufOwned' = false,
      lastTxEv' = "none", lastRxEv' = "none",
      txEpoch' = 0, rxEpoch' = 0, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", "uninit", 0, "uninit", 0)
    all {
      life == "inited",
      txState == "uninit",
      rxState == "uninit",
      life' = "uninit", inited' = false,
      txState' = "uninit", rxState' = "uninit",
      txHalf' = 0, rxHalf' = 0,
      txBufOwned' = false, rxBufOwned' = false,
      lastTxEv' = "none", lastRxEv' = "none",
      txEpoch' = 0, rxEpoch' = 0, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = (commonViolation or MUT_ID == 5),
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet cpl = oneOf(Set(true, false))
    val nextLife = if (cpl) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, txState, txHalf, rxState, rxHalf)
    all {
      life.in(Set("inited", "enabling")),
      life' = nextLife, inited' = inited,
      txState' = txState, rxState' = rxState, txHalf' = txHalf, rxHalf' = rxHalf,
      txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet cpl = oneOf(Set(true, false))
    val anyRun = (txState == "running" or rxState == "running")
    val nextLife = if (cpl) "inited" else "disabling"
    val nextTs = if (P_DISABLE_MODE == "stop_pause" and txState == "running") "inited" else txState
    val nextRs = if (P_DISABLE_MODE == "stop_pause" and rxState == "running") "inited" else rxState
    val nextAbs = mkAbs(nextLife, nextTs, txHalf, nextRs, rxHalf)
    all {
      life.in(Set("enabled", "disabling")),
      not(anyRun and P_DISABLE_MODE == "must_fini"),
      life' = nextLife, inited' = inited,
      txState' = nextTs, rxState' = nextRs, txHalf' = txHalf, rxHalf' = rxHalf,
      txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
      lastTxEv' = if (nextTs != "running") "none" else lastTxEv,
      lastRxEv' = if (nextRs != "running") "none" else lastRxEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actTxInit = {
    nondet evenBuf = oneOf(Set(true, false))
    val oddReject = (not(evenBuf) and P_EVEN_BUF_REQUIRED)
    val oddViol = (not(evenBuf) and not(P_EVEN_BUF_REQUIRED))
    val uninitViol = (life == "uninit" and not(P_TX_RX_NEEDS_INIT))
    val nextAbs = mkAbs(life, "inited", 0, rxState, rxHalf)
    all {
      if (P_TX_RX_NEEDS_INIT) life.in(Set("inited", "enabled")) else life.in(Set("uninit", "inited", "enabled")),
      txState != "running",
      not(oddReject),
      life' = life, inited' = inited,
      txState' = "inited", rxState' = rxState, txHalf' = 0, rxHalf' = rxHalf,
      txBufOwned' = true, rxBufOwned' = rxBufOwned,
      lastTxEv' = "none", lastRxEv' = lastRxEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation,
      orderViolation' = (orderViolation or uninitViol),
      formatViolation' = (formatViolation or oddViol),
      crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actTxStart = {
    val isReenter = (txState == "running")
    val notEn = (life != "enabled")
    val newEp = nextEp(txEpoch)
    val nextAbs = mkAbs(life, "running", txHalf, rxState, rxHalf)
    all {
      if (MUT_ID == 1 or not(P_START_NEEDS_ENABLED)) life.in(Set("inited", "enabled")) else life == "enabled",
      txState.in(Set("inited", "running")),
      not(isReenter and P_REENTER_START_REJECT),
      life' = life, inited' = inited,
      txState' = "running", rxState' = rxState, txHalf' = txHalf, rxHalf' = rxHalf,
      txBufOwned' = true, rxBufOwned' = rxBufOwned,
      lastTxEv' = "none", lastRxEv' = lastRxEv,
      txEpoch' = newEp, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = (bufViolation or isReenter),
      orderViolation' = (orderViolation or notEn),
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actTxTgl = {
    val actualNextHalf = if (MUT_ID == 4) txHalf else (1 - txHalf)
    val nextAbs = mkAbs(life, txState, actualNextHalf, rxState, rxHalf)
    val txFlipped = (actualNextHalf == 1 - txHalf)
    all {
      life == "enabled",
      txState == "running",
      life' = life, inited' = inited,
      txState' = txState, rxState' = rxState,
      txHalf' = actualNextHalf,
      rxHalf' = rxHalf,
      txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
      lastTxEv' = "tx_tgl", lastRxEv' = lastRxEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = true,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs) and txFlipped),
    }
  }

  action actTxFini = {
    nondet leaveStale = oneOf(Set(false, true))
    val wasRun = (txState == "running")
    val killRx = (MUT_ID == 2 and rxState == "running")
    val nextRs = if (killRx) "inited" else rxState
    val nextAbs = mkAbs(life, "uninit", 0, nextRs, rxHalf)
    all {
      life != "uninit",
      txState != "uninit",
      life' = life, inited' = inited,
      txState' = "uninit", rxState' = nextRs, txHalf' = 0, rxHalf' = rxHalf,
      txBufOwned' = if (MUT_ID == 3) true else false,
      rxBufOwned' = rxBufOwned,
      lastTxEv' = "none", lastRxEv' = lastRxEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = if (wasRun and leaveStale) "tx" else staleDir,
      staleEpoch' = if (wasRun and leaveStale) txEpoch else staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation,
      crossDirViolation' = (crossDirViolation or killRx),
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actRxInit = {
    nondet evenBuf = oneOf(Set(true, false))
    val oddReject = (not(evenBuf) and P_EVEN_BUF_REQUIRED)
    val oddViol = (not(evenBuf) and not(P_EVEN_BUF_REQUIRED))
    val uninitViol = (life == "uninit" and not(P_TX_RX_NEEDS_INIT))
    val nextAbs = mkAbs(life, txState, txHalf, "inited", 0)
    all {
      if (P_TX_RX_NEEDS_INIT) life.in(Set("inited", "enabled")) else life.in(Set("uninit", "inited", "enabled")),
      rxState != "running",
      not(oddReject),
      life' = life, inited' = inited,
      txState' = txState, rxState' = "inited", txHalf' = txHalf, rxHalf' = 0,
      txBufOwned' = txBufOwned, rxBufOwned' = true,
      lastTxEv' = lastTxEv, lastRxEv' = "none",
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation,
      orderViolation' = (orderViolation or uninitViol),
      formatViolation' = (formatViolation or oddViol),
      crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actRxStart = {
    val isReenter = (rxState == "running")
    val notEn = (life != "enabled")
    val newEp = nextEp(rxEpoch)
    val nextAbs = mkAbs(life, txState, txHalf, "running", rxHalf)
    all {
      if (not(P_START_NEEDS_ENABLED)) life.in(Set("inited", "enabled")) else life == "enabled",
      rxState.in(Set("inited", "running")),
      not(isReenter and P_REENTER_START_REJECT),
      life' = life, inited' = inited,
      txState' = txState, rxState' = "running", txHalf' = txHalf, rxHalf' = rxHalf,
      txBufOwned' = txBufOwned, rxBufOwned' = true,
      lastTxEv' = lastTxEv, lastRxEv' = "none",
      txEpoch' = txEpoch, rxEpoch' = newEp, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = (bufViolation or isReenter),
      orderViolation' = (orderViolation or notEn),
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actRxTgl = {
    val nextHalf = 1 - rxHalf
    val nextAbs = mkAbs(life, txState, txHalf, rxState, nextHalf)
    val rxFlipped = (nextHalf == 1 - rxHalf)
    all {
      life == "enabled",
      rxState == "running",
      life' = life, inited' = inited,
      txState' = txState, rxState' = rxState, txHalf' = txHalf, rxHalf' = nextHalf,
      txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
      lastTxEv' = lastTxEv, lastRxEv' = "rx_tgl",
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastTglResync' = true,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs) and rxFlipped),
    }
  }

  action actRxFini = {
    nondet leaveStale = oneOf(Set(false, true))
    val wasRun = (rxState == "running")
    val nextAbs = mkAbs(life, txState, txHalf, "uninit", 0)
    all {
      life != "uninit",
      rxState != "uninit",
      life' = life, inited' = inited,
      txState' = txState, rxState' = "uninit", txHalf' = txHalf, rxHalf' = 0,
      txBufOwned' = txBufOwned, rxBufOwned' = false,
      lastTxEv' = lastTxEv, lastRxEv' = "none",
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = if (wasRun and leaveStale) "rx" else staleDir,
      staleEpoch' = if (wasRun and leaveStale) rxEpoch else staleEpoch,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action actBusyReject = all {
    life == "enabled",
    (txState == "running" or rxState == "running"),
    P_REENTER_START_REJECT,
    not(lastReject),
    life' = life, inited' = inited,
    txState' = txState, rxState' = rxState, txHalf' = txHalf, rxHalf' = rxHalf,
    txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
    lastTxEv' = lastTxEv, lastRxEv' = lastRxEv,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = true, lastTglResync' = false,
    bufViolation' = bufViolation, orderViolation' = orderViolation,
    formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
    staleViolation' = staleViolation,
    commonViolation' = commonViolation,
    stepRefines' = stepRefines,
  }

  action actLateTgl = {
    val hitTx = (staleDir == "tx" and txState == "running" and txEpoch != staleEpoch)
    val hitRx = (staleDir == "rx" and rxState == "running" and rxEpoch != staleEpoch)
    val viol = not(P_EPOCH_GUARD) and (hitTx or hitRx)
    val nextTh = if (viol and hitTx) (1 - txHalf) else txHalf
    val nextRh = if (viol and hitRx) (1 - rxHalf) else rxHalf
    val nextAbs = mkAbs(life, txState, nextTh, rxState, nextRh)
    all {
      life == "enabled",
      staleDir != "none",
      life' = life, inited' = inited,
      txState' = txState, rxState' = rxState, txHalf' = nextTh, rxHalf' = nextRh,
      txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastTglResync' = false,
      bufViolation' = bufViolation, orderViolation' = orderViolation,
      formatViolation' = formatViolation, crossDirViolation' = crossDirViolation,
      staleViolation' = (staleViolation or viol),
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absI2sStepValid(absView, nextAbs)),
    }
  }

  action step = any {
    actInit, actFini, actEnableStep, actDisableStep,
    actTxInit, actTxStart, actTxTgl, actTxFini,
    actRxInit, actRxStart, actRxTgl, actRxFini,
    actBusyReject, actLateTgl,
  }

  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and inited.in(Set(false, true))
    and txState.in(Set("uninit", "inited", "running"))
    and rxState.in(Set("uninit", "inited", "running"))
    and txHalf.in(Set(0, 1))
    and rxHalf.in(Set(0, 1))
    and txBufOwned.in(Set(false, true))
    and rxBufOwned.in(Set(false, true))
    and lastTxEv.in(Set("none", "tx_tgl"))
    and lastRxEv.in(Set("none", "rx_tgl"))
    and txEpoch.in(0.to(2))
    and rxEpoch.in(0.to(2))
    and staleDir.in(Set("none", "tx", "rx"))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastTglResync.in(Set(false, true))
    and bufViolation.in(Set(false, true))
    and orderViolation.in(Set(false, true))
    and formatViolation.in(Set(false, true))
    and crossDirViolation.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and commonViolation.in(Set(false, true))
    and stepRefines.in(Set(false, true))

  invariant invB1Lifecycle =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and (inited == (life != "uninit"))
    and ((txState == "running" or rxState == "running") implies life == "enabled")
    and (life == "uninit" implies (txState == "uninit" and rxState == "uninit"))

  invariant invI1_4BufferOwnership =
    not(bufViolation)
    and not(formatViolation)
    and (txBufOwned == (txState != "uninit"))
    and (rxBufOwned == (rxState != "uninit"))

  invariant invI3OrderAndCrossDir =
    not(orderViolation)
    and not(crossDirViolation)

  invariant invI1TglValid =
    (lastTxEv == "tx_tgl" implies (txState == "running" and stepRefines))
    and (lastRxEv == "rx_tgl" implies (rxState == "running" and stepRefines))

  invariant invNoStaleToggle =
    not(staleViolation)

  invariant invCommonStubSafe =
    not(commonViolation)

  invariant invRefinement =
    absI2sValid(absView) and stepRefines

  invariant invStructural =
    (txState == "uninit" implies txHalf == 0)
    and (rxState == "uninit" implies rxHalf == 0)
    and (txState == "running" implies txEpoch.in(Set(1, 2)))
    and (rxState == "running" implies rxEpoch.in(Set(1, 2)))
    and (staleDir == "none" implies staleEpoch == 0)
    and (staleDir != "none" implies staleEpoch.in(Set(1, 2)))
    and (life == "uninit" implies (
      txHalf == 0 and rxHalf == 0 and lastTxEv == "none" and lastRxEv == "none"
      and txEpoch == 0 and rxEpoch == 0 and staleDir == "none" and staleEpoch == 0
    ))

  invariant invContract =
    invTypeOk
    and invB1Lifecycle
    and invI1_4BufferOwnership
    and invI3OrderAndCrossDir
    and invI1TglValid
    and invNoStaleToggle
    and invCommonStubSafe
    and invRefinement

  invariant invInductive =
    invTypeOk and invContract and invStructural

  invariant noWitTxTgl = not(lastTxEv == "tx_tgl" and txHalf == 1)
  invariant noWitRxTgl = not(lastRxEv == "rx_tgl" and rxHalf == 1)
  invariant noWitFullDuplex = not(txState == "running" and rxState == "running")
  invariant noWitBusyReject = not(lastReject)

  temporal propTxToggles =
    weakFair(actTxTgl, (txHalf))
    implies (
      always((txState == "running" and txHalf == 0) implies eventually(txState != "running" or txHalf == 1))
      and always((txState == "running" and txHalf == 1) implies eventually(txState != "running" or txHalf == 0))
    )
}

module i2s_contract {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2s_opt_disable_must_fini {
  import i2s_contract_core(
    P_DISABLE_MODE = "must_fini", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2s_opt_disable_noop {
  import i2s_contract_core(
    P_DISABLE_MODE = "noop", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2s_opt_implicit_init {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = false, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2s_opt_start_before_enable {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = false,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2s_opt_allow_odd_buf {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = false, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2s_opt_no_epoch_guard {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

module i2s_mut1_start_disabled {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module i2s_mut2_tx_fini_kills_rx {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module i2s_mut3_leak_tx_buf {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module i2s_mut4_no_half_toggle {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module i2s_prefix_legacy_fini_broken {
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}
