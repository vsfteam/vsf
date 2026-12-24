// @quint-json {"repo": "vsf", "suite": "utilities", "entries": [{"id": "vsf_list_safety", "main": "vsf_list", "expect": "pass", "invariants": ["invAll"], "source": "vsf_list", "smoke": true}, {"id": "vsf_list_m_foreach_head_step", "main": "vsf_list_m_foreach_head_step", "expect": "violation", "invariants": ["invForeachExact"], "source": "vsf_list", "smoke": true}, {"id": "vsf_list_m_null_no_guard", "main": "vsf_list_m_null_no_guard", "expect": "violation", "invariants": ["invNullGuard"], "source": "vsf_list", "smoke": true}, {"id": "vsf_list_m_stack_init_noop", "main": "vsf_list_m_stack_init_noop", "expect": "violation", "invariants": ["invSlistEquiv"], "source": "vsf_list", "smoke": true}, {"id": "vsf_list_m_dlist_insert_alias", "main": "vsf_list_m_dlist_insert_alias", "expect": "violation", "invariants": ["invDlistEquiv"], "source": "vsf_list", "smoke": true}, {"id": "vsf_list_m_dlist_remove_after_bad", "main": "vsf_list_m_dlist_remove_after_bad", "expect": "violation", "invariants": ["invDlistEquiv"], "source": "vsf_list", "smoke": true}]}
module vsf_list_core {
  const MUT: str
  const MAXOPS: int

  pure val NODE_COUNT = 3
  pure val NULL_ID = -1

  type St = {
    // Singly-linked list state: head node ID (-1 = NULL), next map
    sHead: int,
    sNext: int -> int,
    sRef: List[int],
    sDirtyHead: bool,
    // Foreach check tracking
    foreachOk: bool,
    // Null-guard check tracking
    nullDeref: bool,
    // Doubly-linked list state: head, tail, next, prev, node keys
    dHead: int,
    dTail: int,
    dNext: int -> int,
    dPrev: int -> int,
    dKeys: int -> int,
    dRef: List[int],
    ops: int,
  }

  var st: St

  pure def slistWalkSeq(hd: int, nextMap: int -> int, limit: int): List[int] = {
    val initAcc = { cur: hd, acc: List(), steps: 0 }
    val res = range(0, limit).foldl(initAcc, (a, _) =>
      if (a.cur == NULL_ID) a
      else { cur: nextMap.get(a.cur), acc: a.acc.append(a.cur), steps: a.steps + 1 }
    )
    res.acc
  }

  pure def slistForeachWalk(hd: int, nextMap: int -> int): { ok: bool, visited: List[int] } = {
    // Models __vsf_slist_foreach:
    // Fixed: next = item ? item->member.next : NULL
    // Mutant "foreach_head_step": next = item ? head->member.next : NULL (infinite loop if len >= 2)
    val headNext = if (hd == NULL_ID) NULL_ID else nextMap.get(hd)
    val initAcc = {
      item: hd,
      nextItem: if (hd == NULL_ID) NULL_ID else nextMap.get(hd),
      visited: List(),
      steps: 0,
      overflow: false,
    }
    val res = range(0, NODE_COUNT + 2).foldl(initAcc, (a, _) =>
      if (a.item == NULL_ID) a
      else if (a.steps >= NODE_COUNT + 1) { ...a, overflow: true }
      else {
        val nxt = a.nextItem
        val nextNext =
          if (nxt == NULL_ID) NULL_ID
          else if (MUT == "foreach_head_step") headNext
          else nextMap.get(nxt)
        {
          item: nxt,
          nextItem: nextNext,
          visited: a.visited.append(a.item),
          steps: a.steps + 1,
          overflow: a.overflow,
        }
      }
    )
    { ok: not(res.overflow) and res.item == NULL_ID, visited: res.visited }
  }

