// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_eda_evtq_base", "main": "vsf_eda_evtq", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_live", "main": "vsf_eda_evtq_liveness", "expect": "pass", "invariants": ["invAll"], "temporal": "propAllDelivered", "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_ind", "main": "vsf_eda_evtq", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invAll", "invariants": ["invAll"], "source": "test/spec/quint/README.md §EDA 五条判据"}, {"id": "vsf_eda_evtq_no_ready", "main": "vsf_eda_evtq_no_ready", "expect": "violation", "invariants": ["invRdyConsistent"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_pick_tail", "main": "vsf_eda_evtq_pick_tail", "expect": "violation", "invariants": ["invPickOrder"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_requeue_head", "main": "vsf_eda_evtq_requeue_head", "expect": "violation", "invariants": ["invRdyEqRef"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_evt_lifo", "main": "vsf_eda_evtq_evt_lifo", "expect": "violation", "invariants": ["invConservation"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_isr_unprotected", "main": "vsf_eda_evtq_isr_unprotected", "expect": "violation", "invariants": ["invRdyConsistent"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_timer_no_cancel", "main": "vsf_eda_evtq_timer_no_cancel", "expect": "violation", "invariants": ["invRdyConsistent"], "source": "test/spec/quint/README.md §EDA 调度与事件队列"}, {"id": "vsf_eda_evtq_low_exec_preempted", "main": "vsf_eda_evtq_low_exec_preempted", "expect": "violation", "invariants": ["invPreemptOrder"], "source": "VSF spec vsf_eda_evtq"}]}
module vsf_eda_evtq_core {
  const MODE: str
  const NODES: int
  const TOTAL: int

  pure val LOW = 1
  pure val HIGH = 2
  pure val PRIOS = [LOW, HIGH]
  pure val PRIO_SET = Set(LOW, HIGH)
  pure val EDA_LIST = [0, 1, 2]
  pure val EDAS = 0.to(2)
  pure val EDA_PRIO = Map(0 -> LOW, 1 -> LOW, 2 -> HIGH)

  type Cur = { eda: int, ticket: int }
  pure val curIdle: Cur = { eda: -1, ticket: 0 }

  type Eda = {
    prio: int,
    evtList: List[int],
    ready: bool,
    posted: List[int],
    delivered: List[int],
    dropped: List[int],
    terminated: bool,
    exitReq: bool,
    armed: bool,
  }

  type Q = { rdyList: List[int], refRdy: List[int], cur: Cur }

  type Pend = { active: bool, eda: int, ticket: int, snapReady: bool }

  type St = {
    edas: int -> Eda,
    qs: int -> Q,
    pool: int,
    tickets: int,
    lastReject: str,
    lastPickQ: int,
    pickOk: bool,
    preemptOk: bool,
    timerFired: bool,
    restarted: bool,
    pending: Pend,
  }

  var st: St

  pure val idleEda: Eda = {
    prio: 0, evtList: [], ready: false, posted: [], delivered: [], dropped: [],
    terminated: false, exitReq: false, armed: false,
  }

  pure val emptyQ: Q = { rdyList: [], refRdy: [], cur: curIdle }

