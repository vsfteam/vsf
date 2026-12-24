// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_audio_i2s_fixed", "main": "vsf_audio_i2s_fixed", "expect": "pass", "invariants": ["invAll"], "source": "source/component/av/audio/driver/i2s/vsf_audio_i2s.c", "smoke": true}, {"id": "vsf_audio_i2s_mut_stop_nofini", "main": "vsf_audio_i2s_mut_stop_nofini", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/i2s/vsf_audio_i2s.c", "smoke": true}, {"id": "vsf_audio_i2s_mut_isr_writes_producer", "main": "vsf_audio_i2s_mut_isr_writes_producer", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/i2s/vsf_audio_i2s.c"}, {"id": "vsf_audio_i2s_mut_zerocopy_underrun_stale", "main": "vsf_audio_i2s_mut_zerocopy_underrun_stale", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/driver/i2s/vsf_audio_i2s.c", "smoke": true}, {"id": "vsf_audio_i2s_rate_fixed", "main": "vsf_audio_i2s_rate_fixed", "expect": "pass", "invariants": ["invRateHzAndRoundtrip"], "source": "source/component/av/audio/driver/i2s/vsf_audio_i2s.c", "smoke": true}, {"id": "vsf_audio_i2s_mut_rate_no_100hz_scale", "main": "vsf_audio_i2s_mut_rate_no_100hz_scale", "expect": "violation", "invariants": ["invRateHzAndRoundtrip"], "source": "source/component/av/audio/driver/i2s/vsf_audio_i2s.c", "smoke": true}]}
// VSF I2S Audio Driver Formal Specification (Quint)
//
// Models concrete state of vk_audio_i2s_dev_t + SPSC vsf_mem_stream_t + circular I2S DMA
// (source/component/av/audio/driver/i2s/vsf_audio_i2s.{h,c}) with zero helper flags:
//   - SPSC vsf_mem_stream_t (CAP = 4, HALF = 2): rpos, wpos, dataSize, isWriting, prodSnapWpos,
//     rxReady, rxHandlerBound, streamBuf[0..3] (0 = silence, 1..2 = PCM sample).
//   - vk_audio_i2s_dev_t: boundStream ("none" | "S"), streamStarted, ticktock, dmaBuf[0..3].
//   - Hardware I2S TX circular DMA: hwTxEnabled, hwActiveHalf (0 | 1), lastPlayedHalfVal.
//
// Variants:
//   1. i2s_pingpong_fixed: dedicated ping-pong playback_buffer, pure RX read + tail zero-fill in ISR,
//      stop calls vsf_i2s_tx_fini and unbinds RX before clearing audio_stream->stream.
//   2. i2s_mut_stop_nofini: upstream 94a6e7c0f stop clears audio_stream->stream without tx_fini.
//   3. i2s_mut_isr_writes_producer: 8903a559b ISR writes silence via producer API (get_wbuf/write),
//      corrupting wpos/dataSize when preempting an in-progress producer write.
//   4. i2s_mut_zerocopy_underrun_stale: zero-copy without playback_buffer on underrunning producer
//      replays stale non-zero waveform from un-cleared ring slots after stream drains to 0.

module vsf_audio_i2s_core {
  const USE_PLAYBACK_BUF: bool
  const STOP_CALLS_FINI: bool
  const ISR_WRITES_PRODUCER: bool

  pure val CAP = 4
  pure val HALF = 2
  pure val MAX_PRODUCED = 4

  var boundStream: str
  var streamStarted: bool
  var ticktock: bool
  var hwTxEnabled: bool
  var hwActiveHalf: int
  var totalProducedOnes: int
  var totalPlayedOnes: int

  // SPSC mem_stream concrete state
  var rpos: int
  var wpos: int
  var dataSize: int
  var isWriting: bool
  var prodSnapWpos: int
  var rxReady: bool
  var rxHandlerBound: bool
  var streamBuf: int -> int
  var dmaBuf: int -> int

  val vars = (
    boundStream, streamStarted, ticktock, hwTxEnabled, hwActiveHalf, totalProducedOnes, totalPlayedOnes,
    rpos, wpos, dataSize, isWriting, prodSnapWpos, rxReady, rxHandlerBound, streamBuf, dmaBuf
  )

