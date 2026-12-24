// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_mal_base", "main": "vsf_mal", "expect": "pass", "invariants": ["invAll"]}, {"id": "vsf_mal_inductive", "main": "vsf_mal", "expect": "pass", "init": "initInductive", "invariants": ["invAll"]}, {"id": "vsf_mal_live_init", "main": "vsf_mal", "expect": "pass", "invariants": ["invAll"], "temporal": "propInitTerminates"}, {"id": "vsf_mal_live_fini", "main": "vsf_mal", "expect": "pass", "invariants": ["invAll"], "temporal": "propFiniTerminates"}, {"id": "vsf_mal_live_read", "main": "vsf_mal", "expect": "pass", "invariants": ["invAll"], "temporal": "propReadTerminates"}, {"id": "vsf_mal_live_write", "main": "vsf_mal", "expect": "pass", "invariants": ["invAll"], "temporal": "propWriteTerminates"}, {"id": "vsf_mal_live_erase", "main": "vsf_mal", "expect": "pass", "invariants": ["invAll"], "temporal": "propEraseTerminates"}, {"id": "vsf_mal_mut_addr_overflow", "main": "vsf_mal_mut_addr_overflow", "expect": "violation", "invariants": ["invBoundsSafety"]}, {"id": "vsf_mal_mut_reentry", "main": "vsf_mal_mut_reentry", "expect": "violation", "invariants": ["invSingleInflight"]}, {"id": "vsf_mal_mut_erase_stale_cache", "main": "vsf_mal_mut_erase_stale_cache", "expect": "violation", "invariants": ["invCacheCoherence"]}, {"id": "vsf_mal_mut_fini_no_flush_clear", "main": "vsf_mal_mut_fini_no_flush_clear", "expect": "violation", "invariants": ["invCacheLifecycle"]}, {"id": "vsf_mal_mut_evict_no_writeback", "main": "vsf_mal_mut_evict_no_writeback", "expect": "violation", "invariants": ["invCacheCoherence"]}, {"id": "vsf_mal_wit_evict", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessCacheEvictWriteback"]}, {"id": "vsf_mal_wit_cross_read", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessCrossBlockRead"]}, {"id": "vsf_mal_wit_erase_hit", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessEraseInvalidatesCache"]}, {"id": "vsf_mal_wit_fini_flush", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessFiniFlush"]}, {"id": "vsf_mal_wit_erase_all", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessZeroEraseAll"]}, {"id": "vsf_mal_mut_read_mask_backend_result", "main": "vsf_mal_mut_read_mask_backend_result", "expect": "violation", "invariants": ["invReadCompletion"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_read_short", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessReadShort"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_read_err", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessReadError"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_read_cross_short", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessReadCrossShort"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_mut_fini_clean_leak", "main": "vsf_mal_mut_fini_clean_leak", "expect": "violation", "invariants": ["invCacheLifecycle"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_mut_wb_ignore_erase_err", "main": "vsf_mal_mut_wb_ignore_erase_err", "expect": "violation", "invariants": ["invWritebackCompletion"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_mut_wb_ignore_write_err", "main": "vsf_mal_mut_wb_ignore_write_err", "expect": "violation", "invariants": ["invWritebackCompletion"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_mut_wb_mask_short_write", "main": "vsf_mal_mut_wb_mask_short_write", "expect": "violation", "invariants": ["invWritebackCompletion"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_mut_erase_early_invalidate", "main": "vsf_mal_mut_erase_early_invalidate", "expect": "violation", "invariants": ["invCacheCoherence"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_fini_clean", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessFiniClean"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_wb_erase_err", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessWritebackEraseErr"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_wb_write_err", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessWritebackWriteErr"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_wb_write_short", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessWritebackWriteShort"], "source": "VSF spec vsf_mal"}, {"id": "vsf_mal_wit_erase_fail_keep", "main": "vsf_mal", "expect": "violation", "invariants": ["notWitnessEraseFailKeepsCache"], "source": "VSF spec vsf_mal"}]}
module vsf_mal_core {
  const MODE: str

  pure val CAP = 4
  pure val BLKSZ = 2
  pure val VAL_INIT = 0
  pure val VAL_DATA = 1
  pure val VAL_ERASED = 2
  pure val WRITE_VALS = Set(0, 1)
  pure val ALL_VALS = Set(0, 1, 2)
  pure val VALID_ADDRS = Set(0, 1, 2, 3)
  pure val BLOCK_ADDRS = Set(0, 2)
  pure val PROBE_ADDRS = Set(0, 1, 2, 3, 4)
  pure val PROBE_SIZES = Set(0, 1, 2, 3, 4)
  pure val ZERO_BACKING = [0, 0, 0, 0]
  pure val ZERO_CACHE = [0, 0]

  type MalState = {
    devState: str,
    backing: List[int],
    refMem: List[int],
    cacheAlloc: bool,
    allocLive: int,
    cacheValid: bool,
    cacheDirty: bool,
    cacheAddr: int,
    cachePos: int,
    cacheBuf: List[int],
    inflightOp: str,
    reqAddr: int,
    reqSize: int,
    reqVal: int,
    readOk: bool,
    lastReadReq: int,
    lastReadDelivered: int,
    lastReadRet: int,
    lastReadShort: bool,
    lastReadError: bool,
    lastWbEraseErr: bool,
    lastWbWriteStarted: bool,
    lastWbWriteRet: int,
    lastWriteReq: int,
    lastWriteCompleted: int,
    lastWriteRet: int,
    lastWriteShort: bool,
    lastWriteError: bool,
    lastFiniRet: int,
    lastFiniFlushFailed: bool,
    lastEraseRet: int,
    boundsError: bool,
    alignError: bool,
    reentryError: bool,
    lastOp: str,
  }

  var mal: MalState
  val vars = mal

  pure def min2(a: int, b: int): int = if (a < b) a else b

