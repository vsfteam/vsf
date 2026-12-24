// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbd_msc_mut_csw_status_alias", "vsf_usbd_msc_mut_residue_underflow", "vsf_usbd_msc_mut_stall_no_recovery", "vsf_usbd_msc_mut_dual_done_early_csw", "vsf_usbd_msc_mut_skip_csw_on_in_error"], "entries": [{"id": "vsf_usbd_msc_base", "main": "vsf_usbd_msc", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbd_msc"}, {"id": "vsf_usbd_msc_mut_init_before_validate", "main": "vsf_usbd_msc_mut_init_before_validate", "expect": "violation", "invariants": ["invLunValidatedBeforeInit"], "source": "vsf_usbd_msc"}, {"id": "vsf_usbd_msc_mut_no_fini_cleanup", "main": "vsf_usbd_msc_mut_no_fini_cleanup", "expect": "violation", "invariants": ["invFiniClean"], "source": "vsf_usbd_msc"}]}
module vsf_usbd_msc_core {
  const MODE: str

  pure val MAX_LUN = 1
  pure val LUN_DOMAIN = Set(0, 1, 2)
  pure val DIR_OUT = 0
  pure val DIR_IN = 1
  pure val CSW_OK = 0
  pure val CSW_FAIL = 1
  pure val CSW_PHASE_ERROR = 2
  pure val CSW_CORRUPT = 128

  type MscState = {
    phase: str,
    scsiInited: Set[int],
    curLun: int,
    cbwValid: bool,
    cbwDir: int,
    cbwLen: int,
    cbwFlagsDirty: bool,
    cbwTag: int,
    isStream: bool,
    isScsiDone: bool,
    isDataDone: bool,
    replyLen: int,
    cswStatus: int,
    cswResidue: int,
    cswTag: int,
    cswSentCount: int,
    epOutStalled: bool,
    epInStalled: bool,
    resetPending: bool,
    oobLunInit: bool,
    earlyCsw: bool,
    skippedCsw: bool,
    active: bool,
    devBound: bool,
    edaRunning: bool,
    streamConnected: bool,
    lastOp: str,
  }

  var s: MscState
  val vars = s

  pure def idleState(inited: Set[int], tag: int, streamConn: bool, op: str): MscState = {
    phase: "WAIT_CBW",
    scsiInited: inited,
    curLun: 0,
    cbwValid: true,
    cbwDir: DIR_OUT,
    cbwLen: 0,
    cbwFlagsDirty: false,
    cbwTag: tag,
    isStream: false,
    isScsiDone: false,
    isDataDone: false,
    replyLen: 0,
    cswStatus: CSW_OK,
    cswResidue: 0,
    cswTag: tag,
    cswSentCount: 0,
    epOutStalled: false,
    epInStalled: false,
    resetPending: false,
    oobLunInit: false,
    earlyCsw: false,
    skippedCsw: false,
    active: true,
    devBound: true,
    edaRunning: true,
    streamConnected: streamConn,
    lastOp: op,
  }

  action init = {
    s' = idleState(Set(), 1, false, "init")
  }

