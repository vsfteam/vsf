// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "usb_if_ch9", "main": "usb_if_ch9", "expect": "pass", "invariants": ["invAll"], "source": "USB 2.0 Ch9 / source/component/usb/device/vsf_usbd.c", "smoke": true}, {"id": "usb_if_ch9_mut_get_cfg_unconfigured", "main": "usb_if_ch9_mut_get_cfg_unconfigured", "expect": "violation", "invariants": ["invAll"], "source": "USB 2.0 Ch9 / source/component/usb/device/vsf_usbd.c", "smoke": true}, {"id": "usb_if_ch9_mut_ep_halt_unsupported", "main": "usb_if_ch9_mut_ep_halt_unsupported", "expect": "violation", "invariants": ["invAll"], "source": "USB 2.0 Ch9 / source/component/usb/device/vsf_usbd.c", "smoke": true}, {"id": "usb_if_ch9_mut_no_desc_truncate", "main": "usb_if_ch9_mut_no_desc_truncate", "expect": "violation", "invariants": ["invAll"], "source": "USB 2.0 Ch9 / source/component/usb/device/vsf_usbd.c", "smoke": true}]}
// USB 2.0 Chapter 9 Standard Wire-Level Formal Specification.
// Black-box protocol model for live ITF trace generation (`quint run --out-itf`)
// and real USB/IP CMD_SUBMIT / RET_SUBMIT differential replay against vsf_usbd.c.
module usb_if_ch9_core {
  const MODE: str

  type WireReq = {
    op: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wIndex: int,
    wLength: int,
    expectStatus: str,
    expectLen: int,
    expectVal: int,
  }

  type Ch9State = {
    configured: bool,
    cfgVal: int,
    alt0: int,
    alt1: int,
    ep1InHalted: bool,
    ep2OutHalted: bool,
    haltFault: bool,
    truncFault: bool,
    lastReq: WireReq,
  }

  var s: Ch9State
  val vars = s

  pure val initReq: WireReq = {
    op: "init",
    bmRequestType: 0,
    bRequest: 0,
    wValue: 0,
    wIndex: 0,
    wLength: 0,
    expectStatus: "ACK",
    expectLen: 0,
    expectVal: 0,
  }

  // USB 2.0 §9.5 / Table 9-5 (Descriptor Types) & Table 9-8/9-10/9-15/9-16:
  // Device (18B), Config (59B in usbip_std_dev_ch9), String0 LANGID (4B), String1 (8B).
  pure def descFullLen(kind: str): int =
    if (kind == "dev") 18
    else if (kind == "cfg") 59
    else if (kind == "str0") 4
    else if (kind == "str1") 8
    else 0

  pure def descWValue(kind: str): int =
    if (kind == "dev") 0x0100
    else if (kind == "cfg") 0x0200
    else if (kind == "str0") 0x0300
    else if (kind == "str1") 0x0301
    else 0x0205

  pure def descWIndex(kind: str): int =
    if (kind == "str1") 0x0409 else 0

