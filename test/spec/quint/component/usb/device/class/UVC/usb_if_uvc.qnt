// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "usb_if_uvc", "main": "usb_if_uvc", "expect": "pass", "invariants": ["invAll"], "source": "USB Video 1.1 / source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "smoke": true}, {"id": "usb_if_uvc_mut_unknown_get_ack", "main": "usb_if_uvc_mut_unknown_get_ack", "expect": "violation", "invariants": ["invAll"], "source": "USB Video 1.1 / source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "smoke": true}, {"id": "usb_if_uvc_mut_size4_ptr_crash", "main": "usb_if_uvc_mut_size4_ptr_crash", "expect": "violation", "invariants": ["invAll"], "source": "USB Video 1.1 / source/component/usb/device/class/UVC/vsf_usbd_UVC.c", "smoke": true}]}
// USB Video Class 1.1 (UVC 1.1) Standard Wire-Level Formal Specification.
// Black-box protocol model for live ITF trace generation (`quint run --out-itf`)
// and real USB/IP CMD_SUBMIT / RET_SUBMIT replay against vsf_usbd_UVC.c.
module usb_if_uvc_core {
  const MODE: str

  // UVC 1.1 Appendix A.7 (VS_PROBE_CONTROL=0x01, VS_COMMIT_CONTROL=0x02) & §4.3.1.1 Table 4-47
  // (26B for UVC 1.0 / 34B for UVC 1.1; usbip_std_dev_uvc.c models the 26-byte Probe/Commit layout).
  pure val VS_IFS = 1
  pure val VS_PROBE_CS = 1
  pure val VS_COMMIT_CS = 2
  pure val VS_PROBE_SIZE = 26

  type UvcWireOp = {
    op: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wIndex: int,
    wLength: int,
    formatIdx: int,
    frameIdx: int,
    interval: int,
    expectStatus: str,
    expectLen: int,
  }

  type UvcState = {
    configured: bool,
    vsAlt: int,
    probeDone: bool,
    commitDone: bool,
    probeFormat: int,
    probeFrame: int,
    probeInterval: int,
    commitFormat: int,
    commitFrame: int,
    commitInterval: int,
    unknownGetAckFault: bool,
    vcSize4PtrFault: bool,
    lastOp: UvcWireOp,
  }

  var uvc: UvcState
  val vars = uvc

  pure val initOp: UvcWireOp = {
    op: "init",
    bmRequestType: 0,
    bRequest: 0,
    wValue: 0,
    wIndex: 0,
    wLength: 0,
    formatIdx: 1,
    frameIdx: 1,
    interval: 333333,
    expectStatus: "ACK",
    expectLen: 0,
  }

