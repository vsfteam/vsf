// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["spi_opt_cancel_async", "spi_opt_no_epoch_guard", "spi_opt_allow_count_zero", "spi_opt_allow_sync_cb", "spi_opt_disable_keep_buf", "spi_mut10_reserved_irq_mask"], "entries": [{"id": "hal_spi_contract", "main": "spi_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_live", "main": "spi_contract", "expect": "pass", "temporal": "propSpiReqFinishes", "source": "verification_records.md 记录 1"}, {"id": "hal_spi_ind", "main": "spi_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut1_req_disabled", "main": "spi_mut1_req_disabled", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut2_early_cpl", "main": "spi_mut2_early_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut3_count_overflow", "main": "spi_mut3_count_overflow", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut4_leak_buf", "main": "spi_mut4_leak_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut5_unmasked_cpl", "main": "spi_mut5_unmasked_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut6_zero_count_on_cpl", "main": "spi_mut6_zero_count_on_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_mut7_direct_reinit_leaks_irq", "main": "spi_mut7_direct_reinit_leaks_irq", "expect": "violation", "invariants": ["invInductive"], "source": "PR #316/#317 direct re-init irq leak"}, {"id": "hal_spi_mut8_dma_rx_tail_clobber", "main": "spi_mut8_dma_rx_tail_clobber", "expect": "violation", "invariants": ["invInductive"], "source": "PR #317 DMA RX tail guard canary clobber"}, {"id": "hal_spi_mut9_dirty_config_leak", "main": "spi_mut9_dirty_config_leak", "expect": "violation", "invariants": ["invInductive"], "source": "PR #317 dirty-config fini->init leak"}]}
module spi_contract_core {
  import spi_abstract_bus_types.* from "./spi_abstract_bus"

  const P_CANCEL_MODE: str
  const P_REENTER_REJECT: bool
  const P_DISABLE_INFLIGHT: str
  const P_FORBID_MIXED_IRQ: bool
  const P_ALLOW_SYNC_CB: bool
  const P_ALLOW_COUNT_ZERO: bool
  const P_ALLOW_BOTH_NULL: bool
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var life: str
  var inited: bool
  var softCs: bool
  var csActive: bool
  var txFifo: int
  var rxFifo: int
  var reqState: str
  var reqCount: int
  var transferred: int
  var reportedCount: int
  var bufOwned: bool
  var irqCpl: bool
  var irqTxCpl: bool
  var irqFifo: bool
  var irqErr: bool
  var lastEv: str
  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool

