// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbh_msc_mut_probe_dup_ep_dir", "vsf_usbh_msc_mut_error_crit_leak"], "entries": [{"id": "vsf_usbh_msc_base", "main": "vsf_usbh_msc", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbh_msc"}, {"id": "vsf_usbh_msc_mut_disconnect_leak_msc", "main": "vsf_usbh_msc_mut_disconnect_leak_msc", "expect": "violation", "invariants": ["invDisconnectClean"], "source": "vsf_usbh_msc"}, {"id": "vsf_usbh_msc_mut_get_max_lun_crit_leak", "main": "vsf_usbh_msc_mut_get_max_lun_crit_leak", "expect": "violation", "invariants": ["invEp0CritReleased"], "source": "vsf_usbh_msc (PR #407)"}, {"id": "vsf_usbh_msc_mut_csw_unchecked", "main": "vsf_usbh_msc_mut_csw_unchecked", "expect": "violation", "invariants": ["invCswValidated"], "source": "vsf_usbh_msc (PR #407)"}]}
module vsf_usbh_msc_core {
  const MODE: str

  pure val MAX_LUN_CAP = 2

  type UsbhMscState = {
    attached: bool,
    mscAllocated: bool,
    urbInAlloc: bool,
    urbOutAlloc: bool,
    ep0CritHeld: bool,
    initPhase: str,
    exposedLuns: int,
    botCritHeld: bool,
    botState: str,
    cmdDirIn: bool,
    cmdHasData: bool,
    cswValid: bool,
    acceptedBadCsw: bool,
    overDeletedLuns: bool,
    ep0CritLeaked: bool,
    lastOp: str,
  }

  var s: UsbhMscState
  val vars = s

  pure val detachedState: UsbhMscState = {
    attached: false,
    mscAllocated: false,
    urbInAlloc: false,
    urbOutAlloc: false,
    ep0CritHeld: false,
    initPhase: "DETACHED",
    exposedLuns: 0,
    botCritHeld: false,
    botState: "IDLE",
    cmdDirIn: true,
    cmdHasData: false,
    cswValid: true,
    acceptedBadCsw: false,
    overDeletedLuns: false,
    ep0CritLeaked: false,
    lastOp: "init",
  }

  action init = {
    s' = detachedState
  }

