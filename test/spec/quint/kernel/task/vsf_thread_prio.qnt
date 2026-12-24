// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_thread_prio", "main": "vsf_thread_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_thread.c (priority lattice)", "smoke": true}, {"id": "vsf_thread_prio_mut_sched_lost_wakeup", "main": "vsf_thread_prio_mut_sched_lost_wakeup", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_thread.c (priority lattice)", "smoke": true}, {"id": "vsf_thread_prio_mut_yield_with_mask", "main": "vsf_thread_prio_mut_yield_with_mask", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_thread.c (priority lattice)", "smoke": true}, {"id": "vsf_thread_prio_mut_pi_no_restore", "main": "vsf_thread_prio_mut_pi_no_restore", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_thread.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF multi-priority threads (source/kernel/task/vsf_thread.c).
// Models two vsf_threads with private stacks (LOW at PRIO_EDA_LOW, HIGH at PRIO_EDA_HIGH)
// plus HW ISR (PRIO_HW_ISR) posting events / semaphores, and mutex priority inheritance.
// Proves:
//   1. Zero mask across yield: no thread yields (wfe/delay/yield) with maskPrio > 0.
//   2. No lost wakeup: entering wfe/sem_pend under vsf_protect_int() prevents HW ISR & higher EDA races.
//   3. Priority inheritance & strict base-priority restoration on mutex unlock.
//   4. Strict LIFO protect stack & private stack-switch (setjmp/longjmp) integrity.
module vsf_thread_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const WFE_PROTECT_MODE: str
  const MUT: str

  pure val MAX_OPS = 24

  type ProtEntry = {
    owner: str,
    savedMask: int,
  }

  type PreemptFrame = {
    who: str,
    prio: int,
    stackId: int,
  }

  type St = {
    curWho: str,
    curPrio: int,
    curStack: int,
    maskPrio: int,
    protStack: List[ProtEntry],
    preemptStack: List[PreemptFrame],

    // Thread LOW (stackId = 0, base prio = PRIO_EDA_LOW)
    lowStarted: bool,
    lowState: str,      // "init" | "running" | "waiting" | "dead"
    lowPc: str,         // "ready" | "wfe_arming" | "wfe_got_fast" | "wfe_pre_yield" | "wfe_sleeping"
                        // | "delay_pre_yield" | "delay_sleeping" | "sem_arming" | "sem_pre_yield" | "sem_sleeping"
                        // | "holding_mtx" | "mtx_yield"
    lowWaitKind: str,   // "none" | "evt" | "timer" | "sem"
    lowBasePrio: int,
    lowEffPrio: int,
    lowEvtQ: List[str],
    lowRetValid: bool,
    lowPosValid: bool,
    lowTimerArmed: bool,

    // Thread HIGH (stackId = 1, base prio = PRIO_EDA_HIGH)
    highStarted: bool,
    highState: str,     // "init" | "running" | "waiting" | "dead"
    highPc: str,        // "ready" | "holding_mtx" | "mtx_sleeping" | "yield_sleeping"
    highWaitKind: str,  // "none" | "mtx" | "yield"
    highBasePrio: int,
    highEffPrio: int,
    highEvtQ: List[str],
    highRetValid: bool,
    highPosValid: bool,

    // Shared synchronization & wakeup state
    evtFlag: bool,
    semCount: int,
    semLowWaiting: bool,
    mtxOwner: str,      // "none" | "low" | "high"
    mtxHighWaiting: bool,

    // ISR active flag
    isrPc: str,         // "idle" | "in_crit"

    // Safety / violation trackers
    ops: int,
    yieldWithMask: bool,
    lostWakeup: bool,
    lifoOk: bool,
    badStackSwitch: bool,

    // Reachability witnesses
    witIsrPreemptSched: bool,
    witPiBoost: bool,
    witPiRestore: bool,
    witWfeWake: bool,
  }

  var st: St

  pure def dropHeadStr(l: List[str]): List[str] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLastProt(l: List[ProtEntry]): List[ProtEntry] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLastFrame(l: List[PreemptFrame]): List[PreemptFrame] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def raiseByMode(m: int, mode: str): int =
    if (mode == "int") raiseIntMask(m) else raiseSchedMask(m)

  pure def ownerInProtStack(ps: List[ProtEntry], owner: str): bool =
    ps.foldl(false, (acc, e) => acc or e.owner == owner)

  pure def whoInPreemptStack(ps: List[PreemptFrame], who: str): bool =
    ps.foldl(false, (acc, f) => acc or f.who == who)

  pure def topProtOwnerIs(ps: List[ProtEntry], owner: str): bool =
    if (ps.length() == 0) false else ps[ps.length() - 1].owner == owner

  pure def enqueueUnique(q: List[str], e: str): List[str] =
    if (e == "YIELD" and q.length() > 0) q else q.append(e)

  action init = all {
    st' = {
      curWho: "idle",
      curPrio: PRIO_IDLE,
      curStack: -1,
      maskPrio: PRIO_IDLE,
      protStack: [],
      preemptStack: [],

      lowStarted: false,
      lowState: "init",
      lowPc: "ready",
      lowWaitKind: "none",
      lowBasePrio: PRIO_EDA_LOW,
      lowEffPrio: PRIO_EDA_LOW,
      lowEvtQ: [],
      lowRetValid: false,
      lowPosValid: false,
      lowTimerArmed: false,

      highStarted: false,
      highState: "init",
      highPc: "ready",
      highWaitKind: "none",
      highBasePrio: PRIO_EDA_HIGH,
      highEffPrio: PRIO_EDA_HIGH,
      highEvtQ: [],
      highRetValid: false,
      highPosValid: false,

      evtFlag: false,
      semCount: 0,
      semLowWaiting: false,
      mtxOwner: "none",
      mtxHighWaiting: false,

      isrPc: "idle",

      ops: 0,
      yieldWithMask: false,
      lostWakeup: false,
      lifoOk: true,
      badStackSwitch: false,

      witIsrPreemptSched: false,
      witPiBoost: false,
      witPiRestore: false,
      witWfeWake: false,
    },
  }

  // Start thread LOW [C:vsf_thread.c:499 vsf_thread_start]
  action lowStart = all {
    st.ops < MAX_OPS,
    not(st.lowStarted),
    st' = { ...st,
      ops: st.ops + 1,
      lowStarted: true,
      lowState: "waiting",
      lowPc: "ready",
      lowEvtQ: ["INIT"],
    },
  }

  // Start thread HIGH [C:vsf_thread.c:499 vsf_thread_start]
  action highStart = all {
    st.ops < MAX_OPS,
    not(st.highStarted),
    st' = { ...st,
      ops: st.ops + 1,
      highStarted: true,
      highState: "waiting",
      highPc: "ready",
      highEvtQ: ["INIT"],
    },
  }

  // Scheduler dispatches thread LOW onto its dedicated stack (stackId = 0)
  // [C:vsf_thread.c:405-419 __vsf_thread_evthandler]
  action lowDispatch = {
    val hasEvt = st.lowEvtQ.length() > 0
    val evt = if (hasEvt) st.lowEvtQ[0] else "NONE"
    val restQ = if (hasEvt) dropHeadStr(st.lowEvtQ) else []
    val needPos = evt != "INIT"
    val badSwitch = needPos and not(st.lowPosValid)
    val nextEvtFlag = if (evt == "WAKE") false else st.evtFlag
    val nextTimerArmed = if (evt == "TIMER") false else st.lowTimerArmed
    all {
      st.lowStarted,
      st.lowState == "waiting",
      not(whoInPreemptStack(st.preemptStack, "low")),
      st.curWho != "low",
      hasEvt,
      canPreempt(st.lowEffPrio, st.curPrio, st.maskPrio),
      st.curWho == "idle",
      st' = { ...st,
        curWho: "low",
        curPrio: st.lowEffPrio,
        curStack: 0,
        lowState: "running",
        lowPc: if (st.lowPc == "mtx_yield") "ready"
               else if (st.lowWaitKind != "none") "ready"
               else st.lowPc,
        lowWaitKind: "none",
        lowEvtQ: restQ,
        lowRetValid: true,
        lowPosValid: false,
        lowTimerArmed: nextTimerArmed,
        evtFlag: nextEvtFlag,
        badStackSwitch: st.badStackSwitch or badSwitch,
        witWfeWake: st.witWfeWake or (evt == "WAKE"),
      },
    }
  }

  // Scheduler dispatches thread HIGH onto its dedicated stack (stackId = 1);
  // may preempt idle or thread LOW (pushing LOW onto preemptStack).
  action highDispatch = {
    val hasEvt = st.highEvtQ.length() > 0
    val evt = if (hasEvt) st.highEvtQ[0] else "NONE"
    val restQ = if (hasEvt) dropHeadStr(st.highEvtQ) else []
    val needPos = evt != "INIT"
    val badSwitch = needPos and not(st.highPosValid)
    val nextPreempt =
      if (st.curWho == "idle") st.preemptStack
      else st.preemptStack.append({ who: st.curWho, prio: st.curPrio, stackId: st.curStack })
    all {
      st.highStarted,
      st.highState == "waiting",
      not(whoInPreemptStack(st.preemptStack, "high")),
      st.curWho != "high",
      hasEvt,
      canPreempt(st.highEffPrio, st.curPrio, st.maskPrio),
      st' = { ...st,
        curWho: "high",
        curPrio: st.highEffPrio,
        curStack: 1,
        preemptStack: nextPreempt,
        highState: "running",
        highPc: if (evt == "MTX") "holding_mtx" else "ready",
        highWaitKind: "none",
        highEvtQ: restQ,
        highRetValid: true,
        highPosValid: false,
        badStackSwitch: st.badStackSwitch or badSwitch,
      },
    }
  }

  // LOW enters protect (WFE_PROTECT_MODE) and checks evtFlag before vsf_thread_wfe
  action lowWfeCheckEnter = all {
    st.ops < MAX_OPS,
    st.curWho == "low",
    st.lowState == "running",
    st.lowPc == "ready",
    st.curStack == 0,
    st.lowRetValid,
    st' = { ...st,
      ops: st.ops + 1,
      maskPrio: raiseByMode(st.maskPrio, WFE_PROTECT_MODE),
      protStack: st.protStack.append({ owner: "low", savedMask: st.maskPrio }),
      lowPc: if (st.evtFlag) "wfe_got_fast" else "wfe_arming",
      evtFlag: if (st.evtFlag) false else st.evtFlag,
    },
  }

  // LOW fast-path unprotect when evtFlag was already set
  action lowWfeFastUnprot = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "low")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "wfe_got_fast",
      canPop,
      st' = { ...st,
        maskPrio: prevMask,
        protStack: dropLastProt(st.protStack),
        lowPc: "ready",
        lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
      },
    }
  }

  // LOW arms wait & unprotects (or keeps mask if MUT == "yield_with_mask")
  action lowWfeArmAndUnprot = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "low")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "wfe_arming",
      canPop,
      if (MUT == "yield_with_mask") {
        // Mutant skips unprotect before yielding!
        st' = { ...st,
          lowPc: "wfe_pre_yield",
          lowWaitKind: "evt",
        }
      } else {
        st' = { ...st,
          maskPrio: prevMask,
          protStack: dropLastProt(st.protStack),
          lowPc: "wfe_pre_yield",
          lowWaitKind: "evt",
          lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
        }
      },
    }
  }

  // LOW calls __vsf_thread_wait (setjmp(pos), longjmp(ret)) to suspend in wfe
  // [C:vsf_thread.c:206-216, 254-261]
  action lowWfeYield = {
    val badMask = st.maskPrio > PRIO_IDLE or ownerInProtStack(st.protStack, "low")
    val badSwitch = not(st.lowRetValid) or st.curStack != 0
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "wfe_pre_yield",
      (MUT == "yield_with_mask") or not(badMask),
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        curStack: nextStack,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        lowState: "waiting",
        lowPc: "wfe_sleeping",
        lowRetValid: false,
        lowPosValid: true,
        yieldWithMask: st.yieldWithMask or badMask,
        badStackSwitch: st.badStackSwitch or badSwitch,
      },
    }
  }

  // LOW enters protect (sched) before vsf_thread_delay, optionally leaking mask in mutant
  action lowDelayEnter = all {
    st.ops < MAX_OPS,
    st.curWho == "low",
    st.lowState == "running",
    st.lowPc == "ready",
    not(st.lowTimerArmed),
    st.curStack == 0,
    st.lowRetValid,
    st' = { ...st,
      ops: st.ops + 1,
      maskPrio: raiseSchedMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "low", savedMask: st.maskPrio }),
      lowTimerArmed: true,
      lowPc: "delay_pre_yield",
      lowWaitKind: "timer",
    },
  }

  // LOW unprotects (skipped in yield_with_mask mutant) & yields in vsf_thread_delay
  // [C:vsf_thread.c:786-790]
  action lowDelayYield = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "low")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    val nextMask = if (MUT == "yield_with_mask") st.maskPrio else prevMask
    val nextProt = if (MUT == "yield_with_mask") st.protStack else dropLastProt(st.protStack)
    val badMask = nextMask > PRIO_IDLE or ownerInProtStack(nextProt, "low")
    val badSwitch = not(st.lowRetValid) or st.curStack != 0
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "delay_pre_yield",
      canPop,
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        curStack: nextStack,
        maskPrio: nextMask,
        protStack: nextProt,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        lowState: "waiting",
        lowPc: "delay_sleeping",
        lowRetValid: false,
        lowPosValid: true,
        lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
        yieldWithMask: st.yieldWithMask or badMask,
        badStackSwitch: st.badStackSwitch or badSwitch,
      },
    }
  }

  // LOW pends on semaphore: fast path or enter protect + check
  action lowSemPendEnter = all {
    st.ops < MAX_OPS,
    st.curWho == "low",
    st.lowState == "running",
    st.lowPc == "ready",
    st.curStack == 0,
    st.lowRetValid,
    st' = { ...st,
      ops: st.ops + 1,
      maskPrio: raiseByMode(st.maskPrio, WFE_PROTECT_MODE),
      protStack: st.protStack.append({ owner: "low", savedMask: st.maskPrio }),
      lowPc: if (st.semCount > 0) "wfe_got_fast" else "sem_arming",
      semCount: if (st.semCount > 0) st.semCount - 1 else st.semCount,
    },
  }

  action lowSemArmAndUnprot = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "low")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "sem_arming",
      canPop,
      st' = { ...st,
        maskPrio: prevMask,
        protStack: dropLastProt(st.protStack),
        semLowWaiting: true,
        lowPc: "sem_pre_yield",
        lowWaitKind: "sem",
        lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
      },
    }
  }

  action lowSemYield = {
    val badMask = st.maskPrio > PRIO_IDLE or ownerInProtStack(st.protStack, "low")
    val badSwitch = not(st.lowRetValid) or st.curStack != 0
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "sem_pre_yield",
      not(badMask),
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        curStack: nextStack,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        lowState: "waiting",
        lowPc: "sem_sleeping",
        lowRetValid: false,
        lowPosValid: true,
        badStackSwitch: st.badStackSwitch or badSwitch,
      },
    }
  }

  // LOW enters free vsf_mutex [C:vsf_eda_sync.c:282-295]
  action lowMutexEnter = all {
    st.ops < MAX_OPS,
    st.curWho == "low",
    st.lowState == "running",
    st.lowPc == "ready",
    st.mtxOwner == "none",
    st.curStack == 0,
    st.lowRetValid,
    st' = { ...st,
      ops: st.ops + 1,
      mtxOwner: "low",
      lowPc: "holding_mtx",
    },
  }

  // LOW leaves vsf_mutex: wakes contended HIGH, restores base_prio (unless MUT == "pi_no_restore"),
  // and yields if priority was boosted [C:vsf_eda_sync.c:199-238, vsf_thread.c:884-898]
  action lowMutexLeave = {
    val wakeHigh = st.mtxHighWaiting
    val nextOwner = if (wakeHigh) "high" else "none"
    val nextHighQ = if (wakeHigh) enqueueUnique(st.highEvtQ, "MTX") else st.highEvtQ
    val nextEffPrio = if (MUT == "pi_no_restore") st.lowEffPrio else st.lowBasePrio
    val wasBoosted = st.lowEffPrio > st.lowBasePrio
    val badMask = st.maskPrio > PRIO_IDLE or ownerInProtStack(st.protStack, "low")
    all {
      st.curWho == "low",
      st.lowState == "running",
      st.lowPc == "holding_mtx",
      st.mtxOwner == "low",
      not(badMask),
      if (wasBoosted) {
        val nPre = st.preemptStack.length()
        val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
        val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
        val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
        st' = { ...st,
          curWho: nextWho,
          curPrio: nextPrio,
          curStack: nextStack,
          preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
          mtxOwner: nextOwner,
          mtxHighWaiting: false,
          highEvtQ: nextHighQ,
          lowEffPrio: nextEffPrio,
          lowState: "waiting",
          lowPc: "mtx_yield",
          lowEvtQ: enqueueUnique(st.lowEvtQ, "YIELD"),
          lowRetValid: false,
          lowPosValid: true,
          witPiRestore: st.witPiRestore or (MUT != "pi_no_restore"),
        }
      } else {
        st' = { ...st,
          mtxOwner: nextOwner,
          mtxHighWaiting: false,
          highEvtQ: nextHighQ,
          lowEffPrio: nextEffPrio,
          lowPc: "ready",
        }
      },
    }
  }

  // HIGH acquires free mutex or contends against LOW (triggering Priority Inheritance!)
  // [C:vsf_eda_sync.c:282-324]
  action highMutexEnter = all {
    st.ops < MAX_OPS,
    st.curWho == "high",
    st.highState == "running",
    st.highPc == "ready",
    st.curStack == 1,
    st.highRetValid,
    if (st.mtxOwner == "none") {
      st' = { ...st,
        ops: st.ops + 1,
        mtxOwner: "high",
        highPc: "holding_mtx",
      }
    } else if (st.mtxOwner == "low") {
      val badMask = st.maskPrio > PRIO_IDLE or ownerInProtStack(st.protStack, "high")
      val nPre = st.preemptStack.length()
      val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
      // Boost LOW's effective priority to HIGH's priority!
      val boostedLow = if (st.highEffPrio > st.lowEffPrio) st.highEffPrio else st.lowEffPrio
      val nextPrio =
        if (nPre == 0) PRIO_IDLE
        else if (nextWho == "low") boostedLow
        else st.preemptStack[nPre - 1].prio
      val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
      all {
        not(badMask),
        st' = { ...st,
          ops: st.ops + 1,
          curWho: nextWho,
          curPrio: nextPrio,
          curStack: nextStack,
          preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
          mtxHighWaiting: true,
          lowEffPrio: boostedLow,
          highState: "waiting",
          highPc: "mtx_sleeping",
          highWaitKind: "mtx",
          highRetValid: false,
          highPosValid: true,
          witPiBoost: true,
        }
      }
    } else {
      all { false, st' = st }
    },
  }

  // HIGH leaves mutex [C:vsf_eda_sync.c:185-250]
  action highMutexLeave = all {
    st.curWho == "high",
    st.highState == "running",
    st.highPc == "holding_mtx",
    st.mtxOwner == "high",
    st' = { ...st,
      mtxOwner: "none",
      highPc: "ready",
    },
  }

  // HIGH posts wakeup event to LOW [C:vsf_thread.c:287 vsf_thread_sendevt]
  action highPostEvt = all {
    st.ops < MAX_OPS,
    st.curWho == "high",
    st.highState == "running",
    st.highPc == "ready",
    not(st.evtFlag),
    st' = { ...st,
      ops: st.ops + 1,
      evtFlag: true,
      lowEvtQ: if (st.lowWaitKind == "evt") enqueueUnique(st.lowEvtQ, "WAKE") else st.lowEvtQ,
      lostWakeup: st.lostWakeup or (st.lowPc == "wfe_arming"),
    },
  }

  // HIGH posts semaphore [C:vsf_eda.h vsf_eda_sem_post]
  action highSemPost = all {
    st.ops < MAX_OPS,
    st.curWho == "high",
    st.highState == "running",
    st.highPc == "ready",
    st.semCount < 2,
    if (st.semLowWaiting) {
      st' = { ...st,
        ops: st.ops + 1,
        semLowWaiting: false,
        lowEvtQ: enqueueUnique(st.lowEvtQ, "SEM"),
      }
    } else {
      st' = { ...st,
        ops: st.ops + 1,
        semCount: st.semCount + 1,
        lostWakeup: st.lostWakeup or (st.lowPc == "sem_arming"),
      }
    },
  }

  // HIGH yields cooperatively [C:vsf_thread.c:794 vsf_thread_yield]
  action highYield = {
    val badMask = st.maskPrio > PRIO_IDLE or ownerInProtStack(st.protStack, "high")
    val badSwitch = not(st.highRetValid) or st.curStack != 1
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
    all {
      st.curWho == "high",
      st.highState == "running",
      st.highPc == "ready",
      not(badMask),
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        curStack: nextStack,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        highState: "waiting",
        highPc: "yield_sleeping",
        highWaitKind: "yield",
        highEvtQ: enqueueUnique(st.highEvtQ, "YIELD"),
        highRetValid: false,
        highPosValid: true,
        badStackSwitch: st.badStackSwitch or badSwitch,
      },
    }
  }

  // HW ISR (PRIO_HW_ISR > PRIO_SCHED_MAX) enters, optionally posts event/sem/timer, and exits
  action isrEnter = {
    val nextPreempt =
      if (st.curWho == "idle") st.preemptStack
      else st.preemptStack.append({ who: st.curWho, prio: st.curPrio, stackId: st.curStack })
    val preemptedCrit = (st.lowPc == "wfe_arming" or st.lowPc == "sem_arming")
    all {
      st.ops < MAX_OPS,
      st.isrPc == "idle",
      st.curWho != "isr",
      canPreempt(PRIO_HW_ISR, st.curPrio, st.maskPrio),
      st' = { ...st,
        ops: st.ops + 1,
        curWho: "isr",
        curPrio: PRIO_HW_ISR,
        curStack: -1,
        preemptStack: nextPreempt,
        isrPc: "in_isr",
        witIsrPreemptSched: st.witIsrPreemptSched or preemptedCrit,
      },
    }
  }

  action isrPostEvt = all {
    st.curWho == "isr",
    st.isrPc == "in_isr",
    not(st.evtFlag),
    st' = { ...st,
      maskPrio: raiseIntMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "isr", savedMask: st.maskPrio }),
      isrPc: "in_crit",
      evtFlag: true,
      lowEvtQ: if (st.lowWaitKind == "evt") enqueueUnique(st.lowEvtQ, "WAKE") else st.lowEvtQ,
      lostWakeup: st.lostWakeup or (st.lowPc == "wfe_arming"),
    },
  }

  action isrSemPost = all {
    st.curWho == "isr",
    st.isrPc == "in_isr",
    st.semCount < 2,
    if (st.semLowWaiting) {
      st' = { ...st,
        maskPrio: raiseIntMask(st.maskPrio),
        protStack: st.protStack.append({ owner: "isr", savedMask: st.maskPrio }),
        isrPc: "in_crit",
        semLowWaiting: false,
        lowEvtQ: enqueueUnique(st.lowEvtQ, "SEM"),
      }
    } else {
      st' = { ...st,
        maskPrio: raiseIntMask(st.maskPrio),
        protStack: st.protStack.append({ owner: "isr", savedMask: st.maskPrio }),
        isrPc: "in_crit",
        semCount: st.semCount + 1,
        lostWakeup: st.lostWakeup or (st.lowPc == "sem_arming"),
      }
    },
  }

  action isrTimerFire = all {
    st.curWho == "isr",
    st.isrPc == "in_isr",
    st.lowTimerArmed,
    st.lowWaitKind == "timer",
    st' = { ...st,
      maskPrio: raiseIntMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "isr", savedMask: st.maskPrio }),
      isrPc: "in_crit",
      lowTimerArmed: false,
      lowEvtQ: enqueueUnique(st.lowEvtQ, "TIMER"),
    },
  }

  action isrUnprot = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "isr")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    all {
      st.curWho == "isr",
      st.isrPc == "in_crit",
      canPop,
      st' = { ...st,
        maskPrio: prevMask,
        protStack: dropLastProt(st.protStack),
        isrPc: "in_isr",
        lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
      },
    }
  }

  action isrExit = {
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    val nextStack = if (nPre == 0) -1 else st.preemptStack[nPre - 1].stackId
    all {
      st.curWho == "isr",
      st.isrPc == "in_isr",
      not(ownerInProtStack(st.protStack, "isr")),
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        curStack: nextStack,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        isrPc: "idle",
      },
    }
  }

  action step = any {
    lowStart,
    highStart,
    lowDispatch,
    highDispatch,
    lowWfeCheckEnter,
    lowWfeFastUnprot,
    lowWfeArmAndUnprot,
    lowWfeYield,
    lowDelayEnter,
    lowDelayYield,
    lowSemPendEnter,
    lowSemArmAndUnprot,
    lowSemYield,
    lowMutexEnter,
    lowMutexLeave,
    highMutexEnter,
    highMutexLeave,
    highPostEvt,
    highSemPost,
    highYield,
    isrEnter,
    isrPostEvt,
    isrSemPost,
    isrTimerFire,
    isrUnprot,
    isrExit,
  }

  // 1. Zero mask across yield: no thread yields with maskPrio > 0
  invariant invZeroMaskAcrossYield = all {
    not(st.yieldWithMask),
    (st.curWho == "idle") implies (st.maskPrio == PRIO_IDLE and st.protStack.length() == 0),
    (st.lowState == "waiting") implies not(ownerInProtStack(st.protStack, "low")),
    (st.highState == "waiting") implies not(ownerInProtStack(st.protStack, "high")),
  }

  // 2. No lost wakeup: ISR/EDA post_evt or sem_post during protected wfe/pend never drops wakeup
  invariant invNoLostWakeup = all {
    not(st.lostWakeup),
    (st.lowPc == "wfe_sleeping" and st.evtFlag) implies st.lowEvtQ.length() > 0,
    (st.lowPc == "sem_sleeping" and st.semCount > 0) implies st.lowEvtQ.length() > 0,
  }

  // 3. Priority inheritance & strict base-priority restoration
  invariant invPriorityInheritance = all {
    (st.mtxOwner == "low" and st.mtxHighWaiting) implies (st.lowEffPrio == PRIO_EDA_HIGH),
    (st.mtxOwner != "low") implies (st.lowEffPrio == st.lowBasePrio),
    (st.mtxOwner == "none") implies not(st.mtxHighWaiting),
  }

  // 4. Strict LIFO protect stack & private stack-switch integrity
  invariant invLifoAndStackIntegrity = all {
    st.lifoOk,
    not(st.badStackSwitch),
    (st.protStack.length() == 0) == (st.maskPrio == PRIO_IDLE),
    1.to(st.protStack.length() - 1).forall(i =>
      st.protStack[i - 1].savedMask <= st.protStack[i].savedMask),
    (st.protStack.length() > 0) implies
      (st.protStack[st.protStack.length() - 1].savedMask <= st.maskPrio),
    (st.curWho == "idle") == (st.curPrio == PRIO_IDLE and st.curStack == -1 and st.preemptStack.length() == 0),
    (st.curWho == "low") implies (st.curStack == 0 and st.lowState == "running" and st.lowRetValid and not(st.lowPosValid)),
    (st.curWho == "high") implies (st.curStack == 1 and st.highState == "running" and st.highRetValid and not(st.highPosValid)),
    (st.curWho == "isr") implies (st.curPrio == PRIO_HW_ISR and st.curStack == -1),
    (st.lowState == "waiting") implies (st.curStack != 0),
    (st.highState == "waiting") implies (st.curStack != 1),
    1.to(st.preemptStack.length() - 1).forall(i =>
      st.preemptStack[i - 1].prio < st.preemptStack[i].prio),
    (st.preemptStack.length() > 0) implies
      (st.preemptStack[st.preemptStack.length() - 1].prio < st.curPrio),
  }

  invariant invAll = all {
    invZeroMaskAcrossYield,
    invNoLostWakeup,
    invPriorityInheritance,
    invLifoAndStackIntegrity,
  }

  val notWitnessIsrPreemptSched = not(st.witIsrPreemptSched)
  val notWitnessPiBoost = not(st.witPiBoost)
  val notWitnessPiRestore = not(st.witPiRestore)
  val notWitnessWfeWake = not(st.witWfeWake)
}

// Positive: vsf_protect_int() protects wfe/pend, mutex PI restores base_prio, zero mask across yield
module vsf_thread_prio {
  import vsf_thread_prio_core(WFE_PROTECT_MODE = "int", MUT = "clean").*
}

// Negative mutant 1: using protect_sched instead of protect_int before wfe lets HW ISR preempt & lose wakeup
module vsf_thread_prio_mut_sched_lost_wakeup {
  import vsf_thread_prio_core(WFE_PROTECT_MODE = "sched", MUT = "clean").*
}

// Negative mutant 2: yielding (wfe/delay) while holding maskPrio > 0
module vsf_thread_prio_mut_yield_with_mask {
  import vsf_thread_prio_core(WFE_PROTECT_MODE = "int", MUT = "yield_with_mask").*
}

// Negative mutant 3: failing to restore base_prio on mutex unlock
module vsf_thread_prio_mut_pi_no_restore {
  import vsf_thread_prio_core(WFE_PROTECT_MODE = "int", MUT = "pi_no_restore").*
}
