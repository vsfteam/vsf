module vsf_heap_intervals {
  type AbsInterval = {
    base: int,
    reqSize: int,
    align: int,
    contentLen: int,
  }

  pure def heapStepAllows(before: Set[AbsInterval], after: Set[AbsInterval]): bool = {
    val added = after.exclude(before)
    val removed = before.exclude(after)
    any {
      before == after,
      removed.size() == 0 and added.size() == 1
        and added.forall(a => a.contentLen == a.reqSize),
      removed.size() == 1 and added.size() == 0,
      removed.size() == 1 and added.size() == 1
        and removed.forall(old => added.forall(a =>
          a.align == old.align
            and a.contentLen == (if (a.reqSize < old.reqSize) a.reqSize else old.reqSize)
        )),
    }
  }
}

module vsf_heap_core {
  import vsf_heap_intervals.*
  const HEAP_SIZE: int
  const MAX_BLOCKS: int
  const REQ_SIZES: Set[int]
  const ALIGN_SET: Set[int]

  pure val MCB_ALIGN = 2
  pure val HDR_SIZE = 3
  pure val MIN_BLK_SIZE = 4
  pure val SENTINEL_SIZE = 4
  pure val FREELIST_NUM = 3

  type Block = {
    addr: int,
    nextOff: int,
    prevOff: int,
    isFree: bool,
    bucket: int,
    bufOff: int,
    reqSize: int,
    align: int,
    contentLen: int,
    magicOk: bool,
  }

  type FitPlan = {
    ok: bool,
    bufOff: int,
    frontSize: int,
  }

  type HeapState = {
    blocks: List[Block],
    sentinelPrev: int,
    freelists: List[Set[int]],
    usedSize: int,
    maxUsedSize: int,
    absAllocs: Set[AbsInterval],
    lastOpOk: bool,
    lastLivenessOk: bool,
  }

  var cfgMutant: str
  var cfgTrackWatermark: bool
  var blocks: List[Block]
  var sentinelPrev: int
  var freelists: List[Set[int]]
  var allSize: int
  var usedSize: int
  var maxUsedSize: int
  var absAllocs: Set[AbsInterval]
  var lastOpOk: bool
  var lastLivenessOk: bool

  val vars = (cfgMutant, cfgTrackWatermark, blocks, sentinelPrev, freelists,
    allSize, usedSize, maxUsedSize, absAllocs, lastOpOk, lastLivenessOk)

  pure def maxInt(a: int, b: int): int = if (a > b) a else b
  pure def minInt(a: int, b: int): int = if (a < b) a else b

  pure def blkSize(b: Block): int = b.nextOff * MCB_ALIGN

  pure def alignUp(x: int, a: int): int = {
    val unit = maxInt(a, 1)
    val rem = x % unit
    if (rem == 0) x else x + (unit - rem)
  }

  pure def alignDown(x: int, a: int): int =
    x - (x % maxInt(a, 1))

  pure def unalignedSize(addr: int, a: int): int = alignUp(addr, a) - addr

  pure def getMcbAddr(bufAddr: int): int =
    alignDown(bufAddr - HDR_SIZE, MCB_ALIGN)

  pure def bucketOf(sz: int, isAlloc: bool): int =
    if (isAlloc) {
      if (sz <= 4) 0
      else if (sz <= 8) 1
      else 2
    } else {
      if (sz < 8) 0
      else if (sz < 16) 1
      else 2
    }

  pure def insertBucket(sz: int, mut: str): int = {
    val b = bucketOf(sz, false)
    if (mut == "m3_wrong_bucket") (b + 1) % FREELIST_NUM else b
  }

  pure def flAdd(fl: List[Set[int]], b: int, addr: int): List[Set[int]] =
    fl.replaceAt(b, fl[b].union(Set(addr)))

  pure def flRemove(fl: List[Set[int]], b: int, addr: int): List[Set[int]] =
    fl.replaceAt(b, fl[b].exclude(Set(addr)))

  pure def flContains(fl: List[Set[int]], b: int, addr: int): bool =
    fl[b].contains(addr)

  pure def flAllAddrs(fl: List[Set[int]]): Set[int] =
    range(0, FREELIST_NUM).foldl(Set(), (acc, b) => acc.union(fl[b]))

  pure def listSlice(blks: List[Block], fromIdx: int, toIdx: int): List[Block] =
    range(0, MAX_BLOCKS).foldl([], (acc, i) =>
      if (i >= fromIdx and i < toIdx and i < blks.length()) acc.append(blks[i]) else acc
    )

  pure def findIndexByAddr(blks: List[Block], addr: int): int =
    range(0, MAX_BLOCKS).foldl(-1, (acc, i) =>
      if (i < blks.length() and blks[i].addr == addr) i else acc
    )

  pure def computeFit(b: Block, req: int, al: int, mut: str): FitPlan = {
    val totalSz = blkSize(b)
    val baseBuf = b.addr + HDR_SIZE
    val u0 = if (mut == "m5_bad_align") 0 else unalignedSize(baseBuf, al)
    val initBuf = baseBuf + u0
    val finalBuf =
      if (al <= 1 or mut == "m5_bad_align") initBuf
      else {
        range(0, 4).foldl(initBuf, (curBuf, _) => {
          val mcbNew = getMcbAddr(curBuf)
          val margin = mcbNew - b.addr
          if (margin > 0 and margin <= HDR_SIZE) curBuf + al else curBuf
        })
      }
    val mcbNew = getMcbAddr(finalBuf)
    val margin = mcbNew - b.addr
    val fits =
      b.isFree
      and finalBuf + req <= b.addr + totalSz
      and (margin == 0 or margin > HDR_SIZE)
    {
      ok: fits,
      bufOff: finalBuf - mcbNew,
      frontSize: margin,
    }
  }

  pure def worstCaseBlockSize(req: int, al: int): int =
    if (al <= 1) alignUp(HDR_SIZE + req, MCB_ALIGN)
    else if (al <= MCB_ALIGN) alignUp(HDR_SIZE + (al - 1) + req, MCB_ALIGN)
    else alignUp(HDR_SIZE + 7 + req, MCB_ALIGN)

  pure def searchOrderBuckets(req: int, al: int, mut: str): List[int] = {
    val fitSz = alignUp(HDR_SIZE + req, MCB_ALIGN)
    val fastArg = HDR_SIZE + al - 1 + req
    val bFast = bucketOf(fastArg, true)
    val bFit = bucketOf(fitSz, false)
    val pass1 = range(0, FREELIST_NUM).foldl([], (acc, k) => if (k >= bFast) acc.append(k) else acc)
    val pass2 =
      if (mut == "m9_skip_fit_fallback") []
      else range(0, FREELIST_NUM).foldl([], (acc, k) => if (k >= bFit and k < bFast) acc.append(k) else acc)
    pass1.concat(pass2)
  }

  pure def findCandidateBucket(blks: List[Block], fl: List[Set[int]], req: int, al: int, mut: str): int = {
    val order = searchOrderBuckets(req, al, mut)
    range(0, FREELIST_NUM).foldl(-1, (foundB, pos) =>
      if (foundB != -1 or pos >= order.length()) foundB
      else {
        val bIdx = order[pos]
        val hasFit = fl[bIdx].exists(a => {
          val idx = findIndexByAddr(blks, a)
          idx != -1 and computeFit(blks[idx], req, al, mut).ok
        })
        if (hasFit) bIdx else -1
      }
    )
  }

  pure def candidateAddrsInBucket(blks: List[Block], fl: List[Set[int]], bIdx: int, req: int, al: int, mut: str): Set[int] =
    fl[bIdx].filter(a => {
      val idx = findIndexByAddr(blks, a)
      idx != -1 and computeFit(blks[idx], req, al, mut).ok
    })

