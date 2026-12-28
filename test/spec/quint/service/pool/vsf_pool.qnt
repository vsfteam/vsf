// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_pool_base", "main": "vsf_pool", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例", "smoke": true}, {"id": "vsf_pool_drain", "main": "vsf_pool", "expect": "pass", "step": "stepDrain", "temporal": "propDrain", "source": "test/spec/quint/README.md §Pool"}, {"id": "vsf_pool_init_precond", "main": "vsf_pool_init_precond", "expect": "pass", "invariants": ["invLifecycleAll"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m1_double_alloc", "main": "vsf_pool_m1_double_alloc", "expect": "violation", "invariants": ["invUniqueOwnership"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例", "smoke": true}, {"id": "vsf_pool_m2_bad_free_cnt", "main": "vsf_pool_m2_bad_free_cnt", "expect": "violation", "invariants": ["invCountExact"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m3_no_stat_underflow", "main": "vsf_pool_m3_no_stat_underflow", "expect": "violation", "invariants": ["invCountExact"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m4_feed_after_buffer", "main": "vsf_pool_m4_feed_after_buffer", "expect": "violation", "invariants": ["invFeedPolicy"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m5_init_clobber_link", "main": "vsf_pool_m5_init_clobber_link", "expect": "violation", "invariants": ["invFreelistIntegrity"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m6_reinit_cycle", "main": "vsf_pool_m6_reinit_cycle", "expect": "violation", "invariants": ["invStatChainAcyclic"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m7_no_cap_wrap", "main": "vsf_pool_m7_no_cap_wrap", "expect": "violation", "invariants": ["invCountExact"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_m8_free_only_cap_wrap", "main": "vsf_pool_m8_free_only_cap_wrap", "expect": "violation", "invariants": ["invCountExact"], "source": "test/spec/quint/README.md §Pool TLC 检查与变异反例"}, {"id": "vsf_pool_tag_user_obj", "main": "vsf_pool_tag_user_obj", "expect": "pass", "invariants": ["invTagAll"], "source": "VSF spec vsf_pool"}, {"id": "vsf_pool_tag_no_user_obj", "main": "vsf_pool_tag_no_user_obj", "expect": "pass", "invariants": ["invTagAll"], "source": "VSF spec vsf_pool"}, {"id": "vsf_pool_m9_drop_init_tag", "main": "vsf_pool_m9_drop_init_tag", "expect": "violation", "invariants": ["invInitTag"], "source": "VSF spec vsf_pool"}, {"id": "vsf_pool_m10_heap_cb_null_tag", "main": "vsf_pool_m10_heap_cb_null_tag", "expect": "violation", "invariants": ["invCallbackTag"], "source": "VSF spec vsf_pool"}, {"id": "vsf_pool_m11_init_null_cfg_deref", "main": "vsf_pool_m11_init_null_cfg_deref", "expect": "violation", "invariants": ["invInitNullCfgSafe"], "source": "VSF spec vsf_pool"}]}
module vsf_pool_core {
  const MAX_ITEMS: int
  const COUNT_LIMIT: int
  const HEAP_LIMIT: int
  const MODE: str

  var freeList: List[int]
  var freeCnt: int
  var usedCnt: int
  var totalBacked: int
  var heapFed: int
  var isNoFeedOnHeap: bool
  var allocated: Set[int]
  var knownItems: Set[int]
  var initialized: Set[int]
  var lastAllocRes: int
  var lastOpOk: bool
  var feedViolation: bool
  var cfgIsNull: bool
  var regionPtr: str
  var targetPtr: int
  var poolName: str
  var itemInitFn: str
  var nullDeref: bool

  val vars = (freeList, freeCnt, usedCnt, totalBacked, heapFed,
    isNoFeedOnHeap, allocated, knownItems, initialized,
    lastAllocRes, lastOpOk, feedViolation,
    cfgIsNull, regionPtr, targetPtr, poolName, itemInitFn, nullDeref)

  pure def listToSet(xs: List[int]): Set[int] =
    range(0, MAX_ITEMS).foldl(Set(), (acc, i) =>
      if (i < xs.length()) acc.union(Set(xs[i])) else acc
    )

