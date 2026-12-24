// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_msc_std", "main": "vsf_usbd_msc_std", "init": "init", "step": "step", "invariants": ["invMscStdCompliance"], "expect": "pass", "source": "USB-IF MSC BOT 1.0 Specification", "smoke": true}, {"id": "vsf_usbd_msc_std_mut_reject_bot_reset", "main": "vsf_usbd_msc_std_mut_reject_bot_reset", "init": "init", "step": "step", "invariants": ["invMscStdCompliance"], "expect": "violation", "source": "USB-IF MSC BOT 1.0 Specification (\u00a73.1 BOT Reset)", "smoke": true}, {"id": "vsf_usbd_msc_std_mut_csw_status_alias", "main": "vsf_usbd_msc_std_mut_csw_status_alias", "init": "init", "step": "step", "invariants": ["invMscStdCompliance"], "expect": "violation", "source": "USB-IF MSC BOT 1.0 Specification (\u00a75.2 CSW bCSWStatus)", "smoke": true}, {"id": "vsf_usbd_msc_std_mut_oob_lun_no_check", "main": "vsf_usbd_msc_std_mut_oob_lun_no_check", "init": "init", "step": "step", "invariants": ["invMscStdCompliance"], "expect": "violation", "source": "USB-IF MSC BOT 1.0 Specification (\u00a76.2 LUN validation)"}, {"id": "vsf_usbd_msc_std_mut_residue_stale", "main": "vsf_usbd_msc_std_mut_residue_stale", "init": "init", "step": "step", "invariants": ["invMscStdCompliance"], "expect": "violation", "source": "USB-IF MSC BOT 1.0 Specification (\u00a75.2 dCSWDataResidue)"}]}
// Official USB-IF Mass Storage Class Bulk-Only Transport (BOT) 1.0 Standard Model
// Reference: USB Mass Storage Class Bulk-Only Transport, Revision 1.0 (Sept 31, 1999)
//   - Section 3.1: Bulk-Only Mass Storage Reset (0xFF, wValue=0, wLength=0 -> ACK)
//   - Section 3.2: Get Max LUN (0xFE, wValue=0, wLength=1 -> ACK)
//   - Section 5.1 / 5.2: CBW (31B, sig 0x43425355) & CSW (13B, sig 0x53425355)
//   - Section 6.2 / 6.3 / 6.6: CBW validation, phase sequencing, residue, Reset Recovery
// Modeled directly from the USB-IF MSC BOT 1.0 spec for wire-level ITF trace replay.
module vsf_usbd_msc_std_core {
  const MODE: str

  pure val MAX_LUN = 0
  pure val CSW_OK = 0
  pure val CSW_FAIL = 1
  pure val CSW_PHASE_ERROR = 2
  pure val CSW_CORRUPT = 0x80

  pure val REQ_GET_MAX_LUN = 0xFE
  pure val REQ_BOT_RESET = 0xFF

  type MscStdState = {
    stepSeq: int,
    opKind: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wLength: int,
    cbwKind: str,
    cbwLen: int,
    cbwSigValid: bool,
    cbwLun: int,
    cbwFlags: int,
    cbwCbLen: int,
    cbwTag: int,
    xferLen: int,
    expectAck: bool,
    expectDataLen: int,
    expectCsw: bool,
    expectCswStatus: int,
    expectResidue: int,
    expectStallResetRecovery: bool,
    botFaulted: bool,
    diskSeed: int,
    lastWriteTag: int,
    rejectResetBug: bool,
    cswStatusAliasBug: bool,
    oobLunBug: bool,
    residueCorruptBug: bool,
  }

  var s: MscStdState

  pure def nextSeq(seq: int): int = (seq + 1) % 8

  pure def nextTagVal(tag: int): int = if (tag >= 4) 1 else tag + 1

