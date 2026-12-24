// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_adc_conc_protected", "main": "adc_conc_protected", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 2", "smoke": true}, {"id": "hal_adc_conc_current", "main": "adc_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 2"}]}
module adc_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  var lowPc: str
  var lowDesiredCh: int
  var highPc: str
  var isrPc: str

  var isEnabled: bool
  var irqCpl: bool
  var hwChCfg: int
  var hwActive: bool
  var hwOwner: int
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
    isrPc' = "idle",
    isEnabled' = true,
    irqCpl' = true,
    hwChCfg' = 1,
    hwActive' = false,
    hwOwner' = -1,
    bufOwned' = false,
    cfgHijacked' = false,
    disableWhileActive' = false,
    mutexViolated' = false,
    witD1CbResubmit' = false,
    witD1CbDisable' = false,
    witD2PreemptMidCfgReq' = false,
    witD4IrqToggle' = false,
  }

  // [C:adc_common.c:138-145] EDA_LOW phase 1: vsf_adc_channel_config (no vsf_protect in adc_common.c)
  action lowCfgStep = {
    nondet ch = oneOf(Set(1, 2))
    all {
      canLowRun, lowPc == "idle", isEnabled, not(hwActive),
      lowPc' = if (MODE == "protected") "idle" else "cfg_done",
      lowDesiredCh' = if (MODE == "protected") 0 else ch,
      highPc' = highPc, isrPc' = isrPc,
      isEnabled' = isEnabled, irqCpl' = irqCpl,
      hwChCfg' = ch,
      hwActive' = if (MODE == "protected") true else hwActive,
      hwOwner' = if (MODE == "protected") 0 else hwOwner,
      bufOwned' = if (MODE == "protected") true else bufOwned,
      cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:adc_common.c:147-154] EDA_LOW phase 2: vsf_adc_channel_request after unprotected gap
  action lowReqStep = {
    val hijacked = (hwChCfg != lowDesiredCh)
    val badDis = not(isEnabled)
    val badMutex = hwActive
    all {
      canLowRun, lowPc == "cfg_done",
      lowPc' = "idle", lowDesiredCh' = 0,
      highPc' = highPc, isrPc' = isrPc,
      isEnabled' = isEnabled, irqCpl' = irqCpl,
      hwChCfg' = hwChCfg,
      hwActive' = if (isEnabled) true else hwActive,
      hwOwner' = if (isEnabled) 0 else hwOwner,
      bufOwned' = if (isEnabled) true else bufOwned,
      cfgHijacked' = (cfgHijacked or (isEnabled and hijacked)),
      disableWhileActive' = (disableWhileActive or badDis),
      mutexViolated' = (mutexViolated or badMutex),
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:adc_common.c:129-145] EDA_HIGH preempts EDA_LOW to call channel_config or request_once
  action highCfgOrOnce = {
    nondet ch = oneOf(Set(1, 2))
    all {
      canHighRun, highPc == "idle", isEnabled, not(hwActive),
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc, isrPc' = isrPc,
      isEnabled' = isEnabled, irqCpl' = irqCpl,
      hwChCfg' = ch,
      hwActive' = true,
      hwOwner' = 1,
      bufOwned' = true,
      cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = (witD2PreemptMidCfgReq or lowPc == "cfg_done"),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:adc_common.c:75-82] EDA_HIGH calls vsf_adc_disable / vsf_adc_enable
  action highToggleEnable = {
    val nextEn = not(isEnabled)
    val badDis = isEnabled and hwActive and (MODE == "current")
    all {
      canHighRun, highPc == "idle",
      if (MODE == "protected" and isEnabled) not(hwActive) else true,
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc, isrPc' = isrPc,
      isEnabled' = nextEn, irqCpl' = irqCpl, hwChCfg' = hwChCfg,
      hwActive' = if (not(nextEn)) false else hwActive,
      hwOwner' = if (not(nextEn)) -1 else hwOwner,
      bufOwned' = if (not(nextEn) and MODE == "protected") false else bufOwned,
      cfgHijacked' = cfgHijacked,
      disableWhileActive' = (disableWhileActive or badDis),
      mutexViolated' = mutexViolated,
      witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
      witD2PreemptMidCfgReq' = (witD2PreemptMidCfgReq or lowPc == "cfg_done"),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // [C:adc_common.c:84-100] EDA_HIGH toggles IRQ mask
  action highToggleIrq = all {
    canHighRun, highPc == "idle",
    lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
    highPc' = highPc, isrPc' = isrPc,
    isEnabled' = isEnabled, irqCpl' = not(irqCpl), hwChCfg' = hwChCfg,
    hwActive' = hwActive, hwOwner' = hwOwner, bufOwned' = bufOwned,
    cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
    witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
    witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq,
    witD4IrqToggle' = true,
  }

  // ISR phase 1: conversion finishes, clears hwActive and releases buffer before callback
  action isrP1Finish = all {
    isrPc == "idle",
    isEnabled, hwActive,
    lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
    highPc' = highPc,
    isrPc' = if (irqCpl) "cb" else "idle",
    isEnabled' = isEnabled, irqCpl' = irqCpl, hwChCfg' = hwChCfg,
    hwActive' = false, hwOwner' = -1, bufOwned' = false,
    cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
    witD1CbResubmit' = witD1CbResubmit, witD1CbDisable' = witD1CbDisable,
    witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
  }

  // ISR phase 2: user callback (Scenario D1: noop / resubmit / disable)
  action isrP2Callback = {
    nondet cbAct = oneOf(Set("noop", "resubmit", "disable"))
    val doResub = (cbAct == "resubmit" and isEnabled and not(hwActive))
    val doDis = (cbAct == "disable" and isEnabled)
    all {
      isrPc == "cb",
      lowPc' = lowPc, lowDesiredCh' = lowDesiredCh,
      highPc' = highPc,
      isrPc' = "idle",
      isEnabled' = if (doDis) false else isEnabled,
      irqCpl' = irqCpl, hwChCfg' = hwChCfg,
      hwActive' = if (doResub) true else hwActive,
      hwOwner' = if (doResub) 2 else hwOwner,
      bufOwned' = if (doResub) true else bufOwned,
      cfgHijacked' = cfgHijacked, disableWhileActive' = disableWhileActive, mutexViolated' = mutexViolated,
      witD1CbResubmit' = (witD1CbResubmit or doResub),
      witD1CbDisable' = (witD1CbDisable or doDis),
      witD2PreemptMidCfgReq' = witD2PreemptMidCfgReq, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action step = any {
    lowCfgStep, lowReqStep,
    highCfgOrOnce, highToggleEnable, highToggleIrq,
    isrP1Finish, isrP2Callback,
  }

  invariant invNoCfgHijack = not(cfgHijacked)
  invariant invNoDisableWhileActive = not(disableWhileActive)
  invariant invHwMutex = not(mutexViolated)
  invariant invBufOwnerClean = (bufOwned == hwActive)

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

module adc_conc_current {
  import adc_conc_core(MODE = "current").*
}

module adc_conc_protected {
  import adc_conc_core(MODE = "protected").*
}
