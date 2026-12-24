// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_hid_base", "main": "vsf_usbh_hid", "expect": "pass", "invariants": ["invAll"]}, {"id": "vsf_usbh_hid_inductive", "main": "vsf_usbh_hid", "expect": "pass", "init": "initInductive", "invariants": ["invAll"]}, {"id": "vsf_usbh_hid_inductive_count", "main": "vsf_usbh_hid", "expect": "pass", "init": "initInductive", "step": "stutter", "invariants": ["invAll"]}, {"id": "vsf_usbh_hid_live_probe", "main": "vsf_usbh_hid", "expect": "pass", "temporal": "propProbeCompletes"}, {"id": "vsf_usbh_hid_live_transfer", "main": "vsf_usbh_hid", "expect": "pass", "temporal": "propTransferCompletes"}, {"id": "vsf_usbh_hid_live_in_poll", "main": "vsf_usbh_hid", "expect": "pass", "temporal": "propInPollingDeliverOrStop"}, {"id": "vsf_usbh_hid_mut_uaf_on_free", "main": "vsf_usbh_hid_mut_uaf_on_free", "expect": "violation", "invariants": ["invNoUseAfterFree"]}, {"id": "vsf_usbh_hid_mut_crit_leak", "main": "vsf_usbh_hid_mut_crit_leak", "expect": "violation", "invariants": ["invEp0CritClean"]}, {"id": "vsf_usbh_hid_mut_wrong_windex", "main": "vsf_usbh_hid_mut_wrong_windex", "expect": "violation", "invariants": ["invCtrlSpec"]}, {"id": "vsf_usbh_hid_mut_resubmit_on_cancel", "main": "vsf_usbh_hid_mut_resubmit_on_cancel", "expect": "violation", "invariants": ["invNoResubmitOnErrorOrClose"]}, {"id": "vsf_usbh_hid_mut_oom_submit", "main": "vsf_usbh_hid_mut_oom_submit", "expect": "violation", "invariants": ["invBufferValid"]}, {"id": "vsf_usbh_hid_mut_stale_desc_zero", "main": "vsf_usbh_hid_mut_stale_desc_zero", "expect": "violation", "invariants": ["invDescBufClean"]}, {"id": "vsf_usbh_hid_mut_stuck_second_poll", "main": "vsf_usbh_hid_mut_stuck_second_poll", "expect": "violation", "temporal": "propInPollingDeliverOrStop", "source": "VSF spec vsf_usbh_hid"}, {"id": "vsf_usbh_hid_wit_two_consecutive_polls", "main": "vsf_usbh_hid", "expect": "violation", "invariants": ["noWitnessTwoConsecutivePollsDone"], "source": "VSF spec vsf_usbh_hid"}, {"id": "vsf_usbh_hid_wit_disconnect_second_poll_distinct", "main": "vsf_usbh_hid", "expect": "violation", "invariants": ["noWitnessDisconnectSecondPollDistinct"], "source": "VSF spec vsf_usbh_hid"}]}
module vsf_usbh_hid_core {
  const MODE: str

  pure val IFS_NOS = Set(0, 1)
  pure val PHASES = Set(
    "detached",
    "probe_wait_crit",
    "probe_desc_req",
    "probe_desc_parse",
    "ready",
    "disconnected"
  )
  pure val URB_STATES = Set("none", "alloc_idle", "in_flight", "freed")
  pure val CTRL_REQS = Set("idle", "set_report_out", "set_report_feature", "get_report_feature", "set_idle")
  pure val IN_GENS = Set(0, 1, 2)
  pure val IN_GEN_STATES = Set("none", "pending", "ok", "err", "disconnected")

  type UsbhHidState = {
    phase: str,
    ifsNo: int,
    hidAlloc: bool,
    onNewCalled: bool,
    autoMode: bool,
    ep0CritHeld: bool,
    descBufHeld: bool,
    descLenValid: bool,
    hasInEp: bool,
    hasOutEp: bool,
    inUrb: str,
    outUrb: str,
    ctrlReq: str,
    inGen: int,
    inGen1: str,
    inGen2: str,
    uafError: bool,
    critLeakError: bool,
    ctrlSpecError: bool,
    resubmitError: bool,
    bufferError: bool,
    descBufError: bool,
    onFreeMismatchError: bool,
    lastOp: str,
  }

  var st: UsbhHidState
  val vars = st