  pure def blkAlign(addr: int): int = (addr / BLKSZ) * BLKSZ

  pure def setRange(mem: List[int], addr: int, sz: int, v: int): List[int] =
    range(0, CAP).foldl([], (acc, i) =>
      acc.append(if (i >= addr and i < addr + sz) v else mem[i]))

  pure def writeBlock(mem: List[int], base: int, blk: List[int]): List[int] =
    range(0, CAP).foldl([], (acc, i) =>
      acc.append(if (i >= base and i < base + BLKSZ) blk[i - base] else mem[i]))

  pure def readBlock(mem: List[int], base: int): List[int] =
    range(0, BLKSZ).foldl([], (acc, i) => acc.append(mem[base + i]))

  pure def patchCache(buf: List[int], off: int, sz: int, v: int): List[int] =
    range(0, BLKSZ).foldl([], (acc, i) =>
      acc.append(if (i >= off and i < off + sz) v else buf[i]))

  pure def effectiveByte(s: MalState, idx: int): int =
    if (s.cacheValid and idx >= s.cacheAddr and idx < s.cacheAddr + BLKSZ)
      s.cacheBuf[idx - s.cacheAddr]
    else
      s.backing[idx]

  pure def effectiveMem(s: MalState): List[int] =
    range(0, CAP).foldl([], (acc, i) => acc.append(effectiveByte(s, i)))

  pure def readRangeFromEffective(s: MalState, addr: int, sz: int): List[int] =
    range(0, sz).foldl([], (acc, i) => acc.append(effectiveByte(s, addr + i)))

  pure def readRangeFromRef(ref: List[int], addr: int, sz: int): List[int] =
    range(0, sz).foldl([], (acc, i) => acc.append(ref[addr + i]))

  pure def eraseOverlapsCache(eAddr: int, eSize: int, cAddr: int): bool = {
    val effSize = if (eSize == 0) CAP - eAddr else eSize
    all { eAddr < cAddr + BLKSZ, eAddr + effSize > cAddr }
  }

  pure def wrappedEnd(addr: int, sz: int): int =
    (addr + sz) % (CAP + 1)

  pure def inBoundsRW(addr: int, sz: int): bool =
    if (MODE == "addr_overflow")
      sz > 0 and wrappedEnd(addr, sz) <= CAP
    else
      addr >= 0 and addr < CAP and sz > 0 and addr + sz <= CAP

  pure def inBoundsErase(addr: int, sz: int): bool = {
    val effSize = if (sz == 0) CAP - addr else sz
    addr >= 0 and addr <= CAP and
    (if (sz == 0) (addr % BLKSZ == 0)
     else (addr + effSize <= CAP and addr % BLKSZ == 0 and effSize % BLKSZ == 0))
  }

