// @quint-json {"repo": "vsf", "suite": "utilities", "skip": ["vsf_bitmap_m_ffz_no_tail_clip", "vsf_bitmap_m_ffs_no_tail_clip", "vsf_bitmap_m_word_step_off", "vsf_bitmap_m_range_no_cross", "vsf_bitmap_m_drain_stall"], "entries": [{"id": "vsf_bitmap_safety", "main": "vsf_bitmap", "expect": "pass", "invariants": ["invAll"], "source": "vsf_bitmap", "smoke": true}, {"id": "vsf_bitmap_live", "main": "vsf_bitmap_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propDrainClear", "source": "vsf_bitmap"}, {"id": "vsf_bitmap_m_clear_range_noop", "main": "vsf_bitmap_m_clear_range_noop", "expect": "violation", "invariants": ["invWordRefEquiv"], "source": "vsf_bitmap", "smoke": true}, {"id": "vsf_bitmap_m_reset_clobbers_tail", "main": "vsf_bitmap_m_reset_clobbers_tail", "expect": "violation", "invariants": ["invTailPreserved"], "source": "vsf_bitmap"}, {"id": "vsf_bitmap_m_get1_unnormalized", "main": "vsf_bitmap_m_get1_unnormalized", "expect": "violation", "invariants": ["invGet1Normalized"], "source": "vsf_bitmap"}]}
module vsf_bitmap_core {
  const MUT: str
  const MAXOPS: int

  pure val WORD_BITS = 4
  pure val BIT_SIZE = 10
  pure val WORD_COUNT = 3
  pure val WORD_MASK = 15

  type St = {
    words: int -> int,
    refBits: int -> bool,
    crossWordRangeSeen: bool,
    clearRangeSeen: bool,
    tailDirtySeen: bool,
    fullSeen: bool,
    emptySeen: bool,
    negOobRejectedSeen: bool,
    negEmptySearchSeen: bool,
    negDomainOk: bool,
    ops: int,
  }

  var st: St

  pure def isValidBit(b: int): bool =
    b >= 0 and b < BIT_SIZE

  pure def pow2(k: int): int =
    if (k == 0) 1
    else if (k == 1) 2
    else if (k == 2) 4
    else 8

  pure def wordBit(w: int, b: int): bool =
    (w / pow2(b)) % 2 == 1

  pure def wordSetBit(w: int, b: int): int =
    if (wordBit(w, b)) w else w + pow2(b)

  pure def wordClrBit(w: int, b: int): int =
    if (wordBit(w, b)) w - pow2(b) else w

  pure def archFfs(w: int): int =
    if (wordBit(w, 0)) 0
    else if (wordBit(w, 1)) 1
    else if (wordBit(w, 2)) 2
    else if (wordBit(w, 3)) 3
    else -1

  pure def archFfz(w: int): int =
    if (not(wordBit(w, 0))) 0
    else if (not(wordBit(w, 1))) 1
    else if (not(wordBit(w, 2))) 2
    else if (not(wordBit(w, 3))) 3
    else -1

  pure def bitmapFfz(ws: int -> int, bitSize: int): int = {
    val stepSz = if (MUT == "word_step_off") WORD_BITS - 1 else WORD_BITS
    val res = range(0, WORD_COUNT).foldl({ found: -1, base: 0 }, (acc, i) => {
      if (acc.found >= 0) acc
      else {
        val t = archFfz(ws.get(i))
        if (t >= 0) {
          val idx = acc.base + t
          val out = if (idx >= bitSize and MUT != "ffz_no_tail_clip") -1 else idx
          { found: out, base: acc.base + stepSz }
        } else {
          { found: -1, base: acc.base + stepSz }
        }
      }
    })
    res.found
  }

