// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_timer_gpio_pwm_single", "main": "vsf_timer_gpio_single_pwm", "expect": "pass", "init": "init", "step": "step", "invariants": ["invSinglePwm"], "backend": "tlc", "source": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "smoke": true}, {"id": "hal_timer_gpio_pwm_m_zero_duty", "main": "vsf_timer_gpio_single_pwm_m_zero_duty", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSinglePwm"], "backend": "tlc", "source": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "smoke": true}, {"id": "hal_timer_gpio_pwm_m_disable_keep", "main": "vsf_timer_gpio_single_pwm_m_disable_keep", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSinglePwm"], "backend": "tlc", "source": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "smoke": true}, {"id": "hal_timer_gpio_pwm_multi", "main": "vsf_timer_gpio_multi_pwm", "expect": "pass", "init": "init", "step": "step", "invariants": ["invMultiPwm"], "backend": "tlc", "source": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "smoke": true}, {"id": "hal_timer_gpio_pwm_m_multi_drop_pin", "main": "vsf_timer_gpio_multi_pwm_m_drop_pin", "expect": "violation", "init": "init", "step": "step", "invariants": ["invMultiPwm"], "backend": "tlc", "source": "source/hal/driver/vsf/pwm/timer_gpio/vsf_timer_gpio_pwm.c", "smoke": true}]}
module vsf_timer_gpio_single_pwm_core {
  const MODE: str

  pure val PERIOD_VALS = Set(0, 4)
  pure val PULSE_VALS = Set(0, 1, 3, 4)

  var sLife: str
  var sEnabled: bool
  var sReverse: bool
  var sTimerEnabled: bool
  var sTimerStarted: bool
  var sUpdateEdge: bool
  var sPeriod: int
  var sPulse: int
  var sPeriodShadow: int
  var sPulseShadow: int
  var sTimerPeriod: int
  var sPin: bool

  action init = all {
    sLife' = "uninit",
    sEnabled' = false,
    sReverse' = false,
    sTimerEnabled' = false,
    sTimerStarted' = false,
    sUpdateEdge' = false,
    sPeriod' = 0,
    sPulse' = 0,
    sPeriodShadow' = 0,
    sPulseShadow' = 0,
    sTimerPeriod' = 0,
    sPin' = false,
  }

  action singleInit(rev: bool): bool = all {
    sLife == "uninit",
    sLife' = "inited",
    sEnabled' = false,
    sReverse' = rev,
    sTimerEnabled' = false,
    sTimerStarted' = false,
    sUpdateEdge' = false,
    sPeriod' = 0,
    sPulse' = 0,
    sPeriodShadow' = 0,
    sPulseShadow' = 0,
    sTimerPeriod' = 0,
    sPin' = rev,
  }

  action singleFini: bool = all {
    sLife == "inited",
    sLife' = "uninit",
    sEnabled' = false,
    sReverse' = sReverse,
    sTimerEnabled' = false,
    sTimerStarted' = false,
    sUpdateEdge' = false,
    sPeriod' = 0,
    sPulse' = 0,
    sPeriodShadow' = 0,
    sPulseShadow' = 0,
    sTimerPeriod' = 0,
    sPin' = sPin,
  }

  action singleApplyUpdate(p: int, d: int): bool =
    val isZero = (p == 0 or d == 0)
    val isFull = (p > 0 and d >= p)
    if (MODE == "mut_zero_duty_arm") {
      if (p == d) all {
        sUpdateEdge' = false,
        sPulseShadow' = d,
        sPeriodShadow' = p,
        sPin' = if (p > 0) not(sReverse) else sReverse,
        sTimerPeriod' = 0,
        sTimerStarted' = false,
      } else all {
        sUpdateEdge' = false,
        sPulseShadow' = d,
        sPeriodShadow' = p,
        sPin' = sReverse,
        sTimerPeriod' = d,
        sTimerStarted' = true,
      }
    } else if (isZero) all {
      sUpdateEdge' = false,
      sPulseShadow' = d,
      sPeriodShadow' = p,
      sPin' = sReverse,
      sTimerPeriod' = 0,
      sTimerStarted' = false,
    } else if (isFull) all {
      sUpdateEdge' = false,
      sPulseShadow' = d,
      sPeriodShadow' = p,
      sPin' = not(sReverse),
      sTimerPeriod' = 0,
      sTimerStarted' = false,
    } else all {
      sUpdateEdge' = false,
      sPulseShadow' = d,
      sPeriodShadow' = p,
      sPin' = sReverse,
      sTimerPeriod' = d,
      sTimerStarted' = true,
    }

