// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_task_fsm_pt_base", "main": "vsf_task_fsm_pt", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §task/fsm 与 pt", "smoke": true}, {"id": "vsf_task_fsm_pt_liveness", "main": "vsf_task_fsm_pt_liveness", "expect": "pass", "invariants": ["invAll"], "temporal": "propAllTerminated", "source": "test/spec/quint/README.md §task/fsm 与 pt"}, {"id": "vsf_task_fsm_pt_m_leak_on_fini", "main": "vsf_task_fsm_pt_m_leak_on_fini", "expect": "violation", "invariants": ["invFrameConservation"], "source": "test/spec/quint/README.md §task/fsm 与 pt", "smoke": true}, {"id": "vsf_task_fsm_pt_m_bad_ret_reset", "main": "vsf_task_fsm_pt_m_bad_ret_reset", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §task/fsm 与 pt"}, {"id": "vsf_task_fsm_pt_m_oor_no_rollback", "main": "vsf_task_fsm_pt_m_oor_no_rollback", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §task/fsm 与 pt"}, {"id": "vsf_task_fsm_pt_m_pop_no_restore_feat", "main": "vsf_task_fsm_pt_m_pop_no_restore_feat", "expect": "violation", "invariants": ["invFeatureRestore"], "source": "test/spec/quint/README.md §task/fsm 与 pt"}, {"id": "vsf_task_fsm_pt_m_pt_yield_fallthrough", "main": "vsf_task_fsm_pt_m_pt_yield_fallthrough", "expect": "violation", "invariants": ["invPtStepOnce"], "source": "test/spec/quint/README.md §task/fsm 与 pt"}, {"id": "vsf_task_fsm_pt_m_ensure_frame_uaf", "main": "vsf_task_fsm_pt_m_ensure_frame_uaf", "expect": "violation", "invariants": ["invNoDanglingHandler"], "source": "test/spec/quint/README.md §task/fsm 与 pt"}, {"id": "vsf_task_fsm_pt_m_block_parent_resume_safety", "main": "vsf_task_fsm_pt_m_block_parent_resume", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_m_block_parent_resume_live", "main": "vsf_task_fsm_pt_m_block_parent_resume", "expect": "violation", "invariants": ["invAll"], "temporal": "propAllTerminated", "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_m_drop_sub_return_safety", "main": "vsf_task_fsm_pt_m_drop_sub_return", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_m_drop_sub_return_live", "main": "vsf_task_fsm_pt_m_drop_sub_return", "expect": "violation", "invariants": ["invAll"], "temporal": "propAllTerminated", "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_w_short_single", "main": "vsf_task_fsm_pt_liveness", "expect": "violation", "invariants": ["notWitnessShortSingleComplete"], "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_w_short_subcall", "main": "vsf_task_fsm_pt_liveness", "expect": "violation", "invariants": ["notWitnessShortSubcallRecover"], "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_w_ensured_return", "main": "vsf_task_fsm_pt", "expect": "violation", "invariants": ["notWitnessEnsuredReturnDispatched"], "source": "VSF spec vsf_task_fsm_pt"}, {"id": "vsf_task_fsm_pt_w_pt_yield", "main": "vsf_task_fsm_pt", "expect": "violation", "invariants": ["notWitnessPtYieldDispatched"], "source": "VSF spec vsf_task_fsm_pt"}]}
module vsf_task_fsm_pt_core {
  const MUT: str
  const POOL_CAP: int
  const MAX_DEPTH: int
  const MAX_OPS: int

  pure val RET_TERM = Set("CPL", "ERR", "ASYN")
  pure val RET_ALL = Set("ON_GOING", "WAIT_EVT", "CPL", "ERR", "ASYN")
  pure val START_KINDS = Set("PT", "FSM", "ENSURED")
  pure val SUB_KINDS = Set("PT", "FSM")

  type Frame = {
    kind: str,
    savedUseFrame: bool,
    savedRetVal: bool,
    pc: int,
    step2Count: int,
  }