  pure def popHead(xs: List[int]): List[int] =
    range(1, MAX_ITEMS).foldl([], (acc, i) =>
      if (i < xs.length()) acc.append(xs[i]) else acc
    )

  pure def pushHead(xs: List[int], x: int): List[int] =
    [x].concat(xs)

  action init = {
    nondet isNullCfg = oneOf(Set(false, true))
    nondet hasCustomRegion = oneOf(Set(false, true))
    nondet customTarget = oneOf(Set(0, 1))
    nondet customName = oneOf(Set("none", "pool_a"))
    nondet customInitFn = oneOf(Set("none", "fn_a"))
    val effNullDeref = isNullCfg and (MODE == "m11_init_null_cfg_deref")
    all {
      freeList' = [],
      freeCnt' = 0,
      usedCnt' = 0,
      totalBacked' = 0,
      heapFed' = 0,
      isNoFeedOnHeap' = false,
      allocated' = Set(),
      knownItems' = Set(),
      initialized' = Set(),
      lastAllocRes' = -1,
      lastOpOk' = true,
      feedViolation' = false,
      cfgIsNull' = isNullCfg,
      regionPtr' = if (isNullCfg or not(hasCustomRegion)) "default" else "custom",
      targetPtr' = if (isNullCfg) 0 else customTarget,
      poolName' = if (isNullCfg) "none" else customName,
      itemInitFn' = if (isNullCfg) "none" else customInitFn,
      nullDeref' = effNullDeref,
    }
  }

  // Explicit init(cfg_ptr = NULL) / default-config initialization path on an empty pool:
  // must succeed without NULL dereference and fall back to default protect region + zeroed fields.
  action actInitNullCfg = all {
    totalBacked == 0,
    allocated.size() == 0,
    val effNullDeref = (MODE == "m11_init_null_cfg_deref")
    all {
      freeList' = [],
      freeCnt' = 0,
      usedCnt' = 0,
      totalBacked' = 0,
      heapFed' = 0,
      isNoFeedOnHeap' = false,
      allocated' = Set(),
      knownItems' = Set(),
      initialized' = Set(),
      lastAllocRes' = -1,
      lastOpOk' = true,
      feedViolation' = false,
      cfgIsNull' = true,
      regionPtr' = "default",
      targetPtr' = 0,
      poolName' = "none",
      itemInitFn' = "none",
      nullDeref' = (nullDeref or effNullDeref),
    }
  }

  action actAddBuffer = {
    val avail = MAX_ITEMS - totalBacked
    all {
      avail > 0,
      nondet batch = oneOf(1.to(MAX_ITEMS).filter(k => k <= avail))
      val withinCap =
        if (MODE == "m7_no_cap_wrap") true
        else if (MODE == "m8_free_only_cap_wrap") (freeCnt + batch <= COUNT_LIMIT)
        else (freeCnt + usedCnt + batch <= COUNT_LIMIT)
      all {
        withinCap,
        val addedList = range(0, MAX_ITEMS).foldl(freeList, (fl, i) =>
          if (i < batch) {
            val id = totalBacked + i
            if (MODE == "m5_init_clobber_link") [id]
            else pushHead(fl, id)
          } else fl
        )
        val addedSet = range(0, MAX_ITEMS).foldl(Set(), (s, i) =>
          if (i < batch) s.union(Set(totalBacked + i)) else s
        )
        val nextNoFeed = if (MODE == "m4_feed_after_buffer") isNoFeedOnHeap else true
        val nextFreeCnt =
          if (MODE == "m7_no_cap_wrap" or MODE == "m8_free_only_cap_wrap")
            (freeCnt + batch) % (COUNT_LIMIT + 1)
          else
            freeCnt + batch
        all {
          freeList' = addedList,
          freeCnt' = nextFreeCnt,
          usedCnt' = usedCnt,
          totalBacked' = totalBacked + batch,
          heapFed' = heapFed,
          isNoFeedOnHeap' = nextNoFeed,
          allocated' = allocated,
          knownItems' = knownItems.union(addedSet),
          initialized' = initialized.union(addedSet),
          lastAllocRes' = lastAllocRes,
          lastOpOk' = knownItems.intersect(addedSet).size() == 0,
          feedViolation' = feedViolation,
          cfgIsNull' = cfgIsNull,
          regionPtr' = regionPtr,
          targetPtr' = targetPtr,
          poolName' = poolName,
          itemInitFn' = itemInitFn,
          nullDeref' = nullDeref,
        }
      }
    }
  }

