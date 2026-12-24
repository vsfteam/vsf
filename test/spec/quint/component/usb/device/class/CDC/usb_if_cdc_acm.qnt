// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "usb_if_cdc_acm", "main": "usb_if_cdc_acm", "expect": "pass", "invariants": ["invAll"], "source": "USB CDC 1.2 / source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c", "smoke": true}, {"id": "usb_if_cdc_acm_mut_dir_unchecked", "main": "usb_if_cdc_acm_mut_dir_unchecked", "expect": "violation", "invariants": ["invAll"], "source": "USB CDC 1.2 / source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c", "smoke": true}, {"id": "usb_if_cdc_acm_mut_drop_loopback", "main": "usb_if_cdc_acm_mut_drop_loopback", "expect": "violation", "invariants": ["invAll"], "source": "USB CDC 1.2 / source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c", "smoke": true}]}
// USB CDC 1.2 / PSTN 1.2 (CDC-ACM) Standard Wire-Level Formal Specification.
// Black-box protocol model for live ITF trace generation (`quint run --out-itf`)
// and real USB/IP CMD_SUBMIT / RET_SUBMIT replay against vsf_usbd_CDCACM.c.
module usb_if_cdc_acm_core {
  const MODE: str

  pure val MAX_QUEUE = 2

  type CdcWireOp = {
    op: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wIndex: int,
    wLength: int,
    bitrate: int,
    stopBits: int,
    parity: int,
    dataBits: int,
    bulkLen: int,
    bulkTag: int,
    expectStatus: str,
    expectLen: int,
  }

  type CdcState = {
    configured: bool,
    bitrate: int,
    stopBits: int,
    parity: int,
    dataBits: int,
    dtr: bool,
    rts: bool,
    breakDur: int,
    rxQueueTags: List[int],
    rxQueueLens: List[int],
    dirFault: bool,
    loopbackFault: bool,
    lastOp: CdcWireOp,
  }

  var cdc: CdcState
  val vars = cdc

  pure val initOp: CdcWireOp = {
    op: "init",
    bmRequestType: 0,
    bRequest: 0,
    wValue: 0,
    wIndex: 0,
    wLength: 0,
    bitrate: 115200,
    stopBits: 0,
    parity: 0,
    dataBits: 8,
    bulkLen: 0,
    bulkTag: 0,
    expectStatus: "ACK",
    expectLen: 0,
  }