  type AbsFrame = {
    kind: str,
    pc: int,
    isRetVal: bool,
  }

  type St = {
    alive: bool,
    frames: List[Frame],
    isUseFrame: bool,
    isRetVal: bool,
    subcallRet: str,
    handlerValid: bool,
    fnMode: str,
    uafDispatched: bool,
    evtQ: List[str],
    poolFree: int,
    peerHeld: int,
    ops: int,
    absAlive: bool,
    absFrames: List[AbsFrame],
    absPendingRet: str,
    witEnsuredReturnDispatched: bool,
    witPtYieldDispatched: bool,
    lastTag: str,
  }

  var st: St

  pure def dropHead(l: List[str]): List[str] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLastFrame(l: List[Frame]): List[Frame] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLastAbs(l: List[AbsFrame]): List[AbsFrame] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def setLastFrame(l: List[Frame], f: Frame): List[Frame] =
    dropLastFrame(l).append(f)

  pure def setLastAbs(l: List[AbsFrame], f: AbsFrame): List[AbsFrame] =
    dropLastAbs(l).append(f)

  pure def postEvt(q: List[str], e: str): List[str] =
    if (e == "YIELD" and q.length() > 0) q
    else q.append(e)

  pure def applyReturn(s: St, tailQ: List[str], retCode: str, tag: str): St = {
    val n = s.frames.length()
    if (n == 0) {
      { ...s,
        alive: false,
        isUseFrame: false,
        isRetVal: false,
        subcallRet: "ON_GOING",
        fnMode: "EVTHANDLER",
        evtQ: [],
        absAlive: false,
        absFrames: [],
        absPendingRet: "NONE",
        lastTag: tag }
    } else {
      val popped = s.frames[n - 1]
      val rest = dropLastFrame(s.frames)
      val restAbs = dropLastAbs(s.absFrames)
      val free1 = s.poolFree + 1
      val nextUse = popped.savedUseFrame
      val nextRet = if (MUT == "pop_no_restore_feat") s.isRetVal else popped.savedRetVal
      val nextPending = if (popped.kind == "FSM") retCode else "NONE"
      if (rest.length() == 0) {
        { ...s,
          alive: false,
          frames: [],
          isUseFrame: false,
          isRetVal: false,
          subcallRet: "ON_GOING",
          fnMode: "EVTHANDLER",
          evtQ: [],
          poolFree: free1,
          absAlive: false,
          absFrames: [],
          absPendingRet: "NONE",
          lastTag: tag }
      } else {
        val caller = rest[rest.length() - 1]
        if (rest.length() == 1 and not(caller.savedUseFrame)) {
          val uaf = MUT == "ensure_frame_uaf"
          { ...s,
            frames: [],
            isUseFrame: false,
            isRetVal: false,
            subcallRet: if (popped.kind == "FSM") retCode else "ON_GOING",
            handlerValid: not(uaf),
            fnMode: if (uaf) "FREED_FRAME" else "EVTHANDLER",
            evtQ: postEvt(tailQ, "RETURN"),
            poolFree: free1 + 1,
            absFrames: [{ kind: "PURE", pc: 1, isRetVal: false }],
            absPendingRet: nextPending,
            lastTag: if (uaf) "uaf_return" else "ensured_auto_free" }
        } else {
          val nextQ = if (MUT == "drop_first_sub_return" and caller.kind == "FSM") tailQ else postEvt(tailQ, "RETURN")
          { ...s,
            frames: rest,
            isUseFrame: nextUse,
            isRetVal: nextRet,
            subcallRet: if (popped.kind == "FSM") retCode else s.subcallRet,
            evtQ: nextQ,
            poolFree: free1,
            absFrames: restAbs,
            absPendingRet: nextPending,
            lastTag: tag }
        }
      }
    }
  }

