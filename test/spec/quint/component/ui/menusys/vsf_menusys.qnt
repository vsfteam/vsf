// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_menusys_mut_item_oob", "vsf_menusys_mut_move_while_updating", "vsf_menusys_mut_leave_no_clear_update", "vsf_menusys_mut_cb_reentry_unbounded"], "entries": [{"id": "vsf_menusys_inv", "main": "vsf_menusys", "expect": "pass", "invariants": ["invAll"], "source": "vsf_menusys"}, {"id": "vsf_menusys_mut_stack_off_by_one", "main": "vsf_menusys_mut_stack_off_by_one", "expect": "violation", "invariants": ["invAll"], "source": "vsf_menusys"}]}
module vsf_menusys_core {
  const MODE: str

  pure val MAX_STACK = 2
  pure val SCREEN_IDS = Set(0, 1, 2)
  pure val MENU_IDS = Set(0, 1)
  pure val ITEM_NUM = 3
  pure val MAX_CB_DEPTH = 2

  type MenusysState = {
    inited: bool,
    stack: List[int],
    stackPos: int,
    itemPos: int -> int,
    itemPosPre: int -> int,
    menuUpdating: int -> bool,
    screenUpdating: int -> bool,
    pollIdx: int,
    cbDepth: int,
    stackOverflowErr: bool,
    itemOobErr: bool,
    moveWhileUpdatingErr: bool,
    staleUpdateErr: bool,
    cbReentryErr: bool,
  }

  var st: MenusysState
  val vars = st

  pure val zeroMenuPos: int -> int = MENU_IDS.mapBy(_ => 0)
  pure val falseMenuUpd: int -> bool = MENU_IDS.mapBy(_ => false)
  pure val trueMenuUpd: int -> bool = MENU_IDS.mapBy(_ => true)
  pure val falseScreenUpd: int -> bool = SCREEN_IDS.mapBy(_ => false)

  pure def hasAnyUpdating(m: int -> bool): bool =
    MENU_IDS.exists(mid => m.get(mid))

  pure def topScreen(s: MenusysState): int =
    if (s.stackPos >= 0 and s.stackPos < s.stack.length()) s.stack[s.stackPos] else -1