  action init = {
    cdc' = {
      configured: false,
      bitrate: 115200,
      stopBits: 0,
      parity: 0,
      dataBits: 8,
      dtr: false,
      rts: false,
      breakDur: 0,
      rxQueueTags: List(),
      rxQueueLens: List(),
      dirFault: false,
      loopbackFault: false,
      lastOp: initOp,
    }
  }

  // USB 2.0 §9.4.7 SET_CONFIGURATION & CDC PSTN 1.2 §6.3.12:
  // Deconfiguring (wValue=0) returns to Address state, clearing DTR/RTS and bulk queues.
  action reqSetConfiguration = {
    nondet cfg = oneOf(Set(0, 1))
    all {
      cdc' = {
        ...cdc,
        configured: cfg == 1,
        dtr: if (cfg == 0) false else cdc.dtr,
        rts: if (cfg == 0) false else cdc.rts,
        rxQueueTags: if (cfg == 0) List() else cdc.rxQueueTags,
        rxQueueLens: if (cfg == 0) List() else cdc.rxQueueLens,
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

  // CDC PSTN 1.2 §6.3.10 Table 16 (CDC 1.1 §6.2.12) SET_LINE_CODING & Table 17 (7B):
  // bmRequestType=0x21 (Host-to-Device), bRequest=0x20, wValue=0, wIndex=0, wLength=7.
  // Requires Configured state (USB 2.0 §9.4); wrong direction (§9.3.1) or wLength!=7 STALLs.
  action reqSetLineCoding = {
    nondet baud = oneOf(Set(9600, 115200))
    nondet stop = oneOf(Set(0, 1))
    nondet par = oneOf(Set(0, 1))
    nondet bits = oneOf(Set(8))
    nondet badDir = oneOf(Bool)
    nondet badLen = oneOf(Bool)
    val wLen = if (badLen) 6 else 7
    val bm = if (badDir) 0xA1 else 0x21
    val dirBypass = cdc.configured and not(badLen) and badDir and MODE == "mut_dir_unchecked"
    val ok = cdc.configured and not(badLen) and (not(badDir) or dirBypass)
    all {
      cdc' = {
        ...cdc,
        bitrate: if (ok and not(badDir)) baud else cdc.bitrate,
        stopBits: if (ok and not(badDir)) stop else cdc.stopBits,
        parity: if (ok and not(badDir)) par else cdc.parity,
        dataBits: if (ok and not(badDir)) bits else cdc.dataBits,
        dirFault: cdc.dirFault or dirBypass,
        lastOp: {
          ...initOp,
          op: "set_line_coding",
          bmRequestType: bm,
          bRequest: 0x20,
          wValue: 0,
          wIndex: 0,
          wLength: wLen,
          bitrate: baud,
          stopBits: stop,
          parity: par,
          dataBits: bits,
          expectStatus: if (ok) "ACK" else "STALL",
          expectLen: 0,
        },
      }
    }
  }

  // CDC PSTN 1.2 §6.3.11 Table 17 (CDC 1.1 §6.2.13) GET_LINE_CODING (7B):
  // bmRequestType=0xA1 (Device-to-Host), bRequest=0x21, wValue=0, wIndex=0, wLength=7.
  // Wrong direction (0x21) STALLs; strict wLength==7 enforced (note: Linux f_acm truncates per USB 2.0 §9.3.5).
  action reqGetLineCoding = {
    nondet badDir = oneOf(Bool)
    nondet badLen = oneOf(Bool)
    val wLen = if (badLen) 4 else 7
    val bm = if (badDir) 0x21 else 0xA1
    val dirBypass = cdc.configured and not(badLen) and badDir and MODE == "mut_dir_unchecked"
    val ok = cdc.configured and not(badLen) and (not(badDir) or dirBypass)
    all {
      cdc' = {
        ...cdc,
        dirFault: cdc.dirFault or dirBypass,
        lastOp: {
          ...initOp,
          op: "get_line_coding",
          bmRequestType: bm,
          bRequest: 0x21,
          wValue: 0,
          wIndex: 0,
          wLength: wLen,
          bitrate: cdc.bitrate,
          stopBits: cdc.stopBits,
          parity: cdc.parity,
          dataBits: cdc.dataBits,
          expectStatus: if (ok) "ACK" else "STALL",
          expectLen: if (ok) 7 else 0,
        },
      }
    }
  }

  // CDC PSTN 1.2 §6.3.12 Table 18 (CDC 1.1 §6.2.14) SET_CONTROL_LINE_STATE:
  // bmRequestType=0x21, bRequest=0x22, wValue=D0(DTR)|D1(RTS) (D15..D2 reserved=0), wIndex=0, wLength=0.
  // Wrong direction (0xA1) or non-zero reserved bits (wValue>3) MUST STALL per Table 18.
  action reqSetControlLineState = {
    nondet valBits = oneOf(Set(0, 1, 2, 3, 4))
    nondet badDir = oneOf(Bool)
    val dirBypass = cdc.configured and valBits <= 3 and badDir and MODE == "mut_dir_unchecked"
    val ok = cdc.configured and valBits <= 3 and (not(badDir) or dirBypass)
    all {
      cdc' = {
        ...cdc,
        dtr: if (ok) (valBits == 1 or valBits == 3) else cdc.dtr,
        rts: if (ok) (valBits == 2 or valBits == 3) else cdc.rts,
        dirFault: cdc.dirFault or dirBypass,
        lastOp: {
          ...initOp,
          op: "set_ctrl_line",
          bmRequestType: if (badDir) 0xA1 else 0x21,
          bRequest: 0x22,
          wValue: valBits,
          wIndex: 0,
          wLength: 0,
          expectStatus: if (ok) "ACK" else "STALL",
        },
      }
    }
  }

  // CDC PSTN 1.2 §6.3.13 Table 19 (CDC 1.1 §6.2.15) SEND_BREAK:
  // bmRequestType=0x21, bRequest=0x23, wValue=wTime (0=stop, 0xFFFF=continuous, ms), wIndex=0, wLength=0.
  // No-data request per Table 19; wLength!=0 MUST STALL.
  action reqSendBreak = {
    nondet dur = oneOf(Set(0, 100, 0xFFFF))
    nondet badLen = oneOf(Bool)
    val wLen = if (badLen) 2 else 0
    val ok = cdc.configured and not(badLen)
    all {
      cdc' = {
        ...cdc,
        breakDur: if (ok) dur else cdc.breakDur,
        lastOp: {
          ...initOp,
          op: "send_break",
          bmRequestType: 0x21,
          bRequest: 0x23,
          wValue: dur,
          wIndex: 0,
          wLength: wLen,
          expectStatus: if (ok) "ACK" else "STALL",
        },
      }
    }
  }

  // CDC 1.2 §3.6.2 / PSTN 1.2 §5.2 & §6.3.12: Bulk OUT on EP2 when Configured and DTR asserted
  action bulkOut = {
    nondet blen = oneOf(Set(16, 64))
    nondet btag = oneOf(Set(1, 2))
    all {
      cdc.configured,
      cdc.dtr,
      cdc.rxQueueTags.length() < MAX_QUEUE,
      cdc' = {
        ...cdc,
        rxQueueTags: cdc.rxQueueTags.append(btag),
        rxQueueLens: cdc.rxQueueLens.append(blen),
        lastOp: {
          ...initOp,
          op: "bulk_out",
          bulkLen: blen,
          bulkTag: btag,
          expectStatus: "ACK",
          expectLen: blen,
        },
      }
    }
  }

  // CDC 1.2 §3.6.2: Bulk IN lossless FIFO loopback read from EP2 IN verifying FIFO order & length
  action bulkIn = {
    val headTag = if (cdc.rxQueueTags.length() > 0) cdc.rxQueueTags[0] else 0
    val headLen = if (cdc.rxQueueLens.length() > 0) cdc.rxQueueLens[0] else 0
    val dropData = MODE == "mut_drop_loopback"
    all {
      cdc.configured,
      cdc.rxQueueTags.length() > 0,
      cdc' = {
        ...cdc,
        rxQueueTags: cdc.rxQueueTags.slice(1, cdc.rxQueueTags.length()),
        rxQueueLens: cdc.rxQueueLens.slice(1, cdc.rxQueueLens.length()),
        loopbackFault: cdc.loopbackFault or dropData,
        lastOp: {
          ...initOp,
          op: "bulk_in",
          bulkLen: if (dropData) 0 else headLen,
          bulkTag: headTag,
          expectStatus: "ACK",
          expectLen: if (dropData) 0 else headLen,
        },
      }
    }
  }

  action step = any {
    reqSetConfiguration,
    reqSetLineCoding,
    reqGetLineCoding,
    reqSetControlLineState,
    reqSendBreak,
    bulkOut,
    bulkIn,
  }

  // CDC PSTN 1.2 §6.3.10–§6.3.11 Table 17 & CDC 1.2 §3.6.2 state domain invariant
  val invTypeOK = and {
    cdc.bitrate.in(Set(9600, 115200)),
    cdc.stopBits.in(Set(0, 1)),
    cdc.parity.in(Set(0, 1)),
    cdc.dataBits.in(Set(8)),
    cdc.rxQueueTags.length() <= MAX_QUEUE,
    cdc.rxQueueLens.length() == cdc.rxQueueTags.length(),
  }

  // USB 2.0 §9.3.1 / CDC PSTN 1.2 §6.3.10–§6.3.12 bmRequestType direction check invariant
  val invDirChecked = not(cdc.dirFault)
  // CDC 1.2 §3.6.2 lossless data-class FIFO loopback invariant
  val invLoopbackExact = not(cdc.loopbackFault)

  val invAll = and {
    invTypeOK,
    invDirChecked,
    invLoopbackExact,
  }
}

module usb_if_cdc_acm {
  import usb_if_cdc_acm_core(MODE = "std").*
}

module usb_if_cdc_acm_mut_dir_unchecked {
  import usb_if_cdc_acm_core(MODE = "mut_dir_unchecked").*
}

module usb_if_cdc_acm_mut_drop_loopback {
  import usb_if_cdc_acm_core(MODE = "mut_drop_loopback").*
}
