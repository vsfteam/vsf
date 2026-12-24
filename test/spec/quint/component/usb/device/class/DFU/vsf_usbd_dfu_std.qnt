// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_dfu_std", "main": "vsf_usbd_dfu_std", "init": "init", "step": "step", "invariants": ["invAll"], "expect": "pass", "source": "USB-IF DFU 1.1 Specification", "smoke": true}, {"id": "vsf_usbd_dfu_std_mut_oversize_dnload", "main": "vsf_usbd_dfu_std_mut_oversize_dnload", "init": "init", "step": "step", "invariants": ["invTransferBounds"], "expect": "violation", "source": "USB-IF DFU 1.1 Specification (\u00a76.1.2 wLength > wTransferSize)", "smoke": true}, {"id": "vsf_usbd_dfu_std_mut_stale_getstatus", "main": "vsf_usbd_dfu_std_mut_stale_getstatus", "init": "init", "step": "step", "invariants": ["invStateAndStatus"], "expect": "violation", "source": "USB-IF DFU 1.1 Specification (\u00a76.1.4 GETSTATUS)"}, {"id": "vsf_usbd_dfu_std_mut_abort_keep_block", "main": "vsf_usbd_dfu_std_mut_abort_keep_block", "init": "init", "step": "step", "invariants": ["invStateAndStatus"], "expect": "violation", "source": "USB-IF DFU 1.1 Specification (\u00a76.1.7 ABORT)"}, {"id": "vsf_usbd_dfu_std_mut_stall_no_error", "main": "vsf_usbd_dfu_std_mut_stall_no_error", "init": "init", "step": "step", "invariants": ["invStateAndStatus"], "expect": "violation", "source": "USB-IF DFU 1.1 Specification (Table A.1 dfuERROR)"}]}
// Official USB-IF Device Firmware Upgrade (DFU) 1.1 Standard Specification Model
// Reference: USB Device Firmware Upgrade Specification, Revision 1.1 (Aug 5, 2004)
//   - Section 3 / Table 3.2: DFU Class-Specific Requests
//   - Section 6.1: DFU Requests (DETACH, DNLOAD, UPLOAD, GETSTATUS, CLRSTATUS, GETSTATE, ABORT)
//   - Appendix A / Table A.1: DFU State Transition Table (dfuIDLE..dfuERROR)
// Modeled directly from the USB-IF DFU 1.1 spec for wire-level ITF trace replay.
module vsf_usbd_dfu_std_core {
  const MODE: str

  // Concrete device profile matching USB/IP DFU test target (DFU run-time mode)
  pure val W_TRANSFER_SIZE = 64
  pure val MAX_BLOCKS = 4
  pure val UPLOAD_IMAGE_SIZE = 96

  // USB-IF DFU 1.1 bState values (Table 6.1 / Appendix A)
  pure val ST_APP_IDLE = 0
  pure val ST_APP_DETACH = 1
  pure val ST_DFU_IDLE = 2
  pure val ST_DFU_DNLOAD_SYNC = 3
  pure val ST_DFU_DNBUSY = 4
  pure val ST_DFU_DNLOAD_IDLE = 5
  pure val ST_DFU_MANIFEST_SYNC = 6
  pure val ST_DFU_MANIFEST = 7
  pure val ST_DFU_MANIFEST_WAIT_RESET = 8
  pure val ST_DFU_UPLOAD_IDLE = 9
  pure val ST_DFU_ERROR = 10

  // USB-IF DFU 1.1 bStatus values (Table 6.1)
  pure val DFU_OK = 0
  pure val ERR_PROG = 6
  pure val ERR_FIRMWARE = 10
  pure val ERR_STALLEDPKT = 15

  // USB-IF DFU 1.1 bRequest codes (Table 3.2)
  pure val REQ_DETACH = 0
  pure val REQ_DNLOAD = 1
  pure val REQ_UPLOAD = 2
  pure val REQ_GETSTATUS = 3
  pure val REQ_CLRSTATUS = 4
  pure val REQ_GETSTATE = 5
  pure val REQ_ABORT = 6