  pure def applyTruncate(
    blks: List[Block],
    sPrev: int,
    fl: List[Set[int]],
    idx: int,
    req: int,
    coalesceNext: bool,
    mut: str
  ): { blocks: List[Block], sentinelPrev: int, freelists: List[Set[int]] } = {
    val blk = blks[idx]
    val totalSz = blkSize(blk)
    val bufEnd = alignUp(blk.addr + blk.bufOff + req, MCB_ALIGN)
    val tailSz = (blk.addr + totalSz) - bufEnd
    if (tailSz > HDR_SIZE) {
      val newBlkSz = bufEnd - blk.addr
      val newBlkOff = newBlkSz / MCB_ALIGN
      val tailOff = tailSz / MCB_ALIGN
      val allocBlk: Block = { ...blk, nextOff: newBlkOff, reqSize: req }
      val hasNext = idx + 1 < blks.length()
      if (coalesceNext and hasNext and blks[idx + 1].isFree) {
        val nxt = blks[idx + 1]
        val fl1 = flRemove(fl, nxt.bucket, nxt.addr)
        val mergedOff = tailOff + nxt.nextOff
        val mergedSz = mergedOff * MCB_ALIGN
        val mergedBkt = insertBucket(mergedSz, mut)
        val tailBlk: Block = {
          addr: bufEnd,
          nextOff: mergedOff,
          prevOff: newBlkOff,
          isFree: true,
          bucket: mergedBkt,
          bufOff: 0,
          reqSize: 0,
          align: 0,
          contentLen: 0,
          magicOk: true,
        }
        val fl2 = flAdd(fl1, mergedBkt, bufEnd)
        val prefix = listSlice(blks, 0, idx).append(allocBlk).append(tailBlk)
        val rest = listSlice(blks, idx + 2, blks.length())
        if (rest.length() > 0) {
          val afterBlk = if (mut == "m4_no_update_prev") rest[0] else { ...rest[0], prevOff: mergedOff }
          val restUpd = rest.replaceAt(0, afterBlk)
          { blocks: prefix.concat(restUpd), sentinelPrev: sPrev, freelists: fl2 }
        } else {
          val newSPrev = if (mut == "m4_no_update_prev") sPrev else mergedOff
          { blocks: prefix, sentinelPrev: newSPrev, freelists: fl2 }
        }
      } else {
        val tailBkt = insertBucket(tailSz, mut)
        val tailBlk: Block = {
          addr: bufEnd,
          nextOff: tailOff,
          prevOff: newBlkOff,
          isFree: true,
          bucket: tailBkt,
          bufOff: 0,
          reqSize: 0,
          align: 0,
          contentLen: 0,
          magicOk: true,
        }
        val fl1 = flAdd(fl, tailBkt, bufEnd)
        val prefix = listSlice(blks, 0, idx).append(allocBlk).append(tailBlk)
        val rest = listSlice(blks, idx + 1, blks.length())
        if (rest.length() > 0) {
          val nxtBlk = if (mut == "m4_no_update_prev") rest[0] else { ...rest[0], prevOff: tailOff }
          val restUpd = rest.replaceAt(0, nxtBlk)
          { blocks: prefix.concat(restUpd), sentinelPrev: sPrev, freelists: fl1 }
        } else {
          val newSPrev = if (mut == "m4_no_update_prev") sPrev else tailOff
          { blocks: prefix, sentinelPrev: newSPrev, freelists: fl1 }
        }
      }
    } else {
      val allocBlk: Block = { ...blk, reqSize: req }
      { blocks: blks.replaceAt(idx, allocBlk), sentinelPrev: sPrev, freelists: fl }
    }
  }

  pure def doAllocFromBlock(
    st: HeapState,
    idx: int,
    req: int,
    al: int,
    contentLen: int,
    trackWm: bool,
    mut: str
  ): { state: HeapState, bufAddr: int } = {
    val blk = st.blocks[idx]
    val plan = computeFit(blk, req, al, mut)
    val fl0 = flRemove(st.freelists, blk.bucket, blk.addr)
    if (plan.frontSize == 0) {
      val allocBlk: Block = {
        addr: blk.addr,
        nextOff: blk.nextOff,
        prevOff: blk.prevOff,
        isFree: false,
        bucket: -1,
        bufOff: plan.bufOff,
        reqSize: req,
        align: al,
        contentLen: contentLen,
        magicOk: true,
      }
      val blks1 = st.blocks.replaceAt(idx, allocBlk)
      val tr = applyTruncate(blks1, st.sentinelPrev, fl0, idx, req, true, mut)
      val finalBlk = tr.blocks[idx]
      val newUsed = st.usedSize + blkSize(finalBlk)
      val newMax = if (trackWm) maxInt(st.maxUsedSize, newUsed) else newUsed
      val bufAddr = finalBlk.addr + finalBlk.bufOff
      val newIv: AbsInterval = { base: bufAddr, reqSize: req, align: al, contentLen: contentLen }
      {
        state: {
          blocks: tr.blocks,
          sentinelPrev: tr.sentinelPrev,
          freelists: tr.freelists,
          usedSize: newUsed,
          maxUsedSize: newMax,
          absAllocs: st.absAllocs.union(Set(newIv)),
          lastOpOk: true,
          lastLivenessOk: true,
        },
        bufAddr: bufAddr,
      }
    } else {
      val frontOff = plan.frontSize / MCB_ALIGN
      val remOff = blk.nextOff - frontOff
      val frontBkt =
        if (mut == "m10_keep_old_front_bucket") blk.bucket else insertBucket(plan.frontSize, mut)
      val frontBlk: Block = {
        addr: blk.addr,
        nextOff: frontOff,
        prevOff: blk.prevOff,
        isFree: true,
        bucket: frontBkt,
        bufOff: 0,
        reqSize: 0,
        align: 0,
        contentLen: 0,
        magicOk: true,
      }
      val fl1 = flAdd(fl0, frontBkt, blk.addr)
      val newAddr = blk.addr + plan.frontSize
      val allocBlk: Block = {
        addr: newAddr,
        nextOff: remOff,
        prevOff: frontOff,
        isFree: false,
        bucket: -1,
        bufOff: plan.bufOff,
        reqSize: req,
        align: al,
        contentLen: contentLen,
        magicOk: true,
      }
      val prefix = listSlice(st.blocks, 0, idx).append(frontBlk).append(allocBlk)
      val rest = listSlice(st.blocks, idx + 1, st.blocks.length())
      val blks1 =
        if (rest.length() > 0) {
          val nxtUpd = if (mut == "m4_no_update_prev") rest[0] else { ...rest[0], prevOff: remOff }
          prefix.concat(rest.replaceAt(0, nxtUpd))
        } else {
          prefix
        }
      val sPrev1 =
        if (rest.length() == 0 and mut != "m4_no_update_prev") remOff else st.sentinelPrev
      val tr = applyTruncate(blks1, sPrev1, fl1, idx + 1, req, true, mut)
      val finalBlk = tr.blocks[idx + 1]
      val newUsed = st.usedSize + blkSize(finalBlk)
      val newMax = if (trackWm) maxInt(st.maxUsedSize, newUsed) else newUsed
      val bufAddr = finalBlk.addr + finalBlk.bufOff
      val newIv: AbsInterval = { base: bufAddr, reqSize: req, align: al, contentLen: contentLen }
      {
        state: {
          blocks: tr.blocks,
          sentinelPrev: tr.sentinelPrev,
          freelists: tr.freelists,
          usedSize: newUsed,
          maxUsedSize: newMax,
          absAllocs: st.absAllocs.union(Set(newIv)),
          lastOpOk: true,
          lastLivenessOk: true,
        },
        bufAddr: bufAddr,
      }
    }
  }

