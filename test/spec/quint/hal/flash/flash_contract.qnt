// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["flash_opt_disable_reject", "flash_opt_disable_noop_leak", "flash_opt_allow_sync_cb", "flash_opt_sync_err_also_irq", "flash_opt_reenter_overwrite", "flash_opt_multi_irq_footgun", "flash_opt_busy_hardcoded_zero", "flash_opt_unaligned_write_cap", "flash_impl_template_inc", "flash_opt_no_epoch_guard", "flash_mut6_direct_reinit_leaks_irq"], "entries": [{"id": "hal_flash_contract", "main": "flash_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_live", "main": "flash_contract", "expect": "pass", "temporal": ["propFlashOpTerminates", "propCallbackExits"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_ind", "main": "flash_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_mut1_enable_uninit", "main": "flash_mut1_enable_uninit", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_mut2_write_without_erase", "main": "flash_mut2_write_without_erase", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_mut3_leak_buf", "main": "flash_mut3_leak_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_mut4_busy_false", "main": "flash_mut4_busy_false", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_mut5_unmasked_cb", "main": "flash_mut5_unmasked_cb", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 5"}]}
// Contract note: default stub VSF_HAL_ASSERT(0) in *_template.inc is intentional in Debug builds; NDEBUG returns VSF_ERR_NOT_SUPPORT.
module flash_abstract_types {
  pure val FLASH_MAX_SIZE = 4
  pure val FLASH_ERASE_SEC = 2
  pure val FLASH_WRITE_SEC = 2
  pure val NUM_SECTORS = 2

  type AbsFlashState = {
    enabled: bool,
    opActive: bool,
    opType: str,
    sec0: str,
    sec1: str,
  }

  pure def absFlashValid(s: AbsFlashState): bool = all {
    s.opType.in(Set("none", "erase", "write", "read")),
    s.sec0.in(Set("erased", "written", "corrupt")),
    s.sec1.in(Set("erased", "written", "corrupt")),
    s.opActive implies (s.enabled and s.opType != "none"),
    not(s.enabled) implies not(s.opActive),
  }

  pure def absFlashStepValid(p: AbsFlashState, q: AbsFlashState): bool = any {
    p == q,
    all {
      not(p.enabled), q.enabled,
      not(p.opActive), not(q.opActive),
      q.opType == p.opType,
      q.sec0 == p.sec0, q.sec1 == p.sec1,
    },
    all {
      p.enabled, not(q.enabled),
      not(q.opActive),
      q.sec0.in(Set("erased", "written", "corrupt")),
      q.sec1.in(Set("erased", "written", "corrupt")),
    },
    all {
      not(p.enabled), not(q.enabled),
      not(p.opActive), not(q.opActive),
      q.opType == "none",
      q.sec0 == p.sec0, q.sec1 == p.sec1,
    },
    all {
      p.enabled, q.enabled, not(p.opActive), q.opActive,
      q.opType.in(Set("erase", "write", "read")),
      q.sec0 == p.sec0, q.sec1 == p.sec1,
    },
    all {
      p.enabled, q.enabled, p.opActive,
      q.opType == p.opType,
      q.sec0.in(Set("erased", "written", "corrupt")),
      q.sec1.in(Set("erased", "written", "corrupt")),
    },
  }
}

module flash_contract_core {
  import flash_abstract_types.*

  const P_CAP_UNALIGNED_WRITE: bool
  const P_CAP_UNALIGNED_READ: bool
  const P_DISABLE_INFLIGHT: str       // "abort" | "reject" | "noop_leak"
  const P_ALLOW_SYNC_CB: bool
  const P_SYNC_ERR_NO_IRQ: bool
  const P_REENTER_REJECT: bool
  const P_MULTI_NEED_IRQ: bool        // true: contract allows polling or hw-driven; false: AT32 footgun (IRQ-driven continuation stalls if IRQ disabled)
  const P_BUSY_HONEST: bool
  const P_REQUIRE_ERASE_BEFORE_WRITE: bool
  const P_STRICT_PRECOND: bool        // false models flash_template.inc missing checks
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var life: str
  var inited: bool
  var sec0: str
  var sec1: str

  var opState: str       // "idle" | "active" | "done_cpl" | "done_err" | "aborted"
  var opType: str        // "none" | "erase" | "write" | "read"
  var opCurSec: int      // 0..2
  var opEndSec: int      // 0..2
  var opMulti: bool
  var bufOwned: bool
  var inCallback: bool

  var irqErase: bool
  var irqWrite: bool
  var irqRead: bool
  var irqErr: bool
  var lastEv: str        // "none" | "erase_cpl" | "write_cpl" | "read_cpl" | "erase_err" | "write_err" | "read_err"

  var reqEpoch: int
  var stalePending: bool
  var staleEpoch: int

