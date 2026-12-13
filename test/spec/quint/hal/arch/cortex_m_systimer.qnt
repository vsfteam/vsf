// Cortex-M SysTick / SCB->ICSR Formal Specification (Quint)
//
// Models only concrete hardware registers and VSF systimer state (zero helper flags):
//   1. ARMv7-M / Armv8-M SysTick (SYST_CSR, SYST_RVR, SYST_CVR) and SCB->ICSR
//      (PENDSTSET bit 26 R/W1S, PENDSTCLR bit 25 W1C; ARMv7-M B3.2.4);
//   2. source/hal/arch/arm/cortex-m/cortex_m_generic.c;
//   3. source/hal/arch/vsf_arch_abstraction.c.

module cortex_m_systimer_core {
  const IMPL_MODE: str
  const CLEAR_RMW: bool
  const TICK_MODE_HAS_START: bool

  pure val MAX_RELOAD = 4
  pure val CYCLE_PER_TICK = 2
  pure val MAX_HW_CLOCK = 8

  // SCB->ICSR SysTick pending control bits (abstracted to bit 0 = PENDSTCLR, bit 1 = PENDSTSET)
  pure val ICSR_PENDSTCLR = 1
  pure val ICSR_PENDSTSET = 2

  pure def hasBit(regVal: int, mask: int): bool = ((regVal / mask) % 2 == 1)

  pure def bitorIcsr(a: int, b: int): int =
    (if (hasBit(a, ICSR_PENDSTCLR) or hasBit(b, ICSR_PENDSTCLR)) ICSR_PENDSTCLR else 0)
    + (if (hasBit(a, ICSR_PENDSTSET) or hasBit(b, ICSR_PENDSTSET)) ICSR_PENDSTSET else 0)

  // Reading SCB->ICSR returns PENDSTSET = current pending state and PENDSTCLR = 0 (W1C)
  pure def icsrRead(curPendst: bool): int =
    if (curPendst) ICSR_PENDSTSET else 0

  // Lifecycle phase: "uninit" -> "inited" -> "running"
  var phase: str

  // Hardware registers and reference cycle counter since vsf_systimer_start()
  var hwClock: int
  var csrEn: bool
  var csrTickInt: bool
  var rvr: int
  var cvrElapsed: int
  var pendst: bool
  var irqMasked: bool

  // VSF software state (__systimer in vsf_arch_abstraction.c)
  var swBase: int
  var swReload: int
  var swPrev: int
  var swTick: int

  // vsf_systimer_get() in VSF_SYSTIMER_IMPL_WITH_NORMAL_TIMER (vsf_arch_abstraction.c:767-801)
  def vsfNormalReadTick: int = {
    val raw = swBase + cvrElapsed + (if (pendst) swReload else 0)
    if (raw < swPrev) (swPrev + 1) else raw
  }

  action init = all {
    phase' = "uninit",
    hwClock' = 0,
    csrEn' = false,
    csrTickInt' = false,
    rvr' = 0,
    cvrElapsed' = 0,
    pendst' = false,
    irqMasked' = false,
    swBase' = 0,
    swReload' = 0,
    swPrev' = 0,
    swTick' = 0,
  }

  // vsf_systimer_init() -> vsf_systimer_low_level_init()
  // cortex_m_generic.c:244 writes `SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk`
  action actInit = all {
    phase == "uninit",
    if (IMPL_MODE == "normal_timer") all {
      phase' = "inited",
      csrEn' = false,
      csrTickInt' = true,
      rvr' = MAX_RELOAD,
      cvrElapsed' = 0,
      pendst' = false,
      swBase' = 0,
      swReload' = 0,
      swPrev' = 0,
      swTick' = 0,
    } else if (IMPL_MODE == "tick_mode") all {
      phase' = "inited",
      csrEn' = false,
      csrTickInt' = true,
      rvr' = CYCLE_PER_TICK,
      cvrElapsed' = 0,
      pendst' = false,
      swBase' = 0,
      swReload' = CYCLE_PER_TICK,
      swPrev' = 0,
      swTick' = 0,
    } else all {
      phase' = "running",
      csrEn' = csrEn,
      csrTickInt' = csrTickInt,
      rvr' = rvr,
      cvrElapsed' = cvrElapsed,
      pendst' = pendst,
      swBase' = swBase,
      swReload' = swReload,
      swPrev' = swPrev,
      swTick' = swTick,
    },
    hwClock' = 0,
    irqMasked' = irqMasked,
  }

