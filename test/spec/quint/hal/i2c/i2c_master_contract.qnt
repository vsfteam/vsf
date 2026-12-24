// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["i2c_opt_no_epoch_guard", "i2c_opt_disable_none", "i2c_opt_disable_stop", "i2c_opt_disable_abort_err", "i2c_opt_disable_reject", "i2c_opt_err_auto_stop", "i2c_opt_err_open", "i2c_opt_after_err_no_start", "i2c_opt_reenter_overwrite", "i2c_opt_irq_deferred", "i2c_opt_info_events_both", "i2c_opt_busy_on_open", "i2c_opt_count_clear", "i2c_opt_strict_restart", "i2c_opt_reject_count_zero", "i2c_mut11_invalid_addr_accept", "i2c_mut12_reserved_irq_mask"], "entries": [{"id": "hal_i2c_master_contract", "main": "i2c_master_contract", "expect": "pass", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §2.1"}, {"id": "hal_i2c_master_live", "main": "i2c_master_contract", "expect": "pass", "temporal": ["propRequestTerminates", "propCallbackExits"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_master_ind", "main": "i2c_master_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut1_spurious_stop", "main": "i2c_mut1_spurious_stop", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1", "smoke": true}, {"id": "hal_i2c_mut2_dual_cpl_err", "main": "i2c_mut2_dual_cpl_err", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1", "smoke": true}, {"id": "hal_i2c_mut3_count_exceeds", "main": "i2c_mut3_count_exceeds", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut4_leak_buf", "main": "i2c_mut4_leak_buf", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut5_tx_nack_zero", "main": "i2c_mut5_tx_nack_zero", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut6_enable_uninit", "main": "i2c_mut6_enable_uninit", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut7_unmasked_cb", "main": "i2c_mut7_unmasked_cb", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut8_no_needstart_err", "main": "i2c_mut8_no_needstart_err", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut9_req_disabled", "main": "i2c_mut9_req_disabled", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}, {"id": "hal_i2c_mut10_partial_cpl", "main": "i2c_mut10_partial_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}]}
module i2c_master_contract_core {
  import i2c_abstract_bus_types.* from "./i2c_abstract_bus"

  pure val CMD_SET = Set("S_P", "S_NP", "NS_P", "NS_NP", "R_P", "R_NP", "SR_P")

  pure def cmdHasStart(c: str): bool = c.in(Set("S_P", "S_NP", "SR_P"))
  pure def cmdHasStop(c: str): bool = c.in(Set("S_P", "NS_P", "R_P", "SR_P"))
  pure def cmdHasRestart(c: str): bool = c.in(Set("R_P", "R_NP", "SR_P"))
  pure def nextEpochVal(e: int): int = if (e == 2) 1 else e + 1

  const P_DISABLE_STOP: str
  const P_DISABLE_INFLIGHT: str
  const P_ERR_BUS_STATE: str
  const P_AFTER_ERR_START: bool
  const P_REENTER_REJECT: bool
  const P_IRQ_IMMEDIATE: bool
  const P_INFO_EVENTS: bool
  const P_BUSY_ON_OPEN: bool
  const P_COUNT_HOLD: bool
  const P_RESTART_IDLE_OK: bool
  const P_COUNT_ZERO_OK: bool
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  var life: str
  var inited: bool
  var bus: str
  var needStart: bool
  var reqState: str
  var reqCmd: str
  var reqRead: bool
  var reqAddr10: bool
  var reqCount: int
  var transferred: int
  var reportedCount: int
  var bufOwned: bool
  var irqCplEn: bool
  var irqErrEn: bool
  var irqInfoEn: bool
  var effCplEn: bool
  var effErrEn: bool
  var effInfoEn: bool
  var lastEvent: str
  var inCallback: bool
  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool

