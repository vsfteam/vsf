// @quint-json {"repo": "vsf", "suite": "utilities", "entries": [{"id": "vsf_slist_base", "main": "vsf_slist", "expect": "pass", "invariants": ["invSlist"], "source": "PR #377 vsf_slist"}, {"id": "vsf_slist_m_do_while_index", "main": "vsf_slist_m_do_while_index", "expect": "violation", "invariants": ["invSlist"], "source": "PR #377 vsf_slist"}, {"id": "vsf_slist_m_off_by_one", "main": "vsf_slist_m_off_by_one", "expect": "violation", "invariants": ["invSlist"], "source": "PR #377 vsf_slist"}]}
module vsf_slist_core {
  const MODE: str
  pure val MAX_LEN = 3
  pure val NODE_IDS = Set(10, 20, 30)
  pure val INDICES = 0.to(MAX_LEN + 1)

  type St = {
    items: List[int],
    lastQueryIdx: int,
    lastFound: int,
    lastOp: str,
    lookupOk: bool,
  }

  var st: St

  pure def refLookup(xs: List[int], idx: int): int =
    if (idx >= 0 and idx < xs.length()) xs[idx] else -1

  pure def implLookup(xs: List[int], idx: int): int = {
    val n = xs.length()
    if (MODE == "do_while_index") {
      // Revert-source bug: do { ... if (0 == idx--) return head; step; } while (idx);
      // For idx == 0 returns xs[0]; for idx == 1, idx-- becomes 0 so loop exits returning -1.
      if (n == 0) -1
      else if (idx == 0) xs[0]
      else -1
    } else if (MODE == "off_by_one") {
      if (idx == 0 and n > 0) xs[0]
      else if (idx > 0 and idx < n - 1) xs[idx]
      else -1
    } else {
      range(0, MAX_LEN).foldl({ found: -1, rem: idx }, (acc, pos) =>
        if (acc.found >= 0 or pos >= n) acc
        else if (acc.rem == 0) { found: xs[pos], rem: acc.rem - 1 }
        else { found: -1, rem: acc.rem - 1 }
      ).found
    }
  }

  action init = all {
    st' = {
      items: [],
      lastQueryIdx: 0,
      lastFound: -1,
      lastOp: "init",
      lookupOk: true,
    }
  }

  action doAppend(nodeId: int): bool = all {
    st.items.length() < MAX_LEN,
    not(st.items.indices().exists(i => st.items[i] == nodeId)),
    st' = {
      ...st,
      items: st.items.append(nodeId),
      lastOp: "append",
    }
  }

  action doRemoveHead: bool = all {
    st.items.length() > 0,
    st' = {
      ...st,
      items: range(1, st.items.length()).foldl([], (acc, i) => acc.append(st.items[i])),
      lastOp: "remove_head",
    }
  }

  action doGetByIndex(idx: int): bool = {
    val got = implLookup(st.items, idx)
    val exp = refLookup(st.items, idx)
    st' = {
      ...st,
      lastQueryIdx: idx,
      lastFound: got,
      lastOp: "get_by_index",
      lookupOk: st.lookupOk and got == exp,
    }
  }

  action step = any {
    nondet nid = oneOf(NODE_IDS)
    doAppend(nid),

    doRemoveHead,

    nondet idx = oneOf(INDICES)
    doGetByIndex(idx),
  }

  val invSlist = all {
    st.items.length() >= 0,
    st.items.length() <= MAX_LEN,
    st.lookupOk,
    st.lastOp == "get_by_index" implies (
      (st.lastQueryIdx < st.items.length() implies st.lastFound == st.items[st.lastQueryIdx]) and
      (st.lastQueryIdx >= st.items.length() implies st.lastFound == -1)
    ),
  }
}

module vsf_slist {
  import vsf_slist_core(MODE = "fixed").*
}

module vsf_slist_m_do_while_index {
  import vsf_slist_core(MODE = "do_while_index").*
}

module vsf_slist_m_off_by_one {
  import vsf_slist_core(MODE = "off_by_one").*
}