  pure def dropHead(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLast(l: List[int]): List[int] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def prepend(x: int, l: List[int]): List[int] =
    range(0, l.length()).foldl([x], (acc, k) => acc.append(l[k]))

  pure def removeOne(l: List[int], x: int): List[int] =
    range(0, l.length()).foldl([], (acc, k) =>
      if (l[k] == x and range(0, k).foldl(true, (seen, j) => seen and l[j] != x)) acc
      else acc.append(l[k]))

  pure def minusAll(l: List[int], rm: List[int]): List[int] =
    range(0, l.length()).foldl([], (acc, k) =>
      if (rm.foldl(0, (c, x) => if (x == l[k]) c + 1 else c) == 0) acc.append(l[k])
      else acc)

  pure def sameList(a: List[int], b: List[int]): bool =
    a.length() == b.length() and 0.to(a.length() - 1).forall(k => a[k] == b[k])

  pure def suffixFrom(l: List[int], k: int): List[int] =
    range(k, l.length()).foldl([], (acc, j) => acc.append(l[j]))

  pure def deliveredTotal(s: St): int =
    EDA_LIST.foldl(0, (acc, i) => acc + s.edas.get(i).delivered.length())

  pure def droppedTotal(s: St): int =
    EDA_LIST.foldl(0, (acc, i) => acc + s.edas.get(i).dropped.length())

  pure def higherIdle(s: St, qp: int): bool =
    PRIO_SET.forall(p => if (p > qp) {
      val h = s.qs.get(p)
      h.rdyList.length() == 0 and h.cur.eda < 0
    } else true)

  pure def postApplyA(s: St, t: int, ticket: int): St = {
    val ed = s.edas.get(t)
    { ...s,
      pool: s.pool - 1,
      tickets: ticket,
      lastPickQ: 0,
      edas: s.edas.set(t, { ...ed,
        evtList: ed.evtList.append(ticket),
        posted: ed.posted.append(ticket) }) }
  }

  pure def postApplyB(s: St, t: int, snapReady: bool): St =
    if (MODE == "no_ready" or snapReady) s
    else {
      val ed = s.edas.get(t)
      val q = s.qs.get(ed.prio)
      { ...s,
        edas: s.edas.set(t, { ...ed, ready: true }),
        qs: s.qs.set(ed.prio, { ...q,
          rdyList: q.rdyList.append(t),
          refRdy: q.refRdy.append(t) }) }
    }

  pure def postApply(s: St, t: int, ticket: int): St = {
    val s1 = postApplyA(s, t, ticket)
    postApplyB(s1, t, s1.edas.get(t).ready)
  }

  action init = all {
    st' = {
      edas: EDAS.mapBy(i => { ...idleEda, prio: EDA_PRIO.get(i) }),
      qs: Set(LOW, HIGH).mapBy(_ => emptyQ),
      pool: NODES,
      tickets: 0,
      lastReject: "none",
      lastPickQ: 0,
      pickOk: true,
      preemptOk: true,
      timerFired: false,
      restarted: false,
      pending: { active: false, eda: 0, ticket: 0, snapReady: false },
    },
  }

  action postReject(t: int): bool = all {
    st.tickets < TOTAL,
    not(st.edas.get(t).terminated),
    st.pool == 0,
    st.lastReject != "full",
    st' = { ...st, lastReject: "full", lastPickQ: 0 },
  }

  action postIsr(t: int): bool =
    if (st.pool == 0) postReject(t)
    else all {
      st.tickets < TOTAL,
      not(st.edas.get(t).terminated),
      st' = postApply(st, t, st.tickets + 1),
    }

