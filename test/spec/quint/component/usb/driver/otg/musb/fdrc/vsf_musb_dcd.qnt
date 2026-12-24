// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_musb_dcd_base", "main": "vsf_musb_dcd", "expect": "pass", "invariants": ["invAll"], "temporal": "propLiveness", "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_ind_domain", "main": "vsf_musb_dcd", "expect": "pass", "init": "initDomain", "step": "stutter", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_ind_closure", "main": "vsf_musb_dcd", "expect": "pass", "init": "initDomain", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m1_sentstall", "main": "vsf_musb_dcd_m_sentstall_clears_sendstall", "expect": "violation", "invariants": ["invEpnStallContract"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m2_rx_no_pktrdy", "main": "vsf_musb_dcd_m_rx_isr_no_pktrdy_check", "expect": "violation", "invariants": ["invRxOutNotifyValid"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m3_ep0_reentrant", "main": "vsf_musb_dcd_m_ep0_in_reentrant_overwrite", "expect": "violation", "invariants": ["invEp0Consistency"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m4_fifo_reset", "main": "vsf_musb_dcd_m_fifo_no_reset_reclaim", "expect": "violation", "invariants": ["invFifoAccounting"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m5_clearstall_mask", "main": "vsf_musb_dcd_m_clear_stall_stale_mask", "expect": "violation", "invariants": ["invEpnTransferConsistency"], "source": "test/spec/quint/README.md §vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m6_ep0_swap_status_setup", "main": "vsf_musb_dcd_m_ep0_swap_status_setup", "expect": "violation", "invariants": ["invEp0IsrOrder"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_ep0_progress", "main": "vsf_musb_dcd", "expect": "pass", "invariants": ["invAll"], "temporal": "propEp0Progress", "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_epn_progress", "main": "vsf_musb_dcd", "expect": "pass", "invariants": ["invAll"], "temporal": "propEpnProgress", "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_wit_ep0_normal_complete", "main": "vsf_musb_dcd", "expect": "violation", "invariants": ["noWitnessEp0ControlInComplete"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_wit_ep1_in_normal_complete", "main": "vsf_musb_dcd", "expect": "violation", "invariants": ["noWitnessEp1InComplete"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_wit_ep1_out_normal_complete", "main": "vsf_musb_dcd", "expect": "violation", "invariants": ["noWitnessEp1OutComplete"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m7_ep0_status_stall_safety", "main": "vsf_musb_dcd_m_ep0_status_stall", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m7_ep0_status_stall_liveness", "main": "vsf_musb_dcd_m_ep0_status_stall", "expect": "violation", "temporal": "propEp0Progress", "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m8_ep1_in_stall_safety", "main": "vsf_musb_dcd_m_ep1_in_stall", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m8_ep1_in_stall_liveness", "main": "vsf_musb_dcd_m_ep1_in_stall", "expect": "violation", "temporal": "propEpnProgress", "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m9_ep1_out_stall_safety", "main": "vsf_musb_dcd_m_ep1_out_stall", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m9_ep1_out_stall_liveness", "main": "vsf_musb_dcd_m_ep1_out_stall", "expect": "violation", "temporal": "propEpnProgress", "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_wit_ep0_post_reset_gen", "main": "vsf_musb_dcd", "expect": "violation", "invariants": ["noWitnessEp0PostResetGenComplete"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_wit_ep1_in_post_reset_gen", "main": "vsf_musb_dcd", "expect": "violation", "invariants": ["noWitnessEp1InPostResetGenComplete"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_wit_ep1_out_post_reset_gen", "main": "vsf_musb_dcd", "expect": "violation", "invariants": ["noWitnessEp1OutPostResetGenComplete"], "source": "VSF spec vsf_musb_dcd"}, {"id": "vsf_musb_dcd_m10_stale_gen_after_reset", "main": "vsf_musb_dcd_m_stale_gen_after_reset", "expect": "violation", "invariants": ["invEpGenAttribution"], "source": "VSF spec vsf_musb_dcd"}]}
module vsf_musb_dcd_core {
  const MODE: str

  pure val FIFO_CAP = 3
  pure val MAX_CTRL_PKTS = 2
  pure val MAX_BUS_EPOCH = 2
  pure val EP0_STATES = Set("WAIT_SETUP", "DATA_IN", "DATA_OUT", "STATUS", "IDLE")
  pure val EP0_CB_EVENTS = Set("EP0_IN", "EP0_OUT", "STATUS", "SETUP")
  pure val EP0_CPL_EVENTS = Set(
    "EP0_IN",
    "EP0_OUT",
    "STATUS_IN",
    "STATUS_OUT",
    "STATUS_ZERO",
    "EP0_IN_STATUS_SETUP",
    "STATUS_SETUP"
  )
  pure val CPL_EVENTS = EP0_CPL_EVENTS.union(Set("EP1_IN", "EP1_OUT"))
  pure val EVENTS = Set(
    "NONE",
    "RESET",
    "RESET_RECLAIMED",
    "SETUP",
    "SETUP_ZERO",
    "EP0_IN",
    "EP0_OUT",
    "EP0_STALL_RECOVERED",
    "STATUS_IN",
    "STATUS_OUT",
    "STATUS_ZERO",
    "EP0_IN_STATUS_SETUP",
    "STATUS_SETUP",
    "EP1_IN",
    "EP1_OUT",
    "EP1_STALL_CLEARED",
    "SPURIOUS_EP1_OUT"
  )

  type Ep0Callback = {
    tx: int,
    ev: str,
  }

  type MusbDcdState = {
    isResetting: bool,
    epBufPtr: int,
    ep0Added: bool,
    ep0State: str,
    ep0RemPkts: int,
    ep0IsIn: bool,
    ep0LastIn: bool,
    ep0RxRdy: bool,
    ep0TxRdy: bool,
    ep0StatusNotified: bool,
    ep0NotifyStatusNext: bool,
    ep0SendStall: bool,
    ep0SentStall: bool,
    ep0OutMask: bool,
    ep0OutNotified: bool,
    ep1InAdded: bool,
    ep1InTxRdy: bool,
    ep1InMask: bool,
    ep1InIrq: bool,
    ep1InSendStall: bool,
    ep1InSentStall: bool,
    ep1OutAdded: bool,
    ep1OutRxRdy: bool,
    ep1OutMask: bool,
    ep1OutIrq: bool,
    ep1OutSendStall: bool,
    ep1OutSentStall: bool,
    ep1OutNotified: bool,
    busEpoch: int,
    ep0ReqGen: int,
    ep0AbortedGen: int,
    ep1InReqGen: int,
    ep1InAbortedGen: int,
    ep1OutReqGen: int,
    ep1OutAbortedGen: int,
    lastCplGen: int,
    lastEvent: str,
    ep0LastIsrLog: List[Ep0Callback],
  }

  var s: MusbDcdState

  pure def expectedFifoUsed(st: MusbDcdState): int =
    (if (st.ep0Added) 1 else 0)
      + (if (st.ep1InAdded) 1 else 0)
      + (if (st.ep1OutAdded) 1 else 0)

