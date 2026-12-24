// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_sdio_state_count_reach", "main": "sdio_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_state_count_inv", "main": "sdio_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 6"}]}
module sdio_state_count {
  import sdio_abstract_types.* from "./sdio_contract"
  import sdio_contract_core(
    P_REENTER_REJECT = true,
    P_RESP_ERR_TERMINATES = true,
    P_R1B_WAIT_BUSY = true,
    P_STOP_ABORT_DATA = true,
    P_EPOCH_GUARD = true,
    MUT_ID = 0
  ).* from "./sdio_contract"

  action stepSmall = any {
    actInit,
    actFini,
    actHostRequest,
    actRespPhase,
    actR1bBusyDone,
    actDataPhase,
    actTransactStop,
  }

  invariant invSmallInductive =
    invInductive
    and busWidth == 1 and not(clockSet) and not(isDdr)
    and not(irqResp) and not(irqData) and not(irqAbort)
    and lastEv == "none"
    and not(inCallback)
    and not(lastCbResubmit)
    and (lastReject implies inited)
    and (phase == "idle" implies lastReqSts == "done")
    and (phase == "done" implies (respReceived and lastReqSts == "done"))
    and (phase == "aborted" implies (respReceived and lastReqSts == "done" and reqKind.in(Set("r1b", "data_read", "data_write"))))
    and (phase == "err" implies (
      (not(respReceived) and lastReqSts.in(Set("err_resp_none", "err_resp_crc")) and reqKind != "no_resp")
      or (respReceived and lastReqSts == "err_data_crc" and hasDataKind(reqKind))
    ))
    and (isActivePhase(phase) implies (
      (phase == "wait_resp" implies lastReqSts == "busy")
      and (phase.in(Set("wait_busy", "wait_data")) implies lastReqSts == "done")
    ))

  action initAllInv = {
    nondet ini = oneOf(Set(false, true))
    nondet ph = oneOf(Set("idle", "wait_resp", "wait_busy", "wait_data", "done", "err", "aborted"))
    nondet rk = oneOf(Set("none", "no_resp", "resp_only", "r1b", "data_read", "data_write"))
    nondet rr = oneOf(Set(false, true))
    nondet sts = oneOf(Set("done", "err_resp_none", "err_resp_crc", "err_data_crc", "busy"))
    nondet ep = oneOf(0.to(2))
    nondet rej = oneOf(Set(false, true))
    all {
      inited' = ini,
      busWidth' = 1, clockSet' = false, isDdr' = false,
      phase' = ph, reqKind' = rk, respReceived' = rr,
      bufOwned' = (hasDataKind(rk) and ph.in(Set("wait_resp", "wait_data"))),
      inCallback' = false,
      irqResp' = false, irqData' = false, irqAbort' = false,
      lastEv' = "none", lastReqSts' = sts,
      reqEpoch' = ep, stalePending' = false, staleEpoch' = 0,
      lastReject' = rej, lastCbResubmit' = false,
      paramViolation' = false, bufViolation' = false, orderViolation' = false,
      irqViolation' = false, staleViolation' = false, stepRefines' = true,
      (not(ini) implies (ph == "idle" and rk == "none" and not(rr) and sts == "done" and ep == 0 and not(rej))),
      ((ph == "idle") iff (rk == "none")),
      (ph == "idle" implies (not(rr) and ep == 0 and sts == "done")),
      (ph != "idle" implies ep.in(Set(1, 2))),
      (ph == "wait_resp" implies (not(rr) and sts == "busy")),
      (ph == "wait_busy" implies (rk == "r1b" and rr and sts == "done")),
      (ph == "wait_data" implies (hasDataKind(rk) and rr and sts == "done")),
      (ph == "done" implies (rr and sts == "done")),
      (ph == "aborted" implies (rr and sts == "done" and rk.in(Set("r1b", "data_read", "data_write")))),
      (ph == "err" implies (
        (not(rr) and sts.in(Set("err_resp_none", "err_resp_crc")) and rk != "no_resp")
        or (rr and sts == "err_data_crc" and hasDataKind(rk))
      )),
    }
  }

  action stepNoop = all {
    inited' = inited, busWidth' = busWidth, clockSet' = clockSet, isDdr' = isDdr,
    phase' = phase, reqKind' = reqKind, respReceived' = respReceived, bufOwned' = bufOwned,
    inCallback' = inCallback, irqResp' = irqResp, irqData' = irqData, irqAbort' = irqAbort,
    lastEv' = lastEv, lastReqSts' = lastReqSts, reqEpoch' = reqEpoch,
    stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    paramViolation' = paramViolation, bufViolation' = bufViolation, orderViolation' = orderViolation,
    irqViolation' = irqViolation, staleViolation' = staleViolation, stepRefines' = stepRefines,
  }
}
