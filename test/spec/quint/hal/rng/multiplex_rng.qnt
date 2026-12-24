// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mux_rng_fixed", "main": "rng_fixed", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 17 / VSF spec"}, {"id": "hal_mux_rng_prefix", "main": "multiplex_rng", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 17 / VSF spec"}, {"id": "hal_mux_rng_mut1_no_reentry", "main": "rng_mut1_no_reentry_check", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 17"}, {"id": "hal_mux_rng_mut2_release_no_serve", "main": "rng_mut2_release_no_serve_waiter", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 17"}, {"id": "hal_mux_rng_mut3_silent_start_fail", "main": "rng_mut3_silent_start_fail", "expect": "violation", "invariants": ["invNoDeadlock"], "source": "verification_records.md VSF spec"}, {"id": "hal_mux_rng_mut4_fini_no_guard", "main": "rng_mut4_fini_no_guard", "expect": "violation", "invariants": ["invNoUseAfterFini"], "source": "verification_records.md VSF spec"}, {"id": "hal_mux_rng_mut5_init_no_rollback", "main": "rng_mut5_init_no_rollback", "expect": "violation", "invariants": ["invInitMask"], "source": "source/hal/driver/common/rng/multiplex_rng.c"}]}
module multiplex_rng_core {
  const MODE: str
  const MUT_ID: int

  pure def nextGen(g: int): int = if (g == 2) 1 else g + 1

  type VInst = {
    inited: bool,
    rState: str,
    fieldGen: int,
    startGen: int,
    lastCbGen: int,
    lastFillGen: int,
  }

  var v0: VInst
  var v1: VInst
  var reqHolder: int
  var waiter: int
  var hwInited: bool
  var hwStarted: bool
  var hwReadyPending: bool
  var hwFillGen: int
  var startFailed: bool
  var stalled: bool
  var lastReject: bool
  var violatedOverwrite: bool
  var violatedUseAfterFini: bool
  var violatedCbMatch: bool
  var violatedMutex: bool

  pure val EMPTY_INST: VInst = {
    inited: false,
    rState: "none",
    fieldGen: 0,
    startGen: 0,
    lastCbGen: 0,
    lastFillGen: 0,
  }

  pure def getInst(i: int, a: VInst, b: VInst): VInst = if (i == 0) a else b

  pure def instTypeOk(v: VInst): bool =
    v.inited.in(Set(false, true))
    and v.rState.in(Set("none", "queued", "running", "done"))
    and v.fieldGen.in(0.to(2))
    and v.startGen.in(0.to(2))
    and v.lastCbGen.in(0.to(2))
    and v.lastFillGen.in(0.to(2))

  action init = all {
    v0' = EMPTY_INST,
    v1' = EMPTY_INST,
    reqHolder' = -1,
    waiter' = -1,
    hwInited' = false,
    hwStarted' = false,
    hwReadyPending' = false,
    hwFillGen' = 0,
    startFailed' = false,
    stalled' = false,
    lastReject' = false,
    violatedOverwrite' = false,
    violatedUseAfterFini' = false,
    violatedCbMatch' = false,
    violatedMutex' = false,
  }

  // [C:multiplex_rng.c:154-191] vsf_multiplex_rng_init
  action actInit(i: int): bool = {
    nondet hwInitFail = oneOf(Set(false, true))
    val vi = getInst(i, v0, v1)
    val firstInit = (not(v0.inited) and not(v1.inited))
    val failAllowed = (firstInit and MODE == "fixed" and (MUT_ID == 0 or MUT_ID == 5))
    val rollbackFail = (failAllowed and hwInitFail and MUT_ID != 5)
    val leakedFail = (failAllowed and hwInitFail and MUT_ID == 5)
    val nextVi = if (rollbackFail) vi else { ...vi, inited: true }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    all {
      not(vi.inited),
      if (failAllowed) true else not(hwInitFail),
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = reqHolder,
      waiter' = waiter,
      hwInited' = (hwInited or (firstInit and not(rollbackFail) and not(leakedFail))),
      hwStarted' = hwStarted,
      hwReadyPending' = hwReadyPending,
      hwFillGen' = hwFillGen,
      startFailed' = startFailed,
      stalled' = stalled,
      lastReject' = (rollbackFail or leakedFail),
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedCbMatch' = violatedCbMatch,
      violatedMutex' = violatedMutex,
    }
  }