  pure def doFreeBlock(st: HeapState, idx: int, trackWm: bool, mut: str): HeapState = {
    val blk = st.blocks[idx]
    val origSz = blkSize(blk)
    val oldBuf = blk.addr + blk.bufOff
    val mergeNext = (mut != "m2_skip_merge_next") and (idx + 1 < st.blocks.length()) and st.blocks[idx + 1].isFree
    val mergePrev = (mut != "m1_skip_merge_prev") and (idx > 0) and st.blocks[idx - 1].isFree

    val nextSzOff = if (mergeNext) st.blocks[idx + 1].nextOff else 0
    val fl1 =
      if (mergeNext) flRemove(st.freelists, st.blocks[idx + 1].bucket, st.blocks[idx + 1].addr)
      else st.freelists

    val prevSzOff = if (mergePrev) st.blocks[idx - 1].nextOff else 0
    val fl2 =
      if (mergePrev) flRemove(fl1, st.blocks[idx - 1].bucket, st.blocks[idx - 1].addr)
      else fl1

    val newAddr = if (mergePrev) st.blocks[idx - 1].addr else blk.addr
    val newPrevOff = if (mergePrev) st.blocks[idx - 1].prevOff else blk.prevOff
    val newNextOff = prevSzOff + blk.nextOff + nextSzOff
    val newSz = newNextOff * MCB_ALIGN
    val newBkt = insertBucket(newSz, mut)
    val freedBlk: Block = {
      addr: newAddr,
      nextOff: newNextOff,
      prevOff: newPrevOff,
      isFree: true,
      bucket: newBkt,
      bufOff: 0,
      reqSize: 0,
      align: 0,
      contentLen: 0,
      magicOk: true,
    }
    val fl3 = flAdd(fl2, newBkt, newAddr)
    val leftEnd = if (mergePrev) idx - 1 else idx
    val rightStart = if (mergeNext) idx + 2 else idx + 1
    val prefix = listSlice(st.blocks, 0, leftEnd).append(freedBlk)
    val rest = listSlice(st.blocks, rightStart, st.blocks.length())
    val blksNew =
      if (rest.length() > 0) {
        prefix.concat(rest.replaceAt(0, { ...rest[0], prevOff: newNextOff }))
      } else {
        prefix
      }
    val sPrevNew = if (rest.length() == 0) newNextOff else st.sentinelPrev
    val subAmt = if (mut == "m7_stats_under_sub") origSz - MCB_ALIGN else origSz
    val newUsed = st.usedSize - subAmt
    val newMax = if (trackWm) st.maxUsedSize else newUsed
    val newAbs = st.absAllocs.filter(iv => iv.base != oldBuf)
    {
      blocks: blksNew,
      sentinelPrev: sPrevNew,
      freelists: fl3,
      usedSize: newUsed,
      maxUsedSize: newMax,
      absAllocs: newAbs,
      lastOpOk: not(blk.isFree),
      lastLivenessOk: true,
    }
  }

  pure def curState(
    blks: List[Block],
    sPrev: int,
    fl: List[Set[int]],
    used: int,
    maxU: int,
    absA: Set[AbsInterval],
    opOk: bool,
    liveOk: bool
  ): HeapState = {
    blocks: blks,
    sentinelPrev: sPrev,
    freelists: fl,
    usedSize: used,
    maxUsedSize: maxU,
    absAllocs: absA,
    lastOpOk: opOk,
    lastLivenessOk: liveOk,
  }

  action assignHeap(st: HeapState): bool = all {
    cfgMutant' = cfgMutant,
    cfgTrackWatermark' = cfgTrackWatermark,
    allSize' = allSize,
    blocks' = st.blocks,
    sentinelPrev' = st.sentinelPrev,
    freelists' = st.freelists,
    usedSize' = st.usedSize,
    maxUsedSize' = st.maxUsedSize,
    absAllocs' = st.absAllocs,
    lastOpOk' = st.lastOpOk,
    lastLivenessOk' = st.lastLivenessOk,
  }

  action assignState(st: HeapState): bool =
    assignHeap({ ...st,
      lastOpOk: st.lastOpOk and heapStepAllows(concreteAllocs(blocks), concreteAllocs(st.blocks)),
    })

  val currentHeap = curState(blocks, sentinelPrev, freelists, usedSize, maxUsedSize,
    absAllocs, lastOpOk, lastLivenessOk)

  action initWith(mut: str, trackWm: bool): bool = {
    val initOff = HEAP_SIZE / MCB_ALIGN
    val initBkt = bucketOf(HEAP_SIZE, false)
    val initBlk: Block = {
      addr: 0,
      nextOff: initOff,
      prevOff: 0,
      isFree: true,
      bucket: initBkt,
      bufOff: 0,
      reqSize: 0,
      align: 0,
      contentLen: 0,
      magicOk: true,
    }
    val emptyFl = [Set(), Set(), Set()]
    all {
      cfgMutant' = mut,
      cfgTrackWatermark' = trackWm,
      blocks' = [initBlk],
      sentinelPrev' = initOff,
      freelists' = flAdd(emptyFl, initBkt, 0),
      allSize' = HEAP_SIZE + SENTINEL_SIZE,
      usedSize' = 0,
      maxUsedSize' = 0,
      absAllocs' = Set(),
      lastOpOk' = true,
      lastLivenessOk' = true,
    }
  }

  action init = initWith("clean", true)
  action initNoWm = initWith("clean", false)
  action initRealC = initWith("real_c", true)
  action initRealCShrink = initWith("real_c_shrink_only", true)
  action initRealCOom = initWith("real_c_oom_only", true)
  action initM1 = initWith("m1_skip_merge_prev", true)
  action initM2 = initWith("m2_skip_merge_next", true)
  action initM3 = initWith("m3_wrong_bucket", true)
  action initM4 = initWith("m4_no_update_prev", true)
  action initM5 = initWith("m5_bad_align", true)
  action initM6 = initWith("m6_realloc_no_split", true)
  action initM7 = initWith("m7_stats_under_sub", true)
  action initM8 = initWith("m8_double_free_no_reject", true)
  action initM9 = initWith("m9_skip_fit_fallback", true)
  action initM10 = initWith("m10_keep_old_front_bucket", true)

  action actMalloc = {
    nondet req = oneOf(REQ_SIZES)
    nondet al = oneOf(ALIGN_SET)
    mallocRequest(req, al)
  }

  action mallocRequest(req: int, al: int): bool = {
    val st = curState(blocks, sentinelPrev, freelists, usedSize, maxUsedSize, absAllocs, lastOpOk, lastLivenessOk)
    val bIdx = findCandidateBucket(blocks, freelists, req, al, cfgMutant)
    val existsFittingFree = range(0, MAX_BLOCKS).foldl(false, (acc, i) =>
      if (i < blocks.length()) (acc or computeFit(blocks[i], req, al, "clean").ok) else acc
    )
    if (bIdx != -1) {
      val cands = candidateAddrsInBucket(blocks, freelists, bIdx, req, al, cfgMutant)
      nondet chosenAddr = oneOf(cands)
      val idx = findIndexByAddr(blocks, chosenAddr)
      val res = doAllocFromBlock(st, idx, req, al, req, cfgTrackWatermark, cfgMutant)
      assignState(res.state)
    } else {
      assignState({ ...st, lastOpOk: true, lastLivenessOk: not(existsFittingFree) })
    }
  }

  action actFree = {
    val st = curState(blocks, sentinelPrev, freelists, usedSize, maxUsedSize, absAllocs, lastOpOk, lastLivenessOk)
    val validIdx = range(0, MAX_BLOCKS).foldl(Set(), (s, i) =>
      if (i < blocks.length()) s.union(Set(i)) else s
    )
    nondet idx = oneOf(validIdx)
    val blk = blocks[idx]
    if (not(blk.isFree)) {
      assignState(doFreeBlock(st, idx, cfgTrackWatermark, cfgMutant))
    } else if (cfgMutant == "m8_double_free_no_reject") {
      assignState(doFreeBlock(st, idx, cfgTrackWatermark, cfgMutant))
    } else {
      assignState({ ...st, lastOpOk: true, lastLivenessOk: true })
    }
  }

  pure def growInPlace(st: HeapState, idx: int, capacity: int, req: int): bool =
    if (idx + 1 < st.blocks.length()) {
      val successor = st.blocks[idx + 1]
      successor.isFree and capacity + blkSize(successor) >= req
    } else false