  var lastReject: bool
  var lastCbResubmit: bool
  var syncCbHappened: bool
  var paramViolation: bool
  var bufViolation: bool
  var irqViolation: bool
  var busyViolation: bool
  var eraseOrderViolation: bool
  var disableLeakViolation: bool
  var staleViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, os: str, ot: str, s0: str, s1: str): AbsFlashState = {
    enabled: (l == "enabled"),
    opActive: (os == "active"),
    opType: ot,
    sec0: s0,
    sec1: s1,
  }

  def absView: AbsFlashState = mkAbs(life, opState, opType, sec0, sec1)

  def statusIsBusy: bool =
    if (P_BUSY_HONEST and MUT_ID != 4) (opState == "active") else false

  pure def cplMaskEnabled(ot: str, ie: bool, iw: bool, ir: bool): bool =
    if (ot == "erase") ie
    else if (ot == "write") iw
    else if (ot == "read") ir
    else false

  pure def cplEvOf(ot: str): str =
    if (ot == "erase") "erase_cpl"
    else if (ot == "write") "write_cpl"
    else "read_cpl"

  pure def errEvOf(ot: str): str =
    if (ot == "erase") "erase_err"
    else if (ot == "write") "write_err"
    else "read_err"

  pure def validErasePrecond(isOne: bool, off: int, sz: int): bool = all {
    FLASH_ERASE_SEC > 0,
    off >= 0,
    off % FLASH_ERASE_SEC == 0,
    if (isOne) (off + FLASH_ERASE_SEC <= FLASH_MAX_SIZE)
    else (sz > 0 and sz % FLASH_ERASE_SEC == 0 and off + sz <= FLASH_MAX_SIZE),
  }

  pure def validWritePrecond(isOne: bool, off: int, sz: int, bufOk: bool): bool = all {
    FLASH_WRITE_SEC > 0,
    bufOk,
    off >= 0,
    sz > 0,
    off + sz <= FLASH_MAX_SIZE,
    if (isOne) (
      sz <= FLASH_WRITE_SEC and
      (if (P_CAP_UNALIGNED_WRITE) ((off % FLASH_WRITE_SEC) + sz <= FLASH_WRITE_SEC)
       else (off % FLASH_WRITE_SEC == 0 and sz == FLASH_WRITE_SEC))
    ) else (
      P_CAP_UNALIGNED_WRITE or (off % FLASH_WRITE_SEC == 0 and sz % FLASH_WRITE_SEC == 0)
    ),
  }

  pure def validReadPrecond(isOne: bool, off: int, sz: int, bufOk: bool): bool = all {
    FLASH_WRITE_SEC > 0,
    bufOk,
    off >= 0,
    sz > 0,
    off + sz <= FLASH_MAX_SIZE,
    if (isOne) (
      sz <= FLASH_WRITE_SEC and
      (if (P_CAP_UNALIGNED_READ) ((off % FLASH_WRITE_SEC) + sz <= FLASH_WRITE_SEC)
       else (off % FLASH_WRITE_SEC == 0 and sz == FLASH_WRITE_SEC))
    ) else (
      P_CAP_UNALIGNED_READ or (off % FLASH_WRITE_SEC == 0 and sz % FLASH_WRITE_SEC == 0)
    ),
  }

  pure def templateIncEraseOneAccept(off: int): bool =
    (off % FLASH_ERASE_SEC == 0)

  pure def templateIncWriteOneAccept(off: int, sz: int): bool = all {
    sz <= FLASH_WRITE_SEC,
    P_CAP_UNALIGNED_WRITE or (off % FLASH_WRITE_SEC == 0),
  }

  pure def templateIncReadOneAccept(off: int, sz: int): bool = all {
    sz <= FLASH_WRITE_SEC,
    P_CAP_UNALIGNED_READ or (off % FLASH_WRITE_SEC == 0),
  }

  pure def rangeStartSec(off: int): int =
    if (off < FLASH_ERASE_SEC) 0 else 1

  pure def rangeEndSec(off: int, sz: int): int =
    if (off + sz <= FLASH_ERASE_SEC) 1 else 2

  pure def rangeErased(startS: int, endS: int, s0: str, s1: str): bool = all {
    (startS == 0 implies s0 == "erased"),
    (endS == 2 implies s1 == "erased"),
  }

  action init = all {
    life' = "uninit",
    inited' = false,
    sec0' = "written",
    sec1' = "written",
    opState' = "idle",
    opType' = "none",
    opCurSec' = 0,
    opEndSec' = 0,
    opMulti' = false,
    bufOwned' = false,
    inCallback' = false,
    irqErase' = false,
    irqWrite' = false,
    irqRead' = false,
    irqErr' = false,
    lastEv' = "none",
    reqEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbResubmit' = false,
    syncCbHappened' = false,
    paramViolation' = false,
    bufViolation' = false,
    irqViolation' = false,
    busyViolation' = false,
    eraseOrderViolation' = false,
    disableLeakViolation' = false,
    staleViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    val nextAbs = mkAbs("inited", "idle", "none", sec0, sec1)
    all {
      life.in(Set("uninit", "inited")),
      not(inCallback),
      life' = "inited",
      inited' = true,
      sec0' = sec0, sec1' = sec1,
      opState' = "idle", opType' = "none", opCurSec' = 0, opEndSec' = 0, opMulti' = false,
      bufOwned' = false, inCallback' = false,
      irqErase' = if (MUT_ID == 6 and life == "inited") irqErase else false,
      irqWrite' = false, irqRead' = false, irqErr' = false,
      lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
      bufViolation' = bufViolation,
      irqViolation' = (irqViolation or (MUT_ID == 6 and life == "inited" and irqErase)),
      busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", "idle", "none", sec0, sec1)
    all {
      life == "inited",
      not(inCallback),
      life' = "uninit",
      inited' = false,
      sec0' = sec0, sec1' = sec1,
      opState' = "idle", opType' = "none", opCurSec' = 0, opEndSec' = 0, opMulti' = false,
      bufOwned' = false, inCallback' = false,
      irqErase' = false, irqWrite' = false, irqRead' = false, irqErr' = false,
      lastEv' = "none",
      reqEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
      bufViolation' = bufViolation, irqViolation' = irqViolation,
      busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet done = oneOf(Set(false, true))
    val allowUninit = (MUT_ID == 1)
    val nextLife = if (done) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, opState, opType, sec0, sec1)
    all {
      if (allowUninit) life.in(Set("uninit", "inited", "enabling"))
      else life.in(Set("inited", "enabling")),
      not(inCallback),
      life' = nextLife,
      inited' = inited,
      sec0' = sec0, sec1' = sec1,
      opState' = opState, opType' = opType, opCurSec' = opCurSec, opEndSec' = opEndSec, opMulti' = opMulti,
      bufOwned' = bufOwned, inCallback' = false,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = lastEv,
      reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
      bufViolation' = bufViolation, irqViolation' = irqViolation,
      busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet done = oneOf(Set(false, true))
    val active = (opState == "active")
    val rejected = active and (P_DISABLE_INFLIGHT == "reject")
    val leakNoop = active and (P_DISABLE_INFLIGHT == "noop_leak")
    val abortNow = active and (P_DISABLE_INFLIGHT == "abort") and done
    val nextLife = if (rejected) life else if (done) "inited" else "disabling"
    val nextOpState = if (abortNow) "aborted" else if (leakNoop and done) "active" else opState
    val nextBufOwned = if (abortNow) false else bufOwned
    val s0Corrupt = abortNow and (opType == "erase" or opType == "write") and opCurSec == 0
    val s1Corrupt = abortNow and (opType == "erase" or opType == "write") and opEndSec == 2 and opCurSec <= 1
    val nextS0 = if (s0Corrupt) "corrupt" else sec0
    val nextS1 = if (s1Corrupt) "corrupt" else sec1
    val leaveStale = abortNow and not(P_EPOCH_GUARD)
    val nextAbs = mkAbs(nextLife, nextOpState, opType, nextS0, nextS1)
    all {
      life.in(Set("enabled", "disabling")),
      not(inCallback),
      not(active and not(done) and P_DISABLE_INFLIGHT == "abort"),
      life' = nextLife,
      inited' = inited,
      sec0' = nextS0, sec1' = nextS1,
      opState' = nextOpState,
      opType' = opType,
      opCurSec' = if (abortNow) opEndSec else opCurSec,
      opEndSec' = opEndSec,
      opMulti' = opMulti,
      bufOwned' = nextBufOwned,
      inCallback' = false,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = lastEv,
      reqEpoch' = reqEpoch,
      stalePending' = if (leaveStale) true else if (done and not(leakNoop)) false else stalePending,
      staleEpoch' = if (leaveStale) reqEpoch else if (done and not(leakNoop)) 0 else staleEpoch,
      lastReject' = rejected,
      lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      paramViolation' = paramViolation,
      bufViolation' = (bufViolation or (leakNoop and done and bufOwned)),
      irqViolation' = irqViolation,
      busyViolation' = busyViolation,
      eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = (disableLeakViolation or (leakNoop and done)),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actIrqConfig = {
    nondet bit = oneOf(Set(0, 1, 2, 3))
    all {
      life.in(Set("inited", "enabled")),
      life' = life, inited' = inited, sec0' = sec0, sec1' = sec1,
      opState' = opState, opType' = opType, opCurSec' = opCurSec, opEndSec' = opEndSec, opMulti' = opMulti,
      bufOwned' = bufOwned, inCallback' = inCallback,
      irqErase' = if (bit == 0) not(irqErase) else irqErase,
      irqWrite' = if (bit == 1) not(irqWrite) else irqWrite,
      irqRead' = if (bit == 2) not(irqRead) else irqRead,
      irqErr' = if (bit == 3) not(irqErr) else irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
      bufViolation' = bufViolation, irqViolation' = irqViolation,
      busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actIrqClear = all {
    life.in(Set("inited", "enabled")),
    life' = life, inited' = inited, sec0' = sec0, sec1' = sec1,
    opState' = opState, opType' = opType, opCurSec' = opCurSec, opEndSec' = opEndSec, opMulti' = opMulti,
    bufOwned' = bufOwned, inCallback' = inCallback,
    irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
    lastEv' = if (inCallback) lastEv else "none", reqEpoch' = reqEpoch,
    stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbResubmit' = false,
    syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
    bufViolation' = bufViolation, irqViolation' = irqViolation,
    busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
    disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actSubmitErase = {
    // 6 representative equivalence-class cases covering one/multi/all + aligned/unaligned/zero/OOB
    nondet c = oneOf(Set(0, 1, 2, 3, 4, 5))
    val kind = if (c == 0 or c == 1 or c == 4 or c == 5) "one" else if (c == 2) "multi" else "all"
    val effOff = if (c == 0 or c == 2 or c == 3) 0 else if (c == 1) 2 else if (c == 4) 1 else 4
    val effSz = if (c == 3 or c == 2) FLASH_MAX_SIZE else FLASH_ERASE_SEC
    val strictOk =
      if (kind == "all") (FLASH_ERASE_SEC > 0 and FLASH_MAX_SIZE >= FLASH_ERASE_SEC and FLASH_MAX_SIZE % FLASH_ERASE_SEC == 0)
      else validErasePrecond(kind == "one", effOff, effSz)
    val implAcceptsParam =
      if (P_STRICT_PRECOND) strictOk
      else if (kind == "one") templateIncEraseOneAccept(effOff)
      else strictOk
    val busy = (opState == "active")
    val accept = implAcceptsParam and (not(busy) or not(P_REENTER_REJECT))
    val badParam = accept and not(strictOk)
    val badReenter = accept and busy
    val badSyncErrIrq = not(accept) and not(P_SYNC_ERR_NO_IRQ) and irqErr
    val sStart = if (strictOk) rangeStartSec(effOff) else 0
    val sEnd = if (strictOk) rangeEndSec(effOff, effSz) else 1
    val isMulti = (sEnd - sStart > 1)
    val syncComplete = accept and P_ALLOW_SYNC_CB
    val nextS0 = if (syncComplete and sStart == 0) "erased" else sec0
    val nextS1 = if (syncComplete and sEnd == 2) "erased" else sec1
    val nextOpState = if (not(accept)) opState else if (syncComplete) "done_cpl" else "active"
    val nextOpType = if (not(accept)) opType else "erase"
    val nextEpVal = if (accept) nextEp(reqEpoch) else reqEpoch
    val nextAbs = mkAbs(life, nextOpState, nextOpType, nextS0, nextS1)
    all {
      life == "enabled",
      life' = life, inited' = inited,
      sec0' = nextS0, sec1' = nextS1,
      opState' = nextOpState,
      opType' = nextOpType,
      opCurSec' = if (accept) (if (syncComplete) sEnd else sStart) else opCurSec,
      opEndSec' = if (accept) sEnd else opEndSec,
      opMulti' = if (accept) isMulti else opMulti,
      bufOwned' = if (accept) false else bufOwned,
      inCallback' = false,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = if (syncComplete and irqErase) "erase_cpl"
                else if (badSyncErrIrq) "erase_err"
                else if (accept) "none" else lastEv,
      reqEpoch' = nextEpVal,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(accept),
      lastCbResubmit' = (accept and inCallback),
      syncCbHappened' = (syncCbHappened or (syncComplete and irqErase)),
      paramViolation' = (paramViolation or badParam),
      bufViolation' = (bufViolation or badReenter),
      irqViolation' = (irqViolation or badSyncErrIrq),
      busyViolation' = (busyViolation or (accept and not(syncComplete) and not(P_BUSY_HONEST))),
      eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actSubmitWrite = {
    // 8 representative equivalence-class cases: sec0, sec1, multi, unaligned-sub, cross-sec, zero-sz, null-buf, OOB
    nondet c = oneOf(Set(0, 1, 2, 3, 4, 5, 6, 7))
    val isOne = (c != 2)
    val off = if (c == 0 or c == 2 or c == 5 or c == 6) 0 else if (c == 1) 2 else if (c == 3 or c == 4) 1 else 4
    val sz = if (c == 2) 4 else if (c == 3) 1 else if (c == 5) 0 else 2
    val bufOk = (c != 6)
    val strictOk = validWritePrecond(isOne, off, sz, bufOk)
    val implAcceptsParam =
      if (P_STRICT_PRECOND) strictOk
      else if (isOne) templateIncWriteOneAccept(off, sz)
      else strictOk
    val sStart = if (strictOk) rangeStartSec(off) else 0
    val sEnd = if (strictOk) rangeEndSec(off, sz) else 1
    val erasedOk = rangeErased(sStart, sEnd, sec0, sec1)
    val eraseCheckOk = if (MUT_ID == 2) true else (not(P_REQUIRE_ERASE_BEFORE_WRITE) or erasedOk)
    val busy = (opState == "active")
    val accept = implAcceptsParam and eraseCheckOk and (not(busy) or not(P_REENTER_REJECT))
    val badParam = accept and not(strictOk)
    val badEraseOrder = accept and P_REQUIRE_ERASE_BEFORE_WRITE and not(erasedOk)
    val badReenter = accept and busy
    val badSyncErrIrq = not(accept) and not(P_SYNC_ERR_NO_IRQ) and irqErr
    val isMulti = (sEnd - sStart > 1)
    val syncComplete = accept and P_ALLOW_SYNC_CB
    val nextS0 = if (syncComplete and sStart == 0) (if (sec0 == "erased") "written" else "corrupt") else sec0
    val nextS1 = if (syncComplete and sEnd == 2) (if (sec1 == "erased") "written" else "corrupt") else sec1
    val nextOpState = if (not(accept)) opState else if (syncComplete) "done_cpl" else "active"
    val nextOpType = if (not(accept)) opType else "write"
    val nextEpVal = if (accept) nextEp(reqEpoch) else reqEpoch
    val nextAbs = mkAbs(life, nextOpState, nextOpType, nextS0, nextS1)
    all {
      life == "enabled",
      life' = life, inited' = inited,
      sec0' = nextS0, sec1' = nextS1,
      opState' = nextOpState,
      opType' = nextOpType,
      opCurSec' = if (accept) (if (syncComplete) sEnd else sStart) else opCurSec,
      opEndSec' = if (accept) sEnd else opEndSec,
      opMulti' = if (accept) isMulti else opMulti,
      bufOwned' = if (not(accept)) bufOwned else (not(syncComplete)),
      inCallback' = false,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = if (syncComplete and irqWrite) "write_cpl"
                else if (badSyncErrIrq) "write_err"
                else if (accept) "none" else lastEv,
      reqEpoch' = nextEpVal,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(accept),
      lastCbResubmit' = (accept and inCallback),
      syncCbHappened' = (syncCbHappened or (syncComplete and irqWrite)),
      paramViolation' = (paramViolation or badParam),
      bufViolation' = (bufViolation or badReenter),
      irqViolation' = (irqViolation or badSyncErrIrq),
      busyViolation' = (busyViolation or (accept and not(syncComplete) and not(P_BUSY_HONEST))),
      eraseOrderViolation' = (eraseOrderViolation or badEraseOrder),
      disableLeakViolation' = disableLeakViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actSubmitRead = {
    // 8 representative equivalence-class cases: sec0, sec1, multi, unaligned-sub, cross-sec, zero-sz, null-buf, OOB
    nondet c = oneOf(Set(0, 1, 2, 3, 4, 5, 6, 7))
    val isOne = (c != 2)
    val off = if (c == 0 or c == 2 or c == 5 or c == 6) 0 else if (c == 1) 2 else if (c == 3 or c == 4) 1 else 4
    val sz = if (c == 2) 4 else if (c == 3) 1 else if (c == 5) 0 else 2
    val bufOk = (c != 6)
    val strictOk = validReadPrecond(isOne, off, sz, bufOk)
    val implAcceptsParam =
      if (P_STRICT_PRECOND) strictOk
      else if (isOne) templateIncReadOneAccept(off, sz)
      else strictOk
    val sStart = if (strictOk) rangeStartSec(off) else 0
    val sEnd = if (strictOk) rangeEndSec(off, sz) else 1
    val busy = (opState == "active")
    val accept = implAcceptsParam and (not(busy) or not(P_REENTER_REJECT))
    val badParam = accept and not(strictOk)
    val badReenter = accept and busy
    val badSyncErrIrq = not(accept) and not(P_SYNC_ERR_NO_IRQ) and irqErr
    val isMulti = (sEnd - sStart > 1)
    val syncComplete = accept and P_ALLOW_SYNC_CB
    val nextOpState = if (not(accept)) opState else if (syncComplete) "done_cpl" else "active"
    val nextOpType = if (not(accept)) opType else "read"
    val nextEpVal = if (accept) nextEp(reqEpoch) else reqEpoch
    val nextAbs = mkAbs(life, nextOpState, nextOpType, sec0, sec1)
    all {
      life == "enabled",
      life' = life, inited' = inited,
      sec0' = sec0, sec1' = sec1,
      opState' = nextOpState,
      opType' = nextOpType,
      opCurSec' = if (accept) (if (syncComplete) sEnd else sStart) else opCurSec,
      opEndSec' = if (accept) sEnd else opEndSec,
      opMulti' = if (accept) isMulti else opMulti,
      bufOwned' = if (not(accept)) bufOwned else (not(syncComplete)),
      inCallback' = false,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = if (syncComplete and irqRead) "read_cpl"
                else if (badSyncErrIrq) "read_err"
                else if (accept) "none" else lastEv,
      reqEpoch' = nextEpVal,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(accept),
      lastCbResubmit' = (accept and inCallback),
      syncCbHappened' = (syncCbHappened or (syncComplete and irqRead)),
      paramViolation' = (paramViolation or badParam),
      bufViolation' = (bufViolation or badReenter),
      irqViolation' = (irqViolation or badSyncErrIrq),
      busyViolation' = (busyViolation or (accept and not(syncComplete) and not(P_BUSY_HONEST))),
      eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actOpStepOk = {
    val nextCur = opCurSec + 1
    val cplMaskOn = cplMaskEnabled(opType, irqErase, irqWrite, irqRead)
    // F7: when P_MULTI_NEED_IRQ == false, multi-sector continuation depends on user IRQ; if masked, op terminates early after 1st sector!
    val f7Truncate = (not(P_MULTI_NEED_IRQ)) and (nextCur < opEndSec) and not(cplMaskOn)
    val finished = (nextCur >= opEndSec) or f7Truncate
    val nextS0 =
      if (opCurSec == 0) (
        if (opType == "erase") "erased"
        else if (opType == "write") (if (sec0 == "erased") "written" else "corrupt")
        else sec0
      ) else sec0
    val nextS1 =
      if (opCurSec == 1) (
        if (opType == "erase") "erased"
        else if (opType == "write") (if (sec1 == "erased") "written" else "corrupt")
        else sec1
      ) else sec1
    val deliverCb = finished and (cplMaskOn or MUT_ID == 5)
    val unmaskedCb = finished and not(cplMaskOn) and (MUT_ID == 5)
    val nextOpState = if (finished) "done_cpl" else "active"
    val nextBufOwned = if (finished) (if (MUT_ID == 3) bufOwned else false) else bufOwned
    val nextAbs = mkAbs(life, nextOpState, opType, nextS0, nextS1)
    all {
      life == "enabled",
      opState == "active",
      opCurSec < opEndSec,
      not(inCallback),
      life' = life, inited' = inited,
      sec0' = nextS0, sec1' = nextS1,
      opState' = nextOpState,
      opType' = opType,
      opCurSec' = nextCur,
      opEndSec' = opEndSec,
      opMulti' = opMulti,
      bufOwned' = nextBufOwned,
      inCallback' = deliverCb,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = if (deliverCb) cplEvOf(opType) else lastEv,
      reqEpoch' = reqEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      paramViolation' = paramViolation,
      bufViolation' = bufViolation,
      irqViolation' = (irqViolation or unmaskedCb or f7Truncate),
      busyViolation' = busyViolation,
      eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actOpStepErr = {
    val nextS0 = if ((opType == "erase" or opType == "write") and opCurSec == 0) "corrupt" else sec0
    val nextS1 = if ((opType == "erase" or opType == "write") and opCurSec == 1) "corrupt" else sec1
    val deliverCb = irqErr
    val nextAbs = mkAbs(life, "done_err", opType, nextS0, nextS1)
    all {
      life == "enabled",
      opState == "active",
      opCurSec < opEndSec,
      not(inCallback),
      life' = life, inited' = inited,
      sec0' = nextS0, sec1' = nextS1,
      opState' = "done_err",
      opType' = opType,
      opCurSec' = opCurSec,
      opEndSec' = opEndSec,
      opMulti' = opMulti,
      bufOwned' = false,
      inCallback' = deliverCb,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = if (deliverCb) errEvOf(opType) else lastEv,
      reqEpoch' = reqEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened,
      paramViolation' = paramViolation,
      bufViolation' = bufViolation,
      irqViolation' = irqViolation,
      busyViolation' = busyViolation,
      eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action actCallbackExit = all {
    inCallback,
    life' = life, inited' = inited, sec0' = sec0, sec1' = sec1,
    opState' = opState, opType' = opType, opCurSec' = opCurSec, opEndSec' = opEndSec, opMulti' = opMulti,
    bufOwned' = bufOwned, inCallback' = false,
    irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
    lastEv' = lastEv, reqEpoch' = reqEpoch,
    stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbResubmit' = false,
    syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
    bufViolation' = bufViolation, irqViolation' = irqViolation,
    busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
    disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actLateEvent = {
    val wrongTerm = (not(P_EPOCH_GUARD)) and (opState == "active") and (staleEpoch != reqEpoch)
    val nextOpState = if (wrongTerm) "done_cpl" else opState
    val nextBufOwned = if (wrongTerm) false else bufOwned
    val nextAbs = mkAbs(life, nextOpState, opType, sec0, sec1)
    all {
      stalePending,
      life == "enabled",
      not(inCallback),
      life' = life, inited' = inited, sec0' = sec0, sec1' = sec1,
      opState' = nextOpState,
      opType' = opType, opCurSec' = opCurSec, opEndSec' = opEndSec, opMulti' = opMulti,
      bufOwned' = nextBufOwned, inCallback' = false,
      irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
      lastEv' = lastEv, reqEpoch' = reqEpoch,
      stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
      bufViolation' = bufViolation, irqViolation' = irqViolation,
      busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
      disableLeakViolation' = disableLeakViolation,
      staleViolation' = (staleViolation or wrongTerm),
      stepRefines' = (stepRefines and absFlashStepValid(absView, nextAbs)),
    }
  }

  action step = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actIrqConfig,
    actIrqClear,
    actSubmitErase,
    actSubmitWrite,
    actSubmitRead,
    actOpStepOk,
    actOpStepErr,
    actCallbackExit,
    actLateEvent,
  }

  // ===== Invariants =====

  invariant invTypeOk = all {
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling")),
    inited.in(Set(false, true)),
    sec0.in(Set("erased", "written", "corrupt")),
    sec1.in(Set("erased", "written", "corrupt")),
    opState.in(Set("idle", "active", "done_cpl", "done_err", "aborted")),
    opType.in(Set("none", "erase", "write", "read")),
    opCurSec.in(0.to(NUM_SECTORS)),
    opEndSec.in(0.to(NUM_SECTORS)),
    opMulti.in(Set(false, true)),
    bufOwned.in(Set(false, true)),
    inCallback.in(Set(false, true)),
    irqErase.in(Set(false, true)),
    irqWrite.in(Set(false, true)),
    irqRead.in(Set(false, true)),
    irqErr.in(Set(false, true)),
    lastEv.in(Set("none", "erase_cpl", "write_cpl", "read_cpl", "erase_err", "write_err", "read_err")),
    reqEpoch.in(0.to(2)),
    stalePending.in(Set(false, true)),
    staleEpoch.in(0.to(2)),
    lastReject.in(Set(false, true)),
    lastCbResubmit.in(Set(false, true)),
    syncCbHappened.in(Set(false, true)),
    paramViolation.in(Set(false, true)),
    bufViolation.in(Set(false, true)),
    irqViolation.in(Set(false, true)),
    busyViolation.in(Set(false, true)),
    eraseOrderViolation.in(Set(false, true)),
    disableLeakViolation.in(Set(false, true)),
    staleViolation.in(Set(false, true)),
    stepRefines.in(Set(false, true)),
    opCurSec <= opEndSec,
  }

  invariant invLifecycle = all {
    inited == (life != "uninit"),
    opState == "active" implies life == "enabled",
    inCallback implies (life == "enabled" and opState.in(Set("done_cpl", "done_err"))),
    not(disableLeakViolation),
  }

  invariant invParamPrecond = not(paramViolation)

  invariant invEraseBeforeWrite = not(eraseOrderViolation)

  invariant invBufferOwnership = all {
    not(bufViolation),
    bufOwned == (opState == "active" and opType.in(Set("write", "read"))),
  }

  invariant invStatusBusy = all {
    not(busyViolation),
    statusIsBusy == (opState == "active"),
  }

  invariant invIrqAndAsync = all {
    not(irqViolation),
    not(syncCbHappened),
    inCallback implies lastEv != "none",
    (opState == "done_cpl" and not(irqViolation)) implies (opCurSec == opEndSec),
  }

  invariant invNoStaleTermination = not(staleViolation)

  invariant invRefinement = all {
    absFlashValid(absView),
    stepRefines,
  }

  invariant invStructural = all {
    life == "uninit" implies (
      opState == "idle" and opType == "none" and opCurSec == 0 and opEndSec == 0 and
      not(opMulti) and not(bufOwned) and not(inCallback) and
      not(irqErase) and not(irqWrite) and not(irqRead) and not(irqErr) and
      lastEv == "none" and reqEpoch == 0 and not(stalePending) and staleEpoch == 0 and
      not(lastReject) and not(lastCbResubmit)
    ),
    (opState == "idle") iff (opType == "none"),
    opState == "idle" implies (opCurSec == 0 and opEndSec == 0 and not(opMulti) and reqEpoch == 0),
    opState != "idle" implies (opEndSec >= 1 and reqEpoch.in(Set(1, 2))),
    opState == "active" implies (opCurSec < opEndSec),
    opState == "aborted" implies (opCurSec == opEndSec),
    opState == "done_err" implies (opCurSec < opEndSec),
    opMulti implies (opEndSec == 2),
    not(stalePending) implies staleEpoch == 0,
    stalePending implies (staleEpoch.in(Set(1, 2)) and not(P_EPOCH_GUARD)),
  }

  invariant invContract = all {
    invTypeOk,
    invLifecycle,
    invParamPrecond,
    invEraseBeforeWrite,
    invBufferOwnership,
    invStatusBusy,
    invIrqAndAsync,
    invNoStaleTermination,
    invRefinement,
  }

  invariant invInductive = all {
    invContract,
    invStructural,
  }

  // ===== Reachability Witnesses (negated invariants) =====
  invariant noWitEraseCpl = not(opState == "done_cpl" and opType == "erase" and sec0 == "erased" and sec1 == "erased")
  invariant noWitWriteCpl = not(opState == "done_cpl" and opType == "write" and sec0 == "written")
  invariant noWitReadCpl = not(opState == "done_cpl" and opType == "read")
  invariant noWitErr = not(opState == "done_err")
  invariant noWitAbort = not(opState == "aborted")
  invariant noWitBusyReject = not(lastReject and opState == "active")
  invariant noWitCbResubmit = not(lastCbResubmit)

  // ===== Liveness =====
  temporal propFlashOpTerminates =
    weakFair(actOpStepOk, (opState, opCurSec))
    implies always(
      (opState == "active") implies eventually(opState != "active")
    )

  temporal propCallbackExits =
    weakFair(actCallbackExit, (inCallback))
    implies always(inCallback implies eventually(not(inCallback)))
}

// ===== Baseline Contract (Recommended, Aligned-Only Write & Unaligned Read) =====
module flash_contract {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false,
    P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort",
    P_ALLOW_SYNC_CB = false,
    P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true,
    P_MULTI_NEED_IRQ = true,
    P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true,
    P_STRICT_PRECOND = true,
    P_EPOCH_GUARD = true,
    MUT_ID = 0
  ).*
}

// ===== Parameter Exploration Modules (Undecided Options & Implementation Flaws) =====

// F1: disable rejects while busy (self-consistent alternative to abort)
module flash_opt_disable_reject {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "reject", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// F1: disable is noop while background op keeps running (AT32 flaw -> fails invLifecycle)
module flash_opt_disable_noop_leak {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "noop_leak", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// F2: allow synchronous inline callback before API returns (AIC8800 / AT32 read -> fails invIrqAndAsync)
module flash_opt_allow_sync_cb {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = true, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// F3: synchronous error return ALSO fires error IRQ (fails invIrqAndAsync)
module flash_opt_sync_err_also_irq {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = false,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// F4: reentrant request overwrites in-flight op (fails invBufferOwnership)
module flash_opt_reenter_overwrite {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = false, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// F7: multi-sector continuation depends on user IRQ being enabled (AT32 footgun -> fails invIrqAndAsync)
module flash_opt_multi_irq_footgun {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = false, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// F8: status.is_busy hardcoded false (AT32/AIC8800 flaw -> fails invStatusBusy)
module flash_opt_busy_hardcoded_zero {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = false,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// Capability variant: unaligned write allowed (self-consistent)
module flash_opt_unaligned_write_cap {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = true, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// Source flaw: flash_template.inc:167-225 missing bounds/size/null checks (fails invParamPrecond)
module flash_impl_template_inc {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// No epoch guard: stale IRQ after abort terminates newer op (fails invNoStaleTermination)
module flash_opt_no_epoch_guard {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

// ===== Mutation Probes (>= 2 required, 5 provided) =====

// MUT 1: enable allowed from uninit -> caught by invLifecycle
module flash_mut1_enable_uninit {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

// MUT 2: write allowed without prior erase -> caught by invEraseBeforeWrite
module flash_mut2_write_without_erase {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

// MUT 3: buffer ownership leaked on completion -> caught by invBufferOwnership
module flash_mut3_leak_buf {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

// MUT 4: status.is_busy always returns false -> caught by invStatusBusy
module flash_mut4_busy_false {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

// MUT 5: completion callback fired even when IRQ mask disabled -> caught by invIrqAndAsync
module flash_mut5_unmasked_cb {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}

// MUT 6: direct re-init without fini leaks enabled irqErase -> caught by invIrqAndAsync
module flash_mut6_direct_reinit_leaks_irq {
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false, P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort", P_ALLOW_SYNC_CB = false, P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true, P_MULTI_NEED_IRQ = true, P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true, P_STRICT_PRECOND = true, P_EPOCH_GUARD = true, MUT_ID = 6
  ).*
}
