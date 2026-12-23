// @quint-json {"repo": "vsf", "suite": "component", "skip": [], "entries": [{"id": "vsf_usbd_uvc_contract", "main": "vsf_usbd_uvc", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}, {"id": "vsf_usbd_uvc_mut_size4_ptr", "main": "vsf_usbd_uvc_mut_size4_ptr", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}, {"id": "vsf_usbd_uvc_mut_unknown_get_ok", "main": "vsf_usbd_uvc_mut_unknown_get_ok", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}, {"id": "vsf_usbd_uvc_mut_reset_dirty", "main": "vsf_usbd_uvc_mut_reset_dirty", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}, {"id": "vsf_usbd_uvc_mut_vs_init_null_dev", "main": "vsf_usbd_uvc_mut_vs_init_null_dev", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}, {"id": "vsf_usbd_uvc_mut_send_overlap", "main": "vsf_usbd_uvc_mut_send_overlap", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}, {"id": "vsf_usbd_uvc_mut_send_fail_wedge", "main": "vsf_usbd_uvc_mut_send_fail_wedge", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbd_uvc"}]}
module vsf_usbd_uvc_core {
  const MODE: str

  pure val CTRL_SEL = Set(1, 2, 3)
  pure val CTRL_SIZES = Set(2, 4, 26)
  pure val REQ_TYPES = Set("get_cur", "get_min", "get_max", "get_def", "get_len", "get_res", "get_info", "get_unknown", "set_cur", "set_invalid")

  type UvcState = {
    active: bool,
    devBound: bool,
    probeDone: bool,
    commitDone: bool,
    altSetting: int,
    streamRunning: bool,
    ctrlState: str,
    ctrlSel: int,
    ctrlReq: str,
    ctrlSize: int,
    curVal: int,
    onSetCount: int,
    txInFlight: bool,
    framesSent: int,
    size4PtrErr: bool,
    unknownGetErr: bool,
    resetDirtyErr: bool,
    nullDevErr: bool,
    txOverlapErr: bool,
    sendFailWedge: bool,
    lastOp: str,
  }

  var uvc: UvcState
  val vars = uvc

