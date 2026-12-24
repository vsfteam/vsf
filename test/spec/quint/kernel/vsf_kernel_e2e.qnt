// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_kernel_e2e_live", "main": "vsf_kernel_e2e", "expect": "pass", "invariants": ["invAll"], "temporal": "propEndToEndCompletes", "source": "test/spec/quint/README.md §Kernel 多任务形态端到端", "smoke": true}, {"id": "vsf_kernel_e2e_m_frame_leak", "main": "vsf_kernel_e2e_m_frame_leak", "expect": "violation", "invariants": ["invFrameConserve"], "source": "test/spec/quint/README.md §Kernel 多任务形态端到端 变异", "smoke": true}, {"id": "vsf_kernel_e2e_m_prio_invert", "main": "vsf_kernel_e2e_m_prio_invert", "expect": "violation", "invariants": ["invPreemptOrder"], "source": "test/spec/quint/README.md §Kernel 多任务形态端到端 变异"}, {"id": "vsf_kernel_e2e_m_sync_double_grant", "main": "vsf_kernel_e2e_m_sync_double_grant", "expect": "violation", "invariants": ["invSyncConserve"], "source": "test/spec/quint/README.md §Kernel 多任务形态端到端 变异"}, {"id": "vsf_kernel_e2e_m_bmpevt_spurious", "main": "vsf_kernel_e2e_m_bmpevt_spurious", "expect": "violation", "invariants": ["invBmpevtWakeValid"], "source": "test/spec/quint/README.md §Kernel 多任务形态端到端 变异"}, {"id": "vsf_kernel_e2e_ack_live", "main": "vsf_kernel_e2e", "expect": "pass", "invariants": ["invAll", "invAckDelivery"], "temporal": "propAckCompletesEda", "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_m_ack_drop_conserve", "main": "vsf_kernel_e2e_m_ack_drop", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_m_ack_drop_delivery", "main": "vsf_kernel_e2e_m_ack_drop", "expect": "violation", "invariants": ["invAckDelivery"], "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_m_ack_drop_live", "main": "vsf_kernel_e2e_m_ack_drop", "expect": "violation", "invariants": ["invAll"], "temporal": "propEndToEndCompletes", "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_m_ack_drop_ack_live", "main": "vsf_kernel_e2e_m_ack_drop", "expect": "violation", "invariants": ["invAll"], "temporal": "propAckCompletesEda", "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_w_before_ack", "main": "vsf_kernel_e2e", "expect": "violation", "invariants": ["notWitnessBeforeAck"], "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_w_ack_in_flight", "main": "vsf_kernel_e2e", "expect": "violation", "invariants": ["notWitnessAckInFlight"], "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_w_after_ack", "main": "vsf_kernel_e2e", "expect": "violation", "invariants": ["notWitnessAfterAck"], "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_w_all_done", "main": "vsf_kernel_e2e", "expect": "violation", "invariants": ["not(witnessAllDone)"], "source": "VSF spec vsf_kernel_e2e"}, {"id": "vsf_kernel_e2e_w_preempt", "main": "vsf_kernel_e2e", "expect": "violation", "invariants": ["not(witnessPreempt)"], "source": "VSF spec vsf_kernel_e2e"}]}
module vsf_kernel_e2e_core {
  const MUT: str

  pure val LOW = 1
  pure val HIGH = 2
  pure val PRIO_SET = Set(LOW, HIGH)
  pure val T_EDA = 0
  pure val T_PT = 1
  pure val T_THR = 2
  pure val TASKS = Set(T_EDA, T_PT, T_THR)
  pure val TASK_PRIO = Map(0 -> LOW, 1 -> LOW, 2 -> HIGH)
  pure val NODES = 4
  pure val FRAMES = 2
  pure val QCAP = 2
  pure val MAX_TOKENS = 2

  type TaskSt = {
    kind: str,
    prio: int,
    pc: str,
    evtList: List[str],
    ready: bool,
    fsmDepth: int,
    fsmDone: bool,
    syncGot: bool,
    bmpWaitMask: int,
    bmpGot: bool,
    done: bool,
    terminated: bool,
  }

  type QSt = {
    rdyList: List[int],
    curTask: int,
  }

