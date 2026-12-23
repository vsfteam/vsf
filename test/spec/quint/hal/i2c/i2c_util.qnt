// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_i2c_util_fixed", "main": "i2c_util_fixed", "expect": "pass", "invariants": ["invAllSafe"], "temporal": "propTransferCompletes", "source": "source/hal/utilities/i2c_util/vsf_i2c_util.c"}, {"id": "hal_i2c_util_mut_nack_keep_regaddr", "main": "i2c_util_mut_nack_keep_regaddr", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/utilities/i2c_util/vsf_i2c_util.c"}, {"id": "hal_i2c_util_mut_regaddr_fail_wedged", "main": "i2c_util_mut_regaddr_fail_wedged", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/utilities/i2c_util/vsf_i2c_util.c"}, {"id": "hal_i2c_util_mut_data_fail_wedged", "main": "i2c_util_mut_data_fail_wedged", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/utilities/i2c_util/vsf_i2c_util.c"}]}
// Quint model for source/hal/utilities/i2c_util/vsf_i2c_util.c
// Verifies regacc state transitions across NACK/abort, regaddr-phase errors,
// data-phase errors, stale completion immunity, and transfer recovery.

module i2c_util_core {
  const MUT_NACK_KEEP_REGADDR: bool
  const MUT_REGADDR_FAIL_WEDGED: bool
  const MUT_DATA_FAIL_WEDGED: bool

  // phase: "idle" | "regaddr" | "data"
  var phase: str
  var isBusy: bool
  var isRegAddr: bool
  var isRead: bool
  var regAddrLen: int    // 1 | 2
  var hwBusy: bool
  var staleEventPending: bool
  var errState: bool

  // Safety violation latches
  var wedgedAfterErrBug: bool
  var staleDataReqBug: bool
  var regaddrInvariantBug: bool

  action init = all {
    phase' = "idle",
    isBusy' = false,
    isRegAddr' = false,
    isRead' = false,
    regAddrLen' = 1,
    hwBusy' = false,
    staleEventPending' = false,
    errState' = false,
    wedgedAfterErrBug' = false,
    staleDataReqBug' = false,
    regaddrInvariantBug' = false,
  }

  // vsf_i2c_regacc(regacc, reg, is_read, data, datalen)
  action actRegaccStart = {
    nondet reqRead = oneOf(Set(false, true))
    nondet reqAddrLen = oneOf(Set(1, 2))
    nondet reqFail = oneOf(Set(false, true))

    val nextBusy = if (reqFail and not(MUT_REGADDR_FAIL_WEDGED)) false else true
    val nextRegAddr = if (reqFail and not(MUT_REGADDR_FAIL_WEDGED)) false else true
    val nextPhase = if (reqFail) "idle" else "regaddr"
    val nextHwBusy = not(reqFail)
    val wedgedNow = reqFail and (nextBusy or nextRegAddr)

    all {
      not(isBusy),
      not(hwBusy),
      phase' = nextPhase,
      isBusy' = nextBusy,
      isRegAddr' = nextRegAddr,
      isRead' = reqRead,
      regAddrLen' = reqAddrLen,
      hwBusy' = nextHwBusy,
      staleEventPending' = false,
      errState' = reqFail,
      wedgedAfterErrBug' = (wedgedAfterErrBug or wedgedNow),
      staleDataReqBug' = staleDataReqBug,
      regaddrInvariantBug' = (regaddrInvariantBug or (not(reqFail) and not(nextRegAddr))),
    }
  }

