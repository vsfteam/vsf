// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_sdio_probe_fixed_sdv2", "main": "sdio_probe_fixed_sdv2", "expect": "pass", "invariants": ["invAllProbeSafe"], "temporal": "propProbeTerminates", "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_fixed_sdv1", "main": "sdio_probe_fixed_sdv1", "expect": "pass", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_fixed_mmc", "main": "sdio_probe_fixed_mmc", "expect": "pass", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_current_sdv2", "main": "sdio_probe_current_sdv2", "expect": "violation", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_current_mmc_cmd8", "main": "sdio_probe_current_mmc_cmd8", "expect": "violation", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_current_mmc_select", "main": "sdio_probe_current_mmc_select", "expect": "violation", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_current_sd_8bit", "main": "sdio_probe_current_sd_8bit", "expect": "violation", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_mut1_mmc_cmd0", "main": "sdio_probe_mut1_mmc_cmd0", "expect": "violation", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}, {"id": "hal_sdio_probe_mut2_acmd_no_cmd55", "main": "sdio_probe_mut2_acmd_no_cmd55", "expect": "violation", "invariants": ["invAllProbeSafe"], "source": "verification_records.md 记录 6"}]}
module sdio_probe_core {
  const MODE: str          // "current" (sdio_probe.c @ legacy) | "fixed"
  const CARD_TYPE: str     // "sd_v2" | "sd_v1" | "mmc" | "mmc_after_acmd41"
  const REQ_BUS_WIDTH: int // 1 | 4 | 8
  const ALLOW_SPURIOUS_IRQ: bool
  const ALLOW_REPROBE: bool
  const MUT_ID: int

  pure val MAX_RETRY = 2

  // State IDs matching vsf_sdio_probe_state_t (sdio_probe.c:53-78)
  pure val ST_APP_CMD = 0
  pure val ST_GO_IDLE = 1
  pure val ST_SEND_IF_COND = 2
  pure val ST_SEND_OP_COND_APP = 3
  pure val ST_SEND_OP_COND = 4
  pure val ST_SEND_OP_COND_DONE = 5
  pure val ST_MMC_GO_IDLE = 6
  pure val ST_MMC_SEND_OP_COND = 7
  pure val ST_MMC_SEND_OP_COND_DONE = 8
  pure val ST_ALL_SEND_CID = 9
  pure val ST_RELATIVE_ADDR = 10
  pure val ST_SEND_CSD = 11
  pure val ST_SET_DSR = 12
  pure val ST_SELECT_CARD = 13
  pure val ST_SET_BUS_WIDTH = 14
  pure val ST_SET_BUS_WIDTH_DONE = 15
  pure val ST_SET_BLOCK_LEN = 16
  pure val ST_DONE = 17

  var started: bool
  var result: str          // "idle" | "ongoing" | "done" | "fail"
  var st: int              // 0..17
  var version: str         // "none" | "sd_v1" | "sd_v2" | "mmc"
  var isAppCmd: bool
  var isRespR1: bool
  var isToRetry: bool
  var isToIgnoreFail: bool
  var r1MaskHasTran: bool  // models stale R1_CUR_STATE(TRAN) bit in r1_expected_card_status_mask
  var delayPending: bool
  var inflightCmd: str     // "none" | "CMD0" | "CMD8" | "CMD55" | "ACMD41" | "CMD1" | "CMD2" | "CMD3" | "CMD9" | "CMD4" | "CMD7" | "ACMD6" | "CMD16"
  var prevCmdWasApp: bool  // card's APP_CMD latch
  var retryCnt: int
  var reprobeCount: int

  // Bug latches
  var mmcCmd0ResetBug: bool
  var acmdWithoutCmd55Bug: bool
  var staleR1MaskBug: bool
  var sd8BitBusBug: bool
  var spuriousIrqBug: bool
  var sdv1MmcCmd8AbortBug: bool
  var unboundedRetryBug: bool

