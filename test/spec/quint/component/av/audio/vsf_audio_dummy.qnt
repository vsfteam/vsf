// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_audio_dummy_fixed", "main": "vsf_audio_dummy_fixed", "expect": "pass", "invariants": ["invAll"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c", "smoke": true}, {"id": "vsf_audio_dummy_live", "main": "vsf_audio_dummy_fixed", "expect": "pass", "temporal": ["propPlaybackDrains"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c", "smoke": true}, {"id": "vsf_audio_dummy_mut_no_rearm_read", "main": "vsf_audio_dummy_mut_no_rearm_read", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c", "smoke": true}, {"id": "vsf_audio_dummy_mut_stop_leak", "main": "vsf_audio_dummy_mut_stop_leak", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/dummy/vsf_audio_dummy.c"}]}
// VSF Dummy Audio Driver Formal Specification (Quint)
//
// Models concrete state of vk_audio_dummy_dev_t + vsf_simple_stream notification latch
// (source/component/av/audio/driver/dummy/vsf_audio_dummy.{h,c}) with zero helper flags:
//   - Playback stream (CAP = 4, THRESHOLD = 2): dataSize, rxReady, rxDataNotified, rxEvthandlerBound
//   - Playback driver ctx: isPlaying, isTiming, timerArmed, boundStream ("none" | "A" | "B")
//   - Capture driver ctx: isCapturing, capTimerArmed, capDataSize, txReady
//
// Variants:
//   1. dummy_fixed: clears rxDataNotified via 0-byte read when dataSize < THRESHOLD,
//      cancels timer and clears rx.evthandler on stop, and produces frame-aligned capture ticks.
//   2. dummy_mut_no_rearm_read: omits vsf_stream_read(stream, NULL, 0) when dataSize < THRESHOLD,
//      leaving rxDataNotified latched so subsequent writes >= THRESHOLD never wake playback.
//   3. dummy_mut_stop_leak: omits timer removal and rx.evthandler clear on playback stop.

module vsf_audio_dummy_core {
  const REARM_ON_SHORT_WRITE: bool
  const CLEAN_STOP: bool

  pure val CAP = 4
  pure val THRESHOLD = 2
  pure val MAX_PRODUCED = 4

  var isPlaying: bool
  var isTiming: bool
  var timerArmed: bool
  var boundStream: str
  var dataSize: int
  var totalProduced: int
  var rxReady: bool
  var rxDataNotified: bool
  var rxEvthandlerBound: bool

  var isCapturing: bool
  var capTimerArmed: bool
  var capDataSize: int
  var txReady: bool

  val vars = (
    isPlaying, isTiming, timerArmed, boundStream, dataSize, totalProduced, rxReady,
    rxDataNotified, rxEvthandlerBound, isCapturing, capTimerArmed, capDataSize, txReady
  )

  // Models __vk_audio_dummy_playback(dev)
  pure def tryPlaybackStep(
    playing: bool, timing: bool, armed: bool, ds: int, notified: bool
  ): (bool, bool, int, bool) = {
    if (not(playing) or timing) (timing, armed, ds, notified)
    else if (ds >= THRESHOLD) {
      val rem = ds - THRESHOLD
      // vsf_stream_read(..., THRESHOLD) clears rx.data_notified when rem == 0 (or re-evaluates)
      (true, true, rem, false)
    } else if (REARM_ON_SHORT_WRITE) {
      // vsf_stream_read(stream, NULL, 0) clears rx.data_notified so next write fires ON_IN
      (timing, armed, ds, false)
    } else {
      (timing, armed, ds, notified)
    }
  }

  action init = all {
    isPlaying' = false,
    isTiming' = false,
    timerArmed' = false,
    boundStream' = "none",
    dataSize' = 0,
    totalProduced' = 0,
    rxReady' = false,
    rxDataNotified' = false,
    rxEvthandlerBound' = false,
    isCapturing' = false,
    capTimerArmed' = false,
    capDataSize' = 0,
    txReady' = false,
  }

