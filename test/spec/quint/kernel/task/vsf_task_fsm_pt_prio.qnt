// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_task_fsm_pt_prio", "main": "vsf_task_fsm_pt_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_pt.h (priority lattice)", "smoke": true}, {"id": "vsf_task_fsm_pt_prio_mut_mask_leak", "main": "vsf_task_fsm_pt_mut_mask_leak", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_pt.h (priority lattice)", "smoke": true}, {"id": "vsf_task_fsm_pt_prio_mut_yield_fallthrough", "main": "vsf_task_fsm_pt_prio_mut_yield_fallthrough", "expect": "violation", "invariants": ["invStateLinePreserved"], "source": "source/kernel/task/vsf_pt.h (vsf_pt_yield fallthrough mutant)"}]}
// Priority-lattice concurrency spec for stackless vsf_pt / vsf_task FSMs
// (source/kernel/task/vsf_task.c, vsf_pt.h, __vsf_task_common.h).
// Models stackless PT (PRIO_EDA_LOW) and FSM task (PRIO_EDA_HIGH) + HW ISR (PRIO_HW_ISR).
// Proves:
//   1. Reentrancy safety: an active/preempted stackless PT or FSM is never re-entered before returning.
//   2. State-line preservation: fsm_state is preserved across higher-priority preemption & yields.
//   3. Zero mask leak on vsf_pt_yield / fsm_rt_on_going / fsm_rt_wait_for_evt / return.
//   4. Strict LIFO protect stack & no lost ISR event under vsf_protect_int().
module vsf_task_fsm_pt_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const MUT: str

  pure val MAX_OPS = 24

  type ProtEntry = {
    owner: str,
    savedMask: int,
  }

  type PreemptFrame = {
    who: str,
    prio: int,
  }

  type St = {
    curWho: str,            // "idle" | "pt_low" | "task_high" | "isr"
    curPrio: int,
    maskPrio: int,
    protStack: List[ProtEntry],
    preemptStack: List[PreemptFrame],

    // Stackless vsf_pt at PRIO_EDA_LOW
    ptStarted: bool,
    ptActive: bool,
    ptPc: str,              // "idle" | "running" | "in_crit_int" | "in_crit_sched"
    ptFsmState: int,        // 0 -> 1 -> 2 -> 0
    ptPreemptSnapState: int,
    ptWaitingIsr: bool,
    ptEvtQ: List[str],
    ptStep1Count: int,
    ptCompleted: int,

    // Stackless vsf_task FSM at PRIO_EDA_HIGH (returning fsm_rt_t)
    taskStarted: bool,
    taskActive: bool,
    taskPc: str,            // "idle" | "running" | "in_crit_sched"
    taskFsmState: int,      // 0 -> 1 -> 0
    taskRetVal: str,        // "fsm_rt_on_going" | "fsm_rt_wait_for_evt" | "fsm_rt_cpl"
    taskWaitingIsr: bool,
    taskEvtQ: List[str],
    taskStep1Count: int,
    taskCompleted: int,

    // Shared ISR -> PT / Task signals
    isrPc: str,             // "idle" | "in_isr" | "in_crit"
    ptIsrFlag: bool,
    taskIsrFlag: bool,
    edaSharedVal: int,

    // Trackers & witnesses
    ops: int,
    maskLeakOnYield: bool,
    reentryViolation: bool,
    stateCorrupted: bool,
    lostIsrEvt: bool,
    lifoOk: bool,

    witPreemptedPt: bool,
    witIsrPostedWhileActive: bool,
    witPtCompleted: bool,
    witTaskCompleted: bool,
  }

  var st: St

  pure def dropHeadStr(l: List[str]): List[str] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLastProt(l: List[ProtEntry]): List[ProtEntry] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLastFrame(l: List[PreemptFrame]): List[PreemptFrame] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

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
      maskPrio: PRIO_IDLE,
      protStack: [],
      preemptStack: [],

      ptStarted: false,
      ptActive: false,
      ptPc: "idle",
      ptFsmState: 0,
      ptPreemptSnapState: 0,
      ptWaitingIsr: false,
      ptEvtQ: [],
      ptStep1Count: 0,
      ptCompleted: 0,

      taskStarted: false,
      taskActive: false,
      taskPc: "idle",
      taskFsmState: 0,
      taskRetVal: "fsm_rt_on_going",
      taskWaitingIsr: false,
      taskEvtQ: [],
      taskStep1Count: 0,
      taskCompleted: 0,

      isrPc: "idle",
      ptIsrFlag: false,
      taskIsrFlag: false,
      edaSharedVal: 0,

      ops: 0,
      maskLeakOnYield: false,
      reentryViolation: false,
      stateCorrupted: false,
      lostIsrEvt: false,
      lifoOk: true,

      witPreemptedPt: false,
      witIsrPostedWhileActive: false,
      witPtCompleted: false,
      witTaskCompleted: false,
    },
  }

  action ptStart = all {
    st.ops < MAX_OPS,
    not(st.ptStarted),
    st' = { ...st,
      ops: st.ops + 1,
      ptStarted: true,
      ptFsmState: 0,
      ptStep1Count: 0,
      ptEvtQ: ["INIT"],
    },
  }

  action taskStart = all {
    st.ops < MAX_OPS,
    not(st.taskStarted),
    st' = { ...st,
      ops: st.ops + 1,
      taskStarted: true,
      taskFsmState: 0,
      taskStep1Count: 0,
      taskRetVal: "fsm_rt_on_going",
      taskEvtQ: ["INIT"],
    },
  }

  // Dispatch stackless PT_LOW [C:vsf_evtq_list.c:359 -> __vsf_dispatch_evt]
  action ptDispatchEnter = {
    val hasEvt = st.ptEvtQ.length() > 0
    val evt = if (hasEvt) st.ptEvtQ[0] else "NONE"
    val restQ = if (hasEvt) dropHeadStr(st.ptEvtQ) else []
    val reentered = st.ptActive or whoInPreemptStack(st.preemptStack, "pt_low")
    val prematureWake = (st.ptFsmState == 2 and st.ptWaitingIsr and evt != "ISR_EVT")
    all {
      st.ptStarted,
      not(st.ptActive),
      st.ptPc == "idle",
      hasEvt,
      st.curWho == "idle",
      canPreempt(PRIO_EDA_LOW, st.curPrio, st.maskPrio),
      st' = { ...st,
        curWho: "pt_low",
        curPrio: PRIO_EDA_LOW,
        ptActive: true,
        ptPc: "running",
        ptWaitingIsr: false,
        ptEvtQ: restQ,
        stateCorrupted: st.stateCorrupted or prematureWake,
        reentryViolation: st.reentryViolation or reentered,
      },
    }
  }

  // PT_LOW state 0 -> 1: enter protect_sched, update state & vsf_pt_yield()
  // [C:vsf_pt.h:151 vsf_pt_yield]
  action ptStep0EnterSched = all {
    st.ops < MAX_OPS,
    st.curWho == "pt_low",
    st.ptActive,
    st.ptPc == "running",
    st.ptFsmState == 0,
    st' = { ...st,
      ops: st.ops + 1,
      maskPrio: raiseSchedMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "pt_low", savedMask: st.maskPrio }),
      ptPc: "in_crit_sched",
      edaSharedVal: st.edaSharedVal + 1,
    },
  }

  // Exit protect_sched normally OR leak mask / fallthrough without return on vsf_pt_yield() in mutant!
  action ptStep0YieldReturn = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "pt_low")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    val leak = (MUT == "mask_leak")
    val fallthrough = (MUT == "pt_yield_fallthrough")
    val nextMask = if (leak) st.maskPrio else prevMask
    val nextProt = if (leak) st.protStack else dropLastProt(st.protStack)
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    all {
      st.curWho == "pt_low",
      st.ptActive,
      st.ptPc == "in_crit_sched",
      st.ptFsmState == 0,
      canPop,
      if (fallthrough) {
        st' = { ...st,
          maskPrio: nextMask,
          protStack: nextProt,
          ptActive: true,
          ptPc: "running",
          ptFsmState: 1,
          ptEvtQ: enqueueUnique(st.ptEvtQ, "YIELD"),
          lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
        }
      } else {
        st' = { ...st,
          curWho: nextWho,
          curPrio: nextPrio,
          maskPrio: nextMask,
          protStack: nextProt,
          preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
          ptActive: false,
          ptPc: "idle",
          ptFsmState: 1,
          ptEvtQ: enqueueUnique(st.ptEvtQ, "YIELD"),
          lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
          maskLeakOnYield: st.maskLeakOnYield or (nextMask > PRIO_IDLE) or ownerInProtStack(nextProt, "pt_low"),
        }
      },
    }
  }

  // PT_LOW state 1: enter vsf_protect_int() to test ptIsrFlag before vsf_pt_wfe(ISR_EVT)
  action ptStep1EnterInt = all {
    st.ops < MAX_OPS,
    st.curWho == "pt_low",
    st.ptActive,
    st.ptPc == "running",
    st.ptFsmState == 1,
    st' = { ...st,
      ops: st.ops + 1,
      maskPrio: raiseIntMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "pt_low", savedMask: st.maskPrio }),
      ptPc: "in_crit_int",
      ptStep1Count: st.ptStep1Count + 1,
      stateCorrupted: st.stateCorrupted or (st.ptStep1Count != 0),
    },
  }

  // PT_LOW state 1 commit & unprotect: either fast-path advance to state 2 or wait for ISR_EVT
  action ptStep1CommitAndReturn = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "pt_low")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    val gotIsr = st.ptIsrFlag
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    all {
      st.curWho == "pt_low",
      st.ptActive,
      st.ptPc == "in_crit_int",
      st.ptFsmState == 1,
      canPop,
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        maskPrio: prevMask,
        protStack: dropLastProt(st.protStack),
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        ptActive: false,
        ptPc: "idle",
        ptFsmState: 2,
        ptIsrFlag: if (gotIsr) false else st.ptIsrFlag,
        ptWaitingIsr: not(gotIsr),
        ptEvtQ: if (gotIsr) enqueueUnique(st.ptEvtQ, "YIELD") else st.ptEvtQ,
        lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
      },
    }
  }

  // PT_LOW state 2 -> complete (vsf_pt_end -> vsf_eda_return)
  action ptStep2Complete = {
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    all {
      st.curWho == "pt_low",
      st.ptActive,
      st.ptPc == "running",
      st.ptFsmState == 2,
      st.maskPrio == PRIO_IDLE,
      not(ownerInProtStack(st.protStack, "pt_low")),
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        ptActive: false,
        ptPc: "idle",
        ptFsmState: 0,
        ptStep1Count: 0,
        ptIsrFlag: false,
        ptWaitingIsr: false,
        ptCompleted: st.ptCompleted + 1,
        witPtCompleted: true,
      },
    }
  }

  // Dispatch stackless vsf_task FSM_HIGH at PRIO_EDA_HIGH (may preempt PT_LOW outside protect_sched!)
  // [C:vsf_task.c:89 __vsf_eda_task_evthandler_process_return_value]
  action taskDispatchEnter = {
    val hasEvt = st.taskEvtQ.length() > 0
    val evt = if (hasEvt) st.taskEvtQ[0] else "NONE"
    val restQ = if (hasEvt) dropHeadStr(st.taskEvtQ) else []
    val reentered = st.taskActive or whoInPreemptStack(st.preemptStack, "task_high")
    val preemptingPt = (st.curWho == "pt_low")
    val nextPreempt =
      if (st.curWho == "idle") st.preemptStack
      else st.preemptStack.append({ who: st.curWho, prio: st.curPrio })
    all {
      st.taskStarted,
      not(st.taskActive),
      st.taskPc == "idle",
      hasEvt,
      st.curWho != "task_high",
      canPreempt(PRIO_EDA_HIGH, st.curPrio, st.maskPrio),
      st' = { ...st,
        curWho: "task_high",
        curPrio: PRIO_EDA_HIGH,
        preemptStack: nextPreempt,
        ptPreemptSnapState: if (preemptingPt) st.ptFsmState else st.ptPreemptSnapState,
        taskActive: true,
        taskPc: "running",
        taskWaitingIsr: false,
        taskEvtQ: restQ,
        reentryViolation: st.reentryViolation or reentered,
        witPreemptedPt: st.witPreemptedPt or preemptingPt,
      },
    }
  }

  // TASK_HIGH state 0: enter protect_sched, update shared state, then return fsm_rt_on_going (__vsf_eda_yield)
  action taskStep0EnterSched = all {
    st.ops < MAX_OPS,
    st.curWho == "task_high",
    st.taskActive,
    st.taskPc == "running",
    st.taskFsmState == 0,
    st' = { ...st,
      ops: st.ops + 1,
      maskPrio: raiseSchedMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "task_high", savedMask: st.maskPrio }),
      taskPc: "in_crit_sched",
      edaSharedVal: st.edaSharedVal + 1,
    },
  }

  action taskStep0OnGoingReturn = {
    val n = st.protStack.length()
    val canPop = n > 0 and topProtOwnerIs(st.protStack, "task_high")
    val prevMask = if (canPop) st.protStack[n - 1].savedMask else 0
    val leak = (MUT == "mask_leak")
    val nextMask = if (leak) st.maskPrio else prevMask
    val nextProt = if (leak) st.protStack else dropLastProt(st.protStack)
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    all {
      st.curWho == "task_high",
      st.taskActive,
      st.taskPc == "in_crit_sched",
      st.taskFsmState == 0,
      canPop,
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        maskPrio: nextMask,
        protStack: nextProt,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        taskActive: false,
        taskPc: "idle",
        taskFsmState: 1,
        taskRetVal: "fsm_rt_on_going",
        taskEvtQ: enqueueUnique(st.taskEvtQ, "YIELD"),
        lifoOk: st.lifoOk and canPop and prevMask <= st.maskPrio,
        maskLeakOnYield: st.maskLeakOnYield or (nextMask > PRIO_IDLE) or ownerInProtStack(nextProt, "task_high"),
      },
    }
  }

  // TASK_HIGH state 1: wait for ISR_EVT (fsm_rt_wait_for_evt) or complete (fsm_rt_cpl)
  action taskStep1WaitOrCpl = {
    val nPre = st.preemptStack.length()
    val nextWho = if (nPre == 0) "idle" else st.preemptStack[nPre - 1].who
    val nextPrio = if (nPre == 0) PRIO_IDLE else st.preemptStack[nPre - 1].prio
    val gotIsr = st.taskIsrFlag
    all {
      st.curWho == "task_high",
      st.taskActive,
      st.taskPc == "running",
      st.taskFsmState == 1,
      st.maskPrio == PRIO_IDLE,
      not(ownerInProtStack(st.protStack, "task_high")),
      if (gotIsr) {
        st' = { ...st,
          curWho: nextWho,
          curPrio: nextPrio,
          preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
          taskActive: false,
          taskPc: "idle",
          taskFsmState: 0,
          taskStep1Count: 0,
          taskRetVal: "fsm_rt_cpl",
          taskIsrFlag: false,
          taskWaitingIsr: false,
          taskCompleted: st.taskCompleted + 1,
          witTaskCompleted: true,
        }
      } else {
        st' = { ...st,
          curWho: nextWho,
          curPrio: nextPrio,
          preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
          taskActive: false,
          taskPc: "idle",
          taskFsmState: 1,
          taskStep1Count: st.taskStep1Count + 1,
          taskRetVal: "fsm_rt_wait_for_evt",
          taskWaitingIsr: true,
        }
      },
    }
  }

  // HW ISR (PRIO_HW_ISR > PRIO_SCHED_MAX) preempts PT_LOW or TASK_HIGH outside vsf_protect_int()
  action isrEnter = {
    val preemptingPt = (st.curWho == "pt_low")
    val nextPreempt =
      if (st.curWho == "idle") st.preemptStack
      else st.preemptStack.append({ who: st.curWho, prio: st.curPrio })
    all {
      st.ops < MAX_OPS,
      st.isrPc == "idle",
      st.curWho != "isr",
      canPreempt(PRIO_HW_ISR, st.curPrio, st.maskPrio),
      st' = { ...st,
        ops: st.ops + 1,
        curWho: "isr",
        curPrio: PRIO_HW_ISR,
        preemptStack: nextPreempt,
        ptPreemptSnapState: if (preemptingPt) st.ptFsmState else st.ptPreemptSnapState,
        isrPc: "in_isr",
        witPreemptedPt: st.witPreemptedPt or preemptingPt,
      },
    }
  }

  action isrPostPtEvt = all {
    st.curWho == "isr",
    st.isrPc == "in_isr",
    not(st.ptIsrFlag),
    st.ptStarted,
    st' = { ...st,
      maskPrio: raiseIntMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "isr", savedMask: st.maskPrio }),
      isrPc: "in_crit",
      ptIsrFlag: true,
      ptEvtQ: if (st.ptWaitingIsr) enqueueUnique(st.ptEvtQ, "ISR_EVT") else st.ptEvtQ,
      lostIsrEvt: st.lostIsrEvt or (st.ptPc == "in_crit_int"),
      witIsrPostedWhileActive: st.witIsrPostedWhileActive or st.ptActive,
    },
  }

  action isrPostTaskEvt = all {
    st.curWho == "isr",
    st.isrPc == "in_isr",
    not(st.taskIsrFlag),
    st.taskStarted,
    st' = { ...st,
      maskPrio: raiseIntMask(st.maskPrio),
      protStack: st.protStack.append({ owner: "isr", savedMask: st.maskPrio }),
      isrPc: "in_crit",
      taskIsrFlag: true,
      taskEvtQ: if (st.taskWaitingIsr) enqueueUnique(st.taskEvtQ, "ISR_EVT") else st.taskEvtQ,
      witIsrPostedWhileActive: st.witIsrPostedWhileActive or st.taskActive,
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
    all {
      st.curWho == "isr",
      st.isrPc == "in_isr",
      not(ownerInProtStack(st.protStack, "isr")),
      st' = { ...st,
        curWho: nextWho,
        curPrio: nextPrio,
        preemptStack: if (nPre == 0) [] else dropLastFrame(st.preemptStack),
        isrPc: "idle",
      },
    }
  }

  action step = any {
    ptStart,
    taskStart,
    ptDispatchEnter,
    ptStep0EnterSched,
    ptStep0YieldReturn,
    ptStep1EnterInt,
    ptStep1CommitAndReturn,
    ptStep2Complete,
    taskDispatchEnter,
    taskStep0EnterSched,
    taskStep0OnGoingReturn,
    taskStep1WaitOrCpl,
    isrEnter,
    isrPostPtEvt,
    isrPostTaskEvt,
    isrUnprot,
    isrExit,
  }

  // 1. Reentrancy safety: active or preempted stackless handlers are never re-entered
  invariant invReentrancySafe = all {
    not(st.reentryViolation),
    st.ptActive == (st.curWho == "pt_low" or whoInPreemptStack(st.preemptStack, "pt_low")),
    st.taskActive == (st.curWho == "task_high" or whoInPreemptStack(st.preemptStack, "task_high")),
    st.preemptStack.length() <= 2,
    1.to(st.preemptStack.length() - 1).forall(i =>
      st.preemptStack[i - 1].prio < st.preemptStack[i].prio),
    (st.preemptStack.length() > 0) implies
      (st.preemptStack[st.preemptStack.length() - 1].prio < st.curPrio),
  }

  // 2. State-line preservation across preemption and yields
  invariant invStateLinePreserved = all {
    not(st.stateCorrupted),
    0 <= st.ptFsmState and st.ptFsmState <= 2,
    0 <= st.taskFsmState and st.taskFsmState <= 2,
    st.ptStep1Count <= 1,
    whoInPreemptStack(st.preemptStack, "pt_low") implies (st.ptFsmState == st.ptPreemptSnapState),
    (st.ptFsmState == 0) implies not(st.ptWaitingIsr),
  }

  // 3. Zero mask leak on vsf_pt_yield / fsm_rt_on_going / handler return
  invariant invZeroMaskLeak = all {
    not(st.maskLeakOnYield),
    (st.curWho == "idle") == (st.curPrio == PRIO_IDLE and st.preemptStack.length() == 0),
    (st.curWho == "idle") implies (st.maskPrio == PRIO_IDLE and st.protStack.length() == 0),
    not(st.ptActive) implies not(ownerInProtStack(st.protStack, "pt_low")),
    not(st.taskActive) implies not(ownerInProtStack(st.protStack, "task_high")),
  }

  // 4. Strict LIFO protect stack & no lost ISR event
  invariant invLifoAndNoLostEvt = all {
    st.lifoOk,
    not(st.lostIsrEvt),
    (st.protStack.length() == 0) == (st.maskPrio == PRIO_IDLE),
    1.to(st.protStack.length() - 1).forall(i =>
      st.protStack[i - 1].savedMask <= st.protStack[i].savedMask),
    (st.protStack.length() > 0) implies
      (st.protStack[st.protStack.length() - 1].savedMask <= st.maskPrio),
    (st.ptWaitingIsr and st.ptIsrFlag) implies st.ptEvtQ.length() > 0,
    (st.taskWaitingIsr and st.taskIsrFlag) implies st.taskEvtQ.length() > 0,
  }

  invariant invAll = all {
    invReentrancySafe,
    invStateLinePreserved,
    invZeroMaskLeak,
    invLifoAndNoLostEvt,
  }

  val notWitnessPreemptedPt = not(st.witPreemptedPt)
  val notWitnessIsrPostedWhileActive = not(st.witIsrPostedWhileActive)
  val notWitnessPtCompleted = not(st.witPtCompleted)
  val notWitnessTaskCompleted = not(st.witTaskCompleted)
}

// Positive: stackless vsf_pt & vsf_task FSM across EDA priorities + HW ISR
module vsf_task_fsm_pt_prio {
  import vsf_task_fsm_pt_prio_core(MUT = "clean").*
}

// Negative mutant: vsf_pt_yield / fsm_rt_on_going returns with maskPrio > 0 leaked
module vsf_task_fsm_pt_mut_mask_leak {
  import vsf_task_fsm_pt_prio_core(MUT = "mask_leak").*
}

// Negative mutant: vsf_pt_yield() falls through without returning while posting VSF_EVT_YIELD
module vsf_task_fsm_pt_prio_mut_yield_fallthrough {
  import vsf_task_fsm_pt_prio_core(MUT = "pt_yield_fallthrough").*
}