  action init = all {
    started' = false,
    result' = "idle",
    st' = ST_GO_IDLE,
    version' = "none",
    isAppCmd' = false,
    isRespR1' = false,
    isToRetry' = false,
    isToIgnoreFail' = false,
    r1MaskHasTran' = false,
    delayPending' = false,
    inflightCmd' = "none",
    prevCmdWasApp' = false,
    retryCnt' = 0,
    reprobeCount' = 0,
    mmcCmd0ResetBug' = false,
    acmdWithoutCmd55Bug' = false,
    staleR1MaskBug' = false,
    sd8BitBusBug' = false,
    spuriousIrqBug' = false,
    sdv1MmcCmd8AbortBug' = false,
    unboundedRetryBug' = false,
  }

  // [C:85-115] vsf_sdio_probe_start
  action actProbeStart = {
    val canStart = (not(started) or (ALLOW_REPROBE and result.in(Set("done", "fail")) and reprobeCount < 1))
    all {
      canStart,
      started' = true,
      result' = "ongoing",
      st' = ST_GO_IDLE,
      // [C:105-108] current forgets to reset version, is_to_retry, is_to_ignore_fail, r1_expected_*, delay_ms
      version' = if (MODE == "fixed") "none" else version,
      isAppCmd' = false,
      isRespR1' = false,
      isToRetry' = if (MODE == "fixed") false else isToRetry,
      isToIgnoreFail' = if (MODE == "fixed") false else isToIgnoreFail,
      r1MaskHasTran' = if (MODE == "fixed") false else r1MaskHasTran,
      delayPending' = false,
      inflightCmd' = "CMD0",
      prevCmdWasApp' = false,
      retryCnt' = 0,
      reprobeCount' = if (started) reprobeCount + 1 else reprobeCount,
      mmcCmd0ResetBug' = mmcCmd0ResetBug,
      acmdWithoutCmd55Bug' = acmdWithoutCmd55Bug,
      staleR1MaskBug' = staleR1MaskBug,
      sd8BitBusBug' = sd8BitBusBug,
      spuriousIrqBug' = spuriousIrqBug,
      sdv1MmcCmd8AbortBug' = sdv1MmcCmd8AbortBug,
      unboundedRetryBug' = unboundedRetryBug,
    }
  }

