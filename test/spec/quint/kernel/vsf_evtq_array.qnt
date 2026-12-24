// @quint-json {"repo": "vsf", "suite": "kernel", "skip": ["vsf_evtq_array_m_full_overwrite", "vsf_evtq_array_m_full_no_unprot", "vsf_evtq_array_m_limit_no_unprot", "vsf_evtq_array_m_no_wrap", "vsf_evtq_array_m_poll_stall"], "entries": [{"id": "vsf_evtq_array_safety", "main": "vsf_evtq_array", "expect": "pass", "invariants": ["invAll"], "source": "vsf_evtq_array"}, {"id": "vsf_evtq_array_live", "main": "vsf_evtq_array_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propDrain", "source": "vsf_evtq_array"}, {"id": "vsf_evtq_array_m_clean_leak", "main": "vsf_evtq_array_m_clean_leak", "expect": "violation", "invariants": ["invEvtCntExact"], "source": "vsf_evtq_array"}]}
module vsf_evtq_array_core {
  const MUT: str
  const MAXOPS: int

  pure val BITSIZE = 2
  pure val CAP = 4
  pure val MASK = CAP - 1
  pure val USABLE = CAP - 1
  pure val EDAS = 0.to(1)
  pure val EDA_LIST = [0, 1]
  pure val EVTS = Set(1, 2)
  pure val NONE_EDA = -1

  type Slot = {
    eda: int,
    evt: int,
    ticket: int,
  }

  type EdaSt = {
    evtCnt: int,
    limitted: bool,
    toExit: bool,
    terminated: bool,
  }

  type St = {
    ring: int -> Slot,
    head: int,
    tail: int,
    refQ: List[Slot],
    edas: int -> EdaSt,
    curEda: int,
    curEvt: int,
    protDepth: int,
    nextTicket: int,
    posted: int,
    delivered: int,
    cleaned: int,
    dropped: int,
    delivSeq: List[int],
    fullSeen: bool,
    limitRejectSeen: bool,
    forceOverrideSeen: bool,
    cleanSeen: bool,
    wrapSeen: bool,
    emptyPollSeen: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
    ops: int,
  }

  var st: St

  pure val emptySlot: Slot = { eda: NONE_EDA, evt: 0, ticket: 0 }
  pure val initEda: EdaSt = {
    evtCnt: 0, limitted: false, toExit: false, terminated: false,
  }

  pure def dropHead(l: List[Slot]): List[Slot] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def ringLen(h: int, t: int): int =
    if (t >= h) t - h else CAP + t - h

  pure def ringAt(s: St, off: int): Slot =
    s.ring.get((s.head + off) % CAP)

  pure def liveCountFor(l: List[Slot], e: int): int =
    l.foldl(0, (acc, x) => if (x.eda == e) acc + 1 else acc)

  pure def totalLive(l: List[Slot]): int =
    l.foldl(0, (acc, x) => if (x.eda != NONE_EDA) acc + 1 else acc)

