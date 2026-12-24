// @quint-json {"repo": "vsf", "suite": "shell", "skip": ["vsf_linux_core_devs_mut_urb_destroy_leak", "vsf_linux_core_devs_mut_submit_fail_stuck", "vsf_linux_core_devs_mut_snd_card_leak", "vsf_linux_core_devs_mut_pcm_stale_bytes", "vsf_linux_core_devs_mut_mouse_btn_drop"], "entries": [{"id": "vsf_linux_core_devs_contract", "main": "vsf_linux_core_devs", "expect": "pass", "invariants": ["invAll"], "source": "vsf_linux_core_devs", "smoke": true}, {"id": "vsf_linux_core_devs_mut_drv_dereg_uaf", "main": "vsf_linux_core_devs_mut_drv_dereg_uaf", "expect": "violation", "invariants": ["invAll"], "source": "vsf_linux_core_devs", "smoke": true}]}
module vsf_linux_core_devs_core {
  const MODE: str

  type CoreDevsState = {
    usbDrvRegistered: bool,
    usbDrvInList: bool,
    usbDrvAlive: bool,
    usbUrbAlloc: bool,
    usbUrbRef: int,
    usbUrbSubmitted: bool,
    usbUrbAnchored: bool,
    usbKillWaiting: bool,
    sndCardAlive: bool,
    pcmBufAlloc: bool,
    pcmBufBytes: int,
    inputDevAlive: bool,
    inputRegistered: bool,
    inputAbsInit: bool,
    mouseBtnPending: bool,
    mouseBtnDelivered: bool,
    wifiHwAlive: bool,
    ledRegistered: bool,
    hidProbed: bool,
    drvUafErr: bool,
    urbLeakErr: bool,
    submitFailStuckErr: bool,
    sndLeakErr: bool,
    pcmStaleBytesErr: bool,
    mouseDropErr: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
    lastOp: str,
  }

  var st: CoreDevsState
  val vars = st