  pure def readHalfFromStream(
    rp: int, wp: int, ds: int, sbuf: int -> int
  ): (int, int, int, int, int) = {
    val got = if (ds < HALF) ds else HALF
    val v0 = if (got >= 1) sbuf.get(rp) else 0
    val v1 = if (got >= 2) sbuf.get((rp + 1) % CAP) else 0
    val rem = ds - got
    val nextRp = if (rem == 0) 0 else ((rp + got) % CAP)
    val nextWp = if (rem == 0) 0 else wp
    (nextRp, nextWp, rem, v0, v1)
  }

  action init = all {
    boundStream' = "none",
    streamStarted' = false,
    ticktock' = false,
    hwTxEnabled' = false,
    hwActiveHalf' = 0,
    totalProducedOnes' = 0,
    totalPlayedOnes' = 0,
    rpos' = 0,
    wpos' = 0,
    dataSize' = 0,
    isWriting' = false,
    prodSnapWpos' = 0,
    rxReady' = false,
    rxHandlerBound' = false,
    streamBuf' = 0.to(CAP - 1).mapBy(_ => 0),
    dmaBuf' = 0.to(CAP - 1).mapBy(_ => 0),
  }

  // vk_audio_start(playback)
  action actStart = all {
    boundStream == "none",
    not(streamStarted),
    not(isWriting),
    boundStream' = "S",
    rxReady' = true,
    rxHandlerBound' = true,
    // Start immediately if threshold met (HALF for playback_buffer, CAP for zero-copy)
    if (USE_PLAYBACK_BUF and dataSize >= HALF) {
      val h0 = readHalfFromStream(rpos, wpos, dataSize, streamBuf)
      val h1 = readHalfFromStream(h0._1, h0._2, h0._3, streamBuf)
      all {
        rpos' = h1._1,
        wpos' = h1._2,
        dataSize' = h1._3,
        dmaBuf' = Map(0 -> h0._4, 1 -> h0._5, 2 -> h1._4, 3 -> h1._5),
        ticktock' = false,
        streamStarted' = true,
        hwTxEnabled' = true,
        hwActiveHalf' = 0,
      }
    } else if (not(USE_PLAYBACK_BUF) and dataSize == CAP) {
      all {
        rpos' = rpos, wpos' = wpos, dataSize' = dataSize, dmaBuf' = dmaBuf,
        ticktock' = false,
        streamStarted' = true,
        hwTxEnabled' = true,
        hwActiveHalf' = 0,
      }
    } else {
      all {
        rpos' = rpos, wpos' = wpos, dataSize' = dataSize, dmaBuf' = dmaBuf,
        ticktock' = ticktock,
        streamStarted' = false,
        hwTxEnabled' = false,
        hwActiveHalf' = hwActiveHalf,
      }
    },
    totalProducedOnes' = totalProducedOnes,
    totalPlayedOnes' = totalPlayedOnes,
    isWriting' = isWriting,
    prodSnapWpos' = prodSnapWpos,
    streamBuf' = streamBuf,
  }

  // Producer begins vsf_mem_stream_write (snapshots wpos and copies payload outside interrupt mask)
  action actProducerWriteBegin = all {
    not(isWriting),
    dataSize + HALF <= CAP,
    totalProducedOnes + HALF <= MAX_PRODUCED,
    isWriting' = true,
    prodSnapWpos' = wpos,
    streamBuf' = streamBuf.set(wpos, 1).set((wpos + 1) % CAP, 1),
    boundStream' = boundStream, streamStarted' = streamStarted, ticktock' = ticktock,
    hwTxEnabled' = hwTxEnabled, hwActiveHalf' = hwActiveHalf,
    totalProducedOnes' = totalProducedOnes, totalPlayedOnes' = totalPlayedOnes,
    rpos' = rpos, wpos' = wpos, dataSize' = dataSize,
    rxReady' = rxReady, rxHandlerBound' = rxHandlerBound, dmaBuf' = dmaBuf,
  }