  action actAddBufferReject = {
    val avail = MAX_ITEMS - totalBacked
    all {
      avail > 0,
      nondet batch = oneOf(1.to(MAX_ITEMS).filter(k => k <= avail))
      all {
        freeCnt + usedCnt + batch > COUNT_LIMIT,
        freeList' = freeList,
        freeCnt' = freeCnt,
        usedCnt' = usedCnt,
        totalBacked' = totalBacked,
        heapFed' = heapFed,
        isNoFeedOnHeap' = isNoFeedOnHeap,
        allocated' = allocated,
        knownItems' = knownItems,
        initialized' = initialized,
        lastAllocRes' = lastAllocRes,
        lastOpOk' = true,
        feedViolation' = feedViolation,
        cfgIsNull' = cfgIsNull,
        regionPtr' = regionPtr,
        targetPtr' = targetPtr,
        poolName' = poolName,
        itemInitFn' = itemInitFn,
        nullDeref' = nullDeref,
      }
    }
  }

  action actAllocFromFree = all {
    freeList.length() > 0,
    val id = freeList[0]
    val nextFl = if (MODE == "m1_double_alloc") freeList else popHead(freeList)
    val nextFreeCnt = if (MODE == "m2_bad_free_cnt") freeCnt else freeCnt - 1
    val nextUsedCnt =
      if (MODE == "m3_no_stat_underflow") usedCnt
      else if (MODE == "m7_no_cap_wrap" or MODE == "m8_free_only_cap_wrap")
        (usedCnt + 1) % (COUNT_LIMIT + 1)
      else usedCnt + 1
    all {
      freeList' = nextFl,
      freeCnt' = nextFreeCnt,
      usedCnt' = nextUsedCnt,
      totalBacked' = totalBacked,
      heapFed' = heapFed,
      isNoFeedOnHeap' = isNoFeedOnHeap,
      allocated' = allocated.union(Set(id)),
      knownItems' = knownItems,
      initialized' = initialized,
      lastAllocRes' = id,
      lastOpOk' = not(allocated.contains(id)),
      feedViolation' = feedViolation,
      cfgIsNull' = cfgIsNull,
      regionPtr' = regionPtr,
      targetPtr' = targetPtr,
      poolName' = poolName,
      itemInitFn' = itemInitFn,
      nullDeref' = nullDeref,
    }
  }

  action actAllocFeedHeap = all {
    freeList.length() == 0,
    not(isNoFeedOnHeap),
    heapFed < HEAP_LIMIT,
    totalBacked < MAX_ITEMS,
    (MODE == "m7_no_cap_wrap" or MODE == "m8_free_only_cap_wrap" or (freeCnt + usedCnt < COUNT_LIMIT)),
    val id = totalBacked
    val illegalFeed = (MODE == "m4_feed_after_buffer") and (totalBacked > heapFed)
    val nextUsedCnt =
      if (MODE == "m7_no_cap_wrap" or MODE == "m8_free_only_cap_wrap")
        (usedCnt + 1) % (COUNT_LIMIT + 1)
      else usedCnt + 1
    all {
      freeList' = freeList,
      freeCnt' = freeCnt,
      usedCnt' = nextUsedCnt,
      totalBacked' = totalBacked + 1,
      heapFed' = heapFed + 1,
      isNoFeedOnHeap' = isNoFeedOnHeap,
      allocated' = allocated.union(Set(id)),
      knownItems' = knownItems.union(Set(id)),
      initialized' = initialized.union(Set(id)),
      lastAllocRes' = id,
      lastOpOk' = not(allocated.contains(id)),
      feedViolation' = (feedViolation or illegalFeed),
      cfgIsNull' = cfgIsNull,
      regionPtr' = regionPtr,
      targetPtr' = targetPtr,
      poolName' = poolName,
      itemInitFn' = itemInitFn,
      nullDeref' = nullDeref,
    }
  }

