// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_fifo_base", "main": "vsf_fifo", "expect": "pass", "invariants": ["invSpsc"], "temporal": "propDrain", "source": "test/spec/quint/README.md §FIFO 检查", "smoke": true}, {"id": "vsf_fifo_two_producers", "main": "vsf_fifo_two_producers", "expect": "violation", "invariants": ["invBounds"], "source": "test/spec/quint/README.md §FIFO 反例", "smoke": true}, {"id": "vsf_fifo_skip_head", "main": "vsf_fifo_skip_head", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §FIFO 反例"}, {"id": "vsf_fifo_skip_tail", "main": "vsf_fifo_skip_tail", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §FIFO 反例"}, {"id": "vsf_fifo_skip_count", "main": "vsf_fifo_skip_count", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §FIFO 反例"}, {"id": "vsf_fifo_skip_copy", "main": "vsf_fifo_skip_copy", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §FIFO 反例"}, {"id": "vsf_fifo_sched_irq", "main": "vsf_fifo_sched_irq", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §FIFO 反例"}, {"id": "vsf_fifo_typed_fallback", "main": "vsf_fifo_typed_fallback", "expect": "pass", "invariants": ["invSpsc"], "temporal": "propDrain", "source": "test/spec/quint/README.md §FIFO 检查"}, {"id": "vsf_fifo_typed_publish_before_copy", "main": "vsf_fifo_typed_publish_before_copy", "expect": "violation", "invariants": ["invDelivery"], "source": "test/spec/quint/README.md §FIFO 反例"}, {"id": "vsf_fifo_typed_consume_before_copy", "main": "vsf_fifo_typed_consume_before_copy", "expect": "violation", "invariants": ["invDelivery"], "source": "test/spec/quint/README.md §FIFO 反例"}]}
module vsf_fifo_core {
  const MODE: str

  pure val CAP = 2
  pure val ITEMS = 4
  pure val slots = 0.to(CAP - 1)
  pure val isTypedMode =
    MODE.in(Set("typed_fallback", "typed_publish_before_copy", "typed_consume_before_copy"))

  type Call = { phase: str, item: int, pos: int, countSnapshot: int }
  pure val idle: Call = { phase: "idle", item: 0, pos: -1, countSnapshot: 0 }

  type Fifo = {
    nodes: int -> int,
    head: int,
    tail: int,
    number: int,
    issued: int,
    delivered: int,
    expected: List[int],
    lastReject: str,
    deliveryOk: bool,
    accessOk: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
    calls: int -> Call,
  }

  var fifo: Fifo
  var highPush: bool
  val vars = (fifo, highPush)

