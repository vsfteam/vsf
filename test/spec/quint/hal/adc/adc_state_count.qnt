// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_adc_state_count_reach", "main": "adc_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 2"}, {"id": "hal_adc_state_count_inv", "main": "adc_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 2"}]}
module adc_state_count {
  import adc_abstract_types.* from "./adc_contract"
  import adc_contract_core(
    P_CPL_NEEDS_IRQ_EN = true, P_ALLOW_SYNC_CB = false, P_REENTER_REJECT = true,
    P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true, P_ONCE_INVALIDATES_CFG = false,
    P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).* from "./adc_contract"

  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actChannelConfig,
    actRequestOnce,
    actChannelRequest,
    actSampleStep,
    actLateCpl,
  }

  invariant invSmallInductive =
    invInductive
    and not(irqCpl)
    and lastEv == "none"
    and not(lastReject) and not(lastCbResubmit)
    and not(lastIrqCleared)
    and (lastDisableAbort implies (reqState == "aborted" and life.in(Set("disabling", "inited")) and not(pendingCpl)))

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet cc = oneOf(0.to(ADC_MAX_CH))
    nondet rs = oneOf(Set("none", "active", "done_cpl", "aborted"))
    nondet rk = oneOf(Set("none", "once", "seq"))
    nondet rc = oneOf(0.to(ADC_MAX_COUNT))
    nondet sm = oneOf(0.to(ADC_MAX_COUNT))
    nondet pc = oneOf(Set(false, true))
    nondet ep = oneOf(0.to(2))
    nondet sp = oneOf(Set(false, true))
    nondet sep = oneOf(0.to(2))
    nondet lda = oneOf(Set(false, true))
    all {
      life' = l, inited' = (l != "uninit"), cfgCount' = cc,
      reqState' = rs, reqKind' = rk, reqCount' = rc, sampled' = sm,
      bufOwned' = (rs == "active"),
      irqCpl' = false, pendingCpl' = pc, lastEv' = "none",
      reqEpoch' = ep, stalePending' = sp, staleEpoch' = sep,
      lastReject' = false, lastCbResubmit' = false, lastIrqCleared' = false, lastDisableAbort' = lda,
      syncCbHappened' = false, bufViolation' = false, irqViolation' = false,
      cfgViolation' = false, countViolation' = false, staleViolation' = false,
      commonViolation' = false, stepRefines' = true,
      (rs == "active" implies (l == "enabled" and rc > 0 and sm < rc)),
      0 <= sm and sm <= rc,
      (rs == "done_cpl" implies (sm == rc and rc > 0)),
      ((rs == "active" and rk == "seq") implies cc > 0),
      (rs == "none" implies (rk == "none" and rc == 0 and sm == 0 and ep == 0)),
      (rs != "none" implies (rk != "none" and rc > 0 and ep.in(Set(1, 2)))),
      (rk == "once" implies rc == 1),
      (not(sp) implies sep == 0),
      (sp implies sep.in(Set(1, 2))),
      (pc implies (l != "uninit" and rs == "done_cpl")),
      (lda implies (rs == "aborted" and l.in(Set("disabling", "inited")) and not(pc))),
      (l == "uninit" implies (
        cc == 0 and rs == "none" and rk == "none" and rc == 0 and sm == 0
        and not(pc) and ep == 0 and not(sp) and sep == 0 and not(lda)
      )),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited, cfgCount' = cfgCount,
    reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, sampled' = sampled, bufOwned' = bufOwned,
    irqCpl' = irqCpl, pendingCpl' = pendingCpl, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    lastIrqCleared' = lastIrqCleared, lastDisableAbort' = lastDisableAbort,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    commonViolation' = commonViolation,
    stepRefines' = stepRefines,
  }
}