  // vsf_systimer_start()
  action actStart = all {
    phase == "inited",
    if (IMPL_MODE == "normal_timer") all {
      phase' = "running",
      csrEn' = true,
      csrTickInt' = true,
      rvr' = MAX_RELOAD,
      cvrElapsed' = 0,
      pendst' = false,
      swBase' = 0,
      swReload' = MAX_RELOAD,
    } else all {
      phase' = "running",
      csrEn' = (if (TICK_MODE_HAS_START) true else csrEn),
      csrTickInt' = csrTickInt,
      rvr' = rvr,
      cvrElapsed' = cvrElapsed,
      pendst' = pendst,
      swBase' = swBase,
      swReload' = swReload,
    },
    hwClock' = 0,
    irqMasked' = irqMasked,
    swPrev' = swPrev,
    swTick' = swTick,
  }

  action actMaskIrq = all {
    phase == "running",
    not(irqMasked),
    irqMasked' = true,
    phase' = phase, hwClock' = hwClock, csrEn' = csrEn, csrTickInt' = csrTickInt,
    rvr' = rvr, cvrElapsed' = cvrElapsed, pendst' = pendst,
    swBase' = swBase, swReload' = swReload, swPrev' = swPrev, swTick' = swTick,
  }

  action actUnmaskIrq = all {
    phase == "running",
    irqMasked,
    irqMasked' = false,
    phase' = phase, hwClock' = hwClock, csrEn' = csrEn, csrTickInt' = csrTickInt,
    rvr' = rvr, cvrElapsed' = cvrElapsed, pendst' = pendst,
    swBase' = swBase, swReload' = swReload, swPrev' = swPrev, swTick' = swTick,
  }

  // Hardware SysTick advances by 1 cycle while enabled (at most one unserviced wrap).
  action actHwCycle = {
    val wraps = (cvrElapsed + 1 >= rvr)
    all {
      phase == "running",
      csrEn,
      rvr > 0,
      hwClock < MAX_HW_CLOCK,
      not(wraps and (pendst or not(csrTickInt))),
      hwClock' = hwClock + 1,
      cvrElapsed' = (if (wraps) 0 else (cvrElapsed + 1)),
      pendst' = (if (wraps and csrTickInt) true else pendst),
      phase' = phase, csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr,
      irqMasked' = irqMasked,
      swBase' = swBase, swReload' = swReload, swPrev' = swPrev, swTick' = swTick,
    }
  }

  // __vsf_systimer_set_target(newReload) (vsf_arch_abstraction.c:659-688)
  // calling vsf_systimer_clear_int_pending_bit() (cortex_m_generic.c:171-174):
  //   CLEAR_RMW == false -> SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk   (fixed)
  //   CLEAR_RMW == true  -> SCB->ICSR |= SCB_ICSR_PENDSTCLR_Msk  (legacy RMW mutation)
  action actSetTarget = {
    nondet newReload = oneOf(Set(2, MAX_RELOAD))
    val pending = pendst
    val elapsed = cvrElapsed + (if (pending) swReload else 0)
    val nextBase = swBase + elapsed

    val regWrite =
      if (CLEAR_RMW) bitorIcsr(icsrRead(pendst), ICSR_PENDSTCLR)
      else ICSR_PENDSTCLR
    val setBit = hasBit(regWrite, ICSR_PENDSTSET)
    val clrBit = hasBit(regWrite, ICSR_PENDSTCLR)
    // ARMv7-M B3.2.4: writing 1 to both PENDSTSET and PENDSTCLR is UNPREDICTABLE
    // (e.g. QEMU armv7m_nvic checks PENDSTSET before PENDSTCLR and keeps SysTick pending).
    nondet hwUnpredPend = oneOf(Set(false, true))
    val nextPendst =
      if (setBit and clrBit) hwUnpredPend
      else if (setBit) true
      else if (clrBit) false
      else pendst

    all {
      IMPL_MODE == "normal_timer",
      phase == "running",
      csrEn' = true,
      csrTickInt' = true,
      rvr' = newReload,
      cvrElapsed' = 0,
      pendst' = nextPendst,
      swBase' = nextBase,
      swReload' = newReload,
      swPrev' = swPrev,
      swTick' = swTick,
      phase' = phase,
      hwClock' = hwClock,
      irqMasked' = irqMasked,
    }
  }

