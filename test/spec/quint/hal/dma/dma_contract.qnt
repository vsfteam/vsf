// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["dma_opt_static", "dma_opt_release_forbid", "dma_opt_count_zero", "dma_opt_no_epoch_guard", "dma_mut5_oob_channel_accept", "dma_mut6_reserved_irq_mask"], "entries": [{"id": "hal_dma_contract", "main": "dma_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 8"}, {"id": "hal_dma_live", "main": "dma_contract", "expect": "pass", "temporal": "propDmaRunFinishes", "source": "verification_records.md 记录 8"}, {"id": "hal_dma_ind", "main": "dma_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductiveApalache", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}, {"id": "hal_dma_mut1_double_acquire", "main": "dma_mut1_double_acquire", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 8"}, {"id": "hal_dma_mut2_start_busy_overwrite", "main": "dma_mut2_start_busy_overwrite", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 8"}, {"id": "hal_dma_mut3_count_kept_after_cpl", "main": "dma_mut3_count_kept_after_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 8"}, {"id": "hal_dma_mut4_status_always_idle", "main": "dma_mut4_status_always_idle", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 8"}]}
module dma_contract_core {
  // DMA 通道申请/释放与传输状态机契约模型
  // 对应 source/hal/driver/common/template/vsf_template_dma.h (legacy)
  //      source/hal/driver/common/dma/dma_common.c + dma_template.inc
  // 界: N_CH = 2(实现 channel_count uint8_t 位图), MAX_COUNT = 2(实现 uint32_t)

  const MODE: str              // "fixed"(推荐契约) | 变异/选项模块标识
  const P_STATIC_ALLOC: bool   // true: 静态分配芯片允许未 acquire 直接 config/start
  const P_RELEASE_BUSY: str    // "implicit_cancel"(基线, AT32 现状) | "forbid"(释放忙通道非法)
  const P_COUNT_ZERO_START: bool  // true: 允许 count==0 启动
  const P_EPOCH_GUARD: bool    // 基线 true: 新 start 清残留 CPL 挂起位; false 复现迟到 CPL 误终结新请求
  const MUT_ID: int

  pure val MAX_COUNT = 2

  type DmaCh = {
    acquired: bool,
    apiGroup: str,        // "none" | "linear"(config+start 配对; sg 默认 NOT_SUPPORT)
    rState: str,          // "none" | "running" | "done_cpl" | "cancelled"
    reqCount: int,        // 0..MAX_COUNT
    transferred: int,     // 0..MAX_COUNT, 运行中实时; cancel 时锁存入 savedCount
    savedCount: int,      // 0..MAX_COUNT, cancel 后 get_transferred_count 的返回
    irqCpl: bool,         // 用户使能 CPL
    pendingCpl: bool,     // 硬件已锁存完成事件(未清)
    lastEv: str,          // "none" | "cpl"(回调已交付)
  }

  var ch0: DmaCh
  var ch1: DmaCh
  var inited: bool
  var lastReject: bool          // channel_start 忙时返回 VSF_ERR_BUSY 可达
  var lastAcqFail: bool         // acquire 无空闲通道失败可达
  var sgUnsupported: bool       // sg_config_desc/sg_start 默认实现 NOT_SUPPORT 可达
  var lastCbResubmit: bool
  var ownerViolation: bool      // 双重拥有 / 动态模式未申请先使用
  var xferViolation: bool       // 在途传输被静默覆写 / 迟到 CPL 提前终结 / 计数越界
  var irqViolation: bool        // 未使能 CPL 仍交付回调
  var countViolation: bool      // get_transferred_count 违背窗口契约

  pure val EMPTY_CH: DmaCh = {
    acquired: false,
    apiGroup: "none",
    rState: "none",
    reqCount: 0,
    transferred: 0,
    savedCount: 0,
    irqCpl: false,
    pendingCpl: false,
    lastEv: "none",
  }

  pure def getCh(i: int, a: DmaCh, b: DmaCh): DmaCh = if (i == 0) a else b

  // get_transferred_count 契约(vsf_template_dma.h:1250-1256):
  // 运行中=实时部分计数; cancel 后=取消前计数; CPL 完成后=0; 空闲未取消=0
  def getCount(i: int): int = {
    val c = getCh(i, ch0, ch1)
    if (MUT_ID == 3) c.transferred
    else if (c.rState == "running") c.transferred
    else if (c.rState == "cancelled") c.savedCount
    else 0
  }

  // channel_status().is_busy 契约: 等价 rState == "running"
  def statusBusy(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    if (MUT_ID == 4) false
    else c.rState == "running"
  }

