// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_tgui_mut_pointer_down_stale_loc", "vsf_tgui_mut_refresh_cross_root", "vsf_tgui_mut_queue_drop_notify", "vsf_tgui_mut_queue_overflow_write"], "entries": [{"id": "vsf_tgui_inv", "main": "vsf_tgui", "expect": "pass", "invariants": ["invAll"], "source": "vsf_tgui"}, {"id": "vsf_tgui_mut_depose_dangling_focus", "main": "vsf_tgui_mut_depose_dangling_focus", "expect": "violation", "invariants": ["invAll"], "source": "vsf_tgui"}]}
module vsf_tgui_core {
  const MODE: str

  pure val MAX_Q = 2
  pure val ROOT_IDS = Set(0, 1)
  pure val NODE_IDS = Set(0, 1, 2, 3, 4)

  pure def nodeRoot(n: int): int =
    if (n.in(Set(0, 1, 2))) 0
    else if (n.in(Set(3, 4))) 1
    else -1

  pure def shootNode(root: int, loc: int): int =
    if (root == 0) (if (loc == 0) 1 else 2)
    else if (root == 1) (if (loc == 0) 3 else 4)
    else -1

  type TguiEvt = {
    kind: str,
    target: int,
    loc: int,
    finger: int,
  }

  type TguiState = {
    inited: bool,
    rootNode: int,
    activated: int,
    pointerAbove: int,
    pointerLoc: int,
    fingerDown: bool,
    msgQueue: List[TguiEvt],
    isQueueDrain: bool,
    msgAvailPosted: bool,
    refreshStage: str,
    refreshTilesLeft: int,
    dirtyNodes: Set[int],
    stalePointerDownErr: bool,
    danglingFocusErr: bool,
    crossRootRefreshErr: bool,
    queueOverflowErr: bool,
    lostWakeupErr: bool,
    lastOp: str,
  }

  var st: TguiState
  val vars = st

  pure def enqueueEvt(s: TguiState, e: TguiEvt, op: str): TguiState =
    if (s.msgQueue.length() < MAX_Q) {
      val notify = s.isQueueDrain
      if (MODE == "queue_drop_notify" and notify) {
        {
          ...s,
          msgQueue: s.msgQueue.append(e),
          isQueueDrain: true,
          msgAvailPosted: false,
          lostWakeupErr: true,
          lastOp: op,
        }
      } else {
        {
          ...s,
          msgQueue: s.msgQueue.append(e),
          isQueueDrain: if (notify) false else s.isQueueDrain,
          msgAvailPosted: if (notify) true else s.msgAvailPosted,
          lastOp: op,
        }
      }
    } else if (MODE == "queue_overflow_write") {
      {
        ...s,
        msgQueue: s.msgQueue.append(e),
        queueOverflowErr: true,
        lastOp: op,
      }
    } else {
      { ...s, lastOp: "queue_full_drop" }
    }

