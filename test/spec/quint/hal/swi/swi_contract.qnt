// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_swi_contract", "main": "swi_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 14"}, {"id": "hal_swi_ind", "main": "swi_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductiveApalache", "invariants": ["invInductive"], "source": "verification_records.md VSF spec"}, {"id": "hal_swi_mut1_no_null_check", "main": "swi_mut1_no_null_check", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 14"}, {"id": "hal_swi_mut2_oob_silent_ok", "main": "swi_mut2_oob_silent_ok", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 14"}, {"id": "hal_swi_wit_retrig_consume", "main": "swi_contract", "expect": "violation", "invariants": ["noWitSwiRetrigConsume"], "source": "VSF spec"}, {"id": "hal_swi_mut3_exit_clears_pend0", "main": "swi_mut3_exit_clears_pend0", "expect": "violation", "invariants": ["invInductive"], "source": "VSF spec"}, {"id": "hal_swi_mut3_wit_nested", "main": "swi_mut3_exit_clears_pend0", "expect": "violation", "invariants": ["noWitSwiNested"], "source": "VSF spec"}, {"id": "hal_swi_wit_oob", "main": "swi_contract", "expect": "violation", "invariants": ["noWitSwiOob"], "source": "VSF spec"}]}
// SWI 软中断契约（vsf_swi_template.h + arm/vsf_swi_template.inc）
// 2 个软件中断槽（__VSF_DEV_SWI_NUM=2），NVIC pending 语义：SetPendingIRQ 置位，ISR 激活即清
module swi_contract_core {
  const MUT_ID: int

  pure val N: int = 2

  // 每槽：handler 已安装、参数令牌（拆步写入，检出撕裂）、IRQ 已使能、pending
  var h0Set: bool
  var h1Set: bool
  var p0: int
  var p1: int
  var en0: bool
  var en1: bool
  var pend0: bool
  var pend1: bool
  var pendObl0: bool
  var pendObl1: bool
  // ISR 上下文：-1 空闲，否则槽号
  var inIsr: int
  var isrParam: int
  var firstExit0Done: bool
  var retrigStage0: int
  // 缺陷/突变观察位
  var nullCall: bool
  var tornParam: bool
  var oobAck: bool
  var oobRejected: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def flagNot(a: bool): bool = not(a)
  pure def intsEq(a: int, b: int): bool = a == b
  pure def intsLt(a: int, b: int): bool = a < b

  action init = {
    nondet e0 = oneOf(Set(false, true))
    nondet e1 = oneOf(Set(false, true))
    all {
      h0Set' = false, h1Set' = false,
      p0' = 0, p1' = 0,
      en0' = e0, en1' = e1,
      pend0' = false, pend1' = false,
      pendObl0' = false, pendObl1' = false,
      inIsr' = -1, isrParam' = -1,
      firstExit0Done' = false,
      retrigStage0' = 0,
      nullCall' = false, tornParam' = false, oobAck' = false, oobRejected' = false,
    }
  }