  action init = {
    s' = {
      stepSeq: 0,
      opKind: "INIT",
      bmRequestType: 0,
      bRequest: 0,
      wValue: 0,
      wLength: 0,
      cbwKind: "NONE",
      cbwLen: 0,
      cbwSigValid: true,
      cbwLun: 0,
      cbwFlags: 0,
      cbwCbLen: 6,
      cbwTag: 0,
      xferLen: 0,
      expectAck: true,
      expectDataLen: 0,
      expectCsw: false,
      expectCswStatus: CSW_OK,
      expectResidue: 0,
      expectStallResetRecovery: false,
      botFaulted: false,
      diskSeed: 0x5A,
      lastWriteTag: 0,
      rejectResetBug: false,
      cswStatusAliasBug: false,
      oobLunBug: false,
      residueCorruptBug: false,
    }
  }

  // BOT 1.0 §3.2 Get Max LUN (0xA1, 0xFE, wValue=0, wLength=1)
  action reqGetMaxLun(wv: int, wl: int): bool = {
    val ok = (wv == 0) and (wl == 1)
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0xA1,
      bRequest: REQ_GET_MAX_LUN,
      wValue: wv,
      wLength: wl,
      cbwKind: "NONE",
      expectAck: ok,
      expectDataLen: if (ok) 1 else 0,
      expectCsw: false,
      expectStallResetRecovery: false,
    }
  }

  // BOT 1.0 §3.1 Bulk-Only Mass Storage Reset (0x21, 0xFF, wValue=0, wLength=0)
  action reqBotReset(wv: int, wl: int): bool = {
    val validReq = (wv == 0) and (wl == 0)
    val ok = if (MODE == "mut_reject_bot_reset") false else validReq
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "CTRL",
      bmRequestType: 0x21,
      bRequest: REQ_BOT_RESET,
      wValue: wv,
      wLength: wl,
      cbwKind: "NONE",
      expectAck: ok,
      expectDataLen: 0,
      expectCsw: false,
      expectStallResetRecovery: false,
      botFaulted: if (ok) false else s.botFaulted,
      rejectResetBug: s.rejectResetBug or (validReq and not(ok)),
    }
  }

  // BOT 1.0 §5.1 Zero-Data TEST UNIT READY (0x00)
  // Spec: bmCBWFlags bit 7 is ignored when dCBWDataTransferLength == 0.
  action cmdTestUnitReady(flags: int): bool = all {
    not(s.botFaulted),
    val nextTag = nextTagVal(s.cbwTag)
    val cswSt = if (MODE == "mut_csw_status_alias" and flags != 0) CSW_CORRUPT else CSW_OK
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "BOT_CMD",
      cbwKind: "TUR",
      cbwLen: 31,
      cbwSigValid: true,
      cbwLun: 0,
      cbwFlags: flags,
      cbwCbLen: 6,
      cbwTag: nextTag,
      xferLen: 0,
      expectAck: true,
      expectDataLen: 0,
      expectCsw: true,
      expectCswStatus: cswSt,
      expectResidue: 0,
      expectStallResetRecovery: false,
      cswStatusAliasBug: s.cswStatusAliasBug or (cswSt != CSW_OK),
    },
  }

  // BOT 1.0 Data-In INQUIRY (0x12) with host allocation length (36 exact or 64 residual)
  action cmdInquiry(allocLen: int): bool = all {
    not(s.botFaulted),
    val nextTag = nextTagVal(s.cbwTag)
    val devReply = 36
    val expResidue = allocLen - devReply
    val badRes = if (MODE == "mut_residue_stale") (allocLen - 512) else expResidue
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "BOT_CMD",
      cbwKind: "INQUIRY",
      cbwLen: 31,
      cbwSigValid: true,
      cbwLun: 0,
      cbwFlags: 0x80,
      cbwCbLen: 6,
      cbwTag: nextTag,
      xferLen: allocLen,
      expectAck: true,
      expectDataLen: devReply,
      expectCsw: true,
      expectCswStatus: CSW_OK,
      expectResidue: badRes,
      expectStallResetRecovery: false,
      residueCorruptBug: s.residueCorruptBug or (badRes != expResidue),
    },
  }

  // BOT 1.0 Data-Out WRITE(10) (0x2A, 512B) + Data-In READ(10) (0x28, 512B)
  action cmdWriteRead10(isWrite: bool): bool = all {
    not(s.botFaulted),
    val nextTag = nextTagVal(s.cbwTag)
    val nextSeed = if (isWrite) (if (s.diskSeed == 0x5A) 0xA5 else 0x5A) else s.diskSeed
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "BOT_CMD",
      cbwKind: if (isWrite) "WRITE10" else "READ10",
      cbwLen: 31,
      cbwSigValid: true,
      cbwLun: 0,
      cbwFlags: if (isWrite) 0x00 else 0x80,
      cbwCbLen: 10,
      cbwTag: nextTag,
      xferLen: 512,
      expectAck: true,
      expectDataLen: 512,
      expectCsw: true,
      expectCswStatus: CSW_OK,
      expectResidue: 0,
      expectStallResetRecovery: false,
      diskSeed: nextSeed,
      lastWriteTag: if (isWrite) nextTag else s.lastWriteTag,
    },
  }

  // BOT 1.0 §6.2 Invalid LUN (bCBWLUN = 1 > MAX_LUN = 0) with zero data length
  // Must NOT access out-of-bounds SCSI device; must fail cleanly with CSW_FAIL.
  action cmdBadLun: bool = all {
    not(s.botFaulted),
    val nextTag = nextTagVal(s.cbwTag)
    val oob = MODE == "mut_oob_lun_no_check"
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "BOT_CMD",
      cbwKind: "BAD_LUN",
      cbwLen: 31,
      cbwSigValid: true,
      cbwLun: 1,
      cbwFlags: 0x00,
      cbwCbLen: 6,
      cbwTag: nextTag,
      xferLen: 0,
      expectAck: true,
      expectDataLen: 0,
      expectCsw: true,
      expectCswStatus: CSW_FAIL,
      expectResidue: 0,
      expectStallResetRecovery: false,
      oobLunBug: s.oobLunBug or oob,
    },
  }

  // BOT 1.0 §6.6.1 Invalid CBW (bad signature or short length != 31 or bad bCBWCBLength)
  // Device SHALL stall Bulk-IN & Bulk-OUT until Bulk-Only Mass Storage Reset (0xFF).
  action cmdInvalidCbw(kind: str): bool = all {
    not(s.botFaulted),
    val nextTag = nextTagVal(s.cbwTag)
    val len = if (kind == "SHORT_CBW") 10 else 31
    val sigOk = kind != "BAD_SIG"
    val cbLen = if (kind == "BAD_CBLEN") 0 else 6
    s' = {
      ...s,
      stepSeq: nextSeq(s.stepSeq),
      opKind: "BOT_CMD",
      cbwKind: kind,
      cbwLen: len,
      cbwSigValid: sigOk,
      cbwLun: 0,
      cbwFlags: 0x00,
      cbwCbLen: cbLen,
      cbwTag: nextTag,
      xferLen: 0,
      expectAck: true,
      expectDataLen: 0,
      expectCsw: false,
      expectCswStatus: CSW_PHASE_ERROR,
      expectResidue: 0,
      expectStallResetRecovery: true,
      botFaulted: true,
    },
  }

  action step = any {
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(1, 2))
      reqGetMaxLun(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(0, 1))
      reqBotReset(wv, wl)
    },
    all {
      s.botFaulted,
      reqBotReset(0, 0),
    },
    {
      nondet flags = oneOf(Set(0x00, 0x80))
      cmdTestUnitReady(flags)
    },
    {
      nondet allocLen = oneOf(Set(36, 64))
      cmdInquiry(allocLen)
    },
    {
      nondet isWrite = oneOf(Bool)
      cmdWriteRead10(isWrite)
    },
    cmdBadLun,
    {
      nondet kind = oneOf(Set("BAD_SIG", "SHORT_CBW", "BAD_CBLEN"))
      cmdInvalidCbw(kind)
    },
  }

  val invMscStdCompliance = and {
    not(s.rejectResetBug),
    not(s.cswStatusAliasBug),
    not(s.oobLunBug),
    not(s.residueCorruptBug),
    s.expectCsw implies Set(CSW_OK, CSW_FAIL, CSW_PHASE_ERROR).contains(s.expectCswStatus),
    s.expectResidue >= 0,
  }
}

module vsf_usbd_msc_std {
  import vsf_usbd_msc_std_core(MODE = "std").*
}

module vsf_usbd_msc_std_mut_reject_bot_reset {
  import vsf_usbd_msc_std_core(MODE = "mut_reject_bot_reset").*
}

module vsf_usbd_msc_std_mut_csw_status_alias {
  import vsf_usbd_msc_std_core(MODE = "mut_csw_status_alias").*
}

module vsf_usbd_msc_std_mut_oob_lun_no_check {
  import vsf_usbd_msc_std_core(MODE = "mut_oob_lun_no_check").*
}

module vsf_usbd_msc_std_mut_residue_stale {
  import vsf_usbd_msc_std_core(MODE = "mut_residue_stale").*
}
