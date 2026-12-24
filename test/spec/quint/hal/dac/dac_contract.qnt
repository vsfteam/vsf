// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["dac_opt_idle_combined", "dac_opt_once_sync_cpl", "dac_opt_cpl_uncond", "dac_opt_reenter_overwrite", "dac_opt_disable_must_idle", "dac_opt_disable_keep_buf", "dac_opt_req_no_cfg", "dac_opt_no_epoch_guard", "dac_mut7_oob_channel_accept"], "entries": [{"id": "hal_dac_contract", "main": "dac_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_live", "main": "dac_contract", "expect": "pass", "temporal": "propDacReqFinishes", "source": "verification_records.md 记录 3"}, {"id": "hal_dac_ind", "main": "dac_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_mut1_req_disabled", "main": "dac_mut1_req_disabled", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_mut2_early_cpl", "main": "dac_mut2_early_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_mut3_leak_buf", "main": "dac_mut3_leak_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_mut4_unmasked_cb", "main": "dac_mut4_unmasked_cb", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_prefix_fini_assert", "main": "dac_prefix_legacy_fini_assert", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_prefix_stub_assert", "main": "dac_prefix_legacy_stub_assert", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 3"}]}
// Contract note: default stub VSF_HAL_ASSERT(0) in *_template.inc is intentional in Debug builds; NDEBUG returns VSF_ERR_NOT_SUPPORT.
module dac_abstract_types {
  pure val DAC_MAX_CH = 2
  pure val DAC_MAX_COUNT = 2

  type AbsDacState = {
    enabled: bool,
    cfgCount: int,
    reqActive: bool,
    settling: bool,
    reqKind: str,
    reqCount: int,
    written: int,
  }

  pure def absDacValid(s: AbsDacState): bool = all {
    0 <= s.cfgCount and s.cfgCount <= DAC_MAX_CH,
    s.reqKind.in(Set("none", "once", "seq")),
    0 <= s.reqCount and s.reqCount <= DAC_MAX_COUNT,
    0 <= s.written and s.written <= s.reqCount,
    not(s.enabled) implies (not(s.reqActive) and not(s.settling)),
    not(s.reqActive and s.settling),
    s.reqActive implies (s.reqCount > 0 and s.written < s.reqCount and s.reqKind != "none"),
    (s.reqActive and s.reqKind == "once") implies s.reqCount == 1,
    s.settling implies (s.reqCount > 0 and s.written == s.reqCount and s.reqKind != "none"),
  }

  pure def absDacStepValid(p: AbsDacState, q: AbsDacState): bool = any {
    p == q,
    all {
      not(p.enabled), q.enabled, not(q.reqActive), not(q.settling),
      q.cfgCount == p.cfgCount, q.reqKind == p.reqKind,
      q.reqCount == p.reqCount, q.written == p.written,
    },
    all {
      p.enabled, not(q.enabled), not(q.reqActive), not(q.settling),
      q.cfgCount == p.cfgCount,
      q.reqKind == p.reqKind, q.reqCount == p.reqCount, q.written == p.written,
    },
    all {
      not(p.enabled), not(q.enabled), not(q.reqActive), not(q.settling),
      q.cfgCount == 0, q.reqKind == "none", q.reqCount == 0, q.written == 0,
    },
    all {
      not(p.reqActive), not(q.reqActive), not(p.settling), not(q.settling),
      q.enabled == p.enabled,
      1 <= q.cfgCount and q.cfgCount <= DAC_MAX_CH,
      q.reqKind == p.reqKind, q.reqCount == p.reqCount, q.written == p.written,
    },
    all {
      p.enabled, q.enabled, not(p.reqActive), not(p.settling),
      q.reqKind == "once", q.reqCount == 1,
      ((q.reqActive and not(q.settling) and q.written == 0)
        or (not(q.reqActive) and q.written == 1)),
      (q.cfgCount == p.cfgCount or q.cfgCount == 0),
    },
    all {
      p.enabled, q.enabled, not(p.reqActive), not(p.settling),
      q.reqKind == "seq",
      1 <= q.reqCount and q.reqCount <= DAC_MAX_COUNT,
      ((q.reqActive and not(q.settling) and q.written == 0)
        or (not(q.reqActive) and q.written == q.reqCount)),
      q.cfgCount == p.cfgCount,
    },
    all {
      p.enabled, q.enabled, p.reqActive, not(p.settling),
      q.cfgCount == p.cfgCount, q.reqKind == p.reqKind, q.reqCount == p.reqCount,
      q.written == p.written + 1,
      q.written <= q.reqCount,
      q.reqActive == (q.written < q.reqCount),
      (q.reqActive implies not(q.settling)),
    },
    all {
      p.enabled, q.enabled, not(p.reqActive), p.settling,
      not(q.reqActive), not(q.settling),
      q.cfgCount == p.cfgCount, q.reqKind == p.reqKind,
      q.reqCount == p.reqCount, q.written == p.written,
    },
  }
}

