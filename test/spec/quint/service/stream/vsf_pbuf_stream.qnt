// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_pbuf_stream_base", "main": "vsf_pbuf_stream", "expect": "pass", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m1_reader_init_err", "main": "vsf_pbuf_stream_m1_reader_init_err", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m2_reader_first_size_zero", "main": "vsf_pbuf_stream_m2_reader_first_size_zero", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m3_reader_readbyte_neg_true", "main": "vsf_pbuf_stream_m3_reader_readbyte_neg_true", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m4_writer_null_alloc", "main": "vsf_pbuf_stream_m4_writer_null_alloc", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}]}
module vsf_pbuf_stream_core {
  const POOL_CAP: int
  const BLOCK_CAP: int
  const MAX_BYTES: int
  const MODE: str

  var pbufOwner: int -> str
  var pbufLen: int -> int
  var pbufStart: int -> int

  var qNodes: List[int]
  var qIsOpen: bool

  var wCur: int
  var wOff: int
  var wBufSize: int
  var wTotalWritten: int
  var wSpuriousAlloc: bool

  var rInited: bool
  var rBound: bool
  var rInitOk: bool
  var rCur: int
  var rOff: int
  var rBufSize: int
  var rTotalRead: int
  var rLastReadByteValid: bool
  var rFirstReadFailed: bool
  var orderViolation: bool

  pure val IDS: Set[int] = 0.to(POOL_CAP - 1)

  pure def popHead(xs: List[int]): List[int] =
    range(1, POOL_CAP + 1).foldl([], (acc, i) =>
      if (i < xs.length()) acc.append(xs[i]) else acc
    )

  pure def listContains(xs: List[int], x: int): bool =
    range(0, POOL_CAP + 1).foldl(false, (acc, i) =>
      if (i < xs.length() and xs[i] == x) true else acc
    )

  val firstFreePbuf: int =
    range(0, POOL_CAP).foldl(-1, (acc, id) =>
      if (acc == -1 and pbufOwner.get(id) == "pool") id else acc
    )

  val queueBytes: int =
    range(0, POOL_CAP + 1).foldl(0, (acc, i) =>
      if (i < qNodes.length()) acc + pbufLen.get(qNodes[i]) else acc
    )

  action init = all {
    pbufOwner' = IDS.mapBy(_ => "pool"),
    pbufLen' = IDS.mapBy(_ => 0),
    pbufStart' = IDS.mapBy(_ => 0),

    qNodes' = [],
    qIsOpen' = false,

    wCur' = -1,
    wOff' = 0,
    wBufSize' = 0,
    wTotalWritten' = 0,
    wSpuriousAlloc' = false,

    rInited' = false,
    rBound' = false,
    rInitOk' = false,
    rCur' = -1,
    rOff' = 0,
    rBufSize' = 0,
    rTotalRead' = 0,
    rLastReadByteValid' = true,
    rFirstReadFailed' = false,
    orderViolation' = false,
  }

  action actReaderInit = all {
    not(rInited),
    rInited' = true,
    rBound' = true,
    rInitOk' = if (MODE == "m1_reader_init_err") false else true,
    pbufOwner' = pbufOwner,
    pbufLen' = pbufLen,
    pbufStart' = pbufStart,
    qNodes' = qNodes,
    qIsOpen' = qIsOpen,
    wCur' = wCur,
    wOff' = wOff,
    wBufSize' = wBufSize,
    wTotalWritten' = wTotalWritten,
    wSpuriousAlloc' = wSpuriousAlloc,
    rCur' = rCur,
    rOff' = rOff,
    rBufSize' = rBufSize,
    rTotalRead' = rTotalRead,
    rLastReadByteValid' = rLastReadByteValid,
    rFirstReadFailed' = rFirstReadFailed,
    orderViolation' = orderViolation,
  }

  action actOpen = all {
    rInited,
    not(qIsOpen),
    qIsOpen' = true,
    pbufOwner' = pbufOwner,
    pbufLen' = pbufLen,
    pbufStart' = pbufStart,
    qNodes' = qNodes,
    wCur' = wCur,
    wOff' = wOff,
    wBufSize' = wBufSize,
    wTotalWritten' = wTotalWritten,
    wSpuriousAlloc' = wSpuriousAlloc,
    rInited' = rInited,
    rBound' = rBound,
    rInitOk' = rInitOk,
    rCur' = rCur,
    rOff' = rOff,
    rBufSize' = rBufSize,
    rTotalRead' = rTotalRead,
    rLastReadByteValid' = rLastReadByteValid,
    rFirstReadFailed' = rFirstReadFailed,
    orderViolation' = orderViolation,
  }

