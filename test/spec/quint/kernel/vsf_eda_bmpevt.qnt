// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_eda_bmpevt_clean", "main": "vsf_eda_bmpevt_clean", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_adapter", "main": "vsf_eda_bmpevt_adapter", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_live", "main": "vsf_eda_bmpevt_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propAllResolved", "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m1_cancel_and", "main": "vsf_eda_bmpevt_m1_cancel_and", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m2_next_after_remove", "main": "vsf_eda_bmpevt_m2_next_after_remove", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m3_timeout0_cancel", "main": "vsf_eda_bmpevt_m3_timeout0_cancel", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m4_late_poll_freeze", "main": "vsf_eda_bmpevt_m4_late_poll_freeze", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m5_autoreset_race", "main": "vsf_eda_bmpevt_m5_autoreset_race", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_live_per_req", "main": "vsf_eda_bmpevt_live", "expect": "pass", "invariants": ["invAll"], "temporal": "propPerRequestTerminates", "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m6_hang_single_req", "main": "vsf_eda_bmpevt_m6_hang_single_req", "expect": "violation", "invariants": ["invAll"], "temporal": "propPerRequestTerminates", "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_m7_adapter_count_trunc", "main": "vsf_eda_bmpevt_m7_adapter_count_trunc", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_w_and_match", "main": "vsf_eda_bmpevt_clean", "expect": "violation", "invariants": ["not(witnessAndMatch)"], "source": "VSF spec vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_w_timeout_race", "main": "vsf_eda_bmpevt_clean", "expect": "violation", "invariants": ["not(witnessTimeoutRace)"], "source": "VSF spec vsf_eda_bmpevt"}, {"id": "vsf_eda_bmpevt_w_adapter_isr", "main": "vsf_eda_bmpevt_adapter", "expect": "violation", "invariants": ["not(witnessAdapterIsr)"], "source": "VSF spec vsf_eda_bmpevt"}]}
module vsf_eda_bmpevt_abs {
  pure def bitMatches(bits: Set[int], mask: Set[int], op: str): bool =
    if (op == "AND") mask.size() > 0 and mask.subseteq(bits)
    else bits.intersect(mask).size() > 0

  pure def bitPostGet(bits: Set[int], mask: Set[int], autoReset: Set[int]): Set[int] =
    bits.exclude(bits.intersect(mask).intersect(autoReset))

  pure def absStepAllows(
    preBits: Set[int],
    postBits: Set[int],
    preCancelled: Set[int],
    postCancelled: Set[int],
    autoReset: Set[int],
    evKind: str,
    pMask: Set[int],
    pOp: str,
    outcome: str
  ): bool =
    if (evKind == "set")
      postBits == preBits.union(pMask) and postCancelled == preCancelled
    else if (evKind == "reset")
      postBits == preBits.exclude(pMask) and postCancelled == preCancelled
    else if (evKind == "cancel")
      postCancelled == preCancelled.union(pMask) and postBits == preBits
    else if (evKind == "pend_imm")
      if (pMask.intersect(preCancelled).size() > 0)
        outcome == "FAIL" and postBits == preBits and postCancelled == preCancelled
      else if (bitMatches(preBits, pMask, pOp))
        outcome == "GET" and postBits == bitPostGet(preBits, pMask, autoReset) and postCancelled == preCancelled
      else
        outcome == "NOT_READY" and postBits == preBits and postCancelled == preCancelled
    else if (evKind == "pend_block")
      if (pMask.intersect(preCancelled).size() > 0)
        outcome == "FAIL" and postBits == preBits and postCancelled == preCancelled
      else
        outcome == "PENDING" and postBits == preBits and postCancelled == preCancelled
    else if (evKind == "poll_get")
      bitMatches(preBits, pMask, pOp)
        and postBits == bitPostGet(preBits, pMask, autoReset)
        and postCancelled == preCancelled
        and outcome == "GET"
    else if (evKind == "poll_pending")
      not(bitMatches(preBits, pMask, pOp))
        and postBits == preBits
        and postCancelled == preCancelled
        and outcome == "PENDING"
    else if (evKind == "cancel_hit")
      pMask.intersect(preCancelled).size() > 0
        and postBits == preBits
        and postCancelled == preCancelled
        and outcome == "CANCEL"
    else if (evKind == "cancel_miss")
      pMask.intersect(preCancelled).size() == 0
        and postBits == preBits
        and postCancelled == preCancelled
        and outcome == "PENDING"
    else if (evKind == "timeout")
      postBits == preBits and postCancelled == preCancelled and outcome == "TIMEOUT"
    else
      postBits == preBits and postCancelled == preCancelled
}