module dac_contract_core {
  import dac_abstract_types.*

  const P_IDLE_SEPARATE: bool
  const P_ONCE_SYNC_CPL: bool
  const P_CPL_NEEDS_IRQ_EN: bool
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
  var written: int
  var bufOwned: bool
  var irqCpl: bool
  var irqIdle: bool
  var pendingCpl: bool
  var pendingIdle: bool
  var lastEv: str
  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool

  var syncCbHappened: bool
  var bufViolation: bool
  var irqViolation: bool
  var cfgViolation: bool
  var countViolation: bool
  var staleViolation: bool
  var commonViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, cc: int, rs: str, rk: str, rc: int, wr: int): AbsDacState = {
    enabled: (l == "enabled"),
    cfgCount: cc,
    reqActive: (rs == "active"),
    settling: (rs == "settling"),
    reqKind: rk,
    reqCount: rc,
    written: wr,
  }

  def absView: AbsDacState = mkAbs(life, cfgCount, reqState, reqKind, reqCount, written)
  def statusIsBusy: bool = reqState.in(Set("active", "settling"))

  action init = all {
    life' = "uninit",
    inited' = false,
    cfgCount' = 0,
    reqState' = "none",
    reqKind' = "none",
    reqCount' = 0,
    written' = 0,
    bufOwned' = false,
    irqCpl' = false,
    irqIdle' = false,
    pendingCpl' = false,
    pendingIdle' = false,
    lastEv' = "none",
    reqEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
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
      life' = "inited", inited' = true, cfgCount' = 0,
      reqState' = "none", reqKind' = "none", reqCount' = 0, written' = 0, bufOwned' = false,
      irqCpl' = false, irqIdle' = false, pendingCpl' = false, pendingIdle' = false, lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", 0, "none", "none", 0, 0)
    all {
      life == "inited",
      life' = "uninit", inited' = false, cfgCount' = 0,
      reqState' = "none", reqKind' = "none", reqCount' = 0, written' = 0, bufOwned' = false,
      irqCpl' = false, irqIdle' = false, pendingCpl' = false, pendingIdle' = false, lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = (commonViolation or MUT_ID == 5),
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet cpl = oneOf(Set(true, false))
    val nextLife = if (cpl) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, cfgCount, reqState, reqKind, reqCount, written)
    all {
      life.in(Set("inited", "enabling")),
      life' = nextLife, inited' = inited, cfgCount' = cfgCount,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = pendingCpl, pendingIdle' = pendingIdle, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet cpl = oneOf(Set(true, false))
    nondet leaveStale = oneOf(Set(false, true))
    val isBusy = reqState.in(Set("active", "settling"))
    val nextLife = if (cpl) "inited" else "disabling"
    val leakBuf = bufOwned and (P_DISABLE_INFLIGHT == "abort_keep_buf")
    val nextRs = if (isBusy) "aborted" else reqState
    val nextAbs = mkAbs(nextLife, cfgCount, nextRs, reqKind, reqCount, written)
    all {
      life.in(Set("enabled", "disabling")),
      not(isBusy and P_DISABLE_INFLIGHT == "must_idle"),
      life' = nextLife, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = reqKind, reqCount' = reqCount, written' = written,
      bufOwned' = if (leakBuf) bufOwned else false,
      irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = false, pendingIdle' = false,
      lastEv' = if (isBusy) "none" else lastEv,
      reqEpoch' = reqEpoch,
      stalePending' = if (isBusy and leaveStale) true else stalePending,
      staleEpoch' = if (isBusy and leaveStale) reqEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or leakBuf),
      irqViolation' = irqViolation, cfgViolation' = cfgViolation, countViolation' = countViolation,
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actIrqConfig = {
    nondet ic = oneOf(Set(false, true))
    nondet ii = oneOf(Set(false, true))
    all {
      life.in(Set("inited", "enabled")),
      (ic != irqCpl or ii != irqIdle),
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
      irqCpl' = ic, irqIdle' = ii,
      pendingCpl' = if (ic) false else pendingCpl,
      pendingIdle' = if (ii) false else pendingIdle,
      lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = stepRefines,
    }
  }

  action actIrqClear = all {
    life.in(Set("inited", "enabled")),
    pendingCpl or pendingIdle or stalePending,
    life' = life, inited' = inited, cfgCount' = cfgCount,
    reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
    irqCpl' = irqCpl, irqIdle' = irqIdle,
    pendingCpl' = false, pendingIdle' = false, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbResubmit' = false,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    commonViolation' = (commonViolation or MUT_ID == 6),
    stepRefines' = stepRefines,
  }

  action actChannelConfig = {
    nondet chCnt = oneOf(0.to(DAC_MAX_CH))
    val zeroReject = (chCnt == 0 and P_COUNT_ZERO_REJECT)
    val zeroViol = (chCnt == 0 and not(P_COUNT_ZERO_REJECT))
    val nextAbs = mkAbs(life, chCnt, reqState, reqKind, reqCount, written)
    all {
      life.in(Set("inited", "enabled")),
      not(reqState.in(Set("active", "settling"))),
      not(zeroReject),
      life' = life, inited' = inited, cfgCount' = chCnt,
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = pendingCpl, pendingIdle' = pendingIdle, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation,
      countViolation' = (countViolation or zeroViol),
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actBusyReject = all {
    life == "enabled",
    reqState.in(Set("active", "settling")),
    P_REENTER_REJECT,
    not(lastReject),
    life' = life, inited' = inited, cfgCount' = cfgCount,
    reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
    irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = pendingCpl, pendingIdle' = pendingIdle, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = true, lastCbResubmit' = false,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    commonViolation' = commonViolation,
    stepRefines' = stepRefines,
  }

  action actRequestOnce = {
    val isReenter = reqState.in(Set("active", "settling"))
    val syncDone = P_ONCE_SYNC_CPL and not(isReenter)
    val nextRs = if (syncDone) (if (P_IDLE_SEPARATE) "settling" else "done_idle") else "active"
    val nextWr = if (syncDone) 1 else 0
    val nextCfg = if (P_ONCE_INVALIDATES_CFG) 0 else cfgCount
    val deliverCpl = syncDone and (irqCpl or not(P_CPL_NEEDS_IRQ_EN))
    val unmaskedCb = syncDone and not(irqCpl) and not(P_CPL_NEEDS_IRQ_EN)
    val newEp = nextEp(reqEpoch)
    val fromCb = lastEv.in(Set("cpl", "idle"))
    val nextAbs = mkAbs(life, nextCfg, nextRs, "once", 1, nextWr)
    all {
      life == "enabled",
      not(isReenter and P_REENTER_REJECT),
      life' = life, inited' = inited, cfgCount' = nextCfg,
      reqState' = nextRs, reqKind' = "once", reqCount' = 1, written' = nextWr,
      bufOwned' = false,
      irqCpl' = irqCpl, irqIdle' = irqIdle,
      pendingCpl' = if (syncDone and not(deliverCpl)) true else false,
      pendingIdle' = if (syncDone and not(P_IDLE_SEPARATE) and not(irqIdle)) true else false,
      lastEv' = if (deliverCpl) "cpl" else "none",
      reqEpoch' = newEp, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      syncCbHappened' = (syncCbHappened or deliverCpl),
      bufViolation' = (bufViolation or isReenter),
      irqViolation' = (irqViolation or unmaskedCb),
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actChannelRequest = {
    nondet cnt = oneOf(0.to(DAC_MAX_COUNT))
    val isReenter = reqState.in(Set("active", "settling"))
    val zeroReject = (cnt == 0 and P_COUNT_ZERO_REJECT)
    val zeroViol = (cnt == 0 and not(P_COUNT_ZERO_REJECT))
    val noCfg = (cfgCount == 0)
    val cfgReject = noCfg and P_REQ_NEEDS_CFG
    val cfgViol = noCfg and not(P_REQ_NEEDS_CFG)
    val newEp = nextEp(reqEpoch)
    val fromCb = lastEv.in(Set("cpl", "idle"))
    val nextAbs = mkAbs(life, cfgCount, "active", "seq", cnt, 0)
    all {
      if (MUT_ID == 1) life.in(Set("inited", "enabled")) else life == "enabled",
      not(zeroReject),
      not(cfgReject),
      not(isReenter and P_REENTER_REJECT),
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = "active", reqKind' = "seq", reqCount' = cnt, written' = 0,
      bufOwned' = true,
      irqCpl' = irqCpl, irqIdle' = irqIdle,
      pendingCpl' = false, pendingIdle' = false, lastEv' = "none",
      reqEpoch' = newEp, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      syncCbHappened' = syncCbHappened,
      bufViolation' = (bufViolation or isReenter),
      irqViolation' = irqViolation,
      cfgViolation' = (cfgViolation or cfgViol),
      countViolation' = (countViolation or zeroViol),
      staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actOutputStep = {
    val nextWr = written + 1
    val done = if (MUT_ID == 2) true else (nextWr == reqCount)
    val nextRs = if (done) (if (P_IDLE_SEPARATE) "settling" else "done_idle") else "active"
    val deliverCpl = done and (irqCpl or not(P_CPL_NEEDS_IRQ_EN) or MUT_ID == 4)
    val unmaskedCb = done and not(irqCpl) and (not(P_CPL_NEEDS_IRQ_EN) or MUT_ID == 4)
    val nextAbs = mkAbs(life, cfgCount, nextRs, reqKind, reqCount, nextWr)
    all {
      life == "enabled",
      reqState == "active",
      written < reqCount,
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = reqKind, reqCount' = reqCount, written' = nextWr,
      bufOwned' = if (MUT_ID == 3 and reqKind == "seq") true else (reqKind == "seq" and not(done)),
      irqCpl' = irqCpl, irqIdle' = irqIdle,
      pendingCpl' = if (done and not(deliverCpl)) true else pendingCpl,
      pendingIdle' = if (done and not(P_IDLE_SEPARATE) and not(irqIdle)) true else pendingIdle,
      lastEv' = if (deliverCpl) "cpl" else lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation,
      irqViolation' = (irqViolation or unmaskedCb),
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actSettleIdle = {
    val nextAbs = mkAbs(life, cfgCount, "done_idle", reqKind, reqCount, written)
    all {
      life == "enabled",
      reqState == "settling",
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = "done_idle", reqKind' = reqKind, reqCount' = reqCount, written' = written,
      bufOwned' = false,
      irqCpl' = irqCpl, irqIdle' = irqIdle,
      pendingCpl' = pendingCpl,
      pendingIdle' = if (not(irqIdle)) true else pendingIdle,
      lastEv' = if (irqIdle) "idle" else lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
    }
  }

  action actLateIrq = {
    val hit = reqState.in(Set("active", "settling")) and reqEpoch != staleEpoch
    val viol = not(P_EPOCH_GUARD) and hit
    val nextRs = if (viol) "aborted" else reqState
    val nextAbs = mkAbs(life, cfgCount, nextRs, reqKind, reqCount, written)
    all {
      life == "enabled",
      stalePending,
      life' = life, inited' = inited, cfgCount' = cfgCount,
      reqState' = nextRs, reqKind' = reqKind, reqCount' = reqCount, written' = written,
      bufOwned' = if (viol) false else bufOwned,
      irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = pendingCpl, pendingIdle' = pendingIdle,
      lastEv' = lastEv, reqEpoch' = reqEpoch,
      stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
      cfgViolation' = cfgViolation, countViolation' = countViolation,
      staleViolation' = (staleViolation or viol),
      commonViolation' = commonViolation,
      stepRefines' = (stepRefines and absDacStepValid(absView, nextAbs)),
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
      reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
      irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = pendingCpl, pendingIdle' = pendingIdle,
      lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(acceptOob), lastCbResubmit' = false,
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
    actOutputStep, actSettleIdle, actLateIrq,
  }

  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and inited.in(Set(false, true))
    and cfgCount.in(0.to(DAC_MAX_CH))
    and reqState.in(Set("none", "active", "settling", "done_idle", "aborted"))
    and reqKind.in(Set("none", "once", "seq"))
    and reqCount.in(0.to(DAC_MAX_COUNT))
    and written.in(0.to(DAC_MAX_COUNT))
    and bufOwned.in(Set(false, true))
    and irqCpl.in(Set(false, true))
    and irqIdle.in(Set(false, true))
    and pendingCpl.in(Set(false, true))
    and pendingIdle.in(Set(false, true))
    and lastEv.in(Set("none", "cpl", "idle"))
    and reqEpoch.in(0.to(2))
    and stalePending.in(Set(false, true))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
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
    and (reqState.in(Set("active", "settling")) implies life == "enabled")

  invariant invD1CompletionOrder =
    (lastEv == "cpl" implies (reqState.in(Set("settling", "done_idle")) and written == reqCount and reqCount > 0))
    and (lastEv == "idle" implies (reqState == "done_idle" and written == reqCount and reqCount > 0))
    and (reqState.in(Set("settling", "done_idle")) implies (written == reqCount and reqCount > 0))

  invariant invD2AsyncCallback =
    not(syncCbHappened)

  invariant invD3BufferOwnership =
    not(bufViolation)
    and (bufOwned == (reqState == "active" and reqKind == "seq"))

  invariant invD4IrqMaskSafety =
    not(irqViolation)

  invariant invD4ChannelAndCount =
    not(cfgViolation)
    and not(countViolation)
    and 0 <= written and written <= reqCount and reqCount <= DAC_MAX_COUNT
    and (reqState == "active" implies (reqCount > 0 and written < reqCount))
    and ((reqState == "active" and reqKind == "seq") implies cfgCount > 0)
    and ((reqState == "active" and reqKind == "once") implies reqCount == 1)

  invariant invStatusBusy =
    statusIsBusy == reqState.in(Set("active", "settling"))

  invariant invNoStaleTermination =
    not(staleViolation)

  invariant invCommonStubSafe =
    not(commonViolation)

  invariant invRefinement =
    absDacValid(absView) and stepRefines

  invariant invStructural =
    (reqState == "none" implies (reqKind == "none" and reqCount == 0 and written == 0 and reqEpoch == 0))
    and (reqState != "none" implies (reqKind != "none" and reqCount > 0 and reqEpoch.in(Set(1, 2))))
    and (reqKind == "once" implies reqCount == 1)
    and (not(P_IDLE_SEPARATE) implies reqState != "settling")
    and (not(stalePending) implies staleEpoch == 0)
    and (stalePending implies staleEpoch.in(Set(1, 2)))
    and (pendingCpl implies (life != "uninit" and reqState.in(Set("settling", "done_idle"))))
    and (pendingIdle implies (life != "uninit" and reqState == "done_idle"))
    and (life == "uninit" implies (
      cfgCount == 0 and reqState == "none" and reqKind == "none" and reqCount == 0 and written == 0
      and not(irqCpl) and not(irqIdle) and not(pendingCpl) and not(pendingIdle)
      and lastEv == "none" and reqEpoch == 0 and not(stalePending) and staleEpoch == 0
    ))

  invariant invContract =
    invTypeOk
    and invB1Lifecycle
    and invD1CompletionOrder
    and invD2AsyncCallback
    and invD3BufferOwnership
    and invD4IrqMaskSafety
    and invD4ChannelAndCount
    and invStatusBusy
    and invNoStaleTermination
    and invCommonStubSafe
    and invRefinement

  invariant invInductive =
    invTypeOk and invContract and invStructural

  invariant noWitOnceIdle = not(reqKind == "once" and reqState == "done_idle" and lastEv == "idle")
  invariant noWitSeqCpl = not(reqKind == "seq" and reqState == "settling" and lastEv == "cpl")
  invariant noWitBusyReject = not(lastReject)
  invariant noWitDisableAbort = not(reqState == "aborted")
  invariant noWitCbResubmit = not(lastCbResubmit)

  temporal propDacReqFinishes =
    weakFair(actOutputStep, (reqState, written))
    and weakFair(actSettleIdle, (reqState))
    implies always(reqState.in(Set("active", "settling")) implies eventually(not(reqState.in(Set("active", "settling")))))
}

module dac_contract {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_idle_combined {
  import dac_contract_core(
    P_IDLE_SEPARATE = false, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_once_sync_cpl {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = true, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_cpl_uncond {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = false,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_reenter_overwrite {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = false, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_disable_must_idle {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_idle", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_disable_keep_buf {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_keep_buf", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_req_no_cfg {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = false,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

module dac_opt_no_epoch_guard {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

module dac_mut1_req_disabled {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module dac_mut2_early_cpl {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module dac_mut3_leak_buf {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module dac_mut4_unmasked_cb {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module dac_prefix_legacy_fini_assert {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

module dac_prefix_legacy_stub_assert {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}

module dac_mut7_oob_channel_accept {
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 7
  ).*
}
