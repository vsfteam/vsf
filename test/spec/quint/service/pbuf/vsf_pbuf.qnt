// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_pbuf_base", "main": "vsf_pbuf", "expect": "pass", "invariants": ["invPbuf"], "source": "test/spec/quint/README.md §vsf_pbuf"}, {"id": "vsf_pbuf_offset_after_sub", "main": "vsf_pbuf_offset_after_sub", "expect": "violation", "invariants": ["invPbuf"], "source": "test/spec/quint/README.md §vsf_pbuf"}, {"id": "vsf_pbuf_only_zero_len", "main": "vsf_pbuf_only_zero_len", "expect": "violation", "invariants": ["invPbuf"], "source": "test/spec/quint/README.md §vsf_pbuf"}, {"id": "vsf_pbuf_short_inline_ret_nonnull", "main": "vsf_pbuf_short_inline_ret_nonnull", "expect": "violation", "invariants": ["invInit"], "source": "VSF spec vsf_pbuf"}, {"id": "vsf_pbuf_ref_cap_32", "main": "vsf_pbuf_ref_cap_32", "expect": "violation", "invariants": ["invPbuf"], "source": "test/spec/quint/README.md §vsf_pbuf"}]}
module vsf_pbuf_core {
  const MODE: str

  pure val CAP = 4
  pure val HDR_SIZE = 2
  pure val U_MOD = 64
  pure val MAX_REF = 1
  pure val OFFSETS = 0.to(CAP + 1)
  pure val REQ_SIZES = Set(-2, -1, 0, 1, 2, CAP, CAP + 1)
  pure val INIT_INLINE_SIZES = Set(HDR_SIZE - 1, HDR_SIZE, HDR_SIZE + 1, HDR_SIZE + CAP)

  pure def uSub(a: int, b: int): int =
    if (a >= b) a - b else U_MOD + a - b

  pure def toUnsigned(s: int): int =
    if (s >= 0) s else U_MOD + s

  pure def uMin(a: int, b: int): int =
    if (a < b) a else b

  type Pbuf = {
    cap: int,
    size: int,
    indirect: bool,
    noRead: bool,
    noWrite: bool,
    bufInline: bool,
    refCount: int,
    lastOp: str,
    lastOffset: int,
    lastReqSize: int,
    lastRet: int,
    lastCopied: bool,
    lastAdapterCalled: bool,
    lastInitInline: bool,
    lastInitBlockSize: int,
    lastInitRetNull: bool,
    accessOk: bool,
    adapterOk: bool,
    rejectOk: bool,
    initOk: bool,
  }

  var pbuf: Pbuf

