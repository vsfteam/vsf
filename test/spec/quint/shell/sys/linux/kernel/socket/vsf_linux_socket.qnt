// @quint-json {"repo": "vsf", "suite": "shell", "skip": ["vsf_linux_socket_mut_inet_cb_uaf"], "entries": [{"id": "vsf_linux_socket_base", "main": "vsf_linux_socket", "expect": "pass", "invariants": ["invSafety"], "source": "vsf_linux_socket", "smoke": true}, {"id": "vsf_linux_socket_mut_inet_double_delete", "main": "vsf_linux_socket_mut_inet_double_delete", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_socket", "smoke": true}, {"id": "vsf_linux_socket_mut_inet_accept_leak", "main": "vsf_linux_socket_mut_inet_accept_leak", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_socket", "smoke": true}, {"id": "vsf_linux_socket_mut_inet_pbuf_leak", "main": "vsf_linux_socket_mut_inet_pbuf_leak", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_socket", "smoke": true}, {"id": "vsf_linux_socket_mut_unix_backlog_double_inc", "main": "vsf_linux_socket_mut_unix_backlog_double_inc", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_socket", "smoke": true}, {"id": "vsf_linux_socket_mut_socketpair_fd_leak", "main": "vsf_linux_socket_mut_socketpair_fd_leak", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_socket", "smoke": true}]}
module vsf_linux_socket_core {
  const MODE: str

  pure val MAX_BACKLOG: int = 2
  pure val MAX_RXCNT: int = 2

  var inetState: str
  var inetSfdAlive: bool
  var inetConnAlive: bool
  var inetSlotBound: bool
  var inetPreFdRcvPlus: int
  var inetRxCnt: int
  var inetPollIn: bool
  var inetPollOut: bool
  var inetPbufHeld: bool
  var inetDelCount: int
  var inetRdOpen: bool
  var inetWrOpen: bool
  var inetUafHit: bool
  var leakedConn: int
  var leakedSlot: int

  var unixListen: bool
  var unixBacklog: int
  var unixChildCount: int
  var unixState: str
  var unixRdOpen: bool
  var unixWrOpen: bool
  var unixAttached: bool
  var unixBufLen: int

  var pairActive: bool
  var leakedFd: int

  var draining: bool
  var negRejectSeen: bool
  var negDomainOk: bool

  val allVars = (
    inetState, inetSfdAlive, inetConnAlive, inetSlotBound,
    inetPreFdRcvPlus, inetRxCnt, inetPollIn, inetPollOut,
    inetPbufHeld, inetDelCount, inetRdOpen, inetWrOpen, inetUafHit,
    leakedConn, leakedSlot,
    unixListen, unixBacklog, unixChildCount, unixState,
    unixRdOpen, unixWrOpen, unixAttached, unixBufLen,
    pairActive, leakedFd, draining, negRejectSeen, negDomainOk
  )

  action init = all {
    inetState' = "CLOSED",
    inetSfdAlive' = false,
    inetConnAlive' = false,
    inetSlotBound' = false,
    inetPreFdRcvPlus' = 0,
    inetRxCnt' = 0,
    inetPollIn' = false,
    inetPollOut' = false,
    inetPbufHeld' = false,
    inetDelCount' = 0,
    inetRdOpen' = false,
    inetWrOpen' = false,
    inetUafHit' = false,
    leakedConn' = 0,
    leakedSlot' = 0,
    unixListen' = false,
    unixBacklog' = MAX_BACKLOG,
    unixChildCount' = 0,
    unixState' = "CLOSED",
    unixRdOpen' = false,
    unixWrOpen' = false,
    unixAttached' = false,
    unixBufLen' = 0,
    pairActive' = false,
    leakedFd' = 0,
    draining' = false,
    negRejectSeen' = false,
    negDomainOk' = true,
  }

