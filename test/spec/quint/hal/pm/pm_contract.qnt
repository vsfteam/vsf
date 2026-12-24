// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["pm_mut1_oob_domain_accept", "pm_mut2_zero_div_accept"], "entries": [{"id": "hal_pm_contract", "main": "pm_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 13"}, {"id": "hal_pm_ind", "main": "pm_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}]}
// PM 契约（vsf_template_pm.h + pm/pm_template.h）
// 源码事实：vsf_template_pm.h 为空壳（无类型/无 API/无宏契约，:30-53 仅区块注释）；
// pm_template.h 仅经 vsf_template_instance_declaration.h 实例化单例 _pm（:24-44），无任何 vsf_pm_* 操作集。
// 本模型固化「无公共 PM 合同」现状，并补充标准电源/时钟域与分频器的负向/越界输入防线（无效域 ID、prescaler==0 / div==0、NULL cfg 干净拒绝且无除零）。
module pm_contract_core {
  const MUT_ID: int

  pure val MAX_DOMAIN_ID: int = 1
  pure val MAX_DIV: int = 4

  var visited: bool
  var domainMask: Set[int]
  var clockDiv: int
  var lastReject: bool
  var paramViolation: bool
  var divZeroViolation: bool

  action init = all {
    visited' = false,
    domainMask' = Set(),
    clockDiv' = 1,
    lastReject' = false,
    paramViolation' = false,
    divZeroViolation' = false,
  }

  action stepNoop: bool = all {
    visited' = visited,
    domainMask' = domainMask,
    clockDiv' = clockDiv,
    lastReject' = false,
    paramViolation' = paramViolation,
    divZeroViolation' = divZeroViolation,
  }

  action stepVisit: bool = all {
    visited' = true,
    domainMask' = domainMask,
    clockDiv' = clockDiv,
    lastReject' = false,
    paramViolation' = paramViolation,
    divZeroViolation' = divZeroViolation,
  }

  // 负向/越界域：电源/时钟域 ID 控制（合法域 0..MAX_DOMAIN_ID，越界 -1 / 2 干净拒绝）
  action actPowerDomainCtrl: bool = {
    nondet domId = oneOf(Set(-1, 0, 1, 2))
    nondet en = oneOf(Set(false, true))
    val validDom = domId.in(0.to(MAX_DOMAIN_ID))
    val acceptBad = (not(validDom) and MUT_ID == 1)
    val nextMask =
      if (validDom) (if (en) domainMask.union(Set(domId)) else domainMask.exclude(Set(domId)))
      else domainMask
    all {
      visited' = visited,
      domainMask' = nextMask,
      clockDiv' = clockDiv,
      lastReject' = (not(validDom) and not(acceptBad)),
      paramViolation' = (paramViolation or acceptBad),
      divZeroViolation' = divZeroViolation,
    }
  }

  // 负向/越界域：时钟分频配置（prescaler/div == 0、越界 clkId、NULL cfg 干净拒绝且无除零）
  action actClockDivConfig: bool = {
    nondet clkId = oneOf(Set(-1, 0, 1, 2))
    nondet div = oneOf(0.to(MAX_DIV))
    nondet nullCfg = oneOf(Set(false, true))
    val validClk = clkId.in(0.to(MAX_DOMAIN_ID))
    val validCfg = validClk and div > 0 and not(nullCfg)
    val acceptZeroDiv = (div == 0 and MUT_ID == 2)
    val nextDiv = if (validCfg) div else if (acceptZeroDiv) 0 else clockDiv
    all {
      visited' = visited,
      domainMask' = domainMask,
      clockDiv' = nextDiv,
      lastReject' = (not(validCfg) and not(acceptZeroDiv)),
      paramViolation' = (paramViolation or (not(validCfg) and acceptZeroDiv)),
      divZeroViolation' = (divZeroViolation or acceptZeroDiv),
    }
  }

  action step = any {
    stepNoop,
    stepVisit,
    actPowerDomainCtrl,
    actClockDivConfig,
  }

  // [PM-1] 模板无 API：无任何可建模的状态迁移合同（visited 仅证明模型连通）
  invariant invPmNoContract =
    visited.in(Set(false, true))

  // [PM-2] 电源/时钟域 ID 有界，越界域 ID 不污染 domainMask
  invariant invPmDomainBounds =
    domainMask.subseteq(0.to(MAX_DOMAIN_ID))

  // [PM-3] 时钟分频器严格非零（防止 div==0 / prescaler==0 除零 UB）
  invariant invPmClockDivNonZero =
    clockDiv.in(1.to(MAX_DIV)) and not(divZeroViolation)

  // [PM-4] 负向/越界输入干净拒绝
  invariant invPmNegativeDomain =
    not(paramViolation)

  // [IND]
  invariant invInductive =
    invPmNoContract
    and invPmDomainBounds
    and invPmClockDivNonZero
    and invPmNegativeDomain
    and lastReject.in(Set(false, true))
    and paramViolation.in(Set(false, true))
    and divZeroViolation.in(Set(false, true))

  // [WIT] 模型连通（探针自身可达）
  invariant noWitPmConnected = not(visited)
  // [WIT-NEG] 负向输入干净拒绝可达
  invariant noWitPmNegReject = not(lastReject)
}

module pm_contract {
  import pm_contract_core(MUT_ID = 0).*
}

module pm_mut1_oob_domain_accept {
  import pm_contract_core(MUT_ID = 1).*
}

module pm_mut2_zero_div_accept {
  import pm_contract_core(MUT_ID = 2).*
}
