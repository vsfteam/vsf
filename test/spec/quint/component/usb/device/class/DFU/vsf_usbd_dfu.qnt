// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_dfu_base", "main": "vsf_usbd_dfu", "expect": "pass", "invariants": ["invAll"], "temporal": "propLiveness", "source": "test/spec/quint/README.md §USBD DFU 1.1 状态机检查"}, {"id": "vsf_usbd_dfu_inductive", "main": "vsf_usbd_dfu", "expect": "pass", "init": "initDomain", "invariants": ["invAll"], "source": "test/spec/quint/README.md §USBD DFU 1.1 归纳证明"}, {"id": "vsf_usbd_dfu_m_stale_getstatus", "main": "vsf_usbd_dfu_m_stale_getstatus", "expect": "violation", "invariants": ["invGetStatusRespMatchesState"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_abort_keep_block", "main": "vsf_usbd_dfu_m_abort_keep_block", "expect": "violation", "invariants": ["invIdleCountersZero"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_dnload_no_len_check", "main": "vsf_usbd_dfu_m_dnload_no_len_check", "expect": "violation", "invariants": ["invTransferBounds"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_manifest_to_dnload_idle", "main": "vsf_usbd_dfu_m_manifest_to_dnload_idle", "expect": "violation", "invariants": ["invStateConsistency"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_stall_no_error", "main": "vsf_usbd_dfu_m_stall_no_error", "expect": "violation", "invariants": ["invErrorStatusConsistency"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_ignore_ctrl_wvalue_wlength", "main": "vsf_usbd_dfu_m_ignore_ctrl_wvalue_wlength", "expect": "violation", "invariants": ["invReqValidation"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_upload_ignore_can_upload", "main": "vsf_usbd_dfu_m_upload_ignore_can_upload", "expect": "violation", "invariants": ["invReqValidation"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_upload_no_len_check", "main": "vsf_usbd_dfu_m_upload_no_len_check", "expect": "violation", "invariants": ["invReqValidation"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_upload_short_stays_upload_idle", "main": "vsf_usbd_dfu_m_upload_short_stays_upload_idle", "expect": "violation", "invariants": ["invReqValidation"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_reject_stuck_wait_safety", "main": "vsf_usbd_dfu_m_reject_stuck_wait", "expect": "violation", "invariants": ["invBackendStartContract"], "source": "VSF spec vsf_usbd_DFU"}, {"id": "vsf_usbd_dfu_m_reject_stuck_wait_liveness", "main": "vsf_usbd_dfu_m_reject_stuck_wait", "expect": "violation", "temporal": "propLiveness", "source": "VSF spec vsf_usbd_DFU"}, {"id": "vsf_usbd_dfu_m_complete_by_type_only", "main": "vsf_usbd_dfu_m_complete_by_type_only", "expect": "violation", "invariants": ["invOpGenAccounting"], "source": "VSF spec vsf_usbd_DFU"}, {"id": "vsf_usbd_dfu_w_dnload_busy", "main": "vsf_usbd_dfu", "expect": "violation", "invariants": ["not(witnessDnloadBusy)"], "source": "VSF spec vsf_usbd_dfu"}, {"id": "vsf_usbd_dfu_w_manifest_tolerant", "main": "vsf_usbd_dfu", "expect": "violation", "invariants": ["not(witnessManifestTolerantIdle)"], "source": "VSF spec vsf_usbd_dfu"}, {"id": "vsf_usbd_dfu_w_backend_reject", "main": "vsf_usbd_dfu", "expect": "violation", "invariants": ["not(witnessBackendReject)"], "source": "VSF spec vsf_usbd_dfu"}, {"id": "vsf_usbd_dfu_w_two_ops_stale_drain", "main": "vsf_usbd_dfu", "expect": "violation", "invariants": ["not(witnessTwoOpsStaleDrain)"], "source": "VSF spec vsf_usbd_dfu"}, {"id": "vsf_usbd_dfu_m_zero_dnload_in_dfuidle", "main": "vsf_usbd_dfu_m_zero_dnload_in_dfuidle", "expect": "violation", "invariants": ["invStateConsistency"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_dnload_in_error", "main": "vsf_usbd_dfu_m_dnload_in_error", "expect": "violation", "invariants": ["invErrorStatusConsistency"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_clrstatus_any_state", "main": "vsf_usbd_dfu_m_clrstatus_any_state", "expect": "violation", "invariants": ["invRequestLegality"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_abort_in_dfuerror", "main": "vsf_usbd_dfu_m_abort_in_dfuerror", "expect": "violation", "invariants": ["invRequestLegality"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_status_in_busy", "main": "vsf_usbd_dfu_m_status_in_busy", "expect": "violation", "invariants": ["invRequestLegality"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}, {"id": "vsf_usbd_dfu_m_getstate_rejects_busy", "main": "vsf_usbd_dfu_m_getstate_rejects_busy", "expect": "violation", "invariants": ["invRequestLegality"], "source": "test/spec/quint/README.md §USBD DFU 变异反例"}]}
module vsf_usbd_dfu_core {
  const MODE: str

  pure val TRANSFER_SIZE = 2
  pure val MAX_BLOCKS = 2
  pure val UPLOAD_IMAGE_SIZE = 3
  pure val MAX_GEN = 2

  pure val APP_STATES = Set("appIDLE", "appDETACH")
  pure val DFU_STATES = Set(
    "dfuIDLE",
    "dfuDNLOAD_SYNC",
    "dfuDNBUSY",
    "dfuDNLOAD_IDLE",
    "dfuMANIFEST_SYNC",
    "dfuMANIFEST",
    "dfuMANIFEST_WAIT_RESET",
    "dfuUPLOAD_IDLE",
    "dfuERROR"
  )
  pure val ALL_STATES = APP_STATES.union(DFU_STATES)
  pure val ALL_STATUS = Set("DFU_OK", "errPROG", "errFIRMWARE", "errSTALLEDPKT")
  pure val ALL_OPS = Set("none", "dnload", "manifest")
  pure val GEN_STATUSES = Set("unused", "pending", "completed", "failed", "rejected", "cancelled")
  pure val START_OUTCOMES = Set("none", "async_accept", "sync_ok", "reject")
  pure val BACKEND_OUTCOMES = Set("async_accept", "sync_ok", "reject")
  pure val STATUS_LEGAL_STATES = Set(
    "appIDLE",
    "appDETACH",
    "dfuIDLE",
    "dfuDNLOAD_SYNC",
    "dfuDNLOAD_IDLE",
    "dfuMANIFEST_SYNC",
    "dfuUPLOAD_IDLE",
    "dfuERROR"
  )
  pure val ABORT_LEGAL_STATES = Set(
    "dfuIDLE",
    "dfuDNLOAD_SYNC",
    "dfuDNLOAD_IDLE",
    "dfuMANIFEST_SYNC",
    "dfuUPLOAD_IDLE"
  )

