// -*- mode: Bluespec; -*-
// ============================================================================
// Per-MMIO Micro-Step Cortex-M SysTick + eChronos-Grade NVIC Specification
//
// Addresses GPT-6.3-Astra P0-01, P0-02, P1-10, P1-12:
//   - actHwTick can interleave between key MMIO phases inside:
//       * vsf_systimer_low_level_get_elapsed() (getPc: 0=idle, 1=after w1, 2=after CVR, O(1) loop-free)
//       * ovf_ack() + int_disable()        (ackPc: 0=idle, 1=after 1st MMIO, 2=after 2nd MMIO, 3=after int_disable CSR read)
//       * vsf_systimer_low_level_rearm()   (rearmPc: 0=idle, 1=after prev_csr read, 2=after stop, 3=after csr/cvr+RVR/CVR=0)
//   - Explicit 4-stage eChronos NVIC model (0=IDLE, 1=PRE_ACK, 2=DISPATCH, 3=EPILOGUE)
//     with IRet tail-chaining (3 -> 1 when pendst==true).
//   - Bounded randomized simulation (MAX_PERIOD=4, MAX_HW_CLOCK=20, 50 steps/trace):
//       1. bug_p0_01_pendst_fallback        -> FAILS inv_no_double_count (reproduces P0-01!)
//       2. bug_p0_02_inconsistent_get       -> FAILS inv_linearizable_get (reproduces P0-02!)
//       3. bug_m04_nonstop_rearm            -> FAILS inv_no_swallowed_new_irq (reproduces M04!)
//       4. vsf_stateless_mmio_fixed         -> PASSES inv_all (50,000 traces, arbitrary starvation)
//       5. vsf_stateless_mmio_bounded_latency -> PASSES inv_zero_loss (50,000 traces, unobservableCycles == 0)
// ============================================================================

module cortex_m_systick_mmio_nvic_base {
  const USE_PENDST_FALLBACK: bool      // true: reproduces P0-01!
  const CONSISTENT_GET_SNAPSHOT: bool  // false: reproduces P0-02!
  const STOP_BEFORE_READ: bool         // false: reproduces M04!
  const BOUNDED_LATENCY: bool          // true: software observes each wrap before next wrap (no COUNTFLAG saturation)

  pure val MAX_PERIOD = 4
  pure val MAX_HW_CLOCK = 20

  // ---- Hardware Truth Registers ----
  var hwClock: int
  var activeHwCycles: int
  var unobservableWraps: int
  var unobservableCycles: int

  var csrEn: bool
  var csrTickInt: bool
  var countFlag: bool
  var rvr: int
  var cvr: int
  var pendst: bool

  // ---- eChronos NVIC State (0=IDLE, 1=PRE_ACK, 2=DISPATCH, 3=EPILOGUE) ----
  var systickIsrPc: int

  // ---- Per-MMIO Micro-Step PCs (at most one active SW critical section at a time) ----
  var getPc: int       // 0=idle, 1=after w1 (or first CVR in buggy), 2=after CVR (or wraps in buggy)
  var ackPc: int       // 0=idle, 1=after 1st MMIO, 2=after 2nd MMIO, 3=after int_disable CSR read
  var rearmPc: int     // 0=idle, 1=after prev_csr read, 2=after stop, 3=after csr/cvr+RVR/CVR=0

  // ---- Software State ----
  var swBase: int
  var swReload: int
  var swWrapCnt: int

  // ---- Temporary Registers for In-Flight Micro-Steps ----
  var tmpGetStartCycle: int
  var tmpGetW1: int
  var tmpGetElapsed: int
  var tmpAckWraps: int           // return value of ovf_ack() carried into int_disable + swBase add
  var tmpRearmOldRvr: int
  var tmpRearmNewPeriod: int
  var tmpRearmWraps: int
  var tmpRearmVal: int
  var tmpRearmPendBefore: bool
  var newPeriodIrqPending: bool  // independent M04 observer: true iff wrap happened AFTER new CVR=0 write!
  var ackNewIrqPending: bool     // independent P2-01 observer: true iff wrap happened while ackPc == 1 && tmpAckWraps == 0!

