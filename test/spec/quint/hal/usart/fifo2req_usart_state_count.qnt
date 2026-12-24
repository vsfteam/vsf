// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_f2r_usart_state_count_reach", "main": "fifo2req_usart_state_count", "expect": "pass", "init": "initSmall", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "test/spec/quint/hal/README.md §5.4"}, {"id": "hal_f2r_usart_state_count_inv", "main": "fifo2req_usart_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "test/spec/quint/hal/README.md §5.4"}]}
module fifo2req_usart_state_count {
  import usart_abstract_types.* from "./usart_contract"
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 0).* from "./fifo2req_usart"

  // [COUNT-PROBE] 小界子模型：固定已初始化并使能 CPL 中断、无迟到/观测位，比较可达态与不变式态
  action initSmall = all {
    hwInited' = true,
    hwEnabled' = true,
    txFifo' = 0,
    rxFifo' = 0,
    hwIrqRx' = false,
    hwIrqTx' = false,
    userIrqRxCpl' = true,
    userIrqTxCpl' = true,
    userIrqRx' = false,
    userIrqTx' = false,
    rxMax' = 0,
    rxCnt' = 0,
    rxActive' = false,
    txMax' = 0,
    txCnt' = 0,
    txActive' = false,
    lastEv' = "none",
    txEpoch' = 0,
    rxEpoch' = 0,
    staleDir' = "none",
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    txSubmittedBytes' = 0,
    txWireSentBytes' = 0,
    rxWireRecvdBytes' = 0,
    rxDeliveredBytes' = 0,
    syncCbInReqTx' = false,
    reenterOverwrite' = false,
    spuriousIrq' = false,
    zeroRxStall' = false,
    staleViolation' = false,
    refineOk' = true,
  }

  action stepSmall = any {
    actRequestRx,
    actRequestTx,
    actWireTxDrain,
    actWireRxArrive,
    actIsrRx,
    actIsrTx,
  }

  // [COUNT-INV] 小界子模型精确归纳不变式
  invariant invSmallInductive =
    invInductive
    and hwInited and hwEnabled and userIrqRxCpl and userIrqTxCpl
    and not(userIrqRx) and not(userIrqTx)
    and staleDir == "none" and staleEpoch == 0
    and not(lastReject)
    and lastEv.in(Set("none", "rx_cpl", "tx_cpl"))
    and (rxMax == 0 implies (rxEpoch == 0 and not(rxActive)))
    and (rxMax > 0 implies rxEpoch.in(Set(1, 2)))
    and (txMax == 0 implies (txEpoch == 0 and not(txActive)))
    and (txMax > 0 implies txEpoch.in(Set(1, 2)))
    and (rxMax > 0 implies rxDeliveredBytes >= rxCnt)
    and (txMax > 0 implies txSubmittedBytes >= txCnt)
    and (txMax == 0 implies txSubmittedBytes == 0)
    and (rxMax == 0 implies rxDeliveredBytes == 0)

  action initAllInv = {
    nondet tf = oneOf(0.to(FIFO_CAP))
    nondet rf = oneOf(0.to(FIFO_CAP))
    nondet rmax = oneOf(0.to(MAX_REQ))
    nondet rcnt = oneOf(0.to(MAX_REQ))
    nondet ract = oneOf(Set(false, true))
    nondet tmax = oneOf(0.to(MAX_REQ))
    nondet tcnt = oneOf(0.to(MAX_REQ))
    nondet tact = oneOf(Set(false, true))
    nondet lev = oneOf(Set("none", "rx_cpl", "tx_cpl"))
    nondet te = oneOf(0.to(2))
    nondet re = oneOf(0.to(2))
    nondet lcr = oneOf(Set(false, true))
    nondet tsub = oneOf(0.to(MAX_TOTAL))
    nondet tw = oneOf(0.to(MAX_TOTAL))
    nondet rw = oneOf(0.to(MAX_TOTAL))
    nondet rdel = oneOf(0.to(MAX_TOTAL))
    nondet scb = oneOf(Set(false, true))
    all {
      hwInited' = true, hwEnabled' = true,
      txFifo' = tf, rxFifo' = rf,
      hwIrqRx' = ract, hwIrqTx' = tact,
      userIrqRxCpl' = true, userIrqTxCpl' = true,
      userIrqRx' = false, userIrqTx' = false,
      rxMax' = rmax, rxCnt' = rcnt, rxActive' = ract,
      txMax' = tmax, txCnt' = tcnt, txActive' = tact,
      lastEv' = lev,
      txEpoch' = te, rxEpoch' = re,
      staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = lcr,
      txSubmittedBytes' = tsub, txWireSentBytes' = tw,
      rxWireRecvdBytes' = rw, rxDeliveredBytes' = rdel,
      syncCbInReqTx' = scb,
      reenterOverwrite' = false, spuriousIrq' = false, zeroRxStall' = false, staleViolation' = false, refineOk' = true,
      tsub == tf + tw,
      rw == rf + rdel,
      0 <= rcnt and rcnt <= rmax,
      0 <= tcnt and tcnt <= tmax,
      (ract implies (rcnt < rmax and rmax > 0 and re.in(Set(1, 2)) and rdel + (rmax - rcnt) <= MAX_TOTAL)),
      (tact implies (tcnt < tmax and tmax > 0 and te.in(Set(1, 2)) and tsub + (tmax - tcnt) <= MAX_TOTAL)),
      (rmax == 0 implies (re == 0 and not(ract) and rdel == 0)),
      (rmax > 0 implies (re.in(Set(1, 2)) and rdel >= rcnt)),
      (tmax == 0 implies (te == 0 and not(tact) and tsub == 0)),
      (tmax > 0 implies (te.in(Set(1, 2)) and tsub >= tcnt)),
      (lev == "tx_cpl" implies (not(tact) and tcnt == tmax and tmax > 0)),
      (lev == "rx_cpl" implies (not(ract) and rcnt == rmax and rmax > 0)),
    }
  }

  action stepNoop = all {
    hwInited' = hwInited, hwEnabled' = hwEnabled, txFifo' = txFifo, rxFifo' = rxFifo,
    hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
    userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
    rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
    txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
    lastEv' = lastEv, txEpoch' = txEpoch, rxEpoch' = rxEpoch,
    staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
    rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
    syncCbInReqTx' = syncCbInReqTx, reenterOverwrite' = reenterOverwrite,
    spuriousIrq' = spuriousIrq, zeroRxStall' = zeroRxStall, staleViolation' = staleViolation,
    refineOk' = refineOk,
  }
}
