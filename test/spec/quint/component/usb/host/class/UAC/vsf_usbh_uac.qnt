// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbh_uac_mut_iso_complete_after_disconnect", "vsf_usbh_uac_mut_alt_mismatch_iso_submit", "vsf_usbh_uac_mut_stream_urb_leak"], "entries": [{"id": "vsf_usbh_uac_safety", "main": "vsf_usbh_uac", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbh_uac"}, {"id": "vsf_usbh_uac_mut_probe_total_len_underflow", "main": "vsf_usbh_uac_mut_probe_total_len_underflow", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_uac"}, {"id": "vsf_usbh_uac_mut_probe_non_ac_null_deref", "main": "vsf_usbh_uac_mut_probe_non_ac_null_deref", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_uac (PR #408)"}, {"id": "vsf_usbh_uac_mut_urb_mask_sizeof_bug", "main": "vsf_usbh_uac_mut_urb_mask_sizeof_bug", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_uac (PR #408)"}, {"id": "vsf_usbh_uac_mut_disconnect_crit_leak", "main": "vsf_usbh_uac_mut_disconnect_crit_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_uac (PR #408)"}, {"id": "vsf_usbh_uac_mut_req_fail_stuck", "main": "vsf_usbh_uac_mut_req_fail_stuck", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_uac (PR #408)"}]}
module vsf_usbh_uac_core {
  const MODE: str

  pure val PHASES = Set("detached", "ready", "disconnected")
  pure val STREAM_STATES = Set("idle", "connecting", "connected", "disconnecting", "reconnecting")
  pure val URB_STATES = Set("none", "idle", "in_flight", "freed")
  pure val EP0_OPS = Set("none", "set_alt1_in", "set_alt0_in", "set_alt1_out", "set_alt0_out", "ctrl_req")

  type UsbhUacState = {
    phase: str,
    uacAlloc: bool,
    onNewCalled: bool,
    ep0Busy: bool,
    ep0CritHeld: bool,
    ep0Op: str,
    reqPending: bool,
    inState: str,
    inAlt: int,
    inUrb0: str,
    inUrb1: str,
    outState: str,
    outAlt: int,
    outUrb0: str,
    outUrb1: str,
    probeUnderflowError: bool,
    probeNullDerefError: bool,
    urbMaskSizeofError: bool,
    disconnectCritLeakError: bool,
    reqFailStuckError: bool,
    isoCompleteNullError: bool,
    altMismatchSubmitError: bool,
    streamUrbLeakError: bool,
    lastOp: str,
  }

  var st: UsbhUacState
  val vars = st

  pure def freeUrb(u: str): str =
    if (u == "none") "none" else "freed"