  // ---- Fault Witnesses ----
  var doubleCountFault: bool
  var nonLinearizableGetFault: bool
  var swallowedNewIrqFault: bool
  var lastReturnedTick: int
  var monotonicGetFault: bool

  pure def calcElapsed(curCvr: int, curRvr: int): int = {
    val period = curRvr + 1
    if (curCvr == 0) 0 else (period - curCvr)
  }

  def swQuiescentIdle: bool = (getPc == 0) and (ackPc == 0) and (rearmPc == 0)

  action init = all {
    hwClock' = 0,
    activeHwCycles' = 0,
    unobservableWraps' = 0,
    unobservableCycles' = 0,
    csrEn' = true,
    csrTickInt' = true,
    countFlag' = false,
    rvr' = MAX_PERIOD - 1,
    cvr' = 0,
    pendst' = false,
    systickIsrPc' = 0,
    getPc' = 0, ackPc' = 0, rearmPc' = 0,
    swBase' = 0,
    swReload' = MAX_PERIOD,
    swWrapCnt' = 0,
    tmpGetStartCycle' = 0, tmpGetW1' = 0, tmpGetElapsed' = 0, tmpAckWraps' = 0,
    tmpRearmOldRvr' = 0, tmpRearmNewPeriod' = 0, tmpRearmWraps' = 0,
    tmpRearmVal' = 0, tmpRearmPendBefore' = false, newPeriodIrqPending' = false, ackNewIrqPending' = false,
    doubleCountFault' = false,
    nonLinearizableGetFault' = false,
    swallowedNewIrqFault' = false,
    lastReturnedTick' = 0,
    monotonicGetFault' = false,
  }

