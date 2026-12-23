// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_desc_base", "main": "vsf_usbh_desc", "init": "init", "step": "step", "invariants": ["invAll"], "expect": "pass", "source": "source/component/usb/host/vsf_usbh.c"}, {"id": "vsf_usbh_desc_m_use_after_advance", "main": "vsf_usbh_desc_m_use_after_advance", "init": "init", "step": "step", "invariants": ["invAll"], "expect": "violation", "source": "source/component/usb/host/vsf_usbh.c"}, {"id": "vsf_usbh_desc_m_no_min_blen", "main": "vsf_usbh_desc_m_no_min_blen", "init": "init", "step": "step", "invariants": ["invNextEpBounds"], "expect": "violation", "source": "source/component/usb/host/vsf_usbh.c"}, {"id": "vsf_usbh_desc_m_ss_comp_no_bounds", "main": "vsf_usbh_desc_m_ss_comp_no_bounds", "init": "init", "step": "step", "invariants": ["invNextEpBounds"], "expect": "violation", "source": "source/component/usb/host/vsf_usbh.c"}, {"id": "vsf_usbh_desc_m_tlv_zero_len_loop", "main": "vsf_usbh_desc_m_tlv_zero_len_loop", "init": "init", "step": "step", "invariants": ["invNoOobOrStall"], "expect": "violation", "source": "source/component/usb/host/vsf_usbh.c"}]}
module vsf_usbh_desc_core {
  const MUT: str

  pure val USB_DT_ENDPOINT = 5
  pure val USB_DT_SS_ENDPOINT_COMP = 48
  pure val USB_DT_HID = 33
  pure val MAX_BUF = 10

  type DescState = {
    stepCount: int,
    lastOp: str,
    passNull: bool,
    bufSize: int,
    ep0Len: int,
    d1Len: int,
    d1Type: int,
    d2Len: int,
    d2Type: int,
    targetType: int,
    nextOff: int,
    extraOff: int,
    refNextOff: int,
    refExtraOff: int,
    oobRead: bool,
    nullDeref: bool,
    divZeroOrStall: bool,
    sawValidNextEp: bool,
    sawSsCompSkip: bool,
    sawTruncatedReject: bool,
    sawNullReject: bool,
    sawExtraMatch: bool,
  }

  var st: DescState
  val vars = st

  pure def getByte(ep0Len: int, d1Len: int, d1Type: int, d2Len: int, d2Type: int, off: int): int =
    if (off == 0) ep0Len
    else if (off == 1) USB_DT_ENDPOINT
    else if (off == ep0Len) d1Len
    else if (off == ep0Len + 1) d1Type
    else if (off == ep0Len + d1Len) d2Len
    else if (off == ep0Len + d1Len + 1) d2Type
    else 0

  pure def safeRead(bufSize: int, off: int): bool =
    off >= 0 and off < bufSize

  pure def refNextEp(passNull: bool, bufSize: int, ep0Len: int, d1Len: int, d1Type: int, d2Len: int): int =
    if (passNull or bufSize < 2 or ep0Len < 2 or bufSize <= ep0Len) -1
    else {
      val rem1 = bufSize - ep0Len
      if (rem1 < 2 or d1Len < 2 or rem1 < d1Len) -1
      else if (d1Type == USB_DT_SS_ENDPOINT_COMP) {
        if (rem1 > d1Len) {
          val rem2 = rem1 - d1Len
          if (rem2 < 2 or d2Len < 2 or rem2 < d2Len) -1
          else ep0Len + d1Len
        } else -1
      } else ep0Len
    }

