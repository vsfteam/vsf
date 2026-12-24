// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_tcpip_mut_alloc_while_down", "vsf_tcpip_mut_rx_zero_deliver", "vsf_tcpip_mut_tx_down_leak", "vsf_tcpip_mut_sock_send_closed"], "entries": [{"id": "vsf_tcpip_inv", "main": "vsf_tcpip", "expect": "pass", "invariants": ["invAll"], "source": "vsf_tcpip"}, {"id": "vsf_tcpip_mut_tx_err_double_free", "main": "vsf_tcpip_mut_tx_err_double_free", "expect": "violation", "invariants": ["invAll"], "source": "vsf_tcpip"}]}
module vsf_tcpip_core {
  const MODE: str

  pure val BUF_IDS = Set(0, 1)
  pure val PROTOS = Set("tcp", "udp")

  type TcpipState = {
    netdrvState: str,
    adapterBound: bool,
    netlinkInited: bool,
    txSlotBusy: bool,
    txSlotBuf: int,
    bufOwner: int -> str,
    sockState: str,
    sockProto: str,
    sockThreadOnly: bool,
    dnsOpSet: bool,
    allocWhileDownErr: bool,
    badRxDeliverErr: bool,
    doubleFreeErr: bool,
    leakErr: bool,
    sockErr: bool,
    lastOp: str,
  }

  var st: TcpipState
  val vars = st

  pure val EMPTY_BUFS: int -> str = Map(0 -> "free", 1 -> "free")

  pure def hasInFlightNetlink(owners: int -> str): bool =
    BUF_IDS.exists(b => owners.get(b) == "tx_netlink" or owners.get(b) == "rx_netlink")