  pure def bitmapFfs(ws: int -> int, bitSize: int): int = {
    val stepSz = if (MUT == "word_step_off") WORD_BITS - 1 else WORD_BITS
    val res = range(0, WORD_COUNT).foldl({ found: -1, base: 0 }, (acc, i) => {
      if (acc.found >= 0) acc
      else {
        val t = archFfs(ws.get(i))
        if (t >= 0) {
          val idx = acc.base + t
          val out = if (idx >= bitSize and MUT != "ffs_no_tail_clip") -1 else idx
          { found: out, base: acc.base + stepSz }
        } else {
          { found: -1, base: acc.base + stepSz }
        }
      }
    })
    res.found
  }

  pure def refFfz(rb: int -> bool): int =
    range(0, BIT_SIZE).foldl(-1, (acc, i) =>
      if (acc >= 0) acc else if (not(rb.get(i))) i else -1)

  pure def refFfs(rb: int -> bool): int =
    range(0, BIT_SIZE).foldl(-1, (acc, i) =>
      if (acc >= 0) acc else if (rb.get(i)) i else -1)

  pure def rangeAssignWords(ws: int -> int, beg: int, endBit: int, v: bool): int -> int = {
    if (not(v) and MUT == "clear_range_noop") ws
    else {
      val firstW = beg / WORD_BITS
      range(beg, endBit + 1).foldl(ws, (acc, b) => {
        val wi = b / WORD_BITS
        val bi = b % WORD_BITS
        if (MUT == "range_no_cross" and wi != firstW) acc
        else if (v) acc.set(wi, wordSetBit(acc.get(wi), bi))
        else acc.set(wi, wordClrBit(acc.get(wi), bi))
      })
    }
  }

  pure def rangeAssignRef(rb: int -> bool, beg: int, endBit: int, v: bool): int -> bool =
    range(beg, endBit + 1).foldl(rb, (acc, b) => acc.set(b, v))

