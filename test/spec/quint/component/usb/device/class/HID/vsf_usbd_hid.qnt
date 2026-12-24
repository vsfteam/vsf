// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_hid_base", "main": "vsf_usbd_hid", "expect": "pass", "invariants": ["invAll"]}, {"id": "vsf_usbd_hid_inductive", "main": "vsf_usbd_hid", "expect": "pass", "init": "initInductive", "invariants": ["invAll"]}, {"id": "vsf_usbd_hid_live_in_progress", "main": "vsf_usbd_hid", "expect": "pass", "temporal": "propInReportProgress"}, {"id": "vsf_usbd_hid_live_out_progress", "main": "vsf_usbd_hid", "expect": "pass", "temporal": "propOutReportProgress"}, {"id": "vsf_usbd_hid_live_ctrl_term", "main": "vsf_usbd_hid", "expect": "pass", "temporal": "propCtrlRequestTerminates"}, {"id": "vsf_usbd_hid_mut_get_idle_type", "main": "vsf_usbd_hid_mut_get_idle_type", "expect": "violation", "invariants": ["invCtrlSpec"]}, {"id": "vsf_usbd_hid_mut_set_proto_len", "main": "vsf_usbd_hid_mut_set_proto_len", "expect": "violation", "invariants": ["invCtrlSpec"]}, {"id": "vsf_usbd_hid_mut_no_wrap_scan", "main": "vsf_usbd_hid_mut_no_wrap_scan", "expect": "violation", "invariants": ["invWorkConserving"]}, {"id": "vsf_usbd_hid_mut_idle_wrap", "main": "vsf_usbd_hid_mut_idle_wrap", "expect": "violation", "invariants": ["invIdleNoWrap"]}, {"id": "vsf_usbd_hid_mut_out_stall", "main": "vsf_usbd_hid_mut_out_stall", "expect": "violation", "invariants": ["invOutConsistency"]}, {"id": "vsf_usbd_hid_mut_ctrl_flag_race", "main": "vsf_usbd_hid_mut_ctrl_flag_race", "expect": "violation", "invariants": ["invOutConsistency"]}, {"id": "vsf_usbd_hid_mut_reset_dirty", "main": "vsf_usbd_hid_mut_reset_dirty", "expect": "violation", "invariants": ["invResetClean"]}, {"id": "vsf_usbd_hid_mut_in_reject_drop", "main": "vsf_usbd_hid_mut_in_reject_drop", "expect": "violation", "invariants": ["invBackendSync"], "source": "VSF spec vsf_usbd_HID"}, {"id": "vsf_usbd_hid_mut_out_reject_arm", "main": "vsf_usbd_hid_mut_out_reject_arm", "expect": "violation", "invariants": ["invBackendSync"], "source": "VSF spec vsf_usbd_HID"}, {"id": "vsf_usbd_hid_w_in_sent", "main": "vsf_usbd_hid", "expect": "violation", "invariants": ["not(witnessInSent)"], "source": "VSF spec vsf_usbd_hid"}, {"id": "vsf_usbd_hid_w_out_processed", "main": "vsf_usbd_hid", "expect": "violation", "invariants": ["not(witnessOutProcessed)"], "source": "VSF spec vsf_usbd_hid"}, {"id": "vsf_usbd_hid_w_out_rejected", "main": "vsf_usbd_hid", "expect": "violation", "invariants": ["not(witnessOutRejected)"], "source": "VSF spec vsf_usbd_hid"}, {"id": "vsf_usbd_hid_w_out_zlp_rearmed", "main": "vsf_usbd_hid", "expect": "violation", "invariants": ["not(witnessOutZlpRearmed)"], "source": "VSF spec vsf_usbd_hid"}]}
module vsf_usbd_hid_core {
  const MODE: str