  pure def implNextEp(passNull: bool, bufSize: int, ep0Len: int, d1Len: int, d1Type: int, d2Len: int): { off: int, oob: bool, nullDeref: bool } =
    if (MUT == "use_after_advance") {
      if (passNull) { off: -1, oob: false, nullDeref: true }
      else if (bufSize <= ep0Len) { off: -1, oob: false, nullDeref: false }
      else {
        val off1 = ep0Len
        val sizeAfterBug = bufSize - d1Len
        if (d1Type == USB_DT_SS_ENDPOINT_COMP) {
          if (sizeAfterBug > d1Len) { off: off1 + d1Len, oob: off1 + d1Len + 1 >= bufSize, nullDeref: false }
          else { off: -1, oob: false, nullDeref: false }
        } else {
          { off: off1, oob: false, nullDeref: false }
        }
      }
    } else if (MUT == "no_min_blen") {
      if (passNull or bufSize <= ep0Len) { off: -1, oob: false, nullDeref: false }
      else {
        val rem1 = bufSize - ep0Len
        if (rem1 < d1Len) { off: -1, oob: false, nullDeref: false }
        else if (d1Type == USB_DT_SS_ENDPOINT_COMP) {
          if (rem1 > d1Len) {
            val rem2 = rem1 - d1Len
            if (rem2 < d2Len) { off: -1, oob: false, nullDeref: false }
            else { off: ep0Len + d1Len, oob: false, nullDeref: false }
          } else { off: -1, oob: false, nullDeref: false }
        } else { off: ep0Len, oob: false, nullDeref: false }
      }
    } else if (MUT == "ss_comp_no_bounds") {
      if (passNull or bufSize < 2 or ep0Len < 2 or bufSize <= ep0Len) { off: -1, oob: false, nullDeref: false }
      else {
        val rem1 = bufSize - ep0Len
        if (rem1 < 2 or d1Len < 2 or rem1 < d1Len) { off: -1, oob: false, nullDeref: false }
        else if (d1Type == USB_DT_SS_ENDPOINT_COMP) {
          if (rem1 > d1Len) { off: ep0Len + d1Len, oob: false, nullDeref: false }
          else { off: -1, oob: false, nullDeref: false }
        } else { off: ep0Len, oob: false, nullDeref: false }
      }
    } else {
      if (passNull or bufSize < 2 or ep0Len < 2 or bufSize <= ep0Len) { off: -1, oob: false, nullDeref: false }
      else {
        val rem1 = bufSize - ep0Len
        if (rem1 < 2 or d1Len < 2 or rem1 < d1Len) { off: -1, oob: false, nullDeref: false }
        else if (d1Type == USB_DT_SS_ENDPOINT_COMP) {
          if (rem1 > d1Len) {
            val rem2 = rem1 - d1Len
            if (rem2 < 2 or d2Len < 2 or rem2 < d2Len) { off: -1, oob: false, nullDeref: false }
            else { off: ep0Len + d1Len, oob: false, nullDeref: false }
          } else { off: -1, oob: false, nullDeref: false }
        } else { off: ep0Len, oob: false, nullDeref: false }
      }
    }

  pure def refExtraDesc(bufSize: int, ep0Len: int, d1Len: int, d1Type: int, d2Len: int, d2Type: int, targetType: int): int =
    if (bufSize < 2 or ep0Len < 2 or bufSize < ep0Len) -1
    else if (USB_DT_ENDPOINT == targetType) 0
    else {
      val off1 = ep0Len
      val rem1 = bufSize - ep0Len
      if (rem1 < 2 or d1Len < 2 or rem1 < d1Len) -1
      else if (d1Type == targetType) off1
      else {
        val off2 = off1 + d1Len
        val rem2 = rem1 - d1Len
        if (rem2 < 2 or d2Len < 2 or rem2 < d2Len) -1
        else if (d2Type == targetType) off2
        else -1
      }
    }

  pure def implExtraDesc(bufSize: int, ep0Len: int, d1Len: int, d1Type: int, d2Len: int, d2Type: int, targetType: int): { off: int, stall: bool } =
    if (MUT == "tlv_zero_len_loop") {
      if (bufSize < 2) { off: -1, stall: false }
      else if (ep0Len == 0) { off: -1, stall: true }
      else { off: refExtraDesc(bufSize, ep0Len, d1Len, d1Type, d2Len, d2Type, targetType), stall: false }
    } else {
      { off: refExtraDesc(bufSize, ep0Len, d1Len, d1Type, d2Len, d2Type, targetType), stall: false }
    }

