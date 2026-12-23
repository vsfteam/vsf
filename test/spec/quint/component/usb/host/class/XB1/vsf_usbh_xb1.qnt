// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbh_xb1_mut_pair_busy_assert", "vsf_usbh_xb1_mut_disconnect_leak"], "entries": [{"id": "vsf_usbh_xb1_contract", "main": "vsf_usbh_xb1", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbh_xb1"}, {"id": "vsf_usbh_xb1_mut_short_oob", "main": "vsf_usbh_xb1_mut_short_oob", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_xb1"}, {"id": "vsf_usbh_xb1_mut_home_loop", "main": "vsf_usbh_xb1_mut_home_loop", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_xb1 (PR #410)"}, {"id": "vsf_usbh_xb1_mut_err_resubmit", "main": "vsf_usbh_xb1_mut_err_resubmit", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_xb1 (PR #410)"}]}
module vsf_usbh_xb1_core {
  const MODE: str

  pure val PHASES = Set("detached", "probed", "running", "disconnected")
  pure val PKT_KINDS = Set("zero", "short1_0x20", "short_input", "pair_req", "home_btn", "input_full", "err_urb")

  type Xb1State = {
    phase: str,
    alloc: bool,
    onNewCalled: bool,
    ep0CritHeld: bool,
    inPending: bool,
    outIdle: bool,
    homePending: bool,
    started: bool,
    inputCount: int,
    outputDoneCount: int,
    ackSentCount: int,
    homeLoopErr: bool,
    outBusyAssertErr: bool,
    shortOobErr: bool,
    errResubmitErr: bool,
    disconnectLeakErr: bool,
    lastOp: str,
  }

  var st: Xb1State
  val vars = st

