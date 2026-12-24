// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_test_safety", "main": "vsf_test", "expect": "pass", "invariants": ["invAll"], "source": "source/component/test/vsf_test/"}, {"id": "vsf_test_mut_run_bad_crc", "main": "vsf_test_mut_run_bad_crc", "expect": "violation", "invariants": ["invAll"], "source": "source/component/test/vsf_test/vsf_spec_seq.c"}, {"id": "vsf_test_mut_skip_wdt_recovery", "main": "vsf_test_mut_skip_wdt_recovery", "expect": "violation", "invariants": ["invAll"], "source": "source/component/test/vsf_test/vsf_test_persist.c"}, {"id": "vsf_test_mut_global_pool_lock", "main": "vsf_test_mut_global_pool_lock", "expect": "violation", "invariants": ["invAll"], "source": "source/component/test/vsf_test/vsf_spec_runner.c"}, {"id": "vsf_test_mut_overflow_keeps_ready", "main": "vsf_test_mut_overflow_keeps_ready", "expect": "violation", "invariants": ["invAll"], "source": "source/component/test/vsf_test/vsf_spec_seq.c"}]}
// VSF Test Engine, WDT Persist Recovery, Spec Seq Session & Multi-Instance Isolation Spec
// Target: source/component/test/vsf_test/

module vsf_test_core {
  const MODE: str
  const MAX_STEPS: int
  const MAX_POOL: int
  const MAX_CASES: int

  type SeqState = str // "IDLE" | "LOADING" | "READY" | "RUNNING" | "LOCKED_ERR"

  type InstState = {
    engInit: bool,
    engRunning: bool,
    engFaults: Set[int],
    persistInProg: bool,
    persistCase: int,
    wdtPending: bool,
    poolLocked: bool,
    seqState: SeqState,
    seqTotal: int,
    seqLoaded: int,
    seqPool: int,
    seqCrcOk: bool,
    seqOverflowed: bool,
  }

  type SysState = {
    insts: int -> InstState,
    badExecFlag: bool,
    wdtRecoveryOk: bool,
    isolationOk: bool,
  }

  var s: SysState

  pure val INSTS = Set(0, 1)

  pure val INIT_INST: InstState = {
    engInit: false,
    engRunning: false,
    engFaults: Set(),
    persistInProg: false,
    persistCase: 0,
    wdtPending: false,
    poolLocked: false,
    seqState: "IDLE",
    seqTotal: 0,
    seqLoaded: 0,
    seqPool: 0,
    seqCrcOk: false,
    seqOverflowed: false,
  }

  pure def other(i: int): int = if (i == 0) 1 else 0

