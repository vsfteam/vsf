// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mreq_i2c_conc_fixed", "main": "mrequest_i2c_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 19 / HAL spec", "smoke": true}, {"id": "hal_mreq_i2c_conc_current", "main": "mrequest_i2c_conc_current", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 19 / HAL spec"}, {"id": "hal_mreq_i2c_conc_prio_int", "main": "mrequest_i2c_conc_prio_int", "expect": "pass", "invariants": ["invAllConc"], "source": "source/hal/driver/common/i2c/mrequest_i2c.c (priority lattice)", "smoke": true}, {"id": "hal_mreq_i2c_conc_prio_sched", "main": "mrequest_i2c_conc_prio_sched", "expect": "violation", "invariants": ["invAllConc"], "source": "source/hal/driver/common/i2c/mrequest_i2c.c (priority lattice)", "smoke": true}]}
module mrequest_i2c_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  // [C:mrequest_i2c.c] 全文件零 vsf_protect
  var lowPc: str
  var highPc: str
  var isrPc: str

  var bufCnt: int
  var bufIsRead: bool
  var wCnt: int
  var wRead: bool
  var hwState: str
  var userIrqCpl: bool
  var userIrqTx: bool

  var tornSubmit: bool
  var irqMaskLost: bool

  var witPreemptMidWrite: bool
  var witIrqRmwOverlap: bool
  var witIsrVsWrite: bool
  var irqPending: bool
  var enDuringDis: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle",
    // 第一段已在途（hwState="first"），用户正提交第二段（bufCnt=2 持有内部缓冲）
    bufCnt' = 2, bufIsRead' = false, wCnt' = 0, wRead' = false,
    hwState' = "first", userIrqCpl' = true, userIrqTx' = false,
    tornSubmit' = false, irqMaskLost' = false, irqPending' = false, enDuringDis' = false,
    witPreemptMidWrite' = false, witIrqRmwOverlap' = false, witIsrVsWrite' = false,
  }

  // [C:mrequest_i2c.c:225-228] lowR2a: write request.count (first of two field stores)
  action lowR2a = {
    nondet c = oneOf(1.to(3))
    all {
      canLowRun, lowPc == "idle", bufCnt != 0,
      lowPc' = "r2b",
      wCnt' = c,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      highPc' = highPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wRead' = wRead,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:225 area] lowR2b: write request.cmd (read flag) — current: separate store;
  // fixed: single atomic field-set done at r2a (r2b no-op)
  action lowR2b = {
    nondet rd = oneOf(Set(false, true))
    all {
      canLowRun, lowPc == "r2b",
      lowPc' = "idle",
      wRead' = if (MODE == "current_legacy") rd else wRead,
      bufIsRead' = if (MODE == "fixed") rd else bufIsRead,
      bufCnt' = if (MODE == "fixed") wCnt else bufCnt,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      highPc' = highPc, isrPc' = isrPc,
      wCnt' = wCnt,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = (witPreemptMidWrite or true),
      witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:154-162] EDA_HIGH irq_disable: read mask -> (interrupt window) -> write mask
  action highIrqDis = {
    val maskWas = userIrqCpl
    all {
      canHighRun, highPc == "idle",
      highPc' = "dis2",
      userIrqCpl' = userIrqCpl,
      irqPending' = maskWas, enDuringDis' = enDuringDis,
      lowPc' = lowPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite,
      witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:161] highIrqDis2: store cleared mask (may lose concurrent enable)
  action highIrqDis2 = {
    val lostEnable = (irqPending and (not(userIrqCpl)))
    all {
      canHighRun, highPc == "dis2",
      highPc' = "idle",
      userIrqCpl' = false,
      irqPending' = false, enDuringDis' = enDuringDis,
      lowPc' = lowPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit,
      irqMaskLost' = (irqMaskLost or lostEnable or enDuringDis),
      witPreemptMidWrite' = witPreemptMidWrite,
      witIrqRmwOverlap' = (witIrqRmwOverlap or lowPc != "idle"),
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:144-152] concurrent irq_enable from ISR-side reentry... single-step enable
  action actIrqEn = {
    all {
      if (MODE == "fixed") (highPc != "dis2") else true,
      userIrqCpl' = true,
      enDuringDis' = (enDuringDis or highPc == "dis2"),
      irqPending' = irqPending,
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:61] isrN1: next_handler reads request.{count,cmd} pair
  // (may tear vs LOW's two unprotected field stores)
  action isrN1 = {
    // LOW 处于两笔字段写之间（r2b）时 ISR 读到 (new count, old cmd) 撕裂对
    val tear = (MODE == "current_legacy" and lowPc == "r2b")
    all {
      isrPc == "idle", hwState == "first",
      isrPc' = "n2",
      tornSubmit' = (tornSubmit or tear),
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      lowPc' = lowPc, highPc' = highPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = (witIsrVsWrite or lowPc != "idle" or highPc != "idle"),
    }
  }

  // [C:mrequest_i2c.c:71-76] isrN2: submit second + memset request
  action isrN2 = {
    all {
      isrPc == "n2",
      isrPc' = "idle",
      hwState' = "second",
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      lowPc' = lowPc, highPc' = highPc,
      wCnt' = wCnt, wRead' = wRead,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  action step = any {
    lowR2a, lowR2b,
    highIrqDis, highIrqDis2, actIrqEn,
    isrN1, isrN2,
  }

  // [D2-MR] ISR 提交第二段时读到的 request 字段对必须一致（:225-228 两笔无保护写）
  invariant invNoTornSubmit = not(tornSubmit)
  // [D4-MR] irq_mask 的无保护 RMW 不得丢失并发使能位（:151/:161 vs :50）
  invariant invNoIrqMaskLost = not(irqMaskLost)

  invariant invAllConc =
    invNoTornSubmit
    and invNoIrqMaskLost

  // [WIT-CONC-1] 见证：request 两笔字段写之间被抢占可达
  invariant noWitPreemptMidWrite = not(witPreemptMidWrite)
  // [WIT-CONC-2] 见证：irq_mask RMW 与其他上下文重叠可达
  invariant noWitIrqRmwOverlap = not(witIrqRmwOverlap)
  // [WIT-CONC-3] 见证：ISR 与 request 写并发可达
  invariant noWitIsrVsWrite = not(witIsrVsWrite)
}

module mrequest_i2c_conc_current {
  import mrequest_i2c_conc_core(MODE = "current_legacy").*
}

module mrequest_i2c_conc_fixed {
  import mrequest_i2c_conc_core(MODE = "fixed").*
}

// Unified priority-lattice concurrency module:
// Replaces ad-hoc canLowRun/canHighRun booleans with canPreempt(p, curPrio, maskPrio),
// explicitly distinguishing PROTECT_MODE = "sched" (fails under HW ISR!) vs "int" (passes!).
module mrequest_i2c_conc_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const PROTECT_MODE: str

  var curPrio: int
  var maskPrio: int
  var lowPc: str
  var highPc: str
  var isrPc: str
  var lowSavedMask: int
  var highSavedPrio: int
  var highSavedMask: int
  var isrSavedPrio: int
  var isrSavedMask: int

  var bufCnt: int
  var bufIsRead: bool
  var wCnt: int
  var wRead: bool
  var hwState: str
  var userIrqCpl: bool
  var userIrqTx: bool

  var tornSubmit: bool
  var irqMaskLost: bool
  var irqPending: bool
  var enDuringDis: bool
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
    lowSavedMask' = PRIO_IDLE,
    highSavedPrio' = PRIO_IDLE, highSavedMask' = PRIO_IDLE,
    isrSavedPrio' = PRIO_IDLE, isrSavedMask' = PRIO_IDLE,
    bufCnt' = 2, bufIsRead' = false, wCnt' = 0, wRead' = false,
    hwState' = "first", userIrqCpl' = true, userIrqTx' = false,
    tornSubmit' = false, irqMaskLost' = false, irqPending' = false, enDuringDis' = false,
    witIsrPreemptSched' = false,
  }

  // EDA_LOW request_transfer phase 1: enter protect & write request.count
  action lowR2a = {
    nondet c = oneOf(1.to(3))
    all {
      canEnter(PRIO_EDA_LOW, lowPc), bufCnt != 0,
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = "r2b",
      wCnt' = c,
      highPc' = highPc, isrPc' = isrPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wRead' = wRead,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  // EDA_LOW request_transfer phase 2: write request.cmd & exit protect
  action lowR2b = {
    nondet rd = oneOf(Set(false, true))
    all {
      canCont(PRIO_EDA_LOW, lowPc), lowPc == "r2b",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      wRead' = rd,
      bufIsRead' = rd,
      bufCnt' = wCnt,
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, isrPc' = isrPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      wCnt' = wCnt,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  // EDA_HIGH irq_disable phase 1: enter protect & read irq mask
  action highIrqDis = {
    val maskWas = userIrqCpl
    all {
      canEnter(PRIO_EDA_HIGH, highPc),
      curPrio' = PRIO_EDA_HIGH,
      maskPrio' = enterProtect(maskPrio),
      highSavedPrio' = curPrio,
      highSavedMask' = maskPrio,
      highPc' = "dis2",
      irqPending' = maskWas, enDuringDis' = enDuringDis,
      userIrqCpl' = userIrqCpl,
      lowPc' = lowPc, isrPc' = isrPc, lowSavedMask' = lowSavedMask,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  // EDA_HIGH irq_disable phase 2: write cleared mask & exit protect
  action highIrqDis2 = {
    val lostEnable = (irqPending and not(userIrqCpl))
    all {
      canCont(PRIO_EDA_HIGH, highPc), highPc == "dis2",
      curPrio' = highSavedPrio,
      maskPrio' = highSavedMask,
      highPc' = "idle",
      userIrqCpl' = false,
      irqPending' = false, enDuringDis' = enDuringDis,
      lowPc' = lowPc, isrPc' = isrPc, lowSavedMask' = lowSavedMask,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit,
      irqMaskLost' = (irqMaskLost or lostEnable or enDuringDis),
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  // HW ISR (PRIO_HW_ISR = 3 > PRIO_SCHED_MAX = 2) irq_enable:
  // Preempts highIrqDis under PROTECT_SCHED, blocked under PROTECT_INT!
  action actIsrIrqEn = {
    all {
      canEnter(PRIO_HW_ISR, isrPc),
      userIrqCpl' = true,
      enDuringDis' = (enDuringDis or highPc == "dis2"),
      witIsrPreemptSched' = (witIsrPreemptSched or highPc == "dis2"),
      curPrio' = curPrio, maskPrio' = maskPrio,
      irqPending' = irqPending,
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc,
      lowSavedMask' = lowSavedMask,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
    }
  }

  // HW ISR next_handler phase 1 (PRIO_HW_ISR = 3):
  // Preempts lowR2a..lowR2b under PROTECT_SCHED -> tornSubmit! Blocked under PROTECT_INT!
  action isrN1 = {
    val tear = (lowPc == "r2b")
    all {
      canEnter(PRIO_HW_ISR, isrPc), hwState == "first",
      curPrio' = PRIO_HW_ISR,
      maskPrio' = maskPrio,
      isrSavedPrio' = curPrio,
      isrSavedMask' = maskPrio,
      isrPc' = "n2",
      tornSubmit' = (tornSubmit or tear),
      witIsrPreemptSched' = (witIsrPreemptSched or tear),
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      lowPc' = lowPc, highPc' = highPc, lowSavedMask' = lowSavedMask,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      irqMaskLost' = irqMaskLost,
    }
  }

  // HW ISR next_handler phase 2: commit second segment & return from interrupt
  action isrN2 = {
    all {
      canCont(PRIO_HW_ISR, isrPc), isrPc == "n2",
      curPrio' = isrSavedPrio,
      maskPrio' = isrSavedMask,
      isrPc' = "idle",
      hwState' = "second",
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      lowPc' = lowPc, highPc' = highPc, lowSavedMask' = lowSavedMask,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      wCnt' = wCnt, wRead' = wRead,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witIsrPreemptSched' = witIsrPreemptSched,
    }
  }

  action step = any {
    lowR2a, lowR2b,
    highIrqDis, highIrqDis2, actIsrIrqEn,
    isrN1, isrN2,
  }

  invariant invNoTornSubmit = not(tornSubmit)
  invariant invNoIrqMaskLost = not(irqMaskLost)
  invariant invPrioDiscipline =
    (curPrio == PRIO_IDLE) implies (lowPc == "idle" and highPc == "idle" and isrPc == "idle" and maskPrio == PRIO_IDLE)

  invariant invAllConc =
    invNoTornSubmit and invNoIrqMaskLost and invPrioDiscipline

  val witnessIsrPreemptSched = witIsrPreemptSched
}

// PROTECT_SCHED: fails under HW ISR (PRIO_HW_ISR > PRIO_SCHED_MAX)!
module mrequest_i2c_conc_prio_sched {
  import mrequest_i2c_conc_prio_core(PROTECT_MODE = "sched").*
}

// PROTECT_INT: passes against HW ISR (PRIO_INT_MAX blocks PRIO_HW_ISR)!
module mrequest_i2c_conc_prio_int {
  import mrequest_i2c_conc_prio_core(PROTECT_MODE = "int").*
}
