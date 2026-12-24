// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["adc_opt_cpl_uncond", "adc_opt_sync_cb", "adc_opt_reenter_overwrite", "adc_opt_disable_must_idle", "adc_opt_disable_keep_buf", "adc_opt_req_no_cfg", "adc_opt_once_invalidates_cfg", "adc_opt_allow_count_zero", "adc_opt_no_epoch_guard", "adc_mut7_oob_channel_accept"], "entries": [{"id": "hal_adc_contract", "main": "adc_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_live", "main": "adc_contract", "expect": "pass", "temporal": "propAdcReqFinishes", "source": "verification_records.md 记录 2"}, {"id": "hal_adc_ind", "main": "adc_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_mut1_req_disabled", "main": "adc_mut1_req_disabled", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_mut2_early_cpl", "main": "adc_mut2_early_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_mut3_leak_buf", "main": "adc_mut3_leak_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_mut4_unmasked_cb", "main": "adc_mut4_unmasked_cb", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_prefix_fini_assert", "main": "adc_prefix_legacy_fini_assert", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_prefix_stub_assert", "main": "adc_prefix_legacy_stub_assert", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 2"}]}
// Contract note: default stub VSF_HAL_ASSERT(0) in *_template.inc is intentional in Debug builds; NDEBUG returns VSF_ERR_NOT_SUPPORT.
module adc_abstract_types {
  pure val ADC_MAX_CH = 2
  pure val ADC_MAX_COUNT = 2

  type AbsAdcState = {
    enabled: bool,
    cfgCount: int,
    reqActive: bool,
    reqKind: str,
    reqCount: int,
    sampled: int,
  }

  pure def absAdcValid(s: AbsAdcState): bool = all {
    0 <= s.cfgCount and s.cfgCount <= ADC_MAX_CH,
    s.reqKind.in(Set("none", "once", "seq")),
    0 <= s.reqCount and s.reqCount <= ADC_MAX_COUNT,
    0 <= s.sampled and s.sampled <= s.reqCount,
    not(s.enabled) implies not(s.reqActive),
    s.reqActive implies (s.reqCount > 0 and s.sampled < s.reqCount and s.reqKind != "none"),
    (s.reqActive and s.reqKind == "once") implies s.reqCount == 1,
  }

  pure def absAdcStepValid(p: AbsAdcState, q: AbsAdcState): bool = any {
    p == q,
    all {
      not(p.enabled), q.enabled, not(q.reqActive),
      q.cfgCount == p.cfgCount, q.reqKind == p.reqKind,
      q.reqCount == p.reqCount, q.sampled == p.sampled,
    },
    all {
      p.enabled, not(q.enabled), not(q.reqActive),
      q.cfgCount == p.cfgCount,
      q.reqKind == p.reqKind, q.reqCount == p.reqCount, q.sampled == p.sampled,
    },
    all {
      not(p.enabled), not(q.enabled), not(q.reqActive),
      q.cfgCount == 0, q.reqKind == "none", q.reqCount == 0, q.sampled == 0,
    },
    all {
      not(p.reqActive), not(q.reqActive),
      q.enabled == p.enabled,
      1 <= q.cfgCount and q.cfgCount <= ADC_MAX_CH,
      q.reqKind == p.reqKind, q.reqCount == p.reqCount, q.sampled == p.sampled,
    },
    all {
      p.enabled, q.enabled, not(p.reqActive),
      q.reqKind == "once", q.reqCount == 1,
      ((q.reqActive and q.sampled == 0) or (not(q.reqActive) and q.sampled == 1)),
      (q.cfgCount == p.cfgCount or q.cfgCount == 0),
    },
    all {
      p.enabled, q.enabled, not(p.reqActive),
      q.reqKind == "seq",
      1 <= q.reqCount and q.reqCount <= ADC_MAX_COUNT,
      ((q.reqActive and q.sampled == 0) or (not(q.reqActive) and q.sampled == q.reqCount)),
      q.cfgCount == p.cfgCount,
    },
    all {
      p.enabled, q.enabled, p.reqActive,
      q.cfgCount == p.cfgCount, q.reqKind == p.reqKind, q.reqCount == p.reqCount,
      q.sampled == p.sampled + 1,
      q.sampled <= q.reqCount,
      q.reqActive == (q.sampled < q.reqCount),
    },
  }
}

