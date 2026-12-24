// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_eda_bmpevt_prio_sched_no_isr", "main": "vsf_eda_bmpevt_prio_sched_no_isr", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (bmpevt priority lattice)"}, {"id": "vsf_eda_bmpevt_prio_int_hw_isr", "main": "vsf_eda_bmpevt_prio_int_hw_isr", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (bmpevt priority lattice)", "smoke": true}, {"id": "vsf_eda_bmpevt_prio_m_sched_hw_isr", "main": "vsf_eda_bmpevt_prio_m_sched_hw_isr", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (bmpevt priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF bitmap events (vsf_eda_bmpevt.c).
// Models curPrio/maskPrio and splits set/pend/cancel across vsf_protect_sched() vs vsf_protect_int():
//   - Callers <= PRIO_SCHED_MAX with vsf_protect_sched() -> SAFE (preemption only outside protect)
//   - HW ISR (PRIO_HW_ISR > PRIO_SCHED_MAX) with vsf_protect_int() -> SAFE
//   - HW ISR calling vsf_eda_bmpevt_set() under vsf_protect_sched() -> VIOLATION
module vsf_eda_bmpevt_prio_core {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"

  const PROTECT_MODE: str
  const CALLER_ISR_PRIO: int

  pure val BITS = Set(0, 1)
  pure val MASKS = Set(Set(0), Set(1), Set(0, 1))

  var curPrio: int
  var maskPrio: int

  var lowPc: str
  var highPc: str
  var lowSavedMask: int
  var highSavedPrio: int
  var highSavedMask: int

  var value: Set[int]
  var cancelled: Set[int]
  var pending: Set[int]
  var isPolling: bool
  var isToRepoll: bool

  var lowSnapVal: Set[int]
  var lowSnapMask: Set[int]
  var highSnapVal: Set[int]
  var highSnapMask: Set[int]

  var lostBitUpdate: bool
  var lostCancelUpdate: bool
  var tornPendPoll: bool
  var witPreemptOutsideCrit: bool
  var witIsrPreemptCrit: bool

  pure def enterProtect(m: int): int =
    if (PROTECT_MODE == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  def canEnter(p: int, pc: str): bool =
    pc == "idle" and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  pure def pollStartState(curPolling: bool, curRepoll: bool, hasPend: bool): { polling: bool, repoll: bool } =
    if (not(hasPend)) { polling: curPolling, repoll: curRepoll }
    else if (curPolling) { polling: true, repoll: true }
    else { polling: true, repoll: curRepoll }

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    lowPc' = "idle",
    highPc' = "idle",
    lowSavedMask' = PRIO_IDLE,
    highSavedPrio' = PRIO_IDLE,
    highSavedMask' = PRIO_IDLE,
    value' = Set(),
    cancelled' = Set(),
    pending' = Set(),
    isPolling' = false,
    isToRepoll' = false,
    lowSnapVal' = Set(),
    lowSnapMask' = Set(),
    highSnapVal' = Set(),
    highSnapMask' = Set(),
    lostBitUpdate' = false,
    lostCancelUpdate' = false,
    tornPendPoll' = false,
    witPreemptOutsideCrit' = false,
    witIsrPreemptCrit' = false,
  }