  pure def resizeInPlace(
    st: HeapState, idx: int, req: int, grow: bool, trackWm: bool, mut: str
  ): HeapState = {
    val old = st.blocks[idx]
    val buf = old.addr + old.bufOff
    val preserved = minInt(old.reqSize, req)
    val beforeTruncate =
      if (grow) {
        val successor = st.blocks[idx + 1]
        val mergedOff = old.nextOff + successor.nextOff
        val merged = { ...old, nextOff: mergedOff }
        val prefix = listSlice(st.blocks, 0, idx).append(merged)
        val rest = listSlice(st.blocks, idx + 2, st.blocks.length())
        {
          blocks: if (rest.length() == 0) prefix
            else prefix.concat(rest.replaceAt(0, { ...rest[0], prevOff: mergedOff })),
          sentinelPrev: if (rest.length() == 0) mergedOff else st.sentinelPrev,
          freelists: flRemove(st.freelists, successor.bucket, successor.addr),
        }
      } else { blocks: st.blocks, sentinelPrev: st.sentinelPrev, freelists: st.freelists }
    val coalesce = grow or (mut != "real_c" and mut != "real_c_shrink_only")
    val tr =
      if (not(grow) and mut == "m6_realloc_no_split") beforeTruncate
      else applyTruncate(beforeTruncate.blocks, beforeTruncate.sentinelPrev,
        beforeTruncate.freelists, idx, req, coalesce, mut)
    val finalBlk = { ...tr.blocks[idx], reqSize: req, contentLen: preserved }
    val used = st.usedSize - blkSize(old) + blkSize(finalBlk)
    {
      blocks: tr.blocks.replaceAt(idx, finalBlk),
      sentinelPrev: tr.sentinelPrev,
      freelists: tr.freelists,
      usedSize: used,
      maxUsedSize: if (trackWm) maxInt(st.maxUsedSize, used) else used,
      absAllocs: st.absAllocs.filter(a => a.base != buf).union(
        Set({ base: buf, reqSize: req, align: old.align, contentLen: preserved })
      ),
      lastOpOk: true,
      lastLivenessOk: true,
    }
  }

  action actRealloc = {
    val st = curState(blocks, sentinelPrev, freelists, usedSize, maxUsedSize, absAllocs, lastOpOk, lastLivenessOk)
    val allocIndices = range(0, MAX_BLOCKS).foldl(Set(), (s, i) =>
      if (i < blocks.length() and not(blocks[i].isFree)) s.union(Set(i)) else s
    )
    all {
      allocIndices.size() > 0,
      nondet idx = oneOf(allocIndices)
      nondet newReq = oneOf(REQ_SIZES)
      val blk = blocks[idx]
      val oldMcbSz = blkSize(blk)
      val memSz = oldMcbSz - blk.bufOff
      val oldBuf = blk.addr + blk.bufOff
      val preserved = minInt(blk.reqSize, newReq)
      val oomFreesOld = (cfgMutant == "real_c") or (cfgMutant == "real_c_oom_only")
      if (memSz >= newReq) {
        assignState(resizeInPlace(st, idx, newReq, false, cfgTrackWatermark, cfgMutant))
      } else if (growInPlace(st, idx, memSz, newReq)) {
        assignState(resizeInPlace(st, idx, newReq, true, cfgTrackWatermark, cfgMutant))
      } else {
        val bIdx = findCandidateBucket(blocks, freelists, newReq, blk.align, cfgMutant)
        if (bIdx != -1) {
          val cands = candidateAddrsInBucket(blocks, freelists, bIdx, newReq, blk.align, cfgMutant)
          nondet chosenAddr = oneOf(cands)
          val candIdx = findIndexByAddr(blocks, chosenAddr)
          val allocRes = doAllocFromBlock(st, candIdx, newReq, blk.align, preserved, cfgTrackWatermark, cfgMutant)
          val oldIdxAfter = findIndexByAddr(allocRes.state.blocks, blk.addr)
          val freedSt = doFreeBlock(allocRes.state, oldIdxAfter, cfgTrackWatermark, cfgMutant)
          assignState(freedSt)
        } else if (oomFreesOld) {
          val freedSt = doFreeBlock(st, idx, cfgTrackWatermark, cfgMutant)
          assignState({ ...freedSt, lastOpOk: freedSt.absAllocs == st.absAllocs })
        } else {
          assignState({ ...st, lastOpOk: true, lastLivenessOk: true })
        }
      }
    }
  }

  action step = any {
    actMalloc,
    actFree,
    actRealloc,
  }

  action releaseOne = {
    nondet idx = oneOf(0.to(MAX_BLOCKS - 1).filter(i =>
      if (i < blocks.length()) not(blocks[i].isFree) else false
    ))
    val st = curState(blocks, sentinelPrev, freelists, usedSize, maxUsedSize,
      absAllocs, lastOpOk, lastLivenessOk)
    assignState(doFreeBlock(st, idx, cfgTrackWatermark, cfgMutant))
  }

  action stutterHeap = assignState(curState(blocks, sentinelPrev, freelists, usedSize,
    maxUsedSize, absAllocs, lastOpOk, lastLivenessOk))

  action stepDrain = any { releaseOne, stutterHeap }

  val invLayout =
    blocks.length() >= 1
    and blocks.length() <= MAX_BLOCKS
    and blocks[0].addr == 0
    and range(0, MAX_BLOCKS).foldl(true, (acc, i) =>
      if (i >= blocks.length()) acc
      else {
        val b = blocks[i]
        val sz = blkSize(b)
        val nextAddrOk =
          if (i + 1 < blocks.length()) blocks[i + 1].addr == b.addr + sz
          else b.addr + sz == HEAP_SIZE
        acc
          and b.addr % MCB_ALIGN == 0
          and b.nextOff >= MIN_BLK_SIZE / MCB_ALIGN
          and sz >= MIN_BLK_SIZE
          and b.magicOk
          and nextAddrOk
      }
    )

  val invPrevNext =
    blocks.length() >= 1
    and blocks.length() <= MAX_BLOCKS
    and blocks[0].prevOff == 0
    and sentinelPrev == blocks[blocks.length() - 1].nextOff
    and range(1, MAX_BLOCKS).foldl(true, (acc, i) =>
      if (i >= blocks.length()) acc
      else (acc and blocks[i].prevOff == blocks[i - 1].nextOff)
    )

  val invNoAdjacentFree =
    range(0, MAX_BLOCKS - 1).foldl(true, (acc, i) =>
      if (i + 1 >= blocks.length()) acc
      else (acc and not(blocks[i].isFree and blocks[i + 1].isFree))
    )

  val invFreelistExact =
    freelists.length() == FREELIST_NUM
    and range(0, MAX_BLOCKS).foldl(true, (acc, i) =>
      if (i >= blocks.length()) acc
      else {
        val b = blocks[i]
        val expBkt = bucketOf(blkSize(b), false)
        if (b.isFree) {
          acc
            and b.bucket == expBkt
            and range(0, FREELIST_NUM).foldl(true, (a2, k) =>
              a2 and (flContains(freelists, k, b.addr) == (k == expBkt))
            )
        } else {
          acc
            and b.bucket == -1
            and range(0, FREELIST_NUM).foldl(true, (a2, k) =>
              a2 and not(flContains(freelists, k, b.addr))
            )
        }
      }
    )
    and flAllAddrs(freelists).forall(a => {
      val idx = findIndexByAddr(blocks, a)
      idx != -1 and blocks[idx].isFree and flContains(freelists, bucketOf(blkSize(blocks[idx]), false), a)
    })

  pure def sumAllocSize(blks: List[Block]): int =
    range(0, MAX_BLOCKS).foldl(0, (acc, i) =>
      if (i >= blks.length() or blks[i].isFree) acc else acc + blkSize(blks[i])
    )

  pure def maxFreeSize(blks: List[Block]): int =
    range(0, MAX_BLOCKS).foldl(0, (acc, i) =>
      if (i >= blks.length() or not(blks[i].isFree)) acc else maxInt(acc, blkSize(blks[i]))
    )