module vsf_eda_bmpevt_core {
  import vsf_eda_bmpevt_abs.*

  const MUT: str
  const HAS_ADAPTER: bool
  const ADAPTER_COUNT: int
  const MAXOPS: int

  pure val EDAS = 0.to(1)
  pure val BITS = Set(0, 1)
  pure val AUTO_RESET = Set(0)
  pure val MASKS = Set(Set(0), Set(1), Set(0, 1))
  pure val OPS = Set("OR", "AND")
  pure val ADAPTER_MASK = Set(0)

  type Eda = {
    phase: str,
    mask: Set[int],
    op: str,
    evtList: List[str],
    limitted: bool,
    armed: bool,
    wakeCount: int,
    reason: str,
    reasonOk: bool,
  }

  type St = {
    edas: int -> Eda,
    value: Set[int],
    cancelled: Set[int],
    pendingList: List[int],
    isPolling: bool,
    isToRepoll: bool,
    pollCursor: int,
    adapterState: str,
    adapterCount: int,
    ops: int,
    lastOpOk: bool,
    lostWake: bool,
    stalePollFrozen: bool,
    seenAndMatch: bool,
    seenOrAutoReset: bool,
    seenMultiFifo: bool,
    seenRepoll: bool,
    seenPartialCancel: bool,
    seenTimeoutRace: bool,
    seenAdapterIsr: bool,
    seenTimeout0Get: bool,
    seenTimeout0Cancel: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
  }

  var st: St

  pure val idleEda: Eda = {
    phase: "run",
    mask: Set(),
    op: "OR",
    evtList: [],
    limitted: false,
    armed: false,
    wakeCount: 0,
    reason: "none",
    reasonOk: true,
  }

  pure def hasElem(l: List[int], x: int): bool =
    l.foldl(false, (acc, e) => acc or e == x)

  pure def hasStr(l: List[str], x: str): bool =
    l.foldl(false, (acc, e) => acc or e == x)

  pure def indexOf(l: List[int], x: int): int =
    range(0, l.length()).foldl(-1, (acc, k) =>
      if (acc == -1 and l[k] == x) k else acc
    )

  pure def dropHeadS(l: List[str]): List[str] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def removeOne(l: List[int], x: int): List[int] =
    range(0, l.length()).foldl([], (acc, k) =>
      if (l[k] == x and range(0, k).foldl(true, (seen, j) => seen and l[j] != x)) acc
      else acc.append(l[k])
    )

  pure def canPost(ed: Eda): bool =
    not(ed.limitted and ed.evtList.length() > 0)

  pure def postEvtScanOnce(s: St, startIdx: int, evt: str): { st: St, done: bool, restart: bool } = {
    val isPoll = evt == "POLL"
    val len = s.pendingList.length()
    if (isPoll and s.isToRepoll) {
      { st: { ...s, isToRepoll: false }, done: false, restart: true }
    } else if (startIdx >= len) {
      if (isPoll) {
        if (s.isToRepoll)
          { st: { ...s, isToRepoll: false }, done: false, restart: true }
        else
          { st: { ...s, isPolling: false, pollCursor: -1 }, done: true, restart: false }
      } else {
        { st: s, done: true, restart: false }
      }
    } else {
      val r = range(startIdx, len).foldl({ st: s, posted: false }, (acc, idx) => {
        if (acc.posted) acc
        else {
          val e = acc.st.pendingList[idx]
          val ed = acc.st.edas.get(e)
          if (canPost(ed)) {
            val ed1 = { ...ed, evtList: ed.evtList.append(evt) }
            val s1 = { ...acc.st,
              edas: acc.st.edas.set(e, ed1),
              pollCursor: if (isPoll) e else acc.st.pollCursor,
            }
            { st: s1, posted: true }
          } else {
            acc
          }
        }
      })
      if (r.posted) {
        { st: r.st, done: true, restart: false }
      } else if (isPoll) {
        if (r.st.isToRepoll)
          { st: { ...r.st, isToRepoll: false }, done: false, restart: true }
        else
          { st: { ...r.st, isPolling: false, pollCursor: -1 }, done: true, restart: false }
      } else {
        { st: r.st, done: true, restart: false }
      }
    }
  }

