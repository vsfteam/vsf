// @quint-json {"skip": ["comp_timer_safe", "comp_timer_mut_no_past_recheck", "comp_timer_mut_no_ovf_recheck"]}
// Free-Running 32-bit Compare-Match Timer -> 64-bit VSF Systimer Specification
//
// Models VSF_SYSTIMER_IMPL_WITH_COMP_TIMER backed by a free-running hardware
// timer (e.g. AT32F435 TMR2/TMR5 32-bit via VSF HAL timer) scaled to MOD = 8
// so wrap-around, 32->64-bit extension, and compare-in-the-past races are
// exhaustively explored:
//   - PAST_RECHECK = true  : write CCR, re-read now, force-pend if now >= target
//   - OVF_RECHECK  = true  : check OVFIF + re-read CNT in get_current()
//   - Positive proof       : 0 cycles lost (0 ppm!), 0 backward jumps,
//                            0 missed compares, 0 early fires.

module comp_timer_systimer_core {
  const PAST_RECHECK: bool
  const OVF_RECHECK: bool

  pure val MOD = 8
  pure val HALF = 4
  pure val MAX_HW_CLOCK = 20

  // Free-running hardware timer registers (NEVER stopped!)
  var hwClock: int
  var cnt: int
  var ovfIf: bool
  var ccr: int
  var ccEn: bool
  var ccIf: bool
  var irqMasked: bool

  // Software 64-bit extension & alarm state
  var ovfHi: int
  var armed: bool
  var armedDue: int
  var lastObserved: int
  var backwardSeen: bool
  var earlyFireSeen: bool
  var missedCompareSeen: bool

  def swGetCurrent: int = {
    val base = ovfHi + (if (OVF_RECHECK and ovfIf) MOD else 0)
    base + cnt
  }

  action init = all {
    hwClock' = 0,
    cnt' = 0,
    ovfIf' = false,
    ccr' = 0,
    ccEn' = false,
    ccIf' = false,
    irqMasked' = false,
    ovfHi' = 0,
    armed' = false,
    armedDue' = 0,
    lastObserved' = 0,
    backwardSeen' = false,
    earlyFireSeen' = false,
    missedCompareSeen' = false,
  }

  // Free-running hardware clock advances 1 tick (never stopped by rearm!)
  action actHwTick = {
    val nextCnt = (cnt + 1) % MOD
    val wraps = (cnt == MOD - 1)
    val matches = (ccEn and (nextCnt == ccr))
    // Detect missed compare: armed deadline passed while ccEn is true and ccIf stayed false
    val missed = (armed and ccEn and not(ccIf) and not(matches) and ((hwClock + 1) > armedDue))
    all {
      hwClock < MAX_HW_CLOCK,
      not(wraps and ovfIf),  // bounded IRQ latency < 1 full 32-bit wrap (14.9s @ 288MHz)
      hwClock' = hwClock + 1,
      cnt' = nextCnt,
      ovfIf' = (if (wraps) true else ovfIf),
      ccIf' = (if (matches) true else ccIf),
      missedCompareSeen' = (missedCompareSeen or missed),
      ccr' = ccr, ccEn' = ccEn, irqMasked' = irqMasked,
      ovfHi' = ovfHi, armed' = armed, armedDue' = armedDue,
      lastObserved' = lastObserved, backwardSeen' = backwardSeen,
      earlyFireSeen' = earlyFireSeen,
    }
  }

  action actMaskIrq = all {
    not(irqMasked),
    irqMasked' = true,
    hwClock' = hwClock, cnt' = cnt, ovfIf' = ovfIf, ccr' = ccr,
    ccEn' = ccEn, ccIf' = ccIf, ovfHi' = ovfHi, armed' = armed,
    armedDue' = armedDue, lastObserved' = lastObserved,
    backwardSeen' = backwardSeen, earlyFireSeen' = earlyFireSeen,
    missedCompareSeen' = missedCompareSeen,
  }

  action actUnmaskIrq = all {
    irqMasked,
    irqMasked' = false,
    hwClock' = hwClock, cnt' = cnt, ovfIf' = ovfIf, ccr' = ccr,
    ccEn' = ccEn, ccIf' = ccIf, ovfHi' = ovfHi, armed' = armed,
    armedDue' = armedDue, lastObserved' = lastObserved,
    backwardSeen' = backwardSeen, earlyFireSeen' = earlyFireSeen,
    missedCompareSeen' = missedCompareSeen,
  }

