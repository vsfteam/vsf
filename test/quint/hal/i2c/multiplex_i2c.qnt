module multiplex_i2c_core {
  import i2c_abstract_bus_types.* from "./i2c_abstract_bus"

  const MODE: str
  const HW_DISABLE_STOP: bool
  const HW_ERR_AUTO_STOP: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  type VInst = {
    inited: bool,
    enabled: bool,
    irqCpl: bool,
    irqErr: bool,
    rState: str,
    cmdStart: bool,
    cmdStop: bool,
    transferred: int,
    savedCount: int,
    lastEv: str,
    reqEpoch: int,
  }

  var v0: VInst
  var v1: VInst
  var reqHolder: int
  var initedHolder: int
  var waiter: int
  var muxIrqCpl: bool
  var muxIrqErr: bool
  var hwEnabled: bool
  var hwBus: str
  var hwReqActive: bool
  var hwReqStop: bool
  var hwTransferred: int
  var hwIrqCplEn: bool
  var hwIrqErrEn: bool
  var hwStalled: bool
  var staleStopPending: bool
  var staleStopOwner: int
  var staleStopEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool
  var staleViolation: bool
  var wireOk: bool
  var refineOk: bool

  pure val EMPTY_INST: VInst = {
    inited: false,
    enabled: false,
    irqCpl: false,
    irqErr: false,
    rState: "none",
    cmdStart: false,
    cmdStop: false,
    transferred: 0,
    savedCount: 0,
    lastEv: "none",
    reqEpoch: 0,
  }

  pure def vAbs(v: VInst, busOpen: bool): AbsI2cState = {
    enabled: v.enabled,
    bus: if (v.rState == "open" or (v.rState == "running" and busOpen)) "open" else "idle",
    inFlight: v.rState.in(Set("queued", "running")),
    reqCount: if (v.rState == "none") 0 else 1,
    transferred: v.transferred,
    outcome: if (v.rState == "done_cpl" or v.rState == "open") "cpl"
             else if (v.rState == "done_err") "err"
             else "none",
  }

  pure def getInst(i: int, a: VInst, b: VInst): VInst = if (i == 0) a else b

  def muxStatusBusy(i: int): bool = {
    val vi = getInst(i, v0, v1)
    if (MODE == "fixed" and MUT_ID != 4)
      (if (reqHolder == i) hwReqActive else (waiter == i))
    else
      (if (reqHolder == i) hwReqActive else false)
  }

  def muxGetTransferredCount(i: int): int = {
    val vi = getInst(i, v0, v1)
    if (MODE == "fixed" and MUT_ID != 5)
      (if (reqHolder == i and hwReqActive) hwTransferred else vi.savedCount)
    else
      (if (reqHolder == i) hwTransferred else 0)
  }

  action init = all {
    v0' = EMPTY_INST,
    v1' = EMPTY_INST,
    reqHolder' = -1,
    initedHolder' = -1,
    waiter' = -1,
    muxIrqCpl' = false,
    muxIrqErr' = false,
    hwEnabled' = false,
    hwBus' = "idle",
    hwReqActive' = false,
    hwReqStop' = false,
    hwTransferred' = 0,
    hwIrqCplEn' = false,
    hwIrqErrEn' = false,
    hwStalled' = false,
    staleStopPending' = false,
    staleStopOwner' = -1,
    staleStopEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    staleViolation' = false,
    wireOk' = true,
    refineOk' = true,
  }

  action actInit(i: int): bool = {
    val vi = getInst(i, v0, v1)
    val firstInit = (not(v0.inited) and not(v1.inited))
    val nextVi = { ...vi, inited: true }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    val nextInitedHolder = if (firstInit) i else initedHolder
    val nextHwIrqCpl = if (firstInit and MODE == "fixed" and MUT_ID != 1) true else hwIrqCplEn
    val nextHwIrqErr = if (firstInit and MODE == "fixed" and MUT_ID != 1) true else hwIrqErrEn
    all {
      not(vi.inited),
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = reqHolder,
      initedHolder' = nextInitedHolder,
      waiter' = waiter,
      muxIrqCpl' = muxIrqCpl,
      muxIrqErr' = muxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = hwBus,
      hwReqActive' = hwReqActive,
      hwReqStop' = hwReqStop,
      hwTransferred' = hwTransferred,
      hwIrqCplEn' = nextHwIrqCpl,
      hwIrqErrEn' = nextHwIrqErr,
      hwStalled' = hwStalled,
      staleStopPending' = staleStopPending,
      staleStopOwner' = staleStopOwner,
      staleStopEpoch' = staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = wireOk,
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, hwBus == "open" and reqHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, hwBus == "open" and reqHolder == 1))),
    }
  }

  action actEnable(i: int): bool = {
    val vi = getInst(i, v0, v1)
    val firstEn = (not(v0.enabled) and not(v1.enabled))
    val nextVi = { ...vi, enabled: true }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    all {
      vi.inited,
      not(vi.enabled),
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = reqHolder,
      initedHolder' = initedHolder,
      waiter' = waiter,
      muxIrqCpl' = muxIrqCpl,
      muxIrqErr' = muxIrqErr,
      hwEnabled' = if (firstEn) true else hwEnabled,
      hwBus' = hwBus,
      hwReqActive' = hwReqActive,
      hwReqStop' = hwReqStop,
      hwTransferred' = hwTransferred,
      hwIrqCplEn' = hwIrqCplEn,
      hwIrqErrEn' = hwIrqErrEn,
      hwStalled' = hwStalled,
      staleStopPending' = staleStopPending,
      staleStopOwner' = staleStopOwner,
      staleStopEpoch' = staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = wireOk,
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, hwBus == "open" and reqHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, hwBus == "open" and reqHolder == 1))),
    }
  }

  action actDisable(i: int): bool = {
    val vi = getInst(i, v0, v1)
    val otherEn = if (i == 0) v1.enabled else v0.enabled
    val lastEn = not(otherEn)
    val nextVi = { ...vi, enabled: false }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    val nextHwBus =
      if (not(lastEn)) hwBus
      else if (HW_DISABLE_STOP) "idle"
      else if (hwBus == "idle") "idle"
      else "unknown"
    all {
      vi.enabled,
      reqHolder != i,
      waiter != i,
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = reqHolder,
      initedHolder' = initedHolder,
      waiter' = waiter,
      muxIrqCpl' = muxIrqCpl,
      muxIrqErr' = muxIrqErr,
      hwEnabled' = if (lastEn) false else hwEnabled,
      hwBus' = nextHwBus,
      hwReqActive' = hwReqActive,
      hwReqStop' = hwReqStop,
      hwTransferred' = hwTransferred,
      hwIrqCplEn' = hwIrqCplEn,
      hwIrqErrEn' = hwIrqErrEn,
      hwStalled' = hwStalled,
      staleStopPending' = if (lastEn) false else staleStopPending,
      staleStopOwner' = if (lastEn) -1 else staleStopOwner,
      staleStopEpoch' = if (lastEn) 0 else staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = wireOk,
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, nextHwBus == "open" and reqHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, nextHwBus == "open" and reqHolder == 1))),
    }
  }

  action actIrqConfig(i: int): bool = {
    nondet cpl = oneOf(Set(false, true))
    nondet err = oneOf(Set(false, true))
    val vi = getInst(i, v0, v1)
    val nextVi = { ...vi, irqCpl: cpl, irqErr: err }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    all {
      vi.inited,
      (cpl != vi.irqCpl or err != vi.irqErr),
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = reqHolder,
      initedHolder' = initedHolder,
      waiter' = waiter,
      muxIrqCpl' = muxIrqCpl,
      muxIrqErr' = muxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = hwBus,
      hwReqActive' = hwReqActive,
      hwReqStop' = hwReqStop,
      hwTransferred' = hwTransferred,
      hwIrqCplEn' = hwIrqCplEn,
      hwIrqErrEn' = hwIrqErrEn,
      hwStalled' = hwStalled,
      staleStopPending' = staleStopPending,
      staleStopOwner' = staleStopOwner,
      staleStopEpoch' = staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = wireOk,
      refineOk' = refineOk,
    }
  }

  action actRequest(i: int): bool = {
    nondet startBit = oneOf(Set(true, false))
    nondet stopBit = oneOf(Set(true, false))
    val vi = getInst(i, v0, v1)
    val isIdle = (reqHolder == -1)
    val isSelfOpen = (reqHolder == i and vi.rState == "open")
    val isOtherBusy = (reqHolder != -1 and reqHolder != i)
    val startLegal =
      if (isSelfOpen) true
      else if (MODE == "fixed" and MUT_ID != 6) startBit
      else if (isIdle) startBit
      else true
    val needReconf = (i != initedHolder)
    val nextHwIrqCpl =
      if (isOtherBusy) hwIrqCplEn
      else if (MODE == "fixed" and MUT_ID != 1) true
      else if (MODE == "current_legacy_v2")
        (if (needReconf) true
         else if (muxIrqCpl != vi.irqCpl or muxIrqErr != vi.irqErr)
           ((hwIrqCplEn and not(muxIrqCpl)) or vi.irqCpl)
         else hwIrqCplEn)
      else vi.irqCpl
    val nextHwIrqErr =
      if (isOtherBusy) hwIrqErrEn
      else if (MODE == "fixed" and MUT_ID != 1) true
      else if (MODE == "current_legacy_v2")
        (if (needReconf) true
         else if (muxIrqCpl != vi.irqCpl or muxIrqErr != vi.irqErr)
           ((hwIrqErrEn and not(muxIrqErr)) or vi.irqErr)
         else hwIrqErrEn)
      else vi.irqErr
    val nextMuxIrqCpl = if (isOtherBusy) muxIrqCpl else vi.irqCpl
    val nextMuxIrqErr = if (isOtherBusy) muxIrqErr else vi.irqErr
    val busAfterReconf =
      if (isOtherBusy or not(needReconf)) hwBus
      else if (HW_DISABLE_STOP) "idle"
      else if (hwBus == "idle") "idle"
      else "unknown"
    val wireStepOk =
      if (isOtherBusy) true
      else (busAfterReconf == "open" or startBit)
    val newEpoch = nextEp(vi.reqEpoch)
    val clearStale = (not(isOtherBusy) and needReconf) or (staleStopPending and staleStopOwner == i and staleStopEpoch == newEpoch)
    val nextVi =
      if (isOtherBusy) {
        ...vi,
        rState: "queued",
        cmdStart: startBit,
        cmdStop: stopBit,
        transferred: 0,
        lastEv: "none",
        reqEpoch: newEpoch,
      } else {
        ...vi,
        rState: "running",
        cmdStart: startBit,
        cmdStop: stopBit,
        transferred: 0,
        lastEv: "none",
        reqEpoch: newEpoch,
      }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    val nextReqHolder = if (isOtherBusy) reqHolder else i
    val wasAfterCb = (vi.lastEv != "none")
    all {
      vi.enabled,
      if (MUT_ID == 3) true else not(vi.rState.in(Set("queued", "running"))),
      not(hwStalled),
      if (MUT_ID == 6) true else (isSelfOpen or startBit),
      startLegal,
      if (MUT_ID == 3) true else not(waiter == i),
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = nextReqHolder,
      initedHolder' = if (isOtherBusy) initedHolder else i,
      waiter' = if (isOtherBusy) i else waiter,
      muxIrqCpl' = nextMuxIrqCpl,
      muxIrqErr' = nextMuxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = busAfterReconf,
      hwReqActive' = if (isOtherBusy) hwReqActive else true,
      hwReqStop' = if (isOtherBusy) hwReqStop else stopBit,
      hwTransferred' = if (isOtherBusy) hwTransferred else 0,
      hwIrqCplEn' = nextHwIrqCpl,
      hwIrqErrEn' = nextHwIrqErr,
      hwStalled' = hwStalled,
      staleStopPending' = if (clearStale) false else staleStopPending,
      staleStopOwner' = if (clearStale) -1 else staleStopOwner,
      staleStopEpoch' = if (clearStale) 0 else staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = wasAfterCb,
      staleViolation' = staleViolation,
      wireOk' = (wireOk and wireStepOk),
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, busAfterReconf == "open" and nextReqHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, busAfterReconf == "open" and nextReqHolder == 1))),
    }
  }

  action actBusyReject(i: int): bool = {
    val vi = getInst(i, v0, v1)
    all {
      vi.enabled,
      vi.rState.in(Set("queued", "running")),
      not(lastReject),
      v0' = v0, v1' = v1,
      reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter,
      muxIrqCpl' = muxIrqCpl, muxIrqErr' = muxIrqErr,
      hwEnabled' = hwEnabled, hwBus' = hwBus,
      hwReqActive' = hwReqActive, hwReqStop' = hwReqStop, hwTransferred' = hwTransferred,
      hwIrqCplEn' = hwIrqCplEn, hwIrqErrEn' = hwIrqErrEn, hwStalled' = hwStalled,
      staleStopPending' = staleStopPending, staleStopOwner' = staleStopOwner, staleStopEpoch' = staleStopEpoch,
      lastReject' = true,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = wireOk,
      refineOk' = refineOk,
    }
  }

  action actHwByte = {
    val h = reqHolder
    val vh = getInst(h, v0, v1)
    val nextVh = { ...vh, transferred: 1 }
    val nextV0 = if (h == 0) nextVh else v0
    val nextV1 = if (h == 1) nextVh else v1
    all {
      hwReqActive,
      hwTransferred == 0,
      h != -1,
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = reqHolder,
      initedHolder' = initedHolder,
      waiter' = waiter,
      muxIrqCpl' = muxIrqCpl,
      muxIrqErr' = muxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = hwBus,
      hwReqActive' = true,
      hwReqStop' = hwReqStop,
      hwTransferred' = 1,
      hwIrqCplEn' = hwIrqCplEn,
      hwIrqErrEn' = hwIrqErrEn,
      hwStalled' = hwStalled,
      staleStopPending' = staleStopPending,
      staleStopOwner' = staleStopOwner,
      staleStopEpoch' = staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = wireOk,
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, hwBus == "open" and reqHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, hwBus == "open" and reqHolder == 1))),
    }
  }

  action actHwFinishOk = {
    nondet latchStop = oneOf(Set(false, true))
    val h = reqHolder
    val vh = getInst(h, v0, v1)
    val busAfterFinish = if (hwReqStop) "idle" else "open"
    val isrFires = hwIrqCplEn
    val releases = isrFires and hwReqStop and (MUT_ID != 2)
    val nextHolder = if (releases) waiter else h
    val hasNext = releases and (waiter != -1)
    val wInst = getInst(waiter, v0, v1)
    val busAfterSwitch =
      if (not(hasNext)) busAfterFinish
      else if (HW_DISABLE_STOP) "idle"
      else if (busAfterFinish == "idle") "idle"
      else "unknown"
    val switchWireOk = not(hasNext) or (busAfterSwitch == "open" or wInst.cmdStart)
    val nextVh =
      if (not(isrFires)) vh
      else {
        ...vh,
        rState: if (hwReqStop) "done_cpl" else "open",
        cmdStart: false,
        cmdStop: false,
        savedCount: hwTransferred,
        lastEv: if (vh.irqCpl) "cpl" else "none",
      }
    val nextVw =
      if (hasNext) { ...wInst, rState: "running" } else wInst
    val nextV0 =
      if (h == 0) nextVh
      else if (hasNext and waiter == 0) nextVw
      else v0
    val nextV1 =
      if (h == 1) nextVh
      else if (hasNext and waiter == 1) nextVw
      else v1
    val nextHwIrqCpl =
      if (not(hasNext)) hwIrqCplEn
      else if (MODE == "prefix_legacy_v1") wInst.irqCpl
      else if (MUT_ID == 1) wInst.irqCpl
      else true
    val nextHwIrqErr =
      if (not(hasNext)) hwIrqErrEn
      else if (MODE == "prefix_legacy_v1") wInst.irqErr
      else if (MUT_ID == 1) wInst.irqErr
      else true
    val emitStale = releases and not(hasNext) and latchStop
    all {
      hwReqActive,
      hwTransferred == 1,
      h != -1,
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = nextHolder,
      initedHolder' = if (hasNext) waiter else initedHolder,
      waiter' = if (releases) -1 else waiter,
      muxIrqCpl' = if (hasNext) wInst.irqCpl else muxIrqCpl,
      muxIrqErr' = if (hasNext) wInst.irqErr else muxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = busAfterSwitch,
      hwReqActive' = hasNext,
      hwReqStop' = if (hasNext) wInst.cmdStop else false,
      hwTransferred' = if (hasNext) 0 else hwTransferred,
      hwIrqCplEn' = nextHwIrqCpl,
      hwIrqErrEn' = nextHwIrqErr,
      hwStalled' = (hwStalled or not(isrFires) or (hwReqStop and not(releases))),
      staleStopPending' = if (hasNext) false else if (emitStale) true else staleStopPending,
      staleStopOwner' = if (hasNext) -1 else if (emitStale) h else staleStopOwner,
      staleStopEpoch' = if (hasNext) 0 else if (emitStale) vh.reqEpoch else staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = (wireOk and switchWireOk),
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, busAfterSwitch == "open" and nextHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, busAfterSwitch == "open" and nextHolder == 1))),
    }
  }

  action actHwFinishErr = {
    nondet latchStop = oneOf(Set(false, true))
    val h = reqHolder
    val vh = getInst(h, v0, v1)
    val busAfterErr = if (HW_ERR_AUTO_STOP) "idle" else "unknown"
    val isrFires = hwIrqErrEn
    val releases =
      if (not(isrFires)) false
      else if (MODE == "prefix_legacy_v1" or MUT_ID == 7) hwReqStop
      else true
    val nextHolder = if (releases) waiter else h
    val hasNext = releases and (waiter != -1)
    val wInst = getInst(waiter, v0, v1)
    val busAfterSwitch =
      if (not(hasNext)) busAfterErr
      else if (HW_DISABLE_STOP) "idle"
      else if (busAfterErr == "idle") "idle"
      else "unknown"
    val switchWireOk = not(hasNext) or (busAfterSwitch == "open" or wInst.cmdStart)
    val nextVh =
      if (not(isrFires)) vh
      else {
        ...vh,
        rState: "done_err",
        cmdStart: false,
        cmdStop: false,
        savedCount: hwTransferred,
        lastEv: if (vh.irqErr or MUT_ID == 8) "err" else "none",
      }
    val nextVw =
      if (hasNext) { ...wInst, rState: "running" } else wInst
    val nextV0 =
      if (h == 0) nextVh
      else if (hasNext and waiter == 0) nextVw
      else v0
    val nextV1 =
      if (h == 1) nextVh
      else if (hasNext and waiter == 1) nextVw
      else v1
    val nextHwIrqCpl =
      if (not(hasNext)) hwIrqCplEn
      else if (MODE == "prefix_legacy_v1") wInst.irqCpl
      else if (MUT_ID == 1) wInst.irqCpl
      else true
    val nextHwIrqErr =
      if (not(hasNext)) hwIrqErrEn
      else if (MODE == "prefix_legacy_v1") wInst.irqErr
      else if (MUT_ID == 1) wInst.irqErr
      else true
    val emitStale = releases and not(hasNext) and latchStop
    all {
      hwReqActive,
      h != -1,
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = nextHolder,
      initedHolder' = if (hasNext) waiter else initedHolder,
      waiter' = if (releases) -1 else waiter,
      muxIrqCpl' = if (hasNext) wInst.irqCpl else muxIrqCpl,
      muxIrqErr' = if (hasNext) wInst.irqErr else muxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = busAfterSwitch,
      hwReqActive' = hasNext,
      hwReqStop' = if (hasNext) wInst.cmdStop else false,
      hwTransferred' = if (hasNext) 0 else hwTransferred,
      hwIrqCplEn' = nextHwIrqCpl,
      hwIrqErrEn' = nextHwIrqErr,
      hwStalled' = (hwStalled or not(isrFires) or not(releases)),
      staleStopPending' = if (hasNext) false else if (emitStale) true else staleStopPending,
      staleStopOwner' = if (hasNext) -1 else if (emitStale) h else staleStopOwner,
      staleStopEpoch' = if (hasNext) 0 else if (emitStale) vh.reqEpoch else staleStopEpoch,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = staleViolation,
      wireOk' = (wireOk and switchWireOk),
      refineOk' = (refineOk
        and absStepValid(vAbs(v0, hwBus == "open" and reqHolder == 0), vAbs(nextV0, busAfterSwitch == "open" and nextHolder == 0))
        and absStepValid(vAbs(v1, hwBus == "open" and reqHolder == 1), vAbs(nextV1, busAfterSwitch == "open" and nextHolder == 1))),
    }
  }

  action actLateStopDetect = {
    val curInst = if (staleStopOwner == 0) v0 else v1
    val wrongRelease =
      (MODE != "fixed")
      and (reqHolder == staleStopOwner)
      and hwReqActive
      and hwReqStop
      and (curInst.reqEpoch != staleStopEpoch)
    all {
      staleStopPending,
      hwEnabled,
      v0' = v0,
      v1' = v1,
      reqHolder' = if (wrongRelease) waiter else reqHolder,
      initedHolder' = initedHolder,
      waiter' = if (wrongRelease) -1 else waiter,
      muxIrqCpl' = muxIrqCpl,
      muxIrqErr' = muxIrqErr,
      hwEnabled' = hwEnabled,
      hwBus' = hwBus,
      hwReqActive' = if (wrongRelease) false else hwReqActive,
      hwReqStop' = if (wrongRelease) false else hwReqStop,
      hwTransferred' = hwTransferred,
      hwIrqCplEn' = hwIrqCplEn,
      hwIrqErrEn' = hwIrqErrEn,
      hwStalled' = hwStalled,
      staleStopPending' = false,
      staleStopOwner' = -1,
      staleStopEpoch' = 0,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = (staleViolation or wrongRelease),
      wireOk' = wireOk,
      refineOk' = refineOk,
    }
  }

  action step = any {
    actInit(0),
    actInit(1),
    actEnable(0),
    actEnable(1),
    actDisable(0),
    actDisable(1),
    actIrqConfig(0),
    actIrqConfig(1),
    actRequest(0),
    actRequest(1),
    actBusyReject(0),
    actBusyReject(1),
    actHwByte,
    actHwFinishOk,
    actHwFinishErr,
    actLateStopDetect,
  }

  pure def instTypeOk(v: VInst): bool =
    v.inited.in(Set(false, true))
    and v.enabled.in(Set(false, true))
    and v.irqCpl.in(Set(false, true))
    and v.irqErr.in(Set(false, true))
    and v.rState.in(Set("none", "queued", "running", "open", "done_cpl", "done_err"))
    and v.cmdStart.in(Set(false, true))
    and v.cmdStop.in(Set(false, true))
    and v.transferred.in(0.to(1))
    and v.savedCount.in(0.to(1))
    and v.lastEv.in(Set("none", "cpl", "err"))
    and v.reqEpoch.in(0.to(2))

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    instTypeOk(v0)
    and instTypeOk(v1)
    and reqHolder.in(Set(-1, 0, 1))
    and initedHolder.in(Set(-1, 0, 1))
    and waiter.in(Set(-1, 0, 1))
    and muxIrqCpl.in(Set(false, true))
    and muxIrqErr.in(Set(false, true))
    and hwEnabled.in(Set(false, true))
    and hwBus.in(Set("idle", "open", "unknown"))
    and hwReqActive.in(Set(false, true))
    and hwReqStop.in(Set(false, true))
    and hwTransferred.in(0.to(1))
    and hwIrqCplEn.in(Set(false, true))
    and hwIrqErrEn.in(Set(false, true))
    and hwStalled.in(Set(false, true))
    and staleStopPending.in(Set(false, true))
    and staleStopOwner.in(Set(-1, 0, 1))
    and staleStopEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and wireOk.in(Set(false, true))
    and refineOk.in(Set(false, true))

  // [Issue#1][Issue#2] 不发生 NAK/CPL 后持有者未释放导致的死锁
  invariant invNoDeadlock =
    not(hwStalled)

  // [Issue#1][Issue#2] 等待队列死锁探针
  invariant invNoQueueDeadlock =
    not(hwStalled and waiter != -1)

  // [EPOCH] 迟到的旧事务 STOP_DETECT/完成事件不会终结之后提交的新请求
  invariant invNoStaleTermination =
    not(staleViolation)

  // [Issue#2] 多路复用器内部完成与错误中断不依赖用户 irq_mask
  invariant invInternalIrqAlwaysOn =
    hwReqActive implies (hwIrqCplEn and hwIrqErrEn)

  // [MUX-MUTEX] 共享总线互斥与等待队列一致性
  invariant invMutualExclusion =
    (reqHolder == -1 implies (waiter == -1 and not(hwReqActive)))
    and (waiter != -1 implies (waiter != reqHolder and reqHolder != -1))
    and ((v0.rState == "running" or v0.rState == "open") iff (reqHolder == 0))
    and ((v1.rState == "running" or v1.rState == "open") iff (reqHolder == 1))
    and ((v0.rState == "queued") iff (waiter == 0))
    and ((v1.rState == "queued") iff (waiter == 1))
    and (hwReqActive iff (v0.rState == "running" or v1.rState == "running"))

  // [Issue#1] 持有者切换后物理总线满足 START 契约
  invariant invHwWireSafe =
    wireOk

  // [Issue#4-6] 排队实例与运行实例的 status.is_busy 与契约一致
  invariant invStatusBusyMatch =
    (muxStatusBusy(0) == v0.rState.in(Set("queued", "running")))
    and (muxStatusBusy(1) == v1.rState.in(Set("queued", "running")))

  // [Issue#4-7] master_get_transferred_count 在完成/错误后保持准确计数
  invariant invCountWindow =
    (v0.rState.in(Set("done_cpl", "done_err", "open")) implies muxGetTransferredCount(0) == v0.transferred)
    and (v1.rState.in(Set("done_cpl", "done_err", "open")) implies muxGetTransferredCount(1) == v1.transferred)

  // [Issue#4-5] 用户回调仅交付用户已使能的中断位
  invariant invUserIrqMask =
    (v0.lastEv == "cpl" implies v0.rState.in(Set("done_cpl", "open")))
    and (v0.lastEv == "err" implies v0.rState == "done_err")
    and (v1.lastEv == "cpl" implies v1.rState.in(Set("done_cpl", "open")))
    and (v1.lastEv == "err" implies v1.rState == "done_err")
    and (v0.rState == "done_err" and not(v0.irqErr) implies (v0.lastEv != "err" or MUT_ID != 8))

  // [REFINE] 双虚拟实例精化 i2c_abstract_bus 契约
  invariant invRefinesContract =
    absStateValid(vAbs(v0, hwBus == "open" and reqHolder == 0))
    and absStateValid(vAbs(v1, hwBus == "open" and reqHolder == 1))
    and refineOk

  pure def instStructOk(v: VInst): bool =
    (v.enabled implies v.inited)
    and (not(v.inited) implies (not(v.irqCpl) and not(v.irqErr) and v.rState == "none" and v.reqEpoch == 0))
    and (v.rState == "none" implies (v.transferred == 0 and v.savedCount == 0 and v.lastEv == "none" and not(v.cmdStart) and not(v.cmdStop) and v.reqEpoch == 0))
    and (v.rState != "none" implies v.reqEpoch.in(Set(1, 2)))
    and (v.rState == "done_cpl" implies (v.transferred == 1 and v.savedCount == 1 and not(v.cmdStart) and not(v.cmdStop) and v.lastEv != "err"))
    and (v.rState == "open" implies (v.enabled and v.transferred == 1 and v.savedCount == 1 and not(v.cmdStart) and not(v.cmdStop) and v.lastEv != "err"))
    and (v.rState == "done_err" implies (v.savedCount == v.transferred and not(v.cmdStart) and not(v.cmdStop) and v.lastEv != "cpl"))
    and (v.rState == "queued" implies (v.enabled and v.cmdStart and v.transferred == 0 and v.lastEv == "none"))
    and (v.rState == "running" implies (v.enabled and v.lastEv == "none"))

  // [STRUCT] 多路复用器与物理硬件结构不变式
  invariant invStructural =
    instStructOk(v0)
    and instStructOk(v1)
    and (hwEnabled iff (v0.enabled or v1.enabled))
    and ((v0.inited or v1.inited) iff (initedHolder != -1))
    and (initedHolder == 0 implies v0.inited)
    and (initedHolder == 1 implies v1.inited)
    and (reqHolder != -1 implies initedHolder == reqHolder)
    and (hwReqActive implies (
      (reqHolder == 0 and hwReqStop == v0.cmdStop and hwTransferred == v0.transferred)
      or (reqHolder == 1 and hwReqStop == v1.cmdStop and hwTransferred == v1.transferred)
    ))
    and (not(hwReqActive) implies not(hwReqStop))
    and ((v0.inited or v1.inited) implies (hwIrqCplEn and hwIrqErrEn))
    and (not(v0.inited) and not(v1.inited) implies (not(hwIrqCplEn) and not(hwIrqErrEn) and not(muxIrqCpl) and not(muxIrqErr) and hwBus == "idle" and hwTransferred == 0))
    and ((v0.rState == "open" or v1.rState == "open") iff (hwBus == "open" and not(hwReqActive)))
    and (hwBus == "open" implies (reqHolder != -1))
    and ((v0.rState == "running" and hwBus != "open") implies v0.cmdStart)
    and ((v1.rState == "running" and hwBus != "open") implies v1.cmdStart)
    and (staleStopPending implies (staleStopOwner.in(Set(0, 1)) and staleStopEpoch.in(Set(1, 2))))
    and (not(staleStopPending) implies (staleStopOwner == -1 and staleStopEpoch == 0))

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk
    and invNoDeadlock
    and invNoStaleTermination
    and invInternalIrqAlwaysOn
    and invMutualExclusion
    and invHwWireSafe
    and invStatusBusyMatch
    and invCountWindow
    and invUserIrqMask
    and invRefinesContract
    and invStructural

  pure def assignInst(v: VInst): bool =
    Set(false, true).exists(ini =>
    Set(false, true).exists(en =>
    Set(false, true).exists(ic =>
    Set(false, true).exists(ie =>
    Set("none", "queued", "running", "open", "done_cpl", "done_err").exists(rs =>
    Set(false, true).exists(cs =>
    Set(false, true).exists(cp =>
    0.to(1).exists(tr =>
    0.to(1).exists(sc =>
    Set("none", "cpl", "err").exists(ev =>
    0.to(2).exists(ep =>
      v == {
        inited: ini, enabled: en, irqCpl: ic, irqErr: ie, rState: rs,
        cmdStart: cs, cmdStop: cp, transferred: tr, savedCount: sc, lastEv: ev, reqEpoch: ep,
      }
    )))))))))))

  // [INDUCTIVE-APALACHE] Apalache 符号赋值版归纳不变式
  invariant invInductiveApalache =
    assignInst(v0)
    and assignInst(v1)
    and invInductive

  // [WIT-MUX-1] 见证：正常完成可达
  invariant noWitMuxCpl = not(v0.rState == "done_cpl" and v0.lastEv == "cpl")
  // [WIT-MUX-2] 见证：NAK/错误释放持有者并启动排队者可达
  invariant noWitMuxErr = not(v0.rState == "done_err" and v1.rState == "running")
  // [WIT-MUX-3] 见证：等待队列排队可达
  invariant noWitMuxQueued = not(waiter != -1)
  // [WIT-MUX-4] 见证：忙时拒绝重入可达
  invariant noWitMuxBusyReject = not(lastReject)
  // [WIT-MUX-5] 见证：回调后再次提交可达
  invariant noWitMuxCbResubmit = not(lastCbResubmit)

  // [LIVENESS-1] 弱公平下：每个运行中请求最终终止
  temporal propRunningFinishes =
    weakFair(actHwByte, (hwReqActive, hwTransferred))
    and weakFair(actHwFinishOk, (hwReqActive, reqHolder, waiter, v0, v1))
    and weakFair(actHwFinishErr, (hwReqActive, reqHolder, waiter, v0, v1))
    implies (
      always(v0.rState == "running" implies eventually(v0.rState != "running"))
      and always(v1.rState == "running" implies eventually(v1.rState != "running"))
    )

  // [LIVENESS-2] 弱公平下：持有者带 STOP 运行时排队实例必出队服务
  temporal propWaiterServed =
    weakFair(actHwByte, (hwReqActive, hwTransferred))
    and weakFair(actHwFinishOk, (hwReqActive, reqHolder, waiter, v0, v1))
    and weakFair(actHwFinishErr, (hwReqActive, reqHolder, waiter, v0, v1))
    implies always((hwReqActive and hwReqStop and waiter != -1) implies eventually(waiter == -1))
}

module multiplex_i2c {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 0).*
}

module mux_fixed_disStop_errStop {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = true, HW_ERR_AUTO_STOP = true, MUT_ID = 0).*
}

module mux_fixed_disStop_errOpen {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = true, HW_ERR_AUTO_STOP = false, MUT_ID = 0).*
}

module mux_fixed_disNone_errStop {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = true, MUT_ID = 0).*
}

module mux_prefix_legacy_v1 {
  import multiplex_i2c_core(MODE = "prefix_legacy_v1", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 0).*
}

module mux_current_legacy_v2 {
  import multiplex_i2c_core(MODE = "current_legacy_v2", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 0).*
}

module mux_mut1_no_internal_irq {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 1).*
}

module mux_mut2_no_release_on_stop {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 2).*
}

module mux_mut3_double_enqueue {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 3).*
}

module mux_mut4_queued_not_busy {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 4).*
}

module mux_mut5_zero_count_after_rel {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 5).*
}

module mux_mut6_queued_no_start {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 6).*
}

module mux_mut7_no_release_nak_nostop {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 7).*
}

module mux_mut8_unmasked_err_cb {
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 8).*
}