  type DfuState = {
    manifestTolerant: bool,
    canDnload: bool,
    canUpload: bool,
    bState: str,
    bStatus: str,
    blockIdx: int,
    addr: int,
    curSize: int,
    uploadBlockIdx: int,
    uploadAddr: int,
    opPending: str,
    manifestDone: bool,
    zeroLenSent: bool,
    downloadNotified: bool,
    lastRespState: str,
    lastStalled: bool,
    lastReqViolation: bool,
    lastReqValidationBug: bool,
    manifestedCount: int,
    nextGen: int,
    activeOpGen: int,
    inFlightGens: Set[int],
    gen1Status: str,
    gen2Status: str,
    gen1Kind: str,
    gen2Kind: str,
    lastStartOutcome: str,
  }

  var s: DfuState

  pure def isDfuState(st: str): bool = DFU_STATES.contains(st)

  pure def genStatusOf(st: DfuState, g: int): str =
    if (g == 1) st.gen1Status else if (g == 2) st.gen2Status else "unused"

  pure def genKindOf(st: DfuState, g: int): str =
    if (g == 1) st.gen1Kind else if (g == 2) st.gen2Kind else "none"

  pure def setGen(st: DfuState, g: int, status: str, kind: str): DfuState =
    if (g == 1) { ...st, gen1Status: status, gen1Kind: kind }
    else if (g == 2) { ...st, gen2Status: status, gen2Kind: kind }
    else st

  pure def setGenStatus(st: DfuState, g: int, status: str): DfuState =
    if (g == 1) { ...st, gen1Status: status }
    else if (g == 2) { ...st, gen2Status: status }
    else st

  pure def cancelActive(st: DfuState): DfuState =
    if (st.activeOpGen > 0) {
      ...setGenStatus(st, st.activeOpGen, "cancelled"),
      activeOpGen: 0,
      opPending: "none",
    } else {
      ...st,
      activeOpGen: 0,
      opPending: "none",
    }

  pure def clearTransfer(st: DfuState): DfuState = {
    ...cancelActive(st),
    blockIdx: 0,
    addr: 0,
    curSize: 0,
    uploadBlockIdx: 0,
    uploadAddr: 0,
    manifestDone: false,
    zeroLenSent: false,
    downloadNotified: false,
  }

  pure def stallReq(st: DfuState): DfuState =
    if (isDfuState(st.bState) and MODE != "mut_stall_no_error") {
      ...cancelActive(st),
      bState: "dfuERROR",
      bStatus: "errSTALLEDPKT",
      curSize: 0,
      uploadBlockIdx: 0,
      uploadAddr: 0,
      manifestDone: false,
      lastRespState: "none",
      lastStalled: true,
      lastReqViolation: false,
      lastReqValidationBug: false,
      lastStartOutcome: "none",
    } else {
      ...st,
      lastRespState: "none",
      lastStalled: true,
      lastReqViolation: false,
      lastReqValidationBug: false,
      lastStartOutcome: "none",
    }

