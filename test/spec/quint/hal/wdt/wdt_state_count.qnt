// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_wdt_state_count_reach", "main": "wdt_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 12"}, {"id": "hal_wdt_state_count_inv", "main": "wdt_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 12"}]}
// WDT 契约小界状态数对账探针（判据 3）
module wdt_state_count {
  import wdt_contract_core(MUT_ID = 0, P_DISABLE_ERR = true).* from "./wdt_contract"

  // 小界子模型：固定模式（早唤醒关、不复位关）、disable 关闭
  action stepSmall = any {
    actInit,
    actEnable,
    actFeed,
    actTick,
    actExpire,
  }

  // [COUNT-PROBE] 小界状态数比对不变式（固定模式与能力位形状约束）
  invariant invSmallInductive =
    invInductive
    and (not(inited) implies (not(wdtOn) and tick == 0 and not(earlyFired) and not(resetFired)))
    and (not(inited) implies not(disableClaimedOk))
    and (not(fedAtExpiry))
    and (disableClaimedOk implies not(wdtOn))
    and (wdtOn implies flagOr(flagNot(resetFired), modeResetNone))
    and not(lastReject)

  // 不变式域全赋值探针：initAllInv 枚举 invSmallInductive 兼容的初态全集，stepNoop 恒等
  action initAllInv = {
    nondet ini = oneOf(Set(false, true))
    nondet on = oneOf(Set(false, true))
    nondet t = oneOf(0.to(MAX_TICK))
    nondet me = oneOf(Set(false, true))
    nondet mr = oneOf(Set(false, true))
    nondet ef = oneOf(Set(false, true))
    nondet rf = oneOf(Set(false, true))
    nondet dco = oneOf(Set(false, true))
    nondet cd = oneOf(Set(false, true))
    all {
      inited' = ini,
      wdtOn' = on,
      tick' = t,
      modeEarly' = me,
      modeResetNone' = mr,
      earlyFired' = ef,
      resetFired' = rf,
      disableClaimedOk' = dco,
      fedAtExpiry' = false,
      capDisable' = cd,
      paramViolation' = false,
      lastReject' = false,
      invSmallInductive,
    }
  }

  action stepNoop = all {
    inited' = inited, wdtOn' = wdtOn, tick' = tick,
    modeEarly' = modeEarly, modeResetNone' = modeResetNone,
    earlyFired' = earlyFired, resetFired' = resetFired,
    disableClaimedOk' = disableClaimedOk, fedAtExpiry' = fedAtExpiry, capDisable' = capDisable,
    paramViolation' = paramViolation, lastReject' = lastReject,
  }
}