  action init = all {
    ch0' = EMPTY_CH,
    ch1' = EMPTY_CH,
    inited' = false,
    lastReject' = false,
    lastAcqFail' = false,
    sgUnsupported' = false,
    lastCbResubmit' = false,
    ownerViolation' = false,
    xferViolation' = false,
    irqViolation' = false,
    countViolation' = false,
  }

  action actInit = {
    all {
      not(inited),
      inited' = true,
      ch0' = EMPTY_CH,
      ch1' = EMPTY_CH,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = sgUnsupported,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  action actFini = {
    all {
      inited,
      inited' = false,
      ch0' = EMPTY_CH,
      ch1' = EMPTY_CH,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = sgUnsupported,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_dma_channel_acquire(hint.channel = i): 指定通道申请
  // 模板规定: 指定通道被占/优先级不兼容 -> 失败(错误码 FAIL vs NOT_AVAILABLE 待裁决)
  action actAcquireSpecific(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    val skipCheck = (MUT_ID == 1)
    val dbl = (skipCheck and c.acquired)
    all {
      inited,
      skipCheck or not(c.acquired),
      ch0' = if (i == 0) { ...c, acquired: true } else ch0,
      ch1' = if (i == 1) { ...c, acquired: true } else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = (ownerViolation or dbl),
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 通道全满时的失败拒绝(见证可达)
  action actAcquireFail = {
    all {
      inited,
      ch0.acquired,
      ch1.acquired,
      ch0' = ch0, ch1' = ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = true,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_dma_channel_release(i): 释放申请; 忙通道释放策略按 P_RELEASE_BUSY
  action actRelease(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    val busyCancel = (c.rState == "running" and P_RELEASE_BUSY == "implicit_cancel")
    val forbidden = (c.rState == "running" and P_RELEASE_BUSY == "forbid")
    val relState = if (busyCancel) "cancelled" else c.rState
    val nextC = { ...c, acquired: false, rState: relState, savedCount: if (busyCancel) c.transferred else c.savedCount }
    all {
      inited,
      c.acquired,
      not(forbidden),
      ch0' = if (i == 0) nextC else ch0,
      ch1' = if (i == 1) nextC else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_dma_channel_config(i): config+start 线性对配对(不得与 sg 对混用)
  action actConfig(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    val legal = (P_STATIC_ALLOC or c.acquired)
    val notRunning = (c.rState != "running")
    all {
      inited,
      legal or (MUT_ID == 1),
      notRunning,
      ch0' = if (i == 0) { ...c, apiGroup: "linear" } else ch0,
      ch1' = if (i == 1) { ...c, apiGroup: "linear" } else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = (ownerViolation or not(legal)),
      xferViolation' = (xferViolation or not(notRunning)),
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 默认 dma_template.inc: channel_sg_config_desc/sg_start 返回 VSF_ERR_NOT_SUPPORT(dma_template.inc:128-157)
  action actSgAttempt = {
    all {
      inited,
      ch0' = ch0, ch1' = ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = true,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_dma_channel_start(i, count): 忙时必须 VSF_ERR_BUSY 且不修改在途传输
  action actStart(i: int): bool = {
    nondet count = oneOf(0.to(MAX_COUNT))
    val c = getCh(i, ch0, ch1)
    val legal = (P_STATIC_ALLOC or c.acquired)
    val countOk = (count > 0 or P_COUNT_ZERO_START)
    val overwrite = (c.rState == "running" and MUT_ID == 2)
    val nextC =
      if (overwrite) { ...c, rState: "running", reqCount: count, transferred: 0 }
      else { ...c, apiGroup: "linear", rState: "running", reqCount: count, transferred: 0,
             savedCount: 0, lastEv: "none", pendingCpl: if (P_EPOCH_GUARD) false else c.pendingCpl }
    all {
      inited,
      c.apiGroup == "linear",
      (c.rState != "running") or (MUT_ID == 2),
      legal,
      countOk,
      ch0' = if (i == 0) nextC else ch0,
      ch1' = if (i == 1) nextC else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = (c.lastEv != "none"),
      ownerViolation' = (ownerViolation or not(legal)),
      xferViolation' = (xferViolation or overwrite),
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 忙通道 start 被正确拒绝并返回 VSF_ERR_BUSY(见证可达)
  action actBusyReject(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    all {
      inited,
      c.rState == "running",
      not(lastReject),
      ch0' = ch0, ch1' = ch1,
      inited' = inited,
      lastReject' = true,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 硬件推进一个数据项
  action actHwProgress(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    all {
      c.rState == "running",
      c.transferred < c.reqCount,
      ch0' = if (i == 0) { ...c, transferred: c.transferred + 1 } else ch0,
      ch1' = if (i == 1) { ...c, transferred: c.transferred + 1 } else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 硬件完成: 锁存 CPL 挂起位(普通传输完成后 get_transferred_count 归 0)
  action actHwComplete(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    val nextC = { ...c, rState: "done_cpl", pendingCpl: true }
    all {
      c.rState == "running",
      c.transferred == c.reqCount,
      ch0' = if (i == 0) nextC else ch0,
      ch1' = if (i == 1) nextC else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // CPL 中断/回调交付: 仅当用户使能; 未使能则挂起位保持(迟到事件风险)
  action actIsrCpl(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    val deliver = c.pendingCpl and c.irqCpl
    // 迟到挂起位命中新请求: 传输尚未推进完毕却被 CPL 提前终结
    val premature = deliver and c.rState == "running" and c.transferred < c.reqCount
    val nextC =
      if (deliver) { ...c, pendingCpl: false, lastEv: "cpl" }
      else c
    all {
      c.pendingCpl,
      ch0' = if (i == 0) nextC else ch0,
      ch1' = if (i == 1) nextC else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = (xferViolation or premature),
      irqViolation' = (irqViolation or (deliver and not(c.irqCpl))),
      countViolation' = countViolation,
    }
  }

  action actIrqConfig(i: int): bool = {
    nondet en = oneOf(Set(false, true))
    val c = getCh(i, ch0, ch1)
    all {
      inited,
      en != c.irqCpl,
      ch0' = if (i == 0) { ...c, irqCpl: en } else ch0,
      ch1' = if (i == 1) { ...c, irqCpl: en } else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  action actCancel(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    val nextC =
      if (c.rState == "running") { ...c, rState: "cancelled", savedCount: c.transferred }
      else c
    all {
      inited,
      c.rState == "running",
      ch0' = if (i == 0) nextC else ch0,
      ch1' = if (i == 1) nextC else ch1,
      inited' = inited,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 负向/越界域：OOB 通道号（ch < 0 或 ch >= 2）操作（config/start/cancel/release/irq），干净拒绝
  action actOobChannelReject: bool = {
    val acceptBad = (MUT_ID == 5)
    all {
      inited,
      ch0' = ch0, ch1' = ch1,
      inited' = inited,
      lastReject' = not(acceptBad),
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = (ownerViolation or acceptBad),
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 负向/越界域：channel_start(i, count == 0) 在禁用零长度时干净拒绝
  action actStartZeroCountReject(i: int): bool = {
    val c = getCh(i, ch0, ch1)
    all {
      inited,
      not(P_COUNT_ZERO_START),
      c.apiGroup == "linear",
      c.rState != "running",
      ch0' = ch0, ch1' = ch1,
      inited' = inited,
      lastReject' = true,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = irqViolation,
      countViolation' = countViolation,
    }
  }

  // 负向/越界域：保留/未定义 irq_mask 位使能或禁能，干净拒绝且不修改通道 IRQ 掩码
  action actIrqInvalidMask(i: int): bool = {
    val acceptBad = (MUT_ID == 6)
    all {
      inited,
      i.in(Set(0, 1)),
      ch0' = ch0, ch1' = ch1,
      inited' = inited,
      lastReject' = not(acceptBad),
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = ownerViolation,
      xferViolation' = xferViolation,
      irqViolation' = (irqViolation or acceptBad),
      countViolation' = countViolation,
    }
  }

  action step = any {
    actInit,
    actFini,
    actAcquireSpecific(0),
    actAcquireSpecific(1),
    actAcquireFail,
    actOobChannelReject,
    actRelease(0),
    actRelease(1),
    actConfig(0),
    actConfig(1),
    actSgAttempt,
    actStart(0),
    actStart(1),
    actStartZeroCountReject(0),
    actStartZeroCountReject(1),
    actBusyReject(0),
    actBusyReject(1),
    actHwProgress(0),
    actHwProgress(1),
    actHwComplete(0),
    actHwComplete(1),
    actIsrCpl(0),
    actIsrCpl(1),
    actIrqConfig(0),
    actIrqConfig(1),
    actIrqInvalidMask(0),
    actIrqInvalidMask(1),
    actCancel(0),
    actCancel(1),
  }

  pure def chTypeOk(c: DmaCh): bool =
    c.acquired.in(Set(false, true))
    and c.apiGroup.in(Set("none", "linear"))
    and c.rState.in(Set("none", "running", "done_cpl", "cancelled"))
    and c.reqCount.in(0.to(MAX_COUNT))
    and c.transferred.in(0.to(MAX_COUNT))
    and c.savedCount.in(0.to(MAX_COUNT))
    and c.irqCpl.in(Set(false, true))
    and c.pendingCpl.in(Set(false, true))
    and c.lastEv.in(Set("none", "cpl"))

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    chTypeOk(ch0)
    and chTypeOk(ch1)
    and inited.in(Set(false, true))
    and lastReject.in(Set(false, true))
    and lastAcqFail.in(Set(false, true))
    and sgUnsupported.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and ownerViolation.in(Set(false, true))
    and xferViolation.in(Set(false, true))
    and irqViolation.in(Set(false, true))
    and countViolation.in(Set(false, true))

  // [B1] 生命周期: 未 init 不可使用; fini 清空全部状态
  invariant invB1Lifecycle =
    (not(inited) implies (
      not(ch0.acquired) and not(ch1.acquired)
      and ch0.rState == "none" and ch1.rState == "none"
      and not(ch0.pendingCpl) and not(ch1.pendingCpl)))

  // [OWN] 通道所有权: 在途传输仅存在于已申请通道(动态模式; done_cpl/cancelled
  // 结果可在释放后残留); 禁止覆写/迟到终结
  invariant invOwnership =
    (ch0.rState == "running" implies (P_STATIC_ALLOC or ch0.acquired))
    and (ch1.rState == "running" implies (P_STATIC_ALLOC or ch1.acquired))
    and not(ownerViolation)
    and not(xferViolation)

  // [COUNT] 计数窗口与 get_transferred_count 契约
  invariant invCountWindow =
    (ch0.transferred <= ch0.reqCount)
    and (ch1.transferred <= ch1.reqCount)
    and (ch0.rState == "cancelled" implies ch0.savedCount <= ch0.reqCount)
    and (ch1.rState == "cancelled" implies ch1.savedCount <= ch1.reqCount)
    and (ch0.rState == "running" implies ch0.reqCount > 0)
    and (ch1.rState == "running" implies ch1.reqCount > 0)
    and not(countViolation)
    and (ch0.rState == "done_cpl" implies getCount(0) == 0)
    and (ch1.rState == "done_cpl" implies getCount(1) == 0)
    and (ch0.rState == "cancelled" implies getCount(0) == ch0.savedCount)
    and (ch1.rState == "cancelled" implies getCount(1) == ch1.savedCount)

  // [BUSY] status().is_busy 精确反映传输窗口
  invariant invStatusBusy =
    (statusBusy(0) == (ch0.rState == "running"))
    and (statusBusy(1) == (ch1.rState == "running"))

  // [IRQ] 回调仅交付用户已使能的 CPL(交付时点检查, 由 irqViolation 锁存)
  invariant invIrqMasked =
    not(irqViolation)

  // [PAIR] config/start 配对: 传输仅能在 config+start 线性对上进行
  invariant invApiPairing =
    (ch0.rState != "none" implies ch0.apiGroup == "linear")
    and (ch1.rState != "none" implies ch1.apiGroup == "linear")

  // [STRUCT] 结构不变式
  invariant invStructural =
    (ch0.rState == "none" implies (ch0.transferred == 0 and ch0.reqCount == 0 and ch0.lastEv == "none" and not(ch0.pendingCpl)))
    and (ch1.rState == "none" implies (ch1.transferred == 0 and ch1.reqCount == 0 and ch1.lastEv == "none" and not(ch1.pendingCpl)))
    and (ch0.rState == "done_cpl" implies (ch0.transferred == ch0.reqCount and ch0.reqCount > 0))
    and (ch1.rState == "done_cpl" implies (ch1.transferred == ch1.reqCount and ch1.reqCount > 0))
    and (ch0.rState == "running" implies (ch0.lastEv == "none" and not(ch0.pendingCpl)))
    and (ch1.rState == "running" implies (ch1.lastEv == "none" and not(ch1.pendingCpl)))
    and (ch0.rState == "cancelled" implies ch0.savedCount == ch0.transferred)
    and (ch1.rState == "cancelled" implies ch1.savedCount == ch1.transferred)
    and (ch0.rState == "running" implies (P_STATIC_ALLOC or ch0.acquired))
    and (ch1.rState == "running" implies (P_STATIC_ALLOC or ch1.acquired))

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk
    and invB1Lifecycle
    and invOwnership
    and invCountWindow
    and invStatusBusy
    and invIrqMasked
    and invApiPairing
    and invStructural

  pure def assignCh(c: DmaCh): bool =
    Set(false, true).exists(ac =>
    Set("none", "linear").exists(ag =>
    Set("none", "running", "done_cpl", "cancelled").exists(rs =>
    0.to(MAX_COUNT).exists(rc =>
    0.to(MAX_COUNT).exists(tr =>
    0.to(MAX_COUNT).exists(sc =>
    Set(false, true).exists(ic =>
    Set(false, true).exists(pc =>
    Set("none", "cpl").exists(ev =>
      c == {
        acquired: ac, apiGroup: ag, rState: rs, reqCount: rc,
        transferred: tr, savedCount: sc, irqCpl: ic, pendingCpl: pc, lastEv: ev,
      }
    )))))))))

  // [INDUCTIVE-APALACHE] Apalache 符号赋值版归纳不变式
  invariant invInductiveApalache =
    assignCh(ch0)
    and assignCh(ch1)
    and invInductive

  // [WIT-1] 见证: 正常完成并交付回调可达
  invariant noWitDmaCpl = not(ch0.rState == "done_cpl" and ch0.lastEv == "cpl")
  // [WIT-2] 见证: 忙 start 被拒绝(返回 VSF_ERR_BUSY)可达
  invariant noWitDmaBusyReject = not(lastReject)
  // [WIT-3] 见证: 通道全满 acquire 失败可达
  invariant noWitDmaAcqFail = not(lastAcqFail)
  // [WIT-4] 见证: cancel 后 get_transferred_count 返回取消前计数可达
  invariant noWitDmaCancelCount = not(ch0.rState == "cancelled" and ch0.savedCount > 0)
  // [WIT-5] 见证: sg API 默认 NOT_SUPPORT 可达; 回调后再次提交可达
  invariant noWitDmaSg = not(sgUnsupported)
  invariant noWitDmaCbResubmit = not(lastCbResubmit)

  // [LIVENESS] 弱公平下: 运行中传输最终离开 running(完成/取消/释放)
  temporal propDmaRunFinishes =
    weakFair(actHwProgress(0), (ch0.rState, ch0.transferred))
    and weakFair(actHwProgress(1), (ch1.rState, ch1.transferred))
    and weakFair(actHwComplete(0), (ch0.rState, ch0.transferred))
    and weakFair(actHwComplete(1), (ch1.rState, ch1.transferred))
    implies (
      always(ch0.rState == "running" implies eventually(ch0.rState != "running"))
      and always(ch1.rState == "running" implies eventually(ch1.rState != "running"))
    )
}

module dma_contract {
  import dma_contract_core(MODE = "fixed", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 0).*
}

// 待裁决选项: 静态分配芯片允许未 acquire 直接 config/start
module dma_opt_static {
  import dma_contract_core(MODE = "fixed", P_STATIC_ALLOC = true, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 0).*
}

// 待裁决选项: 禁止释放忙通道(必须先 cancel)
module dma_opt_release_forbid {
  import dma_contract_core(MODE = "fixed", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "forbid", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 0).*
}

// 待裁决选项: 允许 count==0 启动
module dma_opt_count_zero {
  import dma_contract_core(MODE = "fixed", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = true, P_EPOCH_GUARD = true, MUT_ID = 0).*
}

// 反例选项: 新 start 不清残留 CPL 挂起位(基线外对照), 迟到 CPL 误终结新请求
module dma_opt_no_epoch_guard {
  import dma_contract_core(MODE = "fixed", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = false, MUT_ID = 0).*
}

// 变异 1: 通道分配器失去占用检查 -> 双重拥有同一通道
module dma_mut1_double_acquire {
  import dma_contract_core(MODE = "mut1", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 1).*
}

// 变异 2: 忙通道 start 静默覆写在途传输(不返回 VSF_ERR_BUSY)
module dma_mut2_start_busy_overwrite {
  import dma_contract_core(MODE = "mut2", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 2).*
}

// 变异 3: CPL 完成后 get_transferred_count 不归 0
module dma_mut3_count_kept_after_cpl {
  import dma_contract_core(MODE = "mut3", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 3).*
}

// 变异 4: channel_status().is_busy 恒为 false
module dma_mut4_status_always_idle {
  import dma_contract_core(MODE = "mut4", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 4).*
}

// 变异 5: 接受越界通道号 (OOB channel) 请求
module dma_mut5_oob_channel_accept {
  import dma_contract_core(MODE = "mut5", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 5).*
}

// 变异 6: 接受保留/非法 irq_mask 位
module dma_mut6_reserved_irq_mask {
  import dma_contract_core(MODE = "mut6", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 6).*
}
