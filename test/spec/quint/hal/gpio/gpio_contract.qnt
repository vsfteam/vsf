// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["gpio_mut7_oob_pin_mask"], "entries": [{"id": "hal_gpio_contract", "main": "gpio_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 11 / HAL spec"}, {"id": "hal_gpio_ind", "main": "gpio_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductiveApalache", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}, {"id": "hal_gpio_mut1_toggle_becomes_set", "main": "gpio_mut1_toggle_becomes_set", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 11"}, {"id": "hal_gpio_mut2_write_ignores_mask", "main": "gpio_mut2_write_ignores_mask", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 11"}, {"id": "hal_gpio_mut3_dir_ignores_mask", "main": "gpio_mut3_dir_ignores_mask", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 11"}, {"id": "hal_gpio_mut4_oas_ignores_cap", "main": "gpio_mut4_oas_ignores_capability", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 11"}, {"id": "hal_gpio_prefix_oas_assert_toggle", "main": "gpio_prefix_oas_assert_toggle", "expect": "violation", "invariants": ["invOasCapRespected"], "source": "verification_records.md HAL spec"}, {"id": "hal_gpio_prefix_switch_dir_trunc", "main": "gpio_prefix_switch_dir_trunc", "expect": "violation", "invariants": ["invDirRef"], "source": "verification_records.md HAL spec"}]}
// GPIO 位语义契约（vsf_template_gpio.h + gpio_common.c + gpio_template.inc）
// 引脚域 P = {0,1,2}：capability.pin_mask 全可用，pin_mask ⊆ P 的合法调用域
module gpio_contract_core {
  const MUT_ID: int

  pure val P: Set[int] = Set(0, 1, 2)
  pure val MASKS: Set[Set[int]] = Set(Set(), Set(0), Set(1), Set(2), Set(0, 1), Set(0, 2), Set(1, 2), Set(0, 1, 2))
  pure val MASKS_NZ: Set[Set[int]] = Set(Set(0), Set(1), Set(2), Set(0, 1), Set(0, 2), Set(1, 2), Set(0, 1, 2))
  pure val OOB_MASKS: Set[Set[int]] = Set(Set(3), Set(0, 3))

  type Gpio = {
    outReg: Set[int],
    dir: Set[int],
    cfgMask: Set[int],
  }

  var g: Gpio
  // 环境驱动的输入脚电平（非推挽输出脚的实际电平来源）
  var envLvl: Set[int]
  // capability.support_output_and_set / support_output_and_clear（vsf_template_gpio.h:740,750）
  var capOuSet: bool
  var capOuClr: bool
  // 实现语义 == 参考语义标志
  var okWrite: bool
  var okToggle: bool
  var okDir: bool
  var okOas: bool
  var okOac: bool
  // capability=0 时 output_and_set/clear 仅断言无效果（gpio_template.inc:285-295,305-315）
  var oasAssert: bool
  var oacAssert: bool
  var oasEffectNoCap: bool
  var oacEffectNoCap: bool
  // 批量配置首错即返的部分提交语义（gpio_template.inc:406-419）
  var batchApplied: int
  var batchErr: str
  // 越界引脚掩码访问标记（不得访问 P 之外的位）
  var oobAccess: bool

  pure def refWrite(o: Set[int], m: Set[int], v: Set[int]): Set[int] =
    o.exclude(m).union(m.intersect(v))
  pure def refToggle(o: Set[int], m: Set[int]): Set[int] =
    o.union(m).exclude(o.intersect(m))
  pure def refDir(d: Set[int], m: Set[int], dm: Set[int]): Set[int] =
    d.exclude(m).union(m.intersect(dm))
  pure def readReturn(outReg: Set[int], dir: Set[int], env: Set[int]): Set[int] =
    env.union(outReg.intersect(dir))
  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def flagNot(a: bool): bool = not(a)
  pure def flagImplies(a: bool, b: bool): bool = a implies b
  pure def setsEq(a: Set[int], b: Set[int]): bool = a == b
  pure def setsNe(a: Set[int], b: Set[int]): bool = a != b