  type St = {
    tasks: int -> TaskSt,
    qs: int -> QSt,
    evtPool: int,
    framePool: int,
    msgQ: List[int],
    sentTokens: List[int],
    recvTokens: List[int],
    nextToken: int,
    syncCount: int,
    syncTotalInc: int,
    syncTotalGot: int,
    syncWaiters: List[int],
    bmpVal: int,
    bmpWaiters: List[int],
    cbtArmed: bool,
    cbtFired: bool,
    lastPickQ: int,
    preemptSeen: bool,
    ackSent: int,
    ackRecv: int,
  }

  var st: St

  pure def dropHeadS(l: List[str]): List[str] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropHeadI(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def removeOneI(l: List[int], x: int): List[int] =
    range(0, l.length()).foldl([], (acc, k) =>
      if (l[k] == x and range(0, k).foldl(true, (seen, j) => seen and l[j] != x)) acc
      else acc.append(l[k]))

  pure def hasI(l: List[int], x: int): bool =
    l.foldl(false, (acc, e) => acc or e == x)

  pure def sameI(a: List[int], b: List[int]): bool =
    a.length() == b.length() and 0.to(a.length() - 1).forall(k => a[k] == b[k])

  pure def postEvt(s: St, tid: int, ev: str): St = {
    val t = s.tasks.get(tid)
    val q = s.qs.get(t.prio)
    val rdy2 = if (t.ready) q.rdyList else q.rdyList.append(tid)
    {
      ...s,
      evtPool: s.evtPool - 1,
      tasks: s.tasks.set(tid, { ...t, evtList: t.evtList.append(ev), ready: true }),
      qs: s.qs.set(t.prio, { ...q, rdyList: rdy2 }),
    }
  }

  action init = all {
    st' = {
      tasks: Map(
        0 -> { kind: "eda", prio: LOW, pc: "init", evtList: ["INIT"], ready: true,
               fsmDepth: 0, fsmDone: false, syncGot: false, bmpWaitMask: 0, bmpGot: false,
               done: false, terminated: false },
        1 -> { kind: "pt", prio: LOW, pc: "init", evtList: ["INIT"], ready: true,
               fsmDepth: 0, fsmDone: false, syncGot: false, bmpWaitMask: 0, bmpGot: false,
               done: false, terminated: false },
        2 -> { kind: "thread", prio: HIGH, pc: "wait_q", evtList: [], ready: false,
               fsmDepth: 0, fsmDone: false, syncGot: false, bmpWaitMask: 0, bmpGot: false,
               done: false, terminated: false }
      ),
      qs: Map(
        LOW -> { rdyList: [T_EDA, T_PT], curTask: -1 },
        HIGH -> { rdyList: [], curTask: -1 }
      ),
      evtPool: NODES - 2,
      framePool: FRAMES,
      msgQ: [],
      sentTokens: [],
      recvTokens: [],
      nextToken: 1,
      syncCount: 0,
      syncTotalInc: 0,
      syncTotalGot: 0,
      syncWaiters: [],
      bmpVal: 0,
      bmpWaiters: [],
      cbtArmed: false,
      cbtFired: false,
      lastPickQ: 0,
      preemptSeen: false,
      ackSent: 0,
      ackRecv: 0,
    },
  }