  action init = {
    uvc' = {
      active: false,
      devBound: false,
      probeDone: false,
      commitDone: false,
      altSetting: 0,
      streamRunning: false,
      ctrlState: "idle",
      ctrlSel: 0,
      ctrlReq: "none",
      ctrlSize: 0,
      curVal: 0,
      onSetCount: 0,
      txInFlight: false,
      framesSent: 0,
      size4PtrErr: false,
      unknownGetErr: false,
      resetDirtyErr: false,
      nullDevErr: false,
      txOverlapErr: false,
      sendFailWedge: false,
      lastOp: "none",
    }
  }

  action uvcInit = {
    nondet vcAndVs = oneOf(Bool)
    all {
      not(uvc.active),
      val dirty = uvc.streamRunning or uvc.txInFlight or uvc.altSetting != 0 or uvc.ctrlState != "idle"
      val bound = if (MODE == "vs_init_null_dev" and not(vcAndVs)) false else true
      uvc' = {
        ...uvc,
        active: true,
        devBound: bound,
        probeDone: false,
        commitDone: false,
        altSetting: if (MODE == "reset_dirty") uvc.altSetting else 0,
        streamRunning: if (MODE == "reset_dirty") uvc.streamRunning else false,
        ctrlState: "idle",
        ctrlSel: 0,
        ctrlReq: "none",
        ctrlSize: 0,
        curVal: 0,
        onSetCount: 0,
        txInFlight: if (MODE == "reset_dirty") uvc.txInFlight else false,
        framesSent: 0,
        resetDirtyErr: uvc.resetDirtyErr or (MODE == "reset_dirty" and dirty),
        lastOp: "init",
      },
    }
  }

  action uvcReset = all {
    uvc.active,
    val wasBusy = uvc.streamRunning or uvc.txInFlight or uvc.ctrlState != "idle"
    uvc' = {
      ...uvc,
      active: false,
      devBound: false,
      probeDone: false,
      commitDone: false,
      altSetting: if (MODE == "reset_dirty") uvc.altSetting else 0,
      streamRunning: if (MODE == "reset_dirty") uvc.streamRunning else false,
      ctrlState: "idle",
      ctrlSel: 0,
      ctrlReq: "none",
      ctrlSize: 0,
      txInFlight: if (MODE == "reset_dirty") uvc.txInFlight else false,
      lastOp: if (wasBusy) "reset_busy" else "reset_idle",
    },
  }

  action ctrlPrepare = {
    nondet sel = oneOf(CTRL_SEL)
    nondet req = oneOf(REQ_TYPES)
    val sz = if (sel == 1 or sel == 2) 26 else 4
    all {
      uvc.active,
      uvc.ctrlState == "idle",
      val isUnsupported = req == "get_res" or req == "get_info" or req == "set_invalid"
      val isUnknownGet = req == "get_unknown"
      val usesValue = req == "get_cur" or req == "get_min" or req == "get_max" or req == "get_def" or req == "set_cur"
      val hitSize4Ptr = (MODE == "size4_ptr") and (sz == 4) and usesValue
      val hitUnknownOk = (MODE == "unknown_get_ok") and isUnknownGet
      if (isUnsupported or (isUnknownGet and not(hitUnknownOk))) {
        uvc' = {
          ...uvc,
          lastOp: "ctrl_stall",
        }
      } else {
        uvc' = {
          ...uvc,
          ctrlState: "pending",
          ctrlSel: sel,
          ctrlReq: req,
          ctrlSize: sz,
          size4PtrErr: uvc.size4PtrErr or hitSize4Ptr,
          unknownGetErr: uvc.unknownGetErr or hitUnknownOk,
          lastOp: "ctrl_prep",
        }
      }
    }
  }

  action ctrlProcess = all {
    uvc.active,
    uvc.ctrlState == "pending",
    val isSet = uvc.ctrlReq == "set_cur"
    val nextProbe = uvc.probeDone or (isSet and uvc.ctrlSel == 1)
    val nextCommit = uvc.commitDone or (isSet and uvc.ctrlSel == 2 and uvc.probeDone)
    uvc' = {
      ...uvc,
      ctrlState: "idle",
      ctrlSel: 0,
      ctrlReq: "none",
      ctrlSize: 0,
      probeDone: nextProbe,
      commitDone: nextCommit,
      curVal: if (isSet) 1 else uvc.curVal,
      onSetCount: if (isSet and uvc.onSetCount < 2) uvc.onSetCount + 1 else uvc.onSetCount,
      lastOp: if (isSet) "ctrl_set_done" else "ctrl_get_done",
    },
  }

  action setInterface = {
    nondet alt = oneOf(Set(0, 1))
    all {
      uvc.active,
      uvc.ctrlState == "idle",
      uvc.altSetting != alt,
      if (alt == 1) {
        all {
          uvc.commitDone,
          uvc' = {
            ...uvc,
            altSetting: 1,
            streamRunning: true,
            lastOp: "alt_start",
          },
        }
      } else {
        uvc' = {
          ...uvc,
          altSetting: 0,
          streamRunning: false,
          txInFlight: false,
          lastOp: "alt_stop",
        }
      }
    }
  }

  action sendPacket = {
    nondet epSendOk = oneOf(Bool)
    all {
      uvc.active,
      uvc.streamRunning,
      if (MODE == "send_overlap") {
        uvc' = {
          ...uvc,
          txInFlight: true,
          txOverlapErr: uvc.txOverlapErr or uvc.txInFlight,
          nullDevErr: uvc.nullDevErr or not(uvc.devBound),
          lastOp: "send_pkt",
        }
      } else {
        all {
          not(uvc.txInFlight),
          if (not(uvc.devBound)) {
            uvc' = {
              ...uvc,
              txInFlight: false,
              nullDevErr: true,
              lastOp: "send_pkt_null_dev",
            }
          } else if (epSendOk) {
            uvc' = {
              ...uvc,
              txInFlight: true,
              lastOp: "send_pkt",
            }
          } else if (MODE == "send_fail_wedge") {
            uvc' = {
              ...uvc,
              txInFlight: true,
              sendFailWedge: true,
              lastOp: "send_pkt_fail_wedge",
            }
          } else {
            uvc' = {
              ...uvc,
              txInFlight: false,
              lastOp: "send_pkt_fail_clear",
            }
          },
        }
      },
    }
  }

  action sendComplete = all {
    uvc.active,
    uvc.txInFlight,
    uvc' = {
      ...uvc,
      txInFlight: false,
      framesSent: if (uvc.framesSent < 2) uvc.framesSent + 1 else uvc.framesSent,
      lastOp: "send_done",
    },
  }

  action step = any {
    uvcInit,
    uvcReset,
    ctrlPrepare,
    ctrlProcess,
    setInterface,
    sendPacket,
    sendComplete,
  }

  val invNoErrors =
    not(uvc.size4PtrErr)
      and not(uvc.unknownGetErr)
      and not(uvc.resetDirtyErr)
      and not(uvc.nullDevErr)
      and not(uvc.txOverlapErr)
      and not(uvc.sendFailWedge)

  val invInactiveClean =
    not(uvc.active) implies (
      not(uvc.devBound)
        and not(uvc.streamRunning)
        and not(uvc.txInFlight)
        and uvc.altSetting == 0
        and uvc.ctrlState == "idle"
    )

  val invStreamRequiresAlt =
    uvc.streamRunning implies (uvc.active and uvc.altSetting == 1 and uvc.commitDone)

  val invTxRequiresStream =
    uvc.txInFlight implies (uvc.active and uvc.streamRunning and uvc.devBound)

  val invCommitRequiresProbe =
    uvc.commitDone implies uvc.probeDone

  val invAll =
    invNoErrors
      and invInactiveClean
      and invStreamRequiresAlt
      and invTxRequiresStream
      and invCommitRequiresProbe

  val witnessFrameSent = uvc.active and uvc.framesSent >= 1 and uvc.lastOp == "send_done"
  val witnessResetBusy = not(uvc.active) and uvc.lastOp == "reset_busy"

  temporal propCtrlTerminates =
    ctrlProcess.weakFair(vars) implies
      always(
        (uvc.active and uvc.ctrlState == "pending") implies
          eventually(not(uvc.active) or uvc.ctrlState == "idle")
      )

  temporal propFrameTransferProgress =
    sendComplete.weakFair(vars) implies
      always(
        (uvc.active and uvc.txInFlight) implies
          eventually(not(uvc.active) or not(uvc.streamRunning) or not(uvc.txInFlight))
      )
}

module vsf_usbd_uvc {
  import vsf_usbd_uvc_core(MODE = "contract").*
}

module vsf_usbd_uvc_mut_size4_ptr {
  import vsf_usbd_uvc_core(MODE = "size4_ptr").*
}

module vsf_usbd_uvc_mut_unknown_get_ok {
  import vsf_usbd_uvc_core(MODE = "unknown_get_ok").*
}

module vsf_usbd_uvc_mut_reset_dirty {
  import vsf_usbd_uvc_core(MODE = "reset_dirty").*
}

module vsf_usbd_uvc_mut_vs_init_null_dev {
  import vsf_usbd_uvc_core(MODE = "vs_init_null_dev").*
}

module vsf_usbd_uvc_mut_send_overlap {
  import vsf_usbd_uvc_core(MODE = "send_overlap").*
}

module vsf_usbd_uvc_mut_send_fail_wedge {
  import vsf_usbd_uvc_core(MODE = "send_fail_wedge").*
}
