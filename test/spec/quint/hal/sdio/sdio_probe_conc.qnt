// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_sdio_probe_conc_fixed", "main": "sdio_probe_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_conc_current", "main": "sdio_probe_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 6"}]}
module sdio_probe_conc_core {
  const MODE: str   // "current" (0 vsf_protect in sdio_probe.c) | "fixed" (protected)

  // Single-core prioritized contexts: EDA_TIMER (prio 1, delay_ms callback) < ISR (prio 2, SDIO hardware IRQ)
  // sdio_probe.h:95-96 specifies caller calls vsf_sdio_probe_irqhandler(0, 0, NULL) from timer EDA when delay_ms > 0
  var edaPc: str    // "idle" | "in_handler_read" | "in_handler_write"
  var edaStateSnap: int
  var isrPc: str    // "idle" | "running"

  var probeSt: int  // 3 = SEND_OP_COND_APP, 4 = SEND_OP_COND, 5 = SEND_OP_COND_DONE, 9 = ALL_SEND_CID
  var delayMs: bool
  var hwCmdActive: bool

  var doubleInvokeRace: bool
  var stateCorruptBug: bool
  var witPreemptMidHandler: bool

  def canEdaRun: bool = (isrPc == "idle")

  action init = all {
    edaPc' = "idle", edaStateSnap' = 3,
    isrPc' = "idle",
    probeSt' = 3, delayMs' = true, hwCmdActive' = false,
    doubleInvokeRace' = false, stateCorruptBug' = false, witPreemptMidHandler' = false,
  }

  // EDA timer fires when delayMs == true: calls vsf_sdio_probe_irqhandler(0, 0, NULL)
  // [C:139-141, 324-326] unprotected in current: clears delay_ms, builds req, submits host_request, increments state
  action edaTimerP1Enter = all {
    canEdaRun, edaPc == "idle", delayMs,
    if (MODE == "current") all {
      edaPc' = "in_handler_write",
      edaStateSnap' = probeSt,
      delayMs' = false,
      hwCmdActive' = true, // host_request submitted -> ISR can now preempt before state++ or on stray IRQ!
      probeSt' = probeSt,
    } else all {
      // MODE == "fixed": vsf_protect(interrupt) wraps state update + request submission atomically
      edaPc' = "idle",
      edaStateSnap' = probeSt,
      delayMs' = false,
      hwCmdActive' = true,
      probeSt' = if (probeSt == 3) 4 else if (probeSt == 4) 5 else 9,
    },
    isrPc' = isrPc,
    doubleInvokeRace' = doubleInvokeRace,
    stateCorruptBug' = stateCorruptBug,
    witPreemptMidHandler' = witPreemptMidHandler,
  }

  action edaTimerP2Finish = {
    val corrupted = (probeSt != edaStateSnap)
    all {
      canEdaRun, edaPc == "in_handler_write",
      edaPc' = "idle", edaStateSnap' = edaStateSnap,
      isrPc' = isrPc,
      probeSt' = edaStateSnap + 1,
      delayMs' = delayMs,
      hwCmdActive' = hwCmdActive,
      doubleInvokeRace' = doubleInvokeRace,
      stateCorruptBug' = (stateCorruptBug or corrupted),
      witPreemptMidHandler' = witPreemptMidHandler,
    }
  }

  // SDIO hardware ISR preempts EDA whenever outside vsf_protect
  action isrFire = {
    val reentered = (edaPc != "idle")
    all {
      isrPc == "idle", hwCmdActive,
      edaPc' = edaPc, edaStateSnap' = edaStateSnap,
      isrPc' = "idle",
      probeSt' = if (probeSt == 3) 4 else if (probeSt == 4) 5 else 3,
      delayMs' = (probeSt == 5),
      hwCmdActive' = (probeSt != 5),
      doubleInvokeRace' = (doubleInvokeRace or reentered),
      stateCorruptBug' = stateCorruptBug,
      witPreemptMidHandler' = (witPreemptMidHandler or reentered),
    }
  }

  action step = any {
    edaTimerP1Enter,
    edaTimerP2Finish,
    isrFire,
  }

  invariant invNoDoubleInvokeRace = not(doubleInvokeRace)
  invariant invNoStateCorrupt = not(stateCorruptBug)
  invariant invAllConc = all { invNoDoubleInvokeRace, invNoStateCorrupt }
  invariant noWitPreemptMidHandler = not(witPreemptMidHandler)
}

module sdio_probe_conc_current {
  import sdio_probe_conc_core(MODE = "current").*
}

module sdio_probe_conc_fixed {
  import sdio_probe_conc_core(MODE = "fixed").*
}
