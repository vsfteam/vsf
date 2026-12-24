// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["wdt_mut4_accept_zero_timeout"], "entries": [{"id": "hal_wdt_contract", "main": "wdt_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 12 / HAL spec"}, {"id": "hal_wdt_ind", "main": "wdt_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductiveApalache", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}, {"id": "hal_wdt_opt_disable_always_ok", "main": "wdt_opt_disable_always_ok", "expect": "violation", "invariants": ["invW3DisableTruthful"], "source": "verification_records.md HAL spec"}, {"id": "hal_wdt_mut1_enable_without_init", "main": "wdt_mut1_enable_without_init", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 12"}, {"id": "hal_wdt_mut2_feed_at_expiry", "main": "wdt_mut2_feed_at_expiry", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 12"}, {"id": "hal_wdt_mut3_disable_ignores_cap", "main": "wdt_mut3_disable_ignores_capability", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 12"}]}
// WDT 契约（vsf_template_wdt.h + wdt_common.c + wdt_template.inc）
// 窗口界 MAX_TICK=2（实现为硬件分频器，任意窗口平移）；tick==MAX_TICK 即到期
module wdt_contract_core {
  const MUT_ID: int
  // 契约选项：true=disable 在 capability.support_disable=0 时必须失败且 WDT 保持运行（推荐契约）
  //           false=现行模板行为（wdt_template.inc 默认能力位、RP2040 wdt.c:122-128 等：一律返回 fsm_rt_cpl）
  const P_DISABLE_ERR: bool

  pure val MAX_TICK: int = 2

  var inited: bool
  var wdtOn: bool
  var tick: int
  var modeEarly: bool
  var modeResetNone: bool
  var earlyFired: bool
  var resetFired: bool
  // disable 返回成功（fsm_rt_cpl）且停机
  var disableClaimedOk: bool
  // 到期时刻（tick==MAX_TICK）喂狗仍清窗口
  var fedAtExpiry: bool
  // capability.support_disable（vsf_template_wdt.h:404）
  var capDisable: bool
  // 负向/越界输入违例与干净拒绝观测位
  var paramViolation: bool
  var lastReject: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def flagNot(a: bool): bool = not(a)
  pure def flagImplies(a: bool, b: bool): bool = a implies b
  pure def intsEq(a: int, b: int): bool = a == b
  pure def intsLe(a: int, b: int): bool = a <= b

  // 根初态：未 init
  action init = {
    nondet cd = oneOf(Set(false, true))
    all {
      inited' = false,
      wdtOn' = false,
      tick' = 0,
      modeEarly' = false,
      modeResetNone' = false,
      earlyFired' = false,
      resetFired' = false,
      disableClaimedOk' = false,
      fedAtExpiry' = false,
      capDisable' = cd,
      paramViolation' = false,
      lastReject' = false,
    }
  }

  // vsf_wdt_init（vsf_template_wdt.h:454）：写入 mode/isr 配置
  action actInit: bool = {
    nondet me = oneOf(Set(false, true))
    nondet mr = oneOf(Set(false, true))
    all {
      not(inited),
      inited' = true,
      modeEarly' = me,
      modeResetNone' = mr,
      wdtOn' = false,
      tick' = 0,
      earlyFired' = false,
      resetFired' = false,
      disableClaimedOk' = false,
      fedAtExpiry' = fedAtExpiry,
      capDisable' = capDisable,
      paramViolation' = paramViolation,
      lastReject' = false,
    }
  }

  // vsf_wdt_enable（vsf_template_wdt.h:473：FSM_RT_CPL / fsm_rt_on_going；模型取一步完成等价）
  action actEnable: bool =
    all {
      flagOr(inited, MUT_ID == 1),
      not(wdtOn),
      not(resetFired),
      wdtOn' = true,
      tick' = 0,
      inited' = inited, modeEarly' = modeEarly, modeResetNone' = modeResetNone,
      earlyFired' = earlyFired, resetFired' = resetFired,
      disableClaimedOk' = false, fedAtExpiry' = fedAtExpiry, capDisable' = capDisable,
      paramViolation' = paramViolation, lastReject' = false,
    }

