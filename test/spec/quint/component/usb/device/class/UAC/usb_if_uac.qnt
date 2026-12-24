// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "usb_if_uac", "main": "usb_if_uac", "expect": "pass", "invariants": ["invAll"], "source": "USB Audio 1.0 / source/component/usb/device/class/UAC/vsf_usbd_UAC.c", "smoke": true}, {"id": "usb_if_uac_mut_unknown_get_crash", "main": "usb_if_uac_mut_unknown_get_crash", "expect": "violation", "invariants": ["invAll"], "source": "USB Audio 1.0 / source/component/usb/device/class/UAC/vsf_usbd_UAC.c", "smoke": true}, {"id": "usb_if_uac_mut_invalid_alt_ack", "main": "usb_if_uac_mut_invalid_alt_ack", "expect": "violation", "invariants": ["invAll"], "source": "USB Audio 1.0 / source/component/usb/device/class/UAC/vsf_usbd_UAC.c", "smoke": true}]}
// USB Audio Class 1.0 (UAC 1.0) Standard Wire-Level Formal Specification.
// Black-box protocol model for live ITF trace generation (`quint run --out-itf`)
// and real USB/IP CMD_SUBMIT / RET_SUBMIT replay against vsf_usbd_UAC.c.
module usb_if_uac_core {
  const MODE: str

  // UAC 1.0 §4.3.2.5 (Feature Unit bUnitID=2), Appendix A.10.2 (CS_MUTE=1, CS_VOLUME=2),
  // and §4.6 (48kHz stereo 16-bit PCM = 192B/ms isochronous packet).
  pure val ENTITY_FU = 2
  pure val CS_MUTE = 1
  pure val CS_VOLUME = 2
  pure val ISO_PKT_SIZE = 192

  type UacWireOp = {
    op: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wIndex: int,
    wLength: int,
    valInt: int,
    isoTag: int,
    expectStatus: str,
    expectLen: int,
  }

  type UacState = {
    configured: bool,
    asAlt: int,
    mute: int,
    volume: int,
    isoCount: int,
    lastIsoTag: int,
    unknownGetFault: bool,
    streamAltFault: bool,
    lastOp: UacWireOp,
  }

  var uac: UacState
  val vars = uac

  pure val initOp: UacWireOp = {
    op: "init",
    bmRequestType: 0,
    bRequest: 0,
    wValue: 0,
    wIndex: 0,
    wLength: 0,
    valInt: 0,
    isoTag: 0,
    expectStatus: "ACK",
    expectLen: 0,
  }

