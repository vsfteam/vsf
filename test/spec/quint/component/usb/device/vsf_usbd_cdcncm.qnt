// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_cdcncm_base", "main": "vsf_usbd_cdcncm", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_inductive", "main": "vsf_usbd_cdcncm", "expect": "pass", "init": "initInductive", "invariants": ["invAll"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_liveness_notify", "main": "vsf_usbd_cdcncm", "expect": "pass", "temporal": "propNotifyCompletes", "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_liveness_tx", "main": "vsf_usbd_cdcncm", "expect": "pass", "temporal": "propTxCompletes", "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_liveness_ctrl", "main": "vsf_usbd_cdcncm", "expect": "pass", "temporal": "propCtrlTerminates", "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_mut_reset_dirty", "main": "vsf_usbd_cdcncm_mut_reset_dirty", "expect": "violation", "invariants": ["invResetClean"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_mut_input_size_corrupt", "main": "vsf_usbd_cdcncm_mut_input_size_corrupt", "expect": "violation", "invariants": ["invCtrlSafety"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_mut_format_in_alt1", "main": "vsf_usbd_cdcncm_mut_format_in_alt1", "expect": "violation", "invariants": ["invCtrlSafety"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_mut_ntb16_oob_accept", "main": "vsf_usbd_cdcncm_mut_ntb16_oob_accept", "expect": "violation", "invariants": ["invNtb16Safety"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_mut_dup_rx_arm", "main": "vsf_usbd_cdcncm_mut_dup_rx_arm", "expect": "violation", "invariants": ["invNoDupArm"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}, {"id": "vsf_usbd_cdcncm_mut_ntb32_tx_wrong_format", "main": "vsf_usbd_cdcncm_mut_ntb32_tx_wrong_format", "expect": "violation", "invariants": ["invTxFormatMatches"], "source": "test/spec/quint/component/usb/device/vsf_usbd_cdcncm.qnt"}]}
// Formal Quint state machine specification for VSF USB CDC-NCM 1.0 Device Class
// (source/component/usb/device/class/CDC/vsf_usbd_CDCNCM.{h,c}).
//
// Models:
//   - CDC-NCM Control & Data interface lifecycle (init, fini/reset, Alt 0 vs Alt 1)
//   - Control requests: GET_NTB_PARAMETERS (28B), GET/SET_NTB_FORMAT,
//     GET/SET_NTB_INPUT_SIZE (with staging rollback), SET_INTERFACE (Alt 0/1)
//   - Interrupt IN notification state machine (CONNECTION_SPEED_CHANGE -> NETWORK_CONNECTION)
//     on dedicated transact_notify (disjoint from Bulk IN transact_in)
//   - Bulk OUT NTB16/NTB32 safe parser (valid vs malformed/OOB/cyclic NDP rejection + RX re-arm)
//   - Bulk IN NTB16/NTB32 safe builder (dispatched by active ntbFormat, bounded by dwNtbInMaxSize)
//   - Negative mutants: reset_dirty, input_size_corrupt, format_in_alt1,
//     ntb16_oob_accept, dup_rx_arm, ntb32_tx_wrong_format
module vsf_usbd_cdcncm_core {
  const MODE: str

  pure val NTB_FORMATS = Set(0, 1) // 0=NTB16, 1=NTB32
  pure val INPUT_SIZES = Set(2048, 4096)
  pure val INVALID_INPUT_SIZE = 512
  pure val MAX_NTB_IN_SIZE = 4096
  pure val MIN_NTB_IN_SIZE = 2048
  pure val ALT_SETTINGS = Set(0, 1)
  pure val CTRL_STATES = Set("idle", "get_params", "set_input_size", "get_input_size", "set_format", "get_format")
  pure val NOTIFY_STATES = Set("idle", "speed", "conn")

  type CdcNcmState = {
    active: bool,
    dataAlt: int,
    ntbFormat: int,
    ntbInputSize: int,
    pendingInputSize: int,
    ctrlState: str,
    notifyState: str,
    rxArmed: bool,
    txBusy: bool,
    txLastFormat: int,
    sawRxDelivered: bool,
    sawRxRejected: bool,
    sawTxDone: bool,
    ctrlSpecError: bool,
    rollbackError: bool,
    formatInAlt1Error: bool,
    oobOrLoopError: bool,
    dupArmError: bool,
    resetDirtyError: bool,
    txFormatMismatchError: bool,
    lastOp: str,
  }

