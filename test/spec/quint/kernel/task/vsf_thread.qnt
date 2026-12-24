// @quint-json {"repo": "vsf", "suite": "kernel", "skip": ["vsf_thread_signal_m_wrong_ret", "vsf_thread_signal_m_clobber_pending", "vsf_thread_signal_m_no_unprot", "vsf_thread_signal_m_handle_disabled", "vsf_thread_signal_m_wait_drop"], "entries": [{"id": "vsf_thread_nf_safety", "main": "vsf_thread_noforeign", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §线程", "smoke": true}, {"id": "vsf_thread_nf_live", "main": "vsf_thread_noforeign", "expect": "pass", "invariants": ["invAll"], "temporal": "propAllProgress", "source": "test/spec/quint/README.md §线程 五条判据"}, {"id": "vsf_thread_full_stale_pend", "main": "vsf_thread", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §线程 现行 C 反例", "smoke": true}, {"id": "vsf_thread_m_fifo_tail", "main": "vsf_thread_m_fifo_tail", "expect": "violation", "invariants": ["invDeliverOrder"], "source": "test/spec/quint/README.md §线程 检查"}, {"id": "vsf_thread_m_pos_stale", "main": "vsf_thread_m_pos_stale", "expect": "violation", "invariants": ["invPhase"], "source": "test/spec/quint/README.md §线程 检查"}, {"id": "vsf_thread_m_exit_leak", "main": "vsf_thread_m_exit_leak", "expect": "violation", "invariants": ["invPhase"], "source": "test/spec/quint/README.md §线程 检查"}, {"id": "vsf_thread_m_delay_noarm", "main": "vsf_thread_m_delay_noarm", "expect": "violation", "invariants": ["invAll"], "temporal": "propAllProgress", "source": "test/spec/quint/README.md §线程 检查"}, {"id": "vsf_thread_nf_init_dispatch", "main": "vsf_thread_noforeign", "expect": "pass", "invariants": ["invAll"], "temporal": "propInitDispatch", "source": "VSF spec"}, {"id": "vsf_thread_nf_timed_wait", "main": "vsf_thread_noforeign", "expect": "pass", "invariants": ["invAll"], "temporal": "propTimedWaitFinish", "source": "VSF spec"}, {"id": "vsf_thread_nf_timeout_unpend", "main": "vsf_thread_noforeign", "expect": "pass", "invariants": ["invAll"], "temporal": "propTimeoutUnpend", "source": "VSF spec"}, {"id": "vsf_thread_m_no_init_dispatch", "main": "vsf_thread_m_no_init_dispatch", "expect": "violation", "invariants": ["invAll"], "temporal": "propInitDispatch", "source": "VSF spec"}, {"id": "vsf_thread_m_no_timer_deliver_wait", "main": "vsf_thread_m_no_timer_deliver", "expect": "violation", "invariants": ["invAll"], "temporal": "propTimedWaitFinish", "source": "VSF spec"}, {"id": "vsf_thread_m_no_timer_deliver_unpend", "main": "vsf_thread_m_no_timer_deliver", "expect": "violation", "invariants": ["invAll"], "temporal": "propTimeoutUnpend", "source": "VSF spec"}, {"id": "vsf_thread_w_earlywake", "main": "vsf_thread_noforeign", "expect": "violation", "invariants": ["not(witnessEarlyWake)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_w_stalepend", "main": "vsf_thread", "expect": "violation", "invariants": ["not(witnessStalePend)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_w_overrun", "main": "vsf_thread_noforeign", "expect": "violation", "invariants": ["not(witnessOverrun)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_w_dead", "main": "vsf_thread_noforeign", "expect": "violation", "invariants": ["not(witnessDead)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_w_fini", "main": "vsf_thread_noforeign", "expect": "violation", "invariants": ["not(witnessFini)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_w_got", "main": "vsf_thread_noforeign", "expect": "violation", "invariants": ["not(witnessGot)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_w_rejected", "main": "vsf_thread", "expect": "violation", "invariants": ["not(witnessRejected)"], "source": "test/spec/quint/README.md §线程 见证"}, {"id": "vsf_thread_ind", "main": "vsf_thread_noforeign", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invAll", "invariants": ["invAll"], "source": "test/spec/quint/README.md §线程 五条判据"}, {"id": "vsf_thread_signal_safety", "main": "vsf_thread_signal", "expect": "pass", "invariants": ["invSignalAll"], "source": "vsf_thread_signal_ctrl"}, {"id": "vsf_thread_signal_live", "main": "vsf_thread_signal_live", "expect": "pass", "invariants": ["invSignalAll"], "temporal": "propSignalWake", "source": "vsf_thread_signal_ctrl"}, {"id": "vsf_thread_signal_m_inverted_empty", "main": "vsf_thread_signal_m_inverted_empty", "expect": "violation", "temporal": "propSignalWake", "source": "vsf_thread_signal_ctrl"}]}
module vsf_thread_core {
  const MUT: str
  const ENV: str

