// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_base", "main": "vsf_usbd", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_ind_closure", "main": "vsf_usbd", "expect": "pass", "init": "initDomain", "invariants": ["invAll"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_live_ctrl", "main": "vsf_usbd_liveness", "expect": "pass", "invariants": ["invAll"], "temporal": "propCtrlTerminates", "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_live_ep", "main": "vsf_usbd_liveness", "expect": "pass", "invariants": ["invAll"], "temporal": "propEpTransTerminates", "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_live_wakeup", "main": "vsf_usbd_liveness", "expect": "pass", "invariants": ["invAll"], "temporal": "propWakeupCompletes", "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_reset_keeps_trans", "main": "vsf_usbd_m_reset_keeps_trans", "expect": "violation", "invariants": ["invResetClearsTrans"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_set_addr_when_configured", "main": "vsf_usbd_m_set_addr_when_configured", "expect": "violation", "invariants": ["invSetAddrGuard"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_setup_no_abort_ep0", "main": "vsf_usbd_m_setup_no_abort_ep0", "expect": "violation", "invariants": ["invNoTransCycle"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_ep_get_status_rejects_in", "main": "vsf_usbd_m_ep_get_status_rejects_in", "expect": "violation", "invariants": ["invEpGetStatusIn"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_missing_zlp", "main": "vsf_usbd_m_missing_zlp", "expect": "violation", "invariants": ["invZlpExact"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_clear_halt_unmapped", "main": "vsf_usbd_m_clear_halt_unmapped", "expect": "violation", "invariants": ["invClearHaltMapped"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}, {"id": "vsf_usbd_m_ignore_ep0_in_reject", "main": "vsf_usbd_m_ignore_ep0_in_reject", "expect": "violation", "invariants": ["invEp0StartFailTerminates"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_ignore_ep0_out_reject", "main": "vsf_usbd_m_ignore_ep0_out_reject", "expect": "violation", "invariants": ["invEp0StartFailTerminates"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_set_cfg_no_rollback", "main": "vsf_usbd_m_set_cfg_no_rollback", "expect": "violation", "invariants": ["invCfgFailRollback"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_defer_ep_init_to_status", "main": "vsf_usbd_m_defer_ep_init_to_status", "expect": "violation", "invariants": ["invSetCfgStagedWindow"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_early_publish_configured", "main": "vsf_usbd_m_early_publish_configured", "expect": "violation", "invariants": ["invSetCfgStagedWindow"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_swap_in_packets", "main": "vsf_usbd_m_swap_in_packets", "expect": "violation", "invariants": ["invPacketBytes"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_wrong_offset_pkt", "main": "vsf_usbd_m_wrong_offset_pkt", "expect": "violation", "invariants": ["invPacketBytes"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_w_set_cfg_pre_status", "main": "vsf_usbd", "expect": "violation", "invariants": ["not(witnessSetCfgPreStatus)"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_w_set_cfg_rollback", "main": "vsf_usbd", "expect": "violation", "invariants": ["not(witnessSetCfgRollback)"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_w_ctrl_zlp", "main": "vsf_usbd", "expect": "violation", "invariants": ["not(witnessCtrlZlp)"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_w_ep_in_zlp", "main": "vsf_usbd", "expect": "violation", "invariants": ["not(witnessEpInZlp)"], "source": "VSF spec vsf_usbd"}, {"id": "vsf_usbd_m_ifs_oob_read", "main": "vsf_usbd_m_ifs_oob_read", "expect": "violation", "invariants": ["invIfsBounds"], "source": "test/spec/quint/README.md \u00a7vsf_usbd"}]}
module vsf_usbd_core {
  const MODE: str
  const PREEMPT_SETUP: bool

  pure val MPS = 2
  pure val EP_IN = 1
  pure val EP_OUT = 2
  pure val EP_UNMAPPED = 3
  pure val DESC_BYTES = List(11, 12, 13, 14)
  pure val STATUS_BYTES = List(21, 22)
  pure val VENDOR_OUT_BYTES = List(31, 32, 33, 34)
  pure val EP_IN_BYTES = List(41, 42, 43, 44)
  pure val EP_OUT_BYTES = List(51, 52, 53, 54)

  type UsbdState = {
    bus: str,
    preSuspend: str,
    addr: int,
    cfg: int,
    configured: bool,
    alt: int,
    ifs0Inited: bool,
    ifs1Inited: bool,
    epsAdded: bool,
    lastCfgFailIfs0Init: int,
    lastCfgFailIfs0Fini: int,
    remoteWakeup: bool,
    wakeupPending: bool,
    ctrlStage: str,
    ctrlOp: str,
    ctrlTotal: int,
    ctrlRem: int,
    ctrlZlp: bool,
    ctrlNeedZlp: bool,
    ctrlArg: int,
    ctrlBuf: List[int],
    ep0InList: bool,
    epInActive: bool,
    epInTotal: int,
    epInRem: int,
    epInZlp: bool,
    epInHalted: bool,
    epInBuf: List[int],
    epOutActive: bool,
    epOutTotal: int,
    epOutRem: int,
    epOutHalted: bool,
    epOutBuf: List[int],
    faultTransCycle: bool,
    faultResetStale: bool,
    faultBadSetAddr: bool,
    faultEpGetStatusIn: bool,
    faultClearHaltUnmapped: bool,
    faultMissingZlp: bool,
    faultEp0InStartFail: bool,
    faultEp0OutStartFail: bool,
    faultCfgNoRollback: bool,
    faultDeferEpInit: bool,
    faultEarlyConfigured: bool,
    faultPacketBytes: bool,
    faultIfsOobRead: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
  }

  var s: UsbdState
  val vars = s

  pure val initState: UsbdState = {
    bus: "detached",
    preSuspend: "none",
    addr: 0,
    cfg: 0,
    configured: false,
    alt: 0,
    ifs0Inited: false,
    ifs1Inited: false,
    epsAdded: false,
    lastCfgFailIfs0Init: 0,
    lastCfgFailIfs0Fini: 0,
    remoteWakeup: false,
    wakeupPending: false,
    ctrlStage: "idle",
    ctrlOp: "none",
    ctrlTotal: 0,
    ctrlRem: 0,
    ctrlZlp: false,
    ctrlNeedZlp: false,
    ctrlArg: 0,
    ctrlBuf: List(),
    ep0InList: false,
    epInActive: false,
    epInTotal: 0,
    epInRem: 0,
    epInZlp: false,
    epInHalted: false,
    epInBuf: List(),
    epOutActive: false,
    epOutTotal: 0,
    epOutRem: 0,
    epOutHalted: false,
    epOutBuf: List(),
    faultTransCycle: false,
    faultResetStale: false,
    faultBadSetAddr: false,
    faultEpGetStatusIn: false,
    faultClearHaltUnmapped: false,
    faultMissingZlp: false,
    faultEp0InStartFail: false,
    faultEp0OutStartFail: false,
    faultCfgNoRollback: false,
    faultDeferEpInit: false,
    faultEarlyConfigured: false,
    faultPacketBytes: false,
    faultIfsOobRead: false,
    negRejectSeen: false,
    negDomainOk: true,
  }

