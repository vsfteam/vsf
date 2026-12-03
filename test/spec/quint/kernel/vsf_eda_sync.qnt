module vsf_eda_sync_core {
  const KINDSW: str
  const MUT: str
  const ENV: str
  const MAXCNT: int
  const HAS_OWNER: bool
  const MANUAL: bool
  const MAXOPS: int
  const DYN_PRIO: bool

  pure val EDAS = 0.to(2)
  pure val EDA_PRIO = Map(0 -> 1, 1 -> 1, 2 -> 2)
  pure val MAXINC = 2

  type Eda = {
    prio: int,
    enqPrio: int,
    phase: str,
    evtList: List[str],
    limitted: bool,
    syncGot: bool,
    armed: bool,
    hasMutex: bool,
    gotCount: int,
    wakeCount: int,
    reason: str,
    reasonOk: bool,
    terminated: bool,
  }

  type St = {
    edas: int -> Eda,
    cur: int,
    owner: int,
    pendingList: List[int],
    refWaiters: List[int],
    orderOk: bool,
    multiHandoutSeen: bool,
    dynPrioEnqSeen: bool,
    dynPrioHandoutSeen: bool,
    krq: int,
    ops: int,
    incAccepted: int,
    overrunSeen: bool,
    rejectedSeen: bool,
    timerLostSeen: bool,
    tryFail: bool,
  }

  var st: St

  pure val idleEda: Eda = {
    prio: 0, enqPrio: 0, phase: "run", evtList: [], limitted: false, syncGot: false,
    armed: false, hasMutex: false, gotCount: 0, wakeCount: 0, reason: "none",
    reasonOk: true, terminated: false,
  }

  pure def hasElem(l: List[int], x: int): bool =
    l.foldl(false, (acc, e) => acc or e == x)

  pure def dropHeadS(l: List[str]): List[str] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropHeadI(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropTailI(l: List[int]): List[int] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def expectedWinner(rw: List[int], edas: int -> Eda): int =
    if (HAS_OWNER) {
      range(1, rw.length()).foldl(rw[0], (best, k) => {
        val w = rw[k]
        if (edas.get(w).enqPrio > edas.get(best).enqPrio) w else best
      })
    } else {
      rw[0]
    }

  pure def removeOne(l: List[int], x: int): List[int] =
    range(0, l.length()).foldl([], (acc, k) =>
      if (l[k] == x and range(0, k).foldl(true, (seen, j) => seen and l[j] != x)) acc
      else acc.append(l[k]))

  pure def insertByPrio(l: List[int], x: int, xp: int, edas: int -> Eda): List[int] = {
    val r = range(0, l.length()).foldl({ done: false, out: [] }, (acc, k) => {
      val e = l[k]
      val ep = if (MUT == "base_prio_only") EDA_PRIO.get(e) else edas.get(e).enqPrio
      if (acc.done) { done: true, out: acc.out.append(e) }
      else if (ep < xp) { done: true, out: acc.out.append(x).append(e) }
      else { done: false, out: acc.out.append(e) }
    })
    if (r.done) r.out else r.out.append(x)
  }

  action init = all {
    st' = {
      edas: EDAS.mapBy(i => { ...idleEda, prio: EDA_PRIO.get(i), enqPrio: EDA_PRIO.get(i) }),
      cur: if (KINDSW == "mutex") 1 else 0,
      owner: -1,
      pendingList: [],
      refWaiters: [],
      orderOk: true,
      multiHandoutSeen: false,
      dynPrioEnqSeen: false,
      dynPrioHandoutSeen: false,
      krq: 0,
      ops: 0,
      incAccepted: 0,
      overrunSeen: false,
      rejectedSeen: false,
      timerLostSeen: false,
      tryFail: false,
    },
  }

  pure def acquireFast(s: St, e: int): St = {
    val ed = s.edas.get(e)
    { ...s,
      cur: if (MANUAL) s.cur else s.cur - 1,
      owner: if (HAS_OWNER) e else s.owner,
      edas: s.edas.set(e, { ...ed,
        gotCount: ed.gotCount + 1,
        hasMutex: if (HAS_OWNER) true else ed.hasMutex }) }
  }

  pure def handoutOnce(s: St): St =
    if (s.cur > 0 and s.pendingList.length() > 0) {
      val pickTail = MUT == "sem_lifo"
      val h = if (pickTail) s.pendingList[s.pendingList.length() - 1] else s.pendingList[0]
      val nextPending = if (pickTail) dropTailI(s.pendingList) else dropHeadI(s.pendingList)
      val ok = s.refWaiters.length() > 0 and h == expectedWinner(s.refWaiters, s.edas)
      val multi = s.refWaiters.length() >= 2
      val ed = s.edas.get(h)
      val dynHandout = multi and ed.enqPrio != EDA_PRIO.get(h)
      { ...s,
        pendingList: nextPending,
        refWaiters: removeOne(s.refWaiters, h),
        orderOk: s.orderOk and ok,
        multiHandoutSeen: s.multiHandoutSeen or multi,
        dynPrioHandoutSeen: s.dynPrioHandoutSeen or dynHandout,
        cur: if (MANUAL) s.cur else s.cur - 1,
        owner: if (HAS_OWNER) h else s.owner,
        edas: s.edas.set(h, { ...ed,
          syncGot: true,
          gotCount: ed.gotCount + 1,
          hasMutex: if (HAS_OWNER) true else ed.hasMutex,
          evtList: ed.evtList.append("SYNC") }) }
    } else s

  pure def handout(s: St): St = handoutOnce(handoutOnce(handoutOnce(s)))

  pure def increaseApply(s: St): St =
    if (MUT != "sem_overrun" and s.cur >= MAXCNT) {
      { ...s, overrunSeen: true }
    } else {
      handout({ ...s, cur: s.cur + 1, incAccepted: s.incAccepted + 1,
        owner: if (HAS_OWNER) -1 else s.owner })
    }

  action pend(e: int): bool = {
    nondet t = oneOf(Set(0, 1))
    val ed = st.edas.get(e)
    val effPrio = ed.prio
    val keyPrio = if (MUT == "base_prio_only") EDA_PRIO.get(e) else effPrio
    val edas1 = st.edas.set(e, { ...ed,
      phase: "pend", limitted: true, armed: true,
      wakeCount: 0, reason: "none", enqPrio: effPrio })
    val edas2 =
      if (HAS_OWNER and DYN_PRIO and st.owner != -1) {
        val ow = edas1.get(st.owner)
        if (effPrio > ow.prio) edas1.set(st.owner, { ...ow, prio: effPrio }) else edas1
      } else edas1
    all {
      st.ops < MAXOPS,
      ed.phase == "run",
      not(ed.terminated),
      not(hasElem(st.pendingList, e)),
      not(HAS_OWNER and st.owner == e),
      if (st.cur > 0 and st.pendingList.length() == 0) {
        st' = { ...acquireFast(st, e), ops: st.ops + 1 }
      } else if (t == 0) {
        st' = { ...st, ops: st.ops + 1, tryFail: true }
      } else {
        st' = { ...st, ops: st.ops + 1,
          pendingList: if (HAS_OWNER and MUT != "mutex_fifo")
            insertByPrio(st.pendingList, e, keyPrio, st.edas)
          else st.pendingList.append(e),
          refWaiters: st.refWaiters.append(e),
          dynPrioEnqSeen: st.dynPrioEnqSeen or (effPrio != EDA_PRIO.get(e)),
          edas: edas2 }
      }
    }
  }

  action increaseTask(): bool = all {
    not(HAS_OWNER),
    st.ops < MAXOPS,
    st.incAccepted < MAXINC,
    st' = { ...increaseApply(st), ops: st.ops + 1 },
  }

  action releaseBy(e: int): bool = {
    val ed = st.edas.get(e)
    val s0 = { ...st, edas: st.edas.set(e, { ...ed, hasMutex: false,
      prio: if (DYN_PRIO) EDA_PRIO.get(e) else ed.prio }) }
    all {
      HAS_OWNER,
      st.ops < MAXOPS,
      st.incAccepted < MAXINC,
      not(ed.terminated),
      if (MUT == "non_owner_release") not(ed.hasMutex) else ed.hasMutex,
      st' = { ...increaseApply(s0), ops: st.ops + 1 },
    }
  }

  action boostPrio(e: int): bool = {
    val ed = st.edas.get(e)
    all {
      DYN_PRIO,
      HAS_OWNER,
      st.ops < MAXOPS,
      ed.phase == "run",
      not(ed.terminated),
      not(hasElem(st.pendingList, e)),
      ed.prio == EDA_PRIO.get(e),
      ed.prio < 3,
      st' = { ...st, ops: st.ops + 1,
        edas: st.edas.set(e, { ...ed, prio: 3 }) },
    }
  }

  action isrRaise(): bool = all {
    not(HAS_OWNER),
    st.ops < MAXOPS,
    st.krq == 0,
    st.incAccepted < MAXINC,
    st' = { ...st, krq: 1, ops: st.ops + 1 },
  }

  action kernelRun(): bool = all {
    st.krq > 0,
    st.incAccepted < MAXINC,
    st' = increaseApply({ ...st, krq: 0 }),
  }

  action deliverEvent(e: int): bool = {
    val ed = st.edas.get(e)
    val ev = ed.evtList[0]
    val rest = dropHeadS(ed.evtList)
    all {
      ed.evtList.length() > 0,
      not(ed.terminated),
      if (ev == "SYNC") {
        st' = { ...st, edas: st.edas.set(e, { ...ed, evtList: rest, phase: "run",
          syncGot: false, limitted: false, armed: false,
          wakeCount: ed.wakeCount + 1, reason: "GET",
          reasonOk: ed.syncGot }) }
      } else if (ev == "CANCEL") {
        st' = { ...st, edas: st.edas.set(e, { ...ed, evtList: rest, phase: "run",
          syncGot: false, limitted: false, armed: false,
          wakeCount: ed.wakeCount + 1, reason: "CANCEL",
          reasonOk: ed.syncGot }) }
      } else if (ev == "TIMER") {
        if (ed.syncGot) {
          if (MUT == "double_wake") {
            st' = { ...st,
              pendingList: removeOne(st.pendingList, e),
              refWaiters: removeOne(st.refWaiters, e),
              edas: st.edas.set(e, { ...ed, evtList: rest, phase: "run",
                syncGot: false, limitted: false, armed: false,
                wakeCount: ed.wakeCount + 1, reason: "TIMEOUT",
                reasonOk: false }) }
          } else {
            st' = { ...st, edas: st.edas.set(e, { ...ed, evtList: rest,
              reason: "PENDING", reasonOk: true }) }
          }
        } else {
          st' = { ...st,
            pendingList: removeOne(st.pendingList, e),
            refWaiters: removeOne(st.refWaiters, e),
            edas: st.edas.set(e, { ...ed, evtList: rest, phase: "run",
              limitted: false, armed: false,
              wakeCount: ed.wakeCount + 1, reason: "TIMEOUT",
              reasonOk: hasElem(st.pendingList, e) }) }
        }
      } else {
        st' = { ...st, edas: st.edas.set(e, { ...ed, evtList: rest,
          reasonOk: ed.reasonOk }) }
      }
    }
  }

  action postOther(e: int): bool = {
    val ed = st.edas.get(e)
    all {
      ENV != "no_foreign_post",
      st.ops < MAXOPS,
      not(ed.terminated),
      if (ed.limitted and ed.evtList.length() > 0) {
        all {
          not(st.rejectedSeen),
          st' = { ...st, rejectedSeen: true, ops: st.ops + 1 }
        }
      } else {
        st' = { ...st, ops: st.ops + 1,
          edas: st.edas.set(e, { ...ed, evtList: ed.evtList.append("OTHER") }) }
      }
    }
  }

  action timerFire(): bool = {
    nondet e = oneOf(EDAS.filter(i => st.edas.get(i).armed))
    val ed = st.edas.get(e)
    if (ed.limitted and ed.evtList.length() > 0 and MUT != "timer_rearm") {
      all {
        not(st.timerLostSeen),
        st' = { ...st, timerLostSeen: true,
          edas: st.edas.set(e, { ...ed, armed: false }) },
      }
    } else if (ed.limitted and ed.evtList.length() > 0) {
      all {
        st' = st,
      }
    } else {
      all {
        st' = { ...st,
          edas: st.edas.set(e, { ...ed, armed: false,
            evtList: ed.evtList.append("TIMER") }) },
      }
    }
  }

  action finiOther(e: int): bool = {
    val ed = st.edas.get(e)
    val inPending = hasElem(st.pendingList, e)
    all {
      not(ed.terminated),
      not(inPending) or MUT == "fini_pending",
      if (HAS_OWNER) not(ed.hasMutex) else true,
      st' = { ...st, ops: st.ops + 1,
        edas: st.edas.set(e, { ...ed, terminated: true, phase: "run",
          limitted: false, armed: false, evtList: [] }) },
    }
  }

  pure def cancelPop(s: St): St =
    if (s.pendingList.length() > 0) {
      val h = s.pendingList[0]
      val ed = s.edas.get(h)
      { ...s,
        pendingList: dropHeadI(s.pendingList),
        refWaiters: removeOne(s.refWaiters, h),
        edas: s.edas.set(h, { ...ed, syncGot: true,
          evtList: ed.evtList.append("CANCEL") }) }
    } else s

  pure def cancelApply(s: St): St = cancelPop(cancelPop(cancelPop(s)))

  action syncCancel(): bool = all {
    st.ops < MAXOPS,
    st.pendingList.length() > 0,
    st' = { ...cancelApply(st), ops: st.ops + 1 },
  }

  action step = any {
    pend(0), pend(1), pend(2),
    increaseTask,
    releaseBy(0), releaseBy(1), releaseBy(2),
    boostPrio(0), boostPrio(1), boostPrio(2),
    isrRaise, kernelRun,
    deliverEvent(0), deliverEvent(1), deliverEvent(2),
    postOther(0), postOther(1), postOther(2),
    timerFire,
    finiOther(0), finiOther(1), finiOther(2),
    syncCancel,
  }

  val invCount = all {
    st.cur >= 0,
    st.cur <= MAXCNT,
    if (HAS_OWNER) all {
      st.cur <= 1,
      (st.owner == -1) == (st.cur == 1),
      0.to(2).forall(i => {
        val ed = st.edas.get(i)
        if (ed.hasMutex) all { st.owner == i, not(ed.terminated) } else true
      }),
    } else true,
  }

  val invConserve = all {
    st.incAccepted <= MAXINC,
    if (MANUAL) true
    else st.cur + range(0, 3).foldl(0, (acc, i) => acc + st.edas.get(i).gotCount)
      == st.incAccepted + (if (KINDSW == "mutex") 1 else 0),
  }

  val invSingleWake = 0.to(2).forall(i => {
    val ed = st.edas.get(i)
    all {
      ed.wakeCount <= 1,
      ed.reason.in(Set("none", "GET", "TIMEOUT", "CANCEL", "PENDING")),
      ed.reasonOk,
    }
  })

  val invNoEvtAfterFini = 0.to(2).forall(i => {
    val ed = st.edas.get(i)
    ed.terminated implies all {
      ed.evtList.length() == 0,
      not(ed.armed),
      not(hasElem(st.pendingList, i)),
    }
  })

  val invWaitOrder = all {
    st.orderOk,
    st.pendingList.length() == st.refWaiters.length(),
    0.to(2).forall(i => hasElem(st.pendingList, i) == hasElem(st.refWaiters, i)),
  }

  val invPrioInherit =
    if (HAS_OWNER and DYN_PRIO and st.owner != -1) {
      0.to(2).forall(i =>
        hasElem(st.pendingList, i) implies st.edas.get(st.owner).prio >= st.edas.get(i).enqPrio
      )
    } else true

  invariant invAll = all {
    invCount, invConserve, invSingleWake, invNoEvtAfterFini, invWaitOrder, invPrioInherit,
  }

  val witnessPostRejected = st.rejectedSeen
  val witnessTimerLost = st.timerLostSeen
  val witnessOverrun = st.overrunSeen
  val witnessMultiWaiterHandout = st.multiHandoutSeen
  val invNoMultiWaiterHandoutWitness = not(st.multiHandoutSeen)
  val witnessDynPrioEnq = st.dynPrioEnqSeen
  val invNoDynPrioEnqWitness = not(st.dynPrioEnqSeen)
  val witnessDynPrioHandout = st.dynPrioHandoutSeen
  val invNoDynPrioHandoutWitness = not(st.dynPrioHandoutSeen)

  def unresolved(i: int): bool = {
    val ed = st.edas.get(i)
    ed.phase == "pend" or ed.evtList.length() > 0
  }

  val vars = (st)

  temporal propAllResolved =
    (timerFire.strongFair(vars)
      and deliverEvent(0).strongFair(vars) and deliverEvent(1).strongFair(vars)
      and deliverEvent(2).strongFair(vars)
      and kernelRun.strongFair(vars) and increaseTask.strongFair(vars)) implies
    always((st.ops == MAXOPS)
      implies eventually(0.to(2).forall(i => not(unresolved(i)))))
}