  pure def statsLargestFromFreelist(blks: List[Block], fl: List[Set[int]]): int =
    range(0, FREELIST_NUM).foldl(0, (acc, bIdx) => {
      val k = FREELIST_NUM - 1 - bIdx
      if (acc > 0) acc
      else fl[k].fold(0, (mx, a) => {
        val idx = findIndexByAddr(blks, a)
        if (idx == -1) mx else maxInt(mx, blkSize(blks[idx]))
      })
    })

  val invStats =
    allSize == HEAP_SIZE + SENTINEL_SIZE
    and usedSize == sumAllocSize(blocks)
    and 0 <= usedSize
    and usedSize <= maxUsedSize
    and maxUsedSize <= HEAP_SIZE
    and (cfgTrackWatermark or maxUsedSize == usedSize)
    and statsLargestFromFreelist(blocks, freelists) == maxFreeSize(blocks)

  val invAllocPayload =
    range(0, MAX_BLOCKS).foldl(true, (acc, i) =>
      if (i >= blocks.length()) acc
      else {
        val b = blocks[i]
        if (b.isFree) {
          acc and b.bufOff == 0 and b.reqSize == 0 and b.align == 0 and b.contentLen == 0
        } else {
          val bufAddr = b.addr + b.bufOff
          val alignOk = bufAddr % maxInt(b.align, 1) == 0
          val tailGap = (b.addr + blkSize(b)) - alignUp(bufAddr + b.reqSize, MCB_ALIGN)
          acc
            and ALIGN_SET.contains(b.align)
            and REQ_SIZES.contains(b.reqSize)
            and b.bufOff >= HDR_SIZE
            and b.bufOff < HDR_SIZE + MCB_ALIGN
            and b.reqSize >= 1
            and b.contentLen >= 1
            and b.contentLen <= b.reqSize
            and b.bufOff + b.reqSize <= blkSize(b)
            and alignOk
            and getMcbAddr(bufAddr) == b.addr
            and tailGap >= 0
            and tailGap <= HDR_SIZE
        }
      }
    )

  pure def concreteAllocs(blks: List[Block]): Set[AbsInterval] =
    range(0, MAX_BLOCKS).foldl(Set(), (acc, i) =>
      if (i >= blks.length() or blks[i].isFree) acc
      else acc.union(Set({
        base: blks[i].addr + blks[i].bufOff,
        reqSize: blks[i].reqSize,
        align: blks[i].align,
        contentLen: blks[i].contentLen,
      }))
    )

  val invRefinement =
    lastOpOk
    and absAllocs == concreteAllocs(blocks)
    and absAllocs.forall(iv =>
      iv.base >= HDR_SIZE
      and iv.reqSize >= 1
      and iv.base + iv.reqSize <= HEAP_SIZE
      and iv.base % maxInt(iv.align, 1) == 0
      and iv.contentLen >= 1
      and iv.contentLen <= iv.reqSize
    )
    and absAllocs.forall(a => absAllocs.forall(b =>
      a == b or (a.base + a.reqSize <= b.base) or (b.base + b.reqSize <= a.base)
    ))

  val invAllocFeasibility =
    lastLivenessOk
    and REQ_SIZES.forall(req => ALIGN_SET.forall(al => {
      val hasExactFit = range(0, MAX_BLOCKS).foldl(false, (acc, i) =>
        if (i < blocks.length()) (acc or computeFit(blocks[i], req, al, "clean").ok) else acc
      )
      val hasWorstCaseBlock = range(0, MAX_BLOCKS).foldl(false, (acc, i) =>
        if (i < blocks.length()) (acc or (blocks[i].isFree and blkSize(blocks[i]) >= worstCaseBlockSize(req, al))) else acc
      )
      val searchFinds = findCandidateBucket(blocks, freelists, req, al, cfgMutant) != -1
      (not(hasExactFit) or searchFinds)
      and (not(hasWorstCaseBlock) or searchFinds)
    }))

  val invReclaimComplete =
    not(absAllocs.size() == 0)
    or (blocks.length() == 1 and blocks[0].isFree and blkSize(blocks[0]) == HEAP_SIZE and usedSize == 0)

  invariant invAll =
    invLayout
    and invPrevNext
    and invNoAdjacentFree
    and invFreelistExact
    and invStats
    and invAllocPayload
    and invRefinement
    and invAllocFeasibility
    and invReclaimComplete

  val invInductiveClean =
    cfgMutant == "clean"
    and invAll

  temporal propDrain =
    releaseOne.weakFair(vars) implies eventually(
      blocks.length() == 1 and blocks[0].isFree and blkSize(blocks[0]) == HEAP_SIZE
    )

  val witnessAllocated = usedSize > 0
  val witnessMallocFailure = usedSize == HEAP_SIZE and REQ_SIZES.forall(req =>
    ALIGN_SET.forall(al => findCandidateBucket(blocks, freelists, req, al, cfgMutant) == -1)
  )

  val witnessFrontSplit =
    range(0, MAX_BLOCKS).foldl(false, (acc, i) =>
      if (i >= blocks.length()) acc
      else (acc or (not(blocks[i].isFree) and blocks[i].align == 4 and i > 0 and blocks[i - 1].isFree))
    )

  val witnessReclaimed =
    maxUsedSize >= 8 and usedSize == 0
}

module vsf_heap {
  import vsf_heap_core(
    HEAP_SIZE = 18,
    MAX_BLOCKS = 4,
    REQ_SIZES = Set(1, 2, 3, 5, 7, 11, 15),
    ALIGN_SET = Set(0, 1, 2, 4)
  ).*
}

module vsf_heap_small {
  import vsf_heap_core(
    HEAP_SIZE = 12,
    MAX_BLOCKS = 3,
    REQ_SIZES = Set(1, 2, 3, 5, 9),
    ALIGN_SET = Set(0, 2)
  ).*

  pure val ALL_SIZES = Set(4, 6, 8, 12)
  pure val ALL_BLOCKS_1 = ALL_SIZES.filter(s => s == 12).map(s => [s])
  pure val ALL_BLOCKS_2 =
    ALL_SIZES.map(s1 => ALL_SIZES.filter(s2 => s1 + s2 == 12).map(s2 => [s1, s2])).flatten()
  pure val ALL_BLOCKS_3 =
    ALL_SIZES.map(s1 =>
      ALL_SIZES.map(s2 =>
        ALL_SIZES.filter(s3 => s1 + s2 + s3 == 12).map(s3 => [s1, s2, s3])
      ).flatten()
    ).flatten()

  pure def validBlocksForSlot(addr: int, sz: int, prevOff: int): Set[Block] = {
    val nextOff = sz / MCB_ALIGN
    val freeBlk: Block = {
      addr: addr,
      nextOff: nextOff,
      prevOff: prevOff,
      isFree: true,
      bucket: bucketOf(sz, false),
      bufOff: 0,
      reqSize: 0,
      align: 0,
      contentLen: 0,
      magicOk: true,
    }
    val allocBlks = ALIGN_SET.map(al => {
      val bOff = HDR_SIZE + unalignedSize(addr + HDR_SIZE, al)
      REQ_SIZES.filter(req => {
        val bufAddr = addr + bOff
        val tailGap = (addr + sz) - alignUp(bufAddr + req, MCB_ALIGN)
        bOff < HDR_SIZE + MCB_ALIGN
        and bOff + req <= sz
        and tailGap >= 0
        and tailGap <= HDR_SIZE
      }).map(req =>
        REQ_SIZES.filter(cl => cl <= req).map(cl => {
          addr: addr,
          nextOff: nextOff,
          prevOff: prevOff,
          isFree: false,
          bucket: -1,
          bufOff: bOff,
          reqSize: req,
          align: al,
          contentLen: cl,
          magicOk: true,
        })
      ).flatten()
    }).flatten()
    Set(freeBlk).union(allocBlks)
  }

