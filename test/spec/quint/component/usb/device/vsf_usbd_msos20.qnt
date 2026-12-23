// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_msos20_safety", "main": "vsf_usbd_msos20", "init": "init", "step": "step", "invariants": ["invAll"], "expect": "pass", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)", "smoke": true}, {"id": "vsf_usbd_msos20_inductive", "main": "vsf_usbd_msos20", "init": "initInductive", "step": "step", "invariants": ["invAll"], "expect": "pass", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)"}, {"id": "vsf_usbd_msos20_live", "main": "vsf_usbd_msos20", "init": "init", "step": "step", "temporal": ["propCtrlTerminates"], "expect": "pass", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)"}, {"id": "vsf_usbd_msos20_m_accept_bad_windex", "main": "vsf_usbd_msos20_m_accept_bad_windex", "init": "init", "step": "step", "invariants": ["invVendorReqAuth"], "expect": "violation", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)", "smoke": true}, {"id": "vsf_usbd_msos20_m_no_wlength_clamp", "main": "vsf_usbd_msos20_m_no_wlength_clamp", "init": "init", "step": "step", "invariants": ["invTransferBounds"], "expect": "violation", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)", "smoke": true}, {"id": "vsf_usbd_msos20_m_accept_out_dir", "main": "vsf_usbd_msos20_m_accept_out_dir", "init": "init", "step": "step", "invariants": ["invVendorReqAuth"], "expect": "violation", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)"}, {"id": "vsf_usbd_msos20_m_missing_zlp", "main": "vsf_usbd_msos20_m_missing_zlp", "init": "init", "step": "step", "invariants": ["invZlpContract"], "expect": "violation", "source": "source/component/usb/device/extension/winusb/vsf_usbd_winusb.c (MS OS 2.0)"}]}
// Microsoft OS 2.0 / WinUSB BOS + Vendor Control Request formal model.
// Matches source/component/usb/device/extension/winusb/vsf_usbd_winusb.c & .h + vsf_usbd.c:
//   - GET_DESCRIPTOR(USB_DT_BOS) lookup + wLength clamping + ZLP
//   - Vendor IN (0xC0) bMS_VendorCode, wValue=0, wIndex=0x0007 MS OS 2.0 Descriptor Set
//     with wLength clamping and ZLP
//   - STALL EP0 on invalid wIndex (!= 0x0007), wrong bRequestType (e.g. OUT or non-device),
//     wrong bRequest (!= bMS_VendorCode), non-zero wValue, or missing descriptor.

module vsf_usbd_msos20_core {
  const MODE: str

  pure val EP0_MPS = 2
  pure val BOS_LEN = 4
  pure val MSOS20_LEN = 6
  pure val MSOS20_REQ_DESC_INDEX = 7
  pure val MSOS20_REQ_ALT_ENUM = 8

  type Msos20State = {
    bus: str,
    ctrlStage: str,
    ctrlOp: str,
    ctrlTotal: int,
    ctrlRem: int,
    ctrlZlp: bool,
    ctrlNeedZlp: bool,
    lastReqWIndex: int,
    lastReqWLength: int,
    lastReqTypeIn: bool,
    lastReqAuthOk: bool,
    lastReqWValue: int,
    bosFetched: bool,
    msos20Fetched: bool,
    faultBadWIndex: bool,
    faultNoClamp: bool,
    faultBadDir: bool,
    faultMissingZlp: bool,
  }

  var s: Msos20State
  val vars = s

  pure val initState: Msos20State = {
    bus: "detached",
    ctrlStage: "idle",
    ctrlOp: "none",
    ctrlTotal: 0,
    ctrlRem: 0,
    ctrlZlp: false,
    ctrlNeedZlp: false,
    lastReqWIndex: 0,
    lastReqWLength: 0,
    lastReqTypeIn: true,
    lastReqAuthOk: true,
    lastReqWValue: 0,
    bosFetched: false,
    msos20Fetched: false,
    faultBadWIndex: false,
    faultNoClamp: false,
    faultBadDir: false,
    faultMissingZlp: false,
  }

