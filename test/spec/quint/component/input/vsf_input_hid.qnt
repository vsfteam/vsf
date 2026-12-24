// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_input_hid_safety", "main": "vsf_input_hid", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_inductive", "main": "vsf_input_hid", "expect": "pass", "init": "initInductive", "invariants": ["invInductive"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_liveness_parse", "main": "vsf_input_hid", "expect": "pass", "temporal": "propParseCompletes", "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_liveness_dispatch", "main": "vsf_input_hid", "expect": "pass", "temporal": "propDispatchCompletes", "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_liveness_free", "main": "vsf_input_hid", "expect": "pass", "temporal": "propFreeCompletes", "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_witness_push_pop", "main": "vsf_input_hid", "expect": "violation", "invariants": ["noWitnessPushPopRestored"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_witness_report_id_delta", "main": "vsf_input_hid", "expect": "violation", "invariants": ["noWitnessReportIdDeltaDispatch"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_witness_gamepad_delta", "main": "vsf_input_hid", "expect": "violation", "invariants": ["noWitnessGamepadDeltaDispatch"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_witness_parse_fail_rollback", "main": "vsf_input_hid", "expect": "violation", "invariants": ["noWitnessParseFailCleanRollback"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_witness_disconnect_free", "main": "vsf_input_hid", "expect": "violation", "invariants": ["noWitnessDisconnectCleanFree"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_trunc_oob", "main": "vsf_input_hid_mut_trunc_oob", "expect": "violation", "invariants": ["invNoParseOob"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_push_pop_noop", "main": "vsf_input_hid_mut_push_pop_noop", "expect": "violation", "invariants": ["invPushPopSound"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_coll_underflow", "main": "vsf_input_hid_mut_coll_underflow", "expect": "violation", "invariants": ["invCollectionSound"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_report_id_len", "main": "vsf_input_hid_mut_report_id_len", "expect": "violation", "invariants": ["invNoInputOob"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_short_buf_oob", "main": "vsf_input_hid_mut_short_buf_oob", "expect": "violation", "invariants": ["invNoInputOob"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_free_on_parse_fail", "main": "vsf_input_hid_mut_free_on_parse_fail", "expect": "violation", "invariants": ["invLifecycleSound"], "source": "test/spec/quint/README.md §vsf_input_hid"}, {"id": "vsf_input_hid_mut_dup_notifier", "main": "vsf_input_hid_mut_dup_notifier", "expect": "violation", "invariants": ["invNotifierSound"], "source": "test/spec/quint/README.md §vsf_input_hid"}]}
module vsf_input_hid_core {
  const MODE: str

  pure val PHASES = Set("detached", "parsing", "ready", "dispatching", "freeing", "freed")
  pure val USAGE_KINDS = Set("none", "list", "range")
  pure val DISPATCH_KINDS = Set("none", "hid", "gamepad")
  pure val NOTIFIER_MASKS = Set("none", "hid", "gamepad", "both")
  pure val MAX_DEPTH = 2

  type InputHidState = {
    phase: str,
    collDepth: int,
    pushDepth: int,
    globalPage: int,
    savedPage: int,
    localUsageKind: str,
    reportSizeValid: bool,
    reportCountValid: bool,
    onNewCalled: bool,
    reportHasId: bool,
    hasInputReport: bool,
    reportAlloc: bool,
    valueBufAlloc: bool,
    prevVal: int,
    curVal: int,
    isRel: bool,
    dispatchKind: str,
    dispatchChanged: bool,
    broadcastCount: int,
    syncEmitted: bool,
    n0Reg: bool,
    n0Mask: str,
    n1Reg: bool,
    n1Mask: str,
    parseOobErr: bool,
    pushPopErr: bool,
    collErr: bool,
    inputOobErr: bool,
    lifecycleErr: bool,
    notifierErr: bool,
    lastOp: str,
  }

  var st: InputHidState
  val vars = st

  pure def maskMatches(mask: str, kind: str): bool =
    if (kind == "hid") mask == "hid" or mask == "both"
    else if (kind == "gamepad") mask == "gamepad" or mask == "both"
    else false