module vsf_eda_sync_mutex {
  import vsf_eda_sync_core(KINDSW = "mutex", MUT = "current", ENV = "full",
    MAXCNT = 1, HAS_OWNER = true, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_sem {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "current", ENV = "full",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_sem_live {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "current", ENV = "full",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 5, DYN_PRIO = false).*
}

module vsf_eda_sync_trigger {
  import vsf_eda_sync_core(KINDSW = "trigger", MUT = "current", ENV = "full",
    MAXCNT = 1, HAS_OWNER = false, MANUAL = true, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_sem_fixed {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "timer_rearm", ENV = "full",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_mutex_noforeign {
  import vsf_eda_sync_core(KINDSW = "mutex", MUT = "current", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = true, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_sem_noforeign {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "current", ENV = "no_foreign_post",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_trigger_noforeign {
  import vsf_eda_sync_core(KINDSW = "trigger", MUT = "current", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = false, MANUAL = true, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_double_wake {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "double_wake", ENV = "no_foreign_post",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_sem_overrun {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "sem_overrun", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_non_owner_release {
  import vsf_eda_sync_core(KINDSW = "mutex", MUT = "non_owner_release", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = true, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_fini_pending {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "fini_pending", ENV = "no_foreign_post",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_sem_lifo {
  import vsf_eda_sync_core(KINDSW = "sem", MUT = "sem_lifo", ENV = "no_foreign_post",
    MAXCNT = 2, HAS_OWNER = false, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_mutex_fifo {
  import vsf_eda_sync_core(KINDSW = "mutex", MUT = "mutex_fifo", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = true, MANUAL = false, MAXOPS = 9, DYN_PRIO = false).*
}

module vsf_eda_sync_mutex_dynprio {
  import vsf_eda_sync_core(KINDSW = "mutex", MUT = "current", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = true, MANUAL = false, MAXOPS = 7, DYN_PRIO = true).*
}

module vsf_eda_sync_mutex_base_prio_only {
  import vsf_eda_sync_core(KINDSW = "mutex", MUT = "base_prio_only", ENV = "no_foreign_post",
    MAXCNT = 1, HAS_OWNER = true, MANUAL = false, MAXOPS = 7, DYN_PRIO = true).*
}
