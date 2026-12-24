// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_i2s_conc_protected", "main": "i2s_conc_protected", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 4", "smoke": true}, {"id": "hal_i2s_conc_current", "main": "i2s_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 4"}]}
module i2s_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (TX, prio 1) < EDA_HIGH (RX/ctrl, prio 2) < ISR (DMA TGL, prio 3)
  var lowPc: str
  var highPc: str
  var isrPc: str
  var isrDir: str

  var isEnabled: bool
  var txState: str
  var rxState: str
  var txBufValid: bool
  var rxBufValid: bool
  var dmaTxActive: bool
  var dmaRxActive: bool

  var uafDetected: bool
  var crossDirBroken: bool
  var disableWhileRun: bool

  var witD1CbFini: bool
  var witD2PreemptMidFini: bool
  var witD3FullDuplex: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle", isrDir' = "none",
    isEnabled' = true,
    txState' = "inited", rxState' = "inited",
    txBufValid' = true, rxBufValid' = true,
    dmaTxActive' = false, dmaRxActive' = false,
    uafDetected' = false, crossDirBroken' = false, disableWhileRun' = false,
    witD1CbFini' = false, witD2PreemptMidFini' = false, witD3FullDuplex' = false,
  }

  // [C:i2s_common.c:74-81] EDA_LOW starts TX stream
  action lowTxStart = all {
    canLowRun, lowPc == "idle", isEnabled, txState == "inited", txBufValid,
    lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrDir' = isrDir,
    isEnabled' = isEnabled,
    txState' = "running", rxState' = rxState,
    txBufValid' = txBufValid, rxBufValid' = rxBufValid,
    dmaTxActive' = true, dmaRxActive' = dmaRxActive,
    uafDetected' = uafDetected, crossDirBroken' = crossDirBroken, disableWhileRun' = disableWhileRun,
    witD1CbFini' = witD1CbFini, witD2PreemptMidFini' = witD2PreemptMidFini,
    witD3FullDuplex' = (witD3FullDuplex or rxState == "running"),
  }

  // [C:i2s_common.c:55-62] EDA_LOW TX fini phase 1: unprotected tear-down before stopping DMA
  action lowTxFiniP1 = all {
    canLowRun, lowPc == "idle", txState == "running",
    lowPc' = if (MODE == "protected") "idle" else "fini_p2",
    highPc' = highPc, isrPc' = isrPc, isrDir' = isrDir,
    isEnabled' = isEnabled,
    txState' = "uninit",
    rxState' = rxState,
    txBufValid' = false,
    rxBufValid' = rxBufValid,
    dmaTxActive' = if (MODE == "protected") false else dmaTxActive,
    dmaRxActive' = dmaRxActive,
    uafDetected' = uafDetected, crossDirBroken' = crossDirBroken, disableWhileRun' = disableWhileRun,
    witD1CbFini' = witD1CbFini, witD2PreemptMidFini' = witD2PreemptMidFini, witD3FullDuplex' = witD3FullDuplex,
  }

  // [C:i2s_common.c:55-62] EDA_LOW TX fini phase 2: stop DMA after buffer already released
  action lowTxFiniP2 = {
    val killRx = (MODE == "current" and rxState == "running")
    all {
      canLowRun, lowPc == "fini_p2",
      lowPc' = "idle", highPc' = highPc, isrPc' = isrPc, isrDir' = isrDir,
      isEnabled' = isEnabled,
      txState' = txState,
      rxState' = if (killRx) "inited" else rxState,
      txBufValid' = txBufValid, rxBufValid' = rxBufValid,
      dmaTxActive' = false,
      dmaRxActive' = if (killRx) false else dmaRxActive,
      uafDetected' = uafDetected,
      crossDirBroken' = (crossDirBroken or killRx),
      disableWhileRun' = disableWhileRun,
      witD1CbFini' = witD1CbFini, witD2PreemptMidFini' = witD2PreemptMidFini, witD3FullDuplex' = witD3FullDuplex,
    }
  }

  // [C:i2s_common.c:46-53] EDA_LOW re-inits TX
  action lowTxReinit = all {
    canLowRun, lowPc == "idle", isEnabled, txState == "uninit",
    lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrDir' = isrDir,
    isEnabled' = isEnabled,
    txState' = "inited", rxState' = rxState,
    txBufValid' = true, rxBufValid' = rxBufValid,
    dmaTxActive' = dmaTxActive, dmaRxActive' = dmaRxActive,
    uafDetected' = uafDetected, crossDirBroken' = crossDirBroken, disableWhileRun' = disableWhileRun,
    witD1CbFini' = witD1CbFini, witD2PreemptMidFini' = witD2PreemptMidFini, witD3FullDuplex' = witD3FullDuplex,
  }

  // [C:i2s_common.c:111-118] EDA_HIGH starts/stops RX concurrently with TX
  action highRxToggle = {
    val startRx = (rxState == "inited")
    all {
      canHighRun, highPc == "idle", isEnabled,
      rxState.in(Set("inited", "running")),
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrDir' = isrDir,
      isEnabled' = isEnabled,
      txState' = txState,
      rxState' = if (startRx) "running" else "inited",
      txBufValid' = txBufValid, rxBufValid' = rxBufValid,
      dmaTxActive' = dmaTxActive,
      dmaRxActive' = startRx,
      uafDetected' = uafDetected, crossDirBroken' = crossDirBroken, disableWhileRun' = disableWhileRun,
      witD1CbFini' = witD1CbFini,
      witD2PreemptMidFini' = (witD2PreemptMidFini or lowPc == "fini_p2"),
      witD3FullDuplex' = (witD3FullDuplex or (startRx and txState == "running")),
    }
  }

  // [C:i2s_common.c:120-136] EDA_HIGH disables/enables I2S
  action highToggleEnable = {
    val nextEn = not(isEnabled)
    val badDis = isEnabled and (dmaTxActive or dmaRxActive) and (MODE == "current")
    all {
      canHighRun, highPc == "idle",
      if (MODE == "protected" and isEnabled) (not(dmaTxActive) and not(dmaRxActive)) else true,
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc, isrDir' = isrDir,
      isEnabled' = nextEn,
      txState' = if (not(nextEn) and txState == "running") "inited" else txState,
      rxState' = if (not(nextEn) and rxState == "running") "inited" else rxState,
      txBufValid' = txBufValid, rxBufValid' = rxBufValid,
      dmaTxActive' = if (not(nextEn)) false else dmaTxActive,
      dmaRxActive' = if (not(nextEn)) false else dmaRxActive,
      uafDetected' = uafDetected, crossDirBroken' = crossDirBroken,
      disableWhileRun' = (disableWhileRun or badDis),
      witD1CbFini' = witD1CbFini,
      witD2PreemptMidFini' = (witD2PreemptMidFini or lowPc == "fini_p2"),
      witD3FullDuplex' = witD3FullDuplex,
    }
  }

  // ISR phase 1: DMA TX/RX half-buffer toggle IRQ (preempts outside vsf_protect!)
  action isrP1Tgl = {
    nondet dir = oneOf(Set("tx", "rx"))
    val active = if (dir == "tx") dmaTxActive else dmaRxActive
    val uaf = if (dir == "tx") not(txBufValid) else not(rxBufValid)
    all {
      isrPc == "idle",
      isEnabled, active,
      lowPc' = lowPc, highPc' = highPc,
      isrPc' = "cb", isrDir' = dir,
      isEnabled' = isEnabled, txState' = txState, rxState' = rxState,
      txBufValid' = txBufValid, rxBufValid' = rxBufValid,
      dmaTxActive' = dmaTxActive, dmaRxActive' = dmaRxActive,
      uafDetected' = (uafDetected or uaf),
      crossDirBroken' = crossDirBroken, disableWhileRun' = disableWhileRun,
      witD1CbFini' = witD1CbFini,
      witD2PreemptMidFini' = (witD2PreemptMidFini or lowPc == "fini_p2"),
      witD3FullDuplex' = witD3FullDuplex,
    }
  }

  // ISR phase 2: TGL_BUFFER user callback (Scenario D1: noop / stop own dir)
  action isrP2Callback = {
    nondet cbAct = oneOf(Set("noop", "fini_self"))
    val stopTx = (cbAct == "fini_self" and isrDir == "tx" and txState == "running")
    val stopRx = (cbAct == "fini_self" and isrDir == "rx" and rxState == "running")
    all {
      isrPc == "cb",
      lowPc' = lowPc, highPc' = highPc,
      isrPc' = "idle", isrDir' = "none",
      isEnabled' = isEnabled,
      txState' = if (stopTx) "uninit" else txState,
      rxState' = if (stopRx) "uninit" else rxState,
      txBufValid' = if (stopTx) false else txBufValid,
      rxBufValid' = if (stopRx) false else rxBufValid,
      dmaTxActive' = if (stopTx) false else dmaTxActive,
      dmaRxActive' = if (stopRx) false else dmaRxActive,
      uafDetected' = uafDetected, crossDirBroken' = crossDirBroken, disableWhileRun' = disableWhileRun,
      witD1CbFini' = (witD1CbFini or stopTx or stopRx),
      witD2PreemptMidFini' = witD2PreemptMidFini, witD3FullDuplex' = witD3FullDuplex,
    }
  }

  action step = any {
    lowTxStart, lowTxFiniP1, lowTxFiniP2, lowTxReinit,
    highRxToggle, highToggleEnable,
    isrP1Tgl, isrP2Callback,
  }

  invariant invNoDmaUaf = not(uafDetected)
  invariant invNoCrossDirBreak = not(crossDirBroken)
  invariant invNoDisableWhileRun = not(disableWhileRun)

  invariant invAllConc =
    invNoDmaUaf
    and invNoCrossDirBreak
    and invNoDisableWhileRun

  invariant noWitD1CbFini = not(witD1CbFini)
  invariant noWitD2PreemptMidFini = not(witD2PreemptMidFini)
  invariant noWitD3FullDuplex = not(witD3FullDuplex)
}

module i2s_conc_current {
  import i2s_conc_core(MODE = "current").*
}

module i2s_conc_protected {
  import i2s_conc_core(MODE = "protected").*
}