  pure val IN_IDS = Set(0, 1)
  pure val MAX_IDLE = 2
  pure val IDLE_VALS = 0.to(MAX_IDLE)
  pure val MAX_TX = 1
  pure val TX_VALS = 0.to(MAX_TX)
  pure val BUDGET_VALS = 0.to(1)

  pure val initChanged = IN_IDS.mapBy(_ => false)
  pure val initIdle = IN_IDS.mapBy(_ => 0)
  pure val initIdleCnt = IN_IDS.mapBy(_ => 0)

  type HidState = {
    active: bool,
    protocol: str,
    timerArmed: bool,
    inBusy: bool,
    curInId: int,
    curReport: int,
    inEvtPending: bool,
    inChanged: int -> bool,
    inIdle: int -> int,
    inIdleCnt: int -> int,
    outArmed: bool,
    outPending: bool,
    outRearmPending: bool,
    inRejectBudget: int,
    outRejectBudget: int,
    backendInActive: bool,
    backendOutArmed: bool,
    inDriverSubmitted: int,
    inBackendAccepted: int,
    inBackendDelivered: int,
    outDriverArmed: int,
    outBackendAccepted: int,
    outBackendDelivered: int,
    ctrlState: str,
    ctrlReportFromCtrl: bool,
    ctrlSpecError: bool,
    workConservingError: bool,
    idleWrapError: bool,
    outDoubleArmError: bool,
    resetDirtyError: bool,
    lastOp: str,
  }

  var hid: HidState
  val vars = hid

  pure def isDue(s: HidState, id: int): bool =
    s.inChanged.get(id) or (s.inIdle.get(id) > 0 and s.inIdleCnt.get(id) >= s.inIdle.get(id))

  pure def anyDue(s: HidState): bool =
    IN_IDS.exists(id => isDue(s, id))

  pure def pickNextReport(s: HidState): int =
    if (MODE == "no_wrap_scan") (
      if (s.curReport == 0) (
        if (isDue(s, 0)) 0
        else if (isDue(s, 1)) 1
        else -1
      ) else (
        if (isDue(s, 1)) 1
        else -1
      )
    ) else (
      if (isDue(s, s.curReport)) s.curReport
      else if (isDue(s, 1 - s.curReport)) 1 - s.curReport
      else -1
    )

  pure def dispatchIn(s: HidState, fromTimer: bool, accept: bool): HidState =
    if (s.inBusy) {
      ...s,
      inEvtPending: false,
    } else {
      val chosen = pickNextReport(s)
      if (chosen >= 0) {
        val wrapped = chosen < s.curReport
        val byIdle = not(s.inChanged.get(chosen)) and s.inIdle.get(chosen) > 0 and s.inIdleCnt.get(chosen) >= s.inIdle.get(chosen)
        val wrapTx = s.inDriverSubmitted == MAX_TX and s.inBackendAccepted == MAX_TX and s.inBackendDelivered == MAX_TX
        val baseDrv = if (wrapTx) 0 else s.inDriverSubmitted
        val baseAcc = if (wrapTx) 0 else s.inBackendAccepted
        val baseDel = if (wrapTx) 0 else s.inBackendDelivered
        if (accept) {
          ...s,
          inBusy: true,
          curInId: chosen,
          curReport: (chosen + 1) % 2,
          inEvtPending: false,
          inChanged: s.inChanged.set(chosen, false),
          inIdleCnt: s.inIdleCnt.set(chosen, 0),
          backendInActive: true,
          inDriverSubmitted: baseDrv + 1,
          inBackendAccepted: baseAcc + 1,
          inBackendDelivered: baseDel,
          lastOp: if (byIdle) "idle_send" else if (wrapped) "in_wrap" else "in_send",
        } else if (MODE == "in_reject_drop") {
          ...s,
          inBusy: true,
          curInId: chosen,
          curReport: (chosen + 1) % 2,
          inEvtPending: false,
          inChanged: s.inChanged.set(chosen, false),
          inIdleCnt: s.inIdleCnt.set(chosen, 0),
          inRejectBudget: s.inRejectBudget - 1,
          inDriverSubmitted: baseDrv + 1,
          inBackendAccepted: baseAcc,
          inBackendDelivered: baseDel,
          lastOp: "in_reject_drop",
        } else {
          ...s,
          inEvtPending: false,
          inRejectBudget: s.inRejectBudget - 1,
          lastOp: "in_reject",
        }
      } else {
        val missed = anyDue(s)
        {
          ...s,
          curReport: 0,
          inEvtPending: false,
          workConservingError: s.workConservingError or missed,
          lastOp: if (fromTimer) "timer_idle" else s.lastOp,
        }
      }
    }