  action init = {
    st' = {
      phase: "detached",
      ifsNo: 0,
      hidAlloc: false,
      onNewCalled: false,
      autoMode: false,
      ep0CritHeld: false,
      descBufHeld: false,
      descLenValid: false,
      hasInEp: false,
      hasOutEp: false,
      inUrb: "none",
      outUrb: "none",
      ctrlReq: "idle",
      inGen: 0,
      inGen1: "none",
      inGen2: "none",
      uafError: false,
      critLeakError: false,
      ctrlSpecError: false,
      resubmitError: false,
      bufferError: false,
      descBufError: false,
      onFreeMismatchError: false,
      lastOp: "none",
    }
  }

  pure def doDisconnect(s: UsbhHidState, op: str): UsbhHidState = {
    val uaf = MODE == "uaf_on_free"
    val leakCrit = (MODE == "crit_leak") and s.ep0CritHeld
    val badOnFree = (MODE == "uaf_on_free") and not(s.onNewCalled)
    {
      ...s,
      phase: "disconnected",
      hidAlloc: false,
      onNewCalled: false,
      autoMode: false,
      ep0CritHeld: if (leakCrit) true else false,
      descBufHeld: false,
      inUrb: if (s.inUrb == "none") "none" else "freed",
      outUrb: if (s.outUrb == "none") "none" else "freed",
      ctrlReq: "idle",
      inGen1: if (s.inGen1 == "pending") "disconnected" else s.inGen1,
      inGen2: if (s.inGen2 == "pending") "disconnected" else s.inGen2,
      uafError: s.uafError or uaf,
      critLeakError: s.critLeakError or leakCrit,
      onFreeMismatchError: s.onFreeMismatchError or badOnFree,
      lastOp: op,
    }
  }

  action probe = all {
    st.phase == "detached" or st.phase == "disconnected",
    nondet ifsNo = oneOf(IFS_NOS)
    nondet hasHidDesc = oneOf(Bool)
    nondet descLenOk = oneOf(Bool)
    nondet hasIn = oneOf(Bool)
    nondet hasOut = oneOf(Bool)
    nondet allocOk = oneOf(Bool)
    val accept = hasHidDesc and allocOk and (descLenOk or MODE == "stale_desc_zero")
    if (accept) {
      st' = {
        ...st,
        phase: "probe_wait_crit",
        ifsNo: ifsNo,
        hidAlloc: true,
        onNewCalled: false,
        autoMode: false,
        ep0CritHeld: false,
        descBufHeld: false,
        descLenValid: descLenOk,
        hasInEp: hasIn,
        hasOutEp: hasOut,
        inUrb: "none",
        outUrb: "none",
        ctrlReq: "idle",
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastOp: "probe_ok",
      }
    } else {
      st' = {
        ...st,
        phase: "detached",
        hidAlloc: false,
        onNewCalled: false,
        autoMode: false,
        ep0CritHeld: false,
        descBufHeld: false,
        descLenValid: false,
        hasInEp: false,
        hasOutEp: false,
        inUrb: "none",
        outUrb: "none",
        ctrlReq: "idle",
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastOp: "probe_reject",
      }
    }
  }

  action probeEnterCritAndReq = all {
    st.phase == "probe_wait_crit",
    nondet submitOk = oneOf(Bool)
    if (not(st.descLenValid)) {
      if (MODE == "stale_desc_zero") {
        st' = {
          ...st,
          phase: "probe_desc_parse",
          ep0CritHeld: false,
          descBufHeld: true,
          descBufError: true,
          lastOp: "probe_stale_desc",
        }
      } else {
        st' = doDisconnect(st, "probe_desc_zero_fail")
      }
    } else if (submitOk) {
      st' = {
        ...st,
        phase: "probe_desc_req",
        ep0CritHeld: true,
        lastOp: "probe_desc_req",
      }
    } else {
      val s1 = { ...st, ep0CritHeld: true }
      if (MODE == "crit_leak") {
        st' = doDisconnect(s1, "probe_req_fail")
      } else {
        st' = doDisconnect({ ...s1, ep0CritHeld: false }, "probe_req_fail")
      }
    }
  }

  action probeDescComplete = all {
    st.phase == "probe_desc_req",
    nondet urbOk = oneOf(Bool)
    if (urbOk) {
      st' = {
        ...st,
        phase: "probe_desc_parse",
        ep0CritHeld: false,
        descBufHeld: true,
        lastOp: "probe_desc_ok",
      }
    } else {
      st' = doDisconnect({ ...st, ep0CritHeld: false }, "probe_desc_err")
    }
  }

  action probeParseDesc = all {
    st.phase == "probe_desc_parse",
    nondet maxReportValid = oneOf(Bool)
    nondet auto = oneOf(Bool)
    nondet bufAllocOk = oneOf(Bool)
    if (not(maxReportValid)) {
      st' = doDisconnect({ ...st, descBufHeld: false }, "probe_parse_fail")
    } else {
      val wantInitialIn = auto and st.hasInEp
      val submitInitialIn = wantInitialIn and (bufAllocOk or MODE == "oom_submit")
      val oomBug = wantInitialIn and not(bufAllocOk) and (MODE == "oom_submit")
      st' = {
        ...st,
        phase: "ready",
        descBufHeld: false,
        onNewCalled: true,
        autoMode: auto,
        inUrb: if (submitInitialIn) "in_flight" else if (wantInitialIn) "alloc_idle" else "none",
        inGen: if (submitInitialIn) 1 else 0,
        inGen1: if (submitInitialIn) "pending" else "none",
        inGen2: "none",
        bufferError: st.bufferError or oomBug,
        lastOp: if (submitInitialIn) "ready_auto_in" else "ready_manual",
      }
    }
  }

  action inSubmit = all {
    st.phase == "ready",
    st.hasInEp,
    st.inUrb == "none" or st.inUrb == "alloc_idle",
    nondet bufAllocOk = oneOf(Bool)
    val needAlloc = st.inUrb == "none"
    val oomBug = needAlloc and not(bufAllocOk) and (MODE == "oom_submit")
    if (not(needAlloc) or bufAllocOk or MODE == "oom_submit") {
      val nextGen = if (st.inGen == 0) 1 else if (st.inGen == 1) 2 else st.inGen
      val nextGen1 = if (st.inGen == 0) "pending" else st.inGen1
      val nextGen2 = if (st.inGen == 1) "pending" else st.inGen2
      st' = {
        ...st,
        inUrb: "in_flight",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        bufferError: st.bufferError or oomBug,
        lastOp: "in_submit",
      }
    } else {
      st' = {
        ...st,
        inUrb: "alloc_idle",
        lastOp: "in_submit_oom",
      }
    }
  }

  action inComplete = all {
    st.phase == "ready",
    st.inUrb == "in_flight",
    not(MODE == "stuck_second_poll" and st.autoMode and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "pending"),
    nondet status = oneOf(Set("ok", "err", "canceled"))
    if (status == "ok") {
      val nextGen = if (st.inGen == 1 and st.autoMode) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "ok" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1 and st.autoMode) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "ok"
        else st.inGen2
      st' = {
        ...st,
        inUrb: if (st.autoMode) "in_flight" else "alloc_idle",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        lastOp: if (st.autoMode) "in_delivered_resubmit" else "in_delivered",
      }
    } else {
      val badResubmit = st.autoMode and (MODE == "resubmit_on_cancel")
      val nextGen = if (st.inGen == 1 and badResubmit) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "err" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1 and badResubmit) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "err"
        else st.inGen2
      st' = {
        ...st,
        inUrb: if (badResubmit) "in_flight" else "alloc_idle",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        resubmitError: st.resubmitError or badResubmit,
        lastOp: if (status == "canceled") "in_canceled" else "in_err",
      }
    }
  }

  action outSubmit = all {
    st.phase == "ready",
    st.hasOutEp,
    st.outUrb == "none" or st.outUrb == "alloc_idle",
    nondet bufAllocOk = oneOf(Bool)
    val needAlloc = st.outUrb == "none"
    val oomBug = needAlloc and not(bufAllocOk) and (MODE == "oom_submit")
    if (not(needAlloc) or bufAllocOk or MODE == "oom_submit") {
      st' = {
        ...st,
        outUrb: "in_flight",
        bufferError: st.bufferError or oomBug,
        lastOp: "out_submit",
      }
    } else {
      st' = {
        ...st,
        outUrb: "alloc_idle",
        lastOp: "out_submit_oom",
      }
    }
  }

  action outComplete = all {
    st.phase == "ready",
    st.outUrb == "in_flight",
    nondet ok = oneOf(Bool)
    st' = {
      ...st,
      outUrb: "alloc_idle",
      lastOp: if (ok) "out_done_ok" else "out_done_err",
    }
  }

  action ctrlSubmit = all {
    st.phase == "ready",
    st.ctrlReq == "idle",
    nondet req = oneOf(Set("set_report_out", "set_report_feature", "get_report_feature", "set_idle"))
    nondet bufAllocOk = oneOf(Bool)
    val isReportReq = req != "set_idle"
    val sentWIndex = if (isReportReq and MODE == "wrong_windex") 0 else st.ifsNo
    val wIndexBad = sentWIndex != st.ifsNo
    val needAlloc = req == "get_report_feature"
    val oomBug = needAlloc and not(bufAllocOk) and (MODE == "oom_submit")
    if (not(needAlloc) or bufAllocOk or MODE == "oom_submit") {
      st' = {
        ...st,
        ctrlReq: req,
        ctrlSpecError: st.ctrlSpecError or wIndexBad,
        bufferError: st.bufferError or oomBug,
        lastOp: req,
      }
    } else {
      st' = {
        ...st,
        lastOp: "ctrl_oom",
      }
    }
  }

  action ctrlComplete = all {
    st.phase == "ready",
    st.ctrlReq != "idle",
    st' = {
      ...st,
      ctrlReq: "idle",
      lastOp: if (st.ctrlReq == "set_report_feature" or st.ctrlReq == "get_report_feature") "feature_done" else "ctrl_done",
    }
  }

  action disconnect = all {
    st.phase.in(Set("probe_wait_crit", "probe_desc_req", "probe_desc_parse", "ready")),
    val hadInFlight = (st.inUrb == "in_flight") or (st.outUrb == "in_flight") or (st.ctrlReq != "idle")
    st' = doDisconnect(st, if (hadInFlight) "disconnect_inflight" else "disconnect_idle"),
  }

  action step = any {
    probe,
    probeEnterCritAndReq,
    probeDescComplete,
    probeParseDesc,
    inSubmit,
    inComplete,
    outSubmit,
    outComplete,
    ctrlSubmit,
    ctrlComplete,
    disconnect,
  }

  action stutter = {
    st' = st
  }

  val invTypeOk = all {
    st.phase.in(PHASES),
    st.ifsNo.in(IFS_NOS),
    st.inUrb.in(URB_STATES),
    st.outUrb.in(URB_STATES),
    st.ctrlReq.in(CTRL_REQS),
    st.inGen.in(IN_GENS),
    st.inGen1.in(IN_GEN_STATES),
    st.inGen2.in(IN_GEN_STATES),
  }

  val invInGenLedger = all {
    (st.phase == "detached" or st.phase.in(Set("probe_wait_crit", "probe_desc_req", "probe_desc_parse"))) implies (
      st.inGen == 0 and st.inGen1 == "none" and st.inGen2 == "none"
    ),
    (st.phase == "ready") implies (
      ((st.inGen == 0) implies (st.inGen1 == "none" and st.inGen2 == "none" and st.inUrb != "in_flight"))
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
      not(st.hidAlloc)
        and not(st.onNewCalled)
        and not(st.autoMode)
        and not(st.ep0CritHeld)
        and not(st.descBufHeld)
        and st.inUrb.in(Set("none", "freed"))
        and st.outUrb.in(Set("none", "freed"))
        and st.ctrlReq == "idle"
    ),
    (st.phase == "detached") implies (st.inUrb == "none" and st.outUrb == "none"),
    (st.phase == "probe_wait_crit") implies (
      st.hidAlloc and not(st.onNewCalled) and not(st.autoMode)
        and not(st.ep0CritHeld) and not(st.descBufHeld)
        and st.inUrb == "none" and st.outUrb == "none" and st.ctrlReq == "idle"
    ),
    (st.phase == "probe_desc_req") implies (
      st.hidAlloc and not(st.onNewCalled) and not(st.autoMode)
        and st.ep0CritHeld and not(st.descBufHeld) and st.descLenValid
        and st.inUrb == "none" and st.outUrb == "none" and st.ctrlReq == "idle"
    ),
    (st.phase == "probe_desc_parse") implies (
      st.hidAlloc and not(st.onNewCalled) and not(st.autoMode)
        and not(st.ep0CritHeld) and st.descBufHeld and st.descLenValid
        and st.inUrb == "none" and st.outUrb == "none" and st.ctrlReq == "idle"
    ),
    (st.phase == "ready") implies (
      st.hidAlloc and st.onNewCalled and not(st.ep0CritHeld) and not(st.descBufHeld)
        and st.descLenValid
        and st.inUrb != "freed" and st.outUrb != "freed"
        and (not(st.hasInEp) implies st.inUrb == "none")
        and (not(st.hasOutEp) implies st.outUrb == "none")
    ),
  }

  val invNoUseAfterFree = not(st.uafError) and not(st.onFreeMismatchError)
  val invEp0CritClean = not(st.critLeakError) and ((st.phase != "probe_desc_req") implies not(st.ep0CritHeld))
  val invCtrlSpec = not(st.ctrlSpecError)
  val invNoResubmitOnErrorOrClose = not(st.resubmitError)
  val invBufferValid = not(st.bufferError)
  val invDescBufClean = not(st.descBufError) and ((st.phase != "probe_desc_parse") implies not(st.descBufHeld))

  invariant invAll = all {
    invTypeOk,
    invLifecycleConsistency,
    invInGenLedger,
    invNoUseAfterFree,
    invEp0CritClean,
    invCtrlSpec,
    invNoResubmitOnErrorOrClose,
    invBufferValid,
    invDescBufClean,
  }

  action initInductive = {
    nondet phase = oneOf(PHASES)
    nondet ifsNo = oneOf(IFS_NOS)
    nondet hidAlloc = oneOf(Bool)
    nondet onNewCalled = oneOf(Bool)
    nondet autoMode = oneOf(Bool)
    nondet ep0CritHeld = oneOf(Bool)
    nondet descBufHeld = oneOf(Bool)
    nondet descLenValid = oneOf(Bool)
    nondet hasInEp = oneOf(Bool)
    nondet hasOutEp = oneOf(Bool)
    nondet inUrb = oneOf(URB_STATES)
    nondet outUrb = oneOf(URB_STATES)
    nondet ctrlReq = oneOf(CTRL_REQS)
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
          (0, "none", "none"),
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
    val c: UsbhHidState = {
      phase: phase,
      ifsNo: ifsNo,
      hidAlloc: hidAlloc,
      onNewCalled: onNewCalled,
      autoMode: autoMode,
      ep0CritHeld: ep0CritHeld,
      descBufHeld: descBufHeld,
      descLenValid: descLenValid,
      hasInEp: hasInEp,
      hasOutEp: hasOutEp,
      inUrb: inUrb,
      outUrb: outUrb,
      ctrlReq: ctrlReq,
      inGen: ledger._1,
      inGen1: ledger._2,
      inGen2: ledger._3,
      uafError: false,
      critLeakError: false,
      ctrlSpecError: false,
      resubmitError: false,
      bufferError: false,
      descBufError: false,
      onFreeMismatchError: false,
      lastOp: "none",
    }
    all {
      (c.phase == "detached" or c.phase == "disconnected") implies (
        not(c.hidAlloc) and not(c.onNewCalled) and not(c.autoMode)
          and not(c.ep0CritHeld) and not(c.descBufHeld)
          and c.inUrb.in(Set("none", "freed"))
          and c.outUrb.in(Set("none", "freed"))
          and c.ctrlReq == "idle"
      ),
      (c.phase == "detached") implies (c.inUrb == "none" and c.outUrb == "none"),
      (c.phase == "probe_wait_crit") implies (
        c.hidAlloc and not(c.onNewCalled) and not(c.autoMode)
          and not(c.ep0CritHeld) and not(c.descBufHeld)
          and c.inUrb == "none" and c.outUrb == "none" and c.ctrlReq == "idle"
      ),
      (c.phase == "probe_desc_req") implies (
        c.hidAlloc and not(c.onNewCalled) and not(c.autoMode)
          and c.ep0CritHeld and not(c.descBufHeld) and c.descLenValid
          and c.inUrb == "none" and c.outUrb == "none" and c.ctrlReq == "idle"
      ),
      (c.phase == "probe_desc_parse") implies (
        c.hidAlloc and not(c.onNewCalled) and not(c.autoMode)
          and not(c.ep0CritHeld) and c.descBufHeld and c.descLenValid
          and c.inUrb == "none" and c.outUrb == "none" and c.ctrlReq == "idle"
      ),
      (c.phase == "ready") implies (
        c.hidAlloc and c.onNewCalled and not(c.ep0CritHeld) and not(c.descBufHeld)
          and c.descLenValid
          and c.inUrb != "freed" and c.outUrb != "freed"
          and (not(c.hasInEp) implies c.inUrb == "none")
          and (not(c.hasOutEp) implies c.outUrb == "none")
      ),
      st' = c,
    }
  }

  val witnessReadyAutoPolling =
    st.phase == "ready" and st.autoMode and st.inUrb == "in_flight" and st.lastOp == "ready_auto_in"
  val witnessInReportDelivered =
    st.phase == "ready" and st.autoMode and st.inUrb == "in_flight" and st.lastOp == "in_delivered_resubmit"
  val witnessFeatureReportDone =
    st.phase == "ready" and st.ifsNo == 1 and st.ctrlReq == "idle" and st.lastOp == "feature_done"
  val witnessOutReportDone =
    st.phase == "ready" and st.outUrb == "alloc_idle" and st.lastOp == "out_done_ok"
  val witnessDisconnectDuringInFlight =
    st.phase == "disconnected" and not(st.hidAlloc) and st.lastOp == "disconnect_inflight"
  val witnessProbeFailCleanup =
    st.phase == "disconnected" and not(st.ep0CritHeld) and not(st.descBufHeld) and st.lastOp == "probe_parse_fail"
  val witnessTwoConsecutivePollsDone =
    st.phase == "ready" and st.autoMode and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "ok"
  val witnessDisconnectSecondPollDistinct =
    st.phase == "disconnected" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "disconnected"

  val noWitnessReadyAutoPolling = not(witnessReadyAutoPolling)
  val noWitnessInReportDelivered = not(witnessInReportDelivered)
  val noWitnessFeatureReportDone = not(witnessFeatureReportDone)
  val noWitnessOutReportDone = not(witnessOutReportDone)
  val noWitnessDisconnectDuringInFlight = not(witnessDisconnectDuringInFlight)
  val noWitnessProbeFailCleanup = not(witnessProbeFailCleanup)
  val noWitnessTwoConsecutivePollsDone = not(witnessTwoConsecutivePollsDone)
  val noWitnessDisconnectSecondPollDistinct = not(witnessDisconnectSecondPollDistinct)

  temporal propProbeCompletes =
    (probeEnterCritAndReq.weakFair(vars)
      and probeDescComplete.weakFair(vars)
      and probeParseDesc.weakFair(vars)) implies
      always(
        st.phase.in(Set("probe_wait_crit", "probe_desc_req", "probe_desc_parse")) implies
          eventually(st.phase == "ready" or st.phase == "disconnected")
      )

  temporal propTransferCompletes =
    (inComplete.weakFair(vars)
      and outComplete.weakFair(vars)
      and ctrlComplete.weakFair(vars)) implies
      always(
        (st.outUrb == "in_flight" implies eventually(st.outUrb != "in_flight"))
          and (st.ctrlReq != "idle" implies eventually(st.ctrlReq == "idle"))
      )

  temporal propInPollingDeliverOrStop =
    inComplete.weakFair(vars) implies
      (always(
        (st.inGen1 == "pending") implies
          eventually(st.inGen1.in(Set("ok", "err", "disconnected")))
      ) and always(
        (st.inGen2 == "pending") implies
          eventually(st.inGen2.in(Set("ok", "err", "disconnected")))
      ))
}

module vsf_usbh_hid {
  import vsf_usbh_hid_core(MODE = "contract").*
}

module vsf_usbh_hid_mut_uaf_on_free {
  import vsf_usbh_hid_core(MODE = "uaf_on_free").*
}

module vsf_usbh_hid_mut_crit_leak {
  import vsf_usbh_hid_core(MODE = "crit_leak").*
}

module vsf_usbh_hid_mut_wrong_windex {
  import vsf_usbh_hid_core(MODE = "wrong_windex").*
}

module vsf_usbh_hid_mut_resubmit_on_cancel {
  import vsf_usbh_hid_core(MODE = "resubmit_on_cancel").*
}

module vsf_usbh_hid_mut_oom_submit {
  import vsf_usbh_hid_core(MODE = "oom_submit").*
}

module vsf_usbh_hid_mut_stale_desc_zero {
  import vsf_usbh_hid_core(MODE = "stale_desc_zero").*
}

module vsf_usbh_hid_mut_stuck_second_poll {
  import vsf_usbh_hid_core(MODE = "stuck_second_poll").*
}
