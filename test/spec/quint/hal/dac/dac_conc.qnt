// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_dac_conc_protected", "main": "dac_conc_protected", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 3", "smoke": true}, {"id": "hal_dac_conc_current", "main": "dac_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 3"}]}
module dac_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  var lowPc: str
  var lowDesiredCh: int
  var highPc: str
  var isrPc: str
  var isrEv: str

  var isEnabled: bool
  var irqCpl: bool
  var irqIdle: bool
  var hwChCfg: int
  var hwPhase: str
  var bufOwned: bool

  var cfgHijacked: bool
  var disableWhileActive: bool
  var mutexViolated: bool

  var witD1CbResubmit: bool
  var witD1CbDisable: bool
  var witD2PreemptMidCfgReq: bool
  var witD4IrqToggle: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", lowDesiredCh' = 0,
    highPc' = "idle",
    isrPc' = "idle", isrEv' = "none",
    isEnabled' = true,
    irqCpl' = true,
    irqIdle' = true,
    hwChCfg' = 1,
    hwPhase' = "idle",
    bufOwned' = false,
    cfgHijacked' = false,
    disableWhileActive' = false,
    mutexViolated' = false,
    witD1CbResubmit' = false,
    witD1CbDisable' = false,
    witD2PreemptMidCfgReq' = false,
    witD4IrqToggle' = false,
  }

  // [C:dac_common.c:138-145] EDA_LOW phase 1: vsf_dac_channel_config (no vsf_protect in dac_common.c)
  action lowCfgStep = {
    nondet ch = oneOf(Set(1, 2))
    all {
      canLowRun, lowPc == "idle", isEnabled, hwPhase == "idle",
      lowPc' = if (MODE == "protected") "idle" else "cfg_done",
      lowDesiredCh' = if (MODE == "protected") 0 else ch,
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      isEnabled' = isEnabled, irqCpl' = irqCpl, irqIdle' = irqIdle,
      hwChCfg' = ch,
      hwPhase' = if (MODE == "protected") "active" else hwPhase,
      bufOwned' = if (MODE == "protected") true else bufOwned,
      cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:dac_common.c:147-154] EDA_LOW phase 2: vsf_dac_channel_request after unprotected gap
  action lowReqStep = {
    val hijacked = (hwChCfg != lowDesiredCh)
    val badDis = not(isEnabled)
    val badMutex = (hwPhase != "idle")
    all {
      canLowRun, lowPc == "cfg_done",
      lowPc' = "idle", lowDesiredCh' = 0,
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      isEnabled' = isEnabled, irqCpl' = irqCpl, irqIdle' = irqIdle,
      hwChCfg' = hwChCfg,
      hwPhase' = if (isEnabled) "active" else hwPhase,
      bufOwned' = if (isEnabled) true else bufOwned,
      cfgHijacked' = (cfgHijacked or (isEnabled and hijacked)),
      disableWhileActive' = (disableWhileActive or badDis),
      mutexViolated' = (mutexViolated or badMutex),
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:dac_common.c:129-145] EDA_HIGH preempts EDA_LOW for channel_request_once
  action highRequestOnce = {
    nondet ch = oneOf(Set(1, 2))
    all {
      canHighRun, highPc == "idle", isEnabled, hwPhase == "idle",
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      isEnabled' = isEnabled, irqCpl' = irqCpl, irqIdle' = irqIdle,
      hwChCfg' = ch,
      hwPhase' = "active",
      bufOwned' = false,
      cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = (witD2PreemptMidCfgReq or lowPc == "cfg_done"),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:dac_common.c:75-82] EDA_HIGH calls vsf_dac_disable / vsf_dac_enable
  action highToggleEnable = {
    val nextEn = not(isEnabled)
    val badDis = isEnabled and (hwPhase != "idle") and (MODE == "current")
    all {
      canHighRun, highPc == "idle",
      if (MODE == "protected" and isEnabled) hwPhase == "idle" else true,
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      isEnabled' = nextEn, irqCpl' = irqCpl, irqIdle' = irqIdle, hwChCfg' = hwChCfg,
      hwPhase' = if (not(nextEn)) "idle" else hwPhase,
      bufOwned' = if (not(nextEn) and MODE == "protected") false else bufOwned,
      cfgHijacked' = cfgHijacked,
      disableWhileActive' = (disableWhileActive or badDis),
      mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = (witD2PreemptMidCfgReq or lowPc == "cfg_done"),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:dac_common.c:84-100] EDA_HIGH toggles IRQ masks
  action highToggleIrq = {
    nondet which = oneOf(Set("cpl", "idle"))
    all {
      canHighRun, highPc == "idle",
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      isEnabled' = isEnabled,
      irqCpl' = if (which == "cpl") not(irqCpl) else irqCpl,
      irqIdle' = if (which == "idle") not(irqIdle) else irqIdle,
      hwChCfg' = hwChCfg, hwPhase' = hwPhase, bufOwned' = bufOwned,
      cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq,
      witD4IrqToggle' = true,
    }
  }

  // ISR phase 1a: DMA/transfer complete (CPL) releases buffer, enters settling
  action isrP1Cpl = all {
    isrPc == "idle",
    isEnabled, hwPhase == "active",
    lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
    highPc' = highPc,
    isrPc' = if (irqCpl) "cb" else "idle",
    isrEv' = if (irqCpl) "cpl" else "none",
    isEnabled' = isEnabled, irqCpl' = irqCpl, irqIdle' = irqIdle, hwChCfg' = hwChCfg,
    hwPhase' = "settling", bufOwned' = false,
    cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
    witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
    witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
  }

  // ISR phase 1b: output settled (IDLE)
  action isrP1Idle = all {
    isrPc == "idle",
    isEnabled, hwPhase == "settling",
    lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
    highPc' = highPc,
    isrPc' = if (irqIdle) "cb" else "idle",
    isrEv' = if (irqIdle) "idle" else "none",
    isEnabled' = isEnabled, irqCpl' = irqCpl, irqIdle' = irqIdle, hwChCfg' = hwChCfg,
    hwPhase' = "idle", bufOwned' = false,
    cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
    witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
    witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
  }

  // ISR phase 2: user callback (Scenario D1: noop / resubmit / disable)
  action isrP2Callback = {
    nondet cbAct = oneOf(Set("noop", "resubmit", "disable"))
    val doResub = (cbAct == "resubmit" and isEnabled and hwPhase == "idle")
    val doDis = (cbAct == "disable" and isEnabled and (if (MODE == "protected") hwPhase == "idle" else true))
    val badDis = doDis and (hwPhase != "idle")
    all {
      isrPc == "cb",
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc,
      isrPc' = "idle", isrEv' = "none",
      isEnabled' = if (doDis) false else isEnabled,
      irqCpl' = irqCpl, irqIdle' = irqIdle, hwChCfg' = hwChCfg,
      hwPhase' = if (doResub) "active" else if (doDis) "idle" else hwPhase,
      bufOwned' = if (doResub) true else if (doDis) false else bufOwned,
      cfgHijacked' = cfgHijacked,
      disableWhileActive' = (disableWhileActive or badDis),
      mutexViolated' = mutexViolated,
      witD1CbResubmit' = (witD1CbResubmit or doResub),
      witD1CbDisable' = (witD1CbDisable or doDis),
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action step = any {
    lowCfgStep, lowReqStep,
    highRequestOnce, highToggleEnable, highToggleIrq,
    isrP1Cpl, isrP1Idle, isrP2Callback,
  }

  invariant invNoCfgHijack = not(cfgHijacked)
  invariant invNoDisableWhileActive = not(disableWhileActive)
  invariant invHwMutex = not(mutexViolated)
  invariant invBufOwnerClean = (bufOwned implies hwPhase == "active")

  invariant invAllConc =
    invNoCfgHijack
    and invNoDisableWhileActive
    and invHwMutex
    and invBufOwnerClean

  invariant noWitD1CbResubmit = not(witD1CbResubmit)
  invariant noWitD1CbDisable = not(witD1CbDisable)
  invariant noWitD2PreemptMidCfgReq = not(witD2PreemptMidCfgReq)
  invariant noWitD4IrqToggle = not(witD4IrqToggle)
}

module dac_conc_current {
  import dac_conc_core(MODE = "current").*
}

module dac_conc_protected {
  import dac_conc_core(MODE = "protected").*
}