  // Producer commits wpos & data_size under protect and fires VSF_STREAM_ON_IN if rxReady
  action actProducerWriteCommit = {
    val nextWp = (prodSnapWpos + HALF) % CAP
    val nextDs = dataSize + HALF
    val shouldStartPb = rxReady and rxHandlerBound and boundStream == "S" and not(streamStarted)
      and ((USE_PLAYBACK_BUF and nextDs >= HALF) or (not(USE_PLAYBACK_BUF) and nextDs == CAP))
    all {
      isWriting,
      isWriting' = false,
      prodSnapWpos' = 0,
      if (shouldStartPb and USE_PLAYBACK_BUF) {
        val h0 = readHalfFromStream(rpos, nextWp, nextDs, streamBuf)
        val h1 = readHalfFromStream(h0._1, h0._2, h0._3, streamBuf)
        all {
          rpos' = h1._1,
          wpos' = h1._2,
          dataSize' = h1._3,
          dmaBuf' = Map(0 -> h0._4, 1 -> h0._5, 2 -> h1._4, 3 -> h1._5),
          ticktock' = false,
          streamStarted' = true,
          hwTxEnabled' = true,
          hwActiveHalf' = 0,
        }
      } else if (shouldStartPb and not(USE_PLAYBACK_BUF)) {
        all {
          rpos' = rpos,
          wpos' = nextWp,
          dataSize' = nextDs,
          dmaBuf' = dmaBuf,
          ticktock' = false,
          streamStarted' = true,
          hwTxEnabled' = true,
          hwActiveHalf' = 0,
        }
      } else {
        all {
          rpos' = rpos,
          wpos' = nextWp,
          dataSize' = nextDs,
          dmaBuf' = dmaBuf,
          ticktock' = ticktock,
          streamStarted' = streamStarted,
          hwTxEnabled' = hwTxEnabled,
          hwActiveHalf' = hwActiveHalf,
        }
      },
      boundStream' = boundStream,
      totalProducedOnes' = totalProducedOnes + HALF,
      totalPlayedOnes' = totalPlayedOnes,
      rxReady' = rxReady,
      rxHandlerBound' = rxHandlerBound,
      streamBuf' = streamBuf,
    }
  }

  // Hardware circular DMA half-transfer interrupt (can preempt producer while isWriting == true)
  action actDmaHalfIsr = {
    val completedHalf = hwActiveHalf
    val nextActiveHalf = 1 - hwActiveHalf
    val base = completedHalf * HALF
    val playedNow =
      if (USE_PLAYBACK_BUF) (dmaBuf.get(base) + dmaBuf.get(base + 1))
      else (streamBuf.get(base) + streamBuf.get(base + 1))
    all {
      hwTxEnabled,
      boundStream != "none",
      totalPlayedOnes <= MAX_PRODUCED,
      hwActiveHalf' = nextActiveHalf,
      totalProducedOnes' = totalProducedOnes,
      totalPlayedOnes' = totalPlayedOnes + playedNow,
      if (USE_PLAYBACK_BUF) {
        val refillBase = (if (ticktock) 1 else 0) * HALF
        val rd = readHalfFromStream(rpos, wpos, dataSize, streamBuf)
        all {
          rpos' = rd._1,
          wpos' = rd._2,
          dataSize' = rd._3,
          dmaBuf' = dmaBuf.set(refillBase, rd._4).set(refillBase + 1, rd._5),
          ticktock' = not(ticktock),
          streamBuf' = streamBuf,
        }
      } else if (ISR_WRITES_PRODUCER) {
        // 8903a559b anti-pattern: ISR writes silence on producer end when dataSize < HALF, then reads HALF
        val pad = if (dataSize < HALF) (HALF - dataSize) else 0
        val wpPad = (wpos + pad) % CAP
        val dsPad = dataSize + pad
        val sbufPad = range(0, HALF).foldl(streamBuf, (acc, k) =>
          if (k < pad) acc.set((wpos + k) % CAP, 0) else acc
        )
        val got = if (dsPad < HALF) dsPad else HALF
        val rem = dsPad - got
        all {
          rpos' = (if (rem == 0) 0 else ((rpos + got) % CAP)),
          wpos' = (if (rem == 0) 0 else wpPad),
          dataSize' = rem,
          streamBuf' = sbufPad,
          dmaBuf' = dmaBuf,
          ticktock' = ticktock,
        }
      } else {
        // Upstream zero-copy: vsf_stream_read(stream, NULL, HALF) without clearing consumed ring slots
        val got = if (dataSize < HALF) dataSize else HALF
        val rem = dataSize - got
        all {
          rpos' = (if (rem == 0) 0 else ((rpos + got) % CAP)),
          wpos' = (if (rem == 0) 0 else wpos),
          dataSize' = rem,
          streamBuf' = streamBuf,
          dmaBuf' = dmaBuf,
          ticktock' = ticktock,
        }
      },
      boundStream' = boundStream,
      streamStarted' = streamStarted,
      hwTxEnabled' = hwTxEnabled,
      isWriting' = isWriting,
      prodSnapWpos' = prodSnapWpos,
      rxReady' = rxReady,
      rxHandlerBound' = rxHandlerBound,
    }
  }