  action singleEnable: bool = all {
    sLife == "inited",
    not(sEnabled),
    sLife' = sLife,
    sEnabled' = true,
    sReverse' = sReverse,
    sTimerEnabled' = true,
    sPeriod' = sPeriod,
    sPulse' = sPulse,
    singleApplyUpdate(sPeriod, sPulse),
  }

  action singleDisable: bool = all {
    sLife == "inited",
    sEnabled,
    sLife' = sLife,
    sEnabled' = false,
    sReverse' = sReverse,
    sTimerEnabled' = if (MODE == "mut_disable_keep_timer") sTimerEnabled else false,
    sTimerStarted' = if (MODE == "mut_disable_keep_timer") sTimerStarted else false,
    sUpdateEdge' = if (MODE == "mut_disable_keep_timer") sUpdateEdge else false,
    sPeriod' = sPeriod,
    sPulse' = sPulse,
    sPeriodShadow' = sPeriodShadow,
    sPulseShadow' = sPulseShadow,
    sTimerPeriod' = sTimerPeriod,
    sPin' = sPin,
  }

  action singleSet(p: int, d: int): bool = all {
    sLife == "inited",
    d <= p,
    sLife' = sLife,
    sEnabled' = sEnabled,
    sReverse' = sReverse,
    sTimerEnabled' = sTimerEnabled,
    sPeriod' = p,
    sPulse' = d,
    if (sEnabled and not(sTimerStarted)) {
      singleApplyUpdate(p, d)
    } else all {
      sUpdateEdge' = sUpdateEdge,
      sPeriodShadow' = sPeriodShadow,
      sPulseShadow' = sPulseShadow,
      sTimerPeriod' = sTimerPeriod,
      sTimerStarted' = sTimerStarted,
      sPin' = sPin,
    },
  }

  action singleIsrTick: bool = all {
    sLife == "inited",
    sEnabled,
    sTimerStarted,
    sLife' = sLife,
    sEnabled' = sEnabled,
    sReverse' = sReverse,
    sTimerEnabled' = sTimerEnabled,
    sPeriod' = sPeriod,
    sPulse' = sPulse,
    if (sUpdateEdge or sPeriodShadow <= sPulseShadow) {
      singleApplyUpdate(sPeriod, sPulse)
    } else all {
      sTimerStarted' = true,
      sUpdateEdge' = true,
      sPeriodShadow' = sPeriodShadow,
      sPulseShadow' = sPulseShadow,
      sTimerPeriod' = sPeriodShadow - sPulseShadow,
      sPin' = not(sReverse),
    },
  }

  action step = any {
    nondet rev = oneOf(Set(false, true))
    singleInit(rev),
    nondet p = oneOf(PERIOD_VALS)
    nondet d = oneOf(PULSE_VALS)
    singleSet(p, d),
    singleEnable,
    singleIsrTick,
    singleDisable,
    singleFini,
  }

  val invSingleLifecycle = all {
    sEnabled implies (sLife == "inited" and sTimerEnabled),
    not(sEnabled) implies (not(sTimerStarted) and not(sTimerEnabled)),
    sTimerStarted implies (sEnabled and sPulseShadow > 0 and sPulseShadow < sPeriodShadow and sTimerPeriod > 0),
  }

  val invSingleWaveform = all {
    (sEnabled and sPulseShadow == 0) implies
      (not(sTimerStarted) and sTimerPeriod == 0 and sPin == sReverse),
    (sEnabled and sPeriodShadow > 0 and sPulseShadow >= sPeriodShadow) implies
      (not(sTimerStarted) and sTimerPeriod == 0 and sPin == not(sReverse)),
    (sEnabled and sTimerStarted and not(sUpdateEdge)) implies
      (sTimerPeriod == sPulseShadow and sPin == sReverse),
    (sEnabled and sTimerStarted and sUpdateEdge) implies
      (sTimerPeriod == sPeriodShadow - sPulseShadow and sPin == not(sReverse)),
  }

