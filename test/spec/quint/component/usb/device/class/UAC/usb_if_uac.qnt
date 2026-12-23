// USB Audio Class 1.0 (UAC 1.0) Standard Wire-Level Formal Specification.
// Black-box protocol model for live ITF trace generation (`quint run --out-itf`)
// and real USB/IP CMD_SUBMIT / RET_SUBMIT replay against vsf_usbd_UAC.c.
module usb_if_uac_core {
  const MODE: str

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

  // UAC 1.0 §5.2.2.4.3.1 Feature Unit Mute Control SET_CUR / GET_CUR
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

  // UAC 1.0 §5.2.2.4.3.2 Feature Unit Volume Control SET_CUR / GET_CUR / GET_MIN/MAX/RES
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

  // Unsupported UAC 1.0 GET request (e.g. GET_MEM 0x85 or unknown 0x8F) MUST STALL, never assert-crash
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

  // AudioStreaming interface 1 SET_INTERFACE Alt 0 (stop) / Alt 1 (start) / Alt 2 (invalid -> STALL)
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

  // Isochronous OUT audio stream packet on EP1 OUT when AS Alt 1 is active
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

  val invTypeOK = and {
    uac.mute.in(Set(0, 1)),
    uac.volume.in(Set(-1024, -512, -256, 0)),
    uac.asAlt.in(Set(0, 1)),
    uac.lastOp.expectStatus.in(Set("ACK", "STALL", "CRASH")),
  }

  val invNoUnknownGetCrash = not(uac.unknownGetFault)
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