  action init = all {
    st' = {
      alive: false,
      frames: [],
      isUseFrame: false,
      isRetVal: false,
      subcallRet: "ON_GOING",
      handlerValid: true,
      fnMode: "EVTHANDLER",
      uafDispatched: false,
      evtQ: [],
      poolFree: POOL_CAP,
      peerHeld: 0,
      ops: 0,
      absAlive: false,
      absFrames: [],
      absPendingRet: "NONE",
      witEnsuredReturnDispatched: false,
      witPtYieldDispatched: false,
      lastTag: "init",
    },
  }

  action peerAcquire = all {
    st.peerHeld == 0,
    st.poolFree > 0,
    st.ops < MAX_OPS,
    st' = { ...st,
      peerHeld: 1,
      poolFree: st.poolFree - 1,
      ops: st.ops + 1,
      lastTag: "peer_acq" },
  }

  action peerRelease = all {
    st.peerHeld > 0,
    st' = { ...st,
      peerHeld: st.peerHeld - 1,
      poolFree: st.poolFree + 1,
      lastTag: "peer_rel" },
  }

  action startTask(kind: str): bool = all {
    not(st.alive),
    st.ops < MAX_OPS,
    st.evtQ.length() == 0,
    if (st.poolFree == 0) {
      if (MUT == "oor_no_rollback") {
        st' = { ...st,
          isUseFrame: true,
          ops: st.ops + 1,
          lastTag: "start_oor" }
      } else {
        st' = { ...st,
          ops: st.ops + 1,
          lastTag: "start_oor" }
      }
    } else {
      val rootSavedUse = kind != "ENSURED"
      val rootRetVal = kind == "FSM"
      val f: Frame = {
        kind: kind,
        savedUseFrame: rootSavedUse,
        savedRetVal: rootRetVal,
        pc: 0,
        step2Count: 0,
      }
      val af: AbsFrame = {
        kind: kind,
        pc: 0,
        isRetVal: rootRetVal,
      }
      st' = { ...st,
        alive: true,
        frames: [f],
        isUseFrame: true,
        isRetVal: rootRetVal,
        subcallRet: "ON_GOING",
        handlerValid: true,
        fnMode: "FRAME_LIST",
        evtQ: ["INIT"],
        poolFree: st.poolFree - 1,
        ops: st.ops + 1,
        absAlive: true,
        absFrames: [af],
        absPendingRet: "NONE",
        lastTag: if (kind == "PT") "start_PT" else if (kind == "FSM") "start_FSM" else "start_ENSURED" }
    },
  }

  action postUserEvt = all {
    st.alive,
    st.evtQ.length() == 0,
    st' = { ...st,
      evtQ: ["USER"],
      lastTag: "post_user" },
  }

  action ptYieldOrWait = {
    val n = st.frames.length()
    nondet doYield = oneOf(Bool)
    all {
      st.alive,
      st.evtQ.length() > 0,
      n > 0,
      st.frames[n - 1].kind == "PT",
      st.frames[n - 1].pc == 0,
      st' = {
        val top = st.frames[n - 1]
        val topAbs = st.absFrames[n - 1]
        val tailQ = dropHead(st.evtQ)
        if (doYield) {
          val fallthrough = MUT == "pt_yield_fallthrough"
          val top1 = { ...top, pc: 1, step2Count: if (fallthrough) top.step2Count + 1 else top.step2Count }
          val abs1 = { ...topAbs, pc: 1 }
          { ...st,
            frames: setLastFrame(st.frames, top1),
            absFrames: setLastAbs(st.absFrames, abs1),
            evtQ: postEvt(tailQ, "YIELD"),
            lastTag: "pt_yield" }
        } else {
          val top1 = { ...top, pc: 1 }
          val abs1 = { ...topAbs, pc: 1 }
          { ...st,
            frames: setLastFrame(st.frames, top1),
            absFrames: setLastAbs(st.absFrames, abs1),
            evtQ: tailQ,
            lastTag: "pt_wait" }
        }
      },
    }
  }

  action ptResumeAfterWait = {
    val n = st.frames.length()
    all {
      st.alive,
      st.evtQ.length() > 0,
      n > 0,
      st.frames[n - 1].kind == "PT",
      st.frames[n - 1].pc == 1,
      st.evtQ[0] == "YIELD" or st.evtQ[0] == "USER",
      st' = {
        val top = st.frames[n - 1]
        val top1 = { ...top, pc: 2, step2Count: top.step2Count + 1 }
        val abs1 = { ...st.absFrames[n - 1], pc: 2 }
        val s1 = { ...st,
          frames: setLastFrame(st.frames, top1),
          absFrames: setLastAbs(st.absFrames, abs1),
          witPtYieldDispatched: st.witPtYieldDispatched or (st.evtQ[0] == "YIELD" and MUT != "pt_yield_fallthrough") }
        if (MUT == "pt_yield_fallthrough" and top1.step2Count > 1) {
          { ...s1, evtQ: dropHead(st.evtQ), lastTag: "pt_double_step" }
        } else {
          applyReturn(s1, dropHead(st.evtQ), "NONE", "pt_resume_end")
        }
      },
    }
  }

  action callSub(childKind: str): bool = {
    val n = st.frames.length()
    all {
      st.alive,
      st.evtQ.length() > 0,
      n > 0,
      n < MAX_DEPTH,
      st.ops < MAX_OPS,
      st.frames[n - 1].pc == 0,
      st.absPendingRet == "NONE",
      if (st.poolFree == 0) {
        val top = st.frames[n - 1]
        val tailQ = dropHead(st.evtQ)
        if (MUT == "oor_no_rollback") {
          val topBad = { ...top, pc: 1 }
          st' = { ...st,
            frames: setLastFrame(st.frames, topBad),
            evtQ: tailQ,
            ops: st.ops + 1,
            lastTag: "sub_oor" }
        } else {
          val retryQ = if (top.kind == "FSM" and childKind == "FSM") postEvt(tailQ, "YIELD") else tailQ
          st' = { ...st,
            evtQ: retryQ,
            ops: st.ops + 1,
            lastTag: "sub_oor" }
        }
      } else {
        val top = st.frames[n - 1]
        val top1 = { ...top, pc: 1 }
        val abs1 = { ...st.absFrames[n - 1], pc: 1 }
        val childRetVal = childKind == "FSM"
        val child: Frame = {
          kind: childKind,
          savedUseFrame: st.isUseFrame,
          savedRetVal: st.isRetVal,
          pc: 0,
          step2Count: 0,
        }
        val childAbs: AbsFrame = {
          kind: childKind,
          pc: 0,
          isRetVal: childRetVal,
        }
        val tailQ = dropHead(st.evtQ)
        val tag = if (top.kind == "PT" and childKind == "FSM") "mixed_pt_fsm"
                  else if (top.kind == "FSM" and childKind == "PT") "mixed_fsm_pt"
                  else if (childKind == "PT") "sub_PT"
                  else "sub_FSM"
        st' = { ...st,
          frames: setLastFrame(st.frames, top1).append(child),
          absFrames: setLastAbs(st.absFrames, abs1).append(childAbs),
          isUseFrame: true,
          isRetVal: childRetVal,
          evtQ: postEvt(tailQ, "INIT"),
          poolFree: st.poolFree - 1,
          ops: st.ops + 1,
          lastTag: tag }
      },
    }
  }

  action fsmStep = {
    val n = st.frames.length()
    nondet ret = oneOf(RET_ALL)
    all {
      st.alive,
      st.evtQ.length() > 0,
      n > 0,
      st.frames[n - 1].kind == "FSM",
      st.frames[n - 1].pc == 0,
      st' = {
        val top = st.frames[n - 1]
        val absTop = st.absFrames[n - 1]
        val tailQ = dropHead(st.evtQ)
        if (ret == "ON_GOING") {
          { ...st,
            frames: setLastFrame(st.frames, { ...top, pc: 2 }),
            absFrames: setLastAbs(st.absFrames, { ...absTop, pc: 2 }),
            subcallRet: "ON_GOING",
            evtQ: postEvt(tailQ, "YIELD"),
            lastTag: "fsm_ongoing" }
        } else if (ret == "WAIT_EVT") {
          { ...st,
            frames: setLastFrame(st.frames, { ...top, pc: 2 }),
            absFrames: setLastAbs(st.absFrames, { ...absTop, pc: 2 }),
            subcallRet: "WAIT_EVT",
            evtQ: tailQ,
            lastTag: "fsm_wait" }
        } else {
          val rtag = if (ret == "CPL") "fsm_CPL" else if (ret == "ERR") "fsm_ERR" else "fsm_ASYN"
          applyReturn(st, tailQ, ret, rtag)
        }
      },
    }
  }

  action fsmStepTerminal = {
    val n = st.frames.length()
    nondet ret = oneOf(RET_TERM)
    all {
      st.alive,
      st.evtQ.length() > 0,
      n > 0,
      st.frames[n - 1].kind == "FSM",
      st.frames[n - 1].pc == 2,
      st' = applyReturn(
        st,
        dropHead(st.evtQ),
        ret,
        if (ret == "CPL") "fsm_CPL" else if (ret == "ERR") "fsm_ERR" else "fsm_ASYN"
      ),
    }
  }

  action ensuredComplete = {
    val n = st.frames.length()
    all {
      st.alive,
      st.evtQ.length() > 0,
      n > 0,
      st.frames[n - 1].kind == "ENSURED",
      st.frames[n - 1].pc == 0,
      st' = applyReturn(st, dropHead(st.evtQ), "NONE", "ensured_end"),
    }
  }

  action parentResumeReturn = {
    val n = st.frames.length()
    all {
      MUT != "block_first_parent_resume",
      st.alive,
      st.evtQ.length() > 0,
      st.evtQ[0] == "RETURN",
      n > 0,
      st.frames[n - 1].pc == 1,
      st' = {
        val top = st.frames[n - 1]
        val tailQ = dropHead(st.evtQ)
        val hasTerm = st.subcallRet == "CPL" or st.subcallRet == "ERR" or st.subcallRet == "ASYN"
        val consumedRet = if (hasTerm and MUT == "bad_ret_reset") st.subcallRet else "ON_GOING"
        val top2 = { ...top, pc: 2 }
        val abs2 = { ...st.absFrames[n - 1], pc: 2 }
        val s1 = { ...st,
          frames: setLastFrame(st.frames, top2),
          absFrames: setLastAbs(st.absFrames, abs2),
          subcallRet: consumedRet,
          absPendingRet: "NONE" }
        if (top.kind == "FSM") {
          { ...s1, evtQ: postEvt(tailQ, "YIELD"), lastTag: "parent_consumed_ret" }
        } else if (MUT == "bad_ret_reset" and hasTerm) {
          { ...s1, evtQ: tailQ, lastTag: "parent_stale_ret" }
        } else {
          applyReturn(s1, tailQ, "NONE", "parent_pt_end")
        }
      },
    }
  }

  action pureComplete = all {
    st.alive,
    not(st.isUseFrame),
    st.frames.length() == 0,
    st.evtQ.length() > 0,
    st' = {
      val badDispatch = st.fnMode == "FREED_FRAME"
      val sNext = applyReturn(st, dropHead(st.evtQ), "NONE", "pure_end")
      { ...sNext,
        uafDispatched: st.uafDispatched or badDispatch,
        witEnsuredReturnDispatched: st.witEnsuredReturnDispatched or (not(badDispatch) and st.evtQ[0] == "RETURN") }
    },
  }

  action externalFini = all {
    st.alive,
    st' = {
      val n = st.frames.length()
      val freed = if (MUT == "leak_on_fini" and n > 1) 1 else n
      { ...st,
        alive: false,
        frames: [],
        isUseFrame: false,
        isRetVal: false,
        subcallRet: "ON_GOING",
        fnMode: "EVTHANDLER",
        evtQ: [],
        poolFree: st.poolFree + freed,
        absAlive: false,
        absFrames: [],
        absPendingRet: "NONE",
        lastTag: if (n >= 2) "fini_nested" else "fini_single" }
    },
  }

  action step = any {
    peerAcquire,
    peerRelease,
    startTask("PT"),
    startTask("FSM"),
    startTask("ENSURED"),
    postUserEvt,
    ptYieldOrWait,
    ptResumeAfterWait,
    callSub("PT"),
    callSub("FSM"),
    fsmStep,
    fsmStepTerminal,
    ensuredComplete,
    parentResumeReturn,
    pureComplete,
    externalFini,
  }

  val invFrameConservation = all {
    st.poolFree >= 0,
    st.poolFree <= POOL_CAP,
    st.peerHeld >= 0,
    st.peerHeld <= 1,
    st.poolFree + st.peerHeld + st.frames.length() == POOL_CAP,
    not(st.alive) implies st.frames.length() == 0,
  }

  val invStackWellFormed = all {
    st.frames.length() <= MAX_DEPTH,
    st.isUseFrame implies st.frames.length() > 0,
    (st.alive and not(st.isUseFrame)) implies (st.frames.length() == 0 and not(st.isRetVal)),
    st.alive implies st.evtQ.length() <= 2,
    not(st.alive) implies st.evtQ.length() == 0,
  }

  val invFeatureRestore = all {
    st.frames.length() > 0 implies (st.isRetVal == (st.frames[st.frames.length() - 1].kind == "FSM")),
    1.to(st.frames.length() - 1).forall(i => all {
      st.frames[i].savedUseFrame == true,
      st.frames[i].savedRetVal == (st.frames[i - 1].kind == "FSM"),
    }),
  }

  val invPtStepOnce =
    0.to(st.frames.length() - 1).forall(i => st.frames[i].step2Count <= 1)

  val invNoDanglingHandler = all {
    st.handlerValid,
    not(st.uafDispatched),
    (st.alive and not(st.isUseFrame)) implies (st.fnMode == "EVTHANDLER"),
  }

  val invRefinement = all {
    st.alive == st.absAlive,
    st.alive implies all {
      if (st.isUseFrame) {
        all {
          st.frames.length() == st.absFrames.length(),
          0.to(st.frames.length() - 1).forall(i => all {
            st.frames[i].kind == st.absFrames[i].kind,
            st.frames[i].pc == st.absFrames[i].pc,
            (st.frames[i].kind == "FSM") == st.absFrames[i].isRetVal,
          }),
        }
      } else {
        all {
          st.frames.length() == 0,
          st.absFrames.length() == 1,
          st.absFrames[0].kind == "PURE",
        }
      },
      if (st.absPendingRet == "NONE") {
        st.subcallRet == "ON_GOING" or st.subcallRet == "WAIT_EVT"
      } else {
        st.subcallRet == st.absPendingRet
      },
    },
  }

  invariant invAll = all {
    invFrameConservation,
    invStackWellFormed,
    invFeatureRestore,
    invPtStepOnce,
    invNoDanglingHandler,
    invRefinement,
  }

  val notWitnessNestedSubcall = not(st.frames.length() >= 2)
  val notWitnessPoolExhausted = not(st.lastTag == "sub_oor")
  val notWitnessFsmErr = not(st.lastTag == "fsm_ERR")
  val notWitnessFsmAsyn = not(st.lastTag == "fsm_ASYN")
  val notWitnessPtResume = not(st.lastTag == "pt_resume_end")
  val notWitnessFiniNested = not(st.lastTag == "fini_nested")
  val notWitnessMixedPtFsm = not(st.lastTag == "mixed_pt_fsm")
  val notWitnessEnsuredReturnDispatched = not(st.witEnsuredReturnDispatched)
  val notWitnessPtYieldDispatched = not(st.witPtYieldDispatched)
  val notWitnessShortSingleComplete = not(
    st.ops == 1
      and not(st.alive)
      and st.poolFree == POOL_CAP
      and (st.lastTag == "pt_resume_end"
        or st.lastTag == "fsm_CPL"
        or st.lastTag == "fsm_ERR"
        or st.lastTag == "fsm_ASYN"
        or st.lastTag == "ensured_end")
  )
  val notWitnessShortSubcallRecover = not(
    st.ops < MAX_OPS
      and (st.lastTag == "parent_consumed_ret"
        or st.lastTag == "parent_pt_end"
        or st.lastTag == "ensured_auto_free")
  )

  val vars = (st)

  temporal propAllTerminated =
    (peerRelease.strongFair(vars)
      and postUserEvt.strongFair(vars)
      and ptYieldOrWait.strongFair(vars)
      and ptResumeAfterWait.strongFair(vars)
      and fsmStep.strongFair(vars)
      and fsmStepTerminal.strongFair(vars)
      and ensuredComplete.strongFair(vars)
      and parentResumeReturn.strongFair(vars)
      and pureComplete.strongFair(vars)) implies
    (always((st.alive or st.peerHeld > 0)
        implies eventually(not(st.alive) and st.poolFree == POOL_CAP))
      and always((st.alive and st.frames.length() >= 2)
        implies eventually(
          not(st.alive)
            or st.lastTag == "parent_consumed_ret"
            or st.lastTag == "parent_pt_end"
            or st.lastTag == "ensured_auto_free")))
}

