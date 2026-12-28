// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_distbus_clean", "main": "vsf_distbus", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_drain", "main": "vsf_distbus", "expect": "pass", "temporal": "propDrain", "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_mut_drop_advance_inv", "main": "vsf_distbus_mut_drop_advance", "expect": "violation", "invariants": ["invQueueProgress"], "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_mut_drop_advance_drain", "main": "vsf_distbus_mut_drop_advance", "expect": "violation", "temporal": "propDrain", "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_mut_lifo_order", "main": "vsf_distbus_mut_lifo", "expect": "violation", "invariants": ["invOrder"], "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_prio", "main": "vsf_distbus_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/service/distbus/vsf_distbus.c (protocol + priority lattice)"}, {"id": "vsf_distbus_prio_sched_no_isr", "main": "vsf_distbus_prio_sched_no_isr", "expect": "pass", "invariants": ["invAll"], "source": "source/service/distbus/vsf_distbus.c (protocol + priority lattice)"}, {"id": "vsf_distbus_m_no_mtu_check", "main": "vsf_distbus_m_no_mtu_check", "expect": "violation", "invariants": ["invNoMtuOverflow"], "source": "source/service/distbus/vsf_distbus.c (mutant: missing datalen > mtu check)"}, {"id": "vsf_distbus_m_tx_race", "main": "vsf_distbus_m_tx_race", "expect": "violation", "invariants": ["invNoTxRace"], "source": "source/service/distbus/vsf_distbus.c (mutant: sched protect vs ISR TX race)"}, {"id": "vsf_distbus_m_on_error_clobber", "main": "vsf_distbus_m_on_error_clobber", "expect": "violation", "invariants": ["invNoRxClobber"], "source": "source/service/distbus/vsf_distbus.c (mutant: msg_rx=NULL after on_error)"}]}
module vsf_distbus_core {
  const MAX_MSGS: int
  const MODE: str

  pure val MSG_IDS: Set[int] = 1.to(MAX_MSGS)

  var nextId: int
  var msgTx: int
  var txPhase: str
  var txQueue: List[int]
  var refFifo: List[int]
  var sentOrder: List[int]
  var owner: int -> str
  var freeCount: int -> int
  var orderOk: bool
  var droppedOnce: bool
  var negRejectSeen: bool
  var negDomainOk: bool

  val vars = (nextId, msgTx, txPhase, txQueue, refFifo, sentOrder, owner, freeCount, orderOk, droppedOnce, negRejectSeen, negDomainOk)

  pure def popHead(xs: List[int]): List[int] =
    range(1, MAX_MSGS + 1).foldl([], (acc, i) =>
      if (i < xs.length()) acc.append(xs[i]) else acc
    )

  pure def prepend(x: int, xs: List[int]): List[int] =
    [x].concat(xs)

  pure def listContains(xs: List[int], x: int): bool =
    range(0, MAX_MSGS + 1).foldl(false, (acc, i) =>
      if (i < xs.length() and xs[i] == x) true else acc
    )

  action init = all {
    nextId' = 1,
    msgTx' = -1,
    txPhase' = "idle",
    txQueue' = [],
    refFifo' = [],
    sentOrder' = [],
    owner' = MSG_IDS.mapBy(_ => "unalloc"),
    freeCount' = MSG_IDS.mapBy(_ => 0),
    orderOk' = true,
    droppedOnce' = false,
    negRejectSeen' = false,
    negDomainOk' = true,
  }

  action actSendMsg = {
    val id = nextId
    nondet sync = oneOf(Bool)
    all {
      nextId <= MAX_MSGS,
      nextId' = nextId + 1,
      refFifo' = refFifo.append(id),
      sentOrder' = sentOrder,
      freeCount' = freeCount,
      orderOk' = orderOk,
      droppedOnce' = droppedOnce,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
      if (msgTx == -1) all {
        msgTx' = id,
        txPhase' = if (sync) "sync_done" else "inflight",
        txQueue' = txQueue,
        owner' = owner.set(id, "inflight"),
      } else all {
        msgTx' = msgTx,
        txPhase' = txPhase,
        txQueue' = if (MODE == "lifo") prepend(id, txQueue) else txQueue.append(id),
        owner' = owner.set(id, "queued"),
      },
    }
  }