  val invSinglePwm = all {
    invSingleLifecycle,
    invSingleWaveform,
  }
}

module vsf_timer_gpio_multi_pwm_core {
  const MODE: str

  pure val PERIOD_VALS = Set(0, 3)
  pure val PULSE_VALS = Set(0, 1, 2, 3)

  var mLife: str
  var mEnabled: bool
  var mTimerEnabled: bool
  var mPeriod: int
  var mCurPulse: int
  var mTimerPeriod: int
  var mPulse0: int
  var mPulse1: int
  var mShadow0: int
  var mShadow1: int
  var mRev0: bool
  var mRev1: bool
  var mPin0: bool
  var mPin1: bool

  pure def minEdge(cur: int, p: int, s0: int, s1: int): int =
    val c0 = if (s0 > cur and s0 < p) s0 else p
    val c1 = if (s1 > cur and s1 < p) s1 else p
    if (c0 < c1) c0 else c1

  action init = all {
    mLife' = "uninit",
    mEnabled' = false,
    mTimerEnabled' = false,
    mPeriod' = 0,
    mCurPulse' = 0,
    mTimerPeriod' = 0,
    mPulse0' = 0,
    mPulse1' = 0,
    mShadow0' = 0,
    mShadow1' = 0,
    mRev0' = false,
    mRev1' = false,
    mPin0' = false,
    mPin1' = false,
  }

  action multiInit(r0: bool, r1: bool): bool = all {
    mLife == "uninit",
    mLife' = "inited",
    mEnabled' = false,
    mTimerEnabled' = false,
    mPeriod' = 0,
    mCurPulse' = 0,
    mTimerPeriod' = 0,
    mPulse0' = 0,
    mPulse1' = 0,
    mShadow0' = 0,
    mShadow1' = 0,
    mRev0' = r0,
    mRev1' = r1,
    mPin0' = r0,
    mPin1' = r1,
  }

  action multiStepIsr(p: int, p0: int, p1: int, curIn: int): bool =
    val isCycleStart = (curIn == 0 or curIn >= p)
    val cur = if (isCycleStart) 0 else curIn
    val sh0 = if (isCycleStart) (if (p > 0) p0 else 0) else mShadow0
    val sh1 = if (isCycleStart) (if (p > 0) p1 else 0) else mShadow1
    val act0 = if (MODE == "mut_multi_drop_pin_off" and not(isCycleStart)) (p > 0 and sh0 > 0) else (p > 0 and sh0 > cur)
    val act1 = (p > 0 and sh1 > cur)
    val nextP = if (p == 0) 0 else minEdge(cur, p, sh0, sh1)
    all {
      mShadow0' = sh0,
      mShadow1' = sh1,
      mPin0' = if (act0) not(mRev0) else mRev0,
      mPin1' = if (act1) not(mRev1) else mRev1,
      mCurPulse' = if (p == 0) 0 else nextP,
      mTimerPeriod' = if (p == 0) 0 else (nextP - cur),
    }

  action multiEnable: bool = all {
    mLife == "inited",
    not(mEnabled),
    mLife' = mLife,
    mEnabled' = true,
    mTimerEnabled' = true,
    mPeriod' = mPeriod,
    mPulse0' = mPulse0,
    mPulse1' = mPulse1,
    mRev0' = mRev0,
    mRev1' = mRev1,
    multiStepIsr(mPeriod, mPulse0, mPulse1, 0),
  }

  action multiDisable: bool = all {
    mLife == "inited",
    mEnabled,
    mLife' = mLife,
    mEnabled' = false,
    mTimerEnabled' = false,
    mPeriod' = mPeriod,
    mCurPulse' = 0,
    mTimerPeriod' = 0,
    mPulse0' = mPulse0,
    mPulse1' = mPulse1,
    mShadow0' = mShadow0,
    mShadow1' = mShadow1,
    mRev0' = mRev0,
    mRev1' = mRev1,
    mPin0' = mPin0,
    mPin1' = mPin1,
  }

