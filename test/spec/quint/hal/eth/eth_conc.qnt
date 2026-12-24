// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_eth_conc_fixed", "main": "eth_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 7", "smoke": true}, {"id": "hal_eth_conc_current", "main": "eth_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 7"}]}
module eth_conc_core {
  const MODE: str   // "current" (0 vsf_protect in eth_common.c / eth_template.inc) | "fixed" (protected)

  // Single-core 3-priority contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  var lowPc: str    // "idle" | "tx_p2" | "rx_p2"
  var highPc: str   // "idle"
  var isrPc: str    // "idle" | "cb_rx" | "cb_tx"

  var txCnt: int    // 0..2
  var rxCnt: int    // 0..2

  var txRingCorrupt: bool
  var rxUnderflowBug: bool
  var witD1CbRecv: bool
  var witD2PreemptTx: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle",
    txCnt' = 0, rxCnt' = 0,
    txRingCorrupt' = false, rxUnderflowBug' = false,
    witD1CbRecv' = false, witD2PreemptTx' = false,
  }

  // EDA_LOW send_request: checks txCnt < 2 (P1), then commits descriptor (P2)
  action lowTxP1Check = all {
    canLowRun, lowPc == "idle", txCnt < 2,
    if (MODE == "current") all {
      lowPc' = "tx_p2", txCnt' = txCnt,
    } else all {
      lowPc' = "idle", txCnt' = txCnt + 1,
    },
    highPc' = highPc, isrPc' = isrPc, rxCnt' = rxCnt,
    txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
    witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
  }

  action lowTxP2Commit = {
    val overflow = (txCnt >= 2)
    all {
      canLowRun, lowPc == "tx_p2",
      lowPc' = "idle", highPc' = highPc, isrPc' = isrPc,
      txCnt' = if (txCnt < 2) txCnt + 1 else 2,
      rxCnt' = rxCnt,
      txRingCorrupt' = (txRingCorrupt or overflow),
      rxUnderflowBug' = rxUnderflowBug,
      witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
    }
  }

  // EDA_LOW recv_request: checks is_rx_available (P1), then dequeues frame (P2)
  action lowRxP1Check = all {
    canLowRun, lowPc == "idle", rxCnt > 0,
    if (MODE == "current") all {
      lowPc' = "rx_p2", rxCnt' = rxCnt,
    } else all {
      lowPc' = "idle", rxCnt' = rxCnt - 1,
    },
    highPc' = highPc, isrPc' = isrPc, txCnt' = txCnt,
    txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
    witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
  }

  action lowRxP2Dequeue = {
    val underflow = (rxCnt == 0)
    all {
      canLowRun, lowPc == "rx_p2",
      lowPc' = "idle", highPc' = highPc, isrPc' = isrPc,
      txCnt' = txCnt,
      rxCnt' = if (rxCnt > 0) rxCnt - 1 else 0,
      txRingCorrupt' = txRingCorrupt,
      rxUnderflowBug' = (rxUnderflowBug or underflow),
      witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
    }
  }

  // EDA_HIGH preempts EDA_LOW to submit TX or consume RX
  action highSend = all {
    canHighRun, highPc == "idle", txCnt < 2,
    lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc,
    txCnt' = txCnt + 1, rxCnt' = rxCnt,
    txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
    witD1CbRecv' = witD1CbRecv,
    witD2PreemptTx' = (witD2PreemptTx or lowPc == "tx_p2"),
  }

  action highRecv = all {
    canHighRun, highPc == "idle", rxCnt > 0,
    lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc,
    txCnt' = txCnt, rxCnt' = rxCnt - 1,
    txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
    witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
  }

  // ISR: TX complete or RX arrive -> enters callback
  action isrTxDone = all {
    isrPc == "idle", txCnt > 0,
    lowPc' = lowPc, highPc' = highPc, isrPc' = "cb_tx",
    txCnt' = txCnt - 1, rxCnt' = rxCnt,
    txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
    witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
  }

  action isrRxArrive = all {
    isrPc == "idle", rxCnt < 2,
    lowPc' = lowPc, highPc' = highPc, isrPc' = "cb_rx",
    txCnt' = txCnt, rxCnt' = rxCnt + 1,
    txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
    witD1CbRecv' = witD1CbRecv, witD2PreemptTx' = witD2PreemptTx,
  }

  // Callback D1: exits, or fetches RX frame / resubmits TX inside ISR callback
  action isrCbDone = {
    nondet doAct = oneOf(Set(false, true))
    val doRx = (isrPc == "cb_rx") and doAct and (rxCnt > 0)
    val doTx = (isrPc == "cb_tx") and doAct and (txCnt < 2)
    all {
      isrPc.in(Set("cb_rx", "cb_tx")),
      lowPc' = lowPc, highPc' = highPc, isrPc' = "idle",
      txCnt' = if (doTx) txCnt + 1 else txCnt,
      rxCnt' = if (doRx) rxCnt - 1 else rxCnt,
      txRingCorrupt' = txRingCorrupt, rxUnderflowBug' = rxUnderflowBug,
      witD1CbRecv' = (witD1CbRecv or doRx),
      witD2PreemptTx' = witD2PreemptTx,
    }
  }

  action step = any {
    lowTxP1Check,
    lowTxP2Commit,
    lowRxP1Check,
    lowRxP2Dequeue,
    highSend,
    highRecv,
    isrTxDone,
    isrRxArrive,
    isrCbDone,
  }

  invariant invNoTxRingCorrupt = not(txRingCorrupt)
  invariant invNoRxUnderflow = not(rxUnderflowBug)
  invariant invAllConc = all { invNoTxRingCorrupt, invNoRxUnderflow }

  invariant noWitD1CbRecv = not(witD1CbRecv)
  invariant noWitD2PreemptTx = not(witD2PreemptTx)
}

module eth_conc_current {
  import eth_conc_core(MODE = "current").*
}

module eth_conc_fixed {
  import eth_conc_core(MODE = "fixed").*
}
