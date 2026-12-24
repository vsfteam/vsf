// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_callback_timer_prio_int", "main": "vsf_callback_timer_prio_int", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (callback_timer priority lattice)", "smoke": true}, {"id": "vsf_callback_timer_prio_sched_no_isr", "main": "vsf_callback_timer_prio_sched_no_isr", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (callback_timer priority lattice)"}, {"id": "vsf_callback_timer_prio_m_sched_hw_isr", "main": "vsf_callback_timer_prio_m_sched_hw_isr", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (callback_timer priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF callback_timer (vsf_eda_timer.c / vsf_eda.c).
// Models vsf_protect_sched() vs vsf_protect_int() around callback_timq_insert / remove and add_due_isr (PRIO_HW_ISR):
//   - PROTECT_MODE="int" + ALLOW_HW_ISR=true -> SAFE (PRIO_INT_MAX blocks HW ISR during timq mutation)
//   - PROTECT_MODE="sched" + ALLOW_HW_ISR=false -> SAFE (PRIO_SCHED_MAX blocks EDA_HIGH; matches ISR disabled)
//   - PROTECT_MODE="sched" + ALLOW_HW_ISR=true -> VIOLATION (HW ISR preempts mid-callback_timq_insert!)
module vsf_callback_timer_prio_core {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"

  const PROTECT_MODE: str
  const ALLOW_HW_ISR: bool

  pure val TIMERS = 0.to(1)
  pure val MAX_ADDS = 2

  type Tmr = {
    dueSet: bool,
    inTimq: bool,
    inDone: bool,
    addReq: bool,
    addCount: int,
    firedCount: int,
    cancelledCount: int,
  }

  var curPrio: int
  var maskPrio: int

  var lowPc: str
  var lowTarget: int
  var lowSavedMask: int
  var highPc: str
  var highSavedPrio: int
  var highSavedMask: int

  var tmrs: int -> Tmr
  var timqUpdating: bool
  var timqCorrupted: bool
  var witIsrPreemptInsert: bool

  pure val idleTmr: Tmr = {
    dueSet: false, inTimq: false, inDone: false, addReq: false,
    addCount: 0, firedCount: 0, cancelledCount: 0,
  }

  pure def enterCallbackProtect(m: int): int =
    if (PROTECT_MODE == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  def canEnter(p: int, pc: str): bool =
    pc == "idle" and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    lowPc' = "idle",
    lowTarget' = -1,
    lowSavedMask' = PRIO_IDLE,
    highPc' = "idle",
    highSavedPrio' = PRIO_IDLE,
    highSavedMask' = PRIO_IDLE,
    tmrs' = TIMERS.mapBy(_ => idleTmr),
    timqUpdating' = false,
    timqCorrupted' = false,
    witIsrPreemptInsert' = false,
  }