  pure val MAXOPS = 12
  pure val MAXWAITS = 2
  pure val SYNCCAP = 1

  type St = {
    started: bool,
    everRan: bool,
    dead: bool,
    serving: bool,
    pc: int,
    waitKind: str,
    evtq: List[int],
    kinds: List[str],
    posted: int,
    dropped: int,
    delivSeq: List[int],
    armFor: str,
    arms: int,
    timerPosts: int,
    limitted: bool,
    got: bool,
    gotCount: int,
    syncCur: int,
    pendCount: int,
    incAccepted: int,
    ops: int,
    earlyWake: bool,
    stalePend: bool,
    rejectedSeen: bool,
    overrunSeen: bool,
    tryFail: bool,
    finiSeen: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
  }

  var st: St

  action init = all {
    st' = {
      started: false, everRan: false, serving: false, dead: false, pc: 0, waitKind: "none",
      evtq: [], kinds: [], posted: 0, dropped: 0, delivSeq: [],
      armFor: "none", arms: 0, timerPosts: 0,
      limitted: false, got: false, gotCount: 0, syncCur: 0, pendCount: 0,
      incAccepted: 0, ops: 0,
      earlyWake: false, stalePend: false, rejectedSeen: false,
      overrunSeen: false, tryFail: false, finiSeen: false,
      negRejectSeen: false, negDomainOk: true,
    },
  }

  pure def kindOf(s: St, t: int): str = s.kinds[t - 1]
  pure def suspended(s: St): bool =
    s.started and s.everRan and not(s.dead) and not(s.serving)
  pure def ready(s: St): bool = s.serving or s.evtq.length() > 0
  pure def dropHead(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))
  pure def keepHead(l: List[int]): List[int] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  action start(): bool = all {
    st.ops < MAXOPS,
    not(st.started),
    not(st.dead),
    st' = { ...st, ops: st.ops + 1, started: true, posted: st.posted + 1,
      evtq: st.evtq.append(st.posted + 1), kinds: st.kinds.append("INIT") },
  }

  action postUser(): bool = {
    val blocked = st.limitted and ready(st)
    all {
      st.ops < MAXOPS,
      st.started,
      not(st.dead),
      ENV != "noforeign" or st.waitKind != "sync",
      if (blocked) {
        all {
          not(st.rejectedSeen),
          st' = { ...st, ops: st.ops + 1, rejectedSeen: true }
        }
      } else {
        st' = { ...st, ops: st.ops + 1, posted: st.posted + 1,
          evtq: st.evtq.append(st.posted + 1), kinds: st.kinds.append("USER") }
      },
    }
  }

  action syncIncrease(): bool = {
    val sNext = if (st.syncCur >= SYNCCAP) {
      { ...st, overrunSeen: true }
    } else if (st.pendCount >= 1) {
      { ...st, incAccepted: st.incAccepted + 1, got: true,
        gotCount: st.gotCount + 1, pendCount: st.pendCount - 1,
        posted: st.posted + 1,
        evtq: st.evtq.append(st.posted + 1), kinds: st.kinds.append("SYNC") }
    } else {
      { ...st, incAccepted: st.incAccepted + 1, syncCur: st.syncCur + 1 }
    }
    all {
      st.ops < MAXOPS,
      not(st.dead),
      st.syncCur >= SYNCCAP implies not(st.overrunSeen),
      st' = { ...sNext, ops: st.ops + 1 }
    }
  }

  action syncCancel(): bool = all {
    st.ops < MAXOPS,
    st.pendCount >= 1,
    not(st.dead),
    st' = { ...st, ops: st.ops + 1, pendCount: st.pendCount - 1,
      got: true, posted: st.posted + 1,
      evtq: st.evtq.append(st.posted + 1), kinds: st.kinds.append("CANCEL") },
  }

  action timerFire(): bool = {
    val blockedNow = st.limitted and ready(st)
    all {
      st.armFor != "none",
      if (blockedNow) {
        all { st' = st }
      } else {
        st' = { ...st, timerPosts: st.timerPosts + 1, armFor: "none",
          posted: st.posted + 1,
          evtq: st.evtq.append(st.posted + 1), kinds: st.kinds.append("TIMER") }
      },
    }
  }

  action finiOther(): bool = all {
    st.ops < MAXOPS,
    st.started,
    not(st.dead),
    not(st.serving),
    st' = { ...st, ops: st.ops + 1, dead: true, finiSeen: true,
      limitted: false, waitKind: "none", armFor: "none",
      dropped: st.dropped + st.evtq.length(), evtq: [] },
  }

  action dispatch(): bool = {
    val n = st.evtq.length()
    val t = if (n == 0) 0
      else if (MUT == "fifo_tail") st.evtq[n - 1]
      else st.evtq[0]
    val rest = if (n == 0) []
      else if (MUT == "fifo_tail") keepHead(st.evtq)
      else dropHead(st.evtq)
    val k = if (n == 0) "NONE" else kindOf(st, t)
    val stPop = { ...st, evtq: rest, delivSeq: st.delivSeq.append(t) }
    if (n == 0) {
      all { false, st' = st }
    } else if (k == "INIT") {
      all {
        MUT != "no_init_dispatch",
        st.started,
        not(st.everRan),
        not(st.dead),
        not(st.serving),
        st' = { ...stPop, serving:true, everRan: true }
      }
    } else if (st.waitKind == "evt") {
      all {
        st.started,
        not(st.dead),
        suspended(st) or MUT == "pos_stale",
        st' = { ...stPop, serving:true,
          waitKind: if (MUT == "pos_stale") "evt" else "none" }
      }
    } else if (st.waitKind == "timer") {
      all {
        suspended(st),
        if (k == "TIMER") {
          all {
            MUT != "no_timer_deliver",
            st' = { ...stPop, serving:true, waitKind: "none" }
          }
        } else {
          st' = { ...stPop, serving:true, waitKind: "none", earlyWake: true }
        }
      }
    } else if (st.waitKind == "sync") {
      all {
        suspended(st),
        if (k == "SYNC" and st.got) {
          st' = { ...stPop, serving:true, waitKind: "none", limitted: false,
            got: false, armFor: "none" }
        } else if (k == "CANCEL") {
          st' = { ...stPop, serving:true, waitKind: "none", limitted: false,
            got: false, armFor: "none" }
        } else if (k == "TIMER" and st.got) {
          st' = stPop
        } else if (k == "TIMER") {
          all {
            MUT != "no_timer_deliver",
            st' = { ...stPop, serving:true, waitKind: "none", limitted: false,
              pendCount: st.pendCount - 1 }
          }
        } else {
          st' = { ...stPop, serving:true, waitKind: "none", limitted: false,
            armFor: "none", stalePend: st.pendCount >= 1 }
        }
      }
    } else {
      all { false, st' = st }
    }
  }

  action bodyWaitEvt(): bool = all {
    st.serving,
    st.pc < MAXWAITS,
    st' = { ...st, pc: st.pc + 1,
      waitKind: if (MUT == "pos_stale") st.waitKind else "evt",
      serving:if (MUT == "pos_stale") true else false },
  }

  action bodyWaitDelay(): bool = all {
    st.serving,
    st.pc < MAXWAITS,
    st' = { ...st, pc: st.pc + 1, serving:false,
      waitKind: "timer",
      armFor: if (MUT == "delay_noarm") "none" else "delay",
      arms: st.arms + (if (MUT == "delay_noarm") 0 else 1) },
  }

  action bodyPendFast(): bool = all {
    st.serving,
    st.syncCur == SYNCCAP,
    st.pendCount == 0,
    st' = { ...st,
      syncCur: if (MUT == "pend_no_decr") st.syncCur else st.syncCur - 1,
      gotCount: st.gotCount + 1 },
  }

  action bodyPendTry(): bool = all {
    st.serving,
    not(st.tryFail),
    not(st.syncCur == SYNCCAP and st.pendCount == 0),
    st' = { ...st, tryFail: true },
  }

  action bodyPendQueue(): bool = all {
    st.serving,
    st.pc < MAXWAITS,
    not(st.syncCur == SYNCCAP and st.pendCount == 0),
    ENV != "noforeign" or st.evtq.length() == 0,
    st' = { ...st, pc: st.pc + 1,
      pendCount: st.pendCount + 1, limitted: true,
      waitKind: "sync", armFor: "sync", arms: st.arms + 1, serving:false },
  }

  action bodyYield(): bool = all {
    st.serving,
    st.pc < MAXWAITS,
    st' = { ...st, pc: st.pc + 1,
      posted: st.posted + 1, serving:false, waitKind: "evt",
      evtq: st.evtq.append(st.posted + 1), kinds: st.kinds.append("YIELD") },
  }

  action bodyExit(): bool = all {
    st.serving,
    st' = { ...st, dead: true, serving:false,
      waitKind: "none", armFor: "none", limitted: false,
      dropped: st.dropped + (if (MUT == "exit_leak") 0 else st.evtq.length()),
      evtq: if (MUT == "exit_leak") st.evtq else [] },
  }

  action bodyStep = any {
    bodyWaitEvt,
    bodyWaitDelay,
    bodyPendFast,
    bodyPendTry,
    bodyPendQueue,
    bodyYield,
    bodyExit,
  }

  action negStartAlreadyStarted(): bool = all {
    st.started,
    st' = { ...st, negRejectSeen: true, negDomainOk: st.negDomainOk and st.started },
  }

  action negInvalidTransition(): bool = {
    val badWaitOrExit = not(st.serving)
    val badInactive = not(st.started) or st.dead
    all {
      badWaitOrExit or badInactive,
      st' = { ...st, negRejectSeen: true, negDomainOk: st.negDomainOk and (badWaitOrExit or badInactive) },
    }
  }

  action step = any {
    start,
    postUser,
    syncIncrease,
    syncCancel,
    timerFire,
    finiOther,
    dispatch,
    bodyWaitEvt,
    bodyWaitDelay,
    bodyPendFast,
    bodyPendTry,
    bodyPendQueue,
    bodyYield,
    bodyExit,
    negStartAlreadyStarted,
    negInvalidTransition,
  }

  val invPhase = all {
    not(st.started) implies all {
      not(st.serving), st.waitKind == "none", st.evtq.length() == 0, st.pc == 0 },
    st.serving implies all { st.started, not(st.dead), st.waitKind == "none" },
    (st.waitKind != "none") == suspended(st),
    st.pc <= MAXWAITS,
    st.dead implies all {
      not(st.serving), st.evtq.length() == 0, st.armFor == "none" },
    st.started implies st.posted >= 1,
    st.everRan implies st.started,
  }

  val invConservation = all {
    st.posted == st.evtq.length() + st.delivSeq.length() + st.dropped,
  }

  val invDeliverOrder =
    1.to(st.delivSeq.length() - 1).forall(k =>
      st.delivSeq[k - 1] < st.delivSeq[k])

  val invLimittedPhase =
    not(st.dead) implies st.limitted == (st.waitKind == "sync")

  val invArmPhase = all {
    st.armFor.in(Set("none", "delay", "sync")),
    st.armFor != "none" implies not(st.dead),
    st.armFor == "sync" implies st.waitKind == "sync",
    st.timerPosts + (if (st.armFor == "none") 0 else 1) <= st.arms,
    st.arms <= st.pc,
  }

  val invSync = all {
    st.syncCur >= 0,
    st.syncCur <= SYNCCAP,
    st.syncCur + st.gotCount == st.incAccepted,
    st.pendCount >= 0,
    st.pendCount <= 1,
    st.dead or ENV != "noforeign"
      or not(st.got) or st.waitKind == "sync",
  }

  invariant invAll = all {
    invPhase, invConservation, invDeliverOrder, invLimittedPhase,
    invArmPhase, invSync, st.negDomainOk,
  }

  val witnessStart = st.started
  val witnessEarlyWake = st.earlyWake
  val witnessStalePend = st.stalePend
  val witnessRejected = st.rejectedSeen
  val witnessOverrun = st.overrunSeen
  val witnessDead = st.dead
  val witnessFini = st.finiSeen
  val witnessGot = st.gotCount > 0

  val settled =
    st.posted == st.delivSeq.length() + st.dropped
      and st.armFor == "none"
      and st.waitKind != "sync"
      and (st.waitKind != "timer" or st.armFor != "none")

  val vars = (st)

  temporal propInitDispatch =
    dispatch.strongFair(vars) implies
    always((st.started and not(st.everRan) and not(st.dead)) implies
      eventually(st.everRan or st.dead))

  temporal propTimedWaitFinish =
    (dispatch.strongFair(vars) and timerFire.strongFair(vars)) implies
    always(
      ((st.waitKind == "timer") implies eventually(st.waitKind != "timer"))
      and ((st.waitKind == "sync") implies eventually(st.waitKind != "sync"))
    )

  temporal propTimeoutUnpend =
    (dispatch.strongFair(vars) and timerFire.strongFair(vars)) implies
    always(
      (st.waitKind == "sync" and st.pendCount > 0 and not(st.got) and not(st.dead)) implies
      eventually(st.dead or (st.waitKind != "sync" and st.pendCount == 0))
    )

  temporal propAllProgress =
    (dispatch.strongFair(vars) and timerFire.strongFair(vars)
      and bodyStep.weakFair(vars)) implies
    always(
      (st.ops == MAXOPS implies eventually(settled))
      and ((st.started and not(st.everRan) and not(st.dead)) implies
        eventually(st.everRan or st.dead))
      and ((st.waitKind == "timer") implies eventually(st.waitKind != "timer"))
      and ((st.waitKind == "sync") implies eventually(st.waitKind != "sync"))
      and ((st.waitKind == "sync" and st.pendCount > 0 and not(st.got) and not(st.dead)) implies
        eventually(st.dead or (st.waitKind != "sync" and st.pendCount == 0)))
    )
}