  action init = all {
    st' = {
      ring: 0.to(CAP - 1).mapBy(_ => emptySlot),
      head: 0,
      tail: 0,
      refQ: [],
      edas: EDAS.mapBy(_ => initEda),
      curEda: NONE_EDA,
      curEvt: 0,
      protDepth: 0,
      nextTicket: 1,
      posted: 0,
      delivered: 0,
      cleaned: 0,
      dropped: 0,
      delivSeq: [],
      fullSeen: false,
      limitRejectSeen: false,
      forceOverrideSeen: false,
      cleanSeen: false,
      wrapSeen: false,
      emptyPollSeen: false,
      negRejectSeen: false,
      negDomainOk: true,
      ops: 0,
    },
  }

  action setLimitted(e: int, lim: bool): bool = {
    val ed = st.edas.get(e)
    all {
      st.ops < MAXOPS,
      not(ed.terminated),
      ed.limitted != lim,
      st' = { ...st, ops: st.ops + 1,
        edas: st.edas.set(e, { ...ed, limitted: lim }) },
    }
  }

  action postEvt(e: int, ev: int, force: bool): bool = {
    val ed = st.edas.get(e)
    val t = st.tail
    val tNext = if (MUT == "no_wrap") t + 1 else (t + 1) % CAP
    val isLimitedReject = ed.evtCnt > 0 and ed.limitted and not(force)
    val isFull = tNext == st.head
    all {
      st.ops < MAXOPS,
      not(ed.terminated),
      not(ed.toExit),
      if (isLimitedReject) {
        all {
          st' = { ...st,
            ops: st.ops + 1,
            limitRejectSeen: true,
            protDepth: if (MUT == "limit_no_unprot") st.protDepth + 1 else st.protDepth },
        }
      } else if (isFull and MUT != "full_overwrite") {
        all {
          st' = { ...st,
            ops: st.ops + 1,
            fullSeen: true,
            protDepth: if (MUT == "full_no_unprot") st.protDepth + 1 else st.protDepth },
        }
      } else {
        val sl = { eda: e, evt: ev, ticket: st.nextTicket }
        val wrapped = tNext < t
        st' = { ...st,
          ops: st.ops + 1,
          ring: st.ring.set(t % CAP, sl),
          tail: tNext,
          refQ: st.refQ.append(sl),
          edas: st.edas.set(e, { ...ed, evtCnt: ed.evtCnt + 1 }),
          nextTicket: st.nextTicket + 1,
          posted: st.posted + 1,
          forceOverrideSeen: st.forceOverrideSeen or (ed.evtCnt > 0 and ed.limitted and force),
          wrapSeen: st.wrapSeen or wrapped,
        }
      },
    }
  }

  action pollEmpty(): bool = all {
    st.ops < MAXOPS,
    st.head == st.tail,
    not(st.emptyPollSeen),
    st' = { ...st, ops: st.ops + 1, emptyPollSeen: true },
  }

  action pollStep(): bool = {
    val nonEmpty = st.head != st.tail
    val sl = st.ring.get(st.head % CAP)
    val hNext = (st.head + 1) % CAP
    val refNext = if (st.refQ.length() > 0) dropHead(st.refQ) else []
    all {
      MUT != "poll_stall",
      nonEmpty,
      if (sl.eda == NONE_EDA) {
        st' = { ...st, head: hNext, refQ: refNext }
      } else {
        val ed = st.edas.get(sl.eda)
        val newCnt = ed.evtCnt - 1
        val doTerm = ed.toExit and newCnt == 0
        val newEd = { ...ed, evtCnt: newCnt, terminated: ed.terminated or doTerm }
        if (not(ed.toExit)) {
          st' = { ...st,
            head: hNext,
            refQ: refNext,
            edas: st.edas.set(sl.eda, newEd),
            curEda: NONE_EDA,
            curEvt: 0,
            delivered: st.delivered + 1,
            delivSeq: st.delivSeq.append(sl.ticket),
          }
        } else {
          st' = { ...st,
            head: hNext,
            refQ: refNext,
            edas: st.edas.set(sl.eda, newEd),
            curEda: NONE_EDA,
            curEvt: 0,
            dropped: st.dropped + 1,
          }
        }
      },
    }
  }

  action cleanEvt(e: int, targetEvt: int): bool = {
    val ed = st.edas.get(e)
    val n = st.refQ.length()
    val newRef = range(0, n).foldl([], (acc, k) => {
      val s = st.refQ[k]
      if (s.eda == e and (targetEvt == 0 or s.evt == targetEvt))
        acc.append({ ...s, eda: NONE_EDA })
      else
        acc.append(s)
    })
    val removed = range(0, n).foldl(0, (acc, k) => {
      val s = st.refQ[k]
      if (s.eda == e and (targetEvt == 0 or s.evt == targetEvt)) acc + 1 else acc
    })
    val newRing = range(0, n).foldl(st.ring, (r, k) => {
      val idx = (st.head + k) % CAP
      val s = r.get(idx)
      if (s.eda == e and (targetEvt == 0 or s.evt == targetEvt))
        r.set(idx, { ...s, eda: NONE_EDA })
      else
        r
    })
    all {
      st.ops < MAXOPS,
      not(ed.terminated),
      not(ed.toExit),
      removed > 0,
      st' = { ...st,
        ops: st.ops + 1,
        ring: newRing,
        refQ: newRef,
        edas: st.edas.set(e, { ...ed,
          evtCnt: if (MUT == "clean_leak") ed.evtCnt else ed.evtCnt - removed }),
        cleaned: st.cleaned + removed,
        cleanSeen: true,
      },
    }
  }

  action finiEda(e: int): bool = {
    val ed = st.edas.get(e)
    all {
      st.ops < MAXOPS,
      not(ed.terminated),
      not(ed.toExit),
      if (ed.evtCnt == 0) {
        st' = { ...st, ops: st.ops + 1,
          edas: st.edas.set(e, { ...ed, terminated: true }) }
      } else {
        st' = { ...st, ops: st.ops + 1,
          edas: st.edas.set(e, { ...ed, toExit: true }) }
      },
    }
  }

  action negPostFull(e: int): bool = {
    val isFull = (st.tail + 1) % CAP == st.head
    all {
      isFull,
      EDAS.contains(e),
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and isFull,
      },
    }
  }

  action negPopEmpty: bool = {
    val isEmpty = st.head == st.tail
    all {
      isEmpty,
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and isEmpty and st.refQ.length() == 0,
      },
    }
  }

  action step = any {
    setLimitted(0, true), setLimitted(0, false),
    setLimitted(1, true), setLimitted(1, false),
    postEvt(0, 1, false), postEvt(0, 2, false), postEvt(0, 1, true),
    postEvt(1, 1, false), postEvt(1, 2, false), postEvt(1, 1, true),
    pollEmpty,
    pollStep,
    cleanEvt(0, 1), cleanEvt(0, 0),
    cleanEvt(1, 1), cleanEvt(1, 0),
    finiEda(0), finiEda(1),
    negPostFull(0), negPostFull(1),
    negPopEmpty,
  }

  val invRingBounds = all {
    st.head >= 0,
    st.head < CAP,
    st.tail >= 0,
    st.tail < CAP,
    st.refQ.length() <= USABLE,
    ringLen(st.head, st.tail) == st.refQ.length(),
    (st.head == st.tail) == (st.refQ.length() == 0),
  }

  val invRefOrder =
    range(0, st.refQ.length()).foldl(true, (acc, k) =>
      acc and ringAt(st, k) == st.refQ[k])

  val invEvtCntExact =
    EDAS.forall(e => all {
      st.edas.get(e).evtCnt >= 0,
      st.edas.get(e).evtCnt == liveCountFor(st.refQ, e),
    })

  val invConservation = all {
    st.posted == totalLive(st.refQ) + st.delivered + st.cleaned + st.dropped,
    1.to(st.delivSeq.length() - 1).forall(k => st.delivSeq[k - 1] < st.delivSeq[k]),
  }

  val invProtectPaired = all {
    st.protDepth == 0,
    st.curEda == NONE_EDA,
  }

  val invTermSound =
    EDAS.forall(e =>
      st.edas.get(e).terminated implies all {
        st.edas.get(e).evtCnt == 0,
        liveCountFor(st.refQ, e) == 0,
      })

  val invNegDomain = st.negDomainOk

  invariant invAll = all {
    invRingBounds,
    invRefOrder,
    invEvtCntExact,
    invConservation,
    invProtectPaired,
    invTermSound,
    invNegDomain,
  }

  val witnessFull = st.fullSeen
  val witnessLimitReject = st.limitRejectSeen
  val witnessForceOverride = st.forceOverrideSeen
  val witnessClean = st.cleanSeen
  val witnessWrap = st.wrapSeen
  val witnessEmptyPoll = st.emptyPollSeen
  val witnessTerminated = EDAS.exists(e => st.edas.get(e).terminated)

  val settled =
    st.head == st.tail
      and EDAS.forall(e => not(st.edas.get(e).toExit) or st.edas.get(e).terminated)

  val vars = (st)

  temporal propDrain =
    pollStep.weakFair(vars) implies
    always(st.ops == MAXOPS implies eventually(settled))
}

module vsf_evtq_array {
  import vsf_evtq_array_core(MUT = "current", MAXOPS = 7).*
}

module vsf_evtq_array_live {
  import vsf_evtq_array_core(MUT = "current", MAXOPS = 5).*
}

module vsf_evtq_array_m_full_overwrite {
  import vsf_evtq_array_core(MUT = "full_overwrite", MAXOPS = 6).*
}

module vsf_evtq_array_m_full_no_unprot {
  import vsf_evtq_array_core(MUT = "full_no_unprot", MAXOPS = 6).*
}

module vsf_evtq_array_m_limit_no_unprot {
  import vsf_evtq_array_core(MUT = "limit_no_unprot", MAXOPS = 6).*
}

module vsf_evtq_array_m_no_wrap {
  import vsf_evtq_array_core(MUT = "no_wrap", MAXOPS = 6).*
}

module vsf_evtq_array_m_clean_leak {
  import vsf_evtq_array_core(MUT = "clean_leak", MAXOPS = 6).*
}

module vsf_evtq_array_m_poll_stall {
  import vsf_evtq_array_core(MUT = "poll_stall", MAXOPS = 5).*
}
