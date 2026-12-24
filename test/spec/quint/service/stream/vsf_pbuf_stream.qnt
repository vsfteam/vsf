// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_pbuf_stream_base", "main": "vsf_pbuf_stream", "expect": "pass", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m1_reader_init_err", "main": "vsf_pbuf_stream_m1_reader_init_err", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m2_reader_first_size_zero", "main": "vsf_pbuf_stream_m2_reader_first_size_zero", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m3_reader_readbyte_neg_true", "main": "vsf_pbuf_stream_m3_reader_readbyte_neg_true", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m4_writer_flush_drop_on_reject", "main": "vsf_pbuf_stream_m4_writer_flush_drop_on_reject", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}, {"id": "vsf_pbuf_stream_m5_queue_count_wrap", "main": "vsf_pbuf_stream_m5_queue_count_wrap", "expect": "violation", "invariants": ["Safety"], "source": "test/spec/quint/README.md §vsf_pbuf_stream"}]}
module vsf_pbuf_stream_core {
  const COUNT_CAP: int
  const POOL_CAP: int
  const BLOCK_CAP: int
  const MAX_BYTES: int
  const DRAIN_THRESH: int
  const READY_THRESH: int
  const MODE: str

  var pbufOwner: int -> str
  var pbufLen: int -> int
  var pbufStart: int -> int

  var qNodes: List[int]
  var qCount: int
  var qIsOpen: bool
  var qIsFull: bool
  var qIsReady: bool
  var qIsDrain: bool

  var wCur: int
  var wOff: int
  var wBufSize: int
  var wTotalWritten: int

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
    qCount' = 0,
    qIsOpen' = false,
    qIsFull' = false,
    qIsReady' = false,
    qIsDrain' = false,

    wCur' = -1,
    wOff' = 0,
    wBufSize' = 0,
    wTotalWritten' = 0,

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
    qCount' = qCount,
    qIsOpen' = qIsOpen,
    qIsFull' = qIsFull,
    qIsReady' = qIsReady,
    qIsDrain' = qIsDrain,
    wCur' = wCur,
    wOff' = wOff,
    wBufSize' = wBufSize,
    wTotalWritten' = wTotalWritten,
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
    qCount' = qCount,
    qIsFull' = qIsFull,
    qIsReady' = qIsReady,
    qIsDrain' = qIsDrain,
    wCur' = wCur,
    wOff' = wOff,
    wBufSize' = wBufSize,
    wTotalWritten' = wTotalWritten,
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

