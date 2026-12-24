// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbh_bthci_mut_cmd_reentry_race"], "entries": [{"id": "vsf_usbh_bthci_safety", "main": "vsf_usbh_bthci", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbh_bthci"}, {"id": "vsf_usbh_bthci_mut_probe_free_null_dev", "main": "vsf_usbh_bthci_mut_probe_free_null_dev", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci"}, {"id": "vsf_usbh_bthci_mut_iso_attr_unmasked", "main": "vsf_usbh_bthci_mut_iso_attr_unmasked", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci (PR #405)"}, {"id": "vsf_usbh_bthci_mut_disconnect_crit_leak", "main": "vsf_usbh_bthci_mut_disconnect_crit_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci (PR #405)"}, {"id": "vsf_usbh_bthci_mut_cmd_fail_leak", "main": "vsf_usbh_bthci_mut_cmd_fail_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci (PR #405)"}, {"id": "vsf_usbh_bthci_mut_acl_fail_busy_leak", "main": "vsf_usbh_bthci_mut_acl_fail_busy_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci (PR #405)"}, {"id": "vsf_usbh_bthci_mut_init_evt_fail_silent", "main": "vsf_usbh_bthci_mut_init_evt_fail_silent", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci (PR #405)"}, {"id": "vsf_usbh_bthci_mut_cmd_stale_ep0_urb", "main": "vsf_usbh_bthci_mut_cmd_stale_ep0_urb", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_bthci (PR #405)"}]}
module vsf_usbh_bthci_core {
  const MODE: str

  pure val PHASES = Set(
    "detached",
    "probed",
    "initing",
    "ready",
    "disconnected"
  )

  pure val URB_STATES = Set("none", "idle", "in_flight", "freed")

  type UsbhBthciState = {
    phase: str,
    bthciAlloc: bool,
    onNewCalled: bool,
    ep0CritHeld: bool,
    ep0ClaimedByCmd: bool,
    ep0UrbGen: int,
    cmdUrbGen: int,
    evtIn: str,
    aclIn1: str,
    aclIn2: str,
    scoSupported: bool,
    scoIn: str,
    cmdOut: str,
    aclOut1: str,
    aclOut2: str,
    scoOut: str,
    probeNullDevError: bool,
    cmdFailLeakError: bool,
    aclBusyLeakError: bool,
    disconnectCritLeakError: bool,
    initSilentStuckError: bool,
    isoAttrMissError: bool,
    staleEp0DropError: bool,
    cmdReentryError: bool,
    lastOp: str,
  }

  var st: UsbhBthciState
  val vars = st

