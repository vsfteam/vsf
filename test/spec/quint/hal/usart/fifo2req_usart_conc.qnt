// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_f2r_usart_conc_fixed", "main": "fifo2req_usart_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "test/spec/quint/hal/README.md §5.4", "smoke": true}, {"id": "hal_f2r_usart_conc_current", "main": "fifo2req_usart_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "test/spec/quint/hal/README.md §5.4"}]}
module fifo2req_usart_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  // fifo2req_usart.c has ZERO vsf_protect calls; MODE = "fixed" adds interrupt protection + cancel count reset.
  var lowPc: str
  var lowReqCnt: int
  var highPc: str
  var isrPc: str

  var txFifo: int
  var hwIrqTx: bool
  var userIrqTxCpl: bool
  var txMax: int
  var txCnt: int
  var txLogicalActive: bool

  var resurrectedAfterCancel: bool
  var spuriousTxIrq: bool
  var tornState: bool
  var witD1SyncCbCancel: bool
  var witD1AsyncCbResub: bool
  var witD2PreemptMidReq: bool
  var witD4IrqDisableRace: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", lowReqCnt' = 0, highPc' = "idle", isrPc' = "idle",
    txFifo' = 0, hwIrqTx' = false, userIrqTxCpl' = true,
    txMax' = 0, txCnt' = 0, txLogicalActive' = false,
    resurrectedAfterCancel' = false, spuriousTxIrq' = false, tornState' = false,
    witD1SyncCbCancel' = false, witD1AsyncCbResub' = false,
    witD2PreemptMidReq' = false, witD4IrqDisableRace' = false,
  }

  // [C:285] EDA_LOW request_tx phase 1: __vsf_fifo2req_usart_isr_init (unprotected in current)
  action lowReqTxP1Init = {
    nondet cnt = oneOf(Set(1, 2))
    all {
      canLowRun, lowPc == "idle", not(txLogicalActive),
      if (MODE == "fixed") userIrqTxCpl else true,
      lowPc' = if (MODE == "fixed") "idle" else "tx_p2_sync_isr",
      lowReqCnt' = cnt,
      highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo,
      hwIrqTx' = if (MODE == "fixed") true else hwIrqTx,
      userIrqTxCpl' = userIrqTxCpl,
      txMax' = cnt, txCnt' = 0, txLogicalActive' = true,
      resurrectedAfterCancel' = resurrectedAfterCancel,
      spuriousTxIrq' = spuriousTxIrq,
      tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqDisableRace' = witD4IrqDisableRace,
    }
  }

  // [C:286->85-94] EDA_LOW request_tx phase 2: synchronous __vsf_fifo2req_usart_isr_handler(TX)
  action lowReqTxP2SyncIsr = {
    val free = 2 - txFifo
    val rem = if (txMax > txCnt) txMax - txCnt else 0
    val pushed = if (userIrqTxCpl) (if (free <= rem) free else rem) else 0
    val newCnt = txCnt + pushed
    val done = userIrqTxCpl and (newCnt >= txMax) and (txMax > 0)
    val spur = not(userIrqTxCpl)
    all {
      canLowRun, lowPc == "tx_p2_sync_isr",
      lowPc' = if (done) "tx_p2b_sync_cb" else "tx_p3_enable_irq",
      lowReqCnt' = lowReqCnt, highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo + pushed,
      hwIrqTx' = if (done) false else hwIrqTx,
      userIrqTxCpl' = userIrqTxCpl,
      txMax' = txMax, txCnt' = newCnt,
      txLogicalActive' = if (done) false else txLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel,
      spuriousTxIrq' = (spuriousTxIrq or spur),
      tornState' = (tornState or not(txLogicalActive)),
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq,
      witD4IrqDisableRace' = (witD4IrqDisableRace or spur),
    }
  }

  // [C:99] EDA_LOW request_tx phase 2b: synchronous TX_CPL callback (Scenario D1/D2: resubmits or cancels!)
  action lowReqTxP2bSyncCb = {
    nondet cbAct = oneOf(Set("noop", "resub_then_cancel"))
    all {
      canLowRun, lowPc == "tx_p2b_sync_cb",
      lowPc' = "tx_p3_enable_irq",
      lowReqCnt' = lowReqCnt, highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo,
      hwIrqTx' = false,
      userIrqTxCpl' = userIrqTxCpl,
      txMax' = if (cbAct == "resub_then_cancel") 2 else txMax,
      txCnt' = if (cbAct == "resub_then_cancel") 0 else txCnt,
      txLogicalActive' = false,
      resurrectedAfterCancel' = resurrectedAfterCancel,
      spuriousTxIrq' = spuriousTxIrq, tornState' = tornState,
      witD1SyncCbCancel' = (witD1SyncCbCancel or cbAct == "resub_then_cancel"),
      witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqDisableRace' = witD4IrqDisableRace,
    }
  }

  // [C:288-290] EDA_LOW request_tx phase 3: post-callback check (tx.count < tx.max_count) -> irq_enable(TX)
  action lowReqTxP3EnableIrq = {
    val willEnable = (txCnt < txMax)
    val resurrect = willEnable and not(txLogicalActive)
    all {
      canLowRun, lowPc == "tx_p3_enable_irq",
      lowPc' = "idle", lowReqCnt' = 0, highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo,
      hwIrqTx' = if (willEnable) true else hwIrqTx,
      userIrqTxCpl' = userIrqTxCpl,
      txMax' = txMax, txCnt' = txCnt, txLogicalActive' = txLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or resurrect),
      spuriousTxIrq' = spuriousTxIrq, tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqDisableRace' = witD4IrqDisableRace,
    }
  }

  // [C:304-311] EDA_HIGH (prio 2) calls cancel_tx (can preempt EDA_LOW mid-request_tx!)
  action highCancelTx = all {
    canHighRun, highPc == "idle", txLogicalActive,
    lowPc' = lowPc, lowReqCnt' = lowReqCnt, highPc' = "idle", isrPc' = isrPc,
    txFifo' = txFifo, hwIrqTx' = false, userIrqTxCpl' = userIrqTxCpl,
    txMax' = if (MODE == "fixed") txCnt else txMax,
    txCnt' = txCnt,
    txLogicalActive' = false,
    resurrectedAfterCancel' = resurrectedAfterCancel,
    spuriousTxIrq' = spuriousTxIrq, tornState' = tornState,
    witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
    witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
    witD4IrqDisableRace' = witD4IrqDisableRace,
  }

  // [C:180-235] EDA_HIGH toggles userIrqTxCpl (Scenario D4: irq_disable interleaved with request/ISR)
  action highToggleIrqCpl = all {
    canHighRun, highPc == "idle",
    if (MODE == "fixed") (not(txLogicalActive) and lowPc == "idle") else true,
    lowPc' = lowPc, lowReqCnt' = lowReqCnt, highPc' = "idle", isrPc' = isrPc,
    txFifo' = txFifo, hwIrqTx' = hwIrqTx,
    userIrqTxCpl' = not(userIrqTxCpl),
    txMax' = txMax, txCnt' = txCnt, txLogicalActive' = txLogicalActive,
    resurrectedAfterCancel' = resurrectedAfterCancel,
    spuriousTxIrq' = spuriousTxIrq, tornState' = tornState,
    witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
    witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
    witD4IrqDisableRace' = true,
  }

  // Wire drains 1 byte from TX FIFO
  action actWireDrain = all {
    isrPc == "idle", txFifo > 0,
    lowPc' = lowPc, lowReqCnt' = lowReqCnt, highPc' = highPc, isrPc' = isrPc,
    txFifo' = txFifo - 1, hwIrqTx' = hwIrqTx, userIrqTxCpl' = userIrqTxCpl,
    txMax' = txMax, txCnt' = txCnt, txLogicalActive' = txLogicalActive,
    resurrectedAfterCancel' = resurrectedAfterCancel,
    spuriousTxIrq' = spuriousTxIrq, tornState' = tornState,
    witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
    witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqDisableRace' = witD4IrqDisableRace,
  }

  // [C:85-94] HW TX ISR (prio 3, preempts EDA_LOW/EDA_HIGH outside protect)
  action isrTxP1Process = {
    val free = 2 - txFifo
    val rem = if (txMax > txCnt) txMax - txCnt else 0
    val pushed = if (userIrqTxCpl) (if (free <= rem) free else rem) else 0
    val newCnt = txCnt + pushed
    val done = userIrqTxCpl and (newCnt >= txMax) and (txMax > 0)
    val spur = not(userIrqTxCpl)
    val resurrect = not(txLogicalActive) and userIrqTxCpl
    all {
      isrPc == "idle", hwIrqTx, txFifo < 2,
      lowPc' = lowPc, lowReqCnt' = lowReqCnt, highPc' = highPc,
      isrPc' = if (done) "isr_p2_cb" else "idle",
      txFifo' = txFifo + pushed,
      hwIrqTx' = if (done) false else hwIrqTx,
      userIrqTxCpl' = userIrqTxCpl,
      txMax' = txMax, txCnt' = newCnt,
      txLogicalActive' = if (done) false else txLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or resurrect),
      spuriousTxIrq' = (spuriousTxIrq or spur),
      tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
      witD4IrqDisableRace' = (witD4IrqDisableRace or spur),
    }
  }

  // [C:99] HW TX ISR async user callback (Scenario D1: resubmit request_tx inside ISR)
  action isrTxP2Callback = {
    nondet resub = oneOf(Set(false, true))
    all {
      isrPc == "isr_p2_cb",
      lowPc' = lowPc, lowReqCnt' = lowReqCnt, highPc' = highPc, isrPc' = "idle",
      txFifo' = txFifo,
      hwIrqTx' = if (resub) true else hwIrqTx,
      userIrqTxCpl' = userIrqTxCpl,
      txMax' = if (resub) 2 else txMax,
      txCnt' = if (resub) 0 else txCnt,
      txLogicalActive' = if (resub) true else txLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel,
      spuriousTxIrq' = spuriousTxIrq, tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel,
      witD1AsyncCbResub' = (witD1AsyncCbResub or resub),
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqDisableRace' = witD4IrqDisableRace,
    }
  }

  action step = any {
    lowReqTxP1Init, lowReqTxP2SyncIsr, lowReqTxP2bSyncCb, lowReqTxP3EnableIrq,
    highCancelTx, highToggleIrqCpl, actWireDrain, isrTxP1Process, isrTxP2Callback,
  }

  // [D1-D2-RESURRECT] 取消后的 TX 请求不得在 request_tx 返回前被第 288-290 行重新使能硬件中断复活
  invariant invNoCancelResurrection = not(resurrectedAfterCancel)
  // [D4-SPURIOUS] irq_disable(TX_CPL) 与 request_tx / ISR 交错不得交付未使能的伪 TX 中断
  invariant invNoSpuriousTxIrq = not(spuriousTxIrq)
  // [D2-TORN] request_tx 两阶段之间被高优先级 cancel_tx 抢占不得在已取消态继续推入 FIFO
  invariant invNoTornTxState = not(tornState)

  // [CONC-ALL] fifo2req_usart 并发全性质合取
  invariant invAllConc =
    invNoCancelResurrection and invNoSpuriousTxIrq and invNoTornTxState

  // [WIT-F2R-CONC-1] 见证 D1：同步回调内再次提交/取消可达
  invariant noWitD1SyncCbCancel = not(witD1SyncCbCancel)
  // [WIT-F2R-CONC-2] 见证 D1：异步 ISR 回调内再次提交 request_tx 可达
  invariant noWitD1AsyncCbResub = not(witD1AsyncCbResub)
  // [WIT-F2R-CONC-3] 见证 D2：request_tx 执行到一半被高优先级 EDA/ISR 抢占可达
  invariant noWitD2PreemptMidReq = not(witD2PreemptMidReq)
  // [WIT-F2R-CONC-4] 见证 D4：irq_disable 与传输/ISR 交错可达
  invariant noWitD4IrqDisableRace = not(witD4IrqDisableRace)
}

module fifo2req_usart_conc_current {
  import fifo2req_usart_conc_core(MODE = "current").*
}

module fifo2req_usart_conc_fixed {
  import fifo2req_usart_conc_core(MODE = "fixed").*
}
