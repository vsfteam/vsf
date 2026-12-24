// @quint-json {"repo": "vsf", "suite": "service", "skip": ["vsf_stream_fifo6"], "entries": [{"id": "vsf_stream_fifo_safety", "main": "vsf_stream_fifo", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §simple_stream", "smoke": true}, {"id": "vsf_stream_mem_safety", "main": "vsf_stream_mem", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §simple_stream"}, {"id": "vsf_stream_block_safety", "main": "vsf_stream_block", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §simple_stream"}, {"id": "vsf_stream_fifo_drain", "main": "vsf_stream_fifo_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propDrain", "source": "test/spec/quint/README.md §simple_stream 五条判据"}, {"id": "vsf_stream_m_no_clear", "main": "vsf_stream_m_no_clear", "expect": "violation", "invariants": ["invNotifFresh"], "source": "test/spec/quint/README.md §simple_stream 检查", "smoke": true}, {"id": "vsf_stream_m_thr_strict", "main": "vsf_stream_m_thr_strict", "expect": "violation", "invariants": ["invGate"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_m_conn_single", "main": "vsf_stream_m_conn_single", "expect": "violation", "invariants": ["invEvtCount"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_m_fifo_noslot", "main": "vsf_stream_m_fifo_noslot", "expect": "violation", "invariants": ["invCapacity"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_m_block_cross", "main": "vsf_stream_m_block_cross", "expect": "violation", "invariants": ["invCapacity"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_w_onin", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessOnIn)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_onout", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessOnOut)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_connpair", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessConnPair)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_thredge", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessThresholdEdge)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_finidrop", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessFiniDrop)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_disc", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessDisc)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_m_swap_adj", "main": "vsf_stream_m_swap_adj", "expect": "violation", "invariants": ["invContent"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_m_wrong_block", "main": "vsf_stream_m_wrong_block", "expect": "violation", "invariants": ["invContent"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_w_fifo_wrap", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessWrap)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_mem_wrap", "main": "vsf_stream_mem", "expect": "violation", "invariants": ["not(witnessWrap)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_block_partial", "main": "vsf_stream_block", "expect": "violation", "invariants": ["not(witnessBlockPartial)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_m_thr_no_clear", "main": "vsf_stream_m_thr_no_clear", "expect": "violation", "invariants": ["invNotify"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_m_notify_no_cb", "main": "vsf_stream_m_notify_no_cb", "expect": "violation", "invariants": ["invNotify"], "source": "test/spec/quint/README.md §simple_stream 检查"}, {"id": "vsf_stream_w_txthr_reenable_rx", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessTxThrReenableRx)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_rxthr_reenable_tx", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessRxThrReenableTx)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_nocb_suppress", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessNoCbSuppress)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_disc_suppress", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessDiscSuppress)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_w_alreadynotif_suppress", "main": "vsf_stream_fifo", "expect": "violation", "invariants": ["not(witnessAlreadyNotifiedSuppress)"], "source": "test/spec/quint/README.md §simple_stream 见证"}, {"id": "vsf_stream_fifo_stop_drain", "main": "vsf_stream_fifo_stop_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propDrainAfterStop", "source": "VSF spec simple_stream"}, {"id": "vsf_stream_block_stop_drain", "main": "vsf_stream_block_stop_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propDrainAfterStop", "source": "VSF spec simple_stream"}, {"id": "vsf_stream_m_stall_last_byte", "main": "vsf_stream_m_stall_last_byte", "expect": "violation", "invariants": ["invReadCap"], "temporal": "propDrainAfterStop", "source": "VSF spec simple_stream"}, {"id": "vsf_stream_m_stall_last_byte_block", "main": "vsf_stream_m_stall_last_byte_block", "expect": "violation", "invariants": ["invReadCap"], "temporal": "propDrainAfterStop", "source": "VSF spec simple_stream"}]}
module vsf_stream_core {
  const IMPL: str
  const MUT: str
  const WMAX: int

  pure val CAP = 3
  pure val BS = 2
  pure val BLOCKS = 2
  pure val THRMAX = 1
  pure val MAXSTEPS = 20
  const MAXOPS: int
  pure val ZERO_BUF = [0, 0, 0]