  // [C:multiplex_rng.c:132-160] vsf_multiplex_rng_fini:
  // current clears init_mask bit only (defect R2); fixed detaches req_m_rng / waiting_queue
  action actFini(i: int): bool = {
    val vi = getInst(i, v0, v1)
    val detach = (MODE == "fixed" and MUT_ID != 4)
    val wasInService = vi.rState.in(Set("running", "queued"))
    val nextVi =
      if (detach and wasInService) {
        ...vi,
        inited: false,
        rState: if (vi.lastCbGen == 0) "none" else "done",
        fieldGen: if (vi.lastCbGen == 0) 0 else vi.fieldGen,
        startGen: 0,
      } else {
        ...vi,
        inited: false,
      }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    val lastFini = (if (i == 0) not(v1.inited) else not(v0.inited))
    all {
      vi.inited,
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = if (detach and reqHolder == i) -1 else reqHolder,
      waiter' = if (detach and waiter == i) -1 else waiter,
      hwInited' = if (lastFini) false else hwInited,
      hwStarted' = if (detach and lastFini) false else hwStarted,
      hwReadyPending' = if (detach and lastFini) false else hwReadyPending,
      hwFillGen' = if (detach and lastFini) 0 else hwFillGen,
      startFailed' = startFailed,
      stalled' = stalled,
      lastReject' = false,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedCbMatch' = violatedCbMatch,
      violatedMutex' = violatedMutex,
    }
  }

  // [C:multiplex_rng.c:159-210] vsf_multiplex_rng_generate_request:
  // current writes request fields BEFORE reentry check (defect R1);
  // fixed checks reentry under protect before writing fields and releases slot on HW start error (R4)
  action actGenerate(i: int): bool = {
    nondet hwFail = oneOf(Set(false, true))
    val vi = getInst(i, v0, v1)
    val busy = (reqHolder == i or waiter == i)
    val checkFirst = (MODE == "fixed")
    val rejected = busy and (MUT_ID != 1)
    val hwFree = if (MODE == "fixed" and MUT_ID != 4) not(hwStarted) else (reqHolder == -1)
    val claimIdle = (not(rejected) and hwFree)
    val recoverFail = (claimIdle and MODE == "fixed" and MUT_ID == 0 and hwFail)
    val canEnq = not(hwFree) and (if (MUT_ID == 1) true else (reqHolder != i))
    val enqueue = (not(rejected) and not(claimIdle) and waiter == -1 and canEnq)
    val silentFail = (claimIdle and MODE == "fixed" and MUT_ID == 3)
    val fieldsWritten = if (checkFirst) (not(rejected) and not(recoverFail)) else true
    val newGen = nextGen(vi.fieldGen)
    val effGen = newGen
    val overwriteBad = (busy and not(checkFirst) and fieldsWritten)
    val nextVi =
      if (not(fieldsWritten)) vi
      else {
        ...vi,
        fieldGen: effGen,
        startGen: if (claimIdle) effGen else vi.startGen,
        rState: if (claimIdle) "running" else if (enqueue) "queued" else vi.rState,
      }
    val nextV0 = if (i == 0) nextVi else v0
    val nextV1 = if (i == 1) nextVi else v1
    all {
      vi.inited,
      rejected or claimIdle or enqueue,
      if (MODE == "fixed" and MUT_ID == 0 and claimIdle) true else not(hwFail),
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = if (claimIdle and not(recoverFail)) i else reqHolder,
      waiter' = if (enqueue) i else waiter,
      hwInited' = hwInited,
      hwStarted' = if (claimIdle and not(silentFail) and not(recoverFail)) true else hwStarted,
      hwReadyPending' = hwReadyPending,
      hwFillGen' = hwFillGen,
      startFailed' = (startFailed or silentFail),
      stalled' = (stalled or silentFail),
      lastReject' = (rejected or recoverFail),
      violatedOverwrite' = (violatedOverwrite or (overwriteBad and effGen != vi.fieldGen)),
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedCbMatch' = violatedCbMatch,
      violatedMutex' = (violatedMutex or (enqueue and MUT_ID == 1 and reqHolder == i)),
    }
  }

