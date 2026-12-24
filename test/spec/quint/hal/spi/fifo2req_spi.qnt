// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_f2r_spi_fixed", "main": "fifo2req_spi", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 1 / HAL spec"}, {"id": "hal_f2r_spi_live", "main": "fifo2req_spi", "expect": "pass", "temporal": "propF2rSpiFinishes", "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_current", "main": "fifo2req_spi_current", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_mut1_no_disable_rx", "main": "fifo2req_spi_mut1_no_disable_rx", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_mut2_cancel_keeps_rx", "main": "fifo2req_spi_mut2_cancel_keeps_rx", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_mut3_no_disable_tx", "main": "fifo2req_spi_mut3_no_disable_tx", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_mut4_zero_count_on_cpl", "main": "fifo2req_spi_mut4_zero_count_on_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_bug_fini_stale", "main": "fifo2req_spi_bug_fini_stale", "expect": "violation", "invariants": ["invInductive"], "source": "HAL spec fifo2req_spi"}, {"id": "hal_f2r_spi_bug_non_cpl_masked", "main": "fifo2req_spi_bug_non_cpl_masked", "expect": "violation", "invariants": ["invInductive"], "source": "HAL spec fifo2req_spi"}]}
module fifo2req_spi_core {
  import spi_abstract_bus_types.* from "./spi_abstract_bus"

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

  var userIrqCpl: bool
  var userIrqTxCpl: bool
  var userIrqFifo: bool
  var inCnt: int
  var inOff: int
  var outCnt: int
  var outOff: int
  var reqActive: bool
  var reportedTx: int
  var reportedRx: int
  var lastEv: str
  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int
  var lastReject: bool
  var lastCbResubmit: bool

  var totalPushed: int
  var totalShifted: int
  var totalPopped: int
  var dupTxCpl: bool
  var countZeroOnCpl: bool
  var cancelStuckCnt: bool
  var spuriousIrq: bool
  var staleViolation: bool
  var refineOk: bool

  pure def mkAbs(en: bool, act: bool, cnt: int, tr: int, tf: int, rf: int): AbsSpiState = {
    enabled: en,
    csActive: act,
    reqActive: act,
    reqCount: cnt,
    transferred: tr,
    txFifo: tf,
    rxFifo: rf,
  }

  def absView: AbsSpiState =
    mkAbs(hwEnabled, reqActive, inCnt, inOff, txFifo, rxFifo)

  action init = all {
    hwInited' = false, hwEnabled' = false,
    txFifo' = 0, rxFifo' = 0, hwIrqRx' = false, hwIrqTx' = false,
    userIrqCpl' = false, userIrqTxCpl' = false, userIrqFifo' = false,
    inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0, reqActive' = false,
    reportedTx' = 0, reportedRx' = 0, lastEv' = "none",
    reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbResubmit' = false,
    totalPushed' = 0, totalShifted' = 0, totalPopped' = 0,
    dupTxCpl' = false, countZeroOnCpl' = false, cancelStuckCnt' = false,
    spuriousIrq' = false, staleViolation' = false, refineOk' = true,
  }

