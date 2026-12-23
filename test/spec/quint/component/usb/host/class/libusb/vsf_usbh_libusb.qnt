// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_usbh_libusb_mut_double_free", "vsf_usbh_libusb_mut_hcd_detach_orphan", "vsf_usbh_libusb_mut_hcd_resubmit_to_free"], "entries": [{"id": "vsf_usbh_libusb_contract", "main": "vsf_usbh_libusb", "expect": "pass", "invariants": ["invAll"], "source": "vsf_usbh_libusb"}, {"id": "vsf_usbh_libusb_mut_hcd_free_leak", "main": "vsf_usbh_libusb_mut_hcd_free_leak", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_libusb"}, {"id": "vsf_usbh_libusb_mut_open_removed", "main": "vsf_usbh_libusb_mut_open_removed", "expect": "violation", "invariants": ["invAll"], "source": "vsf_usbh_libusb (PR #406)"}]}
module vsf_usbh_libusb_core {
  const MODE: str

  pure val DEV_STATES = Set("absent", "present", "removing")
  pure val URB_STATES = Set("freed", "idle", "queued", "submitting", "to_free")

  type LibusbState = {
    devState: str,
    devAlloc: bool,
    devPtrValid: bool,
    openRef: int,
    urb0: str,
    urb1: str,
    urb0Irq: bool,
    urb1Irq: bool,
    urb0PendingOut: bool,
    urb1PendingOut: bool,
    openRemovedErr: bool,
    uafErr: bool,
    urbLeakErr: bool,
    detachOrphanErr: bool,
    resubmitToFreeErr: bool,
    lastOp: str,
  }

  var st: LibusbState
  val vars = st

