// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_dynarr_base", "main": "vsf_dynarr", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_dynarr_dynstack", "smoke": true}, {"id": "vsf_dynarr_m1_early_publish_len", "main": "vsf_dynarr_m1_early_publish_len", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_dynarr_dynstack", "smoke": true}, {"id": "vsf_dynstack_base", "main": "vsf_dynstack", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_dynarr_dynstack"}, {"id": "vsf_dynstack_m1_defer_count_check", "main": "vsf_dynstack_m1_defer_count_check", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_dynarr_dynstack"}]}
module vsf_dynarr_core {
  const ITEM_PER_BUF: int
  const BUF_PER_TABLE: int
  const MAX_BUFS: int
  const MODE: str

  pure val MAX_LEN = ITEM_PER_BUF * MAX_BUFS

  var refSeq: List[int]
  var implLen: int
  var implMem: int -> int
  var liveBufs: int
  var liveTables: int
  var lastOp: str
  var preLen: int
  var preLiveBufs: int
  var preLiveTables: int
  var preRefSeq: List[int]

  pure def neededBufs(len: int): int =
    if (len <= 0) 0
    else (len + ITEM_PER_BUF - 1) / ITEM_PER_BUF

  pure def neededTables(bufs: int): int =
    if (bufs <= 0) 0
    else (bufs + BUF_PER_TABLE - 1) / BUF_PER_TABLE

  pure def resizeSeq(xs: List[int], newLen: int): List[int] =
    range(0, MAX_LEN).foldl([], (acc, i) =>
      if (i < newLen) {
        if (i < xs.length()) acc.append(xs[i])
        else acc.append(0)
      } else acc
    )

  pure def zeroMemFrom(mem: int -> int, startIdx: int): int -> int =
    0.to(MAX_LEN - 1).mapBy(i => if (i < startIdx) mem.get(i) else 0)

  action init = all {
    refSeq' = [],
    implLen' = 0,
    implMem' = 0.to(MAX_LEN - 1).mapBy(_ => 0),
    liveBufs' = 0,
    liveTables' = 0,
    lastOp' = "init",
    preLen' = 0,
    preLiveBufs' = 0,
    preLiveTables' = 0,
    preRefSeq' = [],
  }

  action actWrite = all {
    refSeq.length() > 0,
    nondet idx = oneOf(0.to(MAX_LEN - 1).filter(i => i < refSeq.length()))
    nondet v = oneOf(Set(0, 1))
    val nextRef = range(0, MAX_LEN).foldl([], (acc, i) =>
      if (i < refSeq.length()) {
        if (i == idx) acc.append(v) else acc.append(refSeq[i])
      } else acc
    )
    all {
      refSeq' = nextRef,
      implLen' = implLen,
      implMem' = implMem.set(idx, v),
      liveBufs' = liveBufs,
      liveTables' = liveTables,
      lastOp' = "write",
      preLen' = implLen,
      preLiveBufs' = liveBufs,
      preLiveTables' = liveTables,
      preRefSeq' = refSeq,
    }
  }

  action actSetSizeSameBuf = {
    val origBufs = neededBufs(refSeq.length())
    val candidates = 0.to(MAX_LEN).filter(n =>
      neededBufs(n) == origBufs and n != refSeq.length()
    )
    all {
      candidates.size() > 0,
      nondet newSize = oneOf(candidates)
      val keepLen = if (newSize < refSeq.length()) newSize else refSeq.length()
      all {
        refSeq' = resizeSeq(refSeq, newSize),
        implLen' = newSize,
        implMem' = zeroMemFrom(implMem, keepLen),
        liveBufs' = liveBufs,
        liveTables' = liveTables,
        lastOp' = "same_buf_ok",
        preLen' = implLen,
        preLiveBufs' = liveBufs,
        preLiveTables' = liveTables,
        preRefSeq' = refSeq,
      }
    }
  }

  action actSetSizeShrink = {
    val origBufs = neededBufs(refSeq.length())
    val candidates = 0.to(MAX_LEN).filter(n => neededBufs(n) < origBufs)
    all {
      candidates.size() > 0,
      nondet newSize = oneOf(candidates)
      val newBufs = neededBufs(newSize)
      all {
        refSeq' = resizeSeq(refSeq, newSize),
        implLen' = newSize,
        implMem' = zeroMemFrom(implMem, newSize),
        liveBufs' = newBufs,
        liveTables' = neededTables(newBufs),
        lastOp' = "shrink_ok",
        preLen' = implLen,
        preLiveBufs' = liveBufs,
        preLiveTables' = liveTables,
        preRefSeq' = refSeq,
      }
    }
  }

  action actSetSizeGrowOk = {
    val origBufs = neededBufs(refSeq.length())
    val candidates = 1.to(MAX_LEN).filter(n => neededBufs(n) > origBufs)
    all {
      candidates.size() > 0,
      nondet newSize = oneOf(candidates)
      val newBufs = neededBufs(newSize)
      all {
        refSeq' = resizeSeq(refSeq, newSize),
        implLen' = newSize,
        implMem' = zeroMemFrom(implMem, refSeq.length()),
        liveBufs' = newBufs,
        liveTables' = neededTables(newBufs),
        lastOp' = "grow_ok",
        preLen' = implLen,
        preLiveBufs' = liveBufs,
        preLiveTables' = liveTables,
        preRefSeq' = refSeq,
      }
    }
  }