  pure val DFU_STATES = Set(
    ST_DFU_IDLE,
    ST_DFU_DNLOAD_SYNC,
    ST_DFU_DNBUSY,
    ST_DFU_DNLOAD_IDLE,
    ST_DFU_MANIFEST_SYNC,
    ST_DFU_MANIFEST,
    ST_DFU_MANIFEST_WAIT_RESET,
    ST_DFU_UPLOAD_IDLE,
    ST_DFU_ERROR
  )

  pure val STATUS_LEGAL_STATES = Set(
    ST_DFU_IDLE,
    ST_DFU_DNLOAD_SYNC,
    ST_DFU_DNLOAD_IDLE,
    ST_DFU_MANIFEST_SYNC,
    ST_DFU_UPLOAD_IDLE,
    ST_DFU_ERROR
  )

  pure val ABORT_LEGAL_STATES = Set(
    ST_DFU_IDLE,
    ST_DFU_DNLOAD_SYNC,
    ST_DFU_DNLOAD_IDLE,
    ST_DFU_MANIFEST_SYNC,
    ST_DFU_UPLOAD_IDLE
  )

  type DfuStdState = {
    stepSeq: int,
    opKind: str,
    bmRequestType: int,
    bRequest: int,
    wValue: int,
    wIndex: int,
    wLength: int,
    expectAck: bool,
    expectDataLen: int,
    expectRespState: int,
    canDnload: bool,
    canUpload: bool,
    manifestTolerant: bool,
    bState: int,
    bStatus: int,
    blockIdx: int,
    addr: int,
    curSize: int,
    uploadBlockIdx: int,
    uploadAddr: int,
    opPending: str,
    manifestDone: bool,
    stallNoErrorBug: bool,
    oversizeDnloadBug: bool,
    staleGetStatusBug: bool,
    abortKeepBlockBug: bool,
  }

  var s: DfuStdState

  pure def nextSeq(seq: int): int = (seq + 1) % 8

  pure def stallTransition(st: DfuStdState, reqType: int, req: int, wv: int, wi: int, wl: int): DfuStdState =
    if (MODE == "mut_stall_no_error") {
      ...st,
      stepSeq: nextSeq(st.stepSeq),
      opKind: "CTRL",
      bmRequestType: reqType,
      bRequest: req,
      wValue: wv,
      wIndex: wi,
      wLength: wl,
      expectAck: false,
      expectDataLen: 0,
      expectRespState: -1,
      stallNoErrorBug: st.stallNoErrorBug or (st.bState != ST_DFU_ERROR),
    } else {
      ...st,
      stepSeq: nextSeq(st.stepSeq),
      opKind: "CTRL",
      bmRequestType: reqType,
      bRequest: req,
      wValue: wv,
      wIndex: wi,
      wLength: wl,
      expectAck: false,
      expectDataLen: 0,
      expectRespState: -1,
      bState: ST_DFU_ERROR,
      bStatus: ERR_STALLEDPKT,
      curSize: 0,
      opPending: "none",
      uploadBlockIdx: 0,
      uploadAddr: 0,
      manifestDone: false,
    }