  action actCompleteTx = {
    val cur = msgTx
    val expOk = refFifo.length() > 0 and refFifo[0] == cur
    val nextRef = popHead(refFifo)
    val shouldDropAdvance = (MODE == "drop_advance") and not(droppedOnce) and txQueue.length() > 0
    val hasNext = txQueue.length() > 0 and not(shouldDropAdvance)
    val nextMsg = if (hasNext) txQueue[0] else -1
    val nextQueue = if (hasNext) popHead(txQueue) else txQueue
    val ownerAfterFree = owner.set(cur, "freed")
    nondet nextSync = oneOf(Bool)
    all {
      msgTx != -1,
      nextId' = nextId,
      refFifo' = nextRef,
      sentOrder' = sentOrder.append(cur),
      freeCount' = freeCount.set(cur, freeCount.get(cur) + 1),
      orderOk' = (orderOk and expOk),
      droppedOnce' = (droppedOnce or shouldDropAdvance),
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
      txQueue' = nextQueue,
      if (hasNext) all {
        msgTx' = nextMsg,
        txPhase' = if (nextSync) "sync_done" else "inflight",
        owner' = ownerAfterFree.set(nextMsg, "inflight"),
      } else all {
        msgTx' = -1,
        txPhase' = "idle",
        owner' = ownerAfterFree,
      },
    }
  }

  action actIdle = all {
    nextId' = nextId,
    msgTx' = msgTx,
    txPhase' = txPhase,
    txQueue' = txQueue,
    refFifo' = refFifo,
    sentOrder' = sentOrder,
    owner' = owner,
    freeCount' = freeCount,
    orderOk' = orderOk,
    droppedOnce' = droppedOnce,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action negMalformedZeroFrame = {
    val frameLen = 0
    all {
      frameLen <= 0,
      nextId' = nextId,
      msgTx' = msgTx,
      txPhase' = txPhase,
      txQueue' = txQueue,
      refFifo' = refFifo,
      sentOrder' = sentOrder,
      owner' = owner,
      freeCount' = freeCount,
      orderOk' = orderOk,
      droppedOnce' = droppedOnce,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and frameLen <= 0),
    }
  }

  action negUnknownMsgId = {
    nondet badId = oneOf(Set(0, -1, MAX_MSGS + 1))
    val unknown = not(MSG_IDS.contains(badId))
    all {
      unknown,
      nextId' = nextId,
      msgTx' = msgTx,
      txPhase' = txPhase,
      txQueue' = txQueue,
      refFifo' = refFifo,
      sentOrder' = sentOrder,
      owner' = owner,
      freeCount' = freeCount,
      orderOk' = orderOk,
      droppedOnce' = droppedOnce,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and unknown),
    }
  }

  action step = any {
    actSendMsg,
    actCompleteTx,
    negMalformedZeroFrame,
    negUnknownMsgId,
    actIdle,
  }

  val invOrder = all {
    orderOk,
    0.to(MAX_MSGS - 1).forall(i =>
      if (i < sentOrder.length()) sentOrder[i] == i + 1 else true
    ),
  }

  val invOwnership = all {
    (msgTx == -1) iff (txPhase == "idle"),
    (msgTx != -1) implies (
      MSG_IDS.contains(msgTx) and
      owner.get(msgTx) == "inflight" and
      freeCount.get(msgTx) == 0 and
      not(listContains(txQueue, msgTx))
    ),
    MSG_IDS.forall(id => all {
      freeCount.get(id) >= 0,
      freeCount.get(id) <= 1,
      if (id >= nextId)
        owner.get(id) == "unalloc" and freeCount.get(id) == 0
      else if (id == msgTx)
        owner.get(id) == "inflight" and freeCount.get(id) == 0
      else if (listContains(txQueue, id))
        owner.get(id) == "queued" and freeCount.get(id) == 0
      else
        owner.get(id) == "freed" and freeCount.get(id) == 1 and listContains(sentOrder, id),
    }),
  }

  val invQueueProgress = (msgTx == -1) implies (txQueue.length() == 0)

  val invAll = invOrder and invOwnership and invQueueProgress and negDomainOk