  pure def resetState(prev: MusbDcdState): MusbDcdState = {
    isResetting: false,
    epBufPtr: if (MODE == "mut_fifo_no_reset_reclaim") prev.epBufPtr else 0,
    ep0Added: false,
    ep0State: "WAIT_SETUP",
    ep0RemPkts: 0,
    ep0IsIn: false,
    ep0LastIn: false,
    ep0RxRdy: false,
    ep0TxRdy: false,
    ep0StatusNotified: true,
    ep0NotifyStatusNext: false,
    ep0SendStall: false,
    ep0SentStall: false,
    ep0OutMask: false,
    ep0OutNotified: false,
    ep1InAdded: false,
    ep1InTxRdy: false,
    ep1InMask: false,
    ep1InIrq: false,
    ep1InSendStall: false,
    ep1InSentStall: false,
    ep1OutAdded: false,
    ep1OutRxRdy: false,
    ep1OutMask: false,
    ep1OutIrq: false,
    ep1OutSendStall: false,
    ep1OutSentStall: false,
    ep1OutNotified: false,
    busEpoch: if (prev.busEpoch < MAX_BUS_EPOCH) prev.busEpoch + 1 else prev.busEpoch,
    ep0ReqGen: 0,
    ep0AbortedGen: if (prev.busEpoch < MAX_BUS_EPOCH and prev.ep0ReqGen > 0) prev.ep0ReqGen else prev.ep0AbortedGen,
    ep1InReqGen: 0,
    ep1InAbortedGen: if (prev.busEpoch < MAX_BUS_EPOCH and prev.ep1InReqGen > 0) prev.ep1InReqGen else prev.ep1InAbortedGen,
    ep1OutReqGen: 0,
    ep1OutAbortedGen: if (prev.busEpoch < MAX_BUS_EPOCH and prev.ep1OutReqGen > 0) prev.ep1OutReqGen else prev.ep1OutAbortedGen,
    lastCplGen: 0,
    lastEvent: if (prev.epBufPtr > 0) "RESET_RECLAIMED" else "RESET",
    ep0LastIsrLog: List(),
  }