  pure def validBlockLists: Set[List[Block]] = {
    val l1 = validBlocksForSlot(0, 12, 0).map(b0 => [b0])
    val l2 = ALL_BLOCKS_2.map(p =>
      validBlocksForSlot(0, p[0], 0).map(b0 =>
        validBlocksForSlot(p[0], p[1], p[0] / MCB_ALIGN)
          .filter(b1 => not(b0.isFree and b1.isFree))
          .map(b1 => [b0, b1])
      ).flatten()
    ).flatten()
    val l3 = ALL_BLOCKS_3.map(p =>
      validBlocksForSlot(0, p[0], 0).map(b0 =>
        validBlocksForSlot(p[0], p[1], p[0] / MCB_ALIGN)
          .filter(b1 => not(b0.isFree and b1.isFree))
          .map(b1 =>
            validBlocksForSlot(p[0] + p[1], p[2], p[1] / MCB_ALIGN)
              .filter(b2 => not(b1.isFree and b2.isFree))
              .map(b2 => [b0, b1, b2])
          ).flatten()
      ).flatten()
    ).flatten()
    l1.union(l2).union(l3)
  }

  pure def freelistsFromBlocks(blks: List[Block]): List[Set[int]] =
    range(0, MAX_BLOCKS).foldl([Set(), Set(), Set()], (acc, i) =>
      if (i < blks.length() and blks[i].isFree) flAdd(acc, blks[i].bucket, blks[i].addr) else acc
    )

  action initInvNoWm = {
    nondet blks = oneOf(validBlockLists)
    val used = sumAllocSize(blks)
    val fl = freelistsFromBlocks(blks)
    val absA = concreteAllocs(blks)
    val sPrev = blks[blks.length() - 1].nextOff
    all {
      cfgMutant' = "clean",
      cfgTrackWatermark' = false,
      blocks' = blks,
      sentinelPrev' = sPrev,
      freelists' = fl,
      allSize' = HEAP_SIZE + SENTINEL_SIZE,
      usedSize' = used,
      maxUsedSize' = used,
      absAllocs' = absA,
      lastOpOk' = true,
      lastLivenessOk' = true,
    }
  }

  pure def hasSmallHistory(blks: List[Block], peak: int): bool = {
    val first = blks[0]
    if (blks.length() == 1) true
    else {
      val second = blks[1]
      val firstSize = blkSize(first)
      all {
        (first.isFree and firstSize == 4 and not(second.isFree) and second.align == 2)
          implies peak == 12,
        (first.isFree and firstSize == 6 and not(second.isFree)) implies peak == 12,
        (first.isFree and not(second.isFree)) implies peak >= 8,
        (not(first.isFree) and firstSize == 8 and first.align == 0 and second.isFree
          and first.reqSize <= 3 and first.contentLen == 1) implies peak == 12,
      }
    }
  }

  action initInvTight = {
    nondet blks = oneOf(validBlockLists)
    val used = sumAllocSize(blks)
    val validMaxSet = Set(0, 4, 6, 8, 12).filter(m => m >= used)
    nondet mUsed = oneOf(validMaxSet)
    val fl = freelistsFromBlocks(blks)
    val absA = concreteAllocs(blks)
    val sPrev = blks[blks.length() - 1].nextOff
    all {
      hasSmallHistory(blks, mUsed),
      cfgMutant' = "clean",
      cfgTrackWatermark' = true,
      blocks' = blks,
      sentinelPrev' = sPrev,
      freelists' = fl,
      allSize' = HEAP_SIZE + SENTINEL_SIZE,
      usedSize' = used,
      maxUsedSize' = mUsed,
      absAllocs' = absA,
      lastOpOk' = true,
      lastLivenessOk' = true,
    }
  }

  action stutterSmall = stutterHeap

  val invInductiveSmall =
    cfgMutant == "clean"
    and cfgTrackWatermark == true
    and blocks.in(validBlockLists)
    and maxUsedSize.in(Set(0, 4, 6, 8, 12))
    and maxUsedSize >= sumAllocSize(blocks)
    and hasSmallHistory(blocks, maxUsedSize)
    and sentinelPrev == blocks[blocks.length() - 1].nextOff
    and freelists == freelistsFromBlocks(blocks)
    and allSize == HEAP_SIZE + SENTINEL_SIZE
    and usedSize == sumAllocSize(blocks)
    and absAllocs == concreteAllocs(blocks)
    and lastOpOk == true
    and lastLivenessOk == true
    and invAll
}

module vsf_heap_phased_core {
  const MODE: str
  import vsf_heap_intervals.*
  import vsf_heap_core(
    HEAP_SIZE = 18,
    MAX_BLOCKS = 4,
    REQ_SIZES = Set(1, 2, 5, 9, 15),
    ALIGN_SET = Set(0, 2, 4)
  ).*

  type Call = {
    pc: str,
    owner: int,
    req: int,
    align: int,
    capacity: int,
    scratch: int,
    candidate: int,
    copied: bool,
  }

  pure val contexts = Set(0, 1)
  pure def idle(owner: int): Call =
    { pc: "idle", owner: owner, req: 0, align: 0, capacity: 0,
      scratch: -1, candidate: -1, copied: false }

  var calls: int -> Call
  var stopping: bool

  val phasedVars = (vars, calls, stopping)

  pure def projected(st: HeapState, local: int -> Call): Set[AbsInterval] =
    st.absAllocs.filter(a => contexts.exists(i => a.base == local.get(i).owner))

  action initPhased = all {
    initWith(
      if (MODE == "real_c_shrink_only" or MODE == "real_c_oom_only") MODE else "clean", true
    ),
    calls' = contexts.mapBy(_ => idle(-1)),
    stopping' = false,
  }

  action update(i: int, call: Call, st: HeapState): bool = {
    val local = calls.set(i, call)
    val abstractOk = heapStepAllows(projected(currentHeap, calls), projected(st, local))
    all {
      assignHeap({ ...st, lastOpOk: st.lastOpOk and abstractOk }),
      calls' = local,
      stopping' = stopping,
    }
  }

  pure def indexForBuffer(st: HeapState, buf: int): int =
    findIndexByAddr(st.blocks, getMcbAddr(buf))

  action beginCall(i: int, call: Call): bool =
    if (call.owner == -1) {
      nondet req = oneOf(REQ_SIZES)
      nondet al = oneOf(ALIGN_SET)
      all {
        not(stopping),
        update(i, { ...call, pc: "alloc", req: req, align: al }, currentHeap),
      }
    } else {
      val b = blocks[indexForBuffer(currentHeap, call.owner)]
      any {
        update(i, { ...call, pc: "free", capacity: blkSize(b) }, currentHeap),
        all {
          not(stopping),
          i == 0,
          nondet req = oneOf(REQ_SIZES)
          update(i, { ...call, pc: "resize", req: req, align: b.align,
            capacity: blkSize(b) - b.bufOff }, currentHeap),
        },
      }
    }

  action allocateFrom(i: int, call: Call, addr: int): bool = {
    val idx = findIndexByAddr(blocks, addr)
    val moving = call.pc == "fallback"
    val retained = if (moving) minInt(call.req, blocks[indexForBuffer(currentHeap, call.owner)].reqSize)
      else call.req
    val res = doAllocFromBlock(currentHeap, idx, call.req, call.align, retained, true, cfgMutant)
    if (moving) {
      update(i, { ...call, pc: "copy", scratch: res.bufAddr }, res.state)
    } else {
      update(i, { ...call, pc: "return", owner: res.bufAddr }, res.state)
    }
  }

  action performAlloc(i: int, call: Call): bool = {
    val bucket = findCandidateBucket(blocks, freelists, call.req, call.align, cfgMutant)
    if (bucket == -1) {
      val phase = if (call.pc == "fallback") "oom_resize" else "oom_alloc"
      update(i, { ...call, pc: phase }, currentHeap)
    } else {
      nondet addr = oneOf(candidateAddrsInBucket(blocks, freelists, bucket,
        call.req, call.align, cfgMutant))
      if (i == 0 and call.pc == "alloc" and MODE == "sched_irq") {
        update(i, { ...call, pc: "selected", candidate: addr }, currentHeap)
      } else allocateFrom(i, call, addr)
    }
  }