  temporal propDrain =
    actCompleteTx.weakFair(vars) implies
      always((msgTx != -1 or txQueue.length() > 0) implies eventually(msgTx == -1 and txQueue.length() == 0))
}

module vsf_distbus {
  import vsf_distbus_core(MAX_MSGS = 4, MODE = "clean").*
}

module vsf_distbus_mut_drop_advance {
  import vsf_distbus_core(MAX_MSGS = 4, MODE = "drop_advance").*
}

module vsf_distbus_mut_lifo {
  import vsf_distbus_core(MAX_MSGS = 4, MODE = "lifo").*
}

// Protocol & priority-lattice concurrency spec for source/service/distbus/vsf_distbus.c:
// Models TX queue critical-section preemption across PRIO_EDA_LOW, PRIO_EDA_HIGH, and PRIO_HW_ISR
// via vsf_prio_lattice, plus RX framing (header datalen <= mtu check, hash_data, and on_error recovery).
module vsf_distbus_proto_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const TX_PROTECT: str
  const CHECK_MTU: bool
  const FIX_ON_ERROR_ORDER: bool
  const ALLOW_HW_ISR: bool

  pure val MAX_MSGS = 3
  pure val MAX_RX_FRAMES = 2
  pure val MTU = 2
  pure val MSG_IDS: Set[int] = 1.to(MAX_MSGS)

  var curPrio: int
  var maskPrio: int
  var lowPc: str
  var lowSavedMask: int
  var lowMsgId: int

  var nextId: int
  var msgTx: int
  var txQueue: List[int]
  var refFifo: List[int]
  var sentOrder: List[int]
  var owner: int -> str
  var freeCount: int -> int
  var txRaced: bool

  var rxMsgAlive: bool
  var rxPhase: str
  var rxDatalen: int
  var rxBufCap: int
  var rxDelivered: int
  var rxErrors: int
  var mtuOverflow: bool
  var rxClobbered: bool
  var witIsrPreemptedTx: bool
  var witRecoveredOnError: bool

  pure def enterTxProtect(m: int): int =
    if (TX_PROTECT == "int") raiseIntMask(m)
    else if (TX_PROTECT == "sched") raiseSchedMask(m)
    else m

  pure def popHead(xs: List[int]): List[int] =
    range(1, MAX_MSGS + 1).foldl([], (acc, i) =>
      if (i < xs.length()) acc.append(xs[i]) else acc
    )

  pure def listContains(xs: List[int], x: int): bool =
    range(0, MAX_MSGS + 1).foldl(false, (acc, i) =>
      if (i < xs.length() and xs[i] == x) true else acc
    )

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    lowPc' = "idle",
    lowSavedMask' = PRIO_IDLE,
    lowMsgId' = -1,
    nextId' = 1,
    msgTx' = -1,
    txQueue' = [],
    refFifo' = [],
    sentOrder' = [],
    owner' = MSG_IDS.mapBy(_ => "unalloc"),
    freeCount' = MSG_IDS.mapBy(_ => 0),
    txRaced' = false,
    rxMsgAlive' = true,
    rxPhase' = "wait_hdr",
    rxDatalen' = 0,
    rxBufCap' = MTU,
    rxDelivered' = 0,
    rxErrors' = 0,
    mtuOverflow' = false,
    rxClobbered' = false,
    witIsrPreemptedTx' = false,
    witRecoveredOnError' = false,
  }

  // [C:vsf_distbus.c:130-137] PRIO_EDA_LOW enters TX critical section to check msg_tx / append msg_tx_list.
  action lowSendEnter = {
    val id = nextId
    all {
      lowPc == "idle",
      canPreempt(PRIO_EDA_LOW, curPrio, maskPrio),
      nextId <= MAX_MSGS,
      curPrio' = PRIO_EDA_LOW,
      lowSavedMask' = maskPrio,
      maskPrio' = enterTxProtect(maskPrio),
      lowPc' = "send_crit",
      lowMsgId' = id,
      nextId' = nextId + 1,
      owner' = owner.set(id, "prep"),
      msgTx' = msgTx, txQueue' = txQueue, refFifo' = refFifo, sentOrder' = sentOrder,
      freeCount' = freeCount, txRaced' = txRaced,
      rxMsgAlive' = rxMsgAlive, rxPhase' = rxPhase, rxDatalen' = rxDatalen, rxBufCap' = rxBufCap,
      rxDelivered' = rxDelivered, rxErrors' = rxErrors, mtuOverflow' = mtuOverflow, rxClobbered' = rxClobbered,
      witIsrPreemptedTx' = witIsrPreemptedTx, witRecoveredOnError' = witRecoveredOnError,
    }
  }

  // [C:vsf_distbus.c:131-137] PRIO_EDA_LOW commits msg_tx or msg_tx_list and exits critical section.
  action lowSendCommit = {
    val id = lowMsgId
    all {
      lowPc == "send_crit",
      curPrio == PRIO_EDA_LOW,
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      lowSavedMask' = PRIO_IDLE,
      lowMsgId' = -1,
      nextId' = nextId,
      refFifo' = refFifo.append(id),
      if (msgTx == -1) all {
        msgTx' = id,
        txQueue' = txQueue,
        owner' = owner.set(id, "inflight"),
      } else all {
        msgTx' = msgTx,
        txQueue' = txQueue.append(id),
        owner' = owner.set(id, "queued"),
      },
      sentOrder' = sentOrder, freeCount' = freeCount, txRaced' = txRaced,
      rxMsgAlive' = rxMsgAlive, rxPhase' = rxPhase, rxDatalen' = rxDatalen, rxBufCap' = rxBufCap,
      rxDelivered' = rxDelivered, rxErrors' = rxErrors, mtuOverflow' = mtuOverflow, rxClobbered' = rxClobbered,
      witIsrPreemptedTx' = witIsrPreemptedTx, witRecoveredOnError' = witRecoveredOnError,
    }
  }

  // PRIO_EDA_HIGH calls vsf_distbus_send_msg (blocked by protect_sched and protect_int; races if unprotected).
  action highSendMsg = {
    val id = nextId
    val raced = (lowPc == "send_crit")
    all {
      canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio),
      nextId <= MAX_MSGS,
      nextId' = nextId + 1,
      refFifo' = refFifo.append(id),
      txRaced' = (txRaced or raced),
      if (msgTx == -1) all {
        msgTx' = id,
        txQueue' = txQueue,
        owner' = owner.set(id, "inflight"),
      } else all {
        msgTx' = msgTx,
        txQueue' = txQueue.append(id),
        owner' = owner.set(id, "queued"),
      },
      curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
      sentOrder' = sentOrder, freeCount' = freeCount,
      rxMsgAlive' = rxMsgAlive, rxPhase' = rxPhase, rxDatalen' = rxDatalen, rxBufCap' = rxBufCap,
      rxDelivered' = rxDelivered, rxErrors' = rxErrors, mtuOverflow' = mtuOverflow, rxClobbered' = rxClobbered,
      witIsrPreemptedTx' = witIsrPreemptedTx, witRecoveredOnError' = witRecoveredOnError,
    }
  }

  // PRIO_HW_ISR calls vsf_distbus_send_msg (preempts protect_sched, blocked only by protect_int!).
  action isrSendMsg = {
    val id = nextId
    val raced = (lowPc == "send_crit")
    all {
      ALLOW_HW_ISR,
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      nextId <= MAX_MSGS,
      nextId' = nextId + 1,
      refFifo' = refFifo.append(id),
      txRaced' = (txRaced or raced),
      witIsrPreemptedTx' = (witIsrPreemptedTx or raced),
      if (msgTx == -1) all {
        msgTx' = id,
        txQueue' = txQueue,
        owner' = owner.set(id, "inflight"),
      } else all {
        msgTx' = msgTx,
        txQueue' = txQueue.append(id),
        owner' = owner.set(id, "queued"),
      },
      curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
      sentOrder' = sentOrder, freeCount' = freeCount,
      rxMsgAlive' = rxMsgAlive, rxPhase' = rxPhase, rxDatalen' = rxDatalen, rxBufCap' = rxBufCap,
      rxDelivered' = rxDelivered, rxErrors' = rxErrors, mtuOverflow' = mtuOverflow, rxClobbered' = rxClobbered,
      witRecoveredOnError' = witRecoveredOnError,
    }
  }

  // [C:vsf_distbus.c:98-115] TX completion callback in PRIO_HW_ISR (or EDA when ALLOW_HW_ISR == false).
  action completeTx = {
    val cur = msgTx
    val hasNext = txQueue.length() > 0
    val nextMsg = if (hasNext) txQueue[0] else -1
    val nextQueue = if (hasNext) popHead(txQueue) else txQueue
    val ownerAfterFree = owner.set(cur, "freed")
    val raced = (lowPc == "send_crit")
    val isrAllowed = ALLOW_HW_ISR and canPreempt(PRIO_HW_ISR, curPrio, maskPrio)
    val edaAllowed = not(ALLOW_HW_ISR) and curPrio == PRIO_IDLE
    all {
      msgTx != -1,
      isrAllowed or edaAllowed,
      txRaced' = (txRaced or raced),
      witIsrPreemptedTx' = (witIsrPreemptedTx or (ALLOW_HW_ISR and raced)),
      refFifo' = popHead(refFifo),
      sentOrder' = sentOrder.append(cur),
      freeCount' = freeCount.set(cur, freeCount.get(cur) + 1),
      txQueue' = nextQueue,
      if (hasNext) all {
        msgTx' = nextMsg,
        owner' = ownerAfterFree.set(nextMsg, "inflight"),
      } else all {
        msgTx' = -1,
        owner' = ownerAfterFree,
      },
      curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
      nextId' = nextId,
      rxMsgAlive' = rxMsgAlive, rxPhase' = rxPhase, rxDatalen' = rxDatalen, rxBufCap' = rxBufCap,
      rxDelivered' = rxDelivered, rxErrors' = rxErrors, mtuOverflow' = mtuOverflow, rxClobbered' = rxClobbered,
      witRecoveredOnError' = witRecoveredOnError,
    }
  }

  // [C:vsf_distbus.c:160-185] Valid RX header (datalen <= MTU).
  action rxHeaderValid = {
    nondet dlen = oneOf(Set(0, 1, MTU))
    all {
      curPrio == PRIO_IDLE,
      rxMsgAlive,
      rxPhase == "wait_hdr",
      rxDelivered + rxErrors < MAX_RX_FRAMES,
      if (dlen == 0) all {
        rxPhase' = "wait_hdr",
        rxDatalen' = 0,
        rxDelivered' = rxDelivered + 1,
        mtuOverflow' = mtuOverflow,
      } else all {
        rxPhase' = "wait_payload",
        rxDatalen' = dlen,
        rxDelivered' = rxDelivered,
        mtuOverflow' = (mtuOverflow or (dlen > rxBufCap)),
      },
      curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
      nextId' = nextId, msgTx' = msgTx, txQueue' = txQueue, refFifo' = refFifo, sentOrder' = sentOrder,
      owner' = owner, freeCount' = freeCount, txRaced' = txRaced,
      rxMsgAlive' = rxMsgAlive, rxBufCap' = rxBufCap, rxErrors' = rxErrors, rxClobbered' = rxClobbered,
      witIsrPreemptedTx' = witIsrPreemptedTx, witRecoveredOnError' = witRecoveredOnError,
    }
  }

  // [C:vsf_distbus.c:171-173] Oversize RX header (valid hash_header, datalen > distbus->mtu).
  action rxHeaderOversize = {
    nondet dlen = oneOf(Set(MTU + 1, MTU + 4))
    nondet recoverInCb = oneOf(Bool)
    all {
      curPrio == PRIO_IDLE,
      rxMsgAlive,
      rxPhase == "wait_hdr",
      rxDelivered + rxErrors < MAX_RX_FRAMES,
      if (CHECK_MTU) all {
        rxErrors' = rxErrors + 1,
        rxDatalen' = 0,
        mtuOverflow' = mtuOverflow,
        if (recoverInCb and FIX_ON_ERROR_ORDER) all {
          rxMsgAlive' = true,
          rxPhase' = "wait_hdr",
          rxBufCap' = MTU,
          rxClobbered' = rxClobbered,
          witRecoveredOnError' = true,
        } else if (recoverInCb and not(FIX_ON_ERROR_ORDER)) all {
          rxMsgAlive' = false,
          rxPhase' = "unalloc",
          rxBufCap' = 0,
          rxClobbered' = true,
          witRecoveredOnError' = witRecoveredOnError,
        } else all {
          rxMsgAlive' = false,
          rxPhase' = "unalloc",
          rxBufCap' = 0,
          rxClobbered' = rxClobbered,
          witRecoveredOnError' = witRecoveredOnError,
        },
      } else all {
        rxErrors' = rxErrors,
        rxPhase' = "wait_payload",
        rxDatalen' = dlen,
        rxMsgAlive' = rxMsgAlive,
        rxBufCap' = rxBufCap,
        mtuOverflow' = true,
        rxClobbered' = rxClobbered,
        witRecoveredOnError' = witRecoveredOnError,
      },
      curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
      nextId' = nextId, msgTx' = msgTx, txQueue' = txQueue, refFifo' = refFifo, sentOrder' = sentOrder,
      owner' = owner, freeCount' = freeCount, txRaced' = txRaced, rxDelivered' = rxDelivered,
      witIsrPreemptedTx' = witIsrPreemptedTx,
    }
  }

  // [C:vsf_distbus.c:183-214] RX payload arrival + hash_data verification / on_error recovery.
  action rxPayloadStep = {
    nondet hashDataOk = oneOf(Bool)
    nondet recoverInCb = oneOf(Bool)
    val badBounds = (rxDatalen > rxBufCap)
    all {
      curPrio == PRIO_IDLE,
      rxMsgAlive,
      rxPhase == "wait_payload",
      rxDatalen' = 0,
      if (badBounds) all {
        mtuOverflow' = true,
        rxDelivered' = rxDelivered,
        rxErrors' = rxErrors,
        rxMsgAlive' = rxMsgAlive,
        rxPhase' = "wait_hdr",
        rxBufCap' = rxBufCap,
        rxClobbered' = rxClobbered,
        witRecoveredOnError' = witRecoveredOnError,
      } else if (hashDataOk) all {
        mtuOverflow' = mtuOverflow,
        rxDelivered' = rxDelivered + 1,
        rxErrors' = rxErrors,
        rxMsgAlive' = rxMsgAlive,
        rxPhase' = "wait_hdr",
        rxBufCap' = rxBufCap,
        rxClobbered' = rxClobbered,
        witRecoveredOnError' = witRecoveredOnError,
      } else all {
        mtuOverflow' = mtuOverflow,
        rxDelivered' = rxDelivered,
        rxErrors' = rxErrors + 1,
        if (recoverInCb and FIX_ON_ERROR_ORDER) all {
          rxMsgAlive' = true,
          rxPhase' = "wait_hdr",
          rxBufCap' = MTU,
          rxClobbered' = rxClobbered,
          witRecoveredOnError' = true,
        } else if (recoverInCb and not(FIX_ON_ERROR_ORDER)) all {
          rxMsgAlive' = false,
          rxPhase' = "unalloc",
          rxBufCap' = 0,
          rxClobbered' = true,
          witRecoveredOnError' = witRecoveredOnError,
        } else all {
          rxMsgAlive' = false,
          rxPhase' = "unalloc",
          rxBufCap' = 0,
          rxClobbered' = rxClobbered,
          witRecoveredOnError' = witRecoveredOnError,
        },
      },
      curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
      nextId' = nextId, msgTx' = msgTx, txQueue' = txQueue, refFifo' = refFifo, sentOrder' = sentOrder,
      owner' = owner, freeCount' = freeCount, txRaced' = txRaced,
      witIsrPreemptedTx' = witIsrPreemptedTx,
    }
  }

  // [C:vsf_distbus.c:217-235] vsf_distbus_start() / __vsf_distbus_on_inited() reconnect/recovery.
  action rxRestart = all {
    curPrio == PRIO_IDLE,
    not(rxMsgAlive),
    rxMsgAlive' = true,
    rxPhase' = "wait_hdr",
    rxDatalen' = 0,
    rxBufCap' = MTU,
    curPrio' = curPrio, maskPrio' = maskPrio, lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowMsgId' = lowMsgId,
    nextId' = nextId, msgTx' = msgTx, txQueue' = txQueue, refFifo' = refFifo, sentOrder' = sentOrder,
    owner' = owner, freeCount' = freeCount, txRaced' = txRaced,
    rxDelivered' = rxDelivered, rxErrors' = rxErrors, mtuOverflow' = mtuOverflow, rxClobbered' = rxClobbered,
    witIsrPreemptedTx' = witIsrPreemptedTx, witRecoveredOnError' = witRecoveredOnError,
  }

  action step = any {
    lowSendEnter,
    lowSendCommit,
    highSendMsg,
    isrSendMsg,
    completeTx,
    rxHeaderValid,
    rxHeaderOversize,
    rxPayloadStep,
    rxRestart,
  }

  invariant invNoTxRace = not(txRaced)
  invariant invNoMtuOverflow = not(mtuOverflow) and ((rxPhase == "wait_payload") implies (rxDatalen <= rxBufCap))
  invariant invNoRxClobber = not(rxClobbered)
  invariant invPrioDiscipline = all {
    prioLatticeSelfCheck,
    (curPrio == PRIO_IDLE) implies (lowPc == "idle" and maskPrio == PRIO_IDLE),
  }
  invariant invTxOwnership = all {
    (msgTx == -1) implies (txQueue.length() == 0),
    MSG_IDS.forall(id => all {
      freeCount.get(id) >= 0,
      freeCount.get(id) <= 1,
      if (id >= nextId)
        owner.get(id) == "unalloc" and freeCount.get(id) == 0
      else if (id == lowMsgId)
        owner.get(id) == "prep" and freeCount.get(id) == 0
      else if (id == msgTx)
        owner.get(id) == "inflight" and freeCount.get(id) == 0
      else if (listContains(txQueue, id))
        owner.get(id) == "queued" and freeCount.get(id) == 0
      else
        owner.get(id) == "freed" and freeCount.get(id) == 1 and listContains(sentOrder, id),
    }),
  }

  invariant invAll = all {
    invNoTxRace,
    invNoMtuOverflow,
    invNoRxClobber,
    invPrioDiscipline,
    invTxOwnership,
  }

  val witnessIsrPreemptedTx = witIsrPreemptedTx
  val witnessRecoveredOnError = witRecoveredOnError
}