  action actInit = {
    val nextAbs = mkAbs(false, false, 0, 0, 0, 0)
    all {
      not(hwEnabled),
      hwInited' = true, hwEnabled' = false,
      txFifo' = 0, rxFifo' = 0, hwIrqRx' = false, hwIrqTx' = false,
      userIrqCpl' = false, userIrqTxCpl' = false, userIrqFifo' = false,
      inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0, reqActive' = false,
      reportedTx' = 0, reportedRx' = 0, lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = 0, totalShifted' = 0, totalPopped' = 0,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actEnable = {
    val nextAbs = mkAbs(true, false, inCnt, inOff, txFifo, rxFifo)
    all {
      hwInited, not(hwEnabled),
      hwInited' = true, hwEnabled' = true,
      txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = false,
      reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actDisable = {
    val nextAbs = mkAbs(false, false, inCnt, inOff, txFifo, rxFifo)
    all {
      hwInited, hwEnabled, not(reqActive),
      hwInited' = true, hwEnabled' = false,
      txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = false,
      reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs(false, false, 0, 0, 0, 0)
    all {
      hwInited, not(hwEnabled), not(reqActive),
      hwInited' = false, hwEnabled' = false,
      txFifo' = 0, rxFifo' = 0, hwIrqRx' = false, hwIrqTx' = false,
      userIrqCpl' = if (MUT_ID == 5) userIrqCpl else false,
      userIrqTxCpl' = if (MUT_ID == 5) userIrqTxCpl else false,
      userIrqFifo' = if (MUT_ID == 5) userIrqFifo else false,
      inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0, reqActive' = false,
      reportedTx' = if (MUT_ID == 5) reportedTx else 0,
      reportedRx' = if (MUT_ID == 5) reportedRx else 0,
      lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = 0, totalShifted' = 0, totalPopped' = 0,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actIsrNonCplPassthrough = all {
    hwEnabled, userIrqFifo, not(reqActive), hwIrqRx,
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = reqActive,
    reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
    dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
    spuriousIrq' = (spuriousIrq or (MUT_ID == 6)),
    staleViolation' = staleViolation, refineOk' = refineOk,
  }

  action actIrqEnableCpl = all {
    hwInited,
    if (MODE == "fixed") not(userIrqFifo) else true,
    (not(userIrqCpl) or not(userIrqTxCpl)),
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = true, userIrqTxCpl' = true, userIrqFifo' = userIrqFifo,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = reqActive,
    reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
    dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
    spuriousIrq' = spuriousIrq, staleViolation' = staleViolation, refineOk' = refineOk,
  }

  action actIrqEnableFifo = all {
    hwInited, not(userIrqCpl), not(userIrqTxCpl), not(userIrqFifo), not(reqActive),
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = true, hwIrqTx' = hwIrqTx,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = true,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = reqActive,
    reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
    dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
    spuriousIrq' = spuriousIrq, staleViolation' = staleViolation, refineOk' = refineOk,
  }

  action actBusyReject = all {
    hwEnabled, reqActive, not(lastReject),
    hwInited' = hwInited, hwEnabled' = hwEnabled,
    txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = reqActive,
    reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = true, lastCbResubmit' = false,
    totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
    dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
    spuriousIrq' = spuriousIrq, staleViolation' = staleViolation, refineOk' = refineOk,
  }

  // [C:232-252] vsf_fifo2req_spi_request_transfer
  action actRequestTransfer = {
    nondet cnt = oneOf(1.to(SPI_MAX_COUNT))
    val stuck = (MODE == "current") and (not(reqActive) and (inCnt != 0 or outCnt != 0))
    val free = SPI_FIFO_CAP - txFifo
    val pushed = if (cnt <= free) cnt else free
    val txDoneNow = (pushed >= cnt)
    val zeroOutNow = (MODE == "current") and txDoneNow
    val nextOutCnt = if (zeroOutNow) 0 else cnt
    val nextOutOff = if (zeroOutNow) 0 else pushed
    val nextHwTx = if (MODE == "current" or MUT_ID == 3) true else (not(txDoneNow))
    val nextTf = txFifo + pushed
    val newEp = nextEp(reqEpoch)
    val fromCb = (lastEv == "cpl")
    val nextAbs = mkAbs(hwEnabled, true, cnt, 0, nextTf, rxFifo)
    all {
      hwEnabled, not(reqActive), userIrqCpl,
      totalPushed + cnt <= MAX_TOTAL,
      if (MODE == "fixed") (not(userIrqFifo) and txFifo == 0 and rxFifo == 0) else true,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = rxFifo,
      hwIrqRx' = true,
      hwIrqTx' = nextHwTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = cnt, inOff' = 0,
      outCnt' = nextOutCnt, outOff' = nextOutOff,
      reqActive' = true,
      reportedTx' = if (zeroOutNow) 0 else pushed,
      reportedRx' = 0,
      lastEv' = if (txDoneNow and userIrqTxCpl) "tx_cpl" else "none",
      reqEpoch' = newEp, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = fromCb,
      totalPushed' = totalPushed + pushed,
      totalShifted' = totalShifted, totalPopped' = totalPopped,
      dupTxCpl' = dupTxCpl,
      countZeroOnCpl' = (countZeroOnCpl or (zeroOutNow and userIrqTxCpl)),
      cancelStuckCnt' = (cancelStuckCnt or stuck),
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  // Hardware SPI shift register moves 1 unit from TX FIFO to RX FIFO
  action actHwShift = {
    val nextTf = txFifo - 1
    val nextRf = rxFifo + 1
    val nextAbs = mkAbs(hwEnabled, reqActive, inCnt, inOff, nextTf, nextRf)
    all {
      hwEnabled, txFifo > 0, rxFifo < SPI_FIFO_CAP,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = nextRf,
      hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = reqActive,
      reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = totalPushed,
      totalShifted' = totalShifted + 1,
      totalPopped' = totalPopped,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  // [C:53-67] RX ISR handler
  action actIsrRx = {
    val rem = if (inCnt > inOff) inCnt - inOff else 0
    val taken = if (rxFifo <= rem) rxFifo else rem
    val newOff = inOff + taken
    val done = (newOff >= inCnt)
    val spurCpl = done and not(reqActive)
    val zeroIn = (MODE == "current" or MUT_ID == 4) and done
    val nextInCnt = if (zeroIn) 0 else inCnt
    val nextInOff = if (zeroIn) 0 else newOff
    val nextRepRx = if (zeroIn) 0 else newOff
    val nextRf = rxFifo - taken
    val nextActive = if (done) false else reqActive
    val nextHwRx = if (done and MUT_ID != 1) false else hwIrqRx
    val nextAbs = mkAbs(hwEnabled, nextActive, inCnt, newOff, txFifo, nextRf)
    all {
      hwEnabled, hwIrqRx, rxFifo > 0,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = nextRf,
      hwIrqRx' = nextHwRx, hwIrqTx' = hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = nextInCnt, inOff' = nextInOff,
      outCnt' = outCnt, outOff' = outOff,
      reqActive' = nextActive,
      reportedTx' = reportedTx,
      reportedRx' = nextRepRx,
      lastEv' = if (done and userIrqCpl) "cpl" else lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = totalPushed, totalShifted' = totalShifted,
      totalPopped' = totalPopped + taken,
      dupTxCpl' = dupTxCpl,
      countZeroOnCpl' = (countZeroOnCpl or (done and nextRepRx == 0 and inCnt > 0)),
      cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = (spuriousIrq or spurCpl),
      staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  // [C:69-83] TX ISR handler
  action actIsrTx = {
    val free = SPI_FIFO_CAP - txFifo
    val rem = if (outCnt > outOff) outCnt - outOff else 0
    val pushed = if (free <= rem) free else rem
    val newOff = outOff + pushed
    val done = (newOff >= outCnt)
    val isDup = done and (outCnt == 0)
    val zeroOut = (MODE == "current") and done
    val nextOutCnt = if (zeroOut) 0 else outCnt
    val nextOutOff = if (zeroOut) 0 else newOff
    val nextTf = txFifo + pushed
    val nextHwTx = if (done and MUT_ID != 3) false else hwIrqTx
    val nextAbs = mkAbs(hwEnabled, reqActive, inCnt, inOff, nextTf, rxFifo)
    all {
      hwEnabled, hwIrqTx, txFifo < SPI_FIFO_CAP,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = nextHwTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = inCnt, inOff' = inOff,
      outCnt' = nextOutCnt, outOff' = nextOutOff,
      reqActive' = reqActive,
      reportedTx' = if (zeroOut) 0 else newOff,
      reportedRx' = reportedRx,
      lastEv' = if (done and userIrqTxCpl) "tx_cpl" else lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = totalPushed + pushed,
      totalShifted' = totalShifted, totalPopped' = totalPopped,
      dupTxCpl' = (dupTxCpl or (isDup and userIrqTxCpl)),
      countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  // [C:254-262] vsf_fifo2req_spi_cancel_transfer
  action actCancelTransfer = {
    nondet leaveStale = oneOf(Set(false, true))
    val nextTf = if (MODE == "fixed") 0 else txFifo
    val nextRf = if (MODE == "fixed") 0 else rxFifo
    val nextAbs = mkAbs(hwEnabled, false, inCnt, inOff, nextTf, nextRf)
    all {
      hwEnabled, reqActive,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = nextTf, rxFifo' = nextRf,
      hwIrqRx' = if (MUT_ID == 2) hwIrqRx else false,
      hwIrqTx' = false,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = inCnt, inOff' = inOff,
      outCnt' = if (MODE == "fixed") outOff else outCnt,
      outOff' = outOff,
      reqActive' = false,
      reportedTx' = reportedTx, reportedRx' = reportedRx,
      lastEv' = "none",
      reqEpoch' = reqEpoch,
      stalePending' = if (leaveStale) true else stalePending,
      staleEpoch' = if (leaveStale) reqEpoch else staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = if (MODE == "fixed") totalPopped else totalPushed,
      totalShifted' = if (MODE == "fixed") totalPopped else totalShifted,
      totalPopped' = totalPopped,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq, staleViolation' = staleViolation,
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  action actLateIrq = {
    val hit = reqActive and reqEpoch != staleEpoch
    val viol = (MODE == "current") and hit
    val nextAbs = mkAbs(hwEnabled, reqActive and not(viol), inCnt, inOff, txFifo, rxFifo)
    all {
      hwEnabled, stalePending,
      hwInited' = hwInited, hwEnabled' = hwEnabled,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (viol) false else hwIrqRx,
      hwIrqTx' = if (viol) false else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
      inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
      reqActive' = (reqActive and not(viol)),
      reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
      dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
      spuriousIrq' = spuriousIrq,
      staleViolation' = (staleViolation or viol),
      refineOk' = (refineOk and absSpiStepValid(absView, nextAbs)),
    }
  }

  action step = any {
    actInit, actEnable, actDisable, actFini,
    actIrqEnableCpl, actIrqEnableFifo, actIsrNonCplPassthrough, actBusyReject,
    actRequestTransfer, actHwShift, actIsrRx, actIsrTx, actCancelTransfer, actLateIrq,
  }

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    hwInited.in(Set(false, true))
    and hwEnabled.in(Set(false, true))
    and txFifo.in(0.to(SPI_FIFO_CAP))
    and rxFifo.in(0.to(SPI_FIFO_CAP))
    and hwIrqRx.in(Set(false, true))
    and hwIrqTx.in(Set(false, true))
    and userIrqCpl.in(Set(false, true))
    and userIrqTxCpl.in(Set(false, true))
    and userIrqFifo.in(Set(false, true))
    and inCnt.in(0.to(SPI_MAX_COUNT))
    and inOff.in(0.to(SPI_MAX_COUNT))
    and outCnt.in(0.to(SPI_MAX_COUNT))
    and outOff.in(0.to(SPI_MAX_COUNT))
    and reqActive.in(Set(false, true))
    and reportedTx.in(0.to(SPI_MAX_COUNT))
    and reportedRx.in(0.to(SPI_MAX_COUNT))
    and lastEv.in(Set("none", "cpl", "tx_cpl"))
    and reqEpoch.in(0.to(2))
    and stalePending.in(Set(false, true))
    and staleEpoch.in(0.to(2))
    and lastReject.in(Set(false, true))
    and lastCbResubmit.in(Set(false, true))
    and totalPushed.in(0.to(MAX_TOTAL))
    and totalShifted.in(0.to(MAX_TOTAL))
    and totalPopped.in(0.to(MAX_TOTAL))
    and dupTxCpl.in(Set(false, true))
    and countZeroOnCpl.in(Set(false, true))
    and cancelStuckCnt.in(Set(false, true))
    and spuriousIrq.in(Set(false, true))
    and staleViolation.in(Set(false, true))
    and refineOk.in(Set(false, true))

  // [F2R-SPI-1] TX/RX FIFO 全双工单元守恒
  invariant invConservation =
    totalPushed == txFifo + totalShifted
    and totalShifted == rxFifo + totalPopped

  // [F2R-SPI-2][S12] 完成回调及完成后 get_transferred_count 精确非零
  invariant invCountPreserved =
    not(countZeroOnCpl)
    and reportedRx == inOff
    and reportedTx == outOff
    and (lastEv == "cpl" implies (not(reqActive) and reportedRx == inCnt and inCnt > 0))

  // [F2R-SPI-3] 无重复 TX_CPL 中断
  invariant invNoDupTxCpl = not(dupTxCpl)

  // [F2R-SPI-4][S6] cancel_transfer 后允许重新提交 request_transfer
  invariant invCancelRecoverable = not(cancelStuckCnt)

  // [F2R-SPI-5] 完成后硬件 FIFO 中断已关闭且无伪中断
  invariant invIrqClean =
    not(spuriousIrq)
    and (not(reqActive) and not(userIrqFifo) implies not(hwIrqRx))
    and (outOff >= outCnt implies not(hwIrqTx))

  // [EPOCH] 迟到的旧请求硬件中断不会终结新请求
  invariant invNoStaleTermination = not(staleViolation)

  // [F2R-SPI-REFINE] 精化到 spi_abstract_bus_types
  invariant invRefinesSpi = absSpiValid(absView) and refineOk

  // [STRUCT] 归纳闭合辅助不变式
  invariant invStructural =
    (hwEnabled implies hwInited)
    and (not(hwEnabled) implies not(reqActive))
    and (not(hwInited) implies (
      txFifo == 0 and rxFifo == 0 and not(hwIrqRx) and not(hwIrqTx)
      and not(userIrqCpl) and not(userIrqTxCpl) and not(userIrqFifo)
      and inCnt == 0 and inOff == 0 and outCnt == 0 and outOff == 0
      and reportedTx == 0 and reportedRx == 0 and lastEv == "none"
      and reqEpoch == 0 and not(stalePending) and staleEpoch == 0
      and totalPushed == 0 and totalShifted == 0 and totalPopped == 0
    ))
    and (userIrqFifo implies (not(userIrqCpl) and not(userIrqTxCpl) and not(reqActive) and hwIrqRx))
    and (reqActive implies (
      inOff < inCnt and inCnt > 0 and outCnt == inCnt and userIrqCpl and hwIrqRx
      and reqEpoch.in(Set(1, 2))
      and hwIrqTx == (outOff < outCnt)
      and outOff == inOff + txFifo + rxFifo
      and totalPushed + (outCnt - outOff) <= MAX_TOTAL
    ))
    and (not(reqActive) implies (txFifo == 0 and rxFifo == 0 and outOff == outCnt))
    and 0 <= inOff and inOff <= inCnt
    and 0 <= outOff and outOff <= outCnt
    and (not(stalePending) implies staleEpoch == 0)
    and (stalePending implies staleEpoch.in(Set(1, 2)))

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk
    and invConservation
    and invCountPreserved
    and invNoDupTxCpl
    and invCancelRecoverable
    and invIrqClean
    and invNoStaleTermination
    and invRefinesSpi
    and invStructural

  // [WIT-F2R-S1] 见证：正常完成 CPL 可达
  invariant noWitF2rSpiCpl = not(lastEv == "cpl")
  // [WIT-F2R-S2] 见证：TX_CPL 可达
  invariant noWitF2rSpiTxCpl = not(lastEv == "tx_cpl")
  // [WIT-F2R-S3] 见证：取消请求并留存迟到事件可达
  invariant noWitF2rSpiCancel = not(stalePending)
  // [WIT-F2R-S4] 见证：忙时拒绝重入可达
  invariant noWitF2rSpiBusyReject = not(lastReject)
  // [WIT-F2R-S5] 见证：回调内再次提交请求可达
  invariant noWitF2rSpiCbResubmit = not(lastCbResubmit)

  // [LIVENESS-F2R-SPI] 弱公平下：每个 request_transfer 经硬件移位与 ISR 后必完成
  temporal propF2rSpiFinishes =
    weakFair(actHwShift, (txFifo, rxFifo))
    and weakFair(actIsrTx, (txFifo, outOff, hwIrqTx))
    and weakFair(actIsrRx, (rxFifo, inOff, reqActive, hwIrqRx))
    implies always(reqActive implies eventually(not(reqActive)))
}

module fifo2req_spi {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 0).*
}

module fifo2req_spi_current {
  import fifo2req_spi_core(MODE = "current", MUT_ID = 0).*
}

module fifo2req_spi_mut1_no_disable_rx {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 1).*
}

module fifo2req_spi_mut2_cancel_keeps_rx {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 2).*
}

module fifo2req_spi_mut3_no_disable_tx {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 3).*
}

module fifo2req_spi_mut4_zero_count_on_cpl {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 4).*
}

module fifo2req_spi_bug_fini_stale {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 5).*
}

module fifo2req_spi_bug_non_cpl_masked {
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 6).*
}