module adc_contract_core {
  import adc_abstract_types.*

  const P_CPL_NEEDS_IRQ_EN: bool
  const P_ALLOW_SYNC_CB: bool
  const P_REENTER_REJECT: bool
  const P_DISABLE_INFLIGHT: str
  const P_REQ_NEEDS_CFG: bool
  const P_ONCE_INVALIDATES_CFG: bool
  const P_COUNT_ZERO_REJECT: bool
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var life: str
  var inited: bool
  var cfgCount: int
  var reqState: str
  var reqKind: str
  var reqCount: int
  var sampled: int
  var bufOwned: bool
  var irqCpl: bool
  var pendingCpl: bool
  var lastEv: str
  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool
  var lastIrqCleared: bool
  var lastDisableAbort: bool

  var syncCbHappened: bool
  var bufViolation: bool
  var irqViolation: bool
  var cfgViolation: bool
  var countViolation: bool
  var staleViolation: bool
  var commonViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, cc: int, rs: str, rk: str, rc: int, sm: int): AbsAdcState = {
    enabled: (l == "enabled"),
    cfgCount: cc,
    reqActive: (rs == "active"),
    reqKind: rk,
    reqCount: rc,
    sampled: sm,
  }

  def absView: AbsAdcState = mkAbs(life, cfgCount, reqState, reqKind, reqCount, sampled)
  def statusIsBusy: bool = (reqState == "active")

  action init = all {
    life' = "uninit",
    inited' = false,
    cfgCount' = 0,
    reqState' = "none",
    reqKind' = "none",
    reqCount' = 0,
    sampled' = 0,
    bufOwned' = false,
    irqCpl' = false,
    pendingCpl' = false,
    lastEv' = "none",
    reqEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    lastIrqCleared' = false,
    lastDisableAbort' = false,
    syncCbHappened' = false,
    bufViolation' = false,
    irqViolation' = false,
    cfgViolation' = false,
    countViolation' = false,
    staleViolation' = false,
    commonViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    val nextAbs = mkAbs("inited", 0, "none", "none", 0, 0)
    all {
      life.in(Set("uninit", "inited")),
      life' = "inited", inited' = true,
      cfgCount' = 0,
      reqState' = "none", reqKind' = "none", reqCount' = 0, sampled' = 0, bufOwned' = false,
      irqCpl' = false, pendingCpl' = false, lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", 0, "none", "none", 0, 0)
    all {
      life == "inited",
      life' = "uninit", inited' = false,
      cfgCount' = 0,
      reqState' = "none", reqKind' = "none", reqCount' = 0, sampled' = 0, bufOwned' = false,
      irqCpl' = false, pendingCpl' = false, lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = (commonViolation or MUT_ID == 5),
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet cpl = oneOf(Set(true, false))
    val nextLife = if (cpl) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, cfgCount, reqState, reqKind, reqCount, sampled)
    all {
      life.in(Set("inited", "enabling")),
      life' = nextLife, inited' = inited, cfgCount' = cfgCount,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
      irqCpl' = irqCpl, pendingCpl' = pendingCpl, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet cpl = oneOf(Set(true, false))
    nondet leaveStale = oneOf(Set(false, true))
    val isActive = (reqState == "active")
    val nextLife = if (cpl) "inited" else "disabling"
    val leakBuf = isActive and (P_DISABLE_INFLIGHT == "abort_keep_buf")
    val nextRs = if (isActive) "aborted" else reqState
    val nextAbs = mkAbs(nextLife, cfgCount, nextRs, reqKind, reqCount, sampled)
    all {
      life.in(Set("enabled", "disabling")),
      not(isActive and P_DISABLE_INFLIGHT == "must_idle"),
      life' = nextLife, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled,
      bufOwned' = if (leakBuf) bufOwned else false,
      irqCpl' = irqCpl, pendingCpl' = false,
      lastEv' = if (isActive) "none" else lastEv,
      reqEpoch' = reqEpoch,
      stalePending' = if (isActive and leaveStale) true else stalePending,
      staleEpoch' = if (isActive and leaveStale) reqEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false,
      lastDisableAbort' = isActive,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or leakBuf),
      irqViolation' = irqViolation, cfgViolation' = cfgViolation, countViolation' = countViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actIrqConfig = {
    val nextIrq = not(irqCpl)
    all {
      life.in(Set("inited", "enabled")),
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
      irqCpl' = nextIrq, pendingCpl' = if (nextIrq) false else pendingCpl, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = stepRefines,
    }
  }

  action actIrqClear = all {
    life.in(Set("inited", "enabled")),
    pendingCpl or stalePending,
    life' = life, inited' = inited, cfgCount' = cfgCount,
    reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
    irqCpl' = irqCpl, pendingCpl' = false, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = true, lastDisableAbort' = false,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    commonViolation' = (commonViolation or MUT_ID == 6),
    stepRefines' = stepRefines,
  }

  action actChannelConfig = {
    nondet chCnt = oneOf(0.to(ADC_MAX_CH))
    val zeroReject = (chCnt == 0 and P_COUNT_ZERO_REJECT)
    val zeroViol = (chCnt == 0 and not(P_COUNT_ZERO_REJECT))
    val nextAbs = mkAbs(life, chCnt, reqState, reqKind, reqCount, sampled)
    all {
      life.in(Set("inited", "enabled")),
      reqState != "active",
      not(zeroReject),
      life' = life, inited' = inited, cfgCount' = chCnt,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
      irqCpl' = irqCpl, pendingCpl' = pendingCpl, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation,
      countViolation' = (countViolation or zeroViol),
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actBusyReject = all {
    life == "enabled",
    reqState == "active",
    P_REENTER_REJECT,
    not(lastReject),
    life' = life, inited' = inited, cfgCount' = cfgCount,
    reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
    irqCpl' = irqCpl, pendingCpl' = pendingCpl, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = true, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    commonViolation' = commonViolation,
    stepRefines' = stepRefines,
  }

  action actRequestOnce = {
    val isReenter = (reqState == "active")
    val syncDone = P_ALLOW_SYNC_CB and not(isReenter)
    val nextRs = if (syncDone) "done_cpl" else "active"
    val nextSm = if (syncDone) 1 else 0
    val nextCfg = if (P_ONCE_INVALIDATES_CFG) 0 else cfgCount
    val deliverCb = syncDone and (irqCpl or not(P_CPL_NEEDS_IRQ_EN))
    val unmaskedCb = syncDone and not(irqCpl) and not(P_CPL_NEEDS_IRQ_EN)
    val newEp = nextEp(reqEpoch)
    val fromCb = (lastEv == "cpl")
    val nextAbs = mkAbs(life, nextCfg, nextRs, "once", 1, nextSm)
    all {
      life == "enabled",
      not(isReenter and P_REENTER_REJECT),
      life' = life, inited' = inited, cfgCount' = nextCfg,
      reqState' = nextRs, reqKind' = "once", reqCount' = 1, sampled' = nextSm,
      bufOwned' = not(syncDone),
      irqCpl' = irqCpl,
      pendingCpl' = if (syncDone and not(deliverCb)) true else false,
      lastEv' = if (deliverCb) "cpl" else "none",
      reqEpoch' = newEp, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = (syncCbHappened or deliverCb),
      bufViolation' = (bufViolation or isReenter),
      irqViolation' = (irqViolation or unmaskedCb),
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actChannelRequest = {
    nondet cnt = oneOf(0.to(ADC_MAX_COUNT))
    val isReenter = (reqState == "active")
    val zeroReject = (cnt == 0 and P_COUNT_ZERO_REJECT)
    val zeroViol = (cnt == 0 and not(P_COUNT_ZERO_REJECT))
    val noCfg = (cfgCount == 0)
    val cfgReject = noCfg and P_REQ_NEEDS_CFG
    val cfgViol = noCfg and not(P_REQ_NEEDS_CFG)
    val syncDone = P_ALLOW_SYNC_CB and not(isReenter) and cnt > 0
    val nextRs = if (syncDone) "done_cpl" else "active"
    val nextSm = if (syncDone) cnt else 0
    val deliverCb = syncDone and (irqCpl or not(P_CPL_NEEDS_IRQ_EN))
    val unmaskedCb = syncDone and not(irqCpl) and not(P_CPL_NEEDS_IRQ_EN)
    val newEp = nextEp(reqEpoch)
    val fromCb = (lastEv == "cpl")
    val nextAbs = mkAbs(life, cfgCount, nextRs, "seq", cnt, nextSm)
    all {
      if (MUT_ID == 1) life.in(Set("inited", "enabled")) else life == "enabled",
      not(zeroReject),
      not(cfgReject),
      not(isReenter and P_REENTER_REJECT),
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = "seq", reqCount' = cnt, sampled' = nextSm,
      bufOwned' = not(syncDone),
      irqCpl' = irqCpl,
      pendingCpl' = if (syncDone and not(deliverCb)) true else false,
      lastEv' = if (deliverCb) "cpl" else "none",
      reqEpoch' = newEp, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = (syncCbHappened or deliverCb),
      bufViolation' = (bufViolation or isReenter),
      irqViolation' = (irqViolation or unmaskedCb),
      cfgViolation' = (cfgViolation or cfgViol),
      countViolation' = (countViolation or zeroViol),
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actSampleStep = {
    val nextSm = sampled + 1
    val done = if (MUT_ID == 2) true else (nextSm == reqCount)
    val nextRs = if (done) "done_cpl" else "active"
    val deliverCb = done and (irqCpl or not(P_CPL_NEEDS_IRQ_EN) or MUT_ID == 4)
    val unmaskedCb = done and not(irqCpl) and (not(P_CPL_NEEDS_IRQ_EN) or MUT_ID == 4)
    val nextAbs = mkAbs(life, cfgCount, nextRs, reqKind, reqCount, nextSm)
    all {
      life == "enabled",
      reqState == "active",
      sampled < reqCount,
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = reqKind, reqCount' = reqCount, sampled' = nextSm,
      bufOwned' = if (MUT_ID == 3) true else not(done),
      irqCpl' = irqCpl,
      pendingCpl' = if (done and not(deliverCb)) true else pendingCpl,
      lastEv' = if (deliverCb) "cpl" else lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation,
      irqViolation' = (irqViolation or unmaskedCb),
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  action actLateCpl = {
    val hit = (reqState == "active" and reqEpoch != staleEpoch)
    val viol = not(P_EPOCH_GUARD) and hit
    val nextRs = if (viol) "aborted" else reqState
    val nextAbs = mkAbs(life, cfgCount, nextRs, reqKind, reqCount, sampled)
    all {
      life == "enabled",
      stalePending,
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled,
      bufOwned' = if (viol) false else bufOwned,
      irqCpl' = irqCpl, pendingCpl' = pendingCpl, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation,
      staleViolation' = (staleViolation or viol),
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absAdcStepValid(absView, nextAbs)),
    }
  }

  // 负向/越界域：OOB 通道号 / count == 0（默认禁止）/ NULL cfg 或缓冲，干净拒绝且不破坏状态
  action actNegParamReject = {
    nondet badKind = oneOf(Set("oob_channel", "zero_count", "null_cfg"))
    val rejectZero = (badKind == "zero_count" and P_COUNT_ZERO_REJECT)
    val activeBad = (badKind != "zero_count" or rejectZero)
    val acceptOob = (badKind == "oob_channel" and MUT_ID == 7)
    all {
      life.in(Set("inited", "enabled")),
      activeBad,
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
      irqCpl' = irqCpl, pendingCpl' = pendingCpl, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(acceptOob), lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = (cfgViolation or acceptOob),
      countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = stepRefines,
    }
  }

  action step = any {
    actInit, actFini, actEnableStep, actDisableStep,
    actIrqConfig, actIrqClear, actChannelConfig,
    actBusyReject, actNegParamReject, actRequestOnce, actChannelRequest,
    actSampleStep, actLateCpl,
  }

  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and inited.in(Set(false, true))
    and cfgCount.in(0.to(ADC_MAX_CH))
    and reqState.in(Set("none", "active", "done_cpl", "aborted"))
    and reqKind.in(Set("none", "once", "seq"))
    and reqCount.in(0.to(ADC_MAX_COUNT))
    and sampled.in(0.to(ADC_MAX_COUNT))
    and bufOwned.in(Set(false, true))
    and irqCpl.in(Set(false, true))
    and pendingCpl.in(Set(false, true))
    and lastEv.in(Set("none", "cpl"))
    and reqEpoch.in(0.to(2))
    and stalePending.in(Set(false, true))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and lastIrqCleared.in(Set(false, true))
    and lastDisableAbort.in(Set(false, true))
    and syncCbHappened.in(Set(false, true))
    and bufViolation.in(Set(false, true))
    and irqViolation.in(Set(false, true))
    and cfgViolation.in(Set(false, true))
    and countViolation.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and commonViolation.in(Set(false, true))
    and stepRefines.in(Set(false, true))

  invariant invB1Lifecycle =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and (inited == (life != "uninit"))
    and (reqState == "active" implies life == "enabled")

  invariant invA1Completion =
    (lastEv == "cpl" implies (reqState == "done_cpl" and sampled == reqCount and reqCount > 0))
    and (reqState == "done_cpl" implies (sampled == reqCount and reqCount > 0))

  invariant invA2IrqMaskSafety =
    not(irqViolation)

  invariant invA3AsyncCallback =
    not(syncCbHappened)

  invariant invA6_7BufferOwnership =
    not(bufViolation)
    and (bufOwned == (reqState == "active"))

  invariant invA8ChannelSeq =
    not(cfgViolation)
    and ((reqState == "active" and reqKind == "seq") implies cfgCount > 0)

  invariant invA10CountBounds =
    not(countViolation)
    and 0 <= sampled and sampled <= reqCount and reqCount <= ADC_MAX_COUNT
    and (reqState == "active" implies (reqCount > 0 and sampled < reqCount))
    and ((reqState == "active" and reqKind == "once") implies reqCount == 1)

  invariant invStatusBusy =
    statusIsBusy == (reqState == "active")

  invariant invNoStaleTermination =
    not(staleViolation)

  invariant invCommonStubSafe =
    not(commonViolation)

  invariant invRefinement =
    absAdcValid(absView) and stepRefines

  invariant invStructural =
    (reqState == "none" implies (reqKind == "none" and reqCount == 0 and sampled == 0 and reqEpoch == 0))
    and (reqState != "none" implies (reqKind != "none" and reqCount > 0 and reqEpoch.in(Set(1, 2))))
    and (reqKind == "once" implies reqCount == 1)
    and (not(stalePending) implies staleEpoch == 0)
    and (stalePending implies staleEpoch.in(Set(1, 2)))
    and (pendingCpl implies (life != "uninit" and reqState == "done_cpl"))
    and (life == "uninit" implies (
      cfgCount == 0 and reqState == "none" and reqKind == "none" and reqCount == 0 and sampled == 0
      and not(irqCpl) and not(pendingCpl) and lastEv == "none"
      and reqEpoch == 0 and not(stalePending) and staleEpoch == 0
    ))

  invariant invContract =
    invTypeOk
    and invB1Lifecycle
    and invA1Completion
    and invA2IrqMaskSafety
    and invA3AsyncCallback
    and invA6_7BufferOwnership
    and invA8ChannelSeq
    and invA10CountBounds
    and invStatusBusy
    and invNoStaleTermination
    and invCommonStubSafe
    and invRefinement

  invariant invInductive =
    invTypeOk and invContract and invStructural

  invariant noWitOnceCpl = not(reqKind == "once" and reqState == "done_cpl" and lastEv == "cpl")
  invariant noWitSeqCpl = not(reqKind == "seq" and reqState == "done_cpl" and lastEv == "cpl")
  invariant noWitBusyReject = not(lastReject)
  invariant noWitDisableAbort = not(lastDisableAbort)
  invariant noWitCbResubmit = not(lastCbResubmit)
  invariant noWitIrqClear = not(lastIrqCleared)

  temporal propAdcReqFinishes =
    weakFair(actSampleStep, (reqState, sampled))
    implies always(reqState == "active" implies eventually(reqState != "active"))
}

module adc_contract {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_cpl_uncond {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = false, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_sync_cb {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = true, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_reenter_overwrite {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = false,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_disable_must_idle {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "must_idle", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_disable_keep_buf {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_keep_buf", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_req_no_cfg {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = false, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_once_invalidates_cfg {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = true,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_allow_count_zero {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module adc_opt_no_epoch_guard {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

module adc_mut1_req_disabled {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module adc_mut2_early_cpl {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module adc_mut3_leak_buf {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module adc_mut4_unmasked_cb {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module adc_prefix_legacy_fini_assert {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

module adc_prefix_legacy_stub_assert {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}

module adc_mut7_oob_channel_accept {
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 7
  ).*
}
