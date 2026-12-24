// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_musb_hcd_base", "main": "vsf_musb_hcd", "expect": "pass", "invariants": ["invAll"], "temporal": "propSubmittedUrbResolves", "source": "test/spec/quint/README.md §MUSB FDRC HCD 检查"}, {"id": "vsf_musb_hcd_reset_liveness", "main": "vsf_musb_hcd", "expect": "pass", "invariants": ["invAll"], "temporal": "propResetResolves", "source": "test/spec/quint/README.md §MUSB FDRC HCD 检查"}, {"id": "vsf_musb_hcd_m1_uaf_on_cancel", "main": "vsf_musb_hcd_m1_uaf_on_cancel", "expect": "violation", "invariants": ["invNoDanglingUrb"], "source": "test/spec/quint/README.md §MUSB FDRC HCD 反例"}, {"id": "vsf_musb_hcd_m2_ep_mask_leak", "main": "vsf_musb_hcd_m2_ep_mask_leak", "expect": "violation", "invariants": ["invEpMaskExact"], "source": "test/spec/quint/README.md §MUSB FDRC HCD 反例"}, {"id": "vsf_musb_hcd_m3_wrong_fifo_dir", "main": "vsf_musb_hcd_m3_wrong_fifo_dir", "expect": "violation", "invariants": ["invFifoDirMatchesHostMode"], "source": "test/spec/quint/README.md §MUSB FDRC HCD 反例"}, {"id": "vsf_musb_hcd_m4_double_free_disconn", "main": "vsf_musb_hcd_m4_double_free_disconn", "expect": "violation", "invariants": ["invNoDoubleFree"], "source": "test/spec/quint/README.md §MUSB FDRC HCD 反例"}, {"id": "vsf_musb_hcd_m5_rx_overflow", "main": "vsf_musb_hcd_m5_rx_overflow", "expect": "violation", "invariants": ["invActualLenBounded"], "source": "test/spec/quint/README.md §MUSB FDRC HCD 反例"}, {"id": "vsf_musb_hcd_m6_reset_hang", "main": "vsf_musb_hcd_m6_reset_hang", "expect": "violation", "temporal": "propResetResolves", "source": "test/spec/quint/README.md §MUSB FDRC HCD 反例"}, {"id": "vsf_musb_hcd_m7_ep0_ignore_short_in", "main": "vsf_musb_hcd_m7_ep0_ignore_short_in", "expect": "violation", "invariants": ["invEp0ShortTerminatesData"], "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_m8_cancel_msg_drop_inv", "main": "vsf_musb_hcd_m8_cancel_msg_drop", "expect": "violation", "invariants": ["invPendingFreeTracked"], "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_m8_cancel_msg_drop_liveness", "main": "vsf_musb_hcd_m8_cancel_msg_drop", "expect": "violation", "temporal": "propSubmittedUrbResolves", "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_connected_progress", "main": "vsf_musb_hcd", "expect": "pass", "invariants": ["invAll"], "temporal": "propConnectedUrbProgress", "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_wit_ep0_normal_complete", "main": "vsf_musb_hcd", "expect": "violation", "invariants": ["noWitnessConnectedEp0NormalComplete"], "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_wit_epn_normal_complete", "main": "vsf_musb_hcd", "expect": "violation", "invariants": ["noWitnessConnectedEpNNormalComplete"], "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_m9_urb_data_stall_safety", "main": "vsf_musb_hcd_m9_urb_data_stall", "expect": "pass", "invariants": ["invAll"], "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_m9_urb_data_stall_submitted", "main": "vsf_musb_hcd_m9_urb_data_stall", "expect": "violation", "temporal": "propSubmittedUrbResolves", "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_m9_urb_data_stall_connected", "main": "vsf_musb_hcd_m9_urb_data_stall", "expect": "violation", "temporal": "propConnectedUrbProgress", "source": "VSF spec vsf_musb_hcd"}, {"id": "vsf_musb_hcd_m10_init_null_deref", "main": "vsf_musb_hcd_m10_init_null_deref", "expect": "violation", "invariants": ["invAll"], "source": "VSF spec vsf_musb_hcd"}]}
module vsf_musb_hcd_core {
  const MODE: str

  pure val URB_IDS = Set(0, 1)
  pure val FIFO_SLOTS = Set(1, 2)
  pure val EP_NUM = 2
  pure val EP_MPS = 2

