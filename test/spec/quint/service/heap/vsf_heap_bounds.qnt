// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_heap_bounds_safety", "main": "vsf_heap_bounds", "expect": "pass", "invariants": ["invBoundsSafety"], "source": "source/service/heap/vsf_heap.c (PR #387 bounds & overflow)"}, {"id": "vsf_heap_bounds_m1_unclamped_msb32_shift", "main": "vsf_heap_bounds_m1_unclamped_msb32_shift", "expect": "violation", "invariants": ["invBoundsSafety"], "source": "source/service/heap/vsf_heap.c (PR #387 msb32 shift mutant)"}, {"id": "vsf_heap_bounds_m2_calloc_wrap_no_check", "main": "vsf_heap_bounds_m2_calloc_wrap_no_check", "expect": "violation", "invariants": ["invBoundsSafety"], "source": "source/service/heap/vsf_heap.c (PR #387 calloc overflow mutant)"}, {"id": "vsf_heap_bounds_m3_strdup_oom_deref_mcb", "main": "vsf_heap_bounds_m3_strdup_oom_deref_mcb", "expect": "violation", "invariants": ["invBoundsSafety"], "source": "source/service/heap/vsf_heap.c (PR #387 strdup OOM trace mutant)"}]}
// Verification model for VSF heap bounds & overflow guards (PR #387):
// Uses 16-bit word-width exact isomorphism (U16_MAX = 65535, MSB_BOUNDARY = 32769 = 0x8001)
// so TLC stays within 31-bit integer limits while capturing the exact shift/wrap algebra:
// 1) vsf_heap_get_freelist(size=0, size>=MSB_BOUNDARY, general):
//    no negative shift UB on msb==-1 and clamps >=MSB_BOUNDARY to top bucket.
// 2) vsf_heap_calloc(n, size):
//    rejects n != 0 and size > U_MAX / n without allocating wrapped buffer.
// 3) vsf_heap_strdup(str, oom):
//    under VSF_HEAP_CFG_TRACE_LEAKAGE, guards mcb->caller write on new_str != NULL.
module vsf_heap_bounds_core {
  const MODE: str

  pure val U_MAX = 65535
  pure val U_WRAP = 65536
  pure val MSB_BOUNDARY = 32769 // isomorphic to 0x80000001 at 16-bit word width
  pure val FREELIST_NUM = 8

  pure val REQ_SIZES = Set(0, 1, 16, 31, 32, 33, 128, 32768, 32769, 65535)
  pure val CALLOC_N = Set(0, 1, 2, 257)
  pure val CALLOC_SIZES = Set(0, 4, 256, 32768)

  pure def msbW(v: int): int =
    if (v <= 0) -1
    else if (v >= 32768) 15
    else if (v >= 1024) 10
    else if (v >= 64) 6
    else if (v >= 32) 5
    else if (v >= 16) 4
    else 0

  pure def pow2(k: int): int =
    if (k <= 0) 1
    else if (k == 4) 16
    else if (k == 5) 32
    else if (k == 6) 64
    else if (k == 10) 1024
    else 32768

  var checked: bool
  var shiftUb: bool
  var nullDeref: bool
  var outOfRangeIdx: bool
  var wrapAlloc: bool
  var overflowClampedOk: bool

  action init = all {
    checked' = false,
    shiftUb' = false,
    nullDeref' = false,
    outOfRangeIdx' = false,
    wrapAlloc' = false,
    overflowClampedOk' = true,
  }