  // [C:__m_rng_start_request] hardware fills buffer captured at start (gen = startGen)
  action actHwGenerate = {
    val h = reqHolder
    val vh = getInst(if (h == -1) 0 else h, v0, v1)
    all {
      hwStarted,
      not(hwReadyPending),
      not(startFailed),
      if (MODE == "fixed" and MUT_ID != 4) true else (h != -1),
      v0' = v0,
      v1' = v1,
      reqHolder' = reqHolder,
      waiter' = waiter,
      hwInited' = hwInited,
      hwStarted' = hwStarted,
      hwReadyPending' = true,
      hwFillGen' = if (h != -1) vh.startGen else 0,
      startFailed' = startFailed,
      stalled' = stalled,
      lastReject' = false,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = violatedUseAfterFini,
      violatedCbMatch' = violatedCbMatch,
      violatedMutex' = violatedMutex,
    }
  }

  // [C:__rng_on_ready_handler] ISR completion:
  // snapshots cb/param under protect, skips callback if owner detached by fini, serves next waiter
  action actHwReady = {
    val h = reqHolder
    val hasOwner = (h != -1)
    val vh = getInst(if (hasOwner) h else 0, v0, v1)
    val snapGen = if (hasOwner) vh.fieldGen else 0
    val serveNext = (MUT_ID != 2)
    val hasNext = serveNext and (waiter != -1)
    val wInst = getInst(if (hasNext) waiter else 0, v0, v1)
    val nextVh =
      if (not(hasOwner)) vh
      else { ...vh,
        rState: "done",
        startGen: 0,
        lastCbGen: if (vh.fieldGen == 0) vh.lastCbGen else snapGen,
        lastFillGen: if (vh.fieldGen == 0) vh.lastFillGen else hwFillGen,
      }
    val nextVw = if (hasNext) { ...wInst, rState: "running", startGen: wInst.fieldGen } else wInst
    val nextV0 =
      if (hasOwner and h == 0) nextVh
      else if (hasNext and waiter == 0) nextVw
      else v0
    val nextV1 =
      if (hasOwner and h == 1) nextVh
      else if (hasNext and waiter == 1) nextVw
      else v1
    val cbBad = (hasOwner and vh.fieldGen != 0 and snapGen != hwFillGen)
    all {
      hwReadyPending,
      if (MODE == "fixed" and MUT_ID != 4) true else hasOwner,
      v0' = nextV0,
      v1' = nextV1,
      reqHolder' = if (hasNext) waiter else -1,
      waiter' = if (serveNext) -1 else waiter,
      hwInited' = hwInited,
      hwStarted' = hasNext,
      hwReadyPending' = false,
      hwFillGen' = 0,
      startFailed' = startFailed,
      stalled' = (stalled or (not(serveNext) and waiter != -1)),
      lastReject' = false,
      violatedOverwrite' = violatedOverwrite,
      violatedUseAfterFini' = (violatedUseAfterFini or (hasOwner and not(vh.inited)) or (hasNext and not(wInst.inited))),
      violatedCbMatch' = (violatedCbMatch or cbBad),
      violatedMutex' = violatedMutex,
    }
  }

  action step = any {
    actInit(0),
    actInit(1),
    actFini(0),
    actFini(1),
    actGenerate(0),
    actGenerate(1),
    actHwGenerate,
    actHwReady,
  }

  invariant invTypeOk =
    instTypeOk(v0)
    and instTypeOk(v1)
    and reqHolder.in(Set(-1, 0, 1))
    and waiter.in(Set(-1, 0, 1))
    and hwInited.in(Set(false, true))
    and hwStarted.in(Set(false, true))
    and hwReadyPending.in(Set(false, true))
    and hwFillGen.in(0.to(2))
    and startFailed.in(Set(false, true))
    and stalled.in(Set(false, true))
    and lastReject.in(Set(false, true))
    and violatedOverwrite.in(Set(false, true))
    and violatedUseAfterFini.in(Set(false, true))
    and violatedCbMatch.in(Set(false, true))
    and violatedMutex.in(Set(false, true))

