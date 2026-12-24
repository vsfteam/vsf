// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_exti_gpio_conc_fixed", "main": "exti_gpio_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 18 / HAL spec", "smoke": true}, {"id": "hal_exti_gpio_conc_current", "main": "exti_gpio_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 18 / HAL spec"}]}
module exti_gpio_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  var lowPc: str
  var highPc: str
  var isrPc: str
  var isrPin: int

  var fn0: str
  var tg0: str
  var fnG0: int
  var tgG0: int
  var cfgPrio: str
  var lowP: str
  var en0: bool
  var pd0: bool
  var mode0: str
  var dir0: str
  var m1Mode: str
  var m1Dir: str
  var dFn: int
  var dTg: int

  var tornPair: bool
  var lostUpdate: bool
  var partialCommit: bool

  var witPreemptMidCfg: bool
  var witRmwPreempt: bool
  var witIsrVsCfg: bool
  var witDirVsRmw: bool

  def canLowRun: bool = if (MODE == "fixed") (isrPc == "idle" and highPc == "idle") else (isrPc == "idle")
  def canHighRun: bool = if (MODE == "fixed") (isrPc == "idle" and lowPc == "idle") else (isrPc == "idle")
  def canIsrRun: bool = true

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle", isrPin' = 0,
    fn0' = "none", tg0' = "none", fnG0' = 0, tgG0' = 0,
    cfgPrio' = "invalid", lowP' = "lo",
    en0' = false, pd0' = false, mode0' = "off", dir0' = "in",
    m1Mode' = "off", m1Dir' = "in", dFn' = 0, dTg' = 0,
    tornPair' = false, lostUpdate' = false, partialCommit' = false,
    witPreemptMidCfg' = false, witRmwPreempt' = false,
    witIsrVsCfg' = false, witDirVsRmw' = false,
  }

  // [C:exti_gpio.c:102] lowCfg1: unprotected handler_fn write
  action lowCfg1 = {
    nondet p = oneOf(Set("lo", "hi"))
    val mismatch = (cfgPrio != "invalid" and cfgPrio != p)
    val blocked = (MODE == "fixed" and mismatch)
    all {
      canLowRun, lowPc == "idle",
      not(blocked),
      lowPc' = "cfg2",
      lowP' = p,
      highPc' = highPc, isrPc' = isrPc, isrPin' = isrPin,
      fn0' = "fa",
      tg0' = if (MODE == "fixed") "ta" else tg0,
      fnG0' = if (fnG0 == 1) 2 else 1,
      tgG0' = if (MODE == "fixed") (if (tgG0 == 1) 2 else 1) else tgG0,
      cfgPrio' = cfgPrio,
      en0' = en0, pd0' = pd0, mode0' = mode0, dir0' = dir0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  // [C:exti_gpio.c:103] lowCfg2: unprotected target_ptr write (current: separate store)
  action lowCfg2 = {
    all {
      canLowRun, lowPc == "cfg2",
      lowPc' = "cfg3",
      lowP' = lowP,
      highPc' = highPc, isrPc' = isrPc, isrPin' = isrPin,
      fn0' = fn0,
      tg0' = if (MODE == "current_legacy") "ta" else tg0,
      fnG0' = fnG0,
      tgG0' = if (MODE == "current_legacy") (if (tgG0 == 1) 2 else 1) else tgG0,
      cfgPrio' = cfgPrio,
      en0' = en0, pd0' = pd0, mode0' = mode0, dir0' = dir0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = (witPreemptMidCfg or true),
      witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  // [C:exti_gpio.c:106-118] lowCfg3: prio check AFTER handlers already written (partial commit)
  action lowCfg3 = {
    val mismatch = (cfgPrio != "invalid" and cfgPrio != lowP)
    val errResult = (MODE == "current_legacy" and mismatch)
    val committed = (fn0 != "none" and tg0 != "none")
    all {
      canLowRun, lowPc == "cfg3",
      lowPc' = "idle",
      lowP' = lowP,
      cfgPrio' = if (cfgPrio == "invalid") lowP else if (MODE == "fixed") lowP else cfgPrio,
      en0' = true, pd0' = pd0,
      highPc' = highPc, isrPc' = isrPc, isrPin' = isrPin,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      mode0' = mode0, dir0' = dir0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate,
      partialCommit' = (partialCommit or (errResult and committed)),
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  // [C:exti_gpio.c:167] EDA_HIGH pass-through set_direction (unprotected direct write)
  action highSetDir = {
    all {
      canHighRun, highPc == "idle",
      highPc' = "idle",
      dir0' = "out",
      lowPc' = lowPc, isrPc' = isrPc, isrPin' = isrPin,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      cfgPrio' = cfgPrio, lowP' = lowP, en0' = en0, pd0' = pd0, mode0' = mode0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg,
      witDirVsRmw' = (witDirVsRmw or (MODE == "current_legacy" and lowPc == "m2")),
    }
  }

  // [C:exti_gpio.c:320] lowM1: config_mode read phase (get_pin_configuration), EDA_LOW
  action lowM1 = {
    all {
      canLowRun, lowPc == "idle",
      lowPc' = "m2",
      m1Mode' = mode0, m1Dir' = dir0,
      highPc' = highPc, isrPc' = isrPc, isrPin' = isrPin, lowP' = lowP,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      cfgPrio' = cfgPrio, en0' = en0, pd0' = pd0, mode0' = mode0, dir0' = dir0,
      dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  // [C:exti_gpio.c:324-325] lowM2: modify + write-back of full cfg (stale dir overwrites)
  action lowM2 = {
    val staleDir = (dir0 != m1Dir)
    all {
      canLowRun, lowPc == "m2",
      lowPc' = "idle",
      mode0' = "rising",
      dir0' = m1Dir,
      highPc' = highPc, isrPc' = isrPc, isrPin' = isrPin, lowP' = lowP,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      cfgPrio' = cfgPrio, en0' = en0, pd0' = pd0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair,
      lostUpdate' = (lostUpdate or staleDir),
      partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg,
      witRmwPreempt' = (witRmwPreempt or (isrPc != "idle")),
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  // physical EXTI edge asserts pending
  action actPend = {
    all {
      en0, not(pd0),
      pd0' = true,
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrPin' = isrPin, lowP' = lowP,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      cfgPrio' = cfgPrio, en0' = en0, mode0' = mode0, dir0' = dir0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  // [C:exti_gpio.c:78] isrD0: distributor reads handler_fn/target_ptr pair (may tear vs cfg writes)
  action isrD0 = {
    all {
      isrPc == "idle", pd0,
      isrPc' = "d1", isrPin' = 0,
      dFn' = fnG0, dTg' = tgG0,
      tornPair' = (tornPair or (fnG0 != tgG0)),
      pd0' = pd0,
      lowPc' = lowPc, highPc' = highPc, lowP' = lowP,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      cfgPrio' = cfgPrio, en0' = en0, mode0' = mode0, dir0' = dir0,
      m1Mode' = m1Mode, m1Dir' = m1Dir,
      lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = (witIsrVsCfg or lowPc != "idle" or highPc != "idle"),
      witDirVsRmw' = witDirVsRmw,
    }
  }

  // [C:exti_gpio.c:79-83] isrD1: call handler, clear pending
  action isrD1 = {
    all {
      isrPc == "d1",
      isrPc' = "idle", isrPin' = 0,
      pd0' = false,
      lowPc' = lowPc, highPc' = highPc, lowP' = lowP,
      fn0' = fn0, tg0' = tg0, fnG0' = fnG0, tgG0' = tgG0,
      cfgPrio' = cfgPrio, en0' = en0, mode0' = mode0, dir0' = dir0,
      m1Mode' = m1Mode, m1Dir' = m1Dir, dFn' = dFn, dTg' = dTg,
      tornPair' = tornPair, lostUpdate' = lostUpdate, partialCommit' = partialCommit,
      witPreemptMidCfg' = witPreemptMidCfg, witRmwPreempt' = witRmwPreempt,
      witIsrVsCfg' = witIsrVsCfg, witDirVsRmw' = witDirVsRmw,
    }
  }

  action step = any {
    lowCfg1, lowCfg2, lowCfg3, lowM1, lowM2,
    highSetDir,
    actPend,
    isrD0, isrD1,
  }

  // [EG2-TORN] ISR 分发的 handler/target 对必须来自同一次注册（:102-103 两笔无保护写）
  invariant invNoTornPairConc = not(tornPair)
  // [EG3-RMW] config_mode 读-改-写不得丢失并发 direction 更新（:320 vs :167）
  invariant invNoLostUpdateConc = not(lostUpdate)
  // [EG1-PC] prio 不匹配返回错误时不得已提交分发表写入
  invariant invNoPartialCommitConc = not(partialCommit)

  invariant invAllConc =
    invNoTornPairConc
    and invNoLostUpdateConc
    and invNoPartialCommitConc

  // [WIT-CONC-1] 见证：cfg 两笔写之间被抢占可达
  invariant noWitPreemptMidCfg = not(witPreemptMidCfg)
  // [WIT-CONC-2] 见证：RMW 两阶段间被抢占可达
  invariant noWitRmwPreempt = not(witRmwPreempt)
  // [WIT-CONC-3] 见证：ISR 与线程 cfg 并发可达
  invariant noWitIsrVsCfg = not(witIsrVsCfg)
  // [WIT-CONC-4] 见证：set_direction 与 config_mode RMW 交错可达
  invariant noWitDirVsRmw = not(witDirVsRmw)
}

module exti_gpio_conc_current {
  import exti_gpio_conc_core(MODE = "current_legacy").*
}

module exti_gpio_conc_fixed {
  import exti_gpio_conc_core(MODE = "fixed").*
}