  action init = {
    st' = {
      devState: "absent",
      devAlloc: false,
      devPtrValid: false,
      openRef: 0,
      urb0: "freed",
      urb1: "freed",
      urb0Irq: false,
      urb1Irq: false,
      urb0PendingOut: false,
      urb1PendingOut: false,
      openRemovedErr: false,
      uafErr: false,
      urbLeakErr: false,
      detachOrphanErr: false,
      resubmitToFreeErr: false,
      lastOp: "none",
    }
  }

  action devArrive = all {
    st.devState == "absent",
    not(st.devAlloc),
    st' = {
      ...st,
      devState: "present",
      devAlloc: true,
      devPtrValid: true,
      openRef: 0,
      lastOp: "arrive",
    },
  }

  action devOpen = all {
    st.devAlloc,
    st.openRef == 0,
    if (st.devState == "present") {
      st' = {
        ...st,
        openRef: 1,
        lastOp: "open",
      }
    } else {
      all {
        MODE == "open_removed",
        st' = {
          ...st,
          openRef: 1,
          openRemovedErr: true,
          lastOp: "open_removed",
        },
      }
    }
  }

  action devClose = all {
    st.openRef == 1,
    val wasFreed = not(st.devAlloc)
    val shouldFree = st.devState == "removing"
    st' = {
      ...st,
      openRef: 0,
      devState: if (shouldFree) "absent" else st.devState,
      devAlloc: if (shouldFree) false else st.devAlloc,
      devPtrValid: if (shouldFree) false else st.devPtrValid,
      uafErr: st.uafErr or wasFreed,
      lastOp: if (shouldFree) "close_free" else "close",
    },
  }

  action devDisconnect = all {
    st.devState == "present",
    val badFree = MODE == "double_free" and st.openRef > 0
    val keepDangling = MODE == "open_removed" and st.openRef > 0
    val orphanOut = (MODE == "hcd_detach_orphan") and (st.urb0PendingOut or st.urb1PendingOut)
    st' = {
      ...st,
      devState: if (st.openRef > 0 and not(badFree)) "removing" else "absent",
      devAlloc: if (st.openRef > 0 and not(badFree)) true else false,
      devPtrValid: keepDangling,
      openRemovedErr: st.openRemovedErr or keepDangling,
      urb0PendingOut: false,
      urb1PendingOut: false,
      urb0: if (st.urb0 == "queued" or st.urb0 == "submitting") (if (orphanOut) st.urb0 else "idle") else st.urb0,
      urb1: if (st.urb1 == "queued" or st.urb1 == "submitting") (if (orphanOut) st.urb1 else "idle") else st.urb1,
      detachOrphanErr: st.detachOrphanErr or orphanOut,
      lastOp: "disconnect",
    },
  }

  action urbAlloc = {
    nondet idx = oneOf(Set(0, 1))
    all {
      st.devState == "present",
      if (idx == 0) {
        all {
          st.urb0 == "freed",
          st' = { ...st, urb0: "idle", urb0Irq: true, urb0PendingOut: false, lastOp: "urb_alloc" },
        }
      } else {
        all {
          st.urb1 == "freed",
          st' = { ...st, urb1: "idle", urb1Irq: true, urb1PendingOut: false, lastOp: "urb_alloc" },
        }
      }
    }
  }

  action urbSubmit = {
    nondet idx = oneOf(Set(0, 1))
    all {
      st.devState == "present",
      if (idx == 0) {
        if (st.urb0 == "idle") {
          st' = { ...st, urb0: "queued", urb0PendingOut: true, lastOp: "urb_submit" }
        } else {
          all {
            MODE == "hcd_resubmit_to_free",
            st.urb0 == "to_free",
            st' = { ...st, urb0: "queued", resubmitToFreeErr: true, lastOp: "urb_resubmit_to_free" },
          }
        }
      } else {
        if (st.urb1 == "idle") {
          st' = { ...st, urb1: "queued", urb1PendingOut: true, lastOp: "urb_submit" }
        } else {
          all {
            MODE == "hcd_resubmit_to_free",
            st.urb1 == "to_free",
            st' = { ...st, urb1: "queued", resubmitToFreeErr: true, lastOp: "urb_resubmit_to_free" },
          }
        }
      }
    }
  }

  action urbDispatch = {
    nondet idx = oneOf(Set(0, 1))
    all {
      st.devState == "present",
      if (idx == 0) {
        all {
          st.urb0 == "queued",
          st' = { ...st, urb0: "submitting", lastOp: "urb_dispatch" },
        }
      } else {
        all {
          st.urb1 == "queued",
          st' = { ...st, urb1: "submitting", lastOp: "urb_dispatch" },
        }
      }
    }
  }

  action urbComplete = {
    nondet idx = oneOf(Set(0, 1))
    all {
      if (idx == 0) {
        all {
          st.urb0 == "submitting",
          st' = { ...st, urb0: "idle", urb0PendingOut: false, lastOp: "urb_complete" },
        }
      } else {
        all {
          st.urb1 == "submitting",
          st' = { ...st, urb1: "idle", urb1PendingOut: false, lastOp: "urb_complete" },
        }
      }
    }
  }

  action urbIrqExit0 = all {
    st.urb0 != "freed",
    st.urb0Irq,
    st.urb0 == "idle" or st.urb0 == "to_free",
    st' = {
      ...st,
      urb0Irq: false,
      urb0: if (st.urb0 == "to_free") "freed" else st.urb0,
      urb0PendingOut: false,
      lastOp: "urb_irq_exit",
    },
  }

  action urbIrqExit1 = all {
    st.urb1 != "freed",
    st.urb1Irq,
    st.urb1 == "idle" or st.urb1 == "to_free",
    st' = {
      ...st,
      urb1Irq: false,
      urb1: if (st.urb1 == "to_free") "freed" else st.urb1,
      urb1PendingOut: false,
      lastOp: "urb_irq_exit",
    },
  }

  action urbFree = {
    nondet idx = oneOf(Set(0, 1))
    all {
      if (idx == 0) {
        all {
          st.urb0 != "freed" and st.urb0 != "to_free",
          val leak = (MODE == "hcd_free_leak") and not(st.urb0Irq)
          st' = {
            ...st,
            urb0: if (st.urb0Irq) "to_free" else (if (leak) "to_free" else "freed"),
            urb0PendingOut: false,
            urbLeakErr: st.urbLeakErr or leak,
            lastOp: "urb_free",
          },
        }
      } else {
        all {
          st.urb1 != "freed" and st.urb1 != "to_free",
          val leak = (MODE == "hcd_free_leak") and not(st.urb1Irq)
          st' = {
            ...st,
            urb1: if (st.urb1Irq) "to_free" else (if (leak) "to_free" else "freed"),
            urb1PendingOut: false,
            urbLeakErr: st.urbLeakErr or leak,
            lastOp: "urb_free",
          },
        }
      }
    }
  }

  action step = any {
    devArrive,
    devOpen,
    devClose,
    devDisconnect,
    urbAlloc,
    urbSubmit,
    urbDispatch,
    urbComplete,
    urbIrqExit0,
    urbIrqExit1,
    urbFree,
  }

  val invNoErrors =
    not(st.openRemovedErr)
      and not(st.uafErr)
      and not(st.urbLeakErr)
      and not(st.detachOrphanErr)
      and not(st.resubmitToFreeErr)

  val invOpenNeedsAlloc =
    (st.openRef > 0) implies st.devAlloc

  val invPresentHasValidDev =
    (st.devState == "present") implies (st.devAlloc and st.devPtrValid)

  val invRemovingHasNoDevPtr =
    (st.devState == "removing") implies (st.devAlloc and not(st.devPtrValid) and st.openRef > 0)

  val invToFreeHasIrq =
    ((st.urb0 == "to_free") implies st.urb0Irq)
      and ((st.urb1 == "to_free") implies st.urb1Irq)

  val invAll =
    invNoErrors
      and invOpenNeedsAlloc
      and invPresentHasValidDev
      and invRemovingHasNoDevPtr
      and invToFreeHasIrq

  val witnessDeferredCloseFree = st.devState == "absent" and st.lastOp == "close_free"
  val witnessUrbRoundTrip = st.urb0 == "idle" and st.lastOp == "urb_complete"

  temporal propRemovingCloses =
    devClose.weakFair(vars) implies
      always(
        (st.devState == "removing") implies
          eventually(st.devState == "absent" and not(st.devAlloc))
      )

  temporal propToFreeReclaims =
    urbIrqExit0.weakFair(vars) implies
      always(
        (st.urb0 == "to_free") implies
          eventually(st.urb0 == "freed")
      )
}

module vsf_usbh_libusb {
  import vsf_usbh_libusb_core(MODE = "contract").*
}

module vsf_usbh_libusb_mut_open_removed {
  import vsf_usbh_libusb_core(MODE = "open_removed").*
}

module vsf_usbh_libusb_mut_double_free {
  import vsf_usbh_libusb_core(MODE = "double_free").*
}

module vsf_usbh_libusb_mut_hcd_free_leak {
  import vsf_usbh_libusb_core(MODE = "hcd_free_leak").*
}

module vsf_usbh_libusb_mut_hcd_detach_orphan {
  import vsf_usbh_libusb_core(MODE = "hcd_detach_orphan").*
}

module vsf_usbh_libusb_mut_hcd_resubmit_to_free {
  import vsf_usbh_libusb_core(MODE = "hcd_resubmit_to_free").*
}
