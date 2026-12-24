// @quint-json {"repo": "vsf", "suite": "shell", "entries": [{"id": "vsf_linux_proc_sig_prio", "main": "vsf_linux_proc_sig_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/shell/sys/linux/vsf_linux.c (priority lattice)", "smoke": true}, {"id": "vsf_linux_proc_sig_prio_mut_unprotected_sig", "main": "vsf_linux_proc_sig_mut_unprotected_sig", "expect": "violation", "invariants": ["invAll"], "source": "source/shell/sys/linux/vsf_linux.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for vsf_linux process signals & blocking read/poll
// (mirrors source/shell/sys/linux/vsf_linux.c: vsf_linux_trigger_pend, vsf_linux_trigger_signal,
//  __vsf_linux_kill_process, __vsf_linux_sighandler; and kernel/fs/vsf_linux_fs.c: __vsf_linux_stream_read).
//
// Models a low-prio Linux thread (PRIO_EDA_LOW) entering blocking read/poll while a high-prio
// Linux thread (PRIO_EDA_HIGH) or HW ISR (PRIO_HW_ISR) delivers SIGKILL/SIGTERM into sigPending:
//   - MODE="clean": vsf_protect_int() (PRIO_INT_MAX) guards sigPending RMW and trigger arm/wake -> PASS
//   - MODE="mut_unprotected_sig": delivering/arming without protect_int allows HW ISR / preemptor
//     to corrupt sigPending bitmap or lose wakeup -> VIOLATES invAll!
module vsf_linux_proc_sig_prio_core {
  import vsf_prio_lattice.* from "../../../common/vsf_prio_lattice"

  const MODE: str

  pure val SIGKILL: int = 9
  pure val SIGTERM: int = 15
  pure val ALL_SIGS: Set[int] = Set(SIGKILL, SIGTERM)

  var curPrio: int
  var maskPrio: int

  var lowPc: str
  var lowSavedMask: int
  var lowSnapPending: Set[int]
  var lowSawEmptySig: bool

  var highPc: str
  var highSavedPrio: int
  var highSavedMask: int
  var highSig: int
  var highSnapPending: Set[int]

  var isrPc: str
  var isrSavedPrio: int
  var isrSavedMask: int
  var isrSig: int
  var isrSnapPending: Set[int]

  var sigPending: Set[int]
  var sigBitmapCorrupted: bool
  var lostWakeup: bool
  var maskLeakOnYield: bool

  var triggerArmed: bool
  var triggerInList: bool
  var triggerWoken: bool
  var triggerEarlyWake: bool

  var sentCount: int
  var handledCount: int
  var witPreemptedMidSig: bool
  var witBlockedAndWoken: bool

  pure def enterSigProtect(m: int): int =
    if (MODE == "clean") raiseIntMask(m)
    else m

  def canEnterLow: bool =
    lowPc == "idle" and canPreempt(PRIO_EDA_LOW, curPrio, maskPrio)

  def canWakeLow: bool =
    lowPc == "blocked"
      and (triggerWoken or triggerEarlyWake)
      and canPreempt(PRIO_EDA_LOW, curPrio, maskPrio)