  action actWriterWriteNullOrZero = {
    val freeId = firstFreePbuf
    val buggyAlloc = (MODE == "m4_writer_null_alloc") and (wCur == -1) and qIsOpen and (freeId != -1)
    all {
      rInited,
      qIsOpen,
      wCur == -1,
      freeId != -1,
      pbufOwner' = if (buggyAlloc) pbufOwner.set(freeId, "writer") else pbufOwner,
      pbufLen' = pbufLen,
      pbufStart' = pbufStart,
      qNodes' = qNodes,
      qIsOpen' = qIsOpen,
      wCur' = if (buggyAlloc) freeId else wCur,
      wOff' = if (buggyAlloc) 0 else wOff,
      wBufSize' = if (buggyAlloc) BLOCK_CAP else wBufSize,
      wTotalWritten' = wTotalWritten,
      wSpuriousAlloc' = (wSpuriousAlloc or buggyAlloc),
      rInited' = rInited,
      rBound' = rBound,
      rInitOk' = rInitOk,
      rCur' = rCur,
      rOff' = rOff,
      rBufSize' = rBufSize,
      rTotalRead' = rTotalRead,
      rLastReadByteValid' = rLastReadByteValid,
      rFirstReadFailed' = rFirstReadFailed,
      orderViolation' = orderViolation,
    }
  }

  action actWriterWrite = {
    val freeId = firstFreePbuf
    val canAlloc = (wCur == -1) and qIsOpen and (freeId != -1)
    val activeId = if (wCur != -1) wCur else freeId
    val curOff = if (wCur != -1) wOff else 0
    val curStart = if (wCur != -1) pbufStart.get(wCur) else wTotalWritten
    val canWrite = ((wCur != -1 and wOff < wBufSize) or canAlloc) and (wTotalWritten < MAX_BYTES)
    all {
      rInited,
      qIsOpen,
      canWrite,
      val newOff = curOff + 1
      val fullBlock = (newOff == BLOCK_CAP)
      all {
        pbufOwner' = if (fullBlock) pbufOwner.set(activeId, "queue") else pbufOwner.set(activeId, "writer"),
        pbufLen' = pbufLen.set(activeId, newOff),
        pbufStart' = pbufStart.set(activeId, curStart),
        qNodes' = if (fullBlock) qNodes.append(activeId) else qNodes,
        qIsOpen' = qIsOpen,
        wCur' = if (fullBlock) -1 else activeId,
        wOff' = if (fullBlock) 0 else newOff,
        wBufSize' = if (fullBlock) 0 else BLOCK_CAP,
        wTotalWritten' = wTotalWritten + 1,
        wSpuriousAlloc' = wSpuriousAlloc,
        rInited' = rInited,
        rBound' = rBound,
        rInitOk' = rInitOk,
        rCur' = rCur,
        rOff' = rOff,
        rBufSize' = rBufSize,
        rTotalRead' = rTotalRead,
        rLastReadByteValid' = rLastReadByteValid,
        rFirstReadFailed' = rFirstReadFailed,
        orderViolation' = orderViolation,
      }
    }
  }

  action actWriterFlush = all {
    rInited,
    qIsOpen,
    wCur != -1,
    wOff > 0,
    pbufOwner' = pbufOwner.set(wCur, "queue"),
    pbufLen' = pbufLen,
    pbufStart' = pbufStart,
    qNodes' = qNodes.append(wCur),
    qIsOpen' = qIsOpen,
    wCur' = -1,
    wOff' = 0,
    wBufSize' = 0,
    wTotalWritten' = wTotalWritten,
    wSpuriousAlloc' = wSpuriousAlloc,
    rInited' = rInited,
    rBound' = rBound,
    rInitOk' = rInitOk,
    rCur' = rCur,
    rOff' = rOff,
    rBufSize' = rBufSize,
    rTotalRead' = rTotalRead,
    rLastReadByteValid' = rLastReadByteValid,
    rFirstReadFailed' = rFirstReadFailed,
    orderViolation' = orderViolation,
  }

