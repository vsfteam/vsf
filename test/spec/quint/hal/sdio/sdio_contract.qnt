// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["sdio_opt_r1b_early_resp", "sdio_opt_resp_err_continues", "sdio_opt_reenter_overwrite", "sdio_opt_stop_leak_buf", "sdio_opt_no_epoch_guard", "sdio_mut6_invalid_bus_cfg", "sdio_mut7_reserved_irq_mask"], "entries": [{"id": "hal_sdio_contract", "main": "sdio_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_live", "main": "sdio_contract", "expect": "pass", "temporal": "propSdioReqTerminates", "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_ind", "main": "sdio_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_mut1_req_uninit", "main": "sdio_mut1_req_uninit", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_mut2_data_before_resp", "main": "sdio_mut2_data_before_resp", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_mut3_leak_buf", "main": "sdio_mut3_leak_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_mut4_unaligned_data", "main": "sdio_mut4_unaligned_data", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_mut5_masked_irq_deliver", "main": "sdio_mut5_masked_irq_deliver", "expect": "violation", "invariants": ["invIrqSafety"], "source": "VSF spec"}]}
module sdio_abstract_types {
  type AbsSdioState = {
    inited: bool,
    phase: str,       // "idle" | "wait_resp" | "wait_busy" | "wait_data" | "done" | "err" | "aborted"
    hasData: bool,
    busWidth: int,    // 1 | 4 | 8
    clockSet: bool,
  }

  pure def absSdioValid(s: AbsSdioState): bool = all {
    s.phase.in(Set("idle", "wait_resp", "wait_busy", "wait_data", "done", "err", "aborted")),
    s.busWidth.in(Set(1, 4, 8)),
    not(s.inited) implies (s.phase == "idle" and not(s.hasData)),
    (s.phase == "wait_data") implies s.hasData,
  }

  pure def absSdioStepValid(p: AbsSdioState, q: AbsSdioState): bool = any {
    p == q,
    // init / fini
    all { not(p.inited), q.inited, q.phase == "idle", not(q.hasData) },
    all { p.inited, not(q.inited), q.phase == "idle", not(q.hasData) },
    // clock / bus width config while not active
    all {
      p.inited, q.inited,
      not(p.phase.in(Set("wait_resp", "wait_busy", "wait_data"))),
      q.phase == p.phase, q.hasData == p.hasData,
      q.busWidth.in(Set(1, 4, 8)),
    },
    // submit host request
    all {
      p.inited, q.inited,
      not(p.phase.in(Set("wait_resp", "wait_busy", "wait_data"))),
      q.phase == "wait_resp",
      q.busWidth == p.busWidth, q.clockSet == p.clockSet,
    },
    // resp phase -> busy | data | done | err
    all {
      p.inited, q.inited, p.phase == "wait_resp",
      q.phase.in(Set("wait_busy", "wait_data", "done", "err")),
      q.hasData == p.hasData,
      (q.phase == "wait_data") implies p.hasData,
      q.busWidth == p.busWidth, q.clockSet == p.clockSet,
    },
    // R1b busy phase -> done | err
    all {
      p.inited, q.inited, p.phase == "wait_busy",
      q.phase.in(Set("done", "err", "aborted")),
      q.hasData == p.hasData,
      q.busWidth == p.busWidth, q.clockSet == p.clockSet,
    },
    // data phase -> done | err | aborted
    all {
      p.inited, q.inited, p.phase == "wait_data",
      q.phase.in(Set("done", "err", "aborted")),
      q.hasData == p.hasData,
      q.busWidth == p.busWidth, q.clockSet == p.clockSet,
    },
  }
}

module sdio_contract_core {
  import sdio_abstract_types.*

  const P_REENTER_REJECT: bool
  const P_RESP_ERR_TERMINATES: bool
  const P_R1B_WAIT_BUSY: bool
  const P_STOP_ABORT_DATA: bool
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var inited: bool
  var busWidth: int        // 1 | 4 | 8
  var clockSet: bool
  var isDdr: bool

