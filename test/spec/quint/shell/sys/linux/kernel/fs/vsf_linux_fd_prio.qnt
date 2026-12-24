// @quint-json {"repo": "vsf", "suite": "shell", "entries": [{"id": "vsf_linux_fd_prio", "main": "vsf_linux_fd_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c (priority lattice)", "smoke": true}, {"id": "vsf_linux_fd_prio_mut_close_uaf", "main": "vsf_linux_fd_mut_close_uaf", "expect": "violation", "invariants": ["invAll"], "source": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for vsf_linux_fd_t refcount lifecycle
// (mirrors source/shell/sys/linux/kernel/fs/vsf_linux_fs.c:
//  __vsf_linux_fd_create_ex, __vsf_linux_fd_ref_priv, __vsf_linux_fd_deref_priv,
//  vsf_linux_fd_pend_events, vsf_linux_fd_set_events / __vsf_linux_fd_on_events, close, read).
//
// Models open / blocking read (PRIO_EDA_LOW) / concurrent close (PRIO_EDA_HIGH) /
// HW ISR RX-ready callback (PRIO_HW_ISR) under vsf_protect_int():
//   - MODE="clean": protect_int guards fd refcount, RX-ready callback arming/delivery, and close;
//     fd is only freed when refcount reaches 0 (no reader blocked, no callback armed) -> PASS
//   - MODE="mut_close_uaf": close frees fd immediately without waiting for refcount == 0 ->
//     VIOLATES invAll (use-after-free while reader blocked or ISR callback armed)!
module vsf_linux_fd_prio_core {
  import vsf_prio_lattice.* from "../../../../../common/vsf_prio_lattice"

  const MODE: str

  var curPrio: int
  var maskPrio: int

  var lowPc: str
  var lowSavedMask: int
  var lowHoldsRef: bool

  var highPc: str
  var highSavedPrio: int
  var highSavedMask: int

  var isrPc: str

  var fdAllocated: bool
  var fdInTable: bool
  var fdFreed: bool
  var refcount: int
  var cbArmed: bool
  var rxReady: bool
  var readerBlocked: bool
  var readerWoken: bool

  var uafDetected: bool
  var isrPreemptedCrit: bool
  var maskLeakOnYield: bool
  var witCloseDuringBlockedRead: bool

  def canEnterLow: bool =
    (lowPc == "idle" or (lowPc == "read_blocked" and readerWoken))
    and canPreempt(PRIO_EDA_LOW, curPrio, maskPrio)

