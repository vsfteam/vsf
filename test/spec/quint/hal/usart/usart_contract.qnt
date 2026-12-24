// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["usart_opt_no_epoch_guard", "usart_opt_err_abort_rx", "usart_opt_reenter_overwrite", "usart_opt_cancel_emit_ev", "usart_opt_disable_keep_buf", "usart_opt_disable_release", "usart_opt_allow_mixed_irq", "usart_opt_allow_sync_cb", "usart_opt_allow_count_zero", "usart_opt_overflow_overwrite", "usart_mut8_accept_zero_baud", "usart_mut9_reserved_irq_mask"], "entries": [{"id": "hal_usart_contract", "main": "usart_contract", "expect": "pass", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §2.2"}, {"id": "hal_usart_live_tx", "main": "usart_contract", "expect": "pass", "temporal": "propTxRequestFinishes", "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_live_rx", "main": "usart_contract", "expect": "pass", "temporal": "propRxRequestFinishes", "source": "test/spec/quint/hal/README.md §5.2（workers=1 磁盘 tmpdir 下 1172.1 s 完成 1,126,945 态活性检查通过）"}, {"id": "hal_usart_ind", "main": "usart_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_mut1_req_disabled", "main": "usart_mut1_req_disabled", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_mut2_early_tx_cpl", "main": "usart_mut2_early_tx_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_mut3_tx_count_overflow", "main": "usart_mut3_tx_count_overflow", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_mut4_leak_tx_buf", "main": "usart_mut4_leak_tx_buf", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_mut5_unmasked_tx_cpl", "main": "usart_mut5_unmasked_tx_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_mut6_direct_reinit_leaks_irq", "main": "usart_mut6_direct_reinit_leaks_irq", "expect": "violation", "invariants": ["invInductive"], "source": "PR #316/#317 direct re-init irq leak"}, {"id": "hal_usart_mut7_reject_cap_baud_extreme", "main": "usart_mut7_reject_cap_baud_extreme", "expect": "violation", "invariants": ["invInductive"], "source": "PR #317 capability baudrate extremes"}]}
module usart_abstract_types {
  pure val FIFO_CAP = 2
  pure val MAX_REQ = 2

  type AbsUsartState = {
    enabled: bool,
    txFifo: int,
    rxFifo: int,
    txReqActive: bool,
    txReqCount: int,
    txTransferred: int,
    rxReqActive: bool,
    rxReqCount: int,
    rxTransferred: int,
  }

  pure def absUsartValid(s: AbsUsartState): bool = all {
    0 <= s.txFifo and s.txFifo <= FIFO_CAP,
    0 <= s.rxFifo and s.rxFifo <= FIFO_CAP,
    0 <= s.txReqCount and s.txReqCount <= MAX_REQ,
    0 <= s.txTransferred and s.txTransferred <= s.txReqCount,
    0 <= s.rxReqCount and s.rxReqCount <= MAX_REQ,
    0 <= s.rxTransferred and s.rxTransferred <= s.rxReqCount,
    not(s.enabled) implies (not(s.txReqActive) and not(s.rxReqActive)),
  }