  action init = {
    nondet mt = oneOf(Bool)
    nondet cd = oneOf(Bool)
    nondet cu = oneOf(Bool)
    nondet startState = oneOf(Set("appIDLE", "dfuIDLE"))
    s' = {
      manifestTolerant: mt,
      canDnload: cd,
      canUpload: cu,
      bState: startState,
      bStatus: "DFU_OK",
      blockIdx: 0,
      addr: 0,
      curSize: 0,
      uploadBlockIdx: 0,
      uploadAddr: 0,
      opPending: "none",
      manifestDone: false,
      zeroLenSent: false,
      downloadNotified: false,
      lastRespState: "none",
      lastStalled: false,
      lastReqViolation: false,
      lastReqValidationBug: false,
      manifestedCount: 0,
      nextGen: 1,
      activeOpGen: 0,
      inFlightGens: Set(),
      gen1Status: "unused",
      gen2Status: "unused",
      gen1Kind: "none",
      gen2Kind: "none",
      lastStartOutcome: "none",
    }
  }

  action reqDetach =
    if (s.bState == "appIDLE") {
      s' = { ...s, bState: "appDETACH", lastRespState: "none", lastStalled: false, lastStartOutcome: "none" }
    } else {
      s' = stallReq(s)
    }

  action detachTimeout = all {
    s.bState == "appDETACH",
    s' = { ...s, bState: "appIDLE", lastRespState: "none", lastStalled: false, lastStartOutcome: "none" },
  }

  action usbReset =
    if (s.bState == "appDETACH") {
      s' = {
        ...clearTransfer(s),
        bState: "dfuIDLE",
        bStatus: "DFU_OK",
        lastRespState: "none",
        lastStalled: false,
        lastStartOutcome: "none",
      }
    } else if (s.bState == "dfuMANIFEST_WAIT_RESET") {
      s' = {
        ...clearTransfer(s),
        bState: "appIDLE",
        bStatus: "DFU_OK",
        lastRespState: "none",
        lastStalled: false,
        lastStartOutcome: "none",
        manifestedCount: 1,
      }
    } else {
      s' = {
        ...clearTransfer(s),
        bState: "appIDLE",
        bStatus: "DFU_OK",
        lastRespState: "none",
        lastStalled: false,
        lastStartOutcome: "none",
      }
    }

  action reqDnload(wValue: int, wLength: int, outcome: str): bool = {
    val lenOk = if (MODE == "mut_dnload_no_len_check") true else wLength <= TRANSFER_SIZE
    val dataStateOk =
      if (MODE == "mut_dnload_in_error")
        (s.bState == "dfuIDLE" or s.bState == "dfuDNLOAD_IDLE" or s.bState == "dfuERROR")
      else
        (s.bState == "dfuIDLE" or s.bState == "dfuDNLOAD_IDLE")
    val isDataReq =
      dataStateOk and s.canDnload and wLength > 0 and lenOk and wValue == s.blockIdx
    val zeroStateOk =
      if (MODE == "mut_zero_dnload_in_dfuidle")
        (s.bState == "dfuIDLE" or s.bState == "dfuDNLOAD_IDLE")
      else
        (s.bState == "dfuDNLOAD_IDLE")
    val isManifestReq =
      zeroStateOk and s.canDnload and wLength == 0 and wValue == s.blockIdx
    val atBlockCap = isDataReq and s.blockIdx == MAX_BLOCKS
    val atGenCap = (isDataReq or isManifestReq) and s.nextGen > MAX_GEN
    all {
      not(atBlockCap),
      not(atGenCap),
      if (isDataReq) {
        val g = s.nextGen
        if (outcome == "async_accept") {
          s' = {
            ...setGen(s, g, "pending", "dnload"),
            nextGen: g + 1,
            activeOpGen: g,
            inFlightGens: s.inFlightGens.union(Set(g)),
            bState: "dfuDNLOAD_SYNC",
            curSize: wLength,
            opPending: "dnload",
            downloadNotified: true,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "async_accept",
          }
        } else if (outcome == "sync_ok") {
          s' = {
            ...setGen(s, g, "completed", "none"),
            nextGen: g + 1,
            activeOpGen: 0,
            bState: "dfuDNLOAD_SYNC",
            bStatus: "DFU_OK",
            addr: s.addr + wLength,
            blockIdx: s.blockIdx + 1,
            curSize: 0,
            opPending: "none",
            downloadNotified: true,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "sync_ok",
          }
        } else if (MODE == "mut_reject_stuck_wait") {
          s' = {
            ...setGen(s, g, "rejected", "none"),
            nextGen: g + 1,
            activeOpGen: g,
            bState: "dfuDNLOAD_SYNC",
            curSize: wLength,
            opPending: "dnload",
            downloadNotified: true,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "reject",
          }
        } else {
          s' = {
            ...setGen(s, g, "rejected", "none"),
            nextGen: g + 1,
            activeOpGen: 0,
            bState: "dfuERROR",
            bStatus: "errPROG",
            curSize: 0,
            opPending: "none",
            manifestDone: false,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "reject",
          }
        }
      } else if (isManifestReq) {
        val g = s.nextGen
        if (outcome == "async_accept") {
          s' = {
            ...setGen(s, g, "pending", "manifest"),
            nextGen: g + 1,
            activeOpGen: g,
            inFlightGens: s.inFlightGens.union(Set(g)),
            bState: "dfuMANIFEST_SYNC",
            curSize: 0,
            opPending: "manifest",
            manifestDone: false,
            zeroLenSent: true,
            downloadNotified: true,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "async_accept",
          }
        } else if (outcome == "sync_ok") {
          s' = {
            ...setGen(s, g, "completed", "none"),
            nextGen: g + 1,
            activeOpGen: 0,
            bState: "dfuMANIFEST_SYNC",
            bStatus: "DFU_OK",
            curSize: 0,
            opPending: "none",
            manifestDone: true,
            zeroLenSent: true,
            downloadNotified: true,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "sync_ok",
          }
        } else if (MODE == "mut_reject_stuck_wait") {
          s' = {
            ...setGen(s, g, "rejected", "none"),
            nextGen: g + 1,
            activeOpGen: g,
            bState: "dfuMANIFEST_SYNC",
            curSize: 0,
            opPending: "manifest",
            manifestDone: false,
            zeroLenSent: true,
            downloadNotified: true,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "reject",
          }
        } else {
          s' = {
            ...setGen(s, g, "rejected", "none"),
            nextGen: g + 1,
            activeOpGen: 0,
            bState: "dfuERROR",
            bStatus: "errFIRMWARE",
            curSize: 0,
            opPending: "none",
            manifestDone: false,
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "reject",
          }
        }
      } else {
        s' = stallReq(s)
      },
    }
  }

  action reqUpload(wValue: int, wLength: int): bool = {
    val canUp = if (MODE == "mut_upload_ignore_can_upload") true else s.canUpload
    val lenOk = if (MODE == "mut_upload_no_len_check") true else (wLength <= TRANSFER_SIZE)
    if ((s.bState == "dfuIDLE" or s.bState == "dfuUPLOAD_IDLE")
        and canUp and wLength > 0 and lenOk
        and wValue == s.uploadBlockIdx) {
      val badUp = not(s.canUpload) or (wLength > TRANSFER_SIZE)
      val rem = UPLOAD_IMAGE_SIZE - s.uploadAddr
      if (rem > wLength and s.uploadBlockIdx + 1 < MAX_BLOCKS) {
        s' = {
          ...s,
          bState: "dfuUPLOAD_IDLE",
          uploadBlockIdx: s.uploadBlockIdx + 1,
          uploadAddr: s.uploadAddr + wLength,
          lastRespState: "none",
          lastStalled: false,
          lastReqValidationBug: badUp,
          lastStartOutcome: "none",
        }
      } else if (MODE == "mut_upload_short_stays_upload_idle") {
        s' = {
          ...s,
          bState: "dfuUPLOAD_IDLE",
          uploadBlockIdx: s.uploadBlockIdx + 1,
          uploadAddr: s.uploadAddr,
          lastRespState: "none",
          lastStalled: false,
          lastReqValidationBug: true,
          lastStartOutcome: "none",
        }
      } else {
        s' = {
          ...s,
          bState: "dfuIDLE",
          uploadBlockIdx: 0,
          uploadAddr: 0,
          lastRespState: "none",
          lastStalled: false,
          lastReqValidationBug: badUp,
          lastStartOutcome: "none",
        }
      }
    } else {
      s' = stallReq(s)
    }
  }

  action reqGetStatus(wValue: int, wLength: int): bool = {
    val wlWvOk = if (MODE == "mut_ignore_ctrl_wvalue_wlength") true else (wValue == 0 and wLength == 6)
    val stateOk = STATUS_LEGAL_STATES.contains(s.bState)
        or (MODE == "mut_status_in_busy" and (s.bState == "dfuDNBUSY" or s.bState == "dfuMANIFEST"))
    if (stateOk and wlWvOk) {
      val badState = not(STATUS_LEGAL_STATES.contains(s.bState))
      val badWvWl = (wValue != 0) or (wLength != 6)
      if (s.bState == "dfuDNLOAD_SYNC") {
        val nextSt = if (s.opPending == "dnload") "dfuDNBUSY" else "dfuDNLOAD_IDLE"
        val respSt = if (MODE == "mut_stale_getstatus_state") s.bState else nextSt
        s' = { ...s, bState: nextSt, lastRespState: respSt, lastStalled: false, lastReqViolation: badState, lastReqValidationBug: badWvWl, lastStartOutcome: "none" }
      } else if (s.bState == "dfuMANIFEST_SYNC") {
        if (s.opPending == "manifest") {
          val nextSt = "dfuMANIFEST"
          val respSt = if (MODE == "mut_stale_getstatus_state") s.bState else nextSt
          s' = { ...s, bState: nextSt, lastRespState: respSt, lastStalled: false, lastReqViolation: badState, lastReqValidationBug: badWvWl, lastStartOutcome: "none" }
        } else if (s.manifestTolerant) {
          val nextSt = "dfuIDLE"
          val respSt = if (MODE == "mut_stale_getstatus_state") s.bState else nextSt
          s' = {
            ...clearTransfer(s),
            bState: nextSt,
            lastRespState: respSt,
            lastStalled: false,
            lastReqViolation: badState,
            lastReqValidationBug: badWvWl,
            lastStartOutcome: "none",
            manifestedCount: 1,
          }
        } else {
          val nextSt = "dfuMANIFEST_WAIT_RESET"
          val respSt = if (MODE == "mut_stale_getstatus_state") s.bState else nextSt
          s' = {
            ...clearTransfer(s),
            bState: nextSt,
            lastRespState: respSt,
            lastStalled: false,
            lastReqViolation: badState,
            lastReqValidationBug: badWvWl,
            lastStartOutcome: "none",
          }
        }
      } else {
        s' = { ...s, lastRespState: s.bState, lastStalled: false, lastReqViolation: badState, lastReqValidationBug: badWvWl, lastStartOutcome: "none" }
      }
    } else {
      s' = stallReq(s)
    }
  }

  action reqGetState(wValue: int, wLength: int): bool = {
    val wlWvOk = if (MODE == "mut_ignore_ctrl_wvalue_wlength") true else (wValue == 0 and wLength == 1)
    val stateOk =
      if (MODE == "mut_getstate_rejects_busy") STATUS_LEGAL_STATES.contains(s.bState)
      else ALL_STATES.contains(s.bState)
    if (stateOk and wlWvOk) {
      val badWvWl = (wValue != 0) or (wLength != 1)
      s' = { ...s, lastRespState: s.bState, lastStalled: false, lastReqViolation: false, lastReqValidationBug: badWvWl, lastStartOutcome: "none" }
    } else if (MODE == "mut_getstate_rejects_busy" and wlWvOk and ALL_STATES.contains(s.bState)) {
      s' = { ...stallReq(s), lastReqViolation: true }
    } else {
      s' = stallReq(s)
    }
  }

  action reqClrStatus(wValue: int, wLength: int): bool = {
    val wlWvOk = if (MODE == "mut_ignore_ctrl_wvalue_wlength") true else (wValue == 0 and wLength == 0)
    val stateOk = s.bState == "dfuERROR" or MODE == "mut_clrstatus_any_state"
    if (stateOk and wlWvOk) {
      val badState = s.bState != "dfuERROR"
      val badWvWl = (wValue != 0) or (wLength != 0)
      val base = if (MODE == "mut_abort_keep_block") {
        ...cancelActive(s),
        uploadBlockIdx: 0,
        uploadAddr: 0,
        manifestDone: false,
        zeroLenSent: false,
        downloadNotified: false,
      } else clearTransfer(s)
      s' = {
        ...base,
        bState: "dfuIDLE",
        bStatus: "DFU_OK",
        lastRespState: "none",
        lastStalled: false,
        lastReqViolation: badState,
        lastReqValidationBug: badWvWl,
        lastStartOutcome: "none",
      }
    } else {
      s' = stallReq(s)
    }
  }

  action reqAbort(wValue: int, wLength: int): bool = {
    val wlWvOk = if (MODE == "mut_ignore_ctrl_wvalue_wlength") true else (wValue == 0 and wLength == 0)
    val stateOk = ABORT_LEGAL_STATES.contains(s.bState)
        or (MODE == "mut_abort_in_dfuerror" and s.bState == "dfuERROR")
    if (stateOk and wlWvOk) {
      val badState = not(ABORT_LEGAL_STATES.contains(s.bState))
      val badWvWl = (wValue != 0) or (wLength != 0)
      val base = if (MODE == "mut_abort_keep_block") {
        ...cancelActive(s),
        curSize: 0,
        uploadBlockIdx: 0,
        uploadAddr: 0,
        manifestDone: false,
        zeroLenSent: false,
        downloadNotified: false,
      } else clearTransfer(s)
      s' = {
        ...base,
        bState: "dfuIDLE",
        bStatus: "DFU_OK",
        lastRespState: "none",
        lastStalled: false,
        lastReqViolation: badState,
        lastReqValidationBug: badWvWl,
        lastStartOutcome: "none",
      }
    } else {
      s' = stallReq(s)
    }
  }

  action completeOp(g: int, ok: bool): bool = {
    val kind = genKindOf(s, g)
    val nextInFlight = s.inFlightGens.exclude(Set(g))
    all {
      s.inFlightGens.contains(g),
      if (g == s.activeOpGen) {
        if (kind == "dnload") {
          all {
            s.opPending == "dnload",
            s.bState == "dfuDNLOAD_SYNC" or s.bState == "dfuDNBUSY",
            if (ok) {
              s' = {
                ...setGen(s, g, "completed", "none"),
                activeOpGen: 0,
                inFlightGens: nextInFlight,
                bState: "dfuDNLOAD_SYNC",
                bStatus: "DFU_OK",
                addr: s.addr + s.curSize,
                blockIdx: s.blockIdx + 1,
                curSize: 0,
                opPending: "none",
                lastRespState: "none",
                lastStalled: false,
                lastStartOutcome: "none",
              }
            } else {
              s' = {
                ...setGen(s, g, "failed", "none"),
                activeOpGen: 0,
                inFlightGens: nextInFlight,
                bState: "dfuERROR",
                bStatus: "errPROG",
                curSize: 0,
                opPending: "none",
                lastRespState: "none",
                lastStalled: false,
                lastStartOutcome: "none",
              }
            },
          }
        } else {
          all {
            kind == "manifest",
            s.opPending == "manifest",
            s.bState == "dfuMANIFEST_SYNC" or s.bState == "dfuMANIFEST",
            if (ok) {
              if (MODE == "mut_manifest_to_dnload_idle") {
                s' = {
                  ...setGen(s, g, "completed", "none"),
                  activeOpGen: 0,
                  inFlightGens: nextInFlight,
                  bState: "dfuDNLOAD_IDLE",
                  bStatus: "DFU_OK",
                  opPending: "none",
                  manifestDone: false,
                  lastRespState: "none",
                  lastStalled: false,
                  lastStartOutcome: "none",
                }
              } else if (s.bState == "dfuMANIFEST") {
                if (s.manifestTolerant) {
                  s' = {
                    ...setGen(s, g, "completed", "none"),
                    activeOpGen: 0,
                    inFlightGens: nextInFlight,
                    bState: "dfuMANIFEST_SYNC",
                    bStatus: "DFU_OK",
                    opPending: "none",
                    manifestDone: true,
                    lastRespState: "none",
                    lastStalled: false,
                    lastStartOutcome: "none",
                  }
                } else {
                  s' = {
                    ...clearTransfer(setGen(s, g, "completed", "none")),
                    inFlightGens: nextInFlight,
                    bState: "dfuMANIFEST_WAIT_RESET",
                    bStatus: "DFU_OK",
                    lastRespState: "none",
                    lastStalled: false,
                    lastStartOutcome: "none",
                  }
                }
              } else {
                s' = {
                  ...setGen(s, g, "completed", "none"),
                  activeOpGen: 0,
                  inFlightGens: nextInFlight,
                  bStatus: "DFU_OK",
                  opPending: "none",
                  manifestDone: true,
                  lastRespState: "none",
                  lastStalled: false,
                  lastStartOutcome: "none",
                }
              }
            } else {
              s' = {
                ...setGen(s, g, "failed", "none"),
                activeOpGen: 0,
                inFlightGens: nextInFlight,
                bState: "dfuERROR",
                bStatus: "errFIRMWARE",
                opPending: "none",
                manifestDone: false,
                lastRespState: "none",
                lastStalled: false,
                lastStartOutcome: "none",
              }
            },
          }
        }
      } else if (MODE == "mut_complete_by_type_only" and s.opPending == kind and kind == "dnload"
          and (s.bState == "dfuDNLOAD_SYNC" or s.bState == "dfuDNBUSY")) {
        if (ok) {
          s' = {
            ...setGen(s, g, genStatusOf(s, g), "none"),
            activeOpGen: 0,
            inFlightGens: nextInFlight,
            bState: "dfuDNLOAD_SYNC",
            bStatus: "DFU_OK",
            addr: s.addr + s.curSize,
            blockIdx: s.blockIdx + 1,
            curSize: 0,
            opPending: "none",
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "none",
          }
        } else {
          s' = {
            ...setGen(s, g, genStatusOf(s, g), "none"),
            activeOpGen: 0,
            inFlightGens: nextInFlight,
            bState: "dfuERROR",
            bStatus: "errPROG",
            curSize: 0,
            opPending: "none",
            lastRespState: "none",
            lastStalled: false,
            lastStartOutcome: "none",
          }
        }
      } else {
        s' = {
          ...setGen(s, g, genStatusOf(s, g), "none"),
          inFlightGens: nextInFlight,
          lastRespState: "none",
          lastStalled: false,
          lastStartOutcome: "none",
        }
      },
    }
  }

  action legalGetStatus = all {
    STATUS_LEGAL_STATES.contains(s.bState),
    reqGetStatus(0, 6),
  }

  action legalClrStatus = all {
    s.bState == "dfuERROR",
    reqClrStatus(0, 0),
  }

  action legalAbort = all {
    ABORT_LEGAL_STATES.contains(s.bState),
    reqAbort(0, 0),
  }

  action completeActiveOk = all {
    s.activeOpGen > 0,
    s.inFlightGens.contains(s.activeOpGen),
    completeOp(s.activeOpGen, true),
  }

  action step = any {
    reqDetach,
    detachTimeout,
    usbReset,
    {
      nondet wv = oneOf(0.to(MAX_BLOCKS))
      nondet wl = oneOf(0.to(TRANSFER_SIZE + 1))
      nondet outcome = oneOf(BACKEND_OUTCOMES)
      reqDnload(wv, wl, outcome)
    },
    {
      nondet wv = oneOf(0.to(MAX_BLOCKS))
      nondet wl = oneOf(0.to(TRANSFER_SIZE + 1))
      reqUpload(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(5, 6))
      reqGetStatus(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(1, 2))
      reqGetState(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(0, 1))
      reqClrStatus(wv, wl)
    },
    {
      nondet wv = oneOf(Set(0, 1))
      nondet wl = oneOf(Set(0, 1))
      reqAbort(wv, wl)
    },
    {
      nondet g = oneOf(1.to(MAX_GEN))
      nondet ok = oneOf(Bool)
      completeOp(g, ok)
    },
  }

  val invDomain = and {
    ALL_STATES.contains(s.bState),
    ALL_STATUS.contains(s.bStatus),
    ALL_OPS.contains(s.opPending),
    s.blockIdx >= 0 and s.blockIdx <= MAX_BLOCKS,
    s.addr >= 0 and s.addr <= MAX_BLOCKS * TRANSFER_SIZE,
    s.uploadBlockIdx >= 0 and s.uploadBlockIdx < MAX_BLOCKS,
    s.uploadAddr >= 0 and s.uploadAddr < UPLOAD_IMAGE_SIZE,
    s.lastRespState == "none" or ALL_STATES.contains(s.lastRespState),
    s.manifestedCount == 0 or s.manifestedCount == 1,
    s.nextGen >= 1 and s.nextGen <= MAX_GEN + 1,
    s.activeOpGen >= 0 and s.activeOpGen < s.nextGen,
    s.inFlightGens.subseteq(1.to(MAX_GEN)),
    GEN_STATUSES.contains(s.gen1Status),
    GEN_STATUSES.contains(s.gen2Status),
    ALL_OPS.contains(s.gen1Kind),
    ALL_OPS.contains(s.gen2Kind),
    START_OUTCOMES.contains(s.lastStartOutcome),
    (1 >= s.nextGen) == (s.gen1Status == "unused"),
    (2 >= s.nextGen) == (s.gen2Status == "unused"),
    s.inFlightGens.contains(1) == (s.gen1Kind != "none"),
    s.inFlightGens.contains(2) == (s.gen2Kind != "none"),
  }

  val invTransferBounds = and {
    s.curSize >= 0 and s.curSize <= TRANSFER_SIZE,
    s.addr <= s.blockIdx * TRANSFER_SIZE,
    s.opPending == "dnload" implies (s.curSize > 0 and s.blockIdx < MAX_BLOCKS),
    s.opPending != "dnload" implies s.curSize == 0,
  }

  val invIdleCountersZero =
    Set("appIDLE", "appDETACH", "dfuIDLE", "dfuMANIFEST_WAIT_RESET").contains(s.bState) implies and {
      s.blockIdx == 0,
      s.addr == 0,
      s.curSize == 0,
      s.uploadBlockIdx == 0,
      s.uploadAddr == 0,
      s.opPending == "none",
      s.activeOpGen == 0,
      not(s.manifestDone),
      not(s.zeroLenSent),
      not(s.downloadNotified),
    }

  val invStateConsistency = and {
    s.bState == "dfuDNBUSY" implies (s.opPending == "dnload" and not(s.zeroLenSent) and not(s.manifestDone) and s.downloadNotified),
    s.bState == "dfuDNLOAD_SYNC" implies (
      not(s.zeroLenSent) and not(s.manifestDone) and s.downloadNotified
        and ((s.opPending == "dnload") or (s.opPending == "none" and s.blockIdx > 0))
    ),
    s.bState == "dfuDNLOAD_IDLE" implies (
      s.opPending == "none" and s.blockIdx > 0 and not(s.zeroLenSent) and not(s.manifestDone) and s.downloadNotified
    ),
    s.bState == "dfuMANIFEST_SYNC" implies (
      s.zeroLenSent and s.blockIdx > 0 and s.downloadNotified
        and ((s.opPending == "manifest" and not(s.manifestDone))
          or (s.opPending == "none" and s.manifestDone))
    ),
    s.bState == "dfuMANIFEST" implies (
      s.opPending == "manifest" and s.zeroLenSent and not(s.manifestDone) and s.blockIdx > 0 and s.downloadNotified
    ),
    s.bState == "dfuUPLOAD_IDLE" implies (
      s.opPending == "none" and s.blockIdx == 0 and s.addr == 0
        and s.uploadBlockIdx > 0 and s.uploadAddr > 0
        and not(s.zeroLenSent) and not(s.manifestDone) and not(s.downloadNotified)
    ),
    s.bState != "dfuUPLOAD_IDLE" implies (s.uploadBlockIdx == 0 and s.uploadAddr == 0),
    s.opPending != "none" implies s.downloadNotified,
    s.manifestDone implies (s.bState == "dfuMANIFEST_SYNC" and s.opPending == "none"),
  }

  val invErrorStatusConsistency = and {
    (s.bState == "dfuERROR") == (s.bStatus != "DFU_OK"),
    (s.lastStalled and isDfuState(s.bState)) implies (s.bState == "dfuERROR" and s.bStatus == "errSTALLEDPKT"),
    s.bState == "dfuERROR" implies (s.opPending == "none" and s.activeOpGen == 0 and s.curSize == 0 and not(s.manifestDone)),
  }

  val invGetStatusRespMatchesState =
    s.lastRespState != "none" implies (s.lastRespState == s.bState and not(s.lastStalled))

  val invRequestLegality =
    not(s.lastReqViolation)

  val invReqValidation =
    not(s.lastReqValidationBug)

  val invBackendStartContract = and {
    s.lastStartOutcome == "reject" implies (
      s.bState == "dfuERROR" and s.bStatus != "DFU_OK" and s.opPending == "none" and s.activeOpGen == 0
    ),
    (s.lastStartOutcome == "async_accept" or s.lastStartOutcome == "sync_ok") implies (
      s.bState == "dfuDNLOAD_SYNC" or s.bState == "dfuMANIFEST_SYNC"
    ),
    s.opPending != "none" implies (
      s.activeOpGen > 0 and s.inFlightGens.contains(s.activeOpGen) and genStatusOf(s, s.activeOpGen) == "pending"
    ),
    Set("unused", "completed", "failed", "rejected").contains(s.gen1Status) implies not(s.inFlightGens.contains(1)),
    Set("unused", "completed", "failed", "rejected").contains(s.gen2Status) implies not(s.inFlightGens.contains(2)),
  }

  val invOpGenAccounting = and {
    (s.opPending == "none") == (s.activeOpGen == 0),
    s.activeOpGen != 0 implies (
      genStatusOf(s, s.activeOpGen) == "pending" and genKindOf(s, s.activeOpGen) == s.opPending
    ),
    (s.gen1Status == "pending") == (s.activeOpGen == 1),
    (s.gen2Status == "pending") == (s.activeOpGen == 2),
    s.inFlightGens.contains(1) implies (s.gen1Status == "pending" or s.gen1Status == "cancelled"),
    s.inFlightGens.contains(2) implies (s.gen2Status == "pending" or s.gen2Status == "cancelled"),
    s.activeOpGen > 0 implies s.inFlightGens.contains(s.activeOpGen),
  }

  val invAll = and {
    invDomain,
    invTransferBounds,
    invIdleCountersZero,
    invStateConsistency,
    invErrorStatusConsistency,
    invGetStatusRespMatchesState,
    invRequestLegality,
    invReqValidation,
    invBackendStartContract,
    invOpGenAccounting,
  }

  action initDomain = {
    nondet mt = oneOf(Bool)
    nondet cd = oneOf(Bool)
    nondet cu = oneOf(Bool)
    nondet bState = oneOf(ALL_STATES)
    nondet bStatus = oneOf(if (bState == "dfuERROR") Set("errPROG", "errFIRMWARE", "errSTALLEDPKT") else Set("DFU_OK"))
    nondet nextGen = oneOf(1.to(MAX_GEN + 1))
    nondet g1s = oneOf(if (nextGen > 1) Set("pending", "completed", "failed", "rejected", "cancelled") else Set("unused"))
    nondet g2s = oneOf(if (nextGen > 2) (if (g1s == "pending") Set("completed", "failed", "rejected", "cancelled") else Set("pending", "completed", "failed", "rejected", "cancelled")) else Set("unused"))
    nondet f1 = oneOf(if (g1s == "pending") Set(true) else if (g1s == "cancelled") Bool else Set(false))
    nondet f2 = oneOf(if (g2s == "pending") Set(true) else if (g2s == "cancelled") Bool else Set(false))
    nondet g1k = oneOf(if (f1) Set("dnload", "manifest") else Set("none"))
    nondet g2k = oneOf(if (f2) Set("dnload", "manifest") else Set("none"))
    val activeOpGen = if (g1s == "pending") 1 else if (g2s == "pending") 2 else 0
    val opPending = if (activeOpGen == 1) g1k else if (activeOpGen == 2) g2k else "none"
    val inFlightGens = (if (f1) Set(1) else Set()).union(if (f2) Set(2) else Set())
    val isIdleZero = Set("appIDLE", "appDETACH", "dfuIDLE", "dfuMANIFEST_WAIT_RESET").contains(bState)
    nondet blockIdx = oneOf(if (isIdleZero or bState == "dfuUPLOAD_IDLE") Set(0) else 0.to(MAX_BLOCKS))
    nondet addr = oneOf(if (blockIdx == 0) Set(0) else 0.to(blockIdx * TRANSFER_SIZE))
    nondet curSize = oneOf(if (opPending == "dnload") 1.to(TRANSFER_SIZE) else Set(0))
    nondet uploadBlockIdx = oneOf(if (bState == "dfuUPLOAD_IDLE") 1.to(MAX_BLOCKS - 1) else Set(0))
    nondet uploadAddr = oneOf(if (bState == "dfuUPLOAD_IDLE") 1.to(UPLOAD_IMAGE_SIZE - 1) else Set(0))
    nondet manifestDone = oneOf(if (bState == "dfuMANIFEST_SYNC" and opPending == "none") Set(true) else Set(false))
    nondet zeroLenSent = oneOf(if (bState == "dfuMANIFEST_SYNC" or bState == "dfuMANIFEST") Set(true) else if (bState == "dfuERROR") Bool else Set(false))
    nondet downloadNotified = oneOf(if (isIdleZero or bState == "dfuUPLOAD_IDLE") Set(false) else if (bState == "dfuERROR") Bool else Set(true))
    nondet lastStalled = oneOf(if (isDfuState(bState) and bState != "dfuERROR") Set(false) else if (bState == "dfuERROR" and bStatus != "errSTALLEDPKT") Set(false) else Bool)
    nondet respTag = oneOf(if (lastStalled) Set("none") else Set("none", "same"))
    nondet manifestedCount = oneOf(Set(0, 1))
    nondet lastStartOutcome = oneOf(
      if (bState == "dfuERROR") Set("none", "reject")
      else if (bState == "dfuDNLOAD_SYNC" or bState == "dfuMANIFEST_SYNC") Set("none", "async_accept", "sync_ok")
      else Set("none")
    )
    val cand = {
      manifestTolerant: mt,
      canDnload: cd,
      canUpload: cu,
      bState: bState,
      bStatus: bStatus,
      blockIdx: blockIdx,
      addr: addr,
      curSize: curSize,
      uploadBlockIdx: uploadBlockIdx,
      uploadAddr: uploadAddr,
      opPending: opPending,
      manifestDone: manifestDone,
      zeroLenSent: zeroLenSent,
      downloadNotified: downloadNotified,
      lastRespState: if (respTag == "same") bState else "none",
      lastStalled: lastStalled,
      lastReqViolation: false,
      lastReqValidationBug: false,
      manifestedCount: manifestedCount,
      nextGen: nextGen,
      activeOpGen: activeOpGen,
      inFlightGens: inFlightGens,
      gen1Status: g1s,
      gen2Status: g2s,
      gen1Kind: g1k,
      gen2Kind: g2k,
      lastStartOutcome: lastStartOutcome,
    }
    all {
      cand.opPending == "dnload" implies (cand.curSize > 0 and cand.blockIdx < MAX_BLOCKS),
      isIdleZero implies (cand.opPending == "none" and cand.activeOpGen == 0),
      cand.bState == "dfuDNBUSY" implies (cand.opPending == "dnload"),
      cand.bState == "dfuDNLOAD_SYNC" implies ((cand.opPending == "dnload") or (cand.opPending == "none" and cand.blockIdx > 0)),
      cand.bState == "dfuDNLOAD_IDLE" implies (cand.opPending == "none" and cand.blockIdx > 0),
      cand.bState == "dfuMANIFEST_SYNC" implies (
        cand.blockIdx > 0 and ((cand.opPending == "manifest" and not(cand.manifestDone)) or (cand.opPending == "none" and cand.manifestDone))
      ),
      cand.bState == "dfuMANIFEST" implies (cand.opPending == "manifest" and cand.blockIdx > 0),
      cand.bState == "dfuUPLOAD_IDLE" implies (cand.opPending == "none"),
      cand.bState == "dfuERROR" implies (cand.opPending == "none" and cand.activeOpGen == 0),
      s' = cand,
    }
  }

  val witnessAppDetach = s.bState == "appDETACH"
  val witnessDfuIdle = s.bState == "dfuIDLE"
  val witnessDnloadBusy = s.bState == "dfuDNBUSY"
  val witnessDnloadIdle = s.bState == "dfuDNLOAD_IDLE"
  val witnessManifest = s.bState == "dfuMANIFEST"
  val witnessManifestWaitReset = s.bState == "dfuMANIFEST_WAIT_RESET"
  val witnessManifestTolerantIdle = s.manifestTolerant and s.bState == "dfuIDLE" and s.manifestedCount == 1
  val witnessManifestResetToApp = not(s.manifestTolerant) and s.bState == "appIDLE" and s.manifestedCount == 1
  val witnessUploadIdle = s.bState == "dfuUPLOAD_IDLE"
  val witnessErrorProg = s.bState == "dfuERROR" and s.bStatus == "errPROG"
  val witnessErrorStall = s.bState == "dfuERROR" and s.bStatus == "errSTALLEDPKT"
  val witnessBackendReject = s.lastStartOutcome == "reject" and s.bState == "dfuERROR" and s.blockIdx == 0 and s.addr == 0
  val witnessBackendSyncOk = s.lastStartOutcome == "sync_ok" and s.bState == "dfuDNLOAD_SYNC" and s.opPending == "none" and s.blockIdx > 0
  val witnessTwoOpsStaleDrain = s.gen1Status == "cancelled" and not(s.inFlightGens.contains(1)) and s.gen2Status == "completed" and s.blockIdx > 0

  temporal propLiveness =
    (completeActiveOk.weakFair(s)
      and legalGetStatus.weakFair(s)
      and legalClrStatus.weakFair(s)
      and legalAbort.weakFair(s)
      and detachTimeout.weakFair(s)) implies and {
        always(s.bState == "dfuDNBUSY" implies eventually(s.bState != "dfuDNBUSY")),
        always(s.bState == "dfuMANIFEST" implies eventually(s.bState != "dfuMANIFEST")),
        always(s.bState == "dfuDNLOAD_SYNC" implies eventually(Set("dfuDNLOAD_IDLE", "dfuIDLE", "dfuERROR", "appIDLE").contains(s.bState))),
        always(s.bState == "dfuMANIFEST_SYNC" implies eventually(Set("dfuIDLE", "dfuMANIFEST_WAIT_RESET", "dfuERROR", "appIDLE").contains(s.bState))),
        always(s.bState == "dfuERROR" implies eventually(Set("dfuIDLE", "appIDLE").contains(s.bState))),
        always(s.bState == "dfuUPLOAD_IDLE" implies eventually(Set("dfuIDLE", "dfuERROR", "appIDLE").contains(s.bState))),
        always(s.bState == "appDETACH" implies eventually(Set("dfuIDLE", "appIDLE").contains(s.bState))),
      }
}

