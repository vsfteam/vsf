// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_i2s_state_count_reach", "main": "i2s_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 4"}, {"id": "hal_i2s_state_count_inv", "main": "i2s_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 4"}]}
module i2s_state_count {
  import i2s_abstract_types.* from "./i2s_contract"
  import i2s_contract_core(
    P_DISABLE_MODE = "stop_pause", P_TX_RX_NEEDS_INIT = true, P_START_NEEDS_ENABLED = true,
    P_EVEN_BUF_REQUIRED = true, P_REENTER_START_REJECT = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).* from "./i2s_contract"

  action stepSmall = any {
    actInit,
    actEnableStep,
    actDisableStep,
    actTxInit,
    actTxStart,
    actTxTgl,
    actTxFini,
    actRxInit,
    actRxStart,
    actRxTgl,
    actRxFini,
  }

  invariant invSmallInductive =
    invInductive
    and not(lastReject)
    and (lastTglResync implies (lastTxEv == "tx_tgl" or lastRxEv == "rx_tgl"))

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet ts = oneOf(Set("uninit", "inited", "running"))
    nondet rs = oneOf(Set("uninit", "inited", "running"))
    nondet th = oneOf(Set(0, 1))
    nondet rh = oneOf(Set(0, 1))
    nondet lte = oneOf(Set("none", "tx_tgl"))
    nondet lre = oneOf(Set("none", "rx_tgl"))
    nondet tep = oneOf(0.to(2))
    nondet rep = oneOf(0.to(2))
    nondet sd = oneOf(Set("none", "tx", "rx"))
    nondet sep = oneOf(0.to(2))
    nondet ltr = oneOf(Set(false, true))
    all {
      life' = l, inited' = (l != "uninit"),
      txState' = ts, rxState' = rs, txHalf' = th, rxHalf' = rh,
      txBufOwned' = (ts != "uninit"), rxBufOwned' = (rs != "uninit"),
      lastTxEv' = lte, lastRxEv' = lre,
      txEpoch' = tep, rxEpoch' = rep,
      staleDir' = sd, staleEpoch' = sep,
      lastReject' = false, lastTglResync' = ltr,
      bufViolation' = false, orderViolation' = false, formatViolation' = false,
      crossDirViolation' = false, staleViolation' = false, commonViolation' = false, stepRefines' = true,
      ((ts == "running" or rs == "running") implies l == "enabled"),
      (l == "uninit" implies (ts == "uninit" and rs == "uninit" and th == 0 and rh == 0 and lte == "none" and lre == "none" and tep == 0 and rep == 0 and sd == "none" and sep == 0 and not(ltr))),
      (ts == "uninit" implies th == 0),
      (rs == "uninit" implies rh == 0),
      (ts == "running" implies tep.in(Set(1, 2))),
      (rs == "running" implies rep.in(Set(1, 2))),
      (sd == "none" implies sep == 0),
      (sd != "none" implies sep.in(Set(1, 2))),
      (lte == "tx_tgl" implies ts == "running"),
      (lre == "rx_tgl" implies rs == "running"),
      (ltr implies (lte == "tx_tgl" or lre == "rx_tgl")),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited,
    txState' = txState, rxState' = rxState, txHalf' = txHalf, rxHalf' = rxHalf,
    txBufOwned' = txBufOwned, rxBufOwned' = rxBufOwned,
    lastTxEv' = lastTxEv, lastRxEv' = lastRxEv,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastTglResync' = lastTglResync,
    bufViolation' = bufViolation, orderViolation' = orderViolation, formatViolation' = formatViolation,
    crossDirViolation' = crossDirViolation, staleViolation' = staleViolation, commonViolation' = commonViolation, stepRefines' = stepRefines,
  }
}
