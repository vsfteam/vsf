// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_cdcacm_base", "main": "vsf_usbd_cdcacm", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_inductive", "main": "vsf_usbd_cdcacm", "expect": "pass", "init": "initInductive", "invariants": ["invAll"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_liveness_tx", "main": "vsf_usbd_cdcacm", "expect": "pass", "temporal": "propTxProgress", "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_liveness_rx", "main": "vsf_usbd_cdcacm", "expect": "pass", "temporal": "propRxProgress", "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_liveness_ctrl", "main": "vsf_usbd_cdcacm", "expect": "pass", "temporal": "propCtrlRequestTerminates", "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_reset_dirty", "main": "vsf_usbd_cdcacm_mut_reset_dirty", "expect": "violation", "invariants": ["invResetClean"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_ctrl_line_no_rollback", "main": "vsf_usbd_cdcacm_mut_ctrl_line_no_rollback", "expect": "violation", "invariants": ["invNoCorruptOnFail"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_line_coding_inplace", "main": "vsf_usbd_cdcacm_mut_line_coding_inplace", "expect": "violation", "invariants": ["invNoCorruptOnFail"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_dir_unchecked", "main": "vsf_usbd_cdcacm_mut_dir_unchecked", "expect": "violation", "invariants": ["invCtrlSpec"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_encap_zlp_truncate", "main": "vsf_usbd_cdcacm_mut_encap_zlp_truncate", "expect": "violation", "invariants": ["invEncapZlp"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_connect_unbound", "main": "vsf_usbd_cdcacm_mut_connect_unbound", "expect": "violation", "invariants": ["invStreamConsistency"], "source": "test/spec/quint/README.md \u00a7vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_connect_both_unidir", "main": "vsf_usbd_cdcacm_mut_connect_both_unidir", "expect": "violation", "invariants": ["invDirBinding"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_cross_dir_dep", "main": "vsf_usbd_cdcacm_mut_cross_dir_dep", "expect": "violation", "invariants": ["invDirBinding"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_dup_start_on_reconfig", "main": "vsf_usbd_cdcacm_mut_dup_start_on_reconfig", "expect": "violation", "invariants": ["invDirBinding"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_w_tx_only", "main": "vsf_usbd_cdcacm", "expect": "violation", "invariants": ["not(witnessTxOnlyConnect)"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_w_rx_only", "main": "vsf_usbd_cdcacm", "expect": "violation", "invariants": ["not(witnessRxOnlyConnect)"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_w_both", "main": "vsf_usbd_cdcacm", "expect": "violation", "invariants": ["not(witnessBothConnect)"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_w_reconfig_nodup", "main": "vsf_usbd_cdcacm", "expect": "violation", "invariants": ["not(witnessReconfigNoDup)"], "source": "VSF spec vsf_usbd_cdcacm"}, {"id": "vsf_usbd_cdcacm_mut_unconfig_dtr_connect", "main": "vsf_usbd_cdcacm_mut_unconfig_dtr_connect", "expect": "violation", "invariants": ["invStreamConsistency"], "source": "source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c"}]}
module vsf_usbd_cdcacm_core {
  const MODE: str

  pure val LINE_CODINGS = Set(0, 1)
  pure val CTRL_LINES = Set(0, 1, 2, 3)
  pure val MAX_BUF = 2
  pure val BUF_VALS = 0.to(MAX_BUF)
  pure val CTRL_STATES = Set("idle", "set_lc", "get_lc", "encap_cmd", "encap_resp")

  type CdcAcmState = {
    active: bool,
    devBound: bool,
    txBound: bool,
    rxBound: bool,
    lineCoding: int,
    pendingLineCoding: int,
    controlLine: int,
    breakActive: bool,
    ctrlState: str,
    txConnected: bool,
    txBuf: int,
    txInFlight: bool,
    rxConnected: bool,
    rxBuf: int,
    rxArmed: bool,
    ctrlSpecError: bool,
    rollbackError: bool,
    resetDirtyError: bool,
    nullDevConnectError: bool,
    zlpSuppressError: bool,
    dirConnectError: bool,
    dupStartError: bool,
    reconfigNoDup: bool,
    lastOp: str,
  }

