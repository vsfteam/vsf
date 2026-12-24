// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_audio_mut_misroute_stop", "vsf_audio_mut_misroute_ctrl", "vsf_audio_mut_init_pre_only"], "entries": [{"id": "vsf_audio_safety", "main": "vsf_audio", "expect": "pass", "invariants": ["invAll"], "source": "source/component/av/audio/vsf_audio.c", "smoke": true}, {"id": "vsf_audio_inductive", "main": "vsf_audio", "expect": "pass", "init": "initInductive", "invariants": ["invAll"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_liveness_init", "main": "vsf_audio", "expect": "pass", "temporal": ["propInitTerminates"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_liveness_start", "main": "vsf_audio", "expect": "pass", "temporal": ["propStartTerminates"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_liveness_stop", "main": "vsf_audio", "expect": "pass", "temporal": ["propStopTerminates"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_liveness_ctrl", "main": "vsf_audio", "expect": "pass", "temporal": ["propCtrlTerminates"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_liveness_cb", "main": "vsf_audio", "expect": "pass", "temporal": ["propCallbackProgress"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_mut_idx_oob", "main": "vsf_audio_mut_idx_oob", "expect": "violation", "invariants": ["invBoundsSafety"], "source": "source/component/av/audio/vsf_audio.c", "smoke": true}, {"id": "vsf_audio_mut_start_leak", "main": "vsf_audio_mut_start_leak", "expect": "violation", "invariants": ["invStreamBinding"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_mut_dup_start", "main": "vsf_audio_mut_dup_start", "expect": "violation", "invariants": ["invReentrancyGuard"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_mut_stop_timer_race", "main": "vsf_audio_mut_stop_timer_race", "expect": "violation", "invariants": ["invCallbackSafety"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c"}, {"id": "vsf_audio_mut_ctrl_uninit", "main": "vsf_audio_mut_ctrl_uninit", "expect": "violation", "invariants": ["invControlConsistency"], "source": "source/component/av/audio/vsf_audio.c"}, {"id": "vsf_audio_mut_stop_keep_rx", "main": "vsf_audio_mut_stop_keep_rx", "expect": "violation", "invariants": ["invRxOwnership"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c"}, {"id": "vsf_audio_mut_ctrl_no_return", "main": "vsf_audio_mut_ctrl_no_return", "expect": "violation", "temporal": ["propCtrlTerminates"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c"}]}
module vsf_audio_core {
  const MODE: str

  pure val STREAM_NUM = 2
  pure val VALID_IDXS = Set(0, 1)
  pure val PROBE_IDXS = Set(0, 1, 2)
  pure val PLAY_STREAM_IDS = Set("A", "B")
  pure val CAP_STREAM_IDS = Set("C")
  pure val ALL_STREAM_IDS = Set("A", "B", "C")
  pure val ACTIVE_STREAMS = Set("none", "A", "B", "C")
  pure val PREV_STREAMS = Set("none", "A")
  pure val SAMPLE_RATES = Set(441, 480)
  pure val CTRL_VALS = Set(0, 1)
  pure val CTRL_TYPES = Set("vol_db", "vol_pct", "mute")

  type StreamSlot = {
    dir: str,
    pubIdx: int,
    state: str,
    bound: bool,
    activeStream: str,
    prevStream: str,
    rxBound: Set[str],
    sampleRate: int,
    cbArmed: bool,
    mute: int,
    vol: int,
  }

  type AudioState = {
    devState: str,
    tableOrigin: str,
    tablePublished: bool,
    slots: int -> StreamSlot,
    ctrlState: str,
    ctrlIdx: int,
    ctrlType: str,
    ctrlPendingVal: int,
    ctrlSubmit: str,
    ctrlReceipt: str,
    ctrlPublished: bool,
    oobError: bool,
    reentrancyError: bool,
    cbRaceError: bool,
    cbAttrError: bool,
    ctrlError: bool,
    staleRxError: bool,
    crossIdxError: bool,
    lastOp: str,
  }

  pure def emptySlot(dir: str): StreamSlot = {
    dir: dir,
    pubIdx: -1,
    state: "idle",
    bound: false,
    activeStream: "none",
    prevStream: "none",
    rxBound: Set(),
    sampleRate: 0,
    cbArmed: false,
    mute: 0,
    vol: 0,
  }