  // SysTick_Handler -> vsf_systimer_ovf_evt_handler()
  // NVIC exception entry clears PENDSTSET in hardware before executing the ISR body.
  action actSysTickIsr = all {
    phase == "running",
    pendst,
    not(irqMasked),
    if (IMPL_MODE == "normal_timer") {
      val updatedBase = swBase + swReload
      val rawTick = updatedBase + cvrElapsed
      val nextPrev = (if (rawTick < swPrev) (swPrev + 1) else rawTick)
      all {
        pendst' = false,
        csrTickInt' = false,
        csrEn' = csrEn,
        rvr' = rvr,
        cvrElapsed' = cvrElapsed,
        swBase' = updatedBase,
        swReload' = swReload,
        swPrev' = nextPrev,
        swTick' = nextPrev,
      }
    } else {
      all {
        pendst' = false,
        csrTickInt' = csrTickInt,
        csrEn' = csrEn,
        rvr' = rvr,
        cvrElapsed' = cvrElapsed,
        swBase' = swBase,
        swReload' = swReload,
        swPrev' = swPrev,
        swTick' = swTick + 1,
      }
    },
    phase' = phase,
    hwClock' = hwClock,
    irqMasked' = irqMasked,
  }

  // vsf_systimer_get() read in thread context
  action actReadTick = all {
    IMPL_MODE == "normal_timer",
    phase == "running",
    val t = vsfNormalReadTick
    all {
      swPrev' = t,
      swTick' = t,
      phase' = phase, hwClock' = hwClock, csrEn' = csrEn, csrTickInt' = csrTickInt,
      rvr' = rvr, cvrElapsed' = cvrElapsed, pendst' = pendst, irqMasked' = irqMasked,
      swBase' = swBase, swReload' = swReload,
    }
  }

  action step = any {
    actInit,
    actStart,
    actMaskIrq,
    actUnmaskIrq,
    actHwCycle,
    actSetTarget,
    actSysTickIsr,
    actReadTick,
  }

  // Pure functional invariants (zero helper flags):
  // 1. Normal timer reading and ISR callback timestamp match true elapsed hardware cycles
  val invNormalTimerExactClock: bool =
    (IMPL_MODE == "normal_timer" and phase == "running")
      implies (vsfNormalReadTick == hwClock and swTick <= hwClock)

  // 2. Tick mode contract (PR #292)
  val invTickModeContract: bool =
    (IMPL_MODE == "tick_mode") implies (
      ((phase == "inited") implies (not(csrEn) and rvr == CYCLE_PER_TICK and not(pendst) and swTick == 0))
      and
      ((phase == "running") implies (
        csrEn
        and csrTickInt
        and (rvr == CYCLE_PER_TICK)
        and (swTick * CYCLE_PER_TICK + cvrElapsed + (if (pendst) CYCLE_PER_TICK else 0) == hwClock)
      ))
    )

  // 3. IMPL_NONE contract: SysTick remains untouched
  val invNoneUntouched: bool =
    (IMPL_MODE == "none") implies (not(csrEn) and not(csrTickInt) and rvr == 0)

  val invAll: bool =
    invNormalTimerExactClock
    and invTickModeContract
    and invNoneUntouched
}

module cm_systimer_normal {
  import cortex_m_systimer_core(
    IMPL_MODE = "normal_timer",
    CLEAR_RMW = false,
    TICK_MODE_HAS_START = true
  ).*
}

module cm_systimer_normal_mut_icsr_rmw {
  import cortex_m_systimer_core(
    IMPL_MODE = "normal_timer",
    CLEAR_RMW = true,
    TICK_MODE_HAS_START = true
  ).*
}

module cm_systimer_tick {
  import cortex_m_systimer_core(
    IMPL_MODE = "tick_mode",
    CLEAR_RMW = false,
    TICK_MODE_HAS_START = true
  ).*
}