  action resumeAlloc(i: int, call: Call): bool = {
    val idx = findIndexByAddr(blocks, call.candidate)
    if (idx >= 0 and computeFit(blocks[idx], call.req, call.align, cfgMutant).ok) {
      allocateFrom(i, call, call.candidate)
    } else update(i, { ...call, pc: "stale" }, currentHeap)
  }

  action performResize(i: int, call: Call): bool = {
    val idx = indexForBuffer(currentHeap, call.owner)
    val grow = call.req > call.capacity
    if (not(grow) or growInPlace(currentHeap, idx, call.capacity, call.req)) {
      update(i, { ...call, pc: "return" },
        resizeInPlace(currentHeap, idx, call.req, grow, true, cfgMutant))
    } else update(i, { ...call, pc: "fallback" }, currentHeap)
  }

  action performFree(i: int, call: Call): bool = {
    val idx = indexForBuffer(currentHeap, call.owner)
    val st = doFreeBlock(currentHeap, idx, true, cfgMutant)
    val moved = call.pc == "move_free"
    val validFree =
      if (call.pc == "oom_free") st.absAllocs == absAllocs
      else not(moved) or call.copied
    update(i, { ...idle(if (moved) call.scratch else -1), pc: "return" },
      { ...st, usedSize: st.usedSize + blkSize(blocks[idx]) - call.capacity,
        lastOpOk: validFree })
  }

  action captureFreeSize(i: int, call: Call): bool = {
    val b = blocks[indexForBuffer(currentHeap, call.owner)]
    val phase = if (call.pc == "move_free_prep") "move_free" else "oom_free"
    update(i, { ...call, pc: phase, capacity: blkSize(b) }, currentHeap)
  }

  action advance(i: int): bool = {
    val call = calls.get(i)
    all {
      i == 1 or calls.get(1).pc == "idle",
      performCall(i, call),
    }
  }

  action performCall(i: int, call: Call): bool =
    if (call.pc == "idle") beginCall(i, call)
    else if (call.pc == "alloc" or call.pc == "fallback") performAlloc(i, call)
    else if (call.pc == "selected") resumeAlloc(i, call)
    else if (call.pc == "resize") performResize(i, call)
    else if (call.pc == "copy")
      update(i, { ...call, pc: "move_free_prep", copied: MODE != "skip_copy" }, currentHeap)
    else if (call.pc == "move_free_prep"
      or (call.pc == "oom_resize" and MODE == "real_c_oom_only")) captureFreeSize(i, call)
    else if (call.pc.in(Set("free", "move_free", "oom_free"))) performFree(i, call)
    else all {
      call.pc.in(Set("return", "oom_alloc", "oom_resize")),
      update(i, idle(call.owner), currentHeap),
    }

  action stopCalls = all {
    not(stopping),
    calls.get(1).pc == "idle",
    assignHeap(currentHeap),
    calls' = calls,
    stopping' = true,
  }

  action stepPhased = any { advance(0), advance(1), stopCalls }

  val invNoStaleCandidate = calls.get(0).pc != "stale"
  val invPhasedRefinement = invRefinement
  val invPhasedCoalescing = invNoAdjacentFree

  val invOwners = {
    val owned = contexts.map(i => calls.get(i).owner).exclude(Set(-1))
    val scratch = contexts.map(i => calls.get(i).scratch).exclude(Set(-1))
    all {
      calls.get(0).owner == -1 or calls.get(0).owner != calls.get(1).owner,
      owned.intersect(scratch).size() == 0,
      calls.get(1).scratch == -1,
      scratch.size() == (if (calls.get(0).pc.in(Set("copy", "move_free_prep", "move_free"))) 1 else 0),
      absAllocs.map(a => a.base) == owned.union(scratch),
    }
  }

  invariant invPhased = invAll and invOwners and invNoStaleCandidate

  val witnessConcurrentCopy = calls.get(0).pc == "copy" and calls.get(1).pc == "return"
  val witnessPhasedOom = calls.get(0).pc == "oom_resize"
  val witnessPhasedShrink = {
    val call = calls.get(0)
    call.pc == "return" and call.req == 1 and call.capacity == 5
      and blocks.length() == 2 and blocks[1].isFree and blocks[1].addr == 4
  }
  val witnessPhasedReclaimed = stopping and maxUsedSize > 0 and usedSize == 0

  temporal propPhasedDrain =
    (advance(0).weakFair(phasedVars) and advance(1).weakFair(phasedVars)) implies
      always(stopping implies eventually(
        usedSize == 0 and blocks.length() == 1 and blocks[0].isFree
          and contexts.forall(i => calls.get(i).pc == "idle")
      ))
}

module vsf_heap_phased {
  import vsf_heap_phased_core(MODE = "interrupt").*
}

module vsf_heap_sched_irq {
  import vsf_heap_phased_core(MODE = "sched_irq").*
}

module vsf_heap_skip_copy {
  import vsf_heap_phased_core(MODE = "skip_copy").*
}

module vsf_heap_phased_oom {
  import vsf_heap_phased_core(MODE = "real_c_oom_only").*
}

module vsf_heap_phased_shrink {
  import vsf_heap_phased_core(MODE = "real_c_shrink_only").*
}

module vsf_heap_realloc_check {
  const CHECK_MODE: str
  import vsf_heap_phased_core(MODE = CHECK_MODE).*

  var steps: int

  action init = all {
    initPhased,
    steps' = 0,
  }

  action step = all {
    steps < 8,
    stepPhased,
    steps' = steps + 1,
  }

  invariant invRealloc = invPhased
  val invReallocOom = invPhasedRefinement
  val invReallocShrink = invPhasedCoalescing
  val witnessOom = witnessPhasedOom
  val witnessShrink = witnessPhasedShrink
}

module vsf_heap_realloc_clean {
  import vsf_heap_realloc_check(CHECK_MODE = "interrupt").*
}

module vsf_heap_realloc_old_oom {
  import vsf_heap_realloc_check(CHECK_MODE = "real_c_oom_only").*
}

module vsf_heap_realloc_old_shrink {
  import vsf_heap_realloc_check(CHECK_MODE = "real_c_shrink_only").*
}

module vsf_heap_induction {
  import vsf_heap_core(
    HEAP_SIZE = 8,
    MAX_BLOCKS = 2,
    REQ_SIZES = Set(1, 5),
    ALIGN_SET = Set(0, 2)
  ).*

  pure def freeBlock(addr: int, units: int, prev: int): Block =
    { addr: addr, nextOff: units, prevOff: prev, isFree: true,
      bucket: bucketOf(units * MCB_ALIGN, false), bufOff: 0, reqSize: 0, align: 0,
      contentLen: 0, magicOk: true }

  pure def allocatedBlock(addr: int, units: int, prev: int, req: int, a: int, kept: int): Block =
    { addr: addr, nextOff: units, prevOff: prev, isFree: false,
      bucket: -1, bufOff: HDR_SIZE + unalignedSize(addr + HDR_SIZE, a),
      reqSize: req, align: a, contentLen: kept, magicOk: true }

  pure val left = allocatedBlock(0, 2, 0, 1, 0, 1)
  pure val right = allocatedBlock(4, 2, 2, 1, 0, 1)
  pure val blockLayouts = Set(
    [freeBlock(0, 4, 0)],
    [left, freeBlock(4, 2, 2)],
    [freeBlock(0, 2, 0), right],
    [left, right],
    [allocatedBlock(0, 4, 0, 1, 2, 1)],
    [allocatedBlock(0, 4, 0, 5, 0, 1)],
    [allocatedBlock(0, 4, 0, 5, 0, 5)],
  )

