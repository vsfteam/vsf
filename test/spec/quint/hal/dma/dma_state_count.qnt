// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_dma_state_count_reach", "main": "dma_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 8"}, {"id": "hal_dma_state_count_inv", "main": "dma_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 8"}]}
module dma_state_count {
  // DMA 小界状态数对账探针(判据 3): 可达态 vs invSmallInductive 域
  import dma_contract_core(MODE = "fixed", P_STATIC_ALLOC = false, P_RELEASE_BUSY = "implicit_cancel", P_COUNT_ZERO_START = false, P_EPOCH_GUARD = true, MUT_ID = 0).* from "./dma_contract"

  // 固定用户 IRQ 与拒绝见证位的小界子模型(剥离 irq_enable 抖动与 busy/acq-fail 见证)
  action stepSmall = any {
    actInit,
    actFini,
    actAcquireSpecific(0),
    actAcquireSpecific(1),
    actRelease(0),
    actRelease(1),
    actConfig(0),
    actConfig(1),
    actStart(0),
    actStart(1),
    actHwProgress(0),
    actHwProgress(1),
    actHwComplete(0),
    actHwComplete(1),
    actIsrCpl(0),
    actIsrCpl(1),
    actCancel(0),
    actCancel(1),
  }

  // [COUNT-PROBE] 小界状态数比对不变式: invInductive + 固定 IRQ/见证明细
  invariant invSmallInductive =
    invInductive
    and not(ch0.irqCpl) and not(ch1.irqCpl)
    and not(lastReject) and not(lastAcqFail) and not(sgUnsupported)
    and not(lastCbResubmit)
    and (ch0.irqCpl == ch1.irqCpl)
    // 无历史残值收缩: lastEv 仅在完成后可非 none
    and ((ch0.rState.in(Set("none", "running", "cancelled"))) implies ch0.lastEv == "none")
    and ((ch1.rState.in(Set("none", "running", "cancelled"))) implies ch1.lastEv == "none")
    // 单结果通道: 非 none 状态的 savedCount 与 transferred 关系
    and (ch0.rState == "done_cpl" implies ch0.savedCount == 0)
    and (ch1.rState == "done_cpl" implies ch1.savedCount == 0)
    and (ch0.rState == "cancelled" implies ch0.reqCount > 0)
    and (ch1.rState == "cancelled" implies ch1.reqCount > 0)

  action initAllInv = {
    nondet ac0 = oneOf(Set(false, true))
    nondet ag0 = oneOf(Set("none", "linear"))
    nondet rs0 = oneOf(Set("none", "running", "done_cpl", "cancelled"))
    nondet rc0 = oneOf(0.to(MAX_COUNT))
    nondet tr0 = oneOf(0.to(MAX_COUNT))
    nondet sc0 = oneOf(0.to(MAX_COUNT))
    nondet pc0 = oneOf(Set(false, true))
    nondet ev0 = oneOf(Set("none", "cpl"))
    nondet ac1 = oneOf(Set(false, true))
    nondet ag1 = oneOf(Set("none", "linear"))
    nondet rs1 = oneOf(Set("none", "running", "done_cpl", "cancelled"))
    nondet rc1 = oneOf(0.to(MAX_COUNT))
    nondet tr1 = oneOf(0.to(MAX_COUNT))
    nondet sc1 = oneOf(0.to(MAX_COUNT))
    nondet pc1 = oneOf(Set(false, true))
    nondet ev1 = oneOf(Set("none", "cpl"))
    val a0 = { acquired: ac0, apiGroup: ag0, rState: rs0, reqCount: rc0, transferred: tr0, savedCount: sc0, irqCpl: false, pendingCpl: pc0, lastEv: ev0 }
    val a1 = { acquired: ac1, apiGroup: ag1, rState: rs1, reqCount: rc1, transferred: tr1, savedCount: sc1, irqCpl: false, pendingCpl: pc1, lastEv: ev1 }
    all {
      ch0' = a0,
      ch1' = a1,
      inited' = true,
      lastReject' = false,
      lastAcqFail' = false,
      sgUnsupported' = false,
      lastCbResubmit' = false,
      ownerViolation' = false,
      xferViolation' = false,
      irqViolation' = false,
      countViolation' = false,
      chTypeOk(a0),
      chTypeOk(a1),
      (a0.rState == "none" implies (a0.transferred == 0 and a0.reqCount == 0 and a0.lastEv == "none" and not(a0.pendingCpl))),
      (a1.rState == "none" implies (a1.transferred == 0 and a1.reqCount == 0 and a1.lastEv == "none" and not(a1.pendingCpl))),
      (a0.rState == "done_cpl" implies (a0.transferred == a0.reqCount and a0.reqCount > 0 and a0.savedCount == 0)),
      (a1.rState == "done_cpl" implies (a1.transferred == a1.reqCount and a1.reqCount > 0 and a1.savedCount == 0)),
      (a0.rState == "running" implies (a0.lastEv == "none" and not(a0.pendingCpl) and a0.reqCount > 0 and a0.acquired and a0.apiGroup == "linear")),
      (a1.rState == "running" implies (a1.lastEv == "none" and not(a1.pendingCpl) and a1.reqCount > 0 and a1.acquired and a1.apiGroup == "linear")),
      (a0.rState == "cancelled" implies (a0.savedCount == a0.transferred and a0.reqCount > 0 and not(a0.pendingCpl) and a0.lastEv == "none")),
      (a1.rState == "cancelled" implies (a1.savedCount == a1.transferred and a1.reqCount > 0 and not(a1.pendingCpl) and a1.lastEv == "none")),
      (a0.transferred <= a0.reqCount),
      (a1.transferred <= a1.reqCount),
      ((a0.rState == "none" and a1.rState == "none") implies (not(a0.pendingCpl) and not(a1.pendingCpl))),
      (a0.rState != "none" implies a0.apiGroup == "linear"),
      (a1.rState != "none" implies a1.apiGroup == "linear"),
      (a0.lastEv == "cpl" implies a0.rState.in(Set("done_cpl", "cancelled"))),
      (a1.lastEv == "cpl" implies a1.rState.in(Set("done_cpl", "cancelled"))),
    }
  }

  action stepNoop = all {
    ch0' = ch0, ch1' = ch1, inited' = inited,
    lastReject' = lastReject, lastAcqFail' = lastAcqFail, sgUnsupported' = sgUnsupported,
    lastCbResubmit' = lastCbResubmit, ownerViolation' = ownerViolation,
    xferViolation' = xferViolation, irqViolation' = irqViolation, countViolation' = countViolation,
  }
}
