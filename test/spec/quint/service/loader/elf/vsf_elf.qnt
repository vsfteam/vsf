// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_elf_safety", "main": "vsf_elf", "expect": "pass", "invariants": ["Safety"], "source": "VSF spec vsf_elf"}, {"id": "vsf_elf_witness_two_cycles", "main": "vsf_elf", "expect": "violation", "invariants": ["noWitnessTwoFullCycles"], "source": "VSF spec vsf_elf"}, {"id": "vsf_elf_m_stale_flags_on_reload", "main": "vsf_elf_m_stale_flags_on_reload", "expect": "violation", "invariants": ["invCallbackMatch"], "source": "VSF spec vsf_elf"}, {"id": "vsf_elf_m_init_twice", "main": "vsf_elf_m_init_twice", "expect": "violation", "invariants": ["invInitOrderAndAtMostOnce"], "source": "VSF spec vsf_elf"}, {"id": "vsf_elf_m_fini_before_init", "main": "vsf_elf_m_fini_before_init", "expect": "violation", "invariants": ["invFiniAfterInitReverseAtMostOnce"], "source": "VSF spec vsf_elf"}, {"id": "vsf_elf_m_fini_forward_order", "main": "vsf_elf_m_fini_forward_order", "expect": "violation", "invariants": ["invFiniAfterInitReverseAtMostOnce"], "source": "VSF spec vsf_elf"}]}
module vsf_elf_core {
  const MAX_CYCLES: int
  const INIT_LEN: int
  const FINI_LEN: int
  const MODE: str

  var loaded: bool
  var cycle: int
  var hasInitArr: bool
  var hasFiniArr: bool
  var initDone: bool
  var finiDone: bool
  var implInitLog: List[int]
  var implFiniLog: List[int]
  var refInitCalled: bool
  var refFiniCalled: bool
  var refInitLog: List[int]
  var refFiniLog: List[int]
  var completedFullCycles: int
  var negRejectSeen: bool
  var negDomainOk: bool

  pure val forwardInitSeq: List[int] =
    range(0, INIT_LEN)

  pure val reverseFiniSeq: List[int] =
    range(0, FINI_LEN).foldl([], (acc, i) => acc.append(FINI_LEN - 1 - i))

  pure val forwardFiniSeq: List[int] =
    range(0, FINI_LEN)

  action init = all {
    loaded' = false,
    cycle' = 0,
    hasInitArr' = false,
    hasFiniArr' = false,
    initDone' = false,
    finiDone' = false,
    implInitLog' = [],
    implFiniLog' = [],
    refInitCalled' = false,
    refFiniCalled' = false,
    refInitLog' = [],
    refFiniLog' = [],
    completedFullCycles' = 0,
    negRejectSeen' = false,
    negDomainOk' = true,
  }