  type UrbState = {
    alloc: bool,
    isEp0: bool,
    dirIn: bool,
    isSetAddr: bool,
    totalBytes: int,
    actualBytes: int,
    ep0ShortSeen: bool,
    state: str,
    ep0Stage: str,
    epIdx: int,
    fifoSlot: int,
    fifoRegDir: str,
    isToFree: bool,
    pendingFreeMsg: bool,
    pendingFreeRetry: bool,
    inUrbList: bool,
    lastStatus: str,
    needFree: bool,
  }

  type HcdState = {
    hcdState: str,
    devPresent: bool,
    devAttached: bool,
    faddr: int,
    intrConnEn: bool,
    intrDisconEn: bool,
    intrTxEn: Set[int],
    intrRxEn: Set[int],
    epInMask: Set[int],
    epOutMask: Set[int],
    fifoUsed: Set[int],
    resetRetries: int,
    connEvtPending: bool,
    disconnEvtPending: bool,
    urbtab: int -> UrbState,
    uafDetected: bool,
    doubleFreeDetected: bool,
    rxOverflowDetected: bool,
    privReady: bool,
    nullDerefDetected: bool,
  }

  var hcd: HcdState
  val vars = hcd

  pure val emptyUrb: UrbState = {
    alloc: false,
    isEp0: false,
    dirIn: false,
    isSetAddr: false,
    totalBytes: 0,
    actualBytes: 0,
    ep0ShortSeen: false,
    state: "unalloc",
    ep0Stage: "idle",
    epIdx: -1,
    fifoSlot: 0,
    fifoRegDir: "none",
    isToFree: false,
    pendingFreeMsg: false,
    pendingFreeRetry: false,
    inUrbList: false,
    lastStatus: "none",
    needFree: false,
  }

