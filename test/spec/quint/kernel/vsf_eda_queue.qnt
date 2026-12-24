// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_eda_queue_live", "main": "vsf_eda_queue", "expect": "pass", "invariants": ["invAll"], "temporal": "propTerminates", "source": "test/spec/quint/README.md §vsf_eda_queue", "smoke": true}, {"id": "vsf_eda_queue_ind_closure", "main": "vsf_eda_queue", "expect": "pass", "init": "initDomain", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_queue"}, {"id": "vsf_eda_queue_m_overwrite", "main": "vsf_eda_queue_m_overwrite", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_queue", "smoke": true}, {"id": "vsf_eda_queue_m_early_isr", "main": "vsf_eda_queue_m_early_isr", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_queue"}, {"id": "vsf_eda_queue_m_lost_rx", "main": "vsf_eda_queue_m_lost_rx", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_queue"}, {"id": "vsf_eda_queue_m_isr_notify_fail", "main": "vsf_eda_queue_m_isr_notify_fail", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_queue"}]}
module eda_queue_model {
  const FAULT: int
  type Ring = { slots: List[int], head: int, used: int, readable: int }
  type Queue = { items: List[int], deferred: int }
  type Wait = { phase: int, ticks: int }
  type State = { cap: int, ring: Ring, fifo: Queue, tx: Wait, rx: Wait, out: int, expected: int, negRejectSeen: bool, negDomainOk: bool }
  var s: State

  pure val idle = { phase: 0, ticks: 0 }
  pure val waiting = { phase: 1, ticks: 2 }
  pure val got = { phase: 3, ticks: 0 }
  pure val expired = { phase: 4, ticks: 0 }
  pure val cancelled = { phase: 5, ticks: 0 }
  pure val stranded = { phase: 6, ticks: 0 }
  pure val emptyRing = { slots: [0, 0], head: 0, used: 0, readable: 0 }
  pure val emptyFifo = { items: [], deferred: 0 }
  pure def pending(w: Wait): bool = w.phase == 1 or w.phase == 2
  pure def wake(w: Wait): Wait = { ...w, phase: 2 }
  pure def rewait(w: Wait): Wait = { ...w, phase: 1 }
  pure def elapse(w: Wait): Wait =
    if (not(pending(w))) w else if (w.ticks == 1) expired else { ...w, ticks: w.ticks - 1 }

  pure def fifoSend(q: Queue, v: int, isr: bool): Queue =
    { items: q.items.append(v), deferred: q.deferred + (if (isr) 1 else 0) }
  pure def fifoRecv(q: Queue): Queue = { ...q, items: q.items.slice(1, q.items.length()) }
  pure def ringSend(r: Ring, cap: int, v: int, isr: bool, fault: int): Ring = {
    val tl = (r.head + r.used) % cap
    val slot = if (fault == 1) r.head else tl
    { ...r, slots: r.slots.replaceAt(slot, v), used: r.used + 1,
      readable: r.readable + (if (isr and fault != 2) 0 else 1) }
  }
  pure def ringRecv(r: Ring, cap: int): Ring =
    { slots: r.slots.replaceAt(r.head, 0), head: (r.head + 1) % cap,
      used: r.used - 1, readable: r.readable - 1 }