  // vsf_i2c_regacc_irqhandler with TRANSFER_COMPLETE
  action actIrqComplete = {
    val hwWasIdle = not(hwBusy)
    val triggersDataReq = isRegAddr
    nondet dataReqFail = oneOf(Set(false, true))

    if (triggersDataReq) {
      val nextBusy = if (dataReqFail and not(MUT_DATA_FAIL_WEDGED)) false else true
      val nextPhase = if (dataReqFail) "idle" else "data"
      val wedgedNow = dataReqFail and nextBusy
      all {
        (hwBusy or staleEventPending),
        phase' = nextPhase,
        isBusy' = nextBusy,
        isRegAddr' = false,
        isRead' = isRead,
        regAddrLen' = regAddrLen,
        hwBusy' = not(dataReqFail),
        staleEventPending' = false,
        errState' = dataReqFail,
        wedgedAfterErrBug' = (wedgedAfterErrBug or wedgedNow),
        staleDataReqBug' = (staleDataReqBug or hwWasIdle),
        regaddrInvariantBug' = regaddrInvariantBug,
      }
    } else {
      all {
        (hwBusy or staleEventPending),
        phase' = "idle",
        isBusy' = false,
        isRegAddr' = false,
        isRead' = isRead,
        regAddrLen' = regAddrLen,
        hwBusy' = false,
        staleEventPending' = false,
        errState' = false,
        wedgedAfterErrBug' = wedgedAfterErrBug,
        staleDataReqBug' = staleDataReqBug,
        regaddrInvariantBug' = regaddrInvariantBug,
      }
    }
  }

  // vsf_i2c_regacc_irqhandler with NACK / abort
  action actIrqNack = {
    val nextRegAddr = if (MUT_NACK_KEEP_REGADDR) isRegAddr else false
    val wedgedNow = nextRegAddr
    all {
      hwBusy,
      phase' = "idle",
      isBusy' = false,
      isRegAddr' = nextRegAddr,
      isRead' = isRead,
      regAddrLen' = regAddrLen,
      hwBusy' = false,
      // Model a spurious/stale completion event queued right around abort
      staleEventPending' = true,
      errState' = true,
      wedgedAfterErrBug' = (wedgedAfterErrBug or wedgedNow),
      staleDataReqBug' = staleDataReqBug,
      regaddrInvariantBug' = regaddrInvariantBug,
    }
  }

  action step = any {
    actRegaccStart,
    actIrqComplete,
    actIrqNack,
  }

  // Safety invariants
  invariant invIdleCleanAfterErr = not(wedgedAfterErrBug)
  invariant invNoStaleDataRequest = not(staleDataReqBug)
  invariant invRegaddrInvariant = not(regaddrInvariantBug)
  invariant invIdleNoRegAddr = (phase == "idle") implies (not(isRegAddr))
  invariant invAllSafe = all {
    invIdleCleanAfterErr,
    invNoStaleDataRequest,
    invRegaddrInvariant,
    invIdleNoRegAddr,
  }

  // Liveness: active transfer eventually returns to idle phase and !isBusy
  temporal propTransferCompletes =
    weakFair(actIrqComplete, (phase, isBusy, isRegAddr, hwBusy, staleEventPending))
    implies always(isBusy implies eventually(phase == "idle" and not(isBusy)))
}

module i2c_util_fixed {
  import i2c_util_core(
    MUT_NACK_KEEP_REGADDR = false,
    MUT_REGADDR_FAIL_WEDGED = false,
    MUT_DATA_FAIL_WEDGED = false
  ).*
}

module i2c_util_mut_nack_keep_regaddr {
  import i2c_util_core(
    MUT_NACK_KEEP_REGADDR = true,
    MUT_REGADDR_FAIL_WEDGED = false,
    MUT_DATA_FAIL_WEDGED = false
  ).*
}

module i2c_util_mut_regaddr_fail_wedged {
  import i2c_util_core(
    MUT_NACK_KEEP_REGADDR = false,
    MUT_REGADDR_FAIL_WEDGED = true,
    MUT_DATA_FAIL_WEDGED = false
  ).*
}

module i2c_util_mut_data_fail_wedged {
  import i2c_util_core(
    MUT_NACK_KEEP_REGADDR = false,
    MUT_REGADDR_FAIL_WEDGED = false,
    MUT_DATA_FAIL_WEDGED = true
  ).*
}
