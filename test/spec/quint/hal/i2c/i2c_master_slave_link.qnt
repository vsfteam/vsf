// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_i2c_master_slave_link", "main": "i2c_master_slave_link", "expect": "pass", "invariants": ["invInductive"], "source": "Wave 2 Phase D1"}, {"id": "hal_i2c_master_slave_link_wit_combined", "main": "i2c_master_slave_link", "expect": "violation", "invariants": ["noWitCombinedCpl"], "source": "Wave 2 Phase D1"}, {"id": "hal_i2c_master_slave_link_wit_nack_recovery", "main": "i2c_master_slave_link", "expect": "violation", "invariants": ["noWitNackRecovery"], "source": "Wave 2 Phase D1"}, {"id": "hal_i2c_master_slave_link_wit_stretch_timeout", "main": "i2c_master_slave_link", "expect": "violation", "invariants": ["noWitStretchTimeout"], "source": "Wave 2 Phase D1"}, {"id": "hal_i2c_master_slave_link_mut_stuck_stretch", "main": "i2c_master_slave_link_mut_stuck_stretch", "expect": "violation", "invariants": ["invInductive"], "source": "Wave 2 Phase D1"}]}
module i2c_master_slave_link_core {
  const MAX_SEG: int
  const MAX_TXN: int
  const MUT_STUCK_STRETCH: bool

  var txnId: int
  var lastOp: str

  var wireState: str
  var wireAddr: int
  var wireIsRead: bool
  var wireHasRestart: bool
  var wireHasStop: bool
  var wireCount: int
  var wireAcked: int
  var stretchActive: bool
  var forceAddrNack: bool
  var forceDataNackAfter: int

  var mEnabled: bool
  var mActive: bool
  var mIsCombined: bool
  var mPhase: int
  var mTxReq: int
  var mRxReq: int
  var mTxActual: int
  var mRxActual: int
  var mOutcome: str
  var mIrqMask: str

  var sEnabled: bool
  var sPresent: bool
  var sAddr: int
  var sRxArmed: bool
  var sTxArmed: bool
  var sRxCap: int
  var sTxCap: int
  var sLastTransferred: int
  var sStretchPending: bool
  var sStopSeen: bool
  var sRestartSeen: bool

  action init = all {
    txnId' = 1,
    lastOp' = "init",
    wireState' = "idle",
    wireAddr' = 0,
    wireIsRead' = false,
    wireHasRestart' = false,
    wireHasStop' = false,
    wireCount' = 0,
    wireAcked' = 0,
    stretchActive' = false,
    forceAddrNack' = false,
    forceDataNackAfter' = 99,
    mEnabled' = false,
    mActive' = false,
    mIsCombined' = false,
    mPhase' = 0,
    mTxReq' = 0,
    mRxReq' = 0,
    mTxActual' = 0,
    mRxActual' = 0,
    mOutcome' = "none",
    mIrqMask' = "none",
    sEnabled' = false,
    sPresent' = false,
    sAddr' = 1,
    sRxArmed' = false,
    sTxArmed' = false,
    sRxCap' = 0,
    sTxCap' = 0,
    sLastTransferred' = 0,
    sStretchPending' = false,
    sStopSeen' = false,
    sRestartSeen' = false,
  }

  action actEnableBoth = all {
    not(mEnabled) or not(sEnabled),
    mEnabled' = true,
    sEnabled' = true,
    sPresent' = true,
    lastOp' = "enable",
    txnId' = txnId,
    wireState' = wireState, wireAddr' = wireAddr, wireIsRead' = wireIsRead,
    wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
    wireCount' = wireCount, wireAcked' = wireAcked, stretchActive' = stretchActive,
    forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
    mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
    mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
    mOutcome' = mOutcome, mIrqMask' = mIrqMask,
    sAddr' = sAddr, sRxArmed' = sRxArmed, sTxArmed' = sTxArmed,
    sRxCap' = sRxCap, sTxCap' = sTxCap, sLastTransferred' = sLastTransferred,
    sStretchPending' = sStretchPending, sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
  }

  action actSlaveArmRx = {
    nondet cap = oneOf(1.to(MAX_SEG))
    all {
      sEnabled,
      not(sRxArmed),
      sRxArmed' = true,
      sRxCap' = cap,
      lastOp' = "slave_arm_rx",
      txnId' = txnId,
      wireState' = wireState, wireAddr' = wireAddr, wireIsRead' = wireIsRead,
      wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
      wireCount' = wireCount, wireAcked' = wireAcked, stretchActive' = stretchActive,
      forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
      mEnabled' = mEnabled, mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
      mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
      mOutcome' = mOutcome, mIrqMask' = mIrqMask,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sTxArmed' = sTxArmed, sTxCap' = sTxCap, sLastTransferred' = sLastTransferred,
      sStretchPending' = sStretchPending, sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
    }
  }