  action init = {
    uvc' = {
      configured: false,
      vsAlt: 0,
      probeDone: false,
      commitDone: false,
      probeFormat: 1,
      probeFrame: 1,
      probeInterval: 333333,
      commitFormat: 1,
      commitFrame: 1,
      commitInterval: 333333,
      unknownGetAckFault: false,
      vcSize4PtrFault: false,
      lastOp: initOp,
    }
  }

  // USB 2.0 §9.4.7 SET_CONFIGURATION & UVC 1.1 §4.3.1.1:
  // Deconfiguring (wValue=0) resets VS alternate setting to 0 and clears probe/commit state.
  action reqSetConfiguration = {
    nondet cfg = oneOf(Set(0, 1))
    all {
      uvc' = {
        ...uvc,
        configured: cfg == 1,
        vsAlt: if (cfg == 0) 0 else uvc.vsAlt,
        probeDone: if (cfg == 0) false else uvc.probeDone,
        commitDone: if (cfg == 0) false else uvc.commitDone,
        lastOp: {
          ...initOp,
          op: "set_cfg",
          bmRequestType: 0x00,
          bRequest: 0x09,
          wValue: cfg,
          expectStatus: "ACK",
        },
      }
    }
  }

  // UVC 1.1 §4.2.1 Table 4-1, Appendix A.8, & §4.3.1.1 Table 4-47 VS_PROBE_CONTROL SET_CUR (0x21, 0x01)
  action reqSetProbeCur = {
    nondet frame = oneOf(Set(1, 2))
    nondet ivl = oneOf(Set(333333, 666666))
    all {
      uvc.configured,
      uvc' = {
        ...uvc,
        probeDone: true,
        probeFormat: 1,
        probeFrame: frame,
        probeInterval: ivl,
        lastOp: {
          ...initOp,
          op: "set_probe_cur",
          bmRequestType: 0x21,
          bRequest: 0x01,
          wValue: VS_PROBE_CS * 256,
          wIndex: VS_IFS,
          wLength: VS_PROBE_SIZE,
          formatIdx: 1,
          frameIdx: frame,
          interval: ivl,
          expectStatus: "ACK",
          expectLen: 0,
        },
      }
    }
  }

  // UVC 1.1 §4.2.1 Table 4-1, Appendix A.8, & §4.3.1.1 Table 4-47 VS_PROBE_CONTROL
  // GET_CUR (0x81), GET_MIN (0x82), GET_MAX (0x83), GET_LEN (0x85, 2B), GET_DEF (0x87)
  action reqGetProbe = {
    nondet req = oneOf(Set(0x81, 0x82, 0x83, 0x85, 0x87))
    val expLen = if (req == 0x85) 2 else VS_PROBE_SIZE
    val expFrame =
      if (req == 0x81) uvc.probeFrame
      else if (req == 0x82) 1
      else if (req == 0x83) 2
      else 1
    val expIvl =
      if (req == 0x81) uvc.probeInterval
      else if (req == 0x82) 333333
      else if (req == 0x83) 666666
      else 333333
    all {
      uvc.configured,
      uvc' = {
        ...uvc,
        lastOp: {
          ...initOp,
          op: "get_probe",
          bmRequestType: 0xA1,
          bRequest: req,
          wValue: VS_PROBE_CS * 256,
          wIndex: VS_IFS,
          wLength: expLen,
          formatIdx: 1,
          frameIdx: expFrame,
          interval: expIvl,
          expectStatus: "ACK",
          expectLen: expLen,
        },
      }
    }
  }

  // UVC 1.1 §4.3.1.1 Table 4-47 VS_COMMIT_CONTROL SET_CUR (0x21, 0x01) after Probe negotiation
  action reqSetCommitCur = {
    all {
      uvc.configured,
      uvc.probeDone,
      uvc' = {
        ...uvc,
        commitDone: true,
        commitFormat: uvc.probeFormat,
        commitFrame: uvc.probeFrame,
        commitInterval: uvc.probeInterval,
        lastOp: {
          ...initOp,
          op: "set_commit_cur",
          bmRequestType: 0x21,
          bRequest: 0x01,
          wValue: VS_COMMIT_CS * 256,
          wIndex: VS_IFS,
          wLength: VS_PROBE_SIZE,
          formatIdx: uvc.probeFormat,
          frameIdx: uvc.probeFrame,
          interval: uvc.probeInterval,
          expectStatus: "ACK",
          expectLen: 0,
        },
      }
    }
  }

  // UVC 1.1 §4.3.1.1 Table 4-47 VS_COMMIT_CONTROL GET_CUR (0xA1, 0x81, 26 bytes) after Commit
  action reqGetCommitCur = {
    all {
      uvc.configured,
      uvc.commitDone,
      uvc' = {
        ...uvc,
        lastOp: {
          ...initOp,
          op: "get_commit_cur",
          bmRequestType: 0xA1,
          bRequest: 0x81,
          wValue: VS_COMMIT_CS * 256,
          wIndex: VS_IFS,
          wLength: VS_PROBE_SIZE,
          formatIdx: uvc.commitFormat,
          frameIdx: uvc.commitFrame,
          interval: uvc.commitInterval,
          expectStatus: "ACK",
          expectLen: VS_PROBE_SIZE,
        },
      }
    }
  }

  // UVC 1.1 Appendix A.8, §4.2.1, §4.3.1.1 & USB 2.0 §9.2.7:
  // Undefined request codes (0x88/0x8F) MUST STALL EP0; GET_RES (0x84) and GET_INFO (0x86)
  // are unimplemented on this test VS_PROBE_CONTROL instance (vsf_usbd_UVC.c:229-231) and STALL.
  action reqUnsupportedGet = {
    nondet req = oneOf(Set(0x84, 0x86, 0x88, 0x8F))
    val badAck = (req == 0x88 or req == 0x8F) and MODE == "mut_unknown_get_ack"
    all {
      uvc.configured,
      uvc' = {
        ...uvc,
        unknownGetAckFault: uvc.unknownGetAckFault or badAck,
        lastOp: {
          ...initOp,
          op: "unsupported_get",
          bmRequestType: 0xA1,
          bRequest: req,
          wValue: VS_PROBE_CS * 256,
          wIndex: VS_IFS,
          wLength: 1,
          expectStatus: if (badAck) "ACK" else "STALL",
          expectLen: 0,
        },
      }
    }
  }

  // UVC 1.1 §4.2.1 & §4.2.2.3.4 Table A-13 (entity=2 VC_PROCESSING_UNIT, CS=4 PU_GAIN_CONTROL;
  // configured as 4B scalar in usbip_std_dev_uvc.c to model 4B VC controls such as §4.2.2.1.4):
  // GET_CUR (0xA1, 0x81, wLength=4) must read 4-byte scalar without buffer pointer dereference.
  action reqVcSize4Get = {
    val badPtr = MODE == "mut_size4_ptr_crash"
    all {
      uvc.configured,
      uvc' = {
        ...uvc,
        vcSize4PtrFault: uvc.vcSize4PtrFault or badPtr,
        lastOp: {
          ...initOp,
          op: "vc_size4_get",
          bmRequestType: 0xA1,
          bRequest: 0x81,
          wValue: 0x0400,
          wIndex: 0x0200,
          wLength: 4,
          expectStatus: if (badPtr) "CRASH" else "ACK",
          expectLen: if (badPtr) 0 else 4,
        },
      }
    }
  }

  // UVC 1.1 §4.3.1.1 & USB 2.0 §9.4.10 SET_INTERFACE on VS Interface 1:
  // Alt 0 (stop) ACKs; Alt 1 (start) requires prior VS_COMMIT_CONTROL; invalid Alt 2 MUST STALL.
  action reqSetInterface = {
    nondet alt = oneOf(Set(0, 1, 2))
    val valid = (alt == 0) or (alt == 1 and uvc.commitDone)
    all {
      uvc.configured,
      uvc' = {
        ...uvc,
        vsAlt: if (valid) alt else uvc.vsAlt,
        lastOp: {
          ...initOp,
          op: "set_ifs",
          bmRequestType: 0x01,
          bRequest: 0x0B,
          wValue: alt,
          wIndex: VS_IFS,
          wLength: 0,
          expectStatus: if (valid) "ACK" else "STALL",
        },
      }
    }
  }

  action step = any {
    reqSetConfiguration,
    reqSetProbeCur,
    reqGetProbe,
    reqSetCommitCur,
    reqGetCommitCur,
    reqUnsupportedGet,
    reqVcSize4Get,
    reqSetInterface,
  }

  // UVC 1.1 §4.3.1.1 state domain invariant
  val invTypeOK = and {
    uvc.vsAlt.in(Set(0, 1)),
    uvc.probeFrame.in(Set(1, 2)),
    uvc.commitFrame.in(Set(1, 2)),
    uvc.probeInterval.in(Set(333333, 666666)),
    uvc.commitInterval.in(Set(333333, 666666)),
    uvc.lastOp.expectStatus.in(Set("ACK", "STALL", "CRASH")),
  }

  // UVC 1.1 §4.3.1.1 Probe -> Commit sequencing invariant
  val invCommitAfterProbe = uvc.commitDone implies uvc.probeDone
  // UVC 1.1 Appendix A.8 / USB 2.0 §9.2.7 unknown GET request STALL invariant
  val invUnknownGetStalls = not(uvc.unknownGetAckFault)
  // UVC 1.1 §4.2.1 4-byte VC control scalar access safety invariant
  val invSize4Safe = not(uvc.vcSize4PtrFault)

  val invAll = and {
    invTypeOK,
    invCommitAfterProbe,
    invUnknownGetStalls,
    invSize4Safe,
  }
}

module usb_if_uvc {
  import usb_if_uvc_core(MODE = "std").*
}

module usb_if_uvc_mut_unknown_get_ack {
  import usb_if_uvc_core(MODE = "mut_unknown_get_ack").*
}

module usb_if_uvc_mut_size4_ptr_crash {
  import usb_if_uvc_core(MODE = "mut_size4_ptr_crash").*
}