  pure def isBusActive(st: Msos20State): bool =
    st.bus == "default" or st.bus == "addressed" or st.bus == "configured"

  pure def canStartSetup(st: Msos20State): bool =
    isBusActive(st) and (st.ctrlStage == "idle" or st.ctrlStage == "stalled")

  pure def clearCtrl(st: Msos20State, stage: str): Msos20State = {
    ...st,
    ctrlStage: stage,
    ctrlOp: "none",
    ctrlTotal: 0,
    ctrlRem: 0,
    ctrlZlp: false,
    ctrlNeedZlp: false,
    lastReqWIndex: 0,
    lastReqWLength: 0,
    lastReqTypeIn: true,
    lastReqAuthOk: true,
    lastReqWValue: 0,
  }

  action init = {
    s' = initState
  }

  action usbAttach = all {
    s.bus == "detached",
    s' = { ...clearCtrl(s, "idle"), bus: "default" },
  }

  action usbReset = all {
    s.bus != "detached",
    s' = {
      ...clearCtrl(s, "idle"),
      bus: "default",
      bosFetched: false,
      msos20Fetched: false,
    },
  }

  action usbSetAddr = all {
    s.bus == "default",
    s.ctrlStage == "idle" or s.ctrlStage == "stalled",
    s' = { ...s, bus: "addressed" },
  }

  action usbSetConfig = all {
    s.bus == "addressed",
    s.ctrlStage == "idle" or s.ctrlStage == "stalled",
    s' = { ...s, bus: "configured" },
  }

  action setupGetBos(validIdx: bool, wLen: int): bool = all {
    canStartSetup(s),
    Set(2, 4, 6).contains(wLen),
    if (not(validIdx)) {
      s' = clearCtrl(s, "stalled")
    } else {
      val xferLen = if (BOS_LEN > wLen) wLen else BOS_LEN
      val needZlp = xferLen > 0 and xferLen < wLen and (xferLen % EP0_MPS == 0)
      val useZlp = if (MODE == "mut_missing_zlp") false else needZlp
      s' = {
        ...clearCtrl(s, "data_in"),
        ctrlOp: "get_bos",
        ctrlTotal: xferLen,
        ctrlRem: xferLen,
        ctrlZlp: useZlp,
        ctrlNeedZlp: needZlp,
        lastReqWLength: wLen,
        faultMissingZlp: s.faultMissingZlp or (needZlp != useZlp),
      }
    },
  }

  action setupVendorMsos20(reqIn: bool, authOk: bool, wValue: int, wIndex: int, wLen: int): bool = all {
    canStartSetup(s),
    Set(0, 1).contains(wValue),
    Set(MSOS20_REQ_DESC_INDEX, MSOS20_REQ_ALT_ENUM).contains(wIndex),
    Set(0, 4, 6, 8).contains(wLen),
    val wIndexOk = if (MODE == "mut_accept_bad_windex") true else (wIndex == MSOS20_REQ_DESC_INDEX)
    val dirOk = if (MODE == "mut_accept_out_dir") true else reqIn
    val valid = dirOk and authOk and (wValue == 0) and wIndexOk
    if (not(valid)) {
      s' = clearCtrl(s, "stalled")
    } else {
      val clamped = if (MSOS20_LEN > wLen) wLen else MSOS20_LEN
      val xferLen = if (MODE == "mut_no_wlength_clamp") MSOS20_LEN else clamped
      val needZlp = xferLen > 0 and xferLen < wLen and (xferLen % EP0_MPS == 0)
      val useZlp = if (MODE == "mut_missing_zlp") false else needZlp
      s' = {
        ...clearCtrl(s, "data_in"),
        ctrlOp: "get_msos20",
        ctrlTotal: xferLen,
        ctrlRem: xferLen,
        ctrlZlp: useZlp,
        ctrlNeedZlp: needZlp,
        lastReqWIndex: wIndex,
        lastReqWLength: wLen,
        lastReqTypeIn: reqIn,
        lastReqAuthOk: authOk,
        lastReqWValue: wValue,
        faultBadWIndex: s.faultBadWIndex or (wIndex != MSOS20_REQ_DESC_INDEX),
        faultNoClamp: s.faultNoClamp or (xferLen > wLen),
        faultBadDir: s.faultBadDir or not(reqIn),
        faultMissingZlp: s.faultMissingZlp or (needZlp != useZlp),
      }
    },
  }

  action ep0InStep = all {
    s.ctrlStage == "data_in",
    if (s.ctrlRem > 0) {
      val pkt = if (s.ctrlRem > EP0_MPS) EP0_MPS else s.ctrlRem
      val remNext = s.ctrlRem - pkt
      val shortPkt = pkt < EP0_MPS
      val zlpNext = if (remNext == 0 and shortPkt) false else s.ctrlZlp
      if (remNext == 0 and not(zlpNext)) {
        s' = {
          ...s,
          ctrlRem: 0,
          ctrlZlp: false,
          ctrlStage: "status_out",
          bosFetched: s.bosFetched or (s.ctrlOp == "get_bos" and s.ctrlTotal == BOS_LEN),
          msos20Fetched: s.msos20Fetched or (s.ctrlOp == "get_msos20" and s.ctrlTotal == MSOS20_LEN),
        }
      } else {
        s' = {
          ...s,
          ctrlRem: remNext,
          ctrlZlp: zlpNext,
        }
      }
    } else if (s.ctrlZlp) {
      s' = {
        ...s,
        ctrlZlp: false,
        ctrlStage: "status_out",
        bosFetched: s.bosFetched or (s.ctrlOp == "get_bos" and s.ctrlTotal == BOS_LEN),
        msos20Fetched: s.msos20Fetched or (s.ctrlOp == "get_msos20" and s.ctrlTotal == MSOS20_LEN),
      }
    } else {
      s' = {
        ...s,
        ctrlStage: "status_out",
        bosFetched: s.bosFetched or (s.ctrlOp == "get_bos" and s.ctrlTotal == BOS_LEN),
        msos20Fetched: s.msos20Fetched or (s.ctrlOp == "get_msos20" and s.ctrlTotal == MSOS20_LEN),
      }
    },
  }

  action ep0StatusOut = all {
    s.ctrlStage == "status_out",
    s' = clearCtrl(s, "idle"),
  }

  action step = any {
    usbAttach,
    usbReset,
    usbSetAddr,
    usbSetConfig,
    nondet vidx = oneOf(Bool)
    nondet wlen = oneOf(Set(2, 4, 6))
    setupGetBos(vidx, wlen),
    nondet rin = oneOf(Bool)
    nondet auth = oneOf(Bool)
    nondet wval = oneOf(Set(0, 1))
    nondet widx = oneOf(Set(MSOS20_REQ_DESC_INDEX, MSOS20_REQ_ALT_ENUM))
    nondet mwlen = oneOf(Set(0, 4, 6, 8))
    setupVendorMsos20(rin, auth, wval, widx, mwlen),
    ep0InStep,
    ep0StatusOut,
  }

  action initInductive = {
    nondet bus = oneOf(Set("detached", "default", "addressed", "configured"))
    nondet stage = oneOf(if (bus == "detached") Set("idle") else Set("idle", "data_in", "status_out", "stalled"))
    nondet op = oneOf(if (stage == "data_in" or stage == "status_out") Set("get_bos", "get_msos20") else Set("none"))
    val maxLen = if (op == "get_bos") BOS_LEN else MSOS20_LEN
    nondet wlen = oneOf(if (op == "get_bos") Set(2, 4, 6) else if (op == "get_msos20") Set(0, 4, 6, 8) else Set(0))
    val expectedTotal = if (op == "none") 0 else (if (maxLen > wlen) wlen else maxLen)
    nondet rem = oneOf(if (stage == "data_in") 0.to(expectedTotal) else Set(0))
    val needZlp = (op != "none") and expectedTotal > 0 and expectedTotal < wlen and (expectedTotal % EP0_MPS == 0)
    nondet zlp = oneOf(if (stage == "data_in" and rem == 0) (if (needZlp) Bool else Set(false)) else if (stage == "data_in" and rem > 0) Set(needZlp) else Set(false))
    nondet bosF = oneOf(if (bus == "detached") Set(false) else Bool)
    nondet msF = oneOf(if (bus == "detached") Set(false) else Bool)
    val cand = {
      bus: bus,
      ctrlStage: stage,
      ctrlOp: op,
      ctrlTotal: expectedTotal,
      ctrlRem: rem,
      ctrlZlp: zlp,
      ctrlNeedZlp: needZlp,
      lastReqWIndex: if (op == "get_msos20") MSOS20_REQ_DESC_INDEX else 0,
      lastReqWLength: wlen,
      lastReqTypeIn: true,
      lastReqAuthOk: true,
      lastReqWValue: 0,
      bosFetched: bosF,
      msos20Fetched: msF,
      faultBadWIndex: false,
      faultNoClamp: false,
      faultBadDir: false,
      faultMissingZlp: false,
    }
    all {
      (cand.ctrlStage == "data_in" and cand.ctrlRem == 0 and not(cand.ctrlZlp)) implies (cand.ctrlTotal == 0),
      s' = cand,
    }
  }

  val invTypeOk = and {
    Set("detached", "default", "addressed", "configured").contains(s.bus),
    Set("idle", "data_in", "status_out", "stalled").contains(s.ctrlStage),
    Set("none", "get_bos", "get_msos20").contains(s.ctrlOp),
    0 <= s.ctrlRem and s.ctrlRem <= s.ctrlTotal,
  }

  val invTransferBounds = and {
    (s.ctrlOp == "get_bos") implies (s.ctrlTotal <= BOS_LEN and s.ctrlTotal <= s.lastReqWLength),
    (s.ctrlOp == "get_msos20") implies (s.ctrlTotal <= MSOS20_LEN and s.ctrlTotal <= s.lastReqWLength),
    not(s.faultNoClamp),
  }

  val invVendorReqAuth = and {
    (s.ctrlOp == "get_msos20") implies (
      s.lastReqTypeIn
      and s.lastReqAuthOk
      and s.lastReqWValue == 0
      and s.lastReqWIndex == MSOS20_REQ_DESC_INDEX
    ),
    not(s.faultBadWIndex),
    not(s.faultBadDir),
  }

  val invZlpContract = and {
    not(s.faultMissingZlp),
    (s.ctrlStage == "data_in" and s.ctrlRem > 0) implies (s.ctrlZlp == s.ctrlNeedZlp),
  }

  val invAll = and {
    invTypeOk,
    invTransferBounds,
    invVendorReqAuth,
    invZlpContract,
  }

  temporal propCtrlTerminates =
    (ep0InStep.weakFair(s) and ep0StatusOut.weakFair(s)) implies
      always((s.ctrlStage == "data_in" or s.ctrlStage == "status_out") implies
        eventually(s.ctrlStage == "idle" or s.ctrlStage == "stalled"))

  val witnessMsos20Fetched = s.bosFetched and s.msos20Fetched and s.bus == "configured"
}

module vsf_usbd_msos20 {
  import vsf_usbd_msos20_core(MODE = "contract").*
}

module vsf_usbd_msos20_m_accept_bad_windex {
  import vsf_usbd_msos20_core(MODE = "mut_accept_bad_windex").*
}

module vsf_usbd_msos20_m_no_wlength_clamp {
  import vsf_usbd_msos20_core(MODE = "mut_no_wlength_clamp").*
}

module vsf_usbd_msos20_m_accept_out_dir {
  import vsf_usbd_msos20_core(MODE = "mut_accept_out_dir").*
}

module vsf_usbd_msos20_m_missing_zlp {
  import vsf_usbd_msos20_core(MODE = "mut_missing_zlp").*
}
