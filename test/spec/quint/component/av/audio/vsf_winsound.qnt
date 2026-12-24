// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_winsound_fixed", "main": "vsf_winsound_fixed", "expect": "pass", "invariants": ["invAll"], "source": "source/component/av/audio/driver/winsound/vsf_winsound.c", "smoke": true}, {"id": "vsf_winsound_live", "main": "vsf_winsound_fixed", "expect": "pass", "temporal": ["propStopTerminates"], "source": "source/component/av/audio/driver/winsound/vsf_winsound.c", "smoke": true}, {"id": "vsf_winsound_mut_pop_one_done", "main": "vsf_winsound_mut_pop_one_done", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/winsound/vsf_winsound.c", "smoke": true}, {"id": "vsf_winsound_mut_reclaim_without_whdr_done", "main": "vsf_winsound_mut_reclaim_without_whdr_done", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/winsound/vsf_winsound.c", "smoke": true}, {"id": "vsf_winsound_mut_close_without_unprepare", "main": "vsf_winsound_mut_close_without_unprepare", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/winsound/vsf_winsound.c", "smoke": true}, {"id": "vsf_winsound_mut_drop_prestart_volume", "main": "vsf_winsound_mut_drop_prestart_volume", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/winsound/vsf_winsound.c"}]}
// VSF WinSound (WinMM waveOut/waveIn) Driver Formal Specification (Quint)
//
// Models concrete state of vk_winsound_dev_t + Win32 auto-reset Event + WinMM WAVEHDR ring
// (source/component/av/audio/driver/winsound/vsf_winsound.{h,c}) with zero helper flags:
//   - WAVEHDR ring of NUM_BUFS = 2 (each PERIOD = 2 frames), states: "free" | "prepared" | "queued" | "done"
//   - Win32 auto-reset hEvent: eventSignaled (multiple hardware completions coalesce into 1 bit)
//   - Single-owner irq_thread + stop_eda handoff: isPlaying, stopPending, hwoOpen
//   - Hardware volume sync: cached playback_ctx.volume vs WinMM waveOutSetVolume hwVolume
//
// Variants:
//   1. vsf_winsound_fixed: checks WHDR_DONE and drains ALL completed headers per wakeup, closes hwo
//      only after waveOutReset + waveOutUnprepareHeader on irq_thread, and syncs cached volume on start.
//   2. vsf_winsound_mut_pop_one_done: upstream pops at most 1 header per WaitForSingleObject,
//      stranding coalesced WHDR_DONE buffers when 2 buffers complete before wakeup.
//   3. vsf_winsound_mut_reclaim_without_whdr_done: upstream decrements buffer_taken on any wakeup
//      without checking WHDR_DONE, desynchronizing buffer_taken from in-flight WinMM buffers.
//   4. vsf_winsound_mut_close_without_unprepare: upstream closes hwo directly without Reset + Unprepare.
//   5. vsf_winsound_mut_drop_prestart_volume: volume set via vk_audio_control before vk_audio_start
//      is not applied to waveOutSetVolume when hwo opens.

module vsf_winsound_core {
  const DRAIN_ALL_DONE: bool
  const CHECK_WHDR_DONE: bool
  const UNPREPARE_BEFORE_CLOSE: bool
  const APPLY_VOLUME_ON_START: bool

  pure val NUM_BUFS = 2
  pure val PERIOD = 2
  pure val MAX_TOTAL = 6
  pure val BUF_IDXS = Set(0, 1)

  var isPlaying: bool
  var stopPending: bool
  var hwoOpen: bool
  var eventSignaled: bool

  var hdrState: int -> str
  var bufferTaken: int
  var playIdx: int
  var fillIdx: int

  var streamAvail: int
  var totalWritten: int
  var volume: int
  var hwVolume: int

  val vars = (
    isPlaying, stopPending, hwoOpen, eventSignaled, hdrState,
    bufferTaken, playIdx, fillIdx, streamAvail, totalWritten, volume, hwVolume
  )

  pure def reclaimOne(
    hs: int -> str, taken: int, pidx: int
  ): (int -> str, int, int) = {
    if (taken > 0 and hs.get(pidx) == "done") {
      (hs.set(pidx, "prepared"), taken - 1, (pidx + 1) % NUM_BUFS)
    } else if (not(CHECK_WHDR_DONE) and taken > 0) {
      (hs, taken - 1, (pidx + 1) % NUM_BUFS)
    } else {
      (hs, taken, pidx)
    }
  }

