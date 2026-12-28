// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_btstack_run_loop_base", "main": "vsf_btstack_run_loop", "expect": "pass", "invariants": ["invAll"], "source": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"}, {"id": "vsf_btstack_run_loop_m_drop_empty_cancel", "main": "vsf_btstack_run_loop_m_drop_empty_cancel", "expect": "violation", "invariants": ["invEmptyCancelsTeda"], "source": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"}, {"id": "vsf_btstack_run_loop_m_zero_tick_set_timer", "main": "vsf_btstack_run_loop_m_zero_tick_set_timer", "expect": "violation", "invariants": ["invNoZeroTickArm"], "source": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"}, {"id": "vsf_btstack_run_loop_m_no_protect", "main": "vsf_btstack_run_loop_m_no_protect", "expect": "violation", "invariants": ["invNoRaceCorruption"], "source": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"}, {"id": "vsf_btstack_run_loop_m_hold_lock_in_cb", "main": "vsf_btstack_run_loop_m_hold_lock_in_cb", "expect": "violation", "invariants": ["invLockBalanced"], "source": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"}]}
module vsf_btstack_run_loop_core {
  const MUT: str

  pure val TIMER_IDS = Set(1, 2)
  pure val TICK_DIVISOR_MS = 10
  pure val MAX_OPS = 4

  type TimerRec = {
    id: int,
    timeout: int,
  }

  type St = {
    ops: int,
    nowMs: int,
    timers: List[TimerRec],
    tedaArmed: bool,
    tedaTick: int,
    evtTimerPending: bool,
    schedLockDepth: int,
    schedLockOps: int,
    zeroTickArmError: bool,
    raceCorruptError: bool,
    lockHeldInCbError: bool,
    sawZeroTickPost: bool,
    sawEmptyCancel: bool,
    sawDispatched: bool,
  }

  var st: St
  val vars = st

  pure def hasTimer(ts: List[TimerRec], tid: int): bool =
    ts.foldl(false, (acc, it) => acc or it.id == tid)

  pure def insertSorted(ts: List[TimerRec], rec: TimerRec): List[TimerRec] = {
    val before = ts.select(it => it.timeout <= rec.timeout)
    val after = ts.select(it => it.timeout > rec.timeout)
    before.concat([rec]).concat(after)
  }

  pure def removeFromList(ts: List[TimerRec], tid: int): List[TimerRec] =
    ts.select(it => it.id != tid)

  pure def msToTick(durMs: int): int =
    durMs / TICK_DIVISOR_MS

  pure def applyUpdateTimer(s: St, targetId: int): St = {
    val lockedDepth = if (MUT == "no_protect") s.schedLockDepth else s.schedLockDepth + 1
    val lockOps = if (MUT == "no_protect") s.schedLockOps else s.schedLockOps + 1
    val afterBody =
      if (s.timers.length() == 0) {
        if (MUT == "drop_empty_cancel" and targetId == 0) s
        else { ...s, tedaArmed: false, tedaTick: 0, sawEmptyCancel: s.sawEmptyCancel or s.tedaArmed }
      } else {
        val firstT = s.timers[0]
        if (targetId != 0 and firstT.id != targetId) s
        else if (firstT.timeout > s.nowMs) {
          val dur = firstT.timeout - s.nowMs
          val tick = msToTick(dur)
          if (tick > 0) {
            { ...s, tedaArmed: true, tedaTick: tick }
          } else if (MUT == "zero_tick_set_timer") {
            { ...s, tedaArmed: true, tedaTick: 0, zeroTickArmError: true }
          } else {
            { ...s, tedaArmed: false, tedaTick: 0, evtTimerPending: true, sawZeroTickPost: true }
          }
        } else {
          { ...s, tedaArmed: false, tedaTick: 0, evtTimerPending: true }
        }
      }
    { ...afterBody,
      schedLockDepth: s.schedLockDepth,
      schedLockOps: lockOps,
      raceCorruptError: s.raceCorruptError or (lockedDepth == 0),
    }
  }

