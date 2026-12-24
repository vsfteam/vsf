// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_stream_prio", "main": "vsf_stream_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/service/simple_stream/vsf_simple_stream.c (priority lattice)"}, {"id": "vsf_stream_prio_sched_no_isr", "main": "vsf_stream_prio_sched_no_isr", "expect": "pass", "invariants": ["invAll"], "source": "source/service/simple_stream/vsf_simple_stream.c (priority lattice)", "smoke": true}, {"id": "vsf_stream_prio_mut_sched_reset", "main": "vsf_stream_prio_mut_sched_reset", "expect": "violation", "invariants": ["invAll"], "source": "source/service/simple_stream/vsf_simple_stream.c (priority lattice)", "smoke": true}, {"id": "vsf_stream_prio_mut_sched_multi_prod", "main": "vsf_stream_prio_mut_sched_multi_prod", "expect": "violation", "invariants": ["invAll"], "source": "source/service/simple_stream/vsf_simple_stream.c (priority lattice)", "smoke": true}, {"id": "vsf_stream_prio_zcp_wbuf", "main": "vsf_stream_prio_zcp_wbuf", "expect": "pass", "invariants": ["invAll"], "source": "source/service/simple_stream/mem_stream/vsf_mem_stream.c (get_wbuf is_writing)", "smoke": true}, {"id": "vsf_stream_prio_mut_read_stale_reset", "main": "vsf_stream_prio_mut_read_stale_reset", "expect": "violation", "invariants": ["invAll"], "source": "source/service/simple_stream/mem_stream/vsf_mem_stream.c (read data_size reset race)", "smoke": true}, {"id": "vsf_stream_prio_mut_get_wbuf_nonatomic", "main": "vsf_stream_prio_mut_get_wbuf_nonatomic", "expect": "violation", "invariants": ["invAll"], "source": "source/service/simple_stream/mem_stream/vsf_mem_stream.c (get_wbuf non-atomic is_writing race)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF simple_stream (vsf_mem_stream.c / vsf_fifo_stream.c / vsf_simple_stream.c).
// Models single-core prioritized preemption across PRIO_EDA_LOW (consumer: read/disconnect/reset),
// PRIO_EDA_HIGH (peek/read/optional EDA producer), and PRIO_HW_ISR (DMA/UART/USB RX producer: write + rx_evthandler):
//   - RESET_PROTECT="int" + PROD_PROTECT="int" + ALLOW_HW_ISR=true -> SAFE (PRIO_INT_MAX blocks HW ISR)
//   - RESET_PROTECT="sched" + ALLOW_HW_ISR=false -> SAFE (PRIO_SCHED_MAX blocks EDA_HIGH; matches ISR disabled)
//   - vsf_stream_prio_mut_sched_reset (RESET_PROTECT="sched", ALLOW_HW_ISR=true) -> VIOLATES invAll!
module vsf_stream_prio_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const RESET_PROTECT: str
  const PROD_PROTECT: str
  const ALLOW_HW_ISR: bool
  const ALLOW_EDA_PROD: bool
  const ALLOW_ZCPY_WBUF: bool
  const MUT_READ_STALE_RESET: bool
  const MUT_GET_WBUF_NONATOMIC: bool

  pure val BUF_SIZE = 4
  pure val RX_THRESHOLD = 1
  pure val MAX_BYTES = 16

  var curPrio: int
  var maskPrio: int

  var lowPc: str
  var lowSavedMask: int
  var lowSnapRsize: int
  var lowSnapBytes: List[int]
  var lowSnapResetData: int
  var lowSnapStaleReset: bool

  var highPc: str
  var highSavedPrio: int
  var highSavedMask: int
  var highSnapRsize: int
  var highSnapBytes: List[int]
  var highSnapWsize: int
  var highSnapWpos: int

  // vsf_mem_stream_t / vsf_stream_t state
  var rpos: int
  var wpos: int
  var dataSize: int
  var isWriting: bool
  var ring: int -> int
  var rxReady: bool
  var rxNotified: bool
  var rxEvtPending: bool
  var txNotified: bool

  // Byte-count & FIFO order ghost accounting
  var totalWritten: int
  var totalRead: int
  var totalDropped: int
  var resetUpdating: bool
  var streamCorrupted: bool
  var readContentOk: bool
  var peekOk: bool
  var witIsrPreemptedReset: bool
  var witHighPreemptedReadCopy: bool

  pure def enterProtectWith(mode: str, m: int): int =
    if (mode == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  def canEnter(p: int, pc: str): bool =
    pc == "idle" and canPreempt(p, curPrio, maskPrio)

  def canCont(p: int, pc: str): bool =
    pc != "idle" and curPrio == p

  pure def min2(a: int, b: int): int = if (a < b) a else b

  pure def ringReadBytes(r: int -> int, pos: int, n: int): List[int] =
    range(0, n).foldl([], (acc, i) => acc.append(r.get((pos + i) % BUF_SIZE)))

  pure def ringWriteBytes(r: int -> int, pos: int, n: int, startSeq: int): int -> int =
    range(0, n).foldl(r, (acc, i) => acc.set((pos + i) % BUF_SIZE, startSeq + i))

  pure def expectedBytes(startSeq: int, n: int): List[int] =
    range(0, n).foldl([], (acc, i) => acc.append(startSeq + i))

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    lowPc' = "idle",
    lowSavedMask' = PRIO_IDLE,
    lowSnapRsize' = 0,
    lowSnapBytes' = [],
    lowSnapResetData' = 0,
    lowSnapStaleReset' = false,
    highPc' = "idle",
    highSavedPrio' = PRIO_IDLE,
    highSavedMask' = PRIO_IDLE,
    highSnapRsize' = 0,
    highSnapBytes' = [],
    highSnapWsize' = 0,
    highSnapWpos' = 0,
    rpos' = 0,
    wpos' = 0,
    dataSize' = 0,
    isWriting' = false,
    ring' = 0.to(BUF_SIZE - 1).mapBy(_ => 0),
    rxReady' = true,
    rxNotified' = false,
    rxEvtPending' = false,
    txNotified' = false,
    totalWritten' = 0,
    totalRead' = 0,
    totalDropped' = 0,
    resetUpdating' = false,
    streamCorrupted' = false,
    readContentOk' = true,
    peekOk' = true,
    witIsrPreemptedReset' = false,
    witHighPreemptedReadCopy' = false,
  }

  pure def effMaxBytes(zcp: bool): int = if (zcp) 8 else MAX_BYTES

  // [C:vsf_mem_stream.c:186-207] PRIO_EDA_LOW read phase 1:
  // Snapshot data_length under protect and copy bytes outside protect.
  // Preemptible by PRIO_EDA_HIGH (peek) and PRIO_HW_ISR (write) during read_copy.
  action lowReadEnter = {
    nondet req = oneOf(Set(1, 2))
    val rsz = min2(req, dataSize)
    all {
      canEnter(PRIO_EDA_LOW, lowPc),
      rxReady,
      dataSize > 0,
      not(resetUpdating),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = maskPrio,
      lowPc' = "read_copy",
      lowSnapRsize' = rsz,
      lowSnapBytes' = ringReadBytes(ring, rpos, rsz),
      lowSnapStaleReset' = if (MUT_READ_STALE_RESET) (req < dataSize) else false,
      lowSavedMask' = lowSavedMask,
      lowSnapResetData' = lowSnapResetData,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
      rpos' = rpos, wpos' = wpos, dataSize' = dataSize, isWriting' = isWriting, ring' = ring,
      rxReady' = rxReady, rxNotified' = rxNotified, rxEvtPending' = rxEvtPending, txNotified' = txNotified,
      totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted,
      readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  // [C:vsf_mem_stream.c:209-218, vsf_simple_stream.c:57-82] PRIO_EDA_LOW read phase 2:
  // Update data_size / rpos / wpos under protect_int and re-arm rx.data_notified only when empty.
  action lowReadCommit = {
    val newDs = dataSize - lowSnapRsize
    val exp = expectedBytes(totalRead + totalDropped + 1, lowSnapRsize)
    val contentGood = (lowSnapBytes == exp)
    val keepPos = (if (MUT_READ_STALE_RESET) lowSnapStaleReset else (newDs > 0)) or isWriting
    val nextRpos = if (keepPos) (rpos + lowSnapRsize) % BUF_SIZE else 0
    val nextWpos = if (keepPos) wpos else 0
    val stillHasData = (newDs >= RX_THRESHOLD)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "read_copy",
      dataSize >= lowSnapRsize,
      curPrio' = PRIO_IDLE,
      maskPrio' = PRIO_IDLE,
      lowPc' = "idle",
      lowSnapRsize' = 0,
      lowSnapBytes' = [],
      lowSnapStaleReset' = false,
      rpos' = nextRpos,
      wpos' = nextWpos,
      dataSize' = newDs,
      totalRead' = totalRead + lowSnapRsize,
      rxNotified' = if (stillHasData) true else false,
      rxEvtPending' = if (stillHasData) true else false,
      txNotified' = true,
      readContentOk' = (readContentOk and contentGood),
      lowSavedMask' = lowSavedMask, lowSnapResetData' = lowSnapResetData,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
      isWriting' = isWriting, ring' = ring, rxReady' = rxReady,
      totalWritten' = totalWritten, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  // [C:vsf_mem_stream.c:81-93, vsf_simple_stream.c:205-243] PRIO_EDA_LOW reset/disconnect phase 1:
  // Enters RESET_PROTECT and resets rpos = wpos = 0 (first store of __vsf_mem_stream_init).
  // Under RESET_PROTECT="sched", PRIO_HW_ISR can preempt before phase 2 clears data_size and rx.ready!
  action lowResetEnter = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    not(isWriting),
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = enterProtectWith(RESET_PROTECT, maskPrio),
    lowSavedMask' = maskPrio,
    lowPc' = "reset_commit",
    lowSnapResetData' = dataSize,
    lowSnapStaleReset' = lowSnapStaleReset,
    rpos' = 0,
    wpos' = 0,
    rxNotified' = false,
    rxEvtPending' = false,
    resetUpdating' = true,
    lowSnapRsize' = lowSnapRsize, lowSnapBytes' = lowSnapBytes,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
    highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
    dataSize' = dataSize, isWriting' = isWriting, ring' = ring,
    rxReady' = rxReady, txNotified' = txNotified,
    totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
    streamCorrupted' = streamCorrupted, readContentOk' = readContentOk, peekOk' = peekOk,
    witIsrPreemptedReset' = witIsrPreemptedReset,
    witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
  }

  // [C:vsf_mem_stream.c:87, vsf_simple_stream.c:202] PRIO_EDA_LOW reset/disconnect phase 2:
  // Finishes clearing data_size = 0, disconnects rx.ready = false, and restores maskPrio.
  action lowResetCommit = {
    val torn = (dataSize != lowSnapResetData) or (wpos != 0) or (rpos != 0)
    all {
      canCont(PRIO_EDA_LOW, lowPc),
      lowPc == "reset_commit",
      curPrio' = PRIO_IDLE,
      maskPrio' = lowSavedMask,
      lowPc' = "idle",
      lowSnapResetData' = 0,
      lowSnapStaleReset' = lowSnapStaleReset,
      dataSize' = 0,
      rxReady' = false,
      rxNotified' = false,
      rxEvtPending' = false,
      txNotified' = false,
      totalDropped' = totalDropped + lowSnapResetData,
      resetUpdating' = false,
      streamCorrupted' = (streamCorrupted or torn),
      lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize, lowSnapBytes' = lowSnapBytes,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
      rpos' = rpos, wpos' = wpos, isWriting' = isWriting, ring' = ring,
      totalWritten' = totalWritten, totalRead' = totalRead,
      readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  // [C:vsf_simple_stream.c:170-174] Re-connect RX terminal when idle
  action lowConnectRx = all {
    canEnter(PRIO_EDA_LOW, lowPc),
    not(rxReady),
    not(resetUpdating),
    rxReady' = true,
    rxNotified' = (dataSize >= RX_THRESHOLD),
    rxEvtPending' = (dataSize >= RX_THRESHOLD),
    curPrio' = curPrio, maskPrio' = maskPrio,
    lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
    lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
    highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
    highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
    rpos' = rpos, wpos' = wpos, dataSize' = dataSize, isWriting' = isWriting, ring' = ring,
    txNotified' = txNotified,
    totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
    resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted,
    readContentOk' = readContentOk, peekOk' = peekOk,
    witIsrPreemptedReset' = witIsrPreemptedReset,
    witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
  }

  // [C:vsf_mem_stream.c:101-110, 142-154] PRIO_EDA_HIGH peeking (get_data_length / get_rbuf).
  // Blocked inside protect_sched and protect_int; allowed to preempt lowReadCopy outside protect.
  action highPeek = {
    val okNow =
      (0 <= dataSize and dataSize <= BUF_SIZE) and
      ((rpos + dataSize) % BUF_SIZE == wpos)
    all {
      canEnter(PRIO_EDA_HIGH, highPc),
      not(resetUpdating),
      peekOk' = (peekOk and okNow),
      witHighPreemptedReadCopy' = (witHighPreemptedReadCopy or (lowPc == "read_copy")),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
      rpos' = rpos, wpos' = wpos, dataSize' = dataSize, isWriting' = isWriting, ring' = ring,
      rxReady' = rxReady, rxNotified' = rxNotified, rxEvtPending' = rxEvtPending, txNotified' = txNotified,
      totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted, readContentOk' = readContentOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
    }
  }

  // PRIO_EDA_HIGH reading when consumer EDA is not mid-read
  action highReadEnter = {
    nondet req = oneOf(Set(1, 2))
    val rsz = min2(req, dataSize)
    all {
      not(ALLOW_ZCPY_WBUF),
      canEnter(PRIO_EDA_HIGH, highPc),
      lowPc == "idle",
      rxReady,
      dataSize > 0,
      not(resetUpdating),
      curPrio' = PRIO_EDA_HIGH,
      maskPrio' = maskPrio,
      highSavedPrio' = curPrio,
      highSavedMask' = maskPrio,
      highPc' = "read_copy",
      highSnapRsize' = rsz,
      highSnapBytes' = ringReadBytes(ring, rpos, rsz),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
      rpos' = rpos, wpos' = wpos, dataSize' = dataSize, isWriting' = isWriting, ring' = ring,
      rxReady' = rxReady, rxNotified' = rxNotified, rxEvtPending' = rxEvtPending, txNotified' = txNotified,
      totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted,
      readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  action highReadCommit = {
    val newDs = dataSize - highSnapRsize
    val exp = expectedBytes(totalRead + totalDropped + 1, highSnapRsize)
    val contentGood = (highSnapBytes == exp)
    val nextRpos = if (newDs > 0 or isWriting) (rpos + highSnapRsize) % BUF_SIZE else 0
    val nextWpos = if (newDs > 0 or isWriting) wpos else 0
    val stillHasData = (newDs >= RX_THRESHOLD)
    all {
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "read_copy",
      dataSize >= highSnapRsize,
      curPrio' = highSavedPrio,
      maskPrio' = highSavedMask,
      highPc' = "idle",
      highSnapRsize' = 0,
      highSnapBytes' = [],
      rpos' = nextRpos,
      wpos' = nextWpos,
      dataSize' = newDs,
      totalRead' = totalRead + highSnapRsize,
      rxNotified' = if (stillHasData) true else false,
      rxEvtPending' = if (stillHasData) true else false,
      txNotified' = true,
      readContentOk' = (readContentOk and contentGood),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
      isWriting' = isWriting, ring' = ring, rxReady' = rxReady,
      totalWritten' = totalWritten, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  // [C:vsf_mem_stream.c:156-184] Optional multi-producer EDA write (PRIO_EDA_HIGH)
  // Must use PROD_PROTECT="int" when HW ISR also calls write()!
  action highWriteEnter = {
    nondet req = oneOf(Set(1, 2))
    val avail = BUF_SIZE - dataSize
    val wsz = min2(req, avail)
    all {
      ALLOW_EDA_PROD,
      canEnter(PRIO_EDA_HIGH, highPc),
      not(isWriting),
      not(resetUpdating),
      avail > 0,
      totalWritten + wsz <= MAX_BYTES,
      curPrio' = PRIO_EDA_HIGH,
      maskPrio' = enterProtectWith(PROD_PROTECT, maskPrio),
      highSavedPrio' = curPrio,
      highSavedMask' = maskPrio,
      highPc' = "write_crit",
      highSnapWsize' = wsz,
      highSnapWpos' = wpos,
      isWriting' = true,
      ring' = ringWriteBytes(ring, wpos, wsz, totalWritten + 1),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      rpos' = rpos, wpos' = wpos, dataSize' = dataSize,
      rxReady' = rxReady, rxNotified' = rxNotified, rxEvtPending' = rxEvtPending, txNotified' = txNotified,
      totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted,
      readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  action highWriteCommit = {
    val newDs = dataSize + highSnapWsize
    val newWp = (highSnapWpos + highSnapWsize) % BUF_SIZE
    val fireIn = rxReady and (newDs >= RX_THRESHOLD) and not(rxNotified)
    val torn = (wpos != highSnapWpos) or (newDs > BUF_SIZE)
    all {
      ALLOW_EDA_PROD,
      canCont(PRIO_EDA_HIGH, highPc),
      highPc == "write_crit",
      curPrio' = highSavedPrio,
      maskPrio' = highSavedMask,
      highPc' = "idle",
      highSnapWsize' = 0,
      highSnapWpos' = 0,
      isWriting' = false,
      wpos' = newWp,
      dataSize' = newDs,
      totalWritten' = totalWritten + highSnapWsize,
      txNotified' = false,
      rxNotified' = (rxNotified or fireIn),
      rxEvtPending' = (rxEvtPending or fireIn),
      streamCorrupted' = (streamCorrupted or torn),
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      rpos' = rpos, ring' = ring, rxReady' = rxReady,
      totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  // [C:vsf_mem_stream.c:156-184, vsf_simple_stream.c:38-55] HW ISR (DMA/UART/USB) RX producer:
  // Calls write() + __vsf_stream_on_write() -> rx_evthandler(VSF_STREAM_ON_IN).
  // Under protect_sched (PRIO_SCHED_MAX = 2), PRIO_HW_ISR (3 > 2) preempts mid-reset or mid-EDA-write!
  action isrWrite = {
    nondet req = oneOf(Set(1, 2))
    val avail = BUF_SIZE - dataSize
    val wsz = min2(req, avail)
    val newDs = dataSize + wsz
    val newWp = (wpos + wsz) % BUF_SIZE
    val fireIn = rxReady and (newDs >= RX_THRESHOLD) and not(rxNotified)
    val race = resetUpdating or isWriting
    all {
      ALLOW_HW_ISR,
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      avail > 0,
      totalWritten + wsz <= MAX_BYTES,
      ring' = ringWriteBytes(ring, wpos, wsz, totalWritten + 1),
      wpos' = newWp,
      dataSize' = newDs,
      totalWritten' = totalWritten + wsz,
      txNotified' = false,
      rxNotified' = (rxNotified or fireIn),
      rxEvtPending' = (rxEvtPending or fireIn),
      streamCorrupted' = (streamCorrupted or race),
      witIsrPreemptedReset' = (witIsrPreemptedReset or resetUpdating),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highPc' = highPc, highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
    rpos' = rpos, isWriting' = isWriting, rxReady' = rxReady,
      totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, readContentOk' = readContentOk, peekOk' = peekOk,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  // [C:vsf_mem_stream.c:120-140] Zero-copy get_wbuf() + deferred commit:
  // Fixed: snapshots wpos/avail and sets is_writing = true atomically inside protect.
  // Mutant (MUT_GET_WBUF_NONATOMIC): snapshots wpos before setting is_writing = true.
  action highGetWbufEnter = {
    val avail = BUF_SIZE - dataSize
    all {
      ALLOW_ZCPY_WBUF,
      canEnter(PRIO_EDA_HIGH, highPc),
      not(isWriting),
      not(resetUpdating),
      avail > 0,
      totalWritten + 1 <= effMaxBytes(ALLOW_ZCPY_WBUF),
      highPc' = if (MUT_GET_WBUF_NONATOMIC) "get_wbuf_unprot" else "zcp_writing",
      isWriting' = if (MUT_GET_WBUF_NONATOMIC) isWriting else true,
      highSnapWsize' = 1,
      highSnapWpos' = wpos,
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      rpos' = rpos, wpos' = wpos, dataSize' = dataSize, ring' = ring,
      rxReady' = rxReady, rxNotified' = rxNotified, rxEvtPending' = rxEvtPending, txNotified' = txNotified,
      totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted,
      readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  action highGetWbufMark = all {
    ALLOW_ZCPY_WBUF,
    MUT_GET_WBUF_NONATOMIC,
    highPc == "get_wbuf_unprot",
    canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio),
    highPc' = "zcp_writing",
    isWriting' = true,
    curPrio' = curPrio, maskPrio' = maskPrio,
    lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
    lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
    highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
    highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
    highSnapWsize' = highSnapWsize, highSnapWpos' = highSnapWpos,
    rpos' = rpos, wpos' = wpos, dataSize' = dataSize, ring' = ring,
    rxReady' = rxReady, rxNotified' = rxNotified, rxEvtPending' = rxEvtPending, txNotified' = txNotified,
    totalWritten' = totalWritten, totalRead' = totalRead, totalDropped' = totalDropped,
    resetUpdating' = resetUpdating, streamCorrupted' = streamCorrupted,
    readContentOk' = readContentOk, peekOk' = peekOk,
    witIsrPreemptedReset' = witIsrPreemptedReset,
    witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
  }

  action highZeroCopyCommit = {
    val newDs = dataSize + highSnapWsize
    val newWp = (highSnapWpos + highSnapWsize) % BUF_SIZE
    val fireIn = rxReady and (newDs >= RX_THRESHOLD) and not(rxNotified)
    val torn = (wpos != highSnapWpos) or (newDs > BUF_SIZE)
    all {
      ALLOW_ZCPY_WBUF,
      highPc == "zcp_writing",
      canPreempt(PRIO_EDA_HIGH, curPrio, maskPrio),
      not(resetUpdating),
      highPc' = "idle",
      highSnapWsize' = 0,
      highSnapWpos' = 0,
      isWriting' = false,
      ring' = ringWriteBytes(ring, highSnapWpos, highSnapWsize, totalWritten + 1),
      wpos' = newWp,
      dataSize' = newDs,
      totalWritten' = totalWritten + highSnapWsize,
      txNotified' = false,
      rxNotified' = (rxNotified or fireIn),
      rxEvtPending' = (rxEvtPending or fireIn),
      streamCorrupted' = (streamCorrupted or torn),
      curPrio' = curPrio, maskPrio' = maskPrio,
      lowPc' = lowPc, lowSavedMask' = lowSavedMask, lowSnapRsize' = lowSnapRsize,
      lowSnapBytes' = lowSnapBytes, lowSnapResetData' = lowSnapResetData, lowSnapStaleReset' = lowSnapStaleReset,
      highSavedPrio' = highSavedPrio, highSavedMask' = highSavedMask,
      highSnapRsize' = highSnapRsize, highSnapBytes' = highSnapBytes,
      rpos' = rpos, rxReady' = rxReady,
      totalRead' = totalRead, totalDropped' = totalDropped,
      resetUpdating' = resetUpdating, readContentOk' = readContentOk, peekOk' = peekOk,
      witIsrPreemptedReset' = witIsrPreemptedReset,
      witHighPreemptedReadCopy' = witHighPreemptedReadCopy,
    }
  }

  action step = any {
    lowReadEnter,
    lowReadCommit,
    lowResetEnter,
    lowResetCommit,
    lowConnectRx,
    highPeek,
    highReadEnter,
    highReadCommit,
    highWriteEnter,
    highWriteCommit,
    highGetWbufEnter,
    highGetWbufMark,
    highZeroCopyCommit,
    isrWrite,
  }

  invariant invDataBounds = all {
    0 <= dataSize,
    dataSize <= BUF_SIZE,
    0 <= rpos,
    rpos < BUF_SIZE,
    0 <= wpos,
    wpos < BUF_SIZE,
  }

  invariant invRingConsistency =
    not(resetUpdating) implies ((rpos + dataSize) % BUF_SIZE == wpos)

  invariant invByteConservation =
    totalWritten == totalRead + totalDropped + dataSize

  invariant invFifoOrder = all {
    readContentOk,
    peekOk,
    not(resetUpdating) implies
      (ringReadBytes(ring, rpos, dataSize) == expectedBytes(totalRead + totalDropped + 1, dataSize)),
  }

  invariant invNoLostRxNotif =
    (rxReady and dataSize >= RX_THRESHOLD and not(resetUpdating) and lowPc == "idle" and highPc == "idle")
      implies (rxNotified and rxEvtPending)

  invariant invAtomicProtect = not(streamCorrupted)

  invariant invPrioDiscipline =
    (curPrio == PRIO_IDLE and highPc == "idle") implies (
      lowPc == "idle" and maskPrio == PRIO_IDLE
      and not(resetUpdating) and not(isWriting)
    )

  invariant invAll = all {
    invDataBounds,
    invRingConsistency,
    invByteConservation,
    invFifoOrder,
    invNoLostRxNotif,
    invAtomicProtect,
    invPrioDiscipline,
  }

  val witnessIsrPreemptedReset = witIsrPreemptedReset
  val witnessHighPreemptedReadCopy = witHighPreemptedReadCopy
}

// Positive 1: vsf_protect_int() protects reset/disconnect and multi-producer write against HW ISR
module vsf_stream_prio {
  import vsf_stream_prio_core(
    RESET_PROTECT = "int",
    PROD_PROTECT = "int",
    ALLOW_HW_ISR = true,
    ALLOW_EDA_PROD = true,
    ALLOW_ZCPY_WBUF = false,
    MUT_READ_STALE_RESET = false,
    MUT_GET_WBUF_NONATOMIC = false
  ).*
}

// Positive 2: vsf_protect_sched() is safe when HW ISR does not participate (callers <= PRIO_SCHED_MAX)
module vsf_stream_prio_sched_no_isr {
  import vsf_stream_prio_core(
    RESET_PROTECT = "sched",
    PROD_PROTECT = "sched",
    ALLOW_HW_ISR = false,
    ALLOW_EDA_PROD = true,
    ALLOW_ZCPY_WBUF = false,
    MUT_READ_STALE_RESET = false,
    MUT_GET_WBUF_NONATOMIC = false
  ).*
}

// Positive 3: zero-copy get_wbuf sets is_writing atomically inside protect so concurrent read drain preserves wpos
module vsf_stream_prio_zcp_wbuf {
  import vsf_stream_prio_core(
    RESET_PROTECT = "int",
    PROD_PROTECT = "int",
    ALLOW_HW_ISR = false,
    ALLOW_EDA_PROD = false,
    ALLOW_ZCPY_WBUF = true,
    MUT_READ_STALE_RESET = false,
    MUT_GET_WBUF_NONATOMIC = false
  ).*
}

// Negative mutant: protect_sched during stream reset lets HW ISR preempt mid-reset and corrupt rpos/wpos/data_size!
module vsf_stream_prio_mut_sched_reset {
  import vsf_stream_prio_core(
    RESET_PROTECT = "sched",
    PROD_PROTECT = "int",
    ALLOW_HW_ISR = true,
    ALLOW_EDA_PROD = false,
    ALLOW_ZCPY_WBUF = false,
    MUT_READ_STALE_RESET = false,
    MUT_GET_WBUF_NONATOMIC = false
  ).*
}

// Negative mutant: protect_sched on multi-producer EDA write lets HW ISR preempt and corrupt wpos/data_size!
module vsf_stream_prio_mut_sched_multi_prod {
  import vsf_stream_prio_core(
    RESET_PROTECT = "int",
    PROD_PROTECT = "sched",
    ALLOW_HW_ISR = true,
    ALLOW_EDA_PROD = true,
    ALLOW_ZCPY_WBUF = false,
    MUT_READ_STALE_RESET = false,
    MUT_GET_WBUF_NONATOMIC = false
  ).*
}

// Negative mutant: read() checking stale (size < data_len) instead of current (data_size > 0) loses concurrent ISR write!
module vsf_stream_prio_mut_read_stale_reset {
  import vsf_stream_prio_core(
    RESET_PROTECT = "int",
    PROD_PROTECT = "int",
    ALLOW_HW_ISR = true,
    ALLOW_EDA_PROD = false,
    ALLOW_ZCPY_WBUF = false,
    MUT_READ_STALE_RESET = true,
    MUT_GET_WBUF_NONATOMIC = false
  ).*
}

// Negative mutant: get_wbuf() computing wpos outside protect before setting is_writing allows concurrent drain reset!
module vsf_stream_prio_mut_get_wbuf_nonatomic {
  import vsf_stream_prio_core(
    RESET_PROTECT = "int",
    PROD_PROTECT = "int",
    ALLOW_HW_ISR = false,
    ALLOW_EDA_PROD = false,
    ALLOW_ZCPY_WBUF = true,
    MUT_READ_STALE_RESET = false,
    MUT_GET_WBUF_NONATOMIC = true
  ).*
}