  action actAllocReject = all {
    freeList.length() == 0,
    isNoFeedOnHeap or heapFed >= HEAP_LIMIT or totalBacked >= MAX_ITEMS or (freeCnt + usedCnt >= COUNT_LIMIT),
    freeList' = freeList,
    freeCnt' = freeCnt,
    usedCnt' = usedCnt,
    totalBacked' = totalBacked,
    heapFed' = heapFed,
    isNoFeedOnHeap' = isNoFeedOnHeap,
    allocated' = allocated,
    knownItems' = knownItems,
    initialized' = initialized,
    lastAllocRes' = -1,
    lastOpOk' = freeCnt == 0,
    feedViolation' = feedViolation,
    cfgIsNull' = cfgIsNull,
    regionPtr' = regionPtr,
    targetPtr' = targetPtr,
    poolName' = poolName,
    itemInitFn' = itemInitFn,
    nullDeref' = nullDeref,
  }

  action actFree = all {
    allocated.size() > 0,
    nondet id = oneOf(allocated)
    val nextFreeCnt =
      if (MODE == "m7_no_cap_wrap" or MODE == "m8_free_only_cap_wrap")
        (freeCnt + 1) % (COUNT_LIMIT + 1)
      else freeCnt + 1
    all {
      freeList' = pushHead(freeList, id),
      freeCnt' = nextFreeCnt,
      usedCnt' = usedCnt - 1,
      totalBacked' = totalBacked,
      heapFed' = heapFed,
      isNoFeedOnHeap' = isNoFeedOnHeap,
      allocated' = allocated.exclude(Set(id)),
      knownItems' = knownItems,
      initialized' = initialized,
      lastAllocRes' = lastAllocRes,
      lastOpOk' = allocated.contains(id),
      feedViolation' = feedViolation,
      cfgIsNull' = cfgIsNull,
      regionPtr' = regionPtr,
      targetPtr' = targetPtr,
      poolName' = poolName,
      itemInitFn' = itemInitFn,
      nullDeref' = nullDeref,
    }
  }

  action step = any {
    actInitNullCfg,
    actAddBuffer,
    actAddBufferReject,
    actAllocFromFree,
    actAllocFeedHeap,
    actAllocReject,
    actFree,
  }

  action stutterPool = all {
    freeList' = freeList,
    freeCnt' = freeCnt,
    usedCnt' = usedCnt,
    totalBacked' = totalBacked,
    heapFed' = heapFed,
    isNoFeedOnHeap' = isNoFeedOnHeap,
    allocated' = allocated,
    knownItems' = knownItems,
    initialized' = initialized,
    lastAllocRes' = lastAllocRes,
    lastOpOk' = lastOpOk,
    feedViolation' = feedViolation,
    cfgIsNull' = cfgIsNull,
    regionPtr' = regionPtr,
    targetPtr' = targetPtr,
    poolName' = poolName,
    itemInitFn' = itemInitFn,
    nullDeref' = nullDeref,
  }

  action stepDrain = any {
    actFree,
    stutterPool,
  }

  val invUniqueOwnership = {
    val freeSet = listToSet(freeList)
    all {
      freeList.length() == freeSet.size(),
      freeSet.intersect(allocated).size() == 0,
      freeSet.union(allocated) == knownItems,
    }
  }

  val invCountExact = all {
    freeCnt >= 0,
    usedCnt >= 0,
    freeCnt <= COUNT_LIMIT,
    usedCnt <= COUNT_LIMIT,
    freeCnt == freeList.length(),
    usedCnt == allocated.size(),
    freeCnt + usedCnt == totalBacked,
    freeCnt + usedCnt <= COUNT_LIMIT,
    totalBacked == knownItems.size(),
    totalBacked <= MAX_ITEMS,
    totalBacked <= COUNT_LIMIT,
  }

  val invFreelistIntegrity = {
    val freeSet = listToSet(freeList)
    all {
      freeList.length() == freeCnt,
      freeSet.size() == freeList.length(),
      freeSet.subseteq(knownItems),
    }
  }

  val invFeedPolicy = all {
    not(feedViolation),
    heapFed >= 0,
    heapFed <= HEAP_LIMIT,
    heapFed <= totalBacked,
    allocated.subseteq(initialized),
    isNoFeedOnHeap or (totalBacked == heapFed),
  }