  action init = {
    nondet cap = oneOf(Set(1, 2))
    s' = { cap: cap, ring: emptyRing, fifo: emptyFifo, tx: idle, rx: idle, out: 0, expected: 0,
      negRejectSeen: false, negDomainOk: true }
  }

  action send(v: int, isr: bool, tx: Wait): bool = all {
    s.ring.used < s.cap,
    s' = { ...s, ring: ringSend(s.ring, s.cap, v, isr, FAULT),
      fifo: fifoSend(s.fifo, v, isr), tx: tx },
  }
  action recv(rx: Wait): bool = all {
    s.ring.readable > 0,
    s' = { ...s, ring: ringRecv(s.ring, s.cap), fifo: fifoRecv(s.fifo), rx: rx,
      out: s.ring.slots[s.ring.head], expected: s.fifo.items[0] },
  }
  action publish = all {
    s.fifo.deferred > 0,
    s' = { ...s, ring: { ...s.ring, readable: s.ring.readable + 1 },
      fifo: { ...s.fifo, deferred: s.fifo.deferred - 1 } },
  }
  action submitTx = all {
    s.tx == idle,
    if (s.ring.used < s.cap) send(2, false, got) else s' = { ...s, tx: waiting },
  }
  action submitRx = all {
    s.rx == idle,
    if (s.ring.readable > 0) recv(got) else s' = { ...s, rx: waiting },
  }
  action notifyTx = all {
    s.tx.phase == 1, s.ring.used < s.cap,
    s' = { ...s, tx: wake(s.tx) },
  }
  action notifyRx = all {
    s.rx.phase == 1, s.ring.readable > 0,
    s' = { ...s, rx: wake(s.rx) },
  }
  action retryTx = all {
    s.tx.phase == 2,
    if (s.ring.used < s.cap) send(2, false, got) else s' = { ...s, tx: rewait(s.tx) },
  }
  action retryRx = all {
    s.rx.phase == 2,
    if (s.ring.readable > 0) recv(got)
    else s' = { ...s, rx: if (FAULT == 3) stranded else rewait(s.rx) },
  }
  action tick = all {
    pending(s.tx) or pending(s.rx),
    s' = { ...s, tx: elapse(s.tx), rx: elapse(s.rx) },
  }
  action cancel = all {
    pending(s.tx) or pending(s.rx),
    s' = { ...s, tx: if (pending(s.tx)) cancelled else s.tx,
      rx: if (pending(s.rx)) cancelled else s.rx },
  }
  action sendIsrNotifyFail(v: int): bool = all {
    s.ring.used < s.cap,
    s' = if (FAULT == 4) { ...s, ring: ringSend(s.ring, s.cap, v, true, 0) } else s,
  }
  action recvIsrNotifyFail: bool = all {
    s.ring.readable > 0,
    s' = s,
  }
  action negEnqueueFull: bool = all {
    s.ring.used == s.cap,
    s' = { ...s, negRejectSeen: true, negDomainOk: s.negDomainOk and (s.ring.used == s.cap) },
  }
  action negDequeueEmpty: bool = all {
    s.ring.readable == 0,
    s' = { ...s, negRejectSeen: true, negDomainOk: s.negDomainOk and (s.ring.readable == 0) },
  }
  action negEnqueueNull: bool = {
    val nullItem = 0
    val isNull = not(Set(1, 2).contains(nullItem))
    all {
      isNull,
      s' = { ...s, negRejectSeen: true, negDomainOk: s.negDomainOk and isNull },
    }
  }
  action step = any {
    send(1, false, s.tx), send(2, false, s.tx), send(1, true, s.tx), send(2, true, s.tx),
    sendIsrNotifyFail(1), sendIsrNotifyFail(2), recvIsrNotifyFail,
    recv(s.rx), publish, submitTx, submitRx, notifyTx, notifyRx, retryTx, retryRx, tick, cancel,
    negEnqueueFull, negDequeueEmpty, negEnqueueNull,
    s' = s,
  }

  pure def waitDomain(w: Wait): bool =
    if (pending(w)) Set(1, 2).contains(w.ticks)
    else Set(0, 3, 4, 5, 6).contains(w.phase) and w.ticks == 0
  val invDomain = and {
    Set(1, 2).contains(s.cap), s.ring.head >= 0, s.ring.head < s.cap,
    0 <= s.ring.readable, s.ring.readable <= s.ring.used, s.ring.used <= s.cap,
    s.ring.slots.length() == 2, Set(0, 1).forall(i => Set(0, 1, 2).contains(s.ring.slots[i])),
    0 <= s.fifo.deferred, s.fifo.deferred <= s.fifo.items.length(), s.fifo.items.length() <= s.cap,
    Set(0, 1).forall(i => if (i < s.fifo.items.length()) Set(1, 2).contains(s.fifo.items[i]) else true),
    waitDomain(s.tx), waitDomain(s.rx), Set(0, 1, 2).contains(s.out), Set(0, 1, 2).contains(s.expected),
    s.negDomainOk,
  }
  val invOrder = and {
    s.ring.used == s.fifo.items.length(),
    Set(0, 1).forall(i =>
      if (i < s.ring.used) s.ring.slots[(s.ring.head + i) % s.cap] == s.fifo.items[i]
      else if (i < s.cap) s.ring.slots[(s.ring.head + i) % s.cap] == 0 else s.ring.slots[i] == 0),
    s.out == s.expected,
  }
  val invVisibility = s.ring.readable == s.ring.used - s.fifo.deferred
  val invNoStranded = s.tx != stranded and s.rx != stranded
  val invAll = invDomain and invOrder and invVisibility and invNoStranded

  pure val waitValues = Set(idle, got, expired, cancelled,
    { phase: 1, ticks: 1 }, { phase: 1, ticks: 2 }, { phase: 2, ticks: 1 }, { phase: 2, ticks: 2 })
  action initDomain = {
    nondet cap = oneOf(Set(1, 2))
    nondet items = oneOf(Set([], [1], [2], [1, 1], [1, 2], [2, 1], [2, 2]))
    nondet deferred = oneOf(0.to(items.length()))
    nondet hd = oneOf(0.to(cap - 1))
    nondet tx = oneOf(waitValues)
    nondet rx = oneOf(waitValues)
    nondet out = oneOf(Set(0, 1, 2))
    val first = if (items.length() > 0) items[0] else 0
    val second = if (items.length() > 1) items[1] else 0
    all {
      items.length() <= cap,
      s' = { cap: cap, ring: { slots: if (hd == 0) [first, second] else [second, first],
              head: hd, used: items.length(), readable: items.length() - deferred },
        fifo: { items: items, deferred: deferred }, tx: tx, rx: rx, out: out, expected: out,
        negRejectSeen: false, negDomainOk: true },
    }
  }

  temporal propTerminates = tick.weakFair(s) implies and {
    always(pending(s.tx) implies eventually(Set(3, 4, 5).contains(s.tx.phase))),
    always(pending(s.rx) implies eventually(Set(3, 4, 5).contains(s.rx.phase))),
  }
}

module vsf_eda_queue {
  import eda_queue_model(FAULT = 0).*
}

module vsf_eda_queue_m_overwrite {
  import eda_queue_model(FAULT = 1).*
}

module vsf_eda_queue_m_early_isr {
  import eda_queue_model(FAULT = 2).*
}

module vsf_eda_queue_m_lost_rx {
  import eda_queue_model(FAULT = 3).*
}

module vsf_eda_queue_m_isr_notify_fail {
  import eda_queue_model(FAULT = 4).*
}
