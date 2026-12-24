// @quint-json {"repo": "vsf", "suite": "shell", "entries": [{"id": "vsf_linux_crypto_safety", "main": "vsf_linux_crypto", "expect": "pass", "invariants": ["invSafety"], "source": "VSF spec vsf_linux_crypto", "smoke": true}, {"id": "vsf_linux_crypto_mut_skip_first_rollback", "main": "vsf_linux_crypto_mut_skip_first_rollback", "expect": "violation", "invariants": ["invIdleRegistryMatch"], "source": "VSF spec vsf_linux_crypto", "smoke": true}, {"id": "vsf_linux_crypto_mut_unregister_colliding", "main": "vsf_linux_crypto_mut_unregister_colliding", "expect": "violation", "invariants": ["invPreExistingPreserved"], "source": "VSF spec vsf_linux_crypto"}, {"id": "vsf_linux_crypto_mut_clobber_ret", "main": "vsf_linux_crypto_mut_clobber_ret", "expect": "violation", "invariants": ["invReturnCodePreserved"], "source": "VSF spec vsf_linux_crypto"}, {"id": "vsf_linux_crypto_wit_partial_eexist", "main": "vsf_linux_crypto", "expect": "violation", "invariants": ["noWitnessPartialCommitEexist"], "source": "VSF spec vsf_linux_crypto"}, {"id": "vsf_linux_crypto_wit_shash_partial_eexist", "main": "vsf_linux_crypto", "expect": "violation", "invariants": ["noWitnessShashPartialEexist"], "source": "VSF spec vsf_linux_crypto"}, {"id": "vsf_linux_crypto_wit_akcipher_partial_eexist", "main": "vsf_linux_crypto", "expect": "violation", "invariants": ["noWitnessAkcipherPartialEexist"], "source": "VSF spec vsf_linux_crypto"}, {"id": "vsf_linux_crypto_wit_kpp_partial_eexist", "main": "vsf_linux_crypto", "expect": "violation", "invariants": ["noWitnessKppPartialEexist"], "source": "VSF spec vsf_linux_crypto"}]}
module vsf_linux_crypto_core {
  const MODE: str

  pure val ALL_ALGS: Set[int] = Set(0, 1, 2)
  pure val FAMILIES: Set[str] = Set("shash", "akcipher", "kpp")
  pure val ALL_BATCHES: Set[List[int]] = Set(
    [0], [1], [2],
    [0, 1], [0, 2], [1, 0], [1, 2], [2, 0], [2, 1],
    [0, 1, 2], [0, 2, 1], [1, 0, 2], [1, 2, 0], [2, 0, 1], [2, 1, 0]
  )

  pure val RET_OK: int = 0
  pure val RET_EEXIST: int = -17

  var phase: str
  var family: str
  var batch: List[int]
  var idx: int
  var reg: Set[int]
  var refReg: Set[int]
  var preReg: Set[int]
  var lastRet: int
  var expectedRet: int
  var seenPartialEexist: bool

  pure def listToSet(xs: List[int]): Set[int] =
    xs.foldl(Set(), (acc, x) => acc.union(Set(x)))

  action init = all {
    phase' = "IDLE",
    family' = "none",
    batch' = [],
    idx' = 0,
    reg' = Set(),
    refReg' = Set(),
    preReg' = Set(),
    lastRet' = RET_OK,
    expectedRet' = RET_OK,
    seenPartialEexist' = false,
  }

  action actSingleRegister = all {
    phase == "IDLE",
    nondet a = oneOf(ALL_ALGS)
    val alreadyReg = a.in(reg)
    val nextReg = if (alreadyReg) reg else reg.union(Set(a))
    val ret = if (alreadyReg) RET_EEXIST else RET_OK
    all {
      phase' = "IDLE",
      family' = "none",
      batch' = [],
      idx' = 0,
      reg' = nextReg,
      refReg' = nextReg,
      preReg' = nextReg,
      lastRet' = ret,
      expectedRet' = ret,
      seenPartialEexist' = seenPartialEexist,
    }
  }

  action actSingleUnregister = all {
    phase == "IDLE",
    nondet a = oneOf(ALL_ALGS)
    val nextReg = reg.exclude(Set(a))
    all {
      phase' = "IDLE",
      family' = "none",
      batch' = [],
      idx' = 0,
      reg' = nextReg,
      refReg' = nextReg,
      preReg' = nextReg,
      lastRet' = RET_OK,
      expectedRet' = RET_OK,
      seenPartialEexist' = seenPartialEexist,
    }
  }

