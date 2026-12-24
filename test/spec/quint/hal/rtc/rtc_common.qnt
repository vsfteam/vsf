// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_rtc_fixed", "main": "rtc_fixed", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 20"}, {"id": "hal_rtc_prefix", "main": "rtc_common_spec", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 20"}, {"id": "hal_rtc_mut1_mday_32", "main": "rtc_mut1_mday_32", "expect": "violation", "invariants": ["invMdayDomain"], "source": "verification_records.md 记录 20"}, {"id": "hal_rtc_mut2_year_split_1970", "main": "rtc_mut2_year_split_1970", "expect": "violation", "invariants": ["invValidYearSplit"], "source": "verification_records.md 记录 20"}]}
module rtc_common_core {
  const MODE: str
  const MUT_ID: int

  // 字段测试域：每个字段含合法边界与越界一档
  var fSec: int
  var fMin: int
  var fHour: int
  var fMday: int
  var fWday: int
  var fMon: int
  var fYear: int

  var cAccept: bool
  var cEpochAccept: bool
  var tmplAccept: bool

  pure val SECS: Set[int] = Set(0, 59, 60)
  pure val MINS: Set[int] = Set(0, 59, 60)
  pure val HOURS: Set[int] = Set(0, 23, 24)
  pure val MDAYS: Set[int] = Set(0, 1, 31, 32)
  pure val WDAYS: Set[int] = Set(0, 1, 7, 8)
  pure val MONS: Set[int] = Set(0, 1, 12, 13)
  pure val YEARS: Set[int] = Set(1899, 1900, 1969, 1970)

  action init = {
    nondet s = oneOf(SECS)
    nondet m = oneOf(MINS)
    nondet h = oneOf(HOURS)
    nondet d = oneOf(MDAYS)
    nondet w = oneOf(WDAYS)
    nondet mo = oneOf(MONS)
    nondet y = oneOf(YEARS)
    all {
      fSec' = s,
      fMin' = m,
      fHour' = h,
      fMday' = d,
      fWday' = w,
      fMon' = mo,
      fYear' = y,
      cAccept' = cIsValidYear(s, m, h, d, w, mo, y),
      cEpochAccept' = cIsEpoch(s, m, h, d, w, mo, y),
      tmplAccept' = tmplValid(s, m, h, d, w, mo, y),
    }
  }

  // [C:rtc_common.c:142-169] _vsf_rtc_is_valid（现行实现；fixed 按模板改 wday∈[1-7]）
  pure def cIsValid(s: int, m: int, h: int, d: int, w: int, mo: int, y: int): bool =
    (s <= 59)
    and (m <= 59)
    and (h <= 23)
    and ((d >= 1) and (d <= 31))
    and (if (MODE == "fixed") ((w >= 1) and (w <= 7)) else (w <= 6))
    and ((mo >= 1) and (mo <= 12))
    and (y >= 1900)

  // [C:rtc_common.c:171-180] vsf_rtc_tm_is_valid
  pure def cIsValidYear(s: int, m: int, h: int, d: int, w: int, mo: int, y: int): bool =
    if (y < 1900) false
    else if (MUT_ID == 2) (y >= 1970 and cIsValid(s, m, h, d, w, mo, y))
    else if (MUT_ID == 1) (cIsValid(s, m, h, d + 1, w, mo, y))
    else cIsValid(s, m, h, d, w, mo, y)

  // [C:rtc_common.c:182-191] vsf_rtc_tm_is_epoch_time
  pure def cIsEpoch(s: int, m: int, h: int, d: int, w: int, mo: int, y: int): bool =
    if (y < 1970) false
    else cIsValid(s, m, h, d, w, mo, y)

  // [vsf_template_rtc.h:289-298] tm_wday ∈ [1-7]（星期日=1 … 星期六=7）模板契约
  pure def tmplValid(s: int, m: int, h: int, d: int, w: int, mo: int, y: int): bool =
    (s <= 59)
    and (m <= 59)
    and (h <= 23)
    and ((d >= 1) and (d <= 31))
    and ((w >= 1) and (w <= 7))
    and ((mo >= 1) and (mo <= 12))
    and (y >= 1900)

  action step = all {
    fSec' = fSec, fMin' = fMin, fHour' = fHour, fMday' = fMday,
    fWday' = fWday, fMon' = fMon, fYear' = fYear,
    cAccept' = cAccept, cEpochAccept' = cEpochAccept, tmplAccept' = tmplAccept,
  }

  // [RTC-R1] 现行校验接受域必须是模板契约域的子集（tm_wday∈[1-7]，rtc_common.c:158 用 wday<=6）
  invariant invAcceptedSubsetTemplate =
    (cAccept implies tmplAccept)
  // [RTC-R2] 模板契约域必须是现行校验接受域的子集（tm_wday==7 星期六被误拒）
  invariant invTemplateSubsetAccepted =
    (tmplAccept implies cAccept)
  // [RTC-R3] epoch 门与 is_valid 的结构一致性（共享 _vsf_rtc_is_valid，仅年界不同）
  invariant invEpochGateSplit =
    (cEpochAccept iff (cAccept and fYear >= 1970))
    or (cEpochAccept == false and fYear < 1970 and cAccept == cIsValid(fSec, fMin, fHour, fMday, fWday, fMon, fYear))
  // [RTC-R4] mday 上界 31（mut1 捕获点）
  invariant invMdayDomain = (cAccept implies (fMday >= 1 and fMday <= 31))
  // [RTC-R5] is_valid 与 epoch_time 仅年界不同：1900..1969 的模板合法值必须通过 is_valid（mut2 捕获点）
  invariant invValidYearSplit =
    ((fYear >= 1900) and (fYear < 1970) and tmplValid(fSec, fMin, fHour, fMday, fWday, fMon, fYear)) implies cAccept

  invariant invInductive =
    invAcceptedSubsetTemplate
    and invTemplateSubsetAccepted
    and invEpochGateSplit
    and invMdayDomain
    and invValidYearSplit

  // [WIT-RTC-1] 见证：合法 datetime（模板域内）可达
  invariant noWitRtcValid = not(tmplAccept)
  // [WIT-RTC-2] 见证：epoch 域内合法值可达
  invariant noWitRtcEpoch = not(cEpochAccept)
}

module rtc_common_spec {
  import rtc_common_core(MODE = "current_legacy", MUT_ID = 0).*
}

module rtc_fixed {
  import rtc_common_core(MODE = "fixed", MUT_ID = 0).*
}

module rtc_mut1_mday_32 {
  import rtc_common_core(MODE = "fixed", MUT_ID = 1).*
}

module rtc_mut2_year_split_1970 {
  import rtc_common_core(MODE = "fixed", MUT_ID = 2).*
}
