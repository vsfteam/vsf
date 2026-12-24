// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_hid_std", "main": "vsf_usbd_hid_std", "init": "init", "step": "step", "invariants": ["invHidSpecCompliance"], "expect": "pass", "source": "USB-IF HID 1.11 Specification", "smoke": true}, {"id": "vsf_usbd_hid_std_mut_proto_init_boot", "main": "vsf_usbd_hid_std_mut_proto_init_boot", "init": "init", "step": "step", "invariants": ["invHidSpecCompliance"], "expect": "violation", "source": "USB-IF HID 1.11 Specification (\u00a77.2.6 default protocol)"}, {"id": "vsf_usbd_hid_std_mut_get_idle_nonzero_hi", "main": "vsf_usbd_hid_std_mut_get_idle_nonzero_hi", "init": "init", "step": "step", "invariants": ["invHidSpecCompliance"], "expect": "violation", "source": "USB-IF HID 1.11 Specification (\u00a77.2.3 GET_IDLE wValue hi==0)", "smoke": true}, {"id": "vsf_usbd_hid_std_mut_set_proto_len1", "main": "vsf_usbd_hid_std_mut_set_proto_len1", "init": "init", "step": "step", "invariants": ["invHidSpecCompliance"], "expect": "violation", "source": "USB-IF HID 1.11 Specification (\u00a77.2.6 SET_PROTOCOL wLength==0)", "smoke": true}, {"id": "vsf_usbd_hid_std_mut_set_report_oversize", "main": "vsf_usbd_hid_std_mut_set_report_oversize", "init": "init", "step": "step", "invariants": ["invHidSpecCompliance"], "expect": "violation", "source": "USB-IF HID 1.11 Specification (\u00a77.2.2 SET_REPORT)"}]}
// Official USB-IF Device Class Definition for Human Interface Devices (HID) 1.11
// Reference: USB Device Class Definition for HID, Version 1.11 (June 27, 2001)
//   - Section 7.2.1: Get_Report Request (0x01)
//   - Section 7.2.2: Set_Report Request (0x09)
//   - Section 7.2.3: Get_Idle Request (0x02, wValue high byte MUST be 0, wLength == 1)
//   - Section 7.2.4: Set_Idle Request (0x0A, wValue = (Duration<<8)|ReportID, wLength == 0)
//   - Section 7.2.5: Get_Protocol Request (0x03, wValue == 0, wLength == 1)
//   - Section 7.2.6: Set_Protocol Request (0x0B, wValue in {0=BOOT, 1=REPORT}, wLength == 0)
// Modeled directly from the USB-IF HID 1.11 spec for wire-level ITF trace replay.
module vsf_usbd_hid_std_core {
  const MODE: str

  pure val REPORT_LEN = 16
  pure val INPUT_ID = 1
  pure val OUTPUT_ID = 2
  pure val FEATURE_ID = 3

  pure val RTYPE_INPUT = 1
  pure val RTYPE_OUTPUT = 2
  pure val RTYPE_FEATURE = 3

  pure val PROTO_BOOT = 0
  pure val PROTO_REPORT = 1

  pure val REQ_GET_REPORT = 0x01
  pure val REQ_GET_IDLE = 0x02
  pure val REQ_GET_PROTOCOL = 0x03
  pure val REQ_SET_REPORT = 0x09
  pure val REQ_SET_IDLE = 0x0A
  pure val REQ_SET_PROTOCOL = 0x0B

  type HidStdState = {
    stepSeq: int,
    opKind: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wIndex: int,
    wLength: int,
    payloadByte: int,
    expectAck: bool,
    expectDataLen: int,
    expectByte0: int,
    expectByte1: int,
    protocol: int,
    idleInput1: int,
    featByte1: int,
    outCount: int,
    inSeq: int,
    inBusy: bool,
    protoInitBug: bool,
    getIdleHiBug: bool,
    setProtoLenBug: bool,
    setReportLenBug: bool,
  }

  var s: HidStdState

  pure def nextSeq(seq: int): int = (seq + 1) % 2

  pure def validReport(rtype: int, rid: int): bool =
    (rtype == RTYPE_INPUT and rid == INPUT_ID)
      or (rtype == RTYPE_OUTPUT and rid == OUTPUT_ID)
      or (rtype == RTYPE_FEATURE and rid == FEATURE_ID)

  pure def validSetReport(rtype: int, rid: int): bool =
    (rtype == RTYPE_OUTPUT and rid == OUTPUT_ID)
      or (rtype == RTYPE_FEATURE and rid == FEATURE_ID)

