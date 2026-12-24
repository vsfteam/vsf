// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_usart_duplex_link", "main": "usart_duplex_link", "expect": "pass", "invariants": ["invInductive"], "source": "Wave 2 Phase D1"}, {"id": "hal_usart_duplex_link_wit_duplex", "main": "usart_duplex_link", "expect": "violation", "invariants": ["noWitDuplexCpl"], "source": "Wave 2 Phase D1"}, {"id": "hal_usart_duplex_link_wit_break_recovery", "main": "usart_duplex_link", "expect": "violation", "invariants": ["noWitBreakRecovery"], "source": "Wave 2 Phase D1"}, {"id": "hal_usart_duplex_link_wit_rts_pause", "main": "usart_duplex_link", "expect": "violation", "invariants": ["noWitRtsPause"], "source": "Wave 2 Phase D1"}, {"id": "hal_usart_duplex_link_mut_drop_break", "main": "usart_duplex_link_mut_drop_break", "expect": "violation", "invariants": ["invInductive"], "source": "Wave 2 Phase D1"}]}
module usart_duplex_link_core {
  const FIFO_CAP: int
  const MAX_LEN: int
  const MAX_TXN: int
  const MUT_DROP_BREAK: bool

  var txnId: int
  var lastOp: str

  var dirABCount: int
  var dirBACount: int
  var dirABBreakPending: int
  var dirBABreakPending: int
  var dirABFrameErr: int
  var dirABParityErr: int

  var aEnabled: bool
  var aTxCount: int
  var aTxDone: int
  var aRxReqActive: bool
  var aRxReqCount: int
  var aRxDone: int
  var aRxFifo: int
  var aRtsReady: bool
  var aIrqBreak: bool
  var aIrqFrame: bool
  var aIrqParity: bool
  var aIrqTxCpl: bool
  var aIrqRxCpl: bool

  var bEnabled: bool
  var bTxCount: int
  var bTxDone: int
  var bRxReqActive: bool
  var bRxReqCount: int
  var bRxDone: int
  var bRxFifo: int
  var bRtsReady: bool
  var bIrqBreak: bool
  var bIrqFrame: bool
  var bIrqParity: bool
  var bIrqTxCpl: bool
  var bIrqRxCpl: bool

  action init = all {
    txnId' = 1,
    lastOp' = "init",
    dirABCount' = 0,
    dirBACount' = 0,
    dirABBreakPending' = 0,
    dirBABreakPending' = 0,
    dirABFrameErr' = 0,
    dirABParityErr' = 0,
    aEnabled' = false,
    aTxCount' = 0,
    aTxDone' = 0,
    aRxReqActive' = false,
    aRxReqCount' = 0,
    aRxDone' = 0,
    aRxFifo' = 0,
    aRtsReady' = true,
    aIrqBreak' = false,
    aIrqFrame' = false,
    aIrqParity' = false,
    aIrqTxCpl' = false,
    aIrqRxCpl' = false,
    bEnabled' = false,
    bTxCount' = 0,
    bTxDone' = 0,
    bRxReqActive' = false,
    bRxReqCount' = 0,
    bRxDone' = 0,
    bRxFifo' = 0,
    bRtsReady' = true,
    bIrqBreak' = false,
    bIrqFrame' = false,
    bIrqParity' = false,
    bIrqTxCpl' = false,
    bIrqRxCpl' = false,
  }

  action actEnableBoth = all {
    not(aEnabled) or not(bEnabled),
    aEnabled' = true,
    bEnabled' = true,
    aRtsReady' = true,
    bRtsReady' = true,
    lastOp' = "enable",
    txnId' = txnId,
    dirABCount' = dirABCount, dirBACount' = dirBACount,
    dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
    dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
    aTxCount' = aTxCount, aTxDone' = aTxDone, aRxReqActive' = aRxReqActive,
    aRxReqCount' = aRxReqCount, aRxDone' = aRxDone, aRxFifo' = aRxFifo,
    aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
    aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
    bTxCount' = bTxCount, bTxDone' = bTxDone, bRxReqActive' = bRxReqActive,
    bRxReqCount' = bRxReqCount, bRxDone' = bRxDone, bRxFifo' = bRxFifo,
    bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
    bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
  }