  action init = all {
    st' = {
      words: 0.to(WORD_COUNT - 1).mapBy(_ => 0),
      refBits: 0.to(BIT_SIZE - 1).mapBy(_ => false),
      crossWordRangeSeen: false,
      clearRangeSeen: false,
      tailDirtySeen: false,
      fullSeen: false,
      emptySeen: true,
      negOobRejectedSeen: false,
      negEmptySearchSeen: false,
      negDomainOk: true,
      ops: 0,
    },
  }

  action setBit(b: int): bool = {
    val wi = b / WORD_BITS
    val bi = b % WORD_BITS
    val newW = st.words.set(wi, wordSetBit(st.words.get(wi), bi))
    val newR = st.refBits.set(b, true)
    all {
      st.ops < MAXOPS,
      not(st.refBits.get(b)),
      st' = { ...st,
        ops: st.ops + 1,
        words: newW,
        refBits: newR,
        fullSeen: st.fullSeen or refFfz(newR) == -1,
      },
    }
  }

  action clearBit(b: int): bool = {
    val wi = b / WORD_BITS
    val bi = b % WORD_BITS
    val newW = st.words.set(wi, wordClrBit(st.words.get(wi), bi))
    val newR = st.refBits.set(b, false)
    all {
      st.ops < MAXOPS,
      st.refBits.get(b),
      st' = { ...st,
        ops: st.ops + 1,
        words: newW,
        refBits: newR,
        emptySeen: st.emptySeen or refFfs(newR) == -1,
      },
    }
  }

  action setRange(beg: int, endBit: int): bool = {
    val newW = rangeAssignWords(st.words, beg, endBit, true)
    val newR = rangeAssignRef(st.refBits, beg, endBit, true)
    val crossed = (beg / WORD_BITS) != (endBit / WORD_BITS)
    all {
      st.ops < MAXOPS,
      st' = { ...st,
        ops: st.ops + 1,
        words: newW,
        refBits: newR,
        crossWordRangeSeen: st.crossWordRangeSeen or crossed,
        fullSeen: st.fullSeen or refFfz(newR) == -1,
      },
    }
  }

  action clearRange(beg: int, endBit: int): bool = {
    val newW = rangeAssignWords(st.words, beg, endBit, false)
    val newR = rangeAssignRef(st.refBits, beg, endBit, false)
    val crossed = (beg / WORD_BITS) != (endBit / WORD_BITS)
    all {
      st.ops < MAXOPS,
      range(beg, endBit + 1).foldl(false, (a, b) => a or st.refBits.get(b)),
      st' = { ...st,
        ops: st.ops + 1,
        words: newW,
        refBits: newR,
        crossWordRangeSeen: st.crossWordRangeSeen or crossed,
        clearRangeSeen: true,
        emptySeen: st.emptySeen or refFfs(newR) == -1,
      },
    }
  }

  action resetAll(): bool = {
    val resetWords =
      if (MUT == "reset_clobbers_tail") 0.to(WORD_COUNT - 1).mapBy(_ => 0)
      else {
        val fullWords = BIT_SIZE / WORD_BITS
        val remBits = BIT_SIZE % WORD_BITS
        0.to(WORD_COUNT - 1).mapBy(i =>
          if (i < fullWords) 0
          else if (i == fullWords) {
            range(0, remBits).foldl(st.words.get(i), (w, b) => wordClrBit(w, b))
          } else st.words.get(i)
        )
      }
    all {
      st.ops < MAXOPS,
      (refFfs(st.refBits) >= 0) or st.tailDirtySeen,
      st' = { ...st,
        ops: st.ops + 1,
        words: resetWords,
        refBits: 0.to(BIT_SIZE - 1).mapBy(_ => false),
        emptySeen: true,
      },
    }
  }

  action dirtyTailBits(): bool = {
    val lastIdx = WORD_COUNT - 1
    val w0 = wordSetBit(wordSetBit(st.words.get(lastIdx), 2), 3)
    all {
      st.ops < MAXOPS,
      not(st.tailDirtySeen),
      st' = { ...st,
        ops: st.ops + 1,
        words: st.words.set(lastIdx, w0),
        tailDirtySeen: true,
      },
    }
  }

  action clearFirstSet(): bool = {
    val b = bitmapFfs(st.words, BIT_SIZE)
    val wi = b / WORD_BITS
    val bi = b % WORD_BITS
    all {
      MUT != "drain_stall",
      b >= 0,
      b < BIT_SIZE,
      st' = { ...st,
        words: st.words.set(wi, wordClrBit(st.words.get(wi), bi)),
        refBits: st.refBits.set(b, false),
      },
    }
  }

  action negOobBitIndex(b: int): bool = {
    val rejected = not(isValidBit(b))
    all {
      rejected,
      st' = { ...st,
        negOobRejectedSeen: true,
        negDomainOk: st.negDomainOk and rejected,
      },
    }
  }

  action negEmptySearch: bool = {
    val ffsRes = bitmapFfs(st.words, BIT_SIZE)
    val ffzRes = bitmapFfz(st.words, BIT_SIZE)
    val emptyOk = (ffsRes == -1) and (ffzRes == 0)
    all {
      refFfs(st.refBits) == -1,
      st' = { ...st,
        negEmptySearchSeen: true,
        negDomainOk: st.negDomainOk and emptyOk,
      },
    }
  }

  action negFullFfz: bool = {
    val ffzRes = bitmapFfz(st.words, BIT_SIZE)
    all {
      refFfz(st.refBits) == -1,
      st' = { ...st,
        negEmptySearchSeen: true,
        negDomainOk: st.negDomainOk and (ffzRes == -1),
      },
    }
  }

  action step = any {
    setBit(0), setBit(3), setBit(4), setBit(7), setBit(8), setBit(9),
    clearBit(0), clearBit(3), clearBit(4), clearBit(7), clearBit(8), clearBit(9),
    setRange(0, 3), setRange(2, 5), setRange(3, 8), setRange(6, 9), setRange(0, 9),
    clearRange(0, 3), clearRange(2, 5), clearRange(3, 8), clearRange(6, 9),
    resetAll,
    dirtyTailBits,
    clearFirstSet,
    negOobBitIndex(-1),
    negOobBitIndex(BIT_SIZE),
    negEmptySearch,
    negFullFfz,
  }

  val invWordRefEquiv =
    0.to(BIT_SIZE - 1).forall(b =>
      wordBit(st.words.get(b / WORD_BITS), b % WORD_BITS) == st.refBits.get(b))

  val invFfzExact =
    bitmapFfz(st.words, BIT_SIZE) == refFfz(st.refBits)

  val invFfsExact =
    bitmapFfs(st.words, BIT_SIZE) == refFfs(st.refBits)

  val invSearchBounds = all {
    bitmapFfz(st.words, BIT_SIZE) >= -1,
    bitmapFfz(st.words, BIT_SIZE) < BIT_SIZE,
    bitmapFfs(st.words, BIT_SIZE) >= -1,
    bitmapFfs(st.words, BIT_SIZE) < BIT_SIZE,
  }

  pure def get1Norm(ws: int -> int, b: int): int = {
    val wi = b / WORD_BITS
    val bi = b % WORD_BITS
    val bitVal = if (wordBit(ws.get(wi), bi)) 1 else 0
    if (MUT == "get1_unnormalized" and b >= 4) bitVal * pow2(bi) else bitVal
  }

  val invGet1Normalized =
    0.to(BIT_SIZE - 1).forall(b => {
      val g = get1Norm(st.words, b)
      (g == 0 or g == 1) and ((g == 1) == st.refBits.get(b))
    })

  val invTailPreserved =
    st.tailDirtySeen implies
      (wordBit(st.words.get(WORD_COUNT - 1), 2) and wordBit(st.words.get(WORD_COUNT - 1), 3))

  val invNegDomain = all {
    st.negDomainOk,
    st.words.keys() == 0.to(WORD_COUNT - 1),
    st.refBits.keys() == 0.to(BIT_SIZE - 1),
  }

  invariant invAll = all {
    invWordRefEquiv,
    invFfzExact,
    invFfsExact,
    invSearchBounds,
    invGet1Normalized,
    invTailPreserved,
    invNegDomain,
  }

  val witnessCrossWordRange = st.crossWordRangeSeen
  val witnessClearRange = st.clearRangeSeen
  val witnessTailDirty = st.tailDirtySeen
  val witnessFull = st.fullSeen

  val vars = (st)

  temporal propDrainClear =
    clearFirstSet.weakFair(vars) implies
    always(
      st.ops == MAXOPS implies
      eventually(bitmapFfs(st.words, BIT_SIZE) == -1 and bitmapFfz(st.words, BIT_SIZE) == 0)
    )
}