  var phase: str           // "idle" | "wait_resp" | "wait_busy" | "wait_data" | "done" | "err" | "aborted"
  var reqKind: str         // "none" | "no_resp" | "resp_only" | "r1b" | "data_read" | "data_write"
  var respReceived: bool
  var bufOwned: bool
  var inCallback: bool

  var irqResp: bool
  var irqData: bool
  var irqAbort: bool
  var lastEv: str          // "none" | "resp_done" | "data_done" | "data_abort"
  var lastReqSts: str      // "done" | "err_resp_none" | "err_resp_crc" | "err_data_crc" | "data_busy" | "busy"

  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int

  var lastReject: bool
  var lastCbResubmit: bool
  var paramViolation: bool
  var bufViolation: bool
  var orderViolation: bool
  var irqViolation: bool
  var staleViolation: bool
  var stepRefines: bool

  pure def isActivePhase(ph: str): bool =
    ph.in(Set("wait_resp", "wait_busy", "wait_data"))

  pure def hasDataKind(k: str): bool =
    k.in(Set("data_read", "data_write"))

  pure def mkAbs(ini: bool, ph: str, rk: str, bw: int, clk: bool): AbsSdioState = {
    inited: ini,
    phase: ph,
    hasData: hasDataKind(rk),
    busWidth: bw,
    clockSet: clk,
  }

  def absView: AbsSdioState = mkAbs(inited, phase, reqKind, busWidth, clockSet)