  type St = {
    txReady: bool,
    rxReady: bool,
    txHasCb: bool,
    rxHasCb: bool,
    txNotified: bool,
    rxNotified: bool,
    refTxNotified: bool,
    refRxNotified: bool,
    rxClearedBySetTx: bool,
    txClearedBySetRx: bool,
    txThr: int,
    rxThr: int,
    data: int,
    written: int,
    refWritten: int,
    readTotal: int,
    dropped: int,
    buf: List[int],
    head: int,
    tail: int,
    blocks: List[List[int]],
    sizes: List[int],
    rpos0: int,
    refQ: List[int],
    refSizes: List[int],
    refRpos0: int,
    contentOk: bool,
    retMatchOk: bool,
    notifMatchOk: bool,
    readCapOk: bool,
    lastExpRet: int,
    lastActRet: int,
    lastExpRem: int,
    lastActRem: int,
    lastExpNotif: List[str],
    lastActNotif: List[str],
    actCONN: int,
    expCONN: int,
    discSeen: bool,
    inSeen: bool,
    outSeen: bool,
    readSinceNotify: bool,
    writeSinceNotify: bool,
    lastCore: str,
    inited: bool,
    stopped: bool,
    ops: int,
    steps: int,
  }

  var st: St

  action init = {
    nondet tcb = oneOf(Set(true, false))
    nondet rcb = oneOf(Set(true, false))
    st' = {
      txReady: false, rxReady: false,
      txHasCb: tcb, rxHasCb: rcb,
      txNotified: false, rxNotified: false,
      refTxNotified: false, refRxNotified: false,
      rxClearedBySetTx: false, txClearedBySetRx: false,
      txThr: 0, rxThr: 0,
      data: 0, written: 0, refWritten: 0, readTotal: 0, dropped: 0,
      buf: if (IMPL == "block") [] else ZERO_BUF,
      head: 0, tail: 0,
      blocks: [], sizes: [], rpos0: 0,
      refQ: [], refSizes: [], refRpos0: 0,
      contentOk: true, retMatchOk: true, notifMatchOk: true, readCapOk: true,
      lastExpRet: 0, lastActRet: 0, lastExpRem: 0, lastActRem: 0,
      lastExpNotif: [], lastActNotif: [],
      actCONN: 0, expCONN: 0,
      discSeen: false,
      inSeen: false, outSeen: false,
      readSinceNotify: false, writeSinceNotify: false,
      lastCore: "none", inited: false, stopped: false, ops: 0, steps: 0,
    }
  }

  pure def min2(a: int, b: int): int = if (a < b) a else b

  pure def dropHead(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropHeadBlocks(l: List[List[int]]): List[List[int]] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def concatList(a: List[int], b: List[int]): List[int] =
    range(0, b.length()).foldl(a, (acc, i) => acc.append(b[i]))

  pure def takeList(l: List[int], k: int): List[int] =
    range(0, k).foldl([], (acc, i) => acc.append(l[i]))

  pure def dropList(l: List[int], k: int): List[int] =
    range(k, l.length()).foldl([], (acc, i) => acc.append(l[i]))

  pure def ringWrite(b: List[int], pos: int, vals: List[int]): List[int] =
    range(0, vals.length()).foldl(b, (cur, i) => {
      val idx = (pos + i) % CAP
      range(0, CAP).foldl([], (row, j) => row.append(if (j == idx) vals[i] else cur[j]))
    })

  pure def ringClear(b: List[int], pos: int, k: int): List[int] =
    range(0, k).foldl(b, (cur, i) => {
      val idx = (pos + i) % CAP
      range(0, CAP).foldl([], (row, j) => row.append(if (j == idx) 0 else cur[j]))
    })

  pure def ringRead(b: List[int], pos: int, k: int): List[int] =
    range(0, k).foldl([], (acc, i) => acc.append(b[(pos + i) % CAP]))

  pure def blockFlatten(blks: List[List[int]], rpos0: int): List[int] =
    range(0, blks.length()).foldl([], (acc, k) => {
      val start = if (k == 0) rpos0 else 0
      range(start, blks[k].length()).foldl(acc, (a2, j) => a2.append(blks[k][j]))
    })

  pure def freeAvail(s: St): int =
    if (IMPL == "fifo") {
      if (s.data == CAP) 0 else CAP - s.data - 1
    } else if (IMPL == "mem") {
      CAP - s.data
    } else {
      (BLOCKS - s.sizes.length()) * BS
    }

  pure def freeAvailFifoMem(s: St, dataAfter: int): int =
    if (IMPL == "fifo") {
      if (dataAfter == CAP) 0 else CAP - dataAfter - 1
    } else {
      CAP - dataAfter
    }

  pure def readCap(s: St): int =
    if (IMPL == "block") {
      if (s.sizes.length() == 0) 0 else s.sizes[0] - s.rpos0
    } else {
      s.data
    }

  pure def expFreeAvail(dataLen: int, numBlocks: int): int =
    if (IMPL == "fifo") {
      if (dataLen == CAP) 0 else CAP - dataLen - 1
    } else if (IMPL == "mem") {
      CAP - dataLen
    } else {
      (BLOCKS - numBlocks) * BS
    }

  pure def expWriteAcc(s: St, n: int): int =
    if (IMPL == "block") {
      if (s.refSizes.length() < BLOCKS) n else 0
    } else {
      min2(n, expFreeAvail(s.refQ.length(), s.refSizes.length()))
    }

  pure def expReadCap(s: St): int =
    if (IMPL == "block") {
      if (s.refSizes.length() == 0) 0 else s.refSizes[0] - s.refRpos0
    } else {
      s.refQ.length()
    }

  pure def expReadAcc(s: St, n: int): int =
    min2(n, expReadCap(s))

  pure def expFireIN(s: St, dataAfter: int, thr: int): bool =
    s.rxReady and s.rxHasCb and dataAfter >= thr and not(s.refRxNotified)

  pure def expFireOUT(s: St, freeAfter: int, thr: int): bool =
    s.txReady and s.txHasCb and freeAfter >= thr and not(s.refTxNotified)

  pure def actFireIN(s: St, dataAfter: int): bool =
    if (MUT == "thr_strict")
      s.rxReady and s.rxHasCb and dataAfter > s.rxThr and not(s.rxNotified)
    else
      s.rxReady and s.rxHasCb and dataAfter >= s.rxThr and not(s.rxNotified)

  pure def actFireOUT(s: St, freeAfter: int): bool =
    if (MUT == "thr_strict")
      s.txReady and s.txHasCb and freeAfter > s.txThr and not(s.txNotified)
    else
      s.txReady and s.txHasCb and freeAfter >= s.txThr and not(s.txNotified)

  action streamInit(): bool = all {
    not(st.stopped),
    st.steps < MAXSTEPS,
    st.ops < MAXOPS,
    st' = { ...st, ops: st.ops + 1, steps: st.steps + 1,
      txReady: false, rxReady: false,
      txNotified: false, rxNotified: false,
      refTxNotified: false, refRxNotified: false,
      rxClearedBySetTx: false, txClearedBySetRx: false,
      dropped: st.dropped + st.data,
      data: 0,
      buf: if (IMPL == "block") [] else ZERO_BUF,
      head: 0, tail: 0,
      blocks: [], sizes: [], rpos0: 0,
      refQ: [], refSizes: [], refRpos0: 0,
      lastExpNotif: [], lastActNotif: [],
      lastCore: "init", inited: true },
  }

  action streamFini(): bool = all {
    st.steps < MAXSTEPS,
    st.ops < MAXOPS,
    st' = { ...st, ops: st.ops + 1, steps: st.steps + 1,
      txReady: false, rxReady: false,
      txNotified: false, rxNotified: false,
      refTxNotified: false, refRxNotified: false,
      rxClearedBySetTx: false, txClearedBySetRx: false,
      discSeen: st.discSeen or (st.txReady and st.rxReady),
      dropped: st.dropped + st.data,
      data: 0,
      buf: if (IMPL == "block") [] else ZERO_BUF,
      head: 0, tail: 0,
      blocks: [], sizes: [], rpos0: 0,
      refQ: [], refSizes: [], refRpos0: 0,
      lastExpNotif: [], lastActNotif: [],
      lastCore: "fini" },
  }

  action connectRx(): bool = {
    val pairReady = not(st.rxReady) and st.txReady
    val expAdd = if (pairReady) (if (st.txHasCb) 1 else 0) + (if (st.rxHasCb) 1 else 0) else 0
    val actAdd = if (pairReady and MUT == "conn_single" and st.txHasCb and st.rxHasCb) 1 else expAdd
    all {
      not(st.stopped),
      st.steps < MAXSTEPS,
      st.ops < MAXOPS,
      st' = { ...st, ops: st.ops + 1, steps: st.steps + 1,
        rxReady: true,
        actCONN: st.actCONN + actAdd,
        expCONN: st.expCONN + expAdd,
        lastExpNotif: [], lastActNotif: [],
        lastCore: "connect" },
    }
  }

  action connectTx(): bool = {
    val pairReady = not(st.txReady) and st.rxReady
    val expAdd = if (pairReady) (if (st.rxHasCb) 1 else 0) + (if (st.txHasCb) 1 else 0) else 0
    val actAdd = if (pairReady and MUT == "conn_single" and st.txHasCb and st.rxHasCb) 1 else expAdd
    all {
      not(st.stopped),
      st.steps < MAXSTEPS,
      st.ops < MAXOPS,
      st' = { ...st, ops: st.ops + 1, steps: st.steps + 1,
        txReady: true,
        actCONN: st.actCONN + actAdd,
        expCONN: st.expCONN + expAdd,
        lastExpNotif: [], lastActNotif: [],
        lastCore: "connect" },
    }
  }

  action disconnectRx(): bool = all {
    not(st.stopped),
    st.steps < MAXSTEPS,
    st.ops < MAXOPS,
    st' = { ...st, ops: st.ops + 1, steps: st.steps + 1,
      rxReady: false,
      discSeen: st.discSeen or (st.rxReady and st.txReady),
      lastExpNotif: [], lastActNotif: [],
      lastCore: "disconnect" },
  }

  action disconnectTx(): bool = all {
    not(st.stopped),
    st.steps < MAXSTEPS,
    st.ops < MAXOPS,
    st' = { ...st, ops: st.ops + 1, steps: st.steps + 1,
      txReady: false,
      discSeen: st.discSeen or (st.rxReady and st.txReady),
      lastExpNotif: [], lastActNotif: [],
      lastCore: "disconnect" },
  }

  pure def doWrite(s: St, n: int): St = {
    val expAcc = expWriteAcc(s, n)
    val expWBytes = range(0, expAcc).foldl([], (a, i) => a.append(s.refWritten + 1 + i))
    val expRefQ = concatList(s.refQ, expWBytes)
    val expRefSizes = if (IMPL == "block" and expAcc > 0) s.refSizes.append(expAcc) else s.refSizes
    val expDataAfter = expRefQ.length()
    val expFire = expFireIN(s, expDataAfter, s.rxThr)
    val expCallNotif = if (expFire) ["IN"] else []

    val raw = if (IMPL == "block")
      (if (s.sizes.length() < BLOCKS) n else 0)
    else
      min2(n, freeAvail(s))
    val acc = if (MUT == "fifo_noslot" and IMPL == "fifo") min2(n, CAP - s.data) else raw
    val wBytes = range(0, acc).foldl([], (a, i) => a.append(s.written + 1 + i))
    val dataAfter = s.data + acc
    val actFire = actFireIN(s, dataAfter)
    val actCallNotif = if (actFire and MUT != "notify_no_cb") ["IN"] else []
    val s1 = {
      ...s,
      data: dataAfter,
      written: s.written + acc,
      refWritten: s.refWritten + expAcc,
      buf: if (IMPL == "block" or acc == 0) s.buf else ringWrite(s.buf, s.head, wBytes),
      head: if (IMPL == "block") 0 else (s.head + acc) % CAP,
      blocks: if (IMPL == "block" and acc > 0) s.blocks.append(wBytes) else s.blocks,
      sizes: if (IMPL == "block" and acc > 0) s.sizes.append(acc) else s.sizes,
      refQ: expRefQ,
      refSizes: expRefSizes,
      retMatchOk: s.retMatchOk and acc == expAcc and dataAfter == expDataAfter,
      lastExpRet: expAcc,
      lastActRet: acc,
      lastExpRem: expDataAfter,
      lastActRem: dataAfter,
      writeSinceNotify: true,
      txNotified: MUT == "no_clear" and s.txNotified,
      refTxNotified: false,
      txClearedBySetRx: false,
    }
    {
      ...s1,
      rxNotified: actFire or s1.rxNotified,
      refRxNotified: expFire or s1.refRxNotified,
      notifMatchOk: s.notifMatchOk and actCallNotif == expCallNotif,
      lastExpNotif: expCallNotif,
      lastActNotif: actCallNotif,
      readSinceNotify: if (actFire) false else s.readSinceNotify,
      inSeen: s.inSeen or (actCallNotif.length() > 0),
      lastCore: "write",
    }
  }

  action write(n: int): bool = all {
    not(st.stopped),
    n <= WMAX,
    st.steps < MAXSTEPS,
    st.ops < MAXOPS,
    st.inited,
    st' = { ...doWrite(st, n), ops: st.ops + 1, steps: st.steps + 1 },
  }

  pure def doRead(s: St, n: int): St = {
    val expAcc = expReadAcc(s, n)
    val expBytes = takeList(s.refQ, expAcc)
    val expRefQ = dropList(s.refQ, expAcc)
    val expChunkDone = IMPL == "block" and expAcc > 0 and s.refRpos0 + expAcc == s.refSizes[0]
    val expRefSizes = if (expChunkDone) dropHead(s.refSizes) else s.refSizes
    val expRefRpos0 = if (expChunkDone) 0
      else if (IMPL == "block" and expAcc > 0) s.refRpos0 + expAcc
      else s.refRpos0
    val expDataAfter = expRefQ.length()
    val expFreeAfter = expFreeAvail(expDataAfter, expRefSizes.length())
    val expFire = expFireOUT(s, expFreeAfter, s.txThr)
    val expCallNotif = if (expFire) ["OUT"] else []

    val cap = if (MUT == "block_cross" and IMPL == "block")
      s.data
    else if (MUT == "stall_last_byte")
      (if (s.data <= 1) 0 else min2(readCap(s), s.data - 1))
    else
      readCap(s)
    val acc = min2(n, cap)
    val rawRead = if (acc == 0) {
      []
    } else if (IMPL == "block") {
      if (MUT == "wrong_block" and s.blocks.length() >= 2)
        range(0, acc).foldl([], (a, i) => a.append(s.blocks[1][(s.rpos0 + i) % s.blocks[1].length()]))
      else if (MUT == "block_cross")
        takeList(blockFlatten(s.blocks, s.rpos0), acc)
      else
        range(0, acc).foldl([], (a, i) => a.append(s.blocks[0][s.rpos0 + i]))
    } else {
      ringRead(s.buf, s.tail, acc)
    }
    val rBytes = if (MUT == "swap_adj" and rawRead.length() >= 2)
      concatList([rawRead[1], rawRead[0]], dropList(rawRead, 2))
    else
      rawRead
    val dataAfter = s.data - acc
    val chunkDone = IMPL == "block" and acc > 0 and s.rpos0 + acc == s.sizes[0]
    val memReset = IMPL == "mem" and n >= s.data
    val freeAfter = if (IMPL == "block")
      (BLOCKS - (s.sizes.length() - (if (chunkDone) 1 else 0))) * BS
    else
      freeAvailFifoMem(s, dataAfter)
    val actFire = actFireOUT(s, freeAfter)
    val actCallNotif = if (actFire and MUT != "notify_no_cb") ["OUT"] else []
    val rp0 = if (chunkDone) 0
      else if (IMPL == "block" and acc > 0) s.rpos0 + acc
      else s.rpos0
    val s1 = {
      ...s,
      data: dataAfter,
      readTotal: s.readTotal + acc,
      buf: if (IMPL == "block") s.buf
        else if (memReset) ZERO_BUF
        else if (acc == 0) s.buf
        else ringClear(s.buf, s.tail, acc),
      head: if (IMPL == "block" or memReset) 0 else s.head,
      tail: if (IMPL == "block" or memReset) 0 else (s.tail + acc) % CAP,
      blocks: if (chunkDone) dropHeadBlocks(s.blocks) else s.blocks,
      sizes: if (chunkDone) dropHead(s.sizes) else s.sizes,
      rpos0: rp0,
      refQ: expRefQ,
      refSizes: expRefSizes,
      refRpos0: expRefRpos0,
      contentOk: s.contentOk and rBytes == expBytes,
      retMatchOk: s.retMatchOk and acc == expAcc and dataAfter == expDataAfter,
      readCapOk: s.readCapOk and acc <= readCap(s),
      lastExpRet: expAcc,
      lastActRet: acc,
      lastExpRem: expDataAfter,
      lastActRem: dataAfter,
      readSinceNotify: true,
      rxNotified: MUT == "no_clear" and s.rxNotified,
      refRxNotified: false,
      rxClearedBySetTx: false,
    }
    {
      ...s1,
      txNotified: actFire or s1.txNotified,
      refTxNotified: expFire or s1.refTxNotified,
      notifMatchOk: s.notifMatchOk and actCallNotif == expCallNotif,
      lastExpNotif: expCallNotif,
      lastActNotif: actCallNotif,
      writeSinceNotify: if (actFire) false else s.writeSinceNotify,
      outSeen: s.outSeen or (actCallNotif.length() > 0),
      lastCore: "read",
    }
  }

  action read(n: int): bool = all {
    n <= WMAX,
    st.steps < MAXSTEPS,
    st.ops < MAXOPS,
    st.inited,
    st' = { ...doRead(st, n), ops: st.ops + 1, steps: st.steps + 1 },
  }

  action drainRead(): bool = all {
    st.data > 0,
    readCap(st) > 0,
    st' = doRead(st, 1),
  }

  action stopWrite(): bool = all {
    not(st.stopped),
    st.inited,
    st.written > 0,
    st' = { ...st, stopped: true, lastCore: "stop" },
  }

  action serviceRead(): bool = all {
    st.stopped,
    st.inited,
    st.data > 0,
    st' = doRead(st, 1),
  }

  action setTxThr(t: int): bool = {
    if (st.steps >= MAXSTEPS) {
      all { false, st' = st }
    } else {
      val s1 = { ...st, txThr: t }
      val freeAfter = freeAvail(s1)
      val actFire = actFireOUT(s1, freeAfter)
      val actCallNotif = if (actFire and MUT != "notify_no_cb") ["OUT"] else []
      val expFreeAfter = expFreeAvail(st.refQ.length(), st.refSizes.length())
      val expFire = expFireOUT(st, expFreeAfter, t)
      val expCallNotif = if (expFire) ["OUT"] else []
      all {
        not(st.stopped),
        st.ops < MAXOPS,
        t <= THRMAX,
        st' = { ...s1, ops: st.ops + 1, steps: st.steps + 1,
          rxNotified: if (MUT == "thr_no_clear") st.rxNotified else false,
          refRxNotified: false,
          rxClearedBySetTx: st.rxClearedBySetTx or st.refRxNotified,
          txNotified: actFire or st.txNotified,
          refTxNotified: expFire or st.refTxNotified,
          notifMatchOk: st.notifMatchOk and actCallNotif == expCallNotif,
          lastExpNotif: expCallNotif,
          lastActNotif: actCallNotif,
          writeSinceNotify: if (actFire) false else st.writeSinceNotify,
          outSeen: st.outSeen or (actCallNotif.length() > 0),
          lastCore: "settx" },
      }
    }
  }

  action setRxThr(t: int): bool = {
    if (st.steps >= MAXSTEPS) {
      all { false, st' = st }
    } else {
      val s1 = { ...st, rxThr: t }
      val dataAfter = s1.data
      val actFire = actFireIN(s1, dataAfter)
      val actCallNotif = if (actFire and MUT != "notify_no_cb") ["IN"] else []
      val expDataAfter = st.refQ.length()
      val expFire = expFireIN(st, expDataAfter, t)
      val expCallNotif = if (expFire) ["IN"] else []
      all {
        not(st.stopped),
        st.ops < MAXOPS,
        t <= THRMAX,
        st' = { ...s1, ops: st.ops + 1, steps: st.steps + 1,
          txNotified: if (MUT == "thr_no_clear") st.txNotified else false,
          refTxNotified: false,
          txClearedBySetRx: st.txClearedBySetRx or st.refTxNotified,
          rxNotified: actFire or st.rxNotified,
          refRxNotified: expFire or st.refRxNotified,
          notifMatchOk: st.notifMatchOk and actCallNotif == expCallNotif,
          lastExpNotif: expCallNotif,
          lastActNotif: actCallNotif,
          readSinceNotify: if (actFire) false else st.readSinceNotify,
          inSeen: st.inSeen or (actCallNotif.length() > 0),
          lastCore: "setrx" },
      }
    }
  }

  action step = any {
    streamInit, streamFini,
    connectRx, connectTx, disconnectRx, disconnectTx,
    write(1), write(2),
    read(1), read(2),
    setTxThr(0), setTxThr(1),
    setRxThr(0), setRxThr(1),
    drainRead,
    stopWrite,
    serviceRead,
  }

  val invConservation = st.written == st.readTotal + st.data + st.dropped

  val invCapacity = all {
    st.data <= (if (IMPL == "fifo") CAP - 1 else (if (IMPL == "mem") CAP else BLOCKS * BS)),
    IMPL == "block" implies all {
      st.sizes.length() <= BLOCKS,
      range(0, st.sizes.length()).foldl(true, (ok, k) =>
        ok and st.sizes[k] <= BS),
      st.sizes.length() > 0 implies st.rpos0 < st.sizes[0],
      st.data == range(0, st.sizes.length()).foldl(0, (a, k) =>
        a + st.sizes[k] - (if (k == 0) st.rpos0 else 0)),
      st.sizes.length() == 0 implies st.data == 0,
    },
  }

  val invGate = all {
    st.lastCore == "write" or st.lastCore == "setrx"
      implies not(st.rxReady and st.rxHasCb and st.data >= st.rxThr and not(st.rxNotified)),
    st.lastCore == "read" or st.lastCore == "settx"
      implies not(st.txReady and st.txHasCb and freeAvail(st) >= st.txThr and not(st.txNotified)),
  }

  val invEvtCount = st.actCONN == st.expCONN

  val invNotifFresh = all {
    st.rxNotified implies not(st.readSinceNotify),
    st.txNotified implies not(st.writeSinceNotify),
  }

  val invNotify = all {
    st.notifMatchOk,
    st.lastActNotif == st.lastExpNotif,
    st.lastActNotif.length() == st.lastExpNotif.length(),
  }

  val invContent = all {
    st.contentOk,
    st.retMatchOk,
    st.lastActRet == st.lastExpRet,
    st.lastActRem == st.lastExpRem,
    st.refQ.length() == st.data,
    if (IMPL == "block") all {
      st.blocks.length() == st.sizes.length(),
      range(0, st.blocks.length()).foldl(true, (ok, k) =>
        ok and st.blocks[k].length() == st.sizes[k]),
      blockFlatten(st.blocks, st.rpos0) == st.refQ,
    } else all {
      st.head >= 0 and st.head < CAP,
      st.tail >= 0 and st.tail < CAP,
      IMPL == "fifo" implies
        (if (st.head >= st.tail) st.head - st.tail else CAP - (st.tail - st.head)) == st.data,
      IMPL == "mem" implies
        (st.tail + st.data) % CAP == st.head,
      ringRead(st.buf, st.tail, st.data) == st.refQ,
    },
  }

  val invReadCap = st.readCapOk

  invariant invAll = all {
    invConservation, invCapacity, invReadCap, invGate, invEvtCount, invNotifFresh, invNotify, invContent,
  }

  val witnessOnIn = st.inSeen
  val witnessOnOut = st.outSeen
  val witnessConnPair = st.expCONN >= 2
  val witnessThresholdEdge = st.data == st.rxThr and st.rxThr > 0
  val witnessFiniDrop = st.dropped > 0
  val witnessDisc = st.discSeen
  val witnessWrap = IMPL != "block" and st.tail > st.head and st.data > 0
  val witnessBlockPartial = IMPL == "block" and st.rpos0 > 0 and st.sizes.length() >= 2
  val witnessTxThrReenableRx = st.rxClearedBySetTx and st.lastActNotif == ["IN"]
  val witnessRxThrReenableTx = st.txClearedBySetRx and st.lastActNotif == ["OUT"]
  val witnessNoCbSuppress =
    not(st.rxHasCb) and st.rxReady and st.data >= st.rxThr and st.lastActNotif == [] and
    (st.lastCore == "write" or st.lastCore == "setrx")
  val witnessDiscSuppress =
    not(st.rxReady) and st.rxHasCb and st.data >= st.rxThr and st.lastActNotif == [] and
    (st.lastCore == "write" or st.lastCore == "setrx")
  val witnessAlreadyNotifiedSuppress =
    st.rxReady and st.rxHasCb and st.data >= st.rxThr and st.rxNotified and st.lastActNotif == [] and
    (st.lastCore == "write" or st.lastCore == "setrx")
  val witnessStopUnderBudget = st.stopped and st.written > 0 and st.ops < MAXOPS
  val witnessStopDrainDone =
    st.stopped and st.written > 0 and st.ops < MAXOPS and st.data == 0 and st.readTotal + st.dropped == st.written

  val drained = st.data == 0
  val acceptedAccounted = st.data == 0 and st.readTotal + st.dropped == st.written

  val vars = (st)

  temporal propDrain =
    (drainRead.weakFair(vars) and serviceRead.weakFair(vars)) implies
    always((st.ops == MAXOPS or st.stopped) implies eventually(acceptedAccounted))

  temporal propDrainAfterStop =
    serviceRead.weakFair(vars) implies
    always(st.stopped implies eventually(acceptedAccounted))
}

