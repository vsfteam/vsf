// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_pwm_conc_fixed", "main": "pwm_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 10", "smoke": true}, {"id": "hal_pwm_conc_current", "main": "pwm_conc_current_unprot", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 10"}]}
module pwm_conc_core {
  // PWM 适配器(timer_to_pwm.inc)并发模型: 保护区拆分 + 单核双 EDA 上下文
  // timer_to_pwm.inc:58-60 明文 "Not ISR-safe by itself: ... mutual exclusion is
  // the application's responsibility" —— 整个状态机无任何保护。
  // "fixed" 模式 = 调用方互斥将每 API 原子化; "current_unprot" = 裸交错拆分:
  //   P1 [:180-192] 读 peers/period 冲突检查 + configured_mask 快照 + 读 enabled 门闩
  //   P2 [:200-206] 写共享 period 寄存器
  //   P3 [:217-223] configured_mask |= 位(按快照回写) + 按 P1 时点 enabled 决定是否启动
  const MODE: str   // "fixed" | "current_unprot"

  var lowPc: str      // "idle" | "set_p2" | "set_p3"
  var lowCh: int
  var lowPeriod: int
  var lowSawEnabled: bool
  var lowSnap0: bool  // P1 时点的 configured_mask 快照
  var lowSnap1: bool

  var highPc: str

  var enLatch: bool
  var period: int
  var cfg0: bool
  var cfg1: bool
  var run0: bool
  var run1: bool

  var lostChannel: bool   // mask 按快照回写丢失 HIGH 并发配置位
  var staleStart: bool    // 尾段按 P1 旧 enabled 决定启动, 与现时门闩相反
  var periodTorn: bool    // P2 写共享周期寄存器时对端已在 P1 检查后配置/改周期

  var witAutoStart: bool    // 见证: 使能后 set 自动启动可达
  var witEnableCycle: bool  // 见证: disable→enable 往返可达

  def canLowRun: bool = (highPc == "idle")

  action init = all {
    lowPc' = "idle", lowCh' = 0, lowPeriod' = 1, lowSawEnabled' = false,
    lowSnap0' = false, lowSnap1' = false,
    highPc' = "idle",
    enLatch' = false,
    period' = 0,
    cfg0' = false, cfg1' = false, run0' = false, run1' = false,
    lostChannel' = false, staleStart' = false, periodTorn' = false,
    witAutoStart' = false, witEnableCycle' = false,
  }

  // [timer_to_pwm.inc:180-192] LOW set 阶段 1: 冲突检查 + mask/enabled 快照(无保护)
  action lowSetP1 = {
    nondet ch = oneOf(Set(0, 1))
    nondet p = oneOf(Set(1, 2))
    all {
      canLowRun, lowPc == "idle",
      MODE == "current_unprot",
      lowPc' = "set_p2",
      lowCh' = ch, lowPeriod' = p,
      lowSawEnabled' = enLatch,
      lowSnap0' = cfg0, lowSnap1' = cfg1,
      highPc' = highPc,
      enLatch' = enLatch, period' = period,
      cfg0' = cfg0, cfg1' = cfg1, run0' = run0, run1' = run1,
      lostChannel' = lostChannel, staleStart' = staleStart, periodTorn' = periodTorn,
      witAutoStart' = witAutoStart, witEnableCycle' = witEnableCycle,
    }
  }

  // [timer_to_pwm.inc:200-206] LOW set 阶段 2: 写共享 period 寄存器(可被 HIGH 抢占)
  action lowSetP2 = {
    val peerSince = (if (lowCh == 0) cfg1 else cfg0)
    val peerWas = (if (lowCh == 0) lowSnap1 else lowSnap0)
    // P1 检查时对端未配置/周期相同, P2 写入时对端已带不同周期出现 → 撕裂
    val torn = peerSince and not(peerWas) and (period != lowPeriod)
    all {
      lowPc == "set_p2",
      lowPc' = "set_p3",
      period' = lowPeriod,
      periodTorn' = (periodTorn or torn),
      lowSawEnabled' = lowSawEnabled,
      highPc' = highPc,
      enLatch' = enLatch,
      cfg0' = cfg0, cfg1' = cfg1, run0' = run0, run1' = run1,
      lostChannel' = lostChannel, staleStart' = staleStart,
      witAutoStart' = witAutoStart, witEnableCycle' = witEnableCycle,
      lowCh' = lowCh, lowPeriod' = lowPeriod, lowSnap0' = lowSnap0, lowSnap1' = lowSnap1,
    }
  }

  // [timer_to_pwm.inc:217-223] LOW set 阶段 3: mask |= 位(按快照回写) + 按 P1 enabled 启动
  action lowSetP3 = {
    val c = lowCh
    val lost0 = (c == 1) and cfg0 and not(lowSnap0)
    val lost1 = (c == 0) and cfg1 and not(lowSnap1)
    val stale = (lowSawEnabled != enLatch)
    val startNow = lowSawEnabled
    all {
      lowPc == "set_p3",
      lowPc' = "idle",
      cfg0' = if (c == 0) true else lowSnap0,
      cfg1' = if (c == 1) true else lowSnap1,
      run0' = if (c == 0) startNow else run0,
      run1' = if (c == 1) startNow else run1,
      lostChannel' = (lostChannel or lost0 or lost1),
      staleStart' = (staleStart or stale),
      periodTorn' = periodTorn,
      period' = period, enLatch' = enLatch,
      witAutoStart' = (witAutoStart or (startNow and enLatch)),
      witEnableCycle' = witEnableCycle,
      highPc' = highPc,
      lowCh' = lowCh, lowPeriod' = lowPeriod, lowSawEnabled' = lowSawEnabled,
      lowSnap0' = lowSnap0, lowSnap1' = lowSnap1,
    }
  }