  action init = {
    s' = {
      stepSeq: 0,
      opKind: "INIT",
      bmRequestType: 0,
      bRequest: 0,
      wValue: 0,
      wIndex: 0,
      wLength: 0,
      expectAck: true,
      expectDataLen: 0,
      expectRespState: -1,
      canDnload: true,
      canUpload: true,
      manifestTolerant: true,
      bState: ST_DFU_IDLE,
      bStatus: DFU_OK,
      blockIdx: 0,
      addr: 0,
      curSize: 0,
      uploadBlockIdx: 0,
      uploadAddr: 0,
      opPending: "none",
      manifestDone: false,
      stallNoErrorBug: false,
      oversizeDnloadBug: false,
      staleGetStatusBug: false,
      abortKeepBlockBug: false,
    }
  }

  // DFU 1.1 §6.1.2 DFU_DNLOAD (OUT, 0x21, bRequest=0x01)
  action reqDnload(wv: int, wl: int): bool = {
    val lenOk = if (MODE == "mut_oversize_dnload") true else (wl <= W_TRANSFER_SIZE)
    val validData =
      (s.bState == ST_DFU_IDLE or s.bState == ST_DFU_DNLOAD_IDLE)
        and s.canDnload and (wl > 0) and lenOk and (wv == s.blockIdx)
    val validZero =
      (s.bState == ST_DFU_DNLOAD_IDLE) and s.canDnload and (wl == 0) and (wv == s.blockIdx)
    val atCap = validData and (s.blockIdx >= MAX_BLOCKS)
    all {
      not(atCap),
      if (validData) {
        s' = {
          ...s,
          stepSeq: nextSeq(s.stepSeq),
          opKind: "CTRL",
          bmRequestType: 0x21,
          bRequest: REQ_DNLOAD,
          wValue: wv,
          wIndex: 0,
          wLength: wl,
          expectAck: true,
          expectDataLen: 0,
          expectRespState: -1,
          bState: ST_DFU_DNLOAD_SYNC,
          curSize: wl,
          opPending: "dnload",
          oversizeDnloadBug: s.oversizeDnloadBug or (wl > W_TRANSFER_SIZE),
        }
      } else if (validZero) {
        s' = {
          ...s,
          stepSeq: nextSeq(s.stepSeq),
          opKind: "CTRL",
          bmRequestType: 0x21,
          bRequest: REQ_DNLOAD,
          wValue: wv,
          wIndex: 0,
          wLength: 0,
          expectAck: true,
          expectDataLen: 0,
          expectRespState: -1,
          bState: ST_DFU_MANIFEST_SYNC,
          curSize: 0,
          opPending: "manifest",
          manifestDone: false,
        }
      } else {
        s' = stallTransition(s, 0x21, REQ_DNLOAD, wv, 0, wl)
      },
    }
  }

  // DFU 1.1 §6.1.3 DFU_UPLOAD (IN, 0xA1, bRequest=0x02)
  action reqUpload(wv: int, wl: int): bool =
    if ((s.bState == ST_DFU_IDLE or s.bState == ST_DFU_UPLOAD_IDLE)
        and s.canUpload and (wl > 0) and (wl <= W_TRANSFER_SIZE)
        and (wv == s.uploadBlockIdx)) {
      val rem = UPLOAD_IMAGE_SIZE - s.uploadAddr
      val xfer = if (rem < wl) rem else wl
      val more = (rem > wl) and ((s.uploadBlockIdx + 1) < MAX_BLOCKS)
      s' = {
        ...s,
        stepSeq: nextSeq(s.stepSeq),
        opKind: "CTRL",
        bmRequestType: 0xA1,
        bRequest: REQ_UPLOAD,
        wValue: wv,
        wIndex: 0,
        wLength: wl,
        expectAck: true,
        expectDataLen: xfer,
        expectRespState: -1,
        bState: if (more) ST_DFU_UPLOAD_IDLE else ST_DFU_IDLE,
        uploadBlockIdx: if (more) s.uploadBlockIdx + 1 else 0,
        uploadAddr: if (more) s.uploadAddr + xfer else 0,
      }
    } else {
      s' = stallTransition(s, 0xA1, REQ_UPLOAD, wv, 0, wl)
    }

  // DFU 1.1 §6.1.4 DFU_GETSTATUS (IN, 0xA1, bRequest=0x03, wValue=0, wLength=6)
  action reqGetStatus(wv: int, wl: int): bool =
    if (STATUS_LEGAL_STATES.contains(s.bState) and (wv == 0) and (wl == 6)) {
      if (s.bState == ST_DFU_DNLOAD_SYNC) {
        val nextSt = if (s.opPending == "dnload") ST_DFU_DNBUSY else ST_DFU_DNLOAD_IDLE
        val respSt = if (MODE == "mut_stale_getstatus") s.bState else nextSt
        s' = {
          ...s,
          stepSeq: nextSeq(s.stepSeq),
          opKind: "CTRL",
          bmRequestType: 0xA1,
          bRequest: REQ_GETSTATUS,
          wValue: 0,
          wIndex: 0,
          wLength: 6,
          expectAck: true,
          expectDataLen: 6,
          expectRespState: respSt,
          bState: nextSt,
          staleGetStatusBug: s.staleGetStatusBug or (respSt != nextSt),
        }
      } else if (s.bState == ST_DFU_MANIFEST_SYNC) {
        val nextSt =
          if (s.opPending == "manifest") ST_DFU_MANIFEST
          else if (s.manifestTolerant) ST_DFU_IDLE
          else ST_DFU_MANIFEST_WAIT_RESET
        val respSt = if (MODE == "mut_stale_getstatus") s.bState else nextSt
        val resetBlock = nextSt == ST_DFU_IDLE or nextSt == ST_DFU_MANIFEST_WAIT_RESET
        s' = {
          ...s,
          stepSeq: nextSeq(s.stepSeq),
          opKind: "CTRL",
          bmRequestType: 0xA1,
          bRequest: REQ_GETSTATUS,
          wValue: 0,
          wIndex: 0,
          wLength: 6,
          expectAck: true,
          expectDataLen: 6,
          expectRespState: respSt,
          bState: nextSt,
          blockIdx: if (resetBlock) 0 else s.blockIdx,
          addr: if (resetBlock) 0 else s.addr,
          manifestDone: if (resetBlock) false else s.manifestDone,
          staleGetStatusBug: s.staleGetStatusBug or (respSt != nextSt),
        }
      } else {
        s' = {
          ...s,
          stepSeq: nextSeq(s.stepSeq),
          opKind: "CTRL",
          bmRequestType: 0xA1,
          bRequest: REQ_GETSTATUS,
          wValue: 0,
          wIndex: 0,
          wLength: 6,
          expectAck: true,
          expectDataLen: 6,
          expectRespState: s.bState,
        }
      }
    } else {
      s' = stallTransition(s, 0xA1, REQ_GETSTATUS, wv, 0, wl)
    }

  // DFU 1.1 §6.1.5 DFU_CLRSTATUS (OUT, 0x21, bRequest=0x04, wValue=0, wLength=0)
  // Valid ONLY in dfuERROR (Table A.1).
  action reqClrStatus(wv: int, wl: int): bool =
    if (s.bState == ST_DFU_ERROR and (wv == 0) and (wl == 0)) {
      val nextBlk = if (MODE == "mut_abort_keep_block") s.blockIdx else 0
      s' = {
        ...s,
        stepSeq: nextSeq(s.stepSeq),
        opKind: "CTRL",
        bmRequestType: 0x21,
        bRequest: REQ_CLRSTATUS,
        wValue: 0,
        wIndex: 0,
        wLength: 0,
        expectAck: true,
        expectDataLen: 0,
        expectRespState: -1,
        bState: ST_DFU_IDLE,
        bStatus: DFU_OK,
        blockIdx: nextBlk,
        addr: if (MODE == "mut_abort_keep_block") s.addr else 0,
        curSize: 0,
        uploadBlockIdx: 0,
        uploadAddr: 0,
        opPending: "none",
        manifestDone: false,
        abortKeepBlockBug: s.abortKeepBlockBug or (nextBlk != 0),
      }
    } else if (MODE == "mut_clrstatus_any_state" and (wv == 0) and (wl == 0)) {
      s' = {
        ...s,
        stepSeq: nextSeq(s.stepSeq),
        opKind: "CTRL",
        bmRequestType: 0x21,
        bRequest: REQ_CLRSTATUS,
        wValue: 0,
        wIndex: 0,
        wLength: 0,
        expectAck: true,
        expectDataLen: 0,
        expectRespState: -1,
        bState: ST_DFU_IDLE,
        bStatus: DFU_OK,
        blockIdx: 0,
        addr: 0,
        curSize: 0,
        opPending: "none",
        manifestDone: false,
      }
    } else {
      s' = stallTransition(s, 0x21, REQ_CLRSTATUS, wv, 0, wl)
    }

  // DFU 1.1 §6.1.6 DFU_GETSTATE (IN, 0xA1, bRequest=0x05, wValue=0, wLength=1)
  action reqGetState(wv: int, wl: int): bool =
    if (STATUS_LEGAL_STATES.contains(s.bState) and (wv == 0) and (wl == 1)) {
      s' = {
        ...s,
        stepSeq: nextSeq(s.stepSeq),
        opKind: "CTRL",
        bmRequestType: 0xA1,
        bRequest: REQ_GETSTATE,
        wValue: 0,
        wIndex: 0,
        wLength: 1,
        expectAck: true,
        expectDataLen: 1,
        expectRespState: s.bState,
      }
    } else {
      s' = stallTransition(s, 0xA1, REQ_GETSTATE, wv, 0, wl)
    }

  // DFU 1.1 §6.1.7 DFU_ABORT (OUT, 0x21, bRequest=0x06, wValue=0, wLength=0)
  action reqAbort(wv: int, wl: int): bool =
    if (ABORT_LEGAL_STATES.contains(s.bState) and (wv == 0) and (wl == 0)) {
      val nextBlk = if (MODE == "mut_abort_keep_block") s.blockIdx else 0
      s' = {
        ...s,
        stepSeq: nextSeq(s.stepSeq),
        opKind: "CTRL",
        bmRequestType: 0x21,
        bRequest: REQ_ABORT,
        wValue: 0,
        wIndex: 0,
        wLength: 0,
        expectAck: true,
        expectDataLen: 0,
        expectRespState: -1,
        bState: ST_DFU_IDLE,
        bStatus: DFU_OK,
        blockIdx: nextBlk,
        addr: if (MODE == "mut_abort_keep_block") s.addr else 0,
        curSize: 0,
        uploadBlockIdx: 0,
        uploadAddr: 0,
        opPending: "none",
        manifestDone: false,
        abortKeepBlockBug: s.abortKeepBlockBug or (nextBlk != 0),
      }
    } else {
      s' = stallTransition(s, 0x21, REQ_ABORT, wv, 0, wl)
    }

  // DFU 1.1 §6.1.1 DFU_DETACH (OUT, 0x21, bRequest=0x00) - illegal in DFU mode
  action reqDetach = {
    s' = stallTransition(s, 0x21, REQ_DETACH, 0, 0, 0)
  }

  // Backend flash write / manifest completion event
  action completeOp(ok: bool): bool = all {
    s.opPending != "none",
    if (s.opPending == "dnload") {
      all {
        s.bState == ST_DFU_DNLOAD_SYNC or s.bState == ST_DFU_DNBUSY,
        if (ok) {
          s' = {
            ...s,
            stepSeq: nextSeq(s.stepSeq),
            opKind: "COMPLETE_OP",
            bmRequestType: 0,
            bRequest: 0,
            wValue: 1,
            wIndex: 0,
            wLength: 0,
            expectAck: true,
            expectDataLen: 0,
            expectRespState: -1,
            bState: ST_DFU_DNLOAD_SYNC,
            bStatus: DFU_OK,
            addr: s.addr + s.curSize,
            blockIdx: s.blockIdx + 1,
            curSize: 0,
            opPending: "none",
          }
        } else {
          s' = {
            ...s,
            stepSeq: nextSeq(s.stepSeq),
            opKind: "COMPLETE_OP",
            bmRequestType: 0,
            bRequest: 0,
            wValue: 0,
            wIndex: 0,
            wLength: 0,
            expectAck: true,
            expectDataLen: 0,
            expectRespState: -1,
            bState: ST_DFU_ERROR,
            bStatus: ERR_PROG,
            curSize: 0,
            opPending: "none",
          }
        },
      }
    } else {
      all {
        s.opPending == "manifest",
        s.bState == ST_DFU_MANIFEST_SYNC or s.bState == ST_DFU_MANIFEST,
        if (ok) {
          if (s.bState == ST_DFU_MANIFEST) {
            if (s.manifestTolerant) {
              s' = {
                ...s,
                stepSeq: nextSeq(s.stepSeq),
                opKind: "COMPLETE_OP",
                bmRequestType: 0,
                bRequest: 0,
                wValue: 1,
                wIndex: 0,
                wLength: 0,
                expectAck: true,
                expectDataLen: 0,
                expectRespState: -1,
                bState: ST_DFU_MANIFEST_SYNC,
                bStatus: DFU_OK,
                opPending: "none",
                manifestDone: true,
              }
            } else {
              s' = {
                ...s,
                stepSeq: nextSeq(s.stepSeq),
                opKind: "COMPLETE_OP",
                bmRequestType: 0,
                bRequest: 0,
                wValue: 1,
                wIndex: 0,
                wLength: 0,
                expectAck: true,
                expectDataLen: 0,
                expectRespState: -1,
                bState: ST_DFU_MANIFEST_WAIT_RESET,
                bStatus: DFU_OK,
                blockIdx: 0,
                addr: 0,
                opPending: "none",
                manifestDone: false,
              }
            }
          } else {
            s' = {
              ...s,
              stepSeq: nextSeq(s.stepSeq),
              opKind: "COMPLETE_OP",
              bmRequestType: 0,
              bRequest: 0,
              wValue: 1,
              wIndex: 0,
              wLength: 0,
              expectAck: true,
              expectDataLen: 0,
              expectRespState: -1,
              bStatus: DFU_OK,
              opPending: "none",
              manifestDone: true,
            }
          }
        } else {
          s' = {
            ...s,
            stepSeq: nextSeq(s.stepSeq),
            opKind: "COMPLETE_OP",
            bmRequestType: 0,
            bRequest: 0,
            wValue: 0,
            wIndex: 0,
            wLength: 0,
            expectAck: true,
            expectDataLen: 0,
            expectRespState: -1,
            bState: ST_DFU_ERROR,
            bStatus: ERR_FIRMWARE,
            opPending: "none",
            manifestDone: false,
          }
        },
      }
    },
  }

  action step = any {
    {
      nondet wv = oneOf(Set(0, s.blockIdx))
      nondet wl = oneOf(Set(0, 32, 64, 65))
      reqDnload(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, s.uploadBlockIdx))
      nondet wl = oneOf(Set(0, 32, 64, 65))
      reqUpload(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(6, 4))
      reqGetStatus(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(0, 1))
      reqClrStatus(wv, wl)
    },
    all {
      s.bState == ST_DFU_ERROR,
      reqClrStatus(0, 0),
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(1, 2))
      reqGetState(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(0, 1))
      reqAbort(wv, wl)
    },
    reqDetach,
    {
      nondet ok = oneOf(Bool)
      completeOp(ok)
    },
  }

  // Inductive domain + USB-IF DFU 1.1 compliance invariants
  val invTransferBounds = and {
    s.curSize >= 0 and s.curSize <= W_TRANSFER_SIZE,
    not(s.oversizeDnloadBug),
  }

  val invStateAndStatus = and {
    DFU_STATES.contains(s.bState),
    (s.bState == ST_DFU_ERROR) == (s.bStatus != DFU_OK),
    not(s.stallNoErrorBug),
    not(s.staleGetStatusBug),
    not(s.abortKeepBlockBug),
    (s.bState == ST_DFU_IDLE) implies (s.blockIdx == 0 and s.addr == 0 and s.curSize == 0 and s.opPending == "none"),
    (s.bState == ST_DFU_DNLOAD_SYNC) implies (s.opPending == "dnload" or (s.opPending == "none" and s.blockIdx > 0)),
    (s.bState == ST_DFU_DNBUSY) implies (s.opPending == "dnload"),
    (s.bState == ST_DFU_DNLOAD_IDLE) implies (s.opPending == "none" and s.blockIdx > 0),
    (s.bState == ST_DFU_MANIFEST_SYNC) implies (s.opPending == "manifest" or s.manifestDone),
    (s.bState == ST_DFU_MANIFEST) implies (s.opPending == "manifest"),
    (s.expectRespState != -1) implies (s.expectRespState == s.bState and s.expectAck),
  }

  val invAll = and {
    invTransferBounds,
    invStateAndStatus,
  }
}

module vsf_usbd_dfu_std {
  import vsf_usbd_dfu_std_core(MODE = "std").*
}

module vsf_usbd_dfu_std_mut_oversize_dnload {
  import vsf_usbd_dfu_std_core(MODE = "mut_oversize_dnload").*
}

module vsf_usbd_dfu_std_mut_stale_getstatus {
  import vsf_usbd_dfu_std_core(MODE = "mut_stale_getstatus").*
}

module vsf_usbd_dfu_std_mut_abort_keep_block {
  import vsf_usbd_dfu_std_core(MODE = "mut_abort_keep_block").*
}

module vsf_usbd_dfu_std_mut_stall_no_error {
  import vsf_usbd_dfu_std_core(MODE = "mut_stall_no_error").*
}