  action multiFini: bool = all {
    mLife == "inited",
    mLife' = "uninit",
    mEnabled' = false,
    mTimerEnabled' = false,
    mPeriod' = 0,
    mCurPulse' = 0,
    mTimerPeriod' = 0,
    mPulse0' = 0,
    mPulse1' = 0,
    mShadow0' = 0,
    mShadow1' = 0,
    mRev0' = mRev0,
    mRev1' = mRev1,
    mPin0' = mPin0,
    mPin1' = mPin1,
  }

  action multiSet(ch: int, p: int, d: int): bool = all {
    mLife == "inited",
    ch == 0 or ch == 1,
    d <= p,
    (mPeriod == 0 or p == mPeriod),
    val nextP0 = if (ch == 0) d else mPulse0
    val nextP1 = if (ch == 1) d else mPulse1
    all {
      mLife' = mLife,
      mEnabled' = mEnabled,
      mTimerEnabled' = mTimerEnabled,
      mPeriod' = p,
      mPulse0' = nextP0,
      mPulse1' = nextP1,
      mRev0' = mRev0,
      mRev1' = mRev1,
      if (mEnabled and mCurPulse == 0 and p > 0) {
        multiStepIsr(p, nextP0, nextP1, 0)
      } else all {
        mCurPulse' = mCurPulse,
        mTimerPeriod' = mTimerPeriod,
        mShadow0' = mShadow0,
        mShadow1' = mShadow1,
        mPin0' = mPin0,
        mPin1' = mPin1,
      },
    },
  }

  action multiIsrTick: bool = all {
    mLife == "inited",
    mEnabled,
    mPeriod > 0,
    mLife' = mLife,
    mEnabled' = mEnabled,
    mTimerEnabled' = mTimerEnabled,
    mPeriod' = mPeriod,
    mPulse0' = mPulse0,
    mPulse1' = mPulse1,
    mRev0' = mRev0,
    mRev1' = mRev1,
    multiStepIsr(mPeriod, mPulse0, mPulse1, mCurPulse),
  }

  action step = any {
    nondet r0 = oneOf(Set(false, true))
    nondet r1 = oneOf(Set(false, true))
    multiInit(r0, r1),
    nondet ch = oneOf(Set(0, 1))
    nondet mp = oneOf(PERIOD_VALS)
    nondet md = oneOf(PULSE_VALS)
    multiSet(ch, mp, md),
    multiEnable,
    multiIsrTick,
    multiDisable,
    multiFini,
  }

  val invMultiLifecycle = all {
    mEnabled implies (mLife == "inited" and mTimerEnabled),
    not(mEnabled) implies (not(mTimerEnabled) and mCurPulse == 0),
    (mEnabled and mPeriod == 0) implies
      (mCurPulse == 0 and mTimerPeriod == 0 and mPin0 == mRev0 and mPin1 == mRev1),
    (mEnabled and mPeriod > 0) implies
      (mCurPulse > 0 and mCurPulse <= mPeriod and mTimerPeriod > 0 and mTimerPeriod <= mPeriod),
  }

  val invMultiPinSchedule =
    (mEnabled and mPeriod > 0 and mCurPulse > 0) implies all {
      mPin0 == (if (mShadow0 >= mCurPulse) not(mRev0) else mRev0),
      mPin1 == (if (mShadow1 >= mCurPulse) not(mRev1) else mRev1),
    }

  val invMultiPwm = all {
    invMultiLifecycle,
    invMultiPinSchedule,
  }
}

module vsf_timer_gpio_single_pwm {
  import vsf_timer_gpio_single_pwm_core(MODE = "fixed").*
}

module vsf_timer_gpio_single_pwm_m_zero_duty {
  import vsf_timer_gpio_single_pwm_core(MODE = "mut_zero_duty_arm").*
}

module vsf_timer_gpio_single_pwm_m_disable_keep {
  import vsf_timer_gpio_single_pwm_core(MODE = "mut_disable_keep_timer").*
}

module vsf_timer_gpio_multi_pwm {
  import vsf_timer_gpio_multi_pwm_core(MODE = "fixed").*
}

module vsf_timer_gpio_multi_pwm_m_drop_pin {
  import vsf_timer_gpio_multi_pwm_core(MODE = "mut_multi_drop_pin_off").*
}