  action init = {
    st' = {
      inited: false,
      stack: [],
      stackPos: -1,
      itemPos: zeroMenuPos,
      itemPosPre: zeroMenuPos,
      menuUpdating: falseMenuUpd,
      screenUpdating: falseScreenUpd,
      pollIdx: -1,
      cbDepth: 0,
      stackOverflowErr: false,
      itemOobErr: false,
      moveWhileUpdatingErr: false,
      staleUpdateErr: false,
      cbReentryErr: false,
    }
  }

  action menusysInit = all {
    st' = {
      ...st,
      inited: true,
      stack: [],
      stackPos: -1,
      itemPos: zeroMenuPos,
      itemPosPre: zeroMenuPos,
      menuUpdating: falseMenuUpd,
      screenUpdating: falseScreenUpd,
      pollIdx: -1,
      cbDepth: 0,
    }
  }

  action enterScreen = {
    nondet sid = oneOf(SCREEN_IDS)
    val canPush =
      if (MODE == "stack_off_by_one") st.stackPos < MAX_STACK
      else (st.stackPos + 1) < MAX_STACK
    val prevSid = topScreen(st)
    val clearedUpd =
      if (prevSid >= 0) st.screenUpdating.set(prevSid, false)
      else st.screenUpdating
    val nextUpd = clearedUpd.set(sid, true)
    val nextPos = st.stackPos + 1
    all {
      st.inited,
      canPush,
      not(st.stack.select(x => x == sid).length() > 0),
      st' = {
        ...st,
        stack: st.stack.append(sid),
        stackPos: nextPos,
        itemPos: zeroMenuPos,
        itemPosPre: zeroMenuPos,
        menuUpdating: trueMenuUpd,
        screenUpdating: nextUpd,
        stackOverflowErr: st.stackOverflowErr or (nextPos >= MAX_STACK),
      },
    }
  }

  action leaveScreen = {
    val curSid = topScreen(st)
    val newPos = st.stackPos - 1
    val poppedStack = if (st.stack.length() > 0) st.stack.slice(0, st.stack.length() - 1) else []
    val afterPopUpd =
      if (MODE == "leave_no_clear_update") st.screenUpdating
      else if (curSid >= 0) st.screenUpdating.set(curSid, false)
      else st.screenUpdating
    val resumedSid = if (newPos >= 0 and newPos < poppedStack.length()) poppedStack[newPos] else -1
    val nextUpd =
      if (resumedSid >= 0) afterPopUpd.set(resumedSid, true)
      else afterPopUpd
    val leakedUpdate =
      (MODE == "leave_no_clear_update") and curSid >= 0 and afterPopUpd.get(curSid)
    all {
      st.inited,
      st.stackPos >= 0,
      st' = {
        ...st,
        stack: poppedStack,
        stackPos: newPos,
        menuUpdating: if (resumedSid >= 0) trueMenuUpd else falseMenuUpd,
        screenUpdating: nextUpd,
        staleUpdateErr: st.staleUpdateErr or leakedUpdate,
      },
    }
  }

  action moveItemAbsolute = {
    nondet mid = oneOf(MENU_IDS)
    nondet target = oneOf(Set(0, 1, 2, 3))
    val sid = topScreen(st)
    val validTarget = target >= 0 and target < ITEM_NUM
    val isUpd = st.menuUpdating.get(mid)
    val curPos = st.itemPos.get(mid)
    all {
      st.inited,
      sid >= 0,
      if (MODE == "item_oob_no_guard") true else validTarget,
      if (MODE == "move_while_updating") true else not(isUpd),
      if (not(validTarget)) {
        st' = { ...st, itemOobErr: true }
      } else {
        val changed = curPos != target
        st' = {
          ...st,
          itemPos: if (changed) st.itemPos.set(mid, target) else st.itemPos,
          itemPosPre: if (changed) st.itemPosPre.set(mid, curPos) else st.itemPosPre,
          menuUpdating: if (changed) st.menuUpdating.set(mid, true) else st.menuUpdating,
          screenUpdating: if (changed) st.screenUpdating.set(sid, true) else st.screenUpdating,
          moveWhileUpdatingErr: st.moveWhileUpdatingErr or (isUpd and changed),
        }
      },
    }
  }

  action moveItemRelative = {
    nondet mid = oneOf(MENU_IDS)
    nondet delta = oneOf(Set(-1, 1))
    val sid = topScreen(st)
    val isUpd = st.menuUpdating.get(mid)
    val curPos = st.itemPos.get(mid)
    val nextPos = (curPos + ITEM_NUM + delta) % ITEM_NUM
    all {
      st.inited,
      sid >= 0,
      if (MODE == "move_while_updating") true else not(isUpd),
      st' = {
        ...st,
        itemPos: st.itemPos.set(mid, nextPos),
        itemPosPre: st.itemPosPre.set(mid, curPos),
        menuUpdating: st.menuUpdating.set(mid, true),
        screenUpdating: st.screenUpdating.set(sid, true),
        moveWhileUpdatingErr: st.moveWhileUpdatingErr or isUpd,
      },
    }
  }

  action selectCurItemCallback = {
    val sid = topScreen(st)
    val canEnterCb =
      if (MODE == "cb_reentry_unbounded") st.cbDepth <= MAX_CB_DEPTH
      else st.cbDepth < MAX_CB_DEPTH
    val nextDepth = st.cbDepth + 1
    all {
      st.inited,
      sid >= 0,
      canEnterCb,
      st' = {
        ...st,
        cbDepth: nextDepth,
        cbReentryErr: st.cbReentryErr or (nextDepth > MAX_CB_DEPTH),
      },
    }
  }

  action cbFinish = all {
    st.inited,
    st.cbDepth > 0,
    st' = {
      ...st,
      cbDepth: st.cbDepth - 1,
    },
  }

  action pollStep = {
    val sid = topScreen(st)
    val startIdx = if (st.pollIdx < 0) 0 else st.pollIdx
    all {
      st.inited,
      if (sid < 0) {
        st' = { ...st, pollIdx: -1 }
      } else {
        val m0 = st.menuUpdating.get(0)
        val m1 = st.menuUpdating.get(1)
        val nextPoll =
          if (startIdx == 0 and m0) 1
          else if (startIdx <= 1 and m1) 2
          else if (startIdx != 0) 0
          else -1
        st' = { ...st, pollIdx: nextPoll }
      },
    }
  }

  action menuUpdated0 = {
    val sid = topScreen(st)
    val nextMenuUpd = st.menuUpdating.set(0, false)
    all {
      st.inited,
      sid >= 0,
      st.menuUpdating.get(0),
      st' = {
        ...st,
        menuUpdating: nextMenuUpd,
        screenUpdating: st.screenUpdating.set(sid, hasAnyUpdating(nextMenuUpd)),
      },
    }
  }

  action menuUpdated1 = {
    val sid = topScreen(st)
    val nextMenuUpd = st.menuUpdating.set(1, false)
    all {
      st.inited,
      sid >= 0,
      st.menuUpdating.get(1),
      st' = {
        ...st,
        menuUpdating: nextMenuUpd,
        screenUpdating: st.screenUpdating.set(sid, hasAnyUpdating(nextMenuUpd)),
      },
    }
  }

  action step = any {
    menusysInit,
    enterScreen,
    leaveScreen,
    moveItemAbsolute,
    moveItemRelative,
    selectCurItemCallback,
    cbFinish,
    pollStep,
    menuUpdated0,
    menuUpdated1,
  }

  val invTypeOk = all {
    st.stackPos >= -1,
    st.stack.length() == st.stackPos + 1,
    st.pollIdx >= -1 and st.pollIdx <= 2,
    st.cbDepth >= 0,
  }

  val invStackBounds = all {
    st.stackPos >= -1,
    st.stackPos < MAX_STACK,
    st.stack.length() <= MAX_STACK,
  }

  val invItemBounds = MENU_IDS.forall(mid => all {
    st.itemPos.get(mid) >= 0 and st.itemPos.get(mid) < ITEM_NUM,
    st.itemPosPre.get(mid) >= 0 and st.itemPosPre.get(mid) < ITEM_NUM,
  })

  val invNoErrors = all {
    not(st.stackOverflowErr),
    not(st.itemOobErr),
    not(st.moveWhileUpdatingErr),
    not(st.staleUpdateErr),
    not(st.cbReentryErr),
  }

  val invAll = all {
    invTypeOk,
    invStackBounds,
    invItemBounds,
    invNoErrors,
  }

  temporal propUpdateDrains =
    (menuUpdated0.weakFair(vars) and menuUpdated1.weakFair(vars)) implies
      always((st.stackPos >= 0 and st.menuUpdating.get(0)) implies
        eventually(st.stackPos < 0 or not(st.menuUpdating.get(0))))

  temporal propCallbackReturns =
    cbFinish.weakFair(vars) implies
      always((st.cbDepth == MAX_CB_DEPTH) implies eventually(st.cbDepth < MAX_CB_DEPTH))
}

module vsf_menusys {
  import vsf_menusys_core(MODE = "contract").*
}

module vsf_menusys_mut_stack_off_by_one {
  import vsf_menusys_core(MODE = "stack_off_by_one").*
}

module vsf_menusys_mut_item_oob {
  import vsf_menusys_core(MODE = "item_oob_no_guard").*
}

module vsf_menusys_mut_move_while_updating {
  import vsf_menusys_core(MODE = "move_while_updating").*
}

module vsf_menusys_mut_leave_no_clear_update {
  import vsf_menusys_core(MODE = "leave_no_clear_update").*
}

module vsf_menusys_mut_cb_reentry_unbounded {
  import vsf_menusys_core(MODE = "cb_reentry_unbounded").*
}