  pure def isConfigured(st: UsbdState): bool =
    st.bus == "configured" or (st.bus == "suspended" and st.preSuspend == "configured")

  pure def isBusActive(st: UsbdState): bool =
    st.bus == "default" or st.bus == "addressed" or st.bus == "configured"

  pure def setupAllowed(st: UsbdState): bool =
    isBusActive(st) and (PREEMPT_SETUP or st.ctrlStage == "idle" or st.ctrlStage == "stalled")

  pure def clearCtrl(st: UsbdState, stage: str): UsbdState = {
    ...st,
    ctrlStage: stage,
    ctrlOp: "none",
    ctrlTotal: 0,
    ctrlRem: 0,
    ctrlZlp: false,
    ctrlNeedZlp: false,
    ctrlArg: 0,
    ctrlBuf: List(),
    ep0InList: false,
    lastCfgFailIfs0Init: 0,
    lastCfgFailIfs0Fini: 0,
  }

  pure def clearDataEps(st: UsbdState): UsbdState = {
    ...st,
    epInActive: false,
    epInTotal: 0,
    epInRem: 0,
    epInZlp: false,
    epInHalted: false,
    epInBuf: List(),
    epOutActive: false,
    epOutTotal: 0,
    epOutRem: 0,
    epOutHalted: false,
    epOutBuf: List(),
  }

  pure def ctrlInSource(op: str): List[int] =
    if (op == "get_desc") DESC_BYTES else STATUS_BYTES

  action init = {
    s' = initState
  }

  action usbAttach = all {
    s.bus == "detached",
    s' = { ...initState, bus: "default" },
  }

  action usbDetach = all {
    s.bus != "detached",
    s' = initState,
  }