  var cdc: CdcAcmState
  val vars = cdc

  action init = {
    nondet txBound = oneOf(Bool)
    nondet rxBound = oneOf(Bool)
    all {
      txBound or rxBound,
      cdc' = {
        active: false,
        devBound: false,
        txBound: txBound,
        rxBound: rxBound,
        lineCoding: 0,
        pendingLineCoding: -1,
        controlLine: 0,
        breakActive: false,
        ctrlState: "idle",
        txConnected: false,
        txBuf: 0,
        txInFlight: false,
        rxConnected: false,
        rxBuf: 0,
        rxArmed: false,
        ctrlSpecError: false,
        rollbackError: false,
        resetDirtyError: false,
        nullDevConnectError: false,
        zlpSuppressError: false,
        dirConnectError: false,
        dupStartError: false,
        reconfigNoDup: false,
        lastOp: "none",
      },
    }
  }

  action cdcAcmDataInit = {
    nondet cbOk = oneOf(Bool)
    all {
      not(cdc.active),
      if (cbOk) {
        val dirtyOnReinit = MODE == "reset_dirty" and (cdc.txConnected or cdc.rxConnected or cdc.controlLine != 0)
        cdc' = {
          ...cdc,
          active: true,
          devBound: true,
          pendingLineCoding: -1,
          controlLine: 0,
          breakActive: false,
          ctrlState: "idle",
          txConnected: if (MODE == "reset_dirty") cdc.txConnected else false,
          txBuf: 0,
          txInFlight: false,
          rxConnected: if (MODE == "reset_dirty") cdc.rxConnected else false,
          rxBuf: 0,
          rxArmed: false,
          resetDirtyError: cdc.resetDirtyError or dirtyOnReinit,
          reconfigNoDup: false,
          lastOp: "data_init_ok",
        }
      } else {
        cdc' = {
          ...cdc,
          active: false,
          devBound: false,
          lastOp: "data_init_fail",
        }
      },
    }
  }

  action cdcFiniOrReset = all {
    cdc.active,
    val wasBusy = cdc.txInFlight or cdc.rxArmed or cdc.ctrlState != "idle" or cdc.txConnected or cdc.rxConnected
    cdc' = {
      ...cdc,
      active: false,
      devBound: false,
      pendingLineCoding: -1,
      controlLine: if (MODE == "reset_dirty") cdc.controlLine else 0,
      breakActive: false,
      ctrlState: "idle",
      txConnected: if (MODE == "reset_dirty") cdc.txConnected else false,
      txBuf: 0,
      txInFlight: false,
      rxConnected: if (MODE == "reset_dirty") cdc.rxConnected else false,
      rxBuf: 0,
      rxArmed: false,
      reconfigNoDup: false,
      lastOp: if (wasBusy) "reset_busy" else "reset_idle",
    },
  }

  action ctrlPrepareSetLineCoding = {
    nondet dirOut = oneOf(Bool)
    nondet newLc = oneOf(LINE_CODINGS)
    all {
      cdc.active or (MODE == "connect_unbound" and not(cdc.devBound)),
      cdc.ctrlState == "idle",
      if (dirOut) {
        cdc' = {
          ...cdc,
          lineCoding: if (MODE == "line_coding_inplace") newLc else cdc.lineCoding,
          pendingLineCoding: newLc,
          ctrlState: "set_lc",
          lastOp: "prep_set_lc",
        }
      } else if (MODE == "dir_unchecked") {
        cdc' = {
          ...cdc,
          ctrlSpecError: true,
          lastOp: "bad_dir_set_lc",
        }
      } else {
        cdc' = {
          ...cdc,
          lastOp: "stall_set_lc",
        }
      },
    }
  }

  action ctrlPrepareGetLineCoding = {
    nondet dirIn = oneOf(Bool)
    all {
      cdc.active,
      cdc.ctrlState == "idle",
      if (dirIn) {
        cdc' = {
          ...cdc,
          ctrlState: "get_lc",
          lastOp: "prep_get_lc",
        }
      } else if (MODE == "dir_unchecked") {
        cdc' = {
          ...cdc,
          ctrlSpecError: true,
          lastOp: "bad_dir_get_lc",
        }
      } else {
        cdc' = {
          ...cdc,
          lastOp: "stall_get_lc",
        }
      },
    }
  }

  action ctrlSetControlLineState = {
    nondet dirOut = oneOf(Bool)
    nondet newLine = oneOf(CTRL_LINES)
    nondet cbOk = oneOf(Bool)
    all {
      cdc.ctrlState == "idle",
      if (not(cdc.active)) {
        if (MODE == "unconfig_dtr_connect" and dirOut and (newLine == 1 or newLine == 3)) {
          cdc' = {
            ...cdc,
            controlLine: newLine,
            nullDevConnectError: true,
            lastOp: "bad_unconfig_dtr_connect",
          }
        } else {
          cdc' = {
            ...cdc,
            lastOp: "stall_ctrl_line_unconfig",
          }
        }
      } else if (not(dirOut)) {
        if (MODE == "dir_unchecked") {
          cdc' = {
            ...cdc,
            ctrlSpecError: true,
            lastOp: "bad_dir_ctrl_line",
          }
        } else {
          cdc' = {
            ...cdc,
            lastOp: "stall_ctrl_line",
          }
        }
      } else if (cbOk) {
        cdc' = {
          ...cdc,
          controlLine: newLine,
          lastOp: "set_ctrl_line_ok",
        }
      } else {
        val corrupted = MODE == "ctrl_line_no_rollback" and newLine != cdc.controlLine
        cdc' = {
          ...cdc,
          controlLine: if (MODE == "ctrl_line_no_rollback") newLine else cdc.controlLine,
          rollbackError: cdc.rollbackError or corrupted,
          lastOp: "set_ctrl_line_fail",
        }
      },
    }
  }

  action ctrlSendBreak = {
    nondet dirOut = oneOf(Bool)
    nondet cbOk = oneOf(Bool)
    all {
      cdc.active,
      cdc.ctrlState == "idle",
      if (not(dirOut)) {
        if (MODE == "dir_unchecked") {
          cdc' = {
            ...cdc,
            ctrlSpecError: true,
            lastOp: "bad_dir_break",
          }
        } else {
          cdc' = {
            ...cdc,
            lastOp: "stall_break",
          }
        }
      } else if (cbOk) {
        cdc' = {
          ...cdc,
          breakActive: true,
          lastOp: "send_break_ok",
        }
      } else {
        cdc' = {
          ...cdc,
          lastOp: "send_break_fail",
        }
      },
    }
  }

  action ctrlPrepareEncapCmd = {
    nondet dirOut = oneOf(Bool)
    nondet withinSize = oneOf(Bool)
    all {
      cdc.active,
      cdc.ctrlState == "idle",
      if (dirOut and withinSize) {
        cdc' = {
          ...cdc,
          ctrlState: "encap_cmd",
          lastOp: "prep_encap_cmd",
        }
      } else if (not(dirOut) and withinSize and MODE == "dir_unchecked") {
        cdc' = {
          ...cdc,
          ctrlSpecError: true,
          lastOp: "bad_dir_encap_cmd",
        }
      } else {
        cdc' = {
          ...cdc,
          lastOp: "stall_encap_cmd",
        }
      },
    }
  }

  action ctrlPrepareEncapResp = {
    nondet dirIn = oneOf(Bool)
    nondet shortResp = oneOf(Bool)
    all {
      cdc.active,
      cdc.ctrlState == "idle",
      if (dirIn) {
        cdc' = {
          ...cdc,
          ctrlState: "encap_resp",
          zlpSuppressError: cdc.zlpSuppressError or (MODE == "encap_zlp_truncate" and shortResp),
          lastOp: if (shortResp) "prep_encap_resp_short" else "prep_encap_resp",
        }
      } else if (MODE == "dir_unchecked") {
        cdc' = {
          ...cdc,
          ctrlSpecError: true,
          lastOp: "bad_dir_encap_resp",
        }
      } else {
        cdc' = {
          ...cdc,
          lastOp: "stall_encap_resp",
        }
      },
    }
  }

  action ctrlProcess = {
    nondet cbOk = oneOf(Bool)
    all {
      cdc.active or (MODE == "connect_unbound" and cdc.ctrlState == "set_lc"),
      cdc.ctrlState != "idle",
      if (cdc.ctrlState == "set_lc") {
        if (cbOk) {
          val nullDev = not(cdc.devBound)
          val nextTx =
            if (not(cdc.devBound)) cdc.txConnected
            else if (MODE == "connect_both_unidir") true
            else if (MODE == "cross_dir_dep") (if (cdc.txBound and cdc.rxBound) true else cdc.txConnected)
            else if (cdc.txBound and not(cdc.txConnected)) true
            else cdc.txConnected
          val nextRx =
            if (not(cdc.devBound)) cdc.rxConnected
            else if (MODE == "connect_both_unidir") true
            else if (MODE == "cross_dir_dep") (if (cdc.txBound and cdc.rxBound) true else cdc.rxConnected)
            else if (cdc.rxBound and not(cdc.rxConnected)) true
            else cdc.rxConnected
          val missedTx = cdc.devBound and cdc.txBound and not(nextTx)
          val missedRx = cdc.devBound and cdc.rxBound and not(nextRx)
          val wrongTx = nextTx and not(cdc.txBound)
          val wrongRx = nextRx and not(cdc.rxBound)
          val alreadyConn = cdc.devBound and (cdc.txConnected or cdc.rxConnected)
          val dupStart = MODE == "dup_start_on_reconfig" and alreadyConn
          cdc' = {
            ...cdc,
            lineCoding: cdc.pendingLineCoding,
            pendingLineCoding: -1,
            ctrlState: "idle",
            txConnected: nextTx,
            rxConnected: nextRx,
            nullDevConnectError: cdc.nullDevConnectError or nullDev,
            dirConnectError: cdc.dirConnectError or missedTx or missedRx or wrongTx or wrongRx,
            dupStartError: cdc.dupStartError or dupStart,
            reconfigNoDup: cdc.reconfigNoDup or (alreadyConn and not(dupStart)),
            lastOp: "proc_set_lc_ok",
          }
        } else {
          val corrupted = MODE == "line_coding_inplace" and cdc.pendingLineCoding != -1
          cdc' = {
            ...cdc,
            pendingLineCoding: -1,
            ctrlState: "idle",
            rollbackError: cdc.rollbackError or corrupted,
            lastOp: "proc_set_lc_fail",
          }
        }
      } else if (cdc.ctrlState == "get_lc") {
        cdc' = {
          ...cdc,
          ctrlState: "idle",
          lastOp: "proc_get_lc",
        }
      } else if (cdc.ctrlState == "encap_cmd") {
        cdc' = {
          ...cdc,
          ctrlState: "idle",
          lastOp: if (cbOk) "proc_encap_cmd_ok" else "proc_encap_cmd_fail",
        }
      } else {
        cdc' = {
          ...cdc,
          ctrlState: "idle",
          lastOp: if (cbOk) "proc_encap_resp_ok" else "proc_encap_resp_fail",
        }
      },
    }
  }

  action appWriteTx = all {
    cdc.active,
    cdc.txConnected,
    cdc.txBuf < MAX_BUF,
    cdc' = {
      ...cdc,
      txBuf: cdc.txBuf + 1,
      lastOp: "app_write_tx",
    },
  }

  action txStartTransfer = all {
    cdc.active,
    cdc.txConnected,
    cdc.txBuf > 0,
    not(cdc.txInFlight),
    cdc' = {
      ...cdc,
      txInFlight: true,
      lastOp: "tx_start",
    },
  }

  action txCompleteTransfer = all {
    cdc.active,
    cdc.txInFlight,
    cdc.txBuf > 0,
    cdc' = {
      ...cdc,
      txInFlight: false,
      txBuf: cdc.txBuf - 1,
      lastOp: "tx_done",
    },
  }

  action rxArmEndpoint = all {
    cdc.active,
    cdc.rxConnected,
    cdc.rxBuf < MAX_BUF,
    not(cdc.rxArmed),
    cdc' = {
      ...cdc,
      rxArmed: true,
      lastOp: "rx_arm",
    },
  }

  action rxReceivePacket = all {
    cdc.active,
    cdc.rxArmed,
    cdc.rxBuf < MAX_BUF,
    cdc' = {
      ...cdc,
      rxArmed: false,
      rxBuf: cdc.rxBuf + 1,
      lastOp: "rx_pkt",
    },
  }

  action appReadRx = all {
    cdc.active,
    cdc.rxConnected,
    cdc.rxBuf > 0,
    cdc' = {
      ...cdc,
      rxBuf: cdc.rxBuf - 1,
      lastOp: "app_read_rx",
    },
  }

  action step = any {
    cdcAcmDataInit,
    cdcFiniOrReset,
    ctrlPrepareSetLineCoding,
    ctrlPrepareGetLineCoding,
    ctrlSetControlLineState,
    ctrlSendBreak,
    ctrlPrepareEncapCmd,
    ctrlPrepareEncapResp,
    ctrlProcess,
    appWriteTx,
    txStartTransfer,
    txCompleteTransfer,
    rxArmEndpoint,
    rxReceivePacket,
    appReadRx,
  }

  val invTypeOk = all {
    cdc.lineCoding.in(LINE_CODINGS),
    cdc.pendingLineCoding == -1 or cdc.pendingLineCoding.in(LINE_CODINGS),
    cdc.controlLine.in(CTRL_LINES),
    cdc.ctrlState.in(CTRL_STATES),
    cdc.txBuf.in(BUF_VALS),
    cdc.rxBuf.in(BUF_VALS),
  }

  val invCtrlConsistency = all {
    (cdc.ctrlState == "set_lc") == (cdc.pendingLineCoding != -1),
    (cdc.ctrlState != "idle") implies cdc.active,
  }

  val invStreamConsistency = all {
    cdc.devBound == cdc.active,
    cdc.txConnected implies (cdc.active and cdc.devBound),
    cdc.rxConnected implies (cdc.active and cdc.devBound),
    cdc.txInFlight implies (cdc.txConnected and cdc.txBuf > 0),
    cdc.rxArmed implies (cdc.rxConnected and cdc.rxBuf < MAX_BUF),
    not(cdc.txConnected) implies (cdc.txBuf == 0 and not(cdc.txInFlight)),
    not(cdc.rxConnected) implies (cdc.rxBuf == 0 and not(cdc.rxArmed)),
    not(cdc.nullDevConnectError),
  }

  val invDirBinding = all {
    cdc.txBound or cdc.rxBound,
    cdc.txConnected implies cdc.txBound,
    cdc.rxConnected implies cdc.rxBound,
    not(cdc.txBound) implies (not(cdc.txConnected) and cdc.txBuf == 0 and not(cdc.txInFlight)),
    not(cdc.rxBound) implies (not(cdc.rxConnected) and cdc.rxBuf == 0 and not(cdc.rxArmed)),
    not(cdc.dirConnectError),
    not(cdc.dupStartError),
  }

  val invResetClean = all {
    not(cdc.active) implies (
      not(cdc.devBound)
        and cdc.controlLine == 0
        and not(cdc.breakActive)
        and cdc.ctrlState == "idle"
        and cdc.pendingLineCoding == -1
        and not(cdc.txConnected)
        and cdc.txBuf == 0
        and not(cdc.txInFlight)
        and not(cdc.rxConnected)
        and cdc.rxBuf == 0
        and not(cdc.rxArmed)
    ),
    not(cdc.resetDirtyError),
  }

  val invCtrlSpec = not(cdc.ctrlSpecError)
  val invNoCorruptOnFail = not(cdc.rollbackError)
  val invEncapZlp = not(cdc.zlpSuppressError)

  invariant invAll = all {
    invTypeOk,
    invCtrlConsistency,
    invStreamConsistency,
    invDirBinding,
    invResetClean,
    invCtrlSpec,
    invNoCorruptOnFail,
    invEncapZlp,
  }

  action initInductive = {
    nondet active = oneOf(Bool)
    nondet txBound = oneOf(Bool)
    nondet rxBound = oneOf(Bool)
    nondet lineCoding = oneOf(LINE_CODINGS)
    nondet pendingLineCoding = oneOf(Set(-1, 0, 1))
    nondet controlLine = oneOf(CTRL_LINES)
    nondet breakActive = oneOf(Bool)
    nondet ctrlState = oneOf(CTRL_STATES)
    nondet txConnected = oneOf(Bool)
    nondet rxConnected = oneOf(Bool)
    nondet txBuf = oneOf(BUF_VALS)
    nondet txInFlight = oneOf(Bool)
    nondet rxBuf = oneOf(BUF_VALS)
    nondet rxArmed = oneOf(Bool)
    nondet reconfigNoDup = oneOf(Bool)
    val candidate: CdcAcmState = {
      active: active,
      devBound: active,
      txBound: txBound,
      rxBound: rxBound,
      lineCoding: lineCoding,
      pendingLineCoding: pendingLineCoding,
      controlLine: controlLine,
      breakActive: breakActive,
      ctrlState: ctrlState,
      txConnected: txConnected,
      txBuf: txBuf,
      txInFlight: txInFlight,
      rxConnected: rxConnected,
      rxBuf: rxBuf,
      rxArmed: rxArmed,
      ctrlSpecError: false,
      rollbackError: false,
      resetDirtyError: false,
      nullDevConnectError: false,
      zlpSuppressError: false,
      dirConnectError: false,
      dupStartError: false,
      reconfigNoDup: reconfigNoDup,
      lastOp: "none",
    }
    all {
      candidate.txBound or candidate.rxBound,
      (candidate.ctrlState == "set_lc") == (candidate.pendingLineCoding != -1),
      (candidate.ctrlState != "idle") implies candidate.active,
      candidate.txConnected implies (candidate.active and candidate.txBound),
      candidate.rxConnected implies (candidate.active and candidate.rxBound),
      candidate.txInFlight implies (candidate.txConnected and candidate.txBuf > 0),
      candidate.rxArmed implies (candidate.rxConnected and candidate.rxBuf < MAX_BUF),
      not(candidate.txConnected) implies (candidate.txBuf == 0 and not(candidate.txInFlight)),
      not(candidate.rxConnected) implies (candidate.rxBuf == 0 and not(candidate.rxArmed)),
      not(candidate.active) implies (
        candidate.controlLine == 0
          and not(candidate.breakActive)
          and candidate.ctrlState == "idle"
          and candidate.pendingLineCoding == -1
          and not(candidate.txConnected)
          and candidate.txBuf == 0
          and not(candidate.txInFlight)
          and not(candidate.rxConnected)
          and candidate.rxBuf == 0
          and not(candidate.rxArmed)
          and not(candidate.reconfigNoDup)
      ),
      cdc' = candidate,
    }
  }

  val witnessSetLineCodingAndConnect = cdc.active and cdc.txConnected and cdc.rxConnected and cdc.lastOp == "proc_set_lc_ok"
  val witnessGetLineCoding = cdc.active and cdc.ctrlState == "idle" and cdc.lastOp == "proc_get_lc"
  val witnessControlLineDtrRts = cdc.active and cdc.controlLine == 3 and cdc.lastOp == "set_ctrl_line_ok"
  val witnessSendBreak = cdc.active and cdc.breakActive and cdc.lastOp == "send_break_ok"
  val witnessEncapCmd = cdc.active and cdc.ctrlState == "idle" and cdc.lastOp == "proc_encap_cmd_ok"
  val witnessEncapRespShort = cdc.active and cdc.ctrlState == "encap_resp" and cdc.lastOp == "prep_encap_resp_short"
  val witnessTxCompleted = cdc.active and cdc.txConnected and not(cdc.txInFlight) and cdc.lastOp == "tx_done"
  val witnessRxCompleted = cdc.active and cdc.rxConnected and cdc.lastOp == "app_read_rx"
  val witnessResetAfterBusy = not(cdc.active) and cdc.lastOp == "reset_busy"
  val witnessTxOnlyConnect = cdc.active and cdc.txBound and not(cdc.rxBound) and cdc.txConnected and not(cdc.rxConnected)
  val witnessRxOnlyConnect = cdc.active and not(cdc.txBound) and cdc.rxBound and not(cdc.txConnected) and cdc.rxConnected
  val witnessBothConnect = cdc.active and cdc.txBound and cdc.rxBound and cdc.txConnected and cdc.rxConnected
  val witnessReconfigNoDup = cdc.active and cdc.reconfigNoDup and not(cdc.dupStartError)

  temporal propTxProgress =
    (txStartTransfer.weakFair(vars) and txCompleteTransfer.weakFair(vars)) implies
      always(
        ((cdc.active and cdc.txConnected and cdc.txBuf > 0) implies
          eventually(not(cdc.active) or cdc.txInFlight or cdc.txBuf == 0))
        and ((cdc.active and cdc.txInFlight) implies
          eventually(not(cdc.active) or not(cdc.txInFlight)))
      )

  temporal propRxProgress =
    (rxArmEndpoint.weakFair(vars) and appReadRx.weakFair(vars)) implies
      always(
        ((cdc.active and cdc.rxConnected and cdc.rxBuf < MAX_BUF) implies
          eventually(not(cdc.active) or cdc.rxArmed))
        and ((cdc.active and cdc.rxConnected and cdc.rxBuf == MAX_BUF) implies
          eventually(not(cdc.active) or cdc.rxBuf < MAX_BUF))
      )

  temporal propCtrlRequestTerminates =
    ctrlProcess.weakFair(vars) implies
      always(
        (cdc.active and cdc.ctrlState != "idle") implies
          eventually(not(cdc.active) or cdc.ctrlState == "idle")
      )
}