  pure def postEvtFrom(s: St, startIdx: int, evt: str): St = {
    val r1 = postEvtScanOnce(s, startIdx, evt)
    if (r1.done) r1.st
    else {
      val r2 = postEvtScanOnce(r1.st, 0, evt)
      r2.st
    }
  }

  pure def pollStart(s: St): St =
    if (s.isPolling) {
      { ...s, isToRepoll: true, seenRepoll: true }
    } else {
      postEvtFrom({ ...s, isPolling: true }, 0, "POLL")
    }

  pure def applySet(s: St, mask: Set[int]): St = {
    val newVal = s.value.union(mask)
    val ok = absStepAllows(s.value, newVal, s.cancelled, s.cancelled, AUTO_RESET, "set", mask, "OR", "none")
    pollStart({ ...s, value: newVal, lastOpOk: s.lastOpOk and ok })
  }

  pure def applyReset(s: St, mask: Set[int]): St = {
    val cleared = mask.intersect(s.value)
    val newVal = s.value.exclude(cleared)
    val ok = absStepAllows(s.value, newVal, s.cancelled, s.cancelled, AUTO_RESET, "reset", mask, "OR", "none")
    val nextAdapter =
      if (HAS_ADAPTER and s.adapterCount > 0 and cleared.intersect(ADAPTER_MASK).size() > 0 and s.adapterState == "fired")
        "idle"
      else s.adapterState
    { ...s, value: newVal, adapterState: nextAdapter, lastOpOk: s.lastOpOk and ok }
  }