  action init = {
    nondet high = oneOf(Bool)
    all {
      highPush' = high,
      fifo' = {
        nodes: slots.mapBy(_ => 0),
        head: 0,
        tail: 0,
        number: 0,
        issued: 0,
        delivered: 0,
        expected: [],
        lastReject: "none",
        deliveryOk: true,
        accessOk: true,
        negRejectSeen: false,
        negDomainOk: true,
        calls: Set(0, 1).mapBy(_ => idle),
      },
    }
  }

  action updateFifo(s: Fifo): bool = all {
    fifo' = s,
    highPush' = highPush,
  }

  action enter(i: int, push: bool): bool =
    if (push) {
      all {
        fifo.issued < ITEMS,
        if (fifo.number < CAP) {
          val ticket = fifo.issued + 1
          val pos = if (isTypedMode) fifo.head else -1
          val nextPhase = if (MODE == "typed_publish_before_copy") "advance" else "copy"
          updateFifo({ ...fifo, issued: ticket, lastReject: "none",
            calls: fifo.calls.set(i, { ...idle, phase: nextPhase, item: ticket, pos: pos }) })
        } else updateFifo({ ...fifo, lastReject: "full" }),
      }
    } else if (fifo.number > 0) {
      val pos = if (isTypedMode) fifo.tail else -1
      val nextPhase = if (MODE == "typed_consume_before_copy") "advance" else "copy"
      updateFifo({ ...fifo, lastReject: "none",
        calls: fifo.calls.set(i, { ...idle, phase: nextPhase, pos: pos }) })
    } else updateFifo({ ...fifo, lastReject: "empty" })

  action copy(i: int, push: bool, call: Call): bool = {
    val pos = if (isTypedMode) call.pos else (if (push) fifo.head else fifo.tail)
    val inBounds = slots.contains(pos)
    val copied = if (push or not(inBounds)) call.item else fifo.nodes.get(pos)
    val nodes =
      if (push and inBounds and MODE != "skip_copy") fifo.nodes.set(pos, copied)
      else fifo.nodes
    val nextPhase = if (isTypedMode) "typed_post_copy" else "advance"
    updateFifo({ ...fifo, nodes: nodes, accessOk: fifo.accessOk and inBounds,
      calls: fifo.calls.set(i, { ...call, phase: nextPhase, item: copied, pos: pos }) })
  }

  action advanceIndex(i: int, push: bool, call: Call): bool = {
    val newHead = if (push and MODE != "skip_head") (fifo.head + 1) % CAP else fifo.head
    val newTail = if (not(push) and MODE != "skip_tail") (fifo.tail + 1) % CAP else fifo.tail
    updateFifo({ ...fifo, head: newHead, tail: newTail, calls: fifo.calls.set(i, { ...call, phase: "commit" }) })
  }

  action commit(i: int, push: bool, call: Call): bool = {
    val count = if (call.phase == "count_loaded") call.countSnapshot else fifo.number
    if (push) {
      val increment = if (MODE == "skip_count") 0 else 1
      val nextCall =
        if (MODE == "typed_publish_before_copy") { ...call, phase: "late_copy" }
        else idle
      updateFifo({ ...fifo, number: count + increment, expected: fifo.expected.append(call.item),
        calls: fifo.calls.set(i, nextCall) })
    } else if (MODE == "typed_consume_before_copy") {
      val expHead = if (fifo.expected.length() > 0) fifo.expected[0] else 0
      val rest = range(1, CAP).foldl([], (acc, k) =>
        if (k < fifo.expected.length()) acc.append(fifo.expected[k]) else acc
      )
      updateFifo({ ...fifo, number: count - 1, delivered: fifo.delivered + 1, expected: rest,
        deliveryOk: fifo.deliveryOk and fifo.expected.length() > 0 and expHead == fifo.delivered + 1,
        calls: fifo.calls.set(i, { ...call, phase: "late_copy", item: expHead }) })
    } else {
      val matches = if (fifo.expected.length() > 0) fifo.expected[0] == call.item else false
      val rest = range(1, CAP).foldl([], (acc, k) =>
        if (k < fifo.expected.length()) acc.append(fifo.expected[k]) else acc
      )
      updateFifo({ ...fifo, number: count - 1, delivered: fifo.delivered + 1, expected: rest,
        deliveryOk: fifo.deliveryOk and matches and call.item == fifo.delivered + 1,
        calls: fifo.calls.set(i, idle) })
    }
  }

  action lateCopy(i: int, push: bool, call: Call): bool = {
    val inBounds = slots.contains(call.pos)
    if (push) {
      val nodes = if (inBounds) fifo.nodes.set(call.pos, call.item) else fifo.nodes
      updateFifo({ ...fifo, nodes: nodes, accessOk: fifo.accessOk and inBounds,
        calls: fifo.calls.set(i, idle) })
    } else {
      val copied = if (inBounds) fifo.nodes.get(call.pos) else 0
      updateFifo({ ...fifo, accessOk: fifo.accessOk and inBounds,
        deliveryOk: fifo.deliveryOk and inBounds and copied == call.item,
        calls: fifo.calls.set(i, idle) })
    }
  }

  action advance(i: int): bool = {
    val push = MODE == "two_producers" or (i == 1) == highPush
    val call = fifo.calls.get(i)
    all {
      i == 1 or fifo.calls.get(1).phase == "idle",
      if (call.phase == "idle") enter(i, push)
      else if (call.phase == "copy") copy(i, push, call)
      else if (call.phase == "typed_post_copy" or call.phase == "advance") advanceIndex(i, push, call)
      else if (call.phase == "late_copy") lateCopy(i, push, call)
      else if (MODE == "sched_irq" and i == 0 and call.phase == "commit")
        updateFifo({ ...fifo, calls: fifo.calls.set(i,
          { ...call, phase: "count_loaded", countSnapshot: fifo.number }) })
      else commit(i, push, call),
    }
  }

  action negPushFull: bool = all {
    fifo.number == CAP,
    updateFifo({ ...fifo, lastReject: "full", negRejectSeen: true,
      negDomainOk: fifo.negDomainOk and (fifo.number == CAP) }),
  }

  action negPopEmpty: bool = all {
    fifo.number == 0,
    updateFifo({ ...fifo, lastReject: "empty", negRejectSeen: true,
      negDomainOk: fifo.negDomainOk and (fifo.number == 0) }),
  }

  action negZeroLengthRw: bool = {
    val rwLen = 0
    all {
      rwLen == 0,
      updateFifo({ ...fifo, negRejectSeen: true,
        negDomainOk: fifo.negDomainOk and (rwLen == 0) }),
    }
  }

  action step = any {
    advance(0),
    advance(1),
    negPushFull,
    negPopEmpty,
    negZeroLengthRw,
  }

  val invBounds = all {
    fifo.accessOk,
    slots.contains(fifo.head),
    slots.contains(fifo.tail),
    fifo.number >= 0,
    fifo.number <= CAP,
    fifo.negDomainOk,
  }

  val invDelivery = fifo.deliveryOk

  val invRefinement = {
    val producer = fifo.calls.get(if (highPush) 1 else 0)
    val consumer = fifo.calls.get(if (highPush) 0 else 1)
    val published = fifo.delivered + fifo.number
    val pOffset = if (producer.phase.in(Set("commit", "count_loaded"))) 1 else 0
    val cOffset = if (consumer.phase.in(Set("commit", "count_loaded"))) 1 else 0
    all {
      fifo.expected.length() == fifo.number,
      fifo.issued == published + (if (producer.phase == "idle") 0 else 1),
      fifo.head == (published + pOffset) % CAP,
      fifo.tail == (fifo.delivered + cOffset) % CAP,
      slots.forall(k => if (k < fifo.number) {
        val ticket = fifo.expected[k]
        ticket == fifo.delivered + k + 1 and
          fifo.nodes.get((fifo.delivered + k) % CAP) == ticket
      } else true),
      consumer.phase.in(Set("typed_post_copy", "advance", "commit", "count_loaded"))
        implies (consumer.item == fifo.delivered + 1),
    }
  }

  invariant invSpsc = invBounds and invDelivery and invRefinement

  val witnessFull = fifo.lastReject == "full"
  val witnessEmpty = fifo.lastReject == "empty"
  val witnessWrap = fifo.issued == ITEMS and fifo.delivered == ITEMS
  val witnessPreemption =
    fifo.calls.get(0).phase == "commit" and fifo.calls.get(1).phase == "advance"
  val witnessTypedPreemptBeforeCopy =
    fifo.calls.get(0).phase == "copy" and fifo.calls.get(1).phase != "idle"
  val witnessTypedPreemptAfterCopy =
    fifo.calls.get(0).phase == "typed_post_copy" and fifo.calls.get(1).phase != "idle"
  val witnessTypedPreemptBeforeCommit =
    fifo.calls.get(0).phase == "commit" and fifo.calls.get(1).phase == "typed_post_copy"

  temporal propDrain =
    (advance(0).strongFair(vars) and advance(1).strongFair(vars)) implies
      always((fifo.issued == ITEMS and fifo.calls.get(if (highPush) 1 else 0).phase == "idle")
        implies eventually(fifo.delivered == ITEMS))
}

module vsf_fifo {
  import vsf_fifo_core(MODE = "spsc").*
}

module vsf_fifo_two_producers {
  import vsf_fifo_core(MODE = "two_producers").*
}

module vsf_fifo_skip_head {
  import vsf_fifo_core(MODE = "skip_head").*
}

module vsf_fifo_skip_tail {
  import vsf_fifo_core(MODE = "skip_tail").*
}

module vsf_fifo_skip_count {
  import vsf_fifo_core(MODE = "skip_count").*
}

module vsf_fifo_skip_copy {
  import vsf_fifo_core(MODE = "skip_copy").*
}

module vsf_fifo_sched_irq {
  import vsf_fifo_core(MODE = "sched_irq").*
}

module vsf_fifo_typed_fallback {
  import vsf_fifo_core(MODE = "typed_fallback").*
}

module vsf_fifo_typed_publish_before_copy {
  import vsf_fifo_core(MODE = "typed_publish_before_copy").*
}

module vsf_fifo_typed_consume_before_copy {
  import vsf_fifo_core(MODE = "typed_consume_before_copy").*
}