  // [C:vsf_eda_bmpevt.c:343-345] EDA_LOW vsf_eda_bmpevt_set phase 1: enter protect & read value
  action lowSetEnter = {
    nondet m = oneOf(MASKS)
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = "set_rmw",
      lowSnapVal' = value,
      lowSnapMask' = m,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      value' = value, cancelled' = cancelled, pending' = pending,
      isPolling' = isPolling, isToRepoll' = isToRepoll,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
      tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit,
      witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // [C:vsf_eda_bmpevt.c:344-345] EDA_LOW vsf_eda_bmpevt_set phase 2: write value & unprotect (before poll_start)
  action lowSetCommit = {
    val nextVal = lowSnapVal.union(lowSnapMask)
    val lost = not(value.subseteq(nextVal))
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "set_rmw",
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = lowSavedMask,
      lowPc' = "set_post_unprot",
      value' = nextVal,
      lostBitUpdate' = (lostBitUpdate or lost),
      lowSavedMask' = lowSavedMask, highPc' = highPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      cancelled' = cancelled, pending' = pending,
      isPolling' = isPolling, isToRepoll' = isToRepoll,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostCancelUpdate' = lostCancelUpdate, tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // [C:vsf_eda_bmpevt.c:347 -> 263-270] EDA_LOW __vsf_eda_bmpevt_poll_start
  action lowPostPollStart = {
    val ps = pollStartState(isPolling, isToRepoll, pending.size() > 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      (lowPc == "set_post_unprot" or lowPc == "pend_post_unprot"),
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      isPolling' = ps.polling,
      isToRepoll' = ps.repoll,
      lowSavedMask' = lowSavedMask, highPc' = highPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      value' = value, cancelled' = cancelled, pending' = pending,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
      tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // [C:vsf_eda_bmpevt.c:372-376] EDA_LOW vsf_eda_bmpevt_pend phase 1: enter protect & check cancelled
  action lowPendEnter = {
    nondet m = oneOf(MASKS)
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      not(0.in(pending)),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = "pend_crit",
      lowSnapVal' = value,
      lowSnapMask' = m,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      value' = value, cancelled' = cancelled, pending' = pending,
      isPolling' = isPolling, isToRepoll' = isToRepoll,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
      tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // [C:vsf_eda_bmpevt.c:378-380] EDA_LOW vsf_eda_bmpevt_pend phase 2: enqueue & unprotect
  action lowPendCommit = {
    val isCanc = lowSnapMask.intersect(cancelled).size() > 0
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "pend_crit",
      curPrio' = if (isCanc) PRIO_IDLE else PRIO_EDA_LOW,
      maskPrio' = lowSavedMask,
      lowPc' = if (isCanc) "idle" else "pend_post_unprot",
      pending' = if (isCanc) pending else pending.union(Set(0)),
      lowSavedMask' = lowSavedMask, highPc' = highPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      value' = value, cancelled' = cancelled,
      isPolling' = isPolling, isToRepoll' = isToRepoll,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
      tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // [C:vsf_eda_bmpevt.c:330-334] EDA_LOW vsf_eda_bmpevt_cancel phase 1 & 2
  action lowCancelEnter = {
    nondet m = oneOf(MASKS)
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = "cancel_rmw",
      lowSnapVal' = cancelled,
      lowSnapMask' = m,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      value' = value, cancelled' = cancelled, pending' = pending,
      isPolling' = isPolling, isToRepoll' = isToRepoll,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
      tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  action lowCancelCommit = {
    val nextCanc = lowSnapVal.union(lowSnapMask)
    val lost = not(cancelled.subseteq(nextCanc))
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "cancel_rmw",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      cancelled' = nextCanc,
      pending' = pending.exclude(Set(0)),
      lostCancelUpdate' = (lostCancelUpdate or lost),
      lowSavedMask' = lowSavedMask, highPc' = highPc,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      value' = value, isPolling' = isPolling, isToRepoll' = isToRepoll,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // EDA_HIGH (PRIO_EDA_HIGH = 2 <= PRIO_SCHED_MAX): blocked inside protect_sched, allowed outside!
  action highSetEnter = {
    nondet m = oneOf(MASKS)
    all {
      canEnter(PRIO_EDA_HIGH, highPc),
      curPrio' = PRIO_EDA_HIGH,
      maskPrio' = enterProtect(maskPrio),
      highSavedPrio' = curPrio,
      highSavedMask' = maskPrio,
      highPc' = "set_rmw",
      highSnapVal' = value,
      highSnapMask' = m,
      witPreemptOutsideCrit' = (witPreemptOutsideCrit or lowPc != "idle"),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      value' = value, cancelled' = cancelled, pending' = pending,
      isPolling' = isPolling, isToRepoll' = isToRepoll,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
      tornPendPoll' = tornPendPoll, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  action highSetCommit = {
    val nextVal = highSnapVal.union(highSnapMask)
    val lost = not(value.subseteq(nextVal))
    val ps = pollStartState(isPolling, isToRepoll, pending.size() > 0)
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "set_rmw",
      curPrio' = highSavedPrio,
      maskPrio' = highSavedMask,
      highPc' = "idle",
      value' = nextVal,
      isPolling' = ps.polling,
      isToRepoll' = ps.repoll,
      lostBitUpdate' = (lostBitUpdate or lost),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      cancelled' = cancelled, pending' = pending,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostCancelUpdate' = lostCancelUpdate, tornPendPoll' = tornPendPoll,
      witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
    }
  }

  // ISR/deferred caller at CALLER_ISR_PRIO calling vsf_eda_bmpevt_set():
  // When CALLER_ISR_PRIO == PRIO_HW_ISR (3) and PROTECT_MODE == "sched" (maskPrio == 2),
  // canPreempt(3, _, 2) == true -> preempts inside protect_sched!
  action isrSet = {
    nondet m = oneOf(MASKS)
    val inLowCrit = (lowPc == "set_rmw" or lowPc == "pend_crit" or lowPc == "cancel_rmw")
    val inHighCrit = (highPc == "set_rmw")
    val inAnyCrit = inLowCrit or inHighCrit
    val ps = pollStartState(isPolling, isToRepoll, pending.size() > 0)
    all {
      canPreempt(CALLER_ISR_PRIO, curPrio, maskPrio),
      value' = value.union(m),
      isPolling' = ps.polling,
      isToRepoll' = ps.repoll,
      tornPendPoll' = (tornPendPoll or (lowPc == "pend_crit")),
      witIsrPreemptCrit' = (witIsrPreemptCrit or inAnyCrit),
      witPreemptOutsideCrit' = (witPreemptOutsideCrit or (not(inAnyCrit) and (lowPc != "idle" or highPc != "idle"))),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, highPc' = highPc,
      lowSavedMask' = lowSavedMask, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      cancelled' = cancelled, pending' = pending,
      lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
      highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
      lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
    }
  }

  // Drain pending poll when scheduler idle
  action actPollDrain = all {
    curPrio == PRIO_IDLE,
    isPolling,
    pending' = if (value.size() > 0) Set() else pending,
    isPolling' = isToRepoll,
    isToRepoll' = false,
    curPrio' = curPrio, maskPrio' = maskPrio,
    lowPc' = lowPc, highPc' = highPc,
    lowSavedMask' = lowSavedMask, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    value' = value, cancelled' = cancelled,
    lowSnapVal' = lowSnapVal, lowSnapMask' = lowSnapMask,
    highSnapVal' = highSnapVal, highSnapMask' = highSnapMask,
    lostBitUpdate' = lostBitUpdate, lostCancelUpdate' = lostCancelUpdate,
    tornPendPoll' = tornPendPoll,
    witPreemptOutsideCrit' = witPreemptOutsideCrit, witIsrPreemptCrit' = witIsrPreemptCrit,
  }

  action step = any {
    lowSetEnter,
    lowSetCommit,
    lowPostPollStart,
    lowPendEnter,
    lowPendCommit,
    lowCancelEnter,
    lowCancelCommit,
    highSetEnter,
    highSetCommit,
    isrSet,
    actPollDrain,
  }

  invariant invNoLostBitUpdate = not(lostBitUpdate)
  invariant invNoLostCancelUpdate = not(lostCancelUpdate)
  invariant invNoTornPendPoll = not(tornPendPoll)
  invariant invPrioDiscipline =
    (curPrio == PRIO_IDLE) implies (lowPc == "idle" and highPc == "idle" and maskPrio == PRIO_IDLE)

  invariant invAll = all {
    invNoLostBitUpdate,
    invNoLostCancelUpdate,
    invNoTornPendPoll,
    invPrioDiscipline,
  }

  val witnessPreemptOutsideCrit = witPreemptOutsideCrit
  val witnessIsrPreemptCrit = witIsrPreemptCrit
}

// Positive 1: vsf_protect_sched() with callers restricted to <= PRIO_SCHED_MAX
module vsf_eda_bmpevt_prio_sched_no_isr {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"
  import vsf_eda_bmpevt_prio_core(PROTECT_MODE = "sched", CALLER_ISR_PRIO = PRIO_EDA_HIGH).*
}

// Positive 2: vsf_protect_int() with HW ISR (PRIO_HW_ISR) calling set()
module vsf_eda_bmpevt_prio_int_hw_isr {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"
  import vsf_eda_bmpevt_prio_core(PROTECT_MODE = "int", CALLER_ISR_PRIO = PRIO_HW_ISR).*
}

// Negative mutation: HW ISR (PRIO_HW_ISR > PRIO_SCHED_MAX) calls set() under vsf_protect_sched()
module vsf_eda_bmpevt_prio_m_sched_hw_isr {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"
  import vsf_eda_bmpevt_prio_core(PROTECT_MODE = "sched", CALLER_ISR_PRIO = PRIO_HW_ISR).*
}