  action init = {
    mal' = {
      devState: "uninit",
      backing: ZERO_BACKING,
      refMem: ZERO_BACKING,
      cacheAlloc: false,
      allocLive: 0,
      cacheValid: false,
      cacheDirty: false,
      cacheAddr: 0,
      cachePos: 0,
      cacheBuf: ZERO_CACHE,
      inflightOp: "none",
      reqAddr: 0,
      reqSize: 0,
      reqVal: 0,
      readOk: true,
      lastReadReq: 0,
      lastReadDelivered: 0,
      lastReadRet: 0,
      lastReadShort: false,
      lastReadError: false,
      lastWbEraseErr: false,
      lastWbWriteStarted: false,
      lastWbWriteRet: 0,
      lastWriteReq: 0,
      lastWriteCompleted: 0,
      lastWriteRet: 0,
      lastWriteShort: false,
      lastWriteError: false,
      lastFiniRet: 0,
      lastFiniFlushFailed: false,
      lastEraseRet: 0,
      boundsError: false,
      alignError: false,
      reentryError: false,
      lastOp: "none",
    }
  }

  action malInitReq = all {
    mal.devState == "uninit",
    mal.inflightOp == "none",
    mal' = {
      ...mal,
      devState: "initing",
      lastReadReq: 0,
      lastReadDelivered: 0,
      lastReadRet: 0,
      lastReadShort: false,
      lastReadError: false,
      lastWbEraseErr: false,
      lastWbWriteStarted: false,
      lastWbWriteRet: 0,
      lastWriteReq: 0,
      lastWriteCompleted: 0,
      lastWriteRet: 0,
      lastWriteShort: false,
      lastWriteError: false,
      lastFiniRet: 0,
      lastFiniFlushFailed: false,
      lastEraseRet: 0,
      lastOp: "none",
    },
  }

  action malInitDone = {
    nondet ok = oneOf(Bool)
    all {
      mal.devState == "initing",
      mal.inflightOp == "none",
      if (ok) {
        mal' = {
          ...mal,
          devState: "ready",
          cacheAlloc: true,
          allocLive: mal.allocLive + 1,
          cacheValid: false,
          cacheDirty: false,
          cacheAddr: 0,
          cachePos: 0,
          cacheBuf: ZERO_CACHE,
          lastOp: "init_ok",
        }
      } else {
        mal' = {
          ...mal,
          devState: "uninit",
          cacheAlloc: false,
          cacheValid: false,
          cacheDirty: false,
          cacheAddr: 0,
          cachePos: 0,
          cacheBuf: ZERO_CACHE,
          lastOp: "init_fail",
        }
      }
    }
  }

  action malFiniReq = all {
    mal.devState == "ready",
    mal.inflightOp == "none",
    mal' = {
      ...mal,
      devState: "fining",
      inflightOp: if (mal.cacheValid) "flush" else "none",
      lastReadReq: 0,
      lastReadDelivered: 0,
      lastReadRet: 0,
      lastReadShort: false,
      lastReadError: false,
      lastWbEraseErr: false,
      lastWbWriteStarted: false,
      lastWbWriteRet: 0,
      lastWriteReq: 0,
      lastWriteCompleted: 0,
      lastWriteRet: 0,
      lastWriteShort: false,
      lastWriteError: false,
      lastFiniRet: 0,
      lastFiniFlushFailed: false,
      lastEraseRet: 0,
      lastOp: "none",
    },
  }

  action malFiniDone = {
    nondet wbOutcome = oneOf(Set("ok", "erase_err", "write_err", "write_short"))
    val hadFlush = mal.cacheValid
    val effOutcome = if (hadFlush) wbOutcome else "ok"
    val eraseErr = hadFlush and (effOutcome == "erase_err")
    val writeStarted =
      if (not(hadFlush)) false
      else if (eraseErr) (MODE == "wb_ignore_erase_err")
      else true
    val writeRet =
      if (not(writeStarted)) 0
      else if (effOutcome == "write_err") -1
      else if (effOutcome == "write_short") BLKSZ - 1
      else BLKSZ
    val flushFailed = hadFlush and (effOutcome != "ok")
    val nextBacking =
      if (not(hadFlush)) mal.backing
      else if (effOutcome == "ok") writeBlock(mal.backing, mal.cacheAddr, mal.cacheBuf)
      else if (effOutcome == "erase_err") mal.backing
      else if (effOutcome == "write_err") setRange(mal.backing, mal.cacheAddr, BLKSZ, VAL_ERASED)
      else setRange(setRange(mal.backing, mal.cacheAddr, BLKSZ, VAL_ERASED), mal.cacheAddr, BLKSZ - 1, mal.cacheBuf[0])
    val nextRef =
      if (flushFailed) nextBacking
      else mal.refMem
    val skipCleanFree =
      (MODE == "fini_no_flush_clear" or MODE == "fini_clean_leak") and not(hadFlush)
    val nextCacheAlloc =
      if (skipCleanFree) true
      else false
    val nextAllocLive =
      if (skipCleanFree) mal.allocLive
      else if (mal.allocLive > 0) mal.allocLive - 1
      else 0
    val nextCacheValid =
      if (MODE == "fini_no_flush_clear" and hadFlush) true
      else false
    val reportedFiniRet =
      if (not(flushFailed)) 0
      else if (effOutcome == "erase_err" and MODE == "wb_ignore_erase_err") 0
      else if (effOutcome == "write_err" and MODE == "wb_ignore_write_err") 0
      else if (effOutcome == "write_short" and MODE == "wb_mask_short_write") 0
      else -1
    val opTag =
      if (not(hadFlush)) "fini_clean"
      else if (effOutcome == "ok") "fini_flush"
      else if (effOutcome == "erase_err") "fini_flush_erase_err"
      else if (effOutcome == "write_err") "fini_flush_write_err"
      else "fini_flush_write_short"
    all {
      mal.devState == "fining",
      (not(hadFlush)) implies (wbOutcome == "ok"),
      mal' = {
        ...mal,
        devState: "uninit",
        backing: nextBacking,
        refMem: nextRef,
        cacheAlloc: nextCacheAlloc,
        allocLive: nextAllocLive,
        cacheValid: nextCacheValid,
        cacheDirty: if (nextCacheValid) mal.cacheDirty else false,
        cacheAddr: if (nextCacheValid) mal.cacheAddr else 0,
        cachePos: if (nextCacheValid) mal.cachePos else 0,
        cacheBuf: if (nextCacheValid) mal.cacheBuf else ZERO_CACHE,
        inflightOp: "none",
        reqAddr: 0,
        reqSize: 0,
        reqVal: 0,
        lastWbEraseErr: eraseErr,
        lastWbWriteStarted: writeStarted,
        lastWbWriteRet: writeRet,
        lastFiniRet: reportedFiniRet,
        lastFiniFlushFailed: flushFailed,
        lastOp: opTag,
      },
    }
  }

  action malReadReq = {
    nondet addr = oneOf(PROBE_ADDRS)
    nondet sz = oneOf(PROBE_SIZES)
    val canStart =
      if (MODE == "reentry") mal.devState == "ready"
      else mal.devState == "ready" and mal.inflightOp == "none"
    val isOob = addr < 0 or addr >= CAP or sz <= 0 or addr + sz > CAP
    val isReentry = mal.inflightOp != "none"
    all {
      canStart,
      inBoundsRW(addr, sz),
      mal' = {
        ...mal,
        inflightOp: if (isOob) mal.inflightOp else "read",
        reqAddr: if (isOob) mal.reqAddr else addr,
        reqSize: if (isOob) mal.reqSize else sz,
        reqVal: 0,
        lastReadReq: 0,
        lastReadDelivered: 0,
        lastReadRet: 0,
        lastReadShort: false,
        lastReadError: false,
        lastWbEraseErr: false,
        lastWbWriteStarted: false,
        lastWbWriteRet: 0,
        lastWriteReq: 0,
        lastWriteCompleted: 0,
        lastWriteRet: 0,
        lastWriteShort: false,
        lastWriteError: false,
        lastFiniRet: 0,
        lastFiniFlushFailed: false,
        lastEraseRet: 0,
        boundsError: mal.boundsError or isOob,
        reentryError: mal.reentryError or isReentry,
        lastOp: "none",
      },
    }
  }

  action malReadDone = {
    nondet outcome = oneOf(Set("full", "short", "err"))
    val addr = mal.reqAddr
    val sz = mal.reqSize
    val preLen =
      if (not(mal.cacheValid)) sz
      else if (addr < mal.cacheAddr) min2(sz, mal.cacheAddr - addr)
      else 0
    val cStart = if (addr > mal.cacheAddr) addr else mal.cacheAddr
    val cEnd = min2(addr + sz, mal.cacheAddr + BLKSZ)
    val cacheLen =
      if (mal.cacheValid and cEnd > cStart) cEnd - cStart
      else 0
    val postStart = if (addr > mal.cacheAddr + BLKSZ) addr else mal.cacheAddr + BLKSZ
    val postLen =
      if (mal.cacheValid and addr + sz > postStart) (addr + sz) - postStart
      else 0
    val usesBackend = (preLen > 0) or (postLen > 0)
    val effOutcome = if (usesBackend) outcome else "full"
    val delivered =
      if (effOutcome == "full") sz
      else if (effOutcome == "short")
        (if (preLen > 0) preLen - 1 else cacheLen + postLen - 1)
      else
        (if (preLen > 0) 0 else cacheLen)
    val actualRet =
      if (effOutcome == "err") -1
      else delivered
    val reportedRet =
      if (MODE == "read_mask_backend_result" and usesBackend) sz
      else actualRet
    val got = readRangeFromEffective(mal, addr, delivered)
    val exp = readRangeFromRef(mal.refMem, addr, delivered)
    val spansCache = mal.cacheValid
      and addr < mal.cacheAddr + BLKSZ
      and addr + sz > mal.cacheAddr
    val crosses = spansCache and (addr < mal.cacheAddr or addr + sz > mal.cacheAddr + BLKSZ)
    val opTag =
      if (effOutcome == "err") "read_err"
      else if (effOutcome == "short") (if (crosses) "read_cross_short" else "read_short")
      else (if (crosses) "read_cross" else "read_ok")
    all {
      mal.devState == "ready",
      mal.inflightOp == "read",
      (not(usesBackend)) implies (outcome == "full"),
      mal' = {
        ...mal,
        inflightOp: "none",
        reqAddr: 0,
        reqSize: 0,
        reqVal: 0,
        readOk: mal.readOk and (got == exp),
        lastReadReq: sz,
        lastReadDelivered: delivered,
        lastReadRet: reportedRet,
        lastReadShort: effOutcome == "short",
        lastReadError: effOutcome == "err",
        lastOp: opTag,
      },
    }
  }

  action malWriteReq = {
    nondet addr = oneOf(PROBE_ADDRS)
    nondet sz = oneOf(Set(0, 1, 2))
    nondet v = oneOf(WRITE_VALS)
    val canStart =
      if (MODE == "reentry") mal.devState == "ready"
      else mal.devState == "ready" and mal.inflightOp == "none"
    val isOob = addr < 0 or addr >= CAP or sz <= 0 or addr + sz > CAP
    val isReentry = mal.inflightOp != "none"
    all {
      canStart,
      inBoundsRW(addr, sz),
      mal' = {
        ...mal,
        inflightOp: if (isOob) mal.inflightOp else "write",
        reqAddr: if (isOob) mal.reqAddr else addr,
        reqSize: if (isOob) mal.reqSize else sz,
        reqVal: if (isOob) mal.reqVal else v,
        lastReadReq: 0,
        lastReadDelivered: 0,
        lastReadRet: 0,
        lastReadShort: false,
        lastReadError: false,
        lastWbEraseErr: false,
        lastWbWriteStarted: false,
        lastWbWriteRet: 0,
        lastWriteReq: 0,
        lastWriteCompleted: 0,
        lastWriteRet: 0,
        lastWriteShort: false,
        lastWriteError: false,
        lastFiniRet: 0,
        lastFiniFlushFailed: false,
        lastEraseRet: 0,
        boundsError: mal.boundsError or isOob,
        reentryError: mal.reentryError or isReentry,
        lastOp: "none",
      },
    }
  }

  action malWriteDone = {
    nondet wbOutcome = oneOf(Set("ok", "erase_err", "write_err", "write_short"))
    val addr = mal.reqAddr
    val sz = mal.reqSize
    val v = mal.reqVal
    val nextRef = setRange(mal.refMem, addr, sz, v)
    val aligned = blkAlign(addr)
    val fullAligned = (addr % BLKSZ == 0) and (sz == BLKSZ)
    val hitSeq = mal.cacheValid and (addr == mal.cacheAddr + mal.cachePos) and (addr + sz <= mal.cacheAddr + BLKSZ)
    val doesWb =
      (hitSeq and (mal.cachePos + sz == BLKSZ))
      or (not(hitSeq) and (mal.cacheValid or fullAligned or (addr + sz >= aligned + BLKSZ)))
    val effOutcome = if (doesWb) wbOutcome else "ok"
    val evicted = not(hitSeq) and mal.cacheValid
    all {
      mal.devState == "ready",
      mal.inflightOp == "write",
      (not(doesWb)) implies (wbOutcome == "ok"),
      if (effOutcome != "ok") {
        val eraseErr = effOutcome == "erase_err"
        val writeStarted =
          if (eraseErr) (MODE == "wb_ignore_erase_err")
          else true
        val wbWriteRet =
          if (not(writeStarted)) 0
          else if (effOutcome == "write_err") -1
          else BLKSZ - 1
        val isDirectShort = (not(mal.cacheValid)) and fullAligned and (effOutcome == "write_short")
        val dropCacheBug =
          mal.cacheValid and (
            (effOutcome == "erase_err" and MODE == "wb_ignore_erase_err")
            or (effOutcome == "write_err" and MODE == "wb_ignore_write_err")
            or (effOutcome == "write_short" and MODE == "wb_mask_short_write")
          )
        val nextCacheValid = if (dropCacheBug) false else mal.cacheValid
        val nextBacking =
          if (eraseErr) mal.backing
          else if (mal.cacheValid) setRange(mal.backing, mal.cacheAddr, BLKSZ, VAL_ERASED)
          else if (isDirectShort) setRange(setRange(mal.backing, addr, BLKSZ, VAL_ERASED), addr, BLKSZ - 1, v)
          else if (fullAligned) setRange(mal.backing, addr, BLKSZ, VAL_ERASED)
          else setRange(mal.backing, aligned, BLKSZ, VAL_ERASED)
        val nextRefFail =
          if (mal.cacheValid) mal.refMem
          else nextBacking
        val completed = if (isDirectShort) BLKSZ - 1 else 0
        val actualRet = if (isDirectShort) BLKSZ - 1 else -1
        val reportedRet =
          if (effOutcome == "erase_err" and MODE == "wb_ignore_erase_err") sz
          else if (effOutcome == "write_err" and MODE == "wb_ignore_write_err") sz
          else if (effOutcome == "write_short" and MODE == "wb_mask_short_write") sz
          else actualRet
        val opTag =
          if (effOutcome == "erase_err") "wb_erase_err"
          else if (effOutcome == "write_err") "wb_write_err"
          else "wb_write_short"
        mal' = {
          ...mal,
          backing: nextBacking,
          refMem: nextRefFail,
          cacheValid: nextCacheValid,
          cacheDirty: if (nextCacheValid) mal.cacheDirty else false,
          cacheAddr: if (nextCacheValid) mal.cacheAddr else 0,
          cachePos: if (nextCacheValid) mal.cachePos else 0,
          cacheBuf: if (nextCacheValid) mal.cacheBuf else ZERO_CACHE,
          inflightOp: "none",
          reqAddr: 0,
          reqSize: 0,
          reqVal: 0,
          lastWbEraseErr: eraseErr,
          lastWbWriteStarted: writeStarted,
          lastWbWriteRet: wbWriteRet,
          lastWriteReq: sz,
          lastWriteCompleted: completed,
          lastWriteRet: reportedRet,
          lastWriteShort: isDirectShort,
          lastWriteError: not(isDirectShort),
          lastOp: opTag,
        }
      } else if (hitSeq) {
        val newBuf = patchCache(mal.cacheBuf, mal.cachePos, sz, v)
        val newPos = mal.cachePos + sz
        if (newPos == BLKSZ) {
          val flushedBacking = writeBlock(mal.backing, mal.cacheAddr, newBuf)
          mal' = {
            ...mal,
            backing: flushedBacking,
            refMem: nextRef,
            cacheValid: false,
            cacheDirty: false,
            cacheAddr: 0,
            cachePos: 0,
            cacheBuf: ZERO_CACHE,
            inflightOp: "none",
            reqAddr: 0,
            reqSize: 0,
            reqVal: 0,
            lastWbEraseErr: false,
            lastWbWriteStarted: true,
            lastWbWriteRet: BLKSZ,
            lastWriteReq: sz,
            lastWriteCompleted: sz,
            lastWriteRet: sz,
            lastWriteShort: false,
            lastWriteError: false,
            lastOp: "write_full_flush",
          }
        } else {
          mal' = {
            ...mal,
            refMem: nextRef,
            cacheBuf: newBuf,
            cachePos: newPos,
            cacheDirty: true,
            inflightOp: "none",
            reqAddr: 0,
            reqSize: 0,
            reqVal: 0,
            lastWriteReq: sz,
            lastWriteCompleted: sz,
            lastWriteRet: sz,
            lastWriteShort: false,
            lastWriteError: false,
            lastOp: "write_cached",
          }
        }
      } else {
        val afterEvict =
          if (mal.cacheValid and MODE != "evict_no_writeback")
            writeBlock(mal.backing, mal.cacheAddr, mal.cacheBuf)
          else
            mal.backing
        if (fullAligned) {
          val afterDirect = setRange(afterEvict, addr, sz, v)
          mal' = {
            ...mal,
            backing: afterDirect,
            refMem: nextRef,
            cacheValid: false,
            cacheDirty: false,
            cacheAddr: 0,
            cachePos: 0,
            cacheBuf: ZERO_CACHE,
            inflightOp: "none",
            reqAddr: 0,
            reqSize: 0,
            reqVal: 0,
            lastWbEraseErr: false,
            lastWbWriteStarted: true,
            lastWbWriteRet: BLKSZ,
            lastWriteReq: sz,
            lastWriteCompleted: sz,
            lastWriteRet: sz,
            lastWriteShort: false,
            lastWriteError: false,
            lastOp: if (evicted) "write_evict" else "write_direct",
          }
        } else if (addr + sz <= aligned + BLKSZ) {
          val loaded = readBlock(afterEvict, aligned)
          val off = addr - aligned
          val patched = patchCache(loaded, off, sz, v)
          val newPos = off + sz
          if (newPos == BLKSZ) {
            val afterFlush = writeBlock(afterEvict, aligned, patched)
            mal' = {
              ...mal,
              backing: afterFlush,
              refMem: nextRef,
              cacheValid: false,
              cacheDirty: false,
              cacheAddr: 0,
              cachePos: 0,
              cacheBuf: ZERO_CACHE,
              inflightOp: "none",
              reqAddr: 0,
              reqSize: 0,
              reqVal: 0,
              lastWbEraseErr: false,
              lastWbWriteStarted: true,
              lastWbWriteRet: BLKSZ,
              lastWriteReq: sz,
              lastWriteCompleted: sz,
              lastWriteRet: sz,
              lastWriteShort: false,
              lastWriteError: false,
              lastOp: if (evicted) "write_evict" else "write_full_flush",
            }
          } else {
            mal' = {
              ...mal,
              backing: afterEvict,
              refMem: nextRef,
              cacheValid: true,
              cacheDirty: true,
              cacheAddr: aligned,
              cachePos: newPos,
              cacheBuf: patched,
              inflightOp: "none",
              reqAddr: 0,
              reqSize: 0,
              reqVal: 0,
              lastWbEraseErr: false,
              lastWbWriteStarted: evicted,
              lastWbWriteRet: if (evicted) BLKSZ else 0,
              lastWriteReq: sz,
              lastWriteCompleted: sz,
              lastWriteRet: sz,
              lastWriteShort: false,
              lastWriteError: false,
              lastOp: if (evicted) "write_evict" else "write_cached",
            }
          }
        } else {
          val firstSz = aligned + BLKSZ - addr
          val firstBlk = patchCache(readBlock(afterEvict, aligned), addr - aligned, firstSz, v)
          val afterFirst = writeBlock(afterEvict, aligned, firstBlk)
          val remAddr = aligned + BLKSZ
          val remSz = sz - firstSz
          val secondLoaded = readBlock(afterFirst, remAddr)
          val secondPatched = patchCache(secondLoaded, 0, remSz, v)
          mal' = {
            ...mal,
            backing: afterFirst,
            refMem: nextRef,
            cacheValid: true,
            cacheDirty: true,
            cacheAddr: remAddr,
            cachePos: remSz,
            cacheBuf: secondPatched,
            inflightOp: "none",
            reqAddr: 0,
            reqSize: 0,
            reqVal: 0,
            lastWbEraseErr: false,
            lastWbWriteStarted: true,
            lastWbWriteRet: BLKSZ,
            lastWriteReq: sz,
            lastWriteCompleted: sz,
            lastWriteRet: sz,
            lastWriteShort: false,
            lastWriteError: false,
            lastOp: if (evicted) "write_evict" else "write_cross",
          }
        }
      }
    }
  }

  action malEraseReq = {
    nondet addr = oneOf(BLOCK_ADDRS)
    nondet sz = oneOf(Set(0, 2, 4))
    val canStart =
      if (MODE == "reentry") mal.devState == "ready"
      else mal.devState == "ready" and mal.inflightOp == "none"
    val isReentry = mal.inflightOp != "none"
    all {
      canStart,
      inBoundsErase(addr, sz),
      mal' = {
        ...mal,
        inflightOp: "erase",
        reqAddr: addr,
        reqSize: sz,
        reqVal: 0,
        lastReadReq: 0,
        lastReadDelivered: 0,
        lastReadRet: 0,
        lastReadShort: false,
        lastReadError: false,
        lastWbEraseErr: false,
        lastWbWriteStarted: false,
        lastWbWriteRet: 0,
        lastWriteReq: 0,
        lastWriteCompleted: 0,
        lastWriteRet: 0,
        lastWriteShort: false,
        lastWriteError: false,
        lastFiniRet: 0,
        lastFiniFlushFailed: false,
        lastEraseRet: 0,
        reentryError: mal.reentryError or isReentry,
        lastOp: "none",
      },
    }
  }

  action malEraseDone = {
    nondet eraseOk = oneOf(Bool)
    val eAddr = mal.reqAddr
    val eSize = mal.reqSize
    val effSize = if (eSize == 0) CAP - eAddr else eSize
    val overlaps = mal.cacheValid and eraseOverlapsCache(eAddr, eSize, mal.cacheAddr)
    val nextBacking =
      if (eraseOk) setRange(mal.backing, eAddr, effSize, VAL_ERASED)
      else mal.backing
    val nextRef =
      if (eraseOk) setRange(mal.refMem, eAddr, effSize, VAL_ERASED)
      else mal.refMem
    val invalidate =
      if (eraseOk) {
        if (MODE == "erase_stale_cache")
          mal.cacheValid and (eAddr == mal.cacheAddr)
        else
          overlaps
      } else {
        if (MODE == "erase_early_invalidate")
          overlaps
        else
          false
      }
    val nextCacheValid = mal.cacheValid and not(invalidate)
    val opTag =
      if (eraseOk) {
        if (eSize == 0) "erase_all" else (if (overlaps) "erase_hit" else "erase_ok")
      } else {
        if (overlaps) "erase_err_keep_cache" else "erase_err"
      }
    all {
      mal.devState == "ready",
      mal.inflightOp == "erase",
      mal' = {
        ...mal,
        backing: nextBacking,
        refMem: nextRef,
        cacheValid: nextCacheValid,
        cacheDirty: if (nextCacheValid) mal.cacheDirty else false,
        cacheAddr: if (nextCacheValid) mal.cacheAddr else 0,
        cachePos: if (nextCacheValid) mal.cachePos else 0,
        cacheBuf: if (nextCacheValid) mal.cacheBuf else ZERO_CACHE,
        inflightOp: "none",
        reqAddr: 0,
        reqSize: 0,
        reqVal: 0,
        lastEraseRet: if (eraseOk) 0 else -1,
        lastOp: opTag,
      },
    }
  }

  action step = any {
    malInitReq,
    malInitDone,
    malFiniReq,
    malFiniDone,
    malReadReq,
    malReadDone,
    malWriteReq,
    malWriteDone,
    malEraseReq,
    malEraseDone,
  }

  val invTypeOk = all {
    mal.devState.in(Set("uninit", "initing", "ready", "fining")),
    mal.inflightOp.in(Set("none", "read", "write", "erase", "flush")),
    mal.backing.length() == CAP,
    mal.refMem.length() == CAP,
    mal.cacheBuf.length() == BLKSZ,
    mal.cacheAddr.in(BLOCK_ADDRS),
    mal.cachePos >= 0 and mal.cachePos <= BLKSZ,
  }

  val invCacheLifecycle = all {
    (mal.devState == "uninit" or mal.devState == "initing") implies (not(mal.cacheAlloc) and mal.allocLive == 0 and not(mal.cacheValid)),
    mal.cacheValid implies mal.cacheAlloc,
    not(mal.cacheValid) implies (not(mal.cacheDirty) and mal.cacheAddr == 0 and mal.cachePos == 0 and mal.cacheBuf == ZERO_CACHE),
    (mal.devState == "ready" or mal.devState == "fining") implies (mal.cacheAlloc and mal.allocLive == 1),
    mal.cacheValid implies (mal.cachePos >= 0 and mal.cachePos < BLKSZ),
  }

  val invSingleInflight = all {
    not(mal.reentryError),
    (mal.devState == "uninit" or mal.devState == "initing") implies mal.inflightOp == "none",
    (mal.devState == "fining") implies (mal.inflightOp == "none" or mal.inflightOp == "flush"),
    (mal.inflightOp == "flush") implies (mal.devState == "fining" and mal.cacheValid),
    (mal.inflightOp == "none") implies (mal.reqAddr == 0 and mal.reqSize == 0 and mal.reqVal == 0),
  }

  val invBoundsSafety = all {
    not(mal.boundsError),
    not(mal.alignError),
    (mal.inflightOp == "read" or mal.inflightOp == "write") implies (
      mal.reqAddr >= 0 and mal.reqAddr < CAP and mal.reqSize > 0 and mal.reqAddr + mal.reqSize <= CAP
    ),
    (mal.inflightOp == "erase") implies inBoundsErase(mal.reqAddr, mal.reqSize),
  }

  val invCacheCoherence = all {
    mal.readOk,
    effectiveMem(mal) == mal.refMem,
  }

  val invReadCompletion = all {
    mal.lastReadReq >= 0,
    mal.lastReadDelivered >= 0 and mal.lastReadDelivered <= mal.lastReadReq,
    mal.lastReadRet <= mal.lastReadReq,
    (mal.lastReadRet >= 0) implies (mal.lastReadRet == mal.lastReadDelivered),
    mal.lastReadError implies (mal.lastReadRet < 0),
    mal.lastReadShort implies (
      mal.lastReadRet >= 0 and mal.lastReadRet == mal.lastReadDelivered and mal.lastReadRet < mal.lastReadReq
    ),
  }

  val invWritebackCompletion = all {
    mal.lastWbEraseErr implies not(mal.lastWbWriteStarted),
    mal.lastWriteReq >= 0,
    mal.lastWriteCompleted >= 0 and mal.lastWriteCompleted <= mal.lastWriteReq,
    mal.lastWriteRet <= mal.lastWriteReq,
    (mal.lastWriteRet >= 0) implies (mal.lastWriteRet == mal.lastWriteCompleted),
    mal.lastWriteError implies (mal.lastWriteRet < 0),
    mal.lastWriteShort implies (
      mal.lastWriteRet >= 0 and mal.lastWriteRet == mal.lastWriteCompleted and mal.lastWriteRet < mal.lastWriteReq
    ),
    mal.lastFiniFlushFailed implies (mal.lastFiniRet < 0),
    (not(mal.lastFiniFlushFailed) and mal.lastOp.in(Set("fini_clean", "fini_flush"))) implies (mal.lastFiniRet == 0),
  }

  val invAll = all {
    invTypeOk,
    invCacheLifecycle,
    invSingleInflight,
    invBoundsSafety,
    invCacheCoherence,
    invReadCompletion,
    invWritebackCompletion,
  }

  action initInductive = {
    nondet devState = oneOf(Set("uninit", "initing", "ready", "fining"))
    nondet b0 = oneOf(ALL_VALS)
    nondet b1 = oneOf(ALL_VALS)
    nondet b2 = oneOf(ALL_VALS)
    nondet b3 = oneOf(ALL_VALS)
    nondet cacheValid = oneOf(Bool)
    nondet cacheAddr = oneOf(BLOCK_ADDRS)
    nondet cachePos = oneOf(Set(0, 1))
    nondet c0 = oneOf(ALL_VALS)
    nondet c1 = oneOf(ALL_VALS)
    nondet inflightOp = oneOf(Set("none", "read", "write", "erase", "flush"))
    nondet reqAddr = oneOf(VALID_ADDRS)
    nondet reqSize = oneOf(Set(0, 1, 2, 3, 4))
    nondet reqVal = oneOf(WRITE_VALS)
    val backing = [b0, b1, b2, b3]
    val cValid = (devState == "ready" or devState == "fining") and cacheValid
    val cAlloc = (devState == "ready" or devState == "fining")
    val cAddr = if (cValid) cacheAddr else 0
    val cPos = if (cValid) cachePos else 0
    val cBuf = if (cValid) [c0, c1] else ZERO_CACHE
    val eff = range(0, CAP).foldl([], (acc, i) =>
      acc.append(if (cValid and i >= cAddr and i < cAddr + BLKSZ) cBuf[i - cAddr] else backing[i]))
    val rAddr = if (inflightOp == "none" or inflightOp == "flush") 0 else reqAddr
    val rSize = if (inflightOp == "none" or inflightOp == "flush") 0 else reqSize
    val rVal = if (inflightOp == "write") reqVal else 0
    val candidate: MalState = {
      devState: devState,
      backing: backing,
      refMem: eff,
      cacheAlloc: cAlloc,
      allocLive: if (cAlloc) 1 else 0,
      cacheValid: cValid,
      cacheDirty: cValid,
      cacheAddr: cAddr,
      cachePos: cPos,
      cacheBuf: cBuf,
      inflightOp: inflightOp,
      reqAddr: rAddr,
      reqSize: rSize,
      reqVal: rVal,
      readOk: true,
      lastReadReq: 0,
      lastReadDelivered: 0,
      lastReadRet: 0,
      lastReadShort: false,
      lastReadError: false,
      lastWbEraseErr: false,
      lastWbWriteStarted: false,
      lastWbWriteRet: 0,
      lastWriteReq: 0,
      lastWriteCompleted: 0,
      lastWriteRet: 0,
      lastWriteShort: false,
      lastWriteError: false,
      lastFiniRet: 0,
      lastFiniFlushFailed: false,
      lastEraseRet: 0,
      boundsError: false,
      alignError: false,
      reentryError: false,
      lastOp: "none",
    }
    all {
      (devState == "uninit" or devState == "initing") implies inflightOp == "none",
      (devState == "fining") implies (inflightOp == (if (cValid) "flush" else "none")),
      (devState == "ready") implies inflightOp != "flush",
      (inflightOp == "read") implies (rAddr >= 0 and rAddr < CAP and rSize > 0 and rAddr + rSize <= CAP),
      (inflightOp == "write") implies (rAddr >= 0 and rAddr < CAP and rSize > 0 and rSize <= 2 and rAddr + rSize <= CAP),
      (inflightOp == "erase") implies (rAddr.in(BLOCK_ADDRS) and rSize.in(Set(0, 2, 4)) and inBoundsErase(rAddr, rSize)),
      mal' = candidate,
    }
  }

  val witnessCacheEvictWriteback =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "write_evict"
  val witnessCrossBlockRead =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "read_cross" and mal.readOk
  val witnessEraseInvalidatesCache =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "erase_hit" and not(mal.cacheValid)
  val witnessFiniFlush =
    mal.devState == "uninit" and mal.inflightOp == "none" and mal.lastOp == "fini_flush" and not(mal.cacheAlloc)
  val witnessZeroEraseAll =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "erase_all" and mal.backing == [2, 2, 2, 2]
  val witnessReadShort =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "read_short" and mal.lastReadShort and mal.lastReadRet == mal.lastReadDelivered and mal.lastReadRet < mal.lastReadReq and mal.readOk
  val witnessReadError =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "read_err" and mal.lastReadError and mal.lastReadRet < 0 and mal.readOk
  val witnessReadCrossShort =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "read_cross_short" and mal.lastReadShort and mal.lastReadRet == mal.lastReadDelivered and mal.lastReadRet > 0 and mal.lastReadRet < mal.lastReadReq and mal.readOk
  val witnessFiniClean =
    mal.devState == "uninit" and mal.inflightOp == "none" and mal.lastOp == "fini_clean" and not(mal.cacheAlloc) and mal.allocLive == 0 and mal.lastFiniRet == 0 and not(mal.lastWbWriteStarted)
  val witnessWritebackEraseErr =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "wb_erase_err" and mal.lastWbEraseErr and not(mal.lastWbWriteStarted) and mal.lastWriteRet < 0 and mal.cacheValid
  val witnessWritebackWriteErr =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "wb_write_err" and mal.lastWbWriteStarted and mal.lastWbWriteRet < 0 and mal.lastWriteRet < 0 and mal.cacheValid
  val witnessWritebackWriteShort =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "wb_write_short" and mal.lastWbWriteStarted and mal.lastWriteShort and mal.lastWriteRet == mal.lastWriteCompleted and mal.lastWriteRet < mal.lastWriteReq
  val witnessEraseFailKeepsCache =
    mal.devState == "ready" and mal.inflightOp == "none" and mal.lastOp == "erase_err_keep_cache" and mal.lastEraseRet < 0 and mal.cacheValid and mal.cacheDirty and mal.readOk

  val notWitnessCacheEvictWriteback = not(witnessCacheEvictWriteback)
  val notWitnessCrossBlockRead = not(witnessCrossBlockRead)
  val notWitnessEraseInvalidatesCache = not(witnessEraseInvalidatesCache)
  val notWitnessFiniFlush = not(witnessFiniFlush)
  val notWitnessZeroEraseAll = not(witnessZeroEraseAll)
  val notWitnessReadShort = not(witnessReadShort)
  val notWitnessReadError = not(witnessReadError)
  val notWitnessReadCrossShort = not(witnessReadCrossShort)
  val notWitnessFiniClean = not(witnessFiniClean)
  val notWitnessWritebackEraseErr = not(witnessWritebackEraseErr)
  val notWitnessWritebackWriteErr = not(witnessWritebackWriteErr)
  val notWitnessWritebackWriteShort = not(witnessWritebackWriteShort)
  val notWitnessEraseFailKeepsCache = not(witnessEraseFailKeepsCache)

  temporal propInitTerminates =
    malInitDone.weakFair(vars) implies
      always((mal.devState == "initing") implies eventually(mal.devState == "ready" or mal.devState == "uninit"))

  temporal propFiniTerminates =
    malFiniDone.weakFair(vars) implies
      always((mal.devState == "fining") implies eventually(mal.devState == "uninit" and not(mal.cacheAlloc)))

  temporal propReadTerminates =
    malReadDone.weakFair(vars) implies
      always((mal.inflightOp == "read") implies eventually(mal.inflightOp == "none"))

  temporal propWriteTerminates =
    malWriteDone.weakFair(vars) implies
      always((mal.inflightOp == "write") implies eventually(mal.inflightOp == "none"))

  temporal propEraseTerminates =
    malEraseDone.weakFair(vars) implies
      always((mal.inflightOp == "erase") implies eventually(mal.inflightOp == "none"))
}

