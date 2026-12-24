// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["eg_mut4_oob_pin_mask"], "entries": [{"id": "hal_exti_gpio_fixed", "main": "exti_gpio_fixed", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 18 / HAL spec"}, {"id": "hal_exti_gpio_prefix", "main": "exti_gpio", "expect": "violation", "invariants": ["invNoPartialCommit"], "source": "verification_records.md 记录 18 / HAL spec"}, {"id": "hal_exti_gpio_mut1_dispatch_null", "main": "eg_mut1_dispatch_ignores_null", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 18"}, {"id": "hal_exti_gpio_mut2_prio_mismatch", "main": "eg_mut2_prio_mismatch_accepted", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 18"}, {"id": "hal_exti_gpio_mut3_config_no_rmw", "main": "eg_mut3_config_mode_no_rmw", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 18"}]}
module exti_gpio_core {
  const MODE: str
  const MUT_ID: int

  var fn0: str
  var fn1: str
  var tg0: str
  var tg1: str
  var gen0: int
  var gen1: int
  var prio: str
  var en0: bool
  var en1: bool
  var pd0: bool
  var pd1: bool
  var mode0: str
  var mode1: str
  var dir0: str
  var dir1: str
  var prevGen0: int
  var prevGen1: int
  var lastCfgErr: bool
  var nullDispatch: bool
  var prioStolen: bool
  var modeClobbered: bool
  var dispHappened: bool
  var dispDual: bool
  var lastCbResub: bool

  pure val PIN_COUNT: int = 2
  pure val OOB_MASKS: Set[Set[int]] = Set(Set(2), Set(0, 2))
  pure val FNS: Set[str] = Set("none", "fa", "fb")
  pure val TGS: Set[str] = Set("none", "ta", "tb")
  pure val PRIOS: Set[str] = Set("invalid", "lo", "hi")

  var oobAccess: bool
  var infiniteLoop: bool

  action init = all {
    fn0' = "none", fn1' = "none", tg0' = "none", tg1' = "none",
    gen0' = 0, gen1' = 0, prio' = "invalid",
    en0' = false, en1' = false, pd0' = false, pd1' = false,
    mode0' = "off", mode1' = "off", dir0' = "in", dir1' = "in",
    prevGen0' = 0, prevGen1' = 0, lastCfgErr' = false,
    nullDispatch' = false, prioStolen' = false, modeClobbered' = false,
    dispHappened' = false, dispDual' = false, lastCbResub' = false,
    oobAccess' = false, infiniteLoop' = false,
  }

  // [C:exti_gpio.c:87-120] vsf_gpio_irq_distributor_pin_config:
  // :102-103 write handler_fn/target_ptr BEFORE :106-118 prio check (partial commit on err)
  action actPinConfig(i: int, p: str): bool = {
    nondet f = oneOf(FNS)
    nondet t = oneOf(Set("ta", "tb"))
    val prioOk = (prio == "invalid" or prio == p)
    val checkFirst = (MODE == "fixed" and MUT_ID != 2)
    val allow = if (checkFirst) prioOk else true
    val errResult = not(prioOk)
    val pinWas = if (i == 0) gen0 else gen1
    val firstCfg = (prio == "invalid")
    val newPrio = if (firstCfg) p else prio
    val stolen = (MUT_ID == 2 and errResult and prio != "invalid" and p != prio)
    val fnWas = if (i == 0) fn0 else fn1
    val nextFn = if (allow and f != "none") f else fnWas
    val nextTg = if (allow and f != "none") t else if (allow) "none" else (if (i == 0) tg0 else tg1)
    val nextGen = if (allow and f != "none") (if (pinWas == 1) 2 else 1) else pinWas
    all {
      allow,
      f != "none",
      fn0' = if (i == 0) nextFn else fn0,
      fn1' = if (i == 1) nextFn else fn1,
      tg0' = if (i == 0) nextTg else tg0,
      tg1' = if (i == 1) nextTg else tg1,
      gen0' = if (i == 0) nextGen else gen0,
      gen1' = if (i == 1) nextGen else gen1,
      prio' = if (MUT_ID == 2 and errResult) p else if (errResult) prio else newPrio,
      prioStolen' = (prioStolen or stolen),
      en0' = en0, en1' = en1, pd0' = pd0, pd1' = pd1,
      mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
      prevGen0' = if (i == 0) pinWas else prevGen0,
      prevGen1' = if (i == 1) pinWas else prevGen1,
      lastCfgErr' = errResult,
      nullDispatch' = nullDispatch,
      modeClobbered' = modeClobbered,
      dispHappened' = dispHappened,
      dispDual' = dispDual,
      lastCbResub' = false,
      oobAccess' = oobAccess,
      infiniteLoop' = infiniteLoop,
    }
  }

  // [C:exti_gpio.c:286-302] vsf_exti_gpio_exti_irq_enable/disable (pass-through, unprotected)
  action actIrqEnable(i: int): bool = all {
    en0' = if (i == 0) true else en0,
    en1' = if (i == 1) true else en1,
    fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
    gen0' = gen0, gen1' = gen1, prio' = prio,
    pd0' = pd0, pd1' = pd1,
    mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
    prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = false,
    nullDispatch' = nullDispatch, prioStolen' = prioStolen, modeClobbered' = modeClobbered,
    dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = false,
    oobAccess' = oobAccess, infiniteLoop' = infiniteLoop,
  }