  def canEnterHigh: bool =
    highPc == "idle" and canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio)

  def canEnterIsr: bool =
    isrPc == "idle" and canPreempt(PRIO_HW_ISR, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and pc != "blocked" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    lowPc' = "idle",
    lowSavedMask' = PRIO_IDLE,
    lowSnapPending' = Set(),
    lowSawEmptySig' = false,
    highPc' = "idle",
    highSavedPrio' = PRIO_IDLE,
    highSavedMask' = PRIO_IDLE,
    highSig' = 0,
    highSnapPending' = Set(),
    isrPc' = "idle",
    isrSavedPrio' = PRIO_IDLE,
    isrSavedMask' = PRIO_IDLE,
    isrSig' = 0,
    isrSnapPending' = Set(),
    sigPending' = Set(),
    sigBitmapCorrupted' = false,
    lostWakeup' = false,
    maskLeakOnYield' = false,
    triggerArmed' = false,
    triggerInList' = false,
    triggerWoken' = false,
    triggerEarlyWake' = false,
    sentCount' = 0,
    handledCount' = 0,
    witPreemptedMidSig' = false,
    witBlockedAndWoken' = false,
  }

  // [C:vsf_linux_fs.c:__vsf_linux_stream_read / vsf_linux.c:vsf_linux_trigger_pend phase 1]
  // Low-prio thread enters blocking read/poll: checks sigPending and begins arming trigger.
  action lowReadEnter = all {
    canEnterLow,
    not(triggerArmed),
    val hasSig = sigPending != Set()
    all {
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterSigProtect(maskPrio),
      lowSavedMask' = maskPrio,
      lowPc' = if (hasSig) "wake_rmw" else "read_arm_trig",
      lowSnapPending' = sigPending,
      lowSawEmptySig' = not(hasSig),
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSig' = highSig, highSnapPending' = highSnapPending,
      isrPc' = isrPc, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      isrSig' = isrSig, isrSnapPending' = isrSnapPending,
      sigPending' = sigPending,
      sigBitmapCorrupted' = sigBitmapCorrupted,
      lostWakeup' = lostWakeup,
      maskLeakOnYield' = maskLeakOnYield,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerWoken' = triggerWoken,
      triggerEarlyWake' = triggerEarlyWake,
      sentCount' = sentCount,
      handledCount' = handledCount,
      witPreemptedMidSig' = witPreemptedMidSig,
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  // [C:vsf_linux.c:739-750] Low-prio thread finishes arming trigger and yields to BLOCKED.
  // Must restore maskPrio to PRIO_IDLE before blocking yield; in unprotected mutant, a signal
  // delivered after lowReadEnter's check can be missed when sleeping without re-checking sigPending.
  action lowReadArmCommit = {
    val immediate = triggerEarlyWake
    val missedSig = not(immediate) and (sigPending != Set()) and not(triggerWoken)
    val nextMask = lowSavedMask
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "read_arm_trig",
      curPrio' = PRIO_IDLE,
      maskPrio' = nextMask,
      lowPc' = if (immediate) "wake_rmw" else "blocked",
      lowSavedMask' = lowSavedMask,
      lowSnapPending' = sigPending,
      lowSawEmptySig' = false,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSig' = highSig, highSnapPending' = highSnapPending,
      isrPc' = isrPc, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      isrSig' = isrSig, isrSnapPending' = isrSnapPending,
      sigPending' = sigPending,
      sigBitmapCorrupted' = sigBitmapCorrupted,
      lostWakeup' = (lostWakeup or missedSig),
      maskLeakOnYield' = (maskLeakOnYield or nextMask != PRIO_IDLE),
      triggerArmed' = not(immediate),
      triggerInList' = not(immediate),
      triggerWoken' = triggerWoken,
      triggerEarlyWake' = false,
      sentCount' = sentCount,
      handledCount' = handledCount,
      witPreemptedMidSig' = witPreemptedMidSig,
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  // Low-prio thread woken from blocked read/poll by signal trigger.
  action lowWakeEnter = all {
    canWakeLow,
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = enterSigProtect(maskPrio),
    lowSavedMask' = maskPrio,
    lowPc' = "wake_rmw",
    lowSnapPending' = sigPending,
    lowSawEmptySig' = lowSawEmptySig,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    highSig' = highSig, highSnapPending' = highSnapPending,
    isrPc' = isrPc, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
    isrSig' = isrSig, isrSnapPending' = isrSnapPending,
    sigPending' = sigPending,
    sigBitmapCorrupted' = sigBitmapCorrupted,
    lostWakeup' = lostWakeup,
    maskLeakOnYield' = maskLeakOnYield,
    triggerArmed' = false,
    triggerInList' = false,
    triggerWoken' = false,
    triggerEarlyWake' = false,
    sentCount' = sentCount,
    handledCount' = handledCount,
    witPreemptedMidSig' = witPreemptedMidSig,
    witBlockedAndWoken' = true,
  }

  // [C:vsf_linux.c:1754-1761] __vsf_linux_sighandler RMW-clears handled signals from sigPending.
  // In unprotected mutant, a preempting ISR/thread setting a new signal bit during RMW is lost!
  action lowWakeCommit = {
    val newlyAdded = sigPending.exclude(lowSnapPending)
    val lostBit = newlyAdded != Set()
    val nextPending = lowSnapPending.exclude(ALL_SIGS)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "wake_rmw",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      lowSavedMask' = lowSavedMask,
      lowSnapPending' = Set(),
      lowSawEmptySig' = false,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSig' = highSig, highSnapPending' = highSnapPending,
      isrPc' = isrPc, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      isrSig' = isrSig, isrSnapPending' = isrSnapPending,
      sigPending' = nextPending,
      sigBitmapCorrupted' = (sigBitmapCorrupted or lostBit),
      lostWakeup' = lostWakeup,
      maskLeakOnYield' = (maskLeakOnYield or lowSavedMask != PRIO_IDLE),
      triggerArmed' = false,
      triggerInList' = false,
      triggerWoken' = triggerWoken,
      triggerEarlyWake' = triggerEarlyWake,
      sentCount' = sentCount,
      handledCount' = if (handledCount < 2) handledCount + 1 else handledCount,
      witPreemptedMidSig' = witPreemptedMidSig,
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  // [C:vsf_linux.c:2673-2686] High-prio Linux thread delivers SIGKILL/SIGTERM phase 1:
  // Enters protect and reads sigPending for bitmap RMW.
  action highKillEnter = {
    nondet s = oneOf(ALL_SIGS)
    all {
      canEnterHigh,
      curPrio' = PRIO_EDA_HIGH,
      maskPrio' = enterSigProtect(maskPrio),
      highSavedPrio' = curPrio,
      highSavedMask' = maskPrio,
      highPc' = "kill_rmw_pend",
      highSig' = s,
      highSnapPending' = sigPending,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      lowSnapPending' = lowSnapPending, lowSawEmptySig' = lowSawEmptySig,
      isrPc' = isrPc, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      isrSig' = isrSig, isrSnapPending' = isrSnapPending,
      sigPending' = sigPending,
      sigBitmapCorrupted' = sigBitmapCorrupted,
      lostWakeup' = lostWakeup,
      maskLeakOnYield' = maskLeakOnYield,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerWoken' = triggerWoken,
      triggerEarlyWake' = triggerEarlyWake,
      sentCount' = sentCount,
      handledCount' = handledCount,
      witPreemptedMidSig' = (witPreemptedMidSig or (lowPc != "idle" and lowPc != "blocked")),
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  // [C:vsf_linux.c:2680-2700] High-prio Linux thread phase 2:
  // Writes sigPending |= (1 << sig) and signals trigger if armed (or sets earlyWake if unprotected miss).
  action highKillCommit = {
    val nextPending = highSnapPending.union(Set(highSig))
    val lostBit = not(sigPending.subseteq(nextPending))
    val armingInFlight = (lowPc == "read_arm_trig")
    // In unprotected mutant, trigger_signal sees pending_process == NULL while low is mid-arming;
    // without protect_int / early-wake sync, wake is dropped if not armed.
    val wakeNow = triggerArmed
    val setEarly = (MODE == "clean") and not(triggerArmed) and armingInFlight
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "kill_rmw_pend",
      curPrio' = highSavedPrio,
      maskPrio' = highSavedMask,
      highPc' = "idle",
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSig' = 0,
      highSnapPending' = Set(),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      lowSnapPending' = lowSnapPending, lowSawEmptySig' = lowSawEmptySig,
      isrPc' = isrPc, isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      isrSig' = isrSig, isrSnapPending' = isrSnapPending,
      sigPending' = nextPending,
      sigBitmapCorrupted' = (sigBitmapCorrupted or lostBit),
      lostWakeup' = lostWakeup,
      maskLeakOnYield' = maskLeakOnYield,
      triggerArmed' = if (wakeNow) false else triggerArmed,
      triggerInList' = if (wakeNow) false else triggerInList,
      triggerWoken' = (triggerWoken or wakeNow),
      triggerEarlyWake' = (triggerEarlyWake or setEarly),
      sentCount' = if (sentCount < 2) sentCount + 1 else sentCount,
      handledCount' = handledCount,
      witPreemptedMidSig' = witPreemptedMidSig,
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  // HW ISR (PRIO_HW_ISR = 3 > PRIO_SCHED_MAX = 2) delivers SIGKILL/SIGTERM phase 1:
  // Blocked when maskPrio == PRIO_INT_MAX (vsf_protect_int); preempts when unprotected!
  action isrSigEnter = {
    nondet s = oneOf(ALL_SIGS)
    all {
      canEnterIsr,
      curPrio' = PRIO_HW_ISR,
      maskPrio' = enterSigProtect(maskPrio),
      isrSavedPrio' = curPrio,
      isrSavedMask' = maskPrio,
      isrPc' = "isr_rmw_pend",
      isrSig' = s,
      isrSnapPending' = sigPending,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      lowSnapPending' = lowSnapPending, lowSawEmptySig' = lowSawEmptySig,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSig' = highSig, highSnapPending' = highSnapPending,
      sigPending' = sigPending,
      sigBitmapCorrupted' = sigBitmapCorrupted,
      lostWakeup' = lostWakeup,
      maskLeakOnYield' = maskLeakOnYield,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerWoken' = triggerWoken,
      triggerEarlyWake' = triggerEarlyWake,
      sentCount' = sentCount,
      handledCount' = handledCount,
      witPreemptedMidSig' = (witPreemptedMidSig or (lowPc != "idle" and lowPc != "blocked") or highPc != "idle"),
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  // HW ISR delivers SIGKILL/SIGTERM phase 2: commits sigPending bitmap and wakes blocked thread.
  action isrSigCommit = {
    val nextPending = isrSnapPending.union(Set(isrSig))
    val lostBit = not(sigPending.subseteq(nextPending))
    val wakeNow = triggerArmed
    all {
      canCont(PRIO_HW_ISR, isrPc),
      isrPc == "isr_rmw_pend",
      curPrio' = isrSavedPrio,
      maskPrio' = isrSavedMask,
      isrPc' = "idle",
      isrSavedPrio' = isrSavedPrio, isrSavedMask' = isrSavedMask,
      isrSig' = 0,
      isrSnapPending' = Set(),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      lowSnapPending' = lowSnapPending, lowSawEmptySig' = lowSawEmptySig,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSig' = highSig, highSnapPending' = highSnapPending,
      sigPending' = nextPending,
      sigBitmapCorrupted' = (sigBitmapCorrupted or lostBit),
      lostWakeup' = lostWakeup,
      maskLeakOnYield' = maskLeakOnYield,
      triggerArmed' = if (wakeNow) false else triggerArmed,
      triggerInList' = if (wakeNow) false else triggerInList,
      triggerWoken' = (triggerWoken or wakeNow),
      triggerEarlyWake' = triggerEarlyWake,
      sentCount' = if (sentCount < 2) sentCount + 1 else sentCount,
      handledCount' = handledCount,
      witPreemptedMidSig' = witPreemptedMidSig,
      witBlockedAndWoken' = witBlockedAndWoken,
    }
  }

  action step = any {
    lowReadEnter,
    lowReadArmCommit,
    lowWakeEnter,
    lowWakeCommit,
    highKillEnter,
    highKillCommit,
    isrSigEnter,
    isrSigCommit,
  }

  // 1. No lost signal wakeup: thread blocked in read/poll with pending SIGKILL/SIGTERM must be woken.
  invariant invNoLostSigWakeup = all {
    not(lostWakeup),
    (lowPc == "blocked" and sigPending != Set()) implies (triggerWoken or triggerEarlyWake),
  }

  // 2. sigPending bitmap integrity under preemption (no lost RMW bits).
  invariant invSigBitmapIntegrity = not(sigBitmapCorrupted)

  // 3. Zero mask_prio across blocking yield and at idle.
  invariant invZeroMaskOnYield = all {
    not(maskLeakOnYield),
    (curPrio == PRIO_IDLE) implies (maskPrio == PRIO_IDLE),
  }

  // 4. Priority lattice & trigger list discipline.
  invariant invPrioDiscipline = all {
    (curPrio == PRIO_IDLE) implies
      ((lowPc == "idle" or lowPc == "blocked") and highPc == "idle" and isrPc == "idle" and maskPrio == PRIO_IDLE),
    not(triggerArmed) implies not(triggerInList),
    not(triggerArmed and triggerWoken),
  }

  invariant invAll = all {
    invNoLostSigWakeup,
    invSigBitmapIntegrity,
    invZeroMaskOnYield,
    invPrioDiscipline,
  }

  val witnessPreemptedMidSig = witPreemptedMidSig
  val witnessBlockedAndWoken = witBlockedAndWoken
}

// Positive: protect_int guards sigPending RMW and trigger arming/wake against high-prio thread & HW ISR.
module vsf_linux_proc_sig_prio {
  import vsf_linux_proc_sig_prio_core(MODE = "clean").*
}

// Negative mutant: delivering/arming signal without protect_int lets HW ISR / preemptor corrupt
// sigPending bitmap or cause lost signal wakeup -> VIOLATES invAll!
module vsf_linux_proc_sig_mut_unprotected_sig {
  import vsf_linux_proc_sig_prio_core(MODE = "mut_unprotected_sig").*
}