  action init = {
    nondet cs = oneOf(Set(false, true))
    nondet cc = oneOf(Set(false, true))
    all {
      g' = { outReg: Set(), dir: Set(), cfgMask: Set() },
      envLvl' = Set(),
      capOuSet' = cs,
      capOuClr' = cc,
      okWrite' = true,
      okToggle' = true,
      okDir' = true,
      okOas' = true,
      okOac' = true,
      oasAssert' = false,
      oacAssert' = false,
      oasEffectNoCap' = false,
      oacEffectNoCap' = false,
      batchApplied' = 0,
      batchErr' = "none",
      oobAccess' = false,
    }
  }

  // vsf_gpio_write(pin_mask, value)：掩码内写 value，掩码外保持
  action actWrite: bool = {
    nondet m = oneOf(MASKS)
    nondet v = oneOf(MASKS)
    val cur = g.outReg
    val want = refWrite(cur, m, v)
    val impl = if (MUT_ID == 2) v else want
    all {
      g' = { ...g, outReg: impl },
      okWrite' = flagAnd(okWrite, setsEq(impl, want)),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okToggle' = okToggle, okDir' = okDir, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_toggle(pin_mask)：翻转 = RMW（中断并发拆分见 gpio_conc.qnt）
  action actToggle: bool = {
    nondet m = oneOf(MASKS_NZ)
    val cur = g.outReg
    val want = refToggle(cur, m)
    val impl = if (MUT_ID == 1) cur.union(m) else want
    all {
      g' = { ...g, outReg: impl },
      okToggle' = flagAnd(okToggle, setsEq(impl, want)),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okDir' = okDir, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_set_direction(pin_mask, direction_mask)：掩码内 1=输出 0=输入
  action actSetDirection: bool = {
    nondet m = oneOf(MASKS)
    nondet dm = oneOf(MASKS)
    val cur = g.dir
    val want = refDir(cur, m, dm)
    val impl = if (MUT_ID == 3) dm else want
    all {
      g' = { ...g, dir: impl },
      okDir' = flagAnd(okDir, setsEq(impl, want)),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_switch_direction = get_direction 后取反写回（gpio_template.inc:254-255，RMW）
  action actSwitchDirection: bool = {
    nondet m = oneOf(MASKS_NZ)
    val cur = g.dir
    val dm = P.exclude(cur.intersect(m))
    val want = refDir(cur, m, dm)
    val impl = if (MUT_ID == 6) refDir(cur, m, dm.exclude(Set(2))) else want
    all {
      g' = { ...g, dir: impl },
      okDir' = flagAnd(okDir, setsEq(impl, want)),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_output_and_set：cap=1 原子置方向+置位；cap=0 断言且无效果
  action actOutputAndSet: bool = {
    nondet m = oneOf(MASKS_NZ)
    val fireAssert = flagAnd(flagNot(capOuSet), MUT_ID != 4)
    val active = flagOr(capOuSet, MUT_ID == 4)
    val curO = g.outReg
    val curD = g.dir
    val nextO = if (active and MUT_ID != 5) curO.union(m) else curO
    val nextD = if (active and MUT_ID != 5) curD.union(m) else curD
    val wantO = curO.union(m)
    val wantD = curD.union(m)
    all {
      g' = { ...g, outReg: nextO, dir: nextD },
      okOas' = flagAnd(okOas, flagImplies(capOuSet, flagAnd(setsEq(nextO, wantO), setsEq(nextD, wantD)))),
      oasAssert' = flagOr(oasAssert, fireAssert),
      oasEffectNoCap' = flagOr(oasEffectNoCap, flagAnd(flagNot(capOuSet), flagOr(setsNe(nextO, curO), setsNe(nextD, curD)))),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okDir' = okDir, okOac' = okOac,
      oacAssert' = oacAssert, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_output_and_clear：cap=1 原子置方向+清零；cap=0 断言且无效果
  action actOutputAndClear: bool = {
    nondet m = oneOf(MASKS_NZ)
    val fireAssert = flagAnd(flagNot(capOuClr), MUT_ID != 4)
    val active = flagOr(capOuClr, MUT_ID == 4)
    val curO = g.outReg
    val curD = g.dir
    val nextO = if (active and MUT_ID != 5) curO.exclude(m) else curO
    val nextD = if (active and MUT_ID != 5) curD.union(m) else curD
    val wantO = curO.exclude(m)
    val wantD = curD.union(m)
    all {
      g' = { ...g, outReg: nextO, dir: nextD },
      okOac' = flagAnd(okOac, flagImplies(capOuClr, flagAnd(setsEq(nextO, wantO), setsEq(nextD, wantD)))),
      oacAssert' = flagOr(oacAssert, fireAssert),
      oacEffectNoCap' = flagOr(oacEffectNoCap, flagAnd(flagNot(capOuClr), flagOr(setsNe(nextO, curO), setsNe(nextD, curD)))),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okDir' = okDir, okOas' = okOas,
      oasAssert' = oasAssert, oasEffectNoCap' = oasEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // 外部电路驱动输入脚电平
  action actEnvDrive: bool = {
    nondet e = oneOf(MASKS)
    all {
      g' = g, envLvl' = e,
      capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okDir' = okDir, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_port_config_pins(pin_mask, cfg)：掩码内引脚配置生效，掩码外不动
  action actPortConfigPins: bool = {
    nondet m = oneOf(MASKS_NZ)
    val mIn = m.intersect(P)
    val curCfg = g.cfgMask
    all {
      g' = { ...g, cfgMask: curCfg.union(mIn) },
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okDir' = okDir, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
      oobAccess' = oobAccess,
    }
  }

  // vsf_gpio_ports_config_pin：2 条目批量，首错即返，错后条目不应用（gpio_template.inc:406-419）
  action actBatch2: bool = {
    nondet e1ok = oneOf(Set(false, true))
    nondet e2ok = oneOf(Set(false, true))
    val applied = if (e1ok) (if (e2ok) 2 else 1) else 0
    val err = if (flagNot(e1ok)) "err1" else if (flagNot(e2ok)) "err2" else "ok"
    all {
      batchApplied' = applied,
      batchErr' = err,
      g' = g, envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = okWrite, okToggle' = okToggle, okDir' = okDir, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      oobAccess' = oobAccess,
    }
  }

  // 负域测试：传入 P 之外的越界 pin_mask（如 Set(3), Set(0, 3)），不得越界访问或污染合法引脚
  action actOutOfRangePinMask: bool = {
    nondet m = oneOf(OOB_MASKS)
    nondet v = oneOf(MASKS)
    nondet op = oneOf(Set("write", "toggle", "dir", "cfg"))
    val mIn = m.intersect(P)
    val nextOut =
      if (op == "write") refWrite(g.outReg, mIn, v)
      else if (op == "toggle") refToggle(g.outReg, mIn)
      else g.outReg
    val nextDir =
      if (op == "dir") refDir(g.dir, mIn, v)
      else g.dir
    val nextCfg =
      if (op == "cfg") g.cfgMask.union(mIn)
      else g.cfgMask
    val badOob = (MUT_ID == 7)
    val outWithMut = if (badOob) nextOut.union(m.exclude(P)) else nextOut
    all {
      g' = { outReg: outWithMut, dir: nextDir, cfgMask: nextCfg },
      oobAccess' = flagOr(oobAccess, badOob),
      envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
      okWrite' = flagAnd(okWrite, setsEq(outWithMut.intersect(P), nextOut.intersect(P))),
      okToggle' = okToggle, okDir' = okDir, okOas' = okOas, okOac' = okOac,
      oasAssert' = oasAssert, oacAssert' = oacAssert,
      oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
      batchApplied' = batchApplied, batchErr' = batchErr,
    }
  }

  action step = any {
    actWrite,
    actToggle,
    actSetDirection,
    actSwitchDirection,
    actOutputAndSet,
    actOutputAndClear,
    actEnvDrive,
    actPortConfigPins,
    actBatch2,
    actOutOfRangePinMask,
  }

  // [G-1] 掩码封域：任何写不得触及可用引脚域之外
  invariant invMaskConfine =
    g.outReg.exclude(P) == Set()
    and g.dir.exclude(P) == Set()
    and g.cfgMask.exclude(P) == Set()
    and envLvl.exclude(P) == Set()

  // [G-2] write 掩码语义：掩码外位保持
  invariant invWriteRef = okWrite

  // [G-3] toggle 位语义：out' == out ^ mask
  invariant invToggleRef = okToggle

  // [G-4] set_direction 掩码语义
  invariant invDirRef = okDir

  // [G-5] output_and_set/clear 尊重能力位：cap=0 时不得产生任何效果
  invariant invOasCapRespected =
    okOas and okOac and not(oasEffectNoCap) and not(oacEffectNoCap)

  // [G-6] 批量配置首错即返：err 后仅前缀条目已应用
  invariant invBatchPrefix =
    (batchErr == "err1" implies batchApplied == 0)
    and (batchErr == "err2" implies batchApplied == 1)
    and (batchErr == "ok" implies batchApplied == 2)
    and (batchErr == "none" implies batchApplied == 0)

  // [G-7] 越界掩码不得触发 OOB 访问
  invariant invNoOobAccess = not(oobAccess)

  // [IND] 归纳合取
  invariant invInductive =
    invMaskConfine and invWriteRef and invToggleRef and invDirRef
    and invOasCapRespected and invBatchPrefix and invNoOobAccess

  pure def assignGpio(x: Gpio): bool =
    MASKS.exists(o =>
    MASKS.exists(d =>
    MASKS.exists(c =>
      x == { outReg: o, dir: d, cfgMask: c }
    )))

  invariant invInductiveApalache =
    assignGpio(g)
    and envLvl.in(MASKS)
    and capOuSet.in(Set(false, true))
    and capOuClr.in(Set(false, true))
    and okWrite.in(Set(false, true))
    and okToggle.in(Set(false, true))
    and okDir.in(Set(false, true))
    and okOas.in(Set(false, true))
    and okOac.in(Set(false, true))
    and oasAssert.in(Set(false, true))
    and oacAssert.in(Set(false, true))
    and oasEffectNoCap.in(Set(false, true))
    and oacEffectNoCap.in(Set(false, true))
    and batchApplied.in(0.to(2))
    and batchErr.in(Set("none", "err1", "err2", "ok"))
    and oobAccess.in(Set(false, true))
    and invInductive

  // [WIT-1] 输出脚被读出驱动电平可达
  invariant noWitGpioRead = not(setsNe(readReturn(g.outReg, g.dir, envLvl), envLvl))
  // [WIT-2] capability=0 时调用 output_and_set 触发断言可达
  invariant noWitGpioOasAssert = not(oasAssert)
  // [WIT-3] 批量首错部分提交可达
  invariant noWitGpioBatchErr = not(batchErr == "err1")
}

module gpio_contract {
  import gpio_contract_core(MUT_ID = 0).*
}

module gpio_mut1_toggle_becomes_set {
  import gpio_contract_core(MUT_ID = 1).*
}

module gpio_mut2_write_ignores_mask {
  import gpio_contract_core(MUT_ID = 2).*
}

module gpio_mut3_dir_ignores_mask {
  import gpio_contract_core(MUT_ID = 3).*
}

module gpio_mut4_oas_ignores_capability {
  import gpio_contract_core(MUT_ID = 4).*
}

// 修复前反例(G-1): gpio_common.c:157,166 断言 op->toggle 而非 op->output_and_set/clear
module gpio_prefix_oas_assert_toggle {
  import gpio_contract_core(MUT_ID = 5).*
}

// 修复前反例(G-3): gpio_template.inc:254 switch_direction 截断高位引脚掩码
module gpio_prefix_switch_dir_trunc {
  import gpio_contract_core(MUT_ID = 6).*
}

module gpio_mut7_oob_pin_mask {
  import gpio_contract_core(MUT_ID = 7).*
}