  action actSlaveArmTx = {
    nondet cap = oneOf(1.to(MAX_SEG))
    all {
      sEnabled,
      not(sTxArmed),
      sTxArmed' = true,
      sTxCap' = cap,
      lastOp' = "slave_arm_tx",
      txnId' = txnId,
      wireState' = wireState, wireAddr' = wireAddr, wireIsRead' = wireIsRead,
      wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
      wireCount' = wireCount, wireAcked' = wireAcked, stretchActive' = stretchActive,
      forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
      mEnabled' = mEnabled, mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
      mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
      mOutcome' = mOutcome, mIrqMask' = mIrqMask,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sRxArmed' = sRxArmed, sRxCap' = sRxCap, sLastTransferred' = sLastTransferred,
      sStretchPending' = sStretchPending, sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
    }
  }

  action actInjectFault = {
    nondet kind = oneOf(Set("addr_nack", "data_nack", "stretch", "clear"))
    all {
      sEnabled,
      wireState == "idle",
      not(mActive),
      forceAddrNack' = (kind == "addr_nack"),
      forceDataNackAfter' = if (kind == "data_nack") 1 else 99,
      sStretchPending' = (kind == "stretch"),
      lastOp' = if (kind == "clear") "clear_fault" else kind,
      txnId' = txnId,
      wireState' = wireState, wireAddr' = wireAddr, wireIsRead' = wireIsRead,
      wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
      wireCount' = wireCount, wireAcked' = wireAcked, stretchActive' = stretchActive,
      mEnabled' = mEnabled, mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
      mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
      mOutcome' = mOutcome, mIrqMask' = mIrqMask,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
      sLastTransferred' = sLastTransferred, sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
    }
  }

  action actMasterStartWrite = {
    nondet addr = oneOf(Set(1, 2))
    nondet cnt = oneOf(1.to(MAX_SEG))
    val nack = not(sPresent) or (addr != sAddr) or forceAddrNack
    all {
      mEnabled,
      not(mActive),
      wireState == "idle",
      mOutcome == "none",
      if (nack) all {
        mActive' = false,
        mOutcome' = "addr_nack",
        mIrqMask' = "MASTER_ADDRESS_NACK",
        wireState' = "idle",
        lastOp' = "master_write_addr_nack",
      } else all {
        mActive' = true,
        mOutcome' = "none",
        mIrqMask' = "none",
        wireState' = "pending",
        lastOp' = "master_write",
      },
      mIsCombined' = false,
      mPhase' = 0,
      mTxReq' = cnt,
      mRxReq' = 0,
      mTxActual' = 0,
      mRxActual' = 0,
      wireAddr' = addr,
      wireIsRead' = false,
      wireHasRestart' = false,
      wireHasStop' = true,
      wireCount' = cnt,
      wireAcked' = 0,
      txnId' = txnId,
      stretchActive' = stretchActive,
      forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
      mEnabled' = mEnabled,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
      sLastTransferred' = sLastTransferred, sStretchPending' = sStretchPending,
      sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
    }
  }

  action actMasterStartCombined = {
    nondet txCnt = oneOf(1.to(MAX_SEG))
    nondet rxCnt = oneOf(1.to(MAX_SEG))
    val nack = not(sPresent) or forceAddrNack
    all {
      mEnabled,
      not(mActive),
      wireState == "idle",
      mOutcome == "none",
      if (nack) all {
        mActive' = false,
        mOutcome' = "addr_nack",
        mIrqMask' = "MASTER_ADDRESS_NACK",
        wireState' = "idle",
        lastOp' = "master_combined_addr_nack",
      } else all {
        mActive' = true,
        mOutcome' = "none",
        mIrqMask' = "none",
        wireState' = "pending",
        lastOp' = "master_combined",
      },
      mIsCombined' = true,
      mPhase' = 1,
      mTxReq' = txCnt,
      mRxReq' = rxCnt,
      mTxActual' = 0,
      mRxActual' = 0,
      wireAddr' = sAddr,
      wireIsRead' = false,
      wireHasRestart' = false,
      wireHasStop' = false,
      wireCount' = txCnt,
      wireAcked' = 0,
      txnId' = txnId,
      stretchActive' = stretchActive,
      forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
      mEnabled' = mEnabled,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
      sLastTransferred' = sLastTransferred, sStretchPending' = sStretchPending,
      sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
    }
  }

