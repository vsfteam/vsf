// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_pool_heap_prio", "main": "vsf_pool_heap_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/service/pool/vsf_pool.c (priority lattice)", "smoke": true}, {"id": "vsf_pool_heap_prio_sched_no_isr", "main": "vsf_pool_heap_prio_sched_no_isr", "expect": "pass", "invariants": ["invAll"], "source": "source/service/pool/vsf_pool.c (priority lattice)", "smoke": true}, {"id": "vsf_pool_heap_prio_mut_sched_vs_isr_free", "main": "vsf_pool_heap_mut_sched_vs_isr_free", "expect": "violation", "invariants": ["invAll"], "source": "source/service/pool/vsf_pool.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF pool & heap (vsf_pool.c / vsf_heap.c).
// Models free-list alloc/free shared across PRIO_EDA_LOW, PRIO_EDA_HIGH, and PRIO_HW_ISR
// (e.g., ISR freeing a pbuf/URB while EDA allocates, plus pool-feeds-on-heap nested LIFO protect stack):
//   - PROTECT_MODE="int" + ALLOW_HW_ISR=true -> SAFE (PRIO_INT_MAX blocks HW ISR)
//   - PROTECT_MODE="sched" + ALLOW_HW_ISR=false -> SAFE (PRIO_SCHED_MAX blocks EDA_HIGH; matches ISR disabled)
//   - vsf_pool_heap_mut_sched_vs_isr_free (PROTECT_MODE="sched", ALLOW_HW_ISR=true) -> VIOLATES invAll!
module vsf_pool_heap_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const PROTECT_MODE: str
  const ALLOW_HW_ISR: bool
  const ALLOW_ISR_ALLOC: bool

  pure val TOTAL = 4
  pure val ALL_BLOCKS = 0.to(TOTAL - 1)
  pure val INIT_POOL_BLOCKS = [0, 1]
  pure val INIT_HEAP_BLOCKS = [2, 3]

  var curPrio: int
  var maskPrio: int
  var protectStack: List[int]
  var protectStackUnderflow: bool

  var lowPc: str
  var lowSnapHead: int
  var lowSnapTail: List[int]
  var lowSnapFreeCnt: int
  var lowSnapUsedCnt: int

  var highPc: str
  var highSavedPrio: int
  var highSnapHead: int
  var highSnapTail: List[int]
  var highSnapFreeCnt: int
  var highSnapUsedCnt: int

  // Pool and heap free-list + block ownership state
  var poolFreeList: List[int]
  var heapFreeList: List[int]
  var poolFreeCnt: int
  var heapFreeCnt: int
  var poolUsedCnt: int
  var heapUsedCnt: int
  var poolItems: Set[int]
  var allocated: Set[int]
  // owner[b]: "free" | "low" | "high" | "isr"
  var owner: int -> str

  var doubleFree: bool
  var duplicateAlloc: bool
  var critCorrupted: bool
  var witIsrPreemptedAlloc: bool
  var witFeedOnHeapNested: bool
  var witHighPreemptedLow: bool

  pure def enterProtect(m: int): int =
    if (PROTECT_MODE == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  def canEnter(p: int, pc: str): bool =
    pc == "idle" and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  pure def listToSet(xs: List[int]): Set[int] =
    range(0, TOTAL).foldl(Set(), (acc, i) =>
      if (i < xs.length()) acc.union(Set(xs[i])) else acc
    )

  pure def popHead(xs: List[int]): List[int] =
    range(1, TOTAL).foldl([], (acc, i) =>
      if (i < xs.length()) acc.append(xs[i]) else acc
    )

  pure def pushHead(xs: List[int], x: int): List[int] =
    [x].concat(xs)

  pure def stackPop(stk: List[int]): List[int] =
    if (stk.length() == 0) []
    else range(0, stk.length() - 1).foldl([], (acc, i) => acc.append(stk[i]))

  pure def stackTop(stk: List[int]): int =
    if (stk.length() == 0) PRIO_IDLE else stk[stk.length() - 1]

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    protectStack' = [],
    protectStackUnderflow' = false,
    lowPc' = "idle",
    lowSnapHead' = -1,
    lowSnapTail' = [],
    lowSnapFreeCnt' = 0,
    lowSnapUsedCnt' = 0,
    highPc' = "idle",
    highSavedPrio' = PRIO_IDLE,
    highSnapHead' = -1,
    highSnapTail' = [],
    highSnapFreeCnt' = 0,
    highSnapUsedCnt' = 0,
    poolFreeList' = INIT_POOL_BLOCKS,
    heapFreeList' = INIT_HEAP_BLOCKS,
    poolFreeCnt' = INIT_POOL_BLOCKS.length(),
    heapFreeCnt' = INIT_HEAP_BLOCKS.length(),
    poolUsedCnt' = 0,
    heapUsedCnt' = 0,
    poolItems' = Set(0, 1),
    allocated' = Set(),
    owner' = ALL_BLOCKS.mapBy(_ => "free"),
    doubleFree' = false,
    duplicateAlloc' = false,
    critCorrupted' = false,
    witIsrPreemptedAlloc' = false,
    witFeedOnHeapNested' = false,
    witHighPreemptedLow' = false,
  }

  // [C:vsf_pool.c:246-258] PRIO_EDA_LOW vsf_pool_alloc phase 1:
  // Acquire VSF_POOL_LOCK() (push mask onto protectStack) and inspect pool free_list.
  action lowAllocPoolEnter = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    (poolFreeList.length() > 0 or heapFreeList.length() > 0),
    curPrio' = PRIO_EDA_LOW,
    protectStack' = protectStack.append(maskPrio),
    maskPrio' = enterProtect(maskPrio),
    if (poolFreeList.length() > 0) all {
      lowPc' = "alloc_pool_crit",
      lowSnapHead' = poolFreeList[0],
      lowSnapTail' = popHead(poolFreeList),
      lowSnapFreeCnt' = poolFreeCnt,
      lowSnapUsedCnt' = poolUsedCnt,
    } else all {
      lowPc' = "alloc_pool_need_heap",
      lowSnapHead' = -1,
      lowSnapTail' = [],
      lowSnapFreeCnt' = poolFreeCnt,
      lowSnapUsedCnt' = poolUsedCnt,
    },
    protectStackUnderflow' = protectStackUnderflow,
    highPc' = highPc, highSavedPrio' = highSavedPrio,
    highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
    highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated, owner' = owner,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witFeedOnHeapNested' = witFeedOnHeapNested,
    witHighPreemptedLow' = witHighPreemptedLow,
  }

  // [C:vsf_pool.c:249-281] PRIO_EDA_LOW vsf_pool_alloc phase 2 (fast path from pool free_list):
  // Commit pop from free_list, decrement free_cnt, increment used_cnt, and VSF_POOL_UNLOCK() LIFO.
  action lowAllocPoolCommit = {
    val blk = lowSnapHead
    val dup = allocated.contains(blk)
    val raced = (poolFreeList.length() == 0) or (poolFreeList[0] != blk) or (poolFreeCnt != lowSnapFreeCnt)
    val nextStack = stackPop(protectStack)
    val poppedMask = stackTop(protectStack)
    val under = (protectStack.length() == 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "alloc_pool_crit",
      curPrio' = PRIO_IDLE,
      maskPrio' = poppedMask,
      protectStack' = nextStack,
      protectStackUnderflow' = (protectStackUnderflow or under),
      lowPc' = "idle",
      lowSnapHead' = -1,
      lowSnapTail' = [],
      lowSnapFreeCnt' = 0,
      lowSnapUsedCnt' = 0,
      poolFreeList' = lowSnapTail,
      poolFreeCnt' = lowSnapFreeCnt - 1,
      poolUsedCnt' = lowSnapUsedCnt + 1,
      allocated' = allocated.union(Set(blk)),
      owner' = owner.set(blk, "low"),
      duplicateAlloc' = (duplicateAlloc or dup),
      critCorrupted' = (critCorrupted or raced),
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      heapFreeList' = heapFreeList, heapFreeCnt' = heapFreeCnt,
      heapUsedCnt' = heapUsedCnt, poolItems' = poolItems, doubleFree' = doubleFree,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // [C:vsf_pool.c:263 -> vsf_heap.c:482] PRIO_EDA_LOW feed-on-heap phase 1:
  // Inside VSF_POOL_LOCK(), enter nested __vsf_heap_protect() (protectStack depth 2!).
  action lowAllocPoolFeedEnter = all {
    canCont(PRIO_EDA_LOW, lowPc),
    lowPc == "alloc_pool_need_heap",
    heapFreeList.length() > 0,
    curPrio' = PRIO_EDA_LOW,
    protectStack' = protectStack.append(maskPrio),
    maskPrio' = enterProtect(maskPrio),
    lowPc' = "alloc_heap_crit",
    lowSnapHead' = heapFreeList[0],
    lowSnapTail' = popHead(heapFreeList),
    lowSnapFreeCnt' = heapFreeCnt,
    lowSnapUsedCnt' = heapUsedCnt,
    witFeedOnHeapNested' = true,
    protectStackUnderflow' = protectStackUnderflow,
    highPc' = highPc, highSavedPrio' = highSavedPrio,
    highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
    highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated, owner' = owner,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witHighPreemptedLow' = witHighPreemptedLow,
  }

  // [C:vsf_heap.c:485-498 -> vsf_pool.c:274] PRIO_EDA_LOW feed-on-heap phase 2:
  // Commit heap alloc and exit inner __vsf_heap_unprotect() (LIFO), staying inside VSF_POOL_LOCK().
  action lowAllocPoolFeedCommit = {
    val blk = lowSnapHead
    val dup = allocated.contains(blk)
    val raced = (heapFreeList.length() == 0) or (heapFreeList[0] != blk) or (heapFreeCnt != lowSnapFreeCnt)
    val nextStack = stackPop(protectStack)
    val poppedMask = stackTop(protectStack)
    val under = (protectStack.length() == 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "alloc_heap_crit",
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = poppedMask,
      protectStack' = nextStack,
      protectStackUnderflow' = (protectStackUnderflow or under),
      lowPc' = "alloc_pool_feed_done",
      lowSnapHead' = -1,
      lowSnapTail' = [],
      lowSnapFreeCnt' = 0,
      lowSnapUsedCnt' = 0,
      heapFreeList' = lowSnapTail,
      heapFreeCnt' = lowSnapFreeCnt - 1,
      poolUsedCnt' = poolUsedCnt + 1,
      poolItems' = poolItems.union(Set(blk)),
      allocated' = allocated.union(Set(blk)),
      owner' = owner.set(blk, "low"),
      duplicateAlloc' = (duplicateAlloc or dup),
      critCorrupted' = (critCorrupted or raced),
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      poolFreeList' = poolFreeList, poolFreeCnt' = poolFreeCnt, heapUsedCnt' = heapUsedCnt,
      doubleFree' = doubleFree,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // [C:vsf_pool.c:281] PRIO_EDA_LOW feed-on-heap phase 3: exit outer VSF_POOL_UNLOCK() (LIFO).
  action lowAllocPoolFeedExit = {
    val nextStack = stackPop(protectStack)
    val poppedMask = stackTop(protectStack)
    val under = (protectStack.length() == 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "alloc_pool_feed_done",
      curPrio' = PRIO_IDLE,
      maskPrio' = poppedMask,
      protectStack' = nextStack,
      protectStackUnderflow' = (protectStackUnderflow or under),
      lowPc' = "idle",
      lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
      lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
      poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
      poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
      poolItems' = poolItems, allocated' = allocated, owner' = owner,
      doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // Direct vsf_heap_malloc from heap free-list (non-pool)
  action lowAllocHeapDirectEnter = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    heapFreeList.length() > 0,
    curPrio' = PRIO_EDA_LOW,
    protectStack' = protectStack.append(maskPrio),
    maskPrio' = enterProtect(maskPrio),
    lowPc' = "alloc_heap_direct_crit",
    lowSnapHead' = heapFreeList[0],
    lowSnapTail' = popHead(heapFreeList),
    lowSnapFreeCnt' = heapFreeCnt,
    lowSnapUsedCnt' = heapUsedCnt,
    protectStackUnderflow' = protectStackUnderflow,
    highPc' = highPc, highSavedPrio' = highSavedPrio,
    highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
    highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated, owner' = owner,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witFeedOnHeapNested' = witFeedOnHeapNested,
    witHighPreemptedLow' = witHighPreemptedLow,
  }

  action lowAllocHeapDirectCommit = {
    val blk = lowSnapHead
    val dup = allocated.contains(blk)
    val raced = (heapFreeList.length() == 0) or (heapFreeList[0] != blk) or (heapFreeCnt != lowSnapFreeCnt)
    val nextStack = stackPop(protectStack)
    val poppedMask = stackTop(protectStack)
    val under = (protectStack.length() == 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "alloc_heap_direct_crit",
      curPrio' = PRIO_IDLE,
      maskPrio' = poppedMask,
      protectStack' = nextStack,
      protectStackUnderflow' = (protectStackUnderflow or under),
      lowPc' = "idle",
      lowSnapHead' = -1,
      lowSnapTail' = [],
      lowSnapFreeCnt' = 0,
      lowSnapUsedCnt' = 0,
      heapFreeList' = lowSnapTail,
      heapFreeCnt' = lowSnapFreeCnt - 1,
      heapUsedCnt' = lowSnapUsedCnt + 1,
      allocated' = allocated.union(Set(blk)),
      owner' = owner.set(blk, "low"),
      duplicateAlloc' = (duplicateAlloc or dup),
      critCorrupted' = (critCorrupted or raced),
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      poolFreeList' = poolFreeList, poolFreeCnt' = poolFreeCnt,
      poolUsedCnt' = poolUsedCnt, poolItems' = poolItems, doubleFree' = doubleFree,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // Unprotected EDA_LOW work phase outside critical section:
  // Demonstrates PRIO_EDA_HIGH CAN preempt PRIO_EDA_LOW outside protect,
  // while remaining blocked inside protect_sched and protect_int.
  action lowWorkEnter = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    curPrio' = PRIO_EDA_LOW,
    lowPc' = "work_unprot",
    maskPrio' = maskPrio, protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
    lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
    lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
    highPc' = highPc, highSavedPrio' = highSavedPrio,
    highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
    highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated, owner' = owner,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witFeedOnHeapNested' = witFeedOnHeapNested,
    witHighPreemptedLow' = witHighPreemptedLow,
  }

  action lowWorkExit = all {
    canCont(PRIO_EDA_LOW, lowPc),
    lowPc == "work_unprot",
    curPrio' = PRIO_IDLE,
    lowPc' = "idle",
    maskPrio' = maskPrio, protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
    lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
    lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
    highPc' = highPc, highSavedPrio' = highSavedPrio,
    highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
    highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated, owner' = owner,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witFeedOnHeapNested' = witFeedOnHeapNested,
    witHighPreemptedLow' = witHighPreemptedLow,
  }

  // PRIO_EDA_LOW frees its own allocated block (pool or heap) under protect
  action lowFreeOwned(b: int): bool = {
    val isPool = poolItems.contains(b)
    val isDub = not(allocated.contains(b))
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      owner.get(b) == "low",
      if (isPool) all {
        poolFreeList' = pushHead(poolFreeList, b),
        poolFreeCnt' = poolFreeCnt + 1,
        poolUsedCnt' = poolUsedCnt - 1,
        heapFreeList' = heapFreeList,
        heapFreeCnt' = heapFreeCnt,
        heapUsedCnt' = heapUsedCnt,
      } else all {
        heapFreeList' = pushHead(heapFreeList, b),
        heapFreeCnt' = heapFreeCnt + 1,
        heapUsedCnt' = heapUsedCnt - 1,
        poolFreeList' = poolFreeList,
        poolFreeCnt' = poolFreeCnt,
        poolUsedCnt' = poolUsedCnt,
      },
      allocated' = allocated.exclude(Set(b)),
      owner' = owner.set(b, "free"),
      doubleFree' = (doubleFree or isDub),
      curPrio' = curPrio, maskPrio' = maskPrio,
      protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
      lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
      lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      poolItems' = poolItems, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // Hand off an allocated block (e.g. pbuf/URB) from EDA to HW ISR for asynchronous completion/free
  action submitBlockToIsr(b: int): bool = all {
    (owner.get(b) == "low" or owner.get(b) == "high"),
    curPrio == PRIO_IDLE,
    owner' = owner.set(b, "isr"),
    curPrio' = curPrio, maskPrio' = maskPrio,
    protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
    lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
    lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
    highPc' = highPc, highSavedPrio' = highSavedPrio,
    highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
    highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witFeedOnHeapNested' = witFeedOnHeapNested,
    witHighPreemptedLow' = witHighPreemptedLow,
  }

  // [C:vsf_pool.c:246-258] PRIO_EDA_HIGH alloc phase 1 (blocked inside protect_sched and protect_int)
  action highAllocPoolEnter = all {
    canEnter(PRIO_EDA_HIGH, highPc),
    poolFreeList.length() > 0,
    highSavedPrio' = curPrio,
    curPrio' = PRIO_EDA_HIGH,
    protectStack' = protectStack.append(maskPrio),
    maskPrio' = enterProtect(maskPrio),
    highPc' = "alloc_pool_crit",
    highSnapHead' = poolFreeList[0],
    highSnapTail' = popHead(poolFreeList),
    highSnapFreeCnt' = poolFreeCnt,
    highSnapUsedCnt' = poolUsedCnt,
    witHighPreemptedLow' = (witHighPreemptedLow or (lowPc != "idle")),
    protectStackUnderflow' = protectStackUnderflow,
    lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
    lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
    poolFreeList' = poolFreeList, heapFreeList' = heapFreeList,
    poolFreeCnt' = poolFreeCnt, heapFreeCnt' = heapFreeCnt,
    poolUsedCnt' = poolUsedCnt, heapUsedCnt' = heapUsedCnt,
    poolItems' = poolItems, allocated' = allocated, owner' = owner,
    doubleFree' = doubleFree, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
    witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
    witFeedOnHeapNested' = witFeedOnHeapNested,
  }

  // [C:vsf_pool.c:249-281] PRIO_EDA_HIGH alloc phase 2
  action highAllocPoolCommit = {
    val blk = highSnapHead
    val dup = allocated.contains(blk)
    val raced = (poolFreeList.length() == 0) or (poolFreeList[0] != blk) or (poolFreeCnt != highSnapFreeCnt)
    val nextStack = stackPop(protectStack)
    val poppedMask = stackTop(protectStack)
    val under = (protectStack.length() == 0)
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "alloc_pool_crit",
      curPrio' = highSavedPrio,
      maskPrio' = poppedMask,
      protectStack' = nextStack,
      protectStackUnderflow' = (protectStackUnderflow or under),
      highPc' = "idle",
      highSavedPrio' = PRIO_IDLE,
      highSnapHead' = -1,
      highSnapTail' = [],
      highSnapFreeCnt' = 0,
      highSnapUsedCnt' = 0,
      poolFreeList' = highSnapTail,
      poolFreeCnt' = highSnapFreeCnt - 1,
      poolUsedCnt' = highSnapUsedCnt + 1,
      allocated' = allocated.union(Set(blk)),
      owner' = owner.set(blk, "high"),
      duplicateAlloc' = (duplicateAlloc or dup),
      critCorrupted' = (critCorrupted or raced),
      lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
      lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
      heapFreeList' = heapFreeList, heapFreeCnt' = heapFreeCnt,
      heapUsedCnt' = heapUsedCnt, poolItems' = poolItems, doubleFree' = doubleFree,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // PRIO_EDA_HIGH frees its own allocated block under protect
  action highFreeOwned(b: int): bool = {
    val isPool = poolItems.contains(b)
    val isDub = not(allocated.contains(b))
    all {
      canEnter(PRIO_EDA_HIGH, highPc),
      owner.get(b) == "high",
      if (isPool) all {
        poolFreeList' = pushHead(poolFreeList, b),
        poolFreeCnt' = poolFreeCnt + 1,
        poolUsedCnt' = poolUsedCnt - 1,
        heapFreeList' = heapFreeList,
        heapFreeCnt' = heapFreeCnt,
        heapUsedCnt' = heapUsedCnt,
      } else all {
        heapFreeList' = pushHead(heapFreeList, b),
        heapFreeCnt' = heapFreeCnt + 1,
        heapUsedCnt' = heapUsedCnt - 1,
        poolFreeList' = poolFreeList,
        poolFreeCnt' = poolFreeCnt,
        poolUsedCnt' = poolUsedCnt,
      },
      allocated' = allocated.exclude(Set(b)),
      owner' = owner.set(b, "free"),
      doubleFree' = (doubleFree or isDub),
      witHighPreemptedLow' = (witHighPreemptedLow or (lowPc != "idle")),
      curPrio' = curPrio, maskPrio' = maskPrio,
      protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
      lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
      lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      poolItems' = poolItems, duplicateAlloc' = duplicateAlloc, critCorrupted' = critCorrupted,
      witIsrPreemptedAlloc' = witIsrPreemptedAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
    }
  }

  // [C:vsf_pool.c:358-370, vsf_heap.c:340-399] HW ISR (PRIO_HW_ISR = 3) frees a completed pbuf/URB.
  // Under protect_sched (PRIO_SCHED_MAX = 2), PRIO_HW_ISR > 2 preempts mid-alloc and corrupts free_list/free_cnt!
  action isrFree(b: int): bool = {
    val isPool = poolItems.contains(b)
    val isDub = not(allocated.contains(b))
    val inAllocCrit =
      (lowPc == "alloc_pool_crit" or lowPc == "alloc_heap_crit" or lowPc == "alloc_heap_direct_crit" or highPc == "alloc_pool_crit")
    all {
      ALLOW_HW_ISR,
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      owner.get(b) == "isr",
      if (isPool) all {
        poolFreeList' = pushHead(poolFreeList, b),
        poolFreeCnt' = poolFreeCnt + 1,
        poolUsedCnt' = poolUsedCnt - 1,
        heapFreeList' = heapFreeList,
        heapFreeCnt' = heapFreeCnt,
        heapUsedCnt' = heapUsedCnt,
      } else all {
        heapFreeList' = pushHead(heapFreeList, b),
        heapFreeCnt' = heapFreeCnt + 1,
        heapUsedCnt' = heapUsedCnt - 1,
        poolFreeList' = poolFreeList,
        poolFreeCnt' = poolFreeCnt,
        poolUsedCnt' = poolUsedCnt,
      },
      allocated' = allocated.exclude(Set(b)),
      owner' = owner.set(b, "free"),
      doubleFree' = (doubleFree or isDub),
      critCorrupted' = (critCorrupted or inAllocCrit),
      witIsrPreemptedAlloc' = (witIsrPreemptedAlloc or inAllocCrit),
      curPrio' = curPrio, maskPrio' = maskPrio,
      protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
      lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
      lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
      highPc' = highPc, highSavedPrio' = highSavedPrio,
      highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
      highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
      poolItems' = poolItems, duplicateAlloc' = duplicateAlloc,
      witFeedOnHeapNested' = witFeedOnHeapNested,
      witHighPreemptedLow' = witHighPreemptedLow,
    }
  }

  // Optional HW ISR alloc from pool free_list (e.g. USB/RX buffer allocation in ISR)
  action isrAllocPool = {
    val inPoolCrit = (lowPc == "alloc_pool_crit" or highPc == "alloc_pool_crit")
    all {
      ALLOW_HW_ISR,
      ALLOW_ISR_ALLOC,
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      poolFreeList.length() > 0,
      val blk = poolFreeList[0]
      val dup = allocated.contains(blk)
      all {
        poolFreeList' = popHead(poolFreeList),
        poolFreeCnt' = poolFreeCnt - 1,
        poolUsedCnt' = poolUsedCnt + 1,
        allocated' = allocated.union(Set(blk)),
        owner' = owner.set(blk, "isr"),
        duplicateAlloc' = (duplicateAlloc or dup),
        critCorrupted' = (critCorrupted or inPoolCrit),
        witIsrPreemptedAlloc' = (witIsrPreemptedAlloc or inPoolCrit),
        curPrio' = curPrio, maskPrio' = maskPrio,
        protectStack' = protectStack, protectStackUnderflow' = protectStackUnderflow,
        lowPc' = lowPc, lowSnapHead' = lowSnapHead, lowSnapTail' = lowSnapTail,
        lowSnapFreeCnt' = lowSnapFreeCnt, lowSnapUsedCnt' = lowSnapUsedCnt,
        highPc' = highPc, highSavedPrio' = highSavedPrio,
        highSnapHead' = highSnapHead, highSnapTail' = highSnapTail,
        highSnapFreeCnt' = highSnapFreeCnt, highSnapUsedCnt' = highSnapUsedCnt,
        heapFreeList' = heapFreeList, heapFreeCnt' = heapFreeCnt,
        heapUsedCnt' = heapUsedCnt, poolItems' = poolItems, doubleFree' = doubleFree,
        witFeedOnHeapNested' = witFeedOnHeapNested,
        witHighPreemptedLow' = witHighPreemptedLow,
      }
    }
  }

  action step = any {
    lowAllocPoolEnter,
    lowAllocPoolCommit,
    lowAllocPoolFeedEnter,
    lowAllocPoolFeedCommit,
    lowAllocPoolFeedExit,
    lowAllocHeapDirectEnter,
    lowAllocHeapDirectCommit,
    lowWorkEnter,
    lowWorkExit,
    lowFreeOwned(0), lowFreeOwned(1), lowFreeOwned(2), lowFreeOwned(3),
    submitBlockToIsr(0), submitBlockToIsr(1), submitBlockToIsr(2), submitBlockToIsr(3),
    highAllocPoolEnter,
    highAllocPoolCommit,
    highFreeOwned(0), highFreeOwned(1), highFreeOwned(2), highFreeOwned(3),
    isrFree(0), isrFree(1), isrFree(2), isrFree(3),
    isrAllocPool,
  }

  invariant invBlockConservation = {
    val freeCount = poolFreeCnt + heapFreeCnt
    val allocCount = poolUsedCnt + heapUsedCnt
    all {
      freeCount + allocCount == TOTAL,
      poolFreeCnt == poolFreeList.length(),
      heapFreeCnt == heapFreeList.length(),
      allocCount == allocated.size(),
      poolFreeCnt >= 0,
      heapFreeCnt >= 0,
      poolUsedCnt >= 0,
      heapUsedCnt >= 0,
    }
  }

  invariant invZeroDoubleFreeAndDupAlloc = {
    val pSet = listToSet(poolFreeList)
    val hSet = listToSet(heapFreeList)
    all {
      not(doubleFree),
      not(duplicateAlloc),
      pSet.size() == poolFreeList.length(),
      hSet.size() == heapFreeList.length(),
      pSet.intersect(hSet).size() == 0,
      pSet.union(hSet).intersect(allocated).size() == 0,
      pSet.union(hSet).union(allocated) == ALL_BLOCKS,
      ALL_BLOCKS.forall(b => allocated.contains(b) == (owner.get(b) != "free")),
    }
  }

  invariant invProtectStackLifo = all {
    not(protectStackUnderflow),
    protectStack.length() <= 4,
    (curPrio == PRIO_IDLE) implies (
      protectStack == [] and lowPc == "idle" and highPc == "idle" and maskPrio == PRIO_IDLE
    ),
    0.to(2).forall(i =>
      (i + 1 < protectStack.length()) implies (protectStack[i] <= protectStack[i + 1])
    ),
    (protectStack.length() > 0) implies (protectStack[protectStack.length() - 1] <= maskPrio),
  }

  invariant invAtomicCrit = not(critCorrupted)

  invariant invAll = all {
    invBlockConservation,
    invZeroDoubleFreeAndDupAlloc,
    invProtectStackLifo,
    invAtomicCrit,
  }

  val witnessIsrPreemptedAlloc = witIsrPreemptedAlloc
  val witnessFeedOnHeapNested = witFeedOnHeapNested
  val witnessHighPreemptedLow = witHighPreemptedLow
}

// Positive 1: vsf_protect_int() protects pool & heap free-lists against HW ISR alloc/free
module vsf_pool_heap_prio {
  import vsf_pool_heap_prio_core(
    PROTECT_MODE = "int",
    ALLOW_HW_ISR = true,
    ALLOW_ISR_ALLOC = true
  ).*
}

// Positive 2: vsf_protect_sched() is safe when HW ISR does not participate (callers <= PRIO_SCHED_MAX)
module vsf_pool_heap_prio_sched_no_isr {
  import vsf_pool_heap_prio_core(
    PROTECT_MODE = "sched",
    ALLOW_HW_ISR = false,
    ALLOW_ISR_ALLOC = false
  ).*
}

// Negative mutant: protect_sched lets HW ISR free mid-alloc and corrupt free_count / free_list!
module vsf_pool_heap_mut_sched_vs_isr_free {
  import vsf_pool_heap_prio_core(
    PROTECT_MODE = "sched",
    ALLOW_HW_ISR = true,
    ALLOW_ISR_ALLOC = false
  ).*
}
