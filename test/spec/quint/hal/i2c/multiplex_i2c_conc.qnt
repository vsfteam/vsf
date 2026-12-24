// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mux_i2c_conc_fixed", "main": "multiplex_i2c_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "test/spec/quint/hal/README.md §5.3"}, {"id": "hal_mux_i2c_conc_current", "main": "multiplex_i2c_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "test/spec/quint/hal/README.md §5.3"}]}
module multiplex_i2c_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (v0, prio 1) < EDA_HIGH (v1, prio 2) < ISR (prio 3)
  var lowPc: str
  var lowNeedReconf: bool
  var lowNeedReq: bool
  var lowNeedHwDis: bool
  var lowNeedHwEn: bool
  var lowReqStop: bool

  var highPc: str
  var highNeedReconf: bool
  var highNeedReq: bool
  var highNeedHwDis: bool
  var highNeedHwEn: bool
  var highReqStop: bool

  var isrPc: str
  var isrTarget: int
  var isrIsErr: bool
  var isrNextHolder: int

  var en0: bool
  var en1: bool
  var irq0: bool
  var irq1: bool
  var reqStop0: bool
  var reqStop1: bool
  var active0: str
  var active1: str

  var reqHolder: int
  var initedHolder: int
  var waiter: int
  var muxIrqMask: bool

  var hwEnabled: bool
  var hwReqActive: bool
  var hwReqStop: bool
  var hwIrqInternal: bool
  var hwIrqUser: bool

  var disableWhileActive: bool
  var cmdCorrupted: bool
  var internalIrqLost: bool
  var danglingHolder: bool
  var mutexViolated: bool

  var witD1CbReq: bool
  var witD1CbDisable: bool
  var witD2PreemptMidReq: bool
  var witD3DualPrioQueue: bool
  var witD4IrqToggle: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", lowNeedReconf' = false, lowNeedReq' = false, lowNeedHwDis' = false, lowNeedHwEn' = false, lowReqStop' = true,
    highPc' = "idle", highNeedReconf' = false, highNeedReq' = false, highNeedHwDis' = false, highNeedHwEn' = false, highReqStop' = true,
    isrPc' = "idle", isrTarget' = -1, isrIsErr' = false, isrNextHolder' = -1,
    en0' = true, en1' = true, irq0' = true, irq1' = true,
    reqStop0' = true, reqStop1' = true,
    active0' = "idle", active1' = "idle",
    reqHolder' = -1, initedHolder' = 0, waiter' = -1, muxIrqMask' = true,
    hwEnabled' = true, hwReqActive' = false, hwReqStop' = false,
    hwIrqInternal' = true, hwIrqUser' = true,
    disableWhileActive' = false, cmdCorrupted' = false, internalIrqLost' = false,
    danglingHolder' = false, mutexViolated' = false,
    witD1CbReq' = false, witD1CbDisable' = false, witD2PreemptMidReq' = false,
    witD3DualPrioQueue' = false, witD4IrqToggle' = false,
  }

  // [C:408-411] EDA_LOW (v0) request phase 1: unprotected write to m_i2c_ptr->request.cmd
  action lowReqP1 = {
    nondet stopBit = oneOf(Set(false, true))
    val corrupt = (MODE == "current") and (active0 == "running" or active0 == "queued") and (stopBit != reqStop0)
    all {
      canLowRun, lowPc == "idle", en0,
      if (MODE == "fixed") (active0.in(Set("idle", "open"))) else true,
      lowPc' = "req_p2", lowReqStop' = stopBit,
      lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = if (MODE == "current") stopBit else reqStop0,
      reqStop1' = reqStop1,
      active0' = active0, active1' = active1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = hwEnabled, hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive,
      cmdCorrupted' = (cmdCorrupted or corrupt),
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:416-437] EDA_LOW (v0) request phase 2: atomic inside vsf_protect(interrupt)
  action lowReqP2Protect = {
    val alreadyQueued = (waiter == 0)
    val alreadyRunning = (active0 == "running")
    val reject = alreadyQueued or (MODE == "fixed" and alreadyRunning)
    val claimIdle = not(reject) and reqHolder == -1
    val contOpen = not(reject) and reqHolder == 0
    val enqWait = not(reject) and reqHolder == 1
    val nextHolder = if (claimIdle) 0 else reqHolder
    val nextWaiter = if (enqWait) 0 else waiter
    val nr = (claimIdle or contOpen)
    val nrec = (nextHolder != initedHolder)
    all {
      canLowRun, lowPc == "req_p2",
      lowPc' = if (nr) "req_p3" else "idle",
      lowNeedReconf' = nrec, lowNeedReq' = nr,
      lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = if (MODE == "fixed" and not(reject)) lowReqStop else reqStop0,
      reqStop1' = reqStop1,
      active0' = if (nr) "claiming" else if (enqWait) "queued" else active0,
      active1' = active1,
      reqHolder' = nextHolder, initedHolder' = initedHolder, waiter' = nextWaiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = hwEnabled, hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq,
      witD3DualPrioQueue' = (witD3DualPrioQueue or enqWait),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:439-441,94-138] EDA_LOW (v0) request phase 3: unprotected __m_i2c_reconfig_and_request
  action lowReqP3Reconf = {
    val dropIntIrq = (MODE == "current") and not(lowNeedReconf) and (muxIrqMask != irq0) and muxIrqMask and not(irq0)
    val nextIntIrq = if (lowNeedReconf) true else if (dropIntIrq) false else hwIrqInternal
    val badDis = not(hwEnabled)
    val badMutex = hwReqActive
    all {
      canLowRun, lowPc == "req_p3",
      lowPc' = "idle", lowNeedReconf' = false, lowNeedReq' = false,
      lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = reqStop0, reqStop1' = reqStop1,
      active0' = "running", active1' = active1,
      reqHolder' = reqHolder, initedHolder' = 0, waiter' = waiter, muxIrqMask' = irq0,
      hwEnabled' = hwEnabled, hwReqActive' = true, hwReqStop' = reqStop0,
      hwIrqInternal' = nextIntIrq, hwIrqUser' = irq0,
      disableWhileActive' = (disableWhileActive or badDis),
      cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = (internalIrqLost or not(nextIntIrq)),
      danglingHolder' = danglingHolder,
      mutexViolated' = (mutexViolated or badMutex),
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:292-299] EDA_LOW (v0) disable phase 1 (inside protect) & phase 2 (outside protect!)
  action lowDisP1Protect = {
    val needHw = not(en1)
    val dang = (reqHolder == 0)
    all {
      canLowRun, lowPc == "idle", en0,
      active0 != "running", active0 != "queued", active0 != "claiming",
      if (MODE == "fixed") (reqHolder != 0) else true,
      lowPc' = if (MODE == "current" and needHw) "dis_p2" else "idle",
      lowNeedHwDis' = needHw,
      lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = false, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = reqStop0, reqStop1' = reqStop1,
      active0' = "idle", active1' = active1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = if (MODE == "fixed" and needHw) false else hwEnabled,
      hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost,
      danglingHolder' = (danglingHolder or dang),
      mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action lowDisP2Hw = {
    val badDis = hwReqActive or en0 or en1
    all {
      canLowRun, lowPc == "dis_p2",
      lowPc' = "idle", lowNeedHwDis' = false,
      lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = reqStop0, reqStop1' = reqStop1,
      active0' = active0, active1' = active1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = false, hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = (disableWhileActive or badDis),
      cmdCorrupted' = cmdCorrupted, internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:408-441] EDA_HIGH (v1) can preempt EDA_LOW whenever EDA_LOW is outside vsf_protect
  action highReqP1 = {
    nondet stopBit = oneOf(Set(false, true))
    val corrupt = (MODE == "current") and (active1 == "running" or active1 == "queued") and (stopBit != reqStop1)
    all {
      canHighRun, highPc == "idle", en1,
      if (MODE == "fixed") (active1.in(Set("idle", "open"))) else true,
      highPc' = "req_p2", highReqStop' = stopBit,
      highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = reqStop0,
      reqStop1' = if (MODE == "current") stopBit else reqStop1,
      active0' = active0, active1' = active1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = hwEnabled, hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive,
      cmdCorrupted' = (cmdCorrupted or corrupt),
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc.in(Set("req_p2", "req_p3"))),
      witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action highReqP2Protect = {
    val alreadyQueued = (waiter == 1)
    val alreadyRunning = (active1 == "running")
    val reject = alreadyQueued or (MODE == "fixed" and alreadyRunning)
    val claimIdle = not(reject) and reqHolder == -1
    val contOpen = not(reject) and reqHolder == 1
    val enqWait = not(reject) and reqHolder == 0
    val nextHolder = if (claimIdle) 1 else reqHolder
    val nextWaiter = if (enqWait) 1 else waiter
    val nr = (claimIdle or contOpen)
    val nrec = (nextHolder != initedHolder)
    all {
      canHighRun, highPc == "req_p2",
      highPc' = if (nr) "req_p3" else "idle",
      highNeedReconf' = nrec, highNeedReq' = nr,
      highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = reqStop0,
      reqStop1' = if (MODE == "fixed" and not(reject)) highReqStop else reqStop1,
      active0' = active0,
      active1' = if (nr) "claiming" else if (enqWait) "queued" else active1,
      reqHolder' = nextHolder, initedHolder' = initedHolder, waiter' = nextWaiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = hwEnabled, hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq,
      witD3DualPrioQueue' = (witD3DualPrioQueue or enqWait),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action highReqP3Reconf = {
    val dropIntIrq = (MODE == "current") and not(highNeedReconf) and (muxIrqMask != irq1) and muxIrqMask and not(irq1)
    val nextIntIrq = if (highNeedReconf) true else if (dropIntIrq) false else hwIrqInternal
    val badDis = not(hwEnabled)
    val badMutex = hwReqActive
    all {
      canHighRun, highPc == "req_p3",
      highPc' = "idle", highNeedReconf' = false, highNeedReq' = false,
      highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1,
      reqStop0' = reqStop0, reqStop1' = reqStop1,
      active0' = active0, active1' = "running",
      reqHolder' = reqHolder, initedHolder' = 1, waiter' = waiter, muxIrqMask' = irq1,
      hwEnabled' = hwEnabled, hwReqActive' = true, hwReqStop' = reqStop1,
      hwIrqInternal' = nextIntIrq, hwIrqUser' = irq1,
      disableWhileActive' = (disableWhileActive or badDis),
      cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = (internalIrqLost or not(nextIntIrq)),
      danglingHolder' = danglingHolder,
      mutexViolated' = (mutexViolated or badMutex),
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:270-299] EDA_HIGH (v1) enable/disable (can preempt EDA_LOW between dis_p1 and dis_p2!)
  action highToggleEn = {
    val nextEn1 = not(en1)
    val canDis = (active1 == "idle" and reqHolder != 1)
    all {
      canHighRun, highPc == "idle",
      if (en1) canDis else true,
      en0' = en0, en1' = nextEn1,
      hwEnabled' = if (nextEn1) true else if (not(en0)) false else hwEnabled,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      irq0' = irq0, irq1' = irq1, reqStop0' = reqStop0, reqStop1' = reqStop1,
      active0' = active0, active1' = active1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter, muxIrqMask' = muxIrqMask,
      hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:312,323] Unprotected irq_enable / irq_disable (Scenario D4)
  action actIrqToggle(id: int): bool = {
    all {
      if (id == 0) (canLowRun and lowPc == "idle") else (canHighRun and highPc == "idle"),
      irq0' = if (id == 0) not(irq0) else irq0,
      irq1' = if (id == 1) not(irq1) else irq1,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      isrPc' = isrPc, isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = isrNextHolder,
      en0' = en0, en1' = en1, reqStop0' = reqStop0, reqStop1' = reqStop1,
      active0' = active0, active1' = active1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter, muxIrqMask' = muxIrqMask,
      hwEnabled' = hwEnabled, hwReqActive' = hwReqActive, hwReqStop' = hwReqStop,
      hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4IrqToggle' = true,
    }
  }

  // [C:167-177] ISR phase 1 (prio 3, preempts any thread outside vsf_protect): atomic dequeue
  action isrP1EnterAndDequeue = {
    nondet isErr = oneOf(Set(false, true))
    val tgt = if (MODE == "fixed") reqHolder else initedHolder
    val tgtStop = if (tgt == 0) reqStop0 else reqStop1
    val shouldRelease = isErr or tgtStop
    val nextH = if (shouldRelease) waiter else reqHolder
    val nextW = if (shouldRelease) -1 else waiter
    all {
      isrPc == "idle",
      hwEnabled, hwReqActive, hwIrqInternal,
      isrPc' = if (shouldRelease and nextH != -1) "isr_p2_start" else "isr_p3_cb",
      isrTarget' = tgt, isrIsErr' = isErr, isrNextHolder' = if (shouldRelease) nextH else -1,
      hwReqActive' = false, hwReqStop' = false,
      active0' = if (tgt == 0) (if (shouldRelease) "idle" else "open") else active0,
      active1' = if (tgt == 1) (if (shouldRelease) "idle" else "open") else active1,
      reqHolder' = nextH, initedHolder' = initedHolder, waiter' = nextW, muxIrqMask' = muxIrqMask,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1, reqStop0' = reqStop0, reqStop1' = reqStop1,
      hwEnabled' = hwEnabled, hwIrqInternal' = hwIrqInternal, hwIrqUser' = hwIrqUser,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle" or highPc != "idle"),
      witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:179-183] ISR phase 2: reconfig and start dequeued waiter
  action isrP2StartNext = {
    val nh = isrNextHolder
    val nextIrq = if (nh == 0) irq0 else irq1
    val nextStop = if (nh == 0) reqStop0 else reqStop1
    all {
      isrPc == "isr_p2_start",
      nh.in(Set(0, 1)),
      isrPc' = "isr_p3_cb",
      isrTarget' = isrTarget, isrIsErr' = isrIsErr, isrNextHolder' = -1,
      initedHolder' = nh, muxIrqMask' = nextIrq,
      active0' = if (nh == 0) "running" else active0,
      active1' = if (nh == 1) "running" else active1,
      hwReqActive' = true, hwReqStop' = nextStop, hwIrqInternal' = true, hwIrqUser' = nextIrq,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      en0' = en0, en1' = en1, irq0' = irq0, irq1' = irq1, reqStop0' = reqStop0, reqStop1' = reqStop1,
      reqHolder' = reqHolder, waiter' = waiter, hwEnabled' = hwEnabled,
      disableWhileActive' = disableWhileActive, cmdCorrupted' = cmdCorrupted,
      internalIrqLost' = internalIrqLost, danglingHolder' = danglingHolder, mutexViolated' = mutexViolated,
      witD1CbReq' = witD1CbReq, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:186-190] ISR phase 3: user callback (Scenario D1: return / resubmit request / disable)
  action isrP3Callback = {
    nondet cbAct = oneOf(Set("noop", "resubmit", "disable"))
    val tgt = isrTarget
    val tgtIrq = if (tgt == 0) irq0 else irq1
    val tgtEn = if (tgt == 0) en0 else en1
    val doResub = tgtIrq and tgtEn and cbAct == "resubmit" and (if (tgt == 0) active0.in(Set("idle", "open")) else active1.in(Set("idle", "open")))
    val doDis = tgtIrq and tgtEn and cbAct == "disable" and (if (tgt == 0) (active0 != "running" and active0 != "queued") else (active1 != "running" and active1 != "queued")) and (if (MODE == "fixed") reqHolder != tgt else true)
    val resubClaim = doResub and (reqHolder == -1 or reqHolder == tgt)
    val resubEnq = doResub and (reqHolder != -1 and reqHolder != tgt) and (waiter == -1)
    val disDang = doDis and (reqHolder == tgt)
    val nextEn0 = if (doDis and tgt == 0) false else en0
    val nextEn1 = if (doDis and tgt == 1) false else en1
    val nextHolder = if (resubClaim) tgt else reqHolder
    val nextWaiter = if (resubEnq) tgt else waiter
    all {
      isrPc == "isr_p3_cb",
      isrPc' = "idle", isrTarget' = -1, isrIsErr' = false, isrNextHolder' = -1,
      en0' = nextEn0, en1' = nextEn1,
      reqStop0' = if (doResub and tgt == 0) true else reqStop0,
      reqStop1' = if (doResub and tgt == 1) true else reqStop1,
      active0' = if (tgt == 0) (if (resubClaim) "running" else if (resubEnq) "queued" else if (doDis) "idle" else active0) else active0,
      active1' = if (tgt == 1) (if (resubClaim) "running" else if (resubEnq) "queued" else if (doDis) "idle" else active1) else active1,
      reqHolder' = nextHolder,
      initedHolder' = if (resubClaim) tgt else initedHolder,
      waiter' = nextWaiter,
      muxIrqMask' = if (resubClaim) tgtIrq else muxIrqMask,
      hwEnabled' = if (doDis and not(nextEn0) and not(nextEn1)) false else hwEnabled,
      hwReqActive' = if (resubClaim) true else hwReqActive,
      hwReqStop' = if (resubClaim) true else hwReqStop,
      hwIrqInternal' = if (resubClaim) true else hwIrqInternal,
      hwIrqUser' = if (resubClaim) tgtIrq else hwIrqUser,
      lowPc' = lowPc, lowNeedReconf' = lowNeedReconf, lowNeedReq' = lowNeedReq, lowNeedHwDis' = lowNeedHwDis, lowNeedHwEn' = lowNeedHwEn, lowReqStop' = lowReqStop,
      highPc' = highPc, highNeedReconf' = highNeedReconf, highNeedReq' = highNeedReq, highNeedHwDis' = highNeedHwDis, highNeedHwEn' = highNeedHwEn, highReqStop' = highReqStop,
      irq0' = irq0, irq1' = irq1,
      disableWhileActive' = (disableWhileActive or (doDis and not(nextEn0) and not(nextEn1) and hwReqActive)),
      cmdCorrupted' = cmdCorrupted, internalIrqLost' = internalIrqLost,
      danglingHolder' = (danglingHolder or disDang),
      mutexViolated' = (mutexViolated or (resubClaim and hwReqActive)),
      witD1CbReq' = (witD1CbReq or resubClaim or resubEnq),
      witD1CbDisable' = (witD1CbDisable or doDis),
      witD2PreemptMidReq' = witD2PreemptMidReq, witD3DualPrioQueue' = witD3DualPrioQueue, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action step = any {
    lowReqP1, lowReqP2Protect, lowReqP3Reconf,
    lowDisP1Protect, lowDisP2Hw,
    highReqP1, highReqP2Protect, highReqP3Reconf,
    highToggleEn,
    actIrqToggle(0), actIrqToggle(1),
    isrP1EnterAndDequeue, isrP2StartNext, isrP3Callback,
  }

  // [D2-D3-DIS] 禁用竞态：不得在另一实例使能或硬件在途时关闭共享硬件
  invariant invNoDisableWhileActive = not(disableWhileActive)
  // [D2-CMD] 保护区外写 request 字段不得破坏在途/排队请求的 STOP 标志
  invariant invNoReqCmdCorrupt = not(cmdCorrupted)
  // [D4-IRQ] irq_disable 后继续使用同一实例不得关闭共享硬件的内部完成/错误中断
  invariant invInternalIrqPreserved = not(internalIrqLost)
  // [D1-DIS] 回调内或线程内 disable 不得遗留悬空 req_m_i2c 持有者
  invariant invNoDanglingHolder = not(danglingHolder)
  // [D3-MUTEX] 双优先级 EDA 与 ISR 交错下共享物理硬件严格互斥
  invariant invHwMutex = not(mutexViolated)

  // [CONC-ALL] 拆分保护区与多优先级上下文全性质合取
  invariant invAllConc =
    invNoDisableWhileActive
    and invNoReqCmdCorrupt
    and invInternalIrqPreserved
    and invNoDanglingHolder
    and invHwMutex

  // [WIT-CONC-1] 见证 D1：回调内再次发起 master_request 可达
  invariant noWitD1CbReq = not(witD1CbReq)
  // [WIT-CONC-2] 见证 D1：回调内调用 disable 可达
  invariant noWitD1CbDisable = not(witD1CbDisable)
  // [WIT-CONC-3] 见证 D2：线程 request 两阶段之间被高优先级/ISR 抢占可达
  invariant noWitD2PreemptMidReq = not(witD2PreemptMidReq)
  // [WIT-CONC-4] 见证 D3：双优先级 EDA 并发排队与所有权转移可达
  invariant noWitD3DualPrioQueue = not(witD3DualPrioQueue)
  // [WIT-CONC-5] 见证 D4：irq_enable/irq_disable 与传输/ISR 交错可达
  invariant noWitD4IrqToggle = not(witD4IrqToggle)
}

module multiplex_i2c_conc_current {
  import multiplex_i2c_conc_core(MODE = "current").*
}

module multiplex_i2c_conc_fixed {
  import multiplex_i2c_conc_core(MODE = "fixed").*
}