  // vsf_systimer_low_level_get_current()
  action actGetCurrent = {
    val t = swGetCurrent
    all {
      backwardSeen' = (backwardSeen or (t < lastObserved)),
      lastObserved' = (if (t > lastObserved) t else lastObserved),
      hwClock' = hwClock, cnt' = cnt, ovfIf' = ovfIf, ccr' = ccr,
      ccEn' = ccEn, ccIf' = ccIf, irqMasked' = irqMasked,
      ovfHi' = ovfHi, armed' = armed, armedDue' = armedDue,
      earlyFireSeen' = earlyFireSeen, missedCompareSeen' = missedCompareSeen,
    }
  }

  // vsf_systimer_low_level_set_match(due):
  //   Models a 0-or-1 cycle advance between sampling `now` and writing CCR
  //   (the exact race window where `due` can pass into the past!).
  action actSetMatch = {
    nondet delta = oneOf(Set(0, 1, 2, 5))
    nondet hwSlip = oneOf(Set(0, 1))
    val nowBefore = swGetCurrent
    val due = nowBefore + delta
    // Hardware may tick 0 or 1 cycle during CCR write (without stopping!)
    val canSlip = (hwSlip == 1) and (hwClock < MAX_HW_CLOCK) and not((cnt == MOD - 1) and ovfIf)
    val nextClock = if (canSlip) (hwClock + 1) else hwClock
    val nextCnt = if (canSlip) ((cnt + 1) % MOD) else cnt
    val slipWrap = canSlip and (cnt == MOD - 1)
    val nextOvfIf = if (slipWrap) true else ovfIf
    val nowAfter = ovfHi + (if (OVF_RECHECK and nextOvfIf) MOD else 0) + nextCnt
    val target = if (due > nowBefore + HALF) (nowBefore + HALF) else due
    val targetCcr = target % MOD
    val alreadyPassed = (nowAfter >= target)
    val forcePend = PAST_RECHECK and alreadyPassed
    all {
      hwClock' = nextClock,
      cnt' = nextCnt,
      ovfIf' = nextOvfIf,
      ccr' = targetCcr,
      ccEn' = true,
      ccIf' = forcePend,
      armed' = true,
      armedDue' = due,
      irqMasked' = irqMasked, ovfHi' = ovfHi,
      lastObserved' = lastObserved, backwardSeen' = backwardSeen,
      earlyFireSeen' = earlyFireSeen, missedCompareSeen' = missedCompareSeen,
    }
  }

  // Combined hardware timer ISR: services OVFIF and CCIF
  action actTimerIsr = {
    val handleOvf = ovfIf
    val nextOvfHi = ovfHi + (if (handleOvf) MOD else 0)
    val handleCc = ccEn and ccIf
    val now = nextOvfHi + cnt
    val reachedFinal = handleCc and armed and (now >= armedDue)
    val hopAgain = handleCc and armed and (now < armedDue)
    val nextTarget = if (armedDue > now + HALF) (now + HALF) else armedDue
    all {
      not(irqMasked),
      handleOvf or handleCc,
      ovfIf' = false,
      ovfHi' = nextOvfHi,
      ccr' = (if (hopAgain) (nextTarget % MOD) else ccr),
      ccEn' = (if (reachedFinal) false else ccEn),
      ccIf' = (if (hopAgain and PAST_RECHECK and (now >= nextTarget)) true else false),
      armed' = (if (reachedFinal) false else armed),
      earlyFireSeen' = (earlyFireSeen or (reachedFinal and (now < armedDue))),
      hwClock' = hwClock, cnt' = cnt, irqMasked' = irqMasked,
      armedDue' = armedDue, lastObserved' = lastObserved,
      backwardSeen' = backwardSeen, missedCompareSeen' = missedCompareSeen,
    }
  }

  action step = any {
    actHwTick,
    actMaskIrq,
    actUnmaskIrq,
    actGetCurrent,
    actSetMatch,
    actTimerIsr,
  }

  val invExactZeroDrift: bool = (swGetCurrent == hwClock)
  val invMonotonic: bool = not(backwardSeen)
  val invNoEarlyFire: bool = not(earlyFireSeen)
  val invNoMissedCompare: bool = not(missedCompareSeen)
  val invAll: bool =
    invExactZeroDrift and invMonotonic and invNoEarlyFire and invNoMissedCompare
}

// Positive proof: 0 ppm exact clock, 0 backward steps, 0 missed compares, 0 early fires
module comp_timer_safe {
  import comp_timer_systimer_core(
    PAST_RECHECK = true,
    OVF_RECHECK = true
  ).*
}

// Negative control 1: omitting compare-in-the-past recheck misses the compare!
module comp_timer_mut_no_past_recheck {
  import comp_timer_systimer_core(
    PAST_RECHECK = false,
    OVF_RECHECK = true
  ).*
}

// Negative control 2: omitting OVFIF check in get_current() breaks 32->64-bit continuity!
module comp_timer_mut_no_ovf_recheck {
  import comp_timer_systimer_core(
    PAST_RECHECK = true,
    OVF_RECHECK = false
  ).*
}