  pure def absUsartStepValid(p: AbsUsartState, q: AbsUsartState): bool = any {
    p == q,
    all {
      not(p.enabled), q.enabled,
      not(q.txReqActive), not(q.rxReqActive),
      q.txFifo == p.txFifo, q.rxFifo == p.rxFifo,
      q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, not(q.enabled),
      not(q.txReqActive), not(q.rxReqActive),
      0 <= q.txFifo and q.txFifo <= FIFO_CAP,
      0 <= q.rxFifo and q.rxFifo <= FIFO_CAP,
    },
    all {
      not(p.enabled), not(q.enabled),
      not(q.txReqActive), not(q.rxReqActive),
      q.txFifo == 0, q.rxFifo == 0,
      q.txReqCount == 0, q.txTransferred == 0,
      q.rxReqCount == 0, q.rxTransferred == 0,
    },
    all {
      p.enabled, q.enabled,
      p.txFifo > 0, q.txFifo == p.txFifo - 1,
      q.rxFifo == p.rxFifo,
      q.txReqActive == p.txReqActive, q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxReqActive == p.rxReqActive, q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled,
      q.txFifo == p.txFifo,
      (if (p.rxFifo < FIFO_CAP) q.rxFifo == p.rxFifo + 1 else q.rxFifo == p.rxFifo),
      q.txReqActive == p.txReqActive, q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxReqActive == p.rxReqActive, q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled, not(p.txReqActive), not(q.txReqActive),
      p.txFifo < FIFO_CAP, q.txFifo == p.txFifo + 1,
      q.rxFifo == p.rxFifo,
      q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxReqActive == p.rxReqActive, q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled, not(p.rxReqActive), not(q.rxReqActive),
      p.rxFifo > 0, q.rxFifo == p.rxFifo - 1,
      q.txFifo == p.txFifo,
      q.txReqActive == p.txReqActive, q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled, not(p.txReqActive),
      0 <= q.txReqCount and q.txReqCount <= MAX_REQ,
      q.txTransferred >= 0 and q.txTransferred <= q.txReqCount,
      q.txFifo == p.txFifo + q.txTransferred,
      q.txFifo <= FIFO_CAP,
      q.txReqActive == (q.txTransferred < q.txReqCount),
      q.rxFifo == p.rxFifo,
      q.rxReqActive == p.rxReqActive, q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled, p.txReqActive,
      q.txReqCount == p.txReqCount,
      q.txTransferred > p.txTransferred and q.txTransferred <= p.txReqCount,
      q.txFifo == p.txFifo + (q.txTransferred - p.txTransferred),
      q.txFifo <= FIFO_CAP,
      q.txReqActive == (q.txTransferred < q.txReqCount),
      q.rxFifo == p.rxFifo,
      q.rxReqActive == p.rxReqActive, q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled, p.txReqActive, not(q.txReqActive),
      q.txFifo == p.txFifo,
      q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxFifo == p.rxFifo,
      q.rxReqActive == p.rxReqActive, q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
    all {
      p.enabled, q.enabled, not(p.rxReqActive),
      0 <= q.rxReqCount and q.rxReqCount <= MAX_REQ,
      q.rxTransferred == 0,
      q.rxReqActive == true,
      q.txFifo == p.txFifo, q.rxFifo == p.rxFifo,
      q.txReqActive == p.txReqActive, q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
    },
    all {
      p.enabled, q.enabled, p.rxReqActive,
      q.rxReqCount == p.rxReqCount,
      q.rxTransferred >= p.rxTransferred and q.rxTransferred <= p.rxReqCount,
      p.rxFifo - (q.rxTransferred - p.rxTransferred) == q.rxFifo,
      q.rxFifo >= 0,
      q.rxReqActive == (q.rxTransferred < q.rxReqCount),
      q.txFifo == p.txFifo,
      q.txReqActive == p.txReqActive, q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
    },
    all {
      p.enabled, q.enabled, p.rxReqActive, not(q.rxReqActive),
      q.txFifo == p.txFifo, q.rxFifo == p.rxFifo,
      q.txReqActive == p.txReqActive, q.txReqCount == p.txReqCount, q.txTransferred == p.txTransferred,
      q.rxReqCount == p.rxReqCount, q.rxTransferred == p.rxTransferred,
    },
  }
}

module usart_contract_core {
  import usart_abstract_types.*

  const P_ERR_ABORT_RX: bool
  const P_REENTER_REJECT: bool
  const P_CANCEL_EMIT_EV: bool
  const P_DISABLE_INFLIGHT: str
  const P_FORBID_MIXED_IRQ: bool
  const P_ALLOW_SYNC_CB: bool
  const P_COUNT_RESET_ON_REQ: bool
  const P_COUNT_ZERO_REJECT: bool
  const P_RX_OVERFLOW_DROP: bool
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var life: str
  var inited: bool
  var txFifo: int
  var rxFifo: int
  var txReqActive: bool
  var txReqCount: int
  var txTransferred: int
  var txBufOwned: bool
  var rxReqActive: bool
  var rxReqCount: int
  var rxTransferred: int
  var rxBufOwned: bool
  var irqTxCpl: bool
  var irqRxCpl: bool
  var irqTxFifo: bool
  var irqRxFifo: bool
  var irqErr: bool
  var lastTxEv: str
  var lastRxEv: str
  var rxErrPending: bool
  var txEpoch: int
  var rxEpoch: int
  var staleDir: str
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool
  var syncCbHappened: bool
  var bufViolation: bool
  var irqViolation: bool
  var overflowCorrupt: bool
  var countViolation: bool
  var staleViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, tf: int, rf: int, ta: bool, tc: int, tt: int, ra: bool, rc: int, rt: int): AbsUsartState = {
    enabled: (l == "enabled"),
    txFifo: tf,
    rxFifo: rf,
    txReqActive: ta,
    txReqCount: tc,
    txTransferred: tt,
    rxReqActive: ra,
    rxReqCount: rc,
    rxTransferred: rt,
  }