module vsf_usbd_dfu {
  import vsf_usbd_dfu_core(MODE = "contract").*
}

module vsf_usbd_dfu_m_stale_getstatus {
  import vsf_usbd_dfu_core(MODE = "mut_stale_getstatus_state").*
}

module vsf_usbd_dfu_m_abort_keep_block {
  import vsf_usbd_dfu_core(MODE = "mut_abort_keep_block").*
}

module vsf_usbd_dfu_m_dnload_no_len_check {
  import vsf_usbd_dfu_core(MODE = "mut_dnload_no_len_check").*
}

module vsf_usbd_dfu_m_manifest_to_dnload_idle {
  import vsf_usbd_dfu_core(MODE = "mut_manifest_to_dnload_idle").*
}

module vsf_usbd_dfu_m_stall_no_error {
  import vsf_usbd_dfu_core(MODE = "mut_stall_no_error").*
}

module vsf_usbd_dfu_m_reject_stuck_wait {
  import vsf_usbd_dfu_core(MODE = "mut_reject_stuck_wait").*
}

module vsf_usbd_dfu_m_complete_by_type_only {
  import vsf_usbd_dfu_core(MODE = "mut_complete_by_type_only").*
}

module vsf_usbd_dfu_m_zero_dnload_in_dfuidle {
  import vsf_usbd_dfu_core(MODE = "mut_zero_dnload_in_dfuidle").*
}

