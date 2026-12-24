// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_eth_state_count_reach", "main": "eth_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_state_count_inv", "main": "eth_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 7"}]}
module eth_state_count {
  import eth_abstract_types.* from "./eth_contract"
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false,
    P_SG_IMM_RELEASE = false,
    P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true,
    P_TX_COALESCE_EV = false,
    P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release",
    P_LINK_STATUS_SYNC = true,
    P_EPOCH_GUARD = true,
    MUT_ID = 0
  ).* from "./eth_contract"

  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actPhyLinkChange,
    actSendRequest,
    actTxComplete,
    actRxArrive,
    actRecvRequest,
  }

  invariant invSmallInductive =
    invInductive
    and not(irqRx) and not(irqTx) and not(irqLink) and not(irqErr)
    and lastEv == "none"
    and not(inCallback)
    and not(lastCbAction)
    and (lastReject implies life == "enabled")

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet lu = oneOf(Set(false, true))
    nondet spd = oneOf(Set("10M", "100M", "1000M"))
    nondet dup = oneOf(Set(false, true))
    nondet tx = oneOf(0.to(TX_CAP))
    nondet sg = oneOf(Set(false, true))
    nondet rx = oneOf(0.to(RX_CAP))
    nondet ep = oneOf(0.to(2))
    nondet rej = oneOf(Set(false, true))
    all {
      life' = l, inited' = (l != "uninit"),
      phyLinkUp' = lu, phyReportedUp' = lu,
      phySpeed' = spd, phyFullDuplex' = dup,
      txInflight' = tx, txIsSg' = sg, txBufOwned' = tx, rxReady' = rx,
      inCallback' = false,
      irqRx' = false, irqTx' = false, irqLink' = false, irqErr' = false,
      lastEv' = "none", txEpoch' = ep, stalePending' = false, staleEpoch' = 0,
      lastReject' = rej, lastCbAction' = false,
      bufViolation' = false, linkSyncViolation' = false, irqViolation' = false,
      statusViolation' = false, staleViolation' = false, stepRefines' = true,
      (l != "enabled" implies (tx == 0 and rx == 0)),
      (tx == 0 implies not(sg)),
      (tx > 0 implies ep.in(Set(1, 2))),
      (l == "uninit" implies (not(lu) and spd == "100M" and dup and tx == 0 and not(sg) and rx == 0 and ep == 0 and not(rej))),
      (rej implies l == "enabled"),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited,
    phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
    phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
    txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned, rxReady' = rxReady,
    inCallback' = inCallback, irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
    lastEv' = lastEv, txEpoch' = txEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbAction' = lastCbAction,
    bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
    irqViolation' = irqViolation, statusViolation' = statusViolation,
    staleViolation' = staleViolation, stepRefines' = stepRefines,
  }
}