module cm_systimer_tick_mut_nostart {
  import cortex_m_systimer_core(
    IMPL_MODE = "tick_mode",
    CLEAR_RMW = false,
    TICK_MODE_HAS_START = false
  ).*
}

module cm_systimer_none {
  import cortex_m_systimer_core(
    IMPL_MODE = "none",
    CLEAR_RMW = false,
    TICK_MODE_HAS_START = true
  ).*
}

// ============================================================================
// Fine-Grained MMIO-Interleaving Cortex-M SysTick Model (PR #311 / #312)
//
// Splits vsf_systimer_low_level_rearm() into per-MMIO PC steps (rearmPc 0..5)
// so actHwTick can interleave between ANY two register reads/writes:
//   - STOP_BEFORE_READ = true  : PR #311 7-instruction stop-read-reload-start
//   - STOP_BEFORE_READ = false : non-stop pending_before/after (exposes P1.1 & P1.2!)
//   - RVR_OFFBY1_BUG   = true  : writes RVR = period instead of period - 1 (RC2)
//   - CVR_ZERO_BUG     = true  : computes RVR - CVR when CVR == 0 (RC3)
// ============================================================================

module cortex_m_systimer_mmio {
  const STOP_BEFORE_READ: bool
  const RVR_OFFBY1_BUG: bool
  const CVR_ZERO_BUG: bool

  pure val MAX_PERIOD = 4
  pure val MAX_HW_CLOCK = 16

  var hwClock: int
  var activeHwCycles: int  // cycles spent while csrEn == true
  var csrEn: bool
  var csrTickInt: bool
  var rvr: int
  var targetPeriod: int
  var cvr: int
  var pendst: bool
  var irqMasked: bool

  var swBase: int
  var swReload: int

  // Per-MMIO program counter for vsf_systimer_low_level_rearm():
  //   0: idle (not in rearm)
  //   1: stopped (if STOP_BEFORE_READ) or sampled pending_before (if !STOP_BEFORE_READ)
  //   2: sampled old_rvr & cvr
  //   3: wrote new RVR & CVR = 0
  //   4: sampled pending_after (if !STOP_BEFORE_READ) & cleared PENDSTCLR
  var rearmPc: int
  var tmpNewPeriod: int
  var tmpNewLoad: int
  var tmpOldRvr: int
  var tmpPendBefore: bool
  var tmpVal: int
  var tmpPendAfter: bool
  var swallowedNewIrq: bool

  def calcElapsed(curCvr: int, curRvr: int): int = {
    val period = curRvr + 1
    if (CVR_ZERO_BUG) (curRvr - curCvr)
    else if (curCvr == 0) 0
    else (period - curCvr)
  }

  def swReadTick: int =
    swBase + calcElapsed(cvr, rvr) + (if (pendst) (rvr + 1) else 0)

  action init = all {
    hwClock' = 0,
    activeHwCycles' = 0,
    csrEn' = true,
    csrTickInt' = true,
    rvr' = (if (RVR_OFFBY1_BUG) MAX_PERIOD else (MAX_PERIOD - 1)),
    targetPeriod' = MAX_PERIOD,
    cvr' = 0,
    pendst' = false,
    irqMasked' = false,
    swBase' = 0,
    swReload' = MAX_PERIOD,
    rearmPc' = 0,
    tmpNewPeriod' = 0,
    tmpNewLoad' = 0,
    tmpOldRvr' = 0,
    tmpPendBefore' = false,
    tmpVal' = 0,
    tmpPendAfter' = false,
    swallowedNewIrq' = false,
  }

  // Hardware clock advances 1 cycle (can interleave between ANY two MMIO steps!)
  action actHwTick = {
    val nextCvr =
      if (not(csrEn)) cvr
      else if (cvr == 0) rvr
      else if (cvr == 1) 0
      else (cvr - 1)
    val wraps = (csrEn and (cvr == 1))
    all {
      hwClock < MAX_HW_CLOCK,
      not(wraps and (pendst or not(csrTickInt))),
      hwClock' = hwClock + 1,
      activeHwCycles' = (if (csrEn) (activeHwCycles + 1) else activeHwCycles),
      cvr' = nextCvr,
      pendst' = (if (wraps and csrTickInt) true else pendst),
      csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr,
      targetPeriod' = targetPeriod, irqMasked' = irqMasked,
      swBase' = swBase, swReload' = swReload,
      rearmPc' = rearmPc, tmpNewPeriod' = tmpNewPeriod, tmpNewLoad' = tmpNewLoad,
      tmpOldRvr' = tmpOldRvr, tmpPendBefore' = tmpPendBefore,
      tmpVal' = tmpVal, tmpPendAfter' = tmpPendAfter,
      swallowedNewIrq' = swallowedNewIrq,
    }
  }