  action actReaderReadByte = all {
    rInited,
    val needFetch = (rCur == -1) and (qNodes.length() > 0)
    val fetchedId = if (needFetch) qNodes[0] else rCur
    val nextQNodes = if (needFetch) popHead(qNodes) else qNodes
    val loadedBufSize =
      if (needFetch)
        if (MODE == "m2_reader_first_size_zero") 0
        else pbufLen.get(fetchedId)
      else rBufSize
    val loadedOff = if (needFetch) 0 else rOff
    val canDeliver = (fetchedId != -1) and (loadedOff < loadedBufSize)
    val readRes = if (canDeliver) 1 else -1
    val readByteRet =
      if (MODE == "m3_reader_readbyte_neg_true") (readRes != 0)
      else (readRes == 1)
    val expectedPos = if (canDeliver) (pbufStart.get(fetchedId) + loadedOff) else rTotalRead
    val newOff = if (canDeliver) loadedOff + 1 else loadedOff
    val exhausted = canDeliver and (newOff == loadedBufSize)
    val nextOwner =
      if (exhausted) pbufOwner.set(fetchedId, "pool")
      else if (needFetch) pbufOwner.set(fetchedId, "reader")
      else pbufOwner
    all {
      pbufOwner' = nextOwner,
      pbufLen' = pbufLen,
      pbufStart' = pbufStart,
      qNodes' = nextQNodes,
      qIsOpen' = qIsOpen,
      wCur' = wCur,
      wOff' = wOff,
      wBufSize' = wBufSize,
      wTotalWritten' = wTotalWritten,
      wSpuriousAlloc' = wSpuriousAlloc,
      rInited' = rInited,
      rBound' = rBound,
      rInitOk' = rInitOk,
      rCur' = if (exhausted) -1 else fetchedId,
      rOff' = if (exhausted) 0 else newOff,
      rBufSize' = if (exhausted) 0 else loadedBufSize,
      rTotalRead' = if (canDeliver) rTotalRead + 1 else rTotalRead,
      rLastReadByteValid' = (readByteRet == canDeliver),
      rFirstReadFailed' = (rFirstReadFailed or (needFetch and pbufLen.get(fetchedId) > 0 and not(canDeliver))),
      orderViolation' = (orderViolation or (canDeliver and (expectedPos != rTotalRead))),
    }
  }

  action step = any {
    actReaderInit,
    actOpen,
    actWriterWriteNullOrZero,
    actWriterWrite,
    actWriterFlush,
    actReaderReadByte,
  }

  val InvReaderInit =
    rBound implies (rInited and rInitOk)

  val InvReaderFirstRead =
    not(rFirstReadFailed)
    and ((rCur != -1) implies (rBufSize == pbufLen.get(rCur) and rOff < rBufSize))

  val InvReadByteContract =
    rLastReadByteValid

  val InvNoSpuriousNullAlloc =
    not(wSpuriousAlloc)

  val InvNoLeakAndOrder =
    IDS.forall(id =>
      val ow = pbufOwner.get(id)
      ((ow == "writer") == (wCur == id))
      and ((ow == "reader") == (rCur == id))
      and ((ow == "queue") == listContains(qNodes, id))
    )
    and not(orderViolation)
    and (
      val wBytes = if (wCur != -1) wOff else 0
      val rBytes = if (rCur != -1) (rBufSize - rOff) else 0
      wTotalWritten == rTotalRead + wBytes + queueBytes + rBytes
    )

  val Safety =
    InvReaderInit
    and InvReaderFirstRead
    and InvReadByteContract
    and InvNoSpuriousNullAlloc
    and InvNoLeakAndOrder
}

module vsf_pbuf_stream {
  import vsf_pbuf_stream_core(
    POOL_CAP = 3,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    MODE = "clean"
  ).*
}

module vsf_pbuf_stream_m1_reader_init_err {
  import vsf_pbuf_stream_core(
    POOL_CAP = 3,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    MODE = "m1_reader_init_err"
  ).*
}

module vsf_pbuf_stream_m2_reader_first_size_zero {
  import vsf_pbuf_stream_core(
    POOL_CAP = 3,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    MODE = "m2_reader_first_size_zero"
  ).*
}

module vsf_pbuf_stream_m3_reader_readbyte_neg_true {
  import vsf_pbuf_stream_core(
    POOL_CAP = 3,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    MODE = "m3_reader_readbyte_neg_true"
  ).*
}

module vsf_pbuf_stream_m4_writer_null_alloc {
  import vsf_pbuf_stream_core(
    POOL_CAP = 3,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    MODE = "m4_writer_null_alloc"
  ).*
}
