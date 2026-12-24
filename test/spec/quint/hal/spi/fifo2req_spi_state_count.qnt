// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_f2r_spi_state_count_reach", "main": "fifo2req_spi_state_count", "expect": "pass", "init": "initSmall", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_state_count_inv", "main": "fifo2req_spi_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 1"}]}
module fifo2req_spi_state_count {
  import spi_abstract_bus_types.* from "./spi_abstract_bus"
  import fifo2req_spi_core(MODE = "fixed", MUT_ID = 0).* from "./fifo2req_spi"

  // [COUNT-PROBE] 小界子模型：固定已初始化使能 CPL、无取消/迟到/观测位
  action initSmall = all {
    hwInited' = true, hwEnabled' = true,
    txFifo' = 0, rxFifo' = 0, hwIrqRx' = false, hwIrqTx' = false,
    userIrqCpl' = true, userIrqTxCpl' = true, userIrqFifo' = false,
    inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0, reqActive' = false,
    reportedTx' = 0, reportedRx' = 0, lastEv' = "none",
    reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbResubmit' = false,
    totalPushed' = 0, totalShifted' = 0, totalPopped' = 0,
    dupTxCpl' = false, countZeroOnCpl' = false, cancelStuckCnt' = false,
    spuriousIrq' = false, staleViolation' = false, refineOk' = true,
  }

  action stepSmall = any {
    actRequestTransfer,
    actHwShift,
    actIsrRx,
    actIsrTx,
  }

  // [COUNT-INV] 小界精确归纳不变式
  invariant invSmallInductive =
    invInductive
    and hwInited and hwEnabled and userIrqCpl and userIrqTxCpl and not(userIrqFifo)
    and not(stalePending) and staleEpoch == 0 and not(lastReject)
    and (inCnt == 0 implies (reqEpoch == 0 and not(reqActive) and outCnt == 0 and totalPushed == 0 and totalShifted == 0 and totalPopped == 0 and lastEv == "none" and not(lastCbResubmit)))
    and (inCnt > 0 implies (reqEpoch.in(Set(1, 2)) and outCnt == inCnt and totalPopped >= inOff and totalPushed >= outOff))
    and (not(reqActive) and inCnt > 0 implies (inOff == inCnt and outOff == outCnt and lastEv == "cpl"))
    and (reqActive implies (lastEv.in(Set("none", "tx_cpl"))))

  action initAllInv = {
    nondet tf = oneOf(0.to(SPI_FIFO_CAP))
    nondet rf = oneOf(0.to(SPI_FIFO_CAP))
    nondet icnt = oneOf(0.to(SPI_MAX_COUNT))
    nondet ioff = oneOf(0.to(SPI_MAX_COUNT))
    nondet ooff = oneOf(0.to(SPI_MAX_COUNT))
    nondet act = oneOf(Set(false, true))
    nondet lev = oneOf(Set("none", "cpl", "tx_cpl"))
    nondet ep = oneOf(0.to(2))
    nondet lcr = oneOf(Set(false, true))
    nondet tpop = oneOf(0.to(MAX_TOTAL))
    val ts = rf + tpop
    val tp = tf + ts
    all {
      ts <= MAX_TOTAL,
      tp <= MAX_TOTAL,
      hwInited' = true, hwEnabled' = true,
      txFifo' = tf, rxFifo' = rf,
      hwIrqRx' = act, hwIrqTx' = (act and ooff < icnt),
      userIrqCpl' = true, userIrqTxCpl' = true, userIrqFifo' = false,
      inCnt' = icnt, inOff' = ioff, outCnt' = icnt, outOff' = ooff, reqActive' = act,
      reportedTx' = ooff, reportedRx' = ioff, lastEv' = lev,
      reqEpoch' = ep, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = lcr,
      totalPushed' = tp, totalShifted' = ts, totalPopped' = tpop,
      dupTxCpl' = false, countZeroOnCpl' = false, cancelStuckCnt' = false,
      spuriousIrq' = false, staleViolation' = false, refineOk' = true,
      tp == tf + ts,
      ts == rf + tpop,
      0 <= ioff and ioff <= icnt,
      0 <= ooff and ooff <= icnt,
      (icnt == 0 implies (ep == 0 and not(act) and tp == 0 and ts == 0 and tpop == 0 and lev == "none" and not(lcr))),
      (icnt > 0 implies (ep.in(Set(1, 2)) and tpop >= ioff and tp >= ooff)),
      (act implies (ioff < icnt and icnt > 0 and ooff == ioff + tf + rf and tp + (icnt - ooff) <= MAX_TOTAL and lev.in(Set("none", "tx_cpl")))),
      (not(act) implies (tf == 0 and rf == 0 and ooff == icnt)),
      (not(act) and icnt > 0 implies (ioff == icnt and lev == "cpl")),
    }
  }

  action stepNoop = all {
    hwInited' = hwInited, hwEnabled' = hwEnabled, txFifo' = txFifo, rxFifo' = rxFifo,
    hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl, userIrqFifo' = userIrqFifo,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff, reqActive' = reqActive,
    reportedTx' = reportedTx, reportedRx' = reportedRx, lastEv' = lastEv,
    reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    totalPushed' = totalPushed, totalShifted' = totalShifted, totalPopped' = totalPopped,
    dupTxCpl' = dupTxCpl, countZeroOnCpl' = countZeroOnCpl, cancelStuckCnt' = cancelStuckCnt,
    spuriousIrq' = spuriousIrq, staleViolation' = staleViolation, refineOk' = refineOk,
  }
}