  action init = {
    // HID 1.11 §7.2.6: Device defaults to Report Protocol (1) on configuration/reset
    val initProto = if (MODE == "mut_proto_init_boot") PROTO_BOOT else PROTO_REPORT
    s' = {
      stepSeq: 0,
      opKind: "INIT",
      bmRequestType: 0,
      bRequest: 0,
      wValue: 0,
      wIndex: 0,
      wLength: 0,
      payloadByte: 0,
      expectAck: true,
      expectDataLen: 0,
      expectByte0: -1,
      expectByte1: -1,
      protocol: initProto,
      idleInput1: 0,
      featByte1: 0xDE,
      outCount: 0,
      inSeq: 0,
      inBusy: false,
      protoInitBug: initProto != PROTO_REPORT,
      getIdleHiBug: false,
      setProtoLenBug: false,
      setReportLenBug: false,
    }
  }

  // HID 1.11 §7.2.1 Get_Report (bmRequestType=0xA1, bRequest=0x01)
  action reqGetReport(rtype: int, rid: int, wl: int): bool = {
    val wv = rtype * 256 + rid
    val ok = validReport(rtype, rid) and (wl > 0)
    val expLen = if (wl < REPORT_LEN) wl else REPORT_LEN
    val expB0 = if (rtype == RTYPE_INPUT) INPUT_ID else if (rtype == RTYPE_OUTPUT) OUTPUT_ID else FEATURE_ID
    val expB1 = if (rtype == RTYPE_FEATURE and wl >= 2) s.featByte1 else -1
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0xA1,
      bRequest: REQ_GET_REPORT,
      wValue: wv,
      wIndex: 0,
      wLength: wl,
      payloadByte: 0,
      expectAck: ok,
      expectDataLen: if (ok) expLen else 0,
      expectByte0: if (ok) expB0 else -1,
      expectByte1: if (ok) expB1 else -1,
    }
  }

  // HID 1.11 §7.2.2 Set_Report (bmRequestType=0x21, bRequest=0x09)
  action reqSetReport(rtype: int, rid: int, wl: int, pbyte: int): bool = {
    val wv = rtype * 256 + rid
    val lenOk = if (MODE == "mut_set_report_oversize") (wl > 0) else (wl == REPORT_LEN)
    val ok = validSetReport(rtype, rid) and lenOk
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0x21,
      bRequest: REQ_SET_REPORT,
      wValue: wv,
      wIndex: 0,
      wLength: wl,
      payloadByte: pbyte,
      expectAck: ok,
      expectDataLen: 0,
      expectByte0: -1,
      expectByte1: -1,
      featByte1: if (ok and rtype == RTYPE_FEATURE) pbyte else s.featByte1,
      setReportLenBug: s.setReportLenBug or (ok and wl != REPORT_LEN),
    }
  }

  // HID 1.11 §7.2.3 Get_Idle (bmRequestType=0xA1, bRequest=0x02)
  // wValue high byte MUST be 0; wValue low byte is ReportID; wLength MUST be 1.
  action reqGetIdle(hi: int, rid: int, wl: int): bool = {
    val wv = hi * 256 + rid
    val hiOk = if (MODE == "mut_get_idle_nonzero_hi") (hi == RTYPE_INPUT) else (hi == 0)
    val ok = hiOk and (rid == INPUT_ID) and (wl == 1)
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0xA1,
      bRequest: REQ_GET_IDLE,
      wValue: wv,
      wIndex: 0,
      wLength: wl,
      payloadByte: 0,
      expectAck: ok,
      expectDataLen: if (ok) 1 else 0,
      expectByte0: if (ok) s.idleInput1 else -1,
      expectByte1: -1,
      getIdleHiBug: s.getIdleHiBug or (ok and hi != 0),
    }
  }

  // HID 1.11 §7.2.4 Set_Idle (bmRequestType=0x21, bRequest=0x0A, wLength=0)
  action reqSetIdle(dur: int, rid: int, wl: int): bool = {
    val wv = dur * 256 + rid
    val ok = (wl == 0) and (rid == 0 or rid == INPUT_ID)
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0x21,
      bRequest: REQ_SET_IDLE,
      wValue: wv,
      wIndex: 0,
      wLength: wl,
      payloadByte: 0,
      expectAck: ok,
      expectDataLen: 0,
      expectByte0: -1,
      expectByte1: -1,
      idleInput1: if (ok) dur else s.idleInput1,
    }
  }

  // HID 1.11 §7.2.5 Get_Protocol (bmRequestType=0xA1, bRequest=0x03, wValue=0, wLength=1)
  action reqGetProtocol(wv: int, wl: int): bool = {
    val ok = (wv == 0) and (wl == 1)
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0xA1,
      bRequest: REQ_GET_PROTOCOL,
      wValue: wv,
      wIndex: 0,
      wLength: wl,
      payloadByte: 0,
      expectAck: ok,
      expectDataLen: if (ok) 1 else 0,
      expectByte0: if (ok) s.protocol else -1,
      expectByte1: -1,
    }
  }

  // HID 1.11 §7.2.6 Set_Protocol (bmRequestType=0x21, bRequest=0x0B, wValue in {0,1}, wLength=0)
  action reqSetProtocol(wv: int, wl: int): bool = {
    val lenOk = if (MODE == "mut_set_proto_len1") (wl == 1) else (wl == 0)
    val ok = lenOk and (wv == PROTO_BOOT or wv == PROTO_REPORT)
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0x21,
      bRequest: REQ_SET_PROTOCOL,
      wValue: wv,
      wIndex: 0,
      wLength: wl,
      payloadByte: 0,
      expectAck: ok,
      expectDataLen: 0,
      expectByte0: -1,
      expectByte1: -1,
      protocol: if (ok) wv else s.protocol,
      setProtoLenBug: s.setProtoLenBug or (ok and wl != 0),
    }
  }

  // Interrupt OUT report transfer (ep 1 OUT)
  action sendIntOut(pbyte: int): bool = {
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "INT_OUT",
      bmRequestType: 0,
      bRequest: 0,
      wValue: OUTPUT_ID,
      wIndex: 0,
      wLength: REPORT_LEN,
      payloadByte: pbyte,
      expectAck: true,
      expectDataLen: 0,
      expectByte0: -1,
      expectByte1: -1,
      outCount: (s.outCount + 1) % 2,
    }
  }

  // Trigger and read Interrupt IN report transfer (ep 1 IN)
  action recvIntIn = {
    val nextSeqId = if (s.inSeq >= 2) 1 else s.inSeq + 1
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "INT_IN",
      bmRequestType: 0,
      bRequest: 0,
      wValue: INPUT_ID,
      wIndex: 0,
      wLength: REPORT_LEN,
      payloadByte: nextSeqId,
      expectAck: true,
      expectDataLen: REPORT_LEN,
      expectByte0: INPUT_ID,
      expectByte1: nextSeqId,
      inSeq: nextSeqId,
    }
  }

  action step = any {
    {
      nondet rtype = oneOf(Set(0, 1, 2, 3))
      nondet rid = oneOf(Set(1, 2, 3))
      nondet wl = oneOf(Set(0, 8, 16))
      reqGetReport(rtype, rid, wl)
    },
    {
      nondet rtype = oneOf(Set(2, 3))
      nondet rid = oneOf(Set(2, 3))
      nondet wl = oneOf(Set(0, 16, 32))
      nondet pb = oneOf(Set(0x11, 0xA5))
      reqSetReport(rtype, rid, wl, pb)
    },
    {
      nondet hi = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(1, 2))
      reqGetIdle(hi, INPUT_ID, wl)
    },
    {
      nondet dur = oneOf(Set(0, 5, 42))
      nondet rid = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(0, 1))
      reqSetIdle(dur, rid, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(1, 2))
      reqGetProtocol(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1, 2))
      nondet wl = oneOf(Set(0, 1))
      reqSetProtocol(wv, wl)
    },
    {
      nondet pb = oneOf(Set(0x55, 0x77))
      sendIntOut(pb)
    },
    recvIntIn,
  }

  val invHidSpecCompliance = and {
    s.protocol == PROTO_BOOT or s.protocol == PROTO_REPORT,
    s.idleInput1 >= 0 and s.idleInput1 <= 255,
    not(s.protoInitBug),
    not(s.getIdleHiBug),
    not(s.setProtoLenBug),
    not(s.setReportLenBug),
  }
}

module vsf_usbd_hid_std {
  import vsf_usbd_hid_std_core(MODE = "std").*
}

module vsf_usbd_hid_std_mut_proto_init_boot {
  import vsf_usbd_hid_std_core(MODE = "mut_proto_init_boot").*
}

module vsf_usbd_hid_std_mut_get_idle_nonzero_hi {
  import vsf_usbd_hid_std_core(MODE = "mut_get_idle_nonzero_hi").*
}

module vsf_usbd_hid_std_mut_set_proto_len1 {
  import vsf_usbd_hid_std_core(MODE = "mut_set_proto_len1").*
}

module vsf_usbd_hid_std_mut_set_report_oversize {
  import vsf_usbd_hid_std_core(MODE = "mut_set_report_oversize").*
}
