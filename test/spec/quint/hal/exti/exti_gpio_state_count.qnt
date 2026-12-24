// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_exti_gpio_state_count_reach", "main": "exti_gpio_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 18"}, {"id": "hal_exti_gpio_state_count_inv", "main": "exti_gpio_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 18"}]}
module exti_gpio_state_count {
  import exti_gpio_core(MODE = "fixed", MUT_ID = 0).* from "./exti_gpio"

  // 小界子模型：pin1 冻结、双 pin 分发关闭，聚焦 pin0 注册/使能/挂起/分发与 mode/direction 配置
  action stepSmall = any {
    actPinConfig(0, "lo"),
    actIrqEnable(0),
    actIrqDisable(0),
    actHwPend(0),
    actDispatch,
    actConfigMode(0),
    actSetDirection(0),
  }

  // [COUNT-PROBE] 小界状态数比对不变式
  invariant invSmallInductive =
    invInductive
    and (fn1 == "none") and (tg1 == "none") and (gen1 == 0)
    and (not(en1)) and (not(pd1)) and (mode1 == "off") and (dir1 == "in")
    and (not(dispDual))
    and (prio.in(Set("invalid", "lo")))
    and (fn0.in(Set("none", "fa", "fb"))) and (tg0.in(Set("none", "ta", "tb")))
    and (gen0.in(0.to(2)))
    and (fn0 != "none" implies (tg0.in(Set("ta", "tb")) and gen0 != 0))
    and (fn0 == "none" implies (tg0 == "none" and gen0 == 0))
    and (not(lastCfgErr))
    and (prevGen1 == 0)

  // 不变式域枚举
  action initAllInv = {
    nondet fn = oneOf(Set("none", "fa", "fb"))
    nondet tg = oneOf(Set("none", "ta", "tb"))
    nondet g = oneOf(0.to(2))
    nondet pr = oneOf(Set("invalid", "lo"))
    nondet e = oneOf(Set(false, true))
    nondet p = oneOf(Set(false, true))
    nondet d = oneOf(Set("in", "out"))
    nondet dh = oneOf(Set(false, true))
    nondet m0 = oneOf(Set("off", "rising"))
    all {
      fn0' = fn,
      tg0' = tg,
      gen0' = g,
      fn1' = "none",
      tg1' = "none",
      gen1' = 0,
      prio' = pr,
      en0' = e,
      en1' = false,
      pd0' = p,
      pd1' = false,
      mode0' = m0,
      mode1' = "off",
      dir0' = d,
      dir1' = "in",
      prevGen0' = g,
      prevGen1' = 0,
      lastCfgErr' = false,
      nullDispatch' = false,
      prioStolen' = false,
      modeClobbered' = false,
      dispHappened' = dh,
      dispDual' = false,
      lastCbResub' = false,
      invSmallInductive,
    }
  }

  action stepNoop = all {
    fn0' = fn0, fn1' = fn1, tg0' = tg0, tg1' = tg1,
    gen0' = gen0, gen1' = gen1, prio' = prio,
    en0' = en0, en1' = en1, pd0' = pd0, pd1' = pd1,
    mode0' = mode0, mode1' = mode1, dir0' = dir0, dir1' = dir1,
    prevGen0' = prevGen0, prevGen1' = prevGen1, lastCfgErr' = lastCfgErr,
    nullDispatch' = nullDispatch, prioStolen' = prioStolen, modeClobbered' = modeClobbered,
    dispHappened' = dispHappened, dispDual' = dispDual, lastCbResub' = lastCbResub,
  }
}