  action init = {
    hcd' = {
      hcdState: "wait_hostmode",
      devPresent: false,
      devAttached: false,
      faddr: 0,
      intrConnEn: true,
      intrDisconEn: false,
      intrTxEn: Set(0),
      intrRxEn: Set(),
      epInMask: Set(0),
      epOutMask: Set(0),
      fifoUsed: Set(),
      resetRetries: 0,
      connEvtPending: false,
      disconnEvtPending: false,
      urbtab: URB_IDS.mapBy(_ => emptyUrb),
      uafDetected: false,
      doubleFreeDetected: false,
      rxOverflowDetected: false,
      privReady: false,
      nullDerefDetected: false,
    }
  }

  pure def hasActiveUrbOnEp(s: HcdState, isEp0: bool, dirIn: bool): bool =
    URB_IDS.exists(id =>
      val u = s.urbtab.get(id)
      u.inUrbList and u.isEp0 == isEp0 and (isEp0 or u.dirIn == dirIn)
    )

  pure def freeUrbResources(s: HcdState, id: int): HcdState = {
    val u = s.urbtab.get(id)
    val alreadyFreed = not(u.alloc)
    val releaseFifo = not(u.isEp0) and u.fifoSlot > 0
    val releaseEp = not(u.isEp0) and u.epIdx > 0 and MODE != "m2_ep_mask_leak"
    val nextFifo = if (releaseFifo) s.fifoUsed.exclude(Set(u.fifoSlot)) else s.fifoUsed
    val nextInMask = if (releaseEp and u.dirIn) s.epInMask.exclude(Set(u.epIdx)) else s.epInMask
    val nextOutMask = if (releaseEp and not(u.dirIn)) s.epOutMask.exclude(Set(u.epIdx)) else s.epOutMask
    val nextRxEn = if (releaseEp and u.dirIn) s.intrRxEn.exclude(Set(u.epIdx)) else s.intrRxEn
    val nextTxEn = if (releaseEp and not(u.dirIn)) s.intrTxEn.exclude(Set(u.epIdx)) else s.intrTxEn
    val keepDangling = MODE == "m1_uaf_on_cancel" and u.inUrbList
    val nextUrb =
      if (u.needFree)
        { ...emptyUrb, inUrbList: keepDangling, lastStatus: "freed" }
      else
        {
          ...u,
          ep0ShortSeen: false,
          state: "idle",
          ep0Stage: "idle",
          epIdx: -1,
          fifoSlot: 0,
          fifoRegDir: "none",
          isToFree: false,
          pendingFreeMsg: false,
          pendingFreeRetry: false,
          inUrbList: keepDangling,
          lastStatus: "canceled",
        }
    {
      ...s,
      fifoUsed: nextFifo,
      epInMask: nextInMask,
      epOutMask: nextOutMask,
      intrRxEn: nextRxEn,
      intrTxEn: nextTxEn,
      urbtab: s.urbtab.set(id, nextUrb),
      uafDetected: s.uafDetected or (keepDangling and u.needFree),
      doubleFreeDetected: s.doubleFreeDetected or alreadyFreed,
    }
  }

  action initAllocPriv = all {
    hcd.hcdState == "wait_hostmode",
    not(hcd.privReady),
    hcd' = { ...hcd, privReady: true },
  }

  action initTimerNullGuard = all {
    hcd.hcdState == "wait_hostmode",
    not(hcd.privReady),
    if (MODE == "m10_init_null_deref") {
      hcd' = { ...hcd, nullDerefDetected: true }
    } else {
      hcd' = hcd
    },
  }

  action enterHostMode = all {
    hcd.hcdState == "wait_hostmode",
    hcd.privReady,
    hcd' = { ...hcd, hcdState: "wait_connect" },
  }

  action plugDevice = all {
    hcd.hcdState == "wait_connect",
    not(hcd.devPresent),
    not(hcd.connEvtPending),
    hcd' = { ...hcd, devPresent: true, connEvtPending: hcd.intrConnEn },
  }

  action unplugDevice = all {
    hcd.devPresent,
    hcd.hcdState != "wait_hostmode",
    hcd' = {
      ...hcd,
      devPresent: false,
      disconnEvtPending: hcd.disconnEvtPending or (hcd.intrDisconEn and hcd.hcdState == "connected"),
    },
  }

  action edaHandleConn = all {
    hcd.connEvtPending,
    hcd.hcdState == "wait_connect",
    hcd' = {
      ...hcd,
      connEvtPending: false,
      faddr: 0,
      resetRetries: 0,
      hcdState: "wait_reset",
    },
  }

  action requestResetDev = all {
    hcd.hcdState == "connected",
    hcd.devAttached,
    not(hcd.disconnEvtPending),
    URB_IDS.forall(id => not(hcd.urbtab.get(id).inUrbList)),
    hcd' = {
      ...hcd,
      faddr: 0,
      resetRetries: 0,
      intrDisconEn: false,
      hcdState: "wait_reset",
    },
  }

  action resetTimerDeassert = all {
    hcd.hcdState == "wait_reset",
    hcd' = { ...hcd, hcdState: "wait_reset_clear", resetRetries: 0 },
  }

  action resetTimerCheckConnected = all {
    hcd.hcdState == "wait_reset_clear",
    hcd.devPresent,
    hcd' = {
      ...hcd,
      hcdState: "connected",
      devAttached: true,
      intrConnEn: false,
      intrDisconEn: true,
      resetRetries: 0,
    },
  }

  action resetTimerRetryOrTimeout = all {
    hcd.hcdState == "wait_reset_clear",
    not(hcd.devPresent),
    if (hcd.resetRetries < 1 or MODE == "m5_reset_hang") {
      hcd' = { ...hcd, resetRetries: if (hcd.resetRetries < 1) hcd.resetRetries + 1 else hcd.resetRetries }
    } else {
      val s0 = {
        ...hcd,
        hcdState: "wait_connect",
        devAttached: false,
        faddr: 0,
        intrConnEn: true,
        intrDisconEn: false,
        resetRetries: 0,
      }
      val s1 = freeUrbResources(s0, 0)
      val s2 = if (s0.urbtab.get(0).alloc) s1 else s0
      val s3 = if (s2.urbtab.get(1).alloc) freeUrbResources(s2, 1) else s2
      hcd' = s3
    },
  }

  action edaHandleDisconn = all {
    hcd.disconnEvtPending,
    hcd.hcdState == "connected",
    val base = {
      ...hcd,
      disconnEvtPending: false,
      hcdState: "wait_connect",
      devAttached: false,
      faddr: 0,
      intrConnEn: true,
      intrDisconEn: false,
      epInMask: Set(0),
      epOutMask: Set(0),
      intrRxEn: Set(),
      intrTxEn: Set(0),
    }
    val u0 = base.urbtab.get(0)
    val s1 = if (u0.alloc) {
      val freed0 = freeUrbResources(base, 0)
      if (MODE == "m4_double_free_disconn" and u0.inUrbList and u0.pendingFreeMsg)
        { ...freed0, urbtab: freed0.urbtab.set(0, { ...freed0.urbtab.get(0), inUrbList: false, pendingFreeMsg: true, pendingFreeRetry: false }) }
      else
        { ...freed0, urbtab: freed0.urbtab.set(0, { ...freed0.urbtab.get(0), inUrbList: false, pendingFreeMsg: false, pendingFreeRetry: false }) }
    } else base
    val u1 = s1.urbtab.get(1)
    val s2 = if (u1.alloc) {
      val freed1 = freeUrbResources(s1, 1)
      if (MODE == "m4_double_free_disconn" and u1.inUrbList and u1.pendingFreeMsg)
        { ...freed1, urbtab: freed1.urbtab.set(1, { ...freed1.urbtab.get(1), inUrbList: false, pendingFreeMsg: true, pendingFreeRetry: false }) }
      else
        { ...freed1, urbtab: freed1.urbtab.set(1, { ...freed1.urbtab.get(1), inUrbList: false, pendingFreeMsg: false, pendingFreeRetry: false }) }
    } else s1
    hcd' = s2,
  }

  action allocUrb(id: int): bool = all {
    hcd.hcdState == "connected",
    hcd.devAttached,
    not(hcd.urbtab.get(id).alloc),
    not(hcd.urbtab.get(id).inUrbList),
    not(hcd.urbtab.get(id).pendingFreeMsg),
    not(hcd.urbtab.get(id).pendingFreeRetry),
    val isEp0 = (id == 0)
    nondet dirIn = oneOf(Bool)
    nondet needFree = oneOf(Bool)
    val nextUrb: UrbState = {
      ...emptyUrb,
      alloc: true,
      isEp0: isEp0,
      dirIn: dirIn,
      isSetAddr: false,
      state: "idle",
      needFree: needFree,
    }
    hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, nextUrb) },
  }

  action submitUrb(id: int): bool = {
    val u = hcd.urbtab.get(id)
    all {
      hcd.hcdState == "connected",
      hcd.devAttached,
      u.alloc and u.state == "idle" and not(u.inUrbList) and not(u.isToFree) and not(u.pendingFreeMsg) and not(u.pendingFreeRetry),
      not(hasActiveUrbOnEp(hcd, u.isEp0, u.dirIn)),
      if (u.isEp0) {
        nondet totalBytes = oneOf(Set(0, 4))
        nondet isSetAddr = oneOf(if (not(u.dirIn) and totalBytes == 0) Set(false, true) else Set(false))
        val nextU: UrbState = {
          ...u,
          totalBytes: totalBytes,
          actualBytes: 0,
          ep0ShortSeen: false,
          isSetAddr: isSetAddr,
          state: "submitting",
          ep0Stage: "setup",
          epIdx: 0,
          fifoSlot: 0,
          fifoRegDir: "ep0",
          inUrbList: true,
          lastStatus: "pending",
        }
        hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, nextU) }
      } else {
        val needAlloc = (u.epIdx < 0)
        val curMask = if (u.dirIn) hcd.epInMask else hcd.epOutMask
        val freeEps = Set(1).exclude(curMask)
        val freeFifos = FIFO_SLOTS.exclude(hcd.fifoUsed)
        all {
          if (needAlloc) (freeEps.size() > 0 and freeFifos.size() > 0) else true,
          nondet totalBytes = oneOf(Set(2, 4))
          val chosenEp = if (needAlloc) 1 else u.epIdx
          val chosenFifo = if (needAlloc) (if (freeFifos.contains(1)) 1 else 2) else u.fifoSlot
          val programmedDir =
            if (MODE == "m3_wrong_fifo_dir") (if (u.dirIn) "tx" else "rx")
            else (if (u.dirIn) "rx" else "tx")
          val nextU: UrbState = {
            ...u,
            totalBytes: totalBytes,
            actualBytes: 0,
            ep0ShortSeen: false,
            state: "submitting",
            ep0Stage: "idle",
            epIdx: chosenEp,
            fifoSlot: chosenFifo,
            fifoRegDir: programmedDir,
            inUrbList: true,
            lastStatus: "pending",
          }
          hcd' = {
            ...hcd,
            epInMask: if (needAlloc and u.dirIn) hcd.epInMask.union(Set(chosenEp)) else hcd.epInMask,
            epOutMask: if (needAlloc and not(u.dirIn)) hcd.epOutMask.union(Set(chosenEp)) else hcd.epOutMask,
            intrRxEn: if (needAlloc and u.dirIn) hcd.intrRxEn.union(Set(chosenEp)) else hcd.intrRxEn,
            intrTxEn: if (needAlloc and not(u.dirIn)) hcd.intrTxEn.union(Set(chosenEp)) else hcd.intrTxEn,
            fifoUsed: if (needAlloc) hcd.fifoUsed.union(Set(chosenFifo)) else hcd.fifoUsed,
            urbtab: hcd.urbtab.set(id, nextU),
          }
        }
      },
    }
  }

  action epIrqProgress(id: int): bool = {
    val u = hcd.urbtab.get(id)
    all {
      u.inUrbList and u.state == "submitting",
      not(u.pendingFreeMsg),
      not(u.pendingFreeRetry),
      not(MODE == "m9_urb_data_stall" and not(u.isEp0) and not(u.isToFree) and hcd.hcdState == "connected"),
      if (u.isToFree) {
        val keepInList = MODE == "m1_uaf_on_cancel" or MODE == "m4_double_free_disconn"
        nondet postFail = oneOf(Set(false, true))
        val nextU =
          if (postFail) {
            if (MODE == "m8_cancel_msg_drop") {
              { ...u, inUrbList: keepInList, pendingFreeMsg: false, pendingFreeRetry: false }
            } else {
              { ...u, inUrbList: keepInList, pendingFreeMsg: false, pendingFreeRetry: true }
            }
          } else {
            { ...u, inUrbList: keepInList, pendingFreeMsg: true, pendingFreeRetry: false }
          }
        hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, nextU) }
      } else if (hcd.hcdState != "connected") {
        val nextU = {
          ...u,
          ep0ShortSeen: false,
          state: "idle",
          ep0Stage: "idle",
          inUrbList: false,
          lastStatus: "fail",
        }
        hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, nextU) }
      } else if (u.isEp0) {
        if (u.ep0Stage == "setup") {
          val nextStage = if (u.totalBytes == 0) "status" else "data"
          hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, { ...u, ep0Stage: nextStage }) }
        } else if (u.ep0Stage == "data") {
          val rem = u.totalBytes - u.actualBytes
          val expected = if (rem > EP_MPS) EP_MPS else rem
          if (u.dirIn) {
            nondet rxBytes = oneOf(Set(0, 1, expected))
            val shortPkt = rxBytes < EP_MPS
            val overflow = (MODE == "m5_rx_overflow" and not(shortPkt) and u.actualBytes + rxBytes == u.totalBytes)
            val reportedActual = if (overflow) u.actualBytes + rxBytes + 1 else u.actualBytes + rxBytes
            val enterStatus =
              if (MODE == "m7_ep0_ignore_short_in") (reportedActual >= u.totalBytes)
              else (shortPkt or reportedActual >= u.totalBytes)
            val nextStage = if (enterStatus) "status" else "data"
            hcd' = {
              ...hcd,
              urbtab: hcd.urbtab.set(id, {
                ...u,
                actualBytes: reportedActual,
                ep0ShortSeen: u.ep0ShortSeen or shortPkt,
                ep0Stage: nextStage,
              }),
              rxOverflowDetected: hcd.rxOverflowDetected or overflow,
            }
          } else {
            val reportedActual = u.actualBytes + expected
            val nextStage = if (reportedActual >= u.totalBytes) "status" else "data"
            hcd' = {
              ...hcd,
              urbtab: hcd.urbtab.set(id, { ...u, actualBytes: reportedActual, ep0Stage: nextStage }),
            }
          }
        } else {
          val nextFaddr = if (u.isSetAddr) 1 else hcd.faddr
          val nextU = {
            ...u,
            ep0ShortSeen: false,
            state: "idle",
            ep0Stage: "idle",
            inUrbList: false,
            lastStatus: if (u.ep0ShortSeen) "short_ok" else "ok",
          }
          hcd' = { ...hcd, faddr: nextFaddr, urbtab: hcd.urbtab.set(id, nextU) }
        }
      } else {
        val rem = u.totalBytes - u.actualBytes
        val expected = if (rem > EP_MPS) EP_MPS else rem
        nondet rxBytes = oneOf(if (u.dirIn and u.actualBytes + expected < u.totalBytes) Set(1, expected) else Set(expected))
        val shortPkt = u.dirIn and rxBytes < EP_MPS
        val overflow = (MODE == "m5_rx_overflow" and u.dirIn and not(shortPkt) and u.actualBytes + rxBytes == u.totalBytes)
        val reportedActual = if (overflow) u.actualBytes + rxBytes + 1 else u.actualBytes + rxBytes
        val done = shortPkt or (reportedActual >= u.totalBytes)
        val nextU = if (done) {
          {
            ...u,
            actualBytes: reportedActual,
            state: "idle",
            inUrbList: false,
            lastStatus: if (shortPkt) "short_ok" else "ok",
          }
        } else {
          { ...u, actualBytes: reportedActual }
        }
        hcd' = {
          ...hcd,
          urbtab: hcd.urbtab.set(id, nextU),
          rxOverflowDetected: hcd.rxOverflowDetected or overflow,
        }
      },
    }
  }

  action epIrqError(id: int): bool = {
    val u = hcd.urbtab.get(id)
    all {
      hcd.hcdState == "connected",
      u.inUrbList and u.state == "submitting",
      not(u.isToFree) and not(u.pendingFreeMsg) and not(u.pendingFreeRetry),
      nondet errKind = oneOf(Set("stall", "nak_timeout", "bus_err"))
      val nextU = {
        ...u,
        ep0ShortSeen: false,
        state: "idle",
        ep0Stage: "idle",
        inUrbList: false,
        lastStatus: errKind,
      }
      hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, nextU) },
    }
  }

  action freeUrb(id: int): bool = {
    val u = hcd.urbtab.get(id)
    all {
      u.alloc,
      not(u.isToFree),
      not(u.pendingFreeMsg),
      not(u.pendingFreeRetry),
      if (u.state != "idle") {
        hcd' = { ...hcd, urbtab: hcd.urbtab.set(id, { ...u, isToFree: true }) }
      } else {
        hcd' = freeUrbResources(hcd, id)
      },
    }
  }

  action edaHandleFreeMsg(id: int): bool = {
    val u = hcd.urbtab.get(id)
    all {
      u.pendingFreeMsg,
      val freed = freeUrbResources(hcd, id)
      val cleared = { ...freed.urbtab.get(id), pendingFreeMsg: false }
      hcd' = { ...freed, urbtab: freed.urbtab.set(id, cleared) },
    }
  }

  action edaHandleFreeTimer(id: int): bool = {
    val u = hcd.urbtab.get(id)
    all {
      u.pendingFreeRetry,
      val freed = freeUrbResources(hcd, id)
      val cleared = { ...freed.urbtab.get(id), pendingFreeRetry: false }
      hcd' = { ...freed, urbtab: freed.urbtab.set(id, cleared) },
    }
  }

  action step = any {
    initAllocPriv,
    initTimerNullGuard,
    enterHostMode,
    plugDevice,
    unplugDevice,
    edaHandleConn,
    requestResetDev,
    resetTimerDeassert,
    resetTimerCheckConnected,
    resetTimerRetryOrTimeout,
    edaHandleDisconn,
    allocUrb(0),
    allocUrb(1),
    submitUrb(0),
    submitUrb(1),
    epIrqProgress(0),
    epIrqProgress(1),
    epIrqError(0),
    epIrqError(1),
    freeUrb(0),
    freeUrb(1),
    edaHandleFreeMsg(0),
    edaHandleFreeMsg(1),
    edaHandleFreeTimer(0),
    edaHandleFreeTimer(1),
  }

  val invNoDanglingUrb = all {
    not(hcd.uafDetected),
    URB_IDS.forall(id =>
      val u = hcd.urbtab.get(id)
      u.inUrbList implies u.alloc
    ),
  }

  val invNoDoubleFree = not(hcd.doubleFreeDetected)

  val invActualLenBounded = all {
    not(hcd.rxOverflowDetected),
    URB_IDS.forall(id =>
      val u = hcd.urbtab.get(id)
      u.actualBytes >= 0 and u.actualBytes <= u.totalBytes
    ),
  }

  val invEp0ShortTerminatesData = URB_IDS.forall(id =>
    val u = hcd.urbtab.get(id)
    (u.alloc and u.isEp0 and u.ep0ShortSeen) implies (u.ep0Stage != "data")
  )

  val invPendingFreeTracked = URB_IDS.forall(id =>
    val u = hcd.urbtab.get(id)
    (u.alloc and u.isToFree and not(u.inUrbList)) implies (u.pendingFreeMsg or u.pendingFreeRetry)
  )

  val invFifoDirMatchesHostMode = URB_IDS.forall(id =>
    val u = hcd.urbtab.get(id)
    (u.alloc and not(u.isEp0) and u.fifoSlot > 0) implies
      (u.fifoRegDir == (if (u.dirIn) "rx" else "tx"))
  )

  val invEpMaskExact = all {
    hcd.epInMask.contains(0),
    hcd.epOutMask.contains(0),
    hcd.intrTxEn.contains(0),
    not(hcd.intrRxEn.contains(0)),
    hcd.intrRxEn == hcd.epInMask.exclude(Set(0)),
    hcd.intrTxEn.exclude(Set(0)) == hcd.epOutMask.exclude(Set(0)),
    val ownedIn = URB_IDS.filter(id =>
      val u = hcd.urbtab.get(id)
      u.alloc and not(u.isEp0) and u.dirIn and u.epIdx > 0
    ).map(id => hcd.urbtab.get(id).epIdx)
    val ownedOut = URB_IDS.filter(id =>
      val u = hcd.urbtab.get(id)
      u.alloc and not(u.isEp0) and not(u.dirIn) and u.epIdx > 0
    ).map(id => hcd.urbtab.get(id).epIdx)
    hcd.epInMask.exclude(Set(0)) == ownedIn and hcd.epOutMask.exclude(Set(0)) == ownedOut,
  }

  val invFifoExact = all {
    not(hcd.fifoUsed.contains(0)),
    hcd.fifoUsed.subseteq(FIFO_SLOTS),
    val ownedFifos = URB_IDS.filter(id =>
      val u = hcd.urbtab.get(id)
      u.alloc and not(u.isEp0) and u.fifoSlot > 0
    ).map(id => hcd.urbtab.get(id).fifoSlot)
    hcd.fifoUsed == ownedFifos,
  }

  val invPortConsistency = all {
    (hcd.hcdState == "wait_hostmode" or hcd.hcdState == "wait_connect") implies (
      not(hcd.devAttached) and hcd.faddr == 0
    ),
    (hcd.hcdState == "wait_reset") implies (hcd.faddr == 0),
    (hcd.hcdState == "connected") implies hcd.devAttached,
    not(hcd.intrConnEn and hcd.intrDisconEn),
  }

  val invNoNullDeref = not(hcd.nullDerefDetected)

  invariant invAll = all {
    invNoNullDeref,
    invNoDanglingUrb,
    invNoDoubleFree,
    invActualLenBounded,
    invEp0ShortTerminatesData,
    invPendingFreeTracked,
    invFifoDirMatchesHostMode,
    invEpMaskExact,
    invFifoExact,
    invPortConsistency,
  }

  val witnessConnected = hcd.hcdState == "connected" and hcd.devAttached
  val witnessEp0ControlInComplete =
    hcd.urbtab.get(0).alloc and hcd.urbtab.get(0).dirIn and hcd.urbtab.get(0).lastStatus == "ok" and hcd.urbtab.get(0).actualBytes == 4
  val witnessEp0ControlInShortPrefix =
    hcd.urbtab.get(0).alloc and hcd.urbtab.get(0).dirIn and hcd.urbtab.get(0).lastStatus == "short_ok" and hcd.urbtab.get(0).actualBytes > 0 and hcd.urbtab.get(0).actualBytes < hcd.urbtab.get(0).totalBytes
  val witnessEp0ControlInZlp =
    hcd.urbtab.get(0).alloc and hcd.urbtab.get(0).dirIn and hcd.urbtab.get(0).lastStatus == "short_ok" and hcd.urbtab.get(0).actualBytes == 0 and hcd.urbtab.get(0).totalBytes > 0
  val witnessEp0SetAddress = hcd.faddr == 1 and hcd.urbtab.get(0).lastStatus == "ok"
  val witnessEpNTransferComplete =
    hcd.urbtab.get(1).alloc and hcd.urbtab.get(1).lastStatus == "ok" and hcd.urbtab.get(1).actualBytes == 4
  val witnessEpNShortPacket =
    hcd.urbtab.get(1).alloc and hcd.urbtab.get(1).lastStatus == "short_ok" and hcd.urbtab.get(1).actualBytes < hcd.urbtab.get(1).totalBytes
  val witnessTransferError =
    URB_IDS.exists(id => hcd.urbtab.get(id).lastStatus == "stall" or hcd.urbtab.get(id).lastStatus == "nak_timeout")
  val witnessCancelInFlight =
    URB_IDS.exists(id => hcd.urbtab.get(id).lastStatus == "canceled" or hcd.urbtab.get(id).lastStatus == "freed")
  val witnessCancelMsgRejectPending =
    URB_IDS.exists(id => hcd.urbtab.get(id).pendingFreeRetry)
  val witnessDisconnectCleanup =
    hcd.hcdState == "wait_connect" and not(hcd.devAttached) and hcd.epInMask == Set(0) and hcd.epOutMask == Set(0) and hcd.fifoUsed == Set()
      and URB_IDS.exists(id => hcd.urbtab.get(id).lastStatus == "canceled" or hcd.urbtab.get(id).lastStatus == "freed")
  val witnessResetTimeout =
    hcd.hcdState == "wait_reset_clear" and not(hcd.devPresent) and hcd.resetRetries == 1

  val noWitnessConnectedEp0NormalComplete =
    not(hcd.hcdState == "connected" and hcd.devAttached and witnessEp0ControlInComplete)
  val noWitnessConnectedEpNNormalComplete =
    not(hcd.hcdState == "connected" and hcd.devAttached and witnessEpNTransferComplete)

  temporal propSubmittedUrbResolves =
    (epIrqProgress(0).weakFair(vars)
      and epIrqProgress(1).weakFair(vars)
      and edaHandleFreeMsg(0).weakFair(vars)
      and edaHandleFreeMsg(1).weakFair(vars)
      and edaHandleFreeTimer(0).weakFair(vars)
      and edaHandleFreeTimer(1).weakFair(vars)
      and edaHandleDisconn.weakFair(vars)
      and resetTimerDeassert.weakFair(vars)
      and resetTimerCheckConnected.weakFair(vars)
      and resetTimerRetryOrTimeout.weakFair(vars)) implies
      always(URB_IDS.forall(id =>
        (hcd.urbtab.get(id).state == "submitting") implies
          eventually(hcd.urbtab.get(id).state != "submitting")
      ))

  temporal propConnectedUrbProgress =
    (epIrqProgress(0).weakFair(vars)
      and epIrqProgress(1).weakFair(vars)) implies
      always(URB_IDS.forall(id =>
        (hcd.hcdState == "connected" and hcd.urbtab.get(id).state == "submitting" and not(hcd.urbtab.get(id).isToFree)) implies
          eventually(
            hcd.hcdState != "connected"
              or hcd.urbtab.get(id).isToFree
              or (hcd.urbtab.get(id).state == "idle"
                and Set("ok", "short_ok", "stall", "nak_timeout", "bus_err").contains(hcd.urbtab.get(id).lastStatus))
          )
      ))

  temporal propResetResolves =
    (resetTimerDeassert.weakFair(vars)
      and resetTimerCheckConnected.weakFair(vars)
      and resetTimerRetryOrTimeout.weakFair(vars)) implies
      always(
        (hcd.hcdState == "wait_reset" or hcd.hcdState == "wait_reset_clear") implies
          eventually(hcd.hcdState == "connected" or hcd.hcdState == "wait_connect")
      )
}