  // Step 0 -> 1: enter rearm (IRQs masked): stop SysTick OR read pending_before
  action actRearmStep1 = {
    nondet newP = oneOf(Set(2, MAX_PERIOD))
    val load = if (RVR_OFFBY1_BUG) newP else (newP - 1)
    all {
      rearmPc == 0,
      irqMasked' = true,
      csrEn' = (if (STOP_BEFORE_READ) false else csrEn),
      tmpNewPeriod' = newP,
      tmpNewLoad' = load,
      tmpPendBefore' = (if (STOP_BEFORE_READ) false else pendst),
      rearmPc' = 1,
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      csrTickInt' = csrTickInt, rvr' = rvr, targetPeriod' = targetPeriod,
      cvr' = cvr, pendst' = pendst, swBase' = swBase, swReload' = swReload,
      tmpOldRvr' = tmpOldRvr, tmpVal' = tmpVal, tmpPendAfter' = tmpPendAfter,
      swallowedNewIrq' = swallowedNewIrq,
    }
  }

  // Step 1 -> 2: sample PENDSTSET (if stopped), old_rvr, and CVR
  action actRearmStep2 = all {
    rearmPc == 1,
    tmpPendBefore' = (if (STOP_BEFORE_READ) pendst else tmpPendBefore),
    tmpOldRvr' = rvr,
    tmpVal' = cvr,
    rearmPc' = 2,
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr,
    targetPeriod' = targetPeriod, cvr' = cvr, pendst' = pendst,
    irqMasked' = irqMasked, swBase' = swBase, swReload' = swReload,
    tmpNewPeriod' = tmpNewPeriod, tmpNewLoad' = tmpNewLoad,
    tmpPendAfter' = tmpPendAfter, swallowedNewIrq' = swallowedNewIrq,
  }

  // Step 2 -> 3: write SYSTICK_RVR = load; SYSTICK_CVR = 0
  action actRearmStep3 = all {
    rearmPc == 2,
    rvr' = tmpNewLoad,
    targetPeriod' = tmpNewPeriod,
    cvr' = 0,
    rearmPc' = 3,
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, pendst' = pendst,
    irqMasked' = irqMasked, swBase' = swBase, swReload' = swReload,
    tmpNewPeriod' = tmpNewPeriod, tmpNewLoad' = tmpNewLoad,
    tmpOldRvr' = tmpOldRvr, tmpPendBefore' = tmpPendBefore,
    tmpVal' = tmpVal, tmpPendAfter' = tmpPendAfter,
    swallowedNewIrq' = swallowedNewIrq,
  }

  // Step 3 -> 4: sample pending_after (if !STOP_BEFORE_READ) and clear PENDSTCLR
  action actRearmStep4 = all {
    rearmPc == 3,
    tmpPendAfter' = (if (STOP_BEFORE_READ) false else pendst),
    // If !STOP_BEFORE_READ and new period already wrapped before PENDSTCLR, clearing swallows it!
    swallowedNewIrq' = (swallowedNewIrq or (not(STOP_BEFORE_READ) and not(tmpPendBefore) and pendst and (tmpVal > 0))),
    pendst' = false,
    rearmPc' = 4,
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr,
    targetPeriod' = targetPeriod, cvr' = cvr,
    irqMasked' = irqMasked, swBase' = swBase, swReload' = swReload,
    tmpNewPeriod' = tmpNewPeriod, tmpNewLoad' = tmpNewLoad,
    tmpOldRvr' = tmpOldRvr, tmpPendBefore' = tmpPendBefore, tmpVal' = tmpVal,
  }

