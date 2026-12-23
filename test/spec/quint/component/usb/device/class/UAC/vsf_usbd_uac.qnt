// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_uac_safety", "main": "vsf_usbd_uac", "expect": "pass", "invariants": ["invAll"]}, {"id": "vsf_usbd_uac_inductive", "main": "vsf_usbd_uac", "expect": "pass", "init": "initInductive", "invariants": ["invAll"]}, {"id": "vsf_usbd_uac_liveness_ctrl", "main": "vsf_usbd_uac", "expect": "pass", "temporal": "propCtrlTerminates"}, {"id": "vsf_usbd_uac_liveness_iso", "main": "vsf_usbd_uac", "expect": "pass", "temporal": "propIsoTransferProgress"}, {"id": "vsf_usbd_uac_liveness_in_stream", "main": "vsf_usbd_uac", "expect": "pass", "temporal": "propInStreamDataProgress"}, {"id": "vsf_usbd_uac_liveness_out_stream", "main": "vsf_usbd_uac", "expect": "pass", "temporal": "propOutStreamDataProgress"}, {"id": "vsf_usbd_uac_mut_uac2_onset_invert", "main": "vsf_usbd_uac_mut_uac2_onset_invert", "expect": "violation", "invariants": ["invCtrlOnSet"]}, {"id": "vsf_usbd_uac_mut_uac2_set_range", "main": "vsf_usbd_uac_mut_uac2_set_range", "expect": "violation", "invariants": ["invCtrlConstRange"]}, {"id": "vsf_usbd_uac_mut_disconnect_inflight", "main": "vsf_usbd_uac_mut_disconnect_inflight", "expect": "violation", "invariants": ["invStreamSafety"]}, {"id": "vsf_usbd_uac_mut_reset_dirty", "main": "vsf_usbd_uac_mut_reset_dirty", "expect": "violation", "invariants": ["invResetClean"]}, {"id": "vsf_usbd_uac_mut_ep_submit_leak", "main": "vsf_usbd_uac_mut_ep_submit_leak", "expect": "violation", "invariants": ["invSubmitConsistency"]}, {"id": "vsf_usbd_uac_mut_partial_publish_full", "main": "vsf_usbd_uac_mut_partial_publish_full", "expect": "violation", "invariants": ["invIsoActualCommit"], "source": "VSF spec vsf_usbd_uac"}, {"id": "vsf_usbd_uac_mut_uac1_unknown_get", "main": "vsf_usbd_uac_mut_uac1_unknown_get", "expect": "violation", "invariants": ["invCtrlUnknownGetRejected"], "source": "test/spec/quint/component/usb/device/class/UAC/vsf_usbd_uac.qnt"}]}
module vsf_usbd_uac_core {
  const MODE: str

  pure val CTRL_IDS = Set(0, 1)
  pure val PKT_SIZE = 2
  pure val STREAM_CAP = 4
  pure val STREAM_LEVELS = Set(0, 2, 4)
  pure val ACTUAL_SIZES = Set(0, 1, PKT_SIZE)
  pure val CTRL_VALS = Set(0, 1)

  type UacState = {
    active: bool,
    ver: str,
    asDir: str,
    mute: int,
    vol: int,
    ctrlState: str,
    ctrlTarget: int,
    ctrlPendingVal: int,
    asAlt: int,
    streamConnected: bool,
    streamLevel: int,
    isSubmitted: bool,
    epInFlight: bool,
    inFlightSubmitted: int,
    lastSubmittedBytes: int,
    lastActualBytes: int,
    lastStreamCommittedBytes: int,
    lastStreamLevelDelta: int,
    lastIsoOutcome: str,
    lastResubmitAttempted: bool,
    lastResubmitSucceeded: bool,
    onSetError: bool,
    constRangeError: bool,
    streamNullError: bool,
    resetDirtyError: bool,
    submitLeakError: bool,
    unknownGetError: bool,
    lastOp: str,
  }

  var uac: UacState
  val vars = uac

  pure def canSubmit(s: UacState): bool =
    s.active
      and s.asAlt == 1
      and s.streamConnected
      and not(s.isSubmitted)
      and (if (s.asDir == "in") s.streamLevel >= PKT_SIZE else (STREAM_CAP - s.streamLevel) >= PKT_SIZE)

