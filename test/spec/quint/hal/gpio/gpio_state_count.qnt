// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_gpio_state_count_reach", "main": "gpio_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 11"}, {"id": "hal_gpio_state_count_inv", "main": "gpio_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 11"}]}
// GPIO 契约小界状态数对账探针（判据 3）
// 可达态（init+stepSmall 穷举）vs invSmallInductive 域（initAllInv+stepNoop 枚举）差额逐类归因
module gpio_state_count {
  import gpio_contract_core(MUT_ID = 0).* from "./gpio_contract"

  // 小界子模型：固定批量域与能力位组合，关闭批量/端口配置动作
  action stepSmall = any {
    actWrite,
    actToggle,
    actSetDirection,
    actSwitchDirection,
    actOutputAndSet,
    actOutputAndClear,
    actEnvDrive,
  }

  // [COUNT-PROBE] 小界状态数比对不变式（关闭批量动作的形状约束）
  invariant invSmallInductive =
    invInductive
    and g.cfgMask == Set()
    and batchApplied == 0
    and batchErr == "none"
    and (capOuSet implies not(oasAssert) and not(oasEffectNoCap))
    and (capOuClr implies not(oacAssert) and not(oacEffectNoCap))

  // 不变式域全赋值探针：initAllInv 枚举 invSmallInductive 兼容的初态全集，stepNoop 恒等
  action initAllInv = {
    nondet o = oneOf(MASKS)
    nondet d = oneOf(MASKS)
    nondet cfg = oneOf(MASKS)
    nondet lvl = oneOf(MASKS)
    nondet cs = oneOf(Set(false, true))
    nondet cc = oneOf(Set(false, true))
    nondet ow = oneOf(Set(false, true))
    nondet ot = oneOf(Set(false, true))
    nondet od = oneOf(Set(false, true))
    nondet oas = oneOf(Set(false, true))
    nondet oac = oneOf(Set(false, true))
    nondet oaas = oneOf(Set(false, true))
    nondet oaca = oneOf(Set(false, true))
    nondet oaenc = oneOf(Set(false, true))
    nondet oaenc2 = oneOf(Set(false, true))
    val g0 = { outReg: o, dir: d, cfgMask: cfg }
    all {
      g' = g0,
      envLvl' = lvl,
      capOuSet' = cs,
      capOuClr' = cc,
      okWrite' = ow,
      okToggle' = ot,
      okDir' = od,
      okOas' = oas,
      okOac' = oac,
      oasAssert' = oaas,
      oacAssert' = oaca,
      oasEffectNoCap' = oaenc,
      oacEffectNoCap' = oaenc2,
      batchApplied' = 0,
      batchErr' = "none",
      invSmallInductive,
    }
  }

  action stepNoop = all {
    g' = g, envLvl' = envLvl, capOuSet' = capOuSet, capOuClr' = capOuClr,
    okWrite' = okWrite, okToggle' = okToggle, okDir' = okDir,
    okOas' = okOas, okOac' = okOac, oasAssert' = oasAssert, oacAssert' = oacAssert,
    oasEffectNoCap' = oasEffectNoCap, oacEffectNoCap' = oacEffectNoCap,
    batchApplied' = batchApplied, batchErr' = batchErr,
  }
}
