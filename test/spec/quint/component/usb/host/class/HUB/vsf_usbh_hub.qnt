// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbh_hub_mut_fail_sync_loop", "vsf_usbh_hub_mut_cascade_child_leak", "vsf_usbh_hub_mut_desc_len_overflow"], "entries": [{"id": "vsf_usbh_hub_safety", "main": "vsf_usbh_hub", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbh_hub"}, {"id": "vsf_usbh_hub_mut_getdev_null_deref", "main": "vsf_usbh_hub_mut_getdev_null_deref", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_hub"}, {"id": "vsf_usbh_hub_mut_shadow_dev_clear_enable", "main": "vsf_usbh_hub_mut_shadow_dev_clear_enable", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_hub"}, {"id": "vsf_usbh_hub_mut_overcurrent_wrong_mask", "main": "vsf_usbh_hub_mut_overcurrent_wrong_mask", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_hub"}, {"id": "vsf_usbh_hub_mut_reset_retry_stall", "main": "vsf_usbh_hub_mut_reset_retry_stall", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_hub"}, {"id": "vsf_usbh_hub_mut_ep0_crit_leak", "main": "vsf_usbh_hub_mut_ep0_crit_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_hub"}]}
module vsf_usbh_hub_core {
  const MODE: str

  pure val PHASES = Set(
    "detached",
    "probed",
    "enum_desc_len",
    "enum_desc",
    "enum_power",
    "enum_power_wait",
    "scan_get_status",
    "scan_clear_change",
    "scan_delay_rescan",
    "scan_wait_next",
    "conn_clear_c_conn",
    "conn_debounce",
    "conn_clear_enable",
    "reset_set",
    "reset_wait",
    "reset_clear",
    "reset_clear_wait",
    "reset_get_status",
    "reset_retry_wait",
    "conn_reset_stable",
    "disconnected"
  )

  pure val CHILD_STATES = Set("none", "attached", "subhub")
  pure val PORTS = Set(1, 2)

  type UsbhHubState = {
    phase: str,
    hubAlloc: bool,
    ep0CritHeld: bool,
    timerArmed: bool,
    urbInFlight: bool,
    isRunning: bool,
    isChildConnecting: bool,
    devNewBusy: bool,
    intPollPending: bool,
    curPort: int,
    retry: int,
    child1: str,
    child2: str,
    resetMask: Set[int],
    overcurrentBit: bool,
    errBudget: int,
    getdevNullDerefError: bool,
    shadowDevClearEnableError: bool,
    overcurrentMaskError: bool,
    resetRetryStallError: bool,
    ep0CritLeakError: bool,
    failLoopError: bool,
    cascadeLeakError: bool,
    descLenOverflowError: bool,
    lastOp: str,
  }

  var st: UsbhHubState
  val vars = st

  pure def getChild(s: UsbhHubState, p: int): str =
    if (p == 1) s.child1 else s.child2

  pure def setChild(s: UsbhHubState, p: int, v: str): UsbhHubState =
    if (p == 1) { ...s, child1: v } else { ...s, child2: v }

  pure def hasAnyChild(s: UsbhHubState): bool =
    s.child1 != "none" or s.child2 != "none"