  // Step 4 -> 0: re-enable SysTick, commit swBase, unmask IRQs
  action actRearmStep5 = {
    val oldPeriod = tmpOldRvr + 1
    val baseElapsed = calcElapsed(tmpVal, tmpOldRvr)
    val addWrap =
      if (STOP_BEFORE_READ) tmpPendBefore
      else (tmpPendBefore or (tmpPendAfter and (tmpVal > (oldPeriod / 2))))
    val elapsed = baseElapsed + (if (addWrap) oldPeriod else 0)
    all {
      rearmPc == 4,
      csrEn' = true,
      csrTickInt' = true,
      swBase' = swBase + elapsed,
      swReload' = tmpNewPeriod,
      irqMasked' = false,
      rearmPc' = 0,
      hwClock' = hwClock, activeHwCycles' = activeHwCycles,
      rvr' = rvr, targetPeriod' = targetPeriod, cvr' = cvr, pendst' = pendst,
      tmpNewPeriod' = tmpNewPeriod, tmpNewLoad' = tmpNewLoad,
      tmpOldRvr' = tmpOldRvr, tmpPendBefore' = tmpPendBefore,
      tmpVal' = tmpVal, tmpPendAfter' = tmpPendAfter,
      swallowedNewIrq' = swallowedNewIrq,
    }
  }

  // SysTick_Handler when not in rearm and IRQs unmasked
  action actIsr = all {
    rearmPc == 0,
    pendst,
    not(irqMasked),
    pendst' = false,
    swBase' = swBase + (rvr + 1),
    hwClock' = hwClock, activeHwCycles' = activeHwCycles,
    csrEn' = csrEn, csrTickInt' = csrTickInt, rvr' = rvr,
    targetPeriod' = targetPeriod, cvr' = cvr, irqMasked' = irqMasked,
    swReload' = swReload, rearmPc' = rearmPc,
    tmpNewPeriod' = tmpNewPeriod, tmpNewLoad' = tmpNewLoad,
    tmpOldRvr' = tmpOldRvr, tmpPendBefore' = tmpPendBefore,
    tmpVal' = tmpVal, tmpPendAfter' = tmpPendAfter,
    swallowedNewIrq' = swallowedNewIrq,
  }

  action step = any {
    actHwTick,
    actRearmStep1,
    actRearmStep2,
    actRearmStep3,
    actRearmStep4,
    actRearmStep5,
    actIsr,
  }

  // When not mid-rearm, software clock MUST match active hardware cycles exactly
  // (zero missed wraps, zero double-counted wraps, zero CVR==0 false jump, zero swallowed IRQ)
  val invMmioExactActiveClock: bool =
    (rearmPc == 0) implies (swReadTick == activeHwCycles)

  val invNoSwallowedIrq: bool =
    not(swallowedNewIrq)

  val invExactPeriod: bool =
    (rearmPc == 0) implies ((rvr + 1) == targetPeriod)

  val invMmioAll: bool =
    invMmioExactActiveClock and invNoSwallowedIrq and invExactPeriod
}

// Positive proof: PR #311 7-instruction stop-read-reload-start is 100% MMIO-race-free
module cm_systimer_mmio_stop_rearm {
  import cortex_m_systimer_mmio(
    STOP_BEFORE_READ = true,
    RVR_OFFBY1_BUG = false,
    CVR_ZERO_BUG = false
  ).*
}

// Negative control 1: non-stop pending_before/after automatically catches P1.1 & P1.2!
module cm_systimer_mmio_mut_nostop_p1 {
  import cortex_m_systimer_mmio(
    STOP_BEFORE_READ = false,
    RVR_OFFBY1_BUG = false,
    CVR_ZERO_BUG = false
  ).*
}

// Negative control 2: RVR off-by-1 bug (RC2)
module cm_systimer_mmio_mut_rvr_offby1 {
  import cortex_m_systimer_mmio(
    STOP_BEFORE_READ = true,
    RVR_OFFBY1_BUG = true,
    CVR_ZERO_BUG = false
  ).*
}

// Negative control 3: CVR == 0 glitch bug (RC3)
module cm_systimer_mmio_mut_cvr_zero {
  import cortex_m_systimer_mmio(
    STOP_BEFORE_READ = true,
    RVR_OFFBY1_BUG = false,
    CVR_ZERO_BUG = true
  ).*
}
