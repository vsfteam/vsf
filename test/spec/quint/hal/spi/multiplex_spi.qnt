// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mux_spi_fixed", "main": "multiplex_spi_fixed", "expect": "pass", "invariants": ["invAllFixed"], "temporal": "propMspiFinishes", "source": "verification_records.md 记录 1 / HAL spec"}, {"id": "hal_mux_spi_fixed_softcs", "main": "multiplex_spi_fixed_softcs", "expect": "pass", "invariants": ["invAllFixed"], "source": "verification_records.md 记录 1 / HAL spec"}, {"id": "hal_mux_spi_current_autocs", "main": "multiplex_spi_current_autocs", "expect": "violation", "invariants": ["invAllFixed"], "source": "verification_records.md 记录 1"}, {"id": "hal_mux_spi_current_softcs", "main": "multiplex_spi_current_softcs", "expect": "violation", "invariants": ["invAllFixed"], "source": "verification_records.md 记录 1"}, {"id": "hal_mux_spi_bug_autocs_repeat", "main": "multiplex_spi_bug_autocs_repeat", "expect": "violation", "invariants": ["invCsOwnerSafe"], "source": "HAL spec multiplex_spi"}, {"id": "hal_mux_spi_bug_reconf_irq", "main": "multiplex_spi_bug_reconf_irq", "expect": "violation", "invariants": ["invNoDeadlock"], "source": "HAL spec multiplex_spi"}, {"id": "hal_mux_spi_bug_softcs_mask", "main": "multiplex_spi_bug_softcs_mask", "expect": "violation", "invariants": ["invCsOwnerSafe"], "source": "HAL spec multiplex_spi"}, {"id": "hal_mux_spi_bug_stale_cpl", "main": "multiplex_spi_bug_stale_cpl", "expect": "violation", "invariants": ["invNoStaleCpl"], "source": "HAL spec multiplex_spi"}]}
module multiplex_spi_core {
  import spi_abstract_bus_types.* from "./spi_abstract_bus"

  const MODE: str
  const SOFT_CS: bool
  const BUG: str

  var lowPc: str
  var highPc: str
  var isrPc: str
  var isrTarget: int

  var irq0: bool
  var irq1: bool
  var cs0: bool
  var cs1: bool
  var csMask0: bool
  var csMask1: bool
  var cfgHolder: int
  var rState0: str
  var rState1: str
  var reqCnt0: int
  var reqCnt1: int
  var epoch0: int
  var epoch1: int

  var qHead: int
  var qTail: int
  var hwIrqCpl: bool
  var hwReqActive: bool
  var hwStalled: bool
  var staleCplTarget: int

  var irqDisableBrokeOther: bool
  var nonHolderCsHijack: bool
  var cancelQueuedNoop: bool
  var reqFieldCorrupt: bool
  var autoCsMissed: bool
  var staleCplCorrupt: bool
  var refineOk: bool

