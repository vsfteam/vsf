// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_enum_base", "main": "vsf_usbh_enum", "expect": "pass", "invariants": ["invAll"]}, {"id": "vsf_usbh_enum_inductive", "main": "vsf_usbh_enum", "expect": "pass", "init": "initInductive", "invariants": ["invAll"]}, {"id": "vsf_usbh_enum_liveness", "main": "vsf_usbh_enum", "expect": "pass", "temporal": "propEnumTerminates"}, {"id": "vsf_usbh_enum_m_addr_exhaust_oob", "main": "vsf_usbh_enum_m_addr_exhaust_oob", "expect": "violation", "invariants": ["invResourceAccounting"]}, {"id": "vsf_usbh_enum_m_mid_disconnect_addr_leak", "main": "vsf_usbh_enum_m_mid_disconnect_addr_leak", "expect": "violation", "invariants": ["invAddrBitmapBijection"]}, {"id": "vsf_usbh_enum_m_unbounded_retry", "main": "vsf_usbh_enum_m_unbounded_retry", "expect": "violation", "invariants": ["invResourceAccounting"]}, {"id": "vsf_usbh_enum_m_set_cfg_fail_no_rollback", "main": "vsf_usbh_enum_m_set_cfg_fail_no_rollback", "expect": "violation", "invariants": ["invResourceAccounting"]}, {"id": "vsf_usbh_enum_m_malformed_desc_accept", "main": "vsf_usbh_enum_m_malformed_desc_accept", "expect": "violation", "invariants": ["invResourceAccounting"]}, {"id": "vsf_usbh_enum_m_fixed_max_ifs_probe", "main": "vsf_usbh_enum_m_fixed_max_ifs_probe", "expect": "violation", "invariants": ["invIfsMatchAccounting"], "source": "VSF spec vsf_usbh_enum"}, {"id": "vsf_usbh_enum_m_set_cfg_miss_one_disconnect", "main": "vsf_usbh_enum_m_set_cfg_miss_one_disconnect", "expect": "violation", "invariants": ["invInterfaceLedger"], "source": "VSF spec vsf_usbh_enum"}, {"id": "vsf_usbh_enum_w_multi_cfg_fallback", "main": "vsf_usbh_enum", "expect": "violation", "invariants": ["not(witnessMultiCfgFallback)"], "source": "VSF spec vsf_usbh_enum"}, {"id": "vsf_usbh_enum_w_set_cfg_submit_reject", "main": "vsf_usbh_enum", "expect": "violation", "invariants": ["not(witnessSetCfgSubmitReject)"], "source": "VSF spec vsf_usbh_enum"}, {"id": "vsf_usbh_enum_w_rebound_after_retry", "main": "vsf_usbh_enum", "expect": "violation", "invariants": ["not(witnessReboundAfterRetry)"], "source": "VSF spec vsf_usbh_enum"}, {"id": "vsf_usbh_enum_w_mid_enum_disconnect", "main": "vsf_usbh_enum", "expect": "violation", "invariants": ["not(witnessMidEnumDisconnect)"], "source": "VSF spec vsf_usbh_enum"}, {"id": "vsf_usbh_enum_m_wrong_cfg_desc_type", "main": "vsf_usbh_enum_m_wrong_cfg_desc_type", "expect": "violation", "invariants": ["invResourceAccounting"], "source": "source/component/usb/host/vsf_usbh.c"}]}
module vsf_usbh_enum_core {
  const MODE: str

  pure val SLOTS = Set(1, 2)
  pure val ADDRS = Set(1, 2)
  pure val IF_IDS = Set(0, 1)
  pure val MAX_RETRY = 2
  pure val MAX_IFS = 2

  pure val emptyOwnerMap: int -> int = IF_IDS.mapBy(_ => 0)
  pure val emptyLiveMap: int -> bool = IF_IDS.mapBy(_ => false)

  pure def declaredIfs(n: int): Set[int] =
    if (n == 1) Set(0)
    else if (n == 2) Set(0, 1)
    else Set()

  type DevSlot = {
    status: str,
    devnum: int,
    reservedAddr: int,
    hcdAlloc: bool,
    ep0Alloc: bool,
    ifsBound: int,
    boundIfs: Set[int],
    ifsOwnerAttempt: int -> int,
  }

  type UsbhEnumState = {
    addrBitmap: int -> bool,
    slots: int -> DevSlot,
    drvLive: int -> (int -> bool),
    enumDev: int,
    probeState: str,
    speedHigh: bool,
    retryCnt: int,
    isToRetry: bool,
    parserAlloc: bool,
    cfgIdx: int,
    numCfgs: int,
    cfgNumIfs: int,
    ifsProbed: int,
    ifsProbedSet: Set[int],
    ifsMatched: int,
    ifsMatchedSet: Set[int],
    disconnectPending: bool,
    lastEvent: str,
    addrOobError: bool,
    hcdLeakError: bool,
    addrLeakError: bool,
    retryUnboundedError: bool,
    probeLeakError: bool,
    malformedDescError: bool,
    doubleDisconnectError: bool,
    rebindWithoutDisconnectError: bool,
  }

  pure val emptySlot: DevSlot = {
    status: "free",
    devnum: 0,
    reservedAddr: 0,
    hcdAlloc: false,
    ep0Alloc: false,
    ifsBound: 0,
    boundIfs: Set(),
    ifsOwnerAttempt: emptyOwnerMap,
  }

