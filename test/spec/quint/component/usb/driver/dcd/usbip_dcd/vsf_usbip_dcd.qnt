module vsf_usbip_dcd_core {
  const MODE: str

  pure val MAX_URBS = 2

  type UsbipState = {
    connected: bool,
    closing: bool,
    reqState: str,
    curUrbAlloc: bool,
    epAdded: bool,
    queuedUrbs: int,
    committed: bool,
    urbTotalLen: int,
    urbRemain: int,
    epPending: bool,
    epTransferSize: int,
    epOobError: bool,
    urbBufOverflow: bool,
    divZeroError: bool,
    unlinkGhostZero: bool,
    uninitFreeError: bool,
    lastOp: str,
  }

  var s: UsbipState
  val vars = s

  pure val initState: UsbipState = {
    connected: false,
    closing: false,
    reqState: "CMD",
    curUrbAlloc: false,
    epAdded: false,
    queuedUrbs: 0,
    committed: false,
    urbTotalLen: 0,
    urbRemain: 0,
    epPending: false,
    epTransferSize: 0,
    epOobError: false,
    urbBufOverflow: false,
    divZeroError: false,
    unlinkGhostZero: false,
    uninitFreeError: false,
    lastOp: "init",
  }

  action init = {
    s' = initState
  }

  action clientConnect = {
    all {
      not(s.connected),
      not(s.closing),
      s' = {
        ...s,
        connected: true,
        reqState: "CMD",
        epAdded: true,
        lastOp: "connect",
      },
    }
  }

  action submitUrb = {
    nondet epValid = oneOf(Bool)
    nondet hasOutData = oneOf(Bool)
    nondet len = oneOf(Set(2, 3))
    all {
      s.connected,
      not(s.closing),
      s.reqState == "CMD",
      not(s.curUrbAlloc),
      s.queuedUrbs < MAX_URBS,
      if (not(epValid) and MODE != "ep_oob") {
        s' = { ...s, lastOp: "submit_reject_bad_ep" }
      } else if (hasOutData) {
        s' = {
          ...s,
          reqState: "DATA",
          curUrbAlloc: true,
          urbTotalLen: if (s.queuedUrbs == 0) len else s.urbTotalLen,
          urbRemain: if (s.queuedUrbs == 0) len else s.urbRemain,
          epOobError: s.epOobError or not(epValid),
          lastOp: "submit_wait_data",
        }
      } else {
        s' = {
          ...s,
          queuedUrbs: s.queuedUrbs + 1,
          committed: true,
          urbTotalLen: if (s.queuedUrbs == 0) len else s.urbTotalLen,
          urbRemain: if (s.queuedUrbs == 0) len else s.urbRemain,
          epOobError: s.epOobError or not(epValid),
          lastOp: "submit_enqueued",
        }
      }
    }
  }

  action finishOutData = {
    all {
      s.connected,
      not(s.closing),
      s.reqState == "DATA",
      s.curUrbAlloc,
      s' = {
        ...s,
        reqState: "CMD",
        curUrbAlloc: false,
        queuedUrbs: s.queuedUrbs + 1,
        committed: true,
        lastOp: "submit_data_done",
      },
    }
  }

  action dcdTransferChunk = {
    nondet chunk = oneOf(Set(2))
    nondet unaddedEp = oneOf(Bool)
    all {
      s.connected,
      not(s.closing),
      s.committed,
      s.queuedUrbs > 0,
      if (unaddedEp and MODE == "unadded_ep_divzero") {
        s' = {
          ...s,
          divZeroError: true,
          lastOp: "transfer_divzero",
        }
      } else {
        val realSize =
          if (MODE == "transfer_len_overflow")
            (if (s.urbTotalLen < chunk) s.urbTotalLen else chunk)
          else
            (if (s.urbRemain < chunk) s.urbRemain else chunk)
        val overflow = realSize > s.urbRemain
        val nextRemain = if (overflow) 0 else s.urbRemain - realSize
        if (nextRemain == 0) {
          val remUrbs = s.queuedUrbs - 1
          s' = {
            ...s,
            queuedUrbs: remUrbs,
            committed: remUrbs > 0,
            urbTotalLen: if (remUrbs > 0) 2 else 0,
            urbRemain: if (remUrbs > 0) 2 else 0,
            epPending: false,
            epTransferSize: 0,
            urbBufOverflow: s.urbBufOverflow or overflow,
            lastOp: "urb_completed",
          }
        } else {
          s' = {
            ...s,
            urbRemain: nextRemain,
            epPending: true,
            epTransferSize: chunk,
            urbBufOverflow: s.urbBufOverflow or overflow,
            lastOp: "urb_partial_chunk",
          }
        }
      }
    }
  }

  action unlinkUrb = {
    nondet targetFound = oneOf(Bool)
    all {
      s.connected,
      not(s.closing),
      s.reqState == "CMD",
      if (not(targetFound) or s.queuedUrbs == 0) {
        s' = {
          ...s,
          uninitFreeError: s.uninitFreeError or (MODE == "unlink_reply_uninit"),
          lastOp: "unlink_not_found_reply",
        }
      } else {
        val remUrbs = s.queuedUrbs - 1
        val ghostZero = MODE == "unlink_keeps_pending" and s.epPending and remUrbs > 0
        s' = {
          ...s,
          queuedUrbs: remUrbs,
          committed: remUrbs > 0,
          urbTotalLen: if (remUrbs > 0) 2 else 0,
          urbRemain: if (remUrbs > 0) 2 else 0,
          epPending: if (MODE == "unlink_keeps_pending") s.epPending else false,
          epTransferSize: 0,
          unlinkGhostZero: s.unlinkGhostZero or ghostZero,
          lastOp: "unlink_dequeued",
        }
      }
    }
  }

  action clientDisconnect = {
    all {
      s.connected,
      not(s.closing),
      if (MODE == "disconnect_no_drain") {
        s' = {
          ...s,
          connected: false,
          closing: false,
          lastOp: "disconnect_leaked",
        }
      } else {
        s' = {
          ...s,
          connected: false,
          closing: true,
          lastOp: "disconnect_start",
        }
      }
    }
  }

  action sessionClosed = {
    all {
      s.closing,
      s' = {
        ...initState,
        epOobError: s.epOobError,
        urbBufOverflow: s.urbBufOverflow,
        divZeroError: s.divZeroError,
        unlinkGhostZero: s.unlinkGhostZero,
        uninitFreeError: s.uninitFreeError,
        lastOp: "session_closed",
      },
    }
  }

  action step = any {
    clientConnect,
    submitUrb,
    finishOutData,
    dcdTransferChunk,
    unlinkUrb,
    clientDisconnect,
    sessionClosed,
  }

  val invTypeOK =
    Set("CMD", "DATA").contains(s.reqState)
    and s.queuedUrbs >= 0 and s.queuedUrbs <= MAX_URBS
    and s.urbRemain >= 0 and s.urbRemain <= 3

  val invEpBoundsValid =
    not(s.epOobError)

  val invTransferSizeBounded =
    not(s.urbBufOverflow)

  val invNoDivByZero =
    not(s.divZeroError)

  val invUnlinkNoGhostZero =
    not(s.unlinkGhostZero)

  val invUnlinkReplyInited =
    not(s.uninitFreeError)

  val invDisconnectClean =
    (not(s.connected) and not(s.closing)) implies
      (s.queuedUrbs == 0 and not(s.curUrbAlloc) and not(s.epPending))

  val invAll =
    invTypeOK
    and invEpBoundsValid
    and invTransferSizeBounded
    and invNoDivByZero
    and invUnlinkNoGhostZero
    and invUnlinkReplyInited
    and invDisconnectClean

  temporal propLiveness =
    (finishOutData.weakFair(vars)
      and dcdTransferChunk.weakFair(vars)
      and sessionClosed.weakFair(vars))
    implies always(
      (s.closing implies eventually(not(s.closing)))
      and ((s.connected and s.reqState == "DATA") implies eventually(not(s.connected) or s.reqState == "CMD"))
    )
}

module vsf_usbip_dcd {
  import vsf_usbip_dcd_core(MODE = "contract").*
}

module vsf_usbip_dcd_mut_ep_oob {
  import vsf_usbip_dcd_core(MODE = "ep_oob").*
}

module vsf_usbip_dcd_mut_transfer_len_overflow {
  import vsf_usbip_dcd_core(MODE = "transfer_len_overflow").*
}

module vsf_usbip_dcd_mut_unadded_ep_divzero {
  import vsf_usbip_dcd_core(MODE = "unadded_ep_divzero").*
}

module vsf_usbip_dcd_mut_unlink_keeps_pending {
  import vsf_usbip_dcd_core(MODE = "unlink_keeps_pending").*
}

module vsf_usbip_dcd_mut_disconnect_no_drain {
  import vsf_usbip_dcd_core(MODE = "disconnect_no_drain").*
}

module vsf_usbip_dcd_mut_unlink_reply_uninit {
  import vsf_usbip_dcd_core(MODE = "unlink_reply_uninit").*
}