  val invEmptyFull = all {
    (freeCnt == 0) == (freeList.length() == 0),
    (usedCnt == totalBacked) == (freeCnt == 0),
    (usedCnt == 0) == (freeCnt == totalBacked),
  }

  val invRefinement = all {
    lastOpOk,
    lastAllocRes == -1 or knownItems.contains(lastAllocRes),
  }

  val invInitNullCfgSafe = all {
    not(nullDeref),
    Set("default", "custom").contains(regionPtr),
    cfgIsNull implies (
      regionPtr == "default"
      and targetPtr == 0
      and poolName == "none"
      and itemInitFn == "none"
    ),
  }

  invariant invAll =
    invUniqueOwnership
    and invCountExact
    and invFreelistIntegrity
    and invFeedPolicy
    and invEmptyFull
    and invRefinement
    and invInitNullCfgSafe

  temporal propDrain =
    actFree.weakFair(vars) implies eventually(usedCnt == 0 and freeCnt == totalBacked)

  val witnessAllocated = usedCnt > 0
  val witnessEmptyReject = lastAllocRes == -1 and freeCnt == 0 and isNoFeedOnHeap
  val witnessFeedOnHeap = heapFed > 0 and not(isNoFeedOnHeap)
  val witnessBufferDisablesFeed = heapFed > 0 and isNoFeedOnHeap and totalBacked > heapFed
  val witnessReclaimed = totalBacked > 0 and usedCnt == 0 and freeCnt == totalBacked
  val witnessAtCountLimit = freeCnt + usedCnt == COUNT_LIMIT
}

module vsf_pool {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "clean").*
}

module vsf_pool_m1_double_alloc {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m1_double_alloc").*
}

module vsf_pool_m2_bad_free_cnt {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m2_bad_free_cnt").*
}

module vsf_pool_m3_no_stat_underflow {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m3_no_stat_underflow").*
}

module vsf_pool_m4_feed_after_buffer {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m4_feed_after_buffer").*
}

module vsf_pool_m5_init_clobber_link {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m5_init_clobber_link").*
}

module vsf_pool_m7_no_cap_wrap {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m7_no_cap_wrap").*
}

module vsf_pool_m8_free_only_cap_wrap {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m8_free_only_cap_wrap").*
}

module vsf_pool_m11_init_null_cfg_deref {
  import vsf_pool_core(MAX_ITEMS = 4, COUNT_LIMIT = 3, HEAP_LIMIT = 2, MODE = "m11_init_null_cfg_deref").*
}

module vsf_pool_lifecycle_core {
  const NUM_POOLS: int
  const ALLOW_REINIT: bool

  var initedPools: Set[int]
  var statHead: int
  var statNext: int -> int
  var statCnt: int

  pure def poolListToSet(xs: List[int]): Set[int] =
    range(0, NUM_POOLS + 1).foldl(Set(), (acc, i) =>
      if (i < xs.length()) acc.union(Set(xs[i])) else acc
    )

  pure def walkReach(start: int, nextMap: int -> int): { visited: List[int], cur: int } =
    range(0, NUM_POOLS + 1).foldl({ visited: [], cur: start }, (acc, _i) =>
      if (acc.cur == -1) acc
      else { visited: acc.visited.append(acc.cur), cur: nextMap.get(acc.cur) }
    )

  pure def nthNode(start: int, nextMap: int -> int, steps: int): int =
    range(0, NUM_POOLS).foldl(start, (cur, i) =>
      if (i < steps and cur != -1) nextMap.get(cur) else cur
    )

  action init = all {
    initedPools' = Set(),
    statHead' = -1,
    statNext' = 0.to(NUM_POOLS - 1).mapBy(_ => -1),
    statCnt' = 0,
  }

  action actPoolInit = {
    val eligible = 0.to(NUM_POOLS - 1).filter(p => ALLOW_REINIT or not(initedPools.contains(p)))
    all {
      eligible.size() > 0,
      nondet pid = oneOf(eligible)
      val nextCleared = statNext.set(pid, -1)
      nondet pos = oneOf(0.to(NUM_POOLS))
      any {
        all {
          pos == 0,
          initedPools' = initedPools.union(Set(pid)),
          statHead' = pid,
          statNext' = nextCleared.set(pid, statHead),
          statCnt' = statCnt + 1,
        },
        all {
          pos > 0,
          val prev = nthNode(statHead, nextCleared, pos - 1)
          all {
            prev != -1,
            initedPools' = initedPools.union(Set(pid)),
            statHead' = statHead,
            statNext' = nextCleared.set(pid, nextCleared.get(prev)).set(prev, pid),
            statCnt' = statCnt + 1,
          },
        },
      }
    }
  }

