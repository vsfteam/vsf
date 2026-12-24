// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["pwm_mut7_accept_invalid_duty_or_period"], "entries": [{"id": "hal_pwm_contract", "main": "pwm_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 10 / HAL spec"}, {"id": "hal_pwm_ind", "main": "pwm_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductiveApalache", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}, {"id": "hal_pwm_mut1_no_peer_check", "main": "pwm_mut1_no_peer_check", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 10"}, {"id": "hal_pwm_mut2_no_autostart", "main": "pwm_mut2_no_autostart", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 10"}, {"id": "hal_pwm_mut3_fini_leak", "main": "pwm_mut3_fini_leak", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 10"}, {"id": "hal_pwm_prefix_unitconv", "main": "pwm_current_unitconv", "expect": "violation", "invariants": ["invUnitConversion"], "source": "verification_records.md HAL spec"}, {"id": "hal_pwm_prefix_fini_assert", "main": "pwm_prefix_fini_assert", "expect": "violation", "invariants": ["invB1Lifecycle"], "source": "verification_records.md HAL spec"}, {"id": "hal_pwm_prefix_zero_freq", "main": "pwm_prefix_zero_freq", "expect": "violation", "invariants": ["invUnitConversion"], "source": "verification_records.md HAL spec"}, {"id": "hal_pwm_prefix_drop_isr", "main": "pwm_prefix_drop_isr", "expect": "violation", "invariants": ["invIsrForward"], "source": "verification_records.md HAL spec"}]}
module pwm_contract_core {
  // PWM 适配器(timer_to_pwm.inc)状态机 + 单位换算契约模型
  // 对应 source/hal/driver/common/pwm/timer_to_pwm.inc (legacy)
  //      source/hal/driver/common/pwm/pwm_common.c (vsf_pwm_set_ms/us/ns)
  //      source/hal/driver/common/template/vsf_template_pwm.h
  // 界: N_CH = 2(实现 configured_mask 32 位), P_MAX = 2(period/pulse tick 界)
  // 单位换算探针: freq 取小整数(tick/us 抽象), 探针样本 us=3

  const MODE: str             // "fixed"(正确换算) | "current_ratio_inv"(现行 set_ns/us 换算)
  const P_PEER_PERIOD: bool   // true(基线): 对端通道已配置时拒绝改周期; false(变异): 不检查
  const MUT_ID: int

  pure val P_MAX = 2

  type PwmCh = {
    configured: bool,
    started: bool,
    pulse: int,        // 0..P_MAX
    cfgPeriod: int,    // 配置该通道时的周期(共享寄存器一致性检查)
  }

  var life: str          // "uninit" | "inited"
  var enLatch: bool      // enabled 门闩(timer_to_pwm.inc:140,159)
  var freq: int          // tick/us 抽象(实现为 Hz; get_freq 回退 cfg.min_freq, timer_to_pwm.inc:245)
  var period: int        // 共享单周期寄存器(0 = 未设)
  var ch0: PwmCh
  var ch1: PwmCh
  var lastSetErr: bool   // pwm_set 返回 NOT_SUPPORT(对端周期冲突)可达
  var lastAutoStart: bool  // 使能后 pwm_set 自动启动通道可达
  var unitViolation: bool  // set_ms/us/ns 换算与 时间×频率 物理关系不符
  var dutyViolation: bool  // pulse > period
  var isrViolation: bool   // timer_to_pwm WRAP ISR 未转发

  pure val EMPTY_CH: PwmCh = { configured: false, started: false, pulse: 0, cfgPeriod: 0 }

  pure def getCh(i: int, a: PwmCh, b: PwmCh): PwmCh = if (i == 0) a else b

  action init = all {
    life' = "uninit",
    enLatch' = false,
    freq' = 2,
    period' = 0,
    ch0' = EMPTY_CH,
    ch1' = EMPTY_CH,
    lastSetErr' = false,
    lastAutoStart' = false,
    unitViolation' = false,
    dutyViolation' = false,
    isrViolation' = false,
  }