  action init = all {
    st' = {
      edas: EDAS.mapBy(_ => idleEda),
      value: Set(),
      cancelled: Set(),
      pendingList: [],
      isPolling: false,
      isToRepoll: false,
      pollCursor: -1,
      adapterState: "idle",
      adapterCount: if (MUT == "m7_adapter_count_trunc") ADAPTER_COUNT % 32 else ADAPTER_COUNT,
      ops: 0,
      lastOpOk: true,
      lostWake: false,
      stalePollFrozen: false,
      seenAndMatch: false,
      seenOrAutoReset: false,
      seenMultiFifo: false,
      seenRepoll: false,
      seenPartialCancel: false,
      seenTimeoutRace: false,
      seenAdapterIsr: false,
      seenTimeout0Get: false,
      seenTimeout0Cancel: false,
      negRejectSeen: false,
      negDomainOk: true,
    },
  }

  action actSet = {
    nondet mask = oneOf(MASKS)
    all {
      MUT != "m6_hang_single_req",
      st.ops < MAXOPS,
      st' = { ...applySet(st, mask), ops: st.ops + 1 },
    }
  }

  action actReset = {
    nondet mask = oneOf(MASKS)
    all {
      MUT != "m6_hang_single_req",
      st.ops < MAXOPS,
      mask.intersect(st.value).size() > 0,
      st' = { ...applyReset(st, mask), ops: st.ops + 1 },
    }
  }

  action actCancel = {
    nondet mask = oneOf(MASKS)
    val newCanc = st.cancelled.union(mask)
    val ok = absStepAllows(st.value, st.value, st.cancelled, newCanc, AUTO_RESET, "cancel", mask, "OR", "none")
    val s1 = { ...st, cancelled: newCanc, ops: st.ops + 1, lastOpOk: st.lastOpOk and ok }
    all {
      MUT != "m6_hang_single_req",
      st.ops < MAXOPS,
      not(mask.subseteq(st.cancelled)),
      st' = postEvtFrom(s1, 0, "CANCEL"),
    }
  }

  action actPend(e: int): bool = {
    nondet mask = oneOf(MASKS)
    nondet op = oneOf(OPS)
    nondet timeout = oneOf(Set(0, 1, -1))
    val ed = st.edas.get(e)
    all {
      st.ops < MAXOPS,
      (MUT == "m6_hang_single_req") implies (e == 0 and st.ops == 0 and timeout == 1),
      ed.phase == "run",
      ed.evtList.length() == 0,
      not(hasElem(st.pendingList, e)),
      if (timeout == 0) {
        val isCancelled = mask.intersect(st.cancelled).size() > 0
        if (isCancelled and MUT != "m3_timeout0_ignore_cancel") {
          val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "pend_imm", mask, op, "FAIL")
          st' = { ...st, ops: st.ops + 1, lastOpOk: st.lastOpOk and ok,
            seenTimeout0Cancel: true,
            edas: st.edas.set(e, { ...ed, reason: "FAIL", reasonOk: true }) }
        } else if (bitMatches(st.value, mask, op)) {
          val newVal = bitPostGet(st.value, mask, AUTO_RESET)
          val ok = absStepAllows(st.value, newVal, st.cancelled, st.cancelled, AUTO_RESET, "pend_imm", mask, op, "GET")
          val cleared = st.value.intersect(mask).intersect(AUTO_RESET)
          val nextAdapter =
            if (HAS_ADAPTER and st.adapterCount > 0 and cleared.intersect(ADAPTER_MASK).size() > 0 and st.adapterState == "fired")
              "idle"
            else st.adapterState
          st' = { ...st, value: newVal, adapterState: nextAdapter, ops: st.ops + 1,
            lastOpOk: st.lastOpOk and ok,
            seenTimeout0Get: true,
            seenAndMatch: st.seenAndMatch or (op == "AND" and mask == Set(0, 1)),
            seenOrAutoReset: st.seenOrAutoReset or (op == "OR" and cleared.size() > 0),
            edas: st.edas.set(e, { ...ed, reason: "GET", reasonOk: ok }) }
        } else {
          val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "pend_imm", mask, op, "NOT_READY")
          st' = { ...st, ops: st.ops + 1, lastOpOk: st.lastOpOk and ok,
            edas: st.edas.set(e, { ...ed, reason: "PENDING", reasonOk: ok }) }
        }
      } else {
        val isCancelled = mask.intersect(st.cancelled).size() > 0
        if (isCancelled) {
          val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "pend_block", mask, op, "FAIL")
          st' = { ...st, ops: st.ops + 1, lastOpOk: st.lastOpOk and ok,
            edas: st.edas.set(e, { ...ed, reason: "FAIL", reasonOk: ok }) }
        } else {
          val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "pend_block", mask, op, "PENDING")
          val s1 = { ...st,
            ops: st.ops + 1,
            lastOpOk: st.lastOpOk and ok,
            pendingList: st.pendingList.append(e),
            edas: st.edas.set(e, {
              phase: "pend",
              mask: mask,
              op: op,
              evtList: [],
              limitted: timeout > 0,
              armed: if (MUT == "m6_hang_single_req") false else timeout > 0,
              wakeCount: 0,
              reason: "none",
              reasonOk: true,
            }),
          }
          st' = pollStart(s1)
        }
      }
    }
  }

  action actTimerFire(e: int): bool = {
    val ed = st.edas.get(e)
    all {
      ed.armed,
      if (canPost(ed)) {
        st' = { ...st,
          seenTimeoutRace: st.seenTimeoutRace or st.isPolling,
          edas: st.edas.set(e, { ...ed, armed: false, evtList: ed.evtList.append("TIMER") }),
        }
      } else {
        st' = { ...st, seenTimeoutRace: true }
      }
    }
  }

  action actAdapterIsr = all {
    MUT != "m6_hang_single_req",
    HAS_ADAPTER,
    st.ops < MAXOPS,
    st.adapterState == "idle",
    st' = { ...st, adapterState: "isr_pending", ops: st.ops + 1 },
  }

  action actAdapterRun = all {
    HAS_ADAPTER,
    st.adapterState == "isr_pending",
    st' = applySet({ ...st, adapterState: "fired", seenAdapterIsr: true }, ADAPTER_MASK),
  }

  action actDeliver(e: int): bool = {
    val ed = st.edas.get(e)
    val ev = ed.evtList[0]
    val rest = dropHeadS(ed.evtList)
    val idx = indexOf(st.pendingList, e)
    val hadNext = idx >= 0 and idx + 1 < st.pendingList.length()
    all {
      ed.evtList.length() > 0,
      if (ev == "TIMER") {
        val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "timeout", ed.mask, ed.op, "TIMEOUT")
        val wasPending = ed.phase == "pend"
        val newList = removeOne(st.pendingList, e)
        st' = { ...st,
          pendingList: newList,
          lastOpOk: st.lastOpOk and ok,
          edas: st.edas.set(e, { ...ed,
            evtList: rest,
            phase: "run",
            limitted: false,
            armed: false,
            wakeCount: if (wasPending) ed.wakeCount + 1 else ed.wakeCount,
            reason: "TIMEOUT",
            reasonOk: wasPending and hasElem(st.pendingList, e),
          }),
        }
      } else if (ev == "CANCEL") {
        if (ed.phase != "pend") {
          st' = { ...st, edas: st.edas.set(e, { ...ed, evtList: rest }) }
        } else {
          val hit =
            if (MUT == "m1_cancel_logical_and") st.cancelled.size() > 0 and ed.mask.size() > 0
            else ed.mask.intersect(st.cancelled).size() > 0
          if (hit) {
            val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "cancel_hit", ed.mask, ed.op, "CANCEL")
            val newList = removeOne(st.pendingList, e)
            val nextIdx = if (MUT == "m2_next_after_remove") newList.length() else idx
            val droppedNext = (MUT == "m2_next_after_remove") and hadNext
            val s1 = { ...st,
              pendingList: newList,
              lastOpOk: st.lastOpOk and ok,
              lostWake: st.lostWake or droppedNext,
              edas: st.edas.set(e, { ...ed,
                evtList: rest,
                phase: "run",
                limitted: false,
                armed: false,
                wakeCount: ed.wakeCount + 1,
                reason: "CANCEL",
                reasonOk: ok,
              }),
            }
            st' = postEvtFrom(s1, nextIdx, "CANCEL")
          } else {
            val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "cancel_miss", ed.mask, ed.op, "PENDING")
            val s1 = { ...st,
              lastOpOk: st.lastOpOk and ok,
              seenPartialCancel: true,
              edas: st.edas.set(e, { ...ed,
                evtList: rest,
                reason: "PENDING",
                reasonOk: ok,
              }),
            }
            st' = postEvtFrom(s1, idx + 1, "CANCEL")
          }
        }
      } else {
        if (ed.phase != "pend") {
          if (MUT == "m4_late_poll_freeze") {
            st' = { ...st,
              stalePollFrozen: true,
              edas: st.edas.set(e, { ...ed, evtList: rest }),
            }
          } else {
            val s1 = { ...st,
              pollCursor: if (st.pollCursor == e) -1 else st.pollCursor,
              edas: st.edas.set(e, { ...ed, evtList: rest }),
            }
            st' = postEvtFrom(s1, 0, "POLL")
          }
        } else {
          val matched = bitMatches(st.value, ed.mask, ed.op)
          if (matched) {
            val cleared = st.value.intersect(ed.mask).intersect(AUTO_RESET)
            val newVal =
              if (MUT == "m5_autoreset_race") st.value
              else bitPostGet(st.value, ed.mask, AUTO_RESET)
            val ok = absStepAllows(st.value, newVal, st.cancelled, st.cancelled, AUTO_RESET, "poll_get", ed.mask, ed.op, "GET")
            val newList = removeOne(st.pendingList, e)
            val nextIdx = if (MUT == "m2_next_after_remove") newList.length() else idx
            val droppedNext = (MUT == "m2_next_after_remove") and hadNext
            val nextAdapter =
              if (HAS_ADAPTER and st.adapterCount > 0 and cleared.intersect(ADAPTER_MASK).size() > 0 and st.adapterState == "fired")
                "idle"
              else st.adapterState
            val s1 = { ...st,
              value: newVal,
              adapterState: nextAdapter,
              pendingList: newList,
              pollCursor: -1,
              lastOpOk: st.lastOpOk and ok,
              lostWake: st.lostWake or droppedNext,
              seenAndMatch: st.seenAndMatch or (ed.op == "AND" and ed.mask == Set(0, 1)),
              seenOrAutoReset: st.seenOrAutoReset or (ed.op == "OR" and cleared.size() > 0),
              seenMultiFifo: st.seenMultiFifo or (hadNext and idx == 0),
              edas: st.edas.set(e, { ...ed,
                evtList: rest,
                phase: "run",
                limitted: false,
                armed: false,
                wakeCount: ed.wakeCount + 1,
                reason: "GET",
                reasonOk: ok,
              }),
            }
            st' = postEvtFrom(s1, nextIdx, "POLL")
          } else {
            val ok = absStepAllows(st.value, st.value, st.cancelled, st.cancelled, AUTO_RESET, "poll_pending", ed.mask, ed.op, "PENDING")
            val s1 = { ...st,
              pollCursor: -1,
              lastOpOk: st.lastOpOk and ok,
              edas: st.edas.set(e, { ...ed,
                evtList: rest,
                reason: "PENDING",
                reasonOk: ok,
              }),
            }
            st' = postEvtFrom(s1, idx + 1, "POLL")
          }
        }
      }
    }
  }

  action actStutter = all {
    not(st.adapterState == "isr_pending"),
    EDAS.forall(i => st.edas.get(i).evtList.length() == 0 and not(st.edas.get(i).armed)),
    st' = st,
  }

  action negSetZeroOrInvalidMask = {
    nondet badMask = oneOf(Set(Set(), Set(2)))
    val invalid = not(badMask.subseteq(BITS) and badMask.size() > 0)
    all {
      invalid,
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and invalid,
      },
    }
  }

  action negPendZeroOrInvalidMask(e: int): bool = {
    nondet badMask = oneOf(Set(Set(), Set(2)))
    val invalid = not(badMask.subseteq(BITS) and badMask.size() > 0)
    all {
      invalid,
      not(hasElem(st.pendingList, e)),
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and invalid,
      },
    }
  }

  action step = any {
    actSet,
    actReset,
    actCancel,
    actPend(0), actPend(1),
    actTimerFire(0), actTimerFire(1),
    actAdapterIsr,
    actAdapterRun,
    actDeliver(0), actDeliver(1),
    negSetZeroOrInvalidMask,
    negPendZeroOrInvalidMask(0), negPendZeroOrInvalidMask(1),
    actStutter,
  }

  val invBitsDomain = all {
    st.value.subseteq(BITS),
    st.cancelled.subseteq(BITS),
  }

  val invPendingListExact = all {
    st.pendingList.length() <= 2,
    (st.pendingList.length() == 2) implies (st.pendingList[0] != st.pendingList[1]),
    EDAS.forall(i => (st.edas.get(i).phase == "pend") == hasElem(st.pendingList, i)),
  }

  val invSingleWake = EDAS.forall(i => {
    val ed = st.edas.get(i)
    all {
      ed.wakeCount <= 1,
      ed.reason.in(Set("none", "GET", "CANCEL", "TIMEOUT", "PENDING", "FAIL")),
      ed.reasonOk,
      (ed.phase == "run") implies (not(ed.limitted) and not(ed.armed)),
    }
  })

  val invPollingConsistent = all {
    not(st.stalePollFrozen),
    st.isPolling implies (st.pollCursor.in(EDAS) and hasStr(st.edas.get(st.pollCursor).evtList, "POLL")),
    not(st.isPolling) implies (st.pollCursor == -1 and not(st.isToRepoll)),
  }

  val invNoLostWake = not(st.lostWake)

  val invRefinement = st.lastOpOk

  val invAdapterCount = all {
    st.adapterCount >= 0,
    st.adapterCount <= 32,
    st.adapterCount == ADAPTER_COUNT,
    HAS_ADAPTER implies (st.adapterCount > 0),
  }

  val invNegDomain = st.negDomainOk

  invariant invAll = all {
    invBitsDomain,
    invPendingListExact,
    invSingleWake,
    invPollingConsistent,
    invNoLostWake,
    invRefinement,
    invAdapterCount,
    invNegDomain,
  }

  val witnessAndMatch = st.seenAndMatch
  val witnessOrAutoReset = st.seenOrAutoReset
  val witnessMultiFifo = st.seenMultiFifo
  val witnessRepoll = st.seenRepoll
  val witnessPartialCancel = st.seenPartialCancel
  val witnessTimeoutRace = st.seenTimeoutRace
  val witnessAdapterIsr = st.seenAdapterIsr
  val witnessTimeout0Get = st.seenTimeout0Get
  val witnessTimeout0Cancel = st.seenTimeout0Cancel

  val vars = (st)

  pure def limitedPending(s: St, i: int): bool = {
    val ed = s.edas.get(i)
    ed.phase == "pend" and ed.limitted
  }

  pure def requestTerminated(s: St, i: int): bool = {
    val ed = s.edas.get(i)
    ed.phase == "run"
      and ed.wakeCount == 1
      and ed.reason.in(Set("GET", "CANCEL", "TIMEOUT"))
      and not(ed.limitted)
      and not(ed.armed)
  }

  temporal fairness =
    actDeliver(0).weakFair(vars)
      and actDeliver(1).weakFair(vars)
      and actTimerFire(0).weakFair(vars)
      and actTimerFire(1).weakFair(vars)
      and actAdapterRun.weakFair(vars)

  temporal propAllResolved =
    fairness implies
    always(
      (st.ops == MAXOPS) implies
      eventually(
        not(st.isPolling)
        and st.adapterState != "isr_pending"
        and EDAS.forall(i => st.edas.get(i).evtList.length() == 0 and not(st.edas.get(i).armed))
      )
    )

  temporal propPerRequestTerminates =
    fairness implies (
      always(limitedPending(st, 0) implies eventually(requestTerminated(st, 0)))
      and always(limitedPending(st, 1) implies eventually(requestTerminated(st, 1)))
    )
}