  action actSetSizeGrowFailFirst = {
    val origLen = implLen
    val origBufs = neededBufs(origLen)
    val candidates = 1.to(MAX_LEN).filter(n => neededBufs(n) > origBufs)
    all {
      candidates.size() > 0,
      nondet _newSize = oneOf(candidates)
      val nextLen =
        if (MODE == "m1_early_publish_len") origBufs * ITEM_PER_BUF
        else origLen
      all {
        refSeq' = refSeq,
        implLen' = nextLen,
        implMem' = implMem,
        liveBufs' = liveBufs,
        liveTables' = liveTables,
        lastOp' = "grow_fail_first",
        preLen' = origLen,
        preLiveBufs' = liveBufs,
        preLiveTables' = liveTables,
        preRefSeq' = refSeq,
      }
    }
  }

  action actSetSizeGrowFailMidway = {
    val origLen = implLen
    val origBufs = neededBufs(origLen)
    val candidates = 1.to(MAX_LEN).filter(n => neededBufs(n) - origBufs >= 2)
    all {
      candidates.size() > 0,
      nondet newSize = oneOf(candidates)
      val diff = neededBufs(newSize) - origBufs
      nondet acquired = oneOf(1.to(MAX_BUFS).filter(k => k < diff))
      val peakBufs = liveBufs + acquired
      val rolledBackBufs = peakBufs - acquired
      val rolledBackTables = neededTables(rolledBackBufs)
      val nextLen =
        if (MODE == "m1_early_publish_len") origBufs * ITEM_PER_BUF
        else origLen
      all {
        refSeq' = refSeq,
        implLen' = nextLen,
        implMem' = implMem,
        liveBufs' = rolledBackBufs,
        liveTables' = rolledBackTables,
        lastOp' = "grow_fail_midway",
        preLen' = origLen,
        preLiveBufs' = liveBufs,
        preLiveTables' = liveTables,
        preRefSeq' = refSeq,
      }
    }
  }

  action actFini = all {
    refSeq.length() > 0,
    refSeq' = [],
    implLen' = 0,
    implMem' = 0.to(MAX_LEN - 1).mapBy(_ => 0),
    liveBufs' = 0,
    liveTables' = 0,
    lastOp' = "fini",
    preLen' = implLen,
    preLiveBufs' = liveBufs,
    preLiveTables' = liveTables,
    preRefSeq' = refSeq,
  }

  action step = any {
    actWrite,
    actSetSizeSameBuf,
    actSetSizeShrink,
    actSetSizeGrowOk,
    actSetSizeGrowFailFirst,
    actSetSizeGrowFailMidway,
    actFini,
  }

  val invDynarrRefMatch =
    implLen == refSeq.length() and
    0.to(MAX_LEN - 1).forall(i =>
      (i < refSeq.length()) implies (implMem.get(i) == refSeq[i])
    )

  val invDynarrAllocAccounting =
    liveBufs == neededBufs(refSeq.length()) and
    liveTables == neededTables(liveBufs)

  val invDynarrFailPreservesLen =
    (lastOp == "grow_fail_first" or lastOp == "grow_fail_midway") implies (
      implLen == preLen and
      refSeq == preRefSeq and
      liveBufs == preLiveBufs and
      liveTables == preLiveTables
    )

  val invAll =
    invDynarrRefMatch and
    invDynarrAllocAccounting and
    invDynarrFailPreservesLen

  val witnessFirstBlockReject =
    lastOp == "grow_fail_first" and
    preLen > 0 and
    (preLen % ITEM_PER_BUF != 0) and
    implLen == preLen and
    liveBufs == preLiveBufs and
    liveTables == preLiveTables

  val witnessMidwayReject =
    lastOp == "grow_fail_midway" and
    preLen > 0 and
    implLen == preLen and
    liveBufs == preLiveBufs and
    liveTables == preLiveTables

  val notWitnessFirstBlockReject = not(witnessFirstBlockReject)
  val notWitnessMidwayReject = not(witnessMidwayReject)
}

module vsf_dynarr {
  import vsf_dynarr_core(
    ITEM_PER_BUF = 2,
    BUF_PER_TABLE = 2,
    MAX_BUFS = 3,
    MODE = "clean"
  ).*
}

module vsf_dynarr_m1_early_publish_len {
  import vsf_dynarr_core(
    ITEM_PER_BUF = 2,
    BUF_PER_TABLE = 2,
    MAX_BUFS = 3,
    MODE = "m1_early_publish_len"
  ).*
}

module vsf_dynstack_core {
  const MAX_DEPTH: int
  const MAX_REQ: int
  const SENTINEL: int
  const MODE: str

  var refStack: List[int]
  var implStack: List[int]
  var outBuf: List[int]
  var lastOp: str
  var lastReq: int
  var lastErr: bool
  var preStack: List[int]
  var preOutBuf: List[int]