  action init = {
    uac' = {
      configured: false,
      asAlt: 0,
      mute: 0,
      volume: -512,
      isoCount: 0,
      lastIsoTag: 0,
      unknownGetFault: false,
      streamAltFault: false,
      lastOp: initOp,
    }
  }

  // USB 2.0 §9.4.7 SET_CONFIGURATION & UAC 1.0 §4.5:
  // Deconfiguring (wValue=0) resets AudioStreaming interface alternate setting to 0 (zero-bandwidth).
  action reqSetConfiguration = {
    nondet cfg = oneOf(Set(0, 1))
    all {
      uac' = {
        ...uac,
        configured: cfg == 1,
        asAlt: if (cfg == 0) 0 else uac.asAlt,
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

  // UAC 1.0 §5.2.1 Table 5-1, Appendix A.9, & §5.2.2.4.3.1 Table 5-17 (Feature Unit Mute Control):
  // SET_CUR (bm=0x21, bRequest=0x01, wValue=CS_MUTE<<8|CN=0, wIndex=ENTITY_FU<<8|IFS=0, wLength=1).
  action reqSetCurMute = {
    nondet m = oneOf(Set(0, 1))
    all {
      uac.configured,
      uac' = {
        ...uac,
        mute: m,
        lastOp: {
          ...initOp,
          op: "set_cur_mute",
          bmRequestType: 0x21,
          bRequest: 0x01,
          wValue: CS_MUTE * 256,
          wIndex: ENTITY_FU * 256,
          wLength: 1,
          valInt: m,
          expectStatus: "ACK",
          expectLen: 0,
        },
      }
    }
  }

  // UAC 1.0 §5.2.1 Table 5-1, Appendix A.9, & §5.2.2.4.3.1 Table 5-17 (Feature Unit Mute Control):
  // GET_CUR (bm=0xA1, bRequest=0x81, wValue=CS_MUTE<<8|CN=0, wIndex=ENTITY_FU<<8|IFS=0, wLength=1).
  action reqGetCurMute = {
    all {
      uac.configured,
      uac' = {
        ...uac,
        lastOp: {
          ...initOp,
          op: "get_cur_mute",
          bmRequestType: 0xA1,
          bRequest: 0x81,
          wValue: CS_MUTE * 256,
          wIndex: ENTITY_FU * 256,
          wLength: 1,
          valInt: uac.mute,
          expectStatus: "ACK",
          expectLen: 1,
        },
      }
    }
  }

  // UAC 1.0 §5.2.1 Table 5-1, Appendix A.9, & §5.2.2.4.3.2 Table 5-18 (Feature Unit Volume Control):
  // SET_CUR (bm=0x21, bRequest=0x01, wValue=CS_VOLUME<<8|CN=0, wIndex=ENTITY_FU<<8|IFS=0, wLength=2, 1/256 dB).
  action reqSetCurVol = {
    nondet v = oneOf(Set(-1024, -512, -256, 0))
    all {
      uac.configured,
      uac' = {
        ...uac,
        volume: v,
        lastOp: {
          ...initOp,
          op: "set_cur_vol",
          bmRequestType: 0x21,
          bRequest: 0x01,
          wValue: CS_VOLUME * 256,
          wIndex: ENTITY_FU * 256,
          wLength: 2,
          valInt: v,
          expectStatus: "ACK",
          expectLen: 0,
        },
      }
    }
  }

  // UAC 1.0 §5.2.2.4.3.2 Table 5-18 & Appendix A.9:
  // GET_CUR (0x81), GET_MIN (0x82), GET_MAX (0x83), GET_RES (0x84) on 2-byte signed Volume Control.
  action reqGetVolAttr = {
    nondet req = oneOf(Set(0x81, 0x82, 0x83, 0x84))
    val expected =
      if (req == 0x81) uac.volume
      else if (req == 0x82) -6400
      else if (req == 0x83) 0
      else 256
    all {
      uac.configured,
      uac' = {
        ...uac,
        lastOp: {
          ...initOp,
          op: "get_vol_attr",
          bmRequestType: 0xA1,
          bRequest: req,
          wValue: CS_VOLUME * 256,
          wIndex: ENTITY_FU * 256,
          wLength: 2,
          valInt: expected,
          expectStatus: "ACK",
          expectLen: 2,
        },
      }
    }
  }

  // UAC 1.0 §5.2.2.4.3.2 Table 5-18, Appendix A.9 & USB 2.0 §9.2.7:
  // Unsupported FU Volume requests (GET_MEM=0x85, SET_MIN=0x02, unknown=0x8F) MUST STALL EP0, never crash.
  action reqUnsupportedCtrl = {
    nondet badReq = oneOf(Set(0x85, 0x8F, 0x02))
    val crashOrAck = MODE == "mut_unknown_get_crash"
    all {
      uac.configured,
      uac' = {
        ...uac,
        unknownGetFault: uac.unknownGetFault or crashOrAck,
        lastOp: {
          ...initOp,
          op: "unsupported_ctrl",
          bmRequestType: if (badReq >= 0x80) 0xA1 else 0x21,
          bRequest: badReq,
          wValue: CS_VOLUME * 256,
          wIndex: ENTITY_FU * 256,
          wLength: 2,
          expectStatus: if (crashOrAck) "CRASH" else "STALL",
          expectLen: 0,
        },
      }
    }
  }

  // UAC 1.0 §4.5.1–§4.5.2 & USB 2.0 §9.4.10 SET_INTERFACE on AudioStreaming Interface 1:
  // Alt 0 (zero-bandwidth stop) and Alt 1 (active ISO) ACK; nonexistent Alt 2 MUST STALL.
  action reqSetInterface = {
    nondet alt = oneOf(Set(0, 1, 2))
    val validAlt = alt == 0 or alt == 1
    val badAltAccepted = not(validAlt) and MODE == "mut_invalid_alt_ack"
    val nextAlt = if (validAlt) alt else uac.asAlt
    all {
      uac.configured,
      uac' = {
        ...uac,
        asAlt: nextAlt,
        streamAltFault: uac.streamAltFault or badAltAccepted,
        lastOp: {
          ...initOp,
          op: "set_ifs",
          bmRequestType: 0x01,
          bRequest: 0x0B,
          wValue: alt,
          wIndex: 1,
          wLength: 0,
          valInt: alt,
          expectStatus: if (validAlt or badAltAccepted) "ACK" else "STALL",
        },
      }
    }
  }

  // UAC 1.0 §4.6 / §5.3 & USB 2.0 §5.6: Isochronous OUT PCM stream on EP1 OUT when AS Alt 1 active
  action isoStreamOut = {
    nondet tag = oneOf(Set(1, 2, 3, 4))
    all {
      uac.configured,
      uac.asAlt == 1,
      uac' = {
        ...uac,
        isoCount: if (uac.isoCount < 2) uac.isoCount + 1 else uac.isoCount,
        lastIsoTag: tag,
        lastOp: {
          ...initOp,
          op: "iso_out",
          wLength: ISO_PKT_SIZE,
          isoTag: tag,
          expectStatus: "ACK",
          expectLen: ISO_PKT_SIZE,
        },
      }
    }
  }

  action step = any {
    reqSetConfiguration,
    reqSetCurMute,
    reqGetCurMute,
    reqSetCurVol,
    reqGetVolAttr,
    reqUnsupportedCtrl,
    reqSetInterface,
    isoStreamOut,
  }

  // UAC 1.0 §5.2.2.4.3 / §4.5 state domain invariant
  val invTypeOK = and {
    uac.mute.in(Set(0, 1)),
    uac.volume.in(Set(-1024, -512, -256, 0)),
    uac.asAlt.in(Set(0, 1)),
    uac.lastOp.expectStatus.in(Set("ACK", "STALL", "CRASH")),
  }

  // UAC 1.0 §5.2.2.4.3.2 / USB 2.0 §9.2.7 unsupported request STALL safety invariant
  val invNoUnknownGetCrash = not(uac.unknownGetFault)
  // UAC 1.0 §4.5 / USB 2.0 §9.4.10 AudioStreaming valid alternate setting invariant
  val invValidAltOnly = not(uac.streamAltFault)

  val invAll = and {
    invTypeOK,
    invNoUnknownGetCrash,
    invValidAltOnly,
  }
}

module usb_if_uac {
  import usb_if_uac_core(MODE = "std").*
}

module usb_if_uac_mut_unknown_get_crash {
  import usb_if_uac_core(MODE = "mut_unknown_get_crash").*
}

module usb_if_uac_mut_invalid_alt_ack {
  import usb_if_uac_core(MODE = "mut_invalid_alt_ack").*
}