  action init = {
    st' = {
      phase: "detached",
      hubAlloc: false,
      ep0CritHeld: false,
      timerArmed: false,
      urbInFlight: false,
      isRunning: false,
      isChildConnecting: false,
      devNewBusy: false,
      intPollPending: false,
      curPort: 0,
      retry: 0,
      child1: "none",
      child2: "none",
      resetMask: Set(),
      overcurrentBit: false,
      errBudget: 0,
      getdevNullDerefError: false,
      shadowDevClearEnableError: false,
      overcurrentMaskError: false,
      resetRetryStallError: false,
      ep0CritLeakError: false,
      failLoopError: false,
      cascadeLeakError: false,
      descLenOverflowError: false,
      lastOp: "init",
    }
  }

  pure def doDisconnect(s: UsbhHubState, op: str): UsbhHubState = {
    val leakCrit = (MODE == "ep0_crit_leak") and s.ep0CritHeld
    val leakCascade = (MODE == "cascade_child_leak") and hasAnyChild(s)
    {
      ...s,
      phase: "disconnected",
      hubAlloc: false,
      ep0CritHeld: if (leakCrit) true else false,
      timerArmed: false,
      urbInFlight: false,
      isRunning: false,
      isChildConnecting: false,
      devNewBusy: false,
      intPollPending: false,
      curPort: 0,
      retry: 0,
      child1: if (leakCascade) s.child1 else "none",
      child2: if (leakCascade) s.child2 else "none",
      resetMask: Set(),
      overcurrentBit: false,
      errBudget: 0,
      ep0CritLeakError: s.ep0CritLeakError or leakCrit,
      cascadeLeakError: s.cascadeLeakError or leakCascade,
      lastOp: op,
    }
  }

  action probe = all {
    st.phase == "detached" or st.phase == "disconnected",
    not(st.ep0CritHeld),
    nondet epValid = oneOf(Bool)
    nondet allocOk = oneOf(Bool)
    if (epValid and allocOk) {
      st' = {
        ...st,
        phase: "probed",
        hubAlloc: true,
        ep0CritHeld: false,
        timerArmed: false,
        urbInFlight: false,
        isRunning: false,
        isChildConnecting: false,
        devNewBusy: false,
        intPollPending: false,
        curPort: 0,
        retry: 0,
        child1: "none",
        child2: "none",
        resetMask: Set(),
        overcurrentBit: false,
        errBudget: 0,
        lastOp: "probe_ok",
      }
    } else {
      st' = {
        ...st,
        phase: "detached",
        hubAlloc: false,
        ep0CritHeld: false,
        timerArmed: false,
        urbInFlight: false,
        isRunning: false,
        curPort: 0,
        lastOp: "probe_reject",
      }
    }
  }

  action enumStart = all {
    st.phase == "probed",
    nondet submitOk = oneOf(Bool)
    if (submitOk) {
      st' = {
        ...st,
        phase: "enum_desc_len",
        ep0CritHeld: true,
        urbInFlight: true,
        lastOp: "enum_desc_len_submit",
      }
    } else {
      st' = doDisconnect({ ...st, ep0CritHeld: true }, "enum_start_fail")
    }
  }

  action enumDescLenComplete = all {
    st.phase == "enum_desc_len",
    st.urbInFlight,
    nondet statusOk = oneOf(Bool)
    nondet descLenOk = oneOf(Bool)
    if (not(statusOk)) {
      st' = doDisconnect(st, "enum_desc_len_err")
    } else if (not(descLenOk)) {
      if (MODE == "desc_len_overflow") {
        st' = {
          ...st,
          phase: "enum_desc",
          urbInFlight: true,
          descLenOverflowError: true,
          lastOp: "enum_desc_len_overflow",
        }
      } else {
        st' = doDisconnect(st, "enum_desc_len_invalid")
      }
    } else {
      st' = {
        ...st,
        phase: "enum_desc",
        urbInFlight: true,
        lastOp: "enum_desc_submit",
      }
    }
  }

  action enumDescComplete = all {
    st.phase == "enum_desc",
    st.urbInFlight,
    nondet statusOk = oneOf(Bool)
    if (not(statusOk)) {
      st' = doDisconnect(st, "enum_desc_err")
    } else {
      st' = {
        ...st,
        phase: "enum_power",
        urbInFlight: true,
        curPort: 1,
        lastOp: "enum_power_submit",
      }
    }
  }

  action enumPowerComplete = all {
    st.phase == "enum_power",
    st.urbInFlight,
    nondet statusOk = oneOf(Bool)
    if (not(statusOk)) {
      st' = doDisconnect(st, "enum_power_err")
    } else {
      st' = {
        ...st,
        phase: "enum_power_wait",
        urbInFlight: false,
        timerArmed: true,
        lastOp: "enum_power_wait",
      }
    }
  }

  action enumPowerTimer = all {
    st.phase == "enum_power_wait",
    st.timerArmed,
    if (st.curPort < 2) {
      st' = {
        ...st,
        phase: "enum_power",
        timerArmed: false,
        urbInFlight: true,
        curPort: st.curPort + 1,
        lastOp: "enum_power_next",
      }
    } else {
      st' = {
        ...st,
        phase: "scan_get_status",
        timerArmed: false,
        urbInFlight: true,
        isRunning: true,
        curPort: 1,
        lastOp: "enum_done_scan_start",
      }
    }
  }

  action scanGetStatusComplete = all {
    st.phase == "scan_get_status",
    st.urbInFlight,
    nondet outcome = oneOf(Set("no_change", "c_conn", "c_overcurrent", "c_other", "urb_err"))
    if (outcome == "urb_err") {
      if (MODE == "fail_sync_loop") {
        st' = {
          ...st,
          failLoopError: true,
          lastOp: "scan_fail_sync_loop",
        }
      } else if (st.errBudget < 1) {
        st' = {
          ...st,
          phase: "scan_wait_next",
          urbInFlight: false,
          timerArmed: true,
          isChildConnecting: false,
          errBudget: st.errBudget + 1,
          lastOp: "scan_err_backoff",
        }
      } else {
        st' = doDisconnect(st, "scan_err_disconnect")
      }
    } else if (outcome == "c_conn") {
      st' = {
        ...st,
        phase: "conn_clear_c_conn",
        urbInFlight: true,
        errBudget: 0,
        lastOp: "scan_c_conn",
      }
    } else if (outcome == "c_overcurrent") {
      st' = {
        ...st,
        phase: "scan_clear_change",
        urbInFlight: true,
        overcurrentBit: true,
        errBudget: 0,
        lastOp: "scan_c_overcurrent",
      }
    } else if (outcome == "c_other") {
      st' = {
        ...st,
        phase: "scan_clear_change",
        urbInFlight: true,
        overcurrentBit: false,
        errBudget: 0,
        lastOp: "scan_c_other",
      }
    } else if (st.devNewBusy) {
      st' = {
        ...st,
        phase: "scan_delay_rescan",
        urbInFlight: false,
        timerArmed: true,
        lastOp: "scan_delay_dev_new",
      }
    } else if (st.curPort < 2) {
      val nextPort = st.curPort + 1
      if (st.resetMask.contains(nextPort)) {
        st' = {
          ...st,
          phase: "reset_set",
          curPort: nextPort,
          retry: 0,
          urbInFlight: true,
          lastOp: "scan_to_reset_next",
        }
      } else {
        st' = {
          ...st,
          phase: "scan_get_status",
          curPort: nextPort,
          urbInFlight: true,
          lastOp: "scan_next_port",
        }
      }
    } else if (st.intPollPending) {
      val p1Reset = st.resetMask.contains(1)
      st' = {
        ...st,
        phase: if (p1Reset) "reset_set" else "scan_get_status",
        curPort: 1,
        retry: 0,
        intPollPending: false,
        urbInFlight: true,
        lastOp: "scan_immediate_next_round",
      }
    } else {
      st' = {
        ...st,
        phase: "scan_wait_next",
        urbInFlight: false,
        timerArmed: true,
        lastOp: "scan_wait_next_round",
      }
    }
  }

  action scanClearChangeComplete = all {
    st.phase == "scan_clear_change",
    st.urbInFlight,
    if (st.overcurrentBit and MODE == "overcurrent_wrong_mask") {
      st' = {
        ...st,
        phase: "scan_clear_change",
        urbInFlight: true,
        overcurrentBit: true,
        overcurrentMaskError: true,
        lastOp: "overcurrent_loop_bug",
      }
    } else {
      st' = {
        ...st,
        phase: "scan_get_status",
        urbInFlight: true,
        overcurrentBit: false,
        lastOp: "scan_change_cleared",
      }
    }
  }

  action scanDelayTimer = all {
    st.phase == "scan_delay_rescan",
    st.timerArmed,
    st' = {
      ...st,
      phase: "scan_get_status",
      timerArmed: false,
      urbInFlight: true,
      devNewBusy: false,
      lastOp: "scan_rescan_port",
    }
  }

  action scanWaitNextTimerOrWake = all {
    st.phase == "scan_wait_next",
    st.timerArmed,
    val p1Reset = st.resetMask.contains(1)
    st' = {
      ...st,
      phase: if (p1Reset) "reset_set" else "scan_get_status",
      timerArmed: false,
      urbInFlight: true,
      curPort: 1,
      retry: 0,
      intPollPending: false,
      lastOp: "scan_round_start",
    }
  }

  action connClearCConnComplete = all {
    st.phase == "conn_clear_c_conn",
    st.urbInFlight,
    nondet portConnected = oneOf(Bool)
    nondet portEnabled = oneOf(Bool)
    if (not(portConnected)) {
      val noChildren = not(hasAnyChild(st))
      val bugGetdev = (MODE == "getdev_null_deref") and noChildren
      val bugShadow = (MODE == "shadow_dev_clear_enable") and portEnabled
      val sCleared = setChild(st, st.curPort, "none")
      if (portEnabled) {
        st' = {
          ...sCleared,
          phase: "conn_clear_enable",
          urbInFlight: true,
          resetMask: st.resetMask.exclude(Set(st.curPort)),
          getdevNullDerefError: st.getdevNullDerefError or bugGetdev,
          shadowDevClearEnableError: st.shadowDevClearEnableError or bugShadow,
          lastOp: "conn_removed_clear_enable",
        }
      } else {
        st' = {
          ...sCleared,
          phase: "scan_get_status",
          urbInFlight: true,
          resetMask: st.resetMask.exclude(Set(st.curPort)),
          getdevNullDerefError: st.getdevNullDerefError or bugGetdev,
          lastOp: "conn_removed_rescan",
        }
      }
    } else {
      st' = {
        ...st,
        phase: "conn_debounce",
        urbInFlight: false,
        timerArmed: true,
        isChildConnecting: true,
        lastOp: "conn_debounce_start",
      }
    }
  }

  action connClearEnableComplete = all {
    st.phase == "conn_clear_enable",
    st.urbInFlight,
    st' = {
      ...st,
      phase: "scan_get_status",
      urbInFlight: true,
      lastOp: "conn_enable_cleared",
    }
  }

  action connDebounceTimer = all {
    st.phase == "conn_debounce",
    st.timerArmed,
    st' = {
      ...st,
      phase: "reset_set",
      timerArmed: false,
      urbInFlight: true,
      retry: 0,
      lastOp: "conn_debounce_to_reset",
    }
  }

  action resetSetComplete = all {
    st.phase == "reset_set",
    st.urbInFlight,
    st' = {
      ...st,
      phase: "reset_wait",
      urbInFlight: false,
      timerArmed: true,
      lastOp: "reset_wait_20ms",
    }
  }

  action resetWaitTimer = all {
    st.phase == "reset_wait",
    st.timerArmed,
    st' = {
      ...st,
      phase: "reset_clear",
      timerArmed: false,
      urbInFlight: true,
      lastOp: "reset_clear_c_reset",
    }
  }

  action resetClearComplete = all {
    st.phase == "reset_clear",
    st.urbInFlight,
    st' = {
      ...st,
      phase: "reset_clear_wait",
      urbInFlight: false,
      timerArmed: true,
      lastOp: "reset_clear_wait_20ms",
    }
  }

  action resetClearWaitTimer = all {
    st.phase == "reset_clear_wait",
    st.timerArmed,
    st' = {
      ...st,
      phase: "reset_get_status",
      timerArmed: false,
      urbInFlight: true,
      lastOp: "reset_get_status",
    }
  }

  action resetGetStatusComplete = all {
    st.phase == "reset_get_status",
    st.urbInFlight,
    nondet portEnabled = oneOf(Bool)
    if (portEnabled) {
      val nextMask = st.resetMask.exclude(Set(st.curPort))
      if (st.isChildConnecting) {
        st' = {
          ...st,
          phase: "conn_reset_stable",
          urbInFlight: false,
          timerArmed: true,
          resetMask: nextMask,
          retry: 0,
          lastOp: "reset_ok_connecting",
        }
      } else {
        st' = {
          ...st,
          phase: "scan_get_status",
          urbInFlight: true,
          resetMask: nextMask,
          retry: 0,
          lastOp: "reset_ok_scanning",
        }
      }
    } else if (st.retry >= 3) {
      if (MODE == "reset_retry_stall") {
        st' = {
          ...st,
          phase: "reset_retry_wait",
          urbInFlight: false,
          timerArmed: false,
          resetRetryStallError: true,
          lastOp: "reset_retry_stall_bug",
        }
      } else {
        st' = {
          ...st,
          phase: "scan_get_status",
          urbInFlight: true,
          isChildConnecting: false,
          resetMask: st.resetMask.exclude(Set(st.curPort)),
          retry: 0,
          lastOp: "reset_retry_exhausted",
        }
      }
    } else {
      st' = {
        ...st,
        phase: "reset_retry_wait",
        urbInFlight: false,
        timerArmed: true,
        retry: st.retry + 1,
        lastOp: "reset_retry_wait",
      }
    }
  }

  action resetRetryTimer = all {
    st.phase == "reset_retry_wait",
    st.timerArmed,
    st' = {
      ...st,
      phase: "reset_set",
      timerArmed: false,
      urbInFlight: true,
      lastOp: "reset_retry_submit",
    }
  }

  action connResetStableTimer = all {
    st.phase == "conn_reset_stable",
    st.timerArmed,
    nondet childKind = oneOf(Set("attached", "subhub"))
    val sWithChild = setChild(st, st.curPort, childKind)
    st' = {
      ...sWithChild,
      phase: "scan_get_status",
      timerArmed: false,
      urbInFlight: true,
      isChildConnecting: false,
      devNewBusy: true,
      lastOp: "conn_new_device",
    }
  }

  action requestResetDev = all {
    st.isRunning,
    nondet p = oneOf(PORTS)
    all {
      getChild(st, p) != "none",
      not(st.resetMask.contains(p)),
      st' = {
        ...st,
        resetMask: st.resetMask.union(Set(p)),
        intPollPending: if (st.phase == "scan_wait_next") false else true,
        lastOp: "request_reset_dev",
      }
    }
  }

  action intEpStatusChange = all {
    st.isRunning,
    not(st.intPollPending),
    st' = {
      ...st,
      intPollPending: true,
      lastOp: "int_ep_status_change",
    }
  }

  action disconnect = all {
    st.hubAlloc,
    st' = doDisconnect(st, "hub_disconnect"),
  }

  action step = any {
    probe,
    enumStart,
    enumDescLenComplete,
    enumDescComplete,
    enumPowerComplete,
    enumPowerTimer,
    scanGetStatusComplete,
    scanClearChangeComplete,
    scanDelayTimer,
    scanWaitNextTimerOrWake,
    connClearCConnComplete,
    connClearEnableComplete,
    connDebounceTimer,
    resetSetComplete,
    resetWaitTimer,
    resetClearComplete,
    resetClearWaitTimer,
    resetGetStatusComplete,
    resetRetryTimer,
    connResetStableTimer,
    requestResetDev,
    intEpStatusChange,
    disconnect,
  }

  val invTypeOK = all {
    st.phase.in(PHASES),
    st.child1.in(CHILD_STATES),
    st.child2.in(CHILD_STATES),
    st.curPort >= 0 and st.curPort <= 2,
    st.retry >= 0 and st.retry <= 3,
    st.resetMask.subseteq(PORTS),
    st.errBudget >= 0 and st.errBudget <= 1,
  }

  val invNoErrors = all {
    not(st.getdevNullDerefError),
    not(st.shadowDevClearEnableError),
    not(st.overcurrentMaskError),
    not(st.resetRetryStallError),
    not(st.ep0CritLeakError),
    not(st.failLoopError),
    not(st.cascadeLeakError),
    not(st.descLenOverflowError),
  }

  val invResourceConsistency = all {
    (st.phase == "detached" or st.phase == "disconnected") implies (
      not(st.hubAlloc)
      and not(st.ep0CritHeld)
      and not(st.timerArmed)
      and not(st.urbInFlight)
      and not(st.isRunning)
      and not(st.isChildConnecting)
      and st.child1 == "none"
      and st.child2 == "none"
      and st.resetMask == Set()
    ),
    (st.phase == "probed") implies (
      st.hubAlloc and not(st.ep0CritHeld) and not(st.timerArmed) and not(st.urbInFlight)
    ),
    st.isRunning implies (st.hubAlloc and st.ep0CritHeld and st.curPort.in(PORTS)),
  }

  val invActiveExclusivity =
    not(st.timerArmed and st.urbInFlight)

  val invResetNoDeadlock =
    (st.phase == "reset_retry_wait") implies st.timerArmed

  val invAll = all {
    invTypeOK,
    invNoErrors,
    invResourceConsistency,
    invActiveExclusivity,
    invResetNoDeadlock,
  }

  temporal propEnumCompletes =
    (enumStart.weakFair(vars)
      and enumDescLenComplete.weakFair(vars)
      and enumDescComplete.weakFair(vars)
      and enumPowerComplete.weakFair(vars)
      and enumPowerTimer.weakFair(vars)) implies
      always(
        st.phase.in(Set("probed", "enum_desc_len", "enum_desc", "enum_power", "enum_power_wait")) implies
          eventually(st.isRunning or st.phase == "disconnected")
      )

  temporal propResetTerminates =
    (resetSetComplete.weakFair(vars)
      and resetWaitTimer.weakFair(vars)
      and resetClearComplete.weakFair(vars)
      and resetClearWaitTimer.weakFair(vars)
      and resetGetStatusComplete.weakFair(vars)
      and resetRetryTimer.weakFair(vars)) implies
      always(
        st.phase.in(Set("reset_set", "reset_wait", "reset_clear", "reset_clear_wait", "reset_get_status", "reset_retry_wait")) implies
          eventually(
            not(st.phase.in(Set("reset_set", "reset_wait", "reset_clear", "reset_clear_wait", "reset_get_status", "reset_retry_wait")))
          )
      )

  temporal propDisconnectReclaims =
    disconnect.weakFair(vars) implies
      always(
        st.hubAlloc implies
          eventually(st.phase == "disconnected" and not(st.hubAlloc) and not(st.ep0CritHeld) and st.child1 == "none" and st.child2 == "none")
      )
}