  // fixed 模式: 整个 pwm_set 原子(应用层互斥), 检查与写一致
  action lowSetAtomic = {
    nondet ch = oneOf(Set(0, 1))
    nondet p = oneOf(Set(1, 2))
    val peerCfgd = (if (ch == 0) cfg1 else cfg0)
    val conflict = peerCfgd and (period != 0) and (period != p)
    val nextPeriod = if (period != p) p else period
    all {
      canLowRun, lowPc == "idle",
      MODE == "fixed",
      not(conflict),
      lowPc' = "idle",
      cfg0' = if (ch == 0) true else cfg0,
      cfg1' = if (ch == 1) true else cfg1,
      run0' = if (ch == 0) enLatch else run0,
      run1' = if (ch == 1) enLatch else run1,
      period' = nextPeriod,
      enLatch' = enLatch,
      lostChannel' = lostChannel, staleStart' = staleStart, periodTorn' = periodTorn,
      witAutoStart' = (witAutoStart or enLatch),
      witEnableCycle' = witEnableCycle,
      highPc' = highPc,
      lowCh' = ch, lowPeriod' = p, lowSawEnabled' = enLatch,
      lowSnap0' = cfg0, lowSnap1' = cfg1,
    }
  }

  // LOW enable/disable(门闩 + 全通道启停, timer_to_pwm.inc:135-168)
  action lowToggleEn = {
    val nextEn = not(enLatch)
    all {
      canLowRun, lowPc == "idle",
      lowPc' = "idle",
      enLatch' = nextEn,
      run0' = if (nextEn) cfg0 else false,
      run1' = if (nextEn) cfg1 else false,
      witEnableCycle' = (witEnableCycle or (not(nextEn) and (run0 or run1))),
      period' = period,
      cfg0' = cfg0, cfg1' = cfg1,
      lostChannel' = lostChannel, staleStart' = staleStart, periodTorn' = periodTorn,
      witAutoStart' = witAutoStart,
      highPc' = highPc,
      lowCh' = lowCh, lowPeriod' = lowPeriod, lowSawEnabled' = lowSawEnabled,
      lowSnap0' = lowSnap0, lowSnap1' = lowSnap1,
    }
  }

  // HIGH(可抢占 LOW 的 P2/P3 间隙): enable/disable 往返
  action highToggleEn = {
    val nextEn = not(enLatch)
    all {
      highPc == "idle",
      highPc' = "idle",
      enLatch' = nextEn,
      run0' = if (nextEn) cfg0 else false,
      run1' = if (nextEn) cfg1 else false,
      witEnableCycle' = (witEnableCycle or (not(nextEn) and (run0 or run1))),
      period' = period,
      cfg0' = cfg0, cfg1' = cfg1,
      lostChannel' = lostChannel, staleStart' = staleStart, periodTorn' = periodTorn,
      witAutoStart' = witAutoStart,
      lowPc' = lowPc, lowCh' = lowCh, lowPeriod' = lowPeriod, lowSawEnabled' = lowSawEnabled,
      lowSnap0' = lowSnap0, lowSnap1' = lowSnap1,
    }
  }

  // HIGH 配置通道 1(与 LOW 的 P1..P3 交错 → 周期撕裂/快照失配)
  action highSetOther = {
    nondet p = oneOf(Set(1, 2))
    val conflict = cfg0 and (period != 0) and (period != p)
    all {
      highPc == "idle",
      (MODE == "fixed") implies not(conflict),
      highPc' = "idle",
      cfg1' = true,
      run1' = enLatch,
      period' = if (conflict) period else (if (period != p) p else period),
      periodTorn' = (periodTorn or ((MODE == "current_unprot") and conflict and lowPc != "idle")),
      enLatch' = enLatch,
      cfg0' = cfg0, run0' = run0,
      lostChannel' = lostChannel, staleStart' = staleStart,
      witAutoStart' = witAutoStart, witEnableCycle' = witEnableCycle,
      lowPc' = lowPc, lowCh' = lowCh, lowPeriod' = lowPeriod, lowSawEnabled' = lowSawEnabled,
      lowSnap0' = lowSnap0, lowSnap1' = lowSnap1,
    }
  }

  action step = any {
    lowSetP1,
    lowSetP2,
    lowSetP3,
    lowSetAtomic,
    lowToggleEn,
    highToggleEn,
    highSetOther,
  }

  // [PWM-CONC-1] 使能门闩一致: started == enabled && configured(禁止按旧门闩启动)
  invariant invEnabledConsistency =
    (run0 == (enLatch and cfg0))
    and (run1 == (enLatch and cfg1))
    and not(staleStart)
  // [PWM-CONC-2] mask 按快照回写不得丢失并发配置位
  invariant invNoLostChannel = not(lostChannel)
  // [PWM-CONC-3] 共享 period 寄存器不得在对端配置后被撕裂改写
  invariant invPeriodNotTorn = not(periodTorn)
  // [PWM-CONC-ALL]
  invariant invAllConc =
    invEnabledConsistency
    and invNoLostChannel
    and invPeriodNotTorn

  // [WIT-1] 使能后 set 自动启动可达
  invariant noWitAutoStart = not(witAutoStart)
  // [WIT-2] disable→enable 往返可达
  invariant noWitEnableCycle = not(witEnableCycle)
}

module pwm_conc_fixed {
  import pwm_conc_core(MODE = "fixed").*
}

module pwm_conc_current_unprot {
  import pwm_conc_core(MODE = "current_unprot").*
}