  pure def trySubmit(s: UacState, opName: str): UacState =
    if (canSubmit(s)) {
      ...s,
      isSubmitted: true,
      epInFlight: true,
      inFlightSubmitted: PKT_SIZE,
      lastOp: opName,
    } else {
      ...s,
      inFlightSubmitted: 0,
      lastOp: opName,
    }

  action init = {
    uac' = {
      active: false,
      ver: "uac1",
      asDir: "in",
      mute: 0,
      vol: 0,
      ctrlState: "idle",
      ctrlTarget: -1,
      ctrlPendingVal: -1,
      asAlt: 0,
      streamConnected: false,
      streamLevel: 0,
      isSubmitted: false,
      epInFlight: false,
      inFlightSubmitted: 0,
      lastSubmittedBytes: 0,
      lastActualBytes: 0,
      lastStreamCommittedBytes: 0,
      lastStreamLevelDelta: 0,
      lastIsoOutcome: "none",
      lastResubmitAttempted: false,
      lastResubmitSucceeded: false,
      onSetError: false,
      constRangeError: false,
      streamNullError: false,
      resetDirtyError: false,
      submitLeakError: false,
      unknownGetError: false,
      lastOp: "none",
    }
  }

  action uacInit = {
    nondet nextVer = oneOf(Set("uac1", "uac2"))
    nondet nextDir = oneOf(Set("in", "out"))
    all {
      not(uac.active),
      val dirty = uac.asAlt != 0 or uac.streamConnected or uac.isSubmitted or uac.epInFlight or uac.ctrlState != "idle"
      uac' = {
        ...uac,
        active: true,
        ver: nextVer,
        asDir: nextDir,
        mute: 0,
        vol: 0,
        ctrlState: "idle",
        ctrlTarget: -1,
        ctrlPendingVal: -1,
        asAlt: if (MODE == "reset_dirty") uac.asAlt else 0,
        streamConnected: if (MODE == "reset_dirty") uac.streamConnected else false,
        streamLevel: 0,
        isSubmitted: if (MODE == "reset_dirty") uac.isSubmitted else false,
        epInFlight: if (MODE == "reset_dirty") uac.epInFlight else false,
        inFlightSubmitted: if (MODE == "reset_dirty") uac.inFlightSubmitted else 0,
        lastSubmittedBytes: 0,
        lastActualBytes: 0,
        lastStreamCommittedBytes: 0,
        lastStreamLevelDelta: 0,
        lastIsoOutcome: "none",
        lastResubmitAttempted: false,
        lastResubmitSucceeded: false,
        resetDirtyError: uac.resetDirtyError or (MODE == "reset_dirty" and dirty),
        lastOp: "init",
      },
    }
  }

  action uacResetOrFini = all {
    uac.active,
    val wasBusy = uac.isSubmitted or uac.ctrlState != "idle" or uac.asAlt == 1
    uac' = {
      ...uac,
      active: false,
      mute: 0,
      vol: 0,
      ctrlState: "idle",
      ctrlTarget: -1,
      ctrlPendingVal: -1,
      asAlt: if (MODE == "reset_dirty") uac.asAlt else 0,
      streamConnected: if (MODE == "reset_dirty") uac.streamConnected else false,
      streamLevel: 0,
      isSubmitted: if (MODE == "reset_dirty") uac.isSubmitted else false,
      epInFlight: if (MODE == "reset_dirty") uac.epInFlight else false,
      inFlightSubmitted: if (MODE == "reset_dirty") uac.inFlightSubmitted else 0,
      lastSubmittedBytes: 0,
      lastActualBytes: 0,
      lastStreamCommittedBytes: 0,
      lastStreamLevelDelta: 0,
      lastIsoOutcome: "none",
      lastResubmitAttempted: false,
      lastResubmitSucceeded: false,
      lastOp: if (wasBusy) "reset_busy" else "reset_idle",
    },
  }

  action ctrlPrepareGetCur = {
    nondet target = oneOf(CTRL_IDS)
    all {
      uac.active,
      uac.ctrlState == "idle",
      uac' = {
        ...uac,
        ctrlState: "get_cur",
        ctrlTarget: target,
        ctrlPendingVal: -1,
        lastOp: "ctrl_prep",
      },
    }
  }

  action ctrlPrepareGetAttr = {
    nondet target = oneOf(CTRL_IDS)
    all {
      uac.active,
      uac.ctrlState == "idle",
      uac' = {
        ...uac,
        ctrlState: "get_attr",
        ctrlTarget: target,
        ctrlPendingVal: -1,
        lastOp: "ctrl_prep",
      },
    }
  }

  action ctrlPrepareSetCur = {
    nondet target = oneOf(CTRL_IDS)
    nondet newVal = oneOf(CTRL_VALS)
    all {
      uac.active,
      uac.ctrlState == "idle",
      uac' = {
        ...uac,
        ctrlState: "set_cur",
        ctrlTarget: target,
        ctrlPendingVal: newVal,
        lastOp: "ctrl_prep",
      },
    }
  }

  action ctrlPrepareSetRange = {
    nondet target = oneOf(CTRL_IDS)
    all {
      uac.active,
      uac.ver == "uac2",
      uac.ctrlState == "idle",
      if (MODE == "uac2_set_range") {
        uac' = {
          ...uac,
          constRangeError: true,
          lastOp: "ctrl_err",
        }
      } else {
        uac' = {
          ...uac,
          lastOp: "ctrl_reject",
        }
      },
    }
  }

  action ctrlPrepareUnknownGet = all {
    uac.active,
    uac.ver == "uac1",
    uac.ctrlState == "idle",
    if (MODE == "uac1_unknown_get_assert") {
      uac' = {
        ...uac,
        unknownGetError: true,
        lastOp: "ctrl_unknown_get_assert",
      }
    } else {
      uac' = {
        ...uac,
        lastOp: "ctrl_reject",
      }
    },
  }

  action ctrlProcess = all {
    uac.active,
    uac.ctrlState != "idle",
    val isSetCur = uac.ctrlState == "set_cur"
    val isGetCur = uac.ctrlState == "get_cur"
    val isGetAttr = uac.ctrlState == "get_attr"
    val nextMute = if (isSetCur and uac.ctrlTarget == 0) uac.ctrlPendingVal else uac.mute
    val nextVol = if (isSetCur and uac.ctrlTarget == 1) uac.ctrlPendingVal else uac.vol
    val firedOnSet =
      if (uac.ver == "uac2" and MODE == "uac2_onset_invert") isGetCur
      else isSetCur
    val badOnSet = firedOnSet != isSetCur
    val opTag =
      if (isSetCur and uac.ver == "uac1" and uac.ctrlTarget == 1) "uac1_set_vol"
      else if (isSetCur and uac.ver == "uac2" and uac.ctrlTarget == 0) "uac2_set_mute"
      else if (isGetAttr and uac.ver == "uac2") "uac2_get_range"
      else "ctrl_done"
    uac' = {
      ...uac,
      mute: nextMute,
      vol: nextVol,
      ctrlState: "idle",
      ctrlTarget: -1,
      ctrlPendingVal: -1,
      onSetError: uac.onSetError or badOnSet,
      lastOp: opTag,
    },
  }

  action asSetInterfaceStart = all {
    uac.active,
    uac.asAlt == 0,
    uac' = {
      ...uac,
      asAlt: 1,
      streamConnected: true,
      lastOp: "as_start",
    },
  }

  action asSetInterfaceStop = all {
    uac.active,
    uac.asAlt == 1,
    if (MODE == "disconnect_inflight" and uac.isSubmitted) {
      uac' = {
        ...uac,
        asAlt: 0,
        streamConnected: false,
        lastSubmittedBytes: 0,
        lastActualBytes: 0,
        lastStreamCommittedBytes: 0,
        lastStreamLevelDelta: 0,
        lastIsoOutcome: "none",
        lastResubmitAttempted: false,
        lastResubmitSucceeded: false,
        lastOp: "as_stop",
      }
    } else {
      uac' = {
        ...uac,
        asAlt: 0,
        streamConnected: false,
        isSubmitted: false,
        epInFlight: false,
        inFlightSubmitted: 0,
        lastSubmittedBytes: 0,
        lastActualBytes: 0,
        lastStreamCommittedBytes: 0,
        lastStreamLevelDelta: 0,
        lastIsoOutcome: "none",
        lastResubmitAttempted: false,
        lastResubmitSucceeded: false,
        lastOp: "as_stop",
      }
    },
  }

  action streamProduceOrConsume = all {
    uac.active,
    if (uac.asDir == "in") all {
      uac.streamLevel + PKT_SIZE <= STREAM_CAP,
      uac' = {
        ...uac,
        streamLevel: uac.streamLevel + PKT_SIZE,
        lastOp: "stream_io",
      },
    } else all {
      uac.streamLevel >= PKT_SIZE,
      uac' = {
        ...uac,
        streamLevel: uac.streamLevel - PKT_SIZE,
        lastOp: "stream_io",
      },
    },
  }

  action streamKick = all {
    canSubmit(uac),
    if (MODE == "ep_submit_leak") {
      uac' = {
        ...uac,
        isSubmitted: true,
        epInFlight: false,
        inFlightSubmitted: 0,
        submitLeakError: true,
        lastOp: "iso_fail",
      }
    } else {
      uac' = {
        ...uac,
        isSubmitted: true,
        epInFlight: true,
        inFlightSubmitted: PKT_SIZE,
        lastOp: "iso_submit",
      }
    },
  }

  action isoFinish = {
    nondet actual = oneOf(ACTUAL_SIZES)
    all {
      uac.active,
      uac.epInFlight,
      if (not(uac.streamConnected)) {
        uac' = {
          ...uac,
          isSubmitted: false,
          epInFlight: false,
          inFlightSubmitted: 0,
          streamNullError: true,
          lastOp: "iso_null",
        }
      } else {
        val submitted = uac.inFlightSubmitted
        val outcome =
          if (actual == submitted) "full"
          else if (actual > 0) "partial_drop"
          else "zero_drop"
        val streamCommit =
          if (actual == submitted) submitted
          else if (MODE == "partial_publish_full" and actual > 0) submitted
          else 0
        val nextLevel =
          if (uac.asDir == "in") (if (uac.streamLevel >= streamCommit) uac.streamLevel - streamCommit else 0)
          else (if (uac.streamLevel + streamCommit <= STREAM_CAP) uac.streamLevel + streamCommit else STREAM_CAP)
        val delta = nextLevel - uac.streamLevel
        val doneTag = if (uac.asDir == "in") "in_done" else "out_done"
        val cleared = {
          ...uac,
          streamLevel: nextLevel,
          isSubmitted: false,
          epInFlight: false,
          inFlightSubmitted: 0,
          lastSubmittedBytes: submitted,
          lastActualBytes: actual,
          lastStreamCommittedBytes: streamCommit,
          lastStreamLevelDelta: delta,
          lastIsoOutcome: outcome,
          lastResubmitAttempted: true,
          lastResubmitSucceeded: false,
        }
        val withResubmitFlag = {
          ...cleared,
          lastResubmitSucceeded: canSubmit(cleared),
        }
        uac' = trySubmit(withResubmitFlag, doneTag)
      },
    }
  }

  action step = any {
    uacInit,
    uacResetOrFini,
    ctrlPrepareGetCur,
    ctrlPrepareGetAttr,
    ctrlPrepareSetCur,
    ctrlPrepareSetRange,
    ctrlPrepareUnknownGet,
    ctrlProcess,
    asSetInterfaceStart,
    asSetInterfaceStop,
    streamProduceOrConsume,
    streamKick,
    isoFinish,
  }

  val invTypeOk = all {
    uac.ver.in(Set("uac1", "uac2")),
    uac.asDir.in(Set("in", "out")),
    uac.mute.in(CTRL_VALS),
    uac.vol.in(CTRL_VALS),
    uac.ctrlState.in(Set("idle", "get_cur", "get_attr", "set_cur")),
    uac.ctrlTarget == -1 or uac.ctrlTarget.in(CTRL_IDS),
    uac.ctrlPendingVal == -1 or uac.ctrlPendingVal.in(CTRL_VALS),
    uac.asAlt == 0 or uac.asAlt == 1,
    uac.streamLevel.in(STREAM_LEVELS),
    uac.inFlightSubmitted.in(Set(0, PKT_SIZE)),
    uac.lastSubmittedBytes.in(Set(0, PKT_SIZE)),
    uac.lastActualBytes.in(ACTUAL_SIZES),
    uac.lastStreamCommittedBytes.in(Set(0, PKT_SIZE)),
    uac.lastStreamLevelDelta.in(Set(-PKT_SIZE, 0, PKT_SIZE)),
    uac.lastIsoOutcome.in(Set("none", "full", "partial_drop", "zero_drop")),
  }

  val invCtrlConsistency = all {
    (uac.ctrlState == "idle") implies (uac.ctrlTarget == -1 and uac.ctrlPendingVal == -1),
    (uac.ctrlState == "get_cur" or uac.ctrlState == "get_attr") implies (uac.active and uac.ctrlTarget.in(CTRL_IDS) and uac.ctrlPendingVal == -1),
    (uac.ctrlState == "set_cur") implies (uac.active and uac.ctrlTarget.in(CTRL_IDS) and uac.ctrlPendingVal.in(CTRL_VALS)),
  }

  val invCtrlOnSet = not(uac.onSetError)
  val invCtrlConstRange = not(uac.constRangeError)
  val invCtrlUnknownGetRejected = not(uac.unknownGetError)

  val invStreamSafety = all {
    uac.streamConnected implies (uac.active and uac.asAlt == 1),
    uac.epInFlight implies (uac.active and uac.asAlt == 1 and uac.streamConnected and uac.isSubmitted),
    uac.isSubmitted implies (uac.active and uac.asAlt == 1 and uac.streamConnected),
    not(uac.streamNullError),
  }

  val invSubmitConsistency = all {
    uac.isSubmitted == uac.epInFlight,
    (uac.isSubmitted and uac.asDir == "in") implies (uac.streamLevel >= PKT_SIZE),
    (uac.isSubmitted and uac.asDir == "out") implies ((STREAM_CAP - uac.streamLevel) >= PKT_SIZE),
    not(uac.submitLeakError),
  }

  val invIsoActualCommit = all {
    uac.epInFlight implies (uac.inFlightSubmitted == PKT_SIZE),
    not(uac.epInFlight) implies (uac.inFlightSubmitted == 0),
    (uac.lastIsoOutcome != "none") implies (uac.active and uac.asAlt == 1 and uac.streamConnected),
    (uac.lastIsoOutcome == "none") implies (
      uac.lastSubmittedBytes == 0
        and uac.lastActualBytes == 0
        and uac.lastStreamCommittedBytes == 0
        and uac.lastStreamLevelDelta == 0
        and not(uac.lastResubmitAttempted)
        and not(uac.lastResubmitSucceeded)
    ),
    (uac.lastIsoOutcome == "full") implies (
      uac.lastSubmittedBytes == PKT_SIZE
        and uac.lastActualBytes == PKT_SIZE
        and uac.lastStreamCommittedBytes == PKT_SIZE
        and uac.lastStreamLevelDelta == (if (uac.asDir == "in") -PKT_SIZE else PKT_SIZE)
        and uac.lastResubmitAttempted
    ),
    (uac.lastIsoOutcome == "partial_drop") implies (
      uac.lastSubmittedBytes == PKT_SIZE
        and uac.lastActualBytes > 0
        and uac.lastActualBytes < uac.lastSubmittedBytes
        and uac.lastStreamCommittedBytes == 0
        and uac.lastStreamLevelDelta == 0
        and uac.lastResubmitAttempted
    ),
    (uac.lastIsoOutcome == "zero_drop") implies (
      uac.lastSubmittedBytes == PKT_SIZE
        and uac.lastActualBytes == 0
        and uac.lastStreamCommittedBytes == 0
        and uac.lastStreamLevelDelta == 0
        and uac.lastResubmitAttempted
    ),
    uac.lastStreamCommittedBytes <= uac.lastActualBytes,
    uac.lastStreamCommittedBytes <= uac.lastSubmittedBytes,
    uac.lastResubmitSucceeded implies uac.lastResubmitAttempted,
  }

  val invResetClean = all {
    not(uac.active) implies (
      uac.mute == 0
        and uac.vol == 0
        and uac.ctrlState == "idle"
        and uac.ctrlTarget == -1
        and uac.ctrlPendingVal == -1
        and uac.asAlt == 0
        and not(uac.streamConnected)
        and uac.streamLevel == 0
        and not(uac.isSubmitted)
        and not(uac.epInFlight)
        and uac.inFlightSubmitted == 0
        and uac.lastSubmittedBytes == 0
        and uac.lastActualBytes == 0
        and uac.lastStreamCommittedBytes == 0
        and uac.lastStreamLevelDelta == 0
        and uac.lastIsoOutcome == "none"
        and not(uac.lastResubmitAttempted)
        and not(uac.lastResubmitSucceeded)
    ),
    not(uac.resetDirtyError),
  }

  invariant invAll = all {
    invTypeOk,
    invCtrlConsistency,
    invCtrlOnSet,
    invCtrlConstRange,
    invCtrlUnknownGetRejected,
    invStreamSafety,
    invSubmitConsistency,
    invIsoActualCommit,
    invResetClean,
  }

  action initInductive = {
    nondet active = oneOf(Bool)
    nondet ver = oneOf(Set("uac1", "uac2"))
    nondet asDir = oneOf(Set("in", "out"))
    nondet mute = oneOf(CTRL_VALS)
    nondet vol = oneOf(CTRL_VALS)
    nondet ctrlState = oneOf(Set("idle", "get_cur", "get_attr", "set_cur"))
    nondet ctrlTarget = oneOf(Set(-1, 0, 1))
    nondet ctrlPendingVal = oneOf(Set(-1, 0, 1))
    nondet asAlt = oneOf(Set(0, 1))
    nondet streamConnected = oneOf(Bool)
    nondet streamLevel = oneOf(STREAM_LEVELS)
    nondet isSubmitted = oneOf(Bool)
    nondet lastIsoOutcome = oneOf(Set("none", "full", "partial_drop", "zero_drop"))
    nondet lastResubmitSucceeded = oneOf(Bool)
    val candidate: UacState = {
      active: active,
      ver: ver,
      asDir: asDir,
      mute: mute,
      vol: vol,
      ctrlState: ctrlState,
      ctrlTarget: ctrlTarget,
      ctrlPendingVal: ctrlPendingVal,
      asAlt: asAlt,
      streamConnected: streamConnected,
      streamLevel: streamLevel,
      isSubmitted: isSubmitted,
      epInFlight: isSubmitted,
      inFlightSubmitted: if (isSubmitted) PKT_SIZE else 0,
      lastSubmittedBytes: if (lastIsoOutcome == "none") 0 else PKT_SIZE,
      lastActualBytes: if (lastIsoOutcome == "full") PKT_SIZE else if (lastIsoOutcome == "partial_drop") 1 else 0,
      lastStreamCommittedBytes: if (lastIsoOutcome == "full") PKT_SIZE else 0,
      lastStreamLevelDelta: if (lastIsoOutcome == "full") (if (asDir == "in") -PKT_SIZE else PKT_SIZE) else 0,
      lastIsoOutcome: lastIsoOutcome,
      lastResubmitAttempted: lastIsoOutcome != "none",
      lastResubmitSucceeded: if (lastIsoOutcome == "none") false else lastResubmitSucceeded,
      onSetError: false,
      constRangeError: false,
      streamNullError: false,
      resetDirtyError: false,
      submitLeakError: false,
      unknownGetError: false,
      lastOp: "none",
    }
    all {
      (candidate.ctrlState == "idle") implies (candidate.ctrlTarget == -1 and candidate.ctrlPendingVal == -1),
      (candidate.ctrlState == "get_cur" or candidate.ctrlState == "get_attr") implies (candidate.active and candidate.ctrlTarget.in(CTRL_IDS) and candidate.ctrlPendingVal == -1),
      (candidate.ctrlState == "set_cur") implies (candidate.active and candidate.ctrlTarget.in(CTRL_IDS) and candidate.ctrlPendingVal.in(CTRL_VALS)),
      candidate.streamConnected implies (candidate.active and candidate.asAlt == 1),
      candidate.isSubmitted implies (candidate.active and candidate.asAlt == 1 and candidate.streamConnected),
      (candidate.isSubmitted and candidate.asDir == "in") implies (candidate.streamLevel >= PKT_SIZE),
      (candidate.isSubmitted and candidate.asDir == "out") implies ((STREAM_CAP - candidate.streamLevel) >= PKT_SIZE),
      (candidate.lastIsoOutcome != "none") implies (candidate.active and candidate.asAlt == 1 and candidate.streamConnected),
      not(candidate.active) implies (
        candidate.mute == 0
          and candidate.vol == 0
          and candidate.ctrlState == "idle"
          and candidate.ctrlTarget == -1
          and candidate.ctrlPendingVal == -1
          and candidate.asAlt == 0
          and not(candidate.streamConnected)
          and candidate.streamLevel == 0
          and not(candidate.isSubmitted)
          and candidate.lastIsoOutcome == "none"
      ),
      uac' = candidate,
    }
  }

  val witnessUac1SetVol = uac.active and uac.ver == "uac1" and uac.vol == 1 and uac.lastOp == "uac1_set_vol"
  val witnessUac2SetMute = uac.active and uac.ver == "uac2" and uac.mute == 1 and uac.lastOp == "uac2_set_mute"
  val witnessUac2GetRange = uac.active and uac.ver == "uac2" and uac.lastOp == "uac2_get_range"
  val witnessInPacketSent = uac.active and uac.asDir == "in" and uac.lastOp == "in_done"
  val witnessOutPacketRecv = uac.active and uac.asDir == "out" and uac.lastOp == "out_done"
  val witnessInFull = uac.active and uac.asDir == "in" and uac.lastIsoOutcome == "full" and uac.lastStreamCommittedBytes == PKT_SIZE
  val witnessInPartialDrop = uac.active and uac.asDir == "in" and uac.lastIsoOutcome == "partial_drop" and uac.lastStreamCommittedBytes == 0
  val witnessInZeroDrop = uac.active and uac.asDir == "in" and uac.lastIsoOutcome == "zero_drop" and uac.lastStreamCommittedBytes == 0
  val witnessOutFull = uac.active and uac.asDir == "out" and uac.lastIsoOutcome == "full" and uac.lastStreamCommittedBytes == PKT_SIZE
  val witnessOutPartialDrop = uac.active and uac.asDir == "out" and uac.lastIsoOutcome == "partial_drop" and uac.lastStreamCommittedBytes == 0
  val witnessOutZeroDrop = uac.active and uac.asDir == "out" and uac.lastIsoOutcome == "zero_drop" and uac.lastStreamCommittedBytes == 0
  val witnessAltStopFromActive = uac.active and uac.asAlt == 0 and uac.lastOp == "as_stop"
  val witnessResetAfterBusy = not(uac.active) and uac.lastOp == "reset_busy"

  temporal propCtrlTerminates =
    ctrlProcess.weakFair(vars) implies
      always(
        (uac.active and uac.ctrlState != "idle") implies
          eventually(not(uac.active) or uac.ctrlState == "idle")
      )

  temporal propIsoTransferProgress =
    isoFinish.weakFair(vars) implies
      always(
        (uac.active and uac.isSubmitted) implies
          eventually(not(uac.active) or uac.asAlt == 0 or uac.lastOp == "in_done" or uac.lastOp == "out_done")
      )

  temporal propInStreamDataProgress =
    (streamKick.weakFair(vars) and isoFinish.weakFair(vars)) implies
      always(
        (uac.active and uac.asAlt == 1 and uac.streamConnected and uac.asDir == "in" and uac.streamLevel >= PKT_SIZE) implies
          eventually(not(uac.active) or uac.asAlt == 0 or not(uac.streamConnected) or uac.lastOp == "in_done")
      )

  temporal propOutStreamDataProgress =
    (streamKick.weakFair(vars) and isoFinish.weakFair(vars)) implies
      always(
        (uac.active and uac.asAlt == 1 and uac.streamConnected and uac.asDir == "out" and (STREAM_CAP - uac.streamLevel) >= PKT_SIZE) implies
          eventually(not(uac.active) or uac.asAlt == 0 or not(uac.streamConnected) or uac.lastOp == "out_done")
      )
}

module vsf_usbd_uac {
  import vsf_usbd_uac_core(MODE = "contract").*
}

module vsf_usbd_uac_mut_uac2_onset_invert {
  import vsf_usbd_uac_core(MODE = "uac2_onset_invert").*
}

module vsf_usbd_uac_mut_uac2_set_range {
  import vsf_usbd_uac_core(MODE = "uac2_set_range").*
}

module vsf_usbd_uac_mut_disconnect_inflight {
  import vsf_usbd_uac_core(MODE = "disconnect_inflight").*
}

module vsf_usbd_uac_mut_reset_dirty {
  import vsf_usbd_uac_core(MODE = "reset_dirty").*
}

module vsf_usbd_uac_mut_ep_submit_leak {
  import vsf_usbd_uac_core(MODE = "ep_submit_leak").*
}

module vsf_usbd_uac_mut_partial_publish_full {
  import vsf_usbd_uac_core(MODE = "partial_publish_full").*
}

module vsf_usbd_uac_mut_uac1_unknown_get {
  import vsf_usbd_uac_core(MODE = "uac1_unknown_get_assert").*
}
