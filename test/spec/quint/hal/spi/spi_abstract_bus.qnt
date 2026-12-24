// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_spi_abstract_bus", "main": "spi_abstract_bus", "expect": "pass", "invariants": ["invAbsSpiValid"], "source": "verification_records.md 记录 1", "smoke": true}]}
module spi_abstract_bus_types {
  pure val SPI_FIFO_CAP = 2
  pure val SPI_MAX_COUNT = 2

  type AbsSpiState = {
    enabled: bool,
    csActive: bool,
    reqActive: bool,
    reqCount: int,
    transferred: int,
    txFifo: int,
    rxFifo: int,
  }

  pure def absSpiValid(s: AbsSpiState): bool = all {
    0 <= s.txFifo and s.txFifo <= SPI_FIFO_CAP,
    0 <= s.rxFifo and s.rxFifo <= SPI_FIFO_CAP,
    0 <= s.reqCount and s.reqCount <= SPI_MAX_COUNT,
    0 <= s.transferred and s.transferred <= s.reqCount,
    not(s.enabled) implies not(s.reqActive),
    s.reqActive implies s.transferred <= s.reqCount,
  }

  pure def absSpiStepValid(p: AbsSpiState, q: AbsSpiState): bool = any {
    p == q,
    all {
      not(p.enabled), q.enabled,
      not(q.reqActive),
      q.csActive == p.csActive,
      q.txFifo == p.txFifo, q.rxFifo == p.rxFifo,
      q.reqCount == p.reqCount, q.transferred == p.transferred,
    },
    all {
      p.enabled, not(q.enabled),
      not(q.reqActive),
      0 <= q.txFifo and q.txFifo <= SPI_FIFO_CAP,
      0 <= q.rxFifo and q.rxFifo <= SPI_FIFO_CAP,
      0 <= q.reqCount and q.reqCount <= SPI_MAX_COUNT,
      0 <= q.transferred and q.transferred <= q.reqCount,
    },
    all {
      not(p.enabled), not(q.enabled),
      not(q.reqActive), not(q.csActive),
      q.txFifo == 0, q.rxFifo == 0,
      q.reqCount == 0, q.transferred == 0,
    },
    all {
      p.enabled, q.enabled,
      not(p.reqActive), not(q.reqActive),
      q.txFifo == p.txFifo, q.rxFifo == p.rxFifo,
      q.reqCount == p.reqCount, q.transferred == p.transferred,
    },
    all {
      p.enabled, q.enabled,
      not(p.reqActive), not(q.reqActive),
      0 <= q.txFifo and q.txFifo <= SPI_FIFO_CAP,
      0 <= q.rxFifo and q.rxFifo <= SPI_FIFO_CAP,
      q.csActive == p.csActive,
      q.reqCount == p.reqCount, q.transferred == p.transferred,
    },
    all {
      p.enabled, q.enabled,
      not(p.reqActive),
      0 <= q.reqCount and q.reqCount <= SPI_MAX_COUNT,
      0 <= q.transferred and q.transferred <= q.reqCount,
      0 <= q.txFifo and q.txFifo <= SPI_FIFO_CAP,
      0 <= q.rxFifo and q.rxFifo <= SPI_FIFO_CAP,
    },
    all {
      p.enabled, q.enabled,
      p.reqActive,
      q.reqCount == p.reqCount,
      q.transferred >= p.transferred and q.transferred <= p.reqCount,
      0 <= q.txFifo and q.txFifo <= SPI_FIFO_CAP,
      0 <= q.rxFifo and q.rxFifo <= SPI_FIFO_CAP,
    },
  }
}

module spi_abstract_bus {
  import spi_abstract_bus_types.*

  var busEnabled: bool
  var csActive: bool
  var reqActive: bool
  var reqCount: int
  var transferred: int
  var txFifo: int
  var rxFifo: int
  var lastDone: str

  def absView: AbsSpiState = {
    enabled: busEnabled, csActive: csActive, reqActive: reqActive,
    reqCount: reqCount, transferred: transferred, txFifo: txFifo, rxFifo: rxFifo,
  }

  action init = all {
    busEnabled' = false, csActive' = false, reqActive' = false,
    reqCount' = 0, transferred' = 0, txFifo' = 0, rxFifo' = 0, lastDone' = "none",
  }

  action actEnable = all {
    not(busEnabled),
    busEnabled' = true, csActive' = csActive, reqActive' = false,
    reqCount' = reqCount, transferred' = transferred, txFifo' = txFifo, rxFifo' = rxFifo, lastDone' = lastDone,
  }

  action actDisable = all {
    busEnabled, not(reqActive),
    busEnabled' = false, csActive' = false, reqActive' = false,
    reqCount' = reqCount, transferred' = transferred, txFifo' = 0, rxFifo' = 0, lastDone' = lastDone,
  }

  action actFifoXfer = all {
    busEnabled, not(reqActive),
    busEnabled' = true, csActive' = csActive, reqActive' = false,
    reqCount' = reqCount, transferred' = transferred,
    txFifo' = if (txFifo > 0) txFifo - 1 else 1,
    rxFifo' = if (rxFifo < SPI_FIFO_CAP) rxFifo + 1 else 0,
    lastDone' = "fifo",
  }

  action actStartReq = {
    nondet cnt = oneOf(1.to(SPI_MAX_COUNT))
    all {
      busEnabled, not(reqActive),
      busEnabled' = true, csActive' = true, reqActive' = true,
      reqCount' = cnt, transferred' = 0, txFifo' = txFifo, rxFifo' = rxFifo, lastDone' = "none",
    }
  }

  action actProgressReq = {
    val nextTr = transferred + 1
    val done = (nextTr == reqCount)
    all {
      busEnabled, reqActive, transferred < reqCount,
      busEnabled' = true, csActive' = not(done), reqActive' = not(done),
      reqCount' = reqCount, transferred' = nextTr,
      txFifo' = txFifo, rxFifo' = rxFifo,
      lastDone' = if (done) "cpl" else lastDone,
    }
  }

  action actCancelReq = all {
    busEnabled, reqActive,
    busEnabled' = true, csActive' = false, reqActive' = false,
    reqCount' = reqCount, transferred' = transferred,
    txFifo' = 0, rxFifo' = 0, lastDone' = "cancel",
  }

  action step = any {
    actEnable, actDisable, actFifoXfer, actStartReq, actProgressReq, actCancelReq,
  }

  // [ABS-SPI] 抽象 SPI 总线状态有效性
  invariant invAbsSpiValid = absSpiValid(absView)

  // [WIT-ABS-SPI-1] 见证：正常完成可达
  invariant noWitSpiAbsCpl = not(lastDone == "cpl")
  // [WIT-ABS-SPI-2] 见证：取消请求可达
  invariant noWitSpiAbsCancel = not(lastDone == "cancel")
  // [WIT-ABS-SPI-3] 见证：FIFO 传输可达
  invariant noWitSpiAbsFifo = not(lastDone == "fifo")
}