module vsf_stream_fifo {
  import vsf_stream_core(IMPL = "fifo", MUT = "current", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_mem {
  import vsf_stream_core(IMPL = "mem", MUT = "current", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_block {
  import vsf_stream_core(IMPL = "block", MUT = "current", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_fifo_live {
  import vsf_stream_core(IMPL = "fifo", MUT = "current", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_fifo6 {
  import vsf_stream_core(IMPL = "fifo", MUT = "current", WMAX = 1, MAXOPS = 6).*
}

module vsf_stream_m_no_clear {
  import vsf_stream_core(IMPL = "fifo", MUT = "no_clear", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_thr_strict {
  import vsf_stream_core(IMPL = "fifo", MUT = "thr_strict", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_conn_single {
  import vsf_stream_core(IMPL = "fifo", MUT = "conn_single", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_fifo_noslot {
  import vsf_stream_core(IMPL = "fifo", MUT = "fifo_noslot", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_block_cross {
  import vsf_stream_core(IMPL = "block", MUT = "block_cross", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_swap_adj {
  import vsf_stream_core(IMPL = "fifo", MUT = "swap_adj", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_wrong_block {
  import vsf_stream_core(IMPL = "block", MUT = "wrong_block", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_thr_no_clear {
  import vsf_stream_core(IMPL = "fifo", MUT = "thr_no_clear", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_m_notify_no_cb {
  import vsf_stream_core(IMPL = "fifo", MUT = "notify_no_cb", WMAX = 2, MAXOPS = 4).*
}

module vsf_stream_fifo_stop_live {
  import vsf_stream_core(IMPL = "fifo", MUT = "current", WMAX = 2, MAXOPS = 3).*
}

module vsf_stream_block_stop_live {
  import vsf_stream_core(IMPL = "block", MUT = "current", WMAX = 2, MAXOPS = 3).*
}

module vsf_stream_m_stall_last_byte {
  import vsf_stream_core(IMPL = "fifo", MUT = "stall_last_byte", WMAX = 2, MAXOPS = 3).*
}

module vsf_stream_m_stall_last_byte_block {
  import vsf_stream_core(IMPL = "block", MUT = "stall_last_byte", WMAX = 2, MAXOPS = 3).*
}
