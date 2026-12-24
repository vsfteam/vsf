// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_gamepad_hid_base", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §USBH Gamepad HID (XB360/NSPro)"}, {"id": "vsf_usbh_gamepad_hid_inductive", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "init": "initInductive", "invariants": ["invAll"], "source": "test/spec/quint/README.md §USBH Gamepad HID (XB360/NSPro)"}, {"id": "vsf_usbh_gamepad_hid_mut_nspro_short_pkt", "main": "vsf_usbh_gamepad_mut_nspro_short_pkt", "expect": "violation", "invariants": ["invNoShortPacketRead"], "source": "test/spec/quint/README.md §USBH Gamepad HID 变异反例"}, {"id": "vsf_usbh_gamepad_hid_mut_out_race", "main": "vsf_usbh_gamepad_mut_out_race", "expect": "violation", "invariants": ["invOutConcurrencySafe"], "source": "test/spec/quint/README.md §USBH Gamepad HID 变异反例"}, {"id": "vsf_usbh_gamepad_hid_mut_resubmit_on_err", "main": "vsf_usbh_gamepad_mut_resubmit_on_err", "expect": "violation", "invariants": ["invNoResubmitOnError"], "source": "test/spec/quint/README.md §USBH Gamepad HID 变异反例"}, {"id": "vsf_usbh_gamepad_hid_mut_xb360_ep0_leak", "main": "vsf_usbh_gamepad_mut_xb360_ep0_leak", "expect": "violation", "invariants": ["invEp0ResourcesClean"], "source": "test/spec/quint/README.md §USBH Gamepad HID 变异反例"}, {"id": "vsf_usbh_gamepad_hid_mut_nspro_bad_handshake", "main": "vsf_usbh_gamepad_mut_nspro_bad_handshake", "expect": "violation", "invariants": ["invHandshakeOrder"], "source": "test/spec/quint/README.md §USBH Gamepad HID 变异反例"}, {"id": "vsf_usbh_gamepad_hid_live_handshake_or_abort", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "temporal": "propHandshakeOrAbort", "source": "test/spec/quint/README.md §USBH Gamepad HID 活性"}, {"id": "vsf_usbh_gamepad_hid_live_out_completes", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "temporal": "propOutCompletes", "source": "test/spec/quint/README.md §USBH Gamepad HID 活性"}, {"id": "vsf_usbh_gamepad_hid_live_in_deliver_or_stop", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "temporal": "propInDeliverOrStop", "source": "test/spec/quint/README.md §USBH Gamepad HID 活性"}, {"id": "vsf_usbh_gamepad_hid_live_disconnect_reclaims", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "temporal": "propDisconnectReclaims", "source": "test/spec/quint/README.md §USBH Gamepad HID 活性"}, {"id": "vsf_usbh_gamepad_hid_wit_xb360_report_ok", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessXb360ReportOk"], "source": "test/spec/quint/README.md §USBH Gamepad HID 可达性"}, {"id": "vsf_usbh_gamepad_hid_wit_nspro_handshake_ready", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessNsproHandshakeReady"], "source": "test/spec/quint/README.md §USBH Gamepad HID 可达性"}, {"id": "vsf_usbh_gamepad_hid_wit_nspro_handshake_timeout", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessNsproHandshakeTimeout"], "source": "test/spec/quint/README.md §USBH Gamepad HID 可达性"}, {"id": "vsf_usbh_gamepad_hid_wit_out_feedback_done", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessOutFeedbackDone"], "source": "test/spec/quint/README.md §USBH Gamepad HID 可达性"}, {"id": "vsf_usbh_gamepad_hid_wit_disconnect_inflight", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessDisconnectInFlight"], "source": "test/spec/quint/README.md §USBH Gamepad HID 可达性"}, {"id": "vsf_usbh_gamepad_hid_wit_short_packet_dropped", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessShortPacketDropped"], "source": "test/spec/quint/README.md §USBH Gamepad HID 可达性"}, {"id": "vsf_usbh_gamepad_hid_mut_xb360_stuck_second_poll", "main": "vsf_usbh_gamepad_mut_xb360_stuck_second_poll", "expect": "violation", "temporal": "propInDeliverOrStop", "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_mut_nspro_stuck_second_poll", "main": "vsf_usbh_gamepad_mut_nspro_stuck_second_poll", "expect": "violation", "temporal": "propInDeliverOrStop", "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_wit_xb360_two_polls", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessXb360TwoConsecutivePollsDone"], "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_wit_nspro_two_polls", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessNsproTwoConsecutivePollsDone"], "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_wit_disconnect_second_poll_distinct", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessDisconnectSecondPollDistinct"], "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_live_nspro_silent_terminates", "main": "vsf_usbh_gamepad_hid", "expect": "pass", "temporal": "propNsproSilentHandshakeTerminates", "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_wit_nspro_silent_handshake", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessNsproSilentHandshake"], "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_wit_nspro_silent_timeout", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessNsproSilentTimeout"], "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_wit_nspro_silent_app_cancel", "main": "vsf_usbh_gamepad_hid", "expect": "violation", "invariants": ["noWitnessNsproSilentAppCancel"], "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_mut_nspro_no_deadline", "main": "vsf_usbh_gamepad_mut_nspro_no_deadline", "expect": "violation", "temporal": "propNsproSilentHandshakeTerminates", "source": "VSF spec vsf_usbh_gamepad_hid"}, {"id": "vsf_usbh_gamepad_hid_mut_nspro_no_timeout", "main": "vsf_usbh_gamepad_mut_nspro_no_timeout", "expect": "violation", "temporal": "propNsproSilentHandshakeTerminates", "source": "VSF spec vsf_usbh_gamepad_hid"}]}
module vsf_usbh_gamepad_hid_core {
  const MODE: str