  action init = {
    st' = {
      phase: "detached",
      bthciAlloc: false,
      onNewCalled: false,
      ep0CritHeld: false,
      ep0ClaimedByCmd: false,
      ep0UrbGen: 0,
      cmdUrbGen: 0,
      evtIn: "none",
      aclIn1: "none",
      aclIn2: "none",
      scoSupported: false,
      scoIn: "none",
      cmdOut: "none",
      aclOut1: "none",
      aclOut2: "none",
      scoOut: "none",
      probeNullDevError: false,
      cmdFailLeakError: false,
      aclBusyLeakError: false,
      disconnectCritLeakError: false,
      initSilentStuckError: false,
      isoAttrMissError: false,
      staleEp0DropError: false,
      cmdReentryError: false,
      lastOp: "init",
    }
  }

  pure def freeUrb(u: str): str =
    if (u == "none") "none" else "freed"

  pure def doDisconnect(s: UsbhBthciState, op: str): UsbhBthciState = {
    val critLeak = (MODE == "disconnect_crit_leak") and s.ep0CritHeld
    {
      ...s,
      phase: "disconnected",
      bthciAlloc: false,
      onNewCalled: false,
      ep0CritHeld: if (critLeak) true else false,
      ep0ClaimedByCmd: false,
      evtIn: freeUrb(s.evtIn),
      aclIn1: freeUrb(s.aclIn1),
      aclIn2: freeUrb(s.aclIn2),
      scoSupported: false,
      scoIn: freeUrb(s.scoIn),
      cmdOut: "none",
      aclOut1: freeUrb(s.aclOut1),
      aclOut2: freeUrb(s.aclOut2),
      scoOut: freeUrb(s.scoOut),
      disconnectCritLeakError: s.disconnectCritLeakError or critLeak,
      lastOp: op,
    }
  }

  action probe = all {
    st.phase == "detached" or st.phase == "disconnected",
    not(st.ep0CritHeld),
    nondet ifsZero = oneOf(Bool)
    nondet descValid = oneOf(Bool)
    nondet hasIsoSyncBits = oneOf(Bool)
    if (not(ifsZero)) {
      st' = {
        ...st,
        phase: "detached",
        bthciAlloc: false,
        lastOp: "probe_skip_ifs",
      }
    } else if (not(descValid)) {
      val bugNull = MODE == "probe_free_null_dev"
      st' = {
        ...st,
        phase: "detached",
        bthciAlloc: false,
        probeNullDevError: st.probeNullDevError or bugNull,
        lastOp: "probe_bad_desc",
      }
    } else {
      val bugIso = (MODE == "iso_attr_unmasked") and hasIsoSyncBits
      st' = {
        ...st,
        phase: "probed",
        bthciAlloc: true,
        onNewCalled: false,
        ep0CritHeld: false,
        ep0ClaimedByCmd: false,
        ep0UrbGen: 0,
        cmdUrbGen: 0,
        evtIn: "none",
        aclIn1: "none",
        aclIn2: "none",
        scoSupported: not(bugIso),
        scoIn: "none",
        cmdOut: "idle",
        aclOut1: "none",
        aclOut2: "none",
        scoOut: "none",
        isoAttrMissError: st.isoAttrMissError or bugIso,
        lastOp: "probe_ok",
      }
    }
  }

  action initStart = all {
    st.phase == "probed",
    nondet submitOk = oneOf(Bool)
    if (submitOk) {
      st' = {
        ...st,
        phase: "initing",
        ep0CritHeld: true,
        lastOp: "init_set_ifs_submit",
      }
    } else {
      st' = doDisconnect({ ...st, ep0CritHeld: true }, "init_set_ifs_fail")
    }
  }

  action initComplete = all {
    st.phase == "initing",
    nondet setIfsOk = oneOf(Bool)
    nondet evtSubmitOk = oneOf(Bool)
    if (not(setIfsOk)) {
      st' = doDisconnect({ ...st, ep0CritHeld: false }, "init_set_ifs_err")
    } else if (not(evtSubmitOk)) {
      if (MODE == "init_evt_fail_silent") {
        st' = {
          ...st,
          phase: "ready",
          ep0CritHeld: false,
          onNewCalled: false,
          evtIn: "idle",
          initSilentStuckError: true,
          lastOp: "init_evt_fail_silent_bug",
        }
      } else {
        st' = doDisconnect({ ...st, ep0CritHeld: false }, "init_evt_fail_remove")
      }
    } else {
      st' = {
        ...st,
        phase: "ready",
        ep0CritHeld: false,
        onNewCalled: true,
        evtIn: "in_flight",
        aclIn1: "in_flight",
        aclIn2: "in_flight",
        scoIn: if (st.scoSupported) "in_flight" else "none",
        lastOp: "init_ready",
      }
    }
  }

  action sendCmd = all {
    st.phase == "ready",
    st.onNewCalled,
    (st.cmdOut == "idle" and not(st.ep0ClaimedByCmd) and not(st.ep0CritHeld))
      or (MODE == "cmd_reentry_race" and st.cmdOut == "in_flight"),
    nondet submitOk = oneOf(Bool)
    nondet ep0Realloc = oneOf(Bool)
    val reentryBug = (MODE == "cmd_reentry_race") and st.ep0ClaimedByCmd
    val nextEp0Gen = if (ep0Realloc and st.ep0UrbGen == 0) 1 else st.ep0UrbGen
    if (submitOk) {
      st' = {
        ...st,
        ep0CritHeld: true,
        ep0ClaimedByCmd: true,
        cmdOut: "in_flight",
        ep0UrbGen: nextEp0Gen,
        cmdReentryError: st.cmdReentryError or reentryBug,
        lastOp: "cmd_submit_ok",
      }
    } else if (MODE == "cmd_fail_leak") {
      st' = {
        ...st,
        ep0CritHeld: true,
        ep0ClaimedByCmd: true,
        cmdOut: "in_flight",
        cmdFailLeakError: true,
        lastOp: "cmd_submit_fail_leak",
      }
    } else {
      st' = {
        ...st,
        ep0CritHeld: false,
        ep0ClaimedByCmd: false,
        cmdOut: "idle",
        lastOp: "cmd_submit_fail_clean",
      }
    }
  }

  action completeCmd = all {
    st.phase == "ready",
    st.cmdOut == "in_flight",
    not(st.cmdFailLeakError),
    if (st.ep0UrbGen != st.cmdUrbGen and MODE == "cmd_stale_ep0_urb") {
      st' = {
        ...st,
        staleEp0DropError: true,
        lastOp: "cmd_stale_drop_bug",
      }
    } else {
      st' = {
        ...st,
        ep0CritHeld: false,
        ep0ClaimedByCmd: false,
        cmdOut: "idle",
        cmdUrbGen: st.ep0UrbGen,
        lastOp: "cmd_complete",
      }
    }
  }

  action sendAclOut = all {
    st.phase == "ready",
    st.onNewCalled,
    st.aclOut1 != "in_flight" or st.aclOut2 != "in_flight",
    nondet submitOk = oneOf(Bool)
    val useSlot1 = st.aclOut1 != "in_flight"
    if (submitOk) {
      st' = {
        ...st,
        aclOut1: if (useSlot1) "in_flight" else st.aclOut1,
        aclOut2: if (not(useSlot1)) "in_flight" else st.aclOut2,
        lastOp: "acl_out_submit_ok",
      }
    } else if (MODE == "acl_fail_busy_leak") {
      st' = {
        ...st,
        aclOut1: if (useSlot1) "in_flight" else st.aclOut1,
        aclOut2: if (not(useSlot1)) "in_flight" else st.aclOut2,
        aclBusyLeakError: true,
        lastOp: "acl_out_fail_leak",
      }
    } else {
      st' = {
        ...st,
        aclOut1: if (useSlot1 and st.aclOut1 == "none") "idle" else st.aclOut1,
        aclOut2: if (not(useSlot1) and st.aclOut2 == "none") "idle" else st.aclOut2,
        lastOp: "acl_out_fail_clean",
      }
    }
  }

  action completeAclOut1 = all {
    st.phase == "ready",
    st.aclOut1 == "in_flight",
    not(st.aclBusyLeakError),
    st' = {
      ...st,
      aclOut1: "idle",
      lastOp: "acl_out1_complete",
    }
  }

  action completeAclOut2 = all {
    st.phase == "ready",
    st.aclOut2 == "in_flight",
    not(st.aclBusyLeakError),
    st' = {
      ...st,
      aclOut2: "idle",
      lastOp: "acl_out2_complete",
    }
  }

  action sendScoOut = all {
    st.phase == "ready",
    st.onNewCalled,
    st.scoSupported,
    st.scoOut != "in_flight",
    nondet submitOk = oneOf(Bool)
    st' = {
      ...st,
      scoOut: if (submitOk) "in_flight" else (if (st.scoOut == "none") "idle" else st.scoOut),
      lastOp: if (submitOk) "sco_out_submit_ok" else "sco_out_submit_fail",
    }
  }

  action completeScoOut = all {
    st.phase == "ready",
    st.scoOut == "in_flight",
    st' = {
      ...st,
      scoOut: "idle",
      lastOp: "sco_out_complete",
    }
  }

  action completeInUrb = all {
    st.phase == "ready",
    st.onNewCalled,
    st.evtIn == "in_flight" or st.aclIn1 == "in_flight" or st.aclIn2 == "in_flight" or st.scoIn == "in_flight",
    nondet ch = oneOf(Set("evt", "acl1", "acl2", "sco"))
    nondet resubmitOk = oneOf(Bool)
    all {
      (ch == "evt" implies st.evtIn == "in_flight")
        and (ch == "acl1" implies st.aclIn1 == "in_flight")
        and (ch == "acl2" implies st.aclIn2 == "in_flight")
        and (ch == "sco" implies st.scoIn == "in_flight"),
      if (resubmitOk) {
        st' = { ...st, lastOp: "in_complete_resubmit" }
      } else {
        st' = doDisconnect(st, "in_resubmit_fail_disconnect")
      }
    }
  }

  action disconnect = all {
    st.bthciAlloc,
    st' = doDisconnect(st, "bthci_disconnect"),
  }

  action step = any {
    probe,
    initStart,
    initComplete,
    sendCmd,
    completeCmd,
    sendAclOut,
    completeAclOut1,
    completeAclOut2,
    sendScoOut,
    completeScoOut,
    completeInUrb,
    disconnect,
  }

  val invTypeOK = all {
    st.phase.in(PHASES),
    st.evtIn.in(URB_STATES),
    st.aclIn1.in(URB_STATES),
    st.aclIn2.in(URB_STATES),
    st.scoIn.in(URB_STATES),
    st.cmdOut.in(URB_STATES),
    st.aclOut1.in(URB_STATES),
    st.aclOut2.in(URB_STATES),
    st.scoOut.in(URB_STATES),
    st.ep0UrbGen.in(Set(0, 1)),
    st.cmdUrbGen.in(Set(0, 1)),
  }

  val invNoErrors = all {
    not(st.probeNullDevError),
    not(st.cmdFailLeakError),
    not(st.aclBusyLeakError),
    not(st.disconnectCritLeakError),
    not(st.initSilentStuckError),
    not(st.isoAttrMissError),
    not(st.staleEp0DropError),
    not(st.cmdReentryError),
  }

  val invResourceConsistency = all {
    (st.phase == "detached" or st.phase == "disconnected") implies (
      not(st.bthciAlloc)
      and not(st.onNewCalled)
      and not(st.ep0CritHeld)
      and not(st.ep0ClaimedByCmd)
      and st.evtIn != "in_flight"
      and st.aclIn1 != "in_flight"
      and st.aclIn2 != "in_flight"
      and st.scoIn != "in_flight"
      and st.cmdOut != "in_flight"
      and st.aclOut1 != "in_flight"
      and st.aclOut2 != "in_flight"
      and st.scoOut != "in_flight"
    ),
    (st.phase == "initing") implies (st.bthciAlloc and st.ep0CritHeld and not(st.onNewCalled)),
    (st.phase == "ready") implies (
      st.bthciAlloc
      and st.onNewCalled
      and st.evtIn == "in_flight"
      and (st.ep0CritHeld == st.ep0ClaimedByCmd)
      and (st.ep0ClaimedByCmd == (st.cmdOut == "in_flight"))
    ),
  }

  val invAll = all {
    invTypeOK,
    invNoErrors,
    invResourceConsistency,
  }

  temporal propInitCompletes =
    (initStart.weakFair(vars) and initComplete.weakFair(vars)) implies
      always(
        st.phase.in(Set("probed", "initing")) implies
          eventually(st.phase == "ready" or st.phase == "disconnected")
      )

  temporal propCmdCompletes =
    completeCmd.weakFair(vars) implies
      always(
        (st.phase == "ready" and st.cmdOut == "in_flight") implies
          eventually(st.cmdOut != "in_flight" and not(st.ep0CritHeld))
      )

  temporal propAclOutCompletes =
    (completeAclOut1.weakFair(vars) and completeAclOut2.weakFair(vars)) implies
      (always(
        (st.phase == "ready" and st.aclOut1 == "in_flight") implies
          eventually(st.aclOut1 != "in_flight")
      ) and always(
        (st.phase == "ready" and st.aclOut2 == "in_flight") implies
          eventually(st.aclOut2 != "in_flight")
      ))

  temporal propDisconnectReclaims =
    disconnect.weakFair(vars) implies
      always(
        st.bthciAlloc implies
          eventually(st.phase == "disconnected" and not(st.bthciAlloc) and not(st.ep0CritHeld))
      )
}

