module cancel_fifo_core {
  const FLUSH_ON_CANCEL: bool
  var phase: str
  var tx: List[str]
  var rx: List[str]
  var receivedByB: str

  action init = all {
    phase' = "start", tx' = [], rx' = [], receivedByB' = "none",
  }

  action step = any {
    all { phase == "start", phase' = "A", tx' = tx.append("A"), rx' = rx, receivedByB' = receivedByB },
    all { tx.length() > 0, phase' = phase, tx' = tx.tail(), rx' = rx.append(tx.head()), receivedByB' = receivedByB },
    all { phase == "A", rx.length() > 0, phase' = "doneA", tx' = tx, rx' = rx.tail(), receivedByB' = receivedByB },
    all { phase == "A", phase' = "cancelled", tx' = if (FLUSH_ON_CANCEL) [] else tx,
          rx' = if (FLUSH_ON_CANCEL) [] else rx, receivedByB' = receivedByB },
    all { phase.in(Set("doneA", "cancelled")), phase' = "B", tx' = tx.append("B"), rx' = rx, receivedByB' = receivedByB },
    all { phase == "B", rx.length() > 0, phase' = "doneB", tx' = tx, rx' = rx.tail(), receivedByB' = rx.head() },
    all { phase' = phase, tx' = tx, rx' = rx, receivedByB' = receivedByB },
  }

  invariant nextRequestOwnsData = receivedByB != "A"
  invariant noCompletedB = receivedByB == "none"
}

module cancel_flush {
  import cancel_fifo_core(FLUSH_ON_CANCEL = true).*
}

module cancel_retain {
  import cancel_fifo_core(FLUSH_ON_CANCEL = false).*
}