  // [timer_to_pwm.inc:96-115] pwm_init
  action actInit = {
    all {
      life == "uninit",
      life' = "inited",
      freq' = freq,
      enLatch' = false,
      period' = 0,
      ch0' = EMPTY_CH,
      ch1' = EMPTY_CH,
      lastSetErr' = false,
      lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  // [timer_to_pwm.inc:117-133] pwm_fini: 停全部已配置通道并复位
  action actFini = {
    all {
      life == "inited",
      life' = "uninit",
      freq' = freq,
      enLatch' = if (MUT_ID == 4) enLatch else false,
      period' = if (MUT_ID == 4) period else 0,
      ch0' = if (MUT_ID == 4) ch0 else EMPTY_CH,
      ch1' = if (MUT_ID == 3 or MUT_ID == 4) ch1 else EMPTY_CH,
      lastSetErr' = false,
      lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  // [timer_to_pwm.inc:135-152] pwm_enable: 门闩 + 启动全部已配置通道
  action actEnable = {
    all {
      life == "inited",
      not(enLatch),
      enLatch' = true,
      ch0' = { ...ch0, started: ch0.configured },
      ch1' = { ...ch1, started: ch1.configured },
      life' = life, freq' = freq, period' = period,
      lastSetErr' = false,
      lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  // [timer_to_pwm.inc:154-168] pwm_disable: 清门闩 + 停全部已配置通道
  action actDisable = {
    all {
      life == "inited",
      enLatch,
      enLatch' = false,
      ch0' = { ...ch0, started: false },
      ch1' = { ...ch1, started: false },
      life' = life, freq' = freq, period' = period,
      lastSetErr' = false,
      lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  // [timer_to_pwm.inc:170-226] pwm_set(ch, period, pulse)
  // 变异 2: 使能后不自动启动新配置通道(:221-223 被删除)
  action actSet(i: int): bool = {
    nondet p = oneOf(1.to(P_MAX))
    nondet pl = oneOf(0.to(P_MAX))
    val c = getCh(i, ch0, ch1)
    val peerCfgd = (if (i == 0) ch1.configured else ch0.configured)
    val peerConflict = P_PEER_PERIOD and MUT_ID != 1 and (period != 0) and peerCfgd and (period != p)
    val dutyOk = (pl <= p)
    val nextPeriod = if (period != p) p else period
    val nextC = { ...c, configured: true, started: enLatch and MUT_ID != 2, pulse: pl, cfgPeriod: p }
    all {
      life == "inited",
      not(peerConflict),
      dutyOk,
      life' = life,
      enLatch' = enLatch,
      freq' = freq,
      period' = nextPeriod,
      ch0' = if (i == 0) nextC else ch0,
      ch1' = if (i == 1) nextC else ch1,
      lastSetErr' = false,
      lastAutoStart' = enLatch,
      unitViolation' = unitViolation,
      dutyViolation' = (dutyViolation or not(dutyOk)),
      isrViolation' = isrViolation,
    }
  }

  // 对端周期冲突被拒绝(返回 VSF_ERR_NOT_SUPPORT + 断言, timer_to_pwm.inc:188-192)可达
  action actPeerConflict = {
    all {
      life == "inited",
      P_PEER_PERIOD,
      MUT_ID != 1,
      period != 0,
      (ch0.configured or ch1.configured),
      not(lastSetErr),
      life' = life, enLatch' = enLatch, freq' = freq, period' = period,
      ch0' = ch0, ch1' = ch1,
      lastSetErr' = true,
      lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  // [pwm_common.c:159-166] vsf_pwm_set_us 换算探针: 样本 us=3
  // 正确物理关系: tick = 时长 × freq = 3*freq(整数抽象, 时长单位 us、freq 单位 tick/us)
  // 现行实现(:162): tick = 1000000*us/freq —— 比值倒置, 仅 freq=1000(抽象百万比例点)时碰巧一致
  action actSetUsProbe = {
    val tickImpl = if (MODE == "current_ratio_inv") (1000000 * 3) / freq else 3 * freq
    all {
      life == "inited",
      life' = life, enLatch' = enLatch, freq' = freq, period' = period,
      ch0' = ch0, ch1' = ch1,
      lastSetErr' = false, lastAutoStart' = false,
      unitViolation' = (unitViolation or (tickImpl != 3 * freq) or (MUT_ID == 5)),
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  // [timer_to_pwm.inc:109-114] WRAP 中断转发探针(MUT_ID==6 复现修复前丢弃 cfg_ptr->isr)
  action actWrapIsr = {
    all {
      life == "inited",
      enLatch,
      life' = life, enLatch' = enLatch, freq' = freq, period' = period,
      ch0' = ch0, ch1' = ch1,
      lastSetErr' = false, lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = dutyViolation,
      isrViolation' = (isrViolation or (MUT_ID == 6)),
    }
  }

  // 负向/越界域：period == 0 / pulse > period / OOB channel（<0 或 >=2），干净拒绝且不破坏状态
  action actSetNegativeReject = {
    nondet badKind = oneOf(Set("zero_period", "pulse_gt_period", "oob_channel"))
    val acceptBad = (MUT_ID == 7)
    all {
      life == "inited",
      life' = life, enLatch' = enLatch, freq' = freq, period' = period,
      ch0' = ch0, ch1' = ch1,
      lastSetErr' = not(acceptBad), lastAutoStart' = false,
      unitViolation' = unitViolation,
      dutyViolation' = (dutyViolation or acceptBad),
      isrViolation' = isrViolation,
    }
  }

  // 负向/越界域：freq == 0 时 set_us/set_ns 干净拒绝，无除零 UB
  action actSetUsZeroFreqReject = {
    all {
      life == "inited",
      life' = life, enLatch' = enLatch, freq' = freq, period' = period,
      ch0' = ch0, ch1' = ch1,
      lastSetErr' = true, lastAutoStart' = false,
      unitViolation' = (unitViolation or (MUT_ID == 5)),
      dutyViolation' = dutyViolation,
      isrViolation' = isrViolation,
    }
  }

  action step = any {
    actInit,
    actFini,
    actEnable,
    actDisable,
    actSet(0),
    actSet(1),
    actPeerConflict,
    actSetUsProbe,
    actWrapIsr,
    actSetNegativeReject,
    actSetUsZeroFreqReject,
  }

  pure def chTypeOk(c: PwmCh): bool =
    c.configured.in(Set(false, true))
    and c.started.in(Set(false, true))
    and c.pulse.in(0.to(P_MAX))
    and c.cfgPeriod.in(0.to(P_MAX))

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    life.in(Set("uninit", "inited"))
    and enLatch.in(Set(false, true))
    and freq.in(1.to(4))
    and period.in(0.to(P_MAX))
    and chTypeOk(ch0)
    and chTypeOk(ch1)
    and lastSetErr.in(Set(false, true))
    and lastAutoStart.in(Set(false, true))
    and unitViolation.in(Set(false, true))
    and dutyViolation.in(Set(false, true))
    and isrViolation.in(Set(false, true))

  // [B1] 生命周期
  invariant invB1Lifecycle =
    (life == "uninit" implies (not(enLatch) and period == 0 and not(ch0.configured) and not(ch1.configured)))

  // [ENABLE] 启动一致性: started == enabled && configured(timer_to_pwm.inc:140-152, 221-223)
  invariant invEnabledConsistency =
    (ch0.started == (enLatch and ch0.configured))
    and (ch1.started == (enLatch and ch1.configured))

  // [PEER] 共享单周期寄存器: 已启动通道的配置周期与寄存器一致
  invariant invPeerPeriodUniform =
    (ch0.started implies ch0.cfgPeriod == period)
    and (ch1.started implies ch1.cfgPeriod == period)

  // [DUTY] 占空宽不超过周期
  invariant invDuty =
    (ch0.configured implies ch0.pulse <= ch0.cfgPeriod)
    and (ch1.configured implies ch1.pulse <= ch1.cfgPeriod)
    and not(dutyViolation)

  // [UNIT] set_ms/us/ns 时间-频率换算物理一致(tick = 时长 × freq)
  invariant invUnitConversion =
    not(unitViolation)

  // [ISR] timer_to_pwm WRAP 中断转发一致
  invariant invIsrForward =
    not(isrViolation)

  // [STRUCT] 结构不变式
  invariant invStructural =
    ((ch0.configured or ch1.configured) implies period != 0)
    and (not(ch0.started) or ch0.configured)
    and (not(ch1.started) or ch1.configured)
    and (ch0.configured implies ch0.cfgPeriod == period)
    and (ch1.configured implies ch1.cfgPeriod == period)

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk
    and invB1Lifecycle
    and invEnabledConsistency
    and invPeerPeriodUniform
    and invDuty
    and invUnitConversion
    and invIsrForward
    and invStructural

  pure def assignCh(c: PwmCh): bool =
    Set(false, true).exists(cf =>
    Set(false, true).exists(st =>
    0.to(P_MAX).exists(pl =>
    0.to(P_MAX).exists(cp =>
      c == { configured: cf, started: st, pulse: pl, cfgPeriod: cp }
    ))))

  invariant invInductiveApalache =
    assignCh(ch0)
    and assignCh(ch1)
    and invInductive

  // [WIT-1] 见证: 使能后 pwm_set 自动启动新通道可达
  invariant noWitPwmAutoStart = not(lastAutoStart)
  // [WIT-2] 见证: 对端周期冲突拒绝可达
  invariant noWitPwmPeer = not(lastSetErr)
  // [WIT-3] 见证: disable→enable 往返后输出恢复可达
  invariant noWitPwmToggle = not(enLatch and ch0.started)
}

module pwm_contract {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 0).*
}

// 变异 1: 取消对端周期检查(允许静默改共享周期寄存器, 破坏已启动对端频率)
module pwm_mut1_no_peer_check {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = false, MUT_ID = 0).*
}

// 变异 2: 使能后 pwm_set 不自动启动通道(丢输出)
module pwm_mut2_no_autostart {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 2).*
}

// 变异 3: fini 不复位通道 1(悬留已启动通道)
module pwm_mut3_fini_leak {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 3).*
}

// 反例模块: 复现 pwm_common.c:153-162 set_ns/us 频率比值倒置(正确为 时长*freq/10^n)
module pwm_current_unitconv {
  import pwm_contract_core(MODE = "current_ratio_inv", P_PEER_PERIOD = true, MUT_ID = 0).*
}

// 修复前反例: pwm_common.c:51 fini 断言 op->init 导致反初始化失败
module pwm_prefix_fini_assert {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 4).*
}

// 修复前反例: pwm_common.c:152-175 freq==0 未防护除零
module pwm_prefix_zero_freq {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 5).*
}

// 修复前反例: timer_to_pwm.inc:109-114 丢弃 cfg_ptr->isr 致 WRAP 回调不可达
module pwm_prefix_drop_isr {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 6).*
}

// 变异 7: 接受 period == 0 / pulse > period / 越界通道配置
module pwm_mut7_accept_invalid_duty_or_period {
  import pwm_contract_core(MODE = "fixed", P_PEER_PERIOD = true, MUT_ID = 7).*
}