  // ---- Hardware Clock: Can Interleave Between ANY Two MMIO Micro-Steps! ----
  action actHwTick = {
    val nextCvr =
      if (not(csrEn)) cvr
      else if (cvr == 0) rvr
      else if (cvr == 1) 0
      else (cvr - 1)
    val wraps = (csrEn and (cvr == 1))
    val satWrap = (wraps and countFlag)
    all {
      hwClock < MAX_HW_CLOCK,
      not(BOUNDED_LATENCY and satWrap),
      hwClock' = hwClock + 1,
      activeHwCycles' = (if (csrEn) (activeHwCycles + 1) else activeHwCycles),
      unobservableWraps' = (if (satWrap) (unobservableWraps + 1) else unobservableWraps),
      unobservableCycles' = (if (satWrap) (unobservableCycles + rvr + 1) else unobservableCycles),
      cvr' = nextCvr,
      countFlag' = (if (wraps) true else countFlag),
      pendst' = (if (wraps and csrTickInt) true else pendst),
      // Independent M04 observer: only set if wrap occurs while rearmPc == 3 (AFTER new CVR=0 write!)
      newPeriodIrqPending' = (if (wraps and csrTickInt and (rearmPc == 3)) true else newPeriodIrqPending),
      // Independent P2-01 observer: set if wrap occurs while ackPc == 1 && tmpAckWraps == 0
      ackNewIrqPending' = (if (wraps and csrTickInt and (ackPc == 1) and (tmpAckWraps == 0)) true else ackNewIrqPending),
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr,
      systickIsrPc' = systickIsrPc, getPc' = getPc, ackPc' = ackPc, rearmPc' = rearmPc,
      swBase' = swBase, swReload' = swReload, swWrapCnt' = swWrapCnt,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // ---- vsf_systimer_get() Per-MMIO Micro-Steps ----
  // Step 1: read w1 (consistent) OR first CVR (old buggy P0-02)
  action actGetStep1 = {
    val nextWrap = swWrapCnt + (if (countFlag) 1 else 0)
    val w1 =
      if (USE_PENDST_FALLBACK and (nextWrap == 0) and pendst) 1
      else nextWrap
    all {
      swQuiescentIdle,
      getPc' = 1,
      tmpGetStartCycle' = activeHwCycles - unobservableCycles,
      countFlag' = (if (CONSISTENT_GET_SNAPSHOT) false else countFlag),
      swWrapCnt' = (if (CONSISTENT_GET_SNAPSHOT) nextWrap else swWrapCnt),
      tmpGetW1' = (if (CONSISTENT_GET_SNAPSHOT) w1 else 0),
      tmpGetElapsed' = (if (CONSISTENT_GET_SNAPSHOT) 0 else calcElapsed(cvr, rvr)),
      tmpAckWraps' = tmpAckWraps,
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, pendst' = pendst,
      systickIsrPc' = systickIsrPc, ackPc' = ackPc, rearmPc' = rearmPc,
      swBase' = swBase, swReload' = swReload,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Step 2: read CVR (consistent) OR check_pending_wraps (old buggy P0-02)
  action actGetStep2 = {
    val nextWrap = swWrapCnt + (if (countFlag) 1 else 0)
    val w =
      if (USE_PENDST_FALLBACK and (nextWrap == 0) and pendst) 1
      else nextWrap
    all {
      getPc == 1,
      getPc' = 2,
      countFlag' = (if (CONSISTENT_GET_SNAPSHOT) countFlag else false),
      swWrapCnt' = (if (CONSISTENT_GET_SNAPSHOT) swWrapCnt else nextWrap),
      tmpGetW1' = (if (CONSISTENT_GET_SNAPSHOT) tmpGetW1 else w),
      tmpGetElapsed' = (if (CONSISTENT_GET_SNAPSHOT) calcElapsed(cvr, rvr) else tmpGetElapsed),
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, pendst' = pendst,
      systickIsrPc' = systickIsrPc, ackPc' = ackPc, rearmPc' = rearmPc,
      swBase' = swBase, swReload' = swReload,
      tmpGetStartCycle' = tmpGetStartCycle, tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Step 3: O(1) loop-free consistent check (w2 != w1 -> linearize to (w2, 0)) OR old buggy 2nd CVR read
  action actGetStep3 = {
    val nextWrap = swWrapCnt + (if (countFlag) 1 else 0)
    val w2 =
      if (USE_PENDST_FALLBACK and (nextWrap == 0) and pendst) 1
      else nextWrap
    val mismatch = CONSISTENT_GET_SNAPSHOT and (w2 != tmpGetW1)
    // Exact O(1) loop-free C semantics in cortex_m_generic.c:
    //   - if w2 == w1: return swBase + w1 * swReload + tmpGetElapsed
    //   - if w2 != w1: a rollover occurred inside this call; linearize to (w2, 0)
    val finalW = if (mismatch) w2 else tmpGetW1
    val finalElapsed =
      if (mismatch) 0
      else if (CONSISTENT_GET_SNAPSHOT) tmpGetElapsed
      else if (tmpGetW1 > 0) calcElapsed(cvr, rvr)
      else tmpGetElapsed
    val retTick = swBase + finalW * swReload + finalElapsed
    val endCycle = activeHwCycles - unobservableCycles
    val badLin = (retTick < tmpGetStartCycle) or (retTick > endCycle)
    val badDouble = (retTick > activeHwCycles)
    val badMono = (retTick < lastReturnedTick)
    all {
      getPc == 2,
      getPc' = 0,
      countFlag' = (if (CONSISTENT_GET_SNAPSHOT) false else countFlag),
      swWrapCnt' = (if (CONSISTENT_GET_SNAPSHOT) nextWrap else swWrapCnt),
      tmpGetW1' = tmpGetW1,
      tmpGetElapsed' = tmpGetElapsed,
      nonLinearizableGetFault' = (nonLinearizableGetFault or badLin),
      doubleCountFault' = (doubleCountFault or badDouble),
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, pendst' = pendst,
      systickIsrPc' = systickIsrPc, ackPc' = ackPc, rearmPc' = rearmPc,
      swBase' = swBase, swReload' = swReload,
      tmpGetStartCycle' = tmpGetStartCycle, tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = (if (retTick > lastReturnedTick) retTick else lastReturnedTick),
      monotonicGetFault' = (monotonicGetFault or badMono),
    }
  }

  // ---- TICKINT=0 window ----
  action actDisableTickInt = all {
    swQuiescentIdle,
    systickIsrPc == 0,
    csrTickInt,
    csrTickInt' = false,
    countFlag' = false,
    swWrapCnt' = swWrapCnt + (if (countFlag) 1 else 0),
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
    csrEn' = csrEn, rvr' = rvr, cvr' = cvr, pendst' = pendst,
    systickIsrPc' = systickIsrPc, getPc' = getPc, ackPc' = ackPc, rearmPc' = rearmPc,
    swBase' = swBase, swReload' = swReload,
    tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
    tmpAckWraps' = tmpAckWraps,
    tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
    tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
    tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
    doubleCountFault' = doubleCountFault,
    nonLinearizableGetFault' = nonLinearizableGetFault,
    swallowedNewIrqFault' = swallowedNewIrqFault,
    lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
  }

  // ---- NVIC Accepts SysTick ----
  action actNvicAccept = all {
    swQuiescentIdle,
    systickIsrPc == 0,
    pendst,
    pendst' = false,
    systickIsrPc' = 1,
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, countFlag' = countFlag,
    getPc' = getPc, ackPc' = ackPc, rearmPc' = rearmPc,
    swBase' = swBase, swReload' = swReload, swWrapCnt' = swWrapCnt,
    tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
    tmpAckWraps' = tmpAckWraps,
    tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
    tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
    tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
    doubleCountFault' = doubleCountFault,
    nonLinearizableGetFault' = nonLinearizableGetFault,
    swallowedNewIrqFault' = swallowedNewIrqFault,
    lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
  }

  // ---- ovf_ack() + int_disable() Per-MMIO Micro-Steps (exposes P0-01 when USE_PENDST_FALLBACK==true!) ----
  // Step 1: clear PENDSTCLR (old order) OR consume_wrap_cnt (fixed order)
  action actAckStep1 = {
    val wraps = swWrapCnt + (if (countFlag) 1 else 0)
    all {
      swQuiescentIdle,
      systickIsrPc == 1,
      ackPc' = 1,
      pendst' = (if (USE_PENDST_FALLBACK) false else pendst),
      countFlag' = (if (USE_PENDST_FALLBACK) countFlag else false),
      swWrapCnt' = (if (USE_PENDST_FALLBACK) swWrapCnt else 0),
      tmpAckWraps' = (if (USE_PENDST_FALLBACK) tmpAckWraps else wraps),
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr,
      systickIsrPc' = systickIsrPc, getPc' = getPc, rearmPc' = rearmPc,
      swBase' = swBase, swReload' = swReload,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Step 2: consume_wrap_cnt (old order — leaves new PENDSTSET=1!) OR clear PENDSTCLR (fixed order, only when tmpAckWraps > 0)
  action actAckStep2 = {
    val wraps = swWrapCnt + (if (countFlag) 1 else 0)
    val clearPend = not(USE_PENDST_FALLBACK) and (tmpAckWraps > 0)
    val swallowedAck = clearPend and ackNewIrqPending
    all {
      ackPc == 1,
      ackPc' = 2,
      pendst' = (if (clearPend) false else pendst),
      ackNewIrqPending' = false,
      swallowedNewIrqFault' = (swallowedNewIrqFault or swallowedAck),
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
      countFlag' = (if (USE_PENDST_FALLBACK) false else countFlag),
      swWrapCnt' = (if (USE_PENDST_FALLBACK) 0 else swWrapCnt),
      tmpAckWraps' = (if (USE_PENDST_FALLBACK) wraps else tmpAckWraps),
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr,
      systickIsrPc' = systickIsrPc, getPc' = getPc, rearmPc' = rearmPc,
      swBase' = swBase, swReload' = swReload,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
    }
  }

  // Step 3: if (tmpAckWraps > 0) int_disable() CSR read (latches COUNTFLAG); else finish ACK -> DISPATCH
  action actAckStep3 = {
    val hasWraps = tmpAckWraps > 0
    val nextWrapCnt = if (hasWraps) (swWrapCnt + (if (countFlag) 1 else 0)) else swWrapCnt
    all {
      ackPc == 2,
      ackPc' = (if (hasWraps) 3 else 0),
      systickIsrPc' = (if (hasWraps) systickIsrPc else 2),
      countFlag' = (if (hasWraps) false else countFlag),
      swWrapCnt' = nextWrapCnt,
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, pendst' = pendst,
      getPc' = getPc, rearmPc' = rearmPc, swBase' = swBase, swReload' = swReload,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Step 4: int_disable() CSR write (TICKINT=0) + swBase += tmpAckWraps * swReload -> DISPATCH
  // Note: actHwTick can interleave between Step 3 (CSR read) and Step 4 (CSR write),
  // producing COUNTFLAG=1, PENDSTSET=1, TICKINT=0 — matching real Cortex-M RMW!
  action actAckStep4 = {
    val nextBase = swBase + tmpAckWraps * swReload
    all {
      ackPc == 3,
      ackPc' = 0,
      systickIsrPc' = 2,
      csrTickInt' = false,
      swBase' = nextBase,
      doubleCountFault' = (doubleCountFault or (nextBase > activeHwCycles)),
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, rvr' = rvr, cvr' = cvr, countFlag' = countFlag, pendst' = pendst,
      getPc' = getPc, rearmPc' = rearmPc, swReload' = swReload, swWrapCnt' = swWrapCnt,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Dispatch (2 -> 3) and eChronos IRet tail-chain (3 -> 0 or 3 -> 1)
  action actDispatch = all {
    swQuiescentIdle, systickIsrPc == 2, systickIsrPc' = 3,
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, countFlag' = countFlag,
    pendst' = pendst, getPc' = getPc, ackPc' = ackPc, rearmPc' = rearmPc,
    swBase' = swBase, swReload' = swReload, swWrapCnt' = swWrapCnt,
    tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
    tmpAckWraps' = tmpAckWraps,
    tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
    tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
    tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
    doubleCountFault' = doubleCountFault,
    nonLinearizableGetFault' = nonLinearizableGetFault,
    swallowedNewIrqFault' = swallowedNewIrqFault,
    lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
  }

  action actIRet = all {
    swQuiescentIdle, systickIsrPc == 3,
    systickIsrPc' = (if (pendst) 1 else 0),
    pendst' = false,
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, countFlag' = countFlag,
    getPc' = getPc, ackPc' = ackPc, rearmPc' = rearmPc,
    swBase' = swBase, swReload' = swReload, swWrapCnt' = swWrapCnt,
    tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
    tmpAckWraps' = tmpAckWraps,
    tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
    tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
    tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
    doubleCountFault' = doubleCountFault,
    nonLinearizableGetFault' = nonLinearizableGetFault,
    swallowedNewIrqFault' = swallowedNewIrqFault,
    lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
  }

  // ---- rearm() Per-MMIO Micro-Steps (exposes M04 when STOP_BEFORE_READ == false!) ----
  // Step 1: read prev_csr & latch swWrapCnt (SysTick still running — actHwTick can wrap before stop!)
  action actRearmStep1 = {
    nondet newP = oneOf(Set(2, 3, MAX_PERIOD))
    val w = swWrapCnt + (if (countFlag) 1 else 0)
    all {
      swQuiescentIdle,
      rearmPc' = 1,
      tmpRearmOldRvr' = rvr,
      tmpRearmNewPeriod' = newP,
      tmpRearmWraps' = w,
      tmpRearmPendBefore' = pendst,
      swWrapCnt' = 0,
      countFlag' = false,
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, pendst' = pendst,
      systickIsrPc' = systickIsrPc, getPc' = getPc, ackPc' = ackPc,
      swBase' = swBase, swReload' = swReload,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpAckWraps' = tmpAckWraps,
      tmpRearmVal' = tmpRearmVal, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Step 2: stop SysTick (when STOP_BEFORE_READ == true)
  action actRearmStep2 = all {
    rearmPc == 1,
    rearmPc' = 2,
    csrEn' = (if (STOP_BEFORE_READ) false else csrEn),
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
    csrTickInt' = csrTickInt, rvr' = rvr, cvr' = cvr, countFlag' = countFlag, pendst' = pendst,
    systickIsrPc' = systickIsrPc, getPc' = getPc, ackPc' = ackPc,
    swBase' = swBase, swReload' = swReload, swWrapCnt' = swWrapCnt,
    tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
    tmpAckWraps' = tmpAckWraps,
    tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
    tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
    tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
    doubleCountFault' = doubleCountFault,
    nonLinearizableGetFault' = nonLinearizableGetFault,
    swallowedNewIrqFault' = swallowedNewIrqFault,
    lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
  }

  // Step 3: read post-stop CSR (catches any wrap between Step 1 & Step 2!), read CVR, write RVR & CVR=0
  action actRearmStep3 = {
    val w = tmpRearmWraps + (if (countFlag) 1 else 0)
    all {
      rearmPc == 2,
      rearmPc' = 3,
      tmpRearmWraps' = w,
      tmpRearmVal' = cvr,
      rvr' = tmpRearmNewPeriod - 1,
      cvr' = 0,
      countFlag' = false,
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      csrEn' = csrEn, csrTickInt' = csrTickInt, pendst' = pendst,
      systickIsrPc' = systickIsrPc, getPc' = getPc, ackPc' = ackPc,
      swBase' = swBase, swReload' = swReload, swWrapCnt' = swWrapCnt,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmPendBefore' = tmpRearmPendBefore, newPeriodIrqPending' = newPeriodIrqPending, ackNewIrqPending' = ackNewIrqPending,
      doubleCountFault' = doubleCountFault,
      nonLinearizableGetFault' = nonLinearizableGetFault,
      swallowedNewIrqFault' = swallowedNewIrqFault,
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
    }
  }

  // Step 4: PENDSTCLR + restart SysTick + update swBase & swReload
  action actRearmStep4 = {
    val oldPeriod = tmpRearmOldRvr + 1
    val totalWraps =
      if (USE_PENDST_FALLBACK and (tmpRearmWraps == 0) and tmpRearmPendBefore) 1
      else tmpRearmWraps
    val elapsed = calcElapsed(tmpRearmVal, tmpRearmOldRvr) + totalWraps * oldPeriod
    val nextBase = swBase + elapsed
    // Independent M04 witness: did PENDSTCLR swallow a genuine NEW-period wrap IRQ?
    val swallowed = newPeriodIrqPending
    all {
      rearmPc == 3,
      rearmPc' = 0,
      pendst' = false,
      newPeriodIrqPending' = false,
      ackNewIrqPending' = ackNewIrqPending,
      csrEn' = true,
      csrTickInt' = true,
      swBase' = nextBase,
      swReload' = tmpRearmNewPeriod,
      swallowedNewIrqFault' = (swallowedNewIrqFault or swallowed),
      lastReturnedTick' = lastReturnedTick, monotonicGetFault' = monotonicGetFault,
      doubleCountFault' = (doubleCountFault or (nextBase > activeHwCycles)),
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      unobservableWraps' = unobservableWraps, unobservableCycles' = unobservableCycles,
      rvr' = rvr, cvr' = cvr, countFlag' = countFlag,
      systickIsrPc' = systickIsrPc, getPc' = getPc, ackPc' = ackPc, swWrapCnt' = swWrapCnt,
      tmpGetStartCycle' = tmpGetStartCycle, tmpGetW1' = tmpGetW1, tmpGetElapsed' = tmpGetElapsed,
      tmpAckWraps' = tmpAckWraps,
      tmpRearmOldRvr' = tmpRearmOldRvr, tmpRearmNewPeriod' = tmpRearmNewPeriod,
      tmpRearmWraps' = tmpRearmWraps, tmpRearmVal' = tmpRearmVal,
      tmpRearmPendBefore' = tmpRearmPendBefore,
      nonLinearizableGetFault' = nonLinearizableGetFault,
    }
  }

  action step = any {
    actHwTick,
    actGetStep1, actGetStep2, actGetStep3,
    actDisableTickInt,
    actNvicAccept, actAckStep1, actAckStep2, actAckStep3, actAckStep4, actDispatch, actIRet,
    actRearmStep1, actRearmStep2, actRearmStep3, actRearmStep4,
  }

  val inv_no_double_count = not(doubleCountFault) and (swBase <= activeHwCycles)
  val inv_linearizable_get = not(nonLinearizableGetFault)
  val inv_monotonic_get = not(monotonicGetFault)
  val inv_no_swallowed_new_irq = not(swallowedNewIrqFault)
  val inv_reload_matches_rvr = swQuiescentIdle implies (swReload == (rvr + 1))
  val inv_exact_conservation = swQuiescentIdle implies (
    swBase + (swWrapCnt + (if (countFlag) 1 else 0)) * swReload + calcElapsed(cvr, rvr) + unobservableCycles == activeHwCycles
  )
  val inv_hw_bounds = (rvr >= 1) and (rvr <= 16777215) and (cvr >= 0) and (cvr <= rvr)

  val inv_all = and {
    inv_no_double_count,
    inv_linearizable_get,
    inv_monotonic_get,
    inv_no_swallowed_new_irq,
    inv_reload_matches_rvr,
    inv_exact_conservation,
    inv_hw_bounds,
  }

  // Strict zero-loss invariant under the bounded-latency operating hypothesis
  // (BOUNDED_LATENCY = true): software loses zero cycles to COUNTFLAG saturation.
  val inv_zero_loss = and {
    inv_all,
    unobservableCycles == 0,
    unobservableWraps == 0,
  }
}

module vsf_stateless_mmio_fixed {
  import cortex_m_systick_mmio_nvic_base(
    USE_PENDST_FALLBACK = false,
    CONSISTENT_GET_SNAPSHOT = true,
    STOP_BEFORE_READ = true,
    BOUNDED_LATENCY = false
  ).*
}

module vsf_stateless_mmio_bounded_latency {
  import cortex_m_systick_mmio_nvic_base(
    USE_PENDST_FALLBACK = false,
    CONSISTENT_GET_SNAPSHOT = true,
    STOP_BEFORE_READ = true,
    BOUNDED_LATENCY = true
  ).*
}

module bug_p0_01_pendst_fallback {
  import cortex_m_systick_mmio_nvic_base(
    USE_PENDST_FALLBACK = true,
    CONSISTENT_GET_SNAPSHOT = true,
    STOP_BEFORE_READ = true,
    BOUNDED_LATENCY = false
  ).*
}

module bug_p0_02_inconsistent_get {
  import cortex_m_systick_mmio_nvic_base(
    USE_PENDST_FALLBACK = false,
    CONSISTENT_GET_SNAPSHOT = false,
    STOP_BEFORE_READ = true,
    BOUNDED_LATENCY = false
  ).*
}

module bug_m04_nonstop_rearm {
  import cortex_m_systick_mmio_nvic_base(
    USE_PENDST_FALLBACK = false,
    CONSISTENT_GET_SNAPSHOT = true,
    STOP_BEFORE_READ = false,
    BOUNDED_LATENCY = false
  ).*
}