  pure def expectedBroadcasts(s: InputHidState, kind: str): int =
    (if (s.n0Reg and maskMatches(s.n0Mask, kind)) 1 else 0)
      + (if (s.n1Reg and maskMatches(s.n1Mask, kind)) 1 else 0)

  pure def expectedBroadcastsFromMasks(n0Mask: str, n1Mask: str, kind: str): int =
    (if (n0Mask != "none" and maskMatches(n0Mask, kind)) 1 else 0)
      + (if (n1Mask != "none" and maskMatches(n1Mask, kind)) 1 else 0)

  pure def resetParser(s: InputHidState): InputHidState = {
    ...s,
    collDepth: 0,
    pushDepth: 0,
    globalPage: 0,
    savedPage: 0,
    localUsageKind: "none",
    reportSizeValid: false,
    reportCountValid: false,
  }

  pure def resetDevice(s: InputHidState, nextPhase: str, op: str): InputHidState = {
    ...resetParser(s),
    phase: nextPhase,
    onNewCalled: false,
    reportHasId: false,
    hasInputReport: false,
    reportAlloc: false,
    valueBufAlloc: false,
    prevVal: 0,
    curVal: 0,
    isRel: false,
    dispatchKind: "none",
    dispatchChanged: false,
    broadcastCount: 0,
    syncEmitted: false,
    lastOp: op,
  }