  // [C:vsf_eda_timer.c:308-313] add_due phase 1: protect + set due + begin callback_timq_insert
  action lowAddDueEnter(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      tm.addCount < MAX_ADDS,
      not(tm.dueSet), not(tm.inTimq), not(tm.inDone), not(tm.addReq),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterCallbackProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = "insert_crit",
      lowTarget' = t,
      timqUpdating' = true,
      tmrs' = tmrs.set(t, { ...tm, dueSet: true, addCount: tm.addCount + 1 }),
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqCorrupted' = timqCorrupted, witIsrPreemptInsert' = witIsrPreemptInsert,
    }
  }

  // [C:vsf_eda_timer.c:313-324] add_due phase 2: finish callback_timq_insert + unprotect
  action lowAddDueFinish = {
    val t = lowTarget
    val tm = tmrs.get(t)
    val torn = not(tm.dueSet) or tm.inTimq or tm.addReq
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "insert_crit",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      lowTarget' = -1,
      timqUpdating' = false,
      tmrs' = tmrs.set(t, { ...tm, inTimq: true }),
      timqCorrupted' = (timqCorrupted or torn),
      lowSavedMask' = lowSavedMask, highPc' = highPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      witIsrPreemptInsert' = witIsrPreemptInsert,
    }
  }

  // [C:vsf_eda_timer.c:335-346] High-priority EDA (PRIO_EDA_HIGH <= PRIO_SCHED_MAX) remove
  action highRemove(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      canEnter(PRIO_EDA_HIGH, highPc),
      tm.dueSet and (tm.inTimq or tm.addReq),
      tmrs' = tmrs.set(t, { ...tm, dueSet: false, inTimq: false, addReq: false,
        cancelledCount: tm.cancelledCount + 1 }),
      timqCorrupted' = (timqCorrupted or timqUpdating),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowTarget' = lowTarget, lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqUpdating' = timqUpdating, witIsrPreemptInsert' = witIsrPreemptInsert,
    }
  }

  // [C:vsf_eda_timer.c:351-361] HW ISR (PRIO_HW_ISR) add_due_isr:
  // Checks timer->due == 0, sets timer->due = due, posts VSF_KERNEL_EVT_CALLBACK_TIMER_ADD.
  // Under protect_sched, PRIO_HW_ISR > PRIO_SCHED_MAX preempts callback_timq_insert / remove!
  action isrAddDue(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      ALLOW_HW_ISR,
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      tm.addCount < MAX_ADDS,
      not(tm.dueSet), not(tm.inDone), not(tm.addReq),
      tmrs' = tmrs.set(t, { ...tm, dueSet: true, addReq: true, addCount: tm.addCount + 1 }),
      timqCorrupted' = (timqCorrupted or timqUpdating),
      witIsrPreemptInsert' = (witIsrPreemptInsert or timqUpdating),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowTarget' = lowTarget, lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqUpdating' = timqUpdating,
    }
  }

  // [C:vsf_eda_timer.c:370-373] HW ISR remove_isr: touches callback_timq under __vsf_callback_timer_protect()
  action isrRemove(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      ALLOW_HW_ISR,
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      tm.dueSet and (tm.inTimq or tm.addReq),
      tmrs' = tmrs.set(t, { ...tm, dueSet: false, inTimq: false, addReq: false,
        cancelledCount: tm.cancelledCount + 1 }),
      timqCorrupted' = (timqCorrupted or timqUpdating),
      witIsrPreemptInsert' = (witIsrPreemptInsert or timqUpdating),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowTarget' = lowTarget, lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqUpdating' = timqUpdating,
    }
  }

  // [C:vsf_eda.c:1113-1130] Kernel task processes VSF_KERNEL_EVT_CALLBACK_TIMER_ADD
  action kernelAddReq(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      curPrio == PRIO_IDLE,
      tm.addReq,
      tmrs' = tmrs.set(t, { ...tm, addReq: false, inTimq: true }),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowTarget' = lowTarget, lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqUpdating' = timqUpdating, timqCorrupted' = timqCorrupted,
      witIsrPreemptInsert' = witIsrPreemptInsert,
    }
  }

  // [C:vsf_eda.c:1042-1058] Kernel task drains due timer from callback_timq to done queue
  action kernelDrain(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      curPrio == PRIO_IDLE,
      tm.inTimq,
      tmrs' = tmrs.set(t, { ...tm, inTimq: false, inDone: true }),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowTarget' = lowTarget, lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqUpdating' = timqUpdating, timqCorrupted' = timqCorrupted,
      witIsrPreemptInsert' = witIsrPreemptInsert,
    }
  }

  // [C:vsf_eda.c:1098-1109] Kernel task fires on_timer callback from done queue
  action kernelFire(t: int): bool = {
    val tm = tmrs.get(t)
    all {
      curPrio == PRIO_IDLE,
      tm.inDone,
      tmrs' = tmrs.set(t, { ...tm, dueSet: false, inDone: false, firedCount: tm.firedCount + 1 }),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowTarget' = lowTarget, lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      timqUpdating' = timqUpdating, timqCorrupted' = timqCorrupted,
      witIsrPreemptInsert' = witIsrPreemptInsert,
    }
  }

  action step = any {
    lowAddDueEnter(0), lowAddDueEnter(1),
    lowAddDueFinish,
    highRemove(0), highRemove(1),
    isrAddDue(0), isrAddDue(1),
    isrRemove(0), isrRemove(1),
    kernelAddReq(0), kernelAddReq(1),
    kernelDrain(0), kernelDrain(1),
    kernelFire(0), kernelFire(1),
  }

  pure def activeInFlight(tm: Tmr): int =
    (if (tm.inTimq) 1 else 0) + (if (tm.inDone) 1 else 0) + (if (tm.addReq) 1 else 0)

  invariant invTimqAtomic = not(timqCorrupted)

  invariant invTimerConservation = TIMERS.forall(t => {
    val tm = tmrs.get(t)
    val inPendingInsert = (lowPc == "insert_crit" and lowTarget == t)
    all {
      not(tm.inTimq and tm.inDone),
      not(tm.inTimq and tm.addReq),
      not(tm.inDone and tm.addReq),
      tm.addCount == tm.firedCount + tm.cancelledCount + activeInFlight(tm) + (if (inPendingInsert) 1 else 0),
    }
  })

  invariant invPrioDiscipline =
    (curPrio == PRIO_IDLE) implies (lowPc == "idle" and maskPrio == PRIO_IDLE and not(timqUpdating))

  invariant invAll = all {
    invTimqAtomic,
    invTimerConservation,
    invPrioDiscipline,
  }

  val witnessIsrPreemptInsert = witIsrPreemptInsert
}

// Positive 1: vsf_protect_int() protects callback_timq_insert against HW ISR (PRIO_HW_ISR)
module vsf_callback_timer_prio_int {
  import vsf_callback_timer_prio_core(PROTECT_MODE = "int", ALLOW_HW_ISR = true).*
}

// Positive 2: vsf_protect_sched() is safe when HW ISR is disabled (callers <= PRIO_SCHED_MAX)
module vsf_callback_timer_prio_sched_no_isr {
  import vsf_callback_timer_prio_core(PROTECT_MODE = "sched", ALLOW_HW_ISR = false).*
}

// Negative mutation: vsf_protect_sched() with HW ISR (PRIO_HW_ISR) enabled -> race on callback_timq_insert!
module vsf_callback_timer_prio_m_sched_hw_isr {
  import vsf_callback_timer_prio_core(PROTECT_MODE = "sched", ALLOW_HW_ISR = true).*
}
