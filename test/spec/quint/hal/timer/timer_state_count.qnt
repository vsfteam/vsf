// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_timer_state_count_reach", "main": "timer_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 9"}, {"id": "hal_timer_state_count_inv", "main": "timer_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 9"}]}
module timer_state_count {
  // TIMER 小界状态数对账探针(判据 3): 可达态 vs invSmallInductive 域
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 0).* from "./timer_contract"

  // 固定见证明细的小界子模型(剥离 irq 使能抖动与 reject/clear 见证)
  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actTick,
    actIsrOvf,
    actSetPeriod,
    actSetCounter,
    actChannelConfig,
    actChannelStart,
    actChannelStop,
    actRequestStart,
    actRequestStop,
  }

  // [COUNT-PROBE] 小界状态数比对不变式
  invariant invSmallInductive =
    invInductive
    and not(lastClearNonzero)
    and (setPend implies setValue <= period)
    and (chRunning implies chCfgd)

  action initAllInv = {
    nondet li = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet p = oneOf(1.to(MAX_P))
    nondet c = oneOf(0.to(MAX_P))
    nondet os = oneOf(Set(false, true))
    nondet rt = oneOf(Set(false, true))
    nondet oss = oneOf(Set(false, true))
    nondet ie = oneOf(Set(false, true))
    nondet pd = oneOf(Set(false, true))
    nondet cc = oneOf(Set(false, true))
    nondet pl = oneOf(0.to(MAX_P))
    nondet cr = oneOf(Set(false, true))
    nondet ra = oneOf(Set(false, true))
    nondet ri = oneOf(0.to(L))
    nondet sv = oneOf(0.to(MAX_P))
    nondet sp = oneOf(Set(false, true))
    nondet wp = oneOf(Set(false, true))
    all {
      life' = li, period' = p, counter' = c, oneshot' = os,
      runningTimer' = rt, oneshotStopped' = oss,
      irqEn' = ie, pending' = pd, lastEv' = "none",
      chCfgd' = cc, pulse' = pl, chRunning' = cr,
      reqActive' = ra, reqIdx' = ri, reqOwned' = ra,
      setValue' = sv, setPend' = sp, wrapPending' = wp,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = false, reqViolation' = false, countViolation' = false,
      apiBusy' = false,
      // 结构约束(与 invInductive 逐条对应, 生成不变式域)
      (li == "uninit" implies (not(cc) and not(cr) and not(ra) and not(pd) and not(rt) and not(ie))),
      (rt implies li == "enabled"),
      (not(wp) implies c <= p),
      (wp implies c <= MAX_P),
      (sv <= p),
      (sp implies sv <= p),
      (oss implies not(rt)),
      (ra implies cc),
      (cr implies cc),
      (ri <= L),
      (cc implies pl <= p or wp),
      (pd implies li == "enabled"),
      (not(P_SETPERIOD_KEEP) implies not(wp)),
    }
  }

  action stepNoop = all {
    life' = life, period' = period, counter' = counter, oneshot' = oneshot,
    runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
    irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
    chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
    reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
    setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
    lastClearNonzero' = lastClearNonzero, lastReqStop' = lastReqStop,
    irqViolation' = irqViolation, reqViolation' = reqViolation, countViolation' = countViolation,
    apiBusy' = apiBusy,
  }
}