  // [C:117-330] vsf_sdio_probe_irqhandler (hardware RESP_DONE / error IRQ or timer delay callback)
  action actIrqStep = {
    nondet isTimerWake = oneOf(Set(false, true))
    nondet isSpuriousIrq = oneOf(Set(false, true))
    nondet r1Bad = oneOf(Set(false, true))
    nondet ocrBusy = oneOf(Set(false, true))
    nondet dsrImp = oneOf(Set(false, true))

    val validTrigger =
      if (delayPending) isTimerWake
      else (not(isTimerWake) and inflightCmd != "none" and (ALLOW_SPURIOUS_IRQ or not(isSpuriousIrq)))

    val spuriousHit = not(delayPending) and isSpuriousIrq
    // Fixed ignores non-RESP_DONE IRQ when not waiting on delay
    val ignoredSpurious = (MODE == "fixed") and spuriousHit

    // Card response behavior for current inflightCmd
    val cmdFailed =
      if (delayPending or spuriousHit) false
      else if (inflightCmd == "CMD8") CARD_TYPE.in(Set("sd_v1", "mmc"))
      else if (inflightCmd == "ACMD41") CARD_TYPE.in(Set("mmc", "mmc_after_acmd41"))
      else if (inflightCmd == "CMD1") false
      else false

    // [C:121-125] fail check
    val abortOnFail = not(ignoredSpurious) and cmdFailed and not(isToIgnoreFail)
    val cmd8AbortBug = abortOnFail and (inflightCmd == "CMD8") and CARD_TYPE.in(Set("sd_v1", "mmc"))

    // [C:128-138] R1 check
    // Stale r1MaskHasTran fails CMD55 during IDLE/READY phase (st == ST_SEND_OP_COND)
    val staleMaskFail = isRespR1 and r1MaskHasTran and (st == ST_SEND_OP_COND)
    // Allow R1 mismatch on SET_BUS_WIDTH_DONE or SEND_OP_COND
    val r1CheckFailed = not(ignoredSpurious) and not(abortOnFail) and isRespR1 and (staleMaskFail or (r1Bad and st.in(Set(ST_SEND_OP_COND, ST_SET_BUS_WIDTH_DONE))))
    val r1RetryTriggered = r1CheckFailed and isToRetry
    val r1FatalFail = r1CheckFailed and not(isToRetry)

    // Effective state after [C:133] probe->state--
    val effSt = if (r1RetryTriggered) (st - 1) else st
    val retryAfterR1 = if (r1RetryTriggered) false else if (MODE == "fixed" and isRespR1) false else isToRetry

    // Switch dispatch [C:144-322]
    val runSwitch = not(ignoredSpurious) and not(abortOnFail) and not(r1FatalFail)

    // Determine next state, command, flags, and return status
    val isDoneRet = runSwitch and (effSt == ST_DONE)
    val isDelayOpCondMmc = runSwitch and (effSt == ST_SEND_OP_COND_DONE) and cmdFailed
    val isDelayOpCondBusy = runSwitch and (effSt == ST_SEND_OP_COND_DONE) and not(cmdFailed) and ocrBusy
    val isDelayMmcBusy = runSwitch and (effSt == ST_MMC_SEND_OP_COND_DONE) and (cmdFailed or ocrBusy)
    val isDelayFinal = runSwitch and (effSt == ST_SET_BLOCK_LEN)

    val retryExceeded = (MODE == "fixed") and (isDelayOpCondBusy or isDelayMmcBusy) and (retryCnt >= MAX_RETRY)
    val unboundedHit = (MODE == "current") and (isDelayOpCondBusy or isDelayMmcBusy) and (retryCnt >= MAX_RETRY)

    val isDelayRet = (isDelayOpCondMmc or isDelayOpCondBusy or isDelayMmcBusy or isDelayFinal) and not(retryExceeded)

    // Compute emitted command when submitting host_request [C:324-329]
    val emitCmd =
      if (not(runSwitch) or isDoneRet or isDelayRet or retryExceeded) "none"
      else if (effSt == ST_GO_IDLE) "CMD8"
      else if (effSt == ST_SEND_IF_COND) "CMD55"
      else if (effSt == ST_SEND_OP_COND_APP) "CMD55"
      else if (effSt == ST_SEND_OP_COND) "ACMD41"
      else if (effSt == ST_SEND_OP_COND_DONE) "CMD2"
      else if (effSt == ST_MMC_GO_IDLE) "CMD0"
      else if (effSt == ST_MMC_SEND_OP_COND) "CMD1"
      else if (effSt == ST_MMC_SEND_OP_COND_DONE) "CMD2"
      else if (effSt == ST_ALL_SEND_CID) "CMD3"
      else if (effSt == ST_RELATIVE_ADDR) "CMD9"
      else if (effSt == ST_SEND_CSD) (if (dsrImp) "CMD4" else "CMD7")
      else if (effSt == ST_SET_DSR) "CMD7"
      else if (effSt == ST_SELECT_CARD) (
        if (version.in(Set("sd_v1", "sd_v2"))) "CMD55"
        else if (MODE == "current") "CMD0"   // [C:288-292,326] BUG: req={0} -> CMD0!
        else "CMD16"                         // fixed: MMC skips SD ACMD6 -> SET_BLOCKLEN
      )
      else if (effSt == ST_SET_BUS_WIDTH) "ACMD6"
      else if (effSt == ST_SET_BUS_WIDTH_DONE) "CMD16"
      else "none"

    val nextSt =
      if (not(runSwitch) or isDoneRet or retryExceeded) st
      else if (isDelayOpCondMmc) ST_MMC_GO_IDLE
      else if (isDelayOpCondBusy) ST_SEND_OP_COND_APP
      else if (isDelayMmcBusy) ST_MMC_SEND_OP_COND
      else if (isDelayFinal) ST_DONE
      else if (effSt == ST_SEND_IF_COND) ST_SEND_OP_COND
      else if (effSt == ST_SEND_OP_COND_DONE) ST_ALL_SEND_CID
      else if (effSt == ST_SEND_CSD and not(dsrImp)) ST_SELECT_CARD
      else if (effSt == ST_SELECT_CARD and version == "mmc" and MODE == "fixed") ST_SET_BLOCK_LEN
      else effSt + 1

    val nextVersion =
      if (not(runSwitch)) version
      else if (effSt == ST_SEND_IF_COND) (if (MODE == "fixed" and cmdFailed) "sd_v1" else "sd_v2")
      else if (effSt == ST_MMC_SEND_OP_COND_DONE and not(cmdFailed) and not(ocrBusy)) "mmc"
      else version

    val nextIsToRetry =
      if (not(runSwitch)) retryAfterR1
      else if (effSt == ST_SEND_IF_COND or effSt == ST_SEND_OP_COND_APP) true
      else retryAfterR1

    val nextIsToIgnoreFail =
      if (not(runSwitch)) false
      else if (effSt == ST_GO_IDLE and MODE == "fixed") true
      else if (effSt == ST_SEND_OP_COND or effSt == ST_MMC_SEND_OP_COND) true
      else false

    val nextIsRespR1 =
      if (not(runSwitch) or isDoneRet or isDelayRet or retryExceeded) false
      else emitCmd.in(Set("CMD55", "CMD7", "ACMD6", "CMD16"))

    val nextR1MaskHasTran =
      if (not(runSwitch)) r1MaskHasTran
      else if (emitCmd.in(Set("ACMD6", "CMD16"))) true
      else if (emitCmd == "CMD7") false
      else if (emitCmd == "CMD55") (if (MODE == "fixed") false else r1MaskHasTran)
      else r1MaskHasTran

    val nextResult =
      if (ignoredSpurious) "ongoing"
      else if (abortOnFail or r1FatalFail or retryExceeded) "fail"
      else if (isDoneRet) "done"
      else "ongoing"

    val hitMmcCmd0 = (emitCmd == "CMD0" and effSt == ST_SELECT_CARD) or (MUT_ID == 1 and effSt == ST_SELECT_CARD)
    val hitAcmdNoCmd55 = (emitCmd.in(Set("ACMD41", "ACMD6")) and not(prevCmdWasApp)) or (MUT_ID == 2 and emitCmd == "ACMD6")
    val hitSd8Bit = (emitCmd == "ACMD6" and REQ_BUS_WIDTH == 8 and version.in(Set("sd_v1", "sd_v2")) and MODE == "current")

    all {
      started, result == "ongoing", validTrigger,
      // Bound retryCnt in current mode so TLC terminates cleanly while still latching unboundedRetryBug
      not(MODE == "current" and (isDelayOpCondBusy or isDelayMmcBusy) and retryCnt > MAX_RETRY),
      started' = started,
      result' = nextResult,
      st' = nextSt,
      version' = nextVersion,
      isAppCmd' = if (ignoredSpurious) isAppCmd else (emitCmd == "CMD55"),
      isRespR1' = if (ignoredSpurious) isRespR1 else nextIsRespR1,
      isToRetry' = if (ignoredSpurious) isToRetry else nextIsToRetry,
      isToIgnoreFail' = if (ignoredSpurious) isToIgnoreFail else nextIsToIgnoreFail,
      r1MaskHasTran' = if (ignoredSpurious) r1MaskHasTran else nextR1MaskHasTran,
      delayPending' = if (ignoredSpurious) delayPending else isDelayRet,
      inflightCmd' = if (ignoredSpurious) inflightCmd else emitCmd,
      prevCmdWasApp' = if (ignoredSpurious) prevCmdWasApp
                       else if (emitCmd == "CMD55") true
                       else if (emitCmd != "none") false
                       else prevCmdWasApp,
      retryCnt' = if (isDelayOpCondBusy or isDelayMmcBusy) (if (retryCnt <= MAX_RETRY) retryCnt + 1 else retryCnt) else retryCnt,
      reprobeCount' = reprobeCount,
      mmcCmd0ResetBug' = (mmcCmd0ResetBug or hitMmcCmd0),
      acmdWithoutCmd55Bug' = (acmdWithoutCmd55Bug or hitAcmdNoCmd55),
      staleR1MaskBug' = (staleR1MaskBug or staleMaskFail),
      sd8BitBusBug' = (sd8BitBusBug or hitSd8Bit),
      spuriousIrqBug' = (spuriousIrqBug or (spuriousHit and MODE == "current")),
      sdv1MmcCmd8AbortBug' = (sdv1MmcCmd8AbortBug or cmd8AbortBug),
      unboundedRetryBug' = (unboundedRetryBug or unboundedHit),
    }
  }

