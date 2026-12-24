// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_dac_state_count_reach", "main": "dac_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 3"}, {"id": "hal_dac_state_count_inv", "main": "dac_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 3"}]}
module dac_state_count {
  import dac_abstract_types.* from "./dac_contract"
  import dac_contract_core(
    P_IDLE_SEPARATE = true, P_ONCE_SYNC_CPL = false, P_CPL_NEEDS_IRQ_EN = true,
    P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "abort_release", P_REQ_NEEDS_CFG = true,
    P_ONCE_INVALIDATES_CFG = false, P_COUNT_ZERO_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).* from "./dac_contract"

  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actChannelConfig,
    actRequestOnce,
    actChannelRequest,
    actOutputStep,
    actSettleIdle,
    actLateIrq,
  }

  invariant invSmallInductive =
    invInductive
    and not(irqCpl) and not(irqIdle)
    and lastEv == "none"
    and not(lastReject) and not(lastCbResubmit)

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet cc = oneOf(0.to(DAC_MAX_CH))
    nondet rs = oneOf(Set("none", "active", "settling", "done_idle", "aborted"))
    nondet rk = oneOf(Set("none", "once", "seq"))
    nondet rc = oneOf(0.to(DAC_MAX_COUNT))
    nondet wr = oneOf(0.to(DAC_MAX_COUNT))
    nondet pc = oneOf(Set(false, true))
    nondet pi = oneOf(Set(false, true))
    nondet ep = oneOf(0.to(2))
    nondet sp = oneOf(Set(false, true))
    nondet sep = oneOf(0.to(2))
    all {
      life' = l, inited' = (l != "uninit"), cfgCount' = cc,
      reqState' = rs, reqKind' = rk, reqCount' = rc, written' = wr,
      bufOwned' = (rs == "active" and rk == "seq"),
      irqCpl' = false, irqIdle' = false, pendingCpl' = pc, pendingIdle' = pi, lastEv' = "none",
      reqEpoch' = ep, stalePending' = sp, staleEpoch' = sep,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = false, bufViolation' = false, irqViolation' = false,
      cfgViolation' = false, countViolation' = false, staleViolation' = false,
      commonViolation' = false, stepRefines' = true,
      (rs.in(Set("active", "settling")) implies l == "enabled"),
      0 <= wr and wr <= rc,
      (rs == "active" implies (rc > 0 and wr < rc)),
      (rs.in(Set("settling", "done_idle")) implies (wr == rc and rc > 0)),
      ((rs == "active" and rk == "seq") implies cc > 0),
      (rs == "none" implies (rk == "none" and rc == 0 and wr == 0 and ep == 0)),
      (rs != "none" implies (rk != "none" and rc > 0 and ep.in(Set(1, 2)))),
      (rk == "once" implies rc == 1),
      (not(sp) implies sep == 0),
      (sp implies sep.in(Set(1, 2))),
      (pc implies (l != "uninit" and rs.in(Set("settling", "done_idle")))),
      (pi implies (l != "uninit" and rs == "done_idle")),
      (l == "uninit" implies (
        cc == 0 and rs == "none" and rk == "none" and rc == 0 and wr == 0
        and not(pc) and not(pi) and ep == 0 and not(sp) and sep == 0
      )),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited, cfgCount' = cfgCount,
    reqState' = reqState, reqKind' = reqKind, reqCount' = reqCount, written' = written, bufOwned' = bufOwned,
    irqCpl' = irqCpl, irqIdle' = irqIdle, pendingCpl' = pendingCpl, pendingIdle' = pendingIdle, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    cfgViolation' = cfgViolation, countViolation' = countViolation, staleViolation' = staleViolation,
    commonViolation' = commonViolation,
    stepRefines' = stepRefines,
  }
}