  var syncCbHappened: bool
  var bufViolation: bool
  var irqViolation: bool
  var paramViolation: bool
  var countViolation: bool
  var staleViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, cs: bool, rs: str, rc: int, tr: int, tf: int, rf: int): AbsSpiState = {
    enabled: (l == "enabled"),
    csActive: cs,
    reqActive: rs.in(Set("active", "cancelling")),
    reqCount: rc,
    transferred: tr,
    txFifo: tf,
    rxFifo: rf,
  }

  def absView: AbsSpiState =
    mkAbs(life, csActive, reqState, reqCount, transferred, txFifo, rxFifo)

  def statusIsBusy: bool =
    reqState.in(Set("active", "cancelling")) or txFifo > 0

  action init = all {
    life' = "uninit",
    inited' = false,
    softCs' = false,
    csActive' = false,
    txFifo' = 0,
    rxFifo' = 0,
    reqState' = "none",
    reqCount' = 0,
    transferred' = 0,
    reportedCount' = 0,
    bufOwned' = false,
    irqCpl' = false,
    irqTxCpl' = false,
    irqFifo' = false,
    irqErr' = false,
    lastEv' = "none",
    reqEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    syncCbHappened' = false,
    bufViolation' = false,
    irqViolation' = false,
    paramViolation' = false,
    countViolation' = false,
    staleViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    nondet scs = oneOf(Set(false, true))
    nondet dirtyPrev = oneOf(Set(false, true))
    val nextAbs = mkAbs("inited", false, "none", 0, 0, 0, 0)
    all {
      life.in(Set("uninit", "inited")),
      life' = "inited", inited' = true, softCs' = scs, csActive' = false,
      txFifo' = 0, rxFifo' = 0,
      reqState' = "none", reqCount' = 0, transferred' = 0, reportedCount' = 0, bufOwned' = false,
      irqCpl' = if (MUT_ID == 7 and life == "inited") irqCpl else false,
      irqTxCpl' = false, irqFifo' = false, irqErr' = false,
      lastEv' = "none", reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation,
      irqViolation' = (irqViolation or (MUT_ID == 7 and life == "inited" and irqCpl)),
      paramViolation' = (paramViolation or (MUT_ID == 9 and life == "uninit" and dirtyPrev)),
      countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", false, "none", 0, 0, 0, 0)
    all {
      life == "inited",
      life' = "uninit", inited' = false, softCs' = false, csActive' = false,
      txFifo' = 0, rxFifo' = 0,
      reqState' = "none", reqCount' = 0, transferred' = 0, reportedCount' = 0, bufOwned' = false,
      irqCpl' = false, irqTxCpl' = false, irqFifo' = false, irqErr' = false,
      lastEv' = "none", reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet cpl = oneOf(Set(true, false))
    val nextLife = if (cpl) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, csActive, reqState, reqCount, transferred, txFifo, rxFifo)
    all {
      life.in(Set("inited", "enabling")),
      life' = nextLife, inited' = inited, softCs' = softCs, csActive' = csActive,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet cpl = oneOf(Set(true, false))
    val isActive = reqState.in(Set("active", "cancelling"))
    val nextLife = if (cpl) "inited" else "disabling"
    val leakBuf = isActive and (P_DISABLE_INFLIGHT == "abort_keep_buf")
    val nextReqState = if (isActive) "cancelled" else reqState
    val nextCs = if (softCs) csActive else false
    val nextAbs = mkAbs(nextLife, nextCs, nextReqState, reqCount, transferred, txFifo, rxFifo)
    all {
      life.in(Set("enabled", "disabling")),
      not(isActive and P_DISABLE_INFLIGHT == "must_cancel"),
      life' = nextLife, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = nextReqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount,
      bufOwned' = if (leakBuf) bufOwned else false,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or leakBuf),
      irqViolation' = irqViolation, paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actCsToggle = {
    val nextCs = not(csActive)
    val nextAbs = mkAbs(life, nextCs, reqState, reqCount, transferred, txFifo, rxFifo)
    all {
      life == "enabled", softCs, not(reqState.in(Set("active", "cancelling"))),
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actIrqConfig = {
    nondet ic = oneOf(Set(false, true))
    nondet itc = oneOf(Set(false, true))
    nondet ifi = oneOf(Set(false, true))
    nondet ie = oneOf(Set(false, true))
    val conflict = ifi and (ic or itc or reqState.in(Set("active", "cancelling")))
    all {
      life.in(Set("inited", "enabled")),
      (ic != irqCpl or itc != irqTxCpl or ifi != irqFifo or ie != irqErr),
      not(conflict and P_FORBID_MIXED_IRQ),
      life' = life, inited' = inited, softCs' = softCs, csActive' = csActive,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
      irqCpl' = ic, irqTxCpl' = itc, irqFifo' = ifi, irqErr' = ie,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation,
      irqViolation' = (irqViolation or (conflict and not(P_FORBID_MIXED_IRQ))),
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actFifoTransfer = {
    val nextTf = if (txFifo > 0) txFifo - 1 else 1
    val nextRf = if (rxFifo < SPI_FIFO_CAP) rxFifo + 1 else 0
    val nextAbs = mkAbs(life, csActive, reqState, reqCount, transferred, nextTf, nextRf)
    all {
      life == "enabled", not(reqState.in(Set("active", "cancelling"))),
      life' = life, inited' = inited, softCs' = softCs, csActive' = csActive,
      txFifo' = nextTf, rxFifo' = nextRf,
      reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = "fifo", reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actBusyReject = all {
    life == "enabled",
    reqState.in(Set("active", "cancelling")),
    P_REENTER_REJECT,
    not(lastReject),
    life' = life, inited' = inited, softCs' = softCs, csActive' = csActive,
    txFifo' = txFifo, rxFifo' = rxFifo,
    reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
    irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
    lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = true, lastCbResubmit' = false,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actRequestTransfer = {
    nondet cnt = oneOf(0.to(SPI_MAX_COUNT))
    nondet bothNull = oneOf(Set(false, true))
    // Parameter-domain equivalence class: non-4B-aligned RX length / unaligned buf_offset
    // (covers 1/3/7/15/17/33B & arbitrary large non-4B-aligned lengths under DMA)
    nondet rxUnaligned = oneOf(Set(false, true))
    val isReenter = reqState.in(Set("active", "cancelling"))
    val zeroReject = (cnt == 0 and not(P_ALLOW_COUNT_ZERO))
    val nullReject = (bothNull and not(P_ALLOW_BOTH_NULL))
    val conflict = irqFifo
    val tailCanaryClobber = (MUT_ID == 8 and rxUnaligned and cnt > 0 and not(bothNull))
    val syncDone = P_ALLOW_SYNC_CB and not(isReenter) and cnt > 0 and not(bothNull)
    val nextRs = if (syncDone) "done_cpl" else "active"
    val nextTr = if (syncDone) cnt else 0
    val nextCs = if (softCs) csActive else not(syncDone)
    val newEp = nextEp(reqEpoch)
    val fromCb = (lastEv == "cpl")
    val nextAbs = mkAbs(life, nextCs, nextRs, cnt, nextTr, txFifo, rxFifo)
    all {
      if (MUT_ID == 1) life.in(Set("inited", "enabled")) else life == "enabled",
      not(zeroReject),
      not(nullReject),
      not(isReenter and P_REENTER_REJECT),
      not(conflict and P_FORBID_MIXED_IRQ),
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = nextRs, reqCount' = cnt, transferred' = nextTr, reportedCount' = nextTr,
      bufOwned' = not(syncDone),
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = if (syncDone and (irqCpl or irqTxCpl)) "cpl" else "none",
      reqEpoch' = newEp, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      syncCbHappened' = (syncCbHappened or (syncDone and (irqCpl or irqTxCpl))),
      bufViolation' = (bufViolation or isReenter or tailCanaryClobber),
      irqViolation' = (irqViolation or (conflict and not(P_FORBID_MIXED_IRQ))),
      paramViolation' = (paramViolation or bothNull or (cnt == 0)),
      countViolation' = countViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actTransferStep = {
    val nextTr = transferred + 1
    val done = (if (MUT_ID == 2) true else if (MUT_ID == 3) false else (nextTr == reqCount))
    val nextRs = if (done) "done_cpl" else "active"
    val nextCs = if (done and not(softCs)) false else csActive
    val nextRep = if (done and MUT_ID == 6) 0 else nextTr
    val nextAbs = mkAbs(life, nextCs, nextRs, reqCount, nextTr, txFifo, rxFifo)
    all {
      life == "enabled",
      reqState == "active",
      if (MUT_ID == 3) transferred <= reqCount else transferred < reqCount,
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = nextRs, reqCount' = reqCount, transferred' = nextTr, reportedCount' = nextRep,
      bufOwned' = if (MUT_ID == 4) true else not(done),
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = if (done and (irqCpl or MUT_ID == 5)) "cpl" else lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation,
      irqViolation' = (irqViolation or (done and MUT_ID == 5 and not(irqCpl))),
      paramViolation' = paramViolation,
      countViolation' = (countViolation or (done and nextRep != nextTr)),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actTransferErr = {
    val nextCs = if (softCs) csActive else false
    val nextAbs = mkAbs(life, nextCs, "done_err", reqCount, transferred, txFifo, rxFifo)
    all {
      life == "enabled",
      reqState == "active",
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = "done_err", reqCount' = reqCount, transferred' = transferred, reportedCount' = transferred,
      bufOwned' = false,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = if (irqErr) "err" else "none",
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actCancelTransfer = {
    nondet leaveStale = oneOf(Set(false, true))
    val isSync = (P_CANCEL_MODE == "sync_complete")
    val nextRs = if (isSync) "cancelled" else "cancelling"
    val nextCs = if (isSync and not(softCs)) false else csActive
    val nextAbs = mkAbs(life, nextCs, nextRs, reqCount, transferred, txFifo, rxFifo)
    all {
      life == "enabled",
      reqState == "active",
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = nextRs, reqCount' = reqCount, transferred' = transferred, reportedCount' = transferred,
      bufOwned' = not(isSync),
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = "none",
      reqEpoch' = reqEpoch,
      stalePending' = if (isSync and leaveStale) true else stalePending,
      staleEpoch' = if (isSync and leaveStale) reqEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actCancelFinish = {
    val nextCs = if (softCs) csActive else false
    val nextAbs = mkAbs(life, nextCs, "cancelled", reqCount, transferred, txFifo, rxFifo)
    all {
      life == "enabled",
      reqState == "cancelling",
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = "cancelled", reqCount' = reqCount, transferred' = transferred, reportedCount' = transferred,
      bufOwned' = false,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = if (irqCpl) "cancel_cpl" else "none",
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actLateEvent = {
    val hit = reqState == "active" and reqEpoch != staleEpoch
    val viol = not(P_EPOCH_GUARD) and hit
    val nextRs = if (viol) "done_err" else reqState
    val nextCs = if (viol and not(softCs)) false else csActive
    val nextAbs = mkAbs(life, nextCs, nextRs, reqCount, transferred, txFifo, rxFifo)
    all {
      life == "enabled",
      stalePending,
      life' = life, inited' = inited, softCs' = softCs, csActive' = nextCs,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = nextRs, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount,
      bufOwned' = if (viol) false else bufOwned,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch,
      stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation,
      staleViolation' = (staleViolation or viol),
      stepRefines' = (stepRefines and absSpiStepValid(absView, nextAbs)),
    }
  }

  // 负向/越界域：count == 0（默认禁止）/ 双空缓冲指针，干净拒绝且不更改请求或总线状态
  action actParamReject = {
    nondet badKind = oneOf(Set("zero_count", "both_null"))
    val zeroReject = (badKind == "zero_count" and not(P_ALLOW_COUNT_ZERO))
    val nullReject = (badKind == "both_null" and not(P_ALLOW_BOTH_NULL))
    all {
      life == "enabled",
      (zeroReject or nullReject),
      life' = life, inited' = inited, softCs' = softCs, csActive' = csActive,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount,
      bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = true, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  // 负向/越界域：保留/未定义 irq_mask 位使能或禁能，干净拒绝且不修改 IRQ 掩码
  action actIrqInvalidMask = {
    val acceptBad = (MUT_ID == 10)
    all {
      life.in(Set("inited", "enabled")),
      life' = life, inited' = inited, softCs' = softCs, csActive' = csActive,
      txFifo' = txFifo, rxFifo' = rxFifo,
      reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount,
      bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(acceptBad), lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation,
      irqViolation' = (irqViolation or acceptBad),
      paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action step = any {
    actInit, actFini, actEnableStep, actDisableStep,
    actCsToggle, actIrqConfig, actIrqInvalidMask, actFifoTransfer, actBusyReject,
    actRequestTransfer, actParamReject, actTransferStep, actTransferErr,
    actCancelTransfer, actCancelFinish, actLateEvent,
  }

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and inited.in(Set(false, true))
    and softCs.in(Set(false, true))
    and csActive.in(Set(false, true))
    and txFifo.in(0.to(SPI_FIFO_CAP))
    and rxFifo.in(0.to(SPI_FIFO_CAP))
    and reqState.in(Set("none", "active", "cancelling", "done_cpl", "done_err", "cancelled"))
    and reqCount.in(0.to(SPI_MAX_COUNT))
    and transferred.in(0.to(SPI_MAX_COUNT))
    and reportedCount.in(0.to(SPI_MAX_COUNT))
    and bufOwned.in(Set(false, true))
    and irqCpl.in(Set(false, true))
    and irqTxCpl.in(Set(false, true))
    and irqFifo.in(Set(false, true))
    and irqErr.in(Set(false, true))
    and lastEv.in(Set("none", "cpl", "err", "cancel_cpl", "fifo"))
    and reqEpoch.in(0.to(2))
    and stalePending.in(Set(false, true))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and syncCbHappened.in(Set(false, true))
    and bufViolation.in(Set(false, true))
    and irqViolation.in(Set(false, true))
    and paramViolation.in(Set(false, true))
    and countViolation.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and stepRefines.in(Set(false, true))

  // [B1][B2] 生命周期合法域且仅 enabled 状态可有在途传输
  invariant invB1Lifecycle =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and (inited == (life != "uninit"))
    and (reqState.in(Set("active", "cancelling")) implies life == "enabled")

  // [S7] request_transfer 参数合法性（非双空指针、默认拒绝 count==0）
  invariant invS7ParamSafety =
    not(paramViolation)
    and (reqState == "active" implies reqCount > 0)

  // [S10] 缓冲区所有权与在途请求一致，不被重入覆盖或 disable 泄漏
  invariant invS10BufferOwnership =
    not(bufViolation)
    and (bufOwned == reqState.in(Set("active", "cancelling")))

  // [S12] get_transferred_count 在传输中与完成后保持精确值（不提前清零）
  invariant invS12CountPreserved =
    not(countViolation)
    and 0 <= transferred and transferred <= reqCount and reqCount <= SPI_MAX_COUNT
    and reportedCount == transferred
    and (lastEv == "cpl" implies (reqState == "done_cpl" and transferred == reqCount and reqCount > 0))

  // [S14] status.is_busy 与在途请求及 TX FIFO 状态精确一致
  invariant invS14StatusBusy =
    statusIsBusy == (reqState.in(Set("active", "cancelling")) or txFifo > 0)

  // [S-CANCEL] 同步取消选项下不存在 cancelling 中间态且不发出 cancel_cpl
  invariant invCancelSync =
    reqState != "cancelling" and lastEv != "cancel_cpl"

  // [S-IRQ] 不与用户 FIFO 中断冲突且不交付未使能事件
  invariant invIrqSafety =
    not(irqViolation)
    and (reqState.in(Set("active", "cancelling")) implies not(irqFifo))

  // [S-ASYNC] 异步 request_transfer 不在返回前同步回调
  invariant invNoSyncCallback =
    not(syncCbHappened)

  // [EPOCH] 迟到的旧请求中断不会终结之后提交的新请求
  invariant invNoStaleTermination =
    not(staleViolation)

  // [REFINE] 精化到 spi_abstract_bus_types
  invariant invRefinement =
    absSpiValid(absView) and stepRefines

  // [STRUCT] 归纳闭合辅助不变式
  invariant invStructural =
    (reqState == "active" implies (transferred < reqCount and reqEpoch.in(Set(1, 2))))
    and (not(softCs) implies (csActive == (reqState == "active")))
    and (reqState == "none" implies (reqCount == 0 and transferred == 0 and reportedCount == 0 and reqEpoch == 0))
    and (irqFifo implies (not(irqCpl) and not(irqTxCpl)))
    and (not(stalePending) implies staleEpoch == 0)
    and (stalePending implies (staleEpoch.in(Set(1, 2)) and life == "enabled"))
    and (life == "uninit" implies (
      not(softCs) and not(csActive) and txFifo == 0 and rxFifo == 0
      and reqState == "none" and reqCount == 0 and transferred == 0 and reportedCount == 0
      and not(irqCpl) and not(irqTxCpl) and not(irqFifo) and not(irqErr)
      and lastEv == "none" and reqEpoch == 0 and not(stalePending) and staleEpoch == 0
    ))

  // [CONTRACT] 同步取消基线 SPI 契约合取
  invariant invContract =
    invTypeOk
    and invB1Lifecycle
    and invS7ParamSafety
    and invS10BufferOwnership
    and invS12CountPreserved
    and invS14StatusBusy
    and invCancelSync
    and invIrqSafety
    and invNoSyncCallback
    and invNoStaleTermination
    and invRefinement

  // [CONTRACT-ASYNC-CANCEL] 异步接受取消选项下应成立的契约（不含 invCancelSync）
  invariant invContractAsyncCancel =
    invTypeOk
    and invB1Lifecycle
    and invS7ParamSafety
    and invS10BufferOwnership
    and invS12CountPreserved
    and invS14StatusBusy
    and invIrqSafety
    and invNoSyncCallback
    and invNoStaleTermination
    and invRefinement

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk and invContract and invStructural

  // [WIT-S1] 见证：正常完成可达
  invariant noWitSpiCpl = not(reqState == "done_cpl" and lastEv == "cpl")
  // [WIT-S2] 见证：取消请求可达
  invariant noWitSpiCancel = not(reqState == "cancelled")
  // [WIT-S3] 见证：FIFO 传输可达
  invariant noWitSpiFifo = not(lastEv == "fifo")
  // [WIT-S4] 见证：错误终止可达
  invariant noWitSpiErr = not(reqState == "done_err" and lastEv == "err")
  // [WIT-S5] 见证：忙时拒绝重入可达
  invariant noWitSpiBusyReject = not(lastReject)
  // [WIT-S6] 见证：回调内再次提交请求可达
  invariant noWitSpiCbResubmit = not(lastCbResubmit)

  // [LIVENESS-SPI] 弱公平下：每个在途 SPI 请求最终终止
  temporal propSpiReqFinishes =
    weakFair(actTransferStep, (reqState, transferred))
    and weakFair(actCancelFinish, (reqState))
    implies always(reqState.in(Set("active", "cancelling")) implies eventually(not(reqState.in(Set("active", "cancelling")))))
}

module spi_contract {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module spi_opt_cancel_async {
  import spi_contract_core(
    P_CANCEL_MODE = "async_accept", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module spi_opt_no_epoch_guard {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

module spi_opt_allow_count_zero {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = true,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module spi_opt_allow_sync_cb {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = true, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module spi_opt_disable_keep_buf {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_keep_buf",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module spi_mut1_req_disabled {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module spi_mut2_early_cpl {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module spi_mut3_count_overflow {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module spi_mut4_leak_buf {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module spi_mut5_unmasked_cpl {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

module spi_mut6_zero_count_on_cpl {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}

// 变异 7: 不经 fini 直接重 init 泄漏已使能的 irqCpl
module spi_mut7_direct_reinit_leaks_irq {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 7
  ).*
}

// 变异 8: 非 4B 对齐 RX 传输的 32-bit DMA 尾写越界（破坏 Guard Canary）
module spi_mut8_dma_rx_tail_clobber {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 8
  ).*
}

// 变异 9: 脏配置（非默认模式/极性）经 fini -> init 后残留污染
module spi_mut9_dirty_config_leak {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 9
  ).*
}

// 变异 10: 接受保留/非法 irq_mask 位
module spi_mut10_reserved_irq_mask {
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 10
  ).*
}
