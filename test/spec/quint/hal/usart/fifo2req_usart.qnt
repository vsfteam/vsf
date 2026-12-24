// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_f2r_usart_fixed", "main": "fifo2req_usart", "expect": "pass", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §4.2 / HAL spec"}, {"id": "hal_f2r_usart_live", "main": "fifo2req_usart", "expect": "pass", "temporal": "propF2rTxCompletes", "source": "test/spec/quint/hal/README.md §4.2"}, {"id": "hal_f2r_usart_current_raw", "main": "fifo2req_current_raw", "expect": "violation", "invariants": ["invNoSpuriousIrq"], "source": "test/spec/quint/hal/README.md §4.2"}, {"id": "hal_f2r_usart_mut1_no_disable_rx", "main": "fifo2req_mut1_no_disable_rx_irq", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.4"}, {"id": "hal_f2r_usart_mut2_cancel_rx_keeps_irq", "main": "fifo2req_mut2_cancel_rx_keeps_irq", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.4"}, {"id": "hal_f2r_usart_mut3_no_disable_tx", "main": "fifo2req_mut3_no_disable_tx_irq", "expect": "violation", "invariants": ["invInductive"], "source": "test/spec/quint/hal/README.md §5.4"}, {"id": "hal_f2r_usart_bug_fini_stale", "main": "fifo2req_bug_fini_stale", "expect": "violation", "invariants": ["invInductive"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_bug_irq_disable_active", "main": "fifo2req_bug_irq_disable_active", "expect": "violation", "invariants": ["invInductive"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_live", "main": "fifo2req_usart", "expect": "pass", "temporal": "propF2rRxCompletes", "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_ready_live", "main": "fifo2req_usart", "expect": "pass", "temporal": "propF2rRxReadyCompletes", "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_mut6_drop_last_rx", "main": "fifo2req_mut6_drop_last_rx", "expect": "violation", "temporal": "propF2rRxReadyCompletes", "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_data", "main": "fifo2req_usart_rx_data", "expect": "pass", "invariants": ["invRxDataAll"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_data_ready_live", "main": "fifo2req_usart_rx_data", "expect": "pass", "temporal": "propRxDataReadyCompletes", "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_data_live", "main": "fifo2req_usart_rx_data", "expect": "pass", "temporal": "propRxDataCompletes", "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_mut_rx_swap", "main": "fifo2req_mut_rx_swap", "expect": "violation", "invariants": ["invRxDataAll"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_mut_rx_drop_last", "main": "fifo2req_mut_rx_drop_last", "expect": "violation", "temporal": "propRxDataReadyCompletes", "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_cpl_witness", "main": "fifo2req_usart_rx_data", "expect": "violation", "invariants": ["invNoRxCplDeliveredWitness"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_rx_canceled_witness", "main": "fifo2req_usart_rx_data", "expect": "violation", "invariants": ["invNoRxCanceledWitness"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_mut_rx_drop_cpl", "main": "fifo2req_mut_rx_drop_cpl", "expect": "violation", "invariants": ["invRxDataCbAccounting"], "source": "HAL spec fifo2req_usart"}, {"id": "hal_f2r_usart_mut_rx_drop_cpl_live", "main": "fifo2req_mut_rx_drop_cpl", "expect": "violation", "temporal": "propRxDataReadyCompletes", "source": "HAL spec fifo2req_usart"}]}
module fifo2req_usart_core {
  import usart_abstract_types.* from "./usart_contract"

  const MODE: str
  const MUT_ID: int

  pure val MAX_TOTAL = 4
  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var hwInited: bool
  var hwEnabled: bool
  var txFifo: int
  var rxFifo: int
  var hwIrqRx: bool
  var hwIrqTx: bool

  var userIrqRxCpl: bool
  var userIrqTxCpl: bool
  var userIrqRx: bool
  var userIrqTx: bool
  var rxMax: int
  var rxCnt: int
  var rxActive: bool
  var txMax: int
  var txCnt: int
  var txActive: bool
  var lastEv: str
  var txEpoch: int
  var rxEpoch: int
  var staleDir: str
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool

  var txSubmittedBytes: int
  var txWireSentBytes: int
  var rxWireRecvdBytes: int
  var rxDeliveredBytes: int
  var syncCbInReqTx: bool
  var reenterOverwrite: bool
  var spuriousIrq: bool
  var zeroRxStall: bool
  var staleViolation: bool
  var refineOk: bool

  pure def mkAbs(en: bool, tf: int, rf: int, ta: bool, tc: int, tt: int, ra: bool, rc: int, rt: int): AbsUsartState = {
    enabled: en,
    txFifo: tf,
    rxFifo: rf,
    txReqActive: ta,
    txReqCount: tc,
    txTransferred: tt,
    rxReqActive: ra,
    rxReqCount: rc,
    rxTransferred: rt,
  }

  def absView: AbsUsartState =
    mkAbs(hwEnabled, txFifo, rxFifo, txActive, txMax, txCnt, rxActive, rxMax, rxCnt)