  pure def dlistWalkFwd(hd: int, nextMap: int -> int): List[int] = {
    val res = range(0, NODE_COUNT + 1).foldl({ cur: hd, acc: List() }, (a, _) =>
      if (a.cur == NULL_ID) a
      else { cur: nextMap.get(a.cur), acc: a.acc.append(a.cur) }
    )
    res.acc
  }

  pure def dlistWalkBwd(tl: int, prevMap: int -> int): List[int] = {
    val res = range(0, NODE_COUNT + 1).foldl({ cur: tl, acc: List() }, (a, _) =>
      if (a.cur == NULL_ID) a
      else { cur: prevMap.get(a.cur), acc: List(a.cur).concat(a.acc) }
    )
    res.acc
  }

  pure def listInsertAt(xs: List[int], idx: int, v: int): List[int] =
    range(0, xs.length() + 1).foldl(List(), (acc, i) =>
      if (i < idx) acc.append(xs[i])
      else if (i == idx) acc.append(v)
      else acc.append(xs[i - 1])
    )

  pure def listRemoveVal(xs: List[int], v: int): List[int] =
    xs.foldl(List(), (acc, x) => if (x == v) acc else acc.append(x))

  pure def listIndexOf(xs: List[int], v: int): int =
    range(0, xs.length()).foldl(-1, (acc, i) => if (acc >= 0) acc else if (xs[i] == v) i else -1)

  pure def slistSetTailNext(hd: int, nextMap: int -> int, id: int): int -> int = {
    val tailOpt = range(0, NODE_COUNT).foldl(hd, (cur, _) =>
      if (cur == NULL_ID) NULL_ID
      else if (nextMap.get(cur) == NULL_ID) cur
      else nextMap.get(cur)
    )
    if (tailOpt == NULL_ID) nextMap else nextMap.set(tailOpt, id)
  }

  pure def slistPrevOf(hd: int, nextMap: int -> int, target: int): int =
    range(0, NODE_COUNT).foldl({ cur: hd, prev: NULL_ID, found: NULL_ID }, (a, _) =>
      if (a.found != NULL_ID or a.cur == NULL_ID) a
      else if (a.cur == target) { ...a, found: a.prev }
      else { cur: nextMap.get(a.cur), prev: a.cur, found: NULL_ID }
    ).found