  pure def fillOne(
    hs: int -> str, taken: int, fidx: int, avail: int
  ): (int -> str, int, int, int) = {
    if (taken >= NUM_BUFS or hs.get(fidx) != "prepared") {
      (hs, taken, fidx, avail)
    } else if (avail >= PERIOD) {
      (hs.set(fidx, "queued"), taken + 1, (fidx + 1) % NUM_BUFS, avail - PERIOD)
    } else if (taken == 0 and avail > 0) {
      (hs.set(fidx, "queued"), taken + 1, (fidx + 1) % NUM_BUFS, 0)
    } else {
      (hs, taken, fidx, avail)
    }
  }

  action init = all {
    isPlaying' = false,
    stopPending' = false,
    hwoOpen' = false,
    eventSignaled' = false,
    hdrState' = Map(0 -> "free", 1 -> "free"),
    bufferTaken' = 0,
    playIdx' = 0,
    fillIdx' = 0,
    streamAvail' = 0,
    totalWritten' = 0,
    volume' = 2,
    hwVolume' = 2,
  }

  // vk_audio_control(VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, val)
  action actSetVolume = {
    nondet v = oneOf(Set(0, 1, 2))
    all {
      volume' = v,
      hwVolume' = (if (isPlaying and hwoOpen) v else hwVolume),
      isPlaying' = isPlaying, stopPending' = stopPending, hwoOpen' = hwoOpen,
      eventSignaled' = eventSignaled, hdrState' = hdrState,
      bufferTaken' = bufferTaken, playIdx' = playIdx, fillIdx' = fillIdx,
      streamAvail' = streamAvail, totalWritten' = totalWritten,
    }
  }

  // vk_audio_start(playback)
  action actStart = all {
    not(isPlaying),
    not(stopPending),
    not(hwoOpen),
    isPlaying' = true,
    stopPending' = false,
    hwoOpen' = true,
    eventSignaled' = true,
    hdrState' = Map(0 -> "prepared", 1 -> "prepared"),
    bufferTaken' = 0,
    playIdx' = 0,
    fillIdx' = 0,
    volume' = volume,
    hwVolume' = (if (APPLY_VOLUME_ON_START) volume else 2),
    streamAvail' = streamAvail,
    totalWritten' = totalWritten,
  }

  // Producer writes 1 or 2 PCM frames into playback stream and signals hEvent if playing
  action actStreamWrite = {
    nondet n = oneOf(Set(1, 2))
    all {
      totalWritten + n <= MAX_TOTAL,
      streamAvail' = streamAvail + n,
      totalWritten' = totalWritten + n,
      eventSignaled' = (if (isPlaying) true else eventSignaled),
      isPlaying' = isPlaying, stopPending' = stopPending, hwoOpen' = hwoOpen,
      hdrState' = hdrState, bufferTaken' = bufferTaken, playIdx' = playIdx, fillIdx' = fillIdx,
      volume' = volume, hwVolume' = hwVolume,
    }
  }

  // WinMM hardware completes oldest queued WAVEHDR in FIFO order and signals auto-reset hEvent
  action actHwCompleteOldest = {
    val idx0Queued = (hdrState.get(playIdx) == "queued")
    val idx1 = (playIdx + 1) % NUM_BUFS
    val target = if (idx0Queued) playIdx else idx1
    all {
      hwoOpen,
      bufferTaken > 0,
      idx0Queued or (hdrState.get(playIdx) == "done" and hdrState.get(idx1) == "queued"),
      hdrState' = hdrState.set(target, "done"),
      eventSignaled' = true,
      isPlaying' = isPlaying, stopPending' = stopPending, hwoOpen' = hwoOpen,
      bufferTaken' = bufferTaken, playIdx' = playIdx, fillIdx' = fillIdx,
      streamAvail' = streamAvail, totalWritten' = totalWritten,
      volume' = volume, hwVolume' = hwVolume,
    }
  }

  // vk_audio_stop(playback) initiates stop
  action actStopReq = all {
    isPlaying,
    not(stopPending),
    if (UNPREPARE_BEFORE_CLOSE) all {
      isPlaying' = false,
      stopPending' = true,
      eventSignaled' = true,
      hwoOpen' = hwoOpen,
      hdrState' = hdrState,
      bufferTaken' = bufferTaken,
      playIdx' = playIdx,
      fillIdx' = fillIdx,
    } else all {
      isPlaying' = false,
      stopPending' = false,
      hwoOpen' = false,
      eventSignaled' = eventSignaled,
      hdrState' = hdrState,
      bufferTaken' = 0,
      playIdx' = 0,
      fillIdx' = 0,
    },
    streamAvail' = streamAvail, totalWritten' = totalWritten,
    volume' = volume, hwVolume' = hwVolume,
  }

