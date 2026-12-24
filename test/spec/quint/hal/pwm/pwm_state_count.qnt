// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_pwm_state_count_reach", "main": "pwm_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 10"}, {"id": "hal_pwm_state_count_inv", "main": "pwm_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 10"}]}
module pwm_state_count {
  // PWM 小界状态数对账探针(判据 3): 可达态 vs invSmallInductive 域
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 0).* from "./pwm_contract"

  // 固定见证明细的小界子模型
  action stepSmall = any {
    actInit,
    actFini,
    actEnable,
    actDisable,
    actSet(0),
    actSet(1),
  }

  // [COUNT-PROBE] 小界状态数比对不变式
  invariant invSmallInductive =
    invInductive
    and not(lastSetErr)
    and (ch0.cfgPeriod != 0 implies ch0.cfgPeriod == period)
    and (ch1.cfgPeriod != 0 implies ch1.cfgPeriod == period)
    and (ch0.configured implies ch0.pulse <= period)
    and (ch1.configured implies ch1.pulse <= period)

  action initAllInv = {
    nondet en = oneOf(Set(false, true))
    nondet fr = oneOf(1.to(4))
    nondet p = oneOf(0.to(P_MAX))
    nondet c0f = oneOf(Set(false, true))
    nondet c0s = oneOf(Set(false, true))
    nondet c0p = oneOf(0.to(P_MAX))
    nondet c0g = oneOf(0.to(P_MAX))
    nondet c1f = oneOf(Set(false, true))
    nondet c1s = oneOf(Set(false, true))
    nondet c1p = oneOf(0.to(P_MAX))
    nondet c1g = oneOf(0.to(P_MAX))
    val a0 = { configured: c0f, started: c0s, pulse: c0p, cfgPeriod: c0g }
    val a1 = { configured: c1f, started: c1s, pulse: c1p, cfgPeriod: c1g }
    all {
      life' = "inited",
      enLatch' = en,
      freq' = fr,
      period' = p,
      ch0' = a0,
      ch1' = a1,
      lastSetErr' = false,
      lastAutoStart' = false,
      unitViolation' = false,
      dutyViolation' = false,
      isrViolation' = false,
      chTypeOk(a0),
      chTypeOk(a1),
      // 结构约束(与 invInductive 逐条对应)
      ((a0.configured or a1.configured) implies p != 0),
      ((p == 0) implies (not(a0.configured) and not(a1.configured) and a0.cfgPeriod == 0 and a1.cfgPeriod == 0 and not(a0.started) and not(a1.started))),
      (a0.started == (en and a0.configured)),
      (a1.started == (en and a1.configured)),
      (a0.started implies a0.cfgPeriod == p),
      (a1.started implies a1.cfgPeriod == p),
      (a0.configured implies (a0.pulse <= a0.cfgPeriod and a0.cfgPeriod == p)),
      (a1.configured implies (a1.pulse <= a1.cfgPeriod and a1.cfgPeriod == p)),
      (not(a0.configured) implies a0.cfgPeriod == 0),
      (not(a1.configured) implies a1.cfgPeriod == 0),
      (a0.configured implies (a0.cfgPeriod == p or a1.configured)),
      (a1.configured implies (a1.cfgPeriod == p or a0.configured)),
    }
  }

  action stepNoop = all {
    life' = life, enLatch' = enLatch, freq' = freq, period' = period,
    ch0' = ch0, ch1' = ch1,
    lastSetErr' = lastSetErr, lastAutoStart' = lastAutoStart,
    unitViolation' = unitViolation, dutyViolation' = dutyViolation,
    isrViolation' = isrViolation,
  }
}