module vsf_bitmap {
  import vsf_bitmap_core(MUT = "current", MAXOPS = 4).*
}

module vsf_bitmap_live {
  import vsf_bitmap_core(MUT = "current", MAXOPS = 3).*
}

module vsf_bitmap_m_clear_range_noop {
  import vsf_bitmap_core(MUT = "clear_range_noop", MAXOPS = 4).*
}

module vsf_bitmap_m_ffz_no_tail_clip {
  import vsf_bitmap_core(MUT = "ffz_no_tail_clip", MAXOPS = 4).*
}

module vsf_bitmap_m_ffs_no_tail_clip {
  import vsf_bitmap_core(MUT = "ffs_no_tail_clip", MAXOPS = 4).*
}

module vsf_bitmap_m_word_step_off {
  import vsf_bitmap_core(MUT = "word_step_off", MAXOPS = 4).*
}

module vsf_bitmap_m_range_no_cross {
  import vsf_bitmap_core(MUT = "range_no_cross", MAXOPS = 4).*
}

module vsf_bitmap_m_drain_stall {
  import vsf_bitmap_core(MUT = "drain_stall", MAXOPS = 3).*
}

module vsf_bitmap_m_reset_clobbers_tail {
  import vsf_bitmap_core(MUT = "reset_clobbers_tail", MAXOPS = 4).*
}

module vsf_bitmap_m_get1_unnormalized {
  import vsf_bitmap_core(MUT = "get1_unnormalized", MAXOPS = 4).*
}