  action actStutter = all {
    not(ALLOW_REINIT),
    initedPools.size() == NUM_POOLS,
    initedPools' = initedPools,
    statHead' = statHead,
    statNext' = statNext,
    statCnt' = statCnt,
  }

  action step = any {
    actPoolInit,
    actStutter,
  }

  val invStatChainAcyclic = {
    val w = walkReach(statHead, statNext)
    w.cur == -1 and w.visited.length() == poolListToSet(w.visited).size()
  }

  val invStatChainExact = {
    val w = walkReach(statHead, statNext)
    all {
      poolListToSet(w.visited) == initedPools,
      statCnt == initedPools.size(),
      0.to(NUM_POOLS - 1).forall(p => initedPools.contains(p) or statNext.get(p) == -1),
    }
  }

  invariant invLifecycleAll =
    invStatChainAcyclic and invStatChainExact
}

module vsf_pool_init_precond {
  import vsf_pool_lifecycle_core(NUM_POOLS = 3, ALLOW_REINIT = false).*
}

module vsf_pool_m6_reinit_cycle {
  import vsf_pool_lifecycle_core(NUM_POOLS = 3, ALLOW_REINIT = true).*
}

module vsf_pool_tag_core {
  const USER_OBJECT_EN: bool
  const MODE: str
  const INIT_TAG: int
  const UPDATED_TAG: int
  const MAX_STATIC: int
  const MAX_HEAP: int

  var poolTag: int
  var refTag: int
  var tagUpdated: bool
  var staticFed: int
  var heapFed: int
  var staticDisabledHeap: bool
  var initCalls: int
  var lastCbTag: int
  var lastCbItem: int
  var lastCbSource: str
  var cbTagOk: bool
  var firstGetTagChecked: bool
  var firstGetTagOk: bool

  action init = {
    val initPoolTag = if (USER_OBJECT_EN and MODE != "mut_drop_init_tag") INIT_TAG else 0
    val initRefTag = if (USER_OBJECT_EN) INIT_TAG else 0
    all {
      poolTag' = initPoolTag,
      refTag' = initRefTag,
      tagUpdated' = false,
      staticFed' = 0,
      heapFed' = 0,
      staticDisabledHeap' = false,
      initCalls' = 0,
      lastCbTag' = -1,
      lastCbItem' = -1,
      lastCbSource' = "none",
      cbTagOk' = true,
      firstGetTagChecked' = false,
      firstGetTagOk' = (not(USER_OBJECT_EN) or initPoolTag == initRefTag),
    }
  }

  action actGetTag = all {
    not(firstGetTagChecked),
    poolTag' = poolTag,
    refTag' = refTag,
    tagUpdated' = tagUpdated,
    staticFed' = staticFed,
    heapFed' = heapFed,
    staticDisabledHeap' = staticDisabledHeap,
    initCalls' = initCalls,
    lastCbTag' = lastCbTag,
    lastCbItem' = lastCbItem,
    lastCbSource' = lastCbSource,
    cbTagOk' = cbTagOk,
    firstGetTagChecked' = true,
    firstGetTagOk' = (firstGetTagOk and (poolTag == refTag)),
  }

  action actSetTag = all {
    USER_OBJECT_EN,
    not(tagUpdated),
    poolTag' = UPDATED_TAG,
    refTag' = UPDATED_TAG,
    tagUpdated' = true,
    staticFed' = staticFed,
    heapFed' = heapFed,
    staticDisabledHeap' = staticDisabledHeap,
    initCalls' = initCalls,
    lastCbTag' = lastCbTag,
    lastCbItem' = lastCbItem,
    lastCbSource' = lastCbSource,
    cbTagOk' = cbTagOk,
    firstGetTagChecked' = firstGetTagChecked,
    firstGetTagOk' = firstGetTagOk,
  }

