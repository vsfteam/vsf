// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_i2c_master_state_count", "main": "i2c_master_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.1"}]}
module i2c_master_state_count {
  import i2c_abstract_bus_types.* from "./i2c_abstract_bus"
  import i2c_master_contract_core(
    P_DISABLE_STOP = "nondet", P_DISABLE_INFLIGHT = "abort_silent",
    P_ERR_BUS_STATE = "unknown", P_AFTER_ERR_START = true,
    P_REENTER_REJECT = true, P_IRQ_IMMEDIATE = true,
    P_INFO_EVENTS = false, P_BUSY_ON_OPEN = false,
    P_COUNT_HOLD = true, P_RESTART_IDLE_OK = true,
    P_COUNT_ZERO_OK = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).* from "./i2c_master_contract"

  // [COUNT-PROBE] 小界状态数比对：固定观测位(reqEpoch/stale/reject/resubmit)与原核等价
  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet b = oneOf(Set("idle", "open", "unknown"))
    nondet ns = oneOf(Set(false, true))
    nondet rs = oneOf(Set("none", "active", "done_cpl", "done_err", "aborted"))
    nondet rc = oneOf(CMD_SET.union(Set("none")))
    nondet rd = oneOf(Set(false, true))
    nondet a10 = oneOf(Set(false, true))
    nondet cnt = oneOf(0.to(MAX_COUNT))
    nondet tr = oneOf(0.to(MAX_COUNT))
    nondet ic = oneOf(Set(false, true))
    nondet ie = oneOf(Set(false, true))
    nondet ii = oneOf(Set(false, true))
    nondet ev = oneOf(Set("none", "cpl", "addr_nack", "tx_nack", "arb_lost", "cpl_stop", "err_stop", "both_cpl_err"))
    nondet cb = oneOf(Set(false, true))
    val ini = (l != "uninit")
    val bo = (rs == "active")
    val rep = if (rs == "none") 0 else tr
    val ec = if (rs == "active") ic else false
    val ee = if (rs == "active") ie else false
    val ei = if (rs == "active") ii else false
    val ep = if (rs == "none") 0 else 1
    all {
      life' = l,
      inited' = ini,
      bus' = b,
      needStart' = ns,
      reqState' = rs,
      reqCmd' = rc,
      reqRead' = rd,
      reqAddr10' = a10,
      reqCount' = cnt,
      transferred' = tr,
      reportedCount' = rep,
      bufOwned' = bo,
      irqCplEn' = ic,
      irqErrEn' = ie,
      irqInfoEn' = ii,
      effCplEn' = ec,
      effErrEn' = ee,
      effInfoEn' = ei,
      lastEvent' = ev,
      inCallback' = cb,
      reqEpoch' = ep,
      stalePending' = false,
      staleEpoch' = 0,
      lastReject' = false,
      lastCbResubmit' = false,
      wireViolation' = false,
      bufViolation' = false,
      countViolation' = false,
      eventViolation' = false,
      staleViolation' = false,
      stepRefines' = true,
      (rs == "active" implies l == "enabled"),
      (l == "uninit" implies (rs == "none" and not(ic) and not(ie) and not(ii))),
      (b != "open" implies ns),
      ((rs == "done_err" or rs == "aborted") implies ns),
      (cb implies (l == "enabled" and rs.in(Set("done_cpl", "done_err")) and ev != "none")),
      (ev != "both_cpl_err"),
      (ev.in(Set("cpl", "cpl_stop")) implies rs == "done_cpl"),
      (ev.in(Set("addr_nack", "tx_nack", "arb_lost", "err_stop")) implies rs == "done_err"),
      0 <= cnt and cnt <= MAX_COUNT,
      0 <= tr and tr <= cnt,
      (rs == "done_cpl" implies tr == cnt),
      (rs == "none" implies (cnt == 0 and tr == 0)),
      (ev == "tx_nack" implies cnt > 0),
      (if (rs == "active") rc.in(CMD_SET) else (rc == "none" and not(rd) and not(a10))),
      (rs.in(Set("none", "active", "aborted")) implies ev == "none"),
      (l.in(Set("enabling", "disabling", "inited")) implies not(cb)),
      (l == "uninit" implies (b.in(Set("idle", "unknown")) and ns)),
      (b == "open" implies (l == "enabled" and rs.in(Set("active", "done_cpl")) and not(ns))),
      (ev != "cpl_stop" and ev != "err_stop"),
      (rs == "done_cpl" implies (if (b == "open") not(ns) else ns)),
      (l == "disabling" implies (b != "open" and ns)),
      ((rs == "active" and ns) implies (cmdHasStart(rc) or cmdHasRestart(rc))),
      ((cb and rs == "done_err") implies b == "unknown"),
      ((cb and rs == "done_cpl") implies b != "unknown"),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited, bus' = bus, needStart' = needStart, reqState' = reqState,
    reqCmd' = reqCmd, reqRead' = reqRead, reqAddr10' = reqAddr10,
    reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount,
    bufOwned' = bufOwned, irqCplEn' = irqCplEn, irqErrEn' = irqErrEn, irqInfoEn' = irqInfoEn,
    effCplEn' = effCplEn, effErrEn' = effErrEn, effInfoEn' = effInfoEn,
    lastEvent' = lastEvent, inCallback' = inCallback,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    wireViolation' = wireViolation, bufViolation' = bufViolation,
    countViolation' = countViolation, eventViolation' = eventViolation,
    staleViolation' = staleViolation, stepRefines' = stepRefines,
  }
}