  action probe = {
    nondet bothSameDir = oneOf(Bool)
    all {
      not(s.attached),
      not(s.mscAllocated),
      if (bothSameDir and MODE != "probe_dup_ep_dir") {
        s' = { ...s, lastOp: "probe_reject_dup_dir" }
      } else {
        s' = {
          ...s,
          attached: true,
          mscAllocated: true,
          urbInAlloc: true,
          urbOutAlloc: not(bothSameDir),
          initPhase: "INIT_WAIT_EP0",
          exposedLuns: 0,
          botCritHeld: false,
          botState: "IDLE",
          lastOp: if (bothSameDir) "probe_accept_dup_dir" else "probe_ok",
        }
      }
    }
  }

  action startGetMaxLun = {
    nondet submitOk = oneOf(Bool)
    all {
      s.attached,
      s.initPhase == "INIT_WAIT_EP0",
      not(s.ep0CritHeld),
      if (submitOk) {
        s' = {
          ...s,
          ep0CritHeld: true,
          initPhase: "GET_MAX_LUN",
          lastOp: "get_max_lun_sent",
        }
      } else if (MODE == "get_max_lun_crit_leak") {
        s' = {
          ...s,
          ep0CritHeld: true,
          initPhase: "INIT_STUCK",
          ep0CritLeaked: true,
          lastOp: "get_max_lun_fail_leak",
        }
      } else {
        s' = {
          ...s,
          ep0CritHeld: false,
          initPhase: "READY",
          exposedLuns: 1,
          lastOp: "get_max_lun_fail_fallback",
        }
      }
    }
  }

  action finishGetMaxLun = {
    nondet luns = oneOf(Set(1, 2))
    all {
      s.attached,
      s.initPhase == "GET_MAX_LUN",
      s.ep0CritHeld,
      s' = {
        ...s,
        ep0CritHeld: false,
        initPhase: "READY",
        exposedLuns: luns,
        lastOp: "get_max_lun_done",
      },
    }
  }

  action startBotCmd = {
    nondet dirIn = oneOf(Bool)
    nondet hasData = oneOf(Bool)
    all {
      s.attached,
      s.initPhase == "READY",
      not(s.botCritHeld),
      s.botState == "IDLE",
      s' = {
        ...s,
        botCritHeld: true,
        botState: "COMMAND",
        cmdDirIn: dirIn,
        cmdHasData: hasData,
        cswValid: true,
        lastOp: "bot_cmd_start",
      },
    }
  }

  action completeCommand = {
    nondet urbOk = oneOf(Bool)
    all {
      s.attached,
      s.botState == "COMMAND",
      s.botCritHeld,
      if (not(urbOk)) {
        s' = {
          ...s,
          botCritHeld: MODE == "error_crit_leak",
          botState: "IDLE",
          lastOp: "bot_cmd_fail",
        }
      } else if (s.cmdHasData) {
        s' = {
          ...s,
          botState: "DATA",
          lastOp: "bot_cmd_to_data",
        }
      } else {
        s' = {
          ...s,
          botState: "REPLY",
          lastOp: "bot_cmd_to_reply",
        }
      }
    }
  }

  action completeData = {
    nondet urbOk = oneOf(Bool)
    all {
      s.attached,
      s.botState == "DATA",
      s.botCritHeld,
      if (urbOk) {
        s' = {
          ...s,
          botState: "REPLY",
          lastOp: "bot_data_ok",
        }
      } else {
        s' = {
          ...s,
          botState: "CLEAR_STALL",
          lastOp: "bot_data_stall",
        }
      }
    }
  }

  action completeClearStall = {
    nondet clearOk = oneOf(Bool)
    all {
      s.attached,
      s.botState == "CLEAR_STALL",
      s.botCritHeld,
      if (clearOk) {
        s' = {
          ...s,
          botState: "REPLY",
          lastOp: "bot_clear_stall_ok",
        }
      } else {
        s' = {
          ...s,
          botCritHeld: MODE == "error_crit_leak",
          botState: "IDLE",
          lastOp: "bot_clear_stall_fail",
        }
      }
    }
  }

  action completeReply = {
    nondet urbOk = oneOf(Bool)
    nondet sigTagOk = oneOf(Bool)
    nondet cswStatusOk = oneOf(Bool)
    all {
      s.attached,
      s.botState == "REPLY",
      s.botCritHeld,
      if (not(urbOk)) {
        s' = {
          ...s,
          botCritHeld: MODE == "error_crit_leak",
          botState: "IDLE",
          lastOp: "bot_reply_urb_fail",
        }
      } else if (not(sigTagOk) and MODE == "csw_unchecked" and cswStatusOk) {
        s' = {
          ...s,
          botCritHeld: false,
          botState: "IDLE",
          cswValid: false,
          acceptedBadCsw: true,
          lastOp: "bot_reply_bad_csw_accepted",
        }
      } else {
        s' = {
          ...s,
          botCritHeld: false,
          botState: "IDLE",
          cswValid: sigTagOk,
          lastOp: if (sigTagOk and cswStatusOk) "bot_reply_ok" else "bot_reply_err",
        }
      }
    }
  }

  action disconnect = {
    all {
      s.attached,
      if (MODE == "disconnect_leak_msc") {
        s' = {
          ...s,
          attached: false,
          mscAllocated: true,
          urbInAlloc: false,
          urbOutAlloc: false,
          ep0CritHeld: false,
          initPhase: "DETACHED",
          exposedLuns: 0,
          botCritHeld: false,
          botState: "IDLE",
          overDeletedLuns: s.exposedLuns < MAX_LUN_CAP,
          lastOp: "disconnect_leaked",
        }
      } else {
        s' = {
          ...detachedState,
          acceptedBadCsw: s.acceptedBadCsw,
          overDeletedLuns: s.overDeletedLuns,
          ep0CritLeaked: s.ep0CritLeaked,
          lastOp: "disconnect_clean",
        }
      }
    }
  }

  action step = any {
    probe,
    startGetMaxLun,
    finishGetMaxLun,
    startBotCmd,
    completeCommand,
    completeData,
    completeClearStall,
    completeReply,
    disconnect,
  }

  val invTypeOK =
    Set("DETACHED", "INIT_WAIT_EP0", "GET_MAX_LUN", "INIT_STUCK", "READY").contains(s.initPhase)
    and Set("IDLE", "COMMAND", "DATA", "CLEAR_STALL", "REPLY").contains(s.botState)
    and s.exposedLuns >= 0 and s.exposedLuns <= MAX_LUN_CAP

  val invEndpointsDistinct =
    s.attached implies (s.urbInAlloc and s.urbOutAlloc)

  val invEp0CritReleased =
    not(s.ep0CritLeaked)
    and ((s.initPhase == "READY" or s.initPhase == "DETACHED") implies not(s.ep0CritHeld))

  val invBotCritConsistent =
    (s.botState == "IDLE") implies not(s.botCritHeld)

  val invCswValidated =
    not(s.acceptedBadCsw)

  val invDisconnectClean =
    not(s.overDeletedLuns)
    and (not(s.attached) implies (not(s.mscAllocated) and not(s.urbInAlloc) and not(s.urbOutAlloc) and s.exposedLuns == 0))

  val invAll =
    invTypeOK
    and invEndpointsDistinct
    and invEp0CritReleased
    and invBotCritConsistent
    and invCswValidated
    and invDisconnectClean

  temporal propLiveness =
    (startGetMaxLun.weakFair(vars)
      and finishGetMaxLun.weakFair(vars)
      and completeCommand.weakFair(vars)
      and completeData.weakFair(vars)
      and completeClearStall.weakFair(vars)
      and completeReply.weakFair(vars))
    implies always(
      ((s.attached and s.initPhase != "READY") implies eventually(not(s.attached) or s.initPhase == "READY"))
      and ((s.attached and s.botState != "IDLE") implies eventually(not(s.attached) or s.botState == "IDLE"))
    )
}

module vsf_usbh_msc {
  import vsf_usbh_msc_core(MODE = "contract").*
}

module vsf_usbh_msc_mut_disconnect_leak_msc {
  import vsf_usbh_msc_core(MODE = "disconnect_leak_msc").*
}

module vsf_usbh_msc_mut_get_max_lun_crit_leak {
  import vsf_usbh_msc_core(MODE = "get_max_lun_crit_leak").*
}

module vsf_usbh_msc_mut_probe_dup_ep_dir {
  import vsf_usbh_msc_core(MODE = "probe_dup_ep_dir").*
}

module vsf_usbh_msc_mut_csw_unchecked {
  import vsf_usbh_msc_core(MODE = "csw_unchecked").*
}

module vsf_usbh_msc_mut_error_crit_leak {
  import vsf_usbh_msc_core(MODE = "error_crit_leak").*
}
