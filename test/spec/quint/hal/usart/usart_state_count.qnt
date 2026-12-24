// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_usart_state_count_reach", "main": "usart_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "test/spec/quint/hal/README.md §5.2"}, {"id": "hal_usart_state_count_inv", "main": "usart_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "test/spec/quint/hal/README.md §5.2"}]}
module usart_state_count {
  import usart_abstract_types.* from "./usart_contract"
  import usart_contract_core(
    P_ERR_ABORT_RX = false, P_REENTER_REJECT = true, P_CANCEL_EMIT_EV = false,
    P_DISABLE_INFLIGHT = "must_cancel", P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false,
    P_COUNT_RESET_ON_REQ = true, P_COUNT_ZERO_REJECT = true, P_RX_OVERFLOW_DROP = true,
    P_EPOCH_GUARD = true, MUT_ID = 0
  ).* from "./usart_contract"

  // [COUNT-PROBE] 小界子模型：固定 IRQ 掩码与观测位，保持完整生命周期与收发流
  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actWireTxDrain,
    actWireRxArrive,
    actFifoWrite,
    actFifoRead,
    actRequestTx,
    actTxStep,
    actCancelTx,
    actRequestRx,
    actRxStep,
    actRxFrameErr,
    actCancelRx,
  }

  // [COUNT-INV] 小界子模型精确归纳不变式
  invariant invSmallInductive =
    invInductive
    and not(irqTxCpl) and not(irqRxCpl) and not(irqTxFifo) and not(irqRxFifo) and not(irqErr)
    and lastTxEv == "none" and lastRxEv == "none"
    and not(lastReject) and not(lastCbResubmit)
    and (life == "inited" implies (not(txReqActive) and not(rxReqActive)))
    and (life == "uninit" implies (txEpoch == 0 and rxEpoch == 0))
    and (txReqCount == 0 implies txEpoch == 0)
    and (rxReqCount == 0 implies rxEpoch == 0)
    and (txReqCount > 0 implies txEpoch.in(Set(1, 2)))
    and (rxReqCount > 0 implies rxEpoch.in(Set(1, 2)))
    and (staleDir == "tx" implies (txEpoch.in(Set(1, 2)) and txReqCount > 0))
    and (staleDir == "rx" implies (rxEpoch.in(Set(1, 2)) and rxReqCount > 0))

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet tf = oneOf(0.to(FIFO_CAP))
    nondet rf = oneOf(0.to(FIFO_CAP))
    nondet ta = oneOf(Set(false, true))
    nondet tc = oneOf(0.to(MAX_REQ))
    nondet tt = oneOf(0.to(MAX_REQ))
    nondet ra = oneOf(Set(false, true))
    nondet rc = oneOf(0.to(MAX_REQ))
    nondet rt = oneOf(0.to(MAX_REQ))
    nondet rep = oneOf(Set(false, true))
    nondet te = oneOf(0.to(2))
    nondet re = oneOf(0.to(2))
    nondet sd = oneOf(Set("none", "tx", "rx"))
    nondet se = oneOf(0.to(2))
    all {
      life' = l,
      inited' = (l != "uninit"),
      txFifo' = tf,
      rxFifo' = rf,
      txReqActive' = ta,
      txReqCount' = tc,
      txTransferred' = tt,
      txBufOwned' = ta,
      rxReqActive' = ra,
      rxReqCount' = rc,
      rxTransferred' = rt,
      rxBufOwned' = ra,
      irqTxCpl' = false,
      irqRxCpl' = false,
      irqTxFifo' = false,
      irqRxFifo' = false,
      irqErr' = false,
      lastTxEv' = "none",
      lastRxEv' = "none",
      rxErrPending' = rep,
      txEpoch' = te,
      rxEpoch' = re,
      staleDir' = sd,
      staleEpoch' = se,
      lastReject' = false,
      lastCbResubmit' = false,
      syncCbHappened' = false,
      bufViolation' = false,
      irqViolation' = false,
      overflowCorrupt' = false,
      countViolation' = false,
      staleViolation' = false,
      stepRefines' = true,
      ((ta or ra) implies l == "enabled"),
      (rep implies ra),
      0 <= tt and tt <= tc,
      0 <= rt and rt <= rc,
      (ta implies (tt < tc and tc > 0 and te.in(Set(1, 2)))),
      (ra implies (rt < rc and rc > 0 and re.in(Set(1, 2)))),
      (tc == 0 implies te == 0),
      (rc == 0 implies re == 0),
      (tc > 0 implies te.in(Set(1, 2))),
      (rc > 0 implies re.in(Set(1, 2))),
      (sd == "none" implies se == 0),
      (sd != "none" implies (se.in(Set(1, 2)) and l == "enabled")),
      (sd == "tx" implies (te.in(Set(1, 2)) and tc > 0)),
      (sd == "rx" implies (re.in(Set(1, 2)) and rc > 0)),
      (l == "uninit" implies (tf == 0 and rf == 0 and tc == 0 and tt == 0 and rc == 0 and rt == 0 and te == 0 and re == 0 and sd == "none" and se == 0)),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited, txFifo' = txFifo, rxFifo' = rxFifo,
    txReqActive' = txReqActive, txReqCount' = txReqCount, txTransferred' = txTransferred, txBufOwned' = txBufOwned,
    rxReqActive' = rxReqActive, rxReqCount' = rxReqCount, rxTransferred' = rxTransferred, rxBufOwned' = rxBufOwned,
    irqTxCpl' = irqTxCpl, irqRxCpl' = irqRxCpl, irqTxFifo' = irqTxFifo, irqRxFifo' = irqRxFifo, irqErr' = irqErr,
    lastTxEv' = lastTxEv, lastRxEv' = lastRxEv, rxErrPending' = rxErrPending,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    overflowCorrupt' = overflowCorrupt, countViolation' = countViolation, staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }
}