  action reallocInduction = {
    nondet idx = oneOf(Set(0, 1).filter(i =>
      if (i < blocks.length()) not(blocks[i].isFree) else false
    ))
    nondet req = oneOf(REQ_SIZES)
    val b = blocks[idx]
    val capacity = blkSize(b) - b.bufOff
    if (capacity >= req) {
      assignState(resizeInPlace(currentHeap, idx, req, false, true, "clean"))
    } else if (growInPlace(currentHeap, idx, capacity, req)) {
      assignState(resizeInPlace(currentHeap, idx, req, true, true, "clean"))
    } else stutterHeap
  }

  action stepInduction = any { actMalloc, actFree, reallocInduction }

  val invInduction =
    cfgMutant == "clean"
    and cfgTrackWatermark == true
    and blocks.in(blockLayouts)
    and allSize == HEAP_SIZE + SENTINEL_SIZE
    and sentinelPrev == blocks[blocks.length() - 1].nextOff
    and freelists == range(0, MAX_BLOCKS).foldl([Set(), Set(), Set()], (fl, i) =>
      if (i < blocks.length() and blocks[i].isFree) flAdd(fl, blocks[i].bucket, blocks[i].addr) else fl
    )
    and usedSize == sumAllocSize(blocks)
    and maxUsedSize.in(Set(0, 4, 8))
    and maxUsedSize >= usedSize
    and absAllocs == concreteAllocs(blocks)
    and lastOpOk == true
    and lastLivenessOk == true
}

module vsf_heap_bounds_core {
  const BOUNDS_MODE: str
  import vsf_heap_core(
    HEAP_SIZE = 12,
    MAX_BLOCKS = 3,
    REQ_SIZES = Set(1, 2, 4, 5, 9),
    ALIGN_SET = Set(0, 2)
  ).*

  pure val WORD_MOD = 32
  pure val WORD_MAX = 31
  pure val REQ_ALIGN = 4
  pure val RAW_SIZES = Set(1, 2, 5, 9, 29, 30, 31)
  pure val CALLOC_PAIRS = Set((1, 2), (2, 2), (4, 9), (3, 11))
  pure val STRDUP_LENS = Set(1, 4, 8)

  var lastBoundsOk: bool
  var lastTraceOk: bool

  pure def alignUpMod(x: int, a: int): int = {
    val wrapped = (x + a - 1) % WORD_MOD
    wrapped - (wrapped % a)
  }

  pure def sizeConvertOk(raw: int, al: int): bool = {
    val aligned = alignUp(raw, REQ_ALIGN)
    val alignPad = if (al > 0) al - 1 else 0
    raw >= 1
      and raw <= WORD_MAX - (REQ_ALIGN - 1)
      and aligned + HDR_SIZE + MCB_ALIGN - 1 <= WORD_MAX
      and aligned + HDR_SIZE + alignPad <= WORD_MAX
  }

  pure def wrapAlignedSize(raw: int): int = {
    val w = alignUpMod(raw, REQ_ALIGN)
    if (w == 0) 1 else w
  }

  action assignBounds(st: HeapState, bOk: bool, tOk: bool): bool = all {
    assignState(st),
    lastBoundsOk' = bOk,
    lastTraceOk' = tOk,
  }

  action initBounds = all {
    initWith("clean", true),
    lastBoundsOk' = true,
    lastTraceOk' = true,
  }

  action actBoundedMalloc = {
    nondet raw = oneOf(RAW_SIZES)
    nondet al = oneOf(ALIGN_SET)
    val st = currentHeap
    if (sizeConvertOk(raw, al)) {
      val bIdx = findCandidateBucket(blocks, freelists, raw, al, cfgMutant)
      if (bIdx != -1) {
        nondet chosenAddr = oneOf(candidateAddrsInBucket(blocks, freelists, bIdx, raw, al, cfgMutant))
        val idx = findIndexByAddr(blocks, chosenAddr)
        val res = doAllocFromBlock(st, idx, raw, al, raw, cfgTrackWatermark, cfgMutant)
        assignBounds(res.state, true, true)
      } else {
        assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, true)
      }
    } else if (BOUNDS_MODE == "m_no_align_overflow") {
      val eff = wrapAlignedSize(raw)
      val bIdx = findCandidateBucket(blocks, freelists, eff, al, cfgMutant)
      if (bIdx != -1) {
        nondet chosenAddr = oneOf(candidateAddrsInBucket(blocks, freelists, bIdx, eff, al, cfgMutant))
        val idx = findIndexByAddr(blocks, chosenAddr)
        val res = doAllocFromBlock(st, idx, eff, al, eff, cfgTrackWatermark, cfgMutant)
        assignBounds(res.state, false, true)
      } else {
        assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, true)
      }
    } else {
      assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, true)
    }
  }

  action actBoundedCalloc = {
    nondet pair = oneOf(CALLOC_PAIRS)
    val n = pair._1
    val elemSz = pair._2
    val prod = n * elemSz
    val st = currentHeap
    if (prod <= WORD_MAX and sizeConvertOk(prod, 2)) {
      val bIdx = findCandidateBucket(blocks, freelists, prod, 2, cfgMutant)
      if (bIdx != -1) {
        nondet chosenAddr = oneOf(candidateAddrsInBucket(blocks, freelists, bIdx, prod, 2, cfgMutant))
        val idx = findIndexByAddr(blocks, chosenAddr)
        val res = doAllocFromBlock(st, idx, prod, 2, prod, cfgTrackWatermark, cfgMutant)
        assignBounds(res.state, true, true)
      } else {
        assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, true)
      }
    } else if (BOUNDS_MODE == "m_no_calloc_mul") {
      val wrapped = prod % WORD_MOD
      val eff = if (wrapped == 0) 1 else wrapped
      val bIdx = findCandidateBucket(blocks, freelists, eff, 2, cfgMutant)
      if (bIdx != -1) {
        nondet chosenAddr = oneOf(candidateAddrsInBucket(blocks, freelists, bIdx, eff, 2, cfgMutant))
        val idx = findIndexByAddr(blocks, chosenAddr)
        val res = doAllocFromBlock(st, idx, eff, 2, eff, cfgTrackWatermark, cfgMutant)
        assignBounds(res.state, false, true)
      } else {
        assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, true)
      }
    } else {
      assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, true)
    }
  }

  action actBoundedStrdup = {
    nondet strLen = oneOf(STRDUP_LENS)
    val req = strLen + 1
    val st = currentHeap
    val bIdx = findCandidateBucket(blocks, freelists, req, 2, cfgMutant)
    if (bIdx != -1) {
      nondet chosenAddr = oneOf(candidateAddrsInBucket(blocks, freelists, bIdx, req, 2, cfgMutant))
      val idx = findIndexByAddr(blocks, chosenAddr)
      val res = doAllocFromBlock(st, idx, req, 2, req, cfgTrackWatermark, cfgMutant)
      assignBounds(res.state, true, true)
    } else {
      val traceOk = BOUNDS_MODE != "m_strdup_no_null_guard"
      assignBounds({ ...st, lastOpOk: true, lastLivenessOk: true }, true, traceOk)
    }
  }

  action actBoundedFree = all {
    actFree,
    lastBoundsOk' = lastBoundsOk,
    lastTraceOk' = lastTraceOk,
  }

  action stepBounds = any {
    actBoundedMalloc,
    actBoundedCalloc,
    actBoundedStrdup,
    actBoundedFree,
  }

  invariant invBoundsAll = invAll and lastBoundsOk and lastTraceOk
}

module vsf_heap_bounds_clean {
  import vsf_heap_bounds_core(BOUNDS_MODE = "clean").*
}

module vsf_heap_mut_no_calloc_check {
  import vsf_heap_bounds_core(BOUNDS_MODE = "m_no_calloc_mul").*
}

module vsf_heap_mut_no_align_check {
  import vsf_heap_bounds_core(BOUNDS_MODE = "m_no_align_overflow").*
}

module vsf_heap_mut_strdup_null_trace {
  import vsf_heap_bounds_core(BOUNDS_MODE = "m_strdup_no_null_guard").*
}