  action usbReset = all {
    s.bus != "detached",
    val hadTrans = s.ep0InList or s.epInActive or s.epOutActive
    val keepTrans = MODE == "reset_keeps_trans"
    s' = {
      ...initState,
      bus: "default",
      ep0InList: if (keepTrans) s.ep0InList else false,
      epInActive: if (keepTrans) s.epInActive else false,
      epInTotal: if (keepTrans) s.epInTotal else 0,
      epInRem: if (keepTrans) s.epInRem else 0,
      epInZlp: if (keepTrans) s.epInZlp else false,
      epInBuf: if (keepTrans) s.epInBuf else List(),
      epOutActive: if (keepTrans) s.epOutActive else false,
      epOutTotal: if (keepTrans) s.epOutTotal else 0,
      epOutRem: if (keepTrans) s.epOutRem else 0,
      epOutBuf: if (keepTrans) s.epOutBuf else List(),
      faultResetStale: s.faultResetStale or (keepTrans and hadTrans),
    },
  }

  action usbSuspend = all {
    isBusActive(s),
    s.ctrlStage == "idle" or s.ctrlStage == "stalled",
    s' = {
      ...s,
      bus: "suspended",
      preSuspend: s.bus,
      wakeupPending: false,
    },
  }

  action triggerWakeup = all {
    s.bus == "suspended",
    s.remoteWakeup,
    not(s.wakeupPending),
    s' = { ...s, wakeupPending: true },
  }

  action usbResume = all {
    s.bus == "suspended",
    s' = {
      ...s,
      bus: s.preSuspend,
      preSuspend: "none",
      wakeupPending: false,
    },
  }

  action setupSetAddress(newAddr: int): bool = all {
    setupAllowed(s),
    Set(0, 1, 2).contains(newAddr),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    val badAddr = newAddr > 1
    val cfgBlocked =
      if (MODE == "set_addr_when_configured") (s.cfg > 1)
      else (isConfigured(s) or s.cfg != 0)
    if (badAddr or cfgBlocked) {
      s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
    } else {
      s' = {
        ...clearCtrl(s, "status_in"),
        ctrlOp: "set_addr",
        ctrlArg: newAddr,
        faultTransCycle: s.faultTransCycle or abortedCycle,
        faultBadSetAddr: s.faultBadSetAddr or isConfigured(s),
      }
    },
  }

  action setupSetConfiguration(newCfg: int, failIfs1: bool): bool = all {
    setupAllowed(s),
    s.bus == "addressed" or s.bus == "configured",
    Set(0, 1, 2, 3).contains(newCfg),
    failIfs1 implies (newCfg == 2),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    if (newCfg > 2) {
      s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
    } else if (newCfg == 0) {
      val base = clearDataEps(clearCtrl(s, "status_in"))
      s' = {
        ...base,
        bus: "addressed",
        cfg: 0,
        configured: false,
        alt: 0,
        ifs0Inited: false,
        ifs1Inited: false,
        epsAdded: false,
        ctrlOp: "set_cfg",
        ctrlArg: 0,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    } else if (newCfg == 2 and failIfs1) {
      val noRb = MODE == "set_cfg_no_rollback"
      val base = clearDataEps(clearCtrl(s, "stalled"))
      s' = {
        ...base,
        bus: "addressed",
        cfg: 0,
        configured: false,
        alt: 0,
        ifs0Inited: noRb,
        ifs1Inited: false,
        epsAdded: false,
        lastCfgFailIfs0Init: 1,
        lastCfgFailIfs0Fini: if (noRb) 0 else 1,
        faultTransCycle: s.faultTransCycle or abortedCycle,
        faultCfgNoRollback: s.faultCfgNoRollback or noRb,
      }
    } else {
      val earlyCfg = MODE == "early_publish_configured"
      val deferEp = MODE == "defer_ep_init_to_status"
      val base = clearDataEps(clearCtrl(s, "status_in"))
      s' = {
        ...base,
        bus: if (earlyCfg) "configured" else "addressed",
        cfg: newCfg,
        configured: earlyCfg,
        alt: 0,
        ifs0Inited: true,
        ifs1Inited: newCfg == 2,
        epsAdded: not(deferEp),
        ctrlOp: "set_cfg",
        ctrlArg: newCfg,
        faultTransCycle: s.faultTransCycle or abortedCycle,
        faultDeferEpInit: s.faultDeferEpInit or deferEp,
        faultEarlyConfigured: s.faultEarlyConfigured or earlyCfg,
      }
    },
  }

  action setupSetInterface(ifs: int, newAlt: int): bool = all {
    setupAllowed(s),
    s.bus == "configured",
    Set(0, 1).contains(ifs),
    Set(0, 1).contains(newAlt),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    if (ifs != 0) {
      s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
    } else {
      s' = {
        ...clearCtrl(s, "status_in"),
        ctrlOp: "set_ifs",
        ctrlArg: newAlt,
        alt: newAlt,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    },
  }

  action setupIfsBoundsCheck(ifs: int, isGet: bool): bool = all {
    setupAllowed(s),
    Set(0, 1, 2, 256).contains(ifs),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    val numIfs = if (s.cfg == 2) 2 else 1
    val oob = ifs >= numIfs
    val derefBeforeCheck = (MODE == "ifs_oob_read") and oob
    if (oob) {
      s' = {
        ...clearCtrl(s, "stalled"),
        faultTransCycle: s.faultTransCycle or abortedCycle,
        faultIfsOobRead: s.faultIfsOobRead or derefBeforeCheck,
      }
    } else if (isGet) {
      s' = {
        ...clearCtrl(s, "data_in"),
        ctrlOp: "get_status_ep",
        ctrlTotal: 2,
        ctrlRem: 2,
        ctrlZlp: false,
        ctrlNeedZlp: false,
        ctrlArg: 0,
        ep0InList: true,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    } else if (s.bus == "configured") {
      s' = {
        ...clearCtrl(s, "status_in"),
        ctrlOp: "set_ifs",
        ctrlArg: 0,
        alt: 0,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    } else {
      s' = {
        ...clearCtrl(s, "stalled"),
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    },
  }

  action setupClearFeatureHalt(ep: int): bool = all {
    setupAllowed(s),
    Set(0, EP_IN, EP_OUT, EP_UNMAPPED).contains(ep),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    val mapped = (ep == 0) or (isConfigured(s) and (ep == EP_IN or ep == EP_OUT))
    if (not(mapped) and MODE != "clear_halt_unmapped") {
      s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
    } else {
      s' = {
        ...clearCtrl(s, "status_in"),
        ctrlOp: "clear_halt",
        ctrlArg: ep,
        epInHalted: if (ep == EP_IN) false else s.epInHalted,
        epOutHalted: if (ep == EP_OUT) false else s.epOutHalted,
        faultTransCycle: s.faultTransCycle or abortedCycle,
        faultClearHaltUnmapped: s.faultClearHaltUnmapped or not(mapped),
      }
    },
  }

  action setupSetFeatureWakeup(enable: bool): bool = all {
    setupAllowed(s),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    s' = {
      ...clearCtrl(s, "status_in"),
      ctrlOp: "set_wakeup",
      ctrlArg: if (enable) 1 else 0,
      remoteWakeup: enable,
      faultTransCycle: s.faultTransCycle or abortedCycle,
    },
  }

  action setupGetStatusEp(ep: int, ep0Reject: bool): bool = all {
    setupAllowed(s),
    Set(0, EP_IN, EP_OUT).contains(ep),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    val mapped = (ep == 0) or isConfigured(s)
    if (not(mapped)) {
      s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
    } else if (MODE == "ep_get_status_rejects_in") {
      s' = {
        ...clearCtrl(s, "stalled"),
        faultTransCycle: s.faultTransCycle or abortedCycle,
        faultEpGetStatusIn: true,
      }
    } else if (ep0Reject) {
      if (MODE == "ignore_ep0_in_reject") {
        s' = {
          ...clearCtrl(s, "data_in"),
          ctrlOp: "get_status_ep",
          ctrlTotal: 2,
          ctrlRem: 2,
          ctrlArg: ep,
          ep0InList: false,
          faultTransCycle: s.faultTransCycle or abortedCycle,
          faultEp0InStartFail: true,
        }
      } else {
        s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
      }
    } else {
      s' = {
        ...clearCtrl(s, "data_in"),
        ctrlOp: "get_status_ep",
        ctrlTotal: 2,
        ctrlRem: 2,
        ctrlZlp: false,
        ctrlNeedZlp: false,
        ctrlArg: ep,
        ep0InList: true,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    },
  }

  action setupGetDescriptor(dataLen: int, wLen: int, ep0Reject: bool): bool = all {
    setupAllowed(s),
    Set(1, 2, 4).contains(dataLen),
    Set(1, 2, 3, 4, 5).contains(wLen),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    val xferLen = if (dataLen > wLen) wLen else dataLen
    val needZlp = (xferLen > 0) and (xferLen < wLen) and (xferLen % MPS == 0)
    val useZlp = if (MODE == "missing_zlp") false else needZlp
    if (ep0Reject) {
      if (MODE == "ignore_ep0_in_reject") {
        s' = {
          ...clearCtrl(s, "data_in"),
          ctrlOp: "get_desc",
          ctrlTotal: xferLen,
          ctrlRem: xferLen,
          ctrlZlp: useZlp,
          ctrlNeedZlp: needZlp,
          ep0InList: false,
          faultTransCycle: s.faultTransCycle or abortedCycle,
          faultEp0InStartFail: true,
        }
      } else {
        s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
      }
    } else {
      s' = {
        ...clearCtrl(s, "data_in"),
        ctrlOp: "get_desc",
        ctrlTotal: xferLen,
        ctrlRem: xferLen,
        ctrlZlp: useZlp,
        ctrlNeedZlp: needZlp,
        ep0InList: true,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    },
  }

  action setupVendorOut(wLen: int, ep0Reject: bool): bool = all {
    setupAllowed(s),
    Set(0, 1, 2, 4).contains(wLen),
    ep0Reject implies (wLen > 0),
    val abortedCycle = (MODE == "setup_no_abort_ep0") and s.ep0InList
    if (wLen == 0) {
      s' = {
        ...clearCtrl(s, "status_in"),
        ctrlOp: "vendor_out",
        ctrlTotal: 0,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    } else if (ep0Reject) {
      if (MODE == "ignore_ep0_out_reject") {
        s' = {
          ...clearCtrl(s, "data_out"),
          ctrlOp: "vendor_out",
          ctrlTotal: wLen,
          ctrlRem: wLen,
          ep0InList: false,
          faultTransCycle: s.faultTransCycle or abortedCycle,
          faultEp0OutStartFail: true,
        }
      } else {
        s' = { ...clearCtrl(s, "stalled"), faultTransCycle: s.faultTransCycle or abortedCycle }
      }
    } else {
      s' = {
        ...clearCtrl(s, "data_out"),
        ctrlOp: "vendor_out",
        ctrlTotal: wLen,
        ctrlRem: wLen,
        ep0InList: true,
        faultTransCycle: s.faultTransCycle or abortedCycle,
      }
    },
  }

  action ep0DataInStep = all {
    isBusActive(s),
    s.ctrlStage == "data_in",
    s.ep0InList,
    if (s.ctrlRem > 0) {
      val pkt = if (s.ctrlRem >= MPS) MPS else s.ctrlRem
      val off = s.ctrlTotal - s.ctrlRem
      val src = ctrlInSource(s.ctrlOp)
      val readOff =
        if (MODE == "swap_in_packets" and s.ctrlTotal == 4 and pkt == 2)
          (if (off == 0) 2 else 0)
        else if (MODE == "wrong_offset_pkt" and off > 0)
          0
        else
          off
      val chunk = src.slice(readOff, readOff + pkt)
      val nextBuf = s.ctrlBuf.concat(chunk)
      val rem = s.ctrlRem - pkt
      val nextZlp = if (rem == 0 and pkt < MPS) false else s.ctrlZlp
      if (rem > 0 or nextZlp) {
        s' = { ...s, ctrlRem: rem, ctrlZlp: nextZlp, ctrlBuf: nextBuf }
      } else {
        s' = {
          ...s,
          ctrlStage: "status_out",
          ctrlRem: 0,
          ctrlZlp: false,
          ctrlBuf: nextBuf,
          ep0InList: false,
          faultMissingZlp: s.faultMissingZlp or s.ctrlNeedZlp,
        }
      }
    } else {
      s' = {
        ...s,
        ctrlStage: "status_out",
        ctrlZlp: false,
        ctrlNeedZlp: false,
        ctrlBuf: s.ctrlBuf.concat(List()),
        ep0InList: false,
      }
    },
  }

  action ep0DataOutStep(pktLen: int): bool = all {
    isBusActive(s),
    s.ctrlStage == "data_out",
    s.ep0InList,
    s.ctrlRem > 0,
    Set(0, 1, 2).contains(pktLen),
    pktLen <= s.ctrlRem,
    val off = s.ctrlTotal - s.ctrlRem
    val readOff = if (MODE == "wrong_offset_pkt" and off > 0) 0 else off
    val chunk = VENDOR_OUT_BYTES.slice(readOff, readOff + pktLen)
    val nextBuf = s.ctrlBuf.concat(chunk)
    val rem = s.ctrlRem - pktLen
    val shortPkt = pktLen < MPS
    if (rem > 0 and not(shortPkt)) {
      s' = { ...s, ctrlRem: rem, ctrlBuf: nextBuf }
    } else {
      s' = { ...s, ctrlStage: "status_in", ctrlRem: 0, ctrlBuf: nextBuf, ep0InList: false }
    },
  }

  action ep0StatusComplete = all {
    isBusActive(s),
    s.ctrlStage == "status_in" or s.ctrlStage == "status_out",
    not(s.ep0InList),
    if (s.ctrlOp == "set_addr") {
      val nextBus = if (s.ctrlArg == 0) "default" else "addressed"
      s' = { ...clearCtrl(s, "idle"), addr: s.ctrlArg, bus: nextBus }
    } else if (s.ctrlOp == "set_cfg") {
      val nextBus = if (s.ctrlArg == 0) "addressed" else "configured"
      val isCfg = s.ctrlArg > 0
      s' = {
        ...clearDataEps(clearCtrl(s, "idle")),
        cfg: s.ctrlArg,
        configured: isCfg,
        bus: nextBus,
        alt: 0,
        ifs0Inited: isCfg,
        ifs1Inited: s.ctrlArg == 2,
        epsAdded: isCfg,
      }
    } else if (s.ctrlOp == "set_ifs") {
      s' = clearCtrl(s, "idle")
    } else {
      s' = clearCtrl(s, "idle")
    },
  }

  action epInSubmit(len: int, zlp: bool): bool = all {
    s.bus == "configured",
    s.ctrlOp != "set_cfg",
    not(s.epInActive),
    not(s.epInHalted),
    Set(1, 2, 4).contains(len),
    s' = { ...s, epInActive: true, epInTotal: len, epInRem: len, epInZlp: zlp, epInBuf: List() },
  }

  action epInStep = all {
    s.bus == "configured",
    s.epInActive,
    not(s.epInHalted),
    if (s.epInRem > 0) {
      val pkt = if (s.epInRem >= MPS) MPS else s.epInRem
      val off = s.epInTotal - s.epInRem
      val readOff =
        if (MODE == "swap_in_packets" and s.epInTotal == 4 and pkt == 2)
          (if (off == 0) 2 else 0)
        else if (MODE == "wrong_offset_pkt" and off > 0)
          0
        else
          off
      val chunk = EP_IN_BYTES.slice(readOff, readOff + pkt)
      val nextBuf = s.epInBuf.concat(chunk)
      val rem = s.epInRem - pkt
      val nextZlp = if (rem == 0 and pkt < MPS) false else s.epInZlp
      if (rem > 0 or nextZlp) {
        s' = { ...s, epInRem: rem, epInZlp: nextZlp, epInBuf: nextBuf }
      } else {
        val bad = nextBuf != EP_IN_BYTES.slice(0, s.epInTotal)
        s' = {
          ...s,
          epInActive: false,
          epInTotal: 0,
          epInRem: 0,
          epInZlp: false,
          epInBuf: List(),
          faultPacketBytes: s.faultPacketBytes or bad,
        }
      }
    } else {
      val nextBuf = s.epInBuf.concat(List())
      val bad = nextBuf != EP_IN_BYTES.slice(0, s.epInTotal)
      s' = {
        ...s,
        epInActive: false,
        epInTotal: 0,
        epInZlp: false,
        epInBuf: List(),
        faultPacketBytes: s.faultPacketBytes or bad,
      }
    },
  }

  action epInStall = all {
    s.bus == "configured",
    s.ctrlOp != "set_cfg",
    not(s.epInHalted),
    not(s.epInActive),
    s' = { ...s, epInHalted: true },
  }

  action epOutSubmit(len: int): bool = all {
    s.bus == "configured",
    s.ctrlOp != "set_cfg",
    not(s.epOutActive),
    not(s.epOutHalted),
    Set(1, 2, 4).contains(len),
    s' = { ...s, epOutActive: true, epOutTotal: len, epOutRem: len, epOutBuf: List() },
  }

  action epOutStep(pktLen: int): bool = all {
    s.bus == "configured",
    s.epOutActive,
    not(s.epOutHalted),
    Set(0, 1, 2).contains(pktLen),
    pktLen <= s.epOutRem,
    val off = s.epOutTotal - s.epOutRem
    val readOff = if (MODE == "wrong_offset_pkt" and off > 0) 0 else off
    val chunk = EP_OUT_BYTES.slice(readOff, readOff + pktLen)
    val nextBuf = s.epOutBuf.concat(chunk)
    val rem = s.epOutRem - pktLen
    val shortPkt = pktLen < MPS
    if (rem > 0 and not(shortPkt)) {
      s' = { ...s, epOutRem: rem, epOutBuf: nextBuf }
    } else {
      val bad = nextBuf != EP_OUT_BYTES.slice(0, nextBuf.length())
      s' = {
        ...s,
        epOutActive: false,
        epOutTotal: 0,
        epOutRem: 0,
        epOutBuf: List(),
        faultPacketBytes: s.faultPacketBytes or bad,
      }
    },
  }

  action epOutStall = all {
    s.bus == "configured",
    s.ctrlOp != "set_cfg",
    not(s.epOutHalted),
    not(s.epOutActive),
    s' = { ...s, epOutHalted: true },
  }

  action negInvalidOrUnconfiguredEp(ep: int): bool = {
    val invalidOrUnconfigured = not(Set(EP_IN, EP_OUT).contains(ep)) or not(isConfigured(s))
    all {
      invalidOrUnconfigured,
      s' = { ...s,
        negRejectSeen: true,
        negDomainOk: s.negDomainOk and invalidOrUnconfigured,
      },
    }
  }

  action negZeroMaxPacketSize: bool = {
    val mps = 0
    all {
      mps <= 0,
      s' = { ...s,
        negRejectSeen: true,
        negDomainOk: s.negDomainOk and (mps <= 0),
      },
    }
  }

  action step = any {
    usbAttach,
    usbDetach,
    usbReset,
    usbSuspend,
    triggerWakeup,
    usbResume,
    nondet a = oneOf(Set(0, 1, 2))
    setupSetAddress(a),
    nondet c = oneOf(Set(0, 1, 2, 3))
    nondet fail1 = oneOf(Bool)
    setupSetConfiguration(c, fail1),
    nondet i = oneOf(Set(0, 1))
    nondet alt = oneOf(Set(0, 1))
    setupSetInterface(i, alt),
    nondet oobIfs = oneOf(Set(0, 1, 2, 256))
    nondet isGet = oneOf(Bool)
    setupIfsBoundsCheck(oobIfs, isGet),
    nondet ep = oneOf(Set(0, EP_IN, EP_OUT, EP_UNMAPPED))
    setupClearFeatureHalt(ep),
    nondet en = oneOf(Bool)
    setupSetFeatureWakeup(en),
    nondet ep = oneOf(Set(0, EP_IN, EP_OUT))
    nondet rej = oneOf(Bool)
    setupGetStatusEp(ep, rej),
    nondet dl = oneOf(Set(1, 2, 4))
    nondet wl = oneOf(Set(1, 2, 3, 4, 5))
    nondet rej = oneOf(Bool)
    setupGetDescriptor(dl, wl, rej),
    nondet wl = oneOf(Set(0, 1, 2, 4))
    nondet rej = oneOf(Bool)
    setupVendorOut(wl, rej),
    ep0DataInStep,
    nondet pl = oneOf(Set(0, 1, 2))
    ep0DataOutStep(pl),
    ep0StatusComplete,
    nondet l = oneOf(Set(1, 2, 4))
    nondet z = oneOf(Bool)
    epInSubmit(l, z),
    epInStep,
    epInStall,
    nondet l = oneOf(Set(1, 2, 4))
    epOutSubmit(l),
    nondet pl = oneOf(Set(0, 1, 2))
    epOutStep(pl),
    epOutStall,
    negInvalidOrUnconfiguredEp(-1),
    negInvalidOrUnconfiguredEp(EP_UNMAPPED),
    negInvalidOrUnconfiguredEp(EP_IN),
    negInvalidOrUnconfiguredEp(EP_OUT),
    negZeroMaxPacketSize,
    s' = s,
  }

  val invDomain = and {
    Set("detached", "default", "addressed", "configured", "suspended").contains(s.bus),
    if (s.bus == "suspended") Set("default", "addressed", "configured").contains(s.preSuspend)
    else s.preSuspend == "none",
    Set(0, 1).contains(s.addr),
    Set(0, 1, 2).contains(s.cfg),
    Set(0, 1).contains(s.alt),
    Set(0, 1).contains(s.lastCfgFailIfs0Init),
    Set(0, 1).contains(s.lastCfgFailIfs0Fini),
    Set("idle", "data_in", "data_out", "status_in", "status_out", "stalled").contains(s.ctrlStage),
    Set("none", "set_addr", "set_cfg", "set_ifs", "clear_halt", "set_wakeup", "get_status_ep", "get_desc", "vendor_out").contains(s.ctrlOp),
    Set(0, 1, 2, 3, 4).contains(s.ctrlTotal),
    Set(0, 1, 2, 3, 4).contains(s.ctrlRem),
    Set(0, 1, 2, 3).contains(s.ctrlArg),
    Set(0, 1, 2, 4).contains(s.epInTotal),
    Set(0, 1, 2, 4).contains(s.epInRem),
    Set(0, 1, 2, 4).contains(s.epOutTotal),
    Set(0, 1, 2, 4).contains(s.epOutRem),
  }

  val invBusLifecycle = and {
    (s.bus == "detached") implies (
      s.addr == 0 and s.cfg == 0 and not(s.configured) and s.alt == 0
      and not(s.ifs0Inited) and not(s.ifs1Inited) and not(s.epsAdded)
      and not(s.remoteWakeup) and not(s.wakeupPending)
      and s.ctrlStage == "idle" and s.ctrlOp == "none" and not(s.ep0InList)
      and not(s.epInActive) and not(s.epOutActive) and not(s.epInHalted) and not(s.epOutHalted)
    ),
    (s.bus == "default" or s.preSuspend == "default") implies (
      s.addr == 0 and s.cfg == 0 and not(s.configured) and s.alt == 0
      and not(s.ifs0Inited) and not(s.ifs1Inited) and not(s.epsAdded)
    ),
    (s.bus == "addressed" or s.preSuspend == "addressed") implies (
      s.addr == 1 and not(s.configured) and s.alt == 0
      and (s.cfg == 0 implies (not(s.ifs0Inited) and not(s.ifs1Inited) and not(s.epsAdded)))
      and (s.cfg == 1 implies (s.ifs0Inited and not(s.ifs1Inited) and s.epsAdded))
      and (s.cfg == 2 implies (s.ifs0Inited and s.ifs1Inited and s.epsAdded))
    ),
    isConfigured(s) implies (
      s.addr == 1 and s.configured and s.cfg >= 1 and s.cfg <= 2
      and s.epsAdded and s.ifs0Inited and (s.ifs1Inited == (s.cfg == 2))
    ),
    (not(isConfigured(s)) or s.ctrlOp == "set_cfg") implies (
      not(s.epInActive) and s.epInRem == 0 and not(s.epInZlp) and not(s.epInHalted)
      and not(s.epOutActive) and s.epOutRem == 0 and not(s.epOutHalted)
    ),
    s.wakeupPending implies (s.bus == "suspended" and s.remoteWakeup),
    (s.bus == "suspended") implies (s.ctrlStage == "idle" or s.ctrlStage == "stalled"),
  }

  val invCtrlStageConsistency = and {
    s.ep0InList == (s.ctrlStage == "data_in" or s.ctrlStage == "data_out"),
    (s.ctrlStage == "idle" or s.ctrlStage == "stalled") implies (
      s.ctrlOp == "none" and s.ctrlTotal == 0 and s.ctrlRem == 0 and not(s.ctrlZlp) and not(s.ctrlNeedZlp) and s.ctrlArg == 0 and s.ctrlBuf == List()
    ),
    (s.ctrlStage == "data_in") implies (
      Set("get_status_ep", "get_desc").contains(s.ctrlOp)
      and s.ctrlTotal > 0 and s.ctrlRem <= s.ctrlTotal
      and (s.ctrlRem > 0 or s.ctrlZlp)
      and (s.ctrlZlp implies s.ctrlNeedZlp)
      and (s.ctrlNeedZlp implies (s.ctrlOp == "get_desc" and (s.ctrlTotal == 2 or s.ctrlTotal == 4) and (s.ctrlRem == 0 or s.ctrlRem == 2 or s.ctrlRem == 4)))
      and ((s.ctrlOp == "get_status_ep") implies (s.ctrlTotal == 2 and s.ctrlRem == 2))
    ),
    (s.ctrlStage == "data_out") implies (
      s.ctrlOp == "vendor_out" and s.ctrlTotal > 0 and s.ctrlRem > 0 and s.ctrlRem <= s.ctrlTotal and not(s.ctrlZlp) and not(s.ctrlNeedZlp)
    ),
    (s.ctrlStage == "status_in") implies (
      Set("set_addr", "set_cfg", "set_ifs", "clear_halt", "set_wakeup", "vendor_out").contains(s.ctrlOp)
      and s.ctrlRem == 0 and not(s.ctrlZlp) and not(s.ctrlNeedZlp)
      and ((s.ctrlOp != "vendor_out") implies (s.ctrlTotal == 0 and s.ctrlBuf == List()))
      and ((s.ctrlOp == "set_addr") implies (s.ctrlArg <= 1 and not(isConfigured(s)) and s.cfg == 0))
      and ((s.ctrlOp == "set_cfg") implies (s.ctrlArg <= 2 and s.bus == "addressed" and s.alt == 0 and s.cfg == s.ctrlArg))
      and ((s.ctrlOp == "set_ifs") implies (s.ctrlArg <= 1 and s.bus == "configured" and s.alt == s.ctrlArg))
      and ((s.ctrlOp == "clear_halt") implies (s.ctrlArg == 0 or (isConfigured(s) and (s.ctrlArg == EP_IN or s.ctrlArg == EP_OUT))))
      and ((s.ctrlOp == "set_wakeup") implies (s.ctrlArg <= 1))
    ),
    (s.ctrlStage == "status_out") implies (
      Set("get_status_ep", "get_desc").contains(s.ctrlOp)
      and s.ctrlTotal > 0
      and ((s.ctrlOp == "get_status_ep") implies (s.ctrlTotal == 2))
      and s.ctrlRem == 0 and not(s.ctrlZlp) and not(s.ctrlNeedZlp)
    ),
  }

  val invEpTransConsistency = and {
    not(s.epInActive) implies (s.epInTotal == 0 and s.epInRem == 0 and not(s.epInZlp) and s.epInBuf == List()),
    s.epInActive implies (s.epInTotal > 0 and s.epInRem <= s.epInTotal and (s.epInRem > 0 or s.epInZlp) and not(s.epInHalted)),
    not(s.epOutActive) implies (s.epOutTotal == 0 and s.epOutRem == 0 and s.epOutBuf == List()),
    s.epOutActive implies (s.epOutTotal > 0 and s.epOutRem > 0 and s.epOutRem <= s.epOutTotal and not(s.epOutHalted)),
  }

  val invEp0StartFailTerminates = and {
    not(s.faultEp0InStartFail),
    not(s.faultEp0OutStartFail),
    (s.ctrlStage == "data_in" or s.ctrlStage == "data_out") implies s.ep0InList,
  }

  val invCfgFailRollback = and {
    not(s.faultCfgNoRollback),
    s.lastCfgFailIfs0Init == s.lastCfgFailIfs0Fini,
    (s.lastCfgFailIfs0Init == 1) implies (not(s.configured) and not(s.ifs0Inited) and not(s.ifs1Inited)),
  }

  val invSetCfgStagedWindow = and {
    not(s.faultDeferEpInit),
    not(s.faultEarlyConfigured),
    s.configured == isConfigured(s),
    (s.ctrlStage == "status_in" and s.ctrlOp == "set_cfg" and s.ctrlArg == 0) implies (
      not(s.configured) and s.cfg == 0 and not(s.epsAdded) and not(s.ifs0Inited) and not(s.ifs1Inited)
    ),
    (s.ctrlStage == "status_in" and s.ctrlOp == "set_cfg" and s.ctrlArg == 1) implies (
      not(s.configured) and s.cfg == 1 and s.epsAdded and s.ifs0Inited and not(s.ifs1Inited)
    ),
    (s.ctrlStage == "status_in" and s.ctrlOp == "set_cfg" and s.ctrlArg == 2) implies (
      not(s.configured) and s.cfg == 2 and s.epsAdded and s.ifs0Inited and s.ifs1Inited
    ),
    s.configured implies (
      s.cfg >= 1 and s.cfg <= 2 and s.epsAdded and s.ifs0Inited and (s.ifs1Inited == (s.cfg == 2))
    ),
  }

  val invNoTransCycle = not(s.faultTransCycle)
  val invResetClearsTrans = not(s.faultResetStale)
  val invSetAddrGuard = not(s.faultBadSetAddr)
  val invEpGetStatusIn = not(s.faultEpGetStatusIn)
  val invClearHaltMapped = not(s.faultClearHaltUnmapped)
  val invIfsBounds = not(s.faultIfsOobRead)
  val invZlpExact = not(s.faultMissingZlp)

  val invPacketBytes = and {
    not(s.faultPacketBytes),
    (s.ctrlStage == "data_in") implies (
      s.ctrlBuf == ctrlInSource(s.ctrlOp).slice(0, s.ctrlTotal - s.ctrlRem)
    ),
    (s.ctrlStage == "status_out") implies (
      s.ctrlBuf == ctrlInSource(s.ctrlOp).slice(0, s.ctrlTotal)
    ),
    (s.ctrlStage == "data_out") implies (
      s.ctrlBuf == VENDOR_OUT_BYTES.slice(0, s.ctrlTotal - s.ctrlRem)
    ),
    (s.ctrlStage == "status_in" and s.ctrlOp == "vendor_out") implies (
      s.ctrlBuf.length() <= s.ctrlTotal
        and s.ctrlBuf == VENDOR_OUT_BYTES.slice(0, s.ctrlBuf.length())
    ),
    s.epInActive implies (
      s.epInBuf == EP_IN_BYTES.slice(0, s.epInTotal - s.epInRem)
    ),
    s.epOutActive implies (
      s.epOutBuf == EP_OUT_BYTES.slice(0, s.epOutTotal - s.epOutRem)
    ),
  }

  val invAll = and {
    invDomain,
    invBusLifecycle,
    invCtrlStageConsistency,
    invEpTransConsistency,
    invEp0StartFailTerminates,
    invCfgFailRollback,
    invSetCfgStagedWindow,
    invNoTransCycle,
    invResetClearsTrans,
    invSetAddrGuard,
    invEpGetStatusIn,
    invClearHaltMapped,
    invIfsBounds,
    invZlpExact,
    invPacketBytes,
    s.negDomainOk,
  }

  pure val epInTuples = Set(
    (false, 0, 0, false, false),
    (false, 0, 0, false, true),
    (true, 1, 1, false, false),
    (true, 1, 1, true, false),
    (true, 2, 2, false, false),
    (true, 2, 2, true, false),
    (true, 2, 0, true, false),
    (true, 4, 4, false, false),
    (true, 4, 4, true, false),
    (true, 4, 2, false, false),
    (true, 4, 2, true, false),
    (true, 4, 0, true, false),
  )

  pure val epOutTuples = Set(
    (false, 0, 0, false),
    (false, 0, 0, true),
    (true, 1, 1, false),
    (true, 2, 2, false),
    (true, 4, 4, false),
    (true, 4, 2, false),
  )

  pure val busTuples = Set(
    ("detached", "none", 0, 0, 0, false, false),
    ("default", "none", 0, 0, 0, false, false),
    ("default", "none", 0, 0, 0, true, false),
    ("addressed", "none", 1, 0, 0, false, false),
    ("addressed", "none", 1, 0, 0, true, false),
    ("addressed", "none", 1, 1, 0, false, false),
    ("addressed", "none", 1, 1, 0, true, false),
    ("addressed", "none", 1, 2, 0, false, false),
    ("addressed", "none", 1, 2, 0, true, false),
    ("configured", "none", 1, 1, 0, false, false),
    ("configured", "none", 1, 1, 0, true, false),
    ("configured", "none", 1, 1, 1, false, false),
    ("configured", "none", 1, 1, 1, true, false),
    ("configured", "none", 1, 2, 0, false, false),
    ("configured", "none", 1, 2, 0, true, false),
    ("configured", "none", 1, 2, 1, false, false),
    ("configured", "none", 1, 2, 1, true, false),
    ("suspended", "default", 0, 0, 0, false, false),
    ("suspended", "default", 0, 0, 0, true, false),
    ("suspended", "default", 0, 0, 0, true, true),
    ("suspended", "addressed", 1, 0, 0, false, false),
    ("suspended", "addressed", 1, 0, 0, true, false),
    ("suspended", "addressed", 1, 0, 0, true, true),
    ("suspended", "addressed", 1, 1, 0, false, false),
    ("suspended", "addressed", 1, 1, 0, true, false),
    ("suspended", "addressed", 1, 1, 0, true, true),
    ("suspended", "addressed", 1, 2, 0, false, false),
    ("suspended", "addressed", 1, 2, 0, true, false),
    ("suspended", "addressed", 1, 2, 0, true, true),
    ("suspended", "configured", 1, 1, 0, false, false),
    ("suspended", "configured", 1, 1, 0, true, false),
    ("suspended", "configured", 1, 1, 0, true, true),
    ("suspended", "configured", 1, 1, 1, false, false),
    ("suspended", "configured", 1, 1, 1, true, false),
    ("suspended", "configured", 1, 1, 1, true, true),
    ("suspended", "configured", 1, 2, 0, false, false),
    ("suspended", "configured", 1, 2, 0, true, false),
    ("suspended", "configured", 1, 2, 0, true, true),
    ("suspended", "configured", 1, 2, 1, false, false),
    ("suspended", "configured", 1, 2, 1, true, false),
    ("suspended", "configured", 1, 2, 1, true, true),
  )

  pure val ctrlTuples = Set(
    ("idle", "none", 0, 0, false, false, 0, false, 0),
    ("stalled", "none", 0, 0, false, false, 0, false, 0),
    ("data_in", "get_desc", 1, 1, false, false, 0, true, 0),
    ("data_in", "get_desc", 2, 2, false, false, 0, true, 0),
    ("data_in", "get_desc", 2, 2, true, true, 0, true, 0),
    ("data_in", "get_desc", 2, 0, true, true, 0, true, 2),
    ("data_in", "get_desc", 3, 3, false, false, 0, true, 0),
    ("data_in", "get_desc", 3, 1, false, false, 0, true, 2),
    ("data_in", "get_desc", 4, 4, false, false, 0, true, 0),
    ("data_in", "get_desc", 4, 2, false, false, 0, true, 2),
    ("data_in", "get_desc", 4, 4, true, true, 0, true, 0),
    ("data_in", "get_desc", 4, 2, true, true, 0, true, 2),
    ("data_in", "get_desc", 4, 0, true, true, 0, true, 4),
    ("data_in", "get_status_ep", 2, 2, false, false, 0, true, 0),
    ("data_in", "get_status_ep", 2, 2, false, false, 1, true, 0),
    ("data_in", "get_status_ep", 2, 2, false, false, 2, true, 0),
    ("data_out", "vendor_out", 1, 1, false, false, 0, true, 0),
    ("data_out", "vendor_out", 2, 2, false, false, 0, true, 0),
    ("data_out", "vendor_out", 4, 4, false, false, 0, true, 0),
    ("data_out", "vendor_out", 4, 2, false, false, 0, true, 2),
    ("status_in", "set_addr", 0, 0, false, false, 0, false, 0),
    ("status_in", "set_addr", 0, 0, false, false, 1, false, 0),
    ("status_in", "set_cfg", 0, 0, false, false, 0, false, 0),
    ("status_in", "set_cfg", 0, 0, false, false, 1, false, 0),
    ("status_in", "set_cfg", 0, 0, false, false, 2, false, 0),
    ("status_in", "set_ifs", 0, 0, false, false, 0, false, 0),
    ("status_in", "set_ifs", 0, 0, false, false, 1, false, 0),
    ("status_in", "clear_halt", 0, 0, false, false, 0, false, 0),
    ("status_in", "clear_halt", 0, 0, false, false, 1, false, 0),
    ("status_in", "clear_halt", 0, 0, false, false, 2, false, 0),
    ("status_in", "set_wakeup", 0, 0, false, false, 0, false, 0),
    ("status_in", "set_wakeup", 0, 0, false, false, 1, false, 0),
    ("status_in", "vendor_out", 0, 0, false, false, 0, false, 0),
    ("status_in", "vendor_out", 1, 0, false, false, 0, false, 0),
    ("status_in", "vendor_out", 1, 0, false, false, 0, false, 1),
    ("status_in", "vendor_out", 2, 0, false, false, 0, false, 0),
    ("status_in", "vendor_out", 2, 0, false, false, 0, false, 1),
    ("status_in", "vendor_out", 2, 0, false, false, 0, false, 2),
    ("status_in", "vendor_out", 4, 0, false, false, 0, false, 0),
    ("status_in", "vendor_out", 4, 0, false, false, 0, false, 1),
    ("status_in", "vendor_out", 4, 0, false, false, 0, false, 2),
    ("status_in", "vendor_out", 4, 0, false, false, 0, false, 3),
    ("status_in", "vendor_out", 4, 0, false, false, 0, false, 4),
    ("status_out", "get_desc", 1, 0, false, false, 0, false, 1),
    ("status_out", "get_desc", 2, 0, false, false, 0, false, 2),
    ("status_out", "get_desc", 3, 0, false, false, 0, false, 3),
    ("status_out", "get_desc", 4, 0, false, false, 0, false, 4),
    ("status_out", "get_status_ep", 2, 0, false, false, 0, false, 2),
    ("status_out", "get_status_ep", 2, 0, false, false, 1, false, 2),
    ("status_out", "get_status_ep", 2, 0, false, false, 2, false, 2),
  )

  action initDomain = {
    nondet bt = oneOf(busTuples)
    nondet ct = oneOf(ctrlTuples)
    nondet eit = oneOf(epInTuples)
    nondet eot = oneOf(epOutTuples)
    nondet failMark = oneOf(Set(0, 1))
    val isCfgBus = bt._1 == "configured" or (bt._1 == "suspended" and bt._2 == "configured")
    val hasSel = bt._4 > 0
    val cBuf =
      if (ct._2 == "get_desc") DESC_BYTES.slice(0, ct._9)
      else if (ct._2 == "get_status_ep") STATUS_BYTES.slice(0, ct._9)
      else if (ct._2 == "vendor_out") VENDOR_OUT_BYTES.slice(0, ct._9)
      else List()
    val cand: UsbdState = {
      bus: bt._1,
      preSuspend: bt._2,
      addr: bt._3,
      cfg: bt._4,
      configured: isCfgBus,
      alt: bt._5,
      ifs0Inited: hasSel,
      ifs1Inited: bt._4 == 2,
      epsAdded: hasSel,
      lastCfgFailIfs0Init: failMark,
      lastCfgFailIfs0Fini: failMark,
      remoteWakeup: bt._6,
      wakeupPending: bt._7,
      ctrlStage: ct._1,
      ctrlOp: ct._2,
      ctrlTotal: ct._3,
      ctrlRem: ct._4,
      ctrlZlp: ct._5,
      ctrlNeedZlp: ct._6,
      ctrlArg: ct._7,
      ctrlBuf: cBuf,
      ep0InList: ct._8,
      epInActive: eit._1,
      epInTotal: eit._2,
      epInRem: eit._3,
      epInZlp: eit._4,
      epInHalted: eit._5,
      epInBuf: if (eit._1) EP_IN_BYTES.slice(0, eit._2 - eit._3) else List(),
      epOutActive: eot._1,
      epOutTotal: eot._2,
      epOutRem: eot._3,
      epOutHalted: eot._4,
      epOutBuf: if (eot._1) EP_OUT_BYTES.slice(0, eot._2 - eot._3) else List(),
      faultTransCycle: false,
      faultResetStale: false,
      faultBadSetAddr: false,
      faultEpGetStatusIn: false,
      faultClearHaltUnmapped: false,
      faultMissingZlp: false,
      faultEp0InStartFail: false,
      faultEp0OutStartFail: false,
      faultCfgNoRollback: false,
      faultDeferEpInit: false,
      faultEarlyConfigured: false,
      faultPacketBytes: false,
      faultIfsOobRead: false,
      negRejectSeen: false,
      negDomainOk: true,
    }
    all {
      (cand.bus == "detached") implies (cand.ctrlStage == "idle"),
      (cand.bus == "suspended") implies (cand.ctrlStage == "idle" or cand.ctrlStage == "stalled"),
      (failMark == 1) implies (cand.ctrlStage == "stalled" and not(cand.configured) and cand.cfg == 0),
      (not(isConfigured(cand)) or cand.ctrlOp == "set_cfg") implies (
        not(cand.epInActive) and cand.epInTotal == 0 and cand.epInRem == 0 and not(cand.epInZlp) and not(cand.epInHalted)
        and not(cand.epOutActive) and cand.epOutTotal == 0 and cand.epOutRem == 0 and not(cand.epOutHalted)
      ),
      (cand.ctrlOp == "set_addr") implies (not(isConfigured(cand)) and cand.cfg == 0),
      (cand.ctrlOp == "set_cfg") implies (cand.bus == "addressed" and cand.alt == 0 and cand.cfg == cand.ctrlArg),
      (cand.ctrlOp == "set_ifs") implies (cand.bus == "configured" and cand.alt == cand.ctrlArg),
      (cand.ctrlOp == "clear_halt") implies (cand.ctrlArg == 0 or isConfigured(cand)),
      s' = cand,
    }
  }

  val witnessConfigured = s.bus == "configured" and s.addr == 1 and s.cfg == 1 and s.configured
  val witnessConfig2 = s.bus == "configured" and s.cfg == 2 and s.ifs0Inited and s.ifs1Inited
  val witnessSetCfgPreStatus = s.ctrlStage == "status_in" and s.ctrlOp == "set_cfg" and s.cfg == 2 and not(s.configured) and s.epsAdded and s.ifs0Inited and s.ifs1Inited
  val witnessSetCfgRollback = s.ctrlStage == "stalled" and s.lastCfgFailIfs0Init == 1 and s.lastCfgFailIfs0Fini == 1 and not(s.ifs0Inited)
  val witnessSetInterface = s.bus == "configured" and s.alt == 1
  val witnessCtrlZlp = s.ctrlStage == "data_in" and s.ctrlRem == 0 and s.ctrlZlp
  val witnessCtrlDataOut = s.ctrlStage == "data_out" and s.ctrlRem == 2
  val witnessCtrlStall = s.ctrlStage == "stalled"
  val witnessEpInZlp = s.epInActive and s.epInRem == 0 and s.epInZlp
  val witnessEpOutActive = s.epOutActive and s.epOutRem == 2
  val witnessSuspendWakeup = s.bus == "suspended" and s.wakeupPending and s.preSuspend == "configured"
  val witnessClearHaltStatus = s.ctrlStage == "status_in" and s.ctrlOp == "clear_halt" and s.ctrlArg == EP_IN

  temporal propCtrlTerminates =
    (ep0DataInStep.weakFair(vars)
      and ep0DataOutStep(1).weakFair(vars)
      and ep0StatusComplete.weakFair(vars)) implies
      always(
        (s.ctrlStage != "idle" and s.ctrlStage != "stalled") implies
          eventually(s.ctrlStage == "idle" or s.ctrlStage == "stalled")
      )

  temporal propEpTransTerminates =
    (epInStep.strongFair(vars)
      and epOutStep(1).strongFair(vars)
      and usbResume.weakFair(vars)) implies
      and {
        always(s.epInActive implies eventually(not(s.epInActive))),
        always(s.epOutActive implies eventually(not(s.epOutActive))),
      }

  temporal propWakeupCompletes =
    usbResume.weakFair(vars) implies
      always(s.wakeupPending implies eventually(not(s.wakeupPending)))
}