  pure def armOut(s: HidState, accept: bool, opOk: str): HidState = {
    val wrapTx = s.outDriverArmed == MAX_TX and s.outBackendAccepted == MAX_TX and s.outBackendDelivered == MAX_TX
    val baseDrv = if (wrapTx) 0 else s.outDriverArmed
    val baseAcc = if (wrapTx) 0 else s.outBackendAccepted
    val baseDel = if (wrapTx) 0 else s.outBackendDelivered
    if (accept) {
      ...s,
      outArmed: true,
      outPending: false,
      outRearmPending: false,
      backendOutArmed: true,
      outDriverArmed: baseDrv + 1,
      outBackendAccepted: baseAcc + 1,
      outBackendDelivered: baseDel,
      lastOp: opOk,
    } else if (MODE == "out_reject_arm") {
      ...s,
      outArmed: true,
      outPending: false,
      outRearmPending: false,
      outRejectBudget: s.outRejectBudget - 1,
      outDriverArmed: baseDrv + 1,
      outBackendAccepted: baseAcc,
      outBackendDelivered: baseDel,
      lastOp: "out_reject_arm",
    } else {
      ...s,
      outArmed: false,
      outPending: false,
      outRearmPending: true,
      outRejectBudget: s.outRejectBudget - 1,
      lastOp: "out_reject",
    }
  }