  action init = {
    s' = {
      insts: INSTS.mapBy(_ => INIT_INST),
      badExecFlag: false,
      wdtRecoveryOk: true,
      isolationOk: true,
    }
  }

  // ---- vsf_test engine + WDT persist recovery ----

  action actEngineInitAndFaultCheck(i: int): bool = {
    val cur = s.insts.get(i)
    val recovered = cur.wdtPending and cur.persistInProg
    val nextFaults =
      if (recovered and (MODE != "mut_skip_wdt_recovery"))
        cur.engFaults.union(Set(cur.persistCase))
      else cur.engFaults
    val nextPersist = if (recovered) false else cur.persistInProg
    val recCheck =
      if (recovered) nextFaults.contains(cur.persistCase) and not(nextPersist)
      else true
    all {
      not(cur.engInit),
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          engInit: true,
          engFaults: nextFaults,
          persistInProg: nextPersist,
          wdtPending: false,
        }),
        wdtRecoveryOk: s.wdtRecoveryOk and recCheck,
      }
    }
  }

  action actEngineStartCase(i: int, caseIdx: int): bool = {
    val cur = s.insts.get(i)
    all {
      0 <= caseIdx,
      caseIdx < MAX_CASES,
      cur.engInit,
      not(cur.engRunning),
      not(cur.engFaults.contains(caseIdx)),
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          engRunning: true,
          persistInProg: true,
          persistCase: caseIdx,
        }),
      }
    }
  }

  action actEngineFinishCase(i: int, cleanupTimeout: bool): bool = {
    val cur = s.insts.get(i)
    val nextInsts =
      if (cleanupTimeout and (MODE == "mut_global_pool_lock"))
        INSTS.mapBy(k =>
          if (k == i) { ...cur, engRunning: false, persistInProg: false, poolLocked: true }
          else { ...s.insts.get(k), poolLocked: true }
        )
      else
        s.insts.set(i, {
          ...cur,
          engRunning: false,
          persistInProg: false,
          poolLocked: cur.poolLocked or cleanupTimeout,
        })
    val j = other(i)
    val iso = nextInsts.get(j) == s.insts.get(j)
    all {
      cur.engInit,
      cur.engRunning,
      s' = {
        ...s,
        insts: nextInsts,
        isolationOk: s.isolationOk and iso,
      }
    }
  }

  action actEngineWdtReset(i: int): bool = {
    val cur = s.insts.get(i)
    all {
      cur.engInit,
      cur.engRunning,
      cur.persistInProg,
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          engInit: false,
          engRunning: false,
          wdtPending: true,
          seqState: "IDLE",
          seqTotal: 0,
          seqLoaded: 0,
          seqPool: 0,
          seqCrcOk: false,
          seqOverflowed: false,
        }),
      }
    }
  }

  action actEngineFaultClear(i: int): bool = {
    val cur = s.insts.get(i)
    all {
      cur.engInit,
      not(cur.engRunning),
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          engFaults: Set(),
          persistInProg: false,
        }),
      }
    }
  }

  // ---- vsf_spec_seq session state machine ----

  action actSeqBegin(i: int, totalSteps: int, crcOk: bool): bool = {
    val cur = s.insts.get(i)
    val nextInsts = s.insts.set(i, {
      ...cur,
      seqState: "LOADING",
      seqTotal: totalSteps,
      seqLoaded: 0,
      seqPool: 0,
      seqCrcOk: crcOk,
      seqOverflowed: false,
    })
    val j = other(i)
    val iso = nextInsts.get(j) == s.insts.get(j)
    all {
      cur.engInit,
      not(cur.engRunning),
      not(cur.poolLocked),
      cur.seqState != "RUNNING",
      1 <= totalSteps,
      totalSteps <= MAX_STEPS,
      s' = {
        ...s,
        insts: nextInsts,
        isolationOk: s.isolationOk and iso,
      }
    }
  }

  action actSeqPool(i: int, batch: int): bool = {
    val cur = s.insts.get(i)
    val over = cur.seqPool + batch > MAX_POOL
    all {
      cur.seqState == "LOADING",
      cur.seqLoaded == 0,
      1 <= batch,
      batch <= MAX_POOL + 1,
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          seqState: if (over) "LOCKED_ERR" else cur.seqState,
          seqPool: if (over) cur.seqPool else cur.seqPool + batch,
        }),
      }
    }
  }

  action actSeqAdd(i: int, batch: int, validateOk: bool): bool = {
    val cur = s.insts.get(i)
    val st = cur.seqState
    val over = (st == "READY") or (cur.seqLoaded + batch > cur.seqTotal)
    val doneLoading = (cur.seqLoaded + batch == cur.seqTotal)
    val failValidate = not(over) and doneLoading and not(validateOk)
    val nextSt =
      if (st == "LOCKED_ERR") st
      else if (over or failValidate) "LOCKED_ERR"
      else if (doneLoading) "READY"
      else st
    val nextLoad =
      if ((st == "LOADING") and not(over) and not(failValidate))
        cur.seqLoaded + batch
      else cur.seqLoaded
    all {
      (st == "LOADING") or (st == "READY") or (st == "LOCKED_ERR"),
      1 <= batch,
      batch <= MAX_STEPS,
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          seqState: nextSt,
          seqLoaded: nextLoad,
        }),
      }
    }
  }

  action actSeqOverflow(i: int): bool = {
    val cur = s.insts.get(i)
    val nextSt = if (MODE == "mut_overflow_keeps_ready") cur.seqState else "LOCKED_ERR"
    all {
      cur.seqState != "IDLE",
      cur.seqState != "RUNNING",
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          seqState: nextSt,
          seqOverflowed: true,
        }),
      }
    }
  }

  action actSeqRun(i: int): bool = {
    val cur = s.insts.get(i)
    val validPre = (cur.seqState == "READY")
      and (cur.seqLoaded == cur.seqTotal)
      and cur.seqCrcOk
      and not(cur.seqOverflowed)
      and not(cur.poolLocked)
    all {
      cur.engInit,
      not(cur.engRunning),
      not(cur.poolLocked),
      cur.seqState == "READY",
      cur.seqLoaded == cur.seqTotal,
      if (MODE == "mut_run_bad_crc") true else cur.seqCrcOk,
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          seqState: "IDLE",
          seqTotal: 0,
          seqLoaded: 0,
          seqPool: 0,
          seqCrcOk: false,
          seqOverflowed: false,
        }),
        badExecFlag: s.badExecFlag or not(validPre),
      }
    }
  }

  action actSeqAbort(i: int): bool = {
    val cur = s.insts.get(i)
    all {
      cur.seqState != "RUNNING",
      s' = {
        ...s,
        insts: s.insts.set(i, {
          ...cur,
          seqState: "IDLE",
          seqTotal: 0,
          seqLoaded: 0,
          seqPool: 0,
          seqCrcOk: false,
          seqOverflowed: false,
        }),
      }
    }
  }

  action step = {
    nondet i = oneOf(INSTS)
    nondet caseIdx = oneOf(0.to(MAX_CASES - 1))
    nondet steps = oneOf(1.to(MAX_STEPS))
    nondet poolBatch = oneOf(1.to(MAX_POOL + 1))
    nondet crcOk = oneOf(Set(true, false))
    nondet valOk = oneOf(Set(true, false))
    nondet tmo = oneOf(Set(true, false))
    any {
      actEngineInitAndFaultCheck(i),
      actEngineStartCase(i, caseIdx),
      actEngineFinishCase(i, tmo),
      actEngineWdtReset(i),
      actEngineFaultClear(i),
      actSeqBegin(i, steps, crcOk),
      actSeqPool(i, poolBatch),
      actSeqAdd(i, steps, valOk),
      actSeqOverflow(i),
      actSeqRun(i),
      actSeqAbort(i),
    }
  }

  val invSeqBounds = INSTS.forall(i => {
    val cur = s.insts.get(i)
    all {
      cur.seqLoaded >= 0,
      cur.seqLoaded <= cur.seqTotal,
      cur.seqTotal <= MAX_STEPS,
      cur.seqPool >= 0,
      cur.seqPool <= MAX_POOL,
      (cur.seqState == "READY") implies (cur.seqTotal > 0 and cur.seqLoaded == cur.seqTotal),
      (cur.seqState == "IDLE") implies (cur.seqTotal == 0 and cur.seqLoaded == 0 and cur.seqPool == 0),
    }
  })

  val invNoExecOnBadCrcOrOverflow = not(s.badExecFlag)
  val invWdtRecovery = s.wdtRecoveryOk
  val invMultiInstanceIsolation = s.isolationOk

  invariant invAll =
    invSeqBounds and invNoExecOnBadCrcOrOverflow and invWdtRecovery and invMultiInstanceIsolation
}

module vsf_test {
  import vsf_test_core(MODE = "clean", MAX_STEPS = 4, MAX_POOL = 2, MAX_CASES = 2).*
}

module vsf_test_mut_run_bad_crc {
  import vsf_test_core(MODE = "mut_run_bad_crc", MAX_STEPS = 4, MAX_POOL = 2, MAX_CASES = 2).*
}

module vsf_test_mut_skip_wdt_recovery {
  import vsf_test_core(MODE = "mut_skip_wdt_recovery", MAX_STEPS = 4, MAX_POOL = 2, MAX_CASES = 2).*
}

module vsf_test_mut_global_pool_lock {
  import vsf_test_core(MODE = "mut_global_pool_lock", MAX_STEPS = 4, MAX_POOL = 2, MAX_CASES = 2).*
}

module vsf_test_mut_overflow_keeps_ready {
  import vsf_test_core(MODE = "mut_overflow_keeps_ready", MAX_STEPS = 4, MAX_POOL = 2, MAX_CASES = 2).*
}
