// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_swi_conc_fixed", "main": "swi_conc_fixed_deferred", "expect": "pass", "invariants": ["invNoTornPair", "invNoSilentOverwrite"], "source": "verification_records.md 记录 14 / VSF spec"}, {"id": "hal_swi_conc_current", "main": "swi_conc_current_unprotected", "expect": "violation", "invariants": ["invNoTornPair"], "source": "verification_records.md VSF spec"}]}
// SWI 并发：已使能槽位重装 handler/param 与 ISR 交错（保护区拆分）
// C 事实基线：arm/vsf_swi_template.inc:91-92 先写 handler 再写 param，无任何 vsf_protect；
// 槽位已使能（NVIC_EnableIRQ 已执行）时重装可被 ISR 抢占 → 新 handler + 旧 param 撕裂。
module swi_conc_core {
  const DEFER: bool

  var hSet: bool
  var param: int
  var pend: bool
  var inIsr: bool
  var isrParam: int
  // 线程程序计数器：0=空闲，1=已写 handler 未写 param（撕裂窗口）
  var lowPc: int
  var torn: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagNot(a: bool): bool = not(a)
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def intsEq(a: int, b: int): bool = a == b
  pure def flagImplies(a: bool, b: bool): bool = a implies b

  action init = {
    nondet hs = oneOf(Set(false, true))
    nondet pv = oneOf(0.to(1))
    all {
      hSet' = hs,
      param' = pv,
      pend' = false,
      inIsr' = false,
      isrParam' = -1,
      lowPc' = 0,
      torn' = false,
    }
  }

  // 重装阶段 1（:91 写 handler）
  action lowReinitP1: bool =
    all {
      flagNot(DEFER),
      lowPc == 0,
      hSet' = true,
      lowPc' = 1,
      param' = param, pend' = pend, inIsr' = inIsr, isrParam' = isrParam, torn' = torn,
    }

  // 重装阶段 2（:92 写 param）
  action lowReinitP2: bool = {
    nondet pv = oneOf(0.to(1))
    all {
      lowPc == 1,
      param' = pv,
      lowPc' = 0,
      torn' = flagOr(torn, inIsr),
      hSet' = hSet, pend' = pend, inIsr' = inIsr, isrParam' = isrParam,
    }
  }

  // 修复建议：重装整体原子且仅在 ISR 空闲时执行
  action lowReinitAtomic: bool = {
    nondet pv = oneOf(0.to(1))
    all {
      DEFER,
      flagNot(inIsr),
      hSet' = true,
      param' = pv,
      lowPc' = 0,
      pend' = pend, inIsr' = inIsr, isrParam' = isrParam, torn' = torn,
    }
  }

  // vsf_drv_usr_swi_trigger：NVIC_SetPendingIRQ（:108）
  action actTrigger: bool =
    all {
      pend' = true,
      hSet' = hSet, param' = param, inIsr' = inIsr, isrParam' = isrParam, lowPc' = lowPc, torn' = torn,
    }

  // ISR 激活：pending 清零、捕获 param（:34-40）
  action actIsrEnter: bool =
    all {
      pend,
      flagNot(inIsr),
      pend' = false,
      inIsr' = true,
      isrParam' = param,
      hSet' = hSet, param' = param, lowPc' = lowPc, torn' = torn,
    }

  action actIsrExit: bool =
    all {
      inIsr,
      inIsr' = false,
      isrParam' = -1,
      hSet' = hSet, param' = param, pend' = pend, lowPc' = lowPc, torn' = torn,
    }

  action step = any {
    lowReinitP1,
    lowReinitP2,
    lowReinitAtomic,
    actTrigger,
    actIsrEnter,
    actIsrExit,
  }

  // [SC-1] handler/param 配对：ISR 执行期间参数不得被重装撕裂
  invariant invNoTornPair =
    flagImplies(inIsr, intsEq(isrParam, param))

  // [SC-2] 形状：撕裂窗口与 ISR 互斥即无撕裂
  invariant invNoSilentOverwrite = not(torn)

  // [WIT] 重装窗口与 ISR 活动并存可达
  invariant noWitSwiConcWindow = not(flagAnd(lowPc == 1, inIsr))
}

module swi_conc_current_unprotected {
  import swi_conc_core(DEFER = false).*
}

module swi_conc_fixed_deferred {
  import swi_conc_core(DEFER = true).*
}