  // vsf_drv_usr_swi_init(idx, prio, handler, param)（arm/vsf_swi_template.inc:84-103）
  // 现行实现：写 handler → 写 param → NVIC_SetPriority → NVIC_EnableIRQ，全链路无保护区
  action actInit0: bool = {
    nondet pv = oneOf(0.to(1))
    all {
      not(h0Set),
      h0Set' = true,
      p0' = pv,
      en0' = true,
      h1Set' = h1Set, p1' = p1, en1' = en1,
      pend0' = pend0, pend1' = pend1,
      pendObl0' = pendObl0, pendObl1' = pendObl1,
      inIsr' = inIsr, isrParam' = isrParam,
      firstExit0Done' = firstExit0Done,
      retrigStage0' = retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }
  }
  // 已使能槽位的重装（撕裂窗口：见 swi_conc.qnt）
  action actReinit0: bool = {
    nondet pv = oneOf(0.to(1))
    all {
      h0Set,
      h0Set' = true,
      p0' = pv,
      en0' = true,
      h1Set' = h1Set, p1' = p1, en1' = en1,
      pend0' = pend0, pend1' = pend1,
      pendObl0' = pendObl0, pendObl1' = pendObl1,
      inIsr' = inIsr, isrParam' = isrParam,
      firstExit0Done' = firstExit0Done,
      retrigStage0' = retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }
  }

  // vsf_drv_usr_swi_trigger(idx)（arm/vsf_swi_template.inc:105-112）：NVIC_SetPendingIRQ
  action actTrigger0: bool =
    all {
      en0,
      pend0' = true,
      pendObl0' = true,
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend1' = pend1, pendObl1' = pendObl1, inIsr' = inIsr, isrParam' = isrParam,
      firstExit0Done' = firstExit0Done, retrigStage0' = retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }
  action actTrigger1: bool =
    all {
      en1,
      pend1' = true,
      pendObl1' = true,
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend0' = pend0, pendObl0' = pendObl0, inIsr' = inIsr, isrParam' = isrParam,
      firstExit0Done' = firstExit0Done, retrigStage0' = retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }

  // ISR 激活（__MCU_SWI，arm/vsf_swi_template.inc:34-40）：pending 清零、handler 非空才调用
  action actIsrEnter0: bool =
    all {
      en0,
      pend0,
      inIsr == -1,
      inIsr' = 0,
      isrParam' = p0,
      pend0' = false,
      pendObl0' = false,
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend1' = pend1, pendObl1' = pendObl1,
      firstExit0Done' = firstExit0Done,
      retrigStage0' = if (retrigStage0 == 0) 1 else if (retrigStage0 == 3) 4 else retrigStage0,
      nullCall' = flagOr(nullCall, flagAnd(MUT_ID == 1, flagNot(h0Set))),
      tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }
  action actIsrEnter1: bool =
    all {
      en1,
      pend1,
      inIsr == -1,
      inIsr' = 1,
      isrParam' = p1,
      pend1' = false,
      pendObl1' = false,
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend0' = pend0, pendObl0' = pendObl0,
      firstExit0Done' = firstExit0Done,
      retrigStage0' = retrigStage0,
      nullCall' = flagOr(nullCall, flagAnd(MUT_ID == 1, flagNot(h1Set))),
      tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }

  // handler 执行中：pending 可再次置位（嵌套重触发，NVIC 语义）
  action actTriggerInIsr0: bool =
    all {
      inIsr == 0,
      pend0' = true,
      pendObl0' = true,
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend1' = pend1, pendObl1' = pendObl1, inIsr' = inIsr, isrParam' = isrParam,
      firstExit0Done' = firstExit0Done,
      retrigStage0' = if (retrigStage0 == 1) 2 else retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }

  // ISR 退出
  action actIsrExit: bool = {
    val nextPend0 = if (MUT_ID == 3 and inIsr == 0 and not(firstExit0Done)) false else pend0
    all {
      inIsr != -1,
      inIsr' = -1,
      isrParam' = -1,
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend0' = nextPend0, pend1' = pend1,
      pendObl0' = pendObl0, pendObl1' = pendObl1,
      firstExit0Done' = flagOr(firstExit0Done, inIsr == 0),
      retrigStage0' = if (inIsr == 0) (
        if (retrigStage0 == 2 and nextPend0) 3
        else if (retrigStage0 == 1 or retrigStage0 == 2) 0
        else retrigStage0
      ) else retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam, oobAck' = oobAck, oobRejected' = oobRejected,
    }
  }

  // 越界 idx 调用：assert + FAIL（arm/vsf_swi_template.inc:101,111）；突变 2 = 静默成功
  action actTriggerOob: bool =
    all {
      oobAck' = flagOr(oobAck, MUT_ID == 2),
      oobRejected' = flagOr(oobRejected, MUT_ID != 2),
      h0Set' = h0Set, h1Set' = h1Set, p0' = p0, p1' = p1, en0' = en0, en1' = en1,
      pend0' = pend0, pend1' = pend1, pendObl0' = pendObl0, pendObl1' = pendObl1,
      inIsr' = inIsr, isrParam' = isrParam,
      firstExit0Done' = firstExit0Done, retrigStage0' = retrigStage0,
      nullCall' = nullCall, tornParam' = tornParam,
    }

  action step = any {
    actInit0,
    actReinit0,
    actTrigger0,
    actTrigger1,
    actIsrEnter0,
    actIsrEnter1,
    actTriggerInIsr0,
    actIsrExit,
    actTriggerOob,
  }

  // [S-1] ISR 只在 IRQ 已使能且 pending 时进入
  invariant invS1IsrEntry =
    (inIsr == 0 implies en0)
    and (inIsr == 1 implies en1)

  // [S-2] ISR 不得调用空 handler（现行源码 :37 有 NULL 检查；突变 1 移除）
  invariant invS2NoNullCall = not(nullCall)

  // [S-3] pending 不丢：触发后至 ISR 进入前保持置位
  invariant invS3NoLostPending =
    (pendObl0 == pend0)
    and (pendObl1 == pend1)

  // [S-4] 越界触发不得静默成功（现行源码 :101,111 assert+FAIL；突变 2 静默成功）
  invariant invS4OobFails = not(oobAck)

  // [S-5] handler/param 配对：ISR 持有的参数令牌与当前槽参数一致（撕裂检测）
  invariant invS5ParamPair =
    (inIsr == 0 implies intsEq(isrParam, p0))
    and (inIsr == 1 implies intsEq(isrParam, p1))

  // [S-6] 结构域
  invariant invS6Struct =
    inIsr.in(Set(-1, 0, 1))
    and (inIsr != -1 implies (inIsr == 0 or inIsr == 1))
    and (not(en0) implies not(pend0))
    and (not(en1) implies not(pend1))
    and (not(en0) implies not(pendObl0))
    and (not(en1) implies not(pendObl1))

  // [IND] 归纳合取
  invariant invInductive =
    invS1IsrEntry and invS2NoNullCall and invS3NoLostPending and invS4OobFails and invS6Struct

  invariant invInductiveApalache =
    h0Set.in(Set(false, true))
    and h1Set.in(Set(false, true))
    and p0.in(0.to(1))
    and p1.in(0.to(1))
    and en0.in(Set(false, true))
    and en1.in(Set(false, true))
    and pend0.in(Set(false, true))
    and pend1.in(Set(false, true))
    and pendObl0.in(Set(false, true))
    and pendObl1.in(Set(false, true))
    and inIsr.in(Set(-1, 0, 1))
    and isrParam.in(Set(-1, 0, 1))
    and firstExit0Done.in(Set(false, true))
    and retrigStage0.in(0.to(4))
    and nullCall.in(Set(false, true))
    and tornParam.in(Set(false, true))
    and oobAck.in(Set(false, true))
    and oobRejected.in(Set(false, true))
    and invInductive

  // [WIT-1] 触发后进入 ISR 可达
  invariant noWitSwiRun = not(inIsr != -1)
  // [WIT-2] handler 内重触发（嵌套再次进入）可达
  invariant noWitSwiNested = not(flagAnd(inIsr != -1, flagOr(pend0, pend1)))
  // [WIT-3] 越界触发可达
  invariant noWitSwiOob = not(oobRejected)
  invariant noWitSwiRetrigConsume = not(retrigStage0 == 4)
}

module swi_contract {
  import swi_contract_core(MUT_ID = 0).*
}

// 突变 1：ISR 去除 handler 非空检查（现行 :37 有检查）
module swi_mut1_no_null_check {
  import swi_contract_core(MUT_ID = 1).*
}

// 突变 2：越界触发静默返回成功（现行 :101,111 assert+FAIL）
module swi_mut2_oob_silent_ok {
  import swi_contract_core(MUT_ID = 2).*
}

module swi_mut3_exit_clears_pend0 {
  import swi_contract_core(MUT_ID = 3).*
}