  action step = any {
    actProbeStart,
    actIrqStep,
  }

  // ===== Safety Invariants =====
  invariant invNoMmcCmd0Reset = not(mmcCmd0ResetBug)
  invariant invNoAcmdWithoutCmd55 = not(acmdWithoutCmd55Bug)
  invariant invNoStaleR1Mask = not(staleR1MaskBug)
  invariant invNoSd8BitBus = not(sd8BitBusBug)
  invariant invNoSpuriousIrqAdvance = not(spuriousIrqBug)
  invariant invNoCmd8AbortSdv1Mmc = not(sdv1MmcCmd8AbortBug)
  invariant invBoundedRetry = not(unboundedRetryBug)

  invariant invAllProbeSafe = all {
    invNoMmcCmd0Reset,
    invNoAcmdWithoutCmd55,
    invNoStaleR1Mask,
    invNoSd8BitBus,
    invNoSpuriousIrqAdvance,
    invNoCmd8AbortSdv1Mmc,
    invBoundedRetry,
  }

  // Witnesses
  invariant noWitProbeDone = not(result == "done")
  invariant noWitProbeFail = not(result == "fail")

  // Liveness
  temporal propProbeTerminates =
    weakFair(actIrqStep, (result, st, delayPending, inflightCmd, retryCnt))
    implies always(result == "ongoing" implies eventually(result.in(Set("done", "fail"))))
}