  pure val PROBE_STATES = Set(
    "idle",
    "wait_dev_desc",
    "wait_dev_reset",
    "wait_set_addr",
    "wait_addr_stable",
    "wait_full_dev_desc",
    "wait_cfg_size",
    "wait_full_cfg",
    "matching",
    "wait_set_cfg"
  )

  pure val POST_ADDR_STATES = Set(
    "wait_full_dev_desc",
    "wait_cfg_size",
    "wait_full_cfg",
    "matching",
    "wait_set_cfg"
  )

  pure def resetEnumFields(s: UsbhEnumState, ev: str): UsbhEnumState = {
    ...s,
    enumDev: 0,
    probeState: "idle",
    speedHigh: false,
    retryCnt: 0,
    isToRetry: false,
    parserAlloc: false,
    cfgIdx: 0,
    numCfgs: 1,
    cfgNumIfs: 0,
    ifsProbed: 0,
    ifsProbedSet: Set(),
    ifsMatched: 0,
    ifsMatchedSet: Set(),
    disconnectPending: false,
    lastEvent: ev,
  }

  var state: UsbhEnumState
  val vars = state

  action init = {
    state' = {
      addrBitmap: ADDRS.mapBy(_ => false),
      slots: SLOTS.mapBy(_ => emptySlot),
      drvLive: SLOTS.mapBy(_ => emptyLiveMap),
      enumDev: 0,
      probeState: "idle",
      speedHigh: false,
      retryCnt: 0,
      isToRetry: false,
      parserAlloc: false,
      cfgIdx: 0,
      numCfgs: 1,
      cfgNumIfs: 0,
      ifsProbed: 0,
      ifsProbedSet: Set(),
      ifsMatched: 0,
      ifsMatchedSet: Set(),
      disconnectPending: false,
      lastEvent: "init",
      addrOobError: false,
      hcdLeakError: false,
      addrLeakError: false,
      retryUnboundedError: false,
      probeLeakError: false,
      malformedDescError: false,
      doubleDisconnectError: false,
      rebindWithoutDisconnectError: false,
    }
  }

  action newDevice = {
    nondet slotId = oneOf(SLOTS)
    nondet speedHigh = oneOf(Bool)
    nondet hcdOk = oneOf(Bool)
    val freeAddrs = ADDRS.filter(a => not(state.addrBitmap.get(a)))
    all {
      state.enumDev == 0,
      freeAddrs.size() == 0 or state.slots.get(slotId).status == "free",
      if (not(hcdOk)) {
        state' = { ...state, lastEvent: "new_dev_hcd_fail" }
      } else if (freeAddrs.size() == 0) {
        if (MODE == "addr_exhaust_oob") {
          state' = {
            ...state,
            addrOobError: true,
            hcdLeakError: true,
            lastEvent: "new_dev_addr_oob",
          }
        } else {
          state' = { ...state, lastEvent: "new_dev_addr_full" }
        }
      } else {
        val addr = if (not(state.addrBitmap.get(1))) 1 else 2
        val newSlot: DevSlot = {
          status: "enumerating",
          devnum: 0,
          reservedAddr: addr,
          hcdAlloc: true,
          ep0Alloc: true,
          ifsBound: 0,
          boundIfs: Set(),
          ifsOwnerAttempt: emptyOwnerMap,
        }
        state' = {
          ...state,
          addrBitmap: state.addrBitmap.set(addr, true),
          slots: state.slots.set(slotId, newSlot),
          enumDev: slotId,
          probeState: "wait_dev_desc",
          speedHigh: speedHigh,
          retryCnt: 0,
          isToRetry: false,
          parserAlloc: true,
          cfgIdx: 0,
          numCfgs: 1,
          cfgNumIfs: 0,
          ifsProbed: 0,
          ifsProbedSet: Set(),
          ifsMatched: 0,
          ifsMatchedSet: Set(),
          disconnectPending: false,
          lastEvent: "new_dev_ok",
        }
      }
    }
  }

  action failEnumAndReclaim(ev: str): bool = {
    val d = state.enumDev
    val cur = state.slots.get(d)
    val curLive = state.drvLive.get(d)
    val dblErr = cur.boundIfs.exists(i => not(curLive.get(i)))
    val cleared = resetEnumFields(state, ev)
    state' = {
      ...cleared,
      addrBitmap: state.addrBitmap.set(cur.reservedAddr, false),
      slots: state.slots.set(d, emptySlot),
      drvLive: state.drvLive.set(d, emptyLiveMap),
      doubleDisconnectError: state.doubleDisconnectError or dblErr,
    }
  }

  action triggerRetry(ev: str): bool = {
    val d = state.enumDev
    val cur = state.slots.get(d)
    val curLive = state.drvLive.get(d)
    val dblErr = cur.boundIfs.exists(i => not(curLive.get(i)))
    if (state.retryCnt < MAX_RETRY) {
      val updatedSlot: DevSlot = {
        ...cur,
        devnum: 0,
        ifsBound: 0,
        boundIfs: Set(),
        ifsOwnerAttempt: emptyOwnerMap,
      }
      state' = {
        ...state,
        slots: state.slots.set(d, updatedSlot),
        drvLive: state.drvLive.set(d, emptyLiveMap),
        probeState: "wait_dev_reset",
        retryCnt: state.retryCnt + 1,
        isToRetry: true,
        cfgIdx: 0,
        numCfgs: 1,
        cfgNumIfs: 0,
        ifsProbed: 0,
        ifsProbedSet: Set(),
        ifsMatched: 0,
        ifsMatchedSet: Set(),
        doubleDisconnectError: state.doubleDisconnectError or dblErr,
        lastEvent: ev,
      }
    } else if (MODE == "unbounded_retry") {
      val updatedSlot: DevSlot = {
        ...cur,
        devnum: 0,
        ifsBound: 0,
        boundIfs: Set(),
        ifsOwnerAttempt: emptyOwnerMap,
      }
      state' = {
        ...state,
        slots: state.slots.set(d, updatedSlot),
        drvLive: state.drvLive.set(d, emptyLiveMap),
        probeState: "wait_dev_reset",
        isToRetry: true,
        cfgIdx: 0,
        numCfgs: 1,
        cfgNumIfs: 0,
        ifsProbed: 0,
        ifsProbedSet: Set(),
        ifsMatched: 0,
        ifsMatchedSet: Set(),
        retryUnboundedError: true,
        lastEvent: "retry_unbounded",
      }
    } else {
      failEnumAndReclaim("retry_exhausted")
    }
  }

  action devDescComplete = {
    nondet ok = oneOf(Bool)
    nondet shortDesc = oneOf(Bool)
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "wait_dev_desc",
      val d = state.enumDev
      val cur = state.slots.get(d)
      if (not(ok)) {
        triggerRetry("dev_desc_urb_err")
      } else if (shortDesc) {
        failEnumAndReclaim("dev_desc_short")
      } else if (not(state.speedHigh)) {
        state' = {
          ...state,
          probeState: "wait_dev_reset",
          isToRetry: false,
          lastEvent: "dev_desc_fs_reset",
        }
      } else {
        state' = {
          ...state,
          slots: state.slots.set(d, { ...cur, devnum: cur.reservedAddr }),
          probeState: "wait_set_addr",
          lastEvent: "dev_desc_hs_set_addr",
        }
      }
    }
  }

  action devResetDone = all {
    state.enumDev != 0,
    not(state.disconnectPending),
    state.probeState == "wait_dev_reset",
    val d = state.enumDev
    val cur = state.slots.get(d)
    if (state.isToRetry) {
      state' = {
        ...state,
        probeState: "wait_dev_desc",
        isToRetry: false,
        lastEvent: "reset_done_retry",
      }
    } else {
      state' = {
        ...state,
        slots: state.slots.set(d, { ...cur, devnum: cur.reservedAddr }),
        probeState: "wait_set_addr",
        lastEvent: "reset_done_set_addr",
      }
    }
  }

  action setAddrComplete = {
    nondet ok = oneOf(Bool)
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "wait_set_addr",
      if (not(ok)) {
        triggerRetry("set_addr_urb_err")
      } else {
        state' = {
          ...state,
          probeState: "wait_addr_stable",
          lastEvent: "set_addr_ok",
        }
      }
    }
  }

  action addrStableTick = all {
    state.enumDev != 0,
    not(state.disconnectPending),
    state.probeState == "wait_addr_stable",
    state' = {
      ...state,
      probeState: "wait_full_dev_desc",
      lastEvent: "addr_stable",
    },
  }

  action fullDevDescComplete = {
    nondet ok = oneOf(Bool)
    nondet cfgs = oneOf(Set(0, 1, 2))
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "wait_full_dev_desc",
      if (not(ok)) {
        triggerRetry("full_dev_desc_err")
      } else if (cfgs == 0) {
        failEnumAndReclaim("zero_configs")
      } else {
        state' = {
          ...state,
          numCfgs: cfgs,
          cfgIdx: 0,
          probeState: "wait_cfg_size",
          lastEvent: "full_dev_desc_ok",
        }
      }
    }
  }

  action cfgSizeComplete = {
    nondet ok = oneOf(Bool)
    nondet validLen = oneOf(Bool)
    nondet validType = oneOf(Bool)
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "wait_cfg_size",
      if (not(ok)) {
        triggerRetry("cfg_size_err")
      } else if (not(validLen) or not(validType)) {
        if ((MODE == "wrong_cfg_desc_type") and not(validType)) {
          state' = {
            ...state,
            probeState: "wait_full_cfg",
            malformedDescError: true,
            lastEvent: "cfg_size_wrong_desc_type_accepted",
          }
        } else if (MODE == "malformed_desc_accept") {
          state' = {
            ...state,
            probeState: "wait_full_cfg",
            malformedDescError: true,
            lastEvent: "cfg_size_malformed_accepted",
          }
        } else {
          failEnumAndReclaim("cfg_size_invalid")
        }
      } else {
        state' = {
          ...state,
          probeState: "wait_full_cfg",
          lastEvent: "cfg_size_ok",
        }
      }
    }
  }

  action fullCfgComplete = {
    nondet ok = oneOf(Bool)
    nondet malformed = oneOf(Bool)
    nondet validType = oneOf(Bool)
    nondet numIfs = oneOf(Set(1, 2))
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "wait_full_cfg",
      if (not(ok)) {
        triggerRetry("full_cfg_err")
      } else if (malformed or not(validType)) {
        if ((MODE == "wrong_cfg_desc_type") and not(validType)) {
          state' = {
            ...state,
            probeState: "matching",
            cfgNumIfs: 1,
            ifsProbed: 0,
            ifsProbedSet: Set(),
            ifsMatched: 0,
            ifsMatchedSet: Set(),
            malformedDescError: true,
            lastEvent: "full_cfg_wrong_desc_type_accepted",
          }
        } else if (MODE == "malformed_desc_accept") {
          state' = {
            ...state,
            probeState: "matching",
            cfgNumIfs: 1,
            ifsProbed: 0,
            ifsProbedSet: Set(),
            ifsMatched: 0,
            ifsMatchedSet: Set(),
            malformedDescError: true,
            lastEvent: "full_cfg_malformed_accepted",
          }
        } else {
          failEnumAndReclaim("full_cfg_malformed")
        }
      } else {
        state' = {
          ...state,
          probeState: "matching",
          cfgNumIfs: numIfs,
          ifsProbed: 0,
          ifsProbedSet: Set(),
          ifsMatched: 0,
          ifsMatchedSet: Set(),
          lastEvent: "full_cfg_ok",
        }
      }
    }
  }

  action probeNextInterface = {
    nondet matched = oneOf(Bool)
    val limit = if (MODE == "fixed_max_ifs_probe") MAX_IFS else state.cfgNumIfs
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "matching",
      state.ifsProbed < limit,
      val d = state.enumDev
      val cur = state.slots.get(d)
      val curLive = state.drvLive.get(d)
      val ifId = state.ifsProbed
      val attempt = state.retryCnt + 1
      val nextProbed = state.ifsProbed + 1
      val nextProbedSet = state.ifsProbedSet.union(Set(ifId))
      val nextMatched = if (matched) state.ifsMatched + 1 else state.ifsMatched
      val nextMatchedSet = if (matched) state.ifsMatchedSet.union(Set(ifId)) else state.ifsMatchedSet
      val nextOwner = if (matched) cur.ifsOwnerAttempt.set(ifId, attempt) else cur.ifsOwnerAttempt
      val nextLive = if (matched) curLive.set(ifId, true) else curLive
      val rebindErr = matched and curLive.get(ifId)
      if (nextProbed < limit) {
        state' = {
          ...state,
          slots: state.slots.set(d, { ...cur, ifsBound: nextMatched, boundIfs: nextMatchedSet, ifsOwnerAttempt: nextOwner }),
          drvLive: state.drvLive.set(d, nextLive),
          ifsProbed: nextProbed,
          ifsProbedSet: nextProbedSet,
          ifsMatched: nextMatched,
          ifsMatchedSet: nextMatchedSet,
          rebindWithoutDisconnectError: state.rebindWithoutDisconnectError or rebindErr,
          lastEvent: if (matched) "ifs_probe_ok" else "ifs_probe_miss",
        }
      } else if (nextMatched > 0) {
        state' = {
          ...state,
          slots: state.slots.set(d, { ...cur, ifsBound: nextMatched, boundIfs: nextMatchedSet, ifsOwnerAttempt: nextOwner }),
          drvLive: state.drvLive.set(d, nextLive),
          probeState: "wait_set_cfg",
          ifsProbed: nextProbed,
          ifsProbedSet: nextProbedSet,
          ifsMatched: nextMatched,
          ifsMatchedSet: nextMatchedSet,
          rebindWithoutDisconnectError: state.rebindWithoutDisconnectError or rebindErr,
          lastEvent: "ifs_match_done",
        }
      } else if (state.cfgIdx + 1 < state.numCfgs) {
        state' = {
          ...state,
          slots: state.slots.set(d, { ...cur, ifsBound: 0, boundIfs: Set(), ifsOwnerAttempt: emptyOwnerMap }),
          drvLive: state.drvLive.set(d, emptyLiveMap),
          cfgIdx: state.cfgIdx + 1,
          cfgNumIfs: 0,
          probeState: "wait_cfg_size",
          ifsProbed: 0,
          ifsProbedSet: Set(),
          ifsMatched: 0,
          ifsMatchedSet: Set(),
          lastEvent: "cfg_fallback_next",
        }
      } else {
        failEnumAndReclaim("no_driver_matched")
      }
    }
  }

  action setCfgSubmitReject = all {
    state.enumDev != 0,
    not(state.disconnectPending),
    state.probeState == "wait_set_cfg",
    val d = state.enumDev
    val cur = state.slots.get(d)
    val curLive = state.drvLive.get(d)
    val dblErr = cur.boundIfs.exists(i => not(curLive.get(i)))
    if (MODE == "set_cfg_fail_no_rollback") {
      val done = resetEnumFields(state, "set_cfg_fail_leak")
      state' = {
        ...done,
        addrBitmap: state.addrBitmap.set(cur.reservedAddr, false),
        slots: state.slots.set(d, emptySlot),
        drvLive: state.drvLive.set(d, curLive),
        probeLeakError: cur.ifsBound > 0,
      }
    } else if (MODE == "set_cfg_miss_one_disconnect") {
      val missedIf = if (cur.boundIfs.contains(1)) 1 else 0
      val partialLive = IF_IDS.mapBy(i => if (i == missedIf) curLive.get(i) else false)
      val done = resetEnumFields(state, "set_cfg_submit_reject_miss_one")
      state' = {
        ...done,
        addrBitmap: state.addrBitmap.set(cur.reservedAddr, false),
        slots: state.slots.set(d, emptySlot),
        drvLive: state.drvLive.set(d, partialLive),
      }
    } else {
      val done = resetEnumFields(state, "set_cfg_submit_reject_rollback")
      state' = {
        ...done,
        addrBitmap: state.addrBitmap.set(cur.reservedAddr, false),
        slots: state.slots.set(d, emptySlot),
        drvLive: state.drvLive.set(d, emptyLiveMap),
        doubleDisconnectError: state.doubleDisconnectError or dblErr,
      }
    },
  }

  action setCfgComplete = {
    nondet ok = oneOf(Bool)
    all {
      state.enumDev != 0,
      not(state.disconnectPending),
      state.probeState == "wait_set_cfg",
      val d = state.enumDev
      val cur = state.slots.get(d)
      val curLive = state.drvLive.get(d)
      if (ok) {
        val done = resetEnumFields(state, "enum_complete")
        state' = {
          ...done,
          slots: state.slots.set(d, { ...cur, status: "configured" }),
        }
      } else if (MODE == "set_cfg_miss_one_disconnect") {
        val missedIf = if (cur.boundIfs.contains(1)) 1 else 0
        val partialLive = IF_IDS.mapBy(i => if (i == missedIf) curLive.get(i) else false)
        if (state.retryCnt < MAX_RETRY) {
          val updatedSlot: DevSlot = {
            ...cur,
            devnum: 0,
            ifsBound: 0,
            boundIfs: Set(),
            ifsOwnerAttempt: emptyOwnerMap,
          }
          state' = {
            ...state,
            slots: state.slots.set(d, updatedSlot),
            drvLive: state.drvLive.set(d, partialLive),
            probeState: "wait_dev_reset",
            retryCnt: state.retryCnt + 1,
            isToRetry: true,
            cfgIdx: 0,
            numCfgs: 1,
            cfgNumIfs: 0,
            ifsProbed: 0,
            ifsProbedSet: Set(),
            ifsMatched: 0,
            ifsMatchedSet: Set(),
            lastEvent: "set_cfg_urb_err_miss_one",
          }
        } else {
          val done = resetEnumFields(state, "retry_exhausted")
          state' = {
            ...done,
            addrBitmap: state.addrBitmap.set(cur.reservedAddr, false),
            slots: state.slots.set(d, emptySlot),
            drvLive: state.drvLive.set(d, partialLive),
          }
        }
      } else {
        triggerRetry("set_cfg_urb_err")
      }
    }
  }

  action disconnectEnumerating = all {
    state.enumDev != 0,
    not(state.disconnectPending),
    state' = {
      ...state,
      disconnectPending: true,
      lastEvent: "disconnect_mid_enum",
    },
  }

  action cleanupDisconnectedEnum = all {
    state.enumDev != 0,
    state.disconnectPending,
    val d = state.enumDev
    val cur = state.slots.get(d)
    val curLive = state.drvLive.get(d)
    val dblErr = cur.boundIfs.exists(i => not(curLive.get(i)))
    val leakAddr = MODE == "mid_disconnect_addr_leak" and cur.devnum == 0
    val cleared = resetEnumFields(state, "disconnect_enum_reclaimed")
    state' = {
      ...cleared,
      addrBitmap: if (leakAddr) state.addrBitmap else state.addrBitmap.set(cur.reservedAddr, false),
      slots: state.slots.set(d, emptySlot),
      drvLive: state.drvLive.set(d, emptyLiveMap),
      addrLeakError: state.addrLeakError or leakAddr,
      doubleDisconnectError: state.doubleDisconnectError or dblErr,
    },
  }

  action disconnectConfigured = {
    nondet slotId = oneOf(SLOTS)
    val cur = state.slots.get(slotId)
    val curLive = state.drvLive.get(slotId)
    val dblErr = cur.boundIfs.exists(i => not(curLive.get(i)))
    all {
      cur.status == "configured",
      state' = {
        ...state,
        addrBitmap: state.addrBitmap.set(cur.reservedAddr, false),
        slots: state.slots.set(slotId, emptySlot),
        drvLive: state.drvLive.set(slotId, emptyLiveMap),
        doubleDisconnectError: state.doubleDisconnectError or dblErr,
        lastEvent: "disconnect_configured",
      },
    }
  }

  action step = any {
    newDevice,
    devDescComplete,
    devResetDone,
    setAddrComplete,
    addrStableTick,
    fullDevDescComplete,
    cfgSizeComplete,
    fullCfgComplete,
    probeNextInterface,
    setCfgSubmitReject,
    setCfgComplete,
    disconnectEnumerating,
    cleanupDisconnectedEnum,
    disconnectConfigured,
  }

  val invTypeOk = all {
    state.enumDev == 0 or state.enumDev.in(SLOTS),
    state.probeState.in(PROBE_STATES),
    state.retryCnt >= 0 and state.retryCnt <= MAX_RETRY,
    state.cfgIdx >= 0 and state.cfgIdx <= 1,
    state.numCfgs >= 1 and state.numCfgs <= 2,
    state.cfgIdx < state.numCfgs,
    state.cfgNumIfs >= 0 and state.cfgNumIfs <= MAX_IFS,
    state.ifsProbed >= 0 and state.ifsProbed <= MAX_IFS,
    state.ifsMatched >= 0 and state.ifsMatched <= state.ifsProbed,
    state.ifsProbedSet.subseteq(IF_IDS),
    state.ifsMatchedSet.subseteq(IF_IDS),
    SLOTS.forall(d => {
      val s = state.slots.get(d)
      all {
        s.status.in(Set("free", "enumerating", "configured")),
        s.devnum == 0 or s.devnum.in(ADDRS),
        s.reservedAddr == 0 or s.reservedAddr.in(ADDRS),
        s.ifsBound >= 0 and s.ifsBound <= MAX_IFS,
        s.boundIfs.subseteq(IF_IDS),
        IF_IDS.forall(i => s.ifsOwnerAttempt.get(i) >= 0 and s.ifsOwnerAttempt.get(i) <= MAX_RETRY + 1),
      }
    }),
  }

  val invAddrBitmapBijection = all {
    ADDRS.forall(a => {
      val holders = SLOTS.filter(d => state.slots.get(d).status != "free" and state.slots.get(d).reservedAddr == a)
      state.addrBitmap.get(a) == (holders.size() == 1) and holders.size() <= 1
    }),
    SLOTS.forall(d => {
      val s = state.slots.get(d)
      (s.status != "free") implies (s.reservedAddr.in(ADDRS) and state.addrBitmap.get(s.reservedAddr))
    }),
  }

  val invEnumConsistency = all {
    (state.enumDev == 0) implies all {
      state.probeState == "idle",
      not(state.parserAlloc),
      not(state.disconnectPending),
      not(state.speedHigh),
      state.retryCnt == 0,
      not(state.isToRetry),
      state.cfgIdx == 0,
      state.numCfgs == 1,
      state.cfgNumIfs == 0,
      state.ifsProbed == 0,
      state.ifsMatched == 0,
      SLOTS.forall(d => state.slots.get(d).status != "enumerating"),
    },
    (state.enumDev != 0) implies {
      val cur = state.slots.get(state.enumDev)
      all {
        cur.status == "enumerating",
        SLOTS.forall(d => (d != state.enumDev) implies (state.slots.get(d).status != "enumerating")),
        state.parserAlloc,
        state.probeState != "idle",
        cur.hcdAlloc,
        cur.ep0Alloc,
        (state.probeState == "wait_dev_desc" or state.probeState == "wait_dev_reset") implies (cur.devnum == 0),
        (state.probeState == "wait_set_addr" or state.probeState == "wait_addr_stable" or state.probeState.in(POST_ADDR_STATES)) implies (cur.devnum == cur.reservedAddr),
        (state.probeState == "matching") implies (state.ifsProbed < state.cfgNumIfs and cur.ifsBound == state.ifsMatched),
        (state.probeState == "wait_set_cfg") implies (state.ifsProbed == state.cfgNumIfs and state.ifsMatched >= 1 and cur.ifsBound == state.ifsMatched),
        (state.probeState != "matching" and state.probeState != "wait_set_cfg") implies (state.cfgNumIfs == 0 and state.ifsProbed == 0 and state.ifsMatched == 0 and cur.ifsBound == 0),
        (state.probeState != "wait_dev_reset") implies not(state.isToRetry),
        (state.probeState == "wait_dev_desc" or state.probeState == "wait_dev_reset" or state.probeState == "wait_set_addr" or state.probeState == "wait_addr_stable" or state.probeState == "wait_full_dev_desc") implies (state.cfgIdx == 0 and state.numCfgs == 1),
      }
    },
  }

  val invIfsMatchAccounting = all {
    (state.enumDev == 0) implies (
      state.cfgNumIfs == 0 and state.ifsProbedSet == Set() and state.ifsMatchedSet == Set()
    ),
    (state.enumDev != 0) implies {
      val cur = state.slots.get(state.enumDev)
      all {
        (state.probeState == "matching") implies all {
          state.cfgNumIfs.in(Set(1, 2)),
          state.ifsProbed < state.cfgNumIfs,
          state.ifsProbedSet == (if (state.ifsProbed == 0) Set() else Set(0)),
          state.ifsProbedSet.subseteq(declaredIfs(state.cfgNumIfs)),
          state.ifsMatchedSet.subseteq(state.ifsProbedSet),
          state.ifsMatched == state.ifsMatchedSet.size(),
          cur.boundIfs == state.ifsMatchedSet,
        },
        (state.probeState == "wait_set_cfg") implies all {
          state.cfgNumIfs.in(Set(1, 2)),
          state.ifsProbed == state.cfgNumIfs,
          state.ifsProbedSet == declaredIfs(state.cfgNumIfs),
          state.ifsMatchedSet.subseteq(declaredIfs(state.cfgNumIfs)),
          state.ifsMatchedSet.size() >= 1,
          state.ifsMatched == state.ifsMatchedSet.size(),
          cur.boundIfs == state.ifsMatchedSet,
        },
        (state.probeState != "matching" and state.probeState != "wait_set_cfg") implies all {
          state.cfgNumIfs == 0,
          state.ifsProbedSet == Set(),
          state.ifsMatchedSet == Set(),
          cur.boundIfs == Set(),
        },
      }
    },
  }

  val invInterfaceLedger = all {
    SLOTS.forall(d => {
      val s = state.slots.get(d)
      val liveMap = state.drvLive.get(d)
      all {
        s.boundIfs.subseteq(IF_IDS),
        s.ifsBound == s.boundIfs.size(),
        IF_IDS.forall(i => liveMap.get(i) == s.boundIfs.contains(i)),
        IF_IDS.forall(i =>
          if (s.boundIfs.contains(i)) s.ifsOwnerAttempt.get(i) >= 1 and s.ifsOwnerAttempt.get(i) <= MAX_RETRY + 1
          else s.ifsOwnerAttempt.get(i) == 0
        ),
        (s.status == "free") implies (s.boundIfs == Set() and IF_IDS.forall(i => not(liveMap.get(i)))),
        (s.status == "enumerating") implies IF_IDS.forall(i =>
          if (s.boundIfs.contains(i)) s.ifsOwnerAttempt.get(i) == state.retryCnt + 1
          else s.ifsOwnerAttempt.get(i) == 0
        ),
      }
    }),
    not(state.doubleDisconnectError),
    not(state.rebindWithoutDisconnectError),
  }

  val invResourceAccounting = all {
    SLOTS.forall(d => {
      val s = state.slots.get(d)
      all {
        (s.status == "free") implies (s.devnum == 0 and s.reservedAddr == 0 and not(s.hcdAlloc) and not(s.ep0Alloc) and s.ifsBound == 0),
        (s.status == "configured") implies (s.devnum == s.reservedAddr and s.hcdAlloc and s.ep0Alloc and s.ifsBound >= 1),
      }
    }),
    not(state.addrOobError),
    not(state.hcdLeakError),
    not(state.addrLeakError),
    not(state.retryUnboundedError),
    not(state.probeLeakError),
    not(state.malformedDescError),
  }

  invariant invAll = all {
    invTypeOk,
    invAddrBitmapBijection,
    invEnumConsistency,
    invIfsMatchAccounting,
    invInterfaceLedger,
    invResourceAccounting,
  }

  pure def mkSlot(st: str, dn: int, ra: int, bifs: Set[int], att: int): DevSlot =
    if (st == "free") emptySlot
    else {
      status: st,
      devnum: dn,
      reservedAddr: ra,
      hcdAlloc: true,
      ep0Alloc: true,
      ifsBound: bifs.size(),
      boundIfs: bifs,
      ifsOwnerAttempt: IF_IDS.mapBy(i => if (bifs.contains(i)) att else 0),
    }

  action initInductive = {
    nondet enumDev = oneOf(Set(0, 1, 2))
    nondet probeState = oneOf(if (enumDev == 0) Set("idle") else PROBE_STATES.exclude(Set("idle")))
    nondet speedHigh = oneOf(if (enumDev == 0) Set(false) else Bool)
    nondet retryCnt = oneOf(if (enumDev == 0) Set(0) else Set(0, 1, 2))
    nondet isToRetry = oneOf(if (probeState == "wait_dev_reset") Bool else Set(false))
    nondet disconnectPending = oneOf(if (enumDev == 0) Set(false) else Bool)
    nondet numCfgs = oneOf(if (probeState.in(Set("wait_cfg_size", "wait_full_cfg", "matching", "wait_set_cfg"))) Set(1, 2) else Set(1))
    nondet cfgIdx = oneOf(if (numCfgs == 2) Set(0, 1) else Set(0))
    nondet cfgNumIfs = oneOf(if (probeState == "matching" or probeState == "wait_set_cfg") Set(1, 2) else Set(0))
    nondet ifsProbed = oneOf(
      if (probeState == "matching") (if (cfgNumIfs == 1) Set(0) else Set(0, 1))
      else if (probeState == "wait_set_cfg") Set(cfgNumIfs)
      else Set(0)
    )
    nondet ifsMatchedSet = oneOf(
      if (probeState == "matching") (if (ifsProbed == 0) Set(Set()) else Set(Set(), Set(0)))
      else if (probeState == "wait_set_cfg") (if (cfgNumIfs == 1) Set(Set(0)) else Set(Set(0), Set(1), Set(0, 1)))
      else Set(Set())
    )
    nondet s1Status = oneOf(if (enumDev == 1) Set("enumerating") else Set("free", "configured"))
    nondet s2Status = oneOf(if (enumDev == 2) Set("enumerating") else Set("free", "configured"))
    nondet s1Addr = oneOf(if (s1Status == "free") Set(0) else ADDRS)
    nondet s2Addr = oneOf(if (s2Status == "free") Set(0) else ADDRS.exclude(Set(s1Addr)))
    nondet s1Bound = oneOf(
      if (s1Status == "free") Set(Set())
      else if (s1Status == "enumerating") Set(ifsMatchedSet)
      else Set(Set(0), Set(1), Set(0, 1))
    )
    nondet s2Bound = oneOf(
      if (s2Status == "free") Set(Set())
      else if (s2Status == "enumerating") Set(ifsMatchedSet)
      else Set(Set(0), Set(1), Set(0, 1))
    )
    nondet s1Att = oneOf(if (s1Status == "configured") Set(1, 2, 3) else if (s1Status == "enumerating") Set(retryCnt + 1) else Set(0))
    nondet s2Att = oneOf(if (s2Status == "configured") Set(1, 2, 3) else if (s2Status == "enumerating") Set(retryCnt + 1) else Set(0))
    val ifsProbedSet =
      if (ifsProbed == 0) Set()
      else if (ifsProbed == 1) Set(0)
      else Set(0, 1)
    val s1Devnum =
      if (s1Status == "free") 0
      else if (s1Status == "configured") s1Addr
      else if (probeState == "wait_dev_desc" or probeState == "wait_dev_reset") 0
      else s1Addr
    val s2Devnum =
      if (s2Status == "free") 0
      else if (s2Status == "configured") s2Addr
      else if (probeState == "wait_dev_desc" or probeState == "wait_dev_reset") 0
      else s2Addr
    val slot1 = mkSlot(s1Status, s1Devnum, s1Addr, s1Bound, s1Att)
    val slot2 = mkSlot(s2Status, s2Devnum, s2Addr, s2Bound, s2Att)
    val bm = ADDRS.mapBy(a =>
      (s1Status != "free" and s1Addr == a) or (s2Status != "free" and s2Addr == a)
    )
    val live = Map(
      1 -> IF_IDS.mapBy(i => slot1.boundIfs.contains(i)),
      2 -> IF_IDS.mapBy(i => slot2.boundIfs.contains(i))
    )
    state' = {
      addrBitmap: bm,
      slots: Map(1 -> slot1, 2 -> slot2),
      drvLive: live,
      enumDev: enumDev,
      probeState: probeState,
      speedHigh: speedHigh,
      retryCnt: retryCnt,
      isToRetry: isToRetry,
      parserAlloc: enumDev != 0,
      cfgIdx: cfgIdx,
      numCfgs: numCfgs,
      cfgNumIfs: cfgNumIfs,
      ifsProbed: ifsProbed,
      ifsProbedSet: ifsProbedSet,
      ifsMatched: ifsMatchedSet.size(),
      ifsMatchedSet: ifsMatchedSet,
      disconnectPending: disconnectPending,
      lastEvent: "inductive",
      addrOobError: false,
      hcdLeakError: false,
      addrLeakError: false,
      retryUnboundedError: false,
      probeLeakError: false,
      malformedDescError: false,
      doubleDisconnectError: false,
      rebindWithoutDisconnectError: false,
    }
  }

  val witnessConfigured = state.lastEvent == "enum_complete" and SLOTS.exists(d => state.slots.get(d).status == "configured")
  val witnessTwoConfigured = SLOTS.forall(d => state.slots.get(d).status == "configured")
  val witnessAddrFull = state.lastEvent == "new_dev_addr_full"
  val witnessRetryInFlight = state.enumDev != 0 and state.retryCnt > 0 and state.probeState == "wait_set_cfg"
  val witnessRetryExhausted = state.lastEvent == "retry_exhausted" and state.enumDev == 0
  val witnessMultiCfgFallback = state.enumDev != 0 and state.cfgIdx == 1 and state.probeState == "wait_set_cfg"
  val witnessSingleIfsWaitSetCfg = state.enumDev != 0 and state.probeState == "wait_set_cfg" and state.cfgNumIfs == 1 and state.ifsProbedSet == Set(0)
  val witnessTwoIfsWaitSetCfg = state.enumDev != 0 and state.probeState == "wait_set_cfg" and state.cfgNumIfs == 2 and state.ifsProbedSet == Set(0, 1)
  val witnessSetCfgSubmitReject = state.lastEvent == "set_cfg_submit_reject_rollback" and state.enumDev == 0
  val witnessSetCfgUrbErrRetry = state.lastEvent == "set_cfg_urb_err" and state.enumDev != 0 and state.retryCnt >= 1
  val witnessReboundAfterRetry = state.lastEvent == "enum_complete" and SLOTS.exists(d => state.slots.get(d).status == "configured" and IF_IDS.exists(i => state.slots.get(d).ifsOwnerAttempt.get(i) >= 2))
  val witnessMidEnumDisconnect = state.lastEvent == "disconnect_enum_reclaimed" and state.enumDev == 0

  temporal propEnumTerminates =
    (devDescComplete.weakFair(vars)
      and devResetDone.weakFair(vars)
      and setAddrComplete.weakFair(vars)
      and addrStableTick.weakFair(vars)
      and fullDevDescComplete.weakFair(vars)
      and cfgSizeComplete.weakFair(vars)
      and fullCfgComplete.weakFair(vars)
      and probeNextInterface.weakFair(vars)
      and setCfgComplete.weakFair(vars)
      and cleanupDisconnectedEnum.weakFair(vars)) implies
      always((state.enumDev != 0) implies eventually(state.enumDev == 0))
}