// Positive 1: vsf_protect_int() protects msg_tx / msg_tx_list against HW ISR, MTU check rejects oversize frames,
// and freeing msg_rx before on_error allows safe recovery.
module vsf_distbus_prio {
  import vsf_distbus_proto_prio_core(
    TX_PROTECT = "int",
    CHECK_MTU = true,
    FIX_ON_ERROR_ORDER = true,
    ALLOW_HW_ISR = true
  ).*
}

// Positive 2: vsf_protect_sched() is safe when HW ISR does not participate (callers <= PRIO_SCHED_MAX).
module vsf_distbus_prio_sched_no_isr {
  import vsf_distbus_proto_prio_core(
    TX_PROTECT = "sched",
    CHECK_MTU = true,
    FIX_ON_ERROR_ORDER = true,
    ALLOW_HW_ISR = false
  ).*
}

// Mutant 1 (m_no_mtu_check): omitting msg->header.datalen > distbus->mtu allows oversize payload recv!
module vsf_distbus_m_no_mtu_check {
  import vsf_distbus_proto_prio_core(
    TX_PROTECT = "int",
    CHECK_MTU = false,
    FIX_ON_ERROR_ORDER = true,
    ALLOW_HW_ISR = true
  ).*
}

// Mutant 2 (m_tx_race): using vsf_protect_sched() instead of vsf_protect_int() lets HW ISR preempt TX enqueue!
module vsf_distbus_m_tx_race {
  import vsf_distbus_proto_prio_core(
    TX_PROTECT = "sched",
    CHECK_MTU = true,
    FIX_ON_ERROR_ORDER = true,
    ALLOW_HW_ISR = true
  ).*
}

// Mutant 3 (m_on_error_clobber): setting msg_rx = NULL after on_error clobbers recovery vsf_distbus_start()!
module vsf_distbus_m_on_error_clobber {
  import vsf_distbus_proto_prio_core(
    TX_PROTECT = "int",
    CHECK_MTU = true,
    FIX_ON_ERROR_ORDER = false,
    ALLOW_HW_ISR = true
  ).*
}
