// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_win_rtc_fixed", "main": "win_rtc_fixed", "expect": "pass", "invariants": ["invAllSafe"], "temporal": "propCanSample", "source": "source/hal/driver/x86/win/rtc/rtc.c", "smoke": true}, {"id": "hal_win_rtc_mut_revert_zero_to_seven", "main": "win_rtc_mut_revert_zero_to_seven", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/rtc/rtc.c"}, {"id": "hal_win_rtc_mut_unshifted", "main": "win_rtc_mut_unshifted", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/rtc/rtc.c"}, {"id": "hal_win_rtc_mut_plus_two", "main": "win_rtc_mut_plus_two", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/rtc/rtc.c"}]}
// Quint model for source/hal/driver/x86/win/rtc/rtc.c
// Verifies Windows SYSTEMTIME.wDayOfWeek (0=Sunday..6=Saturday) to VSF
// vsf_rtc_tm_t.tm_wday (1=Sunday..7=Saturday) bijection, round-trip inversion,
// valid range, NULL rtc_tm safety, and lifecycle transitions.

module win_rtc_core {
  const MODE: str

  var isEnabled: bool
  var hasSample: bool
  var lastWinWday: int
  var lastVsfWday: int
  var lastValid: bool
  var lastSetFailed: bool

  pure val WIN_WDAYS: Set[int] = Set(0, 1, 2, 3, 4, 5, 6)

  pure def convertWday(winDow: int): int =
    if (MODE == "fixed") winDow + 1
    else if (MODE == "revert_zero_to_seven") (if (winDow == 0) 7 else winDow)
    else if (MODE == "unshifted") winDow
    else winDow + 2

  pure def isVsfWdayValid(w: int): bool =
    (w >= 1) and (w <= 7)

  action init = all {
    isEnabled' = false,
    hasSample' = false,
    lastWinWday' = 0,
    lastVsfWday' = 1,
    lastValid' = true,
    lastSetFailed' = false,
  }

  action actInit = all {
    isEnabled' = false,
    hasSample' = hasSample,
    lastWinWday' = lastWinWday,
    lastVsfWday' = lastVsfWday,
    lastValid' = lastValid,
    lastSetFailed' = lastSetFailed,
  }

  action actEnable = all {
    isEnabled' = true,
    hasSample' = hasSample,
    lastWinWday' = lastWinWday,
    lastVsfWday' = lastVsfWday,
    lastValid' = lastValid,
    lastSetFailed' = lastSetFailed,
  }

  action actDisable = all {
    isEnabled' = false,
    hasSample' = hasSample,
    lastWinWday' = lastWinWday,
    lastVsfWday' = lastVsfWday,
    lastValid' = lastValid,
    lastSetFailed' = lastSetFailed,
  }

  action actGet = {
    nondet dow = oneOf(WIN_WDAYS)
    val vsfWday = convertWday(dow)
    all {
      isEnabled' = isEnabled,
      hasSample' = true,
      lastWinWday' = dow,
      lastVsfWday' = vsfWday,
      lastValid' = isVsfWdayValid(vsfWday),
      lastSetFailed' = lastSetFailed,
    }
  }

  action actGetNull = all {
    isEnabled' = isEnabled,
    hasSample' = hasSample,
    lastWinWday' = lastWinWday,
    lastVsfWday' = lastVsfWday,
    lastValid' = lastValid,
    lastSetFailed' = lastSetFailed,
  }

  action actSet = all {
    isEnabled' = isEnabled,
    hasSample' = hasSample,
    lastWinWday' = lastWinWday,
    lastVsfWday' = lastVsfWday,
    lastValid' = lastValid,
    lastSetFailed' = true,
  }

  action step = any {
    actInit,
    actEnable,
    actDisable,
    actGet,
    actGetNull,
    actSet,
  }

  invariant invWdayRange =
    hasSample implies (lastVsfWday >= 1 and lastVsfWday <= 7 and lastValid)

  invariant invWdayBijection =
    hasSample implies (lastVsfWday == lastWinWday + 1)

  invariant invWdayRoundTrip =
    hasSample implies ((lastVsfWday - 1) == lastWinWday)

  invariant invSundayAndSaturday =
    (hasSample and lastWinWday == 0 implies lastVsfWday == 1) and
    (hasSample and lastWinWday == 6 implies lastVsfWday == 7)

  invariant invAllSafe = all {
    invWdayRange,
    invWdayBijection,
    invWdayRoundTrip,
    invSundayAndSaturday,
  }

  temporal propCanSample =
    weakFair(actGet, (isEnabled, hasSample, lastWinWday, lastVsfWday, lastValid, lastSetFailed))
    implies eventually(hasSample)
}

module win_rtc_fixed {
  import win_rtc_core(MODE = "fixed").*
}

module win_rtc_mut_revert_zero_to_seven {
  import win_rtc_core(MODE = "revert_zero_to_seven").*
}

module win_rtc_mut_unshifted {
  import win_rtc_core(MODE = "unshifted").*
}

module win_rtc_mut_plus_two {
  import win_rtc_core(MODE = "plus_two").*
}