  action init = {
    s' = {
      configured: false,
      cfgVal: 0,
      alt0: 0,
      alt1: 0,
      ep1InHalted: false,
      ep2OutHalted: false,
      haltFault: false,
      truncFault: false,
      lastReq: initReq,
    }
  }

  // USB 2.0 §9.4.3 GET_DESCRIPTOR (Table 9-4, Table 9-5):
  // Valid in Default/Address/Configured; truncates to min(wLength, fullLen) (§9.3.5);
  // nonexistent descriptor index (0x0205) MUST STALL EP0 (§9.2.7 Request Error).
  action reqGetDescriptor = {
    nondet kind = oneOf(Set("dev", "cfg", "str0", "str1", "invalid"))
    nondet wLen = oneOf(Set(1, 8, 9, 18, 32, 64))
    val fullLen = descFullLen(kind)
    val isValid = kind != "invalid"
    val expLen =
      if (not(isValid)) 0
      else if (MODE == "mut_no_desc_truncate") fullLen
      else if (wLen < fullLen) wLen
      else fullLen
    val badTrunc = isValid and (expLen > wLen)
    all {
      s' = {
        ...s,
        truncFault: s.truncFault or badTrunc,
        lastReq: {
          op: "get_desc",
          bmRequestType: 0x80,
          bRequest: 0x06,
          wValue: descWValue(kind),
          wIndex: descWIndex(kind),
          wLength: wLen,
          expectStatus: if (isValid) "ACK" else "STALL",
          expectLen: expLen,
          expectVal: 0,
        },
      }
    }
  }

  // USB 2.0 §9.4.7 SET_CONFIGURATION (Table 9-4) & §9.1.1.5:
  // wValue=0 -> Address state (deconfigure); wValue=1 -> Configured; >1 -> STALL (§9.2.7).
  // Valid configuration change resets interface alt settings to 0 and clears EP halts.
  action reqSetConfiguration = {
    nondet cfg = oneOf(Set(0, 1, 2))
    val isValid = cfg == 0 or cfg == 1
    val nextCfg = if (not(isValid)) s.cfgVal else cfg
    val nextConfigured = if (not(isValid)) s.configured else (cfg == 1)
    all {
      s' = {
        ...s,
        configured: nextConfigured,
        cfgVal: nextCfg,
        alt0: if (isValid) 0 else s.alt0,
        alt1: if (isValid) 0 else s.alt1,
        ep1InHalted: if (isValid) false else s.ep1InHalted,
        ep2OutHalted: if (isValid) false else s.ep2OutHalted,
        lastReq: {
          op: "set_cfg",
          bmRequestType: 0x00,
          bRequest: 0x09,
          wValue: cfg,
          wIndex: 0,
          wLength: 0,
          expectStatus: if (isValid) "ACK" else "STALL",
          expectLen: 0,
          expectVal: cfg,
        },
      }
    }
  }

  // USB 2.0 §9.4.2 GET_CONFIGURATION (Table 9-4):
  // Returns 1 byte: 0 in Address state, bConfigurationValue (1) in Configured state.
  action reqGetConfiguration = {
    val retVal =
      if (not(s.configured) and MODE == "mut_get_cfg_unconfigured") 1
      else s.cfgVal
    all {
      s' = {
        ...s,
        lastReq: {
          op: "get_cfg",
          bmRequestType: 0x80,
          bRequest: 0x08,
          wValue: 0,
          wIndex: 0,
          wLength: 1,
          expectStatus: "ACK",
          expectLen: 1,
          expectVal: retVal,
        },
      }
    }
  }

  // USB 2.0 §9.4.10 SET_INTERFACE (Table 9-4):
  // Valid only in Configured state with valid interface (0..1) and alt (0..1);
  // otherwise MUST STALL (§9.2.7). Clears endpoint halt/data-toggle on selected interface.
  action reqSetInterface = {
    nondet ifs = oneOf(Set(0, 1, 5))
    nondet alt = oneOf(Set(0, 1, 2))
    val validIfs = ifs == 0 or ifs == 1
    val validAlt = alt == 0 or alt == 1
    val isValid = s.configured and validIfs and validAlt
    all {
      s' = {
        ...s,
        alt0: if (isValid and ifs == 0) alt else s.alt0,
        alt1: if (isValid and ifs == 1) alt else s.alt1,
        ep1InHalted: if (isValid and ifs == 0) false else s.ep1InHalted,
        ep2OutHalted: if (isValid and ifs == 1) false else s.ep2OutHalted,
        lastReq: {
          op: "set_ifs",
          bmRequestType: 0x01,
          bRequest: 0x0B,
          wValue: alt,
          wIndex: ifs,
          wLength: 0,
          expectStatus: if (isValid) "ACK" else "STALL",
          expectLen: 0,
          expectVal: alt,
        },
      }
    }
  }

  // USB 2.0 §9.4.4 GET_INTERFACE (Table 9-4):
  // Valid only in Configured state with valid interface (0..1); invalid wIndex MUST STALL.
  action reqGetInterface = {
    nondet ifs = oneOf(Set(0, 1, 5))
    val isValid = s.configured and (ifs == 0 or ifs == 1)
    val curAlt = if (ifs == 0) s.alt0 else s.alt1
    all {
      s' = {
        ...s,
        lastReq: {
          op: "get_ifs",
          bmRequestType: 0x81,
          bRequest: 0x0A,
          wValue: 0,
          wIndex: ifs,
          wLength: 1,
          expectStatus: if (isValid) "ACK" else "STALL",
          expectLen: if (isValid) 1 else 0,
          expectVal: if (isValid) curAlt else 0,
        },
      }
    }
  }

  // USB 2.0 §9.4.9 SET_FEATURE (Table 9-4, Table 9-6 ENDPOINT_HALT=0):
  // Non-zero endpoints require Configured state and valid endpoint; unmapped EP STALLs.
  action reqSetFeatureHalt = {
    nondet ep = oneOf(Set(0x81, 0x02, 0x89))
    val mapped = s.configured and (ep == 0x81 or ep == 0x02)
    val blockedByBug = mapped and MODE == "mut_ep_halt_unsupported"
    val ack = mapped and not(blockedByBug)
    all {
      s' = {
        ...s,
        ep1InHalted: if (ack and ep == 0x81) true else s.ep1InHalted,
        ep2OutHalted: if (ack and ep == 0x02) true else s.ep2OutHalted,
        haltFault: s.haltFault or blockedByBug,
        lastReq: {
          op: "set_halt",
          bmRequestType: 0x02,
          bRequest: 0x03,
          wValue: 0,
          wIndex: ep,
          wLength: 0,
          expectStatus: if (ack) "ACK" else "STALL",
          expectLen: 0,
          expectVal: 0,
        },
      }
    }
  }

  // USB 2.0 §9.4.1 CLEAR_FEATURE (Table 9-4, Table 9-6 ENDPOINT_HALT=0):
  // EP0 (0x00) valid in Address/Configured; non-zero EPs require Configured; unmapped STALLs.
  action reqClearFeatureHalt = {
    nondet ep = oneOf(Set(0x00, 0x81, 0x02, 0x89))
    val mapped = (ep == 0x00) or (s.configured and (ep == 0x81 or ep == 0x02))
    all {
      s' = {
        ...s,
        ep1InHalted: if (mapped and ep == 0x81) false else s.ep1InHalted,
        ep2OutHalted: if (mapped and ep == 0x02) false else s.ep2OutHalted,
        lastReq: {
          op: "clear_halt",
          bmRequestType: 0x02,
          bRequest: 0x01,
          wValue: 0,
          wIndex: ep,
          wLength: 0,
          expectStatus: if (mapped) "ACK" else "STALL",
          expectLen: 0,
          expectVal: 0,
        },
      }
    }
  }

  // USB 2.0 §9.4.5 GET_STATUS(ENDPOINT) (Table 9-4, Figure 9-6):
  // Requires bmRequestType=0x82 (IN); wrong direction (0x02, §9.3.1) or unmapped EP STALLs.
  action reqGetStatusEp = {
    nondet ep = oneOf(Set(0x00, 0x81, 0x02, 0x89))
    nondet badDir = oneOf(Bool)
    val mapped = (ep == 0x00) or (s.configured and (ep == 0x81 or ep == 0x02))
    val valid = mapped and not(badDir)
    val halted =
      if (ep == 0x81) s.ep1InHalted
      else if (ep == 0x02) s.ep2OutHalted
      else false
    all {
      s' = {
        ...s,
        lastReq: {
          op: "get_status_ep",
          bmRequestType: if (badDir) 0x02 else 0x82,
          bRequest: 0x00,
          wValue: 0,
          wIndex: ep,
          wLength: 2,
          expectStatus: if (valid) "ACK" else "STALL",
          expectLen: if (valid) 2 else 0,
          expectVal: if (valid and halted) 1 else 0,
        },
      }
    }
  }

  // USB 2.0 §9.4.8 SET_DESCRIPTOR (optional, 0x07), §9.3.1 (Reserved recipient 0x03),
  // and §9.2.7 Request Error (unknown bRequest 0x7F): unsupported/invalid requests MUST STALL EP0.
  action reqInvalidStd = {
    nondet kind = oneOf(Set("set_desc", "unknown_dev", "unknown_ifs", "bad_recip"))
    val bm =
      if (kind == "set_desc") 0x00
      else if (kind == "unknown_dev") 0x80
      else if (kind == "unknown_ifs") 0x81
      else 0x03
    val bReq = if (kind == "set_desc") 0x07 else 0x7F
    all {
      s' = {
        ...s,
        lastReq: {
          op: "invalid_req",
          bmRequestType: bm,
          bRequest: bReq,
          wValue: 0,
          wIndex: 0,
          wLength: 0,
          expectStatus: "STALL",
          expectLen: 0,
          expectVal: 0,
        },
      }
    }
  }

  action step = any {
    reqGetDescriptor,
    reqSetConfiguration,
    reqGetConfiguration,
    reqSetInterface,
    reqGetInterface,
    reqSetFeatureHalt,
    reqClearFeatureHalt,
    reqGetStatusEp,
    reqInvalidStd,
  }

  // USB 2.0 §9.1.1 / §9.4.7 / §9.4.10 state domain invariant
  val invTypeOK = and {
    s.cfgVal.in(Set(0, 1)),
    s.alt0.in(Set(0, 1)),
    s.alt1.in(Set(0, 1)),
    s.lastReq.expectStatus.in(Set("ACK", "STALL")),
  }

  // USB 2.0 §9.1.1.4–5 / §9.4.7 Address (unconfigured) state invariant
  val invUnconfiguredClean =
    not(s.configured) implies (
      s.cfgVal == 0
        and s.alt0 == 0
        and s.alt1 == 0
        and not(s.ep1InHalted)
        and not(s.ep2OutHalted)
    )

  // USB 2.0 §9.4.2 GET_CONFIGURATION consistency invariant
  val invGetCfgMatchesState =
    (s.lastReq.op == "get_cfg") implies (
      s.lastReq.expectStatus == "ACK"
        and s.lastReq.expectLen == 1
        and s.lastReq.expectVal == s.cfgVal
    )

  // USB 2.0 §9.3.5 / §9.4.3 descriptor wLength truncation invariant
  val invDescTruncate = not(s.truncFault)
  // USB 2.0 §9.4.9 ENDPOINT_HALT support invariant
  val invEpHaltCompliance = not(s.haltFault)

  val invAll = and {
    invTypeOK,
    invUnconfiguredClean,
    invGetCfgMatchesState,
    invDescTruncate,
    invEpHaltCompliance,
  }
}

module usb_if_ch9 {
  import usb_if_ch9_core(MODE = "std").*
}

module usb_if_ch9_mut_get_cfg_unconfigured {
  import usb_if_ch9_core(MODE = "mut_get_cfg_unconfigured").*
}

module usb_if_ch9_mut_ep_halt_unsupported {
  import usb_if_ch9_core(MODE = "mut_ep_halt_unsupported").*
}

module usb_if_ch9_mut_no_desc_truncate {
  import usb_if_ch9_core(MODE = "mut_no_desc_truncate").*
}
