// SWI 并发：已使能槽位重装 handler/param 与 ISR 交错（保护区拆分）
// C 事实基线（对比）：早期 arm/vsf_swi_template.inc 先写 handler 再写 param 且无保护；
// 修复实现：__vsf_drv_swi_init 冷路径持有 vsf_protect_int() + NVIC_DisableIRQ 原子重装/清除，
// SWI##__N##_IRQHandler 热路径直接读取（无需每次进入中断再开关全局中断）。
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

  // 修复实现：__vsf_drv_swi_init 冷路径以 vsf_protect_int() + NVIC_DisableIRQ 与 ISR 互斥原子重装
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