  action actPlaybackStart = {
    val pb = tryPlaybackStep(true, false, false, dataSize, rxDataNotified)
    all {
      not(isPlaying),
      boundStream == "none",
      isPlaying' = true,
      boundStream' = "A",
      rxReady' = true,
      rxEvthandlerBound' = true,
      isTiming' = pb._1,
      timerArmed' = pb._2,
      dataSize' = pb._3,
      totalProduced' = totalProduced,
      rxDataNotified' = pb._4,
      isCapturing' = isCapturing,
      capTimerArmed' = capTimerArmed,
      capDataSize' = capDataSize,
      txReady' = txReady,
    }
  }

  // Producer writes 1 or 2 frames; vsf_simple_stream fires VSF_STREAM_ON_IN iff rxReady && !rxDataNotified
  action actProducerWrite = {
    nondet n = oneOf(Set(1, 2))
    val nextDs = dataSize + n
    val firesOnIn = rxReady and rxEvthandlerBound and not(rxDataNotified)
    val latchedNotified = if (rxReady) true else rxDataNotified
    val pb =
      if (firesOnIn and isPlaying)
        tryPlaybackStep(isPlaying, isTiming, timerArmed, nextDs, latchedNotified)
      else
        (isTiming, timerArmed, nextDs, latchedNotified)
    all {
      dataSize + n <= CAP,
      totalProduced + n <= MAX_PRODUCED,
      isTiming' = pb._1,
      timerArmed' = pb._2,
      dataSize' = pb._3,
      totalProduced' = totalProduced + n,
      rxDataNotified' = pb._4,
      isPlaying' = isPlaying,
      boundStream' = boundStream,
      rxReady' = rxReady,
      rxEvthandlerBound' = rxEvthandlerBound,
      isCapturing' = isCapturing,
      capTimerArmed' = capTimerArmed,
      capDataSize' = capDataSize,
      txReady' = txReady,
    }
  }

  // Playback callback timer expires
  action actPlaybackTimer = {
    val pb =
      if (isPlaying)
        tryPlaybackStep(true, false, false, dataSize, rxDataNotified)
      else
        (false, false, dataSize, rxDataNotified)
    all {
      timerArmed,
      isTiming' = pb._1,
      timerArmed' = pb._2,
      dataSize' = pb._3,
      totalProduced' = totalProduced,
      rxDataNotified' = pb._4,
      isPlaying' = isPlaying,
      boundStream' = boundStream,
      rxReady' = rxReady,
      rxEvthandlerBound' = rxEvthandlerBound,
      isCapturing' = isCapturing,
      capTimerArmed' = capTimerArmed,
      capDataSize' = capDataSize,
      txReady' = txReady,
    }
  }

  action actPlaybackStop = all {
    isPlaying,
    isPlaying' = false,
    isTiming' = false,
    boundStream' = "none",
    if (CLEAN_STOP) all {
      timerArmed' = false,
      rxReady' = false,
      rxEvthandlerBound' = false,
      rxDataNotified' = false,
    } else all {
      timerArmed' = timerArmed,
      rxReady' = rxReady,
      rxEvthandlerBound' = rxEvthandlerBound,
      rxDataNotified' = rxDataNotified,
    },
    dataSize' = dataSize,
    totalProduced' = totalProduced,
    isCapturing' = isCapturing,
    capTimerArmed' = capTimerArmed,
    capDataSize' = capDataSize,
    txReady' = txReady,
  }

  action actCaptureStart = all {
    not(isCapturing),
    isCapturing' = true,
    capTimerArmed' = true,
    txReady' = true,
    capDataSize' = capDataSize,
    isPlaying' = isPlaying, isTiming' = isTiming, timerArmed' = timerArmed,
    boundStream' = boundStream, dataSize' = dataSize, totalProduced' = totalProduced, rxReady' = rxReady,
    rxDataNotified' = rxDataNotified, rxEvthandlerBound' = rxEvthandlerBound,
  }