  action init = {
    st' = {
      stepCount: 0,
      lastOp: "init",
      passNull: false,
      bufSize: 0,
      ep0Len: 0,
      d1Len: 0,
      d1Type: USB_DT_ENDPOINT,
      d2Len: 0,
      d2Type: USB_DT_ENDPOINT,
      targetType: USB_DT_HID,
      nextOff: -1,
      extraOff: -1,
      refNextOff: -1,
      refExtraOff: -1,
      oobRead: false,
      nullDeref: false,
      divZeroOrStall: false,
      sawValidNextEp: false,
      sawSsCompSkip: false,
      sawTruncatedReject: false,
      sawNullReject: false,
      sawExtraMatch: false,
    }
  }

  action checkNextEp(isNull: bool, sz: int, l0: int, l1: int, t1: int, l2: int): bool = {
    val refRes = refNextEp(isNull, sz, l0, l1, t1, l2)
    val implRes = implNextEp(isNull, sz, l0, l1, t1, l2)
    all {
      st.stepCount < 2,
      st' = { ...st,
        stepCount: st.stepCount + 1,
        lastOp: "next_ep",
        passNull: isNull,
        bufSize: sz,
        ep0Len: l0,
        d1Len: l1,
        d1Type: t1,
        d2Len: l2,
        d2Type: USB_DT_ENDPOINT,
        nextOff: implRes.off,
        refNextOff: refRes,
        extraOff: -1,
        refExtraOff: -1,
        oobRead: st.oobRead or implRes.oob,
        nullDeref: st.nullDeref or implRes.nullDeref,
        sawValidNextEp: st.sawValidNextEp or (implRes.off >= 0 and t1 != USB_DT_SS_ENDPOINT_COMP),
        sawSsCompSkip: st.sawSsCompSkip or (implRes.off >= 0 and t1 == USB_DT_SS_ENDPOINT_COMP),
        sawTruncatedReject: st.sawTruncatedReject or (not(isNull) and implRes.off == -1),
        sawNullReject: st.sawNullReject or (isNull and implRes.off == -1),
      },
    }
  }

  action checkExtra(sz: int, l0: int, l1: int, t1: int, l2: int, t2: int, tgt: int): bool = {
    val refRes = refExtraDesc(sz, l0, l1, t1, l2, t2, tgt)
    val implRes = implExtraDesc(sz, l0, l1, t1, l2, t2, tgt)
    all {
      st.stepCount < 2,
      st' = { ...st,
        stepCount: st.stepCount + 1,
        lastOp: "extra",
        passNull: false,
        bufSize: sz,
        ep0Len: l0,
        d1Len: l1,
        d1Type: t1,
        d2Len: l2,
        d2Type: t2,
        targetType: tgt,
        nextOff: -1,
        refNextOff: -1,
        extraOff: implRes.off,
        refExtraOff: refRes,
        divZeroOrStall: st.divZeroOrStall or implRes.stall,
        sawExtraMatch: st.sawExtraMatch or (implRes.off >= 0),
        sawTruncatedReject: st.sawTruncatedReject or (implRes.off == -1),
      },
    }
  }

  action step = any {
    checkNextEp(true, 10, 4, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 1, 4, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 6, 0, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 4, 4, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 5, 4, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 6, 4, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 8, 4, 4, USB_DT_ENDPOINT, 4),
    checkNextEp(false, 7, 4, 3, USB_DT_SS_ENDPOINT_COMP, 4),
    checkNextEp(false, 8, 4, 3, USB_DT_SS_ENDPOINT_COMP, 4),
    checkNextEp(false, 10, 4, 3, USB_DT_SS_ENDPOINT_COMP, 5),
    checkNextEp(false, 10, 4, 3, USB_DT_SS_ENDPOINT_COMP, 3),
    checkExtra(0, 4, 3, USB_DT_HID, 4, USB_DT_ENDPOINT, USB_DT_HID),
    checkExtra(8, 0, 3, USB_DT_HID, 4, USB_DT_ENDPOINT, USB_DT_HID),
    checkExtra(6, 4, 3, USB_DT_HID, 4, USB_DT_ENDPOINT, USB_DT_HID),
    checkExtra(8, 4, 3, USB_DT_HID, 4, USB_DT_ENDPOINT, USB_DT_HID),
    checkExtra(10, 4, 3, USB_DT_ENDPOINT, 3, USB_DT_HID, USB_DT_HID),
    checkExtra(10, 4, 3, USB_DT_ENDPOINT, 3, USB_DT_ENDPOINT, USB_DT_HID),
  }

  val invNoNullDeref = not(st.nullDeref)
  val invNoOobOrStall = not(st.oobRead) and not(st.divZeroOrStall)

  val invNextEpBounds =
    (st.lastOp == "next_ep" and st.nextOff >= 0) implies all {
      not(st.passNull),
      st.bufSize >= 2,
      st.ep0Len >= 2,
      st.nextOff >= st.ep0Len,
      st.nextOff + 2 <= st.bufSize,
      getByte(st.ep0Len, st.d1Len, st.d1Type, st.d2Len, st.d2Type, st.nextOff) >= 2,
      st.nextOff + getByte(st.ep0Len, st.d1Len, st.d1Type, st.d2Len, st.d2Type, st.nextOff) <= st.bufSize,
    }

  val invExtraBounds =
    (st.lastOp == "extra" and st.extraOff >= 0) implies all {
      st.extraOff + 2 <= st.bufSize,
      getByte(st.ep0Len, st.d1Len, st.d1Type, st.d2Len, st.d2Type, st.extraOff) >= 2,
      st.extraOff + getByte(st.ep0Len, st.d1Len, st.d1Type, st.d2Len, st.d2Type, st.extraOff) <= st.bufSize,
      getByte(st.ep0Len, st.d1Len, st.d1Type, st.d2Len, st.d2Type, st.extraOff + 1) == st.targetType,
    }

  val invRefinement = all {
    st.nextOff == st.refNextOff,
    st.extraOff == st.refExtraOff,
  }

  invariant invAll = all {
    invNoNullDeref,
    invNoOobOrStall,
    invNextEpBounds,
    invExtraBounds,
    invRefinement,
  }
}

module vsf_usbh_desc {
  import vsf_usbh_desc_core(MUT = "current").*
}

module vsf_usbh_desc_m_use_after_advance {
  import vsf_usbh_desc_core(MUT = "use_after_advance").*
}

module vsf_usbh_desc_m_no_min_blen {
  import vsf_usbh_desc_core(MUT = "no_min_blen").*
}

module vsf_usbh_desc_m_ss_comp_no_bounds {
  import vsf_usbh_desc_core(MUT = "ss_comp_no_bounds").*
}

module vsf_usbh_desc_m_tlv_zero_len_loop {
  import vsf_usbh_desc_core(MUT = "tlv_zero_len_loop").*
}