module vsf_task_fsm_pt {
  import vsf_task_fsm_pt_core(MUT = "clean", POOL_CAP = 3, MAX_DEPTH = 3, MAX_OPS = 4).*
}

module vsf_task_fsm_pt_liveness {
  import vsf_task_fsm_pt_core(MUT = "clean", POOL_CAP = 2, MAX_DEPTH = 2, MAX_OPS = 3).*
}

module vsf_task_fsm_pt_m_leak_on_fini {
  import vsf_task_fsm_pt_core(MUT = "leak_on_fini", POOL_CAP = 3, MAX_DEPTH = 3, MAX_OPS = 4).*
}

module vsf_task_fsm_pt_m_bad_ret_reset {
  import vsf_task_fsm_pt_core(MUT = "bad_ret_reset", POOL_CAP = 3, MAX_DEPTH = 3, MAX_OPS = 4).*
}

module vsf_task_fsm_pt_m_oor_no_rollback {
  import vsf_task_fsm_pt_core(MUT = "oor_no_rollback", POOL_CAP = 2, MAX_DEPTH = 3, MAX_OPS = 4).*
}

module vsf_task_fsm_pt_m_pop_no_restore_feat {
  import vsf_task_fsm_pt_core(MUT = "pop_no_restore_feat", POOL_CAP = 3, MAX_DEPTH = 3, MAX_OPS = 4).*
}

module vsf_task_fsm_pt_m_pt_yield_fallthrough {
  import vsf_task_fsm_pt_core(MUT = "pt_yield_fallthrough", POOL_CAP = 2, MAX_DEPTH = 2, MAX_OPS = 3).*
}

module vsf_task_fsm_pt_m_ensure_frame_uaf {
  import vsf_task_fsm_pt_core(MUT = "ensure_frame_uaf", POOL_CAP = 3, MAX_DEPTH = 3, MAX_OPS = 4).*
}

module vsf_task_fsm_pt_m_block_parent_resume {
  import vsf_task_fsm_pt_core(MUT = "block_first_parent_resume", POOL_CAP = 2, MAX_DEPTH = 2, MAX_OPS = 3).*
}

module vsf_task_fsm_pt_m_drop_sub_return {
  import vsf_task_fsm_pt_core(MUT = "drop_first_sub_return", POOL_CAP = 2, MAX_DEPTH = 2, MAX_OPS = 3).*
}
