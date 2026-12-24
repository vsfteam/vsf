// @quint-json {"repo": "vsf", "suite": "shell", "entries": [{"id": "vsf_linux_pthread_prio", "main": "vsf_linux_pthread_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/shell/sys/linux/lib/glibc/vsf_linux_pthread.c (priority lattice)", "smoke": true}, {"id": "vsf_linux_pthread_prio_mut_non_atomic_wait", "main": "vsf_linux_pthread_mut_non_atomic_wait", "expect": "violation", "invariants": ["invAll"], "source": "source/shell/sys/linux/lib/glibc/vsf_linux_pthread.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for vsf_linux pthread mutex + condvar
// (mirrors source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c:
//  pthread_mutex_lock/unlock, pthread_cond_wait/signal, plus HW ISR cond wakeups).
//
// Models PRIO_EDA_LOW and PRIO_EDA_HIGH threads (plus PRIO_HW_ISR wakeups) using
// an explicit LIFO protect stack over vsf_prio_lattice:
//   - MODE="clean": pthread_cond_wait raises protect_int BEFORE releasing mutex & sleeping
//     (atomic pend + unlock + sleep, strict LIFO protect stack, zero mask leak on yield) -> PASS
//   - MODE="mut_non_atomic_wait": releasing mutex before raising protect mask opens a window
//     for high-prio pthread_cond_signal (or HW ISR) to fire and be lost -> VIOLATES invAll!
module vsf_linux_pthread_prio_core {
  import vsf_prio_lattice.* from "../../../../../common/vsf_prio_lattice"

  const MODE: str

  pure val TID_NONE: int = 0
  pure val TID_LOW: int = 1
  pure val TID_HIGH: int = 2

  var curPrio: int
  var maskPrio: int
  var protectStack: List[int]
  var stackCorrupted: bool
  var maskLeakOnYield: bool

  var lowPc: str
  var lowSavedMask: int
  var highPc: str
  var highSavedPrio: int
  var highSavedMask: int
  var isrPc: str

  var mtxOwner: int
  var mtxWaiters: Set[int]
  var mtxWoken: Set[int]

  var condPred: bool
  var condWaiters: Set[int]
  var condWoken: Set[int]
  var lostCondSignal: bool

  var witIsrCondWake: bool
  var witHighPreemptWait: bool

  pure def pushMask(stk: List[int], curMask: int): List[int] =
    List(curMask).concat(stk)

  pure def hasTop(stk: List[int]): bool =
    stk.length() > 0

  pure def popMaskVal(stk: List[int]): int =
    if (stk.length() > 0) stk.head() else -1

  pure def popMaskRest(stk: List[int]): List[int] =
    if (stk.length() > 0) stk.tail() else List()

  def canEnterLow: bool =
    (lowPc == "idle" or (lowPc == "mtx_sleeping" and TID_LOW.in(mtxWoken))
      or (lowPc == "cond_sleeping" and TID_LOW.in(condWoken)))
    and canPreempt(PRIO_EDA_LOW, curPrio, maskPrio)

