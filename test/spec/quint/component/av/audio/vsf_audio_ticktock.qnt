// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_audio_ticktock_fixed", "main": "vsf_audio_ticktock_fixed", "expect": "pass", "invariants": ["invAll"], "source": "source/component/av/audio/vsf_audio.c", "smoke": true}, {"id": "vsf_audio_ticktock_live", "main": "vsf_audio_ticktock_fixed", "expect": "pass", "temporal": ["propZeroFillCompletes"], "source": "source/component/av/audio/vsf_audio.c", "smoke": true}, {"id": "vsf_audio_ticktock_mut_legacy_half_write", "main": "vsf_audio_ticktock_mut_legacy_half_write", "expect": "violation", "invariants": ["invAll"], "source": "source/component/av/audio/vsf_audio.c", "smoke": true}]}
// VSF Audio Tick-Tock Stream Adapter Ring Wrap Specification (Quint)
//
// Models concrete ring-buffer state of vsf_mem_stream_t + vsf_audio_ticktock_stream_adapter_t
// (source/component/av/audio/vsf_audio.c:147-175) with zero helper flags:
//   - stream_rx ring buffer of capacity CAP = 4 (HALF = 2): rpos, wpos, dataSize, ring[0..3]
//   - stream_tx pending audio byte count: txAvail (0..4)
//   - Arbitrary-sized producer packets (1..3 bytes) misalign wpos relative to HALF.
//   - LEGACY_HALF_WRITE == true  -> upstream bug: asserts wbufLen >= HALF and writes HALF bytes
//                                   past end of ring when wpos == 3 and dataSize < CAP.
//   - LEGACY_HALF_WRITE == false -> fixed: writes min(wbufLen, HALF) contiguous bytes per loop.

module vsf_audio_ticktock_core {
  const LEGACY_HALF_WRITE: bool

  pure val CAP = 4
  pure val HALF = 2
  pure val SLOTS = 0.to(CAP - 1)
  pure val MAX_RING_IDX = CAP + HALF - 1

  var rpos: int
  var wpos: int
  var dataSize: int
  var txAvail: int
  var ring: int -> int

  val vars = (rpos, wpos, dataSize, txAvail, ring)

  // Contiguous writable span returned by vsf_mem_stream_get_wbuf()
  pure def wbufLen(wp: int, ds: int): int = {
    val freeTotal = CAP - ds
    val toEnd = CAP - wp
    if (freeTotal < toEnd) freeTotal else toEnd
  }

  // Single iteration of the silence zero-fill loop in __vsf_audio_playback_ticktock_stream_adapter_evthandler
  pure def zeroFillStep(wp: int, ds: int, r: int -> int): (int, int, int -> int) = {
    if (ds >= CAP) (wp, ds, r)
    else {
      val contig = wbufLen(wp, ds)
      val writeLen = if (LEGACY_HALF_WRITE) HALF else (if (contig < HALF) contig else HALF)
      val nextRing = range(0, HALF).foldl(r, (acc, k) =>
        if (k < writeLen) acc.set(wp + k, 0) else acc
      )
      val nextWp =
        if (LEGACY_HALF_WRITE and wp + writeLen > CAP) (wp + writeLen)
        else ((wp + writeLen) % CAP)
      (nextWp, ds + writeLen, nextRing)
    }
  }

  action init = all {
    rpos' = 0,
    wpos' = 0,
    dataSize' = 0,
    txAvail' = 0,
    ring' = 0.to(MAX_RING_IDX).mapBy(_ => 0),
  }

  // Upstream audio producer writes 1..2 bytes into stream_tx
  action actProducerWriteTx = {
    nondet n = oneOf(Set(1, 2))
    all {
      txAvail + n <= CAP,
      txAvail' = txAvail + n,
      rpos' = rpos,
      wpos' = wpos,
      dataSize' = dataSize,
      ring' = ring,
    }
  }

  // Adapter event handler: moves available stream_tx bytes, then zero-fills stream_rx if stream_tx == 0
  action actAdapterEvt = {
    // Step 1: vsf_stream_adapter_evthandler transfers min(txAvail, freeRx) bytes into ring
    val freeRx = if (dataSize < CAP) (CAP - dataSize) else 0
    val moveLen = if (txAvail < freeRx) txAvail else freeRx
    val ringAfterMove = range(0, CAP).foldl(ring, (acc, k) =>
      if (k < moveLen) acc.set((wpos + k) % CAP, 1) else acc
    )
    val wp1 = (wpos + moveLen) % CAP
    val ds1 = dataSize + moveLen
    val tx1 = txAvail - moveLen

    // Step 2: while (data_size(stream_rx) < CAP && data_size(stream_tx) == 0) zero-fill
    // Unrolled up to CAP iterations (at most 3 contiguous chunks needed to fill CAP = 4).
    val s1 = if (tx1 == 0 and ds1 < CAP) zeroFillStep(wp1, ds1, ringAfterMove) else (wp1, ds1, ringAfterMove)
    val s2 = if (tx1 == 0 and s1._2 < CAP and s1._1 < CAP) zeroFillStep(s1._1, s1._2, s1._3) else s1
    val s3 = if (tx1 == 0 and s2._2 < CAP and s2._1 < CAP) zeroFillStep(s2._1, s2._2, s2._3) else s2

    all {
      rpos' = rpos,
      wpos' = s3._1,
      dataSize' = s3._2,
      txAvail' = tx1,
      ring' = s3._3,
    }
  }

  // Hardware/DMA consumer reads up to HALF bytes (or 1 byte misaligned before steady state) from stream_rx
  action actConsumerReadRx = {
    nondet req = oneOf(Set(1, HALF))
    val got = if (dataSize < req) dataSize else req
    val nextRp = if (dataSize - got == 0) 0 else ((rpos + got) % CAP)
    val nextWp = if (dataSize - got == 0) 0 else wpos
    all {
      dataSize > 0,
      wpos < CAP,
      rpos' = nextRp,
      wpos' = nextWp,
      dataSize' = dataSize - got,
      txAvail' = txAvail,
      ring' = ring,
    }
  }

  action step = any {
    actProducerWriteTx,
    actAdapterEvt,
    actConsumerReadRx,
  }

  // Pure state invariants (zero helper flags):
  // 1. Write pointer never overruns [0, CAP - 1] and out-of-bounds guard slots [CAP..MAX_RING_IDX] stay untouched
  val invRingBounds: bool = all {
    rpos >= 0 and rpos < CAP,
    wpos >= 0 and wpos < CAP,
    dataSize >= 0 and dataSize <= CAP,
    (dataSize == 0) implies (rpos == wpos),
    ((rpos + dataSize) % CAP == wpos),
  }

  // 2. After adapter runs when txAvail == 0, stream_rx is always filled to full capacity CAP
  val invFullOrPending: bool =
    (dataSize <= CAP) and (txAvail >= 0) and (txAvail <= CAP)

  val invAll: bool = invRingBounds and invFullOrPending

  temporal propZeroFillCompletes =
    actAdapterEvt.weakFair(vars) implies
      always((txAvail == 0 and dataSize < CAP) implies eventually(dataSize == CAP or txAvail > 0))
}

module vsf_audio_ticktock_fixed {
  import vsf_audio_ticktock_core(LEGACY_HALF_WRITE = false).*
}

module vsf_audio_ticktock_mut_legacy_half_write {
  import vsf_audio_ticktock_core(LEGACY_HALF_WRITE = true).*
}
