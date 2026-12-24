// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mux_rng_state_count_reach", "main": "multiplex_rng_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 17 / VSF spec"}, {"id": "hal_mux_rng_state_count_inv", "main": "multiplex_rng_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 17"}]}
module multiplex_rng_state_count {
  import multiplex_rng_core(MODE = "fixed", MUT_ID = 0).* from "./multiplex_rng"

  // 小界子模型：禁用 fini 与忙拒绝路径，聚焦 claim/enqueue/complete 生命周期
  action stepSmall = any {
    actInit(0),
    actGenerate(0),
    actHwGenerate,
    actHwReady,
  }

  // [COUNT-PROBE] 小界状态数比对不变式（固定无静默失败、无挂起窗口残留）
  invariant invSmallInductive =
    invInductive
    and not(startFailed)
    and not(stalled)
    and (hwFillGen != 0 implies hwReadyPending)
    and (v0.lastCbGen != 0 implies v0.rState != "none")
    and (v1.lastCbGen != 0 implies v1.rState != "none")
    and (v0.lastFillGen != 0 implies v0.lastCbGen != 0)
    and (v1.lastFillGen != 0 implies v1.lastCbGen != 0)
    and (v1.rState == "none" and v1.fieldGen == 0 and v1.startGen == 0 and v1.lastCbGen == 0 and v1.lastFillGen == 0)
    and (waiter == -1)
    and (reqHolder != 1)
    and (hwStarted implies (getInst(reqHolder, v0, v1).startGen != 0))

  // 不变式域枚举：任意满足 invSmallInductive 的状态（含历史残值）
  action initAllInv = {
    nondet i0 = oneOf(Set(false, true))
    nondet r0 = oneOf(Set("none", "queued", "running", "done"))
    nondet f0 = oneOf(0.to(2))
    nondet s0 = oneOf(0.to(2))
    nondet c0 = oneOf(0.to(2))
    nondet fl0 = oneOf(0.to(2))
    val i1 = false
    val r1 = "none"
    val f1 = 0
    val s1 = 0
    val c1 = 0
    val fl1 = 0
    nondet rh = oneOf(Set(-1, 0))
    val w = -1
    nondet hs = oneOf(Set(false, true))
    nondet hrp = oneOf(Set(false, true))
    nondet hfg = oneOf(0.to(2))
    val a0 = { inited: i0, rState: r0, fieldGen: f0, startGen: s0, lastCbGen: c0, lastFillGen: fl0 }
    val a1 = { inited: i1, rState: r1, fieldGen: f1, startGen: s1, lastCbGen: c1, lastFillGen: fl1 }
    all {
      v0' = a0,
      v1' = a1,
      reqHolder' = rh,
      waiter' = w,
      hwInited' = true,
      hwStarted' = hs,
      hwReadyPending' = hrp,
      hwFillGen' = hfg,
      startFailed' = false,
      stalled' = false,
      lastReject' = false,
      violatedOverwrite' = false,
      violatedUseAfterFini' = false,
      violatedCbMatch' = false,
      violatedMutex' = false,
      invSmallInductive,
    }
  }

  action stepNoop = all {
    v0' = v0, v1' = v1, reqHolder' = reqHolder, waiter' = waiter,
    hwInited' = hwInited, hwStarted' = hwStarted, hwReadyPending' = hwReadyPending,
    hwFillGen' = hwFillGen, startFailed' = startFailed, stalled' = stalled,
    lastReject' = lastReject,
    violatedOverwrite' = violatedOverwrite,
    violatedUseAfterFini' = violatedUseAfterFini,
    violatedCbMatch' = violatedCbMatch,
    violatedMutex' = violatedMutex,
  }
}