  action actSlaveStretchStart = all {
    sEnabled,
    wireState == "pending",
    wireAddr == sAddr,
    sStretchPending,
    wireState' = "stretching",
    stretchActive' = true,
    sStretchPending' = false,
    sRestartSeen' = or(sRestartSeen, wireHasRestart),
    lastOp' = "slave_stretch_start",
    txnId' = txnId,
    wireAddr' = wireAddr, wireIsRead' = wireIsRead,
    wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
    wireCount' = wireCount, wireAcked' = wireAcked,
    forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
    mEnabled' = mEnabled, mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
    mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
    mOutcome' = mOutcome, mIrqMask' = mIrqMask,
    sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
    sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
    sLastTransferred' = sLastTransferred, sStopSeen' = sStopSeen,
  }

  action actSlaveStretchRelease = all {
    sEnabled,
    wireState == "stretching",
    wireState' = "pending",
    stretchActive' = false,
    lastOp' = "slave_stretch_release",
    txnId' = txnId,
    wireAddr' = wireAddr, wireIsRead' = wireIsRead,
    wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
    wireCount' = wireCount, wireAcked' = wireAcked,
    forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
    mEnabled' = mEnabled, mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
    mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
    mOutcome' = mOutcome, mIrqMask' = mIrqMask,
    sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
    sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
    sLastTransferred' = sLastTransferred, sStretchPending' = sStretchPending,
    sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
  }

  action actSlaveRespond = {
    val cap = if (wireIsRead) sTxCap else sRxCap
    val minCap = if (wireCount < cap) wireCount else cap
    val acked = if (forceDataNackAfter < minCap) forceDataNackAfter else minCap
    all {
      sEnabled,
      wireState == "pending",
      wireAddr == sAddr,
      not(sStretchPending),
      if (wireIsRead) sTxArmed else sRxArmed,
      wireAcked' = acked,
      wireState' = "done",
      sLastTransferred' = acked,
      sTxArmed' = if (wireIsRead) false else sTxArmed,
      sRxArmed' = if (not(wireIsRead)) false else sRxArmed,
      sStopSeen' = wireHasStop,
      sRestartSeen' = or(sRestartSeen, wireHasRestart),
      lastOp' = "slave_respond",
      txnId' = txnId,
      wireAddr' = wireAddr, wireIsRead' = wireIsRead,
      wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop, wireCount' = wireCount,
      stretchActive' = stretchActive, forceAddrNack' = forceAddrNack,
      forceDataNackAfter' = forceDataNackAfter,
      mEnabled' = mEnabled, mActive' = mActive, mIsCombined' = mIsCombined, mPhase' = mPhase,
      mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
      mOutcome' = mOutcome, mIrqMask' = mIrqMask,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sRxCap' = sRxCap, sTxCap' = sTxCap, sStretchPending' = sStretchPending,
    }
  }

  action actMasterFinishSegment = {
    val isNack = wireAcked < wireCount
    val nextTxAct = if (not(wireIsRead)) wireAcked else mTxActual
    val nextRxAct = if (wireIsRead) wireAcked else mRxActual
    val handover = not(isNack) and mIsCombined and (mPhase == 1)
    all {
      mEnabled,
      mActive,
      wireState == "done",
      if (isNack) all {
        wireState' = "idle",
        mActive' = false,
        mTxActual' = nextTxAct,
        mRxActual' = nextRxAct,
        mOutcome' = "data_nack",
        mIrqMask' = "MASTER_TX_NACK_DETECT",
        wireIsRead' = wireIsRead,
        wireHasRestart' = wireHasRestart,
        wireHasStop' = wireHasStop,
        wireCount' = wireCount,
        wireAcked' = wireAcked,
        mPhase' = mPhase,
        lastOp' = "master_data_nack",
      } else if (handover) all {
        wireState' = "pending",
        mActive' = true,
        mTxActual' = nextTxAct,
        mRxActual' = 0,
        mOutcome' = "none",
        mIrqMask' = "none",
        wireIsRead' = true,
        wireHasRestart' = true,
        wireHasStop' = true,
        wireCount' = mRxReq,
        wireAcked' = 0,
        mPhase' = 2,
        lastOp' = "master_repeated_start",
      } else all {
        wireState' = "idle",
        mActive' = false,
        mTxActual' = nextTxAct,
        mRxActual' = nextRxAct,
        mOutcome' = "cpl",
        mIrqMask' = "MASTER_TRANSFER_COMPLETE",
        wireIsRead' = wireIsRead,
        wireHasRestart' = wireHasRestart,
        wireHasStop' = wireHasStop,
        wireCount' = wireCount,
        wireAcked' = wireAcked,
        mPhase' = mPhase,
        lastOp' = "master_cpl",
      },
      txnId' = txnId,
      wireAddr' = wireAddr,
      stretchActive' = stretchActive,
      forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
      mEnabled' = mEnabled, mIsCombined' = mIsCombined, mTxReq' = mTxReq, mRxReq' = mRxReq,
      sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
      sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
      sLastTransferred' = sLastTransferred, sStretchPending' = sStretchPending,
      sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
    }
  }