  // vsf_wdt_feed（vsf_template_wdt.h:538）：清窗口；到期时刻（tick==MAX_TICK）喂狗无效——超时已闩锁
  action actFeed: bool = {
    val atExpiry = (tick == MAX_TICK)
    val window = if (MUT_ID == 2) 0 else tick
    all {
      wdtOn,
      not(resetFired),
      flagImplies(atExpiry, MUT_ID == 2),
      tick' = window,
      fedAtExpiry' = flagOr(fedAtExpiry, flagAnd(atExpiry, MUT_ID == 2)),
      inited' = inited, wdtOn' = wdtOn,
      modeEarly' = modeEarly, modeResetNone' = modeResetNone,
      earlyFired' = earlyFired, resetFired' = resetFired,
      disableClaimedOk' = disableClaimedOk, capDisable' = capDisable,
      paramViolation' = paramViolation, lastReject' = false,
    }
  }

  // 看门狗计数：早唤醒（EARLY_WAKEUP）在到期前一 tick 触发 ISR
  action actTick: bool = {
    val nextTick = tick + 1
    val fireEarly = flagAnd(modeEarly, intsEq(nextTick, MAX_TICK))
    all {
      wdtOn,
      not(resetFired),
      tick < MAX_TICK,
      tick' = nextTick,
      earlyFired' = flagOr(earlyFired, fireEarly),
      inited' = inited, wdtOn' = wdtOn,
      modeEarly' = modeEarly, modeResetNone' = modeResetNone,
      resetFired' = resetFired,
      disableClaimedOk' = disableClaimedOk, fedAtExpiry' = fedAtExpiry, capDisable' = capDisable,
      paramViolation' = paramViolation, lastReject' = false,
    }
  }

  // 超时：mode==RESET_NONE 仅事件不复位，否则复位不可逆（enabled 清除）
  action actExpire: bool =
    all {
      wdtOn,
      not(resetFired),
      tick == MAX_TICK,
      resetFired' = true,
      wdtOn' = modeResetNone,
      inited' = inited,
      tick' = tick,
      modeEarly' = modeEarly, modeResetNone' = modeResetNone,
      earlyFired' = earlyFired,
      disableClaimedOk' = disableClaimedOk, fedAtExpiry' = fedAtExpiry, capDisable' = capDisable,
      paramViolation' = paramViolation, lastReject' = false,
    }

  // vsf_wdt_disable（vsf_template_wdt.h:486）：推荐契约 = 无能力位时失败并保持运行；
  // 现行模板/RP2040 = 一律返回 fsm_rt_cpl（P_DISABLE_ERR=false）
  action actDisable: bool = {
    val allowed = flagOr(capDisable, flagNot(P_DISABLE_ERR))
    val effective = flagOr(MUT_ID == 3, allowed)
    all {
      wdtOn,
      not(resetFired),
      disableClaimedOk' = effective,
      wdtOn' = flagAnd(wdtOn, flagNot(effective)),
      inited' = inited, tick' = tick,
      modeEarly' = modeEarly, modeResetNone' = modeResetNone,
      earlyFired' = earlyFired, resetFired' = resetFired,
      fedAtExpiry' = fedAtExpiry, capDisable' = capDisable,
      paramViolation' = paramViolation, lastReject' = false,
    }
  }

  // 负向域：timeout_ms == 0 / NULL cfg / 非法 mode 初始化请求，干净拒绝且不破坏状态
  action actInitInvalidReject: bool = {
    nondet badKind = oneOf(Set("zero_timeout", "null_cfg", "invalid_mode"))
    val acceptBad = (MUT_ID == 4 and badKind == "zero_timeout")
    all {
      not(wdtOn),
      inited' = if (acceptBad) true else inited,
      wdtOn' = wdtOn,
      tick' = tick,
      modeEarly' = modeEarly,
      modeResetNone' = modeResetNone,
      earlyFired' = earlyFired,
      resetFired' = resetFired,
      disableClaimedOk' = disableClaimedOk,
      fedAtExpiry' = fedAtExpiry,
      capDisable' = capDisable,
      paramViolation' = flagOr(paramViolation, acceptBad),
      lastReject' = flagNot(acceptBad),
    }
  }

  // 负向域：未使能 / 已 disable / 已复位后调用 feed，干净拒绝且不改窗口
  action actFeedInvalidStateReject: bool =
    all {
      flagOr(flagNot(wdtOn), resetFired),
      inited' = inited,
      wdtOn' = wdtOn,
      tick' = tick,
      modeEarly' = modeEarly,
      modeResetNone' = modeResetNone,
      earlyFired' = earlyFired,
      resetFired' = resetFired,
      disableClaimedOk' = disableClaimedOk,
      fedAtExpiry' = fedAtExpiry,
      capDisable' = capDisable,
      paramViolation' = paramViolation,
      lastReject' = true,
    }