  action actBatchStart = all {
    phase == "IDLE",
    nondet fam = oneOf(FAMILIES)
    nondet b = oneOf(ALL_BATCHES)
    all {
      phase' = "REG",
      family' = fam,
      batch' = b,
      idx' = 0,
      reg' = reg,
      refReg' = refReg,
      preReg' = reg,
      lastRet' = lastRet,
      expectedRet' = expectedRet,
      seenPartialEexist' = seenPartialEexist,
    }
  }

  action actBatchStepReg = all {
    phase == "REG",
    if (idx == batch.length()) {
      val nextRef = preReg.union(listToSet(batch))
      all {
        phase' = "IDLE",
        family' = family,
        batch' = [],
        idx' = 0,
        reg' = reg,
        refReg' = nextRef,
        preReg' = reg,
        lastRet' = RET_OK,
        expectedRet' = RET_OK,
        seenPartialEexist' = seenPartialEexist,
      }
    } else {
      val a = batch[idx]
      if (not(a.in(reg))) {
        all {
          phase' = "REG",
          family' = family,
          batch' = batch,
          idx' = idx + 1,
          reg' = reg.union(Set(a)),
          refReg' = refReg,
          preReg' = preReg,
          lastRet' = lastRet,
          expectedRet' = expectedRet,
          seenPartialEexist' = seenPartialEexist,
        }
      } else {
        val nextIdx =
          if (MODE == "skip_first_rollback" and idx >= 1) idx - 2
          else if (MODE == "unregister_colliding") idx
          else idx - 1
        all {
          phase' = "ROLLBACK",
          family' = family,
          batch' = batch,
          idx' = nextIdx,
          reg' = reg,
          refReg' = refReg,
          preReg' = preReg,
          lastRet' = RET_EEXIST,
          expectedRet' = RET_EEXIST,
          seenPartialEexist' = (seenPartialEexist or idx >= 1),
        }
      }
    }
  }

  action actBatchStepRollback = all {
    phase == "ROLLBACK",
    if (idx < 0) {
      all {
        phase' = "IDLE",
        family' = family,
        batch' = [],
        idx' = 0,
        reg' = reg,
        refReg' = preReg,
        preReg' = preReg,
        lastRet' = if (MODE == "clobber_ret") RET_OK else lastRet,
        expectedRet' = expectedRet,
        seenPartialEexist' = seenPartialEexist,
      }
    } else {
      val a = batch[idx]
      all {
        phase' = "ROLLBACK",
        family' = family,
        batch' = batch,
        idx' = idx - 1,
        reg' = reg.exclude(Set(a)),
        refReg' = refReg,
        preReg' = preReg,
        lastRet' = lastRet,
        expectedRet' = expectedRet,
        seenPartialEexist' = seenPartialEexist,
      }
    }
  }

  action step = any {
    actSingleRegister,
    actSingleUnregister,
    actBatchStart,
    actBatchStepReg,
    actBatchStepRollback,
  }

  val invIdleRegistryMatch =
    phase == "IDLE" implies reg == refReg

  val invPreExistingPreserved =
    preReg.subseteq(reg)

  val invReturnCodePreserved =
    phase == "IDLE" implies lastRet == expectedRet

  val invSafety =
    invIdleRegistryMatch and invPreExistingPreserved and invReturnCodePreserved

  val noWitnessPartialCommitEexist =
    not(phase == "IDLE" and seenPartialEexist)

  val noWitnessShashPartialEexist =
    not(phase == "IDLE" and family == "shash" and seenPartialEexist)

  val noWitnessAkcipherPartialEexist =
    not(phase == "IDLE" and family == "akcipher" and seenPartialEexist)

  val noWitnessKppPartialEexist =
    not(phase == "IDLE" and family == "kpp" and seenPartialEexist)
}

module vsf_linux_crypto {
  import vsf_linux_crypto_core(MODE = "clean").*
}

module vsf_linux_crypto_mut_skip_first_rollback {
  import vsf_linux_crypto_core(MODE = "skip_first_rollback").*
}

module vsf_linux_crypto_mut_unregister_colliding {
  import vsf_linux_crypto_core(MODE = "unregister_colliding").*
}

module vsf_linux_crypto_mut_clobber_ret {
  import vsf_linux_crypto_core(MODE = "clobber_ret").*
}