  // [R-MUTEX] req_m_rng / waiting_queue 互斥与一致性
  invariant invMutex =
    (not(hwStarted) implies (reqHolder == -1 and waiter == -1))
    and (reqHolder != -1 implies hwStarted)
    and (waiter != -1 implies (waiter != reqHolder and hwStarted))
    and ((v0.rState == "running") iff (reqHolder == 0))
    and ((v1.rState == "running") iff (reqHolder == 1))
    and ((v0.rState == "queued") iff (waiter == 0))
    and ((v1.rState == "queued") iff (waiter == 1))
    and not(violatedMutex)

  // [R1] 重入被拒（VSF_ERR_FAIL）不得覆写在途/排队请求的 buffer/num/param/on_ready_cb
  invariant invNoOverwriteOnReject = not(violatedOverwrite)

  // [R2] fini 后实例不得仍被 req_m_rng / waiting_queue 引用并被 ISR 服务
  invariant invNoUseAfterFini =
    (reqHolder != -1 implies getInst(reqHolder, v0, v1).inited)
    and (waiter != -1 implies getInst(waiter, v0, v1).inited)
    and not(violatedUseAfterFini)

  // [R3] 交付给用户回调的 cb/param 代次必须与硬件实际填充的 buffer 代次一致
  invariant invCbBufferMatch = not(violatedCbMatch)

  // [Issue#2-class] release 构建静默忽略 vsf_rng_generate_request 失败不得挂死持有者与队列
  invariant invNoDeadlock = not(stalled)

  // [STRUCT] init_mask 与物理硬件 init 对账
  invariant invInitMask =
    (hwInited iff (v0.inited or v1.inited))
    and (startFailed implies stalled)
    and (hwReadyPending implies hwStarted)

  pure def instStructOk(v: VInst): bool =
    (not(v.inited) implies (v.rState.in(Set("none", "done")) and v.startGen == 0 and (v.rState == "none" implies (v.fieldGen == 0 and v.lastCbGen == 0 and v.lastFillGen == 0))))
    and (v.rState == "none" implies (v.startGen == 0 and v.lastCbGen == 0 and v.lastFillGen == 0))
    and (v.rState == "running" implies (v.startGen != 0 and v.fieldGen != 0))
    and (v.rState == "done" implies (v.lastCbGen != 0 and v.lastFillGen != 0 and v.startGen == 0))
    and (v.rState == "queued" implies (v.startGen == 0 and v.fieldGen != 0))

  invariant invStructural =
    instStructOk(v0)
    and instStructOk(v1)
    and (reqHolder != -1 implies hwStarted)
    and (hwFillGen != 0 implies hwReadyPending)

  invariant invInductive =
    invTypeOk
    and invMutex
    and invNoOverwriteOnReject
    and invNoUseAfterFini
    and invCbBufferMatch
    and invNoDeadlock
    and invInitMask
    and invStructural

  // [WIT-RNG-1] 见证：正常完成（含回调交付）可达
  invariant noWitRngCpl = not(v0.rState == "done" and v0.lastCbGen != 0)
  // [WIT-RNG-2] 见证：排队可达
  invariant noWitRngQueued = not(waiter != -1)
  // [WIT-RNG-3] 见证：忙拒绝（VSF_ERR_FAIL）可达
  invariant noWitRngReject = not(lastReject)
  // [WIT-RNG-4] 见证：完成后同一实例再次提交（流式续采）可达
  invariant noWitRngResub = not(v0.rState == "running" and v0.lastCbGen != 0)
  // [WIT-RNG-5] 见证：硬件就绪挂起窗口（ISR 未进入）可达
  invariant noWitRngPendingWindow = not(hwReadyPending)
}

module multiplex_rng {
  import multiplex_rng_core(MODE = "current", MUT_ID = 0).*
}

module rng_fixed {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 0).*
}

module rng_mut1_no_reentry_check {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 1).*
}

module rng_mut2_release_no_serve_waiter {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 2).*
}

module rng_mut3_silent_start_fail {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 3).*
}

module rng_mut4_fini_no_guard {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 4).*
}

module rng_mut5_init_no_rollback {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 5).*
}
