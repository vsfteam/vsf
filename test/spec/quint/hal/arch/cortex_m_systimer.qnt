// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_cm_systimer_normal", "main": "cm_systimer_normal", "expect": "pass", "invariants": ["invAll"], "source": "HAL arch spec cortex_m_systimer", "smoke": true}, {"id": "hal_cm_systimer_normal_mut_icsr_rmw", "main": "cm_systimer_normal_mut_icsr_rmw", "expect": "violation", "invariants": ["invNormalTimerExactClock"], "source": "HAL arch spec cortex_m_systimer (legacy ICSR |= PENDSTCLR RMW)", "smoke": true}, {"id": "hal_cm_systimer_tick", "main": "cm_systimer_tick", "expect": "pass", "invariants": ["invAll"], "source": "HAL arch spec cortex_m_systimer (PR #292 tick mode)", "smoke": true}, {"id": "hal_cm_systimer_tick_mut_nostart", "main": "cm_systimer_tick_mut_nostart", "expect": "violation", "invariants": ["invTickModeContract"], "source": "HAL arch spec cortex_m_systimer (missing tick-mode start)", "smoke": true}, {"id": "hal_cm_systimer_none", "main": "cm_systimer_none", "expect": "pass", "invariants": ["invAll"], "source": "HAL arch spec cortex_m_systimer (IMPL_NONE)", "smoke": true}]}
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
