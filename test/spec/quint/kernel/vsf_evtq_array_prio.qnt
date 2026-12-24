// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_evtq_array_prio", "main": "vsf_evtq_array_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_evtq_array.c (priority lattice)", "smoke": true}, {"id": "vsf_evtq_array_prio_mut_sched_only", "main": "vsf_evtq_array_mut_sched_only", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_evtq_array.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF event queue array (source/kernel/vsf_evtq_array.c).
// Models curPrio/maskPrio and strict LIFO protection around ring buffer (head, tail, cur_size, max_size)
// concurrently accessed by PRIO_EDA_LOW (post + poll), PRIO_EDA_HIGH (post), and PRIO_HW_ISR (post):
//   - PROTECT_MODE="int" -> SAFE (vsf_protect_int() raises maskPrio to PRIO_INT_MAX, blocking PRIO_HW_ISR)
//   - vsf_evtq_array_mut_sched_only (PROTECT_MODE="sched") -> VIOLATION (PRIO_HW_ISR preempts mid-enqueue!)
module vsf_evtq_array_prio_core {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"

  const PROTECT_MODE: str

  pure val CAP = 4
  pure val MAX_SIZE = CAP - 1
  pure val MAX_POSTS = 4
  pure val EDAS = 0.to(1)
  pure val NONE_EDA = -1

  type Slot = {
    eda: int,
    evt: int,
    ticket: int,
  }

  type Evtq = {
    head: int,
    tail: int,
    cur_size: int,
    max_size: int,
    ring: int -> Slot,
  }

  type ProtFrame = {
    owner: int,
    savedMask: int,
  }

  pure val emptySlot: Slot = { eda: NONE_EDA, evt: 0, ticket: 0 }

  var curPrio: int
  var maskPrio: int
  var ctxStack: List[int]
  var protStack: List[ProtFrame]
  var lifoCorrupted: bool

  var evtq: Evtq
  var refQ: List[Slot]

  var lowPc: str
  var lowSnapTail: int
  var lowSnapHead: int
  var lowSnapSize: int
  var lowSnapFull: bool
  var lowTargetEda: int
  var lowTargetEvt: int

  var highPc: str
  var highSnapTail: int
  var highSnapHead: int
  var highSnapSize: int
  var highSnapFull: bool
  var highTargetEda: int
  var highTargetEvt: int

  var nextTicket: int
  var posted: int
  var delivered: int
  var inFlight: int
  var delivSeq: List[int]
  var fullRejects: int
  var overwrittenSlots: int
  var droppedSlots: int

  var witIsrPreemptEnqueue: bool
  var witHighPreemptPoll: bool