  // vk_audio_stop(playback)
  action actStop = all {
    boundStream != "none",
    not(isWriting),
    if (STOP_CALLS_FINI) all {
      streamStarted' = false,
      hwTxEnabled' = false,
      rxReady' = false,
      rxHandlerBound' = false,
    } else all {
      streamStarted' = streamStarted,
      hwTxEnabled' = hwTxEnabled,
      rxReady' = rxReady,
      rxHandlerBound' = rxHandlerBound,
    },
    boundStream' = "none",
    ticktock' = ticktock,
    hwActiveHalf' = hwActiveHalf,
    totalProducedOnes' = totalProducedOnes,
    totalPlayedOnes' = totalPlayedOnes,
    rpos' = rpos, wpos' = wpos, dataSize' = dataSize,
    isWriting' = isWriting, prodSnapWpos' = prodSnapWpos,
    streamBuf' = streamBuf, dmaBuf' = dmaBuf,
  }

  action step = any {
    actStart,
    actProducerWriteBegin,
    actProducerWriteCommit,
    actDmaHalfIsr,
    actStop,
  }

  // Pure concrete invariants (zero helper flags):
  // 1. Hardware DMA never runs when audio_stream->stream is NULL (no ISR NULL-stream workaround needed)
  val invHwRequiresBoundStream: bool =
    hwTxEnabled implies (boundStream != "none" and streamStarted)

  // 2. Stopped slot cleanly unbinds RX terminal and callback
  val invStoppedUnbound: bool =
    (boundStream == "none") implies (not(streamStarted) and not(rxReady) and not(rxHandlerBound))

  // 3. SPSC mem_stream ring pointers and data_size never desynchronize
  val invMemStreamConsistent: bool = all {
    rpos >= 0 and rpos < CAP,
    wpos >= 0 and wpos < CAP,
    dataSize >= 0 and dataSize <= CAP,
    ((rpos + dataSize) % CAP == wpos),
  }

  // 4. Circular DMA never replays stale PCM/haptic samples more times than produced on underrun
  val invNoStaleSampleReplay: bool =
    totalPlayedOnes <= totalProducedOnes

  val invAll: bool = all {
    invHwRequiresBoundStream,
    invStoppedUnbound,
    invMemStreamConsistent,
    invNoStaleSampleReplay,
  }
}

module vsf_audio_i2s_fixed {
  import vsf_audio_i2s_core(
    USE_PLAYBACK_BUF = true,
    STOP_CALLS_FINI = true,
    ISR_WRITES_PRODUCER = false
  ).*
}

module vsf_audio_i2s_mut_stop_nofini {
  import vsf_audio_i2s_core(
    USE_PLAYBACK_BUF = true,
    STOP_CALLS_FINI = false,
    ISR_WRITES_PRODUCER = false
  ).*
}

module vsf_audio_i2s_mut_isr_writes_producer {
  import vsf_audio_i2s_core(
    USE_PLAYBACK_BUF = false,
    STOP_CALLS_FINI = true,
    ISR_WRITES_PRODUCER = true
  ).*
}

