// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_eda_queue_prio", "main": "vsf_eda_queue_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (eda_queue priority lattice)", "smoke": true}, {"id": "vsf_eda_queue_prio_mut_sched_only", "main": "vsf_eda_queue_mut_sched_only", "expect": "violation", "invariants": ["invAll"], "source": "source/kernel/task/vsf_eda.c (eda_queue priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF EDA queue (source/kernel/__eda/vsf_eda_queue.c).
// Models vsf_eda_queue_send / vsf_eda_queue_recv (with eda_tx / eda_rx waiters) and ISR send/recv
// across PRIO_EDA_LOW, PRIO_EDA_HIGH, and PRIO_HW_ISR under vsf_protect_int() vs vsf_protect_sched():
//   - PROTECT_MODE="int" -> SAFE (PRIO_INT_MAX protects cur_value, readable_cnt, items, and wait transition)
//   - vsf_eda_queue_mut_sched_only (PROTECT_MODE="sched") -> VIOLATION (PRIO_HW_ISR preempts mid-enqueue/wait!)
module vsf_eda_queue_prio_core {
  import vsf_prio_lattice.* from "../common/vsf_prio_lattice"

  const PROTECT_MODE: str

  pure val MAX_CAP = 2
  pure val MAX_ITEMS = 4
  pure val NONE_EDA = -1
  pure val EDA_SET = Set(PRIO_EDA_LOW, PRIO_EDA_HIGH)

  type ProtFrame = {
    owner: int,
    savedMask: int,
  }

  var curPrio: int
  var maskPrio: int
  var ctxStack: List[int]
  var protStack: List[ProtFrame]
  var lifoCorrupted: bool

  var max_size: int
  var cur_value: int
  var readable_cnt: int
  var items: List[int]
  var refItems: List[int]

  var eda_tx: int
  var eda_rx: int
  var txWaiterState: int -> str
  var rxWaiterState: int -> str
  var pendingRxNotify: int
  var pendingTxNotify: int

  var lowPc: str
  var lowSnapCur: int
  var lowSnapReadable: int
  var lowSnapItems: List[int]
  var lowSnapEdaTx: int
  var lowSnapEdaRx: int

  var highPc: str
  var highSnapCur: int
  var highSnapReadable: int
  var highSnapItems: List[int]
  var highSnapEdaTx: int
  var highSnapEdaRx: int

  var nextItem: int
  var countCorrupted: bool
  var lostWakeup: bool
  var waiterOverwritten: bool

  var witIsrPreemptCrit: bool
  var witTxWaitAndWake: bool
  var witRxWaitAndWake: bool

  pure def enterQueueProtect(m: int): int =
    if (PROTECT_MODE == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  pure def popIntList(l: List[int]): List[int] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def popProtList(l: List[ProtFrame]): List[ProtFrame] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropHead(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  def canEnter(p: int, pc: str): bool =
    pc == "idle"
      and txWaiterState.get(p) == "idle"
      and rxWaiterState.get(p) == "idle"
      and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    ctxStack' = [],
    protStack' = [],
    lifoCorrupted' = false,
    max_size' = MAX_CAP,
    cur_value' = 0,
    readable_cnt' = 0,
    items' = [],
    refItems' = [],
    eda_tx' = NONE_EDA,
    eda_rx' = NONE_EDA,
    txWaiterState' = EDA_SET.mapBy(_ => "idle"),
    rxWaiterState' = EDA_SET.mapBy(_ => "idle"),
    pendingRxNotify' = 0,
    pendingTxNotify' = 0,
    lowPc' = "idle",
    lowSnapCur' = 0,
    lowSnapReadable' = 0,
    lowSnapItems' = [],
    lowSnapEdaTx' = NONE_EDA,
    lowSnapEdaRx' = NONE_EDA,
    highPc' = "idle",
    highSnapCur' = 0,
    highSnapReadable' = 0,
    highSnapItems' = [],
    highSnapEdaTx' = NONE_EDA,
    highSnapEdaRx' = NONE_EDA,
    nextItem' = 1,
    countCorrupted' = false,
    lostWakeup' = false,
    waiterOverwritten' = false,
    witIsrPreemptCrit' = false,
    witTxWaitAndWake' = false,
    witRxWaitAndWake' = false,
  }

  // [C:vsf_eda_queue.c:88-101,165-182] PRIO_EDA_LOW vsf_eda_queue_send phase 1: enter protect & inspect queue
  action lowSendEnter = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    nextItem <= MAX_ITEMS,
    ctxStack' = ctxStack.append(curPrio),
    curPrio' = PRIO_EDA_LOW,
    protStack' = protStack.append({ owner: PRIO_EDA_LOW, savedMask: maskPrio }),
    maskPrio' = enterQueueProtect(maskPrio),
    lowPc' = "send_crit",
    lowSnapCur' = cur_value,
    lowSnapReadable' = readable_cnt,
    lowSnapItems' = items,
    lowSnapEdaTx' = eda_tx,
    lowSnapEdaRx' = eda_rx,
    lifoCorrupted' = lifoCorrupted,
    max_size' = max_size, cur_value' = cur_value, readable_cnt' = readable_cnt,
    items' = items, refItems' = refItems, eda_tx' = eda_tx, eda_rx' = eda_rx,
    txWaiterState' = txWaiterState, rxWaiterState' = rxWaiterState,
    pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
    highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
    highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
    nextItem' = nextItem, countCorrupted' = countCorrupted,
    lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit,
    witTxWaitAndWake' = witTxWaitAndWake, witRxWaitAndWake' = witRxWaitAndWake,
  }