  action actCaptureTimer = {
    val free = CAP - capDataSize
    val writeFrames = if (free >= THRESHOLD) THRESHOLD else free
    all {
      capTimerArmed,
      capDataSize' = (if (isCapturing) (capDataSize + writeFrames) else capDataSize),
      capTimerArmed' = isCapturing,
      isCapturing' = isCapturing,
      txReady' = txReady,
      isPlaying' = isPlaying, isTiming' = isTiming, timerArmed' = timerArmed,
      boundStream' = boundStream, dataSize' = dataSize, totalProduced' = totalProduced, rxReady' = rxReady,
      rxDataNotified' = rxDataNotified, rxEvthandlerBound' = rxEvthandlerBound,
    }
  }

  action actCaptureConsumerRead = all {
    capDataSize > 0,
    capDataSize' = 0,
    isCapturing' = isCapturing, capTimerArmed' = capTimerArmed, txReady' = txReady,
    isPlaying' = isPlaying, isTiming' = isTiming, timerArmed' = timerArmed,
    boundStream' = boundStream, dataSize' = dataSize, totalProduced' = totalProduced, rxReady' = rxReady,
    rxDataNotified' = rxDataNotified, rxEvthandlerBound' = rxEvthandlerBound,
  }

  action actCaptureStop = all {
    isCapturing,
    isCapturing' = false,
    capTimerArmed' = false,
    txReady' = false,
    capDataSize' = capDataSize,
    isPlaying' = isPlaying, isTiming' = isTiming, timerArmed' = timerArmed,
    boundStream' = boundStream, dataSize' = dataSize, totalProduced' = totalProduced, rxReady' = rxReady,
    rxDataNotified' = rxDataNotified, rxEvthandlerBound' = rxEvthandlerBound,
  }

  action step = any {
    actPlaybackStart,
    actProducerWrite,
    actPlaybackTimer,
    actPlaybackStop,
    actCaptureStart,
    actCaptureTimer,
    actCaptureConsumerRead,
    actCaptureStop,
  }

  // Pure concrete invariants (zero helper flags):
  // 1. Whenever playback is active and >= THRESHOLD data is buffered, timer MUST be armed
  //    (otherwise stream notification was lost and playback stalls permanently!)
  val invPlaybackNeverStallsAboveThreshold: bool =
    (isPlaying and dataSize >= THRESHOLD) implies (isTiming and timerArmed)

  // 2. When playback is stopped, timer is removed and RX terminal & evthandler are unbound
  val invStoppedClean: bool = all {
    not(isPlaying) implies (boundStream == "none" and not(isTiming) and not(timerArmed) and not(rxReady) and not(rxEvthandlerBound)),
    not(isCapturing) implies (not(capTimerArmed) and not(txReady)),
  }

  val invBounds: bool = all {
    dataSize >= 0 and dataSize <= CAP,
    capDataSize >= 0 and capDataSize <= CAP,
  }

  val invAll: bool = all {
    invPlaybackNeverStallsAboveThreshold,
    invStoppedClean,
    invBounds,
  }

  temporal propPlaybackDrains =
    actPlaybackTimer.weakFair(vars) implies
      always((isPlaying and dataSize >= THRESHOLD) implies eventually(not(isPlaying) or dataSize < THRESHOLD))
}

module vsf_audio_dummy_fixed {
  import vsf_audio_dummy_core(REARM_ON_SHORT_WRITE = true, CLEAN_STOP = true).*
}

module vsf_audio_dummy_mut_no_rearm_read {
  import vsf_audio_dummy_core(REARM_ON_SHORT_WRITE = false, CLEAN_STOP = true).*
}

module vsf_audio_dummy_mut_stop_leak {
  import vsf_audio_dummy_core(REARM_ON_SHORT_WRITE = true, CLEAN_STOP = false).*
}