  action init = {
    st' = {
      ops: 0,
      nowMs: 100,
      timers: [],
      tedaArmed: false,
      tedaTick: 0,
      evtTimerPending: false,
      schedLockDepth: 0,
      schedLockOps: 0,
      zeroTickArmError: false,
      raceCorruptError: false,
      lockHeldInCbError: false,
      sawZeroTickPost: false,
      sawEmptyCancel: false,
      sawDispatched: false,
    }
  }

  action addTimer(tid: int, timeoutMs: int): bool = {
    val lockedDepth = if (MUT == "no_protect") st.schedLockDepth else st.schedLockDepth + 1
    val lockOps = if (MUT == "no_protect") st.schedLockOps else st.schedLockOps + 1
    val absTimeout = st.nowMs + timeoutMs + 1
    val alreadyIn = hasTimer(st.timers, tid)
    val nextTimers = if (alreadyIn) st.timers else insertSorted(st.timers, { id: tid, timeout: absTimeout })
    val s1 = { ...st,
      ops: st.ops + 1,
      timers: nextTimers,
      schedLockDepth: lockedDepth,
      schedLockOps: lockOps,
      raceCorruptError: st.raceCorruptError or (lockedDepth == 0),
    }
    val s2 = if (alreadyIn) s1 else applyUpdateTimer(s1, tid)
    all {
      st.ops < MAX_OPS,
      st' = { ...s2, schedLockDepth: st.schedLockDepth },
    }
  }

  action removeTimer(tid: int): bool = {
    val lockedDepth = if (MUT == "no_protect") st.schedLockDepth else st.schedLockDepth + 1
    val lockOps = if (MUT == "no_protect") st.schedLockOps else st.schedLockOps + 1
    val wasFirst = st.timers.length() > 0 and st.timers[0].id == tid
    val nextTimers = removeFromList(st.timers, tid)
    val s1 = { ...st,
      ops: st.ops + 1,
      timers: nextTimers,
      schedLockDepth: lockedDepth,
      schedLockOps: lockOps,
      raceCorruptError: st.raceCorruptError or (lockedDepth == 0),
    }
    val s2 = if (wasFirst) applyUpdateTimer(s1, 0) else s1
    all {
      st.ops < MAX_OPS,
      st' = { ...s2, schedLockDepth: st.schedLockDepth },
    }
  }

  action advanceAndDispatch(dtMs: int): bool = {
    val newNow = st.nowMs + dtMs
    val canFire = st.tedaArmed or st.evtTimerPending
    val base = { ...st, ops: st.ops + 1, nowMs: newNow, tedaArmed: false, tedaTick: 0, evtTimerPending: false }
    val lockedOnPop = if (MUT == "no_protect") 0 else 1
    val cbLockDepth = if (MUT == "hold_lock_in_cb") 1 else 0
    val dueTimers = base.timers.select(it => it.timeout <= newNow)
    val remTimers = base.timers.select(it => it.timeout > newNow)
    val sPop = { ...base,
      timers: remTimers,
      schedLockDepth: cbLockDepth,
      schedLockOps: base.schedLockOps + (if (MUT == "no_protect") 0 else 1),
      raceCorruptError: base.raceCorruptError or (lockedOnPop == 0),
      lockHeldInCbError: base.lockHeldInCbError or (dueTimers.length() > 0 and cbLockDepth != 0),
      sawDispatched: base.sawDispatched or (dueTimers.length() > 0),
    }
    val sEnd = applyUpdateTimer({ ...sPop, schedLockDepth: 0 }, 0)
    all {
      st.ops < MAX_OPS,
      canFire,
      st' = sEnd,
    }
  }

  action step = any {
    addTimer(1, 3),
    addTimer(1, 25),
    addTimer(2, 10),
    addTimer(2, 40),
    removeTimer(1),
    removeTimer(2),
    advanceAndDispatch(5),
    advanceAndDispatch(30),
  }

  val invSortedUnique = all {
    st.timers.length() <= 2,
    st.timers.length() == 2 implies (
      st.timers[0].id != st.timers[1].id and
      st.timers[0].timeout <= st.timers[1].timeout
    ),
  }

  val invNoZeroTickArm = all {
    not(st.zeroTickArmError),
    st.tedaArmed implies st.tedaTick > 0,
  }

  val invEmptyCancelsTeda =
    st.timers.length() == 0 implies not(st.tedaArmed)

  val invNoRaceCorruption =
    not(st.raceCorruptError)

  val invLockBalanced = all {
    st.schedLockDepth == 0,
    not(st.lockHeldInCbError),
  }

  invariant invAll = all {
    invSortedUnique,
    invNoZeroTickArm,
    invEmptyCancelsTeda,
    invNoRaceCorruption,
    invLockBalanced,
  }
}

module vsf_btstack_run_loop {
  import vsf_btstack_run_loop_core(MUT = "current").*
}

module vsf_btstack_run_loop_m_drop_empty_cancel {
  import vsf_btstack_run_loop_core(MUT = "drop_empty_cancel").*
}

module vsf_btstack_run_loop_m_zero_tick_set_timer {
  import vsf_btstack_run_loop_core(MUT = "zero_tick_set_timer").*
}

module vsf_btstack_run_loop_m_no_protect {
  import vsf_btstack_run_loop_core(MUT = "no_protect").*
}

module vsf_btstack_run_loop_m_hold_lock_in_cb {
  import vsf_btstack_run_loop_core(MUT = "hold_lock_in_cb").*
}