  action actClose = all {
    rInited,
    qIsOpen,
    qIsOpen' = false,
    pbufOwner' = pbufOwner,
    pbufLen' = pbufLen,
    pbufStart' = pbufStart,
    qNodes' = qNodes,
    qCount' = qCount,
    qIsFull' = qIsFull,
    qIsReady' = qIsReady,
    qIsDrain' = qIsDrain,
    wCur' = wCur,
    wOff' = wOff,
    wBufSize' = wBufSize,
    wTotalWritten' = wTotalWritten,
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

  action actWriterWrite = {
    val freeId = firstFreePbuf
    val canAlloc = (wCur == -1) and qIsOpen and (freeId != -1)
    val activeId = if (wCur != -1) wCur else freeId
    val curOff = if (wCur != -1) wOff else 0
    val curStart = if (wCur != -1) pbufStart.get(wCur) else wTotalWritten
    val canWrite = ((wCur != -1 and wOff < wBufSize) or canAlloc) and (wTotalWritten < MAX_BYTES)
    all {
      rInited,
      canWrite,
      val newOff = curOff + 1
      val fullBlock = (newOff == BLOCK_CAP)
      val sendAllowed = qIsOpen and ((MODE == "m5_queue_count_wrap") or (qCount < COUNT_CAP))
      val doSendSuccess = fullBlock and sendAllowed
      val doSendReject = fullBlock and not(sendAllowed)
      val nextQCount =
        if (doSendSuccess)
          if (MODE == "m5_queue_count_wrap") (qCount + 1) % (COUNT_CAP + 1)
          else qCount + 1
        else qCount
      val nextQNodes = if (doSendSuccess) qNodes.append(activeId) else qNodes
      val nextOwner =
        if (doSendSuccess) pbufOwner.set(activeId, "queue")
        else if (doSendReject and MODE == "m4_writer_flush_drop_on_reject") pbufOwner.set(activeId, "leaked")
        else pbufOwner.set(activeId, "writer")
      val nextWCur =
        if (doSendSuccess) -1
        else if (doSendReject and MODE == "m4_writer_flush_drop_on_reject") -1
        else activeId
      val nextWOff =
        if (doSendSuccess) 0
        else if (doSendReject and MODE == "m4_writer_flush_drop_on_reject") 0
        else newOff
      val nextWBufSize =
        if (doSendSuccess) 0
        else if (doSendReject and MODE == "m4_writer_flush_drop_on_reject") 0
        else BLOCK_CAP
      all {
        pbufOwner' = nextOwner,
        pbufLen' = pbufLen.set(activeId, newOff),
        pbufStart' = pbufStart.set(activeId, curStart),
        qNodes' = nextQNodes,
        qCount' = nextQCount,
        qIsOpen' = qIsOpen,
        qIsFull' = if (doSendSuccess) (nextQCount >= COUNT_CAP) else if (doSendReject and qIsOpen) true else qIsFull,
        qIsReady' = if (doSendSuccess and nextQCount >= READY_THRESH + 1) true else qIsReady,
        qIsDrain' = if (doSendSuccess and nextQCount > DRAIN_THRESH) false else qIsDrain,
        wCur' = nextWCur,
        wOff' = nextWOff,
        wBufSize' = nextWBufSize,
        wTotalWritten' = wTotalWritten + 1,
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
    wCur != -1,
    wOff > 0,
    val sendAllowed = qIsOpen and ((MODE == "m5_queue_count_wrap") or (qCount < COUNT_CAP))
    val nextQCount =
      if (sendAllowed)
        if (MODE == "m5_queue_count_wrap") (qCount + 1) % (COUNT_CAP + 1)
        else qCount + 1
      else qCount
    all {
      pbufOwner' =
        if (sendAllowed) pbufOwner.set(wCur, "queue")
        else if (MODE == "m4_writer_flush_drop_on_reject") pbufOwner.set(wCur, "leaked")
        else pbufOwner,
      pbufLen' = pbufLen,
      pbufStart' = pbufStart,
      qNodes' = if (sendAllowed) qNodes.append(wCur) else qNodes,
      qCount' = nextQCount,
      qIsOpen' = qIsOpen,
      qIsFull' = if (sendAllowed) (nextQCount >= COUNT_CAP) else if (qIsOpen and qCount >= COUNT_CAP) true else qIsFull,
      qIsReady' = if (sendAllowed and nextQCount >= READY_THRESH + 1) true else qIsReady,
      qIsDrain' = if (sendAllowed and nextQCount > DRAIN_THRESH) false else qIsDrain,
      wCur' =
        if (sendAllowed) -1
        else if (MODE == "m4_writer_flush_drop_on_reject") -1
        else wCur,
      wOff' =
        if (sendAllowed) 0
        else if (MODE == "m4_writer_flush_drop_on_reject") 0
        else wOff,
      wBufSize' =
        if (sendAllowed) 0
        else if (MODE == "m4_writer_flush_drop_on_reject") 0
        else wBufSize,
      wTotalWritten' = wTotalWritten,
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

  action actDirectQueueSend = {
    val freeId = firstFreePbuf
    all {
      rInited,
      wCur == -1,
      qIsOpen,
      freeId != -1,
      wTotalWritten < MAX_BYTES,
      val sendAllowed = (MODE == "m5_queue_count_wrap") or (qCount < COUNT_CAP)
      val nextQCount =
        if (sendAllowed)
          if (MODE == "m5_queue_count_wrap") (qCount + 1) % (COUNT_CAP + 1)
          else qCount + 1
        else qCount
      all {
        pbufOwner' = if (sendAllowed) pbufOwner.set(freeId, "queue") else pbufOwner,
        pbufLen' = if (sendAllowed) pbufLen.set(freeId, 1) else pbufLen,
        pbufStart' = if (sendAllowed) pbufStart.set(freeId, wTotalWritten) else pbufStart,
        qNodes' = if (sendAllowed) qNodes.append(freeId) else qNodes,
        qCount' = nextQCount,
        qIsOpen' = qIsOpen,
        qIsFull' = if (sendAllowed) (nextQCount >= COUNT_CAP) else true,
        qIsReady' = if (sendAllowed and nextQCount >= READY_THRESH + 1) true else qIsReady,
        qIsDrain' = if (sendAllowed and nextQCount > DRAIN_THRESH) false else qIsDrain,
        wCur' = wCur,
        wOff' = wOff,
        wBufSize' = wBufSize,
        wTotalWritten' = if (sendAllowed) wTotalWritten + 1 else wTotalWritten,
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

  action actReaderReadByte = all {
    rInited,
    val needFetch = (rCur == -1) and (qNodes.length() > 0)
    val fetchedId = if (needFetch) qNodes[0] else rCur
    val nextQNodes = if (needFetch) popHead(qNodes) else qNodes
    val nextQCount =
      if (needFetch)
        if (qCount > 0) qCount - 1 else COUNT_CAP
      else qCount
    val nextQIsFull = if (needFetch) false else qIsFull
    val nextQIsReady = if (needFetch and nextQCount == 0) false else qIsReady
    val nextQIsDrain = if (needFetch and nextQCount <= DRAIN_THRESH) true else qIsDrain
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
      qCount' = nextQCount,
      qIsOpen' = qIsOpen,
      qIsFull' = nextQIsFull,
      qIsReady' = nextQIsReady,
      qIsDrain' = nextQIsDrain,
      wCur' = wCur,
      wOff' = wOff,
      wBufSize' = wBufSize,
      wTotalWritten' = wTotalWritten,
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
    actClose,
    actWriterWrite,
    actWriterFlush,
    actDirectQueueSend,
    actReaderReadByte,
  }

  val InvReaderInit =
    rBound implies (rInited and rInitOk)

  val InvReaderFirstRead =
    not(rFirstReadFailed)
    and ((rCur != -1) implies (rBufSize == pbufLen.get(rCur) and rOff < rBufSize))

  val InvReadByteContract =
    rLastReadByteValid

  val InvNoLeakAndOrder =
    IDS.forall(id =>
      val ow = pbufOwner.get(id)
      (ow != "leaked")
      and ((ow == "writer") == (wCur == id))
      and ((ow == "reader") == (rCur == id))
      and ((ow == "queue") == listContains(qNodes, id))
    )
    and not(orderViolation)
    and (
      val wBytes = if (wCur != -1) wOff else 0
      val rBytes = if (rCur != -1) (rBufSize - rOff) else 0
      wTotalWritten == rTotalRead + wBytes + queueBytes + rBytes
    )

  val InvQueueCountAndFlags =
    (qCount == qNodes.length())
    and (qCount <= COUNT_CAP)
    and (qIsFull == (qCount == COUNT_CAP))
    and ((qNodes.length() > DRAIN_THRESH) implies not(qIsDrain))

  val Safety =
    InvReaderInit
    and InvReaderFirstRead
    and InvReadByteContract
    and InvNoLeakAndOrder
    and InvQueueCountAndFlags
}

module vsf_pbuf_stream {
  import vsf_pbuf_stream_core(
    COUNT_CAP = 3,
    POOL_CAP = 4,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    DRAIN_THRESH = 0,
    READY_THRESH = 0,
    MODE = "clean"
  ).*
}

module vsf_pbuf_stream_m1_reader_init_err {
  import vsf_pbuf_stream_core(
    COUNT_CAP = 3,
    POOL_CAP = 4,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    DRAIN_THRESH = 0,
    READY_THRESH = 0,
    MODE = "m1_reader_init_err"
  ).*
}

module vsf_pbuf_stream_m2_reader_first_size_zero {
  import vsf_pbuf_stream_core(
    COUNT_CAP = 3,
    POOL_CAP = 4,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    DRAIN_THRESH = 0,
    READY_THRESH = 0,
    MODE = "m2_reader_first_size_zero"
  ).*
}

module vsf_pbuf_stream_m3_reader_readbyte_neg_true {
  import vsf_pbuf_stream_core(
    COUNT_CAP = 3,
    POOL_CAP = 4,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    DRAIN_THRESH = 0,
    READY_THRESH = 0,
    MODE = "m3_reader_readbyte_neg_true"
  ).*
}

module vsf_pbuf_stream_m4_writer_flush_drop_on_reject {
  import vsf_pbuf_stream_core(
    COUNT_CAP = 3,
    POOL_CAP = 4,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    DRAIN_THRESH = 0,
    READY_THRESH = 0,
    MODE = "m4_writer_flush_drop_on_reject"
  ).*
}

module vsf_pbuf_stream_m5_queue_count_wrap {
  import vsf_pbuf_stream_core(
    COUNT_CAP = 3,
    POOL_CAP = 4,
    BLOCK_CAP = 2,
    MAX_BYTES = 5,
    DRAIN_THRESH = 0,
    READY_THRESH = 0,
    MODE = "m5_queue_count_wrap"
  ).*
}