module vsf_usbd_dfu_m_dnload_in_error {
  import vsf_usbd_dfu_core(MODE = "mut_dnload_in_error").*
}

module vsf_usbd_dfu_m_clrstatus_any_state {
  import vsf_usbd_dfu_core(MODE = "mut_clrstatus_any_state").*
}

module vsf_usbd_dfu_m_abort_in_dfuerror {
  import vsf_usbd_dfu_core(MODE = "mut_abort_in_dfuerror").*
}

module vsf_usbd_dfu_m_status_in_busy {
  import vsf_usbd_dfu_core(MODE = "mut_status_in_busy").*
}

module vsf_usbd_dfu_m_ignore_ctrl_wvalue_wlength {
  import vsf_usbd_dfu_core(MODE = "mut_ignore_ctrl_wvalue_wlength").*
}

module vsf_usbd_dfu_m_upload_ignore_can_upload {
  import vsf_usbd_dfu_core(MODE = "mut_upload_ignore_can_upload").*
}

module vsf_usbd_dfu_m_upload_no_len_check {
  import vsf_usbd_dfu_core(MODE = "mut_upload_no_len_check").*
}

module vsf_usbd_dfu_m_upload_short_stays_upload_idle {
  import vsf_usbd_dfu_core(MODE = "mut_upload_short_stays_upload_idle").*
}

module vsf_usbd_dfu_m_getstate_rejects_busy {
  import vsf_usbd_dfu_core(MODE = "mut_getstate_rejects_busy").*
}