// ===== Fixed Verified Models (SD v2, SD v1, MMC) =====
module sdio_probe_fixed_sdv2 {
  import sdio_probe_core(
    MODE = "fixed", CARD_TYPE = "sd_v2", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = true, ALLOW_REPROBE = true, MUT_ID = 0
  ).*
}

module sdio_probe_fixed_sdv1 {
  import sdio_probe_core(
    MODE = "fixed", CARD_TYPE = "sd_v1", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = true, ALLOW_REPROBE = true, MUT_ID = 0
  ).*
}

module sdio_probe_fixed_mmc {
  import sdio_probe_core(
    MODE = "fixed", CARD_TYPE = "mmc", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = true, ALLOW_REPROBE = true, MUT_ID = 0
  ).*
}

// ===== Current C Implementation (legacy) Defect Reproductions =====

// Reproduces BUG-SDIO-1 (is_to_retry leak -> ACMD6 without CMD55), BUG-SDIO-4 (reprobe stale r1Mask), BUG-SDIO-5 (unbounded retry)
module sdio_probe_current_sdv2 {
  import sdio_probe_core(
    MODE = "current", CARD_TYPE = "sd_v2", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = true, ALLOW_REPROBE = true, MUT_ID = 0
  ).*
}

// Reproduces BUG-SDIO-2 (CMD8 failure aborts MMC / SD v1)
module sdio_probe_current_mmc_cmd8 {
  import sdio_probe_core(
    MODE = "current", CARD_TYPE = "mmc", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = false, ALLOW_REPROBE = false, MUT_ID = 0
  ).*
}

// Reproduces BUG-SDIO-3 (MMC after SELECT_CARD emits req={0} = CMD0 reset, then ACMD6!)
module sdio_probe_current_mmc_select {
  import sdio_probe_core(
    MODE = "current", CARD_TYPE = "mmc_after_acmd41", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = false, ALLOW_REPROBE = false, MUT_ID = 0
  ).*
}

// Reproduces BUG-SDIO-7 (SD card with bus_width=8 sends reserved SD_BUS_WIDTH_8 in ACMD6)
module sdio_probe_current_sd_8bit {
  import sdio_probe_core(
    MODE = "current", CARD_TYPE = "sd_v2", REQ_BUS_WIDTH = 8,
    ALLOW_SPURIOUS_IRQ = false, ALLOW_REPROBE = false, MUT_ID = 0
  ).*
}

// ===== Mutations on fixed model =====
module sdio_probe_mut1_mmc_cmd0 {
  import sdio_probe_core(
    MODE = "fixed", CARD_TYPE = "mmc", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = false, ALLOW_REPROBE = false, MUT_ID = 1
  ).*
}

module sdio_probe_mut2_acmd_no_cmd55 {
  import sdio_probe_core(
    MODE = "fixed", CARD_TYPE = "sd_v2", REQ_BUS_WIDTH = 4,
    ALLOW_SPURIOUS_IRQ = false, ALLOW_REPROBE = false, MUT_ID = 2
  ).*
}