  action init = {
    hid' = {
      active: false,
      protocol: "report",
      timerArmed: false,
      inBusy: false,
      curInId: -1,
      curReport: 0,
      inEvtPending: false,
      inChanged: initChanged,
      inIdle: initIdle,
      inIdleCnt: initIdleCnt,
      outArmed: false,
      outPending: false,
      outRearmPending: false,
      inRejectBudget: 0,
      outRejectBudget: 0,
      backendInActive: false,
      backendOutArmed: false,
      inDriverSubmitted: 0,
      inBackendAccepted: 0,
      inBackendDelivered: 0,
      outDriverArmed: 0,
      outBackendAccepted: 0,
      outBackendDelivered: 0,
      ctrlState: "idle",
      ctrlReportFromCtrl: false,
      ctrlSpecError: false,
      workConservingError: false,
      idleWrapError: false,
      outDoubleArmError: false,
      resetDirtyError: false,
      lastOp: "none",
    }
  }

  action hidInit = {
    nondet outAccept = oneOf(Bool)
    all {
      not(hid.active),
      val started = {
        ...hid,
        active: true,
        protocol: if (MODE == "reset_dirty") hid.protocol else "report",
        timerArmed: true,
        inBusy: false,
        curInId: -1,
        curReport: if (MODE == "reset_dirty") hid.curReport else 0,
        inEvtPending: false,
        inChanged: if (MODE == "reset_dirty") hid.inChanged else initChanged,
        inIdle: initIdle,
        inIdleCnt: initIdleCnt,
        outArmed: false,
        outPending: false,
        outRearmPending: false,
        inRejectBudget: 1,
        outRejectBudget: 1,
        backendInActive: false,
        backendOutArmed: false,
        inDriverSubmitted: 0,
        inBackendAccepted: 0,
        inBackendDelivered: 0,
        outDriverArmed: 0,
        outBackendAccepted: 0,
        outBackendDelivered: 0,
        ctrlState: "idle",
        ctrlReportFromCtrl: false,
        resetDirtyError: hid.resetDirtyError or (MODE == "reset_dirty" and (IN_IDS.exists(id => hid.inChanged.get(id)) or hid.protocol != "report")),
        lastOp: "init",
      }
      hid' = armOut(started, outAccept, "init"),
    }
  }

  action hidFiniOrReset = all {
    hid.active,
    val wasBusy = hid.inBusy or hid.outPending or hid.ctrlState != "idle"
    hid' = {
      ...hid,
      active: false,
      protocol: if (MODE == "reset_dirty") hid.protocol else "report",
      timerArmed: MODE == "reset_dirty",
      inBusy: false,
      curInId: -1,
      curReport: if (MODE == "reset_dirty") hid.curReport else 0,
      inEvtPending: false,
      inChanged: if (MODE == "reset_dirty") hid.inChanged else initChanged,
      inIdle: initIdle,
      inIdleCnt: initIdleCnt,
      outArmed: false,
      outPending: false,
      outRearmPending: false,
      inRejectBudget: 0,
      outRejectBudget: 0,
      backendInActive: false,
      backendOutArmed: false,
      inDriverSubmitted: 0,
      inBackendAccepted: 0,
      inBackendDelivered: 0,
      outDriverArmed: 0,
      outBackendAccepted: 0,
      outBackendDelivered: 0,
      ctrlState: "idle",
      ctrlReportFromCtrl: false,
      lastOp: if (wasBusy) "reset_busy" else "reset_idle",
    },
  }

  action markInReportChanged = {
    nondet id = oneOf(IN_IDS)
    all {
      hid.active,
      not(hid.inChanged.get(id)),
      hid' = {
        ...hid,
        inChanged: hid.inChanged.set(id, true),
        inEvtPending: hid.inEvtPending or not(hid.inBusy),
        lastOp: "mark_in",
      },
    }
  }

  action handleInEvent = {
    nondet inAccept = oneOf(Bool)
    all {
      hid.active,
      hid.inEvtPending,
      inAccept or (hid.inRejectBudget > 0 and not(hid.inBusy) and pickNextReport(hid) >= 0),
      hid' = dispatchIn(hid, false, inAccept),
    }
  }

  action completeInTransfer = {
    nondet inAccept = oneOf(Bool)
    all {
      hid.active,
      hid.inBusy,
      hid.backendInActive,
      val cleared = {
        ...hid,
        inBusy: false,
        curInId: -1,
        backendInActive: false,
        inBackendDelivered: hid.inBackendDelivered + 1,
        ctrlReportFromCtrl: if (MODE == "ctrl_flag_race") false else hid.ctrlReportFromCtrl,
      }
      all {
        inAccept or (cleared.inRejectBudget > 0 and pickNextReport(cleared) >= 0),
        hid' = dispatchIn(cleared, false, inAccept),
      }
    }
  }

  action timerTick = {
    nondet outAccept = oneOf(Bool)
    nondet inAccept = oneOf(Bool)
    all {
      hid.active,
      hid.timerArmed,
      outAccept or (hid.outRearmPending and hid.outRejectBudget > 0),
      val afterOut =
        if (hid.outRearmPending) armOut(hid, outAccept, "out_retry")
        else hid
      val nextCnt = IN_IDS.mapBy(id =>
        if (afterOut.inIdle.get(id) == 0) 0
        else if (MODE == "idle_wrap") (
          if (afterOut.inIdleCnt.get(id) >= MAX_IDLE) 0 else afterOut.inIdleCnt.get(id) + 1
        ) else (
          if (afterOut.inIdleCnt.get(id) < afterOut.inIdle.get(id)) afterOut.inIdleCnt.get(id) + 1
          else afterOut.inIdleCnt.get(id)
        )
      )
      val wrapped = IN_IDS.exists(id =>
        afterOut.inIdle.get(id) > 0 and afterOut.inIdleCnt.get(id) >= afterOut.inIdle.get(id) and nextCnt.get(id) < afterOut.inIdle.get(id)
      )
      val ticked = {
        ...afterOut,
        inIdleCnt: nextCnt,
        idleWrapError: afterOut.idleWrapError or wrapped,
      }
      all {
        inAccept or (ticked.inRejectBudget > 0 and not(ticked.inBusy) and pickNextReport(ticked) >= 0),
        hid' = dispatchIn(ticked, true, inAccept),
      }
    }
  }

  action receiveOutValid = all {
    hid.active,
    hid.outArmed,
    hid.backendOutArmed,
    hid' = {
      ...hid,
      outArmed: false,
      outPending: true,
      backendOutArmed: false,
      outBackendDelivered: hid.outBackendDelivered + 1,
      ctrlReportFromCtrl: if (MODE == "ctrl_flag_race") false else hid.ctrlReportFromCtrl,
      lastOp: "out_rx",
    },
  }

  action receiveOutInvalidOrZlp = all {
    hid.active,
    hid.outArmed,
    hid.backendOutArmed,
    val delivered = {
      ...hid,
      outArmed: false,
      backendOutArmed: false,
      outBackendDelivered: hid.outBackendDelivered + 1,
    }
    hid' =
      if (MODE == "out_stall") {
        ...delivered,
        lastOp: "out_zlp",
      } else armOut(delivered, true, "out_zlp"),
  }

  action outReportProcessed = {
    nondet outAccept = oneOf(Bool)
    all {
      hid.active,
      hid.outPending,
      val doRearm =
        if (MODE == "ctrl_flag_race") not(hid.ctrlReportFromCtrl)
        else true
      all {
        outAccept or (doRearm and not(hid.outArmed) and hid.outRejectBudget > 0),
        hid' =
          if (doRearm) (
            if (hid.outArmed) {
              ...hid,
              outPending: false,
              outDoubleArmError: true,
              lastOp: "out_done",
            } else armOut(hid, outAccept, "out_done")
          ) else {
            ...hid,
            outPending: false,
            lastOp: "out_done",
          }
      }
    }
  }

  action ctrlPrepareGetReport = all {
    hid.active,
    hid.ctrlState == "idle",
    hid' = {
      ...hid,
      ctrlState: "get_report",
      lastOp: "get_report",
    },
  }

  action ctrlPrepareSetReport = all {
    hid.active,
    hid.ctrlState == "idle",
    hid' = {
      ...hid,
      ctrlState: "set_report",
      lastOp: "set_report",
    },
  }

  action ctrlProcessReport = all {
    hid.active,
    hid.ctrlState == "get_report" or hid.ctrlState == "set_report",
    val wasSet = hid.ctrlState == "set_report"
    val doubleArm = MODE == "ctrl_flag_race" and wasSet and not(hid.ctrlReportFromCtrl) and hid.outArmed
    hid' = {
      ...hid,
      ctrlState: "idle",
      ctrlReportFromCtrl: if (MODE == "ctrl_flag_race") true else hid.ctrlReportFromCtrl,
      outDoubleArmError: hid.outDoubleArmError or doubleArm,
      lastOp: if (wasSet) "set_report_done" else "get_report_done",
    },
  }

  action ctrlGetIdle = all {
    hid.active,
    hid.ctrlState == "idle",
    val ok = MODE != "get_idle_type"
    hid' = {
      ...hid,
      ctrlSpecError: hid.ctrlSpecError or not(ok),
      lastOp: "get_idle",
    },
  }

  action ctrlSetIdle = {
    nondet targetAll = oneOf(Bool)
    nondet targetId = oneOf(IN_IDS)
    nondet newIdle = oneOf(IDLE_VALS)
    all {
      hid.active,
      hid.ctrlState == "idle",
      val nextIdle = IN_IDS.mapBy(id =>
        if (targetAll or id == targetId) newIdle else hid.inIdle.get(id)
      )
      val nextCnt = IN_IDS.mapBy(id =>
        if (targetAll or id == targetId) 0 else hid.inIdleCnt.get(id)
      )
      hid' = {
        ...hid,
        inIdle: nextIdle,
        inIdleCnt: nextCnt,
        lastOp: "set_idle",
      },
    }
  }

  action ctrlGetProtocol = all {
    hid.active,
    hid.ctrlState == "idle",
    hid' = {
      ...hid,
      lastOp: "get_proto",
    },
  }

  action ctrlSetProtocol = {
    nondet nextProto = oneOf(Set("boot", "report"))
    all {
      hid.active,
      hid.ctrlState == "idle",
      val ok = MODE != "set_proto_len"
      hid' = {
        ...hid,
        protocol: if (ok) nextProto else hid.protocol,
        ctrlSpecError: hid.ctrlSpecError or not(ok),
        lastOp: if (nextProto == "boot") "set_proto_boot" else "set_proto_report",
      },
    }
  }

  action step = any {
    hidInit,
    hidFiniOrReset,
    markInReportChanged,
    handleInEvent,
    completeInTransfer,
    timerTick,
    receiveOutValid,
    receiveOutInvalidOrZlp,
    outReportProcessed,
    ctrlPrepareGetReport,
    ctrlPrepareSetReport,
    ctrlProcessReport,
    ctrlGetIdle,
    ctrlSetIdle,
    ctrlGetProtocol,
    ctrlSetProtocol,
  }

  val invTypeOk = all {
    hid.protocol == "boot" or hid.protocol == "report",
    hid.curReport == 0 or hid.curReport == 1,
    hid.curInId == -1 or hid.curInId.in(IN_IDS),
    hid.ctrlState.in(Set("idle", "get_report", "set_report")),
    IN_IDS.forall(id => hid.inIdle.get(id).in(IDLE_VALS)),
    IN_IDS.forall(id => hid.inIdleCnt.get(id).in(IDLE_VALS)),
    hid.inRejectBudget.in(BUDGET_VALS),
    hid.outRejectBudget.in(BUDGET_VALS),
    hid.inDriverSubmitted.in(TX_VALS),
    hid.inBackendAccepted.in(TX_VALS),
    hid.inBackendDelivered.in(TX_VALS),
    hid.outDriverArmed.in(TX_VALS),
    hid.outBackendAccepted.in(TX_VALS),
    hid.outBackendDelivered.in(TX_VALS),
  }

  val invInBusyConsistency = all {
    hid.inBusy implies (hid.active and hid.curInId.in(IN_IDS)),
    not(hid.inBusy) implies (hid.curInId == -1),
    hid.inEvtPending implies hid.active,
  }

  val invTimerConsistency = all {
    hid.timerArmed == hid.active,
    IN_IDS.forall(id => (hid.inIdle.get(id) == 0) implies (hid.inIdleCnt.get(id) == 0)),
    IN_IDS.forall(id => (hid.inIdle.get(id) > 0) implies (hid.inIdleCnt.get(id) <= hid.inIdle.get(id))),
  }

  val invOutConsistency = all {
    hid.active implies (
      (if (hid.outArmed) 1 else 0)
        + (if (hid.outPending) 1 else 0)
        + (if (hid.outRearmPending) 1 else 0) == 1
    ),
    not(hid.active) implies (not(hid.outArmed) and not(hid.outPending) and not(hid.outRearmPending)),
    not(hid.outDoubleArmError),
  }

  val invBackendSync = all {
    hid.inBusy == hid.backendInActive,
    hid.inDriverSubmitted == hid.inBackendAccepted,
    (hid.inBackendAccepted - hid.inBackendDelivered) == (if (hid.inBusy) 1 else 0),
    hid.outArmed == hid.backendOutArmed,
    hid.outDriverArmed == hid.outBackendAccepted,
    (hid.outBackendAccepted - hid.outBackendDelivered) == (if (hid.outArmed) 1 else 0),
  }

  val invResetClean = all {
    not(hid.active) implies (
      hid.protocol == "report"
        and not(hid.timerArmed)
        and not(hid.inBusy)
        and hid.curInId == -1
        and hid.curReport == 0
        and not(hid.inEvtPending)
        and IN_IDS.forall(id => not(hid.inChanged.get(id)) and hid.inIdle.get(id) == 0 and hid.inIdleCnt.get(id) == 0)
        and not(hid.outArmed)
        and not(hid.outPending)
        and not(hid.outRearmPending)
        and hid.inRejectBudget == 0
        and hid.outRejectBudget == 0
        and not(hid.backendInActive)
        and not(hid.backendOutArmed)
        and hid.inDriverSubmitted == 0
        and hid.inBackendAccepted == 0
        and hid.inBackendDelivered == 0
        and hid.outDriverArmed == 0
        and hid.outBackendAccepted == 0
        and hid.outBackendDelivered == 0
        and hid.ctrlState == "idle"
    ),
    not(hid.resetDirtyError),
  }

  val invCtrlSpec = not(hid.ctrlSpecError)
  val invWorkConserving = not(hid.workConservingError)
  val invIdleNoWrap = not(hid.idleWrapError)

  invariant invAll = all {
    invTypeOk,
    invInBusyConsistency,
    invTimerConsistency,
    invOutConsistency,
    invBackendSync,
    invResetClean,
    invCtrlSpec,
    invWorkConserving,
    invIdleNoWrap,
  }

  action initInductiveActive = {
    nondet protocol = oneOf(Set("boot", "report"))
    nondet curInId = oneOf(Set(-1, 0, 1))
    nondet curReport = oneOf(IN_IDS)
    nondet inEvtPending = oneOf(Bool)
    nondet c0 = oneOf(Bool)
    nondet c1 = oneOf(Bool)
    nondet idle0 = oneOf(Set((0, 0), (1, 0), (1, 1), (2, 0), (2, 1), (2, 2)))
    nondet idle1 = oneOf(Set((0, 0), (1, 0), (1, 1), (2, 0), (2, 1), (2, 2)))
    nondet outState = oneOf(Set("armed", "pending", "rearm"))
    nondet inRejectBudget = oneOf(BUDGET_VALS)
    nondet outRejectBudget = oneOf(BUDGET_VALS)
    nondet inDone = oneOf(Bool)
    nondet outDone = oneOf(Bool)
    nondet ctrlState = oneOf(Set("idle", "get_report", "set_report"))
    val inBusy = curInId != -1
    val outArmed = outState == "armed"
    val inAcc = if (inBusy or inDone) 1 else 0
    val inDel = if (not(inBusy) and inDone) 1 else 0
    val outAcc = if (outArmed or outDone) 1 else 0
    val outDel = if (not(outArmed) and outDone) 1 else 0
    hid' = {
      active: true,
      protocol: protocol,
      timerArmed: true,
      inBusy: inBusy,
      curInId: curInId,
      curReport: curReport,
      inEvtPending: inEvtPending,
      inChanged: Map(0 -> c0, 1 -> c1),
      inIdle: Map(0 -> idle0._1, 1 -> idle1._1),
      inIdleCnt: Map(0 -> idle0._2, 1 -> idle1._2),
      outArmed: outArmed,
      outPending: outState == "pending",
      outRearmPending: outState == "rearm",
      inRejectBudget: inRejectBudget,
      outRejectBudget: outRejectBudget,
      backendInActive: inBusy,
      backendOutArmed: outArmed,
      inDriverSubmitted: inAcc,
      inBackendAccepted: inAcc,
      inBackendDelivered: inDel,
      outDriverArmed: outAcc,
      outBackendAccepted: outAcc,
      outBackendDelivered: outDel,
      ctrlState: ctrlState,
      ctrlReportFromCtrl: false,
      ctrlSpecError: false,
      workConservingError: false,
      idleWrapError: false,
      outDoubleArmError: false,
      resetDirtyError: false,
      lastOp: "none",
    }
  }

  action initInductive = any {
    init,
    initInductiveActive,
  }

  val witnessInSent = hid.active and hid.inBusy and hid.lastOp == "in_send"
  val witnessInWrapAround = hid.active and hid.inBusy and hid.lastOp == "in_wrap"
  val witnessIdleTriggered = hid.active and hid.inBusy and hid.lastOp == "idle_send"
  val witnessInRejected = hid.active and not(hid.inBusy) and hid.lastOp == "in_reject"
  val witnessOutProcessed = hid.active and hid.outArmed and hid.lastOp == "out_done"
  val witnessOutRejected = hid.active and hid.outRearmPending and hid.lastOp == "out_reject"
  val witnessOutZlpRearmed = hid.active and hid.outArmed and hid.lastOp == "out_zlp"
  val witnessCtrlGetIdle = hid.active and hid.lastOp == "get_idle"
  val witnessCtrlProtocolBoot = hid.active and hid.protocol == "boot" and hid.lastOp == "set_proto_boot"
  val witnessCtrlSetReport = hid.active and hid.ctrlState == "idle" and hid.lastOp == "set_report_done"
  val witnessResetAfterBusy = not(hid.active) and hid.lastOp == "reset_busy"

  temporal propInReportProgress =
    (handleInEvent.weakFair(vars)
      and completeInTransfer.weakFair(vars)
      and timerTick.weakFair(vars)) implies
      always(
        IN_IDS.forall(id =>
          (hid.active and isDue(hid, id)) implies
            eventually(not(hid.active) or not(isDue(hid, id)))
        )
      )

  temporal propOutReportProgress =
    (outReportProcessed.weakFair(vars)
      and timerTick.weakFair(vars)) implies
      always(
        (hid.active and (hid.outPending or hid.outRearmPending)) implies
          eventually(not(hid.active) or hid.outArmed)
      )

  temporal propCtrlRequestTerminates =
    ctrlProcessReport.weakFair(vars) implies
      always(
        (hid.active and hid.ctrlState != "idle") implies
          eventually(not(hid.active) or hid.ctrlState == "idle")
      )
}