module vsf_musb_hcd {
  import vsf_musb_hcd_core(MODE = "contract").*
}

module vsf_musb_hcd_m1_uaf_on_cancel {
  import vsf_musb_hcd_core(MODE = "m1_uaf_on_cancel").*
}

module vsf_musb_hcd_m2_ep_mask_leak {
  import vsf_musb_hcd_core(MODE = "m2_ep_mask_leak").*
}

module vsf_musb_hcd_m3_wrong_fifo_dir {
  import vsf_musb_hcd_core(MODE = "m3_wrong_fifo_dir").*
}

module vsf_musb_hcd_m4_double_free_disconn {
  import vsf_musb_hcd_core(MODE = "m4_double_free_disconn").*
}

module vsf_musb_hcd_m5_rx_overflow {
  import vsf_musb_hcd_core(MODE = "m5_rx_overflow").*
}

module vsf_musb_hcd_m6_reset_hang {
  import vsf_musb_hcd_core(MODE = "m5_reset_hang").*
}

module vsf_musb_hcd_m7_ep0_ignore_short_in {
  import vsf_musb_hcd_core(MODE = "m7_ep0_ignore_short_in").*
}

module vsf_musb_hcd_m8_cancel_msg_drop {
  import vsf_musb_hcd_core(MODE = "m8_cancel_msg_drop").*
}

module vsf_musb_hcd_m9_urb_data_stall {
  import vsf_musb_hcd_core(MODE = "m9_urb_data_stall").*
}

module vsf_musb_hcd_m10_init_null_deref {
  import vsf_musb_hcd_core(MODE = "m10_init_null_deref").*
}