module vsf_mal {
  import vsf_mal_core(MODE = "contract").*
}

module vsf_mal_mut_addr_overflow {
  import vsf_mal_core(MODE = "addr_overflow").*
}

module vsf_mal_mut_reentry {
  import vsf_mal_core(MODE = "reentry").*
}

module vsf_mal_mut_erase_stale_cache {
  import vsf_mal_core(MODE = "erase_stale_cache").*
}

module vsf_mal_mut_fini_no_flush_clear {
  import vsf_mal_core(MODE = "fini_no_flush_clear").*
}

module vsf_mal_mut_evict_no_writeback {
  import vsf_mal_core(MODE = "evict_no_writeback").*
}

module vsf_mal_mut_read_mask_backend_result {
  import vsf_mal_core(MODE = "read_mask_backend_result").*
}

module vsf_mal_mut_fini_clean_leak {
  import vsf_mal_core(MODE = "fini_clean_leak").*
}

module vsf_mal_mut_wb_ignore_erase_err {
  import vsf_mal_core(MODE = "wb_ignore_erase_err").*
}

module vsf_mal_mut_wb_ignore_write_err {
  import vsf_mal_core(MODE = "wb_ignore_write_err").*
}

module vsf_mal_mut_wb_mask_short_write {
  import vsf_mal_core(MODE = "wb_mask_short_write").*
}

module vsf_mal_mut_erase_early_invalidate {
  import vsf_mal_core(MODE = "erase_early_invalidate").*
}
