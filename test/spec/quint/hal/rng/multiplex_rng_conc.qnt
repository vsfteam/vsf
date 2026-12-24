// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mux_rng_conc_fixed", "main": "multiplex_rng_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 17 / VSF spec"}, {"id": "hal_mux_rng_conc_current", "main": "multiplex_rng_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 17 / VSF spec"}, {"id": "hal_mux_rng_conc_mut_silent_fail", "main": "multiplex_rng_conc_mut_silent_fail", "expect": "violation", "invariants": ["invNoSilentFail"], "source": "VSF spec"}]}
module multiplex_rng_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (v0, prio 1) < EDA_HIGH (v1, prio 2) < ISR (prio 3)
  var lowPc: str
  var highPc: str

  var inited0: bool
  var inited1: bool
  var fieldGen0: int
  var fieldGen1: int
  var startGen0: int
  var startGen1: int
  var rState0: str
  var rState1: str
  var lastCbGen: int
  var lastFillGen: int

  var reqHolder: int
  var waiter: int
  var hwInited: bool
  var hwStarted: bool
  var hwReadyPending: bool
  var hwFillGen: int

  var violatedOverwrite: bool
  var violatedUseAfterFini: bool
  var violatedTornDelivery: bool
  var violatedMutex: bool
  var violatedSilentFail: bool

  var witD1CbResub: bool
  var witD2PreemptMidGen: bool
  var witD3DualPrioQueue: bool
  var witD4PendingWindow: bool
  var witFiniWhilePending: bool

  var isrPc: str
  var isrTarget: int
  var isrSnapGen: int
  var isrNext: int

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle", isrTarget' = -1, isrSnapGen' = 0, isrNext' = -1,
    inited0' = true, inited1' = true, fieldGen0' = 0, fieldGen1' = 0,
    startGen0' = 0, startGen1' = 0, rState0' = "none", rState1' = "none",
    lastCbGen' = 0, lastFillGen' = 0,
    reqHolder' = -1, waiter' = -1, hwInited' = true,
    hwStarted' = false, hwReadyPending' = false, hwFillGen' = 0,
    violatedOverwrite' = false, violatedUseAfterFini' = false,
    violatedTornDelivery' = false, violatedMutex' = false, violatedSilentFail' = false,
    witD1CbResub' = false, witD2PreemptMidGen' = false, witD3DualPrioQueue' = false,
    witD4PendingWindow' = false, witFiniWhilePending' = false,
  }

  // [C:multiplex_rng.c:169-172] genP1: unprotected request field writes
  action lowGenP1 = {
    all {
      canLowRun, lowPc == "idle", inited0,
      lowPc' = "gen2",
      highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = if (MODE == "current") nextG(fieldGen0) else fieldGen0,
      fieldGen1' = fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = if (MODE == "current") (violatedOverwrite or rState0.in(Set("queued", "running"))) else violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = (witD4PendingWindow or hwReadyPending),
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  pure def nextG(g: int): int = if (g == 2) 1 else g + 1

  // [C:multiplex_rng.c:176-190] genP2: vsf_protect(interrupt) region: reentry check + claim/enqueue
  action lowGenP2 = {
    val busy = (reqHolder == 0 or waiter == 0)
    val rejected = busy
    val hwBusy = (hwStarted or reqHolder != -1 or highPc == "gen3")
    val claimIdle = (not(rejected) and (if (MODE != "current") not(hwBusy) else reqHolder == -1))
    val enqueue = (not(rejected) and not(claimIdle) and waiter == -1 and reqHolder != 0)
    all {
      canLowRun, lowPc == "gen2",
      lowPc' = if (claimIdle) "gen3" else "idle",
      highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = if (MODE != "current" and not(rejected)) nextG(fieldGen0) else fieldGen0,
      fieldGen1' = fieldGen1,
      startGen0' = if (MODE != "current" and claimIdle) nextG(fieldGen0) else startGen0,
      startGen1' = startGen1,
      rState0' = if (claimIdle) "running" else if (enqueue) "queued" else rState0,
      rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = if (claimIdle) 0 else reqHolder,
      waiter' = if (enqueue) 0 else waiter,
      hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery,
      violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen,
      witD3DualPrioQueue' = (witD3DualPrioQueue or enqueue),
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:multiplex_rng.c:192-194] genP3: unprotected __m_rng_start_request
  action lowGenP3 = {
    all {
      canLowRun, lowPc == "gen3",
      lowPc' = "idle",
      highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwStarted' = true, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:multiplex_rng.c:140-155] finiP1: current clears init_mask only; fixed detaches req_m_rng/waiting_queue
  action lowFiniP1 = {
    val dang = (reqHolder == 0 or waiter == 0)
    val detach = (MODE != "current")
    val lastFini = not(inited1)
    all {
      canLowRun, lowPc == "idle", inited0,
      lowPc' = "fini2",
      highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = false, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = if (detach and dang) 0 else startGen0, startGen1' = startGen1,
      rState0' = if (detach and dang) "none" else rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = if (detach and reqHolder == 0) -1 else reqHolder,
      waiter' = if (detach and waiter == 0) -1 else waiter,
      hwInited' = hwInited,
      hwStarted' = if (detach and lastFini) false else hwStarted,
      hwReadyPending' = if (detach and lastFini) false else hwReadyPending,
      hwFillGen' = if (detach and lastFini) 0 else hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = (witFiniWhilePending or dang),
    }
  }

  // [C:multiplex_rng.c:145-147] finiP2: unprotected vsf_rng_fini
  action lowFiniP2 = {
    all {
      canLowRun, lowPc == "fini2",
      lowPc' = "idle",
      highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = inited1,
      hwStarted' = hwStarted, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:169-172-analogue] EDA_HIGH (v1) request, all three phases split identically
  action highGenP1 = {
    all {
      canHighRun, highPc == "idle", inited1,
      highPc' = "gen2",
      lowPc' = lowPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0,
      fieldGen1' = if (MODE == "current") nextG(fieldGen1) else fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = if (MODE == "current") (violatedOverwrite or rState1.in(Set("queued", "running"))) else violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = (witD2PreemptMidGen or lowPc.in(Set("gen2", "gen3", "fini2"))),
      witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = (witD4PendingWindow or hwReadyPending),
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  action highGenP2 = {
    val busy = (reqHolder == 1 or waiter == 1)
    val rejected = busy
    val hwBusy = (hwStarted or reqHolder != -1 or lowPc == "gen3")
    val claimIdle = (not(rejected) and (if (MODE != "current") not(hwBusy) else reqHolder == -1))
    val enqueue = (not(rejected) and not(claimIdle) and waiter == -1 and reqHolder != 1)
    all {
      canHighRun, highPc == "gen2",
      highPc' = if (claimIdle) "gen3" else "idle",
      lowPc' = lowPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0,
      fieldGen1' = if (MODE != "current" and not(rejected)) nextG(fieldGen1) else fieldGen1,
      startGen0' = startGen0,
      startGen1' = if (MODE != "current" and claimIdle) nextG(fieldGen1) else startGen1,
      rState0' = rState0,
      rState1' = if (claimIdle) "running" else if (enqueue) "queued" else rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = if (claimIdle) 1 else reqHolder,
      waiter' = if (enqueue) 1 else waiter,
      hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery,
      violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen,
      witD3DualPrioQueue' = (witD3DualPrioQueue or enqueue),
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  action highGenP3 = {
    all {
      canHighRun, highPc == "gen3",
      highPc' = "idle",
      lowPc' = lowPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwStarted' = true, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // Hardware fills the buffer of the started request
  action actHwGenerate = {
    val fillGen = if (reqHolder == 0) startGen0 else if (reqHolder == 1) startGen1 else 0
    all {
      hwStarted, not(hwReadyPending), (if (MODE != "current") true else reqHolder != -1), isrPc == "idle",
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = isrNext,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = true, hwFillGen' = fillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:78-79] isrP0: snapshot cb/param (fixed: protected, handles detached owner reqHolder==-1)
  action isrP0Snap = {
    val tgt = reqHolder
    val hasOwner = (tgt != -1)
    val snapGen = if (tgt == 0) fieldGen0 else if (tgt == 1) fieldGen1 else 0
    val fillGen = hwFillGen
    all {
      isrPc == "idle", hwReadyPending, (if (MODE != "current") true else reqHolder != -1),
      isrPc' = "deq", isrTarget' = tgt, isrSnapGen' = snapGen, isrNext' = -1,
      hwReadyPending' = false,
      violatedTornDelivery' = (violatedTornDelivery or (hasOwner and snapGen != fillGen)),
      violatedUseAfterFini' = (violatedUseAfterFini or (hasOwner and not(if (tgt == 0) inited0 else inited1))),
      lowPc' = lowPc, highPc' = highPc,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = startGen0, startGen1' = startGen1,
      rState0' = rState0, rState1' = rState1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwStarted' = hwStarted, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:82-86] isrP1: protected dequeue + req_m_rng release
  action isrP1Deq = {
    val tgt = isrTarget
    val nxt = waiter
    all {
      isrPc == "deq",
      isrPc' = "start", isrTarget' = isrTarget, isrNext' = nxt,
      rState0' = if (tgt == 0) "done" else if (nxt == 0) "running" else rState0,
      rState1' = if (tgt == 1) "done" else if (nxt == 1) "running" else rState1,
      reqHolder' = nxt, waiter' = -1,
      lowPc' = lowPc, highPc' = highPc, isrSnapGen' = isrSnapGen,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      startGen0' = if (tgt == 0) 0 else if (nxt == 0) fieldGen0 else startGen0,
      startGen1' = if (tgt == 1) 0 else if (nxt == 1) fieldGen1 else startGen1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:90-92] isrP2: unprotected __m_rng_start_request(next)
  action isrP2Start = {
    nondet hwReject = oneOf(Set(false, true))
    val nxt = isrNext
    val hasNext = (nxt != -1)
    val rejectNow = hasNext and (hwReject or not(hwInited))
    val rollback = rejectNow and (MODE == "fixed")
    val silentDrop = rejectNow and (MODE != "fixed")
    val started = hasNext and not(rejectNow)
    val stGen = if (nxt == 0) fieldGen0 else fieldGen1
    all {
      isrPc == "start",
      isrPc' = "cb",
      rState0' = if (rollback and nxt == 0) "done" else if (nxt == 0) "running" else rState0,
      rState1' = if (rollback and nxt == 1) "done" else if (nxt == 1) "running" else rState1,
      startGen0' = if (rollback and nxt == 0) 0 else if (started and nxt == 0) stGen else startGen0,
      startGen1' = if (rollback and nxt == 1) 0 else if (started and nxt == 1) stGen else startGen1,
      hwStarted' = started,
      lowPc' = lowPc, highPc' = highPc, isrTarget' = isrTarget, isrSnapGen' = isrSnapGen, isrNext' = -1,
      inited0' = inited0, inited1' = inited1,
      fieldGen0' = fieldGen0, fieldGen1' = fieldGen1,
      lastCbGen' = lastCbGen, lastFillGen' = lastFillGen,
      reqHolder' = if (rollback) -1 else reqHolder, waiter' = waiter,
      hwInited' = hwInited, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = (violatedSilentFail or silentDrop),
      witD1CbResub' = witD1CbResub,
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  // [C:94-96] isrP3: user callback; may reenter generate/fini phases (scenario D1)
  action isrP3Cb = {
    nondet cbAct = oneOf(Set("noop", "resub"))
    val tgt = isrTarget
    val hasOwner = (tgt != -1)
    val tgtRunning = if (tgt == 0) rState0 == "done" else if (tgt == 1) rState1 == "done" else false
    val resub = hasOwner and (cbAct == "resub") and tgtRunning
    val hwBusy = (hwStarted or reqHolder != -1 or lowPc == "gen3" or highPc == "gen3")
    val resubClaim = resub and (if (MODE != "current") not(hwBusy) else reqHolder == -1)
    val resubEnq = resub and not(resubClaim) and reqHolder != tgt and waiter == -1
    all {
      isrPc == "cb",
      isrPc' = "idle", isrTarget' = -1, isrSnapGen' = 0, isrNext' = -1,
      lastCbGen' = if (hasOwner) isrSnapGen else lastCbGen,
      lastFillGen' = if (hasOwner) hwFillGen else lastFillGen,
      fieldGen0' = if (resub and tgt == 0) nextG(fieldGen0) else fieldGen0,
      fieldGen1' = if (resub and tgt == 1) nextG(fieldGen1) else fieldGen1,
      startGen0' = if (resubClaim and tgt == 0) nextG(fieldGen0) else startGen0,
      startGen1' = if (resubClaim and tgt == 1) nextG(fieldGen1) else startGen1,
      rState0' = if (resubClaim and tgt == 0) "running" else if (resubEnq and tgt == 0) "queued" else rState0,
      rState1' = if (resubClaim and tgt == 1) "running" else if (resubEnq and tgt == 1) "queued" else rState1,
      reqHolder' = if (resubClaim) tgt else reqHolder,
      waiter' = if (resubEnq) tgt else waiter,
      hwStarted' = if (resubClaim) true else hwStarted,
      lowPc' = lowPc, highPc' = highPc,
      inited0' = inited0, inited1' = inited1,
      hwInited' = hwInited, hwReadyPending' = hwReadyPending, hwFillGen' = hwFillGen,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedTornDelivery' = violatedTornDelivery, violatedMutex' = violatedMutex,
      violatedSilentFail' = violatedSilentFail,
      witD1CbResub' = (witD1CbResub or resubClaim or resubEnq),
      witD2PreemptMidGen' = witD2PreemptMidGen, witD3DualPrioQueue' = witD3DualPrioQueue,
      witD4PendingWindow' = witD4PendingWindow,
      witFiniWhilePending' = witFiniWhilePending,
    }
  }

  action step = any {
    lowGenP1, lowGenP2, lowGenP3, lowFiniP1, lowFiniP2,
    highGenP1, highGenP2, highGenP3,
    actHwGenerate,
    isrP0Snap, isrP1Deq, isrP2Start, isrP3Cb,
  }

  // [D4/DR3] 交付的 cb/param 代次必须等于硬件填充 buffer 的代次
  invariant invNoTornDelivery = not(violatedTornDelivery)
  // [D2/R2] fini 后实例不得被 ISR 服务（含硬件就绪挂起窗口期间 fini）
  invariant invNoUseAfterFiniConc =
    not(violatedUseAfterFini)
    and (reqHolder != -1 implies (if (reqHolder == 0) inited0 else inited1))
    and (waiter != -1 implies (if (waiter == 0) inited0 else inited1))
  // [R1] 忙实例的字段不得在保护区外被覆写
  invariant invNoOverwriteConc = not(violatedOverwrite)
  // [D3] 单核三上下文交错下 req_m_rng/waiting_queue 互斥
  invariant invHwMutexConc =
    (waiter != -1 implies (waiter != reqHolder and (hwStarted or reqHolder != -1 or lowPc == "gen3" or highPc == "gen3")))
    and (rState0 == "running" iff (reqHolder == 0))
    and (rState1 == "running" iff (reqHolder == 1))
    and (rState0 == "queued" iff (waiter == 0))
    and (rState1 == "queued" iff (waiter == 1))
    and not(violatedMutex)
  // [R4] ISR 不得为已 fini 的实例提交硬件请求
  invariant invNoSilentFail = not(violatedSilentFail)

  invariant invAllConc =
    invNoTornDelivery
    and invNoUseAfterFiniConc
    and invNoOverwriteConc
    and invHwMutexConc
    and invNoSilentFail

  // [WIT-CONC-1] 见证 D1：回调内再次提交可达
  invariant noWitD1CbResub = not(witD1CbResub)
  // [WIT-CONC-2] 见证 D2：generate 两阶段间被高优/ISR 抢占可达
  invariant noWitD2PreemptMidGen = not(witD2PreemptMidGen)
  // [WIT-CONC-3] 见证 D3：双优先级 EDA 并发排队可达
  invariant noWitD3DualPrioQueue = not(witD3DualPrioQueue)
  // [WIT-CONC-4] 见证 D4：硬件就绪挂起窗口期间线程动作可达
  invariant noWitD4PendingWindow = not(witD4PendingWindow)
  // [WIT-CONC-5] 见证：在途/挂起期间 fini 可达
  invariant noWitFiniWhilePending = not(witFiniWhilePending)
}

module multiplex_rng_conc_current {
  import multiplex_rng_conc_core(MODE = "current").*
}

module multiplex_rng_conc_fixed {
  import multiplex_rng_conc_core(MODE = "fixed").*
}

module multiplex_rng_conc_mut_silent_fail {
  import multiplex_rng_conc_core(MODE = "mut_silent_fail").*
}