  action init = {
    s' = {
      isResetting: false,
      epBufPtr: 0,
      ep0Added: false,
      ep0State: "WAIT_SETUP",
      ep0RemPkts: 0,
      ep0IsIn: false,
      ep0LastIn: false,
      ep0RxRdy: false,
      ep0TxRdy: false,
      ep0StatusNotified: true,
      ep0NotifyStatusNext: false,
      ep0SendStall: false,
      ep0SentStall: false,
      ep0OutMask: false,
      ep0OutNotified: false,
      ep1InAdded: false,
      ep1InTxRdy: false,
      ep1InMask: false,
      ep1InIrq: false,
      ep1InSendStall: false,
      ep1InSentStall: false,
      ep1OutAdded: false,
      ep1OutRxRdy: false,
      ep1OutMask: false,
      ep1OutIrq: false,
      ep1OutSendStall: false,
      ep1OutSentStall: false,
      ep1OutNotified: false,
      busEpoch: 1,
      ep0ReqGen: 0,
      ep0AbortedGen: 0,
      ep1InReqGen: 0,
      ep1InAbortedGen: 0,
      ep1OutReqGen: 0,
      ep1OutAbortedGen: 0,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    }
  }

  action usbResetIrq = all {
    not(s.isResetting),
    s' = { ...s, isResetting: true, lastCplGen: 0, lastEvent: "RESET", ep0LastIsrLog: List() },
  }

  action usbResetComplete = all {
    s.isResetting,
    s' = resetState(s),
  }

  action epAddEp0 = all {
    not(s.isResetting),
    not(s.ep0Added),
    s.epBufPtr < FIFO_CAP,
    s' = {
      ...s,
      ep0Added: true,
      epBufPtr: s.epBufPtr + 1,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action epAddEp1In = all {
    not(s.isResetting),
    s.ep0Added,
    not(s.ep1InAdded),
    s.epBufPtr < FIFO_CAP,
    s' = {
      ...s,
      ep1InAdded: true,
      epBufPtr: s.epBufPtr + 1,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action epAddEp1Out = all {
    not(s.isResetting),
    s.ep0Added,
    not(s.ep1OutAdded),
    s.epBufPtr < FIFO_CAP,
    s' = {
      ...s,
      ep1OutAdded: true,
      epBufPtr: s.epBufPtr + 1,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep0SetupArrive = all {
    not(s.isResetting),
    s.ep0Added,
    s.ep0State == "WAIT_SETUP",
    s.ep0StatusNotified,
    not(s.ep0RxRdy),
    not(s.ep0SendStall),
    not(s.ep0SentStall),
    s' = {
      ...s,
      ep0RxRdy: true,
      ep0StatusNotified: false,
      ep0ReqGen: s.busEpoch,
      lastCplGen: 0,
      lastEvent: "SETUP",
      ep0LastIsrLog: List({ tx: 0, ev: "SETUP" }),
    },
  }

  action ep0GetSetupIn = all {
    not(s.isResetting),
    s.ep0Added,
    s.ep0State == "WAIT_SETUP",
    not(s.ep0StatusNotified),
    s.ep0RxRdy,
    nondet pkts = oneOf(1.to(MAX_CTRL_PKTS))
    s' = {
      ...s,
      ep0RxRdy: false,
      ep0State: "DATA_IN",
      ep0IsIn: true,
      ep0RemPkts: pkts,
      ep0LastIn: false,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep0GetSetupOut = all {
    not(s.isResetting),
    s.ep0Added,
    s.ep0State == "WAIT_SETUP",
    not(s.ep0StatusNotified),
    s.ep0RxRdy,
    nondet pkts = oneOf(1.to(MAX_CTRL_PKTS))
    s' = {
      ...s,
      ep0RxRdy: false,
      ep0State: "DATA_OUT",
      ep0IsIn: false,
      ep0RemPkts: pkts,
      ep0LastIn: false,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep0GetSetupZero = all {
    not(s.isResetting),
    s.ep0Added,
    s.ep0State == "WAIT_SETUP",
    not(s.ep0StatusNotified),
    s.ep0RxRdy,
    s' = {
      ...s,
      ep0RxRdy: false,
      ep0State: "STATUS",
      ep0IsIn: false,
      ep0RemPkts: 0,
      ep0LastIn: false,
      ep0NotifyStatusNext: true,
      lastCplGen: 0,
      lastEvent: "SETUP_ZERO",
      ep0LastIsrLog: List(),
    },
  }

  action ep0ArmIn = all {
    not(s.isResetting),
    s.ep0State == "DATA_IN",
    not(s.ep0TxRdy),
    not(s.ep0NotifyStatusNext),
    s.ep0RemPkts > 0,
    val nextRem = s.ep0RemPkts - 1
    s' = {
      ...s,
      ep0RemPkts: nextRem,
      ep0LastIn: nextRem == 0,
      ep0TxRdy: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep0InComplete = all {
    not(s.isResetting),
    s.ep0State == "DATA_IN",
    s.ep0TxRdy,
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    if (s.ep0LastIn) {
      s' = {
        ...s,
        ep0TxRdy: false,
        ep0State: "STATUS",
        ep0NotifyStatusNext: true,
        lastCplGen: cplGen,
        lastEvent: "EP0_IN",
        ep0LastIsrLog: List({ tx: 0, ev: "EP0_IN" }),
      }
    } else if (MODE == "mut_ep0_in_reentrant_overwrite") {
      val nextRem = s.ep0RemPkts - 1
      s' = {
        ...s,
        ep0RemPkts: nextRem,
        ep0LastIn: nextRem == 0,
        ep0TxRdy: true,
        ep0State: "IDLE",
        lastCplGen: cplGen,
        lastEvent: "EP0_IN",
        ep0LastIsrLog: List({ tx: 0, ev: "EP0_IN" }),
      }
    } else {
      s' = {
        ...s,
        ep0TxRdy: false,
        lastCplGen: cplGen,
        lastEvent: "EP0_IN",
        ep0LastIsrLog: List({ tx: 0, ev: "EP0_IN" }),
      }
    },
  }

  action ep0InTailAndSetupIsr = all {
    not(s.isResetting),
    s.ep0Added,
    s.ep0State == "DATA_IN",
    s.ep0TxRdy,
    s.ep0LastIn,
    not(s.ep0RxRdy),
    not(s.ep0StatusNotified),
    not(s.ep0SendStall),
    not(s.ep0SentStall),
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    val log =
      if (MODE == "mut_ep0_swap_status_setup")
        List({ tx: 0, ev: "EP0_IN" }, { tx: 1, ev: "SETUP" }, { tx: 0, ev: "STATUS" })
      else
        List({ tx: 0, ev: "EP0_IN" }, { tx: 0, ev: "STATUS" }, { tx: 1, ev: "SETUP" })
    s' = {
      ...s,
      ep0TxRdy: false,
      ep0RxRdy: true,
      ep0State: "WAIT_SETUP",
      ep0StatusNotified: false,
      ep0NotifyStatusNext: false,
      ep0IsIn: false,
      ep0LastIn: false,
      ep0RemPkts: 0,
      ep0ReqGen: s.busEpoch,
      lastCplGen: cplGen,
      lastEvent: "EP0_IN_STATUS_SETUP",
      ep0LastIsrLog: log,
    },
  }

  action ep0OutDataArrive = all {
    not(s.isResetting),
    s.ep0State == "DATA_OUT",
    not(s.ep0RxRdy),
    not(s.ep0OutNotified),
    s.ep0RemPkts > 0,
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    if (s.ep0OutMask) {
      s' = {
        ...s,
        ep0RxRdy: true,
        ep0OutMask: false,
        ep0OutNotified: true,
        lastCplGen: cplGen,
        lastEvent: "EP0_OUT",
        ep0LastIsrLog: List({ tx: 0, ev: "EP0_OUT" }),
      }
    } else {
      s' = {
        ...s,
        ep0RxRdy: true,
        ep0OutMask: true,
        lastCplGen: 0,
        lastEvent: "NONE",
        ep0LastIsrLog: List(),
      }
    },
  }

  action ep0OutEnable = all {
    not(s.isResetting),
    s.ep0State == "DATA_OUT",
    not(s.ep0OutNotified),
    s.ep0RemPkts > 0,
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    any {
      all {
        s.ep0OutMask,
        s.ep0RxRdy,
        s' = {
          ...s,
          ep0OutMask: false,
          ep0OutNotified: true,
          lastCplGen: cplGen,
          lastEvent: "EP0_OUT",
          ep0LastIsrLog: List({ tx: 0, ev: "EP0_OUT" }),
        },
      },
      all {
        not(s.ep0OutMask),
        not(s.ep0RxRdy),
        s' = {
          ...s,
          ep0OutMask: true,
          lastCplGen: 0,
          lastEvent: "NONE",
          ep0LastIsrLog: List(),
        },
      },
    },
  }

  action ep0OutRead = all {
    not(s.isResetting),
    s.ep0State == "DATA_OUT",
    s.ep0RxRdy,
    s.ep0OutNotified,
    s.ep0RemPkts > 0,
    val nextRem = s.ep0RemPkts - 1
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    if (nextRem == 0) {
      s' = {
        ...s,
        ep0RxRdy: false,
        ep0OutNotified: false,
        ep0RemPkts: 0,
        ep0State: "STATUS",
        ep0NotifyStatusNext: true,
        lastCplGen: cplGen,
        lastEvent: "EP0_OUT",
        ep0LastIsrLog: List(),
      }
    } else {
      s' = {
        ...s,
        ep0RxRdy: false,
        ep0OutNotified: false,
        ep0RemPkts: nextRem,
        lastCplGen: 0,
        lastEvent: "NONE",
        ep0LastIsrLog: List(),
      }
    },
  }

  action ep0StatusComplete = all {
    not(s.isResetting),
    MODE != "mut_ep0_status_stall",
    s.ep0State == "STATUS",
    s.ep0NotifyStatusNext,
    not(s.ep0StatusNotified),
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    val ev = if (s.ep0IsIn) "STATUS_IN"
      else if (s.ep0LastIn) "STATUS_IN"
      else if (s.ep0RemPkts == 0 and s.lastEvent == "NONE" and not(s.ep0IsIn)) "STATUS_ZERO"
      else "STATUS_OUT"
    s' = {
      ...s,
      ep0State: "WAIT_SETUP",
      ep0StatusNotified: true,
      ep0NotifyStatusNext: false,
      ep0IsIn: false,
      ep0LastIn: false,
      ep0RemPkts: 0,
      ep0ReqGen: 0,
      lastCplGen: cplGen,
      lastEvent: ev,
      ep0LastIsrLog: List({ tx: 0, ev: "STATUS" }),
    },
  }

  action ep0StatusAndSetupIsr = all {
    not(s.isResetting),
    MODE != "mut_ep0_status_stall",
    s.ep0Added,
    s.ep0State == "STATUS",
    s.ep0NotifyStatusNext,
    not(s.ep0StatusNotified),
    not(s.ep0RxRdy),
    not(s.ep0SendStall),
    not(s.ep0SentStall),
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.ep0ReqGen)
        s.ep0AbortedGen
      else
        s.ep0ReqGen
    val log =
      if (MODE == "mut_ep0_swap_status_setup")
        List({ tx: 1, ev: "SETUP" }, { tx: 0, ev: "STATUS" })
      else
        List({ tx: 0, ev: "STATUS" }, { tx: 1, ev: "SETUP" })
    s' = {
      ...s,
      ep0RxRdy: true,
      ep0State: "WAIT_SETUP",
      ep0StatusNotified: false,
      ep0NotifyStatusNext: false,
      ep0IsIn: false,
      ep0LastIn: false,
      ep0RemPkts: 0,
      ep0ReqGen: s.busEpoch,
      lastCplGen: cplGen,
      lastEvent: "STATUS_SETUP",
      ep0LastIsrLog: log,
    },
  }

  action ep0SetStall = all {
    not(s.isResetting),
    s.ep0Added,
    not(s.ep0SendStall),
    not(s.ep0SentStall),
    not(s.ep0StatusNotified),
    s' = {
      ...s,
      ep0State: "WAIT_SETUP",
      ep0StatusNotified: true,
      ep0NotifyStatusNext: false,
      ep0RxRdy: false,
      ep0TxRdy: false,
      ep0RemPkts: 0,
      ep0IsIn: false,
      ep0LastIn: false,
      ep0OutMask: false,
      ep0OutNotified: false,
      ep0SendStall: true,
      ep0ReqGen: 0,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep0HwSendStall = all {
    not(s.isResetting),
    s.ep0SendStall,
    not(s.ep0SentStall),
    s' = {
      ...s,
      ep0SendStall: false,
      ep0SentStall: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep0IsrSentStall = all {
    not(s.isResetting),
    s.ep0SentStall,
    s' = {
      ...s,
      ep0SentStall: false,
      ep0State: "WAIT_SETUP",
      ep0StatusNotified: true,
      ep0NotifyStatusNext: false,
      lastCplGen: 0,
      lastEvent: "EP0_STALL_RECOVERED",
      ep0LastIsrLog: List(),
    },
  }

  action ep1InArm = all {
    not(s.isResetting),
    s.ep1InAdded,
    not(s.ep1InTxRdy),
    not(s.ep1InMask),
    not(s.ep1InIrq),
    not(s.ep1InSendStall),
    not(s.ep1InSentStall),
    s' = {
      ...s,
      ep1InTxRdy: true,
      ep1InMask: true,
      ep1InReqGen: s.busEpoch,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1InHwComplete = all {
    not(s.isResetting),
    MODE != "mut_ep1_in_stall",
    s.ep1InAdded,
    s.ep1InTxRdy,
    not(s.ep1InSendStall),
    s' = {
      ...s,
      ep1InTxRdy: false,
      ep1InIrq: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1InSetStall = all {
    not(s.isResetting),
    s.ep1InAdded,
    not(s.ep1InSendStall),
    not(s.ep1InSentStall),
    s' = {
      ...s,
      ep1InSendStall: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1InHwSentStall = all {
    not(s.isResetting),
    s.ep1InAdded,
    s.ep1InSendStall,
    not(s.ep1InSentStall),
    s' = {
      ...s,
      ep1InSentStall: true,
      ep1InIrq: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1InIsr = all {
    not(s.isResetting),
    s.ep1InAdded,
    s.ep1InIrq,
    val nextSendStall =
      if (s.ep1InSentStall and MODE == "mut_sentstall_clears_sendstall") false
      else s.ep1InSendStall
    val nextSentStall =
      if (s.ep1InSentStall and MODE == "mut_sentstall_clears_sendstall") true
      else false
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep1InAbortedGen > 0 and s.ep1InAbortedGen < s.ep1InReqGen)
        s.ep1InAbortedGen
      else
        s.ep1InReqGen
    if (s.ep1InMask and not(s.ep1InTxRdy)) {
      s' = {
        ...s,
        ep1InIrq: false,
        ep1InMask: false,
        ep1InReqGen: 0,
        ep1InSendStall: nextSendStall,
        ep1InSentStall: nextSentStall,
        lastCplGen: cplGen,
        lastEvent: "EP1_IN",
        ep0LastIsrLog: List(),
      }
    } else {
      s' = {
        ...s,
        ep1InIrq: false,
        ep1InSendStall: nextSendStall,
        ep1InSentStall: nextSentStall,
        lastCplGen: 0,
        lastEvent: "NONE",
        ep0LastIsrLog: List(),
      }
    },
  }

  action ep1InClearStall = all {
    not(s.isResetting),
    s.ep1InAdded,
    s.ep1InSendStall or s.ep1InSentStall,
    s' = {
      ...s,
      ep1InSendStall: false,
      ep1InSentStall: false,
      ep1InTxRdy: false,
      ep1InIrq: false,
      ep1InMask: if (MODE == "mut_clear_stall_stale_mask") s.ep1InMask else false,
      ep1InReqGen: if (MODE == "mut_clear_stall_stale_mask" and s.ep1InMask) s.ep1InReqGen else 0,
      lastCplGen: 0,
      lastEvent: "EP1_STALL_CLEARED",
      ep0LastIsrLog: List(),
    },
  }

  action ep1OutHwArrive = all {
    not(s.isResetting),
    s.ep1OutAdded,
    not(s.ep1OutRxRdy),
    not(s.ep1OutIrq),
    not(s.ep1OutNotified),
    not(s.ep1OutSendStall),
    not(s.ep1OutSentStall),
    s' = {
      ...s,
      ep1OutRxRdy: true,
      ep1OutIrq: true,
      ep1OutReqGen: s.busEpoch,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1OutSetStall = all {
    not(s.isResetting),
    s.ep1OutAdded,
    not(s.ep1OutSendStall),
    not(s.ep1OutSentStall),
    s' = {
      ...s,
      ep1OutSendStall: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1OutHwSentStall = all {
    not(s.isResetting),
    s.ep1OutAdded,
    s.ep1OutSendStall,
    not(s.ep1OutSentStall),
    s' = {
      ...s,
      ep1OutSentStall: true,
      ep1OutIrq: true,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1OutIsr = all {
    not(s.isResetting),
    s.ep1OutAdded,
    s.ep1OutIrq,
    val nextSendStall =
      if (s.ep1OutSentStall and MODE == "mut_sentstall_clears_sendstall") false
      else s.ep1OutSendStall
    val nextSentStall =
      if (s.ep1OutSentStall and MODE == "mut_sentstall_clears_sendstall") true
      else false
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep1OutAbortedGen > 0 and s.ep1OutAbortedGen < s.ep1OutReqGen)
        s.ep1OutAbortedGen
      else
        s.ep1OutReqGen
    if (s.ep1OutRxRdy and not(s.ep1OutNotified)) {
      if (s.ep1OutMask) {
        s' = {
          ...s,
          ep1OutIrq: false,
          ep1OutMask: false,
          ep1OutNotified: true,
          ep1OutSendStall: nextSendStall,
          ep1OutSentStall: nextSentStall,
          lastCplGen: cplGen,
          lastEvent: "EP1_OUT",
          ep0LastIsrLog: List(),
        }
      } else {
        s' = {
          ...s,
          ep1OutIrq: false,
          ep1OutMask: true,
          ep1OutSendStall: nextSendStall,
          ep1OutSentStall: nextSentStall,
          lastCplGen: 0,
          lastEvent: "NONE",
          ep0LastIsrLog: List(),
        }
      }
    } else if (MODE == "mut_rx_isr_no_pktrdy_check" and not(s.ep1OutRxRdy)) {
      if (s.ep1OutMask) {
        s' = {
          ...s,
          ep1OutIrq: false,
          ep1OutMask: false,
          ep1OutNotified: true,
          ep1OutSendStall: nextSendStall,
          ep1OutSentStall: nextSentStall,
          lastCplGen: 0,
          lastEvent: "SPURIOUS_EP1_OUT",
          ep0LastIsrLog: List(),
        }
      } else {
        s' = {
          ...s,
          ep1OutIrq: false,
          ep1OutMask: true,
          ep1OutReqGen: s.busEpoch,
          ep1OutSendStall: nextSendStall,
          ep1OutSentStall: nextSentStall,
          lastCplGen: 0,
          lastEvent: "NONE",
          ep0LastIsrLog: List(),
        }
      }
    } else {
      s' = {
        ...s,
        ep1OutIrq: false,
        ep1OutSendStall: nextSendStall,
        ep1OutSentStall: nextSentStall,
        lastCplGen: 0,
        lastEvent: "NONE",
        ep0LastIsrLog: List(),
      }
    },
  }

  action ep1OutEnable = all {
    not(s.isResetting),
    s.ep1OutAdded,
    not(s.ep1OutNotified),
    not(s.ep1OutSendStall),
    val cplGen =
      if (MODE == "mut_stale_gen_after_reset" and s.ep1OutAbortedGen > 0 and s.ep1OutAbortedGen < s.ep1OutReqGen)
        s.ep1OutAbortedGen
      else
        s.ep1OutReqGen
    any {
      all {
        s.ep1OutMask,
        s.ep1OutRxRdy,
        not(s.ep1OutIrq),
        s' = {
          ...s,
          ep1OutMask: false,
          ep1OutNotified: true,
          lastCplGen: cplGen,
          lastEvent: "EP1_OUT",
          ep0LastIsrLog: List(),
        },
      },
      all {
        not(s.ep1OutMask),
        not(s.ep1OutRxRdy),
        s' = {
          ...s,
          ep1OutMask: true,
          ep1OutReqGen: s.busEpoch,
          lastCplGen: 0,
          lastEvent: "NONE",
          ep0LastIsrLog: List(),
        },
      },
    },
  }

  action ep1OutRead = all {
    not(s.isResetting),
    MODE != "mut_ep1_out_stall",
    s.ep1OutAdded,
    s.ep1OutRxRdy,
    s.ep1OutNotified,
    s' = {
      ...s,
      ep1OutRxRdy: false,
      ep1OutNotified: false,
      ep1OutReqGen: 0,
      lastCplGen: 0,
      lastEvent: "NONE",
      ep0LastIsrLog: List(),
    },
  }

  action ep1OutClearStall = all {
    not(s.isResetting),
    s.ep1OutAdded,
    s.ep1OutSendStall or s.ep1OutSentStall,
    s' = {
      ...s,
      ep1OutSendStall: false,
      ep1OutSentStall: false,
      ep1OutRxRdy: false,
      ep1OutIrq: false,
      ep1OutNotified: false,
      ep1OutMask: if (MODE == "mut_clear_stall_stale_mask") s.ep1OutMask else false,
      ep1OutReqGen: if (MODE == "mut_clear_stall_stale_mask" and s.ep1OutMask) s.ep1OutReqGen else 0,
      lastCplGen: 0,
      lastEvent: "EP1_STALL_CLEARED",
      ep0LastIsrLog: List(),
    },
  }

  action step = any {
    usbResetIrq,
    usbResetComplete,
    epAddEp0,
    epAddEp1In,
    epAddEp1Out,
    ep0SetupArrive,
    ep0GetSetupIn,
    ep0GetSetupOut,
    ep0GetSetupZero,
    ep0ArmIn,
    ep0InComplete,
    ep0InTailAndSetupIsr,
    ep0OutDataArrive,
    ep0OutEnable,
    ep0OutRead,
    ep0StatusComplete,
    ep0StatusAndSetupIsr,
    ep0SetStall,
    ep0HwSendStall,
    ep0IsrSentStall,
    ep1InArm,
    ep1InHwComplete,
    ep1InSetStall,
    ep1InHwSentStall,
    ep1InIsr,
    ep1InClearStall,
    ep1OutHwArrive,
    ep1OutSetStall,
    ep1OutHwSentStall,
    ep1OutIsr,
    ep1OutEnable,
    ep1OutRead,
    ep1OutClearStall,
  }

  action stutter = { s' = s }

  val invDomain = and {
    EP0_STATES.contains(s.ep0State),
    EVENTS.contains(s.lastEvent),
    0 <= s.epBufPtr and s.epBufPtr <= FIFO_CAP,
    0 <= s.ep0RemPkts and s.ep0RemPkts <= MAX_CTRL_PKTS,
    1 <= s.busEpoch and s.busEpoch <= MAX_BUS_EPOCH,
    0 <= s.ep0ReqGen and s.ep0ReqGen <= s.busEpoch,
    0 <= s.ep0AbortedGen and s.ep0AbortedGen < s.busEpoch,
    0 <= s.ep1InReqGen and s.ep1InReqGen <= s.busEpoch,
    0 <= s.ep1InAbortedGen and s.ep1InAbortedGen < s.busEpoch,
    0 <= s.ep1OutReqGen and s.ep1OutReqGen <= s.busEpoch,
    0 <= s.ep1OutAbortedGen and s.ep1OutAbortedGen < s.busEpoch,
    0 <= s.lastCplGen and s.lastCplGen <= s.busEpoch,
  }

  val invFifoAccounting = and {
    s.epBufPtr == expectedFifoUsed(s),
    (s.ep1InAdded or s.ep1OutAdded) implies s.ep0Added,
  }

  val invEp0Consistency = and {
    s.ep0State != "IDLE",
    not(s.ep0Added) implies (
      s.ep0State == "WAIT_SETUP"
        and s.ep0StatusNotified
        and not(s.ep0NotifyStatusNext)
        and not(s.ep0RxRdy)
        and not(s.ep0TxRdy)
        and not(s.ep0SendStall)
        and not(s.ep0SentStall)
        and not(s.ep0OutMask)
        and not(s.ep0OutNotified)
        and s.ep0RemPkts == 0
        and not(s.ep0IsIn)
        and not(s.ep0LastIn)
    ),
    s.ep0State == "WAIT_SETUP" implies (
      not(s.ep0TxRdy)
        and not(s.ep0NotifyStatusNext)
        and not(s.ep0OutMask)
        and not(s.ep0OutNotified)
        and s.ep0RemPkts == 0
        and not(s.ep0IsIn)
        and not(s.ep0LastIn)
        and (s.ep0RxRdy == not(s.ep0StatusNotified))
    ),
    s.ep0State == "DATA_IN" implies (
      s.ep0IsIn
        and not(s.ep0StatusNotified)
        and not(s.ep0NotifyStatusNext)
        and not(s.ep0RxRdy)
        and not(s.ep0SendStall)
        and not(s.ep0SentStall)
        and not(s.ep0OutMask)
        and not(s.ep0OutNotified)
        and (s.ep0TxRdy implies (s.ep0LastIn == (s.ep0RemPkts == 0)))
        and (not(s.ep0TxRdy) implies (s.ep0RemPkts > 0 and not(s.ep0LastIn)))
    ),
    s.ep0State == "DATA_OUT" implies (
      not(s.ep0IsIn)
        and not(s.ep0LastIn)
        and not(s.ep0StatusNotified)
        and not(s.ep0NotifyStatusNext)
        and not(s.ep0TxRdy)
        and not(s.ep0SendStall)
        and not(s.ep0SentStall)
        and s.ep0RemPkts > 0
        and (s.ep0OutNotified implies (s.ep0RxRdy and not(s.ep0OutMask)))
    ),
    s.ep0State == "STATUS" implies (
      s.ep0NotifyStatusNext
        and not(s.ep0StatusNotified)
        and not(s.ep0RxRdy)
        and not(s.ep0TxRdy)
        and not(s.ep0SendStall)
        and not(s.ep0SentStall)
        and not(s.ep0OutMask)
        and not(s.ep0OutNotified)
        and s.ep0RemPkts == 0
        and (s.ep0LastIn == s.ep0IsIn)
    ),
    not(s.ep0SendStall and s.ep0SentStall),
    (s.ep0SendStall or s.ep0SentStall) implies (s.ep0State == "WAIT_SETUP" and s.ep0StatusNotified),
  }

  val invEpnStallContract = and {
    not(s.ep1InAdded) implies (not(s.ep1InSendStall) and not(s.ep1InSentStall)),
    not(s.ep1OutAdded) implies (not(s.ep1OutSendStall) and not(s.ep1OutSentStall)),
    s.ep1InSentStall implies s.ep1InSendStall,
    s.ep1OutSentStall implies s.ep1OutSendStall,
  }

  val invRxOutNotifyValid = and {
    s.ep1OutNotified implies (s.ep1OutAdded and s.ep1OutRxRdy and not(s.ep1OutMask)),
    s.lastEvent != "SPURIOUS_EP1_OUT",
  }

  val invEpnTransferConsistency = and {
    not(s.ep1InAdded) implies (not(s.ep1InTxRdy) and not(s.ep1InMask) and not(s.ep1InIrq)),
    not(s.ep1OutAdded) implies (not(s.ep1OutRxRdy) and not(s.ep1OutMask) and not(s.ep1OutIrq) and not(s.ep1OutNotified)),
    s.ep1InTxRdy implies s.ep1InMask,
    (s.ep1InMask and not(s.ep1InTxRdy)) implies s.ep1InIrq,
    (s.ep1OutIrq and not(s.ep1OutSentStall)) implies (s.ep1OutRxRdy and not(s.ep1OutNotified)),
  }

  val invEp0IsrOrder = and {
    s.ep0LastIsrLog.length() <= 3,
    s.ep0LastIsrLog.indices().forall(i =>
      EP0_CB_EVENTS.contains(s.ep0LastIsrLog[i].ev)
        and Set(0, 1).contains(s.ep0LastIsrLog[i].tx)
        and ((s.ep0LastIsrLog[i].ev != "SETUP") implies (s.ep0LastIsrLog[i].tx == 0))
        and ((s.ep0LastIsrLog[i].ev == "SETUP" and s.ep0LastIsrLog.length() > 1) implies (s.ep0LastIsrLog[i].tx == 1))
    ),
    s.ep0LastIsrLog.indices().forall(i =>
      s.ep0LastIsrLog.indices().forall(j =>
        (i < j) implies and {
          s.ep0LastIsrLog[i].ev != s.ep0LastIsrLog[j].ev,
          s.ep0LastIsrLog[i].tx <= s.ep0LastIsrLog[j].tx,
          (s.ep0LastIsrLog[i].ev == "STATUS") implies (s.ep0LastIsrLog[j].ev != "EP0_IN"),
          (s.ep0LastIsrLog[i].ev == "SETUP") implies (s.ep0LastIsrLog[j].ev != "EP0_IN" and s.ep0LastIsrLog[j].ev != "STATUS"),
        }
      )
    ),
    (s.ep0LastIsrLog.indices().exists(i => s.ep0LastIsrLog[i].ev == "SETUP" and s.ep0LastIsrLog[i].tx == 1)) implies (
      s.ep0LastIsrLog.indices().exists(j => s.ep0LastIsrLog[j].ev == "STATUS" and s.ep0LastIsrLog[j].tx == 0)
        and s.ep0State == "WAIT_SETUP"
        and s.ep0RxRdy
        and not(s.ep0StatusNotified)
        and not(s.ep0NotifyStatusNext)
    ),
  }

  val invEpGenAttribution = and {
    (s.ep0State == "WAIT_SETUP" and s.ep0StatusNotified) implies (s.ep0ReqGen == 0),
    not(s.ep0State == "WAIT_SETUP" and s.ep0StatusNotified) implies (s.ep0ReqGen == s.busEpoch),
    s.ep1InMask implies (s.ep1InReqGen == s.busEpoch),
    not(s.ep1InMask) implies (s.ep1InReqGen == 0),
    (s.ep1OutRxRdy or s.ep1OutMask or s.ep1OutNotified) implies (s.ep1OutReqGen == s.busEpoch),
    not(s.ep1OutRxRdy or s.ep1OutMask or s.ep1OutNotified) implies (s.ep1OutReqGen == 0),
    EP0_CPL_EVENTS.contains(s.lastEvent) implies (s.lastCplGen == s.busEpoch and s.lastCplGen > s.ep0AbortedGen),
    (s.lastEvent == "EP1_IN") implies (s.lastCplGen == s.busEpoch and s.lastCplGen > s.ep1InAbortedGen),
    (s.lastEvent == "EP1_OUT") implies (s.lastCplGen == s.busEpoch and s.lastCplGen > s.ep1OutAbortedGen),
    not(CPL_EVENTS.contains(s.lastEvent)) implies (s.lastCplGen == 0),
  }

  val invAll = and {
    invDomain,
    invFifoAccounting,
    invEp0Consistency,
    invEp0IsrOrder,
    invEpnStallContract,
    invRxOutNotifyValid,
    invEpnTransferConsistency,
    invEpGenAttribution,
  }

  pure val EP0_ADDED_DOMAIN = Set(
    { st: "WAIT_SETUP", rem: 0, isIn: false, lastIn: false, rx: false, tx: false, stNot: true, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "WAIT_SETUP", rem: 0, isIn: false, lastIn: false, rx: false, tx: false, stNot: true, stNext: false, sStall: true, sentStall: false, outM: false, outN: false },
    { st: "WAIT_SETUP", rem: 0, isIn: false, lastIn: false, rx: false, tx: false, stNot: true, stNext: false, sStall: false, sentStall: true, outM: false, outN: false },
    { st: "WAIT_SETUP", rem: 0, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_IN", rem: 1, isIn: true, lastIn: false, rx: false, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_IN", rem: 2, isIn: true, lastIn: false, rx: false, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_IN", rem: 0, isIn: true, lastIn: true, rx: false, tx: true, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_IN", rem: 1, isIn: true, lastIn: false, rx: false, tx: true, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_IN", rem: 2, isIn: true, lastIn: false, rx: false, tx: true, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_OUT", rem: 1, isIn: false, lastIn: false, rx: false, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_OUT", rem: 1, isIn: false, lastIn: false, rx: false, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: true, outN: false },
    { st: "DATA_OUT", rem: 1, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_OUT", rem: 1, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: true, outN: false },
    { st: "DATA_OUT", rem: 1, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: true },
    { st: "DATA_OUT", rem: 2, isIn: false, lastIn: false, rx: false, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_OUT", rem: 2, isIn: false, lastIn: false, rx: false, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: true, outN: false },
    { st: "DATA_OUT", rem: 2, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "DATA_OUT", rem: 2, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: true, outN: false },
    { st: "DATA_OUT", rem: 2, isIn: false, lastIn: false, rx: true, tx: false, stNot: false, stNext: false, sStall: false, sentStall: false, outM: false, outN: true },
    { st: "STATUS", rem: 0, isIn: false, lastIn: false, rx: false, tx: false, stNot: false, stNext: true, sStall: false, sentStall: false, outM: false, outN: false },
    { st: "STATUS", rem: 0, isIn: true, lastIn: true, rx: false, tx: false, stNot: false, stNext: true, sStall: false, sentStall: false, outM: false, outN: false }
  )

  pure val EP1_IN_DOMAIN =
    tuples(Bool, Bool, Bool, Bool, Bool).filter(t =>
      (t._5 implies t._4)
        and (t._1 implies t._2)
        and ((t._2 and not(t._1)) implies t._3)
    )

  pure val EP1_OUT_DOMAIN =
    tuples(Bool, Bool, Bool, Bool, Bool, Bool).filter(t =>
      (t._5 implies t._4)
        and (t._6 implies (t._1 and not(t._2)))
        and ((t._3 and not(t._5)) implies (t._1 and not(t._6)))
    )

  action initDomain = {
    nondet isResetting = oneOf(Bool)
    nondet busEpoch = oneOf(1.to(MAX_BUS_EPOCH))
    nondet ep0AbortedGen = oneOf(if (busEpoch > 1) Set(0, 1) else Set(0))
    nondet ep1InAbortedGen = oneOf(if (busEpoch > 1) Set(0, 1) else Set(0))
    nondet ep1OutAbortedGen = oneOf(if (busEpoch > 1) Set(0, 1) else Set(0))
    any {
      s' = {
        isResetting: isResetting,
        epBufPtr: 0,
        ep0Added: false,
        ep0State: "WAIT_SETUP",
        ep0RemPkts: 0,
        ep0IsIn: false,
        ep0LastIn: false,
        ep0RxRdy: false,
        ep0TxRdy: false,
        ep0StatusNotified: true,
        ep0NotifyStatusNext: false,
        ep0SendStall: false,
        ep0SentStall: false,
        ep0OutMask: false,
        ep0OutNotified: false,
        ep1InAdded: false,
        ep1InTxRdy: false,
        ep1InMask: false,
        ep1InIrq: false,
        ep1InSendStall: false,
        ep1InSentStall: false,
        ep1OutAdded: false,
        ep1OutRxRdy: false,
        ep1OutMask: false,
        ep1OutIrq: false,
        ep1OutSendStall: false,
        ep1OutSentStall: false,
        ep1OutNotified: false,
        busEpoch: busEpoch,
        ep0ReqGen: 0,
        ep0AbortedGen: ep0AbortedGen,
        ep1InReqGen: 0,
        ep1InAbortedGen: ep1InAbortedGen,
        ep1OutReqGen: 0,
        ep1OutAbortedGen: ep1OutAbortedGen,
        lastCplGen: 0,
        lastEvent: "NONE",
        ep0LastIsrLog: List(),
      },
      {
        nondet ep0 = oneOf(EP0_ADDED_DOMAIN)
        nondet ep1InAdded = oneOf(Bool)
        nondet ep1OutAdded = oneOf(Bool)
        nondet inT = oneOf(if (ep1InAdded) EP1_IN_DOMAIN else Set((false, false, false, false, false)))
        nondet outT = oneOf(if (ep1OutAdded) EP1_OUT_DOMAIN else Set((false, false, false, false, false, false)))
        s' = {
          isResetting: isResetting,
          epBufPtr: 1 + (if (ep1InAdded) 1 else 0) + (if (ep1OutAdded) 1 else 0),
          ep0Added: true,
          ep0State: ep0.st,
          ep0RemPkts: ep0.rem,
          ep0IsIn: ep0.isIn,
          ep0LastIn: ep0.lastIn,
          ep0RxRdy: ep0.rx,
          ep0TxRdy: ep0.tx,
          ep0StatusNotified: ep0.stNot,
          ep0NotifyStatusNext: ep0.stNext,
          ep0SendStall: ep0.sStall,
          ep0SentStall: ep0.sentStall,
          ep0OutMask: ep0.outM,
          ep0OutNotified: ep0.outN,
          ep1InAdded: ep1InAdded,
          ep1InTxRdy: inT._1,
          ep1InMask: inT._2,
          ep1InIrq: inT._3,
          ep1InSendStall: inT._4,
          ep1InSentStall: inT._5,
          ep1OutAdded: ep1OutAdded,
          ep1OutRxRdy: outT._1,
          ep1OutMask: outT._2,
          ep1OutIrq: outT._3,
          ep1OutSendStall: outT._4,
          ep1OutSentStall: outT._5,
          ep1OutNotified: outT._6,
          busEpoch: busEpoch,
          ep0ReqGen: if (ep0.st == "WAIT_SETUP" and ep0.stNot) 0 else busEpoch,
          ep0AbortedGen: ep0AbortedGen,
          ep1InReqGen: if (ep1InAdded and inT._2) busEpoch else 0,
          ep1InAbortedGen: ep1InAbortedGen,
          ep1OutReqGen: if (ep1OutAdded and (outT._1 or outT._2 or outT._6)) busEpoch else 0,
          ep1OutAbortedGen: ep1OutAbortedGen,
          lastCplGen: 0,
          lastEvent: "NONE",
          ep0LastIsrLog: List(),
        }
      },
    }
  }

  val witnessEp0ControlInComplete = s.lastEvent == "STATUS_IN" and s.ep0State == "WAIT_SETUP"
  val witnessEp0InTailSetupSameIsr = s.lastEvent == "EP0_IN_STATUS_SETUP" and s.ep0State == "WAIT_SETUP" and s.ep0RxRdy
  val witnessEp0ControlOutComplete = s.ep0State == "STATUS" and not(s.ep0IsIn) and s.lastEvent == "EP0_OUT"
  val witnessEp0ZeroLenComplete = s.ep0State == "STATUS" and not(s.ep0IsIn) and s.lastEvent == "SETUP_ZERO"
  val witnessEp0StallRecovered = s.lastEvent == "EP0_STALL_RECOVERED" and s.ep0State == "WAIT_SETUP"
  val witnessEp1InComplete = s.lastEvent == "EP1_IN" and not(s.ep1InMask)
  val witnessEp1OutComplete = s.lastEvent == "EP1_OUT" and s.ep1OutNotified
  val witnessEp1StallCleared = s.lastEvent == "EP1_STALL_CLEARED"
  val witnessUsbResetReclaimed = s.lastEvent == "RESET_RECLAIMED" and s.epBufPtr == 0

  val witnessEp0PostResetGenComplete =
    s.busEpoch > 1 and s.ep0AbortedGen > 0 and s.ep0AbortedGen < s.lastCplGen and s.lastCplGen == s.busEpoch and EP0_CPL_EVENTS.contains(s.lastEvent)
  val witnessEp1InPostResetGenComplete =
    s.busEpoch > 1 and s.ep1InAbortedGen > 0 and s.ep1InAbortedGen < s.lastCplGen and s.lastCplGen == s.busEpoch and s.lastEvent == "EP1_IN"
  val witnessEp1OutPostResetGenComplete =
    s.busEpoch > 1 and s.ep1OutAbortedGen > 0 and s.ep1OutAbortedGen < s.lastCplGen and s.lastCplGen == s.busEpoch and s.lastEvent == "EP1_OUT"

  val noWitnessEp0ControlInComplete = not(not(s.isResetting) and witnessEp0ControlInComplete)
  val noWitnessEp1InComplete = not(not(s.isResetting) and witnessEp1InComplete)
  val noWitnessEp1OutComplete = not(not(s.isResetting) and witnessEp1OutComplete)
  val noWitnessEp0PostResetGenComplete = not(not(s.isResetting) and witnessEp0PostResetGenComplete)
  val noWitnessEp1InPostResetGenComplete = not(not(s.isResetting) and witnessEp1InPostResetGenComplete)
  val noWitnessEp1OutPostResetGenComplete = not(not(s.isResetting) and witnessEp1OutPostResetGenComplete)

  temporal propEp0Progress =
    (ep0ArmIn.weakFair(s)
      and ep0InComplete.weakFair(s)
      and ep0OutDataArrive.weakFair(s)
      and ep0OutEnable.weakFair(s)
      and ep0OutRead.weakFair(s)
      and ep0StatusComplete.weakFair(s)) implies
      always((not(s.isResetting) and s.ep0State != "WAIT_SETUP") implies
        eventually(
          s.isResetting
            or s.ep0SendStall
            or s.ep0SentStall
            or (s.ep0State == "WAIT_SETUP"
              and Set("STATUS_IN", "STATUS_OUT", "STATUS_ZERO", "EP0_IN_STATUS_SETUP", "STATUS_SETUP").contains(s.lastEvent))
        ))

  temporal propEpnProgress =
    (ep1InHwComplete.weakFair(s)
      and ep1InIsr.weakFair(s)
      and ep1OutIsr.weakFair(s)
      and ep1OutEnable.weakFair(s)
      and ep1OutRead.weakFair(s)) implies and {
        always((not(s.isResetting) and s.ep1InMask and not(s.ep1InSendStall) and not(s.ep1InSentStall)) implies
          eventually(
            s.isResetting
              or s.ep1InSendStall
              or s.ep1InSentStall
              or (not(s.ep1InMask) and s.lastEvent == "EP1_IN")
          )),
        always((not(s.isResetting) and s.ep1OutRxRdy and not(s.ep1OutNotified) and not(s.ep1OutSendStall) and not(s.ep1OutSentStall)) implies
          eventually(
            s.isResetting
              or s.ep1OutSendStall
              or s.ep1OutSentStall
              or (s.ep1OutNotified and s.lastEvent == "EP1_OUT")
          )),
        always((not(s.isResetting) and s.ep1OutRxRdy and not(s.ep1OutSendStall) and not(s.ep1OutSentStall)) implies
          eventually(
            s.isResetting
              or s.ep1OutSendStall
              or s.ep1OutSentStall
              or (not(s.ep1OutRxRdy) and not(s.ep1OutNotified))
          )),
      }

  temporal propLiveness =
    (usbResetComplete.weakFair(s)
      and ep0ArmIn.weakFair(s)
      and ep0InComplete.weakFair(s)
      and ep0OutDataArrive.weakFair(s)
      and ep0OutEnable.weakFair(s)
      and ep0OutRead.weakFair(s)
      and ep0StatusComplete.weakFair(s)
      and ep0HwSendStall.weakFair(s)
      and ep0IsrSentStall.weakFair(s)
      and ep1InHwComplete.weakFair(s)
      and ep1InIsr.weakFair(s)
      and ep1InClearStall.weakFair(s)
      and ep1OutIsr.weakFair(s)
      and ep1OutEnable.weakFair(s)
      and ep1OutRead.weakFair(s)
      and ep1OutClearStall.weakFair(s)) implies and {
        always(s.isResetting implies eventually(not(s.isResetting))),
        always(s.ep0State != "WAIT_SETUP" implies eventually(s.ep0State == "WAIT_SETUP")),
        always(s.ep1InMask implies eventually(not(s.ep1InMask))),
        always(s.ep1OutRxRdy implies eventually(not(s.ep1OutRxRdy))),
      }
}

module vsf_musb_dcd {
  import vsf_musb_dcd_core(MODE = "contract").*
}

module vsf_musb_dcd_m_sentstall_clears_sendstall {
  import vsf_musb_dcd_core(MODE = "mut_sentstall_clears_sendstall").*
}

module vsf_musb_dcd_m_rx_isr_no_pktrdy_check {
  import vsf_musb_dcd_core(MODE = "mut_rx_isr_no_pktrdy_check").*
}

module vsf_musb_dcd_m_ep0_in_reentrant_overwrite {
  import vsf_musb_dcd_core(MODE = "mut_ep0_in_reentrant_overwrite").*
}

module vsf_musb_dcd_m_fifo_no_reset_reclaim {
  import vsf_musb_dcd_core(MODE = "mut_fifo_no_reset_reclaim").*
}

module vsf_musb_dcd_m_clear_stall_stale_mask {
  import vsf_musb_dcd_core(MODE = "mut_clear_stall_stale_mask").*
}

module vsf_musb_dcd_m_ep0_swap_status_setup {
  import vsf_musb_dcd_core(MODE = "mut_ep0_swap_status_setup").*
}

module vsf_musb_dcd_m_ep0_status_stall {
  import vsf_musb_dcd_core(MODE = "mut_ep0_status_stall").*
}

module vsf_musb_dcd_m_ep1_in_stall {
  import vsf_musb_dcd_core(MODE = "mut_ep1_in_stall").*
}

module vsf_musb_dcd_m_ep1_out_stall {
  import vsf_musb_dcd_core(MODE = "mut_ep1_out_stall").*
}

module vsf_musb_dcd_m_stale_gen_after_reset {
  import vsf_musb_dcd_core(MODE = "mut_stale_gen_after_reset").*
}