  action actIrqDisable(i: int): bool = all {
    en0' = if (i == 0) false else en0,
    en1' = if (i == 1) false else en1,
    fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
    gen0' = gen0, gen1' = gen1, prio' = prio,
    pd0' = pd0, pd1' = pd1,
    mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
    prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = false,
    nullDispatch' = nullDispatch, prioStolen' = prioStolen, modeClobbered' = modeClobbered,
    dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = false,
    oobAccess' = oobAccess, infiniteLoop' = infiniteLoop,
  }

  // physical EXTI edge asserts pending only for enabled pins
  action actHwPend(i: int): bool = all {
    if (i == 0) en0 else en1,
    pd0' = if (i == 0) true else pd0,
    pd1' = if (i == 1) true else pd1,
    en0' = en0, en1' = en1,
    fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
    gen0' = gen0, gen1' = gen1, prio' = prio,
    mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
    prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = false,
    nullDispatch' = nullDispatch, prioStolen' = prioStolen, modeClobbered' = modeClobbered,
    dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = false,
    oobAccess' = oobAccess, infiniteLoop' = infiniteLoop,
  }

  // [C:exti_gpio.c:62-85] __gpio_irq_distributor_handler: iterate pending pins, call each handler_fn
  action actDispatch = {
    val call0 = pd0 and (MUT_ID == 1 or fn0 != "none")
    val call1 = pd1 and (MUT_ID == 1 or fn1 != "none")
    val nullCall = ((pd0 and fn0 == "none") or (pd1 and fn1 == "none")) and MUT_ID == 1
    all {
      pd0 or pd1,
      fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
      gen0' = gen0, gen1' = gen1, prio' = prio,
      en0' = en0, en1' = en1,
      pd0' = false, pd1' = false,
      mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
      prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = false,
      nullDispatch' = (nullDispatch or nullCall),
      prioStolen' = prioStolen, modeClobbered' = modeClobbered,
      dispHappened' = true,
      dispDual' = (dispDual or (pd0 and pd1)),
      lastCbResub' = (lastCbResub or call0 or call1),
      oobAccess' = oobAccess, infiniteLoop' = infiniteLoop,
    }
  }

  // [C:exti_gpio.c:160-168] vsf_exti_gpio_set_direction (pass-through, unprotected)
  action actSetDirection(i: int): bool = {
    nondet d = oneOf(Set("in", "out"))
    all {
      dir0' = if (i == 0) d else dir0,
      dir1' = if (i == 1) d else dir1,
      fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
      gen0' = gen0, gen1' = gen1, prio' = prio,
      en0' = en0, en1' = en1, pd0' = pd0, pd1' = pd1,
      mode0' = mode0, mode1' = mode1,
      prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = false,
      nullDispatch' = nullDispatch, prioStolen' = prioStolen, modeClobbered' = modeClobbered,
      dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = false,
      oobAccess' = oobAccess, infiniteLoop' = infiniteLoop,
    }
  }

  // [C:exti_gpio.c:304-331] vsf_exti_gpio_config_mode: :320 read, :324 modify, :325 write-back
  // coarse atomic RMW (拆分并发见 exti_gpio_conc)；mut3 直接写 mode 不读旧 cfg
  action actConfigMode(i: int): bool = {
    nondet m = oneOf(Set("off", "rising"))
    val rmw = (MUT_ID != 3)
    all {
      if (i == 0) fn0 != "none" else fn1 != "none",
      mode0' = if (i == 0) m else mode0,
      mode1' = if (i == 1) m else mode1,
      dir0' = if (i == 0 and not(rmw)) "in" else dir0,
      dir1' = if (i == 1 and not(rmw)) "in" else dir1,
      modeClobbered' = (modeClobbered or (not(rmw) and (if (i == 0) dir0 != "in" else dir1 != "in"))),
      fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
      gen0' = gen0, gen1' = gen1, prio' = prio,
      en0' = en0, en1' = en1, pd0' = pd0, pd1' = pd1,
      prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = false,
      nullDispatch' = nullDispatch, prioStolen' = prioStolen,
      dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = false,
      oobAccess' = oobAccess, infiniteLoop' = infiniteLoop,
    }
  }