  pure val DEV_KINDS = Set("none", "xb360", "nspro")
  pure val PHASES = Set(
    "detached",
    "probe_ep0",
    "nspro_get_info",
    "nspro_baud",
    "nspro_handshake",
    "nspro_hid_only",
    "ready",
    "disconnected"
  )
  pure val NSPRO_HANDSHAKE_PHASES = Set(
    "nspro_get_info",
    "nspro_baud",
    "nspro_handshake",
    "nspro_hid_only"
  )
  pure val ACTIVE_PHASES = Set(
    "probe_ep0",
    "nspro_get_info",
    "nspro_baud",
    "nspro_handshake",
    "nspro_hid_only",
    "ready"
  )
  pure val URB_STATES = Set("none", "idle", "in_flight", "freed")
  pure val OUT_OWNERS = Set("none", "init", "user")
  pure val IN_GENS = Set(0, 1, 2)
  pure val IN_GEN_STATES = Set("none", "pending", "ok", "err", "disconnected")

  type GamepadHidState = {
    devKind: str,
    phase: str,
    alloc: bool,
    onNewCalled: bool,
    ep0CritHeld: bool,
    ep0BufHeld: bool,
    inUrb: str,
    outUrb: str,
    outIdle: bool,
    outOwner: str,
    macValid: bool,
    nsproDeadlineArmed: bool,
    nsproPeerSilent: bool,
    inGen: int,
    inGen1: str,
    inGen2: str,
    shortReadError: bool,
    outRaceError: bool,
    resubmitError: bool,
    ep0LeakError: bool,
    handshakeOrderError: bool,
    lastOp: str,
  }

  var st: GamepadHidState
  val vars = st

