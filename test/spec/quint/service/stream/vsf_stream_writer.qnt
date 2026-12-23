// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_stream_writer_safety", "main": "vsf_stream_writer", "expect": "pass", "invariants": ["invAll"], "source": "source/service/stream/vsf_stream_writer.c"}, {"id": "vsf_stream_writer_w_fail_rejected", "main": "vsf_stream_writer", "expect": "violation", "invariants": ["notWitnessFailRejected"], "source": "source/service/stream/vsf_stream_writer.c"}, {"id": "vsf_stream_writer_m_neg1_as_true", "main": "vsf_stream_writer_m_neg1_as_true", "expect": "violation", "invariants": ["invAll"], "source": "source/service/stream/vsf_stream_writer.c"}]}
module vsf_stream_writer_core {
  const MAX_OPS: int
  const CAP: int
  const MODE: str

  var txOpen: bool
  var pbufAvail: bool
  var pbufNoWrite: bool
  var hasCur: bool
  var curOff: int
  var lastWriteRet: int
  var lastWriteByteRet: bool
  var lastExpectOk: bool
  var ops: int

  action init = all {
    txOpen' = true,
    pbufAvail' = true,
    pbufNoWrite' = false,
    hasCur' = false,
    curOff' = 0,
    lastWriteRet' = 0,
    lastWriteByteRet' = false,
    lastExpectOk' = false,
    ops' = 0,
  }

  action actSetTx(open: bool): bool = all {
    ops < MAX_OPS,
    txOpen' = open,
    pbufAvail' = pbufAvail,
    pbufNoWrite' = pbufNoWrite,
    hasCur' = hasCur,
    curOff' = curOff,
    lastWriteRet' = lastWriteRet,
    lastWriteByteRet' = lastWriteByteRet,
    lastExpectOk' = lastExpectOk,
    ops' = ops + 1,
  }

  action actSetPbuf(avail: bool, noWrite: bool): bool = all {
    ops < MAX_OPS,
    txOpen' = txOpen,
    pbufAvail' = avail,
    pbufNoWrite' = noWrite,
    hasCur' = hasCur,
    curOff' = curOff,
    lastWriteRet' = lastWriteRet,
    lastWriteByteRet' = lastWriteByteRet,
    lastExpectOk' = lastExpectOk,
    ops' = ops + 1,
  }

  action actWriteByte = all {
    ops < MAX_OPS,
    val gotPbuf = hasCur or (txOpen and pbufAvail)
    val nextHasCurInit = gotPbuf
    val canWrite = gotPbuf and curOff < CAP and not(pbufNoWrite)
    val ret = if (canWrite) 1 else -1
    val byteOk =
      if (MODE == "m_neg1_as_true") (ret != 0)
      else (ret == 1)
    val newOff = if (canWrite) curOff + 1 else curOff
    val flushed = canWrite and (newOff == CAP)
    all {
      txOpen' = txOpen,
      pbufAvail' = if (not(hasCur) and txOpen and pbufAvail) false else pbufAvail,
      pbufNoWrite' = pbufNoWrite,
      hasCur' = if (flushed) false else nextHasCurInit,
      curOff' = if (flushed) 0 else newOff,
      lastWriteRet' = ret,
      lastWriteByteRet' = byteOk,
      lastExpectOk' = canWrite,
      ops' = ops + 1,
    }
  }

  action actFlush = all {
    ops < MAX_OPS,
    hasCur,
    txOpen' = txOpen,
    pbufAvail' = pbufAvail,
    pbufNoWrite' = pbufNoWrite,
    hasCur' = false,
    curOff' = 0,
    lastWriteRet' = lastWriteRet,
    lastWriteByteRet' = lastWriteByteRet,
    lastExpectOk' = lastExpectOk,
    ops' = ops + 1,
  }

  action step = any {
    actSetTx(true),
    actSetTx(false),
    actSetPbuf(true, false),
    actSetPbuf(true, true),
    actSetPbuf(false, false),
    actWriteByte,
    actFlush,
  }

  val invWriteByteIffSuccess =
    (ops > 0 and lastWriteRet != 0) implies (
      lastWriteByteRet == lastExpectOk and
      (lastWriteByteRet iff (lastWriteRet == 1))
    )

  val invOffBounds =
    curOff >= 0 and curOff < CAP and (not(hasCur) implies curOff == 0)

  val invAll = invWriteByteIffSuccess and invOffBounds

  val witnessFailRejected =
    ops > 0 and lastWriteRet == -1 and not(lastExpectOk) and not(lastWriteByteRet)

  val notWitnessFailRejected = not(witnessFailRejected)
}

module vsf_stream_writer {
  import vsf_stream_writer_core(MAX_OPS = 6, CAP = 2, MODE = "fixed").*
}

module vsf_stream_writer_m_neg1_as_true {
  import vsf_stream_writer_core(MAX_OPS = 6, CAP = 2, MODE = "m_neg1_as_true").*
}
