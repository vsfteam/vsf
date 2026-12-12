module rtc_common_state_count {
  import rtc_common_core(MODE = "current_legacy", MUT_ID = 0).* from "./rtc_common"

  // 不变式域全枚举：7 字段测试域全组合
  action initAllInv = {
    nondet s = oneOf(SECS)
    nondet m = oneOf(MINS)
    nondet h = oneOf(HOURS)
    nondet d = oneOf(MDAYS)
    nondet w = oneOf(WDAYS)
    nondet mo = oneOf(MONS)
    nondet y = oneOf(YEARS)
    all {
      fSec' = s, fMin' = m, fHour' = h, fMday' = d,
      fWday' = w, fMon' = mo, fYear' = y,
      cAccept' = cIsValidYear(s, m, h, d, w, mo, y),
      cEpochAccept' = cIsEpoch(s, m, h, d, w, mo, y),
      tmplAccept' = tmplValid(s, m, h, d, w, mo, y),
    }
  }

  // 计数探针 A：现行 is_valid 接受集
  action initAcceptedC = {
    nondet s = oneOf(SECS)
    nondet m = oneOf(MINS)
    nondet h = oneOf(HOURS)
    nondet d = oneOf(MDAYS)
    nondet w = oneOf(WDAYS)
    nondet mo = oneOf(MONS)
    nondet y = oneOf(YEARS)
    all {
      fSec' = s, fMin' = m, fHour' = h, fMday' = d,
      fWday' = w, fMon' = mo, fYear' = y,
      cAccept' = true,
      cEpochAccept' = false,
      tmplAccept' = tmplValid(s, m, h, d, w, mo, y),
      cIsValidYear(s, m, h, d, w, mo, y),
    }
  }

  // 计数探针 B：模板契约接受集
  action initAcceptedTmpl = {
    nondet s = oneOf(SECS)
    nondet m = oneOf(MINS)
    nondet h = oneOf(HOURS)
    nondet d = oneOf(MDAYS)
    nondet w = oneOf(WDAYS)
    nondet mo = oneOf(MONS)
    nondet y = oneOf(YEARS)
    all {
      fSec' = s, fMin' = m, fHour' = h, fMday' = d,
      fWday' = w, fMon' = mo, fYear' = y,
      cAccept' = cIsValidYear(s, m, h, d, w, mo, y),
      cEpochAccept' = false,
      tmplAccept' = true,
      tmplValid(s, m, h, d, w, mo, y),
    }
  }

  action stepNoop = all {
    fSec' = fSec, fMin' = fMin, fHour' = fHour, fMday' = fMday,
    fWday' = fWday, fMon' = fMon, fYear' = fYear,
    cAccept' = cAccept, cEpochAccept' = cEpochAccept, tmplAccept' = tmplAccept,
  }

  invariant invTypeOk =
    fSec.in(SECS) and fMin.in(MINS) and fHour.in(HOURS) and fMday.in(MDAYS)
    and fWday.in(WDAYS) and fMon.in(MONS) and fYear.in(YEARS)
}