  action actStartDrain = all {
    not(draining),
    draining' = true,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetSocket = all {
    not(draining),
    inetState == "CLOSED",
    inetState' = "OPEN",
    inetSfdAlive' = true,
    inetConnAlive' = true,
    inetSlotBound' = true,
    inetPreFdRcvPlus' = 0,
    inetRxCnt' = 0,
    inetPollIn' = false,
    inetPollOut' = false,
    inetPbufHeld' = false,
    inetDelCount' = 0,
    inetRdOpen' = true,
    inetWrOpen' = true,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetBind = all {
    not(draining),
    inetState == "OPEN",
    inetState' = "BOUND",
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetListen = all {
    not(draining),
    inetState == "BOUND",
    inetState' = "LISTENING",
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetPreFdRcvPlus = all {
    not(draining),
    inetState == "LISTENING",
    inetPreFdRcvPlus < MAX_RXCNT,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus + 1,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetAccept = all {
    not(draining),
    inetState == "LISTENING",
    val replayed = inetPreFdRcvPlus
    val leakInc = if (MODE == "mut_inet_accept_leak") 1 else 0
    all {
      inetState' = "CONNECTED",
      inetSfdAlive' = true,
      inetConnAlive' = true,
      inetSlotBound' = true,
      inetPreFdRcvPlus' = 0,
      inetRxCnt' = replayed,
      inetPollIn' = replayed > 0,
      inetPollOut' = true,
      inetPbufHeld' = false,
      inetDelCount' = 0,
      inetRdOpen' = true,
      inetWrOpen' = true,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn + leakInc,
      leakedSlot' = leakedSlot + leakInc,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actInetConnect = all {
    not(draining),
    inetState == "OPEN" or inetState == "BOUND",
    inetState' = "CONNECTED",
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = 0,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = true,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = true,
    inetWrOpen' = true,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetSend = all {
    not(draining),
    inetState == "CONNECTED",
    inetWrOpen,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetRecvPartial = all {
    not(draining),
    inetState == "CONNECTED",
    inetRdOpen,
    not(inetPbufHeld),
    inetRxCnt < MAX_RXCNT,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt + 1,
    inetPollIn' = true,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = true,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actInetRecvDrainPbuf = all {
    inetState == "CONNECTED",
    inetPbufHeld,
    inetRxCnt > 0,
    val nextRx = inetRxCnt - 1
    all {
      inetState' = inetState,
      inetSfdAlive' = inetSfdAlive,
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = nextRx,
      inetPollIn' = nextRx > 0,
      inetPollOut' = inetPollOut,
      inetPbufHeld' = false,
      inetDelCount' = inetDelCount,
      inetRdOpen' = inetRdOpen,
      inetWrOpen' = inetWrOpen,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actInetShutdown = all {
    inetState == "CONNECTED",
    inetRdOpen or inetWrOpen,
    nondet how = oneOf(Set(1, 2, 3))
    val nextRd = if (how == 1 or how == 3) false else inetRdOpen
    val nextWr = if (how == 2 or how == 3) false else inetWrOpen
    all {
      inetState' = inetState,
      inetSfdAlive' = inetSfdAlive,
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = inetRxCnt,
      inetPollIn' = inetPollIn,
      inetPollOut' = inetPollOut,
      inetPbufHeld' = inetPbufHeld,
      inetDelCount' = inetDelCount,
      inetRdOpen' = nextRd,
      inetWrOpen' = nextWr,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actInetCloseBegin = all {
    inetState.in(Set("OPEN", "BOUND", "LISTENING", "CONNECTED")),
    val clearSlotNow = MODE != "mut_inet_cb_uaf"
    val freeSfdEarly = MODE == "mut_inet_cb_uaf"
    all {
      inetState' = "CLOSING_PREP",
      inetSfdAlive' = not(freeSfdEarly),
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = if (clearSlotNow) false else inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = inetRxCnt,
      inetPollIn' = inetPollIn,
      inetPollOut' = inetPollOut,
      inetPbufHeld' = inetPbufHeld,
      inetDelCount' = inetDelCount,
      inetRdOpen' = false,
      inetWrOpen' = false,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actLwipCallback = all {
    inetConnAlive,
    nondet evt = oneOf(Set("RCVPLUS", "RCVMINUS", "SENDPLUS", "SENDMINUS"))
    val accessedUaf = inetSlotBound and not(inetSfdAlive)
    val canMutate = inetSlotBound and inetSfdAlive
    val nextRx =
      if (not(canMutate)) inetRxCnt
      else if (evt == "RCVPLUS" and inetRxCnt < MAX_RXCNT) inetRxCnt + 1
      else if (evt == "RCVMINUS" and inetRxCnt > 0) inetRxCnt - 1
      else inetRxCnt
    val nextPollIn =
      if (not(canMutate)) inetPollIn
      else if (evt == "RCVPLUS" and inetRxCnt == 0) true
      else if (evt == "RCVMINUS" and nextRx == 0) false
      else inetPollIn
    val nextPollOut =
      if (not(canMutate)) inetPollOut
      else if (evt == "SENDPLUS") true
      else if (evt == "SENDMINUS") false
      else inetPollOut
    all {
      inetState' = inetState,
      inetSfdAlive' = inetSfdAlive,
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = nextRx,
      inetPollIn' = nextPollIn,
      inetPollOut' = nextPollOut,
      inetPbufHeld' = inetPbufHeld,
      inetDelCount' = inetDelCount,
      inetRdOpen' = inetRdOpen,
      inetWrOpen' = inetWrOpen,
      inetUafHit' = (inetUafHit or accessedUaf),
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actInetCloseFinish = all {
    inetState == "CLOSING_PREP",
    val delInc = if (MODE == "mut_inet_double_delete") 2 else 1
    val nextPbuf = if (MODE == "mut_inet_pbuf_leak") inetPbufHeld else false
    all {
      inetState' = "CLOSED",
      inetSfdAlive' = false,
      inetConnAlive' = false,
      inetSlotBound' = false,
      inetPreFdRcvPlus' = 0,
      inetRxCnt' = 0,
      inetPollIn' = false,
      inetPollOut' = false,
      inetPbufHeld' = nextPbuf,
      inetDelCount' = inetDelCount + delInc,
      inetRdOpen' = false,
      inetWrOpen' = false,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actUnixListen = all {
    not(draining),
    not(unixListen),
    unixListen' = true,
    unixBacklog' = MAX_BACKLOG,
    unixChildCount' = 0,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actUnixConnectAccept = all {
    not(draining),
    unixListen,
    unixState == "CLOSED",
    unixBacklog > 0,
    unixState' = "CONNECTED",
    unixBacklog' = unixBacklog - 1,
    unixChildCount' = unixChildCount + 1,
    unixRdOpen' = true,
    unixWrOpen' = true,
    unixAttached' = true,
    unixBufLen' = 0,
    unixListen' = unixListen,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actUnixSend = all {
    not(draining),
    unixState == "CONNECTED",
    unixWrOpen,
    unixBufLen < 2,
    unixBufLen' = unixBufLen + 1,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actUnixRecv = all {
    unixState == "CONNECTED",
    unixRdOpen,
    unixBufLen > 0,
    unixBufLen' = unixBufLen - 1,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actUnixShutdown = all {
    unixState == "CONNECTED",
    unixRdOpen or unixWrOpen,
    nondet how = oneOf(Set(1, 2, 3))
    val nextRd = if (how == 1 or how == 3) false else unixRdOpen
    val nextWr = if (how == 2 or how == 3) false else unixWrOpen
    val detachNow = unixAttached
    val clearAttach = MODE != "mut_unix_backlog_double_inc"
    all {
      unixState' = unixState,
      unixListen' = unixListen,
      unixBacklog' = if (detachNow) unixBacklog + 1 else unixBacklog,
      unixChildCount' = if (detachNow and unixChildCount > 0) unixChildCount - 1 else unixChildCount,
      unixRdOpen' = nextRd,
      unixWrOpen' = nextWr,
      unixAttached' = if (detachNow and clearAttach) false else unixAttached,
      unixBufLen' = unixBufLen,
      inetState' = inetState,
      inetSfdAlive' = inetSfdAlive,
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = inetRxCnt,
      inetPollIn' = inetPollIn,
      inetPollOut' = inetPollOut,
      inetPbufHeld' = inetPbufHeld,
      inetDelCount' = inetDelCount,
      inetRdOpen' = inetRdOpen,
      inetWrOpen' = inetWrOpen,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actUnixClose = all {
    unixState == "CONNECTED",
    val detachNow = unixAttached
    all {
      unixState' = "CLOSED",
      unixListen' = unixListen,
      unixBacklog' = if (detachNow) unixBacklog + 1 else unixBacklog,
      unixChildCount' = if (detachNow and unixChildCount > 0) unixChildCount - 1 else unixChildCount,
      unixRdOpen' = false,
      unixWrOpen' = false,
      unixAttached' = false,
      unixBufLen' = 0,
      inetState' = inetState,
      inetSfdAlive' = inetSfdAlive,
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = inetRxCnt,
      inetPollIn' = inetPollIn,
      inetPollOut' = inetPollOut,
      inetPbufHeld' = inetPbufHeld,
      inetDelCount' = inetDelCount,
      inetRdOpen' = inetRdOpen,
      inetWrOpen' = inetWrOpen,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      pairActive' = pairActive,
      leakedFd' = leakedFd,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSocketpair = all {
    not(draining),
    not(pairActive),
    nondet initOk = oneOf(Set(true, false))
    val fdLeakInc = if (not(initOk) and MODE == "mut_socketpair_fd_leak") 2 else 0
    all {
      pairActive' = initOk,
      leakedFd' = leakedFd + fdLeakInc,
      inetState' = inetState,
      inetSfdAlive' = inetSfdAlive,
      inetConnAlive' = inetConnAlive,
      inetSlotBound' = inetSlotBound,
      inetPreFdRcvPlus' = inetPreFdRcvPlus,
      inetRxCnt' = inetRxCnt,
      inetPollIn' = inetPollIn,
      inetPollOut' = inetPollOut,
      inetPbufHeld' = inetPbufHeld,
      inetDelCount' = inetDelCount,
      inetRdOpen' = inetRdOpen,
      inetWrOpen' = inetWrOpen,
      inetUafHit' = inetUafHit,
      leakedConn' = leakedConn,
      leakedSlot' = leakedSlot,
      unixListen' = unixListen,
      unixBacklog' = unixBacklog,
      unixChildCount' = unixChildCount,
      unixState' = unixState,
      unixRdOpen' = unixRdOpen,
      unixWrOpen' = unixWrOpen,
      unixAttached' = unixAttached,
      unixBufLen' = unixBufLen,
      draining' = draining,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSocketpairClose = all {
    pairActive,
    pairActive' = false,
    leakedFd' = leakedFd,
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actStutter = all {
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action negInvalidFd = all {
    not(inetSfdAlive) or unixState == "CLOSED",
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = true,
    negDomainOk' = (negDomainOk and (not(inetSfdAlive) or unixState == "CLOSED")),
  }

  action negSendUnconnected = all {
    inetState != "CONNECTED" or unixState != "CONNECTED",
    inetState' = inetState,
    inetSfdAlive' = inetSfdAlive,
    inetConnAlive' = inetConnAlive,
    inetSlotBound' = inetSlotBound,
    inetPreFdRcvPlus' = inetPreFdRcvPlus,
    inetRxCnt' = inetRxCnt,
    inetPollIn' = inetPollIn,
    inetPollOut' = inetPollOut,
    inetPbufHeld' = inetPbufHeld,
    inetDelCount' = inetDelCount,
    inetRdOpen' = inetRdOpen,
    inetWrOpen' = inetWrOpen,
    inetUafHit' = inetUafHit,
    leakedConn' = leakedConn,
    leakedSlot' = leakedSlot,
    unixListen' = unixListen,
    unixBacklog' = unixBacklog,
    unixChildCount' = unixChildCount,
    unixState' = unixState,
    unixRdOpen' = unixRdOpen,
    unixWrOpen' = unixWrOpen,
    unixAttached' = unixAttached,
    unixBufLen' = unixBufLen,
    pairActive' = pairActive,
    leakedFd' = leakedFd,
    draining' = draining,
    negRejectSeen' = true,
    negDomainOk' = (negDomainOk and (inetState != "CONNECTED" or unixState != "CONNECTED")),
  }

  action step = any {
    actStartDrain,
    actInetSocket,
    actInetBind,
    actInetListen,
    actInetPreFdRcvPlus,
    actInetAccept,
    actInetConnect,
    actInetSend,
    actInetRecvPartial,
    actInetRecvDrainPbuf,
    actInetShutdown,
    actInetCloseBegin,
    actLwipCallback,
    actInetCloseFinish,
    actUnixListen,
    actUnixConnectAccept,
    actUnixSend,
    actUnixRecv,
    actUnixShutdown,
    actUnixClose,
    actSocketpair,
    actSocketpairClose,
    negInvalidFd,
    negSendUnconnected,
    actStutter,
  }

  val invNoUaf = not(inetUafHit)

  val invResourceAccounting =
    leakedConn == 0 and leakedSlot == 0

  val invNoDoubleDelete =
    inetDelCount <= 1

  val invPbufClean =
    inetState == "CLOSED" implies not(inetPbufHeld)

  val invUnixBacklog =
    unixBacklog >= 0
    and unixBacklog <= MAX_BACKLOG
    and unixBacklog + unixChildCount == MAX_BACKLOG

  val invFdNoLeak =
    leakedFd == 0

  val invRxCntNonNeg =
    inetRxCnt >= 0 and inetRxCnt <= MAX_RXCNT

  val invSafety =
    invNoUaf
    and invResourceAccounting
    and invNoDoubleDelete
    and invPbufClean
    and invUnixBacklog
    and invFdNoLeak
    and invRxCntNonNeg
    and negDomainOk

  temporal propDrain =
    (
      actInetCloseBegin.weakFair(allVars)
      and actInetCloseFinish.weakFair(allVars)
      and actUnixClose.weakFair(allVars)
      and actSocketpairClose.weakFair(allVars)
    ) implies always(
      draining implies eventually(
        inetState == "CLOSED" and unixState == "CLOSED" and not(pairActive)
      )
    )

  temporal propClosingCompletes =
    actInetCloseFinish.weakFair(allVars) implies always(
      inetState == "CLOSING_PREP" implies eventually(inetState == "CLOSED")
    )
}

module vsf_linux_socket {
  import vsf_linux_socket_core(MODE = "clean").*
}

module vsf_linux_socket_mut_inet_cb_uaf {
  import vsf_linux_socket_core(MODE = "mut_inet_cb_uaf").*
}

module vsf_linux_socket_mut_inet_accept_leak {
  import vsf_linux_socket_core(MODE = "mut_inet_accept_leak").*
}

module vsf_linux_socket_mut_inet_double_delete {
  import vsf_linux_socket_core(MODE = "mut_inet_double_delete").*
}

module vsf_linux_socket_mut_inet_pbuf_leak {
  import vsf_linux_socket_core(MODE = "mut_inet_pbuf_leak").*
}

module vsf_linux_socket_mut_unix_backlog_double_inc {
  import vsf_linux_socket_core(MODE = "mut_unix_backlog_double_inc").*
}

module vsf_linux_socket_mut_socketpair_fd_leak {
  import vsf_linux_socket_core(MODE = "mut_socketpair_fd_leak").*
}
