// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbip_dcd_mut_transfer_len_overflow", "vsf_usbip_dcd_mut_unadded_ep_divzero", "vsf_usbip_dcd_mut_unlink_keeps_pending", "vsf_usbip_dcd_mut_disconnect_no_drain", "vsf_usbip_dcd_mut_unlink_reply_uninit"], "entries": [{"id": "vsf_usbip_dcd_base", "main": "vsf_usbip_dcd", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbip_dcd", "smoke": true}, {"id": "vsf_usbip_dcd_mut_ep_oob", "main": "vsf_usbip_dcd_mut_ep_oob", "expect": "violation", "invariants": ["invEpBoundsValid"], "source": "vsf_usbip_dcd"}, {"id": "vsf_usbip_dcd_mut_early_recv_command", "main": "vsf_usbip_dcd_mut_early_recv_command", "expect": "violation", "invariants": ["invNoWireCorruption"], "source": "vsf_usbip_dcd"}, {"id": "vsf_usbip_dcd_mut_ret_submit_no_reply_tag", "main": "vsf_usbip_dcd_mut_ret_submit_no_reply_tag", "expect": "violation", "invariants": ["invNoWireCorruption"], "source": "vsf_usbip_dcd"}, {"id": "vsf_usbip_dcd_mut_tx_race_no_drain", "main": "vsf_usbip_dcd_mut_tx_race_no_drain", "expect": "violation", "invariants": ["invNoWireCorruption"], "source": "vsf_usbip_dcd"}, {"id": "vsf_usbip_dcd_mut_no_snapshot", "main": "vsf_usbip_dcd_mut_no_snapshot", "expect": "violation", "invariants": ["invSnapIntegrity"], "source": "vsf_usbip_dcd", "smoke": true}, {"id": "vsf_usbip_dcd_mut_snap_zero_memcpy", "main": "vsf_usbip_dcd_mut_snap_zero_memcpy", "expect": "violation", "invariants": ["invNoNullMemcpyUb"], "source": "vsf_usbip_dcd", "smoke": true}, {"id": "vsf_usbip_dcd_mut_snap_null_nonzero_ub", "main": "vsf_usbip_dcd_mut_snap_null_nonzero_ub", "expect": "violation", "invariants": ["invNoNullMemcpyUb"], "source": "vsf_usbip_dcd", "smoke": true}, {"id": "vsf_usbip_dcd_mut_reset_leak_snap", "main": "vsf_usbip_dcd_mut_reset_leak_snap", "expect": "violation", "invariants": ["invNoSnapLeak"], "source": "vsf_usbip_dcd", "smoke": true}]}
module vsf_usbip_dcd_core {
  const MODE: str

  pure val MAX_URBS = 2

  type UsbipState = {
    connected: bool,
    closing: bool,
    reqState: str,
    replyType: str,
    repState: str,
    txBusy: bool,
    txSendDonePending: int,
    recvArmed: bool,
    inUrbReply: bool,
    curUrbAlloc: bool,
    epAdded: bool,
    queuedUrbs: int,
    committed: bool,
    urbTotalLen: int,
    urbRemain: int,
    epPending: bool,
    epTransferSize: int,
    epInActive: bool,
    producerGen: int,
    snapAlloc: bool,
    snapCap: int,
    snapGen: int,
    submittedGen: int,
    epSnapLatched: bool,
    epOobError: bool,
    urbBufOverflow: bool,
    divZeroError: bool,
    unlinkGhostZero: bool,
    uninitFreeError: bool,
    wireCorrupted: bool,
    snapCorrupted: bool,
    snapNullMemcpyUb: bool,
    snapLeakError: bool,
    lastOp: str,
  }

  var s: UsbipState
  val vars = s