  def canEnterHigh: bool =
    highPc == "idle" and canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and pc != "read_blocked" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    lowPc' = "idle",
    lowSavedMask' = PRIO_IDLE,
    lowHoldsRef' = false,
    highPc' = "idle",
    highSavedPrio' = PRIO_IDLE,
    highSavedMask' = PRIO_IDLE,
    isrPc' = "idle",
    fdAllocated' = false,
    fdInTable' = false,
    fdFreed' = false,
    refcount' = 0,
    cbArmed' = false,
    rxReady' = false,
    readerBlocked' = false,
    readerWoken' = false,
    uafDetected' = false,
    isrPreemptedCrit' = false,
    maskLeakOnYield' = false,
    witCloseDuringBlockedRead' = false,
  }

  // [C:vsf_linux_fs.c:__vsf_linux_fd_create_ex] open(): allocates fd with refcount = 1.
  action actOpen = all {
    canEnterLow,
    lowPc == "idle",
    not(fdAllocated),
    refcount == 0,
    not(lowHoldsRef),
    curPrio' = PRIO_IDLE,
    maskPrio' = maskPrio,
    lowPc' = "idle",
    lowSavedMask' = lowSavedMask,
    lowHoldsRef' = false,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    isrPc' = isrPc,
    fdAllocated' = true,
    fdInTable' = true,
    fdFreed' = false,
    refcount' = 1,
    cbArmed' = false,
    rxReady' = false,
    readerBlocked' = false,
    readerWoken' = false,
    uafDetected' = uafDetected,
    isrPreemptedCrit' = isrPreemptedCrit,
    maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
    witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
  }

  // [C:vsf_linux_fs.c:read / vsf_linux_fd_pend_events phase 1]
  // Low-prio thread enters read(fd) under protect_int: checks fdInTable, takes refcount++.
  action lowReadEnter = all {
    canEnterLow,
    lowPc == "idle",
    fdInTable,
    not(fdFreed),
    not(lowHoldsRef),
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = raiseIntMask(maskPrio),
    lowSavedMask' = maskPrio,
    lowPc' = "read_arm",
    lowHoldsRef' = true,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    isrPc' = isrPc,
    fdAllocated' = fdAllocated,
    fdInTable' = fdInTable,
    fdFreed' = fdFreed,
    refcount' = refcount + 1,
    cbArmed' = cbArmed,
    rxReady' = rxReady,
    readerBlocked' = readerBlocked,
    readerWoken' = readerWoken,
    uafDetected' = uafDetected,
    isrPreemptedCrit' = isrPreemptedCrit,
    maskLeakOnYield' = maskLeakOnYield,
    witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
  }

  // [C:vsf_linux_fs.c:vsf_linux_fd_pend_events phase 2]
  // If rxReady, completes read immediately and drops refcount; otherwise arms RX callback & blocks.
  action lowReadArmOrComplete = {
    val hitUaf = fdFreed
    val ready = rxReady
    val nextRef = if (ready) (refcount - 1) else refcount
    val shouldFree = ready and (not(fdInTable)) and (nextRef == 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "read_arm",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = if (ready) "idle" else "read_blocked",
      lowSavedMask' = lowSavedMask,
      lowHoldsRef' = not(ready),
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      fdAllocated' = if (shouldFree) false else fdAllocated,
      fdInTable' = fdInTable,
      fdFreed' = (fdFreed or shouldFree),
      refcount' = nextRef,
      cbArmed' = not(ready),
      rxReady' = if (ready) false else rxReady,
      readerBlocked' = not(ready),
      readerWoken' = false,
      uafDetected' = (uafDetected or hitUaf),
      isrPreemptedCrit' = isrPreemptedCrit,
      maskLeakOnYield' = (maskLeakOnYield or lowSavedMask != PRIO_IDLE),
      witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
    }
  }

  // Low-prio thread woken from read_blocked (either by ISR RX-ready or by close wake).
  action lowReadResumeEnter = all {
    canEnterLow,
    lowPc == "read_blocked",
    readerWoken,
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = raiseIntMask(maskPrio),
    lowSavedMask' = maskPrio,
    lowPc' = "read_cleanup",
    lowHoldsRef' = lowHoldsRef,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    isrPc' = isrPc,
    fdAllocated' = fdAllocated,
    fdInTable' = fdInTable,
    fdFreed' = fdFreed,
    refcount' = refcount,
    cbArmed' = cbArmed,
    rxReady' = rxReady,
    readerBlocked' = readerBlocked,
    readerWoken' = readerWoken,
    uafDetected' = (uafDetected or fdFreed),
    isrPreemptedCrit' = isrPreemptedCrit,
    maskLeakOnYield' = maskLeakOnYield,
    witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
  }

  // Low-prio thread finishes read: disarms callback, drops refcount, frees fd iff refcount == 0.
  action lowReadResumeCommit = {
    val hitUaf = fdFreed
    val nextRef = refcount - 1
    val shouldFree = (not(fdInTable)) and (nextRef == 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "read_cleanup",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      lowSavedMask' = lowSavedMask,
      lowHoldsRef' = false,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      fdAllocated' = if (shouldFree) false else fdAllocated,
      fdInTable' = fdInTable,
      fdFreed' = (fdFreed or shouldFree),
      refcount' = nextRef,
      cbArmed' = false,
      rxReady' = false,
      readerBlocked' = false,
      readerWoken' = false,
      uafDetected' = (uafDetected or hitUaf),
      isrPreemptedCrit' = isrPreemptedCrit,
      maskLeakOnYield' = (maskLeakOnYield or lowSavedMask != PRIO_IDLE),
      witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
    }
  }

  // [C:vsf_linux_fs.c:close / __vsf_linux_fd_deref_priv phase 1]
  // High-prio thread calls close(fd) under protect_int: unlinks fd from table and decrements refcount.
  action highCloseEnter = all {
    canEnterHigh,
    fdInTable,
    not(fdFreed),
    curPrio' = PRIO_EDA_HIGH,
    maskPrio' = raiseIntMask(maskPrio),
    highSavedPrio' = curPrio,
    highSavedMask' = maskPrio,
    highPc' = "close_deref",
    lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowHoldsRef' = lowHoldsRef,
    isrPc' = isrPc,
    fdAllocated' = fdAllocated,
    fdInTable' = false,
    fdFreed' = fdFreed,
    refcount' = refcount - 1,
    cbArmed' = cbArmed,
    rxReady' = rxReady,
    readerBlocked' = readerBlocked,
    readerWoken' = (readerWoken or readerBlocked),
    uafDetected' = uafDetected,
    isrPreemptedCrit' = isrPreemptedCrit,
    maskLeakOnYield' = maskLeakOnYield,
    witCloseDuringBlockedRead' = (witCloseDuringBlockedRead or readerBlocked),
  }

  // [C:vsf_linux_fs.c:__vsf_linux_fd_deref_priv phase 2]
  // Clean: frees fd ONLY when refcount == 0 (never while reader holds ref or callback is armed).
  // Mutant (mut_close_uaf): frees fd immediately on close without waiting for refcount == 0!
  action highCloseCommit = {
    val freeNow = if (MODE == "clean") (refcount == 0) else true
    val uafOnFree = freeNow and (refcount > 0 or readerBlocked or cbArmed)
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "close_deref",
      curPrio' = highSavedPrio,
      maskPrio' = highSavedMask,
      highPc' = "idle",
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowHoldsRef' = lowHoldsRef,
      isrPc' = isrPc,
      fdAllocated' = if (freeNow) false else fdAllocated,
      fdInTable' = fdInTable,
      fdFreed' = (fdFreed or freeNow),
      refcount' = refcount,
      cbArmed' = if (freeNow) false else cbArmed,
      rxReady' = rxReady,
      readerBlocked' = readerBlocked,
      readerWoken' = readerWoken,
      uafDetected' = (uafDetected or uafOnFree),
      isrPreemptedCrit' = isrPreemptedCrit,
      maskLeakOnYield' = maskLeakOnYield,
      witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
    }
  }

  // [C:vsf_linux_fs.c:__vsf_linux_stream_evthandler / vsf_linux_fd_set_events]
  // HW ISR (PRIO_HW_ISR) fires RX-ready callback on fd.
  // Guarded by protect_int against close and read arm/cleanup!
  action isrRxReady = {
    val inCrit = (lowPc == "read_arm" or lowPc == "read_cleanup" or highPc == "close_deref")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      isrPc == "idle",
      cbArmed or readerBlocked,
      curPrio' = curPrio,
      maskPrio' = maskPrio,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowHoldsRef' = lowHoldsRef,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      fdAllocated' = fdAllocated,
      fdInTable' = fdInTable,
      fdFreed' = fdFreed,
      refcount' = refcount,
      cbArmed' = cbArmed,
      rxReady' = true,
      readerBlocked' = readerBlocked,
      readerWoken' = (readerWoken or readerBlocked),
      uafDetected' = (uafDetected or fdFreed),
      isrPreemptedCrit' = (isrPreemptedCrit or inCrit),
      maskLeakOnYield' = maskLeakOnYield,
      witCloseDuringBlockedRead' = witCloseDuringBlockedRead,
    }
  }

  action step = any {
    actOpen,
    lowReadEnter,
    lowReadArmOrComplete,
    lowReadResumeEnter,
    lowReadResumeCommit,
    highCloseEnter,
    highCloseCommit,
    isrRxReady,
  }

  // 1. Zero use-after-free: fd never freed while refcount > 0, reader blocked, or callback armed.
  invariant invZeroUaf = all {
    not(uafDetected),
    fdFreed implies (refcount == 0 and not(readerBlocked) and not(cbArmed)),
    (cbArmed or readerBlocked or lowHoldsRef) implies (fdAllocated and not(fdFreed)),
  }

  // 2. Non-negative refcount conservation.
  invariant invRefcountNonNeg = all {
    refcount >= 0,
    (fdAllocated and not(fdFreed)) implies
      (refcount == (if (fdInTable) 1 else 0) + (if (lowHoldsRef) 1 else 0)),
  }

  // 3. protect_int guards RX-ready callback vs close/read, and zero mask leak on yield.
  invariant invProtectAndYield = all {
    not(isrPreemptedCrit),
    not(maskLeakOnYield),
    (curPrio == PRIO_IDLE) implies
      ((lowPc == "idle" or lowPc == "read_blocked") and highPc == "idle" and isrPc == "idle" and maskPrio == PRIO_IDLE),
  }

  invariant invAll = all {
    invZeroUaf,
    invRefcountNonNeg,
    invProtectAndYield,
  }

  val witnessCloseDuringBlockedRead = witCloseDuringBlockedRead
}

// Positive: protect_int guards refcount, RX-ready callback, and deferred free on close -> PASS
module vsf_linux_fd_prio {
  import vsf_linux_fd_prio_core(MODE = "clean").*
}

// Negative mutant: freeing fd on close without waiting for refcount == 0 -> VIOLATES invAll!
module vsf_linux_fd_mut_close_uaf {
  import vsf_linux_fd_prio_core(MODE = "mut_close_uaf").*
}