  action init = {
    st' = {
      devKind: "none",
      phase: "detached",
      alloc: false,
      onNewCalled: false,
      ep0CritHeld: false,
      ep0BufHeld: false,
      inUrb: "none",
      outUrb: "none",
      outIdle: false,
      outOwner: "none",
      macValid: false,
      nsproDeadlineArmed: false,
      nsproPeerSilent: false,
      inGen: 0,
      inGen1: "none",
      inGen2: "none",
      shortReadError: false,
      outRaceError: false,
      resubmitError: false,
      ep0LeakError: false,
      handshakeOrderError: false,
      lastOp: "none",
    }
  }

  pure def doDisconnect(s: GamepadHidState, op: str): GamepadHidState = {
    {
      ...s,
      devKind: "none",
      phase: "disconnected",
      alloc: false,
      onNewCalled: false,
      ep0CritHeld: false,
      ep0BufHeld: false,
      inUrb: if (s.inUrb == "none") "none" else "freed",
      outUrb: if (s.outUrb == "none") "none" else "freed",
      outIdle: false,
      outOwner: "none",
      macValid: false,
      nsproDeadlineArmed: false,
      nsproPeerSilent: false,
      inGen1: if (s.inGen1 == "pending") "disconnected" else s.inGen1,
      inGen2: if (s.inGen2 == "pending") "disconnected" else s.inGen2,
      lastOp: op,
    }
  }

  action probe = all {
    st.phase == "detached" or st.phase == "disconnected",
    nondet kind = oneOf(Set("xb360", "nspro"))
    nondet ifsMatch = oneOf(Bool)
    nondet allocOk = oneOf(Bool)
    if (ifsMatch and allocOk) {
      st' = {
        ...st,
        devKind: kind,
        phase: "probe_ep0",
        alloc: true,
        onNewCalled: true,
        ep0CritHeld: true,
        ep0BufHeld: true,
        inUrb: "none",
        outUrb: "none",
        outIdle: false,
        outOwner: "none",
        macValid: false,
        nsproDeadlineArmed: false,
        nsproPeerSilent: false,
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastOp: "probe_ok",
      }
    } else {
      st' = {
        ...st,
        devKind: "none",
        phase: "detached",
        alloc: false,
        onNewCalled: false,
        ep0CritHeld: false,
        ep0BufHeld: false,
        inUrb: "none",
        outUrb: "none",
        outIdle: false,
        outOwner: "none",
        macValid: false,
        nsproDeadlineArmed: false,
        nsproPeerSilent: false,
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastOp: "probe_reject",
      }
    }
  }

  action ep0InitComplete = all {
    st.phase == "probe_ep0",
    nondet ep0Ok = oneOf(Bool)
    nondet inSubmitOk = oneOf(Bool)
    nondet outSubmitOk = oneOf(Bool)
    if (not(ep0Ok)) {
      st' = doDisconnect(st, "ep0_err_abort")
    } else if (st.devKind == "xb360") {
      val leakBuf = MODE == "xb360_ep0_leak"
      if (not(inSubmitOk)) {
        st' = {
          ...doDisconnect(st, "xb360_in_init_fail"),
          ep0BufHeld: leakBuf,
          ep0LeakError: st.ep0LeakError or leakBuf,
        }
      } else {
        st' = {
          ...st,
          phase: "ready",
          ep0CritHeld: false,
          ep0BufHeld: leakBuf,
          inUrb: "in_flight",
          outUrb: if (outSubmitOk) "in_flight" else "idle",
          outIdle: not(outSubmitOk),
          outOwner: if (outSubmitOk) "init" else "none",
          inGen: 1,
          inGen1: "pending",
          inGen2: "none",
          ep0LeakError: st.ep0LeakError or leakBuf,
          lastOp: if (outSubmitOk) "xb360_ready" else "xb360_ready_no_init_out",
        }
      }
    } else {
      if (not(inSubmitOk)) {
        st' = doDisconnect(st, "nspro_in_init_fail")
      } else {
        st' = {
          ...st,
          phase: "nspro_get_info",
          ep0CritHeld: false,
          ep0BufHeld: false,
          inUrb: "in_flight",
          outUrb: "none",
          outIdle: false,
          outOwner: "none",
          macValid: false,
          nsproDeadlineArmed: MODE != "nspro_no_handshake_deadline",
          nsproPeerSilent: false,
          lastOp: "nspro_wait_info",
        }
      }
    }
  }

  action nsproHandshakeInComplete = all {
    st.devKind == "nspro",
    st.phase.in(NSPRO_HANDSHAKE_PHASES),
    st.inUrb == "in_flight",
    not(st.nsproPeerSilent),
    nondet status = oneOf(Set("ok", "err", "canceled"))
    nondet pktLenOk = oneOf(Bool)
    nondet replyMatch = oneOf(Bool)
    nondet outSubmitOk = oneOf(Bool)
    if (status != "ok") {
      val badResubmit = MODE == "resubmit_on_err"
      if (badResubmit) {
        st' = {
          ...st,
          inUrb: "in_flight",
          resubmitError: true,
          lastOp: "in_err_bad_resubmit",
        }
      } else {
        st' = doDisconnect(st, "nspro_handshake_in_err")
      }
    } else if (not(pktLenOk)) {
      if (MODE == "nspro_short_pkt") {
        st' = {
          ...st,
          shortReadError: true,
          lastOp: "nspro_short_read",
        }
      } else {
        st' = {
          ...st,
          inUrb: "in_flight",
          lastOp: "in_short_drop",
        }
      }
    } else if (not(replyMatch)) {
      if (MODE == "nspro_bad_handshake") {
        val nextPhase = if (st.phase == "nspro_get_info") "nspro_baud"
          else if (st.phase == "nspro_baud") "nspro_handshake"
          else if (st.phase == "nspro_handshake") "nspro_hid_only"
          else "ready"
        st' = {
          ...st,
          phase: nextPhase,
          nsproDeadlineArmed: if (nextPhase == "ready") false else st.nsproDeadlineArmed,
          nsproPeerSilent: if (nextPhase == "ready") false else st.nsproPeerSilent,
          inGen: if (nextPhase == "ready") 1 else st.inGen,
          inGen1: if (nextPhase == "ready") "pending" else st.inGen1,
          inGen2: if (nextPhase == "ready") "none" else st.inGen2,
          handshakeOrderError: true,
          lastOp: "nspro_bad_advance",
        }
      } else {
        st' = {
          ...st,
          inUrb: "in_flight",
          lastOp: "nspro_unexpected_reply",
        }
      }
    } else if (st.outUrb == "in_flight") {
      if (MODE == "out_race") {
        val nextPhase = if (st.phase == "nspro_get_info") "nspro_baud"
          else if (st.phase == "nspro_baud") "nspro_handshake"
          else if (st.phase == "nspro_handshake") "nspro_hid_only"
          else "ready"
        st' = {
          ...st,
          phase: nextPhase,
          macValid: st.macValid or (st.phase == "nspro_get_info"),
          outUrb: "in_flight",
          outOwner: "init",
          nsproDeadlineArmed: if (nextPhase == "ready") false else st.nsproDeadlineArmed,
          nsproPeerSilent: if (nextPhase == "ready") false else st.nsproPeerSilent,
          inGen: if (nextPhase == "ready") 1 else st.inGen,
          inGen1: if (nextPhase == "ready") "pending" else st.inGen1,
          inGen2: if (nextPhase == "ready") "none" else st.inGen2,
          outRaceError: true,
          lastOp: "nspro_out_clobber",
        }
      } else {
        st' = {
          ...st,
          inUrb: "in_flight",
          lastOp: "nspro_wait_out_idle",
        }
      }
    } else {
      if (st.phase == "nspro_get_info") {
        if (outSubmitOk) {
          st' = {
            ...st,
            phase: "nspro_baud",
            macValid: true,
            inUrb: "in_flight",
            outUrb: "in_flight",
            outIdle: false,
            outOwner: "init",
            lastOp: "nspro_send_baud",
          }
        } else if (MODE == "nspro_bad_handshake") {
          st' = {
            ...st,
            phase: "nspro_baud",
            macValid: true,
            inUrb: "in_flight",
            handshakeOrderError: true,
            lastOp: "nspro_send_fail_advance",
          }
        } else {
          st' = doDisconnect(st, "nspro_cmd_submit_fail")
        }
      } else if (st.phase == "nspro_baud") {
        if (outSubmitOk) {
          st' = {
            ...st,
            phase: "nspro_handshake",
            inUrb: "in_flight",
            outUrb: "in_flight",
            outIdle: false,
            outOwner: "init",
            lastOp: "nspro_send_handshake",
          }
        } else if (MODE == "nspro_bad_handshake") {
          st' = {
            ...st,
            phase: "nspro_handshake",
            inUrb: "in_flight",
            handshakeOrderError: true,
            lastOp: "nspro_send_fail_advance",
          }
        } else {
          st' = doDisconnect(st, "nspro_cmd_submit_fail")
        }
      } else if (st.phase == "nspro_handshake") {
        if (outSubmitOk) {
          st' = {
            ...st,
            phase: "nspro_hid_only",
            inUrb: "in_flight",
            outUrb: "in_flight",
            outIdle: false,
            outOwner: "init",
            lastOp: "nspro_send_hid_only",
          }
        } else if (MODE == "nspro_bad_handshake") {
          st' = {
            ...st,
            phase: "nspro_hid_only",
            inUrb: "in_flight",
            handshakeOrderError: true,
            lastOp: "nspro_send_fail_advance",
          }
        } else {
          st' = doDisconnect(st, "nspro_cmd_submit_fail")
        }
      } else {
        st' = {
          ...st,
          phase: "ready",
          inUrb: "in_flight",
          outIdle: true,
          outOwner: "none",
          nsproDeadlineArmed: false,
          nsproPeerSilent: false,
          inGen: 1,
          inGen1: "pending",
          inGen2: "none",
          lastOp: "nspro_ready",
        }
      }
    }
  }

  action nsproPeerGoSilent = all {
    st.devKind == "nspro",
    st.phase.in(NSPRO_HANDSHAKE_PHASES),
    not(st.nsproPeerSilent),
    st' = {
      ...st,
      nsproPeerSilent: true,
      lastOp: "nspro_peer_silent",
    },
  }

  action nsproHandshakeTimeout = all {
    st.devKind == "nspro",
    st.phase.in(NSPRO_HANDSHAKE_PHASES),
    st.nsproDeadlineArmed,
    MODE != "nspro_no_handshake_timeout",
    st' = doDisconnect(
      st,
      if (st.nsproPeerSilent) "nspro_silent_timeout_abort" else "nspro_timeout_abort"
    ),
  }

  action readyInComplete = all {
    st.phase == "ready",
    st.inUrb == "in_flight",
    not(MODE == "xb360_stuck_second_poll" and st.devKind == "xb360" and st.inGen == 2 and st.inGen2 == "pending"),
    not(MODE == "nspro_stuck_second_poll" and st.devKind == "nspro" and st.inGen == 2 and st.inGen2 == "pending"),
    nondet status = oneOf(Set("ok", "err", "canceled"))
    nondet pktLenOk = oneOf(Bool)
    if (status != "ok") {
      val badResubmit = MODE == "resubmit_on_err"
      val nextGen = if (st.inGen == 1 and badResubmit) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "err" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1 and badResubmit) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "err"
        else st.inGen2
      st' = {
        ...st,
        inUrb: if (badResubmit) "in_flight" else "idle",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        resubmitError: st.resubmitError or badResubmit,
        lastOp: if (status == "canceled") "in_canceled_stop" else "in_err_stop",
      }
    } else if (not(pktLenOk)) {
      val shortBug = (st.devKind == "nspro") and (MODE == "nspro_short_pkt")
      val nextGen = if (st.inGen == 1) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "ok" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "ok"
        else st.inGen2
      st' = {
        ...st,
        inUrb: "in_flight",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        shortReadError: st.shortReadError or shortBug,
        lastOp: if (shortBug) "nspro_short_read" else "in_short_drop",
      }
    } else {
      val nextGen = if (st.inGen == 1) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "ok" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "ok"
        else st.inGen2
      st' = {
        ...st,
        inUrb: "in_flight",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        lastOp: "in_report_ok",
      }
    }
  }

  action outSubmitUser = all {
    st.phase == "ready",
    (st.outIdle and st.outUrb != "in_flight") or (MODE == "out_race"),
    nondet submitOk = oneOf(Bool)
    val race = (st.outUrb == "in_flight") or not(st.outIdle)
    if (race) {
      st' = {
        ...st,
        outUrb: "in_flight",
        outIdle: false,
        outOwner: "user",
        outRaceError: true,
        lastOp: "out_concurrent_race",
      }
    } else if (submitOk) {
      st' = {
        ...st,
        outUrb: "in_flight",
        outIdle: false,
        outOwner: "user",
        lastOp: "out_user_submit",
      }
    } else {
      st' = {
        ...st,
        outUrb: if (st.outUrb == "none") "none" else "idle",
        outIdle: true,
        outOwner: "none",
        lastOp: "out_user_submit_fail",
      }
    }
  }

  action outComplete = all {
    st.phase.in(NSPRO_HANDSHAKE_PHASES) or st.phase == "ready",
    st.outUrb == "in_flight",
    nondet ok = oneOf(Bool)
    if (st.phase == "ready") {
      st' = {
        ...st,
        outUrb: "idle",
        outIdle: true,
        outOwner: "none",
        lastOp: if (st.outOwner == "user")
          (if (ok) "out_user_done" else "out_user_err")
        else
          (if (ok) "out_init_done" else "out_init_err"),
      }
    } else {
      st' = {
        ...st,
        outUrb: "idle",
        outIdle: false,
        outOwner: "none",
        lastOp: if (ok) "nspro_cmd_out_done" else "nspro_cmd_out_err",
      }
    }
  }

  action disconnect = all {
    st.phase.in(ACTIVE_PHASES),
    val hadInFlight = (st.inUrb == "in_flight") or (st.outUrb == "in_flight") or st.ep0CritHeld
    val op =
      if (st.devKind == "nspro" and st.phase.in(NSPRO_HANDSHAKE_PHASES) and st.nsproPeerSilent)
        "disconnect_silent_handshake"
      else if (hadInFlight)
        "disconnect_inflight"
      else
        "disconnect_idle"
    st' = doDisconnect(st, op),
  }

  action step = any {
    probe,
    ep0InitComplete,
    nsproHandshakeInComplete,
    nsproPeerGoSilent,
    nsproHandshakeTimeout,
    readyInComplete,
    outSubmitUser,
    outComplete,
    disconnect,
  }

  val invTypeOk = all {
    st.devKind.in(DEV_KINDS),
    st.phase.in(PHASES),
    st.inUrb.in(URB_STATES),
    st.outUrb.in(URB_STATES),
    st.outOwner.in(OUT_OWNERS),
    st.inGen.in(IN_GENS),
    st.inGen1.in(IN_GEN_STATES),
    st.inGen2.in(IN_GEN_STATES),
  }

  val invInGenLedger = all {
    (st.phase == "detached" or st.phase == "probe_ep0" or st.phase.in(NSPRO_HANDSHAKE_PHASES)) implies (
      st.inGen == 0 and st.inGen1 == "none" and st.inGen2 == "none"
    ),
    (st.phase == "ready") implies (
      st.inGen.in(Set(1, 2))
        and ((st.inGen == 1) implies (
          st.inGen1.in(Set("pending", "ok", "err"))
            and st.inGen2 == "none"
            and ((st.inGen1 == "pending") == (st.inUrb == "in_flight"))
        ))
        and ((st.inGen == 2) implies (
          st.inGen1.in(Set("ok", "err"))
            and st.inGen2.in(Set("pending", "ok", "err"))
            and ((st.inGen2 == "pending") implies (st.inUrb == "in_flight"))
        ))
    ),
    (st.phase == "disconnected") implies (
      ((st.inGen == 0) implies (st.inGen1 == "none" and st.inGen2 == "none"))
        and ((st.inGen == 1) implies (st.inGen1.in(Set("ok", "err", "disconnected")) and st.inGen2 == "none"))
        and ((st.inGen == 2) implies (st.inGen1.in(Set("ok", "err")) and st.inGen2.in(Set("ok", "err", "disconnected"))))
    ),
  }

  val invLifecycleConsistency = all {
    (st.phase == "detached" or st.phase == "disconnected") implies (
      st.devKind == "none"
        and not(st.alloc)
        and not(st.onNewCalled)
        and not(st.ep0CritHeld)
        and not(st.ep0BufHeld)
        and st.inUrb.in(Set("none", "freed"))
        and st.outUrb.in(Set("none", "freed"))
        and not(st.outIdle)
        and st.outOwner == "none"
        and not(st.macValid)
        and not(st.nsproDeadlineArmed)
        and not(st.nsproPeerSilent)
    ),
    (st.phase == "detached") implies (st.inUrb == "none" and st.outUrb == "none"),
    (st.phase == "probe_ep0") implies (
      st.devKind.in(Set("xb360", "nspro"))
        and st.alloc and st.onNewCalled
        and st.ep0CritHeld and st.ep0BufHeld
        and st.inUrb == "none" and st.outUrb == "none"
        and not(st.outIdle) and st.outOwner == "none"
        and not(st.macValid)
        and not(st.nsproDeadlineArmed)
        and not(st.nsproPeerSilent)
    ),
    (st.phase.in(NSPRO_HANDSHAKE_PHASES)) implies (
      st.devKind == "nspro"
        and st.alloc and st.onNewCalled
        and not(st.ep0CritHeld) and not(st.ep0BufHeld)
        and st.inUrb == "in_flight"
        and st.outUrb.in(Set("none", "idle", "in_flight"))
        and not(st.outIdle)
        and ((st.outUrb == "in_flight") implies (st.outOwner == "init"))
        and ((st.outUrb != "in_flight") implies (st.outOwner == "none"))
        and ((st.phase == "nspro_get_info") implies not(st.macValid))
        and ((st.phase != "nspro_get_info") implies st.macValid)
        and ((MODE != "nspro_no_handshake_deadline") implies st.nsproDeadlineArmed)
    ),
    (st.phase == "ready") implies (
      st.devKind.in(Set("xb360", "nspro"))
        and st.alloc and st.onNewCalled
        and not(st.ep0CritHeld) and not(st.ep0BufHeld)
        and st.inUrb.in(Set("idle", "in_flight"))
        and st.outUrb.in(Set("none", "idle", "in_flight"))
        and (st.outIdle == (st.outUrb != "in_flight"))
        and ((st.outUrb == "in_flight") implies (st.outOwner != "none"))
        and ((st.outUrb != "in_flight") implies (st.outOwner == "none"))
        and ((st.devKind == "nspro") implies st.macValid)
        and ((st.devKind == "xb360") implies not(st.macValid))
        and not(st.nsproDeadlineArmed)
        and not(st.nsproPeerSilent)
    ),
  }

  val invNoShortPacketRead = not(st.shortReadError)
  val invOutConcurrencySafe = not(st.outRaceError) and ((st.outUrb == "in_flight") implies not(st.outIdle))
  val invNoResubmitOnError = not(st.resubmitError)
  val invEp0ResourcesClean = not(st.ep0LeakError) and ((st.phase != "probe_ep0") implies (not(st.ep0CritHeld) and not(st.ep0BufHeld)))
  val invHandshakeOrder = not(st.handshakeOrderError)

  invariant invAll = all {
    invTypeOk,
    invLifecycleConsistency,
    invInGenLedger,
    invNoShortPacketRead,
    invOutConcurrencySafe,
    invNoResubmitOnError,
    invEp0ResourcesClean,
    invHandshakeOrder,
  }

  action initInductive = {
    nondet devKind = oneOf(DEV_KINDS)
    nondet phase = oneOf(PHASES)
    nondet alloc = oneOf(Bool)
    nondet onNewCalled = oneOf(Bool)
    nondet ep0CritHeld = oneOf(Bool)
    nondet ep0BufHeld = oneOf(Bool)
    nondet inUrb = oneOf(URB_STATES)
    nondet outUrb = oneOf(URB_STATES)
    nondet outIdle = oneOf(Bool)
    nondet outOwner = oneOf(OUT_OWNERS)
    nondet macValid = oneOf(Bool)
    nondet nsproDeadlineArmed = oneOf(Bool)
    nondet nsproPeerSilent = oneOf(Bool)
    val ledgerPool =
      if (phase == "ready") (
        if (inUrb == "in_flight") Set(
          (1, "pending", "none"),
          (2, "ok", "pending"),
          (2, "ok", "ok"),
          (2, "ok", "err"),
          (2, "err", "pending"),
          (2, "err", "ok"),
          (2, "err", "err")
        ) else Set(
          (1, "ok", "none"),
          (1, "err", "none"),
          (2, "ok", "ok"),
          (2, "ok", "err"),
          (2, "err", "ok"),
          (2, "err", "err")
        )
      ) else if (phase == "disconnected") Set(
        (0, "none", "none"),
        (1, "ok", "none"),
        (1, "err", "none"),
        (1, "disconnected", "none"),
        (2, "ok", "ok"),
        (2, "ok", "err"),
        (2, "ok", "disconnected"),
        (2, "err", "ok"),
        (2, "err", "err"),
        (2, "err", "disconnected")
      ) else Set((0, "none", "none"))
    nondet ledger = oneOf(ledgerPool)
    val c: GamepadHidState = {
      devKind: devKind,
      phase: phase,
      alloc: alloc,
      onNewCalled: onNewCalled,
      ep0CritHeld: ep0CritHeld,
      ep0BufHeld: ep0BufHeld,
      inUrb: inUrb,
      outUrb: outUrb,
      outIdle: outIdle,
      outOwner: outOwner,
      macValid: macValid,
      nsproDeadlineArmed: nsproDeadlineArmed,
      nsproPeerSilent: nsproPeerSilent,
      inGen: ledger._1,
      inGen1: ledger._2,
      inGen2: ledger._3,
      shortReadError: false,
      outRaceError: false,
      resubmitError: false,
      ep0LeakError: false,
      handshakeOrderError: false,
      lastOp: "none",
    }
    all {
      (c.phase == "detached" or c.phase == "disconnected") implies (
        c.devKind == "none"
          and not(c.alloc)
          and not(c.onNewCalled)
          and not(c.ep0CritHeld)
          and not(c.ep0BufHeld)
          and c.inUrb.in(Set("none", "freed"))
          and c.outUrb.in(Set("none", "freed"))
          and not(c.outIdle)
          and c.outOwner == "none"
          and not(c.macValid)
          and not(c.nsproDeadlineArmed)
          and not(c.nsproPeerSilent)
      ),
      (c.phase == "detached") implies (c.inUrb == "none" and c.outUrb == "none"),
      (c.phase == "probe_ep0") implies (
        c.devKind.in(Set("xb360", "nspro"))
          and c.alloc and c.onNewCalled
          and c.ep0CritHeld and c.ep0BufHeld
          and c.inUrb == "none" and c.outUrb == "none"
          and not(c.outIdle) and c.outOwner == "none"
          and not(c.macValid)
          and not(c.nsproDeadlineArmed)
          and not(c.nsproPeerSilent)
      ),
      (c.phase.in(NSPRO_HANDSHAKE_PHASES)) implies (
        c.devKind == "nspro"
          and c.alloc and c.onNewCalled
          and not(c.ep0CritHeld) and not(c.ep0BufHeld)
          and c.inUrb == "in_flight"
          and c.outUrb.in(Set("none", "idle", "in_flight"))
          and not(c.outIdle)
          and ((c.outUrb == "in_flight") implies (c.outOwner == "init"))
          and ((c.outUrb != "in_flight") implies (c.outOwner == "none"))
          and ((c.phase == "nspro_get_info") implies not(c.macValid))
          and ((c.phase != "nspro_get_info") implies c.macValid)
          and ((MODE != "nspro_no_handshake_deadline") implies c.nsproDeadlineArmed)
      ),
      (c.phase == "ready") implies (
        c.devKind.in(Set("xb360", "nspro"))
          and c.alloc and c.onNewCalled
          and not(c.ep0CritHeld) and not(c.ep0BufHeld)
          and c.inUrb.in(Set("idle", "in_flight"))
          and c.outUrb.in(Set("none", "idle", "in_flight"))
          and (c.outIdle == (c.outUrb != "in_flight"))
          and ((c.outUrb == "in_flight") implies (c.outOwner != "none"))
          and ((c.outUrb != "in_flight") implies (c.outOwner == "none"))
          and ((c.devKind == "nspro") implies c.macValid)
          and ((c.devKind == "xb360") implies not(c.macValid))
          and not(c.nsproDeadlineArmed)
          and not(c.nsproPeerSilent)
      ),
      st' = c,
    }
  }

  val witnessXb360ReportOk =
    st.devKind == "xb360" and st.phase == "ready" and st.inUrb == "in_flight" and st.lastOp == "in_report_ok"
  val witnessNsproHandshakeReady =
    st.devKind == "nspro" and st.phase == "ready" and st.macValid and st.lastOp == "in_report_ok"
  val witnessNsproHandshakeTimeout =
    st.phase == "disconnected" and not(st.alloc) and st.lastOp == "nspro_timeout_abort"
  val witnessOutFeedbackDone =
    st.phase == "ready" and st.outIdle and st.outOwner == "none" and st.lastOp == "out_user_done"
  val witnessDisconnectInFlight =
    st.phase == "disconnected" and not(st.alloc) and not(st.ep0CritHeld) and not(st.ep0BufHeld) and st.lastOp == "disconnect_inflight"
  val witnessShortPacketDropped =
    st.phase == "ready" and not(st.shortReadError) and st.lastOp == "in_short_drop"
  val witnessXb360TwoConsecutivePollsDone =
    st.devKind == "xb360" and st.phase == "ready" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "ok"
  val witnessNsproTwoConsecutivePollsDone =
    st.devKind == "nspro" and st.phase == "ready" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "ok"
  val witnessDisconnectSecondPollDistinct =
    st.phase == "disconnected" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "disconnected"
  val witnessNsproSilentHandshake =
    st.devKind == "nspro" and st.phase.in(NSPRO_HANDSHAKE_PHASES) and st.nsproPeerSilent and st.inUrb == "in_flight" and st.lastOp == "nspro_peer_silent"
  val witnessNsproSilentTimeout =
    st.phase == "disconnected" and not(st.alloc) and not(st.nsproDeadlineArmed) and st.lastOp == "nspro_silent_timeout_abort"
  val witnessNsproSilentAppCancel =
    st.phase == "disconnected" and not(st.alloc) and not(st.nsproDeadlineArmed) and st.lastOp == "disconnect_silent_handshake"

  val noWitnessXb360ReportOk = not(witnessXb360ReportOk)
  val noWitnessNsproHandshakeReady = not(witnessNsproHandshakeReady)
  val noWitnessNsproHandshakeTimeout = not(witnessNsproHandshakeTimeout)
  val noWitnessOutFeedbackDone = not(witnessOutFeedbackDone)
  val noWitnessDisconnectInFlight = not(witnessDisconnectInFlight)
  val noWitnessShortPacketDropped = not(witnessShortPacketDropped)
  val noWitnessXb360TwoConsecutivePollsDone = not(witnessXb360TwoConsecutivePollsDone)
  val noWitnessNsproTwoConsecutivePollsDone = not(witnessNsproTwoConsecutivePollsDone)
  val noWitnessDisconnectSecondPollDistinct = not(witnessDisconnectSecondPollDistinct)
  val noWitnessNsproSilentHandshake = not(witnessNsproSilentHandshake)
  val noWitnessNsproSilentTimeout = not(witnessNsproSilentTimeout)
  val noWitnessNsproSilentAppCancel = not(witnessNsproSilentAppCancel)

  temporal propHandshakeOrAbort =
    (ep0InitComplete.weakFair(vars)
      and nsproHandshakeTimeout.weakFair(vars)
      and outComplete.weakFair(vars)) implies
      always(
        (st.phase == "probe_ep0" or st.phase.in(NSPRO_HANDSHAKE_PHASES)) implies
          eventually(st.phase == "ready" or st.phase == "disconnected")
      )

  temporal propNsproSilentHandshakeTerminates =
    nsproHandshakeTimeout.weakFair(vars) implies
      always(
        (st.devKind == "nspro" and st.phase.in(NSPRO_HANDSHAKE_PHASES) and st.nsproPeerSilent) implies
          eventually(st.phase == "disconnected" and not(st.alloc) and not(st.nsproDeadlineArmed))
      )

  temporal propOutCompletes =
    outComplete.weakFair(vars) implies
      always(
        (st.outUrb == "in_flight") implies eventually(st.outUrb != "in_flight")
      )

  temporal propInDeliverOrStop =
    readyInComplete.weakFair(vars) implies
      (always(
        (st.inGen1 == "pending") implies
          eventually(st.inGen1.in(Set("ok", "err", "disconnected")))
      ) and always(
        (st.inGen2 == "pending") implies
          eventually(st.inGen2.in(Set("ok", "err", "disconnected")))
      ))

  temporal propDisconnectReclaims =
    disconnect.weakFair(vars) implies
      always(
        st.phase.in(ACTIVE_PHASES) implies
          eventually(
            st.phase == "disconnected"
              and not(st.alloc)
              and not(st.ep0CritHeld)
              and not(st.ep0BufHeld)
              and st.inUrb != "in_flight"
              and st.outUrb != "in_flight"
          )
      )
}