  action actArmRxA = {
    nondet cnt = oneOf(1.to(MAX_LEN))
    val take = if (aRxFifo < cnt) aRxFifo else cnt
    val doneNow = take == cnt
    val nextFifo = aRxFifo - take
    all {
      aEnabled,
      not(aRxReqActive),
      aRxReqCount' = cnt,
      aRxDone' = take,
      aRxReqActive' = not(doneNow),
      aRxFifo' = nextFifo,
      aRtsReady' = nextFifo < FIFO_CAP,
      aIrqRxCpl' = if (doneNow) true else aIrqRxCpl,
      lastOp' = "a_arm_rx",
      txnId' = txnId,
      dirABCount' = dirABCount, dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity, aIrqTxCpl' = aIrqTxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
      bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
      bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actArmRxB = {
    nondet cnt = oneOf(1.to(MAX_LEN))
    val take = if (bRxFifo < cnt) bRxFifo else cnt
    val doneNow = take == cnt
    val nextFifo = bRxFifo - take
    all {
      bEnabled,
      not(bRxReqActive),
      bRxReqCount' = cnt,
      bRxDone' = take,
      bRxReqActive' = not(doneNow),
      bRxFifo' = nextFifo,
      bRtsReady' = nextFifo < FIFO_CAP,
      bIrqRxCpl' = if (doneNow) true else bIrqRxCpl,
      lastOp' = "b_arm_rx",
      txnId' = txnId,
      dirABCount' = dirABCount, dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
      aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
      aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity, bIrqTxCpl' = bIrqTxCpl,
    }
  }

  action actStartTxA = {
    nondet cnt = oneOf(1.to(MAX_LEN))
    all {
      aEnabled,
      aTxDone == aTxCount,
      aTxCount' = cnt,
      aTxDone' = 0,
      aIrqTxCpl' = false,
      lastOp' = "a_start_tx",
      txnId' = txnId,
      dirABCount' = dirABCount, dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount,
      aRxDone' = aRxDone, aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
      bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
      bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actStartTxB = {
    nondet cnt = oneOf(1.to(MAX_LEN))
    all {
      bEnabled,
      bTxDone == bTxCount,
      bTxCount' = cnt,
      bTxDone' = 0,
      bIrqTxCpl' = false,
      lastOp' = "b_start_tx",
      txnId' = txnId,
      dirABCount' = dirABCount, dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
      aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
      aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount,
      bRxDone' = bRxDone, bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actFlushTxA = {
    val nextDone = aTxDone + 1
    val cpl = nextDone == aTxCount
    all {
      aEnabled,
      aTxDone < aTxCount,
      bRtsReady,
      dirABCount < MAX_LEN,
      aTxDone' = nextDone,
      dirABCount' = dirABCount + 1,
      aIrqTxCpl' = if (cpl) true else aIrqTxCpl,
      lastOp' = "a_flush_tx",
      txnId' = txnId,
      dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount,
      aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
      aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
      bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
      bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actFlushTxB = {
    val nextDone = bTxDone + 1
    val cpl = nextDone == bTxCount
    all {
      bEnabled,
      bTxDone < bTxCount,
      aRtsReady,
      dirBACount < MAX_LEN,
      bTxDone' = nextDone,
      dirBACount' = dirBACount + 1,
      bIrqTxCpl' = if (cpl) true else bIrqTxCpl,
      lastOp' = "b_flush_tx",
      txnId' = txnId,
      dirABCount' = dirABCount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
      aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
      aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount,
      bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
      bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actPullRxB = {
    val toReq = bRxReqActive and (bRxDone < bRxReqCount)
    val nextRxDone = if (toReq) bRxDone + 1 else bRxDone
    val reqDone = toReq and (nextRxDone == bRxReqCount)
    val nextFifo = if (toReq) bRxFifo else (if (bRxFifo < FIFO_CAP) bRxFifo + 1 else bRxFifo)
    all {
      bEnabled,
      dirABCount > 0,
      toReq or (bRxFifo < FIFO_CAP),
      dirABCount' = dirABCount - 1,
      bRxDone' = nextRxDone,
      bRxReqActive' = if (toReq) not(reqDone) else bRxReqActive,
      bIrqRxCpl' = if (reqDone) true else bIrqRxCpl,
      bRxFifo' = nextFifo,
      bRtsReady' = nextFifo < FIFO_CAP,
      lastOp' = "b_pull_rx",
      txnId' = txnId,
      dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
      aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
      aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bRxReqCount' = bRxReqCount,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity, bIrqTxCpl' = bIrqTxCpl,
    }
  }

  action actPullRxA = {
    val toReq = aRxReqActive and (aRxDone < aRxReqCount)
    val nextRxDone = if (toReq) aRxDone + 1 else aRxDone
    val reqDone = toReq and (nextRxDone == aRxReqCount)
    val nextFifo = if (toReq) aRxFifo else (if (aRxFifo < FIFO_CAP) aRxFifo + 1 else aRxFifo)
    all {
      aEnabled,
      dirBACount > 0,
      toReq or (aRxFifo < FIFO_CAP),
      dirBACount' = dirBACount - 1,
      aRxDone' = nextRxDone,
      aRxReqActive' = if (toReq) not(reqDone) else aRxReqActive,
      aIrqRxCpl' = if (reqDone) true else aIrqRxCpl,
      aRxFifo' = nextFifo,
      aRtsReady' = nextFifo < FIFO_CAP,
      lastOp' = "a_pull_rx",
      txnId' = txnId,
      dirABCount' = dirABCount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aRxReqCount' = aRxReqCount,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity, aIrqTxCpl' = aIrqTxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
      bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
      bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actSendBreakA = all {
    aEnabled,
    dirABBreakPending == 0,
    dirABBreakPending' = if (MUT_DROP_BREAK) 0 else 1,
    lastOp' = "a_send_break",
    txnId' = txnId,
    dirABCount' = dirABCount, dirBACount' = dirBACount,
    dirBABreakPending' = dirBABreakPending,
    dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
    aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
    aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
    aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
    aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
    aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
    bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
    bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
    bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
    bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
    bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
  }

  action actInjectLineErrA = {
    nondet isFrame = oneOf(Set(false, true))
    all {
      aEnabled,
      dirABFrameErr == 0 and dirABParityErr == 0,
      dirABFrameErr' = if (isFrame) 1 else 0,
      dirABParityErr' = if (isFrame) 0 else 1,
      lastOp' = if (isFrame) "a_inject_frame_err" else "a_inject_parity_err",
      txnId' = txnId,
      dirABCount' = dirABCount, dirBACount' = dirBACount,
      dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
      aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
      aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
      aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
      aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
      aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
      bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
      bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
      bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
      bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
      bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
    }
  }

  action actPollErrEventsB = all {
    bEnabled,
    (dirABBreakPending > 0) or (dirABFrameErr > 0) or (dirABParityErr > 0),
    bIrqBreak' = or(bIrqBreak, dirABBreakPending > 0),
    bIrqFrame' = or(bIrqFrame, dirABFrameErr > 0),
    bIrqParity' = or(bIrqParity, dirABParityErr > 0),
    dirABBreakPending' = 0,
    dirABFrameErr' = 0,
    dirABParityErr' = 0,
    lastOp' = "b_poll_err",
    txnId' = txnId,
    dirABCount' = dirABCount, dirBACount' = dirBACount,
    dirBABreakPending' = dirBABreakPending,
    aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
    aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
    aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
    aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
    aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
    bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
    bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
    bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
    bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
  }

  action actDrainFifoB = all {
    bEnabled,
    bRxFifo > 0,
    bRxFifo' = 0,
    bRtsReady' = true,
    lastOp' = "b_drain_fifo",
    txnId' = txnId,
    dirABCount' = dirABCount, dirBACount' = dirBACount,
    dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
    dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
    aEnabled' = aEnabled, aTxCount' = aTxCount, aTxDone' = aTxDone,
    aRxReqActive' = aRxReqActive, aRxReqCount' = aRxReqCount, aRxDone' = aRxDone,
    aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
    aIrqBreak' = aIrqBreak, aIrqFrame' = aIrqFrame, aIrqParity' = aIrqParity,
    aIrqTxCpl' = aIrqTxCpl, aIrqRxCpl' = aIrqRxCpl,
    bEnabled' = bEnabled, bTxCount' = bTxCount, bTxDone' = bTxDone,
    bRxReqActive' = bRxReqActive, bRxReqCount' = bRxReqCount, bRxDone' = bRxDone,
    bIrqBreak' = bIrqBreak, bIrqFrame' = bIrqFrame, bIrqParity' = bIrqParity,
    bIrqTxCpl' = bIrqTxCpl, bIrqRxCpl' = bIrqRxCpl,
  }

  action actNextTxn = all {
    aEnabled,
    bEnabled,
    aTxDone == aTxCount,
    bTxDone == bTxCount,
    not(aRxReqActive),
    not(bRxReqActive),
    dirABCount == 0 and dirBACount == 0,
    dirABBreakPending == 0 and dirABFrameErr == 0 and dirABParityErr == 0,
    (aTxCount > 0 or bTxCount > 0 or bIrqBreak or bIrqFrame or bIrqParity),
    txnId < MAX_TXN,
    txnId' = txnId + 1,
    aTxCount' = 0, aTxDone' = 0, aRxReqCount' = 0, aRxDone' = 0,
    aIrqBreak' = false, aIrqFrame' = false, aIrqParity' = false, aIrqTxCpl' = false, aIrqRxCpl' = false,
    bTxCount' = 0, bTxDone' = 0, bRxReqCount' = 0, bRxDone' = 0,
    bIrqBreak' = false, bIrqFrame' = false, bIrqParity' = false, bIrqTxCpl' = false, bIrqRxCpl' = false,
    lastOp' = "next_txn",
    dirABCount' = dirABCount, dirBACount' = dirBACount,
    dirABBreakPending' = dirABBreakPending, dirBABreakPending' = dirBABreakPending,
    dirABFrameErr' = dirABFrameErr, dirABParityErr' = dirABParityErr,
    aEnabled' = aEnabled, aRxReqActive' = aRxReqActive, aRxFifo' = aRxFifo, aRtsReady' = aRtsReady,
    bEnabled' = bEnabled, bRxReqActive' = bRxReqActive, bRxFifo' = bRxFifo, bRtsReady' = bRtsReady,
  }

  action step = any {
    actEnableBoth,
    actArmRxA,
    actArmRxB,
    actStartTxA,
    actStartTxB,
    actFlushTxA,
    actFlushTxB,
    actPullRxB,
    actPullRxA,
    actSendBreakA,
    actInjectLineErrA,
    actPollErrEventsB,
    actDrainFifoB,
    actNextTxn,
  }

  invariant invBounds = all {
    txnId >= 1 and txnId <= MAX_TXN,
    0 <= aTxDone and aTxDone <= aTxCount and aTxCount <= MAX_LEN,
    0 <= bTxDone and bTxDone <= bTxCount and bTxCount <= MAX_LEN,
    0 <= aRxDone and aRxDone <= aRxReqCount and aRxReqCount <= MAX_LEN,
    0 <= bRxDone and bRxDone <= bRxReqCount and bRxReqCount <= MAX_LEN,
    0 <= aRxFifo and aRxFifo <= FIFO_CAP,
    0 <= bRxFifo and bRxFifo <= FIFO_CAP,
    0 <= dirABCount and dirABCount <= MAX_LEN,
    0 <= dirBACount and dirBACount <= MAX_LEN,
    aRtsReady == (aRxFifo < FIFO_CAP),
    bRtsReady == (bRxFifo < FIFO_CAP),
  }

  invariant invBreakPropagates = (lastOp == "a_send_break") implies (dirABBreakPending > 0)

  invariant invInductive = all {
    invBounds,
    invBreakPropagates,
  }

  invariant noWitDuplexCpl = not(aIrqTxCpl and aIrqRxCpl and bIrqTxCpl and bIrqRxCpl)
  invariant noWitBreakRecovery = not(txnId > 1 and bIrqRxCpl and aIrqRxCpl)
  invariant noWitRtsPause = bRtsReady
}

module usart_duplex_link {
  import usart_duplex_link_core(FIFO_CAP = 1, MAX_LEN = 1, MAX_TXN = 2, MUT_DROP_BREAK = false).*
}

module usart_duplex_link_mut_drop_break {
  import usart_duplex_link_core(FIFO_CAP = 1, MAX_LEN = 1, MAX_TXN = 2, MUT_DROP_BREAK = true).*
}