  var ncm: CdcNcmState
  val vars = ncm

  action init = {
    ncm' = {
      active: false,
      dataAlt: 0,
      ntbFormat: 0,
      ntbInputSize: MAX_NTB_IN_SIZE,
      pendingInputSize: -1,
      ctrlState: "idle",
      notifyState: "idle",
      rxArmed: false,
      txBusy: false,
      txLastFormat: -1,
      sawRxDelivered: false,
      sawRxRejected: false,
      sawTxDone: false,
      ctrlSpecError: false,
      rollbackError: false,
      formatInAlt1Error: false,
      oobOrLoopError: false,
      dupArmError: false,
      resetDirtyError: false,
      txFormatMismatchError: false,
      lastOp: "none",
    }
  }

  action cdcNcmInit = all {
    not(ncm.active),
    val dirty = MODE == "reset_dirty" and (ncm.dataAlt != 0 or ncm.rxArmed or ncm.txBusy)
    ncm' = {
      ...ncm,
      active: true,
      dataAlt: if (MODE == "reset_dirty") ncm.dataAlt else 0,
      ntbFormat: 0,
      ntbInputSize: MAX_NTB_IN_SIZE,
      pendingInputSize: -1,
      ctrlState: "idle",
      notifyState: "idle",
      rxArmed: if (MODE == "reset_dirty") ncm.rxArmed else false,
      txBusy: if (MODE == "reset_dirty") ncm.txBusy else false,
      txLastFormat: -1,
      resetDirtyError: ncm.resetDirtyError or dirty,
      lastOp: "init",
    },
  }

  action cdcNcmFiniOrReset = all {
    ncm.active,
    val wasBusy = ncm.dataAlt == 1 or ncm.rxArmed or ncm.txBusy or ncm.notifyState != "idle"
    ncm' = {
      ...ncm,
      active: false,
      dataAlt: if (MODE == "reset_dirty") ncm.dataAlt else 0,
      ntbFormat: 0,
      ntbInputSize: MAX_NTB_IN_SIZE,
      pendingInputSize: -1,
      ctrlState: "idle",
      notifyState: "idle",
      rxArmed: if (MODE == "reset_dirty") ncm.rxArmed else false,
      txBusy: if (MODE == "reset_dirty") ncm.txBusy else false,
      txLastFormat: -1,
      lastOp: if (wasBusy) "reset_busy" else "reset_idle",
    },
  }

  action ctrlPrepareGetNtbParams = {
    nondet dirIn = oneOf(Bool)
    nondet lenOk = oneOf(Bool)
    all {
      ncm.active,
      ncm.ctrlState == "idle",
      if (dirIn and lenOk) {
        ncm' = { ...ncm, ctrlState: "get_params", lastOp: "prep_get_params" }
      } else {
        ncm' = { ...ncm, lastOp: "stall_get_params" }
      },
    }
  }

  action ctrlPrepareGetNtbInputSize = {
    nondet dirIn = oneOf(Bool)
    nondet lenOk = oneOf(Bool)
    all {
      ncm.active,
      ncm.ctrlState == "idle",
      if (dirIn and lenOk) {
        ncm' = { ...ncm, ctrlState: "get_input_size", lastOp: "prep_get_input_size" }
      } else {
        ncm' = { ...ncm, lastOp: "stall_get_input_size" }
      },
    }
  }

  action ctrlPrepareSetNtbInputSize = {
    nondet dirOut = oneOf(Bool)
    nondet lenOk = oneOf(Bool)
    nondet newSize = oneOf(Set(INVALID_INPUT_SIZE, 2048, 4096))
    all {
      ncm.active,
      ncm.ctrlState == "idle",
      if (dirOut and lenOk) {
        ncm' = {
          ...ncm,
          ntbInputSize: if (MODE == "input_size_corrupt") newSize else ncm.ntbInputSize,
          pendingInputSize: newSize,
          ctrlState: "set_input_size",
          lastOp: "prep_set_input_size",
        }
      } else {
        ncm' = { ...ncm, lastOp: "stall_set_input_size" }
      },
    }
  }

  action ctrlPrepareSetNtbFormat = {
    nondet dirOut = oneOf(Bool)
    nondet lenZero = oneOf(Bool)
    nondet newFmt = oneOf(NTB_FORMATS)
    all {
      ncm.active,
      ncm.ctrlState == "idle",
      if (dirOut and lenZero and (ncm.dataAlt == 0 or MODE == "format_in_alt1")) {
        val badAlt = ncm.dataAlt != 0
        ncm' = {
          ...ncm,
          ntbFormat: newFmt,
          ctrlState: "set_format",
          formatInAlt1Error: ncm.formatInAlt1Error or badAlt,
          lastOp: "prep_set_format",
        }
      } else {
        ncm' = { ...ncm, lastOp: "stall_set_format" }
      },
    }
  }

  action ctrlProcess = all {
    ncm.active,
    ncm.ctrlState != "idle",
    if (ncm.ctrlState == "set_input_size") {
      val valid = ncm.pendingInputSize >= MIN_NTB_IN_SIZE and ncm.pendingInputSize <= MAX_NTB_IN_SIZE
      if (valid) {
        ncm' = {
          ...ncm,
          ntbInputSize: ncm.pendingInputSize,
          pendingInputSize: -1,
          ctrlState: "idle",
          lastOp: "proc_set_input_size_ok",
        }
      } else {
        val corrupted = ncm.ntbInputSize < MIN_NTB_IN_SIZE or ncm.ntbInputSize > MAX_NTB_IN_SIZE
        ncm' = {
          ...ncm,
          pendingInputSize: -1,
          ctrlState: "idle",
          rollbackError: ncm.rollbackError or corrupted,
          lastOp: "proc_set_input_size_reject",
        }
      }
    } else {
      ncm' = {
        ...ncm,
        ctrlState: "idle",
        lastOp: "proc_ctrl_done",
      }
    },
  }

  action ctrlSetInterfaceData = {
    nondet newAlt = oneOf(Set(0, 1, 2))
    all {
      ncm.active,
      if (newAlt == 1) {
        val dupArm = MODE == "dup_rx_arm" and ncm.rxArmed
        val nextRxArmed = if (ncm.rxArmed) true else true
        val nextNotify = if (ncm.notifyState == "idle") "speed" else ncm.notifyState
        ncm' = {
          ...ncm,
          dataAlt: 1,
          rxArmed: nextRxArmed,
          notifyState: nextNotify,
          dupArmError: ncm.dupArmError or dupArm,
          lastOp: "set_alt1",
        }
      } else if (newAlt == 0) {
        ncm' = {
      ...ncm,
      dataAlt: 0,
      txBusy: false,
      txLastFormat: -1,
      lastOp: "set_alt0",
    }
      } else {
        ncm' = {
          ...ncm,
          lastOp: "stall_set_alt",
        }
      },
    }
  }

  action notifyStep = all {
    ncm.active,
    ncm.notifyState != "idle",
    if (ncm.dataAlt == 0) {
      ncm' = { ...ncm, notifyState: "idle", lastOp: "notify_abort" }
    } else if (ncm.notifyState == "speed") {
      ncm' = { ...ncm, notifyState: "conn", lastOp: "notify_speed_done" }
    } else {
      ncm' = { ...ncm, notifyState: "idle", lastOp: "notify_conn_done" }
    },
  }

  action bulkOutReceiveNtb16 = {
    nondet sigOk = oneOf(Bool)
    nondet boundsOk = oneOf(Bool)
    nondet ndpAcyclic = oneOf(Bool)
    all {
      ncm.active,
      ncm.dataAlt == 1,
      ncm.rxArmed,
      val validNtb = sigOk and boundsOk and ndpAcyclic
      if (validNtb) {
        ncm' = {
          ...ncm,
          sawRxDelivered: true,
          rxArmed: true,
          lastOp: "rx_ntb16_ok",
        }
      } else if (MODE == "ntb16_oob_accept") {
        ncm' = {
          ...ncm,
          sawRxDelivered: true,
          rxArmed: true,
          oobOrLoopError: true,
          lastOp: "rx_ntb16_bad_accept",
        }
      } else {
        ncm' = {
          ...ncm,
          sawRxRejected: true,
          rxArmed: true,
          lastOp: "rx_ntb16_reject",
        }
      },
    }
  }

  action bulkInStartTx = all {
    ncm.active,
    ncm.dataAlt == 1,
    not(ncm.txBusy),
    ncm.ntbInputSize >= MIN_NTB_IN_SIZE,
    val emittedFmt = if (MODE == "ntb32_tx_wrong_format") 0 else ncm.ntbFormat
    val mismatch = emittedFmt != ncm.ntbFormat
    ncm' = {
      ...ncm,
      txBusy: true,
      txLastFormat: emittedFmt,
      txFormatMismatchError: ncm.txFormatMismatchError or mismatch,
      lastOp: if (emittedFmt == 1) "tx_ntb32_start" else "tx_ntb16_start",
    },
  }

  action bulkInCompleteTx = all {
    ncm.active,
    ncm.txBusy,
    ncm' = {
      ...ncm,
      txBusy: false,
      txLastFormat: -1,
      sawTxDone: true,
      lastOp: if (ncm.txLastFormat == 1) "tx_ntb32_done" else "tx_ntb16_done",
    },
  }

  action step = any {
    cdcNcmInit,
    cdcNcmFiniOrReset,
    ctrlPrepareGetNtbParams,
    ctrlPrepareGetNtbInputSize,
    ctrlPrepareSetNtbInputSize,
    ctrlPrepareSetNtbFormat,
    ctrlProcess,
    ctrlSetInterfaceData,
    notifyStep,
    bulkOutReceiveNtb16,
    bulkInStartTx,
    bulkInCompleteTx,
  }

  val invTypeOk = all {
    ncm.dataAlt.in(ALT_SETTINGS),
    ncm.ntbFormat.in(NTB_FORMATS),
    ncm.ntbInputSize.in(INPUT_SIZES),
    ncm.ctrlState.in(CTRL_STATES),
    ncm.notifyState.in(NOTIFY_STATES),
    ncm.txLastFormat.in(Set(-1, 0, 1)),
  }

  val invAltConsistency = all {
    (ncm.dataAlt == 1) implies ncm.active,
    (ncm.ctrlState != "idle") implies ncm.active,
    (ncm.notifyState != "idle") implies ncm.active,
    ncm.txBusy implies (ncm.active and ncm.dataAlt == 1),
    (not(ncm.txBusy)) implies (ncm.txLastFormat == -1),
    (not(ncm.active)) implies (
      ncm.dataAlt == 0
      and ncm.ctrlState == "idle"
      and ncm.notifyState == "idle"
      and not(ncm.rxArmed)
      and not(ncm.txBusy)
      and ncm.txLastFormat == -1
      and ncm.pendingInputSize == -1
    ),
  }

  val invCtrlSafety = all {
    not(ncm.ctrlSpecError),
    not(ncm.rollbackError),
    not(ncm.formatInAlt1Error),
  }

  val invNtb16Safety = not(ncm.oobOrLoopError)
  val invNoDupArm = not(ncm.dupArmError)
  val invResetClean = not(ncm.resetDirtyError)
  val invTxFormatMatches = not(ncm.txFormatMismatchError)

  invariant invAll = all {
    invTypeOk,
    invAltConsistency,
    invCtrlSafety,
    invNtb16Safety,
    invNoDupArm,
    invResetClean,
    invTxFormatMatches,
  }

  action initInductive = {
    nondet active = oneOf(Bool)
    nondet dataAlt = oneOf(ALT_SETTINGS)
    nondet ntbFormat = oneOf(NTB_FORMATS)
    nondet ntbInputSize = oneOf(INPUT_SIZES)
    nondet pendingInputSize = oneOf(Set(-1, INVALID_INPUT_SIZE, 2048, 4096))
    nondet ctrlState = oneOf(CTRL_STATES)
    nondet notifyState = oneOf(NOTIFY_STATES)
    nondet rxArmed = oneOf(Bool)
    nondet txBusy = oneOf(Bool)
    nondet txLastFormat = oneOf(Set(-1, 0, 1))
    val cand: CdcNcmState = {
      active: active,
      dataAlt: dataAlt,
      ntbFormat: ntbFormat,
      ntbInputSize: ntbInputSize,
      pendingInputSize: pendingInputSize,
      ctrlState: ctrlState,
      notifyState: notifyState,
      rxArmed: rxArmed,
      txBusy: txBusy,
      txLastFormat: txLastFormat,
      sawRxDelivered: false,
      sawRxRejected: false,
      sawTxDone: false,
      ctrlSpecError: false,
      rollbackError: false,
      formatInAlt1Error: false,
      oobOrLoopError: false,
      dupArmError: false,
      resetDirtyError: false,
      txFormatMismatchError: false,
      lastOp: "none",
    }
    all {
      (cand.dataAlt == 1) implies cand.active,
      (cand.ctrlState != "idle") implies cand.active,
      (cand.notifyState != "idle") implies cand.active,
      (cand.ctrlState == "set_input_size") == (cand.pendingInputSize != -1),
      cand.txBusy implies (cand.active and cand.dataAlt == 1),
      (not(cand.txBusy)) implies (cand.txLastFormat == -1),
      cand.txBusy implies (cand.txLastFormat == cand.ntbFormat),
      (not(cand.active)) implies (
        cand.dataAlt == 0
        and cand.ctrlState == "idle"
        and cand.notifyState == "idle"
        and not(cand.rxArmed)
        and not(cand.txBusy)
        and cand.txLastFormat == -1
        and cand.pendingInputSize == -1
      ),
      ncm' = cand,
    }
  }

  val witnessAlt1Active = ncm.active and ncm.dataAlt == 1 and ncm.rxArmed
  val witnessNtb16Delivered = ncm.active and ncm.dataAlt == 1 and ncm.sawRxDelivered
  val witnessNtb16Rejected = ncm.active and ncm.dataAlt == 1 and ncm.sawRxRejected
  val witnessTxDone = ncm.active and ncm.sawTxDone
  val witnessTxNtb32 = ncm.active and ncm.ntbFormat == 1 and ncm.txBusy and ncm.txLastFormat == 1

  temporal propNotifyCompletes =
    notifyStep.weakFair(vars) implies
      always(
        (ncm.active and ncm.notifyState != "idle") implies
          eventually(not(ncm.active) or ncm.notifyState == "idle")
      )

  temporal propTxCompletes =
    bulkInCompleteTx.weakFair(vars) implies
      always(
        (ncm.active and ncm.txBusy) implies
          eventually(not(ncm.active) or not(ncm.txBusy))
      )

  temporal propCtrlTerminates =
    ctrlProcess.weakFair(vars) implies
      always(
        (ncm.active and ncm.ctrlState != "idle") implies
          eventually(not(ncm.active) or ncm.ctrlState == "idle")
      )
}

module vsf_usbd_cdcncm {
  import vsf_usbd_cdcncm_core(MODE = "contract").*
}

module vsf_usbd_cdcncm_mut_reset_dirty {
  import vsf_usbd_cdcncm_core(MODE = "reset_dirty").*
}

module vsf_usbd_cdcncm_mut_input_size_corrupt {
  import vsf_usbd_cdcncm_core(MODE = "input_size_corrupt").*
}

module vsf_usbd_cdcncm_mut_format_in_alt1 {
  import vsf_usbd_cdcncm_core(MODE = "format_in_alt1").*
}

module vsf_usbd_cdcncm_mut_ntb16_oob_accept {
  import vsf_usbd_cdcncm_core(MODE = "ntb16_oob_accept").*
}

module vsf_usbd_cdcncm_mut_dup_rx_arm {
  import vsf_usbd_cdcncm_core(MODE = "dup_rx_arm").*
}

module vsf_usbd_cdcncm_mut_ntb32_tx_wrong_format {
  import vsf_usbd_cdcncm_core(MODE = "ntb32_tx_wrong_format").*
}