  pure def initOutBuf: List[int] =
    range(0, MAX_REQ).foldl([], (acc, _i) => acc.append(SENTINEL))

  pure def takePrefix(xs: List[int], n: int): List[int] =
    range(0, MAX_DEPTH).foldl([], (acc, i) =>
      if (i < n and i < xs.length()) acc.append(xs[i]) else acc
    )

  pure def expectedPopOut(stk: List[int], req: int, prevOut: List[int]): List[int] =
    range(0, MAX_REQ).foldl([], (acc, i) =>
      if (i < req) acc.append(stk[stk.length() - req + i])
      else acc.append(prevOut[i])
    )

  pure def writeOutAt(buf: List[int], pos: int, v: int): List[int] =
    range(0, MAX_REQ).foldl([], (acc, i) =>
      if (i == pos) acc.append(v) else acc.append(buf[i])
    )

  action init = all {
    refStack' = [],
    implStack' = [],
    outBuf' = initOutBuf,
    lastOp' = "init",
    lastReq' = 0,
    lastErr' = false,
    preStack' = [],
    preOutBuf' = initOutBuf,
  }

  action actPush = all {
    refStack.length() < MAX_DEPTH,
    nondet v = oneOf(Set(1, 2))
    all {
      refStack' = refStack.append(v),
      implStack' = implStack.append(v),
      outBuf' = outBuf,
      lastOp' = "push",
      lastReq' = 1,
      lastErr' = false,
      preStack' = implStack,
      preOutBuf' = outBuf,
    }
  }

  action actPopExtSufficient = {
    val candidates = 1.to(MAX_REQ).filter(req => req <= refStack.length())
    all {
      candidates.size() > 0,
      nondet req = oneOf(candidates)
      val nextDepth = refStack.length() - req
      all {
        refStack' = takePrefix(refStack, nextDepth),
        implStack' = takePrefix(implStack, nextDepth),
        outBuf' = expectedPopOut(implStack, req, outBuf),
        lastOp' = "pop_ext_ok",
        lastReq' = req,
        lastErr' = false,
        preStack' = implStack,
        preOutBuf' = outBuf,
      }
    }
  }

  action actPopExtShort = {
    val candidates = 1.to(MAX_REQ).filter(req => req > refStack.length())
    all {
      candidates.size() > 0,
      nondet req = oneOf(candidates)
      val nextImplStack =
        if (MODE == "m1_defer_count_check" and implStack.length() > 0)
          takePrefix(implStack, implStack.length() - 1)
        else implStack
      val nextOutBuf =
        if (MODE == "m1_defer_count_check" and implStack.length() > 0)
          writeOutAt(outBuf, req - 1, implStack[implStack.length() - 1])
        else outBuf
      all {
        refStack' = refStack,
        implStack' = nextImplStack,
        outBuf' = nextOutBuf,
        lastOp' = "pop_ext_short",
        lastReq' = req,
        lastErr' = true,
        preStack' = implStack,
        preOutBuf' = outBuf,
      }
    }
  }

  action actReset = all {
    refStack.length() > 0,
    refStack' = [],
    implStack' = [],
    outBuf' = initOutBuf,
    lastOp' = "reset",
    lastReq' = 0,
    lastErr' = false,
    preStack' = implStack,
    preOutBuf' = outBuf,
  }

  action step = any {
    actPush,
    actPopExtSufficient,
    actPopExtShort,
    actReset,
  }

  val invDynstackRefMatch =
    implStack == refStack

  val invDynstackShortPreservesState =
    (lastOp == "pop_ext_short") implies (
      lastErr and
      implStack == preStack and
      outBuf == preOutBuf
    )

  val invDynstackOkOutputMatch =
    (lastOp == "pop_ext_ok") implies (
      not(lastErr) and
      implStack.length() == preStack.length() - lastReq and
      outBuf == expectedPopOut(preStack, lastReq, preOutBuf)
    )

  val invAll =
    invDynstackRefMatch and
    invDynstackShortPreservesState and
    invDynstackOkOutputMatch

  val witnessPopExtSufficient =
    lastOp == "pop_ext_ok" and
    lastReq >= 2 and
    not(lastErr) and
    outBuf == expectedPopOut(preStack, lastReq, preOutBuf)

  val witnessPopExtShort =
    lastOp == "pop_ext_short" and
    preStack.length() >= 1 and
    lastReq > preStack.length() and
    lastErr and
    implStack == preStack and
    outBuf == preOutBuf

  val notWitnessPopExtSufficient = not(witnessPopExtSufficient)
  val notWitnessPopExtShort = not(witnessPopExtShort)
}

module vsf_dynstack {
  import vsf_dynstack_core(
    MAX_DEPTH = 3,
    MAX_REQ = 3,
    SENTINEL = -1,
    MODE = "clean"
  ).*
}

module vsf_dynstack_m1_defer_count_check {
  import vsf_dynstack_core(
    MAX_DEPTH = 3,
    MAX_REQ = 3,
    SENTINEL = -1,
    MODE = "m1_defer_count_check"
  ).*
}