module vsf_usbh_bthci {
  import vsf_usbh_bthci_core(MODE = "contract").*
}

module vsf_usbh_bthci_mut_probe_free_null_dev {
  import vsf_usbh_bthci_core(MODE = "probe_free_null_dev").*
}

module vsf_usbh_bthci_mut_cmd_fail_leak {
  import vsf_usbh_bthci_core(MODE = "cmd_fail_leak").*
}

module vsf_usbh_bthci_mut_acl_fail_busy_leak {
  import vsf_usbh_bthci_core(MODE = "acl_fail_busy_leak").*
}

module vsf_usbh_bthci_mut_disconnect_crit_leak {
  import vsf_usbh_bthci_core(MODE = "disconnect_crit_leak").*
}

module vsf_usbh_bthci_mut_init_evt_fail_silent {
  import vsf_usbh_bthci_core(MODE = "init_evt_fail_silent").*
}

module vsf_usbh_bthci_mut_iso_attr_unmasked {
  import vsf_usbh_bthci_core(MODE = "iso_attr_unmasked").*
}

module vsf_usbh_bthci_mut_cmd_stale_ep0_urb {
  import vsf_usbh_bthci_core(MODE = "cmd_stale_ep0_urb").*
}

module vsf_usbh_bthci_mut_cmd_reentry_race {
  import vsf_usbh_bthci_core(MODE = "cmd_reentry_race").*
}