module vsf_usbh_enum {
  import vsf_usbh_enum_core(MODE = "contract").*
}

module vsf_usbh_enum_m_addr_exhaust_oob {
  import vsf_usbh_enum_core(MODE = "addr_exhaust_oob").*
}

module vsf_usbh_enum_m_mid_disconnect_addr_leak {
  import vsf_usbh_enum_core(MODE = "mid_disconnect_addr_leak").*
}

module vsf_usbh_enum_m_unbounded_retry {
  import vsf_usbh_enum_core(MODE = "unbounded_retry").*
}

module vsf_usbh_enum_m_set_cfg_fail_no_rollback {
  import vsf_usbh_enum_core(MODE = "set_cfg_fail_no_rollback").*
}

module vsf_usbh_enum_m_malformed_desc_accept {
  import vsf_usbh_enum_core(MODE = "malformed_desc_accept").*
}

module vsf_usbh_enum_m_wrong_cfg_desc_type {
  import vsf_usbh_enum_core(MODE = "wrong_cfg_desc_type").*
}

module vsf_usbh_enum_m_fixed_max_ifs_probe {
  import vsf_usbh_enum_core(MODE = "fixed_max_ifs_probe").*
}

module vsf_usbh_enum_m_set_cfg_miss_one_disconnect {
  import vsf_usbh_enum_core(MODE = "set_cfg_miss_one_disconnect").*
}
