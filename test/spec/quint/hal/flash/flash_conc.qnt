// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_flash_conc_fixed", "main": "flash_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 5", "smoke": true}, {"id": "hal_flash_conc_current", "main": "flash_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_conc_mut_unmasked_cb", "main": "flash_conc_mut_unmasked_cb", "expect": "violation", "invariants": ["invNoUnmaskedCb"], "source": "HAL spec"}]}
module flash_conc_core {
  const MODE: str   // "current" (no vsf_protect in flash_common.c / flash_template.inc) | "fixed" (protected)

  // Single-core 3-priority contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  var lowPc: str    // "idle" | "op_p2" | "dis_p2"
  var lowOpType: str
  var highPc: str   // "idle" | "op_p2"
  var isrPc: str    // "idle" | "cb"
  var isrEv: str

  var devEnabled: bool
  var hwBusy: bool
  var hwOpOwner: int   // -1 = none, 0 = low, 1 = high, 2 = cb
  var hwRemSectors: int
  var userIrqEn: bool
  var hwIrqEn: bool

  var overwriteBug: bool
  var disableWhileActiveBug: bool
  var irqStallBug: bool
  var unmaskedCbBug: bool

  var witD1CbResubmit: bool
  var witD2PreemptOp: bool
  var witD4IrqToggle: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", lowOpType' = "none",
    highPc' = "idle",
    isrPc' = "idle", isrEv' = "none",
    devEnabled' = true,
    hwBusy' = false, hwOpOwner' = -1, hwRemSectors' = 0,
    userIrqEn' = true, hwIrqEn' = true,
    overwriteBug' = false, disableWhileActiveBug' = false,
    irqStallBug' = false, unmaskedCbBug' = false,
    witD1CbResubmit' = false, witD2PreemptOp' = false, witD4IrqToggle' = false,
  }

  // EDA_LOW submit phase 1: unprotected check of !hwBusy (flash_template.inc has 0 vsf_protect)
  action lowOpP1Check = {
    nondet opT = oneOf(Set("erase", "write"))
    nondet secs = oneOf(Set(1, 2))
    all {
      canLowRun, lowPc == "idle", devEnabled, not(hwBusy),
      if (MODE == "current") all {
        lowPc' = "op_p2", lowOpType' = opT,
        hwBusy' = hwBusy, hwOpOwner' = hwOpOwner, hwRemSectors' = hwRemSectors,
        hwIrqEn' = hwIrqEn,
      } else all {
        // MODE == "fixed": check + start atomic inside vsf_protect(interrupt)
        lowPc' = "idle", lowOpType' = "none",
        hwBusy' = true, hwOpOwner' = 0, hwRemSectors' = secs,
        hwIrqEn' = true,
      },
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      devEnabled' = devEnabled, userIrqEn' = userIrqEn,
      overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
      irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
      witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // EDA_LOW submit phase 2 (only in MODE == "current"): start hardware op after gap
  action lowOpP2Start = {
    nondet secs = oneOf(Set(1, 2))
    val badOverwrite = hwBusy
    val badDisabled = not(devEnabled)
    all {
      canLowRun, lowPc == "op_p2",
      lowPc' = "idle", lowOpType' = "none",
      highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
      devEnabled' = devEnabled,
      hwBusy' = true, hwOpOwner' = 0, hwRemSectors' = secs,
      userIrqEn' = userIrqEn,
      hwIrqEn' = userIrqEn,
      overwriteBug' = (overwriteBug or badOverwrite),
      disableWhileActiveBug' = (disableWhileActiveBug or badDisabled),
      irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
      witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // EDA_LOW disable phase 1: unprotected check !hwBusy then disable hardware
  action lowDisP1 = all {
    canLowRun, lowPc == "idle", devEnabled, not(hwBusy),
    if (MODE == "current") all {
      lowPc' = "dis_p2", devEnabled' = devEnabled,
    } else all {
      lowPc' = "idle", devEnabled' = false,
    },
    lowOpType' = lowOpType, highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
    hwBusy' = hwBusy, hwOpOwner' = hwOpOwner, hwRemSectors' = hwRemSectors,
    userIrqEn' = userIrqEn, hwIrqEn' = hwIrqEn,
    overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
    irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
    witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
  }

  action lowDisP2 = all {
    canLowRun, lowPc == "dis_p2",
    lowPc' = "idle", lowOpType' = lowOpType,
    highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
    devEnabled' = false,
    hwBusy' = hwBusy, hwOpOwner' = hwOpOwner, hwRemSectors' = hwRemSectors,
    userIrqEn' = userIrqEn, hwIrqEn' = hwIrqEn,
    overwriteBug' = overwriteBug,
    disableWhileActiveBug' = (disableWhileActiveBug or hwBusy),
    irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
    witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
  }

  action lowEnable = all {
    canLowRun, lowPc == "idle", not(devEnabled), not(hwBusy),
    lowPc' = "idle", lowOpType' = lowOpType,
    highPc' = highPc, isrPc' = isrPc, isrEv' = isrEv,
    devEnabled' = true,
    hwBusy' = hwBusy, hwOpOwner' = hwOpOwner, hwRemSectors' = hwRemSectors,
    userIrqEn' = userIrqEn, hwIrqEn' = hwIrqEn,
    overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
    irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
    witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
  }

  // EDA_HIGH can preempt EDA_LOW at any unprotected boundary
  action highSubmitOp = {
    nondet secs = oneOf(Set(1, 2))
    all {
      canHighRun, highPc == "idle", devEnabled, not(hwBusy),
      lowPc' = lowPc, lowOpType' = lowOpType,
      highPc' = "idle", isrPc' = isrPc, isrEv' = isrEv,
      devEnabled' = devEnabled,
      hwBusy' = true, hwOpOwner' = 1, hwRemSectors' = secs,
      userIrqEn' = userIrqEn,
      hwIrqEn' = if (MODE != "current") true else userIrqEn,
      overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
      irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
      witD1CbResubmit' = witD1CbResubmit,
      witD2PreemptOp' = (witD2PreemptOp or lowPc.in(Set("op_p2", "dis_p2"))),
      witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // EDA_HIGH toggles user IRQ mask (scenario D4)
  action highToggleIrq = {
    val nextUser = not(userIrqEn)
    val nextHw = if (MODE != "current") true else nextUser
    val stallNow = (MODE == "current") and hwBusy and hwRemSectors > 1 and not(nextHw)
    all {
      canHighRun, highPc == "idle",
      lowPc' = lowPc, lowOpType' = lowOpType,
      highPc' = "idle", isrPc' = isrPc, isrEv' = isrEv,
      devEnabled' = devEnabled,
      hwBusy' = hwBusy, hwOpOwner' = hwOpOwner, hwRemSectors' = hwRemSectors,
      userIrqEn' = nextUser, hwIrqEn' = nextHw,
      overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
      irqStallBug' = (irqStallBug or stallNow),
      unmaskedCbBug' = unmaskedCbBug,
      witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp,
      witD4IrqToggle' = true,
    }
  }

  // ISR preempts both EDA_LOW and EDA_HIGH
  action isrP1SectorDone = {
    val nextRem = hwRemSectors - 1
    val finished = (nextRem == 0)
    val deliver = finished and (if (MODE == "mut_unmasked_cb") true else userIrqEn)
    val badUnmaskedCb = deliver and not(userIrqEn)
    val stallMid = (MODE == "current") and not(finished) and not(hwIrqEn)
    all {
      isrPc == "idle", hwBusy, hwRemSectors > 0, hwIrqEn,
      lowPc' = lowPc, lowOpType' = lowOpType, highPc' = highPc,
      isrPc' = if (deliver) "cb" else "idle",
      isrEv' = if (deliver) "cpl" else "none",
      devEnabled' = devEnabled,
      hwBusy' = not(finished),
      hwOpOwner' = if (finished) -1 else hwOpOwner,
      hwRemSectors' = nextRem,
      userIrqEn' = userIrqEn, hwIrqEn' = hwIrqEn,
      overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
      irqStallBug' = (irqStallBug or stallMid),
      unmaskedCbBug' = (unmaskedCbBug or badUnmaskedCb),
      witD1CbResubmit' = witD1CbResubmit, witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  // Scenario D1: callback exits or resubmits next flash op
  action isrP2Callback = {
    nondet resubmit = oneOf(Set(false, true))
    val doResub = resubmit and devEnabled and not(hwBusy)
    all {
      isrPc == "cb",
      lowPc' = lowPc, lowOpType' = lowOpType, highPc' = highPc,
      isrPc' = "idle", isrEv' = "none",
      devEnabled' = devEnabled,
      hwBusy' = if (doResub) true else hwBusy,
      hwOpOwner' = if (doResub) 2 else hwOpOwner,
      hwRemSectors' = if (doResub) 1 else hwRemSectors,
      userIrqEn' = userIrqEn,
      hwIrqEn' = if (doResub and MODE != "current") true else hwIrqEn,
      overwriteBug' = overwriteBug, disableWhileActiveBug' = disableWhileActiveBug,
      irqStallBug' = irqStallBug, unmaskedCbBug' = unmaskedCbBug,
      witD1CbResubmit' = (witD1CbResubmit or doResub),
      witD2PreemptOp' = witD2PreemptOp, witD4IrqToggle' = witD4IrqToggle,
    }
  }

  action step = any {
    lowOpP1Check,
    lowOpP2Start,
    lowDisP1,
    lowDisP2,
    lowEnable,
    highSubmitOp,
    highToggleIrq,
    isrP1SectorDone,
    isrP2Callback,
  }

  invariant invNoConcurrentOverwrite = not(overwriteBug)
  invariant invNoDisableWhileActive = not(disableWhileActiveBug)
  invariant invNoIrqStall = not(irqStallBug)
  invariant invNoUnmaskedCb = not(unmaskedCbBug)
  invariant invAllConc = all {
    invNoConcurrentOverwrite,
    invNoDisableWhileActive,
    invNoIrqStall,
    invNoUnmaskedCb,
  }

  invariant noWitD1CbResubmit = not(witD1CbResubmit)
  invariant noWitD2PreemptOp = not(witD2PreemptOp)
  invariant noWitD4IrqToggle = not(witD4IrqToggle)
}

module flash_conc_current {
  import flash_conc_core(MODE = "current").*
}

module flash_conc_fixed {
  import flash_conc_core(MODE = "fixed").*
}

module flash_conc_mut_unmasked_cb {
  import flash_conc_core(MODE = "mut_unmasked_cb").*
}
