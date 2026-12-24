module cancel_fifo_core {
  const FLUSH_ON_CANCEL: bool
  const DRAIN_ON_CANCEL: bool
  var phase: str
  var tx: List[str]
  var rx: List[str]
  var rxDiscardCnt: int
  var receivedByB: str

  action init = all {
    phase' = "start", tx' = [], rx' = [], rxDiscardCnt' = 0, receivedByB' = "none",
  }

  action step = any {
    all { phase == "start", phase' = "A", tx' = tx.append("A"), rx' = rx, rxDiscardCnt' = rxDiscardCnt, receivedByB' = receivedByB },
    all { tx.length() > 0, phase' = phase, tx' = tx.tail(), rx' = rx.append(tx.head()), rxDiscardCnt' = rxDiscardCnt, receivedByB' = receivedByB },
    all { phase == "A", rx.length() > 0, phase' = "doneA", tx' = tx, rx' = rx.tail(), rxDiscardCnt' = rxDiscardCnt, receivedByB' = receivedByB },
    all { phase == "A", phase' = "cancelled",
          tx' = if (FLUSH_ON_CANCEL) [] else tx,
          rx' = if (FLUSH_ON_CANCEL) [] else rx,
          rxDiscardCnt' = if (DRAIN_ON_CANCEL) (rxDiscardCnt + tx.length() + rx.length()) else rxDiscardCnt,
          receivedByB' = receivedByB },
    all { phase.in(Set("doneA", "cancelled")), phase' = "B",
          tx' = tx.append("B"),
          rx' = if (DRAIN_ON_CANCEL and rxDiscardCnt > 0 and rx.length() > 0) rx.tail() else rx,
          rxDiscardCnt' = if (DRAIN_ON_CANCEL and rxDiscardCnt > 0 and rx.length() > 0) (rxDiscardCnt - 1) else rxDiscardCnt,
          receivedByB' = receivedByB },
    all { phase == "B", rx.length() > 0, DRAIN_ON_CANCEL, rxDiscardCnt > 0,
          phase' = "B", tx' = tx, rx' = rx.tail(), rxDiscardCnt' = rxDiscardCnt - 1, receivedByB' = receivedByB },
    all { phase == "B", rx.length() > 0, (not(DRAIN_ON_CANCEL) or rxDiscardCnt == 0),
          phase' = "doneB", tx' = tx, rx' = rx.tail(), rxDiscardCnt' = rxDiscardCnt, receivedByB' = rx.head() },
    all { phase' = phase, tx' = tx, rx' = rx, rxDiscardCnt' = rxDiscardCnt, receivedByB' = receivedByB },
  }

  invariant nextRequestOwnsData = receivedByB != "A"
  invariant noCompletedB = receivedByB == "none"
}

module cancel_flush {
  import cancel_fifo_core(FLUSH_ON_CANCEL = true, DRAIN_ON_CANCEL = false).*
}

module cancel_retain {
  import cancel_fifo_core(FLUSH_ON_CANCEL = false, DRAIN_ON_CANCEL = false).*
}

module cancel_drain {
  import cancel_fifo_core(FLUSH_ON_CANCEL = false, DRAIN_ON_CANCEL = true).*
}