  action init = {
    st' = {
      usbDrvRegistered: false,
      usbDrvInList: false,
      usbDrvAlive: false,
      usbUrbAlloc: false,
      usbUrbRef: 0,
      usbUrbSubmitted: false,
      usbUrbAnchored: false,
      usbKillWaiting: false,
      sndCardAlive: false,
      pcmBufAlloc: false,
      pcmBufBytes: 0,
      inputDevAlive: false,
      inputRegistered: false,
      inputAbsInit: false,
      mouseBtnPending: false,
      mouseBtnDelivered: false,
      wifiHwAlive: false,
      ledRegistered: false,
      hidProbed: false,
      drvUafErr: false,
      urbLeakErr: false,
      submitFailStuckErr: false,
      sndLeakErr: false,
      pcmStaleBytesErr: false,
      mouseDropErr: false,
      negRejectSeen: false,
      negDomainOk: true,
      lastOp: "none",
    }
  }

  action usbRegDrv = all {
    not(st.usbDrvRegistered),
    not(st.usbDrvAlive),
    st' = {
      ...st,
      usbDrvRegistered: true,
      usbDrvInList: true,
      usbDrvAlive: true,
      lastOp: "usb_reg",
    },
  }

  action usbDeregDrv = all {
    st.usbDrvRegistered or st.usbDrvInList,
    val uaf = st.usbDrvInList and not(st.usbDrvAlive)
    val keepLinked = MODE == "drv_dereg_uaf"
    st' = {
      ...st,
      usbDrvRegistered: false,
      usbDrvInList: if (keepLinked) st.usbDrvInList else false,
      usbDrvAlive: false,
      drvUafErr: st.drvUafErr or uaf,
      lastOp: "usb_dereg",
    },
  }

  action usbAllocUrb = all {
    not(st.usbUrbAlloc),
    st.usbUrbRef == 0,
    st' = {
      ...st,
      usbUrbAlloc: true,
      usbUrbRef: 1,
      usbUrbSubmitted: false,
      usbUrbAnchored: false,
      usbKillWaiting: false,
      lastOp: "urb_alloc",
    },
  }

  action usbAnchorUrb = all {
    st.usbUrbAlloc,
    not(st.usbUrbAnchored),
    st.usbUrbRef >= 1,
    st' = {
      ...st,
      usbUrbAnchored: true,
      usbUrbRef: st.usbUrbRef + 1,
      lastOp: "urb_anchor",
    },
  }

  action usbSubmitUrb = {
    nondet ok = oneOf(Bool)
    all {
      st.usbUrbAlloc,
      not(st.usbUrbSubmitted),
      not(st.usbKillWaiting),
      if (ok) {
        st' = {
          ...st,
          usbUrbSubmitted: true,
          lastOp: "urb_submit_ok",
        }
      } else {
        val stuck = MODE == "submit_fail_stuck"
        st' = {
          ...st,
          usbUrbSubmitted: stuck,
          submitFailStuckErr: st.submitFailStuckErr or stuck,
          lastOp: "urb_submit_fail",
        }
      }
    }
  }

  action usbKillUrb = all {
    st.usbUrbAlloc,
    st.usbUrbSubmitted,
    not(st.usbKillWaiting),
    st' = {
      ...st,
      usbKillWaiting: true,
      lastOp: "urb_kill",
    },
  }

  action usbDoneWork = all {
    st.usbUrbAlloc,
    st.usbUrbSubmitted,
    not(st.submitFailStuckErr),
    val nextRef = if (st.usbUrbAnchored) st.usbUrbRef - 1 else st.usbUrbRef
    val leak = (MODE == "urb_destroy_leak") and (nextRef == 0)
    st' = {
      ...st,
      usbUrbSubmitted: false,
      usbUrbAnchored: false,
      usbKillWaiting: false,
      usbUrbRef: nextRef,
      usbUrbAlloc: if (nextRef == 0) leak else true,
      urbLeakErr: st.urbLeakErr or leak,
      lastOp: "urb_done",
    },
  }

  action usbFreeUrb = all {
    st.usbUrbAlloc,
    not(st.usbUrbSubmitted),
    not(st.usbUrbAnchored),
    st.usbUrbRef == 1,
    val leak = MODE == "urb_destroy_leak"
    st' = {
      ...st,
      usbUrbRef: 0,
      usbUrbAlloc: leak,
      urbLeakErr: st.urbLeakErr or leak,
      lastOp: "urb_free",
    },
  }

  action sndCardNew = all {
    not(st.sndCardAlive),
    st' = {
      ...st,
      sndCardAlive: true,
      pcmBufAlloc: false,
      pcmBufBytes: 0,
      lastOp: "snd_new",
    },
  }

  action sndPcmAllocBuf = all {
    st.sndCardAlive,
    not(st.pcmBufAlloc),
    st' = {
      ...st,
      pcmBufAlloc: true,
      pcmBufBytes: 64,
      lastOp: "pcm_alloc",
    },
  }

  action sndPcmFreeBuf = all {
    st.sndCardAlive,
    st.pcmBufAlloc,
    val stale = MODE == "pcm_stale_bytes"
    st' = {
      ...st,
      pcmBufAlloc: false,
      pcmBufBytes: if (stale) st.pcmBufBytes else 0,
      pcmStaleBytesErr: st.pcmStaleBytesErr or stale,
      lastOp: "pcm_free",
    },
  }

  action sndCardFree = all {
    st.sndCardAlive,
    not(st.pcmBufAlloc),
    val leak = MODE == "snd_card_leak"
    st' = {
      ...st,
      sndCardAlive: leak,
      sndLeakErr: st.sndLeakErr or leak,
      lastOp: "snd_free",
    },
  }

  action inputLifecycle = {
    nondet act = oneOf(Set("alloc", "reg", "mouse_btn", "unreg_free"))
    if (act == "alloc") {
      all {
        not(st.inputDevAlive),
        st' = {
          ...st,
          inputDevAlive: true,
          inputRegistered: false,
          inputAbsInit: true,
          mouseBtnPending: false,
          mouseBtnDelivered: false,
          lastOp: "input_alloc",
        },
      }
    } else if (act == "reg") {
      all {
        st.inputDevAlive,
        not(st.inputRegistered),
        st' = {
          ...st,
          inputRegistered: true,
          lastOp: "input_reg",
        },
      }
    } else if (act == "mouse_btn") {
      all {
        st.inputDevAlive,
        st.inputRegistered,
        val drop = MODE == "mouse_btn_drop"
        st' = {
          ...st,
          mouseBtnPending: false,
          mouseBtnDelivered: not(drop),
          mouseDropErr: st.mouseDropErr or drop,
          lastOp: "input_mouse_btn",
        },
      }
    } else {
      all {
        st.inputDevAlive,
        st' = {
          ...st,
          inputDevAlive: false,
          inputRegistered: false,
          inputAbsInit: false,
          mouseBtnPending: false,
          mouseBtnDelivered: false,
          lastOp: "input_free",
        },
      }
    }
  }

  action auxSubsysStep = {
    nondet which = oneOf(Set("wifi", "led", "hid"))
    if (which == "wifi") {
      st' = { ...st, wifiHwAlive: not(st.wifiHwAlive), lastOp: "wifi_toggle" }
    } else if (which == "led") {
      st' = { ...st, ledRegistered: not(st.ledRegistered), lastOp: "led_toggle" }
    } else {
      st' = { ...st, hidProbed: not(st.hidProbed), lastOp: "hid_toggle" }
    }
  }

  action negInvalidDevFd = all {
    not(st.usbUrbAlloc) or not(st.sndCardAlive) or not(st.inputDevAlive),
    st' = { ...st,
      negRejectSeen: true,
      negDomainOk: st.negDomainOk and (not(st.usbUrbAlloc) or not(st.sndCardAlive) or not(st.inputDevAlive)),
    },
  }

  action negOobIoctl = {
    nondet cmd = oneOf(Set(-1, 99))
    val oob = cmd < 0 or cmd >= 16
    all {
      oob,
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and oob,
      },
    }
  }

  action step = any {
    usbRegDrv,
    usbDeregDrv,
    usbAllocUrb,
    usbAnchorUrb,
    usbSubmitUrb,
    usbKillUrb,
    usbDoneWork,
    usbFreeUrb,
    sndCardNew,
    sndPcmAllocBuf,
    sndPcmFreeBuf,
    sndCardFree,
    inputLifecycle,
    auxSubsysStep,
    negInvalidDevFd,
    negOobIoctl,
  }

  val invNoErrors =
    not(st.drvUafErr)
      and not(st.urbLeakErr)
      and not(st.submitFailStuckErr)
      and not(st.sndLeakErr)
      and not(st.pcmStaleBytesErr)
      and not(st.mouseDropErr)

  val invDrvListConsistent =
    st.usbDrvInList implies st.usbDrvAlive

  val invUrbRefConsistent =
    (st.usbUrbRef == 0) implies not(st.usbUrbAlloc)

  val invPcmBytesConsistent =
    not(st.pcmBufAlloc) implies (st.pcmBufBytes == 0)

  val invKillRequiresSubmitted =
    st.usbKillWaiting implies st.usbUrbSubmitted

  val invAll =
    invNoErrors
      and invDrvListConsistent
      and invUrbRefConsistent
      and invPcmBytesConsistent
      and invKillRequiresSubmitted
      and st.negDomainOk

  val witnessAllSubsystems =
    st.usbDrvRegistered and st.sndCardAlive and st.inputRegistered and st.wifiHwAlive and st.ledRegistered and st.hidProbed

  temporal propSubmittedCompletes =
    usbDoneWork.weakFair(vars) implies
      always(
        st.usbUrbSubmitted implies eventually(not(st.usbUrbSubmitted))
      )

  temporal propKillUnblocks =
    usbDoneWork.weakFair(vars) implies
      always(
        st.usbKillWaiting implies eventually(not(st.usbKillWaiting))
      )
}

module vsf_linux_core_devs {
  import vsf_linux_core_devs_core(MODE = "contract").*
}

module vsf_linux_core_devs_mut_drv_dereg_uaf {
  import vsf_linux_core_devs_core(MODE = "drv_dereg_uaf").*
}

module vsf_linux_core_devs_mut_urb_destroy_leak {
  import vsf_linux_core_devs_core(MODE = "urb_destroy_leak").*
}

module vsf_linux_core_devs_mut_submit_fail_stuck {
  import vsf_linux_core_devs_core(MODE = "submit_fail_stuck").*
}

module vsf_linux_core_devs_mut_snd_card_leak {
  import vsf_linux_core_devs_core(MODE = "snd_card_leak").*
}

module vsf_linux_core_devs_mut_pcm_stale_bytes {
  import vsf_linux_core_devs_core(MODE = "pcm_stale_bytes").*
}

module vsf_linux_core_devs_mut_mouse_btn_drop {
  import vsf_linux_core_devs_core(MODE = "mouse_btn_drop").*
}
