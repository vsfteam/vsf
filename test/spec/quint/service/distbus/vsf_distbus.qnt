// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_distbus_clean", "main": "vsf_distbus", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_drain", "main": "vsf_distbus", "expect": "pass", "temporal": "propDrain", "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_mut_drop_advance_inv", "main": "vsf_distbus_mut_drop_advance", "expect": "violation", "invariants": ["invQueueProgress"], "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_mut_drop_advance_drain", "main": "vsf_distbus_mut_drop_advance", "expect": "violation", "temporal": "propDrain", "source": "VSF spec vsf_distbus"}, {"id": "vsf_distbus_mut_lifo_order", "main": "vsf_distbus_mut_lifo", "expect": "violation", "invariants": ["invOrder"], "source": "VSF spec vsf_distbus"}]}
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