module vsf_audio_i2s_mut_zerocopy_underrun_stale {
  import vsf_audio_i2s_core(
    USE_PLAYBACK_BUF = false,
    STOP_CALLS_FINI = true,
    ISR_WRITES_PRODUCER = false
  ).*
}

// Models 100Hz-to-Hz sample rate conversion for capture/playback I2S HAL config
// (source/component/av/audio/vsf_audio.h & source/component/av/audio/driver/i2s/vsf_audio_i2s.c)
module vsf_audio_i2s_rate_core {
  const CONVERT_TO_HZ: bool

  pure val SAMPLE_RATES = Set(441, 480, 960, 65535)
  pure val HW_RATES = Set(0, 441, 480, 960, 65535)

  var capStarted: bool
  var capSampleRate: int
  var capHwRateCfg: int
  var rxDataRateHz: int
  var rxHwRateHz: int

  var pbStarted: bool
  var pbSampleRate: int
  var pbHwRateCfg: int
  var txDataRateHz: int
  var txHwRateHz: int

  pure def toHz(r: int): int = r * 100
  pure def fromHz(hz: int): int = hz / 100

  action init = all {
    capStarted' = false,
    capSampleRate' = 0,
    capHwRateCfg' = 0,
    rxDataRateHz' = 0,
    rxHwRateHz' = 0,
    pbStarted' = false,
    pbSampleRate' = 0,
    pbHwRateCfg' = 0,
    txDataRateHz' = 0,
    txHwRateHz' = 0,
  }

  action actCaptureStart = {
    nondet sr = SAMPLE_RATES.oneOf()
    nondet hwr = HW_RATES.oneOf()
    val effHw = if (hwr != 0) hwr else sr
    all {
      capStarted' = true,
      capSampleRate' = sr,
      capHwRateCfg' = hwr,
      rxDataRateHz' = if (CONVERT_TO_HZ) toHz(sr) else sr,
      rxHwRateHz' = if (CONVERT_TO_HZ) toHz(effHw) else effHw,
      pbStarted' = pbStarted,
      pbSampleRate' = pbSampleRate,
      pbHwRateCfg' = pbHwRateCfg,
      txDataRateHz' = txDataRateHz,
      txHwRateHz' = txHwRateHz,
    }
  }

  action actPlaybackStart = {
    nondet sr = SAMPLE_RATES.oneOf()
    nondet hwr = HW_RATES.oneOf()
    val effHw = if (hwr != 0) hwr else sr
    all {
      pbStarted' = true,
      pbSampleRate' = sr,
      pbHwRateCfg' = hwr,
      txDataRateHz' = if (CONVERT_TO_HZ) toHz(sr) else sr,
      txHwRateHz' = if (CONVERT_TO_HZ) toHz(effHw) else effHw,
      capStarted' = capStarted,
      capSampleRate' = capSampleRate,
      capHwRateCfg' = capHwRateCfg,
      rxDataRateHz' = rxDataRateHz,
      rxHwRateHz' = rxHwRateHz,
    }
  }

  action step = any {
    actCaptureStart,
    actPlaybackStart,
  }

  val invRateHzAndRoundtrip: bool = all {
    capStarted implies all {
      rxDataRateHz == capSampleRate * 100,
      rxHwRateHz == (if (capHwRateCfg != 0) capHwRateCfg else capSampleRate) * 100,
      fromHz(rxDataRateHz) == capSampleRate,
      rxDataRateHz <= 6553500,
      rxHwRateHz <= 6553500,
    },
    pbStarted implies all {
      txDataRateHz == pbSampleRate * 100,
      txHwRateHz == (if (pbHwRateCfg != 0) pbHwRateCfg else pbSampleRate) * 100,
      fromHz(txDataRateHz) == pbSampleRate,
      txDataRateHz <= 6553500,
      txHwRateHz <= 6553500,
    },
  }
}

module vsf_audio_i2s_rate_fixed {
  import vsf_audio_i2s_rate_core(CONVERT_TO_HZ = true).*
}

module vsf_audio_i2s_mut_rate_no_100hz_scale {
  import vsf_audio_i2s_rate_core(CONVERT_TO_HZ = false).*
}