  pure def enterProtect(m: int): int =
    if (PROTECT_MODE == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  pure def popIntList(l: List[int]): List[int] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def popProtList(l: List[ProtFrame]): List[ProtFrame] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropHead(l: List[Slot]): List[Slot] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def ringLen(h: int, t: int): int =
    if (t >= h) t - h else CAP + t - h

  def canEnter(p: int, pc: str): bool =
    pc == "idle" and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    ctxStack' = [],
    protStack' = [],
    lifoCorrupted' = false,
    evtq' = {
      head: 0,
      tail: 0,
      cur_size: 0,
      max_size: MAX_SIZE,
      ring: 0.to(CAP - 1).mapBy(_ => emptySlot),
    },
    refQ' = [],
    lowPc' = "idle",
    lowSnapTail' = 0,
    lowSnapHead' = 0,
    lowSnapSize' = 0,
    lowSnapFull' = false,
    lowTargetEda' = 0,
    lowTargetEvt' = 1,
    highPc' = "idle",
    highSnapTail' = 0,
    highSnapHead' = 0,
    highSnapSize' = 0,
    highSnapFull' = false,
    highTargetEda' = 0,
    highTargetEvt' = 1,
    nextTicket' = 1,
    posted' = 0,
    delivered' = 0,
    inFlight' = 0,
    delivSeq' = [],
    fullRejects' = 0,
    overwrittenSlots' = 0,
    droppedSlots' = 0,
    witIsrPreemptEnqueue' = false,
    witHighPreemptPoll' = false,
  }

  // [C:vsf_evtq_array.c:102-117] PRIO_EDA_LOW vsf_evtq_post phase 1: enter protect & snapshot tail/head
  action lowPostEnter(e: int, ev: int): bool = {
    val isFull = ((evtq.tail + 1) % CAP) == evtq.head
    all {
      EDAS.contains(e),
      canEnter(PRIO_EDA_LOW, lowPc),
      nextTicket <= MAX_POSTS,
      ctxStack' = ctxStack.append(curPrio),
      curPrio' = PRIO_EDA_LOW,
      protStack' = protStack.append({ owner: PRIO_EDA_LOW, savedMask: maskPrio }),
      maskPrio' = enterProtect(maskPrio),
      lowPc' = "post_crit",
      lowSnapTail' = evtq.tail,
      lowSnapHead' = evtq.head,
      lowSnapSize' = evtq.cur_size,
      lowSnapFull' = isFull,
      lowTargetEda' = e,
      lowTargetEvt' = ev,
      lifoCorrupted' = lifoCorrupted,
      evtq' = evtq, refQ' = refQ,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      nextTicket' = nextTicket, posted' = posted, delivered' = delivered, inFlight' = inFlight,
      delivSeq' = delivSeq, fullRejects' = fullRejects,
      overwrittenSlots' = overwrittenSlots, droppedSlots' = droppedSlots,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  // [C:vsf_evtq_array.c:118-134] PRIO_EDA_LOW vsf_evtq_post phase 2: commit tail/slot/cur_size & unprotect
  action lowPostCommit = {
    val okPopCtx = ctxStack.length() > 0
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_LOW
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val t = lowSnapTail
    val tNext = (t + 1) % CAP
    val sl = { eda: lowTargetEda, evt: lowTargetEvt, ticket: nextTicket }
    val slotOccupied = evtq.ring.get(t).eda != NONE_EDA
    val tailClobbered = evtq.tail != t
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "post_crit",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx) or not(okPopProt)),
      lowPc' = "idle",
      if (lowSnapFull) all {
        evtq' = evtq,
        refQ' = refQ,
        nextTicket' = nextTicket,
        posted' = posted,
        fullRejects' = if (fullRejects < 2) fullRejects + 1 else fullRejects,
        overwrittenSlots' = overwrittenSlots,
        droppedSlots' = droppedSlots,
      } else all {
        evtq' = { ...evtq,
          ring: evtq.ring.set(t, sl),
          tail: tNext,
          cur_size: lowSnapSize + 1,
        },
        refQ' = refQ.append(sl),
        nextTicket' = nextTicket + 1,
        posted' = posted + 1,
        fullRejects' = fullRejects,
        overwrittenSlots' = overwrittenSlots + (if (slotOccupied) 1 else 0),
        droppedSlots' = droppedSlots + (if (tailClobbered) 1 else 0),
      },
      lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead, lowSnapSize' = lowSnapSize,
      lowSnapFull' = lowSnapFull, lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      delivered' = delivered, inFlight' = inFlight, delivSeq' = delivSeq,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  // [C:vsf_evtq_array.c:220-247] PRIO_EDA_LOW vsf_evtq_poll phase 1: dequeue head and dispatch (unprotected)
  action lowPollPop = {
    val sl = evtq.ring.get(evtq.head)
    val hNext = (evtq.head + 1) % CAP
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      evtq.head != evtq.tail,
      inFlight == 0,
      ctxStack' = ctxStack.append(curPrio),
      curPrio' = PRIO_EDA_LOW,
      lowPc' = "poll_dispatch",
      evtq' = { ...evtq,
        ring: evtq.ring.set(evtq.head, emptySlot),
        head: hNext,
        cur_size: evtq.cur_size - 1,
      },
      refQ' = if (refQ.length() > 0) dropHead(refQ) else [],
      inFlight' = 1,
      delivSeq' = delivSeq.append(sl.ticket),
      maskPrio' = maskPrio, protStack' = protStack, lifoCorrupted' = lifoCorrupted,
      lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead, lowSnapSize' = lowSnapSize,
      lowSnapFull' = lowSnapFull, lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      nextTicket' = nextTicket, posted' = posted, delivered' = delivered,
      fullRejects' = fullRejects, overwrittenSlots' = overwrittenSlots, droppedSlots' = droppedSlots,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  // [C:vsf_evtq_array.c:102-117] PRIO_EDA_LOW posting inside __vsf_dispatch_evt handler
  action lowPollPostEnter(e: int, ev: int): bool = {
    val isFull = ((evtq.tail + 1) % CAP) == evtq.head
    all {
      EDAS.contains(e),
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "poll_dispatch",
      nextTicket <= MAX_POSTS,
      protStack' = protStack.append({ owner: PRIO_EDA_LOW, savedMask: maskPrio }),
      maskPrio' = enterProtect(maskPrio),
      lowPc' = "poll_post_crit",
      lowSnapTail' = evtq.tail,
      lowSnapHead' = evtq.head,
      lowSnapSize' = evtq.cur_size,
      lowSnapFull' = isFull,
      lowTargetEda' = e,
      lowTargetEvt' = ev,
      curPrio' = curPrio, ctxStack' = ctxStack, lifoCorrupted' = lifoCorrupted,
      evtq' = evtq, refQ' = refQ,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      nextTicket' = nextTicket, posted' = posted, delivered' = delivered, inFlight' = inFlight,
      delivSeq' = delivSeq, fullRejects' = fullRejects,
      overwrittenSlots' = overwrittenSlots, droppedSlots' = droppedSlots,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  action lowPollPostCommit = {
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_LOW
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val t = lowSnapTail
    val tNext = (t + 1) % CAP
    val sl = { eda: lowTargetEda, evt: lowTargetEvt, ticket: nextTicket }
    val slotOccupied = evtq.ring.get(t).eda != NONE_EDA
    val tailClobbered = evtq.tail != t
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "poll_post_crit",
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopProt)),
      lowPc' = "poll_dispatch",
      if (lowSnapFull) all {
        evtq' = evtq,
        refQ' = refQ,
        nextTicket' = nextTicket,
        posted' = posted,
        fullRejects' = if (fullRejects < 2) fullRejects + 1 else fullRejects,
        overwrittenSlots' = overwrittenSlots,
        droppedSlots' = droppedSlots,
      } else all {
        evtq' = { ...evtq,
          ring: evtq.ring.set(t, sl),
          tail: tNext,
          cur_size: lowSnapSize + 1,
        },
        refQ' = refQ.append(sl),
        nextTicket' = nextTicket + 1,
        posted' = posted + 1,
        fullRejects' = fullRejects,
        overwrittenSlots' = overwrittenSlots + (if (slotOccupied) 1 else 0),
        droppedSlots' = droppedSlots + (if (tailClobbered) 1 else 0),
      },
      curPrio' = curPrio, ctxStack' = ctxStack,
      lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead, lowSnapSize' = lowSnapSize,
      lowSnapFull' = lowSnapFull, lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      delivered' = delivered, inFlight' = inFlight, delivSeq' = delivSeq,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  // [C:vsf_evtq_array.c:250-260] PRIO_EDA_LOW vsf_evtq_poll phase 2: finish dispatch
  action lowPollFinish = {
    val okPopCtx = ctxStack.length() > 0
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "poll_dispatch",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx)),
      lowPc' = "idle",
      inFlight' = 0,
      delivered' = delivered + 1,
      maskPrio' = maskPrio, protStack' = protStack,
      evtq' = evtq, refQ' = refQ,
      lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead, lowSnapSize' = lowSnapSize,
      lowSnapFull' = lowSnapFull, lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      nextTicket' = nextTicket, posted' = posted, delivSeq' = delivSeq,
      fullRejects' = fullRejects, overwrittenSlots' = overwrittenSlots, droppedSlots' = droppedSlots,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  // [C:vsf_evtq_array.c:102-117] PRIO_EDA_HIGH (== PRIO_SCHED_MAX) vsf_evtq_post phase 1:
  // Blocked inside protect_sched AND protect_int, allowed during poll_dispatch!
  action highPostEnter(e: int, ev: int): bool = {
    val isFull = ((evtq.tail + 1) % CAP) == evtq.head
    all {
      EDAS.contains(e),
      canEnter(PRIO_EDA_HIGH, highPc),
      nextTicket <= MAX_POSTS,
      ctxStack' = ctxStack.append(curPrio),
      curPrio' = PRIO_EDA_HIGH,
      protStack' = protStack.append({ owner: PRIO_EDA_HIGH, savedMask: maskPrio }),
      maskPrio' = enterProtect(maskPrio),
      highPc' = "post_crit",
      highSnapTail' = evtq.tail,
      highSnapHead' = evtq.head,
      highSnapSize' = evtq.cur_size,
      highSnapFull' = isFull,
      highTargetEda' = e,
      highTargetEvt' = ev,
      witHighPreemptPoll' = (witHighPreemptPoll or lowPc == "poll_dispatch"),
      lifoCorrupted' = lifoCorrupted,
      evtq' = evtq, refQ' = refQ,
      lowPc' = lowPc, lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead,
      lowSnapSize' = lowSnapSize, lowSnapFull' = lowSnapFull,
      lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      nextTicket' = nextTicket, posted' = posted, delivered' = delivered, inFlight' = inFlight,
      delivSeq' = delivSeq, fullRejects' = fullRejects,
      overwrittenSlots' = overwrittenSlots, droppedSlots' = droppedSlots,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue,
    }
  }

  // [C:vsf_evtq_array.c:118-134] PRIO_EDA_HIGH vsf_evtq_post phase 2: commit & unprotect
  action highPostCommit = {
    val okPopCtx = ctxStack.length() > 0
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_HIGH
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val t = highSnapTail
    val tNext = (t + 1) % CAP
    val sl = { eda: highTargetEda, evt: highTargetEvt, ticket: nextTicket }
    val slotOccupied = evtq.ring.get(t).eda != NONE_EDA
    val tailClobbered = evtq.tail != t
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "post_crit",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx) or not(okPopProt)),
      highPc' = "idle",
      if (highSnapFull) all {
        evtq' = evtq,
        refQ' = refQ,
        nextTicket' = nextTicket,
        posted' = posted,
        fullRejects' = if (fullRejects < 2) fullRejects + 1 else fullRejects,
        overwrittenSlots' = overwrittenSlots,
        droppedSlots' = droppedSlots,
      } else all {
        evtq' = { ...evtq,
          ring: evtq.ring.set(t, sl),
          tail: tNext,
          cur_size: highSnapSize + 1,
        },
        refQ' = refQ.append(sl),
        nextTicket' = nextTicket + 1,
        posted' = posted + 1,
        fullRejects' = fullRejects,
        overwrittenSlots' = overwrittenSlots + (if (slotOccupied) 1 else 0),
        droppedSlots' = droppedSlots + (if (tailClobbered) 1 else 0),
      },
      lowPc' = lowPc, lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead,
      lowSnapSize' = lowSnapSize, lowSnapFull' = lowSnapFull,
      lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      highSnapTail' = highSnapTail, highSnapHead' = highSnapHead, highSnapSize' = highSnapSize,
      highSnapFull' = highSnapFull, highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      delivered' = delivered, inFlight' = inFlight, delivSeq' = delivSeq,
      witIsrPreemptEnqueue' = witIsrPreemptEnqueue, witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  // [C:vsf_evtq_array.c:102-134] PRIO_HW_ISR calling vsf_evtq_post:
  // Blocked when maskPrio == PRIO_INT_MAX (protect_int), preempts mid-enqueue under protect_sched!
  action isrPost(e: int, ev: int): bool = {
    val t = evtq.tail
    val tNext = (t + 1) % CAP
    val isFull = tNext == evtq.head
    val sl = { eda: e, evt: ev, ticket: nextTicket }
    val inCrit = (lowPc == "post_crit" or lowPc == "poll_post_crit" or highPc == "post_crit")
    all {
      EDAS.contains(e),
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      nextTicket <= MAX_POSTS,
      if (isFull) all {
        evtq' = evtq,
        refQ' = refQ,
        nextTicket' = nextTicket,
        posted' = posted,
        fullRejects' = if (fullRejects < 2) fullRejects + 1 else fullRejects,
      } else all {
        evtq' = { ...evtq,
          ring: evtq.ring.set(t, sl),
          tail: tNext,
          cur_size: evtq.cur_size + 1,
        },
        refQ' = refQ.append(sl),
        nextTicket' = nextTicket + 1,
        posted' = posted + 1,
        fullRejects' = fullRejects,
      },
      witIsrPreemptEnqueue' = (witIsrPreemptEnqueue or inCrit),
      curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
      lifoCorrupted' = lifoCorrupted,
      lowPc' = lowPc, lowSnapTail' = lowSnapTail, lowSnapHead' = lowSnapHead,
      lowSnapSize' = lowSnapSize, lowSnapFull' = lowSnapFull,
      lowTargetEda' = lowTargetEda, lowTargetEvt' = lowTargetEvt,
      highPc' = highPc, highSnapTail' = highSnapTail, highSnapHead' = highSnapHead,
      highSnapSize' = highSnapSize, highSnapFull' = highSnapFull,
      highTargetEda' = highTargetEda, highTargetEvt' = highTargetEvt,
      delivered' = delivered, inFlight' = inFlight, delivSeq' = delivSeq,
      overwrittenSlots' = overwrittenSlots, droppedSlots' = droppedSlots,
      witHighPreemptPoll' = witHighPreemptPoll,
    }
  }

  action step = any {
    lowPostEnter(0, 1), lowPostEnter(1, 2),
    lowPostCommit,
    lowPollPop,
    lowPollPostEnter(0, 1), lowPollPostEnter(1, 2),
    lowPollPostCommit,
    lowPollFinish,
    highPostEnter(0, 1), highPostEnter(1, 2),
    highPostCommit,
    isrPost(0, 1), isrPost(1, 2),
  }

  invariant invRingBounds = all {
    evtq.head >= 0, evtq.head < CAP,
    evtq.tail >= 0, evtq.tail < CAP,
    evtq.cur_size >= 0, evtq.cur_size <= evtq.max_size,
    ringLen(evtq.head, evtq.tail) == evtq.cur_size,
    (evtq.head == evtq.tail) == (evtq.cur_size == 0),
    refQ.length() == evtq.cur_size,
  }

  invariant invFifoOrder = all {
    0.to(evtq.cur_size - 1).forall(k => evtq.ring.get((evtq.head + k) % CAP) == refQ[k]),
    1.to(delivSeq.length() - 1).forall(k => delivSeq[k - 1] < delivSeq[k]),
  }

  invariant invNoOverwriteOrDrop = all {
    overwrittenSlots == 0,
    droppedSlots == 0,
    posted == evtq.cur_size + inFlight + delivered,
  }

  invariant invLifoProtect = all {
    not(lifoCorrupted),
    protStack.length() == 0 implies maskPrio == PRIO_IDLE,
    ctxStack.length() == 0 implies (curPrio == PRIO_IDLE and protStack.length() == 0 and maskPrio == PRIO_IDLE),
    0.to(protStack.length() - 2).forall(k =>
      protStack[k].owner <= protStack[k + 1].owner and protStack[k].savedMask <= protStack[k + 1].savedMask),
    0.to(ctxStack.length() - 2).forall(k => ctxStack[k] < ctxStack[k + 1]),
    ctxStack.length() > 0 implies ctxStack[ctxStack.length() - 1] < curPrio,
    protStack.length() > 0 implies protStack[protStack.length() - 1].owner <= curPrio,
  }

  invariant invAll = all {
    invRingBounds,
    invFifoOrder,
    invNoOverwriteOrDrop,
    invLifoProtect,
  }

  val witnessIsrPreemptEnqueue = witIsrPreemptEnqueue
  val witnessHighPreemptPoll = witHighPreemptPoll
}

// Positive: vsf_protect_int() (PRIO_INT_MAX) protects ring buffer against PRIO_EDA_HIGH and PRIO_HW_ISR
module vsf_evtq_array_prio {
  import vsf_evtq_array_prio_core(PROTECT_MODE = "int").*
}

// Negative mutant: using protect_sched instead of protect_int lets PRIO_HW_ISR preempt mid-enqueue -> VIOLATES invAll!
module vsf_evtq_array_mut_sched_only {
  import vsf_evtq_array_prio_core(PROTECT_MODE = "sched").*
}