  // 负向域：未 init 调用 enable 或未运行调用 disable，干净拒绝
  action actCtrlInvalidStateReject: bool =
    all {
      flagOr(flagNot(inited), flagOr(flagNot(wdtOn), resetFired)),
      inited' = inited,
      wdtOn' = wdtOn,
      tick' = tick,
      modeEarly' = modeEarly,
      modeResetNone' = modeResetNone,
      earlyFired' = earlyFired,
      resetFired' = resetFired,
      disableClaimedOk' = disableClaimedOk,
      fedAtExpiry' = fedAtExpiry,
      capDisable' = capDisable,
      paramViolation' = paramViolation,
      lastReject' = true,
    }

  action step = any {
    actInit,
    actEnable,
    actFeed,
    actTick,
    actExpire,
    actDisable,
    actInitInvalidReject,
    actFeedInvalidStateReject,
    actCtrlInvalidStateReject,
  }

  // [W-1] 生命周期：仅 init 后可 enable；enable 后必须有在途窗口或已复位
  invariant invW1Lifecycle =
    (not(inited) implies (not(wdtOn) and tick == 0))
    and (wdtOn implies inited)

  // [W-2] 喂狗窗口：0 <= tick <= MAX_TICK
  invariant invW2Window =
    intsLe(tick, MAX_TICK) and intsLe(0, tick)

  // [W-3] 启用后不可关：disable 成功返回必须对应 capability.support_disable
  invariant invW3DisableTruthful =
    flagImplies(disableClaimedOk, capDisable)

  // [W-4] 超时不可用喂狗撤销（到期喂狗无效）
  invariant invW4NoFeedAtExpiry = not(fedAtExpiry)

  // [W-5] 早唤醒先于复位；RESET_NONE 不停机
  invariant invW5EarlyWakeup =
    flagImplies(flagAnd(resetFired, modeEarly), earlyFired)
    and flagImplies(resetFired, flagOr(flagNot(wdtOn), modeResetNone))

  // [W-6] 负向/越界输入（timeout_ms==0、NULL cfg、非法 mode、非法状态喂狗/控制）干净拒绝且不污染状态
  invariant invW6NegativeDomain =
    flagNot(paramViolation)

  // [IND] 归纳合取
  invariant invInductive =
    invW1Lifecycle and invW2Window and invW3DisableTruthful
    and invW4NoFeedAtExpiry and invW5EarlyWakeup and invW6NegativeDomain

  invariant invInductiveApalache =
    inited.in(Set(false, true))
    and wdtOn.in(Set(false, true))
    and tick.in(0.to(MAX_TICK))
    and modeEarly.in(Set(false, true))
    and modeResetNone.in(Set(false, true))
    and earlyFired.in(Set(false, true))
    and resetFired.in(Set(false, true))
    and disableClaimedOk.in(Set(false, true))
    and fedAtExpiry.in(Set(false, true))
    and capDisable.in(Set(false, true))
    and paramViolation.in(Set(false, true))
    and lastReject.in(Set(false, true))
    and ((tick == MAX_TICK and modeEarly and wdtOn) implies earlyFired)
    and invInductive

  // [WIT-1] 使能后到期可达
  invariant noWitWdtExpire = not(resetFired)
  // [WIT-2] 能力位=0 时调用 disable 可达
  invariant noWitWdtDisableNoCap = not(flagAnd(disableClaimedOk, flagNot(capDisable)))
  // [WIT-3] 早唤醒触发可达
  invariant noWitWdtEarly = not(flagAnd(flagAnd(modeEarly, earlyFired), flagNot(resetFired)))
  // [WIT-4] 负向/越界输入干净拒绝可达
  invariant noWitWdtNegReject = not(lastReject)
}

module wdt_contract {
  import wdt_contract_core(MUT_ID = 0, P_DISABLE_ERR = true).*
}

// 待裁决对照：现行模板/RP2040 行为（disable 一律返回成功）
module wdt_opt_disable_always_ok {
  import wdt_contract_core(MUT_ID = 0, P_DISABLE_ERR = false).*
}

module wdt_mut1_enable_without_init {
  import wdt_contract_core(MUT_ID = 1, P_DISABLE_ERR = true).*
}

module wdt_mut2_feed_at_expiry {
  import wdt_contract_core(MUT_ID = 2, P_DISABLE_ERR = true).*
}

module wdt_mut3_disable_ignores_capability {
  import wdt_contract_core(MUT_ID = 3, P_DISABLE_ERR = true).*
}

module wdt_mut4_accept_zero_timeout {
  import wdt_contract_core(MUT_ID = 4, P_DISABLE_ERR = true).*
}
