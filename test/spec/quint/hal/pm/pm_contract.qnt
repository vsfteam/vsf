// PM 契约（vsf_template_pm.h + pm/pm_template.h）
// 源码事实：vsf_template_pm.h 为空壳（无类型/无 API/无宏契约，:30-53 仅区块注释）；
// pm_template.h 仅经 vsf_template_instance_declaration.h 实例化单例 _pm（:24-44），无任何 vsf_pm_* 操作集。
// 本模型固化「无公共 PM 合同」这一现状：唯一动作恒等，不变式恒真。
module pm_contract {
  var visited: bool

  action init =
    all { visited' = false }

  action stepNoop: bool =
    all { visited' = visited }

  action stepVisit: bool =
    all { visited' = true }

  action step = any {
    stepNoop,
    stepVisit,
  }

  // [PM-1] 模板无 API：无任何可建模的状态迁移合同（visited 仅证明模型连通）
  invariant invPmNoContract =
    visited.in(Set(false, true))

  // [IND]
  invariant invInductive = invPmNoContract

  // [WIT] 模型连通（探针自身可达）
  invariant noWitPmConnected = not(visited)
}