  action init = all {
    inited' = false,
    busWidth' = 1,
    clockSet' = false,
    isDdr' = false,
    phase' = "idle",
    reqKind' = "none",
    respReceived' = false,
    bufOwned' = false,
    inCallback' = false,
    irqResp' = false,
    irqData' = false,
    irqAbort' = false,
    lastEv' = "none",
    lastReqSts' = "done",
    reqEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    paramViolation' = false,
    bufViolation' = false,
    orderViolation' = false,
    irqViolation' = false,
    staleViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    val nextAbs = mkAbs(true, "idle", "none", 1, false)
    all {
      not(inited),
      not(inCallback),
      inited' = true,
      busWidth' = 1, clockSet' = false, isDdr' = false,
      phase' = "idle", reqKind' = "none", respReceived' = false, bufOwned' = false,
      inCallback' = false,
      irqResp' = false, irqData' = false, irqAbort' = false,
      lastEv' = "none", lastReqSts' = "done",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = irqViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs(false, "idle", "none", 1, false)
    all {
      inited, not(isActivePhase(phase)), not(inCallback),
      inited' = false,
      busWidth' = 1, clockSet' = false, isDdr' = false,
      phase' = "idle", reqKind' = "none", respReceived' = false, bufOwned' = false,
      inCallback' = false,
      irqResp' = false, irqData' = false, irqAbort' = false,
      lastEv' = "none", lastReqSts' = "done",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = irqViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  action actConfigBus = {
    nondet bw = oneOf(Set(0, 1, 2, 4, 8, 16))
    nondet clkHz = oneOf(Set(0, 1, 2))
    nondet nullCfg = oneOf(Set(false, true))
    nondet ddr = oneOf(Set(false, true))
    val cfgOk = bw.in(Set(1, 4, 8)) and clkHz > 0 and not(nullCfg)
    val acceptBad = (not(cfgOk) and MUT_ID == 6)
    val nextBw = if (cfgOk) bw else busWidth
    val nextClk = if (cfgOk) true else clockSet
    val nextDdr = if (cfgOk) ddr else isDdr
    val nextAbs = mkAbs(inited, phase, reqKind, nextBw, nextClk)
    all {
      inited, not(isActivePhase(phase)), not(inCallback),
      inited' = inited,
      busWidth' = nextBw, clockSet' = nextClk, isDdr' = nextDdr,
      phase' = phase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = bufOwned,
      inCallback' = false,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = lastEv, lastReqSts' = lastReqSts,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = (not(cfgOk) and not(acceptBad)), lastCbResubmit' = false,
      paramViolation' = (paramViolation or acceptBad), bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = irqViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  action actIrqToggle = {
    nondet bit = oneOf(Set(0, 1, 2))
    all {
      inited,
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = phase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = bufOwned,
      inCallback' = inCallback,
      irqResp' = if (bit == 0) not(irqResp) else irqResp,
      irqData' = if (bit == 1) not(irqData) else irqData,
      irqAbort' = if (bit == 2) not(irqAbort) else irqAbort,
      lastEv' = lastEv, lastReqSts' = lastReqSts,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = irqViolation,
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actIrqInvalidMask = {
    val acceptBad = (MUT_ID == 7)
    all {
      inited,
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = phase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = bufOwned,
      inCallback' = inCallback,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = lastEv, lastReqSts' = lastReqSts,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(acceptBad), lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = (irqViolation or acceptBad),
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actIrqClear = all {
    inited,
    inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
    phase' = phase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = bufOwned,
    inCallback' = inCallback,
    irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
    lastEv' = if (inCallback) lastEv else "none",
    lastReqSts' = lastReqSts,
    reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbResubmit' = false,
    paramViolation' = paramViolation, bufViolation' = bufViolation,
    orderViolation' = orderViolation, irqViolation' = irqViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actHostRequest = {
    nondet rk = oneOf(Set("no_resp", "resp_only", "r1b", "data_read", "data_write"))
    nondet dataAligned = oneOf(Set(false, true))
    nondet blkSize = oneOf(Set(0, 1))
    val allowUninit = (MUT_ID == 1)
    val isData = hasDataKind(rk)
    val paramOk = (not(isData) or (dataAligned and blkSize > 0))
    val implParamAccept = if (MUT_ID == 4) true else paramOk
    val busy = isActivePhase(phase)
    val accept = implParamAccept and (not(busy) or not(P_REENTER_REJECT))
    val badParam = accept and not(paramOk)
    val badReenter = accept and busy
    val nextPhase = if (accept) "wait_resp" else phase
    val nextKind = if (accept) rk else reqKind
    val nextAbs = mkAbs(inited, nextPhase, nextKind, busWidth, clockSet)
    all {
      if (allowUninit) true else inited,
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = nextPhase,
      reqKind' = nextKind,
      respReceived' = if (accept) false else respReceived,
      bufOwned' = if (accept) isData else bufOwned,
      inCallback' = false,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = if (accept) "none" else lastEv,
      lastReqSts' = if (accept) "busy" else lastReqSts,
      reqEpoch' = if (accept) nextEp(reqEpoch) else reqEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(accept),
      lastCbResubmit' = (accept and inCallback),
      paramViolation' = (paramViolation or badParam),
      bufViolation' = (bufViolation or badReenter),
      orderViolation' = orderViolation,
      irqViolation' = irqViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  // Command / response phase completion (ok or error)
  action actRespPhase = {
    nondet errKind = oneOf(Set("none", "err_resp_none", "err_resp_crc"))
    val isErr = (errKind != "none") and (reqKind != "no_resp")
    val isData = hasDataKind(reqKind)
    val isR1b = (reqKind == "r1b")
    val nextPhase =
      if (isErr) (if (isData and not(P_RESP_ERR_TERMINATES)) "wait_data" else "err")
      else if (isData) "wait_data"
      else if (isR1b and P_R1B_WAIT_BUSY) "wait_busy"
      else "done"
    val nextBufOwned =
      if (nextPhase == "wait_data") bufOwned else false
    val wantRespCb = not(isR1b and P_R1B_WAIT_BUSY and not(isErr))
    val deliverRespCb = wantRespCb and (if (MUT_ID == 5) true else irqResp)
    val badIrq = deliverRespCb and not(irqResp)
    val nextAbs = mkAbs(inited, nextPhase, reqKind, busWidth, clockSet)
    all {
      inited, phase == "wait_resp", not(inCallback),
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = nextPhase,
      reqKind' = reqKind,
      respReceived' = not(isErr),
      bufOwned' = nextBufOwned,
      inCallback' = deliverRespCb,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = if (deliverRespCb) "resp_done" else lastEv,
      lastReqSts' = if (isErr) errKind else if (isR1b and not(P_R1B_WAIT_BUSY)) "data_busy" else "done",
      reqEpoch' = reqEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = (orderViolation or (isErr and isData and not(P_RESP_ERR_TERMINATES))),
      irqViolation' = (irqViolation or badIrq),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  // R1b card busy clears (when P_R1B_WAIT_BUSY == true)
  action actR1bBusyDone = {
    val deliverRespCb = if (MUT_ID == 5) true else irqResp
    val badIrq = deliverRespCb and not(irqResp)
    val nextAbs = mkAbs(inited, "done", reqKind, busWidth, clockSet)
    all {
      inited, phase == "wait_busy", not(inCallback),
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = "done",
      reqKind' = reqKind,
      respReceived' = true,
      bufOwned' = false,
      inCallback' = deliverRespCb,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = if (deliverRespCb) "resp_done" else lastEv,
      lastReqSts' = "done",
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = (irqViolation or badIrq),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  // Data phase completion (ok or data CRC error)
  action actDataPhase = {
    nondet dataErr = oneOf(Set(false, true))
    val allowEarlyData = (MUT_ID == 2)
    val badOrder = not(respReceived)
    val nextPhase = if (dataErr) "err" else "done"
    val nextBufOwned = if (MUT_ID == 3) bufOwned else false
    val deliverDataCb = if (MUT_ID == 5) true else irqData
    val badIrq = deliverDataCb and not(irqData)
    val nextAbs = mkAbs(inited, nextPhase, reqKind, busWidth, clockSet)
    all {
      inited, not(inCallback),
      if (allowEarlyData) (phase.in(Set("wait_resp", "wait_data")) and hasDataKind(reqKind))
      else phase == "wait_data",
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = nextPhase,
      reqKind' = reqKind,
      respReceived' = respReceived,
      bufOwned' = nextBufOwned,
      inCallback' = deliverDataCb,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = if (deliverDataCb) "data_done" else lastEv,
      lastReqSts' = if (dataErr) "err_data_crc" else "done",
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = (orderViolation or badOrder),
      irqViolation' = (irqViolation or badIrq),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  // Host transact stop (CMD12 / abort active data or R1b busy)
  action actTransactStop = {
    val canStop = phase.in(Set("wait_data", "wait_busy"))
    val releaseBuf = P_STOP_ABORT_DATA
    val nextPhase = if (releaseBuf) "aborted" else phase
    val nextBufOwned = if (releaseBuf) false else bufOwned
    val leaveStale = releaseBuf and not(P_EPOCH_GUARD)
    val deliverAbortCb = releaseBuf and (if (MUT_ID == 5) true else irqAbort)
    val badIrq = deliverAbortCb and not(irqAbort)
    val nextAbs = mkAbs(inited, nextPhase, reqKind, busWidth, clockSet)
    all {
      inited, canStop, not(inCallback),
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = nextPhase,
      reqKind' = reqKind,
      respReceived' = respReceived,
      bufOwned' = nextBufOwned,
      inCallback' = deliverAbortCb,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = if (deliverAbortCb) "data_abort" else lastEv,
      lastReqSts' = "done",
      reqEpoch' = reqEpoch,
      stalePending' = if (leaveStale) true else stalePending,
      staleEpoch' = if (leaveStale) reqEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation,
      bufViolation' = (bufViolation or not(releaseBuf)),
      orderViolation' = orderViolation, irqViolation' = (irqViolation or badIrq),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  action actCallbackExit = all {
    inCallback,
    inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
    phase' = phase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = bufOwned,
    inCallback' = false,
    irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
    lastEv' = lastEv, lastReqSts' = lastReqSts,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    paramViolation' = paramViolation, bufViolation' = bufViolation,
    orderViolation' = orderViolation, irqViolation' = irqViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actLateEvent = {
    val wrongTerm = not(P_EPOCH_GUARD) and isActivePhase(phase) and (staleEpoch != reqEpoch)
    val nextPhase = if (wrongTerm) "done" else phase
    val nextBufOwned = if (wrongTerm) false else bufOwned
    val nextAbs = mkAbs(inited, nextPhase, reqKind, busWidth, clockSet)
    all {
      stalePending, inited, not(inCallback),
      inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
      phase' = nextPhase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = nextBufOwned,
      inCallback' = false,
      irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
      lastEv' = lastEv, lastReqSts' = lastReqSts,
      reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      paramViolation' = paramViolation, bufViolation' = bufViolation,
      orderViolation' = orderViolation, irqViolation' = irqViolation,
      staleViolation' = (staleViolation or wrongTerm),
      stepRefines' = (stepRefines and absSdioStepValid(absView, nextAbs)),
    }
  }

  action step = any {
    actInit,
    actFini,
    actConfigBus,
    actIrqToggle,
    actIrqInvalidMask,
    actIrqClear,
    actHostRequest,
    actRespPhase,
    actR1bBusyDone,
    actDataPhase,
    actTransactStop,
    actCallbackExit,
    actLateEvent,
  }

  // ===== Invariants =====
  invariant invTypeOk = all {
    inited.in(Set(false, true)),
    busWidth.in(Set(1, 4, 8)),
    clockSet.in(Set(false, true)),
    isDdr.in(Set(false, true)),
    phase.in(Set("idle", "wait_resp", "wait_busy", "wait_data", "done", "err", "aborted")),
    reqKind.in(Set("none", "no_resp", "resp_only", "r1b", "data_read", "data_write")),
    respReceived.in(Set(false, true)),
    bufOwned.in(Set(false, true)),
    inCallback.in(Set(false, true)),
    irqResp.in(Set(false, true)),
    irqData.in(Set(false, true)),
    irqAbort.in(Set(false, true)),
    lastEv.in(Set("none", "resp_done", "data_done", "data_abort")),
    lastReqSts.in(Set("done", "err_resp_none", "err_resp_crc", "err_data_crc", "data_busy", "busy")),
    reqEpoch.in(0.to(2)),
    stalePending.in(Set(false, true)),
    staleEpoch.in(0.to(2)),
    lastReject.in(Set(false, true)),
    lastCbResubmit.in(Set(false, true)),
    paramViolation.in(Set(false, true)),
    bufViolation.in(Set(false, true)),
    orderViolation.in(Set(false, true)),
    irqViolation.in(Set(false, true)),
    staleViolation.in(Set(false, true)),
    stepRefines.in(Set(false, true)),
  }

  invariant invLifecycle = all {
    not(inited) implies (phase == "idle" and reqKind == "none" and not(bufOwned) and not(inCallback)),
    inCallback implies (inited and lastEv != "none"),
  }

  invariant invParamPrecond = not(paramViolation)

  invariant invBufferOwnership = all {
    not(bufViolation),
    bufOwned == (hasDataKind(reqKind) and phase.in(Set("wait_resp", "wait_data"))),
  }

  invariant invTwoPhaseOrder = all {
    not(orderViolation),
    phase == "wait_data" implies (hasDataKind(reqKind) and respReceived),
    phase == "wait_busy" implies (reqKind == "r1b" and respReceived and P_R1B_WAIT_BUSY),
  }

  invariant invIrqSafety = not(irqViolation)

  invariant invNoStaleTermination = not(staleViolation)

  invariant invRefinement = all {
    absSdioValid(absView),
    stepRefines,
  }

  invariant invStructural = all {
    (phase == "idle") iff (reqKind == "none"),
    phase == "idle" implies (not(respReceived) and reqEpoch == 0),
    phase != "idle" implies reqEpoch.in(Set(1, 2)),
    phase == "wait_resp" implies not(respReceived),
    not(inited) implies (
      busWidth == 1 and not(clockSet) and not(isDdr) and
      not(irqResp) and not(irqData) and not(irqAbort) and
      lastEv == "none" and lastReqSts == "done" and
      reqEpoch == 0 and not(stalePending) and staleEpoch == 0 and
      not(lastReject) and not(lastCbResubmit)
    ),
    not(stalePending) implies staleEpoch == 0,
    stalePending implies (staleEpoch.in(Set(1, 2)) and not(P_EPOCH_GUARD)),
  }

  invariant invContract = all {
    invTypeOk,
    invLifecycle,
    invParamPrecond,
    invBufferOwnership,
    invTwoPhaseOrder,
    invIrqSafety,
    invNoStaleTermination,
    invRefinement,
  }

  invariant invInductive = all {
    invContract,
    invStructural,
  }

  // ===== Witnesses =====
  invariant noWitCmdDone = not(phase == "done" and reqKind == "resp_only")
  invariant noWitR1bDone = not(phase == "done" and reqKind == "r1b")
  invariant noWitDataDone = not(phase == "done" and hasDataKind(reqKind))
  invariant noWitRespErr = not(phase == "err" and lastReqSts == "err_resp_none")
  invariant noWitDataAbort = not(phase == "aborted")
  invariant noWitBusyReject = not(lastReject and isActivePhase(phase))
  invariant noWitNegReject = not(lastReject and not(isActivePhase(phase)))
  invariant noWitCbResubmit = not(lastCbResubmit)

  // ===== Liveness =====
  temporal propSdioReqTerminates =
    weakFair(actRespPhase, (phase, respReceived))
    and weakFair(actR1bBusyDone, (phase))
    and weakFair(actDataPhase, (phase))
    and weakFair(actCallbackExit, (inCallback))
    implies always(isActivePhase(phase) implies eventually(not(isActivePhase(phase))))
}

module sdio_contract {
  import sdio_contract_core(
    P_REENTER_REJECT = true,
    P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true,
    P_STOP_ABORT_DATA = true,
    P_EPOCH_GUARD = true,
    MUT_ID = 0
  ).*
}

// S2 alternative: R1b delivers RESP_DONE while card still DATA_BUSY (self-consistent; maintainer decision)
module sdio_opt_r1b_early_resp {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = false, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// S2 flaw: response error still proceeds to data phase -> fails invTwoPhaseOrder
module sdio_opt_resp_err_continues {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = false,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// S4 flaw: reentrant host_request overwrites active request -> fails invBufferOwnership
module sdio_opt_reenter_overwrite {
  import sdio_contract_core(
    P_REENTER_REJECT = false, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// S5 flaw: host_transact_stop does not release data buffer -> fails invBufferOwnership
module sdio_opt_stop_leak_buf {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// No epoch guard: stale IRQ after abort terminates newer request -> fails invNoStaleTermination
module sdio_opt_no_epoch_guard {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

// ===== Mutations (>= 2 required, 4 provided) =====
module sdio_mut1_req_uninit {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module sdio_mut2_data_before_resp {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module sdio_mut3_leak_buf {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module sdio_mut4_unaligned_data {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module sdio_mut5_masked_irq_deliver {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

module sdio_mut6_invalid_bus_cfg {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}

module sdio_mut7_reserved_irq_mask {
  import sdio_contract_core(
    P_REENTER_REJECT = true, P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true, P_STOP_ABORT_DATA = true, P_EPOCH_GUARD = true, MUT_ID = 7
  ).*
}