  def canEnterHigh: bool =
    (highPc == "idle" or (highPc == "mtx_sleeping" and TID_HIGH.in(mtxWoken)))
    and canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and pc != "mtx_sleeping" and pc != "cond_sleeping" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    protectStack' = List(),
    stackCorrupted' = false,
    maskLeakOnYield' = false,
    lowPc' = "idle",
    lowSavedMask' = PRIO_IDLE,
    highPc' = "idle",
    highSavedPrio' = PRIO_IDLE,
    highSavedMask' = PRIO_IDLE,
    isrPc' = "idle",
    mtxOwner' = TID_NONE,
    mtxWaiters' = Set(),
    mtxWoken' = Set(),
    condPred' = false,
    condWaiters' = Set(),
    condWoken' = Set(),
    lostCondSignal' = false,
    witIsrCondWake' = false,
    witHighPreemptWait' = false,
  }

  // PRIO_EDA_LOW calls pthread_mutex_lock: acquires mutex or sleeps in mtxWaiters.
  action lowMutexLock = all {
    canEnterLow,
    lowPc == "idle",
    mtxOwner != TID_LOW,
    if (mtxOwner == TID_NONE) all {
      curPrio' = PRIO_IDLE,
      maskPrio' = maskPrio,
      protectStack' = protectStack,
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
      lowPc' = "locked_check",
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = TID_LOW,
      mtxWaiters' = mtxWaiters,
      mtxWoken' = mtxWoken,
      condPred' = condPred, condWaiters' = condWaiters, condWoken' = condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    } else all {
      // Mutex contended: enqueue and yield with zero mask leak.
      curPrio' = PRIO_IDLE,
      maskPrio' = maskPrio,
      protectStack' = protectStack,
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
      lowPc' = "mtx_sleeping",
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = mtxOwner,
      mtxWaiters' = mtxWaiters.union(Set(TID_LOW)),
      mtxWoken' = mtxWoken,
      condPred' = condPred, condWaiters' = condWaiters, condWoken' = condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    }
  }

  // PRIO_EDA_LOW resumes after mutex wakeup and enters locked_check (ownership already handed off).
  action lowMutexWoken = all {
    lowPc == "mtx_sleeping",
    TID_LOW.in(mtxWoken),
    mtxOwner == TID_LOW,
    canPreempt(PRIO_EDA_LOW, curPrio, maskPrio),
    curPrio' = PRIO_IDLE,
    maskPrio' = maskPrio,
    protectStack' = protectStack,
    stackCorrupted' = stackCorrupted,
    maskLeakOnYield' = maskLeakOnYield,
    lowPc' = "locked_check",
    lowSavedMask' = lowSavedMask,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    isrPc' = isrPc,
    mtxOwner' = TID_LOW,
    mtxWaiters' = mtxWaiters.exclude(Set(TID_LOW)),
    mtxWoken' = mtxWoken.exclude(Set(TID_LOW)),
    condPred' = condPred, condWaiters' = condWaiters, condWoken' = condWoken,
    lostCondSignal' = lostCondSignal,
    witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
  }

  // PRIO_EDA_LOW holds mutex and predicate is already true: consume and unlock!
  action lowConsumeAndUnlock = all {
    lowPc == "locked_check",
    mtxOwner == TID_LOW,
    condPred,
    canPreempt(PRIO_EDA_LOW, curPrio, maskPrio),
    val wakeHigh = TID_HIGH.in(mtxWaiters)
    all {
      curPrio' = PRIO_IDLE,
      maskPrio' = maskPrio,
      protectStack' = protectStack,
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
      lowPc' = "idle",
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = if (wakeHigh) TID_HIGH else TID_NONE,
      mtxWaiters' = if (wakeHigh) mtxWaiters.exclude(Set(TID_HIGH)) else mtxWaiters,
      mtxWoken' = if (wakeHigh) mtxWoken.union(Set(TID_HIGH)) else mtxWoken,
      condPred' = false,
      condWaiters' = condWaiters,
      condWoken' = condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    }
  }

  // [C:vsf_linux_glibc_pthread.c:666-667] pthread_cond_wait phase 1:
  // Clean: push protect_int onto LIFO stack and enqueue on condWaiters BEFORE unlocking mutex.
  // Mutant (mut_non_atomic_wait): unlocks mutex BEFORE raising protect mask and BEFORE enqueueing!
  action lowCondWaitEnter = all {
    lowPc == "locked_check",
    mtxOwner == TID_LOW,
    not(condPred),
    canPreempt(PRIO_EDA_LOW, curPrio, maskPrio),
    if (MODE == "clean") all {
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = raiseIntMask(maskPrio),
      protectStack' = pushMask(protectStack, maskPrio),
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = maskLeakOnYield,
      lowPc' = "wait_atomic_unlock",
      lowSavedMask' = maskPrio,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = mtxOwner,
      mtxWaiters' = mtxWaiters,
      mtxWoken' = mtxWoken,
      condPred' = condPred,
      condWaiters' = condWaiters.union(Set(TID_LOW)),
      condWoken' = condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    } else all {
      // Mutant: releases mutex before raising protect mask, yielding preemption window!
      val wakeHigh = TID_HIGH.in(mtxWaiters)
      all {
        curPrio' = PRIO_IDLE,
        maskPrio' = maskPrio,
        protectStack' = protectStack,
        stackCorrupted' = stackCorrupted,
        maskLeakOnYield' = maskLeakOnYield,
        lowPc' = "wait_pre_pend",
        lowSavedMask' = maskPrio,
        highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
        isrPc' = isrPc,
        mtxOwner' = if (wakeHigh) TID_HIGH else TID_NONE,
        mtxWaiters' = if (wakeHigh) mtxWaiters.exclude(Set(TID_HIGH)) else mtxWaiters,
        mtxWoken' = if (wakeHigh) mtxWoken.union(Set(TID_HIGH)) else mtxWoken,
        condPred' = condPred,
        condWaiters' = condWaiters,
        condWoken' = condWoken,
        lostCondSignal' = lostCondSignal,
        witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
      }
    }
  }

  // pthread_cond_wait phase 2:
  // Clean: atomically unlock mutex, sleep on cond, pop LIFO protect stack, yield CPU.
  // Mutant: enters sleep after mutex was already unlocked (if signal fired meanwhile -> lost!).
  action lowCondWaitUnlockSleep = all {
    (MODE == "clean" and canCont(PRIO_EDA_LOW, lowPc) and lowPc == "wait_atomic_unlock")
      or (MODE != "clean" and lowPc == "wait_pre_pend" and canPreempt(PRIO_EDA_LOW, curPrio, maskPrio)),
    if (MODE == "clean") {
      val popOk = hasTop(protectStack) and popMaskVal(protectStack) == lowSavedMask
      val restoredMask = popMaskVal(protectStack)
      val wakeHigh = TID_HIGH.in(mtxWaiters)
      all {
        curPrio' = PRIO_IDLE,
        maskPrio' = restoredMask,
        protectStack' = popMaskRest(protectStack),
        stackCorrupted' = (stackCorrupted or not(popOk)),
        maskLeakOnYield' = (maskLeakOnYield or restoredMask != PRIO_IDLE),
        lowPc' = "cond_sleeping",
        lowSavedMask' = lowSavedMask,
        highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
        isrPc' = isrPc,
        mtxOwner' = if (wakeHigh) TID_HIGH else TID_NONE,
        mtxWaiters' = if (wakeHigh) mtxWaiters.exclude(Set(TID_HIGH)) else mtxWaiters,
        mtxWoken' = if (wakeHigh) mtxWoken.union(Set(TID_HIGH)) else mtxWoken,
        condPred' = condPred,
        condWaiters' = condWaiters,
        condWoken' = condWoken,
        lostCondSignal' = (lostCondSignal or (condPred and not(TID_LOW.in(condWoken)))),
        witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
      }
    } else all {
      curPrio' = PRIO_IDLE,
      maskPrio' = maskPrio,
      protectStack' = protectStack,
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
      lowPc' = "cond_sleeping",
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = mtxOwner,
      mtxWaiters' = mtxWaiters,
      mtxWoken' = mtxWoken,
      condPred' = condPred,
      condWaiters' = condWaiters.union(Set(TID_LOW)),
      condWoken' = condWoken,
      lostCondSignal' = (lostCondSignal or (condPred and not(TID_LOW.in(condWoken)))),
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    }
  }

  // PRIO_EDA_LOW wakes from cond_sleeping and re-acquires mutex before returning from pthread_cond_wait.
  action lowCondWoken = all {
    lowPc == "cond_sleeping",
    TID_LOW.in(condWoken),
    canPreempt(PRIO_EDA_LOW, curPrio, maskPrio),
    val gotMtx = (mtxOwner == TID_NONE)
    all {
      curPrio' = PRIO_IDLE,
      maskPrio' = maskPrio,
      protectStack' = protectStack,
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
      lowPc' = if (gotMtx) "locked_check" else "mtx_sleeping",
      lowSavedMask' = lowSavedMask,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = if (gotMtx) TID_LOW else mtxOwner,
      mtxWaiters' = if (gotMtx) mtxWaiters else mtxWaiters.union(Set(TID_LOW)),
      mtxWoken' = mtxWoken,
      condPred' = condPred,
      condWaiters' = condWaiters.exclude(Set(TID_LOW)),
      condWoken' = condWoken.exclude(Set(TID_LOW)),
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    }
  }

  // PRIO_EDA_HIGH acquires mutex (or blocks on mtxWaiters if owned by TID_LOW).
  action highMutexLock = all {
    canEnterHigh,
    highPc == "idle",
    mtxOwner != TID_HIGH,
    if (mtxOwner == TID_NONE) all {
      curPrio' = PRIO_EDA_HIGH,
      maskPrio' = raiseIntMask(maskPrio),
      protectStack' = pushMask(protectStack, maskPrio),
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = maskLeakOnYield,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      highPc' = "high_in_cs",
      highSavedPrio' = curPrio,
      highSavedMask' = maskPrio,
      isrPc' = isrPc,
      mtxOwner' = TID_HIGH,
      mtxWaiters' = mtxWaiters,
      mtxWoken' = mtxWoken,
      condPred' = condPred, condWaiters' = condWaiters, condWoken' = condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake,
      witHighPreemptWait' = (witHighPreemptWait or lowPc == "wait_pre_pend"),
    } else all {
      curPrio' = curPrio,
      maskPrio' = maskPrio,
      protectStack' = protectStack,
      stackCorrupted' = stackCorrupted,
      maskLeakOnYield' = (maskLeakOnYield or maskPrio != PRIO_IDLE),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      highPc' = "mtx_sleeping",
      highSavedPrio' = highSavedPrio,
      highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = mtxOwner,
      mtxWaiters' = mtxWaiters.union(Set(TID_HIGH)),
      mtxWoken' = mtxWoken,
      condPred' = condPred, condWaiters' = condWaiters, condWoken' = condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    }
  }

  // PRIO_EDA_HIGH wakes on mutex after TID_LOW unlocks (ownership already handed off).
  action highMutexWoken = all {
    highPc == "mtx_sleeping",
    TID_HIGH.in(mtxWoken),
    mtxOwner == TID_HIGH,
    canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio),
    curPrio' = PRIO_EDA_HIGH,
    maskPrio' = raiseIntMask(maskPrio),
    protectStack' = pushMask(protectStack, maskPrio),
    stackCorrupted' = stackCorrupted,
    maskLeakOnYield' = maskLeakOnYield,
    lowPc' = lowPc, lowSavedMask' = lowSavedMask,
    highPc' = "high_in_cs",
    highSavedPrio' = curPrio,
    highSavedMask' = maskPrio,
    isrPc' = isrPc,
    mtxOwner' = TID_HIGH,
    mtxWaiters' = mtxWaiters.exclude(Set(TID_HIGH)),
    mtxWoken' = mtxWoken.exclude(Set(TID_HIGH)),
    condPred' = condPred, condWaiters' = condWaiters, condWoken' = condWoken,
    lostCondSignal' = lostCondSignal,
    witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
  }

  // PRIO_EDA_HIGH sets predicate, calls pthread_cond_signal, unlocks mutex, pops LIFO protect stack.
  action highCondSignalAndUnlock = all {
    canCont(PRIO_EDA_HIGH, highPc),
    highPc == "high_in_cs",
    mtxOwner == TID_HIGH,
    val popOk = hasTop(protectStack) and popMaskVal(protectStack) == highSavedMask
    val restoredMask = popMaskVal(protectStack)
    val wakeMtxLow = TID_LOW.in(mtxWaiters)
    val wakeCondLow = TID_LOW.in(condWaiters)
    all {
      curPrio' = highSavedPrio,
      maskPrio' = restoredMask,
      protectStack' = popMaskRest(protectStack),
      stackCorrupted' = (stackCorrupted or not(popOk)),
      maskLeakOnYield' = (maskLeakOnYield or (highSavedPrio == PRIO_IDLE and restoredMask != PRIO_IDLE)),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask,
      highPc' = "idle",
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      isrPc' = isrPc,
      mtxOwner' = if (wakeMtxLow) TID_LOW else TID_NONE,
      mtxWaiters' = if (wakeMtxLow) mtxWaiters.exclude(Set(TID_LOW)) else mtxWaiters,
      mtxWoken' = if (wakeMtxLow) mtxWoken.union(Set(TID_LOW)) else mtxWoken,
      condPred' = true,
      condWaiters' = condWaiters,
      condWoken' = if (wakeCondLow) condWoken.union(Set(TID_LOW)) else condWoken,
      lostCondSignal' = lostCondSignal,
      witIsrCondWake' = witIsrCondWake, witHighPreemptWait' = witHighPreemptWait,
    }
  }

  // HW ISR (PRIO_HW_ISR) triggers condition wakeup (e.g., ISR-driven event / vsf_eda_trig_set_isr).
  // Cannot preempt protect_int (PRIO_INT_MAX), can wake TID_LOW when sleeping outside protect.
  action isrCondSignal = all {
    canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
    isrPc == "idle",
    TID_LOW.in(condWaiters),
    not(TID_LOW.in(condWoken)),
    curPrio' = curPrio,
    maskPrio' = maskPrio,
    protectStack' = protectStack,
    stackCorrupted' = stackCorrupted,
    maskLeakOnYield' = maskLeakOnYield,
    lowPc' = lowPc, lowSavedMask' = lowSavedMask,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    isrPc' = isrPc,
    mtxOwner' = mtxOwner, mtxWaiters' = mtxWaiters, mtxWoken' = mtxWoken,
    condPred' = true,
    condWaiters' = condWaiters,
    condWoken' = condWoken.union(Set(TID_LOW)),
    lostCondSignal' = lostCondSignal,
    witIsrCondWake' = true,
    witHighPreemptWait' = witHighPreemptWait,
  }

  action step = any {
    lowMutexLock,
    lowMutexWoken,
    lowConsumeAndUnlock,
    lowCondWaitEnter,
    lowCondWaitUnlockSleep,
    lowCondWoken,
    highMutexLock,
    highMutexWoken,
    highCondSignalAndUnlock,
    isrCondSignal,
  }

  // 1. Mutual exclusion: at most one owner; in-CS thread owns mutex; waiters consistent.
  invariant invMutualExclusion = all {
    mtxOwner == TID_NONE or mtxOwner == TID_LOW or mtxOwner == TID_HIGH,
    (lowPc == "locked_check" or lowPc == "wait_atomic_unlock") implies (mtxOwner == TID_LOW),
    (highPc == "high_in_cs") implies (mtxOwner == TID_HIGH),
    not((lowPc == "locked_check" or lowPc == "wait_atomic_unlock") and highPc == "high_in_cs"),
    not(TID_LOW.in(mtxWaiters) and TID_LOW.in(condWaiters)),
  }

  // 2. Atomic unlock+sleep: no lost pthread_cond_signal wakeup.
  invariant invNoLostCondSignal = all {
    not(lostCondSignal),
    (lowPc == "cond_sleeping" and condPred) implies TID_LOW.in(condWoken),
  }

  // 3. Strict LIFO protect stack and zero mask leak on yield / idle.
  invariant invLifoProtectAndZeroMask = all {
    not(stackCorrupted),
    not(maskLeakOnYield),
    (protectStack.length() == 0) iff (maskPrio == PRIO_IDLE),
    (curPrio == PRIO_IDLE) implies (protectStack == List() and maskPrio == PRIO_IDLE),
  }

  invariant invAll = all {
    invMutualExclusion,
    invNoLostCondSignal,
    invLifoProtectAndZeroMask,
  }

  val witnessIsrCondWake = witIsrCondWake
  val witnessHighPreemptWait = witHighPreemptWait
}

// Positive: atomic raise protect_int + cond_wait enqueue + mutex unlock + sleep -> PASS
module vsf_linux_pthread_prio {
  import vsf_linux_pthread_prio_core(MODE = "clean").*
}

// Negative mutant: releasing mutex before raising protect mask allows high-prio pthread_cond_signal
// to fire and be lost -> VIOLATES invAll!
module vsf_linux_pthread_mut_non_atomic_wait {
  import vsf_linux_pthread_prio_core(MODE = "mut_non_atomic_wait").*
}