module vsf_usbd_hid {
  import vsf_usbd_hid_core(MODE = "contract").*
}

module vsf_usbd_hid_mut_get_idle_type {
  import vsf_usbd_hid_core(MODE = "get_idle_type").*
}

module vsf_usbd_hid_mut_set_proto_len {
  import vsf_usbd_hid_core(MODE = "set_proto_len").*
}

module vsf_usbd_hid_mut_no_wrap_scan {
  import vsf_usbd_hid_core(MODE = "no_wrap_scan").*
}

module vsf_usbd_hid_mut_idle_wrap {
  import vsf_usbd_hid_core(MODE = "idle_wrap").*
}

module vsf_usbd_hid_mut_out_stall {
  import vsf_usbd_hid_core(MODE = "out_stall").*
}

module vsf_usbd_hid_mut_ctrl_flag_race {
  import vsf_usbd_hid_core(MODE = "ctrl_flag_race").*
}

module vsf_usbd_hid_mut_reset_dirty {
  import vsf_usbd_hid_core(MODE = "reset_dirty").*
}

module vsf_usbd_hid_mut_in_reject_drop {
  import vsf_usbd_hid_core(MODE = "in_reject_drop").*
}

module vsf_usbd_hid_mut_out_reject_arm {
  import vsf_usbd_hid_core(MODE = "out_reject_arm").*
}