module vsf_usbd_cdcacm {
  import vsf_usbd_cdcacm_core(MODE = "contract").*
}

module vsf_usbd_cdcacm_mut_reset_dirty {
  import vsf_usbd_cdcacm_core(MODE = "reset_dirty").*
}

module vsf_usbd_cdcacm_mut_ctrl_line_no_rollback {
  import vsf_usbd_cdcacm_core(MODE = "ctrl_line_no_rollback").*
}

module vsf_usbd_cdcacm_mut_line_coding_inplace {
  import vsf_usbd_cdcacm_core(MODE = "line_coding_inplace").*
}

module vsf_usbd_cdcacm_mut_dir_unchecked {
  import vsf_usbd_cdcacm_core(MODE = "dir_unchecked").*
}

module vsf_usbd_cdcacm_mut_encap_zlp_truncate {
  import vsf_usbd_cdcacm_core(MODE = "encap_zlp_truncate").*
}

module vsf_usbd_cdcacm_mut_connect_unbound {
  import vsf_usbd_cdcacm_core(MODE = "connect_unbound").*
}

module vsf_usbd_cdcacm_mut_connect_both_unidir {
  import vsf_usbd_cdcacm_core(MODE = "connect_both_unidir").*
}

module vsf_usbd_cdcacm_mut_cross_dir_dep {
  import vsf_usbd_cdcacm_core(MODE = "cross_dir_dep").*
}

module vsf_usbd_cdcacm_mut_dup_start_on_reconfig {
  import vsf_usbd_cdcacm_core(MODE = "dup_start_on_reconfig").*
}

module vsf_usbd_cdcacm_mut_unconfig_dtr_connect {
  import vsf_usbd_cdcacm_core(MODE = "unconfig_dtr_connect").*
}