module vsf_usbh_hub {
  import vsf_usbh_hub_core(MODE = "contract").*
}

module vsf_usbh_hub_mut_getdev_null_deref {
  import vsf_usbh_hub_core(MODE = "getdev_null_deref").*
}

module vsf_usbh_hub_mut_shadow_dev_clear_enable {
  import vsf_usbh_hub_core(MODE = "shadow_dev_clear_enable").*
}

module vsf_usbh_hub_mut_overcurrent_wrong_mask {
  import vsf_usbh_hub_core(MODE = "overcurrent_wrong_mask").*
}

module vsf_usbh_hub_mut_reset_retry_stall {
  import vsf_usbh_hub_core(MODE = "reset_retry_stall").*
}

module vsf_usbh_hub_mut_ep0_crit_leak {
  import vsf_usbh_hub_core(MODE = "ep0_crit_leak").*
}

module vsf_usbh_hub_mut_fail_sync_loop {
  import vsf_usbh_hub_core(MODE = "fail_sync_loop").*
}

module vsf_usbh_hub_mut_cascade_child_leak {
  import vsf_usbh_hub_core(MODE = "cascade_child_leak").*
}

module vsf_usbh_hub_mut_desc_len_overflow {
  import vsf_usbh_hub_core(MODE = "desc_len_overflow").*
}