  action postTask(t: int): bool =
    if (MODE == "isr_unprotected") {
      if (st.pool == 0) postReject(t)
      else all {
        st.tickets < TOTAL,
        not(st.edas.get(t).terminated),
        not(st.pending.active),
        st' = {
          val sA = postApplyA(st, t, st.tickets + 1)
          { ...sA,
            pending: { active: true, eda: t, ticket: st.tickets + 1,
              snapReady: st.edas.get(t).ready } }
        },
      }
    } else postIsr(t)

  action postTaskB = {
    val s1 = postApplyB(st, st.pending.eda, st.pending.snapReady)
    all {
      st.pending.active,
      st' = { ...s1,
        pending: { active: false, eda: 0, ticket: 0, snapReady: false } },
    }
  }

  pure def pickApply(s: St, qp: int): St = {
    val q = s.qs.get(qp)
    val pick = if (MODE == "pick_tail") q.rdyList[q.rdyList.length() - 1] else q.rdyList[0]
    val ed = s.edas.get(pick)
    val ticket = if (MODE == "evt_lifo") ed.evtList[ed.evtList.length() - 1] else ed.evtList[0]
    val evtList2 = if (MODE == "evt_lifo") dropLast(ed.evtList) else dropHead(ed.evtList)
    { ...s,
      pool: s.pool + 1,
      lastPickQ: qp,
      pickOk: pick == q.refRdy[0],
      edas: s.edas.set(pick, { ...ed, evtList: evtList2 }),
      qs: s.qs.set(qp, { ...q, cur: { eda: pick, ticket: ticket } }) }
  }

  action schedPick(qp: int): bool = {
    val q = st.qs.get(qp)
    all {
      q.rdyList.length() > 0,
      q.cur.eda < 0,
      higherIdle(st, qp),
      st' = pickApply(st, qp),
    }
  }

  pure def execApply(s: St, qp: int): St = {
    val q0 = s.qs.get(qp)
    val t = q0.cur.eda
    val ed0 = s.edas.get(t)
    val s1 = { ...s,
      lastPickQ: 0,
      preemptOk: higherIdle(s, qp),
      edas: s.edas.set(t, { ...ed0, delivered: ed0.delivered.append(q0.cur.ticket) }) }
    val ed1 = s1.edas.get(t)
    val still = ed1.evtList.length() > 0
    val rdy2 = removeOne(q0.rdyList, t)
    val ref2 = removeOne(q0.refRdy, t)
    val rdy3 =
      if (still) (if (MODE == "requeue_head") prepend(t, rdy2) else rdy2.append(t))
      else rdy2
    val ref3 = if (still) ref2.append(t) else ref2
    val s2 = { ...s1,
      qs: s1.qs.set(qp, { ...q0, cur: curIdle, rdyList: rdy3, refRdy: ref3 }),
      edas: s1.edas.set(t, { ...ed1, ready: still }) }
    if (ed0.exitReq) {
      { ...s2,
        pool: s2.pool + ed1.evtList.length(),
        qs: s2.qs.set(qp, { ...s2.qs.get(qp),
          rdyList: removeOne(rdy3, t),
          refRdy: removeOne(ref3, t) }),
        edas: s2.edas.set(t, { ...s2.edas.get(t),
          evtList: [], ready: false, terminated: true, exitReq: false,
          dropped: ed1.dropped.concat(ed1.evtList),
          armed: if (MODE == "timer_no_cancel") ed1.armed else false }) }
    } else s2
  }

  action handlerExec(qp: int): bool = all {
    st.qs.get(qp).cur.eda >= 0,
    MODE == "low_exec_preempted" or higherIdle(st, qp),
    st' = execApply(st, qp),
  }

  action finiOther(t: int): bool = {
    val ed = st.edas.get(t)
    all {
      not(ed.terminated),
      PRIO_SET.forall(p => st.qs.get(p).cur.eda != t),
      st' = {
        val s1 = { ...st,
          lastPickQ: 0,
          pool: st.pool + ed.evtList.length(),
          edas: st.edas.set(t, { ...ed, evtList: [], ready: false, terminated: true,
            dropped: ed.dropped.concat(ed.evtList),
            armed: if (MODE == "timer_no_cancel") ed.armed else false }) }
        if (ed.ready) {
          val q = st.qs.get(ed.prio)
          { ...s1, qs: s1.qs.set(ed.prio, { ...q,
            rdyList: removeOne(q.rdyList, t),
            refRdy: removeOne(q.refRdy, t) }) }
        } else s1
      },
    }
  }

  action requestExit(t: int): bool = all {
    not(st.edas.get(t).terminated),
    not(st.edas.get(t).exitReq),
    PRIO_SET.exists(p => st.qs.get(p).cur.eda == t),
    st' = { ...st, lastPickQ: 0,
      edas: st.edas.set(t, { ...st.edas.get(t), exitReq: true }) },
  }

  action initEda(t: int): bool = all {
    st.edas.get(t).terminated,
    st.tickets < TOTAL,
    st.pool > 0,
    st' = postApply({ ...st, restarted: true, lastPickQ: 0,
      edas: st.edas.set(t, { ...st.edas.get(t),
        terminated: false, exitReq: false, armed: false }) },
      t, st.tickets + 1)
  }

  action armTimer(t: int): bool = all {
    not(st.edas.get(t).terminated),
    not(st.edas.get(t).armed),
    st' = { ...st, lastPickQ: 0,
      edas: st.edas.set(t, { ...st.edas.get(t), armed: true }) },
  }

  action timerFire = {
    nondet t = oneOf(EDAS.filter(i => st.edas.get(i).armed and
      (MODE == "timer_no_cancel" or not(st.edas.get(i).terminated))))
    all {
      st.tickets < TOTAL,
      st.pool > 0,
      st' = {
        val s1 = postApply(st, t, st.tickets + 1)
        { ...s1, timerFired: true,
          edas: s1.edas.set(t, { ...s1.edas.get(t), armed: false }) }
      },
    }
  }

  action step = any {
    postIsr(0), postIsr(1), postIsr(2),
    postTask(0), postTask(1), postTask(2),
    postTaskB,
    schedPick(LOW), schedPick(HIGH),
    handlerExec(LOW), handlerExec(HIGH),
    requestExit(0), requestExit(1), requestExit(2),
    finiOther(0), finiOther(1), finiOther(2),
    initEda(0), initEda(1), initEda(2),
    armTimer(0), armTimer(1), armTimer(2),
    timerFire,
  }

  val invConservation = {
    val allEvt = EDA_LIST.foldl([], (acc, i) => acc.concat(st.edas.get(i).evtList))
    val allDel = EDA_LIST.foldl([], (acc, i) => acc.concat(st.edas.get(i).delivered))
    val allDrop = EDA_LIST.foldl([], (acc, i) => acc.concat(st.edas.get(i).dropped))
    all {
      st.pool == NODES - allEvt.length(),
      1.to(st.tickets).forall(t =>
        allEvt.foldl(0, (acc, x) => if (x == t) acc + 1 else acc)
          + allDel.foldl(0, (acc, x) => if (x == t) acc + 1 else acc)
          + allDrop.foldl(0, (acc, x) => if (x == t) acc + 1 else acc)
          + (if (st.qs.get(LOW).cur.eda >= 0 and st.qs.get(LOW).cur.ticket == t) 1 else 0)
          + (if (st.qs.get(HIGH).cur.eda >= 0 and st.qs.get(HIGH).cur.ticket == t) 1 else 0)
          == 1),
      0.to(2).forall(i => {
        val ed = st.edas.get(i)
        val curQ = st.qs.get(ed.prio)
        val infl = if (curQ.cur.eda == i) 1 else 0
        val taken = ed.dropped.concat(ed.evtList)
          .concat(if (infl == 1) [curQ.cur.ticket] else [])
        sameList(ed.delivered, minusAll(ed.posted, taken))
      }),
    }
  }

  val invRdyConsistent = 0.to(2).forall(i => {
    val ed = st.edas.get(i)
    val q = st.qs.get(ed.prio)
    val cnt = q.rdyList.foldl(0, (acc, e) => if (e == i) acc + 1 else acc)
    all {
      if (ed.ready) cnt == 1 else cnt == 0,
      q.refRdy.foldl(0, (acc, e) => if (e == i) acc + 1 else acc) == cnt,
      ed.evtList.length() > 0 implies ed.ready,
      q.cur.eda == i implies ed.ready,
      ed.terminated implies all {
        not(ed.ready), ed.evtList.length() == 0, not(ed.armed) },
      ed.exitReq implies not(ed.terminated),
    }
  })

  val invRdyEqRef = PRIO_SET.forall(p =>
    sameList(st.qs.get(p).rdyList, st.qs.get(p).refRdy))
  val invPickOrder = st.pickOk

  val invPreemptOrder = all {
    st.preemptOk,
    st.lastPickQ > 0 implies higherIdle(st, st.lastPickQ),
  }

  invariant invAll = all {
    invConservation, invRdyConsistent, invRdyEqRef,
    invPickOrder, invPreemptOrder,
  }

  val witnessQFull = st.lastReject == "full"
  val witnessPreempt =
    st.qs.get(HIGH).rdyList.length() > 0 and st.qs.get(LOW).cur.eda >= 0
  val witnessRoundRobin =
    st.edas.get(0).delivered.length() > 0 and st.edas.get(1).delivered.length() > 0
  val witnessTimerFired = st.timerFired
  val witnessRestart = st.restarted

  val vars = (st)

  temporal propAllDelivered =
    (schedPick(LOW).strongFair(vars) and schedPick(HIGH).strongFair(vars)
      and handlerExec(LOW).strongFair(vars) and handlerExec(HIGH).strongFair(vars)
      and postTaskB.strongFair(vars)) implies
    eventually(always(deliveredTotal(st) + droppedTotal(st) == st.tickets))
}

module vsf_eda_evtq {
  import vsf_eda_evtq_core(MODE = "current", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_liveness {
  import vsf_eda_evtq_core(MODE = "current", NODES = 2, TOTAL = 3).*
}

module vsf_eda_evtq_no_ready {
  import vsf_eda_evtq_core(MODE = "no_ready", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_pick_tail {
  import vsf_eda_evtq_core(MODE = "pick_tail", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_requeue_head {
  import vsf_eda_evtq_core(MODE = "requeue_head", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_evt_lifo {
  import vsf_eda_evtq_core(MODE = "evt_lifo", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_isr_unprotected {
  import vsf_eda_evtq_core(MODE = "isr_unprotected", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_timer_no_cancel {
  import vsf_eda_evtq_core(MODE = "timer_no_cancel", NODES = 3, TOTAL = 4).*
}

module vsf_eda_evtq_low_exec_preempted {
  import vsf_eda_evtq_core(MODE = "low_exec_preempted", NODES = 3, TOTAL = 4).*
}