  action schedPick(qp: int): bool = {
    val q = st.qs.get(qp)
    val hiBusy = PRIO_SET.exists(p => p > qp and (st.qs.get(p).rdyList.length() > 0 or st.qs.get(p).curTask >= 0))
    all {
      q.rdyList.length() > 0,
      q.curTask < 0,
      if (MUT == "prio_invert") true else not(hiBusy),
      st' = {
        val tid = q.rdyList[0]
        val t = st.tasks.get(tid)
        val rdy2 = dropHeadI(q.rdyList)
        val preempt = (qp == HIGH) and (st.qs.get(LOW).curTask >= 0)
        {
          ...st,
          lastPickQ: qp,
          preemptSeen: st.preemptSeen or preempt,
          qs: st.qs.set(qp, { rdyList: rdy2, curTask: tid }),
        }
      },
    }
  }

  pure def finishExec(s: St, qp: int, tid: int): St = {
    val t = s.tasks.get(tid)
    val q = s.qs.get(qp)
    val still = t.evtList.length() > 0
    val rdy2 = if (still and not(hasI(q.rdyList, tid))) q.rdyList.append(tid) else q.rdyList
    {
      ...s,
      lastPickQ: 0,
      tasks: s.tasks.set(tid, { ...t, ready: still }),
      qs: s.qs.set(qp, { rdyList: rdy2, curTask: -1 }),
    }
  }

  action execEda = {
    val t = st.tasks.get(T_EDA)
    all {
      st.qs.get(LOW).curTask == T_EDA,
      st.qs.get(HIGH).curTask < 0,
      t.evtList.length() > 0,
      st.evtPool >= 1,
      st' = {
        val ev = t.evtList[0]
        if (t.pc == "init" and ev == "INIT") {
          val tok = st.nextToken
          val s1 = {
            ...st,
            lastPickQ: 0,
            msgQ: st.msgQ.append(tok),
            sentTokens: st.sentTokens.append(tok),
            nextToken: tok + 1,
            cbtArmed: true,
            tasks: st.tasks.set(T_EDA, { ...t, pc: "posted_q" }),
          }
          if (s1.tasks.get(T_THR).pc == "wait_q") postEvt(s1, T_THR, "Q_DATA") else s1
        } else if (t.pc == "posted_q" and ev == "INIT") {
          val s0 = {
            ...st,
            evtPool: st.evtPool + 1,
            tasks: st.tasks.set(T_EDA, { ...t, evtList: dropHeadS(t.evtList), pc: "wait_ack" }),
          }
          finishExec(s0, LOW, T_EDA)
        } else if (t.pc == "wait_ack" and ev == "ACK") {
          val s0 = {
            ...st,
            evtPool: st.evtPool + 1,
            ackRecv: st.ackRecv + 1,
            tasks: st.tasks.set(T_EDA, { ...t, evtList: dropHeadS(t.evtList), pc: "done", done: true }),
          }
          finishExec(s0, LOW, T_EDA)
        } else {
          val s0 = {
            ...st,
            evtPool: st.evtPool + 1,
            tasks: st.tasks.set(T_EDA, { ...t, evtList: dropHeadS(t.evtList) }),
          }
          finishExec(s0, LOW, T_EDA)
        }
      },
    }
  }

  action execThread = {
    val t = st.tasks.get(T_THR)
    all {
      st.qs.get(HIGH).curTask == T_THR,
      t.evtList.length() > 0,
      st.evtPool >= 1,
      st' = {
        val ev = t.evtList[0]
        val s0 = {
          ...st,
          evtPool: st.evtPool + 1,
          tasks: st.tasks.set(T_THR, { ...t, evtList: dropHeadS(t.evtList) }),
        }
        if (t.pc == "wait_q" and ev == "Q_DATA" and s0.msgQ.length() > 0) {
          val tok = s0.msgQ[0]
          val s1 = {
            ...s0,
            msgQ: dropHeadI(s0.msgQ),
            recvTokens: s0.recvTokens.append(tok),
            syncTotalInc: s0.syncTotalInc + 1,
            tasks: s0.tasks.set(T_THR, { ...s0.tasks.get(T_THR), pc: "done", done: true }),
          }
          val s2 = if (s1.syncWaiters.length() > 0) {
            val w = s1.syncWaiters[0]
            val wt = s1.tasks.get(w)
            val sW = {
              ...s1,
              syncWaiters: dropHeadI(s1.syncWaiters),
              syncTotalGot: s1.syncTotalGot + (if (MUT == "sync_double_grant") 2 else 1),
              tasks: s1.tasks.set(w, { ...wt, syncGot: true }),
            }
            postEvt(sW, w, "SYNC")
          } else {
            { ...s1, syncCount: s1.syncCount + 1 }
          }
          val s3 = if (MUT != "ack_drop" and s2.evtPool >= 1)
            postEvt({ ...s2, ackSent: s2.ackSent + 1 }, T_EDA, "ACK")
            else s2
          finishExec(s3, HIGH, T_THR)
        } else {
          finishExec(s0, HIGH, T_THR)
        }
      },
    }
  }

  action execPt = {
    val t = st.tasks.get(T_PT)
    all {
      st.qs.get(LOW).curTask == T_PT,
      st.qs.get(HIGH).curTask < 0,
      t.evtList.length() > 0,
      st' = {
        val ev = t.evtList[0]
        val s0 = {
          ...st,
          evtPool: st.evtPool + 1,
          tasks: st.tasks.set(T_PT, { ...t, evtList: dropHeadS(t.evtList) }),
        }
        if (t.pc == "init" and ev == "INIT") {
          if (s0.syncCount > 0) {
            val s1 = {
              ...s0,
              syncCount: s0.syncCount - 1,
              syncTotalGot: s0.syncTotalGot + (if (MUT == "sync_double_grant") 2 else 1),
              framePool: s0.framePool - 1,
              tasks: s0.tasks.set(T_PT, { ...s0.tasks.get(T_PT), pc: "in_fsm", syncGot: true, fsmDepth: 1 }),
            }
            val s2 = postEvt(s1, T_PT, "FSM_STEP")
            finishExec(s2, LOW, T_PT)
          } else {
            val s1 = {
              ...s0,
              syncWaiters: s0.syncWaiters.append(T_PT),
              tasks: s0.tasks.set(T_PT, { ...s0.tasks.get(T_PT), pc: "wait_sync" }),
            }
            finishExec(s1, LOW, T_PT)
          }
        } else if (t.pc == "wait_sync" and ev == "SYNC") {
          val s1 = {
            ...s0,
            framePool: s0.framePool - 1,
            tasks: s0.tasks.set(T_PT, { ...s0.tasks.get(T_PT), pc: "in_fsm", fsmDepth: 1 }),
          }
          val s2 = postEvt(s1, T_PT, "FSM_STEP")
          finishExec(s2, LOW, T_PT)
        } else if (t.pc == "in_fsm" and ev == "FSM_STEP") {
          val popDelta = if (MUT == "frame_leak") 0 else 1
          val s1 = {
            ...s0,
            framePool: s0.framePool + popDelta,
            tasks: s0.tasks.set(T_PT, { ...s0.tasks.get(T_PT),
              fsmDepth: s0.tasks.get(T_PT).fsmDepth - popDelta, fsmDone: true }),
          }
          if (s1.bmpVal == 1) {
            val s2 = {
              ...s1,
              tasks: s1.tasks.set(T_PT, { ...s1.tasks.get(T_PT), pc: "done", bmpGot: true, done: true }),
            }
            finishExec(s2, LOW, T_PT)
          } else {
            val s2 = {
              ...s1,
              bmpWaiters: s1.bmpWaiters.append(T_PT),
              tasks: s1.tasks.set(T_PT, { ...s1.tasks.get(T_PT), pc: "wait_bmp", bmpWaitMask: 1 }),
            }
            finishExec(s2, LOW, T_PT)
          }
        } else if (t.pc == "wait_bmp" and ev == "BMPEVT") {
          val s1 = {
            ...s0,
            tasks: s0.tasks.set(T_PT, { ...s0.tasks.get(T_PT), pc: "done", bmpGot: true, done: true }),
          }
          finishExec(s1, LOW, T_PT)
        } else {
          finishExec(s0, LOW, T_PT)
        }
      },
    }
  }

  action isrCbtFire = all {
    st.cbtArmed,
    not(st.cbtFired),
    st.evtPool >= 1,
    st' = {
      val s0 = { ...st, cbtArmed: false, cbtFired: true,
        bmpVal: if (MUT == "bmpevt_spurious") 0 else 1 }
      if (s0.bmpWaiters.length() > 0) {
        val w = s0.bmpWaiters[0]
        val s1 = { ...s0, bmpWaiters: dropHeadI(s0.bmpWaiters) }
        postEvt(s1, w, "BMPEVT")
      } else s0
    },
  }

  action step = any {
    schedPick(HIGH),
    schedPick(LOW),
    execThread,
    execEda,
    execPt,
    isrCbtFire,
  }

  pure def totalQueuedEvts(s: St): int =
    s.tasks.get(T_EDA).evtList.length()
      + s.tasks.get(T_PT).evtList.length()
      + s.tasks.get(T_THR).evtList.length()

  invariant invPoolConserve =
    st.evtPool + totalQueuedEvts(st) == NODES

  invariant invFrameConserve =
    st.framePool + st.tasks.get(T_PT).fsmDepth == FRAMES
      and (st.tasks.get(T_PT).done implies st.tasks.get(T_PT).fsmDepth == 0)

  invariant invPreemptOrder =
    st.lastPickQ == LOW implies
      (st.qs.get(HIGH).rdyList.length() == 0 and st.qs.get(HIGH).curTask < 0)

  invariant invQueueRefine =
    sameI(st.sentTokens, st.recvTokens.concat(st.msgQ))

  invariant invSyncConserve =
    st.syncCount + st.syncTotalGot == st.syncTotalInc

  invariant invBmpevtWakeValid =
    st.tasks.get(T_PT).bmpGot implies st.bmpVal == 1

  invariant invWorkflowRefine = all {
    st.tasks.get(T_PT).done implies (st.tasks.get(T_PT).syncGot and st.tasks.get(T_PT).fsmDone and st.tasks.get(T_PT).bmpGot),
    st.tasks.get(T_EDA).done implies (st.recvTokens.length() == 1 and st.msgQ.length() == 0),
  }

  invariant invAll = all {
    invPoolConserve,
    invFrameConserve,
    invPreemptOrder,
    invQueueRefine,
    invSyncConserve,
    invBmpevtWakeValid,
    invWorkflowRefine,
  }

  invariant invAckDelivery = all {
    st.ackSent == st.recvTokens.length(),
    st.ackRecv <= st.ackSent,
    st.tasks.get(T_EDA).done implies st.ackRecv == st.recvTokens.length(),
  }

  val allDone = st.tasks.get(T_EDA).done and st.tasks.get(T_PT).done and st.tasks.get(T_THR).done
  val witnessAllDone = allDone
  val witnessPreempt = st.preemptSeen
  val witnessBeforeAck = st.tasks.get(T_EDA).pc == "wait_ack" and st.ackRecv == 0
  val witnessAckInFlight = st.ackSent == 1 and st.ackRecv == 0
  val witnessAfterAck = st.ackSent == 1 and st.ackRecv == 1 and st.tasks.get(T_EDA).done
  val notWitnessBeforeAck = not(witnessBeforeAck)
  val notWitnessAckInFlight = not(witnessAckInFlight)
  val notWitnessAfterAck = not(witnessAfterAck)

  val vars = (st)

  temporal propEndToEndCompletes =
    (schedPick(HIGH).weakFair(vars)
      and schedPick(LOW).weakFair(vars)
      and execThread.weakFair(vars)
      and execEda.weakFair(vars)
      and execPt.weakFair(vars)
      and isrCbtFire.weakFair(vars)) implies
    eventually(allDone)

  temporal propAckCompletesEda =
    (schedPick(HIGH).weakFair(vars)
      and schedPick(LOW).weakFair(vars)
      and execThread.weakFair(vars)
      and execEda.weakFair(vars)
      and execPt.weakFair(vars)
      and isrCbtFire.weakFair(vars)) implies
    always(st.recvTokens.length() > 0 implies eventually(st.ackRecv == st.recvTokens.length() and st.tasks.get(T_EDA).done))
}

module vsf_kernel_e2e {
  import vsf_kernel_e2e_core(MUT = "clean").*
}

module vsf_kernel_e2e_m_frame_leak {
  import vsf_kernel_e2e_core(MUT = "frame_leak").*
}

module vsf_kernel_e2e_m_prio_invert {
  import vsf_kernel_e2e_core(MUT = "prio_invert").*
}

module vsf_kernel_e2e_m_sync_double_grant {
  import vsf_kernel_e2e_core(MUT = "sync_double_grant").*
}

module vsf_kernel_e2e_m_bmpevt_spurious {
  import vsf_kernel_e2e_core(MUT = "bmpevt_spurious").*
}

module vsf_kernel_e2e_m_ack_drop {
  import vsf_kernel_e2e_core(MUT = "ack_drop").*
}