  action init = all {
    st' = {
      sHead: NULL_ID,
      sNext: 0.to(NODE_COUNT - 1).mapBy(_ => NULL_ID),
      sRef: List(),
      sDirtyHead: false,
      foreachOk: true,
      nullDeref: false,
      dHead: NULL_ID,
      dTail: NULL_ID,
      dNext: 0.to(NODE_COUNT - 1).mapBy(_ => NULL_ID),
      dPrev: 0.to(NODE_COUNT - 1).mapBy(_ => NULL_ID),
      dKeys: 0.to(NODE_COUNT - 1).mapBy(i => i + 1),
      dRef: List(),
      ops: 0,
    },
  }

  action slistStackInitClean: bool = {
    // Models vsf_slist_stack_init(&list):
    // Fixed: initializes head to NULL_ID
    // Mutant "stack_init_noop": leaves dirty head instead of resetting list header
    val dirty = MUT == "stack_init_noop"
    all {
      st.ops < MAXOPS,
      st.sRef.length() == 0,
      st' = { ...st,
        ops: st.ops + 1,
        sHead: if (dirty) 0 else NULL_ID,
        sDirtyHead: dirty,
      },
    }
  }

  action slistAppend(id: int): bool = {
    val alreadyIn = listIndexOf(st.sRef, id) >= 0
    val newHead = if (st.sHead == NULL_ID) id else st.sHead
    val newNext = slistSetTailNext(st.sHead, st.sNext, id).set(id, NULL_ID)
    all {
      st.ops < MAXOPS,
      not(st.sDirtyHead),
      id >= 0 and id < NODE_COUNT,
      not(alreadyIn),
      st' = { ...st,
        ops: st.ops + 1,
        sHead: newHead,
        sNext: newNext,
        sRef: st.sRef.append(id),
      },
    }
  }

  action slistRemove(id: int): bool = {
    val isHead = st.sHead == id
    val prev = slistPrevOf(st.sHead, st.sNext, id)
    val nxt = st.sNext.get(id)
    val newHead = if (isHead) nxt else st.sHead
    val newNext0 = if (isHead or prev == NULL_ID) st.sNext else st.sNext.set(prev, nxt)
    val newNext = newNext0.set(id, NULL_ID)
    all {
      st.ops < MAXOPS,
      not(st.sDirtyHead),
      listIndexOf(st.sRef, id) >= 0,
      st' = { ...st,
        ops: st.ops + 1,
        sHead: newHead,
        sNext: newNext,
        sRef: listRemoveVal(st.sRef, id),
      },
    }
  }

  action slistCheckForeach: bool = {
    val w = slistForeachWalk(st.sHead, st.sNext)
    all {
      st.ops < MAXOPS,
      not(st.sDirtyHead),
      st' = { ...st,
        ops: st.ops + 1,
        foreachOk: st.foreachOk and w.ok and (w.visited == st.sRef),
      },
    }
  }

  action slistCheckNullCalls: bool = {
    // Models __vsf_slist_{get_index,remove,append}_imp with NULL list or NULL item
    val deref = MUT == "null_no_guard"
    all {
      st.ops < MAXOPS,
      st' = { ...st,
        ops: st.ops + 1,
        nullDeref: st.nullDeref or deref,
      },
    }
  }

  action dlistInsertSorted(id: int, key: int): bool = {
    // Models vsf_dlist_insert(..., _->key >= key):
    // Mutant "dlist_insert_alias": aliasing header as node skips insertion/corrupts tail
    val keys1 = st.dKeys.set(id, key)
    val insIdx = range(0, st.dRef.length()).foldl(-1, (acc, i) =>
      if (acc >= 0) acc else if (keys1.get(st.dRef[i]) >= key) i else -1
    )
    val pos = if (insIdx >= 0) insIdx else st.dRef.length()
    val prv = if (pos == 0) NULL_ID else st.dRef[pos - 1]
    val nxt = if (pos == st.dRef.length()) NULL_ID else st.dRef[pos]
    val newHead = if (prv == NULL_ID) id else st.dHead
    val newTail =
      if (MUT == "dlist_insert_alias") st.dTail
      else if (nxt == NULL_ID) id else st.dTail
    val n0 = st.dNext.set(id, nxt)
    val n1 = if (prv != NULL_ID) n0.set(prv, id) else n0
    val p0 = st.dPrev.set(id, prv)
    val p1 = if (nxt != NULL_ID) p0.set(nxt, id) else p0
    all {
      st.ops < MAXOPS,
      id >= 0 and id < NODE_COUNT,
      listIndexOf(st.dRef, id) == -1,
      st' = { ...st,
        ops: st.ops + 1,
        dHead: newHead,
        dTail: newTail,
        dNext: n1,
        dPrev: p1,
        dKeys: keys1,
        dRef: listInsertAt(st.dRef, pos, id),
      },
    }
  }

  action dlistRemoveAfter(anchor: int): bool = {
    val target = st.dNext.get(anchor)
    val nxt = st.dNext.get(target)
    // Mutant "dlist_remove_after_bad": wrong pointer passed to remove leaves node linked
    val bad = MUT == "dlist_remove_after_bad"
    val newTail = if (bad) st.dTail else if (nxt == NULL_ID) anchor else st.dTail
    val n0 = if (bad) st.dNext else st.dNext.set(anchor, nxt).set(target, NULL_ID)
    val p0 = if (bad) st.dPrev else (if (nxt != NULL_ID) st.dPrev.set(nxt, anchor) else st.dPrev).set(target, NULL_ID)
    all {
      st.ops < MAXOPS,
      listIndexOf(st.dRef, anchor) >= 0,
      target != NULL_ID,
      st' = { ...st,
        ops: st.ops + 1,
        dTail: newTail,
        dNext: n0,
        dPrev: p0,
        dRef: listRemoveVal(st.dRef, target),
      },
    }
  }

  action dlistRemoveBefore(anchor: int): bool = {
    val target = st.dPrev.get(anchor)
    val prv = st.dPrev.get(target)
    val newHead = if (prv == NULL_ID) anchor else st.dHead
    val n0 = (if (prv != NULL_ID) st.dNext.set(prv, anchor) else st.dNext).set(target, NULL_ID)
    val p0 = st.dPrev.set(anchor, prv).set(target, NULL_ID)
    all {
      st.ops < MAXOPS,
      listIndexOf(st.dRef, anchor) >= 0,
      target != NULL_ID,
      st' = { ...st,
        ops: st.ops + 1,
        dHead: newHead,
        dNext: n0,
        dPrev: p0,
        dRef: listRemoveVal(st.dRef, target),
      },
    }
  }

  action step = any {
    slistStackInitClean,
    slistAppend(0), slistAppend(1), slistAppend(2),
    slistRemove(0), slistRemove(1), slistRemove(2),
    slistCheckForeach,
    slistCheckNullCalls,
    dlistInsertSorted(0, 3), dlistInsertSorted(1, 1), dlistInsertSorted(2, 2),
    dlistRemoveAfter(0), dlistRemoveAfter(1), dlistRemoveAfter(2),
    dlistRemoveBefore(0), dlistRemoveBefore(1), dlistRemoveBefore(2),
  }

  val invSlistEquiv =
    slistWalkSeq(st.sHead, st.sNext, NODE_COUNT + 1) == st.sRef and
    not(st.sDirtyHead)

  val invForeachExact =
    st.foreachOk

  val invNullGuard =
    not(st.nullDeref)

  val invDlistEquiv = all {
    dlistWalkFwd(st.dHead, st.dNext) == st.dRef,
    dlistWalkBwd(st.dTail, st.dPrev) == st.dRef,
    if (st.dRef.length() == 0) st.dHead == NULL_ID and st.dTail == NULL_ID
    else st.dHead == st.dRef[0] and st.dTail == st.dRef[st.dRef.length() - 1]
      and st.dPrev.get(st.dHead) == NULL_ID and st.dNext.get(st.dTail) == NULL_ID,
    0.to(NODE_COUNT - 1).forall(id =>
      if (listIndexOf(st.dRef, id) == -1)
        st.dNext.get(id) == NULL_ID and st.dPrev.get(id) == NULL_ID
      else true
    ),
  }

  val invDlistSorted =
    if (st.dRef.length() <= 1) true
    else 0.to(st.dRef.length() - 2).forall(i =>
      st.dKeys.get(st.dRef[i]) <= st.dKeys.get(st.dRef[i + 1])
    )

  invariant invAll = all {
    invSlistEquiv,
    invForeachExact,
    invNullGuard,
    invDlistEquiv,
    invDlistSorted,
  }
}

module vsf_list {
  import vsf_list_core(MUT = "current", MAXOPS = 5).*
}

module vsf_list_m_foreach_head_step {
  import vsf_list_core(MUT = "foreach_head_step", MAXOPS = 5).*
}

module vsf_list_m_null_no_guard {
  import vsf_list_core(MUT = "null_no_guard", MAXOPS = 5).*
}

module vsf_list_m_stack_init_noop {
  import vsf_list_core(MUT = "stack_init_noop", MAXOPS = 5).*
}

module vsf_list_m_dlist_insert_alias {
  import vsf_list_core(MUT = "dlist_insert_alias", MAXOPS = 5).*
}

module vsf_list_m_dlist_remove_after_bad {
  import vsf_list_core(MUT = "dlist_remove_after_bad", MAXOPS = 5).*
}