module vsf_eda_bmpevt_clean {
  import vsf_eda_bmpevt_core(MUT = "clean", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 4).*
}

module vsf_eda_bmpevt_adapter {
  import vsf_eda_bmpevt_core(MUT = "clean", HAS_ADAPTER = true, ADAPTER_COUNT = 1, MAXOPS = 4).*
}

module vsf_eda_bmpevt_live {
  import vsf_eda_bmpevt_core(MUT = "clean", HAS_ADAPTER = true, ADAPTER_COUNT = 1, MAXOPS = 3).*
}

module vsf_eda_bmpevt_m1_cancel_and {
  import vsf_eda_bmpevt_core(MUT = "m1_cancel_logical_and", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 4).*
}

module vsf_eda_bmpevt_m2_next_after_remove {
  import vsf_eda_bmpevt_core(MUT = "m2_next_after_remove", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 4).*
}

module vsf_eda_bmpevt_m3_timeout0_cancel {
  import vsf_eda_bmpevt_core(MUT = "m3_timeout0_ignore_cancel", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 4).*
}

module vsf_eda_bmpevt_m4_late_poll_freeze {
  import vsf_eda_bmpevt_core(MUT = "m4_late_poll_freeze", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 4).*
}

module vsf_eda_bmpevt_m5_autoreset_race {
  import vsf_eda_bmpevt_core(MUT = "m5_autoreset_race", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 4).*
}

module vsf_eda_bmpevt_m6_hang_single_req {
  import vsf_eda_bmpevt_core(MUT = "m6_hang_single_req", HAS_ADAPTER = false, ADAPTER_COUNT = 0, MAXOPS = 3).*
}

module vsf_eda_bmpevt_m7_adapter_count_trunc {
  import vsf_eda_bmpevt_core(MUT = "m7_adapter_count_trunc", HAS_ADAPTER = true, ADAPTER_COUNT = 32, MAXOPS = 4).*
}