  action init = {
    nondet ind = oneOf(Bool)
    nondet nr = oneOf(Bool)
    nondet nw = oneOf(Bool)
    pbuf' = {
      cap: CAP,
      size: CAP,
      indirect: ind,
      noRead: nr,
      noWrite: nw,
      bufInline: false,
      refCount: 0,
      lastOp: "init",
      lastOffset: 0,
      lastReqSize: 0,
      lastRet: 0,
      lastCopied: false,
      lastAdapterCalled: false,
      lastInitInline: false,
      lastInitBlockSize: CAP,
      lastInitRetNull: false,
      accessOk: true,
      adapterOk: true,
      rejectOk: true,
      initOk: true,
    }
  }

  action doInit(inlineMode: bool, blockSize: int): bool = {
    val shouldReject = inlineMode and blockSize < HDR_SIZE
    if (shouldReject) {
      val retNull = MODE != "short_inline_ret_nonnull"
      pbuf' = {
        ...pbuf,
        lastOp: "init",
        lastOffset: 0,
        lastReqSize: blockSize,
        lastRet: if (retNull) 0 else 1,
        lastCopied: false,
        lastAdapterCalled: false,
        lastInitInline: inlineMode,
        lastInitBlockSize: blockSize,
        lastInitRetNull: retNull,
        initOk: pbuf.initOk and retNull,
      }
    } else {
      val newCap = if (inlineMode) blockSize - HDR_SIZE else blockSize
      pbuf' = {
        ...pbuf,
        cap: newCap,
        size: newCap,
        bufInline: inlineMode,
        lastOp: "init",
        lastOffset: 0,
        lastReqSize: blockSize,
        lastRet: 1,
        lastCopied: false,
        lastAdapterCalled: false,
        lastInitInline: inlineMode,
        lastInitBlockSize: blockSize,
        lastInitRetNull: false,
        initOk: pbuf.initOk and newCap >= 0,
      }
    }
  }

  action doWrite(offset: int, reqSize: int): bool = {
    val shouldReject = reqSize <= 0 or pbuf.noWrite or offset >= pbuf.cap
    val rejectedByLen =
      if (MODE == "only_zero_len") reqSize == 0
      else reqSize <= 0
    val rejectedPreSub =
      rejectedByLen or pbuf.noWrite or (MODE != "offset_after_sub" and offset >= pbuf.cap)
    if (rejectedPreSub) {
      pbuf' = {
        ...pbuf,
        lastOp: "write",
        lastOffset: offset,
        lastReqSize: reqSize,
        lastRet: -1,
        lastCopied: false,
        lastAdapterCalled: false,
        rejectOk: pbuf.rejectOk and shouldReject,
      }
    } else {
      val rem = uSub(pbuf.cap, offset)
      if (MODE == "offset_after_sub" and rem == 0) {
        pbuf' = {
          ...pbuf,
          lastOp: "write",
          lastOffset: offset,
          lastReqSize: reqSize,
          lastRet: -1,
          lastCopied: false,
          lastAdapterCalled: false,
          rejectOk: pbuf.rejectOk and shouldReject,
        }
      } else {
        val opSize = uMin(toUnsigned(reqSize), rem)
        val rangeValid = offset >= 0 and opSize > 0 and offset + opSize <= pbuf.cap
        val newSize = opSize + offset
        pbuf' = {
          ...pbuf,
          size: newSize,
          lastOp: "write",
          lastOffset: offset,
          lastReqSize: reqSize,
          lastRet: opSize,
          lastCopied: not(pbuf.indirect),
          lastAdapterCalled: pbuf.indirect,
          accessOk: pbuf.accessOk and (pbuf.indirect or rangeValid),
          adapterOk: pbuf.adapterOk and (not(pbuf.indirect) or (rangeValid and not(shouldReject))),
          rejectOk: pbuf.rejectOk and not(shouldReject),
        }
      }
    }
  }

  action doRead(offset: int, reqSize: int): bool = {
    val shouldReject = reqSize <= 0 or pbuf.noRead or offset >= pbuf.cap
    val rejectedByLen =
      if (MODE == "only_zero_len") reqSize == 0
      else reqSize <= 0
    val rejectedPreSub =
      rejectedByLen or pbuf.noRead or (MODE != "offset_after_sub" and offset >= pbuf.cap)
    if (rejectedPreSub) {
      pbuf' = {
        ...pbuf,
        lastOp: "read",
        lastOffset: offset,
        lastReqSize: reqSize,
        lastRet: -1,
        lastCopied: false,
        lastAdapterCalled: false,
        rejectOk: pbuf.rejectOk and shouldReject,
      }
    } else {
      val rem = uSub(pbuf.cap, offset)
      if (MODE == "offset_after_sub" and rem == 0) {
        pbuf' = {
          ...pbuf,
          lastOp: "read",
          lastOffset: offset,
          lastReqSize: reqSize,
          lastRet: -1,
          lastCopied: false,
          lastAdapterCalled: false,
          rejectOk: pbuf.rejectOk and shouldReject,
        }
      } else {
        val opSize = uMin(toUnsigned(reqSize), rem)
        val rangeValid = offset >= 0 and opSize > 0 and offset + opSize <= pbuf.cap
        pbuf' = {
          ...pbuf,
          lastOp: "read",
          lastOffset: offset,
          lastReqSize: reqSize,
          lastRet: opSize,
          lastCopied: not(pbuf.indirect),
          lastAdapterCalled: pbuf.indirect,
          accessOk: pbuf.accessOk and (pbuf.indirect or rangeValid),
          adapterOk: pbuf.adapterOk and (not(pbuf.indirect) or (rangeValid and not(shouldReject))),
          rejectOk: pbuf.rejectOk and not(shouldReject),
        }
      }
    }
  }

  action doSizeSet(newSize: int): bool = {
    val updated = if (pbuf.noWrite) pbuf.size else uMin(newSize, pbuf.cap)
    pbuf' = {
      ...pbuf,
      size: updated,
      lastOp: "size_set",
      lastOffset: 0,
      lastReqSize: newSize,
      lastRet: 0,
      lastCopied: false,
      lastAdapterCalled: false,
    }
  }

  action doSizeReset: bool = {
    val updated = if (pbuf.noWrite) pbuf.size else pbuf.cap
    pbuf' = {
      ...pbuf,
      size: updated,
      lastOp: "size_reset",
      lastOffset: 0,
      lastReqSize: 0,
      lastRet: 0,
      lastCopied: false,
      lastAdapterCalled: false,
    }
  }

  action doRefIncrease: bool = {
    val limit = if (MODE == "ref_cap_32") MAX_REF + 1 else MAX_REF
    all {
      pbuf.refCount < limit,
      pbuf' = {
        ...pbuf,
        refCount: pbuf.refCount + 1,
        lastOp: "ref_inc",
        lastOffset: 0,
        lastReqSize: 0,
        lastRet: 0,
        lastCopied: false,
        lastAdapterCalled: false,
      }
    }
  }

  action doRefDecrease: bool = {
    all {
      pbuf.refCount > 0,
      pbuf' = {
        ...pbuf,
        refCount: pbuf.refCount - 1,
        lastOp: "ref_dec",
        lastOffset: 0,
        lastReqSize: 0,
        lastRet: 0,
        lastCopied: false,
        lastAdapterCalled: false,
      }
    }
  }

  action step = any {
    nondet bsz = oneOf(INIT_INLINE_SIZES)
    doInit(true, bsz),

    doInit(false, CAP),

    nondet off = oneOf(OFFSETS)
    nondet sz = oneOf(REQ_SIZES)
    doWrite(off, sz),

    nondet off = oneOf(OFFSETS)
    nondet sz = oneOf(REQ_SIZES)
    doRead(off, sz),

    nondet ns = oneOf(0.to(CAP))
    doSizeSet(ns),

    doSizeReset,

    doRefIncrease,

    doRefDecrease,
  }

  val invInit = pbuf.initOk

  val invRef =
    pbuf.refCount >= 0 and pbuf.refCount <= MAX_REF and
    (pbuf.lastOp == "ref_inc" implies pbuf.refCount > 0)

  val invBounds = all {
    pbuf.size >= 0,
    pbuf.size <= pbuf.cap,
    pbuf.accessOk,
    pbuf.adapterOk,
    pbuf.rejectOk,
    invInit,
    invRef,
  }

  invariant invPbuf = invBounds

  val witnessDirectWrite = pbuf.lastOp == "write" and pbuf.lastCopied and pbuf.lastRet > 0
  val witnessIndirectRead = pbuf.lastOp == "read" and pbuf.lastAdapterCalled and pbuf.lastRet > 0
  val witnessRejectOob = pbuf.lastRet == -1 and pbuf.lastOffset >= pbuf.cap and not(pbuf.lastCopied) and not(pbuf.lastAdapterCalled)
  val witnessRejectNeg = pbuf.lastRet == -1 and pbuf.lastReqSize < 0 and not(pbuf.lastCopied) and not(pbuf.lastAdapterCalled)
  val witnessInitShortReject = pbuf.lastOp == "init" and pbuf.lastInitInline and pbuf.lastInitBlockSize == HDR_SIZE - 1 and pbuf.lastInitRetNull
  val witnessInitEqHdr = pbuf.lastOp == "init" and pbuf.lastInitInline and pbuf.lastInitBlockSize == HDR_SIZE and not(pbuf.lastInitRetNull) and pbuf.cap == 0 and pbuf.bufInline
  val witnessInitHdrPlus1 = pbuf.lastOp == "init" and pbuf.lastInitInline and pbuf.lastInitBlockSize == HDR_SIZE + 1 and not(pbuf.lastInitRetNull) and pbuf.cap == 1 and pbuf.bufInline
}

module vsf_pbuf {
  import vsf_pbuf_core(MODE = "fixed").*
}

module vsf_pbuf_offset_after_sub {
  import vsf_pbuf_core(MODE = "offset_after_sub").*
}

module vsf_pbuf_only_zero_len {
  import vsf_pbuf_core(MODE = "only_zero_len").*
}

module vsf_pbuf_short_inline_ret_nonnull {
  import vsf_pbuf_core(MODE = "short_inline_ret_nonnull").*
}

module vsf_pbuf_ref_cap_32 {
  import vsf_pbuf_core(MODE = "ref_cap_32").*
}