  def absView: AbsUsartState =
    mkAbs(life, txFifo, rxFifo, txReqActive, txReqCount, txTransferred, rxReqActive, rxReqCount, rxTransferred)

  def statusTxBusy: bool = (txFifo > 0 or txReqActive)
  def statusRxBusy: bool = rxReqActive
  def statusIsBusy: bool = (statusTxBusy or statusRxBusy)
  def statusTxFifoLevel: int = txFifo
  def statusRxFifoLevel: int = rxFifo

  action init = all {
    life' = "uninit",
    inited' = false,
    txFifo' = 0,
    rxFifo' = 0,
    txReqActive' = false,
    txReqCount' = 0,
    txTransferred' = 0,
    txBufOwned' = false,
    rxReqActive' = false,
    rxReqCount' = 0,
    rxTransferred' = 0,
    rxBufOwned' = false,
    irqTxCpl' = false,
    irqRxCpl' = false,
    irqTxFifo' = false,
    irqRxFifo' = false,
    irqErr' = false,
    lastTxEv' = "none",
    lastRxEv' = "none",
    rxErrPending' = false,
    txEpoch' = 0,
    rxEpoch' = 0,
    staleDir' = "none",
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    syncCbHappened' = false,
    bufViolation' = false,
    irqViolation' = false,
    overflowCorrupt' = false,
    countViolation' = false,
    staleViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    nondet baudClass = oneOf(Set("min_cap", "nominal", "max_cap"))
    val capBaudReject = (MUT_ID == 7 and baudClass != "nominal")
    val nextAbs = mkAbs("inited", 0, 0, false, 0, 0, false, 0, 0)
    all {
      life.in(Set("uninit", "inited")),
      life' = "inited",
      inited' = true,
      txFifo' = 0, rxFifo' = 0,
      txReqActive' = false, txReqCount' = 0, txTransferred' = 0, txBufOwned' = false,
      rxReqActive' = false, rxReqCount' = 0, rxTransferred' = 0, rxBufOwned' = false,
      irqTxCpl' = if (MUT_ID == 6 and life == "inited") irqTxCpl else false,
      irqRxCpl' = false, irqTxFifo' = false, irqRxFifo' = false, irqErr' = false,
      lastTxEv' = "none", lastRxEv' = "none", rxErrPending' = false,
      txEpoch' = 0, rxEpoch' = 0, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or capBaudReject),
      irqViolation' = (irqViolation or (MUT_ID == 6 and life == "inited" and irqTxCpl)),
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", 0, 0, false, 0, 0, false, 0, 0)
    all {
      life == "inited",
      life' = "uninit",
      inited' = false,
      txFifo' = 0, rxFifo' = 0,
      txReqActive' = false, txReqCount' = 0, txTransferred' = 0, txBufOwned' = false,
      rxReqActive' = false, rxReqCount' = 0, rxTransferred' = 0, rxBufOwned' = false,
      irqTxCpl' = false, irqRxCpl' = false, irqTxFifo' = false, irqRxFifo' = false, irqErr' = false,
      lastTxEv' = "none", lastRxEv' = "none", rxErrPending' = false,
      txEpoch' = 0, rxEpoch' = 0, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet cpl = oneOf(Set(true, false))
    val nextLife = if (cpl) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, txFifo, rxFifo, false, txReqCount, txTransferred, false, rxReqCount, rxTransferred)
    all {
      life.in(Set("inited", "enabling")),
      life' = nextLife,
      inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = false, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = false, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet cpl = oneOf(Set(true, false))
    val anyActive = (txReqActive or rxReqActive)
    val nextLife = if (cpl) "inited" else "disabling"
    val leakBuf = anyActive and (P_DISABLE_INFLIGHT == "abort_keep_buf")
    val nextAbs = mkAbs(nextLife, txFifo, rxFifo, false, txReqCount, txTransferred, false, rxReqCount, rxTransferred)
    all {
      life.in(Set("enabled", "disabling")),
      not(anyActive and P_DISABLE_INFLIGHT == "must_cancel"),
      life' = nextLife,
      inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = false, txReqCount' = txReqCount, txTransferred' = txTransferred,
      txBufOwned' = if (leakBuf) txBufOwned else false,
      rxReqActive' = false, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred,
      rxBufOwned' = if (leakBuf) rxBufOwned else false,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = false,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or leakBuf),
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actIrqConfig = {
    nondet tc = oneOf(Set(false, true))
    nondet rc = oneOf(Set(false, true))
    nondet tf = oneOf(Set(false, true))
    nondet rf = oneOf(Set(false, true))
    nondet er = oneOf(Set(false, true))
    val conflict = (tf and (tc or txReqActive)) or (rf and (rc or rxReqActive))
    all {
      life.in(Set("inited", "enabled")),
      (tc != irqTxCpl or rc != irqRxCpl or tf != irqTxFifo or rf != irqRxFifo or er != irqErr),
      not(conflict and P_FORBID_MIXED_IRQ),
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = tc, irqRxCpl' = rc, irqTxFifo' = tf, irqRxFifo' = rf, irqErr' = er,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = (irqViolation or (conflict and not(P_FORBID_MIXED_IRQ))),
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actWireTxDrain = {
    val nextTf = txFifo - 1
    val nextAbs = mkAbs(life, nextTf, rxFifo, txReqActive, txReqCount, txTransferred, rxReqActive, rxReqCount, rxTransferred)
    all {
      life == "enabled",
      txFifo > 0,
      life' = life, inited' = inited,
      txFifo' = nextTf, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actWireRxArrive = {
    val isFull = (rxFifo == FIFO_CAP)
    val nextRf = if (isFull) rxFifo else rxFifo + 1
    val ovfBad = isFull and not(P_RX_OVERFLOW_DROP)
    val abortRx = isFull and rxReqActive and P_ERR_ABORT_RX
    val nextAbs = mkAbs(life, txFifo, nextRf, txReqActive, txReqCount, txTransferred, rxReqActive and not(abortRx), rxReqCount, rxTransferred)
    all {
      life == "enabled",
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = nextRf,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = (rxReqActive and not(abortRx)),
      rxReqCount' = rxReqCount, rxTransferred' = rxTransferred,
      rxBufOwned' = (rxBufOwned and not(abortRx)),
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv,
      lastRxEv' = if (isFull and irqErr) "err" else lastRxEv,
      rxErrPending' = (rxErrPending or (isFull and rxReqActive)),
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = (overflowCorrupt or ovfBad),
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actFifoWrite = {
    val nextTf = txFifo + 1
    val nextAbs = mkAbs(life, nextTf, rxFifo, txReqActive, txReqCount, txTransferred, rxReqActive, rxReqCount, rxTransferred)
    all {
      life == "enabled",
      not(txReqActive),
      txFifo < FIFO_CAP,
      life' = life, inited' = inited,
      txFifo' = nextTf, rxFifo' = rxFifo,
      txReqActive' = false, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actFifoRead = {
    val nextRf = rxFifo - 1
    val nextAbs = mkAbs(life, txFifo, nextRf, txReqActive, txReqCount, txTransferred, rxReqActive, rxReqCount, rxTransferred)
    all {
      life == "enabled",
      not(rxReqActive),
      rxFifo > 0,
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = nextRf,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = false, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actBusyReject = all {
    life == "enabled",
    (txReqActive or rxReqActive),
    P_REENTER_REJECT,
    not(lastReject),
    life' = life, inited' = inited,
    txFifo' = txFifo, rxFifo' = rxFifo,
    txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
    rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
    irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
    lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = true, lastCbResubmit' = false,
    syncCbHappened' = syncCbHappened,
    bufViolation' = bufViolation,
    irqViolation' = irqViolation,
    overflowCorrupt' = overflowCorrupt,
    countViolation' = countViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actRequestTx = {
    nondet cnt = oneOf(0.to(MAX_REQ))
    val isReenter = txReqActive
    val zeroBad = (cnt == 0 and P_COUNT_ZERO_REJECT)
    val zeroViol = (cnt == 0 and not(P_COUNT_ZERO_REJECT))
    val conflict = irqTxFifo
    val free = FIFO_CAP - txFifo
    val pushedNow = if (P_ALLOW_SYNC_CB and not(isReenter) and cnt > 0) (if (cnt <= free) cnt else free) else 0
    val doneNow = (pushedNow == cnt and cnt > 0)
    val nextTf = txFifo + pushedNow
    val nextActive = not(doneNow)
    val newEp = nextEp(txEpoch)
    val fromCb = (lastTxEv == "tx_cpl")
    val nextAbs = mkAbs(life, nextTf, rxFifo, nextActive, cnt, pushedNow, rxReqActive, rxReqCount, rxTransferred)
    all {
      if (MUT_ID == 1) life.in(Set("inited", "enabled")) else life == "enabled",
      not(zeroBad),
      not(isReenter and P_REENTER_REJECT),
      not(conflict and P_FORBID_MIXED_IRQ),
      life' = life, inited' = inited,
      txFifo' = nextTf, rxFifo' = rxFifo,
      txReqActive' = nextActive,
      txReqCount' = cnt,
      txTransferred' = pushedNow,
      txBufOwned' = nextActive,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = if (doneNow and irqTxCpl) "tx_cpl" else "none",
      lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = newEp, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      syncCbHappened' = (syncCbHappened or (doneNow and irqTxCpl)),
      bufViolation' = (bufViolation or isReenter),
      irqViolation' = (irqViolation or (conflict and not(P_FORBID_MIXED_IRQ))),
      overflowCorrupt' = overflowCorrupt,
      countViolation' = (countViolation or zeroViol),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actTxStep = {
    val nextTr = txTransferred + 1
    val nextTf = txFifo + 1
    val done = (if (MUT_ID == 2) true else if (MUT_ID == 3) false else (nextTr == txReqCount))
    val nextAbs = mkAbs(life, nextTf, rxFifo, not(done), txReqCount, nextTr, rxReqActive, rxReqCount, rxTransferred)
    all {
      life == "enabled",
      txReqActive,
      txFifo < FIFO_CAP,
      if (MUT_ID == 3) txTransferred <= txReqCount else txTransferred < txReqCount,
      life' = life, inited' = inited,
      txFifo' = nextTf, rxFifo' = rxFifo,
      txReqActive' = not(done),
      txReqCount' = txReqCount,
      txTransferred' = nextTr,
      txBufOwned' = if (MUT_ID == 4) true else not(done),
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = if (done and (irqTxCpl or MUT_ID == 5)) "tx_cpl" else lastTxEv,
      lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = (irqViolation or (done and MUT_ID == 5 and not(irqTxCpl))),
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actCancelTx = {
    nondet leaveStale = oneOf(Set(false, true))
    val nextAbs = mkAbs(life, txFifo, rxFifo, false, txReqCount, txTransferred, rxReqActive, rxReqCount, rxTransferred)
    all {
      life == "enabled",
      txReqActive,
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = false, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = false,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = if (P_CANCEL_EMIT_EV) "cancel_tx_cpl" else "none",
      lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = if (leaveStale) "tx" else staleDir,
      staleEpoch' = if (leaveStale) txEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actRequestRx = {
    nondet cnt = oneOf(0.to(MAX_REQ))
    val isReenter = rxReqActive
    val zeroBad = (cnt == 0 and P_COUNT_ZERO_REJECT)
    val zeroViol = (cnt == 0 and not(P_COUNT_ZERO_REJECT))
    val conflict = irqRxFifo
    val newEp = nextEp(rxEpoch)
    val fromCb = (lastRxEv == "rx_cpl")
    val nextAbs = mkAbs(life, txFifo, rxFifo, txReqActive, txReqCount, txTransferred, true, cnt, 0)
    all {
      life == "enabled",
      not(zeroBad),
      not(isReenter and P_REENTER_REJECT),
      not(conflict and P_FORBID_MIXED_IRQ),
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = true,
      rxReqCount' = cnt,
      rxTransferred' = 0,
      rxBufOwned' = true,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv,
      lastRxEv' = "none",
      rxErrPending' = false,
      txEpoch' = txEpoch, rxEpoch' = newEp, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or isReenter),
      irqViolation' = (irqViolation or (conflict and not(P_FORBID_MIXED_IRQ))),
      overflowCorrupt' = overflowCorrupt,
      countViolation' = (countViolation or zeroViol),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actRxStep = {
    val nextTr = rxTransferred + 1
    val nextRf = rxFifo - 1
    val done = (nextTr == rxReqCount)
    val nextAbs = mkAbs(life, txFifo, nextRf, txReqActive, txReqCount, txTransferred, not(done), rxReqCount, nextTr)
    all {
      life == "enabled",
      rxReqActive,
      rxFifo > 0,
      rxTransferred < rxReqCount,
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = nextRf,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = not(done),
      rxReqCount' = rxReqCount,
      rxTransferred' = nextTr,
      rxBufOwned' = not(done),
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv,
      lastRxEv' = if (done and irqRxCpl) "rx_cpl" else lastRxEv,
      rxErrPending' = if (done) false else rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actRxFrameErr = {
    val abortRx = rxReqActive and P_ERR_ABORT_RX
    val nextAbs = mkAbs(life, txFifo, rxFifo, txReqActive, txReqCount, txTransferred, rxReqActive and not(abortRx), rxReqCount, rxTransferred)
    all {
      life == "enabled",
      rxReqActive,
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = (rxReqActive and not(abortRx)),
      rxReqCount' = rxReqCount, rxTransferred' = rxTransferred,
      rxBufOwned' = (rxBufOwned and not(abortRx)),
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv,
      lastRxEv' = if (irqErr) "err" else lastRxEv,
      rxErrPending' = true,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actCancelRx = {
    nondet leaveStale = oneOf(Set(false, true))
    val nextAbs = mkAbs(life, txFifo, rxFifo, txReqActive, txReqCount, txTransferred, false, rxReqCount, rxTransferred)
    all {
      life == "enabled",
      rxReqActive,
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = false, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = false,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv,
      lastRxEv' = if (P_CANCEL_EMIT_EV) "cancel_rx_cpl" else "none",
      rxErrPending' = false,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = if (leaveStale) "rx" else staleDir,
      staleEpoch' = if (leaveStale) rxEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actLateEvent = {
    val hitTx = (staleDir == "tx" and txReqActive and txEpoch != staleEpoch)
    val hitRx = (staleDir == "rx" and rxReqActive and rxEpoch != staleEpoch)
    val viol = not(P_EPOCH_GUARD) and (hitTx or hitRx)
    val killTx = viol and hitTx
    val killRx = viol and hitRx
    val nextAbs = mkAbs(life, txFifo, rxFifo, txReqActive and not(killTx), txReqCount, txTransferred, rxReqActive and not(killRx), rxReqCount, rxTransferred)
    all {
      life == "enabled",
      staleDir != "none",
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = (txReqActive and not(killTx)),
      txReqCount' = txReqCount, txTransferred' = txTransferred,
      txBufOwned' = (txBufOwned and not(killTx)),
      rxReqActive' = (rxReqActive and not(killRx)),
      rxReqCount' = rxReqCount, rxTransferred' = rxTransferred,
      rxBufOwned' = (rxBufOwned and not(killRx)),
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv,
      rxErrPending' = if (killRx) false else rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = countViolation,
      staleViolation' = (staleViolation or viol),
      stepRefines' = (stepRefines and absUsartStepValid(absView, nextAbs)),
    }
  }

  // 负向/越界域：baudrate == 0 / NULL cfg 初始化，干净拒绝且不破坏硬件/FIFO 状态
  action actInitInvalidBaudReject = {
    val acceptBad = (MUT_ID == 8)
    all {
      life.in(Set("uninit", "inited")),
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = not(acceptBad), lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation, irqViolation' = irqViolation,
      overflowCorrupt' = overflowCorrupt,
      countViolation' = (countViolation or acceptBad),
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  // 负向/越界域：保留/未定义 irq_mask 位使能或禁能，干净拒绝且不修改 IRQ 掩码
  action actIrqInvalidMask = {
    val acceptBad = (MUT_ID == 9)
    all {
      life.in(Set("inited", "enabled")),
      life' = life, inited' = inited,
      txFifo' = txFifo, rxFifo' = rxFifo,
      txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
      rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
      irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
      lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = not(acceptBad), lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = bufViolation,
      irqViolation' = (irqViolation or acceptBad),
      overflowCorrupt' = overflowCorrupt, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action step = any {
    actInit, actInitInvalidBaudReject, actFini, actEnableStep, actDisableStep,
    actIrqConfig, actIrqInvalidMask,
    actWireTxDrain, actWireRxArrive, actFifoWrite, actFifoRead,
    actBusyReject, actRequestTx, actTxStep, actCancelTx,
    actRequestRx, actRxStep, actRxFrameErr, actCancelRx,
    actLateEvent,
  }

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and inited.in(Set(false, true))
    and txFifo.in(0.to(FIFO_CAP))
    and rxFifo.in(0.to(FIFO_CAP))
    and txReqActive.in(Set(false, true))
    and txReqCount.in(0.to(MAX_REQ))
    and txTransferred.in(0.to(MAX_REQ))
    and txBufOwned.in(Set(false, true))
    and rxReqActive.in(Set(false, true))
    and rxReqCount.in(0.to(MAX_REQ))
    and rxTransferred.in(0.to(MAX_REQ))
    and rxBufOwned.in(Set(false, true))
    and irqTxCpl.in(Set(false, true))
    and irqRxCpl.in(Set(false, true))
    and irqTxFifo.in(Set(false, true))
    and irqRxFifo.in(Set(false, true))
    and irqErr.in(Set(false, true))
    and lastTxEv.in(Set("none", "tx_cpl", "cancel_tx_cpl"))
    and lastRxEv.in(Set("none", "rx_cpl", "cancel_rx_cpl", "err"))
    and rxErrPending.in(Set(false, true))
    and txEpoch.in(0.to(2))
    and rxEpoch.in(0.to(2))
    and staleDir.in(Set("none", "tx", "rx"))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and syncCbHappened.in(Set(false, true))
    and bufViolation.in(Set(false, true))
    and irqViolation.in(Set(false, true))
    and overflowCorrupt.in(Set(false, true))
    and countViolation.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and stepRefines.in(Set(false, true))

  // [B1][B2] 生命周期合法域且仅 enabled 状态可有在途收发请求
  invariant invB1Lifecycle =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and (inited == (life != "uninit"))
    and ((txReqActive or rxReqActive) implies life == "enabled")

  // [U1] TX_CPL 仅在全部发送字节写入 TX FIFO 后发出；RX_CPL 仅在全部接收字节读出后发出
  invariant invU1CompletionSemantics =
    (lastTxEv == "tx_cpl" implies (not(txReqActive) and txTransferred == txReqCount and txReqCount > 0))
    and (lastRxEv == "rx_cpl" implies (not(rxReqActive) and rxTransferred == rxReqCount and rxReqCount > 0))

  // [U2] 错误不静默终止进行中 request_rx（除非显式选择 P_ERR_ABORT_RX）
  invariant invU2ErrorContinuesRx =
    (rxErrPending and not(P_ERR_ABORT_RX)) implies rxReqActive

  // [U3][U4b] 缓冲区所有权与在途请求严格一致，不被重入覆盖或在 disable 时泄漏
  invariant invU3_4BufferOwnership =
    not(bufViolation)
    and (txBufOwned == txReqActive)
    and (rxBufOwned == rxReqActive)

  // [U4a] cancel_tx/cancel_rx 同步完成且不发出未实现的 CANCEL_*_CPL 事件
  invariant invU4aCancelSync =
    lastTxEv != "cancel_tx_cpl" and lastRxEv != "cancel_rx_cpl"

  // [U5] request 进行中不与用户 RX/TX FIFO 中断冲突，不交付未使能事件
  invariant invU5IrqSafety =
    not(irqViolation)
    and (txReqActive implies not(irqTxFifo))
    and (rxReqActive implies not(irqRxFifo))

  // [U6] 异步 request_tx 不在返回前同步前置回调
  invariant invU6AsyncCallback =
    not(syncCbHappened)

  // [U8] status 忙位与 FIFO 水平精确匹配内部状态
  invariant invU8StatusBoundary =
    statusTxFifoLevel == txFifo
    and statusRxFifoLevel == rxFifo
    and (statusTxBusy == (txFifo > 0 or txReqActive))
    and (statusRxBusy == rxReqActive)
    and (statusIsBusy == (statusTxBusy or statusRxBusy))

  // [U9][U10] 传输计数在 [0, count] 范围内且拒绝 count==0 非法请求
  invariant invU9_10CountBounds =
    not(countViolation)
    and 0 <= txTransferred and txTransferred <= txReqCount and txReqCount <= MAX_REQ
    and 0 <= rxTransferred and rxTransferred <= rxReqCount and rxReqCount <= MAX_REQ
    and (txReqActive implies txReqCount > 0)
    and (rxReqActive implies rxReqCount > 0)

  // [U12c] RX FIFO 满时丢弃新字节并报错，不覆写已缓存未读数据
  invariant invU12OverflowSafety =
    not(overflowCorrupt)

  // [EPOCH] 迟到的旧请求完成/错误事件不会终结之后提交的新请求
  invariant invNoStaleTermination =
    not(staleViolation)

  // [REFINE] 精化到抽象全双工双 FIFO 规约 usart_abstract_types
  invariant invRefinement =
    absUsartValid(absView) and stepRefines

  // [STRUCT] 归纳闭合辅助不变式
  invariant invStructural =
    (txReqActive implies (txTransferred < txReqCount and txEpoch.in(Set(1, 2))))
    and (rxReqActive implies (rxTransferred < rxReqCount and rxEpoch.in(Set(1, 2))))
    and (irqTxFifo implies not(irqTxCpl))
    and (irqRxFifo implies not(irqRxCpl))
    and (staleDir == "none" implies staleEpoch == 0)
    and (staleDir != "none" implies (staleEpoch.in(Set(1, 2)) and life == "enabled"))
    and (life == "uninit" implies (
      txFifo == 0 and rxFifo == 0 and txReqCount == 0 and txTransferred == 0
      and rxReqCount == 0 and rxTransferred == 0
      and not(irqTxCpl) and not(irqRxCpl) and not(irqTxFifo) and not(irqRxFifo) and not(irqErr)
      and lastTxEv == "none" and lastRxEv == "none" and not(rxErrPending)
      and txEpoch == 0 and rxEpoch == 0 and staleDir == "none" and staleEpoch == 0
    ))

  // [CONTRACT] 推荐 USART 契约合取
  invariant invContract =
    invTypeOk
    and invB1Lifecycle
    and invU1CompletionSemantics
    and invU2ErrorContinuesRx
    and invU3_4BufferOwnership
    and invU4aCancelSync
    and invU5IrqSafety
    and invU6AsyncCallback
    and invU8StatusBoundary
    and invU9_10CountBounds
    and invU12OverflowSafety
    and invNoStaleTermination
    and invRefinement

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk and invContract and invStructural

  // [WIT-U1] 见证：TX 正常完成可达
  invariant noWitTxCpl = not(lastTxEv == "tx_cpl")
  // [WIT-U2] 见证：RX 正常完成可达
  invariant noWitRxCpl = not(lastRxEv == "rx_cpl")
  // [WIT-U3] 见证：RX 帧/溢出错误可达
  invariant noWitErr = not(lastRxEv == "err")
  // [WIT-U4] 见证：取消请求并留存迟到事件可达
  invariant noWitCancel = not(staleDir != "none")
  // [WIT-U5] 见证：忙时拒绝重入可达
  invariant noWitBusyReject = not(lastReject)
  // [WIT-U6] 见证：回调内再次提交请求可达
  invariant noWitCbResubmit = not(lastCbResubmit)

  // [LIVENESS-TX] 弱公平下：一旦 request_tx 启动，线路持续排出 TX FIFO 则请求必完成（或取消）
  temporal propTxRequestFinishes =
    weakFair(actWireTxDrain, (txFifo))
    and weakFair(actTxStep, (txFifo, txReqActive, txTransferred))
    implies always(txReqActive implies eventually(not(txReqActive)))

  // [LIVENESS-RX] 弱公平下：一旦 request_rx 启动，对端持续送入字节则请求必完成（或取消）
  temporal propRxRequestFinishes =
    weakFair(actWireRxArrive, (rxFifo))
    and weakFair(actRxStep, (rxFifo, rxReqActive, rxTransferred))
    implies always(rxReqActive implies eventually(not(rxReqActive)))
}

module usart_contract {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_no_epoch_guard {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

module usart_opt_err_abort_rx {
  import usart_contract_core(
    P_ERR_ABORT_RX = true, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_reenter_overwrite {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = false, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_cancel_emit_ev {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = true,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_disable_keep_buf {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "abort_keep_buf", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_disable_release {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "abort_release", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_allow_mixed_irq {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = false, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_allow_sync_cb {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = true,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_allow_count_zero {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = false, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_opt_overflow_overwrite {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = false,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module usart_mut1_req_disabled {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module usart_mut2_early_tx_cpl {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module usart_mut3_tx_count_overflow {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module usart_mut4_leak_tx_buf {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module usart_mut5_unmasked_tx_cpl {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

// 变异 6: 不经 fini 直接重 init 泄漏已使能的 irqTxCpl
module usart_mut6_direct_reinit_leaks_irq {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}

// 变异 7: capability 声称的 min_baudrate / max_baudrate 极值被 init 拒绝
module usart_mut7_reject_cap_baud_extreme {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 7
  ).*
}

// 变异 8: 接受 baudrate == 0 非法初始化
module usart_mut8_accept_zero_baud {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 8
  ).*
}

// 变异 9: 接受保留/非法 irq_mask 位
module usart_mut9_reserved_irq_mask {
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 9
  ).*
}