  action actLoad = all {
    not(loaded),
    cycle < MAX_CYCLES,
    nondet nextHasInit = oneOf(Set(true, false))
    nondet nextHasFini = oneOf(Set(true, false))
    val keepStale = MODE == "stale_flags_on_reload" and cycle >= 1
    all {
      loaded' = true,
      cycle' = cycle + 1,
      hasInitArr' = nextHasInit,
      hasFiniArr' = nextHasFini,
      initDone' = if (keepStale) initDone else false,
      finiDone' = if (keepStale) finiDone else false,
      implInitLog' = [],
      implFiniLog' = [],
      refInitCalled' = false,
      refFiniCalled' = false,
      refInitLog' = [],
      refFiniLog' = [],
      completedFullCycles' = completedFullCycles,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actCallInit = all {
    loaded,
    implInitLog.length() < INIT_LEN * 2,
    val canRunImpl = hasInitArr and (if (MODE == "init_twice") true else not(initDone))
    val canRunRef = hasInitArr and not(refInitCalled)
    all {
      loaded' = loaded,
      cycle' = cycle,
      hasInitArr' = hasInitArr,
      hasFiniArr' = hasFiniArr,
      initDone' = if (canRunImpl) true else initDone,
      finiDone' = finiDone,
      implInitLog' = if (canRunImpl) implInitLog.concat(forwardInitSeq) else implInitLog,
      implFiniLog' = implFiniLog,
      refInitCalled' = if (canRunRef) true else refInitCalled,
      refFiniCalled' = refFiniCalled,
      refInitLog' = if (canRunRef) forwardInitSeq else refInitLog,
      refFiniLog' = refFiniLog,
      completedFullCycles' = completedFullCycles,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actCallFini = all {
    loaded,
    implFiniLog.length() < FINI_LEN * 2,
    val initGuard = if (MODE == "fini_before_init") true else initDone
    val canRunImpl = hasFiniArr and initGuard and not(finiDone)
    val runSeq = if (MODE == "fini_forward_order") forwardFiniSeq else reverseFiniSeq
    val canRunRef = hasFiniArr and refInitCalled and not(refFiniCalled)
    all {
      loaded' = loaded,
      cycle' = cycle,
      hasInitArr' = hasInitArr,
      hasFiniArr' = hasFiniArr,
      initDone' = initDone,
      finiDone' = if (canRunImpl) true else finiDone,
      implInitLog' = implInitLog,
      implFiniLog' = if (canRunImpl) implFiniLog.concat(runSeq) else implFiniLog,
      refInitCalled' = refInitCalled,
      refFiniCalled' = if (canRunRef) true else refFiniCalled,
      refInitLog' = refInitLog,
      refFiniLog' = if (canRunRef) reverseFiniSeq else refFiniLog,
      completedFullCycles' = completedFullCycles,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actCleanup = all {
    loaded,
    val keepStale = MODE == "stale_flags_on_reload"
    val finishedFull = refInitCalled and refFiniCalled and implInitLog == refInitLog and implFiniLog == refFiniLog
    all {
      loaded' = false,
      cycle' = cycle,
      hasInitArr' = false,
      hasFiniArr' = false,
      initDone' = if (keepStale) initDone else false,
      finiDone' = if (keepStale) finiDone else false,
      implInitLog' = [],
      implFiniLog' = [],
      refInitCalled' = false,
      refFiniCalled' = false,
      refInitLog' = [],
      refFiniLog' = [],
      completedFullCycles' = if (finishedFull and completedFullCycles < MAX_CYCLES) completedFullCycles + 1 else completedFullCycles,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actStutter = all {
    not(loaded),
    cycle == MAX_CYCLES,
    loaded' = loaded,
    cycle' = cycle,
    hasInitArr' = hasInitArr,
    hasFiniArr' = hasFiniArr,
    initDone' = initDone,
    finiDone' = finiDone,
    implInitLog' = implInitLog,
    implFiniLog' = implFiniLog,
    refInitCalled' = refInitCalled,
    refFiniCalled' = refFiniCalled,
    refInitLog' = refInitLog,
    refFiniLog' = refFiniLog,
    completedFullCycles' = completedFullCycles,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action negRejectMalformedElf(kind: str): bool = all {
    not(loaded),
    Set("invalid_magic", "truncated_header", "oob_section_offset").contains(kind),
    loaded' = false,
    cycle' = cycle,
    hasInitArr' = hasInitArr,
    hasFiniArr' = hasFiniArr,
    initDone' = initDone,
    finiDone' = finiDone,
    implInitLog' = implInitLog,
    implFiniLog' = implFiniLog,
    refInitCalled' = refInitCalled,
    refFiniCalled' = refFiniCalled,
    refInitLog' = refInitLog,
    refFiniLog' = refFiniLog,
    completedFullCycles' = completedFullCycles,
    negRejectSeen' = true,
    negDomainOk' = (negDomainOk and not(loaded)),
  }

  action step = any {
    actLoad,
    actCallInit,
    actCallFini,
    actCleanup,
    negRejectMalformedElf("invalid_magic"),
    negRejectMalformedElf("truncated_header"),
    negRejectMalformedElf("oob_section_offset"),
    actStutter,
  }

  val invInitOrderAndAtMostOnce =
    implInitLog == refInitLog

  val invFiniAfterInitReverseAtMostOnce =
    implFiniLog == refFiniLog

  val invCallbackMatch =
    invInitOrderAndAtMostOnce and invFiniAfterInitReverseAtMostOnce

  val invFlagsResetWhenIdle =
    not(loaded) implies (not(initDone) and not(finiDone))

  val Safety =
    invCallbackMatch and invFlagsResetWhenIdle and negDomainOk

  val witnessTwoFullCycles =
    completedFullCycles >= 2

  val noWitnessTwoFullCycles =
    not(witnessTwoFullCycles)
}

module vsf_elf {
  import vsf_elf_core(
    MAX_CYCLES = 2,
    INIT_LEN = 2,
    FINI_LEN = 2,
    MODE = "fixed"
  ).*
}

module vsf_elf_m_stale_flags_on_reload {
  import vsf_elf_core(
    MAX_CYCLES = 2,
    INIT_LEN = 2,
    FINI_LEN = 2,
    MODE = "stale_flags_on_reload"
  ).*
}

module vsf_elf_m_init_twice {
  import vsf_elf_core(
    MAX_CYCLES = 2,
    INIT_LEN = 2,
    FINI_LEN = 2,
    MODE = "init_twice"
  ).*
}

module vsf_elf_m_fini_before_init {
  import vsf_elf_core(
    MAX_CYCLES = 2,
    INIT_LEN = 2,
    FINI_LEN = 2,
    MODE = "fini_before_init"
  ).*
}

module vsf_elf_m_fini_forward_order {
  import vsf_elf_core(
    MAX_CYCLES = 2,
    INIT_LEN = 2,
    FINI_LEN = 2,
    MODE = "fini_forward_order"
  ).*
}
