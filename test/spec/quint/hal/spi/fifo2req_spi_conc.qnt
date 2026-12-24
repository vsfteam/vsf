// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_f2r_spi_conc_fixed", "main": "fifo2req_spi_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 1", "smoke": true}, {"id": "hal_f2r_spi_conc_current", "main": "fifo2req_spi_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 1"}, {"id": "hal_f2r_spi_conc_prio_int", "main": "fifo2req_spi_conc_prio_int", "expect": "pass", "invariants": ["invAllConc"], "source": "source/hal/driver/common/spi/fifo2req_spi.c (priority lattice)", "smoke": true}, {"id": "hal_f2r_spi_conc_prio_sched", "main": "fifo2req_spi_conc_prio_sched", "expect": "violation", "invariants": ["invAllConc"], "source": "source/hal/driver/common/spi/fifo2req_spi.c (priority lattice)", "smoke": true}]}
module fifo2req_spi_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  // fifo2req_spi.c has ZERO vsf_protect calls; MODE = "fixed" adds interrupt protection + removes sync CB & uncond enable.
  var lowPc: str
  var highPc: str
  var isrPc: str

  var txFifo: int
  var rxFifo: int
  var hwIrqRx: bool
  var hwIrqTx: bool
  var userIrqCpl: bool
  var userIrqTxCpl: bool
  var inCnt: int
  var inOff: int
  var outCnt: int
  var outOff: int
  var reqLogicalActive: bool

  var resurrectedAfterCancel: bool
  var dupTxCpl: bool
  var tornState: bool
  var witD1SyncCbCancel: bool
  var witD1AsyncCbResub: bool
  var witD2PreemptMidReq: bool
  var witD4IrqToggle: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle",
    txFifo' = 0, rxFifo' = 0, hwIrqRx' = false, hwIrqTx' = false,
    userIrqCpl' = true, userIrqTxCpl' = true,
    inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0, reqLogicalActive' = false,
    resurrectedAfterCancel' = false, dupTxCpl' = false, tornState' = false,
    witD1SyncCbCancel' = false, witD1AsyncCbResub' = false,
    witD2PreemptMidReq' = false, witD4IrqToggle' = false,
  }

  // [C:241-246] EDA_LOW request_transfer phase 1: init in/out structs (unprotected in current)
  action lowReqP1Init = {
    nondet cnt = oneOf(Set(1, 2))
    all {
      canLowRun, lowPc == "idle", not(reqLogicalActive),
      lowPc' = if (MODE == "fixed") "idle" else "p2_sync_tx",
      highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (MODE == "fixed") true else hwIrqRx,
      hwIrqTx' = if (MODE == "fixed") true else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = cnt, inOff' = 0, outCnt' = cnt, outOff' = 0, reqLogicalActive' = true,
      resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:248->69-83] EDA_LOW request_transfer phase 2: synchronous TX ISR call
  action lowReqP2SyncTx = {
    val free = 2 - txFifo
    val rem = if (outCnt > outOff) outCnt - outOff else 0
    val pushed = if (free <= rem) free else rem
    val newOff = outOff + pushed
    val txDone = (newOff >= outCnt)
    all {
      canLowRun, lowPc == "p2_sync_tx",
      lowPc' = if (txDone and userIrqTxCpl) "p2b_sync_cb" else "p3_uncond_irq_en",
      highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo + pushed, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx,
      hwIrqTx' = if (txDone) false else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = inOff,
      outCnt' = if (txDone) 0 else outCnt,
      outOff' = if (txDone) 0 else newOff,
      reqLogicalActive' = reqLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl,
      tornState' = (tornState or not(reqLogicalActive)),
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:89] EDA_LOW request_transfer phase 2b: synchronous TX_CPL callback (Scenario D1: calls cancel_transfer!)
  action lowReqP2bSyncCb = {
    nondet doCancel = oneOf(Set(false, true))
    all {
      canLowRun, lowPc == "p2b_sync_cb",
      lowPc' = "p3_uncond_irq_en",
      highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (doCancel) false else hwIrqRx,
      hwIrqTx' = if (doCancel) false else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
      reqLogicalActive' = if (doCancel) false else reqLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
      witD1SyncCbCancel' = (witD1SyncCbCancel or doCancel),
      witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:250] EDA_LOW request_transfer phase 3: unconditional vsf_spi_irq_enable(RX | TX)!
  action lowReqP3UncondIrqEn = {
    val resurrect = not(reqLogicalActive)
    all {
      canLowRun, lowPc == "p3_uncond_irq_en",
      lowPc' = "idle", highPc' = highPc, isrPc' = isrPc,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = true, hwIrqTx' = true,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
      reqLogicalActive' = reqLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or resurrect),
      dupTxCpl' = dupTxCpl, tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:254-262] EDA_HIGH (prio 2) cancel_transfer (preempts EDA_LOW outside protect)
  action highCancel = all {
    canHighRun, highPc == "idle", reqLogicalActive,
    lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc,
    txFifo' = if (MODE == "fixed") 0 else txFifo,
    rxFifo' = if (MODE == "fixed") 0 else rxFifo,
    hwIrqRx' = false, hwIrqTx' = false,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
    inCnt' = if (MODE == "fixed") 0 else inCnt,
    inOff' = if (MODE == "fixed") 0 else inOff,
    outCnt' = if (MODE == "fixed") 0 else outCnt,
    outOff' = if (MODE == "fixed") 0 else outOff,
    reqLogicalActive' = false,
    resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
    witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
    witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
    witD4IrqToggle' = witD4IrqToggle,
  }

  // [C:167-179] EDA_HIGH irq_enable/disable (Scenario D4)
  action highToggleIrq = all {
    canHighRun, highPc == "idle",
    lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc,
    txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = not(userIrqCpl), userIrqTxCpl' = userIrqTxCpl,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
    reqLogicalActive' = reqLogicalActive,
    resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
    witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
    witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
    witD4IrqToggle' = true,
  }

  action actHwShift = all {
    isrPc == "idle", txFifo > 0, rxFifo < 2,
    lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc,
    txFifo' = txFifo - 1, rxFifo' = rxFifo + 1,
    hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
    reqLogicalActive' = reqLogicalActive,
    resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
    witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
    witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqToggle' = witD4IrqToggle,
  }

  // [C:69-83] HW TX ISR (prio 3)
  action isrTx = {
    val free = 2 - txFifo
    val rem = if (outCnt > outOff) outCnt - outOff else 0
    val pushed = if (free <= rem) free else rem
    val newOff = outOff + pushed
    val done = (newOff >= outCnt)
    val isDup = done and (outCnt == 0)
    all {
      isrPc == "idle", hwIrqTx, txFifo < 2,
      lowPc' = lowPc, highPc' = highPc, isrPc' = "idle",
      txFifo' = txFifo + pushed, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = if (done) false else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = inOff,
      outCnt' = if (MODE == "current" and done) 0 else outCnt,
      outOff' = if (MODE == "current" and done) 0 else newOff,
      reqLogicalActive' = reqLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or not(reqLogicalActive)),
      dupTxCpl' = (dupTxCpl or (isDup and userIrqTxCpl)),
      tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:53-67] HW RX ISR (prio 3) + async CPL callback (Scenario D1)
  action isrRxP1 = {
    val rem = if (inCnt > inOff) inCnt - inOff else 0
    val taken = if (rxFifo <= rem) rxFifo else rem
    val newOff = inOff + taken
    val done = (newOff >= inCnt)
    all {
      isrPc == "idle", hwIrqRx, rxFifo > 0,
      lowPc' = lowPc, highPc' = highPc,
      isrPc' = if (done and userIrqCpl) "isr_cb" else "idle",
      txFifo' = txFifo, rxFifo' = rxFifo - taken,
      hwIrqRx' = if (done) false else hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = if (MODE == "current" and done) 0 else inCnt,
      inOff' = if (MODE == "current" and done) 0 else newOff,
      outCnt' = outCnt, outOff' = outOff,
      reqLogicalActive' = if (done) false else reqLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or not(reqLogicalActive)),
      dupTxCpl' = dupTxCpl, tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel, witD1AsyncCbResub' = witD1AsyncCbResub,
      witD2PreemptMidReq' = (witD2PreemptMidReq or lowPc != "idle"),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action isrRxP2Callback = {
    nondet resub = oneOf(Set(false, true))
    val canResub = resub and not(reqLogicalActive) and txFifo == 0 and rxFifo == 0
    all {
      isrPc == "isr_cb",
      lowPc' = lowPc, highPc' = highPc, isrPc' = "idle",
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (canResub) true else hwIrqRx,
      hwIrqTx' = if (canResub) true else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = if (canResub) 1 else inCnt,
      inOff' = if (canResub) 0 else inOff,
      outCnt' = if (canResub) 1 else outCnt,
      outOff' = if (canResub) 0 else outOff,
      reqLogicalActive' = if (canResub) true else reqLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
      witD1SyncCbCancel' = witD1SyncCbCancel,
      witD1AsyncCbResub' = (witD1AsyncCbResub or canResub),
      witD2PreemptMidReq' = witD2PreemptMidReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action step = any {
    lowReqP1Init, lowReqP2SyncTx, lowReqP2bSyncCb, lowReqP3UncondIrqEn,
    highCancel, highToggleIrq, actHwShift, isrTx, isrRxP1, isrRxP2Callback,
  }

  // [D1-D2-RESURRECT] 取消后的 SPI 请求不得被第 250 行无条件 irq_enable 复活
  invariant invNoCancelResurrection = not(resurrectedAfterCancel)
  // [D2-DUP-TX] 第 248->250 行不得在 TX 同步完成后再次触发重复 TX_CPL
  invariant invNoDupTxCpl = not(dupTxCpl)
  // [D2-TORN] 无保护区下 request_transfer 两阶段之间被 cancel 抢占不得在取消态继续发送
  invariant invNoTornState = not(tornState)

  // [CONC-ALL] fifo2req_spi 并发全性质合取
  invariant invAllConc =
    invNoCancelResurrection and invNoDupTxCpl and invNoTornState

  // [WIT-F2R-SCONC-1] 见证 D1：同步回调内取消可达
  invariant noWitD1SyncCbCancel = not(witD1SyncCbCancel)
  // [WIT-F2R-SCONC-2] 见证 D1：异步 ISR 回调内再次提交可达
  invariant noWitD1AsyncCbResub = not(witD1AsyncCbResub)
  // [WIT-F2R-SCONC-3] 见证 D2：request_transfer 中途被高优先级/ISR 抢占可达
  invariant noWitD2PreemptMidReq = not(witD2PreemptMidReq)
  // [WIT-F2R-SCONC-4] 见证 D4：irq_disable 与传输交错可达
  invariant noWitD4IrqToggle = not(witD4IrqToggle)
}

module fifo2req_spi_conc_current {
  import fifo2req_spi_conc_core(MODE = "current").*
}

module fifo2req_spi_conc_fixed {
  import fifo2req_spi_conc_core(MODE = "fixed").*
}

// Unified priority-lattice concurrency module:
// Replaces ad-hoc canLowRun/canHighRun booleans with canPreempt(p, curPrio, maskPrio),
// explicitly distinguishing PROTECT_MODE = "sched" (fails under HW ISR!) vs "int" (passes!).
module fifo2req_spi_conc_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const PROTECT_MODE: str

  var curPrio: int
  var maskPrio: int
  var lowPc: str
  var highPc: str
  var isrPc: str
  var lowSavedMask: int
  var isrSavedPrio: int
  var isrSavedMask: int

  var txFifo: int
  var rxFifo: int
  var hwIrqRx: bool
  var hwIrqTx: bool
  var userIrqCpl: bool
  var userIrqTxCpl: bool
  var inCnt: int
  var inOff: int
  var outCnt: int
  var outOff: int
  var reqLogicalActive: bool

  var resurrectedAfterCancel: bool
  var dupTxCpl: bool
  var tornState: bool
  var witIsrPreemptSched: bool

  pure def enterProtect(m: int): int =
    if (PROTECT_MODE == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  def canEnter(p: int, pc: str): bool =
    pc == "idle" and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE, maskPrio' = PRIO_IDLE,
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle",
    lowSavedMask' = PRIO_IDLE, isrSavedPrio' = PRIO_IDLE, isrSavedMask' = PRIO_IDLE,
    txFifo' = 0, rxFifo' = 0, hwIrqRx' = false, hwIrqTx' = false,
    userIrqCpl' = true, userIrqTxCpl' = true,
    inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0, reqLogicalActive' = false,
    resurrectedAfterCancel' = false, dupTxCpl' = false, tornState' = false,
    witIsrPreemptSched' = false,
  }

  // EDA_LOW request_transfer phase 1: enter protect, init counts & arm HW IRQs
  action lowReqP1Init = {
    nondet cnt = oneOf(Set(1, 2))
    all {
      canEnter(PRIO_EDA_LOW, lowPc), not(reqLogicalActive),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = "p2_sync_tx",
      highPc' = highPc, isrPc' = isrPc,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = true, hwIrqTx' = true,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = cnt, inOff' = 0, outCnt' = cnt, outOff' = 0, reqLogicalActive' = true,
      resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  // EDA_LOW request_transfer phase 2: synchronous TX fill & exit protect
  action lowReqP2SyncTx = {
    val free = 2 - txFifo
    val rem = if (outCnt > outOff) outCnt - outOff else 0
    val pushed = if (free <= rem) free else rem
    val newOff = outOff + pushed
    val txDone = (newOff >= outCnt)
    val raced = not(reqLogicalActive) or not(hwIrqTx) or outOff > 0
    all {
      canCont(PRIO_EDA_LOW, lowPc), lowPc == "p2_sync_tx",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, isrPc' = isrPc,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      txFifo' = txFifo + pushed, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx,
      hwIrqTx' = if (txDone) false else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = inOff,
      outCnt' = outCnt, outOff' = newOff,
      reqLogicalActive' = reqLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel,
      dupTxCpl' = (dupTxCpl or (raced and txDone and userIrqTxCpl)),
      tornState' = (tornState or raced),
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  // EDA_HIGH (PRIO_EDA_HIGH == PRIO_SCHED_MAX) cancel_transfer: blocked by both PROTECT_SCHED & PROTECT_INT
  action highCancel = all {
    canEnter(PRIO_EDA_HIGH, highPc), reqLogicalActive,
    curPrio' = curPrio, maskPrio' = maskPrio,
    lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc,
    lowSavedMask' = lowSavedMask, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
    txFifo' = 0, rxFifo' = 0,
    hwIrqRx' = false, hwIrqTx' = false,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
    inCnt' = 0, inOff' = 0, outCnt' = 0, outOff' = 0,
    reqLogicalActive' = false,
    resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
    witIsrPreemptSched' = witIsrPreemptSched,
  }

  // EDA_HIGH irq_enable/disable
  action highToggleIrq = all {
    canEnter(PRIO_EDA_HIGH, highPc),
    curPrio' = curPrio, maskPrio' = maskPrio,
    lowPc' = lowPc, highPc' = "idle", isrPc' = isrPc,
    lowSavedMask' = lowSavedMask, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
    txFifo' = txFifo, rxFifo' = rxFifo, hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = not(userIrqCpl), userIrqTxCpl' = userIrqTxCpl,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
    reqLogicalActive' = reqLogicalActive,
    resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
    witIsrPreemptSched' = witIsrPreemptSched,
  }

  action actHwShift = all {
    isrPc == "idle", txFifo > 0, rxFifo < 2,
    curPrio' = curPrio, maskPrio' = maskPrio,
    lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc,
    lowSavedMask' = lowSavedMask, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
    txFifo' = txFifo - 1, rxFifo' = rxFifo + 1,
    hwIrqRx' = hwIrqRx, hwIrqTx' = hwIrqTx,
    userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
    inCnt' = inCnt, inOff' = inOff, outCnt' = outCnt, outOff' = outOff,
    reqLogicalActive' = reqLogicalActive,
    resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
    witIsrPreemptSched' = witIsrPreemptSched,
  }

  // HW TX ISR (PRIO_HW_ISR = 3 > PRIO_SCHED_MAX = 2):
  // canPreempt(PRIO_HW_ISR, curPrio, maskPrio) is TRUE under PROTECT_SCHED, FALSE under PROTECT_INT!
  action isrTx = {
    val free = 2 - txFifo
    val rem = if (outCnt > outOff) outCnt - outOff else 0
    val pushed = if (free <= rem) free else rem
    val newOff = outOff + pushed
    val done = (newOff >= outCnt)
    val isDup = done and (outCnt == 0)
    all {
      canEnter(PRIO_HW_ISR, isrPc), hwIrqTx, txFifo < 2,
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, highPc' = highPc, isrPc' = "idle",
      lowSavedMask' = lowSavedMask, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      txFifo' = txFifo + pushed, rxFifo' = rxFifo,
      hwIrqRx' = hwIrqRx, hwIrqTx' = if (done) false else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = inOff,
      outCnt' = outCnt, outOff' = newOff,
      reqLogicalActive' = reqLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or not(reqLogicalActive)),
      dupTxCpl' = (dupTxCpl or (isDup and userIrqTxCpl)),
      tornState' = (tornState or (lowPc != "idle")),
      witIsrPreemptSched' = (witIsrPreemptSched or (lowPc != "idle")),
    }
  }

  // HW RX ISR (PRIO_HW_ISR = 3)
  action isrRxP1 = {
    val rem = if (inCnt > inOff) inCnt - inOff else 0
    val taken = if (rxFifo <= rem) rxFifo else rem
    val newOff = inOff + taken
    val done = (newOff >= inCnt)
    val enterCb = done and userIrqCpl
    all {
      canEnter(PRIO_HW_ISR, isrPc), hwIrqRx, rxFifo > 0,
      curPrio' = if (enterCb) PRIO_HW_ISR else curPrio,
      maskPrio' = maskPrio,
      lowPc' = lowPc, highPc' = highPc,
      isrPc' = if (enterCb) "isr_cb" else "idle",
      lowSavedMask' = lowSavedMask,
      isrSavedPrio' = if (enterCb) curPrio else isrSavedPrio,
      isrSavedMask' = if (enterCb) maskPrio else isrSavedMask,
      txFifo' = txFifo, rxFifo' = rxFifo - taken,
      hwIrqRx' = if (done) false else hwIrqRx, hwIrqTx' = hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = inCnt, inOff' = newOff,
      outCnt' = outCnt, outOff' = outOff,
      reqLogicalActive' = if (done) false else reqLogicalActive,
      resurrectedAfterCancel' = (resurrectedAfterCancel or not(reqLogicalActive)),
      dupTxCpl' = dupTxCpl,
      tornState' = (tornState or (lowPc != "idle")),
      witIsrPreemptSched' = (witIsrPreemptSched or (lowPc != "idle")),
    }
  }

  action isrRxP2Callback = {
    nondet resub = oneOf(Set(false, true))
    val canResub = resub and not(reqLogicalActive) and txFifo == 0 and rxFifo == 0
    all {
      canCont(PRIO_HW_ISR, isrPc), isrPc == "isr_cb",
      curPrio' = isrSavedPrio,
      maskPrio' = isrSavedMask,
      lowPc' = lowPc, highPc' = highPc, isrPc' = "idle",
      lowSavedMask' = lowSavedMask, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      txFifo' = txFifo, rxFifo' = rxFifo,
      hwIrqRx' = if (canResub) true else hwIrqRx,
      hwIrqTx' = if (canResub) true else hwIrqTx,
      userIrqCpl' = userIrqCpl, userIrqTxCpl' = userIrqTxCpl,
      inCnt' = if (canResub) 1 else inCnt,
      inOff' = if (canResub) 0 else inOff,
      outCnt' = if (canResub) 1 else outCnt,
      outOff' = if (canResub) 0 else outOff,
      reqLogicalActive' = if (canResub) true else reqLogicalActive,
      resurrectedAfterCancel' = resurrectedAfterCancel, dupTxCpl' = dupTxCpl, tornState' = tornState,
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  action step = any {
    lowReqP1Init, lowReqP2SyncTx,
    highCancel, highToggleIrq,
    actHwShift, isrTx, isrRxP1, isrRxP2Callback,
  }

  invariant invNoCancelResurrection = not(resurrectedAfterCancel)
  invariant invNoDupTxCpl = not(dupTxCpl)
  invariant invNoTornState = not(tornState)
  invariant invPrioDiscipline =
    (curPrio == PRIO_IDLE) implies (lowPc == "idle" and highPc == "idle" and isrPc == "idle" and maskPrio == PRIO_IDLE)

  invariant invAllConc =
    invNoCancelResurrection and invNoDupTxCpl and invNoTornState and invPrioDiscipline

  val witnessIsrPreemptSched = witIsrPreemptSched
}

// PROTECT_SCHED: fails under HW ISR (PRIO_HW_ISR > PRIO_SCHED_MAX)!
module fifo2req_spi_conc_prio_sched {
  import fifo2req_spi_conc_prio_core(PROTECT_MODE = "sched").*
}

// PROTECT_INT: passes against HW ISR (PRIO_INT_MAX blocks PRIO_HW_ISR)!
module fifo2req_spi_conc_prio_int {
  import fifo2req_spi_conc_prio_core(PROTECT_MODE = "int").*
}