  action init = all {
    hwInited' = false,
    hwEnabled' = false,
    txFifo' = 0,
    rxFifo' = 0,
    hwIrqRx' = false,
    hwIrqTx' = false,
    userIrqRxCpl' = false,
    userIrqTxCpl' = false,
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

  action actInit = {
    val nextAbs = mkAbs(false, 0, 0, false, 0, 0, false, 0, 0)
    all {
      not(hwEnabled),
      hwInited' = true,
      hwEnabled' = false,
      txFifo' = 0, rxFifo' = 0,
      hwIrqRx' = false, hwIrqTx' = false,
      userIrqRxCpl' = false, userIrqTxCpl' = false, userIrqRx' = false, userIrqTx' = false,
      rxMax' = 0, rxCnt' = 0, rxActive' = false,
      txMax' = 0, txCnt' = 0, txActive' = false,
      lastEv' = "none",
      txEpoch' = 0, rxEpoch' = 0, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = 0, txWireSentBytes' = 0,
      rxWireRecvdBytes' = 0, rxDeliveredBytes' = 0,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actEnable = {
    val nextAbs = mkAbs(true, txFifo, rxFifo, false, txMax, txCnt, false, rxMax, rxCnt)
    all {
      hwInited, not(hwEnabled),
      hwInited' = true, hwEnabled' = true,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = false,
      txMax' = txMax, txCnt' = txCnt, txActive' = false,
      lastEv' = lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actDisable = {
    val nextAbs = mkAbs(false, txFifo, rxFifo, false, txMax, txCnt, false, rxMax, rxCnt)
    all {
      hwInited, hwEnabled, not(rxActive), not(txActive),
      hwInited' = true, hwEnabled' = false,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = false,
      txMax' = txMax, txCnt' = txCnt, txActive' = false,
      lastEv' = lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs(false, 0, 0, false, 0, 0, false, 0, 0)
    all {
      hwInited, not(hwEnabled), not(rxActive), not(txActive),
      hwInited' = false, hwEnabled' = false,
      txFifo' = 0, rxFifo' = 0,
      hwIrqRx' = false, hwIrqTx' = false,
      userIrqRxCpl' = if (MUT_ID == 4) userIrqRxCpl else false,
      userIrqTxCpl' = if (MUT_ID == 4) userIrqTxCpl else false,
      userIrqRx' = if (MUT_ID == 4) userIrqRx else false,
      userIrqTx' = if (MUT_ID == 4) userIrqTx else false,
      rxMax' = if (MUT_ID == 4) rxMax else 0,
      rxCnt' = if (MUT_ID == 4) rxCnt else 0,
      rxActive' = false,
      txMax' = if (MUT_ID == 4) txMax else 0,
      txCnt' = if (MUT_ID == 4) txCnt else 0,
      txActive' = false,
      lastEv' = "none",
      txEpoch' = 0, rxEpoch' = 0, staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = 0, txWireSentBytes' = 0,
      rxWireRecvdBytes' = 0, rxDeliveredBytes' = 0,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actIrqDisableRxWhileActive = all {
    hwEnabled, rxActive, not(userIrqRx),
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo,
    hwIrqRx' = if (MUT_ID == 5) false else hwIrqRx,
    hwIrqTx' = hwIrqTx,
    userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
    userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
    rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
    txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
    lastEv' = lastEv,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
    rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
    syncCbInReqTx' = syncCbInReqTx,
    reenterOverwrite' = reenterOverwrite,
    spuriousIrq' = spuriousIrq,
    zeroRxStall' = zeroRxStall,
    staleViolation' = staleViolation,
    refineOk' = refineOk,
  }

  action actIrqEnableCpl = all {
    hwInited,
    if (MODE == "compliant") (not(userIrqRx) and not(userIrqTx)) else true,
    (not(userIrqRxCpl) or not(userIrqTxCpl)),
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo,
    hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqRxCpl' = true,
    userIrqTxCpl' = true,
    userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
    rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
    txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
    lastEv' = lastEv,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
    rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
    syncCbInReqTx' = syncCbInReqTx,
    reenterOverwrite' = reenterOverwrite,
    spuriousIrq' = spuriousIrq,
    zeroRxStall' = zeroRxStall,
    staleViolation' = staleViolation,
    refineOk' = refineOk,
  }

  action actIrqEnableRxFifo = all {
    hwInited,
    not(userIrqRxCpl),
    not(userIrqRx),
    if (MODE == "compliant") not(rxActive) else true,
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo,
    hwIrqRx' = true, hwIrqTx' = hwIrqTx,
    userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
    userIrqRx' = true, userIrqTx' = userIrqTx,
    rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
    txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
    lastEv' = lastEv,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
    rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
    syncCbInReqTx' = syncCbInReqTx,
    reenterOverwrite' = reenterOverwrite,
    spuriousIrq' = spuriousIrq,
    zeroRxStall' = zeroRxStall,
    staleViolation' = staleViolation,
    refineOk' = refineOk,
  }

  action actBusyReject = all {
    hwEnabled,
    (txActive or rxActive),
    MODE == "compliant",
    not(lastReject),
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo,
    hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
    userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
    rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
    txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
    lastEv' = lastEv,
    txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
    lastReject' = true, lastCbResubmit' = false,
    txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
    rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
    syncCbInReqTx' = syncCbInReqTx,
    reenterOverwrite' = reenterOverwrite,
    spuriousIrq' = spuriousIrq,
    zeroRxStall' = zeroRxStall,
    staleViolation' = staleViolation,
    refineOk' = refineOk,
  }

  action actRequestRx = {
    nondet cnt = oneOf(if (MODE == "compliant") Set(1, 2) else Set(0, 1, 2))
    val isReenter = rxActive
    val newEp = nextEp(rxEpoch)
    val fromCb = (lastEv == "rx_cpl")
    val nextAbs = mkAbs(hwEnabled, txFifo, rxFifo, txActive, txMax, txCnt, true, cnt, 0)
    all {
      hwEnabled,
      rxDeliveredBytes + cnt <= MAX_TOTAL,
      if (MODE == "compliant") (not(rxActive) and userIrqRxCpl and not(userIrqRx)) else true,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = true,
      hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = cnt,
      rxCnt' = 0,
      rxActive' = true,
      txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
      lastEv' = "none",
      txEpoch' = txEpoch, rxEpoch' = newEp, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = (reenterOverwrite or isReenter),
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = (zeroRxStall or (cnt == 0)),
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actRequestTx = {
    nondet cnt = oneOf(Set(1, 2))
    val isReenter = txActive
    val free = FIFO_CAP - txFifo
    val canProcess = userIrqTxCpl
    val pushed = if (canProcess) (if (cnt <= free) cnt else free) else 0
    val doneNow = canProcess and (pushed >= cnt)
    val spurTx = not(canProcess) and not(userIrqTx)
    val nextTf = txFifo + pushed
    val nextActive = not(doneNow)
    val nextHwTxIrq = if (pushed < cnt) true else hwIrqTx
    val newEp = nextEp(txEpoch)
    val fromCb = (lastEv == "tx_cpl")
    val nextAbs = mkAbs(hwEnabled, nextTf, rxFifo, nextActive, cnt, pushed, rxActive, rxMax, rxCnt)
    all {
      hwEnabled,
      txSubmittedBytes + cnt <= MAX_TOTAL,
      if (MODE == "compliant") (not(txActive) and userIrqTxCpl and not(userIrqTx)) else true,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx,
      hwIrqTx' = nextHwTxIrq,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
      txMax' = cnt,
      txCnt' = pushed,
      txActive' = nextActive,
      lastEv' = if (doneNow) "tx_cpl" else if (spurTx) "spurious_tx" else "none",
      txEpoch' = newEp, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      txSubmittedBytes' = txSubmittedBytes + pushed,
      txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = (syncCbInReqTx or doneNow),
      reenterOverwrite' = (reenterOverwrite or isReenter),
      spuriousIrq' = (spuriousIrq or spurTx),
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actCancelRx = {
    nondet leaveStale = oneOf(Set(false, true))
    val nextAbs = mkAbs(hwEnabled, txFifo, rxFifo, txActive, txMax, txCnt, false, rxMax, rxCnt)
    all {
      hwEnabled, rxActive,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (MUT_ID == 2) hwIrqRx else false,
      hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = false,
      txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
      lastEv' = "none",
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = if (leaveStale) "rx" else staleDir,
      staleEpoch' = if (leaveStale) rxEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actCancelTx = {
    nondet leaveStale = oneOf(Set(false, true))
    val nextAbs = mkAbs(hwEnabled, txFifo, rxFifo, false, txMax, txCnt, rxActive, rxMax, rxCnt)
    all {
      hwEnabled, txActive,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = false,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
      txMax' = txMax, txCnt' = txCnt, txActive' = false,
      lastEv' = "none",
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = if (leaveStale) "tx" else staleDir,
      staleEpoch' = if (leaveStale) txEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actWireTxDrain = {
    val nextTf = txFifo - 1
    val nextAbs = mkAbs(hwEnabled, nextTf, rxFifo, txActive, txMax, txCnt, rxActive, rxMax, rxCnt)
    all {
      hwEnabled, txFifo > 0,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
      txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
      lastEv' = lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes,
      txWireSentBytes' = txWireSentBytes + 1,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actWireRxArrive = {
    val nextRf = rxFifo + 1
    val nextAbs = mkAbs(hwEnabled, txFifo, nextRf, txActive, txMax, txCnt, rxActive, rxMax, rxCnt)
    all {
      hwEnabled,
      rxFifo < FIFO_CAP,
      rxWireRecvdBytes < MAX_TOTAL,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = nextRf,
      hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
      txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
      lastEv' = lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes + 1,
      rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actIsrRx = {
    val hasCplMask = userIrqRxCpl
    val rem = if (rxMax > rxCnt) rxMax - rxCnt else 0
    val effRem = if (MUT_ID == 6 and rxActive and rem > 0) rem - 1 else rem
    val taken = if (hasCplMask) (if (rxFifo <= effRem) rxFifo else effRem) else 0
    val newCnt = rxCnt + taken
    val done = hasCplMask and (newCnt >= rxMax)
    val spurRx = not(hasCplMask) and not(userIrqRx)
    val spurRxCpl = done and not(rxActive)
    val nextRf = rxFifo - taken
    val nextActive = if (done) false else rxActive
    val nextHwRx = if (done and MUT_ID != 1) false else hwIrqRx
    val nextAbs = mkAbs(hwEnabled, txFifo, nextRf, txActive, txMax, txCnt, nextActive, rxMax, newCnt)
    all {
      hwEnabled, hwIrqRx, rxFifo > 0,
      not(MUT_ID == 6 and rxActive and rem <= 1),
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = nextRf,
      hwIrqRx' = nextHwRx, hwIrqTx' = hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = newCnt, rxActive' = nextActive,
      txMax' = txMax, txCnt' = txCnt, txActive' = txActive,
      lastEv' = if (spurRxCpl) "spurious_rx_cpl" else if (done) "rx_cpl" else if (spurRx) "spurious_rx" else lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes,
      rxDeliveredBytes' = rxDeliveredBytes + taken,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = (spuriousIrq or spurRx or spurRxCpl),
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actIsrTx = {
    val hasCplMask = userIrqTxCpl
    val free = FIFO_CAP - txFifo
    val rem = if (txMax > txCnt) txMax - txCnt else 0
    val pushed = if (hasCplMask) (if (free <= rem) free else rem) else 0
    val newCnt = txCnt + pushed
    val done = hasCplMask and (newCnt >= txMax)
    val spurTx = not(hasCplMask) and not(userIrqTx)
    val nextTf = txFifo + pushed
    val nextActive = if (done) false else txActive
    val nextHwTx = if (done and MUT_ID != 3) false else hwIrqTx
    val nextAbs = mkAbs(hwEnabled, nextTf, rxFifo, nextActive, txMax, newCnt, rxActive, rxMax, rxCnt)
    all {
      hwEnabled, hwIrqTx, txFifo < FIFO_CAP,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = nextHwTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = rxActive,
      txMax' = txMax, txCnt' = newCnt, txActive' = nextActive,
      lastEv' = if (done) "tx_cpl" else if (spurTx) "spurious_tx" else lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch, staleDir' = staleDir, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes + pushed,
      txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = (spuriousIrq or spurTx),
      zeroRxStall' = zeroRxStall,
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action actLateIrq = {
    val hitTx = (staleDir == "tx" and txActive and txEpoch != staleEpoch)
    val hitRx = (staleDir == "rx" and rxActive and rxEpoch != staleEpoch)
    val viol = (MODE == "current_raw") and (hitTx or hitRx)
    val killTx = viol and hitTx
    val killRx = viol and hitRx
    val nextAbs = mkAbs(hwEnabled, txFifo, rxFifo, txActive and not(killTx), txMax, txCnt, rxActive and not(killRx), rxMax, rxCnt)
    all {
      hwEnabled,
      staleDir != "none",
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (killRx) false else hwIrqRx,
      hwIrqTx' = if (killTx) false else hwIrqTx,
      userIrqRxCpl' = userIrqRxCpl, userIrqTxCpl' = userIrqTxCpl,
      userIrqRx' = userIrqRx, userIrqTx' = userIrqTx,
      rxMax' = rxMax, rxCnt' = rxCnt, rxActive' = (rxActive and not(killRx)),
      txMax' = txMax, txCnt' = txCnt, txActive' = (txActive and not(killTx)),
      lastEv' = lastEv,
      txEpoch' = txEpoch, rxEpoch' = rxEpoch,
      staleDir' = "none", staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      txSubmittedBytes' = txSubmittedBytes, txWireSentBytes' = txWireSentBytes,
      rxWireRecvdBytes' = rxWireRecvdBytes, rxDeliveredBytes' = rxDeliveredBytes,
      syncCbInReqTx' = syncCbInReqTx,
      reenterOverwrite' = reenterOverwrite,
      spuriousIrq' = spuriousIrq,
      zeroRxStall' = zeroRxStall,
      staleViolation' = (staleViolation or viol),
      refineOk' = (refineOk and absUsartStepValid(absView, nextAbs)),
    }
  }

  action step = any {
    actInit, actEnable, actDisable, actFini,
    actIrqEnableCpl, actIrqEnableRxFifo, actIrqDisableRxWhileActive,
    actBusyReject, actRequestRx, actRequestTx, actCancelRx, actCancelTx,
    actWireTxDrain, actWireRxArrive, actIsrRx, actIsrTx, actLateIrq,
  }

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    hwInited.in(Set(false, true))
    and hwEnabled.in(Set(false, true))
    and txFifo.in(0.to(FIFO_CAP))
    and rxFifo.in(0.to(FIFO_CAP))
    and hwIrqRx.in(Set(false, true))
    and hwIrqTx.in(Set(false, true))
    and userIrqRxCpl.in(Set(false, true))
    and userIrqTxCpl.in(Set(false, true))
    and userIrqRx.in(Set(false, true))
    and userIrqTx.in(Set(false, true))
    and rxMax.in(0.to(MAX_REQ))
    and rxCnt.in(0.to(MAX_REQ))
    and rxActive.in(Set(false, true))
    and txMax.in(0.to(MAX_REQ))
    and txCnt.in(0.to(MAX_REQ))
    and txActive.in(Set(false, true))
    and lastEv.in(Set("none", "rx_cpl", "tx_cpl", "spurious_rx", "spurious_tx", "spurious_rx_cpl"))
    and txEpoch.in(0.to(2))
    and rxEpoch.in(0.to(2))
    and staleDir.in(Set("none", "tx", "rx"))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and txSubmittedBytes.in(0.to(MAX_TOTAL))
    and txWireSentBytes.in(0.to(MAX_TOTAL))
    and rxWireRecvdBytes.in(0.to(MAX_TOTAL))
    and rxDeliveredBytes.in(0.to(MAX_TOTAL))
    and syncCbInReqTx.in(Set(false, true))
    and reenterOverwrite.in(Set(false, true))
    and spuriousIrq.in(Set(false, true))
    and zeroRxStall.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and refineOk.in(Set(false, true))

  // [F2R-1][U1] TX/RX 字节守恒
  invariant invConservation =
    txSubmittedBytes == txFifo + txWireSentBytes
    and rxWireRecvdBytes == rxFifo + rxDeliveredBytes

  // [F2R-2][U1][U4a][U9] 完成后硬件 FIFO 中断已关闭且计数精确匹配
  invariant invIrqAndCountClean =
    (not(rxActive) and not(userIrqRx) implies not(hwIrqRx))
    and (not(txActive) and not(userIrqTx) implies not(hwIrqTx))
    and (lastEv == "tx_cpl" implies (not(txActive) and txCnt == txMax))
    and (lastEv == "rx_cpl" implies (not(rxActive) and rxCnt == rxMax))

  // [F2R-3][U5] 不向用户交付未使能的伪 RX/TX/RX_CPL 中断
  invariant invNoSpuriousIrq =
    not(spuriousIrq)

  // [F2R-4][U3] 不发生重入 request 覆盖在途请求
  invariant invNoReenterOverwrite =
    not(reenterOverwrite)

  // [F2R-5][U6] request_tx 不在返回前同步触发 TX_CPL 回调
  invariant invNoSyncCallback =
    not(syncCbInReqTx)

  // [F2R-6][U10] request_rx 不接受 count==0 导致永久挂起
  invariant invNoZeroRxStall =
    not(zeroRxStall)

  // [EPOCH] 迟到的旧请求硬件 FIFO 中断不会终结之后提交的新请求
  invariant invNoStaleTermination =
    not(staleViolation)

  // [F2R-REFINE] 精化到 usart_abstract_types 契约
  invariant invRefinesUsart =
    absUsartValid(absView) and refineOk

  // [STRUCT] 归纳闭合辅助不变式
  invariant invStructural =
    (hwEnabled implies hwInited)
    and (not(hwEnabled) implies (not(txActive) and not(rxActive)))
    and (not(hwInited) implies (
      txFifo == 0 and rxFifo == 0 and not(hwIrqRx) and not(hwIrqTx)
      and not(userIrqRxCpl) and not(userIrqTxCpl) and not(userIrqRx) and not(userIrqTx)
      and rxMax == 0 and rxCnt == 0 and txMax == 0 and txCnt == 0
      and lastEv == "none" and txSubmittedBytes == 0 and txWireSentBytes == 0
      and rxWireRecvdBytes == 0 and rxDeliveredBytes == 0
      and txEpoch == 0 and rxEpoch == 0 and staleDir == "none" and staleEpoch == 0
    ))
    and not(userIrqTx)
    and (userIrqRx implies (not(userIrqRxCpl) and not(rxActive) and hwIrqRx))
    and (rxActive implies (rxCnt < rxMax and rxMax > 0 and userIrqRxCpl and hwIrqRx and rxEpoch.in(Set(1, 2)) and rxDeliveredBytes + (rxMax - rxCnt) <= MAX_TOTAL))
    and (txActive implies (txCnt < txMax and txMax > 0 and userIrqTxCpl and hwIrqTx and txEpoch.in(Set(1, 2)) and txSubmittedBytes + (txMax - txCnt) <= MAX_TOTAL))
    and 0 <= rxCnt and rxCnt <= rxMax
    and 0 <= txCnt and txCnt <= txMax
    and (staleDir == "none" implies staleEpoch == 0)
    and (staleDir != "none" implies staleEpoch.in(Set(1, 2)))

  // [F2R-COMPLIANT] 合规调用前提下成立的核心精化性质
  invariant invCompliantRefinement =
    invTypeOk
    and invConservation
    and invIrqAndCountClean
    and invNoSpuriousIrq
    and invNoReenterOverwrite
    and invNoZeroRxStall
    and invNoStaleTermination
    and invRefinesUsart

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk and invCompliantRefinement and invStructural

  // [WIT-F2R-1] 见证：TX 正常完成可达
  invariant noWitF2rTxCpl = not(lastEv == "tx_cpl")
  // [WIT-F2R-2] 见证：RX 正常完成可达
  invariant noWitF2rRxCpl = not(lastEv == "rx_cpl")
  // [WIT-F2R-3] 见证：取消请求并留存迟到事件可达
  invariant noWitF2rCancel = not(staleDir != "none")
  // [WIT-F2R-4] 见证：忙时拒绝重入可达
  invariant noWitF2rBusyReject = not(lastReject)
  // [WIT-F2R-5] 见证：回调内再次提交请求可达
  invariant noWitF2rCbResubmit = not(lastCbResubmit)

  // [LIVENESS-F2R] 弱公平下：合规调用时每个 request_tx 在线路排出后必完成
  temporal propF2rTxCompletes =
    weakFair(actWireTxDrain, (txFifo))
    and weakFair(actIsrTx, (txFifo, txActive, txCnt, hwIrqTx))
    implies always(txActive implies eventually(not(txActive)))

  temporal propF2rRxCompletes =
    weakFair(actWireRxArrive, (rxFifo, rxWireRecvdBytes))
    and weakFair(actIsrRx, (rxFifo, rxActive, rxCnt, hwIrqRx, rxDeliveredBytes))
    implies always(rxActive implies eventually(not(rxActive)))

  temporal propF2rRxReadyCompletes =
    weakFair(actIsrRx, (rxFifo, rxActive, rxCnt, hwIrqRx, rxDeliveredBytes))
    implies always(
      (rxActive and hwEnabled and hwIrqRx and userIrqRxCpl and rxFifo >= rxMax - rxCnt)
      implies eventually(not(rxActive))
    )
}

module fifo2req_usart {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 0).*
}

module fifo2req_current_raw {
  import fifo2req_usart_core(MODE = "current_raw", MUT_ID = 0).*
}

module fifo2req_mut1_no_disable_rx_irq {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 1).*
}

module fifo2req_mut2_cancel_rx_keeps_irq {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 2).*
}

module fifo2req_mut3_no_disable_tx_irq {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 3).*
}

module fifo2req_bug_fini_stale {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 4).*
}

module fifo2req_bug_irq_disable_active {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 5).*
}

module fifo2req_mut6_drop_last_rx {
  import fifo2req_usart_core(MODE = "compliant", MUT_ID = 6).*
}

module fifo2req_usart_rx_data_core {
  const MUT_ID: int

  pure val RX_FIFO_CAP = 2
  pure val RX_MAX_REQ = 2
  pure val RX_MAX_TOTAL = 4
  pure val RX_MAX_REQS = 4
  pure val REQ_IDS = 1.to(RX_MAX_REQS)

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var hwEnabled: bool
  var hwIrqRx: bool
  var userIrqRxCpl: bool
  var hasHandler: bool
  var rxFifoQ: List[int]
  var rxBuf: List[int]
  var rxMax: int
  var rxCnt: int
  var rxActive: bool
  var rxEpoch: int
  var rxBufEpoch: int
  var rxReqBase: int
  var rxWireCount: int
  var rxDeliveredCount: int
  var rxReqSeq: int
  var reqState: int -> str
  var reqNeedCb: int -> bool
  var reqCbCount: int -> int
  var lastEv: str

  action init = {
    nondet irqCpl = oneOf(Bool)
    nondet handler = oneOf(Bool)
    all {
      hwEnabled' = true,
      hwIrqRx' = false,
      userIrqRxCpl' = irqCpl,
      hasHandler' = handler,
      rxFifoQ' = [],
      rxBuf' = [],
      rxMax' = 0,
      rxCnt' = 0,
      rxActive' = false,
      rxEpoch' = 0,
      rxBufEpoch' = 0,
      rxReqBase' = 0,
      rxWireCount' = 0,
      rxDeliveredCount' = 0,
      rxReqSeq' = 0,
      reqState' = REQ_IDS.mapBy(_ => "none"),
      reqNeedCb' = REQ_IDS.mapBy(_ => false),
      reqCbCount' = REQ_IDS.mapBy(_ => 0),
      lastEv' = "none",
    }
  }

  action actRequestRx = {
    nondet cnt = oneOf(Set(1, 2))
    val newEp = nextEp(rxEpoch)
    val nextReq = rxReqSeq + 1
    all {
      hwEnabled,
      not(rxActive),
      rxReqSeq < RX_MAX_REQS,
      rxDeliveredCount + cnt <= RX_MAX_TOTAL,
      hwEnabled' = hwEnabled,
      hwIrqRx' = true,
      userIrqRxCpl' = userIrqRxCpl,
      hasHandler' = hasHandler,
      rxFifoQ' = rxFifoQ,
      rxBuf' = [],
      rxMax' = cnt,
      rxCnt' = 0,
      rxActive' = true,
      rxEpoch' = newEp,
      rxBufEpoch' = newEp,
      rxReqBase' = rxDeliveredCount,
      rxWireCount' = rxWireCount,
      rxDeliveredCount' = rxDeliveredCount,
      rxReqSeq' = nextReq,
      reqState' = reqState.set(nextReq, "active"),
      reqNeedCb' = reqNeedCb,
      reqCbCount' = reqCbCount,
      lastEv' = "none",
    }
  }

  action actCancelRx = all {
    hwEnabled,
    rxActive,
    hwEnabled' = hwEnabled,
    hwIrqRx' = false,
    userIrqRxCpl' = userIrqRxCpl,
    hasHandler' = hasHandler,
    rxFifoQ' = rxFifoQ,
    rxBuf' = rxBuf,
    rxMax' = rxMax,
    rxCnt' = rxCnt,
    rxActive' = false,
    rxEpoch' = rxEpoch,
    rxBufEpoch' = rxBufEpoch,
    rxReqBase' = rxReqBase,
    rxWireCount' = rxWireCount,
    rxDeliveredCount' = rxDeliveredCount,
    rxReqSeq' = rxReqSeq,
    reqState' = reqState.set(rxReqSeq, "canceled"),
    reqNeedCb' = reqNeedCb,
    reqCbCount' = reqCbCount,
    lastEv' = "none",
  }

  action actWireRxArrive = {
    val nextByte = rxWireCount + 1
    all {
      hwEnabled,
      rxFifoQ.length() < RX_FIFO_CAP,
      rxWireCount < RX_MAX_TOTAL,
      hwEnabled' = hwEnabled,
      hwIrqRx' = hwIrqRx,
      userIrqRxCpl' = userIrqRxCpl,
      hasHandler' = hasHandler,
      rxFifoQ' = rxFifoQ.append(nextByte),
      rxBuf' = rxBuf,
      rxMax' = rxMax,
      rxCnt' = rxCnt,
      rxActive' = rxActive,
      rxEpoch' = rxEpoch,
      rxBufEpoch' = rxBufEpoch,
      rxReqBase' = rxReqBase,
      rxWireCount' = nextByte,
      rxDeliveredCount' = rxDeliveredCount,
      rxReqSeq' = rxReqSeq,
      reqState' = reqState,
      reqNeedCb' = reqNeedCb,
      reqCbCount' = reqCbCount,
      lastEv' = lastEv,
    }
  }

  action actIsrRx = {
    val rem = if (rxMax > rxCnt) rxMax - rxCnt else 0
    val effRem = if (MUT_ID == 2 and rem > 0) rem - 1 else rem
    val taken = if (rxFifoQ.length() <= effRem) rxFifoQ.length() else effRem
    val chunk = rxFifoQ.slice(0, taken)
    val rest = rxFifoQ.slice(taken, rxFifoQ.length())
    val rawBuf = rxBuf.concat(chunk)
    val nextBuf = if (MUT_ID == 1 and rawBuf.length() == 2) [rawBuf[1], rawBuf[0]] else rawBuf
    val newCnt = rxCnt + taken
    val done = newCnt >= rxMax
    val needCb = userIrqRxCpl and hasHandler
    val emitCpl = done and needCb and MUT_ID != 3
    all {
      hwEnabled,
      hwIrqRx,
      rxActive,
      rxFifoQ.length() > 0,
      taken > 0,
      hwEnabled' = hwEnabled,
      hwIrqRx' = not(done),
      userIrqRxCpl' = userIrqRxCpl,
      hasHandler' = hasHandler,
      rxFifoQ' = rest,
      rxBuf' = nextBuf,
      rxMax' = rxMax,
      rxCnt' = newCnt,
      rxActive' = not(done),
      rxEpoch' = rxEpoch,
      rxBufEpoch' = rxBufEpoch,
      rxReqBase' = rxReqBase,
      rxWireCount' = rxWireCount,
      rxDeliveredCount' = rxDeliveredCount + taken,
      rxReqSeq' = rxReqSeq,
      reqState' = if (done) reqState.set(rxReqSeq, "completed") else reqState,
      reqNeedCb' = if (done) reqNeedCb.set(rxReqSeq, needCb) else reqNeedCb,
      reqCbCount' = if (emitCpl) reqCbCount.set(rxReqSeq, reqCbCount.get(rxReqSeq) + 1) else reqCbCount,
      lastEv' = if (emitCpl) "rx_cpl" else lastEv,
    }
  }

  action step = any {
    actRequestRx,
    actCancelRx,
    actWireRxArrive,
    actIsrRx,
  }

  invariant invRxDataTypeOk =
    hwEnabled.in(Set(false, true))
    and hwIrqRx.in(Set(false, true))
    and userIrqRxCpl.in(Set(false, true))
    and hasHandler.in(Set(false, true))
    and rxMax.in(0.to(RX_MAX_REQ))
    and rxCnt.in(0.to(RX_MAX_REQ))
    and rxActive.in(Set(false, true))
    and rxEpoch.in(0.to(2))
    and rxBufEpoch.in(0.to(2))
    and rxReqBase.in(0.to(RX_MAX_TOTAL))
    and rxWireCount.in(0.to(RX_MAX_TOTAL))
    and rxDeliveredCount.in(0.to(RX_MAX_TOTAL))
    and rxReqSeq.in(0.to(RX_MAX_REQS))
    and lastEv.in(Set("none", "rx_cpl"))
    and rxFifoQ.length() <= RX_FIFO_CAP
    and rxBuf.length() <= RX_MAX_REQ

  invariant invRxDataConservation =
    rxWireCount == rxFifoQ.length() + rxDeliveredCount
    and rxDeliveredCount == rxReqBase + rxCnt
    and 0 <= rxCnt and rxCnt <= rxMax
    and rxBuf.length() == rxCnt

  invariant invRxDataIrqClean =
    rxActive == hwIrqRx
    and (lastEv == "rx_cpl" implies (not(rxActive) and rxCnt == rxMax and rxMax > 0 and userIrqRxCpl and hasHandler))
    and (rxActive implies (rxCnt < rxMax and rxMax > 0 and rxDeliveredCount + (rxMax - rxCnt) <= RX_MAX_TOTAL))

  invariant invRxDataBufOrder =
    rxBufEpoch == rxEpoch
    and rxFifoQ.indices().forall(i => rxFifoQ[i] == rxDeliveredCount + i + 1)
    and rxBuf.indices().forall(i => rxBuf[i] == rxReqBase + i + 1)

  invariant invRxDataCbAccounting =
    rxReqSeq.in(0.to(RX_MAX_REQS))
    and (rxActive implies (rxReqSeq > 0 and reqState.get(rxReqSeq) == "active"))
    and REQ_IDS.forall(r => all {
      reqState.get(r).in(Set("none", "active", "completed", "canceled")),
      reqCbCount.get(r).in(0.to(1)),
      (r > rxReqSeq) implies (reqState.get(r) == "none" and reqCbCount.get(r) == 0 and not(reqNeedCb.get(r))),
      (reqState.get(r) == "active") implies (rxActive and r == rxReqSeq and reqCbCount.get(r) == 0),
      (reqState.get(r) == "canceled") implies (reqCbCount.get(r) == 0),
      (reqState.get(r) == "completed") implies (reqCbCount.get(r) == (if (reqNeedCb.get(r)) 1 else 0)),
      (r <= rxReqSeq and (not(rxActive) or r < rxReqSeq)) implies
        (reqState.get(r) == "completed" or reqState.get(r) == "canceled"),
    })

  invariant invRxDataAll =
    invRxDataTypeOk
    and invRxDataConservation
    and invRxDataIrqClean
    and invRxDataBufOrder
    and invRxDataCbAccounting

  val invNoRxCplDeliveredWitness =
    not(REQ_IDS.exists(r => reqState.get(r) == "completed" and reqNeedCb.get(r) and reqCbCount.get(r) == 1))

  val invNoRxCanceledWitness =
    not(REQ_IDS.exists(r => reqState.get(r) == "canceled"))

  val rxDataVars = (rxFifoQ, rxActive, rxCnt, hwIrqRx, rxDeliveredCount, rxBuf, lastEv, reqState, reqNeedCb, reqCbCount)

  temporal propRxDataReadyCompletes =
    weakFair(actIsrRx, rxDataVars)
    implies always(
      REQ_IDS.forall(r =>
        (reqState.get(r) == "active" and hwEnabled and hwIrqRx and rxFifoQ.length() >= rxMax - rxCnt)
        implies eventually(
          (reqState.get(r) == "completed" and (reqNeedCb.get(r) implies reqCbCount.get(r) == 1))
          or reqState.get(r) == "canceled"
        )
      )
    )

  temporal propRxDataCompletes =
    weakFair(actWireRxArrive, (rxFifoQ, rxWireCount))
    and weakFair(actIsrRx, rxDataVars)
    implies always(
      REQ_IDS.forall(r =>
        (reqState.get(r) == "active")
        implies eventually(
          (reqState.get(r) == "completed" and (reqNeedCb.get(r) implies reqCbCount.get(r) == 1))
          or reqState.get(r) == "canceled"
        )
      )
    )
}

module fifo2req_usart_rx_data {
  import fifo2req_usart_rx_data_core(MUT_ID = 0).*
}

module fifo2req_mut_rx_swap {
  import fifo2req_usart_rx_data_core(MUT_ID = 1).*
}

module fifo2req_mut_rx_drop_last {
  import fifo2req_usart_rx_data_core(MUT_ID = 2).*
}

module fifo2req_mut_rx_drop_cpl {
  import fifo2req_usart_rx_data_core(MUT_ID = 3).*
}