  action init = {
    st' = {
      phase: "detached",
      collDepth: 0,
      pushDepth: 0,
      globalPage: 0,
      savedPage: 0,
      localUsageKind: "none",
      reportSizeValid: false,
      reportCountValid: false,
      onNewCalled: false,
      reportHasId: false,
      hasInputReport: false,
      reportAlloc: false,
      valueBufAlloc: false,
      prevVal: 0,
      curVal: 0,
      isRel: false,
      dispatchKind: "none",
      dispatchChanged: false,
      broadcastCount: 0,
      syncEmitted: false,
      n0Reg: false,
      n0Mask: "none",
      n1Reg: false,
      n1Mask: "none",
      parseOobErr: false,
      pushPopErr: false,
      collErr: false,
      inputOobErr: false,
      lifecycleErr: false,
      notifierErr: false,
      lastOp: "none",
    }
  }

  action parseStart = all {
    st.phase == "detached" or st.phase == "freed",
    st' = resetDevice(st, "parsing", "none"),
  }

  action parseGlobal = all {
    st.phase == "parsing",
    nondet gItem = oneOf(Set("usage_page", "report_size", "report_count", "report_id", "push", "pop"))
    nondet truncated = oneOf(Bool)
    nondet validVal = oneOf(Bool)
    if (truncated) {
      if (MODE == "trunc_oob") {
        st' = { ...st, parseOobErr: true, lastOp: "none" }
      } else {
        st' = resetDevice(st, "detached", "parse_fail_clean")
      }
    } else if (gItem == "usage_page") {
      st' = { ...st, globalPage: if (validVal) 1 else 0, lastOp: "none" }
    } else if (gItem == "report_size") {
      st' = { ...st, reportSizeValid: validVal, lastOp: "none" }
    } else if (gItem == "report_count") {
      st' = { ...st, reportCountValid: validVal, lastOp: "none" }
    } else if (gItem == "report_id") {
      st' = { ...st, reportHasId: true, lastOp: "none" }
    } else if (gItem == "push") {
      if (MODE == "push_pop_noop") {
        st' = { ...st, pushPopErr: true, lastOp: "none" }
      } else if (st.pushDepth < MAX_DEPTH) {
        st' = {
          ...st,
          pushDepth: st.pushDepth + 1,
          savedPage: st.globalPage,
          lastOp: "none",
        }
      } else {
        st' = resetDevice(st, "detached", "parse_fail_clean")
      }
    } else {
      if (st.pushDepth == 0) {
        if (MODE == "push_pop_noop") {
          st' = { ...st, pushPopErr: true, lastOp: "none" }
        } else {
          st' = resetDevice(st, "detached", "parse_fail_clean")
        }
      } else {
        st' = {
          ...st,
          pushDepth: st.pushDepth - 1,
          globalPage: st.savedPage,
          savedPage: if (st.pushDepth == 1) 0 else st.savedPage,
          lastOp: "parse_pop",
        }
      }
    }
  }

  action parseLocal = all {
    st.phase == "parsing",
    nondet kind = oneOf(Set("list", "range"))
    nondet rangeValid = oneOf(Bool)
    if (kind == "range" and not(rangeValid)) {
      st' = resetDevice(st, "detached", "parse_fail_clean")
    } else {
      st' = { ...st, localUsageKind: kind, lastOp: if (st.lastOp == "parse_pop") "parse_pop" else "none" }
    }
  }

  action parseMain = all {
    st.phase == "parsing",
    nondet mItem = oneOf(Set("collection", "end_collection", "input", "output_feature"))
    nondet isRel = oneOf(Bool)
    nondet allocOk = oneOf(Bool)
    if (mItem == "collection") {
      if (st.collDepth < MAX_DEPTH) {
        st' = {
          ...st,
          collDepth: st.collDepth + 1,
          localUsageKind: "none",
          lastOp: "none",
        }
      } else {
        st' = resetDevice(st, "detached", "parse_fail_clean")
      }
    } else if (mItem == "end_collection") {
      if (st.collDepth == 0) {
        if (MODE == "coll_underflow") {
          st' = { ...st, collErr: true, lastOp: "none" }
        } else {
          st' = resetDevice(st, "detached", "parse_fail_clean")
        }
      } else {
        st' = {
          ...st,
          collDepth: st.collDepth - 1,
          localUsageKind: "none",
          lastOp: "none",
        }
      }
    } else if (mItem == "input") {
      if (not(allocOk) or not(st.reportSizeValid) or not(st.reportCountValid) or st.localUsageKind == "none") {
        val badFree = MODE == "free_on_parse_fail" and not(st.onNewCalled)
        st' = {
          ...resetDevice(st, "detached", "parse_fail_clean"),
          lifecycleErr: st.lifecycleErr or badFree,
        }
      } else {
        st' = {
          ...st,
          hasInputReport: true,
          reportAlloc: true,
          isRel: isRel,
          localUsageKind: "none",
          lastOp: if (st.lastOp == "parse_pop") "parse_input_after_pop" else "none",
        }
      }
    } else {
      if (not(allocOk)) {
        val badFree = MODE == "free_on_parse_fail" and not(st.onNewCalled)
        st' = {
          ...resetDevice(st, "detached", "parse_fail_clean"),
          lifecycleErr: st.lifecycleErr or badFree,
        }
      } else {
        st' = {
          ...st,
          reportAlloc: true,
          localUsageKind: "none",
          lastOp: "none",
        }
      }
    }
  }

  action parseFinish = all {
    st.phase == "parsing",
    if (st.collDepth == 0 and st.pushDepth == 0 and st.hasInputReport) {
      st' = {
        ...resetParser(st),
        phase: "ready",
        onNewCalled: true,
        lastOp: if (st.lastOp == "parse_input_after_pop") "parse_ok_after_pop" else "none",
      }
    } else {
      val badFree = MODE == "free_on_parse_fail" and not(st.onNewCalled)
      st' = {
        ...resetDevice(st, "detached", "parse_fail_clean"),
        lifecycleErr: st.lifecycleErr or badFree,
      }
    }
  }

  action notifierRegister = all {
    st.phase != "dispatching",
    nondet idx = oneOf(Set(0, 1))
    nondet mask = oneOf(Set("hid", "gamepad", "both"))
    if (idx == 0) {
      if (st.n0Reg) {
        if (MODE == "dup_notifier") {
          st' = { ...st, notifierErr: true, lastOp: "none" }
        } else {
          st' = st
        }
      } else {
        st' = { ...st, n0Reg: true, n0Mask: mask, lastOp: "none" }
      }
    } else {
      if (st.n1Reg) {
        if (MODE == "dup_notifier") {
          st' = { ...st, notifierErr: true, lastOp: "none" }
        } else {
          st' = st
        }
      } else {
        st' = { ...st, n1Reg: true, n1Mask: mask, lastOp: "none" }
      }
    }
  }

  action notifierUnregister = all {
    st.phase != "dispatching",
    nondet idx = oneOf(Set(0, 1))
    if (idx == 0 and st.n0Reg) {
      st' = { ...st, n0Reg: false, n0Mask: "none", lastOp: "none" }
    } else if (idx == 1 and st.n1Reg) {
      st' = { ...st, n1Reg: false, n1Mask: "none", lastOp: "none" }
    } else {
      st' = st
    }
  }

  action processInputStart = all {
    st.phase == "ready",
    nondet kind = oneOf(Set("hid", "gamepad"))
    nondet incoming = oneOf(Set(0, 1))
    nondet idMatch = oneOf(Bool)
    nondet lenSufficient = oneOf(Bool)
    nondet allocOk = oneOf(Bool)
    if (kind == "hid") {
      if (not(idMatch)) {
        st' = { ...st, lastOp: "none" }
      } else if (st.reportHasId and MODE == "report_id_len") {
        st' = { ...st, inputOobErr: true, lastOp: "none" }
      } else if (not(lenSufficient)) {
        if (MODE == "short_buf_oob") {
          st' = { ...st, inputOobErr: true, lastOp: "none" }
        } else {
          st' = { ...st, lastOp: "none" }
        }
      } else if (not(st.valueBufAlloc) and not(allocOk)) {
        st' = { ...st, lastOp: "none" }
      } else {
        val changed = if (st.isRel) incoming != 0 else incoming != st.prevVal
        st' = {
          ...st,
          phase: "dispatching",
          valueBufAlloc: true,
          curVal: incoming,
          dispatchKind: "hid",
          dispatchChanged: changed,
          broadcastCount: if (changed) expectedBroadcasts(st, "hid") else 0,
          syncEmitted: false,
          lastOp: "none",
        }
      }
    } else {
      val changed = incoming != st.prevVal
      st' = {
        ...st,
        phase: "dispatching",
        curVal: incoming,
        dispatchKind: "gamepad",
        dispatchChanged: changed,
        broadcastCount: if (changed) expectedBroadcasts(st, "gamepad") else 0,
        syncEmitted: false,
        lastOp: "none",
      }
    }
  }

  action processInputFinish = all {
    st.phase == "dispatching",
    st' = {
      ...st,
      phase: "ready",
      prevVal: st.curVal,
      dispatchKind: "none",
      dispatchChanged: false,
      broadcastCount: 0,
      syncEmitted: st.dispatchChanged,
      lastOp: if (st.dispatchKind == "hid" and st.dispatchChanged and st.reportHasId) "hid_id_delta_done"
              else if (st.dispatchKind == "gamepad" and st.dispatchChanged) "gp_delta_done"
              else "none",
    }
  }

  action disconnectRequest = all {
    st.phase == "ready",
    st' = {
      ...st,
      phase: "freeing",
      lastOp: "none",
    }
  }

  action freeComplete = all {
    st.phase == "freeing",
    st' = resetDevice(st, "freed", "free_done"),
  }

  action redundantFree = all {
    st.phase == "freed" or st.phase == "detached",
    st' = { ...st, lastOp: "none" }
  }

  action step = any {
    parseStart,
    parseGlobal,
    parseLocal,
    parseMain,
    parseFinish,
    notifierRegister,
    notifierUnregister,
    processInputStart,
    processInputFinish,
    disconnectRequest,
    freeComplete,
    redundantFree,
  }

  val invTypeOk = all {
    st.phase.in(PHASES),
    st.collDepth >= 0 and st.collDepth <= MAX_DEPTH,
    st.pushDepth >= 0 and st.pushDepth <= MAX_DEPTH,
    st.globalPage.in(Set(0, 1)),
    st.savedPage.in(Set(0, 1)),
    st.localUsageKind.in(USAGE_KINDS),
    st.prevVal.in(Set(0, 1)),
    st.curVal.in(Set(0, 1)),
    st.dispatchKind.in(DISPATCH_KINDS),
    st.broadcastCount >= 0 and st.broadcastCount <= 2,
    st.n0Mask.in(NOTIFIER_MASKS),
    st.n1Mask.in(NOTIFIER_MASKS),
  }

  val invNoParseOob = not(st.parseOobErr)
  val invPushPopSound = not(st.pushPopErr) and st.pushDepth >= 0 and st.pushDepth <= MAX_DEPTH
  val invCollectionSound = not(st.collErr) and st.collDepth >= 0 and st.collDepth <= MAX_DEPTH
  val invNoInputOob = not(st.inputOobErr)
  val invLifecycleSound = not(st.lifecycleErr) and (
    (st.phase.in(Set("detached", "freed")) implies (
      not(st.onNewCalled) and not(st.reportAlloc) and not(st.valueBufAlloc)
        and not(st.hasInputReport) and not(st.reportHasId)
        and st.dispatchKind == "none" and not(st.dispatchChanged)
        and st.broadcastCount == 0 and not(st.syncEmitted)
        and st.prevVal == 0 and st.curVal == 0 and not(st.isRel)
    ))
    and (st.phase == "parsing" implies (
      not(st.onNewCalled) and not(st.valueBufAlloc)
        and st.dispatchKind == "none" and not(st.dispatchChanged)
        and st.broadcastCount == 0 and not(st.syncEmitted)
        and st.prevVal == 0 and st.curVal == 0
        and (st.hasInputReport implies st.reportAlloc)
        and (st.pushDepth == 0 implies st.savedPage == 0)
    ))
    and (st.phase != "parsing" implies (
      st.collDepth == 0 and st.pushDepth == 0
        and st.globalPage == 0 and st.savedPage == 0
        and st.localUsageKind == "none"
        and not(st.reportSizeValid) and not(st.reportCountValid)
    ))
    and (st.phase.in(Set("ready", "dispatching", "freeing")) implies (
      st.onNewCalled and st.hasInputReport and st.reportAlloc
    ))
    and (st.phase == "dispatching" implies (
      st.dispatchKind.in(Set("hid", "gamepad"))
        and not(st.syncEmitted)
        and (st.dispatchKind == "hid" implies st.valueBufAlloc)
        and (st.dispatchChanged implies st.broadcastCount == expectedBroadcasts(st, st.dispatchKind))
        and (not(st.dispatchChanged) implies st.broadcastCount == 0)
    ))
    and (st.phase != "dispatching" implies (
      st.dispatchKind == "none" and not(st.dispatchChanged) and st.broadcastCount == 0
    ))
  )

  val invNotifierSound = not(st.notifierErr) and (
    (not(st.n0Reg) implies st.n0Mask == "none")
      and (st.n0Reg implies st.n0Mask != "none")
      and (not(st.n1Reg) implies st.n1Mask == "none")
      and (st.n1Reg implies st.n1Mask != "none")
  )

  val invAll = all {
    invTypeOk,
    invNoParseOob,
    invPushPopSound,
    invCollectionSound,
    invNoInputOob,
    invLifecycleSound,
    invNotifierSound,
  }

  val invInductive = invAll

  action initIndDetachedFreed = {
    nondet phase = oneOf(Set("detached", "freed"))
    nondet n0Mask = oneOf(NOTIFIER_MASKS)
    nondet n1Mask = oneOf(NOTIFIER_MASKS)
    st' = {
      phase: phase,
      collDepth: 0,
      pushDepth: 0,
      globalPage: 0,
      savedPage: 0,
      localUsageKind: "none",
      reportSizeValid: false,
      reportCountValid: false,
      onNewCalled: false,
      reportHasId: false,
      hasInputReport: false,
      reportAlloc: false,
      valueBufAlloc: false,
      prevVal: 0,
      curVal: 0,
      isRel: false,
      dispatchKind: "none",
      dispatchChanged: false,
      broadcastCount: 0,
      syncEmitted: false,
      n0Reg: n0Mask != "none",
      n0Mask: n0Mask,
      n1Reg: n1Mask != "none",
      n1Mask: n1Mask,
      parseOobErr: false,
      pushPopErr: false,
      collErr: false,
      inputOobErr: false,
      lifecycleErr: false,
      notifierErr: false,
      lastOp: "none",
    }
  }

  action initIndParsing = {
    nondet collDepth = oneOf(0.to(MAX_DEPTH))
    nondet pushDepth = oneOf(0.to(MAX_DEPTH))
    nondet globalPage = oneOf(Set(0, 1))
    nondet savedPageRaw = oneOf(Set(0, 1))
    nondet localUsageKind = oneOf(USAGE_KINDS)
    nondet reportSizeValid = oneOf(Bool)
    nondet reportCountValid = oneOf(Bool)
    nondet reportHasId = oneOf(Bool)
    nondet allocMode = oneOf(Set(0, 1, 2))
    nondet isRel = oneOf(Bool)
    nondet n0Mask = oneOf(NOTIFIER_MASKS)
    nondet n1Mask = oneOf(NOTIFIER_MASKS)
    st' = {
      phase: "parsing",
      collDepth: collDepth,
      pushDepth: pushDepth,
      globalPage: globalPage,
      savedPage: if (pushDepth == 0) 0 else savedPageRaw,
      localUsageKind: localUsageKind,
      reportSizeValid: reportSizeValid,
      reportCountValid: reportCountValid,
      onNewCalled: false,
      reportHasId: reportHasId,
      hasInputReport: allocMode == 2,
      reportAlloc: allocMode >= 1,
      valueBufAlloc: false,
      prevVal: 0,
      curVal: 0,
      isRel: isRel,
      dispatchKind: "none",
      dispatchChanged: false,
      broadcastCount: 0,
      syncEmitted: false,
      n0Reg: n0Mask != "none",
      n0Mask: n0Mask,
      n1Reg: n1Mask != "none",
      n1Mask: n1Mask,
      parseOobErr: false,
      pushPopErr: false,
      collErr: false,
      inputOobErr: false,
      lifecycleErr: false,
      notifierErr: false,
      lastOp: "none",
    }
  }

  action initIndReadyFreeing = {
    nondet phase = oneOf(Set("ready", "freeing"))
    nondet reportHasId = oneOf(Bool)
    nondet valueBufAlloc = oneOf(Bool)
    nondet prevVal = oneOf(Set(0, 1))
    nondet curVal = oneOf(Set(0, 1))
    nondet isRel = oneOf(Bool)
    nondet syncEmitted = oneOf(Bool)
    nondet n0Mask = oneOf(NOTIFIER_MASKS)
    nondet n1Mask = oneOf(NOTIFIER_MASKS)
    st' = {
      phase: phase,
      collDepth: 0,
      pushDepth: 0,
      globalPage: 0,
      savedPage: 0,
      localUsageKind: "none",
      reportSizeValid: false,
      reportCountValid: false,
      onNewCalled: true,
      reportHasId: reportHasId,
      hasInputReport: true,
      reportAlloc: true,
      valueBufAlloc: valueBufAlloc,
      prevVal: prevVal,
      curVal: curVal,
      isRel: isRel,
      dispatchKind: "none",
      dispatchChanged: false,
      broadcastCount: 0,
      syncEmitted: syncEmitted,
      n0Reg: n0Mask != "none",
      n0Mask: n0Mask,
      n1Reg: n1Mask != "none",
      n1Mask: n1Mask,
      parseOobErr: false,
      pushPopErr: false,
      collErr: false,
      inputOobErr: false,
      lifecycleErr: false,
      notifierErr: false,
      lastOp: "none",
    }
  }

  action initIndDispatching = {
    nondet dispatchKind = oneOf(Set("hid", "gamepad"))
    nondet reportHasId = oneOf(Bool)
    nondet valueBufAllocRaw = oneOf(Bool)
    nondet prevVal = oneOf(Set(0, 1))
    nondet curVal = oneOf(Set(0, 1))
    nondet isRel = oneOf(Bool)
    nondet dispatchChanged = oneOf(Bool)
    nondet n0Mask = oneOf(NOTIFIER_MASKS)
    nondet n1Mask = oneOf(NOTIFIER_MASKS)
    st' = {
      phase: "dispatching",
      collDepth: 0,
      pushDepth: 0,
      globalPage: 0,
      savedPage: 0,
      localUsageKind: "none",
      reportSizeValid: false,
      reportCountValid: false,
      onNewCalled: true,
      reportHasId: reportHasId,
      hasInputReport: true,
      reportAlloc: true,
      valueBufAlloc: if (dispatchKind == "hid") true else valueBufAllocRaw,
      prevVal: prevVal,
      curVal: curVal,
      isRel: isRel,
      dispatchKind: dispatchKind,
      dispatchChanged: dispatchChanged,
      broadcastCount: if (dispatchChanged) expectedBroadcastsFromMasks(n0Mask, n1Mask, dispatchKind) else 0,
      syncEmitted: false,
      n0Reg: n0Mask != "none",
      n0Mask: n0Mask,
      n1Reg: n1Mask != "none",
      n1Mask: n1Mask,
      parseOobErr: false,
      pushPopErr: false,
      collErr: false,
      inputOobErr: false,
      lifecycleErr: false,
      notifierErr: false,
      lastOp: "none",
    }
  }

  action initInductive = any {
    initIndDetachedFreed,
    initIndParsing,
    initIndReadyFreeing,
    initIndDispatching,
  }

  val witnessPushPopRestored =
    st.phase == "ready" and st.lastOp == "parse_ok_after_pop"
  val witnessReportIdDeltaDispatch =
    st.phase == "ready" and st.reportHasId and st.syncEmitted and st.n0Reg and st.lastOp == "hid_id_delta_done"
  val witnessGamepadDeltaDispatch =
    st.phase == "ready" and st.syncEmitted and st.n1Reg and st.lastOp == "gp_delta_done"
  val witnessParseFailCleanRollback =
    st.phase == "detached" and not(st.reportAlloc) and not(st.onNewCalled) and st.lastOp == "parse_fail_clean"
  val witnessDisconnectCleanFree =
    st.phase == "freed" and not(st.reportAlloc) and not(st.valueBufAlloc) and st.lastOp == "free_done"

  val noWitnessPushPopRestored = not(witnessPushPopRestored)
  val noWitnessReportIdDeltaDispatch = not(witnessReportIdDeltaDispatch)
  val noWitnessGamepadDeltaDispatch = not(witnessGamepadDeltaDispatch)
  val noWitnessParseFailCleanRollback = not(witnessParseFailCleanRollback)
  val noWitnessDisconnectCleanFree = not(witnessDisconnectCleanFree)

  temporal propParseCompletes =
    parseFinish.weakFair(vars) implies
      always(st.phase == "parsing" implies eventually(st.phase == "ready" or st.phase == "detached"))

  temporal propDispatchCompletes =
    processInputFinish.weakFair(vars) implies
      always(st.phase == "dispatching" implies eventually(st.phase == "ready"))

  temporal propFreeCompletes =
    freeComplete.weakFair(vars) implies
      always(st.phase == "freeing" implies eventually(st.phase == "freed" and not(st.reportAlloc) and not(st.valueBufAlloc)))
}

module vsf_input_hid {
  import vsf_input_hid_core(MODE = "contract").*
}

module vsf_input_hid_mut_trunc_oob {
  import vsf_input_hid_core(MODE = "trunc_oob").*
}

module vsf_input_hid_mut_push_pop_noop {
  import vsf_input_hid_core(MODE = "push_pop_noop").*
}

module vsf_input_hid_mut_coll_underflow {
  import vsf_input_hid_core(MODE = "coll_underflow").*
}

module vsf_input_hid_mut_report_id_len {
  import vsf_input_hid_core(MODE = "report_id_len").*
}

module vsf_input_hid_mut_short_buf_oob {
  import vsf_input_hid_core(MODE = "short_buf_oob").*
}

module vsf_input_hid_mut_free_on_parse_fail {
  import vsf_input_hid_core(MODE = "free_on_parse_fail").*
}

module vsf_input_hid_mut_dup_notifier {
  import vsf_input_hid_core(MODE = "dup_notifier").*
}