  action actMasterTimeout = all {
    mEnabled,
    mActive,
    wireState == "stretching",
    wireState' = "idle",
    stretchActive' = if (MUT_STUCK_STRETCH) stretchActive else false,
    mActive' = false,
    mOutcome' = "timeout",
    mIrqMask' = "MASTER_TX_NACK_DETECT",
    lastOp' = "master_timeout",
    txnId' = txnId,
    wireAddr' = wireAddr, wireIsRead' = wireIsRead,
    wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
    wireCount' = wireCount, wireAcked' = wireAcked,
    forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
    mEnabled' = mEnabled, mIsCombined' = mIsCombined, mPhase' = mPhase,
    mTxReq' = mTxReq, mRxReq' = mRxReq, mTxActual' = mTxActual, mRxActual' = mRxActual,
    sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
    sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
    sLastTransferred' = sLastTransferred, sStretchPending' = sStretchPending,
    sStopSeen' = sStopSeen, sRestartSeen' = sRestartSeen,
  }

  action actNextTxn = all {
    mEnabled,
    sEnabled,
    not(mActive),
    wireState == "idle",
    mOutcome != "none",
    txnId < MAX_TXN,
    txnId' = txnId + 1,
    mIsCombined' = false,
    mPhase' = 0,
    mTxReq' = 0,
    mRxReq' = 0,
    mTxActual' = 0,
    mRxActual' = 0,
    mOutcome' = "none",
    mIrqMask' = "none",
    sStopSeen' = false,
    sRestartSeen' = false,
    lastOp' = "next_txn",
    wireState' = wireState, wireAddr' = wireAddr, wireIsRead' = wireIsRead,
    wireHasRestart' = wireHasRestart, wireHasStop' = wireHasStop,
    wireCount' = wireCount, wireAcked' = wireAcked, stretchActive' = stretchActive,
    forceAddrNack' = forceAddrNack, forceDataNackAfter' = forceDataNackAfter,
    mEnabled' = mEnabled, mActive' = mActive,
    sEnabled' = sEnabled, sPresent' = sPresent, sAddr' = sAddr,
    sRxArmed' = sRxArmed, sTxArmed' = sTxArmed, sRxCap' = sRxCap, sTxCap' = sTxCap,
    sLastTransferred' = sLastTransferred, sStretchPending' = sStretchPending,
  }

  action step = any {
    actEnableBoth,
    actSlaveArmRx,
    actSlaveArmTx,
    actInjectFault,
    actMasterStartWrite,
    actMasterStartCombined,
    actSlaveStretchStart,
    actSlaveStretchRelease,
    actSlaveRespond,
    actMasterFinishSegment,
    actMasterTimeout,
    actNextTxn,
  }

  invariant invStretchReleasedOnIdle = (wireState == "idle") implies not(stretchActive)

  invariant invOutcomeCounts = all {
    txnId >= 1 and txnId <= MAX_TXN,
    mOutcome == "cpl" implies (mTxActual == mTxReq and mRxActual == mRxReq),
    mOutcome == "addr_nack" implies (mTxActual == 0 and mRxActual == 0),
    mOutcome == "data_nack" implies (mTxActual <= mTxReq and mRxActual <= mRxReq and (mTxActual < mTxReq or mRxActual < mRxReq)),
    (mOutcome == "cpl" and mIsCombined) implies sRestartSeen,
  }

  invariant invInductive = all {
    invStretchReleasedOnIdle,
    invOutcomeCounts,
  }

  invariant noWitCombinedCpl = not(mIsCombined and mOutcome == "cpl" and sRestartSeen)
  invariant noWitNackRecovery = not(txnId > 1 and mOutcome == "cpl")
  invariant noWitStretchTimeout = not(mOutcome == "timeout")
}

module i2c_master_slave_link {
  import i2c_master_slave_link_core(MAX_SEG = 2, MAX_TXN = 2, MUT_STUCK_STRETCH = false).*
}

module i2c_master_slave_link_mut_stuck_stretch {
  import i2c_master_slave_link_core(MAX_SEG = 2, MAX_TXN = 2, MUT_STUCK_STRETCH = true).*
}