module vsf_usbh_gamepad_hid {
  import vsf_usbh_gamepad_hid_core(MODE = "contract").*
}

module vsf_usbh_gamepad_mut_nspro_short_pkt {
  import vsf_usbh_gamepad_hid_core(MODE = "nspro_short_pkt").*
}

module vsf_usbh_gamepad_mut_out_race {
  import vsf_usbh_gamepad_hid_core(MODE = "out_race").*
}

module vsf_usbh_gamepad_mut_resubmit_on_err {
  import vsf_usbh_gamepad_hid_core(MODE = "resubmit_on_err").*
}

module vsf_usbh_gamepad_mut_xb360_ep0_leak {
  import vsf_usbh_gamepad_hid_core(MODE = "xb360_ep0_leak").*
}

module vsf_usbh_gamepad_mut_nspro_bad_handshake {
  import vsf_usbh_gamepad_hid_core(MODE = "nspro_bad_handshake").*
}

module vsf_usbh_gamepad_mut_xb360_stuck_second_poll {
  import vsf_usbh_gamepad_hid_core(MODE = "xb360_stuck_second_poll").*
}

module vsf_usbh_gamepad_mut_nspro_stuck_second_poll {
  import vsf_usbh_gamepad_hid_core(MODE = "nspro_stuck_second_poll").*
}

module vsf_usbh_gamepad_mut_nspro_no_deadline {
  import vsf_usbh_gamepad_hid_core(MODE = "nspro_no_handshake_deadline").*
}

module vsf_usbh_gamepad_mut_nspro_no_timeout {
  import vsf_usbh_gamepad_hid_core(MODE = "nspro_no_handshake_timeout").*
}