  // Single-owner irq_thread wakes on WaitForSingleObject(hEvent) (auto-resets eventSignaled = false)
  action actIrqThreadWake = all {
    eventSignaled,
    eventSignaled' = false,
    if (stopPending) all {
      hwoOpen' = false,
      stopPending' = false,
      hdrState' = Map(0 -> "free", 1 -> "free"),
      bufferTaken' = 0,
      playIdx' = 0,
      fillIdx' = 0,
      streamAvail' = streamAvail,
    } else if (not(isPlaying) or not(hwoOpen)) all {
      hwoOpen' = hwoOpen,
      stopPending' = stopPending,
      hdrState' = hdrState,
      bufferTaken' = bufferTaken,
      playIdx' = playIdx,
      fillIdx' = fillIdx,
      streamAvail' = streamAvail,
    } else {
      val r1 = reclaimOne(hdrState, bufferTaken, playIdx)
      val r2 = if (DRAIN_ALL_DONE) reclaimOne(r1._1, r1._2, r1._3) else r1
      val f1 = fillOne(r2._1, r2._2, fillIdx, streamAvail)
      val f2 = fillOne(f1._1, f1._2, f1._3, f1._4)
      all {
        hwoOpen' = hwoOpen,
        stopPending' = stopPending,
        hdrState' = f2._1,
        bufferTaken' = f2._2,
        playIdx' = r2._3,
        fillIdx' = f2._3,
        streamAvail' = f2._4,
      }
    },
    isPlaying' = isPlaying,
    totalWritten' = totalWritten,
    volume' = volume,
    hwVolume' = hwVolume,
  }

  action step = any {
    actSetVolume,
    actStart,
    actStreamWrite,
    actHwCompleteOldest,
    actStopReq,
    actIrqThreadWake,
  }

  // Pure concrete invariants (zero helper flags):
  // 1. Closing waveOut without Reset + Unprepare leaves prepared/queued headers dangling
  val invWinmmHandleClean: bool =
    not(hwoOpen) implies BUF_IDXS.forall(i => hdrState.get(i) == "free")

  // 2. bufferTaken always equals the exact number of queued/done WinMM headers
  val invBufferTakenMatchesHw: bool =
    hwoOpen implies (
      BUF_IDXS.filter(i => hdrState.get(i) == "queued" or hdrState.get(i) == "done").size() == bufferTaken
    )

  // 3. When hEvent is quiescent (eventSignaled == false) while playing, no WHDR_DONE buffer
  //    may remain stranded unreclaimed (catches coalesced event slot leak)
  val invNoStrandedDoneWhenQuiescent: bool =
    (isPlaying and not(eventSignaled)) implies BUF_IDXS.forall(i => hdrState.get(i) != "done")

  // 4. While playing, hardware waveOut volume matches the requested volume (including pre-start mute)
  val invHwVolumeSynced: bool =
    (isPlaying and hwoOpen) implies (hwVolume == volume)

  val invAll: bool = all {
    invWinmmHandleClean,
    invBufferTakenMatchesHw,
    invNoStrandedDoneWhenQuiescent,
    invHwVolumeSynced,
  }

  temporal propStopTerminates =
    actIrqThreadWake.weakFair(vars) implies
      always(stopPending implies eventually(not(stopPending) and not(hwoOpen)))
}

module vsf_winsound_fixed {
  import vsf_winsound_core(
    DRAIN_ALL_DONE = true,
    CHECK_WHDR_DONE = true,
    UNPREPARE_BEFORE_CLOSE = true,
    APPLY_VOLUME_ON_START = true
  ).*
}

module vsf_winsound_mut_pop_one_done {
  import vsf_winsound_core(
    DRAIN_ALL_DONE = false,
    CHECK_WHDR_DONE = true,
    UNPREPARE_BEFORE_CLOSE = true,
    APPLY_VOLUME_ON_START = true
  ).*
}

module vsf_winsound_mut_reclaim_without_whdr_done {
  import vsf_winsound_core(
    DRAIN_ALL_DONE = true,
    CHECK_WHDR_DONE = false,
    UNPREPARE_BEFORE_CLOSE = true,
    APPLY_VOLUME_ON_START = true
  ).*
}

module vsf_winsound_mut_close_without_unprepare {
  import vsf_winsound_core(
    DRAIN_ALL_DONE = true,
    CHECK_WHDR_DONE = true,
    UNPREPARE_BEFORE_CLOSE = false,
    APPLY_VOLUME_ON_START = true
  ).*
}

module vsf_winsound_mut_drop_prestart_volume {
  import vsf_winsound_core(
    DRAIN_ALL_DONE = true,
    CHECK_WHDR_DONE = true,
    UNPREPARE_BEFORE_CLOSE = true,
    APPLY_VOLUME_ON_START = false
  ).*
}