module vsf_usbd {
  import vsf_usbd_core(MODE = "contract", PREEMPT_SETUP = true).*
}

module vsf_usbd_liveness {
  import vsf_usbd_core(MODE = "contract", PREEMPT_SETUP = false).*
}

module vsf_usbd_m_reset_keeps_trans {
  import vsf_usbd_core(MODE = "reset_keeps_trans", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_set_addr_when_configured {
  import vsf_usbd_core(MODE = "set_addr_when_configured", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_setup_no_abort_ep0 {
  import vsf_usbd_core(MODE = "setup_no_abort_ep0", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_ep_get_status_rejects_in {
  import vsf_usbd_core(MODE = "ep_get_status_rejects_in", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_missing_zlp {
  import vsf_usbd_core(MODE = "missing_zlp", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_clear_halt_unmapped {
  import vsf_usbd_core(MODE = "clear_halt_unmapped", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_ignore_ep0_in_reject {
  import vsf_usbd_core(MODE = "ignore_ep0_in_reject", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_ignore_ep0_out_reject {
  import vsf_usbd_core(MODE = "ignore_ep0_out_reject", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_set_cfg_no_rollback {
  import vsf_usbd_core(MODE = "set_cfg_no_rollback", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_defer_ep_init_to_status {
  import vsf_usbd_core(MODE = "defer_ep_init_to_status", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_early_publish_configured {
  import vsf_usbd_core(MODE = "early_publish_configured", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_swap_in_packets {
  import vsf_usbd_core(MODE = "swap_in_packets", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_wrong_offset_pkt {
  import vsf_usbd_core(MODE = "wrong_offset_pkt", PREEMPT_SETUP = true).*
}

module vsf_usbd_m_ifs_oob_read {
  import vsf_usbd_core(MODE = "ifs_oob_read", PREEMPT_SETUP = true).*
}