  action init = {
    st' = {
      inited: false,
      rootNode: -1,
      activated: -1,
      pointerAbove: -1,
      pointerLoc: 0,
      fingerDown: false,
      msgQueue: [],
      isQueueDrain: true,
      msgAvailPosted: false,
      refreshStage: "idle",
      refreshTilesLeft: 0,
      dirtyNodes: Set(),
      stalePointerDownErr: false,
      danglingFocusErr: false,
      crossRootRefreshErr: false,
      queueOverflowErr: false,
      lostWakeupErr: false,
      lastOp: "init",
    }
  }

  action tguiInit = all {
    not(st.inited),
    st' = {
      ...st,
      inited: true,
      isQueueDrain: true,
      msgAvailPosted: false,
      lastOp: "tgui_init",
    },
  }

  action postSetRoot = {
    nondet r = oneOf(ROOT_IDS)
    val evt = { kind: "set_root", target: r, loc: 0, finger: 0 }
    all {
      st.inited,
      st' = enqueueEvt(st, evt, "post_set_root"),
    }
  }

  action postCloseRoot = {
    val evt = { kind: "depose", target: st.rootNode, loc: 0, finger: 0 }
    all {
      st.inited,
      st.rootNode >= 0,
      st' = enqueueEvt(st, evt, "post_close_root"),
    }
  }

  action postRefresh = {
    nondet target = oneOf(NODE_IDS)
    val evt = { kind: "refresh", target: target, loc: 0, finger: 0 }
    all {
      st.inited,
      st' = enqueueEvt(st, evt, "post_refresh"),
    }
  }

  action postPointerMove = {
    nondet loc = oneOf(Set(0, 1))
    val evt = { kind: "ptr_move", target: -1, loc: loc, finger: 0 }
    all {
      st.inited,
      st' = enqueueEvt(st, evt, "post_ptr_move"),
    }
  }

  action postPointerDown = {
    nondet loc = oneOf(Set(0, 1))
    val evt = { kind: "ptr_down", target: -1, loc: loc, finger: 0 }
    all {
      st.inited,
      not(st.fingerDown),
      val nextSt = enqueueEvt(st, evt, "post_ptr_down")
      st' = { ...nextSt, fingerDown: true },
    }
  }

  action postPointerUp = {
    val evt = { kind: "ptr_up", target: -1, loc: st.pointerLoc, finger: 0 }
    all {
      st.inited,
      st.fingerDown,
      val nextSt = enqueueEvt(st, evt, "post_ptr_up")
      st' = { ...nextSt, fingerDown: false },
    }
  }

  action consumeNext = all {
    st.inited,
    st.refreshStage == "idle",
    st.msgQueue.length() > 0,
    val e = st.msgQueue[0]
    val rest = st.msgQueue.slice(1, st.msgQueue.length())
    val nowEmpty = rest.length() == 0
    val base = {
      ...st,
      msgQueue: rest,
      isQueueDrain: nowEmpty,
      msgAvailPosted: false,
    }
    if (e.kind == "set_root") {
      val rootN = if (e.target == 0) 0 else 3
      st' = {
        ...base,
        rootNode: e.target,
        activated: rootN,
        pointerAbove: rootN,
        lastOp: "consume_set_root",
      }
    } else if (e.kind == "depose") {
      if (MODE == "depose_dangling_focus") {
        st' = {
          ...base,
          rootNode: -1,
          danglingFocusErr: st.danglingFocusErr or (st.activated != -1) or (st.pointerAbove != -1),
          lastOp: "consume_depose",
        }
      } else {
        st' = {
          ...base,
          rootNode: -1,
          activated: -1,
          pointerAbove: -1,
          lastOp: "consume_depose",
        }
      }
    } else if (e.kind == "refresh") {
      if (st.rootNode < 0) {
        st' = { ...base, lastOp: "consume_refresh_no_root" }
      } else if (nodeRoot(e.target) != st.rootNode) {
        if (MODE == "refresh_cross_root") {
          st' = {
            ...base,
            refreshStage: "wait_ll_ready",
            refreshTilesLeft: 1,
            crossRootRefreshErr: true,
            lastOp: "consume_refresh_cross_root",
          }
        } else {
          st' = { ...base, lastOp: "consume_refresh_ignored" }
        }
      } else {
        st' = {
          ...base,
          refreshStage: "wait_ll_ready",
          refreshTilesLeft: 2,
          dirtyNodes: st.dirtyNodes.exclude(Set(e.target)),
          lastOp: "consume_refresh_start",
        }
      }
    } else if (e.kind == "ptr_move") {
      if (st.rootNode < 0) {
        st' = { ...base, pointerLoc: e.loc, lastOp: "consume_ptr_move_no_root" }
      } else {
        val hit = shootNode(st.rootNode, e.loc)
        st' = {
          ...base,
          pointerLoc: e.loc,
          pointerAbove: hit,
          lastOp: "consume_ptr_move",
        }
      }
    } else if (e.kind == "ptr_down") {
      if (st.rootNode < 0) {
        st' = { ...base, lastOp: "consume_ptr_down_no_root" }
      } else if (MODE == "pointer_down_stale_loc") {
        val usedLoc = st.pointerLoc
        val hit = shootNode(st.rootNode, usedLoc)
        st' = {
          ...base,
          pointerAbove: hit,
          activated: hit,
          stalePointerDownErr: st.stalePointerDownErr or (usedLoc != e.loc),
          lastOp: "consume_ptr_down",
        }
      } else {
        val hit = shootNode(st.rootNode, e.loc)
        st' = {
          ...base,
          pointerLoc: e.loc,
          pointerAbove: hit,
          activated: hit,
          lastOp: "consume_ptr_down",
        }
      }
    } else {
      st' = { ...base, lastOp: "consume_ptr_up" }
    },
  }

  action llReady = all {
    st.inited,
    st.refreshStage == "wait_ll_ready",
    st' = {
      ...st,
      refreshStage: "traversing",
      lastOp: "ll_ready",
    },
  }

  action refreshAbort = all {
    st.inited,
    st.refreshStage == "wait_ll_ready",
    st' = {
      ...st,
      refreshStage: "idle",
      refreshTilesLeft: 0,
      lastOp: "refresh_abort",
    },
  }

  action refreshStepDone = all {
    st.inited,
    st.refreshStage == "traversing",
    if (st.refreshTilesLeft > 1) {
      st' = {
        ...st,
        refreshStage: "wait_ll_ready",
        refreshTilesLeft: st.refreshTilesLeft - 1,
        lastOp: "refresh_next_tile",
      }
    } else {
      st' = {
        ...st,
        refreshStage: "idle",
        refreshTilesLeft: 0,
        lastOp: "refresh_done",
      }
    },
  }

  action step = any {
    tguiInit,
    postSetRoot,
    postCloseRoot,
    postRefresh,
    postPointerMove,
    postPointerDown,
    postPointerUp,
    consumeNext,
    llReady,
    refreshAbort,
    refreshStepDone,
  }

  val invTypeOk = all {
    st.msgQueue.length() >= 0 and st.msgQueue.length() <= MAX_Q,
    st.rootNode.in(Set(-1, 0, 1)),
    st.refreshStage.in(Set("idle", "wait_ll_ready", "traversing")),
    st.refreshTilesLeft >= 0 and st.refreshTilesLeft <= 2,
    (st.refreshStage == "idle") == (st.refreshTilesLeft == 0),
  }

  val invFocusBelongsToRoot = all {
    (st.rootNode == -1) implies (st.activated == -1 and st.pointerAbove == -1),
    (st.rootNode >= 0 and st.activated != -1) implies (nodeRoot(st.activated) == st.rootNode),
    (st.rootNode >= 0 and st.pointerAbove != -1) implies (nodeRoot(st.pointerAbove) == st.rootNode),
  }

  val invQueueDrainSync =
    (st.msgQueue.length() > 0 and st.refreshStage == "idle") implies
      (not(st.isQueueDrain) or st.msgAvailPosted)

  val invNoErrors = all {
    not(st.stalePointerDownErr),
    not(st.danglingFocusErr),
    not(st.crossRootRefreshErr),
    not(st.queueOverflowErr),
    not(st.lostWakeupErr),
  }

  val invAll = all {
    invTypeOk,
    invFocusBelongsToRoot,
    invQueueDrainSync,
    invNoErrors,
  }

  temporal propRefreshTerminates =
    (llReady.weakFair(vars) and refreshStepDone.weakFair(vars)) implies
      always((st.refreshStage != "idle") implies eventually(st.refreshStage == "idle"))

  temporal propQueueDrains =
    (consumeNext.weakFair(vars) and llReady.weakFair(vars) and refreshStepDone.weakFair(vars)) implies
      always((st.msgQueue.length() == MAX_Q) implies eventually(st.msgQueue.length() < MAX_Q))
}

module vsf_tgui {
  import vsf_tgui_core(MODE = "contract").*
}

module vsf_tgui_mut_pointer_down_stale_loc {
  import vsf_tgui_core(MODE = "pointer_down_stale_loc").*
}

module vsf_tgui_mut_depose_dangling_focus {
  import vsf_tgui_core(MODE = "depose_dangling_focus").*
}

module vsf_tgui_mut_refresh_cross_root {
  import vsf_tgui_core(MODE = "refresh_cross_root").*
}

module vsf_tgui_mut_queue_drop_notify {
  import vsf_tgui_core(MODE = "queue_drop_notify").*
}

module vsf_tgui_mut_queue_overflow_write {
  import vsf_tgui_core(MODE = "queue_overflow_write").*
}