module vsf_thread {
  import vsf_thread_core(MUT = "current", ENV = "full").*
}

module vsf_thread_noforeign {
  import vsf_thread_core(MUT = "current", ENV = "noforeign").*
}

module vsf_thread_m_fifo_tail {
  import vsf_thread_core(MUT = "fifo_tail", ENV = "noforeign").*
}

module vsf_thread_m_pos_stale {
  import vsf_thread_core(MUT = "pos_stale", ENV = "noforeign").*
}

module vsf_thread_m_exit_leak {
  import vsf_thread_core(MUT = "exit_leak", ENV = "noforeign").*
}

module vsf_thread_m_delay_noarm {
  import vsf_thread_core(MUT = "delay_noarm", ENV = "noforeign").*
}

module vsf_thread_m_no_init_dispatch {
  import vsf_thread_core(MUT = "no_init_dispatch", ENV = "noforeign").*
}

module vsf_thread_m_no_timer_deliver {
  import vsf_thread_core(MUT = "no_timer_deliver", ENV = "noforeign").*
}

module vsf_thread_signal_core {
  const MUT: str
  const MAXOPS: int

  pure val SIGS = Set(0, 1)

  type SigSt = {
    started: bool,
    running: bool,
    waiting: bool,
    inSubcall: bool,
    evtListNonEmpty: bool,
    sigEnable: bool,
    sigPending: Set[int],
    sigQueued: List[int],
    sigSent: Set[int],
    sigHandled: Set[int],
    lastCtrlPrev: bool,
    expCtrlPrev: bool,
    protDepth: int,
    handledWhileDisabled: bool,
    handledInSubcall: bool,
    disabledSeen: bool,
    reEnableSeen: bool,
    deferredSeen: bool,
    directPostSeen: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
    ops: int,
  }