  var witCpl: bool
  var witQueued: bool
  var witCancel: bool
  var witCbResub: bool
  var witDualPrioPreempt: bool

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1
  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  pure def mkVAbs(rs: str, cs: bool, cnt: int): AbsSpiState = {
    enabled: true,
    csActive: cs,
    reqActive: rs.in(Set("queued", "running")),
    reqCount: cnt,
    transferred: if (rs == "done_cpl") cnt else 0,
    txFifo: 0,
    rxFifo: 0,
  }

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle", isrTarget' = -1,
    irq0' = true, irq1' = true, cs0' = false, cs1' = false,
    csMask0' = not(SOFT_CS), csMask1' = false, cfgHolder' = 0,
    rState0' = "idle", rState1' = "idle",
    reqCnt0' = 0, reqCnt1' = 0, epoch0' = 0, epoch1' = 0,
    qHead' = -1, qTail' = -1,
    hwIrqCpl' = true, hwReqActive' = false, hwStalled' = false,
    staleCplTarget' = -1,
    irqDisableBrokeOther' = false, nonHolderCsHijack' = false,
    cancelQueuedNoop' = false, reqFieldCorrupt' = false,
    autoCsMissed' = false, staleCplCorrupt' = false, refineOk' = true,
    witCpl' = false, witQueued' = false, witCancel' = false,
    witCbResub' = false, witDualPrioPreempt' = false,
  }

  action lowReqP1 = {
    val corrupt = (MODE == "current") and rState0.in(Set("queued", "running"))
    all {
      canLowRun, lowPc == "idle",
      if (MODE == "fixed") (not(rState0.in(Set("queued", "running")))) else true,
      lowPc' = "req_p2", highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1, cs0' = cs0, cs1' = cs1,
      csMask0' = csMask0, csMask1' = csMask1, cfgHolder' = cfgHolder,
      rState0' = rState0, rState1' = rState1,
      reqCnt0' = if (MODE == "current") 1 else reqCnt0, reqCnt1' = reqCnt1,
      epoch0' = epoch0, epoch1' = epoch1,
      qHead' = qHead, qTail' = qTail,
      hwIrqCpl' = hwIrqCpl, hwReqActive' = hwReqActive, hwStalled' = hwStalled,
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop,
      reqFieldCorrupt' = (reqFieldCorrupt or corrupt),
      autoCsMissed' = autoCsMissed, staleCplCorrupt' = staleCplCorrupt,
      refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action lowReqP2Protect = {
    val reject = rState0.in(Set("queued", "running"))
    val isHead = not(reject) and (qHead == -1 or qHead == 0)
    val enqTail = not(reject) and qHead == 1 and qTail == -1
    val needReconf = isHead and (cfgHolder != 0)
    val csMaskBefore = if (SOFT_CS and not(reject) and not(cs0)) true
                       else if (not(SOFT_CS) and needReconf) true
                       else csMask0
    val missAuto = isHead and not(SOFT_CS) and (BUG == "autocs_repeat") and not(csMaskBefore)
    val nextHead = if (isHead) 0 else qHead
    val nextTail = if (enqTail) 0 else qTail
    val nextRs0 = if (isHead) "running" else if (enqTail) "queued" else rState0
    val nextCs0 = if (isHead) (not(missAuto)) else cs0
    val nextCsMask0 = if (isHead) false else if (enqTail and SOFT_CS) true else csMask0
    val nextHwIrq = if (needReconf and BUG == "reconf_irq") false
                    else if (MODE == "fixed") true
                    else hwIrqCpl
    val stall = isHead and not(nextHwIrq)
    val prevA0 = mkVAbs(rState0, cs0, reqCnt0)
    val nextA0 = mkVAbs(nextRs0, nextCs0, if (not(reject)) 1 else reqCnt0)
    all {
      canLowRun, lowPc == "req_p2",
      lowPc' = "idle", highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1, cs0' = nextCs0, cs1' = cs1,
      csMask0' = nextCsMask0, csMask1' = csMask1,
      cfgHolder' = if (isHead) 0 else cfgHolder,
      rState0' = nextRs0, rState1' = rState1,
      reqCnt0' = if (not(reject)) 1 else reqCnt0, reqCnt1' = reqCnt1,
      epoch0' = if (not(reject)) nextEp(epoch0) else epoch0, epoch1' = epoch1,
      qHead' = nextHead, qTail' = nextTail,
      hwIrqCpl' = nextHwIrq,
      hwReqActive' = if (isHead) true else hwReqActive,
      hwStalled' = (hwStalled or stall),
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop, reqFieldCorrupt' = reqFieldCorrupt,
      autoCsMissed' = (autoCsMissed or missAuto), staleCplCorrupt' = staleCplCorrupt,
      refineOk' = (refineOk and absSpiStepValid(prevA0, nextA0)),
      witCpl' = witCpl, witQueued' = (witQueued or enqTail), witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action highReqP1 = {
    val corrupt = (MODE == "current") and rState1.in(Set("queued", "running"))
    all {
      canHighRun, highPc == "idle",
      if (MODE == "fixed") (not(rState1.in(Set("queued", "running")))) else true,
      lowPc' = lowPc, highPc' = "req_p2", isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1, cs0' = cs0, cs1' = cs1,
      csMask0' = csMask0, csMask1' = csMask1, cfgHolder' = cfgHolder,
      rState0' = rState0, rState1' = rState1,
      reqCnt0' = reqCnt0, reqCnt1' = if (MODE == "current") 1 else reqCnt1,
      epoch0' = epoch0, epoch1' = epoch1,
      qHead' = qHead, qTail' = qTail,
      hwIrqCpl' = hwIrqCpl, hwReqActive' = hwReqActive, hwStalled' = hwStalled,
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop,
      reqFieldCorrupt' = (reqFieldCorrupt or corrupt),
      autoCsMissed' = autoCsMissed, staleCplCorrupt' = staleCplCorrupt,
      refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = witCbResub,
      witDualPrioPreempt' = (witDualPrioPreempt or lowPc != "idle"),
    }
  }

  action highReqP2Protect = {
    val reject = rState1.in(Set("queued", "running"))
    val isHead = not(reject) and (qHead == -1 or qHead == 1)
    val enqTail = not(reject) and qHead == 0 and qTail == -1
    val needReconf = isHead and (cfgHolder != 1)
    val csMaskBefore = if (SOFT_CS and not(reject) and not(cs1)) true
                       else if (not(SOFT_CS) and needReconf) true
                       else csMask1
    val missAuto = isHead and not(SOFT_CS) and (BUG == "autocs_repeat") and not(csMaskBefore)
    val nextHead = if (isHead) 1 else qHead
    val nextTail = if (enqTail) 1 else qTail
    val nextRs1 = if (isHead) "running" else if (enqTail) "queued" else rState1
    val nextCs1 = if (isHead) (not(missAuto)) else cs1
    val nextCsMask1 = if (isHead) false else if (enqTail and SOFT_CS) true else csMask1
    val nextHwIrq = if (needReconf and BUG == "reconf_irq") false
                    else if (MODE == "fixed") true
                    else hwIrqCpl
    val stall = isHead and not(nextHwIrq)
    val prevA1 = mkVAbs(rState1, cs1, reqCnt1)
    val nextA1 = mkVAbs(nextRs1, nextCs1, if (not(reject)) 1 else reqCnt1)
    all {
      canHighRun, highPc == "req_p2",
      lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1, cs0' = cs0, cs1' = nextCs1,
      csMask0' = csMask0, csMask1' = nextCsMask1,
      cfgHolder' = if (isHead) 1 else cfgHolder,
      rState0' = rState0, rState1' = nextRs1,
      reqCnt0' = reqCnt0, reqCnt1' = if (not(reject)) 1 else reqCnt1,
      epoch0' = epoch0, epoch1' = if (not(reject)) nextEp(epoch1) else epoch1,
      qHead' = nextHead, qTail' = nextTail,
      hwIrqCpl' = nextHwIrq,
      hwReqActive' = if (isHead) true else hwReqActive,
      hwStalled' = (hwStalled or stall),
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop, reqFieldCorrupt' = reqFieldCorrupt,
      autoCsMissed' = (autoCsMissed or missAuto), staleCplCorrupt' = staleCplCorrupt,
      refineOk' = (refineOk and absSpiStepValid(prevA1, nextA1)),
      witCpl' = witCpl, witQueued' = (witQueued or enqTail), witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action actIrqDisable(id: int): bool = {
    val otherNeeds = if (id == 0) irq1 else irq0
    val nextHwIrq = if (MODE == "current") false else hwIrqCpl
    val broke = (MODE == "current") and (otherNeeds or hwReqActive)
    all {
      if (id == 0) (canLowRun and lowPc == "idle" and irq0) else (canHighRun and highPc == "idle" and irq1),
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = if (id == 0) false else irq0,
      irq1' = if (id == 1) false else irq1,
      cs0' = cs0, cs1' = cs1, csMask0' = csMask0, csMask1' = csMask1, cfgHolder' = cfgHolder,
      rState0' = rState0, rState1' = rState1,
      reqCnt0' = reqCnt0, reqCnt1' = reqCnt1, epoch0' = epoch0, epoch1' = epoch1,
      qHead' = qHead, qTail' = qTail,
      hwIrqCpl' = nextHwIrq, hwReqActive' = hwReqActive,
      hwStalled' = (hwStalled or (hwReqActive and not(nextHwIrq))),
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = (irqDisableBrokeOther or broke),
      nonHolderCsHijack' = nonHolderCsHijack, cancelQueuedNoop' = cancelQueuedNoop,
      reqFieldCorrupt' = reqFieldCorrupt, autoCsMissed' = autoCsMissed,
      staleCplCorrupt' = staleCplCorrupt, refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action actCsInactive(id: int): bool = {
    val isHead = (qHead == id)
    val hijack = (MODE == "current") and not(isHead) and qHead != -1
    val wipeWaiterMask = (BUG == "softcs_mask") and not(isHead) and qTail == id
    val doDeq = if (MODE == "fixed") (isHead and not(hwReqActive)) else true
    val nextHead = if (doDeq) qTail else qHead
    val nextTail = if (doDeq) -1 else qTail
    val startNext = doDeq and qTail != -1
    val nextMask = if (startNext) (if (nextHead == 0) csMask0 else csMask1) else true
    val softCsLost = startNext and not(nextMask)
    val needReconf = startNext and (cfgHolder != nextHead)
    val nextHwIrq = if (needReconf and BUG == "reconf_irq") false
                    else if (startNext and MODE == "fixed") true
                    else hwIrqCpl
    all {
      SOFT_CS,
      if (id == 0) (canLowRun and lowPc == "idle") else (canHighRun and highPc == "idle"),
      if (MODE == "fixed" and BUG != "softcs_mask") (isHead and not(hwReqActive)) else (qHead != -1),
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1,
      cs0' = if (doDeq and id == 0) false else if (startNext and nextHead == 0) nextMask else cs0,
      cs1' = if (doDeq and id == 1) false else if (startNext and nextHead == 1) nextMask else cs1,
      csMask0' = if (wipeWaiterMask and id == 0) false else if (doDeq and id == 0) false else if (startNext and nextHead == 0) false else csMask0,
      csMask1' = if (wipeWaiterMask and id == 1) false else if (doDeq and id == 1) false else if (startNext and nextHead == 1) false else csMask1,
      cfgHolder' = if (startNext) nextHead else cfgHolder,
      rState0' = if (startNext and nextHead == 0) "running" else rState0,
      rState1' = if (startNext and nextHead == 1) "running" else rState1,
      reqCnt0' = reqCnt0, reqCnt1' = reqCnt1, epoch0' = epoch0, epoch1' = epoch1,
      qHead' = nextHead, qTail' = nextTail,
      hwIrqCpl' = nextHwIrq,
      hwReqActive' = if (startNext) true else hwReqActive,
      hwStalled' = (hwStalled or (startNext and not(nextHwIrq))),
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther,
      nonHolderCsHijack' = (nonHolderCsHijack or hijack or softCsLost),
      cancelQueuedNoop' = cancelQueuedNoop, reqFieldCorrupt' = reqFieldCorrupt,
      autoCsMissed' = autoCsMissed, staleCplCorrupt' = staleCplCorrupt,
      refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action actCancel(id: int): bool = {
    val isQueued = (qTail == id)
    val isHead = (qHead == id)
    val noopBug = (MODE == "current") and (isQueued or isHead)
    val nextHead = if (MODE == "fixed" and isHead) qTail else qHead
    val nextTail = if (MODE == "fixed" and (isQueued or isHead)) -1 else qTail
    val startNext = (MODE == "fixed") and isHead and qTail != -1
    val needReconf = startNext and (cfgHolder != nextHead)
    val nextRs0 = if (MODE == "fixed" and id == 0) "idle" else if (startNext and nextHead == 0) "running" else rState0
    val nextRs1 = if (MODE == "fixed" and id == 1) "idle" else if (startNext and nextHead == 1) "running" else rState1
    val nextMask = if (startNext) (if (nextHead == 0) csMask0 else csMask1) else true
    val nextCs0 = if (MODE == "fixed" and id == 0) false else if (startNext and nextHead == 0) (if (SOFT_CS) nextMask else true) else cs0
    val nextCs1 = if (MODE == "fixed" and id == 1) false else if (startNext and nextHead == 1) (if (SOFT_CS) nextMask else true) else cs1
    val nextHwIrq = if (needReconf and BUG == "reconf_irq") false
                    else if (startNext and MODE == "fixed") true
                    else hwIrqCpl
    all {
      if (id == 0) (canLowRun and lowPc == "idle" and rState0.in(Set("queued", "running")))
      else (canHighRun and highPc == "idle" and rState1.in(Set("queued", "running"))),
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1, cs0' = nextCs0, cs1' = nextCs1,
      csMask0' = if (MODE == "fixed" and id == 0) false else if (startNext and nextHead == 0) false else csMask0,
      csMask1' = if (MODE == "fixed" and id == 1) false else if (startNext and nextHead == 1) false else csMask1,
      cfgHolder' = if (startNext) nextHead else cfgHolder,
      rState0' = nextRs0, rState1' = nextRs1,
      reqCnt0' = reqCnt0, reqCnt1' = reqCnt1, epoch0' = epoch0, epoch1' = epoch1,
      qHead' = nextHead, qTail' = nextTail,
      hwIrqCpl' = nextHwIrq,
      hwReqActive' = if (MODE == "fixed" and isHead) startNext else hwReqActive,
      hwStalled' = (hwStalled or (MODE == "current" and isHead) or (startNext and not(nextHwIrq))),
      staleCplTarget' = if (MODE == "fixed" and isHead) id else staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther,
      nonHolderCsHijack' = (nonHolderCsHijack or (startNext and SOFT_CS and not(nextMask))),
      cancelQueuedNoop' = (cancelQueuedNoop or noopBug),
      reqFieldCorrupt' = reqFieldCorrupt, autoCsMissed' = autoCsMissed,
      staleCplCorrupt' = staleCplCorrupt, refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = true,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action actStaleCpl = {
    val staleStillForeign = (staleCplTarget != qHead) or not(hwReqActive)
    val badStale = (BUG == "stale_cpl") and staleStillForeign
    all {
      isrPc == "idle",
      staleCplTarget.in(Set(0, 1)),
      staleStillForeign,
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget,
      irq0' = irq0, irq1' = irq1, cs0' = cs0, cs1' = cs1,
      csMask0' = csMask0, csMask1' = csMask1, cfgHolder' = cfgHolder,
      rState0' = rState0, rState1' = rState1,
      reqCnt0' = reqCnt0, reqCnt1' = reqCnt1, epoch0' = epoch0, epoch1' = epoch1,
      qHead' = qHead, qTail' = qTail,
      hwIrqCpl' = hwIrqCpl, hwReqActive' = hwReqActive, hwStalled' = hwStalled,
      staleCplTarget' = -1,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop, reqFieldCorrupt' = reqFieldCorrupt,
      autoCsMissed' = autoCsMissed,
      staleCplCorrupt' = (staleCplCorrupt or badStale),
      refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action isrCplP1 = {
    val tgt = qHead
    val autoAdv = not(SOFT_CS)
    val nextHead = if (autoAdv) qTail else qHead
    val nextTail = if (autoAdv) -1 else qTail
    val startNext = autoAdv and qTail != -1
    val needReconf = startNext and (cfgHolder != nextHead)
    val nextRs0 = if (tgt == 0) "done_cpl" else if (startNext and nextHead == 0) "running" else rState0
    val nextRs1 = if (tgt == 1) "done_cpl" else if (startNext and nextHead == 1) "running" else rState1
    val nextCs0 = if (tgt == 0 and autoAdv) false else if (startNext and nextHead == 0) true else cs0
    val nextCs1 = if (tgt == 1 and autoAdv) false else if (startNext and nextHead == 1) true else cs1
    val nextHwIrq = if (needReconf and BUG == "reconf_irq") false
                    else if (startNext and MODE == "fixed") true
                    else hwIrqCpl
    all {
      isrPc == "idle", hwReqActive, hwIrqCpl, qHead.in(Set(0, 1)),
      lowPc' = lowPc, highPc' = highPc, isrPc' = "isr_cb", isrTarget' = tgt,
      irq0' = irq0, irq1' = irq1, cs0' = nextCs0, cs1' = nextCs1,
      csMask0' = if (startNext and nextHead == 0) false else csMask0,
      csMask1' = if (startNext and nextHead == 1) false else csMask1,
      cfgHolder' = if (startNext) nextHead else cfgHolder,
      rState0' = nextRs0, rState1' = nextRs1,
      reqCnt0' = reqCnt0, reqCnt1' = reqCnt1, epoch0' = epoch0, epoch1' = epoch1,
      qHead' = nextHead, qTail' = nextTail,
      hwIrqCpl' = nextHwIrq, hwReqActive' = startNext,
      hwStalled' = (hwStalled or (startNext and not(nextHwIrq))),
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop, reqFieldCorrupt' = reqFieldCorrupt,
      autoCsMissed' = autoCsMissed, staleCplCorrupt' = staleCplCorrupt,
      refineOk' = refineOk,
      witCpl' = true, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = witCbResub, witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action isrCplP2Callback = {
    nondet resub = oneOf(Set(false, true))
    val tgt = isrTarget
    val tgtIrq = if (tgt == 0) irq0 else irq1
    val canResub = resub and tgtIrq and not(SOFT_CS)
    val isHead = canResub and qHead == -1
    val enqTail = canResub and qHead != -1 and qHead != tgt and qTail == -1
    val needReconf = isHead and (cfgHolder != tgt)
    val tgtMask = if (needReconf) true else (if (tgt == 0) csMask0 else csMask1)
    val missAuto = isHead and (BUG == "autocs_repeat") and not(tgtMask)
    val nextHwIrq = if (needReconf and BUG == "reconf_irq") false
                    else if (isHead and MODE == "fixed") true
                    else hwIrqCpl
    all {
      isrPc == "isr_cb",
      lowPc' = lowPc, highPc' = highPc, isrPc' = "idle", isrTarget' = -1,
      irq0' = irq0, irq1' = irq1,
      cs0' = if (isHead and tgt == 0) not(missAuto) else cs0,
      cs1' = if (isHead and tgt == 1) not(missAuto) else cs1,
      csMask0' = if (isHead and tgt == 0) false else csMask0,
      csMask1' = if (isHead and tgt == 1) false else csMask1,
      cfgHolder' = if (isHead) tgt else cfgHolder,
      rState0' = if (tgt == 0) (if (isHead) "running" else if (enqTail) "queued" else rState0) else rState0,
      rState1' = if (tgt == 1) (if (isHead) "running" else if (enqTail) "queued" else rState1) else rState1,
      reqCnt0' = reqCnt0, reqCnt1' = reqCnt1,
      epoch0' = if (tgt == 0 and (isHead or enqTail)) nextEp(epoch0) else epoch0,
      epoch1' = if (tgt == 1 and (isHead or enqTail)) nextEp(epoch1) else epoch1,
      qHead' = if (isHead) tgt else qHead,
      qTail' = if (enqTail) tgt else qTail,
      hwIrqCpl' = nextHwIrq,
      hwReqActive' = if (isHead) true else hwReqActive,
      hwStalled' = (hwStalled or (isHead and not(nextHwIrq))),
      staleCplTarget' = staleCplTarget,
      irqDisableBrokeOther' = irqDisableBrokeOther, nonHolderCsHijack' = nonHolderCsHijack,
      cancelQueuedNoop' = cancelQueuedNoop, reqFieldCorrupt' = reqFieldCorrupt,
      autoCsMissed' = (autoCsMissed or missAuto), staleCplCorrupt' = staleCplCorrupt,
      refineOk' = refineOk,
      witCpl' = witCpl, witQueued' = witQueued, witCancel' = witCancel,
      witCbResub' = (witCbResub or isHead or enqTail),
      witDualPrioPreempt' = witDualPrioPreempt,
    }
  }

  action step = any {
    lowReqP1, lowReqP2Protect, highReqP1, highReqP2Protect,
    actIrqDisable(0), actIrqDisable(1),
    actCsInactive(0), actCsInactive(1),
    actCancel(0), actCancel(1),
    actStaleCpl,
    isrCplP1, isrCplP2Callback,
  }

  invariant invNoDeadlock = not(hwStalled)
  invariant invSharedIrqSafe = not(irqDisableBrokeOther)
  invariant invCsOwnerSafe = not(nonHolderCsHijack) and not(autoCsMissed)
  invariant invCancelWorks = not(cancelQueuedNoop)
  invariant invNoReqCorrupt = not(reqFieldCorrupt)
  invariant invNoStaleCpl = not(staleCplCorrupt)
  invariant invMutex =
    (qHead == -1 implies (qTail == -1 and not(hwReqActive)))
    and (qTail != -1 implies (qTail != qHead and qHead != -1))
    and (rState0 == "running" implies qHead == 0)
    and (rState1 == "running" implies qHead == 1)
    and (rState0 == "queued" implies qTail == 0)
    and (rState1 == "queued" implies qTail == 1)
    and refineOk

  invariant invAllFixed =
    invNoDeadlock and invSharedIrqSafe and invCsOwnerSafe
    and invCancelWorks and invNoReqCorrupt and invNoStaleCpl and invMutex

  invariant noWitMspiCpl = not(witCpl)
  invariant noWitMspiQueued = not(witQueued)
  invariant noWitMspiCancel = not(witCancel)
  invariant noWitMspiCbResub = not(witCbResub)
  invariant noWitMspiDualPrio = not(witDualPrioPreempt)

  temporal propMspiFinishes =
    weakFair(isrCplP1, (qHead, qTail, hwReqActive, rState0, rState1))
    and weakFair(isrCplP2Callback, (isrPc))
    implies always(rState0.in(Set("queued", "running")) implies eventually(not(rState0.in(Set("queued", "running")))))
}

module multiplex_spi_fixed {
  import multiplex_spi_core(MODE = "fixed", SOFT_CS = false, BUG = "none").*
}

module multiplex_spi_fixed_softcs {
  import multiplex_spi_core(MODE = "fixed", SOFT_CS = true, BUG = "none").*
}

module multiplex_spi_current_autocs {
  import multiplex_spi_core(MODE = "current", SOFT_CS = false, BUG = "none").*
}

module multiplex_spi_current_softcs {
  import multiplex_spi_core(MODE = "current", SOFT_CS = true, BUG = "none").*
}

module multiplex_spi_bug_autocs_repeat {
  import multiplex_spi_core(MODE = "fixed", SOFT_CS = false, BUG = "autocs_repeat").*
}

module multiplex_spi_bug_reconf_irq {
  import multiplex_spi_core(MODE = "fixed", SOFT_CS = false, BUG = "reconf_irq").*
}

module multiplex_spi_bug_softcs_mask {
  import multiplex_spi_core(MODE = "fixed", SOFT_CS = true, BUG = "softcs_mask").*
}

module multiplex_spi_bug_stale_cpl {
  import multiplex_spi_core(MODE = "fixed", SOFT_CS = false, BUG = "stale_cpl").*
}