  action init = {
    st' = {
      phase: "detached",
      uacAlloc: false,
      onNewCalled: false,
      ep0Busy: false,
      ep0CritHeld: false,
      ep0Op: "none",
      reqPending: false,
      inState: "idle",
      inAlt: 0,
      inUrb0: "none",
      inUrb1: "none",
      outState: "idle",
      outAlt: 0,
      outUrb0: "none",
      outUrb1: "none",
      probeUnderflowError: false,
      probeNullDerefError: false,
      urbMaskSizeofError: false,
      disconnectCritLeakError: false,
      reqFailStuckError: false,
      isoCompleteNullError: false,
      altMismatchSubmitError: false,
      streamUrbLeakError: false,
      lastOp: "init",
    }
  }

  pure def pickNextEp0Op(s: UsbhUacState): str =
    if (s.inState == "connecting") "set_alt1_in"
    else if (s.inState == "disconnecting" or s.inState == "reconnecting") "set_alt0_in"
    else if (s.outState == "connecting") "set_alt1_out"
    else if (s.outState == "disconnecting" or s.outState == "reconnecting") "set_alt0_out"
    else if (s.reqPending) "ctrl_req"
    else "none"

  pure def scheduleEp0(s: UsbhUacState, opTag: str): UsbhUacState = {
    val nextOp = pickNextEp0Op(s)
    if (nextOp == "none") {
      {
        ...s,
        ep0Busy: false,
        ep0CritHeld: false,
        ep0Op: "none",
        lastOp: opTag,
      }
    } else {
      {
        ...s,
        ep0Busy: true,
        ep0CritHeld: true,
        ep0Op: nextOp,
        lastOp: opTag,
      }
    }
  }

  action probe = all {
    st.phase == "detached" or st.phase == "disconnected",
    not(st.ep0CritHeld),
    nondet isAudioCtrl = oneOf(Bool)
    nondet totalLenOk = oneOf(Bool)
    nondet asDescOk = oneOf(Bool)
    if (not(isAudioCtrl)) {
      val bugNull = MODE == "probe_non_ac_null_deref"
      st' = {
        ...st,
        phase: "detached",
        uacAlloc: false,
        probeNullDerefError: st.probeNullDerefError or bugNull,
        lastOp: "probe_non_ac",
      }
    } else if (not(totalLenOk)) {
      val bugUnderflow = MODE == "probe_total_len_underflow"
      st' = {
        ...st,
        phase: "detached",
        uacAlloc: false,
        probeUnderflowError: st.probeUnderflowError or bugUnderflow,
        lastOp: "probe_bad_total_len",
      }
    } else if (not(asDescOk)) {
      st' = {
        ...st,
        phase: "detached",
        uacAlloc: false,
        lastOp: "probe_bad_as_desc",
      }
    } else {
      st' = {
        ...st,
        phase: "ready",
        uacAlloc: true,
        onNewCalled: true,
        ep0Busy: false,
        ep0CritHeld: false,
        ep0Op: "none",
        reqPending: false,
        inState: "idle",
        inAlt: 0,
        inUrb0: "none",
        inUrb1: "none",
        outState: "idle",
        outAlt: 0,
        outUrb0: "none",
        outUrb1: "none",
        lastOp: "probe_ok",
      }
    }
  }

  action connectInStream = all {
    st.phase == "ready",
    st.inState == "idle" or st.inState == "disconnecting",
    if (st.inState == "idle") {
      val s1 = { ...st, inState: "connecting" }
      st' = if (st.ep0Busy) { ...s1, lastOp: "connect_in_queued" } else scheduleEp0(s1, "connect_in_start")
    } else {
      st' = { ...st, inState: "reconnecting", lastOp: "reconnect_in_queued" }
    }
  }

  action disconnectInStream = all {
    st.phase == "ready",
    st.inState == "connected",
    val s1 = { ...st, inState: "disconnecting" }
    st' = if (st.ep0Busy) { ...s1, lastOp: "disconnect_in_queued" } else scheduleEp0(s1, "disconnect_in_start")
  }

  action connectOutStream = all {
    st.phase == "ready",
    st.outState == "idle" or st.outState == "disconnecting",
    if (st.outState == "idle") {
      val s1 = { ...st, outState: "connecting" }
      st' = if (st.ep0Busy) { ...s1, lastOp: "connect_out_queued" } else scheduleEp0(s1, "connect_out_start")
    } else {
      st' = { ...st, outState: "reconnecting", lastOp: "reconnect_out_queued" }
    }
  }

  action disconnectOutStream = all {
    st.phase == "ready",
    st.outState == "connected",
    val s1 = { ...st, outState: "disconnecting" }
    st' = if (st.ep0Busy) { ...s1, lastOp: "disconnect_out_queued" } else scheduleEp0(s1, "disconnect_out_start")
  }

  action submitCtrlReq = all {
    st.phase == "ready",
    not(st.reqPending),
    nondet submitOk = oneOf(Bool)
    if (submitOk) {
      val s1 = { ...st, reqPending: true }
      st' = if (st.ep0Busy) { ...s1, lastOp: "ctrl_req_queued" } else scheduleEp0(s1, "ctrl_req_start")
    } else if (MODE == "req_fail_stuck") {
      st' = {
        ...st,
        reqPending: true,
        reqFailStuckError: true,
        lastOp: "ctrl_req_fail_stuck_bug",
      }
    } else {
      st' = { ...st, lastOp: "ctrl_req_fail_clean" }
    }
  }

  action ep0Complete = all {
    st.phase == "ready",
    st.ep0Busy,
    st.ep0Op != "none",
    nondet statusOk = oneOf(Bool)
    if (st.ep0Op == "ctrl_req") {
      st' = scheduleEp0({ ...st, reqPending: false }, "ctrl_req_done")
    } else if (st.ep0Op == "set_alt1_in") {
      if (statusOk) {
        st' = scheduleEp0({
          ...st,
          inState: "connected",
          inAlt: 1,
          inUrb0: "idle",
          inUrb1: "idle",
        }, "set_alt1_in_ok")
      } else {
        st' = scheduleEp0({
          ...st,
          inState: "idle",
          inAlt: 0,
          inUrb0: freeUrb(st.inUrb0),
          inUrb1: freeUrb(st.inUrb1),
        }, "set_alt1_in_err")
      }
    } else if (st.ep0Op == "set_alt0_in") {
      val leakUrb = MODE == "stream_urb_leak"
      val nextInState = if (st.inState == "reconnecting") "connecting" else "idle"
      st' = scheduleEp0({
        ...st,
        inState: nextInState,
        inAlt: 0,
        inUrb0: if (leakUrb) "idle" else freeUrb(st.inUrb0),
        inUrb1: if (leakUrb) "idle" else freeUrb(st.inUrb1),
        streamUrbLeakError: st.streamUrbLeakError or leakUrb,
      }, "set_alt0_in_done")
    } else if (st.ep0Op == "set_alt1_out") {
      if (statusOk) {
        st' = scheduleEp0({
          ...st,
          outState: "connected",
          outAlt: 1,
          outUrb0: "idle",
          outUrb1: "idle",
        }, "set_alt1_out_ok")
      } else {
        st' = scheduleEp0({
          ...st,
          outState: "idle",
          outAlt: 0,
          outUrb0: freeUrb(st.outUrb0),
          outUrb1: freeUrb(st.outUrb1),
        }, "set_alt1_out_err")
      }
    } else {
      val leakUrb = MODE == "stream_urb_leak"
      val nextOutState = if (st.outState == "reconnecting") "connecting" else "idle"
      st' = scheduleEp0({
        ...st,
        outState: nextOutState,
        outAlt: 0,
        outUrb0: if (leakUrb) "idle" else freeUrb(st.outUrb0),
        outUrb1: if (leakUrb) "idle" else freeUrb(st.outUrb1),
        streamUrbLeakError: st.streamUrbLeakError or leakUrb,
      }, "set_alt0_out_done")
    }
  }

  action submitIsoIn = all {
    st.phase == "ready",
    (st.inState == "connected" and st.inAlt == 1 and (st.inUrb0 == "idle" or st.inUrb1 == "idle"))
      or (MODE == "alt_mismatch_iso_submit" and st.inAlt == 0),
    if (st.inAlt == 0) {
      st' = {
        ...st,
        altMismatchSubmitError: true,
        lastOp: "iso_in_alt0_bug",
      }
    } else if (st.inUrb0 == "idle") {
      st' = { ...st, inUrb0: "in_flight", lastOp: "iso_in_submit_0" }
    } else if (MODE == "urb_mask_sizeof_bug") {
      st' = {
        ...st,
        urbMaskSizeofError: true,
        lastOp: "iso_in_urb1_masked_bug",
      }
    } else {
      st' = { ...st, inUrb1: "in_flight", lastOp: "iso_in_submit_1" }
    }
  }

  action completeIsoIn = all {
    st.phase == "ready",
    st.inUrb0 == "in_flight" or st.inUrb1 == "in_flight",
    nondet slot = oneOf(Set(0, 1))
    nondet hasBuf = oneOf(Bool)
    all {
      if (slot == 0) st.inUrb0 == "in_flight" else st.inUrb1 == "in_flight",
      if (st.inState != "connected") {
        val nullBug = MODE == "iso_complete_after_disconnect"
        st' = {
          ...st,
          inUrb0: if (slot == 0) "idle" else st.inUrb0,
          inUrb1: if (slot == 1) "idle" else st.inUrb1,
          isoCompleteNullError: st.isoCompleteNullError or nullBug,
          lastOp: "iso_in_complete_stopping",
        }
      } else {
        val nextS = if (hasBuf) "in_flight" else "idle"
        st' = {
          ...st,
          inUrb0: if (slot == 0) nextS else st.inUrb0,
          inUrb1: if (slot == 1) nextS else st.inUrb1,
          lastOp: if (hasBuf) "iso_in_resubmit" else "iso_in_stop",
        }
      }
    }
  }

  action submitIsoOut = all {
    st.phase == "ready",
    st.outState == "connected",
    st.outAlt == 1,
    st.outUrb0 == "idle" or st.outUrb1 == "idle",
    if (st.outUrb0 == "idle") {
      st' = { ...st, outUrb0: "in_flight", lastOp: "iso_out_submit_0" }
    } else if (MODE == "urb_mask_sizeof_bug") {
      st' = {
        ...st,
        urbMaskSizeofError: true,
        lastOp: "iso_out_urb1_masked_bug",
      }
    } else {
      st' = { ...st, outUrb1: "in_flight", lastOp: "iso_out_submit_1" }
    }
  }

  action completeIsoOut = all {
    st.phase == "ready",
    st.outUrb0 == "in_flight" or st.outUrb1 == "in_flight",
    nondet slot = oneOf(Set(0, 1))
    all {
      if (slot == 0) st.outUrb0 == "in_flight" else st.outUrb1 == "in_flight",
      if (st.outState != "connected") {
        val nullBug = MODE == "iso_complete_after_disconnect"
        st' = {
          ...st,
          outUrb0: if (slot == 0) "idle" else st.outUrb0,
          outUrb1: if (slot == 1) "idle" else st.outUrb1,
          isoCompleteNullError: st.isoCompleteNullError or nullBug,
          lastOp: "iso_out_complete_stopping",
        }
      } else {
        st' = {
          ...st,
          lastOp: "iso_out_keep_running",
        }
      }
    }
  }

  action disconnect = all {
    st.uacAlloc,
    val critLeak = (MODE == "disconnect_crit_leak") and st.ep0CritHeld
    st' = {
      ...st,
      phase: "disconnected",
      uacAlloc: false,
      onNewCalled: false,
      ep0Busy: false,
      ep0CritHeld: if (critLeak) true else false,
      ep0Op: "none",
      reqPending: false,
      inState: "idle",
      inAlt: 0,
      inUrb0: freeUrb(st.inUrb0),
      inUrb1: freeUrb(st.inUrb1),
      outState: "idle",
      outAlt: 0,
      outUrb0: freeUrb(st.outUrb0),
      outUrb1: freeUrb(st.outUrb1),
      disconnectCritLeakError: st.disconnectCritLeakError or critLeak,
      lastOp: "uac_disconnect",
    }
  }

  action step = any {
    probe,
    connectInStream,
    disconnectInStream,
    connectOutStream,
    disconnectOutStream,
    submitCtrlReq,
    ep0Complete,
    submitIsoIn,
    completeIsoIn,
    submitIsoOut,
    completeIsoOut,
    disconnect,
  }

  val invTypeOK = all {
    st.phase.in(PHASES),
    st.inState.in(STREAM_STATES),
    st.outState.in(STREAM_STATES),
    st.inAlt.in(Set(0, 1)),
    st.outAlt.in(Set(0, 1)),
    st.inUrb0.in(URB_STATES),
    st.inUrb1.in(URB_STATES),
    st.outUrb0.in(URB_STATES),
    st.outUrb1.in(URB_STATES),
    st.ep0Op.in(EP0_OPS),
  }

  val invNoErrors = all {
    not(st.probeUnderflowError),
    not(st.probeNullDerefError),
    not(st.urbMaskSizeofError),
    not(st.disconnectCritLeakError),
    not(st.reqFailStuckError),
    not(st.isoCompleteNullError),
    not(st.altMismatchSubmitError),
    not(st.streamUrbLeakError),
  }

  val invResourceConsistency = all {
    (st.phase == "detached" or st.phase == "disconnected") implies (
      not(st.uacAlloc)
      and not(st.onNewCalled)
      and not(st.ep0Busy)
      and not(st.ep0CritHeld)
      and st.ep0Op == "none"
      and not(st.reqPending)
      and st.inAlt == 0
      and st.outAlt == 0
      and st.inUrb0 != "in_flight"
      and st.inUrb1 != "in_flight"
      and st.outUrb0 != "in_flight"
      and st.outUrb1 != "in_flight"
    ),
    (st.phase == "ready") implies (
      st.uacAlloc
      and st.onNewCalled
      and (st.ep0Busy == st.ep0CritHeld)
      and ((st.inAlt == 0) implies (st.inUrb0.in(Set("none", "freed")) and st.inUrb1.in(Set("none", "freed"))))
      and ((st.outAlt == 0) implies (st.outUrb0.in(Set("none", "freed")) and st.outUrb1.in(Set("none", "freed"))))
    ),
  }

  val invAll = all {
    invTypeOK,
    invNoErrors,
    invResourceConsistency,
  }

  temporal propInStreamTransitionCompletes =
    ep0Complete.weakFair(vars) implies
      (always(
        (st.phase == "ready" and st.inState == "connecting") implies
          eventually(st.inState != "connecting")
      ) and always(
        (st.phase == "ready" and st.inState == "disconnecting") implies
          eventually(st.inState != "disconnecting")
      ))

  temporal propDisconnectReclaims =
    disconnect.weakFair(vars) implies
      always(
        st.uacAlloc implies
          eventually(st.phase == "disconnected" and not(st.uacAlloc) and not(st.ep0CritHeld))
      )
}