  action actCheckFreelist = all {
    nondet sz = oneOf(REQ_SIZES)
    nondet isAlloc = oneOf(Set(true, false))
    if (MODE == "m1_unclamped_msb32_shift") {
      val m0 = msbW(sz)
      val ub0 = isAlloc and m0 < 0
      val sz1 =
        if (isAlloc and m0 >= 0) {
          val flSz = pow2(m0)
          if (sz > flSz) (flSz * 2) % U_WRAP else sz
        } else sz
      val m1 = msbW(sz1)
      val rawIdx = if (m1 < 5) 0 else if (m1 - 4 >= FREELIST_NUM) FREELIST_NUM - 1 else m1 - 4
      val clampOk = (sz >= MSB_BOUNDARY and isAlloc) implies (rawIdx == FREELIST_NUM - 1)
      all {
        checked' = true,
        shiftUb' = (shiftUb or ub0),
        nullDeref' = nullDeref,
        outOfRangeIdx' = (outOfRangeIdx or (rawIdx < 0 or rawIdx >= FREELIST_NUM)),
        wrapAlloc' = wrapAlloc,
        overflowClampedOk' = (overflowClampedOk and clampOk),
      }
    } else {
      val m0 = msbW(sz)
      val ub0 = false
      val m1 =
        if (isAlloc and m0 >= 0) {
          val flSz = pow2(m0)
          if (sz > flSz) m0 + 1 else m0
        } else m0
      val rawIdx = if (m1 < 5) 0 else if (m1 - 4 >= FREELIST_NUM) FREELIST_NUM - 1 else m1 - 4
      val clampOk = (sz >= MSB_BOUNDARY and isAlloc) implies (rawIdx == FREELIST_NUM - 1)
      all {
        checked' = true,
        shiftUb' = (shiftUb or ub0),
        nullDeref' = nullDeref,
        outOfRangeIdx' = (outOfRangeIdx or (rawIdx < 0 or rawIdx >= FREELIST_NUM)),
        wrapAlloc' = wrapAlloc,
        overflowClampedOk' = (overflowClampedOk and clampOk),
      }
    }
  }

  action actCheckCalloc = all {
    nondet n = oneOf(CALLOC_N)
    nondet sz = oneOf(CALLOC_SIZES)
    val overflows = n != 0 and sz > U_MAX / n
    val allocated =
      if (MODE == "m2_calloc_wrap_no_check") true
      else not(overflows)
    all {
      checked' = true,
      shiftUb' = shiftUb,
      nullDeref' = nullDeref,
      outOfRangeIdx' = outOfRangeIdx,
      wrapAlloc' = (wrapAlloc or (overflows and allocated)),
      overflowClampedOk' = overflowClampedOk,
    }
  }

  action actCheckStrdup = all {
    nondet isNullStr = oneOf(Set(true, false))
    nondet oom = oneOf(Set(true, false))
    val didAlloc = not(isNullStr) and not(oom)
    val derefMcb =
      if (MODE == "m3_strdup_oom_deref_mcb") not(isNullStr)
      else didAlloc
    val derefBad = derefMcb and not(didAlloc)
    all {
      checked' = true,
      shiftUb' = shiftUb,
      nullDeref' = (nullDeref or derefBad),
      outOfRangeIdx' = outOfRangeIdx,
      wrapAlloc' = wrapAlloc,
      overflowClampedOk' = overflowClampedOk,
    }
  }

  action step = any {
    actCheckFreelist,
    actCheckCalloc,
    actCheckStrdup,
  }

  val invBoundsSafety = all {
    not(shiftUb),
    not(nullDeref),
    not(outOfRangeIdx),
    not(wrapAlloc),
    overflowClampedOk,
  }
}

module vsf_heap_bounds {
  import vsf_heap_bounds_core(MODE = "fixed").*
}

module vsf_heap_bounds_m1_unclamped_msb32_shift {
  import vsf_heap_bounds_core(MODE = "m1_unclamped_msb32_shift").*
}

module vsf_heap_bounds_m2_calloc_wrap_no_check {
  import vsf_heap_bounds_core(MODE = "m2_calloc_wrap_no_check").*
}

module vsf_heap_bounds_m3_strdup_oom_deref_mcb {
  import vsf_heap_bounds_core(MODE = "m3_strdup_oom_deref_mcb").*
}