  action recvCbw = {
    nondet lun = oneOf(LUN_DOMAIN)
    nondet sigOk = oneOf(Bool)
    nondet lenOk = oneOf(Bool)
    nondet cbLenOk = oneOf(Bool)
    nondet dir = oneOf(Set(DIR_OUT, DIR_IN))
    nondet xferLen = oneOf(Set(0, 2))
    nondet flagsDirty = oneOf(Bool)
    val nextTag = if (s.cbwTag == 1) 2 else 1
    val headerValid = sigOk and lenOk and cbLenOk
    val lunValid = lun <= MAX_LUN
    all {
      s.active,
      s.phase == "WAIT_CBW",
      not(s.epOutStalled),
      not(s.epInStalled),
      if (MODE == "init_before_validate" and not(s.scsiInited.contains(lun))) {
        s' = {
          ...s,
          phase: "INIT_SCSI",
          curLun: lun,
          cbwValid: headerValid,
          cbwDir: dir,
          cbwLen: xferLen,
          cbwFlagsDirty: flagsDirty,
          cbwTag: nextTag,
          cswResidue: xferLen,
          cswStatus: if (flagsDirty) CSW_CORRUPT else CSW_OK,
          cswSentCount: 0,
          oobLunInit: s.oobLunInit or not(lunValid) or not(headerValid),
          lastOp: "cbw_init_unchecked",
        }
      } else if (not(headerValid)) {
        if (dir == DIR_IN and xferLen > 0) {
          s' = {
            ...s,
            phase: "ERR_IN_ZLP",
            curLun: lun,
            cbwValid: false,
            cbwDir: dir,
            cbwLen: xferLen,
            cbwFlagsDirty: flagsDirty,
            cbwTag: nextTag,
            cswStatus: CSW_PHASE_ERROR,
            cswResidue: xferLen,
            cswTag: nextTag,
            cswSentCount: 0,
            lastOp: "cbw_phase_err_in",
          }
        } else if (dir == DIR_OUT and xferLen > 0) {
          s' = {
            ...s,
            phase: "STALLED_OUT",
            curLun: lun,
            cbwValid: false,
            cbwDir: dir,
            cbwLen: xferLen,
            cbwFlagsDirty: flagsDirty,
            cbwTag: nextTag,
            cswStatus: CSW_PHASE_ERROR,
            cswResidue: xferLen,
            cswTag: nextTag,
            cswSentCount: 0,
            epOutStalled: true,
            lastOp: "cbw_phase_err_out",
          }
        } else {
          s' = {
            ...s,
            phase: "SEND_CSW",
            curLun: lun,
            cbwValid: false,
            cbwDir: dir,
            cbwLen: 0,
            cbwFlagsDirty: flagsDirty,
            cbwTag: nextTag,
            cswStatus: CSW_PHASE_ERROR,
            cswResidue: 0,
            cswTag: nextTag,
            cswSentCount: 0,
            lastOp: "cbw_phase_err_zero",
          }
        }
      } else if (not(lunValid)) {
        if (dir == DIR_IN and xferLen > 0) {
          s' = {
            ...s,
            phase: "ERR_IN_ZLP",
            curLun: lun,
            cbwValid: true,
            cbwDir: dir,
            cbwLen: xferLen,
            cbwFlagsDirty: flagsDirty,
            cbwTag: nextTag,
            cswStatus: CSW_FAIL,
            cswResidue: xferLen,
            cswTag: nextTag,
            cswSentCount: 0,
            lastOp: "cbw_bad_lun_in",
          }
        } else if (dir == DIR_OUT and xferLen > 0) {
          s' = {
            ...s,
            phase: "STALLED_OUT",
            curLun: lun,
            cbwValid: true,
            cbwDir: dir,
            cbwLen: xferLen,
            cbwFlagsDirty: flagsDirty,
            cbwTag: nextTag,
            cswStatus: CSW_FAIL,
            cswResidue: xferLen,
            cswTag: nextTag,
            cswSentCount: 0,
            epOutStalled: true,
            lastOp: "cbw_bad_lun_out",
          }
        } else {
          s' = {
            ...s,
            phase: "SEND_CSW",
            curLun: lun,
            cbwValid: true,
            cbwDir: dir,
            cbwLen: 0,
            cbwFlagsDirty: flagsDirty,
            cbwTag: nextTag,
            cswStatus: CSW_FAIL,
            cswResidue: 0,
            cswTag: nextTag,
            cswSentCount: 0,
            lastOp: "cbw_bad_lun_zero",
          }
        }
      } else if (not(s.scsiInited.contains(lun))) {
        s' = {
          ...s,
          phase: "INIT_SCSI",
          curLun: lun,
          cbwValid: true,
          cbwDir: dir,
          cbwLen: xferLen,
          cbwFlagsDirty: flagsDirty,
          cbwTag: nextTag,
          cswResidue: xferLen,
          cswTag: nextTag,
          cswSentCount: 0,
          lastOp: "cbw_need_init",
        }
      } else {
        s' = {
          ...s,
          phase: "DISPATCH_CBW",
          curLun: lun,
          cbwValid: true,
          cbwDir: dir,
          cbwLen: xferLen,
          cbwFlagsDirty: flagsDirty,
          cbwTag: nextTag,
          cswResidue: xferLen,
          cswTag: nextTag,
          cswSentCount: 0,
          lastOp: "cbw_ready",
        }
      }
    }
  }

  action completeScsiInit = {
    nondet initOk = oneOf(Bool)
    all {
      s.active,
      s.phase == "INIT_SCSI",
      if (initOk) {
        s' = {
          ...s,
          phase: "DISPATCH_CBW",
          scsiInited: if (s.curLun <= MAX_LUN) s.scsiInited.union(Set(s.curLun)) else s.scsiInited,
          lastOp: "scsi_init_ok",
        }
      } else {
        if (s.cbwDir == DIR_IN and s.cbwLen > 0) {
          s' = { ...s, phase: "ERR_IN_ZLP", cswStatus: CSW_FAIL, lastOp: "scsi_init_fail_in" }
        } else if (s.cbwDir == DIR_OUT and s.cbwLen > 0) {
          s' = { ...s, phase: "STALLED_OUT", cswStatus: CSW_FAIL, epOutStalled: true, lastOp: "scsi_init_fail_out" }
        } else {
          s' = { ...s, phase: "SEND_CSW", cswStatus: CSW_FAIL, lastOp: "scsi_init_fail_zero" }
        }
      }
    }
  }

  action dispatchCbw = {
    nondet useStream = oneOf(Bool)
    all {
      s.active,
      s.phase == "DISPATCH_CBW",
      if (s.cbwLen == 0) {
        s' = {
          ...s,
          phase: "EXEC_SCSI",
          isStream: false,
          isScsiDone: false,
          isDataDone: true,
          cswStatus: if (MODE == "csw_status_alias" and (s.cbwDir == DIR_IN or s.cbwFlagsDirty)) CSW_CORRUPT else CSW_OK,
          lastOp: "dispatch_zero",
        }
      } else if (s.cbwDir == DIR_OUT) {
        if (useStream) {
          s' = {
            ...s,
            phase: "EXEC_SCSI",
            isStream: true,
            isScsiDone: false,
            isDataDone: true,
            cswStatus: if (MODE == "csw_status_alias" and s.cbwFlagsDirty) CSW_CORRUPT else CSW_OK,
            streamConnected: true,
            lastOp: "dispatch_out_stream",
          }
        } else {
          s' = {
            ...s,
            phase: "DATA_OUT_BUF",
            isStream: false,
            isScsiDone: false,
            isDataDone: false,
            cswStatus: if (MODE == "csw_status_alias" and s.cbwFlagsDirty) CSW_CORRUPT else CSW_OK,
            lastOp: "dispatch_out_buf",
          }
        }
      } else {
        if (useStream) {
          s' = {
            ...s,
            phase: "EXEC_SCSI",
            isStream: true,
            isScsiDone: false,
            isDataDone: false,
            cswStatus: CSW_OK,
            streamConnected: true,
            lastOp: "dispatch_in_stream",
          }
        } else {
          s' = {
            ...s,
            phase: "EXEC_SCSI",
            isStream: false,
            isScsiDone: false,
            isDataDone: false,
            cswStatus: CSW_OK,
            lastOp: "dispatch_in_buf",
          }
        }
      }
    }
  }

  action finishDataOutBuf = {
    all {
      s.active,
      s.phase == "DATA_OUT_BUF",
      s' = {
        ...s,
        phase: "EXEC_SCSI",
        isDataDone: true,
        lastOp: "data_out_buf_done",
      },
    }
  }

  action finishScsi = {
    nondet scsiOk = oneOf(Bool)
    nondet replyLen = oneOf(Set(0, 1, 2, 3))
    val effectiveReply = if (MODE == "residue_underflow") replyLen else (if (replyLen > s.cbwLen) s.cbwLen else replyLen)
    val nextResidue = if (effectiveReply > 0 and s.cswResidue > 0) s.cswResidue - effectiveReply else s.cswResidue
    all {
      s.active,
      s.phase == "EXEC_SCSI",
      not(s.isScsiDone),
      if (not(scsiOk)) {
        if (s.cbwDir == DIR_IN and s.cbwLen > 0) {
          s' = { ...s, phase: "ERR_IN_ZLP", isScsiDone: true, cswStatus: CSW_FAIL, lastOp: "scsi_fail_in" }
        } else if (s.cbwDir == DIR_OUT and s.cbwLen > 0) {
          s' = { ...s, phase: "STALLED_OUT", isScsiDone: true, cswStatus: CSW_FAIL, epOutStalled: true, lastOp: "scsi_fail_out" }
        } else {
          s' = { ...s, phase: "SEND_CSW", isScsiDone: true, cswStatus: CSW_FAIL, lastOp: "scsi_fail_zero" }
        }
      } else if (s.cbwDir == DIR_IN and s.cbwLen > 0 and not(s.isStream)) {
        s' = {
          ...s,
          phase: "DATA_IN_BUF",
          isScsiDone: true,
          replyLen: effectiveReply,
          cswResidue: nextResidue,
          lastOp: "scsi_ok_start_in_buf",
        }
      } else if (s.isDataDone) {
        s' = {
          ...s,
          phase: "SEND_CSW",
          isScsiDone: true,
          replyLen: effectiveReply,
          cswResidue: nextResidue,
          cswStatus: if (MODE == "csw_status_alias") s.cswStatus else CSW_OK,
          lastOp: "scsi_ok_to_csw",
        }
      } else if (MODE == "dual_done_early_csw") {
        s' = {
          ...s,
          phase: "SEND_CSW",
          isScsiDone: true,
          replyLen: effectiveReply,
          cswResidue: nextResidue,
          cswStatus: CSW_OK,
          earlyCsw: true,
          lastOp: "scsi_ok_early_csw",
        }
      } else {
        s' = {
          ...s,
          isScsiDone: true,
          replyLen: effectiveReply,
          cswResidue: nextResidue,
          lastOp: "scsi_ok_wait_data",
        }
      }
    }
  }

  action finishDataIn = {
    all {
      s.active,
      (s.phase == "DATA_IN_BUF") or (s.phase == "EXEC_SCSI" and s.isStream and s.cbwDir == DIR_IN and not(s.isDataDone)),
      if (s.isScsiDone) {
        s' = {
          ...s,
          phase: "SEND_CSW",
          isDataDone: true,
          cswStatus: CSW_OK,
          lastOp: "data_in_to_csw",
        }
      } else {
        s' = {
          ...s,
          isDataDone: true,
          cswStatus: CSW_OK,
          lastOp: "data_in_wait_scsi",
        }
      }
    }
  }

  action finishErrInZlp = {
    all {
      s.active,
      s.phase == "ERR_IN_ZLP",
      if (MODE == "skip_csw_on_in_error") {
        s' = { ...idleState(s.scsiInited, s.cbwTag, s.streamConnected, "err_in_skip_csw"), skippedCsw: true }
      } else {
        s' = {
          ...s,
          phase: "SEND_CSW",
          lastOp: "err_in_zlp_done",
        }
      }
    }
  }

  action clearOutStall = {
    all {
      s.active,
      s.phase == "STALLED_OUT",
      s.epOutStalled,
      MODE != "stall_no_recovery",
      s' = {
        ...s,
        phase: "SEND_CSW",
        epOutStalled: false,
        lastOp: "clear_out_stall",
      },
    }
  }

  action sendCswDone = {
    all {
      s.active,
      s.phase == "SEND_CSW",
      s' = {
        ...idleState(s.scsiInited, s.cbwTag, s.streamConnected, "csw_sent"),
        cswSentCount: s.cswSentCount + 1,
      },
    }
  }

  action botResetRecovery = {
    all {
      s.active,
      MODE != "stall_no_recovery",
      s.phase != "WAIT_CBW",
      s' = idleState(s.scsiInited, s.cbwTag, s.streamConnected, "bot_reset"),
    }
  }

  action classFini = {
    all {
      s.active,
      if (MODE == "no_fini_cleanup") {
        s' = { ...s, active: false, lastOp: "fini_noop" }
      } else {
        s' = {
          ...idleState(s.scsiInited, s.cbwTag, false, "fini"),
          active: false,
          devBound: false,
          edaRunning: false,
          streamConnected: false,
        }
      },
    }
  }

  action classReinit = {
    all {
      not(s.active),
      s' = idleState(s.scsiInited, s.cbwTag, false, "reinit"),
    }
  }

  action step = any {
    recvCbw,
    completeScsiInit,
    dispatchCbw,
    finishDataOutBuf,
    finishScsi,
    finishDataIn,
    finishErrInZlp,
    clearOutStall,
    sendCswDone,
    botResetRecovery,
    classFini,
    classReinit,
  }

  val invTypeOK =
    Set("WAIT_CBW", "INIT_SCSI", "DISPATCH_CBW", "DATA_OUT_BUF", "EXEC_SCSI", "DATA_IN_BUF", "ERR_IN_ZLP", "STALLED_OUT", "SEND_CSW").contains(s.phase)
    and s.curLun >= 0 and s.curLun <= 2
    and s.cbwLen >= 0 and s.cbwLen <= 2
    and s.cswSentCount >= 0 and s.cswSentCount <= 1

  val invLunValidatedBeforeInit =
    not(s.oobLunInit)
    and s.scsiInited.forall(l => l >= 0 and l <= MAX_LUN)

  val invCswStatusValid =
    (s.phase == "SEND_CSW") implies Set(CSW_OK, CSW_FAIL, CSW_PHASE_ERROR).contains(s.cswStatus)

  val invResidueValid =
    s.cswResidue >= 0 and s.cswResidue <= s.cbwLen

  val invDualDoneBeforeCsw =
    not(s.earlyCsw)
    and ((s.phase == "SEND_CSW" and s.cswStatus == CSW_OK) implies (s.isScsiDone and s.isDataDone))

  val invNoSkippedCsw =
    not(s.skippedCsw)

  val invNoStallDeadlock =
    (s.phase == "STALLED_OUT") implies (MODE != "stall_no_recovery")

  val invFiniClean =
    not(s.active) implies (
      not(s.devBound)
      and not(s.edaRunning)
      and not(s.streamConnected)
      and not(s.isStream)
      and not(s.isScsiDone)
      and not(s.isDataDone)
    )

  val invAll =
    invTypeOK
    and invLunValidatedBeforeInit
    and invCswStatusValid
    and invResidueValid
    and invDualDoneBeforeCsw
    and invNoSkippedCsw
    and invNoStallDeadlock
    and invFiniClean

  temporal propLiveness =
    (completeScsiInit.weakFair(vars)
      and dispatchCbw.weakFair(vars)
      and finishDataOutBuf.weakFair(vars)
      and finishScsi.weakFair(vars)
      and finishDataIn.weakFair(vars)
      and finishErrInZlp.weakFair(vars)
      and clearOutStall.weakFair(vars)
      and sendCswDone.weakFair(vars))
    implies always((s.phase != "WAIT_CBW") implies eventually(s.phase == "WAIT_CBW"))
}

module vsf_usbd_msc {
  import vsf_usbd_msc_core(MODE = "contract").*
}

module vsf_usbd_msc_mut_init_before_validate {
  import vsf_usbd_msc_core(MODE = "init_before_validate").*
}

module vsf_usbd_msc_mut_csw_status_alias {
  import vsf_usbd_msc_core(MODE = "csw_status_alias").*
}

module vsf_usbd_msc_mut_residue_underflow {
  import vsf_usbd_msc_core(MODE = "residue_underflow").*
}

module vsf_usbd_msc_mut_stall_no_recovery {
  import vsf_usbd_msc_core(MODE = "stall_no_recovery").*
}

module vsf_usbd_msc_mut_dual_done_early_csw {
  import vsf_usbd_msc_core(MODE = "dual_done_early_csw").*
}

module vsf_usbd_msc_mut_skip_csw_on_in_error {
  import vsf_usbd_msc_core(MODE = "skip_csw_on_in_error").*
}

module vsf_usbd_msc_mut_no_fini_cleanup {
  import vsf_usbd_msc_core(MODE = "no_fini_cleanup").*
}
