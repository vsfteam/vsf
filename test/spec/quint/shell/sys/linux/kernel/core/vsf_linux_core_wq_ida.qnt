// @quint-json {"repo": "vsf", "suite": "shell", "entries": [{"id": "vsf_linux_core_wq_ida_contract", "main": "vsf_linux_core_wq_ida", "expect": "pass", "invariants": ["invAll"], "source": "vsf_linux_core_wq_ida", "smoke": true}, {"id": "vsf_linux_core_wq_ida_mut_dwork_late_tick", "main": "vsf_linux_core_wq_ida_mut_dwork_late_tick", "expect": "violation", "invariants": ["invAll"], "source": "vsf_linux_core_wq_ida", "smoke": true}, {"id": "vsf_linux_core_wq_ida_mut_mod_irq_leak", "main": "vsf_linux_core_wq_ida_mut_mod_irq_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_linux_core_wq_ida"}, {"id": "vsf_linux_core_wq_ida_mut_ida_no_mark", "main": "vsf_linux_core_wq_ida_mut_ida_no_mark", "expect": "violation", "invariants": ["invAll"], "source": "vsf_linux_core_wq_ida"}, {"id": "vsf_linux_core_wq_ida_mut_ida_strict_lt", "main": "vsf_linux_core_wq_ida_mut_ida_strict_lt", "expect": "violation", "invariants": ["invAll"], "source": "vsf_linux_core_wq_ida"}, {"id": "vsf_linux_core_wq_ida_mut_80211_floor_10", "main": "vsf_linux_core_wq_ida_mut_80211_floor_10", "expect": "violation", "invariants": ["invAll"], "source": "vsf_linux_core_wq_ida"}]}
module vsf_linux_core_wq_ida_core {
  const MODE: str

  type State = {
    tick: int,
    irqDepth: int,
    dworkQueued: Set[int],
    dworkDue: int -> int,
    orderErr: bool,
    irqLeakErr: bool,
    idaUsed: Set[int],
    idaDupErr: bool,
    idaRangeErr: bool,
    hdrlenErr: bool,
  }

  var st: State

  action init = {
    st' = {
      tick: 10,
      irqDepth: 0,
      dworkQueued: Set(),
      dworkDue: Map(1 -> 1, 2 -> 999),
      orderErr: false,
      irqLeakErr: false,
      idaUsed: Set(),
      idaDupErr: false,
      idaRangeErr: false,
      hdrlenErr: false,
    }
  }

  action queueDelayedTwo = all {
    st.dworkQueued == Set(),
    val due1 = st.tick + 50
    val due2 = st.tick + 10
    val cmp1 = if (MODE == "dwork_late_tick") st.dworkDue.get(1) else due1
    val cmp2 = if (MODE == "dwork_late_tick") st.dworkDue.get(2) else due2
    val badOrder = cmp2 > cmp1
    st' = {
      ...st,
      dworkQueued: Set(1, 2),
      dworkDue: Map(1 -> due1, 2 -> due2),
      orderErr: st.orderErr or badOrder,
    },
  }

  action modUnqueued = all {
    val leaked = MODE == "mod_irq_leak"
    val nextDepth = if (leaked) st.irqDepth + 1 else st.irqDepth
    st' = {
      ...st,
      irqDepth: nextDepth,
      irqLeakErr: st.irqLeakErr or (nextDepth != 0),
    },
  }

  action idaAllocExact = {
    nondet slot = oneOf(Set(0, 32, 64))
    all {
      not(slot.in(st.idaUsed)),
      val rejected = MODE == "ida_strict_lt"
      val marked = not(MODE == "ida_no_mark")
      val nextUsed = if (not(rejected) and marked) st.idaUsed.union(Set(slot)) else st.idaUsed
      st' = {
        ...st,
        idaUsed: nextUsed,
        idaRangeErr: st.idaRangeErr or rejected,
        idaDupErr: st.idaDupErr or (not(rejected) and not(marked)),
      },
    }
  }

  action idaFreeSlot = {
    nondet slot = oneOf(Set(0, 32, 64))
    all {
      slot.in(st.idaUsed),
      st' = {
        ...st,
        idaUsed: st.idaUsed.exclude(Set(slot)),
      },
    }
  }

  action check80211Ext = {
    nondet skbLen = oneOf(Set(1, 4, 24))
    val floor = if (MODE == "hdr_floor_10") 10 else 2
    val got = if (skbLen < floor) 0 else if (4 > skbLen) 0 else 4
    val expected = if (skbLen < 4) 0 else 4
    st' = {
      ...st,
      hdrlenErr: st.hdrlenErr or (got != expected),
    }
  }

  action step = any {
    queueDelayedTwo,
    modUnqueued,
    idaAllocExact,
    idaFreeSlot,
    check80211Ext,
  }

  val invAll =
    not(st.orderErr)
      and not(st.irqLeakErr)
      and (st.irqDepth == 0)
      and not(st.idaDupErr)
      and not(st.idaRangeErr)
      and not(st.hdrlenErr)
}

module vsf_linux_core_wq_ida {
  import vsf_linux_core_wq_ida_core(MODE = "clean").*
}

module vsf_linux_core_wq_ida_mut_dwork_late_tick {
  import vsf_linux_core_wq_ida_core(MODE = "dwork_late_tick").*
}

module vsf_linux_core_wq_ida_mut_mod_irq_leak {
  import vsf_linux_core_wq_ida_core(MODE = "mod_irq_leak").*
}

module vsf_linux_core_wq_ida_mut_ida_no_mark {
  import vsf_linux_core_wq_ida_core(MODE = "ida_no_mark").*
}

module vsf_linux_core_wq_ida_mut_ida_strict_lt {
  import vsf_linux_core_wq_ida_core(MODE = "ida_strict_lt").*
}

module vsf_linux_core_wq_ida_mut_80211_floor_10 {
  import vsf_linux_core_wq_ida_core(MODE = "hdr_floor_10").*
}