module vsf_usbh_uac {
  import vsf_usbh_uac_core(MODE = "contract").*
}

module vsf_usbh_uac_mut_probe_total_len_underflow {
  import vsf_usbh_uac_core(MODE = "probe_total_len_underflow").*
}

module vsf_usbh_uac_mut_probe_non_ac_null_deref {
  import vsf_usbh_uac_core(MODE = "probe_non_ac_null_deref").*
}

module vsf_usbh_uac_mut_urb_mask_sizeof_bug {
  import vsf_usbh_uac_core(MODE = "urb_mask_sizeof_bug").*
}

module vsf_usbh_uac_mut_disconnect_crit_leak {
  import vsf_usbh_uac_core(MODE = "disconnect_crit_leak").*
}

module vsf_usbh_uac_mut_req_fail_stuck {
  import vsf_usbh_uac_core(MODE = "req_fail_stuck").*
}

module vsf_usbh_uac_mut_iso_complete_after_disconnect {
  import vsf_usbh_uac_core(MODE = "iso_complete_after_disconnect").*
}

module vsf_usbh_uac_mut_alt_mismatch_iso_submit {
  import vsf_usbh_uac_core(MODE = "alt_mismatch_iso_submit").*
}

module vsf_usbh_uac_mut_stream_urb_leak {
  import vsf_usbh_uac_core(MODE = "stream_urb_leak").*
}