  // Negative-domain action: out-of-range high pin_mask (bits >= PIN_COUNT),
  // where vsf_bitmap_ffs(..., PIN_COUNT) returns -1.
  // Safe contract must terminate without OOB access or infinite loop and preserve state.
  action actOutOfRangePinMask: bool = {
    nondet mask = oneOf(OOB_MASKS)
    val oobBits = mask.filter(p => p >= PIN_COUNT)
    val validBits = mask.filter(p => p >= 0 and p < PIN_COUNT)
    val ffsRes = if (validBits.size() == 0) -1 else if (validBits.contains(0)) 0 else 1
    val unguardedFfs = (MUT_ID == 4)
    all {
      oobBits.size() > 0,
      fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
      gen0' = gen0, gen1' = gen1, prio' = prio,
      en0' = en0, en1' = en1, pd0' = pd0, pd1' = pd1,
      mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
      prevGen0' = gen0, prevGen1' = gen1, lastCfgErr' = true,
      nullDispatch' = nullDispatch, prioStolen' = prioStolen, modeClobbered' = modeClobbered,
      dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = false,
      oobAccess' = (oobAccess or unguardedFfs),
      infiniteLoop' = (infiniteLoop or (unguardedFfs and ffsRes == -1)),
    }
  }

  action step = any {
    actPinConfig(0, "lo"),
    actPinConfig(0, "hi"),
    actPinConfig(1, "lo"),
    actPinConfig(1, "hi"),
    actIrqEnable(0),
    actIrqEnable(1),
    actIrqDisable(0),
    actIrqDisable(1),
    actHwPend(0),
    actHwPend(1),
    actDispatch,
    actConfigMode(0),
    actConfigMode(1),
    actSetDirection(0),
    actSetDirection(1),
    actOutOfRangePinMask,
  }

  invariant invTypeOk =
    fn0.in(FNS) and fn1.in(FNS) and tg0.in(TGS) and tg1.in(TGS)
    and gen0.in(0.to(2)) and gen1.in(0.to(2))
    and prio.in(PRIOS)
    and en0.in(Set(false, true)) and en1.in(Set(false, true))
    and pd0.in(Set(false, true)) and pd1.in(Set(false, true))
    and mode0.in(Set("off", "rising")) and mode1.in(Set("off", "rising"))
    and dir0.in(Set("in", "out")) and dir1.in(Set("in", "out"))
    and prevGen0.in(0.to(2)) and prevGen1.in(0.to(2))
    and lastCfgErr.in(Set(false, true))
    and nullDispatch.in(Set(false, true))
    and prioStolen.in(Set(false, true))
    and modeClobbered.in(Set(false, true))
    and dispHappened.in(Set(false, true))
    and dispDual.in(Set(false, true))
    and lastCbResub.in(Set(false, true))
    and oobAccess.in(Set(false, true))
    and infiniteLoop.in(Set(false, true))

  // [EG-REG] 分发表一致性：注册 handler 时 fn 与 tgt 同代次成对
  invariant invRegPair =
    ((fn0 == "none") iff (tg0 == "none"))
    and ((fn1 == "none") iff (tg1 == "none"))
    and (fn0 != "none" implies tg0 != "none")
    and (fn1 != "none" implies tg1 != "none")

  // [EG-ERR] pin_config 返回错误（prio 不匹配）时不得已改动分发表
  invariant invNoPartialCommit =
    not(lastCfgErr)
    or (gen0 == prevGen0 and gen1 == prevGen1)

  // [EG-PRIO] 一经设定 distributor prio 不得被不匹配配置改写
  invariant invPrioStable = not(prioStolen)

  // [EG-DISPATCH] 仅分发已注册 pin 的 handler（mut1 捕获点）
  invariant invNoDispatchUnregistered = not(nullDispatch)

  // [EG-MODE] config_mode 不得整体覆写非 EXTI 配置字段（mut3 捕获点）
  invariant invModePreserved = not(modeClobbered)

  // [EG-OOB] out-of-range high pin_mask must terminate without OOB access or infinite loop
  invariant invNoOobAccess = not(oobAccess)
  invariant invTerminates = not(infiniteLoop)

  invariant invInductive =
    invTypeOk
    and invRegPair
    and invNoPartialCommit
    and invPrioStable
    and invNoDispatchUnregistered
    and invModePreserved
    and invNoOobAccess
    and invTerminates

  // [WIT-EG-1] 见证：双 pin 同次 ISR 分发可达
  invariant noWitEgDualDispatch = not(dispDual)
  // [WIT-EG-2] 见证：prio 不匹配被拒可达
  invariant noWitEgPrioReject = not(lastCfgErr)
  // [WIT-EG-3] 见证：注册后分发可达
  invariant noWitEgRegDispatch = not(dispHappened and fn0 != "none")
  // [WIT-EG-4] 见证：config_mode 可达
  invariant noWitEgModeCfg = not((mode0 == "rising") or (mode1 == "rising"))
}

module exti_gpio {
  import exti_gpio_core(MODE = "current_legacy", MUT_ID = 0).*
}

module exti_gpio_fixed {
  import exti_gpio_core(MODE = "fixed", MUT_ID = 0).*
}

module eg_mut1_dispatch_ignores_null {
  import exti_gpio_core(MODE = "fixed", MUT_ID = 1).*
}

module eg_mut2_prio_mismatch_accepted {
  import exti_gpio_core(MODE = "fixed", MUT_ID = 2).*
}

module eg_mut3_config_mode_no_rmw {
  import exti_gpio_core(MODE = "fixed", MUT_ID = 3).*
}

module eg_mut4_oob_pin_mask {
  import exti_gpio_core(MODE = "fixed", MUT_ID = 4).*
}