  // [C:vsf_eda_queue.c:89-98,171-180] PRIO_EDA_LOW vsf_eda_queue_send phase 2: enqueue + notify eda_rx OR pend eda_tx
  action lowSendCommit = {
    val okPopCtx = ctxStack.length() > 0
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_LOW
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val canEnqueue = lowSnapCur < max_size
    val canWaitTx = lowSnapEdaTx == NONE_EDA
    val raceDetected = (cur_value != lowSnapCur) or (readable_cnt != lowSnapReadable) or (items != lowSnapItems)
    val owTx = (not(canEnqueue) and canWaitTx and eda_tx != NONE_EDA)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "send_crit",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx) or not(okPopProt)),
      lowPc' = "idle",
      countCorrupted' = (countCorrupted or raceDetected),
      waiterOverwritten' = (waiterOverwritten or owTx),
      if (canEnqueue) all {
        cur_value' = lowSnapCur + 1,
        readable_cnt' = lowSnapReadable + 1,
        items' = lowSnapItems.append(nextItem),
        refItems' = refItems.append(nextItem),
        nextItem' = nextItem + 1,
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        if (eda_rx != NONE_EDA) all {
          eda_rx' = NONE_EDA,
          rxWaiterState' = rxWaiterState.set(eda_rx, "woken"),
          witRxWaitAndWake' = true,
        } else all {
          eda_rx' = eda_rx,
          rxWaiterState' = rxWaiterState,
          witRxWaitAndWake' = witRxWaitAndWake,
        },
        lostWakeup' = lostWakeup,
      } else if (canWaitTx) all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        nextItem' = nextItem,
        eda_tx' = PRIO_EDA_LOW,
        txWaiterState' = txWaiterState.set(PRIO_EDA_LOW, "waiting"),
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        witRxWaitAndWake' = witRxWaitAndWake,
        lostWakeup' = (lostWakeup or (cur_value < max_size and pendingTxNotify == 0)),
      } else all {
        // Non-blocking fallback when another eda_tx already waits
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        nextItem' = nextItem,
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        witRxWaitAndWake' = witRxWaitAndWake,
        lostWakeup' = lostWakeup,
      },
      max_size' = max_size,
      pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
      lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable, lowSnapItems' = lowSnapItems,
      lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
      highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
      highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
      witIsrPreemptCrit' = witIsrPreemptCrit, witTxWaitAndWake' = witTxWaitAndWake,
    }
  }

  // [C:vsf_eda_queue.c:55-71,223-249] PRIO_EDA_LOW vsf_eda_queue_recv phase 1: enter protect & inspect readable_cnt
  action lowRecvEnter = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    ctxStack' = ctxStack.append(curPrio),
    curPrio' = PRIO_EDA_LOW,
    protStack' = protStack.append({ owner: PRIO_EDA_LOW, savedMask: maskPrio }),
    maskPrio' = enterQueueProtect(maskPrio),
    lowPc' = "recv_crit",
    lowSnapCur' = cur_value,
    lowSnapReadable' = readable_cnt,
    lowSnapItems' = items,
    lowSnapEdaTx' = eda_tx,
    lowSnapEdaRx' = eda_rx,
    lifoCorrupted' = lifoCorrupted,
    max_size' = max_size, cur_value' = cur_value, readable_cnt' = readable_cnt,
    items' = items, refItems' = refItems, eda_tx' = eda_tx, eda_rx' = eda_rx,
    txWaiterState' = txWaiterState, rxWaiterState' = rxWaiterState,
    pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
    highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
    highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
    nextItem' = nextItem, countCorrupted' = countCorrupted,
    lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit,
    witTxWaitAndWake' = witTxWaitAndWake, witRxWaitAndWake' = witRxWaitAndWake,
  }

  // [C:vsf_eda_queue.c:60-68,229-248] PRIO_EDA_LOW vsf_eda_queue_recv phase 2: dequeue + notify eda_tx OR pend eda_rx
  action lowRecvCommit = {
    val okPopCtx = ctxStack.length() > 0
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_LOW
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val canDequeue = lowSnapReadable > 0
    val canWaitRx = lowSnapEdaRx == NONE_EDA
    val raceDetected = (cur_value != lowSnapCur) or (readable_cnt != lowSnapReadable) or (items != lowSnapItems)
    val owRx = (not(canDequeue) and canWaitRx and eda_rx != NONE_EDA)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "recv_crit",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx) or not(okPopProt)),
      lowPc' = "idle",
      countCorrupted' = (countCorrupted or raceDetected),
      waiterOverwritten' = (waiterOverwritten or owRx),
      if (canDequeue) all {
        cur_value' = lowSnapCur - 1,
        readable_cnt' = lowSnapReadable - 1,
        items' = if (lowSnapItems.length() > 0) dropHead(lowSnapItems) else [],
        refItems' = if (refItems.length() > 0) dropHead(refItems) else [],
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        if (eda_tx != NONE_EDA) all {
          eda_tx' = NONE_EDA,
          txWaiterState' = txWaiterState.set(eda_tx, "woken"),
          witTxWaitAndWake' = true,
        } else all {
          eda_tx' = eda_tx,
          txWaiterState' = txWaiterState,
          witTxWaitAndWake' = witTxWaitAndWake,
        },
        lostWakeup' = lostWakeup,
      } else if (canWaitRx) all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        eda_rx' = PRIO_EDA_LOW,
        rxWaiterState' = rxWaiterState.set(PRIO_EDA_LOW, "waiting"),
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        witTxWaitAndWake' = witTxWaitAndWake,
        lostWakeup' = (lostWakeup or (readable_cnt > 0 and pendingRxNotify == 0)),
      } else all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        witTxWaitAndWake' = witTxWaitAndWake,
        lostWakeup' = lostWakeup,
      },
      max_size' = max_size, nextItem' = nextItem,
      pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
      lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable, lowSnapItems' = lowSnapItems,
      lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
      highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
      highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
      witIsrPreemptCrit' = witIsrPreemptCrit, witRxWaitAndWake' = witRxWaitAndWake,
    }
  }

  // [C:vsf_eda_queue.c:88-101,165-182] PRIO_EDA_HIGH vsf_eda_queue_send phase 1 & 2
  action highSendEnter = all {
    canEnter(PRIO_EDA_HIGH, highPc),
    nextItem <= MAX_ITEMS,
    ctxStack' = ctxStack.append(curPrio),
    curPrio' = PRIO_EDA_HIGH,
    protStack' = protStack.append({ owner: PRIO_EDA_HIGH, savedMask: maskPrio }),
    maskPrio' = enterQueueProtect(maskPrio),
    highPc' = "send_crit",
    highSnapCur' = cur_value,
    highSnapReadable' = readable_cnt,
    highSnapItems' = items,
    highSnapEdaTx' = eda_tx,
    highSnapEdaRx' = eda_rx,
    lifoCorrupted' = lifoCorrupted,
    max_size' = max_size, cur_value' = cur_value, readable_cnt' = readable_cnt,
    items' = items, refItems' = refItems, eda_tx' = eda_tx, eda_rx' = eda_rx,
    txWaiterState' = txWaiterState, rxWaiterState' = rxWaiterState,
    pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
    lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
    lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
    nextItem' = nextItem, countCorrupted' = countCorrupted,
    lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit,
    witTxWaitAndWake' = witTxWaitAndWake, witRxWaitAndWake' = witRxWaitAndWake,
  }

  action highSendCommit = {
    val okPopCtx = ctxStack.length() > 0
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_HIGH
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val canEnqueue = highSnapCur < max_size
    val canWaitTx = highSnapEdaTx == NONE_EDA
    val raceDetected = (cur_value != highSnapCur) or (readable_cnt != highSnapReadable) or (items != highSnapItems)
    val owTx = (not(canEnqueue) and canWaitTx and eda_tx != NONE_EDA)
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "send_crit",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx) or not(okPopProt)),
      highPc' = "idle",
      countCorrupted' = (countCorrupted or raceDetected),
      waiterOverwritten' = (waiterOverwritten or owTx),
      if (canEnqueue) all {
        cur_value' = highSnapCur + 1,
        readable_cnt' = highSnapReadable + 1,
        items' = highSnapItems.append(nextItem),
        refItems' = refItems.append(nextItem),
        nextItem' = nextItem + 1,
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        if (eda_rx != NONE_EDA) all {
          eda_rx' = NONE_EDA,
          rxWaiterState' = rxWaiterState.set(eda_rx, "woken"),
          witRxWaitAndWake' = true,
        } else all {
          eda_rx' = eda_rx,
          rxWaiterState' = rxWaiterState,
          witRxWaitAndWake' = witRxWaitAndWake,
        },
        lostWakeup' = lostWakeup,
      } else if (canWaitTx) all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        nextItem' = nextItem,
        eda_tx' = PRIO_EDA_HIGH,
        txWaiterState' = txWaiterState.set(PRIO_EDA_HIGH, "waiting"),
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        witRxWaitAndWake' = witRxWaitAndWake,
        lostWakeup' = (lostWakeup or (cur_value < max_size and pendingTxNotify == 0)),
      } else all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        nextItem' = nextItem,
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        witRxWaitAndWake' = witRxWaitAndWake,
        lostWakeup' = lostWakeup,
      },
      max_size' = max_size,
      pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
      lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
      lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
      highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable, highSnapItems' = highSnapItems,
      highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
      witIsrPreemptCrit' = witIsrPreemptCrit, witTxWaitAndWake' = witTxWaitAndWake,
    }
  }

  // [C:vsf_eda_queue.c:55-71,223-249] PRIO_EDA_HIGH vsf_eda_queue_recv phase 1 & 2
  action highRecvEnter = all {
    canEnter(PRIO_EDA_HIGH, highPc),
    ctxStack' = ctxStack.append(curPrio),
    curPrio' = PRIO_EDA_HIGH,
    protStack' = protStack.append({ owner: PRIO_EDA_HIGH, savedMask: maskPrio }),
    maskPrio' = enterQueueProtect(maskPrio),
    highPc' = "recv_crit",
    highSnapCur' = cur_value,
    highSnapReadable' = readable_cnt,
    highSnapItems' = items,
    highSnapEdaTx' = eda_tx,
    highSnapEdaRx' = eda_rx,
    lifoCorrupted' = lifoCorrupted,
    max_size' = max_size, cur_value' = cur_value, readable_cnt' = readable_cnt,
    items' = items, refItems' = refItems, eda_tx' = eda_tx, eda_rx' = eda_rx,
    txWaiterState' = txWaiterState, rxWaiterState' = rxWaiterState,
    pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
    lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
    lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
    nextItem' = nextItem, countCorrupted' = countCorrupted,
    lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit,
    witTxWaitAndWake' = witTxWaitAndWake, witRxWaitAndWake' = witRxWaitAndWake,
  }

  action highRecvCommit = {
    val okPopCtx = ctxStack.length() > 0
    val okPopProt = protStack.length() > 0 and protStack[protStack.length() - 1].owner == PRIO_EDA_HIGH
    val prevPrio = if (okPopCtx) ctxStack[ctxStack.length() - 1] else PRIO_IDLE
    val prevMask = if (okPopProt) protStack[protStack.length() - 1].savedMask else PRIO_IDLE
    val canDequeue = highSnapReadable > 0
    val canWaitRx = highSnapEdaRx == NONE_EDA
    val raceDetected = (cur_value != highSnapCur) or (readable_cnt != highSnapReadable) or (items != highSnapItems)
    val owRx = (not(canDequeue) and canWaitRx and eda_rx != NONE_EDA)
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "recv_crit",
      ctxStack' = if (okPopCtx) popIntList(ctxStack) else [],
      curPrio' = prevPrio,
      protStack' = if (okPopProt) popProtList(protStack) else [],
      maskPrio' = prevMask,
      lifoCorrupted' = (lifoCorrupted or not(okPopCtx) or not(okPopProt)),
      highPc' = "idle",
      countCorrupted' = (countCorrupted or raceDetected),
      waiterOverwritten' = (waiterOverwritten or owRx),
      if (canDequeue) all {
        cur_value' = highSnapCur - 1,
        readable_cnt' = highSnapReadable - 1,
        items' = if (highSnapItems.length() > 0) dropHead(highSnapItems) else [],
        refItems' = if (refItems.length() > 0) dropHead(refItems) else [],
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        if (eda_tx != NONE_EDA) all {
          eda_tx' = NONE_EDA,
          txWaiterState' = txWaiterState.set(eda_tx, "woken"),
          witTxWaitAndWake' = true,
        } else all {
          eda_tx' = eda_tx,
          txWaiterState' = txWaiterState,
          witTxWaitAndWake' = witTxWaitAndWake,
        },
        lostWakeup' = lostWakeup,
      } else if (canWaitRx) all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        eda_rx' = PRIO_EDA_HIGH,
        rxWaiterState' = rxWaiterState.set(PRIO_EDA_HIGH, "waiting"),
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        witTxWaitAndWake' = witTxWaitAndWake,
        lostWakeup' = (lostWakeup or (readable_cnt > 0 and pendingRxNotify == 0)),
      } else all {
        cur_value' = cur_value,
        readable_cnt' = readable_cnt,
        items' = items,
        refItems' = refItems,
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        witTxWaitAndWake' = witTxWaitAndWake,
        lostWakeup' = lostWakeup,
      },
      max_size' = max_size, nextItem' = nextItem,
      pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
      lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
      lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
      highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable, highSnapItems' = highSnapItems,
      highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
      witIsrPreemptCrit' = witIsrPreemptCrit, witRxWaitAndWake' = witRxWaitAndWake,
    }
  }

  // [C:vsf_eda_queue.c:191-220,258-280] Woken waiter executes send_get_reason / recv_get_reason
  action retryTxWaiter(p: int): bool = all {
    EDA_SET.contains(p),
    txWaiterState.get(p) == "woken",
    canPreempt(p, curPrio, maskPrio),
    if (cur_value < max_size) all {
      cur_value' = cur_value + 1,
      readable_cnt' = readable_cnt + 1,
      items' = items.append(nextItem),
      refItems' = refItems.append(nextItem),
      nextItem' = nextItem + 1,
      eda_tx' = eda_tx,
      txWaiterState' = txWaiterState.set(p, "idle"),
      if (eda_rx != NONE_EDA) all {
        eda_rx' = NONE_EDA,
        rxWaiterState' = rxWaiterState.set(eda_rx, "woken"),
        witRxWaitAndWake' = true,
      } else all {
        eda_rx' = eda_rx,
        rxWaiterState' = rxWaiterState,
        witRxWaitAndWake' = witRxWaitAndWake,
      },
    } else if (eda_tx == NONE_EDA) all {
      // Re-wait if slot was consumed before woken waiter ran
      cur_value' = cur_value, readable_cnt' = readable_cnt, items' = items, refItems' = refItems,
      nextItem' = nextItem,
      eda_tx' = p,
      txWaiterState' = txWaiterState.set(p, "waiting"),
      eda_rx' = eda_rx, rxWaiterState' = rxWaiterState,
      witRxWaitAndWake' = witRxWaitAndWake,
    } else all {
      cur_value' = cur_value, readable_cnt' = readable_cnt, items' = items, refItems' = refItems,
      nextItem' = nextItem,
      eda_tx' = eda_tx,
      txWaiterState' = txWaiterState.set(p, "idle"),
      eda_rx' = eda_rx, rxWaiterState' = rxWaiterState,
      witRxWaitAndWake' = witRxWaitAndWake,
    },
    curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
    lifoCorrupted' = lifoCorrupted, max_size' = max_size,
    pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
    lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
    lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
    highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
    highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
    countCorrupted' = countCorrupted, lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit, witTxWaitAndWake' = witTxWaitAndWake,
  }

  action retryRxWaiter(p: int): bool = all {
    EDA_SET.contains(p),
    rxWaiterState.get(p) == "woken",
    canPreempt(p, curPrio, maskPrio),
    if (readable_cnt > 0) all {
      cur_value' = cur_value - 1,
      readable_cnt' = readable_cnt - 1,
      items' = if (items.length() > 0) dropHead(items) else [],
      refItems' = if (refItems.length() > 0) dropHead(refItems) else [],
      eda_rx' = eda_rx,
      rxWaiterState' = rxWaiterState.set(p, "idle"),
      if (eda_tx != NONE_EDA) all {
        eda_tx' = NONE_EDA,
        txWaiterState' = txWaiterState.set(eda_tx, "woken"),
        witTxWaitAndWake' = true,
      } else all {
        eda_tx' = eda_tx,
        txWaiterState' = txWaiterState,
        witTxWaitAndWake' = witTxWaitAndWake,
      },
    } else if (eda_rx == NONE_EDA) all {
      // [C:vsf_eda_queue.c:273-275] VSF_SYNC_PENDING re-wait when another task drained item first
      cur_value' = cur_value, readable_cnt' = readable_cnt, items' = items, refItems' = refItems,
      eda_rx' = p,
      rxWaiterState' = rxWaiterState.set(p, "waiting"),
      eda_tx' = eda_tx, txWaiterState' = txWaiterState,
      witTxWaitAndWake' = witTxWaitAndWake,
    } else all {
      cur_value' = cur_value, readable_cnt' = readable_cnt, items' = items, refItems' = refItems,
      eda_rx' = eda_rx,
      rxWaiterState' = rxWaiterState.set(p, "idle"),
      eda_tx' = eda_tx, txWaiterState' = txWaiterState,
      witTxWaitAndWake' = witTxWaitAndWake,
    },
    curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
    lifoCorrupted' = lifoCorrupted, max_size' = max_size, nextItem' = nextItem,
    pendingRxNotify' = pendingRxNotify, pendingTxNotify' = pendingTxNotify,
    lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
    lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
    highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
    highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
    countCorrupted' = countCorrupted, lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit, witRxWaitAndWake' = witRxWaitAndWake,
  }

  // [C:vsf_eda_queue.c:317-326] PRIO_HW_ISR vsf_eda_queue_send_isr:
  // Enqueues with readable=false and posts VSF_KERNEL_EVT_QUEUE_SEND_NOTIFY to kernel task.
  // Blocked when maskPrio == PRIO_INT_MAX (protect_int), preempts mid-enqueue/wait under protect_sched!
  action isrSend = {
    val inAnyCrit = (lowPc != "idle" or highPc != "idle")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      cur_value < max_size,
      nextItem <= MAX_ITEMS,
      cur_value' = cur_value + 1,
      items' = items.append(nextItem),
      refItems' = refItems.append(nextItem),
      nextItem' = nextItem + 1,
      pendingRxNotify' = pendingRxNotify + 1,
      witIsrPreemptCrit' = (witIsrPreemptCrit or inAnyCrit),
      curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
      lifoCorrupted' = lifoCorrupted, max_size' = max_size, readable_cnt' = readable_cnt,
      eda_tx' = eda_tx, eda_rx' = eda_rx,
      txWaiterState' = txWaiterState, rxWaiterState' = rxWaiterState,
      pendingTxNotify' = pendingTxNotify,
      lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
      lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
      highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
      highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
      countCorrupted' = countCorrupted, lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
      witTxWaitAndWake' = witTxWaitAndWake, witRxWaitAndWake' = witRxWaitAndWake,
    }
  }

  // [C:vsf_eda_queue.c:329-337] PRIO_HW_ISR vsf_eda_queue_recv_isr:
  // Dequeues readable item and posts VSF_KERNEL_EVT_QUEUE_RECV_NOTIFY to kernel task.
  action isrRecv = {
    val inAnyCrit = (lowPc != "idle" or highPc != "idle")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      readable_cnt > 0,
      pendingTxNotify < 3,
      cur_value' = cur_value - 1,
      readable_cnt' = readable_cnt - 1,
      items' = if (items.length() > 0) dropHead(items) else [],
      refItems' = if (refItems.length() > 0) dropHead(refItems) else [],
      pendingTxNotify' = pendingTxNotify + 1,
      witIsrPreemptCrit' = (witIsrPreemptCrit or inAnyCrit),
      curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
      lifoCorrupted' = lifoCorrupted, max_size' = max_size,
      eda_tx' = eda_tx, eda_rx' = eda_rx,
      txWaiterState' = txWaiterState, rxWaiterState' = rxWaiterState,
      pendingRxNotify' = pendingRxNotify, nextItem' = nextItem,
      lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
      lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
      highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
      highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
      countCorrupted' = countCorrupted, lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
      witTxWaitAndWake' = witTxWaitAndWake, witRxWaitAndWake' = witRxWaitAndWake,
    }
  }

  // [C:vsf_eda_queue.c:306-314] Kernel task handles VSF_KERNEL_EVT_QUEUE_SEND_NOTIFY:
  // Publishes readable_cnt++ under __vsf_eda_queue_protect() and wakes eda_rx under protect_sched()
  action kernelNotifyRx = all {
    curPrio == PRIO_IDLE,
    pendingRxNotify > 0,
    pendingRxNotify' = pendingRxNotify - 1,
    readable_cnt' = readable_cnt + 1,
    if (eda_rx != NONE_EDA) all {
      eda_rx' = NONE_EDA,
      rxWaiterState' = rxWaiterState.set(eda_rx, "woken"),
      witRxWaitAndWake' = true,
    } else all {
      eda_rx' = eda_rx,
      rxWaiterState' = rxWaiterState,
      witRxWaitAndWake' = witRxWaitAndWake,
    },
    curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
    lifoCorrupted' = lifoCorrupted, max_size' = max_size, cur_value' = cur_value,
    items' = items, refItems' = refItems, eda_tx' = eda_tx, txWaiterState' = txWaiterState,
    pendingTxNotify' = pendingTxNotify, nextItem' = nextItem,
    lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
    lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
    highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
    highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
    countCorrupted' = countCorrupted, lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit, witTxWaitAndWake' = witTxWaitAndWake,
  }

  // [C:vsf_eda_queue.c:306-314] Kernel task handles VSF_KERNEL_EVT_QUEUE_RECV_NOTIFY: wakes eda_tx
  action kernelNotifyTx = all {
    curPrio == PRIO_IDLE,
    pendingTxNotify > 0,
    pendingTxNotify' = pendingTxNotify - 1,
    if (eda_tx != NONE_EDA) all {
      eda_tx' = NONE_EDA,
      txWaiterState' = txWaiterState.set(eda_tx, "woken"),
      witTxWaitAndWake' = true,
    } else all {
      eda_tx' = eda_tx,
      txWaiterState' = txWaiterState,
      witTxWaitAndWake' = witTxWaitAndWake,
    },
    curPrio' = curPrio, maskPrio' = maskPrio, ctxStack' = ctxStack, protStack' = protStack,
    lifoCorrupted' = lifoCorrupted, max_size' = max_size,
    cur_value' = cur_value, readable_cnt' = readable_cnt,
    items' = items, refItems' = refItems, eda_rx' = eda_rx, rxWaiterState' = rxWaiterState,
    pendingRxNotify' = pendingRxNotify, nextItem' = nextItem,
    lowPc' = lowPc, lowSnapCur' = lowSnapCur, lowSnapReadable' = lowSnapReadable,
    lowSnapItems' = lowSnapItems, lowSnapEdaTx' = lowSnapEdaTx, lowSnapEdaRx' = lowSnapEdaRx,
    highPc' = highPc, highSnapCur' = highSnapCur, highSnapReadable' = highSnapReadable,
    highSnapItems' = highSnapItems, highSnapEdaTx' = highSnapEdaTx, highSnapEdaRx' = highSnapEdaRx,
    countCorrupted' = countCorrupted, lostWakeup' = lostWakeup, waiterOverwritten' = waiterOverwritten,
    witIsrPreemptCrit' = witIsrPreemptCrit, witRxWaitAndWake' = witRxWaitAndWake,
  }

  action step = any {
    lowSendEnter,
    lowSendCommit,
    lowRecvEnter,
    lowRecvCommit,
    highSendEnter,
    highSendCommit,
    highRecvEnter,
    highRecvCommit,
    retryTxWaiter(PRIO_EDA_LOW), retryTxWaiter(PRIO_EDA_HIGH),
    retryRxWaiter(PRIO_EDA_LOW), retryRxWaiter(PRIO_EDA_HIGH),
    isrSend,
    isrRecv,
    kernelNotifyRx,
    kernelNotifyTx,
  }

  invariant invBoundedCount = all {
    not(countCorrupted),
    0 <= cur_value, cur_value <= max_size,
    0 <= readable_cnt, readable_cnt <= cur_value,
    cur_value == items.length(),
    cur_value == refItems.length(),
    cur_value == readable_cnt + pendingRxNotify,
    0.to(cur_value - 1).forall(k => items[k] == refItems[k]),
  }

  invariant invNoLostWakeup = all {
    not(lostWakeup),
    eda_tx != NONE_EDA implies
      (cur_value == max_size or pendingTxNotify > 0 or lowPc == "recv_crit" or highPc == "recv_crit"),
    eda_rx != NONE_EDA implies
      (readable_cnt == 0 or pendingRxNotify > 0 or lowPc == "send_crit" or highPc == "send_crit"),
    EDA_SET.forall(e => (txWaiterState.get(e) == "waiting") == (eda_tx == e)),
    EDA_SET.forall(e => (rxWaiterState.get(e) == "waiting") == (eda_rx == e)),
    EDA_SET.forall(e => not(txWaiterState.get(e) == "waiting" and rxWaiterState.get(e) == "waiting")),
  }

  invariant invNoWaiterOverwrite = all {
    not(waiterOverwritten),
    eda_tx == NONE_EDA or EDA_SET.contains(eda_tx),
    eda_rx == NONE_EDA or EDA_SET.contains(eda_rx),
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
    invBoundedCount,
    invNoLostWakeup,
    invNoWaiterOverwrite,
    invLifoProtect,
  }

  val witnessIsrPreemptCrit = witIsrPreemptCrit
  val witnessTxWaitAndWake = witTxWaitAndWake
  val witnessRxWaitAndWake = witRxWaitAndWake
}

// Positive: vsf_protect_int() (PRIO_INT_MAX) protects queue count, items, and waiter state against PRIO_HW_ISR
module vsf_eda_queue_prio {
  import vsf_eda_queue_prio_core(PROTECT_MODE = "int").*
}

// Negative mutant: protect_sched instead of protect_int lets PRIO_HW_ISR preempt mid-enqueue/wait -> VIOLATES invAll!
module vsf_eda_queue_mut_sched_only {
  import vsf_eda_queue_prio_core(PROTECT_MODE = "sched").*
}