  action actAllocHeapFeed = all {
    not(staticDisabledHeap),
    heapFed < MAX_HEAP,
    val cbTag =
      if (USER_OBJECT_EN) (if (MODE == "mut_heap_cb_null") 0 else poolTag)
      else 0
    val expectedTag = if (USER_OBJECT_EN) refTag else 0
    all {
      poolTag' = poolTag,
      refTag' = refTag,
      tagUpdated' = tagUpdated,
      staticFed' = staticFed,
      heapFed' = heapFed + 1,
      staticDisabledHeap' = staticDisabledHeap,
      initCalls' = initCalls + 1,
      lastCbTag' = cbTag,
      lastCbItem' = heapFed,
      lastCbSource' = "heap",
      cbTagOk' = (cbTagOk and (cbTag == expectedTag)),
      firstGetTagChecked' = firstGetTagChecked,
      firstGetTagOk' = firstGetTagOk,
    }
  }

  action actAddStatic = all {
    staticFed < MAX_STATIC,
    val cbTag = if (USER_OBJECT_EN) poolTag else 0
    val expectedTag = if (USER_OBJECT_EN) refTag else 0
    all {
      poolTag' = poolTag,
      refTag' = refTag,
      tagUpdated' = tagUpdated,
      staticFed' = staticFed + 1,
      heapFed' = heapFed,
      staticDisabledHeap' = true,
      initCalls' = initCalls + 1,
      lastCbTag' = cbTag,
      lastCbItem' = MAX_HEAP + staticFed,
      lastCbSource' = "static",
      cbTagOk' = (cbTagOk and (cbTag == expectedTag)),
      firstGetTagChecked' = firstGetTagChecked,
      firstGetTagOk' = firstGetTagOk,
    }
  }

  action actStutter = all {
    firstGetTagChecked,
    not(USER_OBJECT_EN) or tagUpdated,
    staticFed == MAX_STATIC,
    staticDisabledHeap or heapFed == MAX_HEAP,
    poolTag' = poolTag,
    refTag' = refTag,
    tagUpdated' = tagUpdated,
    staticFed' = staticFed,
    heapFed' = heapFed,
    staticDisabledHeap' = staticDisabledHeap,
    initCalls' = initCalls,
    lastCbTag' = lastCbTag,
    lastCbItem' = lastCbItem,
    lastCbSource' = lastCbSource,
    cbTagOk' = cbTagOk,
    firstGetTagChecked' = firstGetTagChecked,
    firstGetTagOk' = firstGetTagOk,
  }

  action step = any {
    actGetTag,
    actSetTag,
    actAllocHeapFeed,
    actAddStatic,
    actStutter,
  }

  val invInitTag = firstGetTagOk and (poolTag == refTag)
  val invCallbackTag = cbTagOk and (initCalls == staticFed + heapFed)
  invariant invTagAll = invInitTag and invCallbackTag
}

module vsf_pool_tag_user_obj {
  import vsf_pool_tag_core(
    USER_OBJECT_EN = true,
    MODE = "clean",
    INIT_TAG = 1,
    UPDATED_TAG = 2,
    MAX_STATIC = 2,
    MAX_HEAP = 2
  ).*
}

module vsf_pool_tag_no_user_obj {
  import vsf_pool_tag_core(
    USER_OBJECT_EN = false,
    MODE = "clean",
    INIT_TAG = 1,
    UPDATED_TAG = 2,
    MAX_STATIC = 2,
    MAX_HEAP = 2
  ).*
}

module vsf_pool_m9_drop_init_tag {
  import vsf_pool_tag_core(
    USER_OBJECT_EN = true,
    MODE = "mut_drop_init_tag",
    INIT_TAG = 1,
    UPDATED_TAG = 2,
    MAX_STATIC = 2,
    MAX_HEAP = 2
  ).*
}

module vsf_pool_m10_heap_cb_null_tag {
  import vsf_pool_tag_core(
    USER_OBJECT_EN = true,
    MODE = "mut_heap_cb_null",
    INIT_TAG = 1,
    UPDATED_TAG = 2,
    MAX_STATIC = 2,
    MAX_HEAP = 2
  ).*
}