  pure val initState: UsbipState = {
    connected: false,
    closing: false,
    reqState: "CMD",
    replyType: "NONE",
    repState: "DONE",
    txBusy: false,
    txSendDonePending: 0,
    recvArmed: false,
    inUrbReply: false,
    curUrbAlloc: false,
    epAdded: false,
    queuedUrbs: 0,
    committed: false,
    urbTotalLen: 0,
    urbRemain: 0,
    epPending: false,
    epTransferSize: 0,
    epInActive: false,
    producerGen: 1,
    snapAlloc: false,
    snapCap: 0,
    snapGen: 0,
    submittedGen: 0,
    epSnapLatched: false,
    epOobError: false,
    urbBufOverflow: false,
    divZeroError: false,
    unlinkGhostZero: false,
    uninitFreeError: false,
    wireCorrupted: false,
    snapCorrupted: false,
    snapNullMemcpyUb: false,
    snapLeakError: false,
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
        recvArmed: true,
        epAdded: true,
        lastOp: "connect",
      },
    }
  }

  action reqDevlist = {
    val earlyRecv = MODE == "early_recv_command"
    val raceCorrupt = s.txSendDonePending > 0 or s.replyType == "DEVLIST" or s.replyType == "IMPORT"
    all {
      s.connected,
      not(s.closing),
      s.reqState == "CMD",
      s.recvArmed,
      not(s.curUrbAlloc),
      s.txSendDonePending < 2,
      s' = {
        ...s,
        replyType: "DEVLIST",
        repState: "REPLY",
        txBusy: true,
        txSendDonePending: s.txSendDonePending + 1,
        recvArmed: earlyRecv,
        inUrbReply: false,
        wireCorrupted: s.wireCorrupted or raceCorrupt,
        lastOp: "req_devlist",
      },
    }
  }

  action reqImport = {
    val earlyRecv = MODE == "early_recv_command" or MODE == "ret_submit_no_reply_tag"
    val raceCorrupt = s.txSendDonePending > 0 or s.replyType == "DEVLIST" or s.replyType == "IMPORT"
    all {
      s.connected,
      not(s.closing),
      s.reqState == "CMD",
      s.recvArmed,
      not(s.curUrbAlloc),
      s.txSendDonePending < 2,
      s' = {
        ...s,
        replyType: "IMPORT",
        repState: "REPLY",
        txBusy: true,
        txSendDonePending: s.txSendDonePending + 1,
        recvArmed: earlyRecv,
        inUrbReply: false,
        wireCorrupted: s.wireCorrupted or raceCorrupt,
        lastOp: "req_import",
      },
    }
  }

  action txSendDone = {
    all {
      s.txSendDonePending > 0,
      if (s.repState == "DONE") {
        val remDone = s.txSendDonePending - 1
        s' = {
          ...s,
          replyType: "NONE",
          txBusy: remDone > 0,
          txSendDonePending: remDone,
          recvArmed: if (s.connected) true else s.recvArmed,
          lastOp: "tx_send_done_idle",
        }
      } else if (s.replyType == "IMPORT" and s.repState == "REPLY" and s.inUrbReply) {
        val remDone = s.txSendDonePending - 1
        s' = {
          ...s,
          repState: "PATH",
          txBusy: true,
          txSendDonePending: remDone + 1,
          wireCorrupted: true,
          lastOp: "tx_send_done_corrupt_path",
        }
      } else if (s.replyType == "DEVLIST" or s.replyType == "IMPORT") {
        val nextRep =
          if (s.repState == "REPLY") "PATH"
          else if (s.repState == "PATH") "BUSID"
          else "DONE"
        s' = {
          ...s,
          repState: nextRep,
          txBusy: true,
          txSendDonePending: s.txSendDonePending,
          lastOp: "tx_send_done_step",
        }
      } else {
        val remDone = s.txSendDonePending - 1
        s' = {
          ...s,
          txBusy: remDone > 0,
          txSendDonePending: remDone,
          lastOp: "tx_send_done_other",
        }
      }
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
      s.recvArmed,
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
        val txGen = if (s.epSnapLatched) s.snapGen else s.producerGen
        val snapBad = s.epInActive and txGen != s.submittedGen
        if (nextRemain == 0) {
          val remUrbs = s.queuedUrbs - 1
          s' = {
            ...s,
            replyType: if (MODE == "ret_submit_no_reply_tag") s.replyType else "RET_SUBMIT",
            repState: "REPLY",
            inUrbReply: true,
            queuedUrbs: remUrbs,
            committed: remUrbs > 0,
            urbTotalLen: if (remUrbs > 0) 2 else 0,
            urbRemain: if (remUrbs > 0) 2 else 0,
            epPending: false,
            epTransferSize: 0,
            epInActive: false,
            epSnapLatched: false,
            submittedGen: 0,
            urbBufOverflow: s.urbBufOverflow or overflow,
            snapCorrupted: s.snapCorrupted or snapBad,
            lastOp: "urb_completed",
          }
        } else {
          s' = {
            ...s,
            urbRemain: nextRemain,
            epPending: true,
            epTransferSize: chunk,
            urbBufOverflow: s.urbBufOverflow or overflow,
            snapCorrupted: s.snapCorrupted or snapBad,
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
      if (MODE == "disconnect_no_drain" or MODE == "tx_race_no_drain") {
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
          recvArmed: false,
          lastOp: "disconnect_start",
        }
      }
    }
  }

  action producerMutate = {
    all {
      s.connected,
      not(s.closing),
      s' = {
        ...s,
        producerGen: if (s.producerGen == 1) 2 else 1,
        lastOp: "producer_mutate",
      },
    }
  }

  action epTransferSend = {
    nondet sz = oneOf(Set(0, 1, 2))
    nondet bufNull = oneOf(Bool)
    nondet oom = oneOf(Bool)
    all {
      s.connected,
      not(s.closing),
      not(s.epPending),
      if (sz == 0) {
        s' = {
          ...s,
          epPending: true,
          epTransferSize: 0,
          epInActive: false,
          epSnapLatched: false,
          submittedGen: 0,
          snapNullMemcpyUb: s.snapNullMemcpyUb or (MODE == "snap_zero_memcpy" and bufNull),
          lastOp: "ep_transfer_send_zero",
        }
      } else if (bufNull) {
        s' = {
          ...s,
          snapNullMemcpyUb: s.snapNullMemcpyUb or (MODE == "snap_null_nonzero_ub"),
          lastOp: "ep_transfer_send_null_reject",
        }
      } else if (oom and sz > s.snapCap) {
        s' = {
          ...s,
          lastOp: "ep_transfer_send_oom",
        }
      } else if (MODE == "no_snapshot") {
        s' = {
          ...s,
          epPending: true,
          epTransferSize: sz,
          epInActive: true,
          epSnapLatched: false,
          submittedGen: s.producerGen,
          lastOp: "ep_transfer_send_nosnap",
        }
      } else {
        s' = {
          ...s,
          snapAlloc: true,
          snapCap: if (sz > s.snapCap) sz else s.snapCap,
          snapGen: s.producerGen,
          submittedGen: s.producerGen,
          epInActive: true,
          epSnapLatched: true,
          epPending: true,
          epTransferSize: sz,
          lastOp: "ep_transfer_send_snap",
        }
      }
    }
  }

  action resetDcd = {
    all {
      s.connected,
      not(s.closing),
      not(s.curUrbAlloc),
      not(s.inUrbReply),
      if (MODE == "reset_leak_snap") {
        s' = {
          ...s,
          epPending: false,
          epTransferSize: 0,
          epInActive: false,
          epSnapLatched: false,
          submittedGen: 0,
          snapLeakError: s.snapLeakError or s.snapAlloc,
          lastOp: "reset_leaked_snap",
        }
      } else {
        s' = {
          ...s,
          snapAlloc: false,
          snapCap: 0,
          snapGen: 0,
          epPending: false,
          epTransferSize: 0,
          epInActive: false,
          epSnapLatched: false,
          submittedGen: 0,
          lastOp: "reset_dcd",
        }
      }
    }
  }

  action sessionClosed = {
    all {
      s.closing,
      not(s.txBusy),
      s.txSendDonePending == 0,
      s' = {
        ...initState,
        epOobError: s.epOobError,
        urbBufOverflow: s.urbBufOverflow,
        divZeroError: s.divZeroError,
        unlinkGhostZero: s.unlinkGhostZero,
        uninitFreeError: s.uninitFreeError,
        wireCorrupted: s.wireCorrupted,
        snapCorrupted: s.snapCorrupted,
        snapNullMemcpyUb: s.snapNullMemcpyUb,
        snapLeakError: s.snapLeakError,
        lastOp: "session_closed",
      },
    }
  }

  action step = any {
    clientConnect,
    reqDevlist,
    reqImport,
    txSendDone,
    submitUrb,
    finishOutData,
    producerMutate,
    epTransferSend,
    dcdTransferChunk,
    unlinkUrb,
    resetDcd,
    clientDisconnect,
    sessionClosed,
  }

  val invTypeOK =
    Set("CMD", "DATA").contains(s.reqState)
    and Set("NONE", "DEVLIST", "IMPORT", "RET_SUBMIT").contains(s.replyType)
    and Set("DONE", "REPLY", "PATH", "BUSID", "DEV").contains(s.repState)
    and s.txSendDonePending >= 0 and s.txSendDonePending <= 2
    and s.queuedUrbs >= 0 and s.queuedUrbs <= MAX_URBS
    and s.urbRemain >= 0 and s.urbRemain <= 3
    and s.producerGen >= 1 and s.producerGen <= 2
    and s.snapCap >= 0 and s.snapCap <= 2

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

  val invNoWireCorruption =
    not(s.wireCorrupted)

  val invSnapIntegrity =
    not(s.snapCorrupted)

  val invNoNullMemcpyUb =
    not(s.snapNullMemcpyUb)

  val invNoSnapLeak =
    not(s.snapLeakError)

  val invDisconnectClean =
    (not(s.connected) and not(s.closing)) implies
      (s.queuedUrbs == 0 and not(s.curUrbAlloc) and not(s.epPending)
       and not(s.txBusy) and s.txSendDonePending == 0
       and s.replyType == "NONE" and s.repState == "DONE"
       and not(s.snapAlloc))

  val invAll =
    invTypeOK
    and invEpBoundsValid
    and invTransferSizeBounded
    and invNoDivByZero
    and invUnlinkNoGhostZero
    and invUnlinkReplyInited
    and invNoWireCorruption
    and invSnapIntegrity
    and invNoNullMemcpyUb
    and invNoSnapLeak
    and invDisconnectClean

  temporal propLiveness =
    (txSendDone.weakFair(vars)
      and finishOutData.weakFair(vars)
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

module vsf_usbip_dcd_mut_early_recv_command {
  import vsf_usbip_dcd_core(MODE = "early_recv_command").*
}

module vsf_usbip_dcd_mut_ret_submit_no_reply_tag {
  import vsf_usbip_dcd_core(MODE = "ret_submit_no_reply_tag").*
}

module vsf_usbip_dcd_mut_tx_race_no_drain {
  import vsf_usbip_dcd_core(MODE = "tx_race_no_drain").*
}

module vsf_usbip_dcd_mut_no_snapshot {
  import vsf_usbip_dcd_core(MODE = "no_snapshot").*
}

module vsf_usbip_dcd_mut_snap_zero_memcpy {
  import vsf_usbip_dcd_core(MODE = "snap_zero_memcpy").*
}

module vsf_usbip_dcd_mut_snap_null_nonzero_ub {
  import vsf_usbip_dcd_core(MODE = "snap_null_nonzero_ub").*
}

module vsf_usbip_dcd_mut_reset_leak_snap {
  import vsf_usbip_dcd_core(MODE = "reset_leak_snap").*
}