  action init = {
    st' = {
      phase: "detached",
      alloc: false,
      onNewCalled: false,
      ep0CritHeld: false,
      inPending: false,
      outIdle: false,
      homePending: false,
      started: false,
      inputCount: 0,
      outputDoneCount: 0,
      ackSentCount: 0,
      homeLoopErr: false,
      outBusyAssertErr: false,
      shortOobErr: false,
      errResubmitErr: false,
      disconnectLeakErr: false,
      lastOp: "none",
    }
  }

  action probe = {
    nondet ifsZero = oneOf(Bool)
    nondet hidOk = oneOf(Bool)
    all {
      st.phase == "detached" or st.phase == "disconnected",
      if (ifsZero and hidOk) {
        st' = {
          ...st,
          phase: "probed",
          alloc: true,
          onNewCalled: true,
          ep0CritHeld: true,
          inPending: false,
          outIdle: false,
          homePending: false,
          started: false,
          inputCount: 0,
          outputDoneCount: 0,
          ackSentCount: 0,
          lastOp: "probe_ok",
        }
      } else {
        st' = {
          ...st,
          phase: "detached",
          lastOp: "probe_skip",
        }
      }
    }
  }

  action edaInit = all {
    st.phase == "probed",
    st' = {
      ...st,
      phase: "running",
      ep0CritHeld: false,
      outIdle: true,
      inPending: true,
      lastOp: "eda_init",
    },
  }

  action recvInUrb = {
    nondet pkt = oneOf(PKT_KINDS)
    all {
      st.phase == "running",
      st.inPending,
      if (pkt == "err_urb") {
        val resubmit = MODE == "err_resubmit"
        st' = {
          ...st,
          inPending: resubmit,
          errResubmitErr: st.errResubmitErr or resubmit,
          lastOp: "in_err",
        }
      } else if (pkt == "zero" or pkt == "short_input") {
        st' = {
          ...st,
          inPending: true,
          lastOp: "in_short",
        }
      } else if (pkt == "short1_0x20") {
        st' = {
          ...st,
          inPending: true,
          shortOobErr: st.shortOobErr or (MODE == "short_oob"),
          lastOp: "in_short1",
        }
      } else if (pkt == "pair_req") {
        if (st.outIdle) {
          st' = {
            ...st,
            inPending: true,
            outIdle: false,
            started: true,
            lastOp: "in_pair_start",
          }
        } else {
          st' = {
            ...st,
            inPending: true,
            outBusyAssertErr: st.outBusyAssertErr or (MODE == "pair_busy_assert"),
            lastOp: "in_pair_busy",
          }
        }
      } else if (pkt == "home_btn") {
        if (st.outIdle) {
          val keepHome = MODE == "home_loop"
          st' = {
            ...st,
            inPending: true,
            outIdle: false,
            homePending: keepHome,
            ackSentCount: if (st.ackSentCount < 3) st.ackSentCount + 1 else st.ackSentCount,
            lastOp: "in_home_ack",
          }
        } else {
          st' = {
            ...st,
            inPending: true,
            homePending: true,
            lastOp: "in_home_defer",
          }
        }
      } else {
        st' = {
          ...st,
          inPending: true,
          inputCount: if (st.inputCount < 2) st.inputCount + 1 else st.inputCount,
          lastOp: "in_gamepad",
        }
      }
    }
  }

  action submitRumble = all {
    st.phase == "running",
    st.started,
    st.outIdle,
    not(st.homePending),
    st' = {
      ...st,
      outIdle: false,
      lastOp: "send_rumble",
    },
  }

  action completeOutUrb = all {
    st.phase == "running",
    not(st.outIdle),
    if (st.homePending) {
      val keepHome = MODE == "home_loop"
      val nextAck = if (st.ackSentCount < 3) st.ackSentCount + 1 else st.ackSentCount
      st' = {
        ...st,
        outIdle: false,
        homePending: keepHome,
        ackSentCount: nextAck,
        homeLoopErr: st.homeLoopErr or (keepHome and nextAck >= 2),
        lastOp: "out_ack_home",
      }
    } else {
      st' = {
        ...st,
        outIdle: true,
        outputDoneCount: if (st.outputDoneCount < 2) st.outputDoneCount + 1 else st.outputDoneCount,
        lastOp: "out_done",
      }
    },
  }

  action disconnect = all {
    st.phase == "probed" or st.phase == "running",
    val leak = MODE == "disconnect_leak"
    st' = {
      ...st,
      phase: "disconnected",
      alloc: leak,
      onNewCalled: false,
      ep0CritHeld: if (leak) st.ep0CritHeld else false,
      inPending: false,
      outIdle: false,
      homePending: false,
      started: false,
      disconnectLeakErr: st.disconnectLeakErr or leak,
      lastOp: "disconnect",
    },
  }

  action step = any {
    probe,
    edaInit,
    recvInUrb,
    submitRumble,
    completeOutUrb,
    disconnect,
  }

  val invNoErrors =
    not(st.homeLoopErr)
      and not(st.outBusyAssertErr)
      and not(st.shortOobErr)
      and not(st.errResubmitErr)
      and not(st.disconnectLeakErr)

  val invDisconnectedClean =
    (st.phase == "detached" or st.phase == "disconnected") implies (
      not(st.alloc)
        and not(st.onNewCalled)
        and not(st.ep0CritHeld)
        and not(st.inPending)
        and not(st.homePending)
    )

  val invRunningHasNoEp0Crit =
    (st.phase == "running") implies not(st.ep0CritHeld)

  val invHomeDeferredNeedsBusyOut =
    (st.phase == "running" and st.homePending) implies not(st.outIdle)

  val invAll =
    invNoErrors
      and invDisconnectedClean
      and invRunningHasNoEp0Crit
      and invHomeDeferredNeedsBusyOut

  val witnessGamepadAndRumble = st.phase == "running" and st.inputCount >= 1 and st.outputDoneCount >= 1
  val witnessHomeAcked = st.phase == "running" and st.ackSentCount >= 1 and not(st.homePending)

  temporal propOutCompletes =
    completeOutUrb.weakFair(vars) implies
      always(
        (st.phase == "running" and not(st.outIdle)) implies
          eventually(st.phase != "running" or st.outIdle or st.lastOp == "out_ack_home" or st.lastOp == "out_done")
      )

  temporal propHomeClears =
    completeOutUrb.weakFair(vars) implies
      always(
        (st.phase == "running" and st.homePending) implies
          eventually(st.phase != "running" or not(st.homePending) or st.lastOp == "out_ack_home")
      )
}

module vsf_usbh_xb1 {
  import vsf_usbh_xb1_core(MODE = "contract").*
}

module vsf_usbh_xb1_mut_home_loop {
  import vsf_usbh_xb1_core(MODE = "home_loop").*
}

module vsf_usbh_xb1_mut_pair_busy_assert {
  import vsf_usbh_xb1_core(MODE = "pair_busy_assert").*
}

module vsf_usbh_xb1_mut_short_oob {
  import vsf_usbh_xb1_core(MODE = "short_oob").*
}

module vsf_usbh_xb1_mut_err_resubmit {
  import vsf_usbh_xb1_core(MODE = "err_resubmit").*
}

module vsf_usbh_xb1_mut_disconnect_leak {
  import vsf_usbh_xb1_core(MODE = "disconnect_leak").*
}