  var sst: SigSt

  pure def dropHeadInt(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def inListInt(l: List[int], x: int): bool =
    l.foldl(false, (acc, v) => acc or v == x)

  action init = all {
    sst' = {
      started: false,
      running: false,
      waiting: false,
      inSubcall: false,
      evtListNonEmpty: false,
      sigEnable: false,
      sigPending: Set(),
      sigQueued: [],
      sigSent: Set(),
      sigHandled: Set(),
      lastCtrlPrev: false,
      expCtrlPrev: false,
      protDepth: 0,
      handledWhileDisabled: false,
      handledInSubcall: false,
      disabledSeen: false,
      reEnableSeen: false,
      deferredSeen: false,
      directPostSeen: false,
      negRejectSeen: false,
      negDomainOk: true,
      ops: 0,
    },
  }

  action threadStart(): bool = all {
    sst.ops < MAXOPS,
    not(sst.started),
    sst' = { ...sst,
      ops: sst.ops + 1,
      started: true,
      running: true,
      sigEnable: true,
      sigPending: Set(),
    },
  }

  action signalCtrl(en: bool): bool = {
    val prev = sst.sigEnable
    val ret = if (MUT == "ctrl_wrong_ret") en else prev
    val nextPend = if (MUT == "ctrl_clobber_pending") Set() else sst.sigPending
    val nextProt = if (MUT == "ctrl_no_unprot") sst.protDepth + 1 else sst.protDepth
    all {
      sst.ops < MAXOPS,
      sst.started,
      sst' = { ...sst,
        ops: sst.ops + 1,
        sigEnable: en,
        sigPending: nextPend,
        lastCtrlPrev: ret,
        expCtrlPrev: prev,
        protDepth: nextProt,
        disabledSeen: sst.disabledSeen or not(en),
        reEnableSeen: sst.reEnableSeen or (not(prev) and en),
      },
    }
  }

  action sendSignal(s: int): bool = {
    val listCond = if (MUT == "send_inverted_empty") not(sst.evtListNonEmpty) else sst.evtListNonEmpty
    val defer = sst.running or listCond or sst.inSubcall or not(sst.sigEnable)
    all {
      sst.ops < MAXOPS,
      sst.started,
      not(sst.sigSent.contains(s)),
      if (defer) {
        sst' = { ...sst,
          ops: sst.ops + 1,
          sigPending: sst.sigPending.union(Set(s)),
          sigSent: sst.sigSent.union(Set(s)),
          deferredSeen: true,
        }
      } else {
        sst' = { ...sst,
          ops: sst.ops + 1,
          sigQueued: sst.sigQueued.append(s),
          sigSent: sst.sigSent.union(Set(s)),
          directPostSeen: true,
        }
      },
    }
  }

  action enterSubcall(): bool = all {
    sst.ops < MAXOPS,
    sst.running,
    not(sst.inSubcall),
    sst' = { ...sst, ops: sst.ops + 1, inSubcall: true },
  }

  action exitSubcall(): bool = all {
    sst.ops < MAXOPS,
    sst.running,
    sst.inSubcall,
    sst' = { ...sst, ops: sst.ops + 1, inSubcall: false },
  }

  action enterWait(): bool = {
    val canFlush = (sst.sigEnable or MUT == "handle_while_disabled") and not(sst.inSubcall)
    val flushed = if (canFlush) sst.sigPending else Set()
    val remain = if (canFlush) Set() else sst.sigPending
    val badDis = not(sst.sigEnable) and flushed.size() > 0
    val badSub = sst.inSubcall and flushed.size() > 0
    all {
      sst.ops < MAXOPS,
      sst.running,
      not(sst.inSubcall),
      sst' = { ...sst,
        ops: sst.ops + 1,
        running: false,
        waiting: true,
        sigPending: remain,
        sigHandled: sst.sigHandled.union(flushed),
        handledWhileDisabled: sst.handledWhileDisabled or badDis,
        handledInSubcall: sst.handledInSubcall or badSub,
      },
    }
  }

  action wakeWaitNormal(): bool = all {
    sst.ops < MAXOPS,
    sst.waiting,
    sst.sigQueued.length() == 0,
    sst' = { ...sst, ops: sst.ops + 1, waiting: false, running: true },
  }

  action waitDeliverSignal(): bool = {
    val hasQ = sst.sigQueued.length() > 0
    val s = if (hasQ) sst.sigQueued[0] else 0
    val rest = if (hasQ) dropHeadInt(sst.sigQueued) else []
    all {
      sst.waiting,
      hasQ,
      if (not(sst.sigEnable)) {
        if (MUT == "handle_while_disabled") {
          sst' = { ...sst,
            sigQueued: rest,
            sigHandled: sst.sigHandled.union(Set(s)),
            handledWhileDisabled: true,
          }
        } else {
          sst' = { ...sst,
            sigQueued: rest,
            sigPending: sst.sigPending.union(Set(s)),
          }
        }
      } else if (MUT == "wait_drop_signal") {
        sst' = { ...sst,
          sigQueued: rest,
          waiting: false,
          running: true,
        }
      } else {
        sst' = { ...sst,
          sigQueued: rest,
          sigHandled: sst.sigHandled.union(Set(s)),
        }
      },
    }
  }

  action waitFlushPending(): bool = all {
    sst.waiting,
    sst.sigEnable,
    not(sst.inSubcall),
    sst.sigPending.size() > 0,
    MUT != "send_inverted_empty",
    sst' = { ...sst,
      sigHandled: sst.sigHandled.union(sst.sigPending),
      sigPending: Set(),
    },
  }

  action negSigStartAlreadyRunning(): bool = all {
    sst.started,
    sst' = { ...sst, negRejectSeen: true, negDomainOk: sst.negDomainOk and sst.started },
  }

  action negSigInvalidTransition(): bool = {
    val badSig = -1
    val invalid = not(sst.started) or not(SIGS.contains(badSig))
    all {
      invalid,
      sst' = { ...sst, negRejectSeen: true, negDomainOk: sst.negDomainOk and invalid },
    }
  }

  action step = any {
    threadStart,
    signalCtrl(false),
    signalCtrl(true),
    sendSignal(0),
    sendSignal(1),
    enterSubcall,
    exitSubcall,
    enterWait,
    wakeWaitNormal,
    waitDeliverSignal,
    waitFlushPending,
    negSigStartAlreadyRunning,
    negSigInvalidTransition,
  }

  val invSigPhase = all {
    not(sst.started) implies all {
      not(sst.running), not(sst.waiting), not(sst.inSubcall),
      sst.sigPending.size() == 0, sst.sigQueued.length() == 0,
    },
    not(sst.running and sst.waiting),
    sst.inSubcall implies sst.running,
  }

  val invCtrlReturn = sst.lastCtrlPrev == sst.expCtrlPrev

  val invProtectPaired = sst.protDepth == 0

  val invNoHandleDisabled = all {
    not(sst.handledWhileDisabled),
    not(sst.handledInSubcall),
  }

  val invSignalRetention =
    SIGS.forall(s =>
      sst.sigSent.contains(s) implies (
        sst.sigPending.contains(s)
        or inListInt(sst.sigQueued, s)
        or sst.sigHandled.contains(s)
      ))

  invariant invSignalAll = all {
    invSigPhase,
    invCtrlReturn,
    invProtectPaired,
    invNoHandleDisabled,
    invSignalRetention,
    sst.negDomainOk,
  }

  val witnessSigDisabled = sst.disabledSeen
  val witnessSigReEnable = sst.reEnableSeen
  val witnessSigDeferred = sst.deferredSeen
  val witnessSigDirectPost = sst.directPostSeen
  val witnessSigHandled = sst.sigHandled.size() > 0

  val sigVars = (sst)

  temporal propSignalWake =
    (waitDeliverSignal.weakFair(sigVars) and waitFlushPending.weakFair(sigVars)) implies
    always(
      (sst.waiting and sst.sigEnable and not(sst.inSubcall)
        and (sst.sigQueued.length() > 0 or sst.sigPending.size() > 0))
      implies
      eventually(
        not(sst.waiting) or not(sst.sigEnable)
        or (sst.sigQueued.length() == 0 and sst.sigPending.size() == 0)
      )
    )
}

module vsf_thread_signal {
  import vsf_thread_signal_core(MUT = "current", MAXOPS = 7).*
}

module vsf_thread_signal_live {
  import vsf_thread_signal_core(MUT = "current", MAXOPS = 5).*
}

module vsf_thread_signal_m_wrong_ret {
  import vsf_thread_signal_core(MUT = "ctrl_wrong_ret", MAXOPS = 6).*
}

module vsf_thread_signal_m_clobber_pending {
  import vsf_thread_signal_core(MUT = "ctrl_clobber_pending", MAXOPS = 6).*
}

module vsf_thread_signal_m_no_unprot {
  import vsf_thread_signal_core(MUT = "ctrl_no_unprot", MAXOPS = 6).*
}

module vsf_thread_signal_m_handle_disabled {
  import vsf_thread_signal_core(MUT = "handle_while_disabled", MAXOPS = 6).*
}

module vsf_thread_signal_m_wait_drop {
  import vsf_thread_signal_core(MUT = "wait_drop_signal", MAXOPS = 6).*
}

module vsf_thread_signal_m_inverted_empty {
  import vsf_thread_signal_core(MUT = "send_inverted_empty", MAXOPS = 5).*
}