  action init = {
    st' = {
      netdrvState: "uninit",
      adapterBound: false,
      netlinkInited: false,
      txSlotBusy: false,
      txSlotBuf: -1,
      bufOwner: EMPTY_BUFS,
      sockState: "closed",
      sockProto: "none",
      sockThreadOnly: false,
      dnsOpSet: false,
      allocWhileDownErr: false,
      badRxDeliverErr: false,
      doubleFreeErr: false,
      leakErr: false,
      sockErr: false,
      lastOp: "none",
    }
  }

  action netdrvPrepare = all {
    st.netdrvState == "uninit",
    not(st.adapterBound),
    st' = { ...st, adapterBound: true, netdrvState: "prepared", lastOp: "prepare" },
  }

  action netdrvInitOk = all {
    st.netdrvState == "prepared",
    st.adapterBound,
    st' = { ...st, netlinkInited: true, netdrvState: "down", lastOp: "init_ok" },
  }

  action netdrvInitFail = all {
    st.netdrvState == "prepared",
    st.adapterBound,
    st' = { ...st, netlinkInited: false, netdrvState: "prepared", lastOp: "init_fail" },
  }

  action netdrvConnectOk = all {
    st.netdrvState == "down",
    st.adapterBound,
    st.netlinkInited,
    st' = { ...st, netdrvState: "up", lastOp: "connect_ok" },
  }

  action netdrvConnectFail = all {
    st.netdrvState == "down",
    st.adapterBound,
    st.netlinkInited,
    st' = { ...st, netdrvState: "down", lastOp: "connect_fail" },
  }

  action netdrvConnectIdempotent = all {
    st.netdrvState == "up",
    st' = { ...st, lastOp: "connect_idem" },
  }

  action netdrvDisconnect = all {
    st.netdrvState == "up",
    st' = { ...st, netdrvState: "down", lastOp: "disconnect" },
  }

  action netdrvFini = all {
    st.netdrvState == "down",
    st.netlinkInited,
    not(hasInFlightNetlink(st.bufOwner)),
    not(st.txSlotBusy),
    st' = { ...st, netlinkInited: false, netdrvState: "prepared", lastOp: "fini" },
  }

  action txAlloc = {
    nondet b = oneOf(BUF_IDS)
    all {
      st.bufOwner.get(b) == "free",
      if (MODE == "alloc_while_down") {
        all {
          st.netdrvState.in(Set("down", "up")),
          st' = {
            ...st,
            bufOwner: st.bufOwner.set(b, "tx_adapter"),
            allocWhileDownErr: st.allocWhileDownErr or st.netdrvState != "up",
            lastOp: "tx_alloc",
          },
        }
      } else {
        all {
          st.netdrvState == "up",
          st' = {
            ...st,
            bufOwner: st.bufOwner.set(b, "tx_adapter"),
            lastOp: "tx_alloc",
          },
        }
      },
    }
  }

  action txOutputAsync = {
    nondet b = oneOf(BUF_IDS)
    all {
      st.netdrvState == "up",
      not(st.txSlotBusy),
      st.bufOwner.get(b) == "tx_adapter",
      st' = {
        ...st,
        txSlotBusy: true,
        txSlotBuf: b,
        bufOwner: st.bufOwner.set(b, "tx_netlink"),
        lastOp: "tx_output_async",
      },
    }
  }

  action txOutputSyncErr = {
    nondet b = oneOf(BUF_IDS)
    all {
      st.netdrvState.in(Set("down", "up")),
      not(st.txSlotBusy),
      st.bufOwner.get(b) == "tx_adapter",
      if (MODE == "tx_err_double_free") {
        st' = {
          ...st,
          bufOwner: st.bufOwner.set(b, "free"),
          doubleFreeErr: true,
          lastOp: "tx_output_sync_err",
        }
      } else if (MODE == "tx_down_leak" and st.netdrvState == "down") {
        st' = {
          ...st,
          bufOwner: st.bufOwner.set(b, "leaked"),
          leakErr: true,
          lastOp: "tx_output_sync_err",
        }
      } else {
        st' = {
          ...st,
          bufOwner: st.bufOwner.set(b, "free"),
          lastOp: "tx_output_sync_err",
        }
      },
    }
  }

  action txComplete = {
    val b = st.txSlotBuf
    all {
      st.txSlotBusy,
      b.in(BUF_IDS),
      st.bufOwner.get(b) == "tx_netlink",
      if (MODE == "tx_down_leak" and st.netdrvState != "up") {
        st' = {
          ...st,
          txSlotBusy: false,
          txSlotBuf: -1,
          bufOwner: st.bufOwner.set(b, "leaked"),
          leakErr: true,
          lastOp: "tx_complete",
        }
      } else {
        st' = {
          ...st,
          txSlotBusy: false,
          txSlotBuf: -1,
          bufOwner: st.bufOwner.set(b, "free"),
          lastOp: "tx_complete",
        }
      },
    }
  }

  action rxAlloc = {
    nondet b = oneOf(BUF_IDS)
    all {
      st.bufOwner.get(b) == "free",
      if (MODE == "alloc_while_down") {
        all {
          st.netdrvState.in(Set("down", "up")),
          st' = {
            ...st,
            bufOwner: st.bufOwner.set(b, "rx_netlink"),
            allocWhileDownErr: st.allocWhileDownErr or st.netdrvState != "up",
            lastOp: "rx_alloc",
          },
        }
      } else {
        all {
          st.netdrvState == "up",
          st' = {
            ...st,
            bufOwner: st.bufOwner.set(b, "rx_netlink"),
            lastOp: "rx_alloc",
          },
        }
      },
    }
  }

  action rxInputValidBuf(b: int): bool = all {
    st.bufOwner.get(b) == "rx_netlink",
    if (st.netdrvState == "up") {
      st' = {
        ...st,
        bufOwner: st.bufOwner.set(b, "rx_adapter"),
        lastOp: "rx_input_ok",
      }
    } else {
      st' = {
        ...st,
        bufOwner: st.bufOwner.set(b, "free"),
        lastOp: "rx_input_drop_down",
      }
    },
  }

  action rxInputValid = {
    nondet b = oneOf(BUF_IDS)
    rxInputValidBuf(b)
  }

  action rxInputNonPos = {
    nondet b = oneOf(BUF_IDS)
    all {
      st.bufOwner.get(b) == "rx_netlink",
      if (MODE == "rx_zero_deliver" and st.netdrvState == "up") {
        st' = {
          ...st,
          bufOwner: st.bufOwner.set(b, "rx_adapter"),
          badRxDeliverErr: true,
          lastOp: "rx_input_nonpos",
        }
      } else {
        st' = {
          ...st,
          bufOwner: st.bufOwner.set(b, "free"),
          lastOp: "rx_input_nonpos",
        }
      },
    }
  }

  action rxAdapterConsumeBuf(b: int): bool = all {
    st.bufOwner.get(b) == "rx_adapter",
    st' = {
      ...st,
      bufOwner: st.bufOwner.set(b, "free"),
      lastOp: "rx_consume",
    },
  }

  action rxAdapterConsume = {
    nondet b = oneOf(BUF_IDS)
    rxAdapterConsumeBuf(b)
  }

  action sockOpen = {
    nondet proto = oneOf(PROTOS)
    nondet threadOnly = oneOf(Set(false, true))
    all {
      st.sockState == "closed",
      st' = {
        ...st,
        sockState: "opened",
        sockProto: proto,
        sockThreadOnly: threadOnly,
        lastOp: "sock_open",
      },
    }
  }

  action sockBind = all {
    st.sockState == "opened",
    st' = { ...st, sockState: "bound", lastOp: "sock_bind" },
  }

  action sockListen = all {
    st.sockState == "bound",
    st.sockProto == "tcp",
    st' = { ...st, sockState: "listening", lastOp: "sock_listen" },
  }

  action sockAccept = all {
    st.sockState == "listening",
    st.sockProto == "tcp",
    st' = { ...st, sockState: "connected", lastOp: "sock_accept" },
  }

  action sockConnect = all {
    st.sockState.in(Set("opened", "bound")),
    st.sockProto == "tcp",
    st' = { ...st, sockState: "connected", lastOp: "sock_connect" },
  }

  action sockIo = {
    if (MODE == "sock_send_closed") {
      all {
        st.sockState.in(Set("closed", "connected", "opened", "bound")),
        st' = {
          ...st,
          sockErr: st.sockErr or st.sockState == "closed",
          lastOp: "sock_io",
        },
      }
    } else {
      all {
        (st.sockProto == "tcp" and st.sockState == "connected")
          or (st.sockProto == "udp" and st.sockState.in(Set("opened", "bound"))),
        st' = { ...st, lastOp: "sock_io" },
      }
    }
  }

  action sockClose = all {
    st.sockState != "closed",
    st' = {
      ...st,
      sockState: "closed",
      sockProto: "none",
      sockThreadOnly: false,
      lastOp: "sock_close",
    },
  }

  action dnsSetAndQuery = all {
    st' = { ...st, dnsOpSet: true, lastOp: "dns_query" },
  }

  action step = any {
    netdrvPrepare,
    netdrvInitOk,
    netdrvInitFail,
    netdrvConnectOk,
    netdrvConnectFail,
    netdrvConnectIdempotent,
    netdrvDisconnect,
    netdrvFini,
    txAlloc,
    txOutputAsync,
    txOutputSyncErr,
    txComplete,
    rxAlloc,
    rxInputValid,
    rxInputNonPos,
    rxAdapterConsume,
    sockOpen,
    sockBind,
    sockListen,
    sockAccept,
    sockConnect,
    sockIo,
    sockClose,
    dnsSetAndQuery,
  }

  val invTypeOk = all {
    st.netdrvState.in(Set("uninit", "prepared", "down", "up")),
    st.txSlotBuf.in(Set(-1, 0, 1)),
    BUF_IDS.forall(b => st.bufOwner.get(b).in(Set("free", "tx_adapter", "tx_netlink", "rx_netlink", "rx_adapter", "leaked"))),
    st.sockState.in(Set("closed", "opened", "bound", "listening", "connected")),
    st.sockProto.in(Set("none", "tcp", "udp")),
  }

  val invNetdrvState = all {
    (st.netdrvState == "uninit") implies (not(st.adapterBound) and not(st.netlinkInited)),
    (st.netdrvState == "prepared") implies (st.adapterBound and not(st.netlinkInited)),
    (st.netdrvState.in(Set("down", "up"))) implies (st.adapterBound and st.netlinkInited),
  }

  val invBufOwnership = all {
    not(st.allocWhileDownErr),
    not(st.badRxDeliverErr),
    not(st.doubleFreeErr),
    not(st.leakErr),
    BUF_IDS.forall(b => st.bufOwner.get(b) != "leaked"),
    st.txSlotBusy implies (st.txSlotBuf.in(BUF_IDS) and st.bufOwner.get(st.txSlotBuf) == "tx_netlink"),
    not(st.txSlotBusy) implies (st.txSlotBuf == -1 and BUF_IDS.forall(b => st.bufOwner.get(b) != "tx_netlink")),
  }

  val invSocketLifecycle = all {
    not(st.sockErr),
    (st.sockState == "closed") implies (st.sockProto == "none" and not(st.sockThreadOnly)),
    (st.sockState != "closed") implies st.sockProto.in(PROTOS),
    (st.sockState.in(Set("listening", "connected"))) implies (st.sockProto == "tcp"),
  }

  val invAll = all {
    invTypeOk,
    invNetdrvState,
    invBufOwnership,
    invSocketLifecycle,
  }

  temporal propTxDrain =
    txComplete.weakFair(vars) implies
      always(st.txSlotBusy implies eventually(not(st.txSlotBusy)))

  temporal propRxDrain =
    (rxInputValidBuf(0).weakFair(vars) and rxInputValidBuf(1).weakFair(vars) and
     rxAdapterConsumeBuf(0).weakFair(vars) and rxAdapterConsumeBuf(1).weakFair(vars)) implies
      always(
        BUF_IDS.forall(b =>
          st.bufOwner.get(b).in(Set("rx_netlink", "rx_adapter")) implies
            eventually(st.bufOwner.get(b) == "free")
        )
      )

  temporal propSocketClose =
    sockClose.weakFair(vars) implies
      always((st.sockState != "closed") implies eventually(st.sockState == "closed"))
}

module vsf_tcpip {
  import vsf_tcpip_core(MODE = "contract").*
}

module vsf_tcpip_mut_alloc_while_down {
  import vsf_tcpip_core(MODE = "alloc_while_down").*
}

module vsf_tcpip_mut_rx_zero_deliver {
  import vsf_tcpip_core(MODE = "rx_zero_deliver").*
}

module vsf_tcpip_mut_tx_err_double_free {
  import vsf_tcpip_core(MODE = "tx_err_double_free").*
}

module vsf_tcpip_mut_tx_down_leak {
  import vsf_tcpip_core(MODE = "tx_down_leak").*
}

module vsf_tcpip_mut_sock_send_closed {
  import vsf_tcpip_core(MODE = "sock_send_closed").*
}