  var wireViolation: bool
  var bufViolation: bool
  var countViolation: bool
  var eventViolation: bool
  var staleViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, b: str, rs: str, rc: int, tr: int): AbsI2cState = {
    enabled: (l == "enabled"),
    bus: b,
    inFlight: (rs == "active"),
    reqCount: rc,
    transferred: tr,
    outcome: if (rs == "done_cpl") "cpl"
             else if (rs == "done_err") "err"
             else if (rs == "aborted") "aborted"
             else "none",
  }

  def absView: AbsI2cState = mkAbs(life, bus, reqState, reqCount, transferred)

  def statusIsBusy: bool =
    if (P_BUSY_ON_OPEN) (reqState == "active" or bus == "open")
    else (reqState == "active")

  action init = all {
    life' = "uninit",
    inited' = false,
    bus' = "idle",
    needStart' = true,
    reqState' = "none",
    reqCmd' = "none",
    reqRead' = false,
    reqAddr10' = false,
    reqCount' = 0,
    transferred' = 0,
    reportedCount' = 0,
    bufOwned' = false,
    irqCplEn' = false,
    irqErrEn' = false,
    irqInfoEn' = false,
    effCplEn' = false,
    effErrEn' = false,
    effInfoEn' = false,
    lastEvent' = "none",
    inCallback' = false,
    reqEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    wireViolation' = false,
    bufViolation' = false,
    countViolation' = false,
    eventViolation' = false,
    staleViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    val nextBus = if (life == "inited") bus else "idle"
    val nextNeedStart = if (nextBus == "open") false else true
    val nextAbs = mkAbs("inited", nextBus, "none", 0, 0)
    all {
      life.in(Set("uninit", "inited")),
      not(inCallback),
      life' = "inited",
      inited' = true,
      bus' = nextBus,
      needStart' = nextNeedStart,
      reqState' = "none",
      reqCmd' = "none",
      reqRead' = false,
      reqAddr10' = false,
      reqCount' = 0,
      transferred' = 0,
      reportedCount' = 0,
      bufOwned' = false,
      irqCplEn' = false,
      irqErrEn' = false,
      irqInfoEn' = false,
      effCplEn' = false,
      effErrEn' = false,
      effInfoEn' = false,
      lastEvent' = "none",
      inCallback' = false,
      reqEpoch' = reqEpoch,
      stalePending' = false,
      staleEpoch' = 0,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    nondet nextBus = oneOf(
      if (P_DISABLE_STOP == "stop") Set("idle")
      else if (P_DISABLE_STOP == "none") Set(if (bus == "idle") "idle" else "unknown")
      else Set("idle", if (bus == "idle") "idle" else "unknown")
    )
    val nextAbs = mkAbs("uninit", nextBus, "none", 0, 0)
    all {
      life == "inited",
      not(inCallback),
      life' = "uninit",
      inited' = false,
      bus' = nextBus,
      needStart' = true,
      reqState' = "none",
      reqCmd' = "none",
      reqRead' = false,
      reqAddr10' = false,
      reqCount' = 0,
      transferred' = 0,
      reportedCount' = 0,
      bufOwned' = false,
      irqCplEn' = false,
      irqErrEn' = false,
      irqInfoEn' = false,
      effCplEn' = false,
      effErrEn' = false,
      effInfoEn' = false,
      lastEvent' = "none",
      inCallback' = false,
      reqEpoch' = reqEpoch,
      stalePending' = false,
      staleEpoch' = 0,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet cpl = oneOf(Set(true, false))
    val nextLife = if (cpl) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, bus, reqState, reqCount, transferred)
    all {
      if (MUT_ID == 6) life.in(Set("uninit", "inited", "enabling"))
      else life.in(Set("inited", "enabling")),
      not(inCallback),
      life' = nextLife,
      inited' = inited,
      bus' = bus,
      needStart' = needStart,
      reqState' = reqState,
      reqCmd' = reqCmd,
      reqRead' = reqRead,
      reqAddr10' = reqAddr10,
      reqCount' = reqCount,
      transferred' = transferred,
      reportedCount' = reportedCount,
      bufOwned' = bufOwned,
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = effCplEn,
      effErrEn' = effErrEn,
      effInfoEn' = effInfoEn,
      lastEvent' = lastEvent,
      inCallback' = false,
      reqEpoch' = reqEpoch,
      stalePending' = stalePending,
      staleEpoch' = staleEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet cpl = oneOf(Set(true, false))
    nondet leaveStale = oneOf(Set(false, true))
    val wasActive = (reqState == "active")
    val nextLife = if (cpl) "inited" else "disabling"
    nondet nextBus = oneOf(
      if (P_DISABLE_STOP == "stop") Set(if (cpl) "idle" else "unknown")
      else if (P_DISABLE_STOP == "none") Set(if (bus == "idle" and not(wasActive)) "idle" else "unknown")
      else Set(if (cpl) "idle" else "unknown", if (bus == "idle" and not(wasActive)) "idle" else "unknown")
    )
    val nextReqState =
      if (wasActive and P_DISABLE_INFLIGHT == "abort_err") "done_err"
      else if (wasActive) "aborted"
      else reqState
    val emitAbortErr = wasActive and P_DISABLE_INFLIGHT == "abort_err" and effErrEn
    val nextReported = if (wasActive and not(P_COUNT_HOLD)) 0 else reportedCount
    val nextStale = if (wasActive and leaveStale) true else stalePending
    val nextStaleEp = if (wasActive and leaveStale) reqEpoch else staleEpoch
    val nextAbs = mkAbs(nextLife, nextBus, nextReqState, reqCount, transferred)
    all {
      life.in(Set("enabled", "disabling")),
      not(inCallback),
      not(wasActive and P_DISABLE_INFLIGHT == "reject"),
      life' = nextLife,
      inited' = inited,
      bus' = nextBus,
      needStart' = true,
      reqState' = nextReqState,
      reqCmd' = if (wasActive) "none" else reqCmd,
      reqRead' = if (wasActive) false else reqRead,
      reqAddr10' = if (wasActive) false else reqAddr10,
      reqCount' = reqCount,
      transferred' = transferred,
      reportedCount' = nextReported,
      bufOwned' = false,
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = if (wasActive) false else effCplEn,
      effErrEn' = if (wasActive) false else effErrEn,
      effInfoEn' = if (wasActive) false else effInfoEn,
      lastEvent' = if (emitAbortErr) "arb_lost" else if (wasActive) "none" else lastEvent,
      inCallback' = false,
      reqEpoch' = reqEpoch,
      stalePending' = nextStale,
      staleEpoch' = nextStaleEp,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actIrqConfig = {
    nondet cpl = oneOf(Set(false, true))
    nondet err = oneOf(Set(false, true))
    nondet inf = oneOf(Set(false, true))
    all {
      life.in(Set("inited", "enabled")),
      (cpl != irqCplEn or err != irqErrEn or inf != irqInfoEn),
      life' = life,
      inited' = inited,
      bus' = bus,
      needStart' = needStart,
      reqState' = reqState,
      reqCmd' = reqCmd,
      reqRead' = reqRead,
      reqAddr10' = reqAddr10,
      reqCount' = reqCount,
      transferred' = transferred,
      reportedCount' = reportedCount,
      bufOwned' = bufOwned,
      irqCplEn' = cpl,
      irqErrEn' = err,
      irqInfoEn' = inf,
      effCplEn' = if (reqState == "active" and P_IRQ_IMMEDIATE) cpl else effCplEn,
      effErrEn' = if (reqState == "active" and P_IRQ_IMMEDIATE) err else effErrEn,
      effInfoEn' = if (reqState == "active" and P_IRQ_IMMEDIATE) inf else effInfoEn,
      lastEvent' = lastEvent,
      inCallback' = inCallback,
      reqEpoch' = reqEpoch,
      stalePending' = stalePending,
      staleEpoch' = staleEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = (eventViolation or (reqState == "active" and not(P_IRQ_IMMEDIATE))),
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actMasterRequest = {
    nondet cmd = oneOf(CMD_SET)
    nondet rd = oneOf(Set(false, true))
    nondet a10 = oneOf(Set(false, true))
    nondet cnt = oneOf(0.to(MAX_COUNT))
    val isReenter = (reqState == "active")
    val zeroBad = (cnt == 0 and not(P_COUNT_ZERO_OK))
    val restartOnIdle = (cmdHasRestart(cmd) and not(cmdHasStart(cmd)) and bus != "open")
    val bothStartRestart = (cmdHasStart(cmd) and cmdHasRestart(cmd))
    val restartBad = (not(P_RESTART_IDLE_OK) and (restartOnIdle or bothStartRestart))
    val hasEffectiveStart = cmdHasStart(cmd) or (P_RESTART_IDLE_OK and cmdHasRestart(cmd))
    val missingStart = (needStart and not(hasEffectiveStart))
    val rejectBecauseStart = missingStart and P_AFTER_ERR_START
    val wireBad = missingStart and not(P_AFTER_ERR_START)
    val accepted = not(zeroBad) and not(restartBad) and not(rejectBecauseStart) and (not(isReenter) or not(P_REENTER_REJECT))
    val nextEp = nextEpochVal(reqEpoch)
    val nextAbs = mkAbs(life, bus, "active", cnt, 0)
    all {
      if (MUT_ID == 9) life.in(Set("inited", "enabled")) else life == "enabled",
      accepted,
      life' = life,
      inited' = inited,
      bus' = bus,
      needStart' = needStart,
      reqState' = "active",
      reqCmd' = cmd,
      reqRead' = rd,
      reqAddr10' = a10,
      reqCount' = cnt,
      transferred' = 0,
      reportedCount' = 0,
      bufOwned' = true,
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = irqCplEn,
      effErrEn' = irqErrEn,
      effInfoEn' = irqInfoEn,
      lastEvent' = "none",
      inCallback' = false,
      reqEpoch' = nextEp,
      stalePending' = (stalePending and staleEpoch != nextEp),
      staleEpoch' = if (stalePending and staleEpoch != nextEp) staleEpoch else 0,
      lastReject' = false,
      lastCbResubmit' = inCallback,
      wireViolation' = (wireViolation or wireBad),
      bufViolation' = (bufViolation or isReenter),
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actBusyReject = all {
    life == "enabled",
    reqState == "active",
    P_REENTER_REJECT,
    not(lastReject),
    life' = life,
    inited' = inited,
    bus' = bus,
    needStart' = needStart,
    reqState' = reqState,
    reqCmd' = reqCmd,
    reqRead' = reqRead,
    reqAddr10' = reqAddr10,
    reqCount' = reqCount,
    transferred' = transferred,
    reportedCount' = reportedCount,
    bufOwned' = bufOwned,
    irqCplEn' = irqCplEn,
    irqErrEn' = irqErrEn,
    irqInfoEn' = irqInfoEn,
    effCplEn' = effCplEn,
    effErrEn' = effErrEn,
    effInfoEn' = effInfoEn,
    lastEvent' = lastEvent,
    inCallback' = inCallback,
    reqEpoch' = reqEpoch,
    stalePending' = stalePending,
    staleEpoch' = staleEpoch,
    lastReject' = true,
    lastCbResubmit' = false,
    wireViolation' = wireViolation,
    bufViolation' = bufViolation,
    countViolation' = countViolation,
    eventViolation' = eventViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actTransferByte = {
    val nextTr = transferred + 1
    val nextAbs = mkAbs(life, bus, "active", reqCount, nextTr)
    all {
      life == "enabled",
      reqState == "active",
      not(inCallback),
      if (MUT_ID == 3) transferred <= reqCount else transferred < reqCount,
      life' = life,
      inited' = inited,
      bus' = bus,
      needStart' = needStart,
      reqState' = "active",
      reqCmd' = reqCmd,
      reqRead' = reqRead,
      reqAddr10' = reqAddr10,
      reqCount' = reqCount,
      transferred' = nextTr,
      reportedCount' = nextTr,
      bufOwned' = bufOwned,
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = effCplEn,
      effErrEn' = effErrEn,
      effInfoEn' = effInfoEn,
      lastEvent' = lastEvent,
      inCallback' = false,
      reqEpoch' = reqEpoch,
      stalePending' = stalePending,
      staleEpoch' = staleEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actCompleteOk = {
    val stopRequested = cmdHasStop(reqCmd)
    val spuriousStop = (MUT_ID == 1 and not(stopRequested))
    val nextBus = if (stopRequested or spuriousStop) "idle" else "open"
    val nextNeedStart = (nextBus != "open")
    val ev =
      if (MUT_ID == 2) "both_cpl_err"
      else if (MUT_ID == 7) "cpl"
      else if (effCplEn and P_INFO_EVENTS and stopRequested and effInfoEn) "cpl_stop"
      else if (effCplEn) "cpl"
      else "none"
    val nextRep = if (P_COUNT_HOLD) transferred else 0
    val nextAbs = mkAbs(life, nextBus, "done_cpl", reqCount, transferred)
    all {
      life == "enabled",
      reqState == "active",
      not(inCallback),
      if (MUT_ID == 10) transferred <= reqCount else transferred == reqCount,
      life' = life,
      inited' = inited,
      bus' = nextBus,
      needStart' = nextNeedStart,
      reqState' = "done_cpl",
      reqCmd' = "none",
      reqRead' = false,
      reqAddr10' = false,
      reqCount' = reqCount,
      transferred' = transferred,
      reportedCount' = nextRep,
      bufOwned' = (MUT_ID == 4),
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = false,
      effErrEn' = false,
      effInfoEn' = false,
      lastEvent' = ev,
      inCallback' = (ev != "none"),
      reqEpoch' = reqEpoch,
      stalePending' = stalePending,
      staleEpoch' = staleEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = (wireViolation or spuriousStop),
      bufViolation' = bufViolation,
      countViolation' = (countViolation or (not(P_COUNT_HOLD) and transferred > 0)),
      eventViolation' = (eventViolation or (ev == "both_cpl_err") or (MUT_ID == 7 and not(effCplEn))),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actCompleteErr = {
    nondet errKind = oneOf(
      if (MUT_ID == 5) Set("addr_nack", "tx_nack", "arb_lost")
      else if (reqCount == 0 or reqRead) Set("addr_nack", "arb_lost")
      else Set("addr_nack", "tx_nack", "arb_lost")
    )
    nondet leaveStale = oneOf(Set(false, true))
    val nextBus =
      if (P_ERR_BUS_STATE == "auto_stop") "idle"
      else if (P_ERR_BUS_STATE == "open") "open"
      else "unknown"
    val nextNeedStart = if (MUT_ID == 8) false else true
    val ev =
      if (effErrEn and P_INFO_EVENTS and P_ERR_BUS_STATE == "auto_stop" and effInfoEn) "err_stop"
      else if (effErrEn) errKind
      else "none"
    val nextRep = if (P_COUNT_HOLD) transferred else 0
    val nextAbs = mkAbs(life, nextBus, "done_err", reqCount, transferred)
    all {
      life == "enabled",
      reqState == "active",
      not(inCallback),
      life' = life,
      inited' = inited,
      bus' = nextBus,
      needStart' = nextNeedStart,
      reqState' = "done_err",
      reqCmd' = "none",
      reqRead' = false,
      reqAddr10' = false,
      reqCount' = reqCount,
      transferred' = transferred,
      reportedCount' = nextRep,
      bufOwned' = false,
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = false,
      effErrEn' = false,
      effInfoEn' = false,
      lastEvent' = ev,
      inCallback' = (ev != "none"),
      reqEpoch' = reqEpoch,
      stalePending' = (stalePending or leaveStale),
      staleEpoch' = if (leaveStale) reqEpoch else staleEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = (countViolation or (not(P_COUNT_HOLD) and transferred > 0)),
      eventViolation' = eventViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absStepValid(absView, nextAbs)),
    }
  }

  action actLateEvent = {
    val wrongTerminate = (not(P_EPOCH_GUARD) and reqState == "active" and staleEpoch != reqEpoch)
    all {
      stalePending,
      life == "enabled",
      life' = life,
      inited' = inited,
      bus' = if (wrongTerminate) "unknown" else bus,
      needStart' = if (wrongTerminate) true else needStart,
      reqState' = if (wrongTerminate) "done_err" else reqState,
      reqCmd' = if (wrongTerminate) "none" else reqCmd,
      reqRead' = if (wrongTerminate) false else reqRead,
      reqAddr10' = if (wrongTerminate) false else reqAddr10,
      reqCount' = reqCount,
      transferred' = transferred,
      reportedCount' = reportedCount,
      bufOwned' = if (wrongTerminate) false else bufOwned,
      irqCplEn' = irqCplEn,
      irqErrEn' = irqErrEn,
      irqInfoEn' = irqInfoEn,
      effCplEn' = if (wrongTerminate) false else effCplEn,
      effErrEn' = if (wrongTerminate) false else effErrEn,
      effInfoEn' = if (wrongTerminate) false else effInfoEn,
      lastEvent' = lastEvent,
      inCallback' = inCallback,
      reqEpoch' = reqEpoch,
      stalePending' = false,
      staleEpoch' = 0,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = wireViolation,
      bufViolation' = bufViolation,
      countViolation' = countViolation,
      eventViolation' = eventViolation,
      staleViolation' = (staleViolation or wrongTerminate),
      stepRefines' = stepRefines,
    }
  }

  action actExitCallback = all {
    inCallback,
    life' = life,
    inited' = inited,
    bus' = bus,
    needStart' = needStart,
    reqState' = reqState,
    reqCmd' = reqCmd,
    reqRead' = reqRead,
    reqAddr10' = reqAddr10,
    reqCount' = reqCount,
    transferred' = transferred,
    reportedCount' = reportedCount,
    bufOwned' = bufOwned,
    irqCplEn' = irqCplEn,
    irqErrEn' = irqErrEn,
    irqInfoEn' = irqInfoEn,
    effCplEn' = effCplEn,
    effErrEn' = effErrEn,
    effInfoEn' = effInfoEn,
    lastEvent' = lastEvent,
    inCallback' = false,
    reqEpoch' = reqEpoch,
    stalePending' = stalePending,
    staleEpoch' = staleEpoch,
    lastReject' = false,
    lastCbResubmit' = false,
    wireViolation' = wireViolation,
    bufViolation' = bufViolation,
    countViolation' = countViolation,
    eventViolation' = eventViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  // 负向/越界域：7-bit 地址 > 0x7F / count == 0（当不允许时）/ NULL 缓冲，干净拒绝且不破坏总线或请求状态
  action actInvalidParamReject = {
    nondet badKind = oneOf(Set("invalid_7bit_addr", "zero_count", "null_buf"))
    val rejectZero = (badKind == "zero_count" and not(P_COUNT_ZERO_OK))
    val activeBad = (badKind != "zero_count" or rejectZero)
    val acceptBadAddr = (badKind == "invalid_7bit_addr" and MUT_ID == 11)
    all {
      life.in(Set("inited", "enabled")),
      activeBad,
      life' = life, inited' = inited, bus' = bus, needStart' = needStart,
      reqState' = reqState, reqCmd' = reqCmd, reqRead' = reqRead, reqAddr10' = reqAddr10,
      reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
      irqCplEn' = irqCplEn, irqErrEn' = irqErrEn, irqInfoEn' = irqInfoEn,
      effCplEn' = effCplEn, effErrEn' = effErrEn, effInfoEn' = effInfoEn,
      lastEvent' = lastEvent, inCallback' = inCallback,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(acceptBadAddr), lastCbResubmit' = false,
      wireViolation' = (wireViolation or acceptBadAddr),
      bufViolation' = bufViolation, countViolation' = countViolation,
      eventViolation' = eventViolation, staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  // 负向/越界域：保留/未定义 irq_mask 位使能或禁能，干净拒绝
  action actIrqInvalidMask = {
    val acceptBad = (MUT_ID == 12)
    all {
      life.in(Set("inited", "enabled")),
      life' = life, inited' = inited, bus' = bus, needStart' = needStart,
      reqState' = reqState, reqCmd' = reqCmd, reqRead' = reqRead, reqAddr10' = reqAddr10,
      reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
      irqCplEn' = irqCplEn, irqErrEn' = irqErrEn, irqInfoEn' = irqInfoEn,
      effCplEn' = effCplEn, effErrEn' = effErrEn, effInfoEn' = effInfoEn,
      lastEvent' = lastEvent, inCallback' = inCallback,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(acceptBad), lastCbResubmit' = false,
      wireViolation' = wireViolation, bufViolation' = bufViolation, countViolation' = countViolation,
      eventViolation' = (eventViolation or acceptBad),
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action step = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actIrqConfig,
    actIrqInvalidMask,
    actMasterRequest,
    actInvalidParamReject,
    actBusyReject,
    actTransferByte,
    actCompleteOk,
    actCompleteErr,
    actLateEvent,
    actExitCallback,
  }

  // [B1][B2] 生命周期合法域、未 init 不可 enable/request，仅 enabled 可有在途请求
  invariant invB1Lifecycle =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and (inited == (life != "uninit"))
    and (reqState == "active" implies life == "enabled")
    and (life == "uninit" implies (reqState == "none" and not(irqCplEn) and not(irqErrEn) and not(irqInfoEn)))

  // [B3][I4-6] status.is_busy 精确反映当前请求窗口
  invariant invI4_6StatusBusy =
    (statusIsBusy == (reqState == "active"))

  // [Issue#1][I1-1][I1-2][I1-3][I4-8] 正常路径不发未请求条件；错误/空闲/disable 后下一请求必带 START
  invariant invI1WireContract =
    not(wireViolation)
    and (bus != "open" implies needStart)
    and ((reqState == "done_err" or reqState == "aborted") implies needStart)

  // [Issue#4-1][Issue#4-2] 缓冲区所有权与在途请求一致且不被重入覆写或泄漏
  invariant invI4_1_2BufferOwnership =
    not(bufViolation)
    and (bufOwned == (reqState == "active"))

  // [Issue#4-3] 请求进行中 irq_enable/disable 立即生效
  invariant invI4_3IrqTiming =
    (reqState == "active" implies (effCplEn == irqCplEn and effErrEn == irqErrEn and effInfoEn == irqInfoEn))
    and (reqState != "active" implies (not(effCplEn) and not(effErrEn) and not(effInfoEn)))

  // [Issue#4-4] 仅在存在非空事件且请求已终止时处于 ISR 回调上下文
  invariant invI4_4CallbackContext =
    inCallback implies (life == "enabled" and reqState.in(Set("done_cpl", "done_err")) and lastEvent != "none")

  // [Issue#4-5] 完成信号唯一且不交付未使能事件
  invariant invI4_5UniqueCompletion =
    not(eventViolation)
    and (lastEvent != "both_cpl_err")
    and (lastEvent.in(Set("cpl", "cpl_stop")) implies reqState == "done_cpl")
    and (lastEvent.in(Set("addr_nack", "tx_nack", "arb_lost", "err_stop")) implies reqState == "done_err")

  // [Issue#4-7][I4-10] transferred_count 有界、完成时等于 reqCount、窗口内保持、count==0 不报 TX_NACK
  invariant invI4_7_10CountWindow =
    not(countViolation)
    and 0 <= reqCount and reqCount <= MAX_COUNT
    and 0 <= transferred and transferred <= reqCount
    and (reqState == "done_cpl" implies transferred == reqCount)
    and (reqState != "none" implies reportedCount == transferred)
    and (reqState == "none" implies (reqCount == 0 and transferred == 0 and reportedCount == 0))
    and (lastEvent == "tx_nack" implies reqCount > 0)

  // [EPOCH] 迟到的旧请求完成/错误事件不得终结之后提交的新请求
  invariant invNoStaleTermination =
    not(staleViolation)

  // [STRUCT] 规范态结构约束
  invariant invStructural =
    bus.in(Set("idle", "open", "unknown"))
    and reqState.in(Set("none", "active", "done_cpl", "done_err", "aborted"))
    and (if (reqState == "active") reqCmd.in(CMD_SET) else (reqCmd == "none" and not(reqRead) and not(reqAddr10)))
    and lastEvent.in(Set("none", "cpl", "addr_nack", "tx_nack", "arb_lost", "cpl_stop", "err_stop", "both_cpl_err"))
    and (reqState.in(Set("none", "active", "aborted")) implies lastEvent == "none")
    and (life.in(Set("enabling", "disabling", "inited")) implies not(inCallback))
    and (life == "uninit" implies (bus.in(Set("idle", "unknown")) and needStart and not(stalePending)))
    and (bus == "open" implies (if (P_ERR_BUS_STATE == "open") (life != "uninit" and reqState != "aborted") else (life == "enabled" and reqState.in(Set("active", "done_cpl")) and not(needStart))))
    and (not(P_INFO_EVENTS) implies (lastEvent != "cpl_stop" and lastEvent != "err_stop"))
    and (reqState == "done_cpl" implies (if (bus == "open") not(needStart) else needStart))
    and (life == "disabling" implies (bus != "open" and needStart))
    and (reqState == "active" implies (not(P_COUNT_ZERO_OK) implies reqCount > 0))
    and ((reqState == "active" and needStart and P_AFTER_ERR_START) implies (cmdHasStart(reqCmd) or (P_RESTART_IDLE_OK and cmdHasRestart(reqCmd))))
    and ((inCallback and reqState == "done_err" and P_ERR_BUS_STATE == "unknown") implies bus == "unknown")
    and ((inCallback and reqState == "done_cpl") implies bus != "unknown")
    and (reqState != "none" implies reqEpoch.in(Set(1, 2)))
    and (stalePending implies (staleEpoch.in(Set(1, 2)) and reqEpoch.in(Set(1, 2))))
    and (not(stalePending) implies staleEpoch == 0)
    and (lastReject implies life.in(Set("inited", "enabled")))
    and (lastCbResubmit implies (life == "enabled" and reqState == "active" and transferred == 0))
    and not(lastReject and lastCbResubmit)

  // [REFINE] 精化到抽象总线规约 i2c_abstract_bus
  invariant invRefinement =
    absStateValid(absView) and stepRefines

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and inited.in(Set(false, true))
    and bus.in(Set("idle", "open", "unknown"))
    and needStart.in(Set(false, true))
    and reqState.in(Set("none", "active", "done_cpl", "done_err", "aborted"))
    and reqCmd.in(CMD_SET.union(Set("none")))
    and reqRead.in(Set(false, true))
    and reqAddr10.in(Set(false, true))
    and reqCount.in(0.to(MAX_COUNT))
    and transferred.in(0.to(MAX_COUNT))
    and reportedCount.in(0.to(MAX_COUNT))
    and bufOwned.in(Set(false, true))
    and irqCplEn.in(Set(false, true))
    and irqErrEn.in(Set(false, true))
    and irqInfoEn.in(Set(false, true))
    and effCplEn.in(Set(false, true))
    and effErrEn.in(Set(false, true))
    and effInfoEn.in(Set(false, true))
    and lastEvent.in(Set("none", "cpl", "addr_nack", "tx_nack", "arb_lost", "cpl_stop", "err_stop", "both_cpl_err"))
    and inCallback.in(Set(false, true))
    and reqEpoch.in(0.to(2))
    and stalePending.in(Set(false, true))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and wireViolation.in(Set(false, true))
    and bufViolation.in(Set(false, true))
    and countViolation.in(Set(false, true))
    and eventViolation.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and stepRefines.in(Set(false, true))

  // [CONTRACT] 核心契约合取
  invariant invContract =
    invTypeOk
    and invB1Lifecycle
    and invI4_6StatusBusy
    and invI1WireContract
    and invI4_1_2BufferOwnership
    and invI4_3IrqTiming
    and invI4_4CallbackContext
    and invI4_5UniqueCompletion
    and invI4_7_10CountWindow
    and invNoStaleTermination
    and invRefinement

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk and invContract and invStructural

  // [WIT-1] 见证：正常完成可达
  invariant noWitNormalCpl = not(reqState == "done_cpl" and lastEvent == "cpl")
  // [WIT-2] 见证：错误终止可达
  invariant noWitError = not(reqState == "done_err" and lastEvent != "none")
  // [WIT-3] 见证：disable 中止在途请求可达
  invariant noWitAbort = not(reqState == "aborted")
  // [WIT-4] 见证：忙时拒绝重入可达
  invariant noWitBusyReject = not(lastReject)
  // [WIT-5] 见证：回调内再次提交请求可达
  invariant noWitCbResubmit = not(lastCbResubmit)

  // [LIVENESS-1] 弱公平下：每个在途请求最终终止
  temporal propRequestTerminates =
    weakFair(actTransferByte, (life, reqState, transferred))
    and weakFair(actCompleteOk, (life, reqState, bus))
    and weakFair(actCompleteErr, (life, reqState, bus))
    and weakFair(actDisableStep, (life, reqState, bus))
    implies always(reqState == "active" implies eventually(reqState != "active"))

  // [LIVENESS-2] 弱公平下：ISR 回调最终退出
  temporal propCallbackExits =
    weakFair(actExitCallback, (inCallback))
    implies always(inCallback implies eventually(not(inCallback)))
}

module i2c_master_contract {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_no_epoch_guard {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

module i2c_opt_disable_none {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "none", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_disable_stop {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "stop", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_disable_abort_err {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_err",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_disable_reject {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "reject",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_err_auto_stop {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "auto_stop", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_err_open {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "open", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_after_err_no_start {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = false,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_reenter_overwrite {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = false, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_irq_deferred {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = false,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_info_events_both {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = true, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_busy_on_open {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = true,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_count_clear {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = false, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_strict_restart {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = false,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_opt_reject_count_zero {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module i2c_mut1_spurious_stop {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module i2c_mut2_dual_cpl_err {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module i2c_mut3_count_exceeds {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module i2c_mut4_leak_buf {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module i2c_mut5_tx_nack_zero {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

module i2c_mut6_enable_uninit {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}

module i2c_mut7_unmasked_cb {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 7
  ).*
}

module i2c_mut8_no_needstart_err {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 8
  ).*
}

module i2c_mut9_req_disabled {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 9
  ).*
}

module i2c_mut10_partial_cpl {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 10
  ).*
}

module i2c_mut11_invalid_addr_accept {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 11
  ).*
}

module i2c_mut12_reserved_irq_mask {
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent", P_ERR_BUS_STATE = "unknown",
    P_AFTER_ERR_START = true, P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false, P_COUNT_HOLD = true,
    P_RESTART_IDLE_OK = true, P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 12
  ).*
}