  pure def slotStreamIds(idx: int): Set[str] =
    if (idx == 0) PLAY_STREAM_IDS else CAP_STREAM_IDS

  pure def slotRates(idx: int): Set[int] =
    if (idx == 0) SAMPLE_RATES else Set(441)

  pure def slotInRange(s: StreamSlot, idx: int): bool = all {
    s.dir == (if (idx == 0) "playback" else "capture"),
    s.pubIdx.in(Set(-1, 0, 1)),
    s.state.in(Set("idle", "starting", "running", "paused", "stopping")),
    s.activeStream.in(Set("none").union(slotStreamIds(idx))),
    s.prevStream.in(if (idx == 0) PREV_STREAMS else Set("none")),
    s.rxBound.subseteq(slotStreamIds(idx)),
    s.sampleRate.in(Set(0).union(slotRates(idx))),
    s.mute.in(CTRL_VALS),
    s.vol.in(CTRL_VALS),
  }

  var audio: AudioState
  val vars = audio

  action init = {
    audio' = {
      devState: "uninit",
      tableOrigin: "none",
      tablePublished: false,
      slots: Map(0 -> emptySlot("playback"), 1 -> emptySlot("capture")),
      ctrlState: "idle",
      ctrlIdx: -1,
      ctrlType: "none",
      ctrlPendingVal: -1,
      ctrlSubmit: "none",
      ctrlReceipt: "none",
      ctrlPublished: false,
      oobError: false,
      reentrancyError: false,
      cbRaceError: false,
      cbAttrError: false,
      ctrlError: false,
      staleRxError: false,
      crossIdxError: false,
      lastOp: "none",
    }
  }

  action devInitReq = {
    nondet origin = oneOf(Set("pre", "drv"))
    val s0 = audio.slots.get(0)
    val s1 = audio.slots.get(1)
    val nextSlots =
      if (origin == "pre")
        Map(0 -> { ...s0, pubIdx: 0 }, 1 -> { ...s1, pubIdx: 1 })
      else
        audio.slots
    all {
      audio.devState == "uninit",
      audio' = {
        ...audio,
        devState: "initing",
        tableOrigin: origin,
        tablePublished: origin == "pre",
        slots: nextSlots,
        lastOp: "other",
      },
    }
  }

  action devInitDone = {
    val s0 = audio.slots.get(0)
    val s1 = audio.slots.get(1)
    val nextSlots =
      if (audio.tableOrigin == "drv" and MODE != "init_pre_only")
        Map(0 -> { ...s0, pubIdx: 0 }, 1 -> { ...s1, pubIdx: 1 })
      else
        audio.slots
    all {
      audio.devState == "initing",
      audio' = {
        ...audio,
        devState: "ready",
        tablePublished: true,
        slots: nextSlots,
        lastOp: "other",
      },
    }
  }

  action streamStartReq = {
    nondet idx = oneOf(PROBE_IDXS)
    nondet sid = oneOf(if (idx == 0) PLAY_STREAM_IDS else CAP_STREAM_IDS)
    nondet rate = oneOf(if (idx == 0) SAMPLE_RATES else Set(441))
    nondet nullStream = oneOf(Bool)
    val inBounds = if (MODE == "idx_oob") idx <= STREAM_NUM else idx < STREAM_NUM
    val isOob = idx >= STREAM_NUM
    val slot = if (isOob) audio.slots.get(0) else audio.slots.get(idx)
    val canStart =
      if (isOob) audio.devState == "ready"
      else if (MODE == "dup_start") audio.devState == "ready"
      else audio.devState == "ready" and slot.state == "idle" and not(slot.bound)
    val isReentry = not(isOob) and (slot.state != "idle" or slot.bound)
    val nextSlot = {
      ...slot,
      state: "starting",
      bound: true,
      activeStream: sid,
      rxBound: slot.rxBound.union(Set(sid)),
      sampleRate: rate,
      cbArmed: false,
    }
    all {
      canStart,
      inBounds,
      not(nullStream),
      audio' = {
        ...audio,
        slots: if (isOob) audio.slots else audio.slots.set(idx, nextSlot),
        oobError: audio.oobError or isOob,
        reentrancyError: audio.reentrancyError or isReentry,
        lastOp: "other",
      },
    }
  }

  action streamStartDoneIdx(idx: int): bool = {
    nondet ok = oneOf(Bool)
    val slot = audio.slots.get(idx)
    val nextSlot =
      if (ok) {
        ...slot,
        state: "running",
      } else {
        ...slot,
        state: "idle",
        bound: if (MODE == "start_leak") true else false,
        activeStream: if (MODE == "start_leak") slot.activeStream else "none",
        rxBound: if (MODE == "start_leak") slot.rxBound else slot.rxBound.exclude(Set(slot.activeStream)),
        sampleRate: if (MODE == "start_leak") slot.sampleRate else 0,
        cbArmed: false,
      }
    all {
      audio.devState == "ready",
      slot.state == "starting",
      audio' = {
        ...audio,
        slots: audio.slots.set(idx, nextSlot),
        lastOp: if (ok) "other" else "start_fail",
      },
    }
  }

  action streamStartDone = any {
    streamStartDoneIdx(0),
    streamStartDoneIdx(1),
  }

  action streamPauseReq = {
    nondet idx = oneOf(VALID_IDXS)
    val slot = audio.slots.get(idx)
    all {
      audio.devState == "ready",
      slot.state == "running",
      audio' = {
        ...audio,
        slots: audio.slots.set(idx, { ...slot, state: "paused", cbArmed: false }),
        lastOp: "other",
      },
    }
  }

  action streamResumeReq = {
    nondet idx = oneOf(VALID_IDXS)
    val slot = audio.slots.get(idx)
    all {
      audio.devState == "ready",
      slot.state == "paused",
      audio' = {
        ...audio,
        slots: audio.slots.set(idx, { ...slot, state: "running" }),
        lastOp: "resume",
      },
    }
  }

  action streamStopReq = {
    nondet idx = oneOf(PROBE_IDXS)
    val inBounds = if (MODE == "idx_oob") idx <= STREAM_NUM else idx < STREAM_NUM
    val isOob = idx >= STREAM_NUM
    val reqSlot = if (isOob) audio.slots.get(0) else audio.slots.get(idx)
    val effIdx = if (not(isOob) and MODE == "misroute_stop" and idx == 1) 0 else idx
    val effSlot = if (isOob) audio.slots.get(0) else audio.slots.get(effIdx)
    val misrouted = not(isOob) and effIdx != idx
    val fromPaused = not(isOob) and reqSlot.state == "paused"
    val nextEffSlot = {
      ...effSlot,
      state: "stopping",
      rxBound: if (MODE == "stop_keep_rx") effSlot.rxBound else effSlot.rxBound.exclude(Set(effSlot.activeStream)),
      cbArmed: if (MODE == "stop_timer_race") effSlot.cbArmed else false,
    }
    all {
      audio.devState == "ready",
      isOob or reqSlot.state == "running" or reqSlot.state == "paused",
      inBounds,
      audio' = {
        ...audio,
        slots: if (isOob) audio.slots else audio.slots.set(effIdx, nextEffSlot),
        oobError: audio.oobError or isOob,
        crossIdxError: audio.crossIdxError or misrouted,
        lastOp: if (fromPaused) "stop_from_paused" else "other",
      },
    }
  }

  action streamStopDoneIdx(idx: int): bool = {
    val slot = audio.slots.get(idx)
    val otherIdx = 1 - idx
    val otherRunning = audio.slots.get(otherIdx).state == "running"
    val nextPrev =
      if (idx == 0 and slot.activeStream == "A") "A" else slot.prevStream
    val nextSlot = {
      ...slot,
      state: "idle",
      bound: false,
      activeStream: "none",
      prevStream: nextPrev,
      rxBound: if (MODE == "stop_keep_rx") slot.rxBound else slot.rxBound.exclude(Set(slot.activeStream)),
      sampleRate: 0,
      cbArmed: if (MODE == "stop_timer_race") slot.cbArmed else false,
    }
    all {
      audio.devState == "ready",
      slot.state == "stopping",
      audio' = {
        ...audio,
        slots: audio.slots.set(idx, nextSlot),
        lastOp: if (otherRunning) "stop_one_keep_other" else "other",
      },
    }
  }

  action streamStopDone = any {
    streamStopDoneIdx(0),
    streamStopDoneIdx(1),
  }

  action ctrlReq = {
    nondet idx = oneOf(PROBE_IDXS)
    nondet ctype = oneOf(CTRL_TYPES)
    nondet cval = oneOf(CTRL_VALS)
    nondet accepted = oneOf(Bool)
    val inBounds = if (MODE == "idx_oob") idx <= STREAM_NUM else idx < STREAM_NUM
    val devOk = if (MODE == "ctrl_uninit") true else audio.devState == "ready"
    val isOob = idx >= STREAM_NUM
    val isCtrlBad = audio.devState != "ready"
    val effIdx = if (not(isOob) and MODE == "misroute_ctrl" and idx == 1) 0 else idx
    val misrouted = not(isOob) and accepted and effIdx != idx
    all {
      devOk,
      audio.ctrlState == "idle",
      inBounds,
      if (isOob) {
        audio' = {
          ...audio,
          oobError: true,
          ctrlError: audio.ctrlError or isCtrlBad,
          lastOp: "other",
        }
      } else if (accepted) {
        audio' = {
          ...audio,
          ctrlState: "pending",
          ctrlIdx: effIdx,
          ctrlType: ctype,
          ctrlPendingVal: cval,
          ctrlSubmit: "accepted",
          ctrlReceipt: "none",
          ctrlPublished: false,
          ctrlError: audio.ctrlError or isCtrlBad,
          crossIdxError: audio.crossIdxError or misrouted,
          lastOp: "other",
        }
      } else {
        audio' = {
          ...audio,
          ctrlState: "idle",
          ctrlIdx: -1,
          ctrlType: "none",
          ctrlPendingVal: -1,
          ctrlSubmit: "rejected",
          ctrlReceipt: "none",
          ctrlPublished: false,
          ctrlError: audio.ctrlError or isCtrlBad,
          lastOp: "other",
        }
      },
    }
  }

  action ctrlDone = {
    nondet ok = oneOf(Bool)
    val slot = audio.slots.get(audio.ctrlIdx)
    val nextMute = if (audio.ctrlType == "mute") audio.ctrlPendingVal else slot.mute
    val nextVol = if (audio.ctrlType == "vol_db" or audio.ctrlType == "vol_pct") audio.ctrlPendingVal else slot.vol
    val nextSlots =
      if (ok) audio.slots.set(audio.ctrlIdx, { ...slot, mute: nextMute, vol: nextVol })
      else audio.slots
    all {
      MODE != "ctrl_no_return",
      audio.ctrlState == "pending",
      audio' = {
        ...audio,
        slots: nextSlots,
        ctrlState: "idle",
        ctrlIdx: -1,
        ctrlType: "none",
        ctrlPendingVal: -1,
        ctrlSubmit: "accepted",
        ctrlReceipt: if (ok) "ok" else "err",
        ctrlPublished: ok,
        lastOp: if (ok) "ctrl_done" else "other",
      },
    }
  }

  action drvArmCallback = {
    nondet idx = oneOf(VALID_IDXS)
    val slot = audio.slots.get(idx)
    all {
      audio.devState == "ready",
      slot.state == "running",
      not(slot.cbArmed),
      audio' = {
        ...audio,
        slots: audio.slots.set(idx, { ...slot, cbArmed: true }),
        lastOp: "other",
      },
    }
  }

  action drvFireCallbackIdx(idx: int): bool = {
    val slot = audio.slots.get(idx)
    val race = audio.devState != "ready" or slot.state != "running" or not(slot.bound)
    val badAttr = slot.pubIdx != idx
    all {
      slot.cbArmed,
      audio' = {
        ...audio,
        slots: audio.slots.set(idx, { ...slot, cbArmed: false }),
        cbRaceError: audio.cbRaceError or race,
        cbAttrError: audio.cbAttrError or badAttr,
        lastOp:
          if (race or badAttr) "other"
          else if (idx == 1) "cb_ok_cap"
          else "cb_ok",
      },
    }
  }

  action drvFireCallback = any {
    drvFireCallbackIdx(0),
    drvFireCallbackIdx(1),
  }

  action streamRxEvent = {
    nondet evStream = oneOf(PLAY_STREAM_IDS)
    val slot = audio.slots.get(0)
    val delivered = evStream.in(slot.rxBound)
    val isStaleRunning = delivered and slot.state == "running" and evStream != slot.activeStream
    val isStaleOther = delivered and (slot.state == "idle" or slot.state == "stopping")
    val isStale = isStaleRunning or isStaleOther
    val isPrevIgnored = not(delivered) and slot.state == "running" and slot.activeStream != "none" and evStream != slot.activeStream and evStream == slot.prevStream
    all {
      audio.devState == "ready",
      audio' = {
        ...audio,
        staleRxError: audio.staleRxError or isStale,
        lastOp:
          if (isPrevIgnored) "rx_evt_stale_ignored"
          else "other",
      },
    }
  }

  action stutter = {
    audio' = audio
  }

  action step = any {
    devInitReq,
    devInitDone,
    streamStartReq,
    streamStartDone,
    streamPauseReq,
    streamResumeReq,
    streamStopReq,
    streamStopDone,
    ctrlReq,
    ctrlDone,
    drvArmCallback,
    drvFireCallback,
    streamRxEvent,
    stutter,
  }

  val invTypeOk = all {
    audio.devState.in(Set("uninit", "initing", "ready")),
    audio.tableOrigin.in(Set("none", "pre", "drv")),
    slotInRange(audio.slots.get(0), 0),
    slotInRange(audio.slots.get(1), 1),
    audio.ctrlState.in(Set("idle", "pending")),
    audio.ctrlIdx.in(Set(-1, 0, 1)),
    audio.ctrlType.in(Set("none", "vol_db", "vol_pct", "mute")),
    audio.ctrlPendingVal.in(Set(-1, 0, 1)),
    audio.ctrlSubmit.in(Set("none", "accepted", "rejected")),
    audio.ctrlReceipt.in(Set("none", "ok", "err")),
  }

  val invDeviceLifecycle = all {
    (audio.devState == "uninit") implies (audio.tableOrigin == "none" and not(audio.tablePublished)),
    (audio.devState != "ready") implies VALID_IDXS.forall(i =>
      val s = audio.slots.get(i)
      s.state == "idle"
        and not(s.bound)
        and s.activeStream == "none"
        and s.rxBound == Set()
        and s.sampleRate == 0
        and not(s.cbArmed)
    ),
  }

  val invStreamIndexIntegrity = all {
    (audio.devState == "ready") implies (
      audio.tablePublished
        and audio.slots.get(0).pubIdx == 0
        and audio.slots.get(1).pubIdx == 1
    ),
    not(audio.cbAttrError),
  }

  val invStreamBinding = VALID_IDXS.forall(i =>
    val s = audio.slots.get(i)
    all {
      (s.state == "idle") implies (not(s.bound) and s.activeStream == "none" and s.sampleRate == 0),
      (s.state != "idle") implies (audio.devState == "ready" and s.bound and s.activeStream.in(slotStreamIds(i)) and s.sampleRate.in(slotRates(i))),
    }
  )

  val invCallbackSafety = all {
    VALID_IDXS.forall(i =>
      val s = audio.slots.get(i)
      s.cbArmed implies (audio.devState == "ready" and s.state == "running" and s.bound)
    ),
    not(audio.cbRaceError),
  }

  val invControlConsistency = all {
    (audio.ctrlState == "idle") implies (audio.ctrlIdx == -1 and audio.ctrlType == "none" and audio.ctrlPendingVal == -1),
    (audio.ctrlState == "pending") implies (
      audio.devState == "ready"
        and audio.ctrlIdx.in(VALID_IDXS)
        and audio.ctrlType.in(CTRL_TYPES)
        and audio.ctrlPendingVal.in(CTRL_VALS)
        and audio.ctrlSubmit == "accepted"
        and audio.ctrlReceipt == "none"
        and not(audio.ctrlPublished)
    ),
    (audio.ctrlSubmit == "none") implies (
      audio.ctrlState == "idle"
        and audio.ctrlReceipt == "none"
        and not(audio.ctrlPublished)
    ),
    (audio.ctrlSubmit == "rejected") implies (
      audio.ctrlState == "idle"
        and audio.ctrlReceipt == "none"
        and not(audio.ctrlPublished)
    ),
    (audio.ctrlReceipt == "err") implies (
      audio.ctrlState == "idle"
        and audio.ctrlSubmit == "accepted"
        and not(audio.ctrlPublished)
    ),
    (audio.ctrlReceipt == "ok") implies (
      audio.ctrlState == "idle"
        and audio.ctrlSubmit == "accepted"
        and audio.ctrlPublished
    ),
    not(audio.ctrlError),
  }

  val invBoundsSafety = not(audio.oobError)
  val invReentrancyGuard = not(audio.reentrancyError)
  val invIndexIsolation = not(audio.crossIdxError)
  val invRxEventAttribution = not(audio.staleRxError)
  val invRxOwnership = all {
    VALID_IDXS.forall(i =>
      val s = audio.slots.get(i)
      all {
        (s.state == "idle" or s.state == "stopping") implies (s.rxBound == Set()),
        (s.state != "idle" and s.state != "stopping") implies (s.rxBound == Set(s.activeStream)),
      }
    ),
    invRxEventAttribution,
  }

  invariant invAll = all {
    invTypeOk,
    invDeviceLifecycle,
    invStreamIndexIntegrity,
    invStreamBinding,
    invCallbackSafety,
    invControlConsistency,
    invBoundsSafety,
    invReentrancyGuard,
    invIndexIsolation,
    invRxOwnership,
  }

  action initInductiveUnready = {
    nondet devState = oneOf(Set("uninit", "initing"))
    nondet origin = oneOf(Set("pre", "drv"))
    val effOrigin = if (devState == "uninit") "none" else origin
    val pub = devState == "initing" and origin == "pre"
    val p0 = if (pub) 0 else -1
    val p1 = if (pub) 1 else -1
    audio' = {
      devState: devState,
      tableOrigin: effOrigin,
      tablePublished: pub,
      slots: Map(
        0 -> { ...emptySlot("playback"), pubIdx: p0 },
        1 -> { ...emptySlot("capture"), pubIdx: p1 },
      ),
      ctrlState: "idle",
      ctrlIdx: -1,
      ctrlType: "none",
      ctrlPendingVal: -1,
      ctrlSubmit: "none",
      ctrlReceipt: "none",
      ctrlPublished: false,
      oobError: false,
      reentrancyError: false,
      cbRaceError: false,
      cbAttrError: false,
      ctrlError: false,
      staleRxError: false,
      crossIdxError: false,
      lastOp: "none",
    }
  }

  action initInductiveReady = {
    nondet origin = oneOf(Set("pre", "drv"))
    nondet s0State = oneOf(Set("idle", "starting", "running", "paused", "stopping"))
    nondet s0Sid = oneOf(PLAY_STREAM_IDS)
    nondet s0Prev = oneOf(PREV_STREAMS)
    nondet s0Rate = oneOf(SAMPLE_RATES)
    nondet s0Cb = oneOf(Bool)
    nondet s0Mute = oneOf(CTRL_VALS)
    nondet s0Vol = oneOf(CTRL_VALS)
    nondet s1State = oneOf(Set("idle", "starting", "running", "paused", "stopping"))
    nondet s1Cb = oneOf(Bool)
    nondet s1Mute = oneOf(CTRL_VALS)
    nondet s1Vol = oneOf(CTRL_VALS)
    nondet ctrlMode = oneOf(Set("none", "rejected", "ok", "err", "pending"))
    nondet ctrlIdx = oneOf(VALID_IDXS)
    nondet ctrlType = oneOf(CTRL_TYPES)
    nondet ctrlVal = oneOf(CTRL_VALS)

    val a0 = if (s0State == "idle") "none" else s0Sid
    val r0 = if (s0State == "idle") 0 else s0Rate
    val rx0 = if (s0State == "idle" or s0State == "stopping") Set() else Set(a0)
    val cb0 = s0State == "running" and s0Cb

    val a1 = if (s1State == "idle") "none" else "C"
    val r1 = if (s1State == "idle") 0 else 441
    val rx1 = if (s1State == "idle" or s1State == "stopping") Set() else Set(a1)
    val cb1 = s1State == "running" and s1Cb

    val cState = if (ctrlMode == "pending") "pending" else "idle"
    val cIdx = if (ctrlMode == "pending") ctrlIdx else -1
    val cType = if (ctrlMode == "pending") ctrlType else "none"
    val cVal = if (ctrlMode == "pending") ctrlVal else -1
    val cSub =
      if (ctrlMode == "none") "none"
      else if (ctrlMode == "rejected") "rejected"
      else "accepted"
    val cRec =
      if (ctrlMode == "ok") "ok"
      else if (ctrlMode == "err") "err"
      else "none"
    val cPub = ctrlMode == "ok"

    audio' = {
      devState: "ready",
      tableOrigin: origin,
      tablePublished: true,
      slots: Map(
        0 -> {
          dir: "playback",
          pubIdx: 0,
          state: s0State,
          bound: s0State != "idle",
          activeStream: a0,
          prevStream: s0Prev,
          rxBound: rx0,
          sampleRate: r0,
          cbArmed: cb0,
          mute: s0Mute,
          vol: s0Vol,
        },
        1 -> {
          dir: "capture",
          pubIdx: 1,
          state: s1State,
          bound: s1State != "idle",
          activeStream: a1,
          prevStream: "none",
          rxBound: rx1,
          sampleRate: r1,
          cbArmed: cb1,
          mute: s1Mute,
          vol: s1Vol,
        },
      ),
      ctrlState: cState,
      ctrlIdx: cIdx,
      ctrlType: cType,
      ctrlPendingVal: cVal,
      ctrlSubmit: cSub,
      ctrlReceipt: cRec,
      ctrlPublished: cPub,
      oobError: false,
      reentrancyError: false,
      cbRaceError: false,
      cbAttrError: false,
      ctrlError: false,
      staleRxError: false,
      crossIdxError: false,
      lastOp: "none",
    }
  }

  action initInductive = any {
    initInductiveUnready,
    initInductiveReady,
  }

  val witnessPlaybackRunning =
    audio.devState == "ready" and audio.slots.get(0).state == "running" and audio.slots.get(0).cbArmed
  val witnessCaptureCbDone =
    audio.devState == "ready" and audio.slots.get(1).state == "running" and audio.lastOp == "cb_ok_cap"
  val witnessPauseResume =
    audio.devState == "ready"
      and (audio.slots.get(0).state == "running" or audio.slots.get(1).state == "running")
      and audio.lastOp == "resume"
  val witnessStopFromPaused =
    audio.devState == "ready"
      and (audio.slots.get(0).state == "stopping" or audio.slots.get(1).state == "stopping")
      and audio.lastOp == "stop_from_paused"
  val witnessStartFailRollback =
    audio.devState == "ready"
      and audio.slots.get(0).state == "idle"
      and not(audio.slots.get(0).bound)
      and audio.lastOp == "start_fail"
  val witnessCtrlApplied =
    audio.devState == "ready"
      and audio.ctrlState == "idle"
      and audio.ctrlReceipt == "ok"
      and audio.ctrlPublished
      and audio.slots.get(0).mute == 1
      and audio.slots.get(0).vol == 1
      and audio.lastOp == "ctrl_done"
  val witnessStaleStreamEventIgnored =
    audio.devState == "ready"
      and audio.slots.get(0).state == "running"
      and audio.slots.get(0).activeStream == "B"
      and audio.slots.get(0).prevStream == "A"
      and not("A".in(audio.slots.get(0).rxBound))
      and audio.lastOp == "rx_evt_stale_ignored"
  val witnessDualStreamRunning =
    audio.devState == "ready"
      and audio.slots.get(0).state == "running"
      and audio.slots.get(1).state == "running"
  val witnessStopOneKeepOther =
    audio.devState == "ready"
      and audio.slots.get(0).state == "idle"
      and audio.slots.get(1).state == "running"
      and audio.lastOp == "stop_one_keep_other"
  val witnessDrvPublishedInitCb =
    audio.devState == "ready"
      and audio.tableOrigin == "drv"
      and audio.tablePublished
      and audio.slots.get(0).pubIdx == 0
      and audio.slots.get(1).pubIdx == 1
      and audio.lastOp == "cb_ok"
  val witnessCtrlRejected =
    audio.devState == "ready"
      and audio.ctrlState == "idle"
      and audio.ctrlSubmit == "rejected"
      and audio.ctrlReceipt == "none"
      and not(audio.ctrlPublished)
  val witnessCtrlDoneErr =
    audio.devState == "ready"
      and audio.ctrlState == "idle"
      and audio.ctrlSubmit == "accepted"
      and audio.ctrlReceipt == "err"
      and not(audio.ctrlPublished)

  val notWitnessPlaybackRunning = not(witnessPlaybackRunning)
  val notWitnessCaptureCbDone = not(witnessCaptureCbDone)
  val notWitnessPauseResume = not(witnessPauseResume)
  val notWitnessStopFromPaused = not(witnessStopFromPaused)
  val notWitnessStartFailRollback = not(witnessStartFailRollback)
  val notWitnessCtrlApplied = not(witnessCtrlApplied)
  val notWitnessStaleStreamEventIgnored = not(witnessStaleStreamEventIgnored)
  val notWitnessDualStreamRunning = not(witnessDualStreamRunning)
  val notWitnessStopOneKeepOther = not(witnessStopOneKeepOther)
  val notWitnessDrvPublishedInitCb = not(witnessDrvPublishedInitCb)
  val notWitnessCtrlRejected = not(witnessCtrlRejected)
  val notWitnessCtrlDoneErr = not(witnessCtrlDoneErr)

  temporal propInitTerminates =
    devInitDone.weakFair(vars) implies
      always(
        (audio.devState == "initing") implies eventually(audio.devState == "ready")
      )

  temporal propStartTerminates =
    (streamStartDoneIdx(0).weakFair(vars) and streamStartDoneIdx(1).weakFair(vars)) implies
      always(
        all {
          (audio.slots.get(0).state == "starting") implies
            eventually(audio.slots.get(0).state == "running" or audio.slots.get(0).state == "idle"),
          (audio.slots.get(1).state == "starting") implies
            eventually(audio.slots.get(1).state == "running" or audio.slots.get(1).state == "idle"),
        }
      )

  temporal propStopTerminates =
    (streamStopDoneIdx(0).weakFair(vars) and streamStopDoneIdx(1).weakFair(vars)) implies
      always(
        all {
          (audio.slots.get(0).state == "stopping") implies eventually(audio.slots.get(0).state == "idle"),
          (audio.slots.get(1).state == "stopping") implies eventually(audio.slots.get(1).state == "idle"),
        }
      )

  temporal propCtrlTerminates =
    ctrlDone.weakFair(vars) implies
      always(
        (audio.ctrlState == "pending" and audio.ctrlSubmit == "accepted") implies
          eventually(audio.ctrlState == "idle" and audio.ctrlReceipt.in(Set("ok", "err")))
      )

  temporal propCallbackProgress =
    (drvFireCallbackIdx(0).weakFair(vars) and drvFireCallbackIdx(1).weakFair(vars)) implies
      always(
        all {
          audio.slots.get(0).cbArmed implies eventually(not(audio.slots.get(0).cbArmed)),
          audio.slots.get(1).cbArmed implies eventually(not(audio.slots.get(1).cbArmed)),
        }
      )
}

module vsf_audio {
  import vsf_audio_core(MODE = "contract").*
}

module vsf_audio_mut_idx_oob {
  import vsf_audio_core(MODE = "idx_oob").*
}

module vsf_audio_mut_start_leak {
  import vsf_audio_core(MODE = "start_leak").*
}

module vsf_audio_mut_dup_start {
  import vsf_audio_core(MODE = "dup_start").*
}

module vsf_audio_mut_stop_timer_race {
  import vsf_audio_core(MODE = "stop_timer_race").*
}

module vsf_audio_mut_ctrl_uninit {
  import vsf_audio_core(MODE = "ctrl_uninit").*
}

module vsf_audio_mut_stop_keep_rx {
  import vsf_audio_core(MODE = "stop_keep_rx").*
}

module vsf_audio_mut_misroute_stop {
  import vsf_audio_core(MODE = "misroute_stop").*
}

module vsf_audio_mut_misroute_ctrl {
  import vsf_audio_core(MODE = "misroute_ctrl").*
}

module vsf_audio_mut_init_pre_only {
  import vsf_audio_core(MODE = "init_pre_only").*
}

module vsf_audio_mut_ctrl_no_return {
  import vsf_audio_core(MODE = "ctrl_no_return").*
}
