// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mreq_i2c_fixed", "main": "mrequest_i2c_fixed", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 19 / HAL spec / HAL spec"}, {"id": "hal_mreq_i2c_prefix", "main": "mrequest_i2c", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 19 / HAL spec"}, {"id": "hal_mreq_i2c_mut1_no_dimof_check", "main": "mreq_mut1_no_dimof_check", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 19"}, {"id": "hal_mreq_i2c_mut2_no_memset", "main": "mreq_mut2_no_memset", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 19"}, {"id": "hal_mreq_i2c_mut3_unmasked_cpl", "main": "mreq_mut3_unmasked_cpl", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 19"}, {"id": "hal_mreq_i2c_bug_zero_second", "main": "mreq_bug_zero_second", "expect": "violation", "invariants": ["invZeroNoAlias"], "source": "HAL spec mrequest_i2c"}, {"id": "hal_mreq_i2c_bug_fini_stale_irq", "main": "mreq_bug_fini_stale_irq", "expect": "violation", "invariants": ["invUserIrqGate"], "source": "HAL spec mrequest_i2c"}, {"id": "hal_mreq_i2c_bug_tx_irq_leak", "main": "mreq_bug_tx_irq_leak", "expect": "violation", "invariants": ["invUserIrqGate"], "source": "HAL spec mrequest_i2c"}, {"id": "hal_mreq_i2c_bug_irq_dis_cpl_busy", "main": "mreq_bug_irq_dis_cpl_busy", "expect": "violation", "invariants": ["invWireOk"], "source": "HAL spec mrequest_i2c"}, {"id": "hal_mreq_i2c_bug_seg2_reject_no_notify", "main": "mreq_bug_seg2_reject_no_notify", "expect": "violation", "invariants": ["invReqTerminal"], "source": "HAL spec mrequest_i2c"}]}
module mrequest_i2c_core {
  const MODE: str
  const MUT_ID: int

  // [C:mrequest_i2c.h:82,86-89] request buffer & pending-segment state
  var bufCnt: int
  var bufIsRead: bool
  var hwState: str
  var hwIsRead: bool
  var errLatched: bool
  var userIrqCpl: bool
  var userIrqTx: bool
  var wireBad: bool
  var busyCorrupt: bool
  var zeroAlias: bool
  var doubleSubmit: bool
  var unmaskedDeliver: bool
  var syncCplCount: int

  pure val HWS: Set[str] = Set("idle", "passthru", "first", "second")

  action init = all {
    bufCnt' = 0,
    bufIsRead' = false,
    hwState' = "idle",
    hwIsRead' = false,
    errLatched' = false,
    userIrqCpl' = true,
    userIrqTx' = false,
    wireBad' = false,
    busyCorrupt' = false,
    zeroAlias' = false,
    doubleSubmit' = false,
    unmaskedDeliver' = false,
    syncCplCount' = 0,
  }

  // [C:mrequest_i2c.c:203-205] buffer empty + START|STOP: pass through to hardware
  action actPassThru = {
    nondet rd = oneOf(Set(false, true))
    all {
      bufCnt == 0,
      if (MUT_ID == 0 and MODE == "fixed") hwState == "idle" else true,
      v0PassOk(rd),
      hwState' = "passthru",
      hwIsRead' = rd,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
    }
  }

  pure def v0PassOk(rd: bool): bool = true

  // [C:mrequest_i2c.c:206-215] buffer empty + START no-STOP + count<=3: buffer first segment
  // and deliver fake MASTER_TRANSFER_COMPLETE synchronously (:213)
  action actBufferFirst = {
    nondet rd = oneOf(Set(false, true))
    nondet c = oneOf(1.to(4))
    val dimOk = (c <= 3)
    val allow = if (MUT_ID == 1) true else dimOk
    val busyHw = (hwState != "idle")
    val reentry = (busyHw and MODE != "fixed")
    all {
      bufCnt == 0,
      allow,
      if (MODE == "fixed") not(busyHw) else true,
      bufCnt' = if (reentry and MODE != "fixed") c else c,
      bufIsRead' = rd,
      hwState' = hwState,
      hwIsRead' = hwIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad,
      busyCorrupt' = (busyCorrupt or reentry),
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = if (syncCplCount >= 1) 1 else syncCplCount + 1,
    }
  }

  // [C:mrequest_i2c.c:203-204,206] count==0 with START no-STOP: stores count==0 into
  // request.count -> buffered state indistinguishable from empty (aliasing)
  action actBufferFirstZero = {
    nondet rd = oneOf(Set(false, true))
    val isZeroPath = (MODE != "fixed")
    all {
      bufCnt == 0,
      isZeroPath,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      hwState' = hwState,
      hwIsRead' = hwIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = (zeroAlias or true),
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = if (syncCplCount >= 1) 1 else syncCplCount + 1,
    }
  }

  // [C:mrequest_i2c.c:216-237] buffer non-empty + second segment with STOP:
  // :220-222 save first, :225-228 overwrite request with second, :230 submit FIRST,
  // :232-233 enable MASTER_TX for writes
  action actSecondSeg = {
    nondet rd2 = oneOf(Set(false, true))
    nondet c2 = oneOf(1.to(3))
    val secondOk = ((not(bufIsRead) and true) or (bufIsRead and true))
    val noStartCtx = (errLatched or hwState != "idle")
    val badWire = (noStartCtx and MODE != "fixed")
    all {
      bufCnt != 0,
      secondOk,
      if (MODE == "fixed") (hwState == "idle" and not(errLatched)) else true,
      hwState' = "first",
      hwIsRead' = bufIsRead,
      bufCnt' = c2,
      bufIsRead' = rd2,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = if (not(bufIsRead)) true else userIrqTx,
      wireBad' = (wireBad or badWire),
      busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
    }
  }

  // [C:mrequest_i2c.c:275] count==0 second segment must be rejected (no aliasing)
  action actSecondSegZero = {
    all {
      bufCnt != 0,
      hwState == "idle",
      MUT_ID == 4,
      hwState' = "first",
      hwIsRead' = bufIsRead,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = true,
      wireBad' = wireBad,
      busyCorrupt' = busyCorrupt,
      zeroAlias' = true,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
    }
  }

  // [C:mrequest_i2c.c:61-78] __i2c_next_handler CPL/TX on first completion:
  // request.count != 0 -> submit second (:71), memset request (:76), disable internal TX irq
  action actHwCplFirst = {
    val pendingSecond = (bufCnt != 0)
    val skipMemset = (MUT_ID == 2)
    val leakTx = (MUT_ID == 6 and userIrqTx)
    all {
      hwState == "first",
      pendingSecond or (MUT_ID == 2 and bufCnt == 0),
      hwState' = "second",
      hwIsRead' = bufIsRead,
      bufCnt' = if (skipMemset) bufCnt else 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = if (MUT_ID == 6) userIrqTx else false,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = (unmaskedDeliver or leakTx),
      syncCplCount' = syncCplCount,
    }
  }

  // [C:mrequest_i2c.c:79-81] next_handler forwards completion to user via __i2c_cpl_isr_handler
  action actHwCplFinal = {
    val deliver = (userIrqCpl or MUT_ID == 3)
    all {
      hwState.in(Set("passthru", "second")),
      hwState' = "idle",
      hwIsRead' = hwIsRead,
      bufCnt' = bufCnt,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = (unmaskedDeliver or (not(userIrqCpl) and deliver)),
      syncCplCount' = syncCplCount,
    }
  }

  // [C:mrequest_i2c.c:61-64] first request completes with ERROR irq:
  // :64 assert-only (release ignores) -> :71 still submits second without START (wire violation)
  action actHwErrFirst = {
    val submitsSecond = (bufCnt != 0)
    all {
      hwState == "first",
      hwState' = if (submitsSecond and MODE != "fixed") "second" else "idle",
      hwIsRead' = bufIsRead,
      bufCnt' = if (submitsSecond) 0 else bufCnt,
      bufIsRead' = bufIsRead,
      errLatched' = if (MODE == "fixed") false else not(submitsSecond),
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = (wireBad or (submitsSecond and MODE != "fixed")),
      busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
    }
  }

  // [C:mrequest_i2c.c:144-152,154-162] irq_enable/disable: RMW on m_i2c_ptr->irq_mask
  action actIrqCplToggle = {
    val disWhileBusyBug = (MUT_ID == 7 and userIrqCpl and hwState != "idle")
    all {
      userIrqCpl' = not(userIrqCpl),
      userIrqTx' = userIrqTx,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead,
      hwState' = hwState, hwIsRead' = hwIsRead, errLatched' = errLatched,
      wireBad' = (wireBad or disWhileBusyBug), busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
    }
  }

  // [C:mrequest_i2c.c:114-141] fini/re-init resets request and irq_mask
  action actFiniReinit = {
    val staleBug = (MUT_ID == 5 and userIrqCpl)
    all {
      hwState == "idle",
      bufCnt' = 0,
      bufIsRead' = false,
      hwState' = "idle",
      hwIsRead' = false,
      errLatched' = false,
      userIrqCpl' = if (MUT_ID == 5) userIrqCpl else false,
      userIrqTx' = false,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = (unmaskedDeliver or staleBug),
      syncCplCount' = syncCplCount,
    }
  }

  action step = any {
    actPassThru,
    actBufferFirst,
    actBufferFirstZero,
    actSecondSeg,
    actSecondSegZero,
    actHwCplFirst,
    actHwCplFinal,
    actHwErrFirst,
    actIrqCplToggle,
    actFiniReinit,
  }

  invariant invTypeOk =
    bufCnt.in(0.to(3))
    and bufIsRead.in(Set(false, true))
    and hwState.in(HWS)
    and hwIsRead.in(Set(false, true))
    and errLatched.in(Set(false, true))
    and userIrqCpl.in(Set(false, true))
    and userIrqTx.in(Set(false, true))
    and wireBad.in(Set(false, true))
    and busyCorrupt.in(Set(false, true))
    and zeroAlias.in(Set(false, true))
    and doubleSubmit.in(Set(false, true))
    and unmaskedDeliver.in(Set(false, true))
    and syncCplCount.in(0.to(3))

  // [I1-analogue] 错误后不得无 START 续发第二段（:64 仅断言、release 仍走 :71）
  invariant invWireOk = not(wireBad)
  // [U3/I4-2-analogue] 无忙检查：硬件在途时不得接受新事务（:203 只查内部 buffer）
  invariant invNoBusyCorrupt = not(busyCorrupt)
  // [U10-analogue] count==0 首段不得写入 count==0 造成缓冲态别名（:206-211）
  invariant invZeroNoAlias = not(zeroAlias)
  // [S-memset] 第二段提交后必须消费缓冲（:76 memset；mut2 捕获点）
  invariant invSingleConsume =
    (hwState == "second" implies bufCnt == 0)
    and not(doubleSubmit)
  // [I4-5-analogue] 仅向已使能 CPL 的用户交付完成事件
  invariant invUserIrqGate = not(unmaskedDeliver)

  invariant invInductive =
    invTypeOk
    and invWireOk
    and invNoBusyCorrupt
    and invZeroNoAlias
    and invSingleConsume
    and invUserIrqGate

  // [WIT-MR-1] 见证：两段合并事务全流程可达
  invariant noWitMrTwoSeg = not(hwState == "second")
  // [WIT-MR-2] 见证：同步伪 CPL 可达
  invariant noWitMrSyncCpl = not(syncCplCount >= 1)
  // [WIT-MR-3] 见证：透传事务可达
  invariant noWitMrPassThru = not(hwState == "passthru")
}

module mrequest_i2c_model {
  const MODE: str
  const MUT_ID: int

  // [C:mrequest_i2c.h:82,86-89] request buffer & pending-segment state
  var bufCnt: int
  var bufIsRead: bool
  var hwState: str
  var hwIsRead: bool
  var errLatched: bool
  var userIrqCpl: bool
  var userIrqTx: bool
  var wireBad: bool
  var busyCorrupt: bool
  var zeroAlias: bool
  var doubleSubmit: bool
  var unmaskedDeliver: bool
  var syncCplCount: int
  var reqPhase: str
  var silentDrop: bool
  var seg2Rejected: bool

  pure val HWS: Set[str] = Set("idle", "passthru", "first", "second")
  pure val REQ_PHASES: Set[str] = Set("none", "active", "done_ok", "done_err")

  action init = all {
    bufCnt' = 0,
    bufIsRead' = false,
    hwState' = "idle",
    hwIsRead' = false,
    errLatched' = false,
    userIrqCpl' = true,
    userIrqTx' = false,
    wireBad' = false,
    busyCorrupt' = false,
    zeroAlias' = false,
    doubleSubmit' = false,
    unmaskedDeliver' = false,
    syncCplCount' = 0,
    reqPhase' = "none",
    silentDrop' = false,
    seg2Rejected' = false,
  }

  // [C:mrequest_i2c.c:289-301] buffer empty + START|STOP: pass through to hardware
  action actPassThru = {
    nondet rd = oneOf(Set(false, true))
    all {
      bufCnt == 0,
      if (MUT_ID == 0 and MODE == "fixed") hwState == "idle" else true,
      v0PassOk(rd),
      hwState' = "passthru",
      hwIsRead' = rd,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
      reqPhase' = "active",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  pure def v0PassOk(rd: bool): bool = true

  // [C:mrequest_i2c.c:302-312] buffer empty + START no-STOP + count<=3: buffer first segment
  // and deliver fake MASTER_TRANSFER_COMPLETE synchronously (:310)
  action actBufferFirst = {
    nondet rd = oneOf(Set(false, true))
    nondet c = oneOf(1.to(4))
    val dimOk = (c <= 3)
    val allow = if (MUT_ID == 1) true else dimOk
    val busyHw = (hwState != "idle")
    val reentry = (busyHw and MODE != "fixed")
    all {
      bufCnt == 0,
      allow,
      if (MODE == "fixed") not(busyHw) else true,
      bufCnt' = if (reentry and MODE != "fixed") c else c,
      bufIsRead' = rd,
      hwState' = hwState,
      hwIsRead' = hwIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad,
      busyCorrupt' = (busyCorrupt or reentry),
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = if (syncCplCount >= 1) 1 else syncCplCount + 1,
      reqPhase' = if (busyHw) reqPhase else "done_ok",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:302] count==0 with START no-STOP: stores count==0 into
  // request.count -> buffered state indistinguishable from empty (aliasing)
  action actBufferFirstZero = {
    nondet rd = oneOf(Set(false, true))
    val isZeroPath = (MODE != "fixed")
    all {
      bufCnt == 0,
      isZeroPath,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      hwState' = hwState,
      hwIsRead' = hwIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = (zeroAlias or true),
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = if (syncCplCount >= 1) 1 else syncCplCount + 1,
      reqPhase' = if (hwState == "idle") "done_ok" else reqPhase,
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:314-349] buffer non-empty + second segment with STOP
  action actSecondSeg = {
    nondet rd2 = oneOf(Set(false, true))
    nondet c2 = oneOf(1.to(3))
    val secondOk = ((not(bufIsRead) and true) or (bufIsRead and true))
    val noStartCtx = (errLatched or hwState != "idle")
    val badWire = (noStartCtx and MODE != "fixed")
    all {
      bufCnt != 0,
      secondOk,
      if (MODE == "fixed") (hwState == "idle" and not(errLatched)) else true,
      hwState' = "first",
      hwIsRead' = bufIsRead,
      bufCnt' = c2,
      bufIsRead' = rd2,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = if (not(bufIsRead)) true else userIrqTx,
      wireBad' = (wireBad or badWire),
      busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
      reqPhase' = "active",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:314] count==0 second segment must be rejected (no aliasing)
  action actSecondSegZero = {
    all {
      bufCnt != 0,
      hwState == "idle",
      MUT_ID == 4,
      hwState' = "first",
      hwIsRead' = bufIsRead,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = true,
      wireBad' = wireBad,
      busyCorrupt' = busyCorrupt,
      zeroAlias' = true,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
      reqPhase' = "active",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:71-106] __i2c_next_handler CPL/TX on first completion:
  // request.count != 0 -> submit second, memset request, disable internal TX irq
  action actHwCplFirst = {
    val pendingSecond = (bufCnt != 0)
    val skipMemset = (MUT_ID == 2)
    val leakTx = (MUT_ID == 6 and userIrqTx)
    all {
      hwState == "first",
      pendingSecond or (MUT_ID == 2 and bufCnt == 0),
      hwState' = "second",
      hwIsRead' = bufIsRead,
      bufCnt' = if (skipMemset) bufCnt else 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = if (MUT_ID == 6) userIrqTx else false,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = (unmaskedDeliver or leakTx),
      syncCplCount' = syncCplCount,
      reqPhase' = "active",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:102-115] __i2c_next_handler seg2 vsf_i2c_master_request rejected:
  // clears busy & internal irq and delivers MASTER_ERR via __i2c_cpl_isr_handler;
  // MUT_ID == 8 clears busy without error termination notification
  action actHwSeg2Reject = {
    val noNotifyBug = (MUT_ID == 8)
    all {
      hwState == "first",
      bufCnt != 0,
      hwState' = "idle",
      hwIsRead' = hwIsRead,
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl,
      userIrqTx' = false,
      wireBad' = wireBad,
      busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
      reqPhase' = if (noNotifyBug) "active" else "done_err",
      silentDrop' = (silentDrop or noNotifyBug),
      seg2Rejected' = true,
    }
  }

  // [C:mrequest_i2c.c:88-93,115-117] next_handler forwards completion via __i2c_cpl_isr_handler
  action actHwCplFinal = {
    val deliver = (userIrqCpl or MUT_ID == 3)
    all {
      hwState.in(Set("passthru", "second")),
      hwState' = "idle",
      hwIsRead' = hwIsRead,
      bufCnt' = bufCnt,
      bufIsRead' = bufIsRead,
      errLatched' = false,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = (unmaskedDeliver or (not(userIrqCpl) and deliver)),
      syncCplCount' = syncCplCount,
      reqPhase' = "done_ok",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:73,82-87,97-100] first request completes with ERROR irq
  action actHwErrFirst = {
    val submitsSecond = (bufCnt != 0)
    all {
      hwState == "first",
      hwState' = if (submitsSecond and MODE != "fixed") "second" else "idle",
      hwIsRead' = bufIsRead,
      bufCnt' = if (submitsSecond) 0 else bufCnt,
      bufIsRead' = bufIsRead,
      errLatched' = if (MODE == "fixed") false else not(submitsSecond),
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      wireBad' = (wireBad or (submitsSecond and MODE != "fixed")),
      busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias,
      doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
      reqPhase' = if (submitsSecond and MODE != "fixed") "active" else "done_err",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:209-241] irq_enable/disable: RMW on m_i2c_ptr->irq_mask
  action actIrqCplToggle = {
    val disWhileBusyBug = (MUT_ID == 7 and userIrqCpl and hwState != "idle")
    all {
      userIrqCpl' = not(userIrqCpl),
      userIrqTx' = userIrqTx,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead,
      hwState' = hwState, hwIsRead' = hwIsRead, errLatched' = errLatched,
      wireBad' = (wireBad or disWhileBusyBug), busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = unmaskedDeliver,
      syncCplCount' = syncCplCount,
      reqPhase' = reqPhase,
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  // [C:mrequest_i2c.c:120-159] fini/re-init resets request and irq_mask
  action actFiniReinit = {
    val staleBug = (MUT_ID == 5 and userIrqCpl)
    all {
      hwState == "idle",
      bufCnt' = 0,
      bufIsRead' = false,
      hwState' = "idle",
      hwIsRead' = false,
      errLatched' = false,
      userIrqCpl' = if (MUT_ID == 5) userIrqCpl else false,
      userIrqTx' = false,
      wireBad' = wireBad, busyCorrupt' = busyCorrupt,
      zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
      unmaskedDeliver' = (unmaskedDeliver or staleBug),
      syncCplCount' = syncCplCount,
      reqPhase' = "none",
      silentDrop' = silentDrop,
      seg2Rejected' = seg2Rejected,
    }
  }

  action step = any {
    actPassThru,
    actBufferFirst,
    actBufferFirstZero,
    actSecondSeg,
    actSecondSegZero,
    actHwCplFirst,
    actHwSeg2Reject,
    actHwCplFinal,
    actHwErrFirst,
    actIrqCplToggle,
    actFiniReinit,
  }

  invariant invTypeOk =
    bufCnt.in(0.to(3))
    and bufIsRead.in(Set(false, true))
    and hwState.in(HWS)
    and hwIsRead.in(Set(false, true))
    and errLatched.in(Set(false, true))
    and userIrqCpl.in(Set(false, true))
    and userIrqTx.in(Set(false, true))
    and wireBad.in(Set(false, true))
    and busyCorrupt.in(Set(false, true))
    and zeroAlias.in(Set(false, true))
    and doubleSubmit.in(Set(false, true))
    and unmaskedDeliver.in(Set(false, true))
    and syncCplCount.in(0.to(3))
    and reqPhase.in(REQ_PHASES)
    and silentDrop.in(Set(false, true))
    and seg2Rejected.in(Set(false, true))

  invariant invWireOk = not(wireBad)
  invariant invNoBusyCorrupt = not(busyCorrupt)
  invariant invZeroNoAlias = not(zeroAlias)
  invariant invSingleConsume =
    (hwState == "second" implies bufCnt == 0)
    and not(doubleSubmit)
  invariant invUserIrqGate = not(unmaskedDeliver)
  invariant invReqTerminal =
    not(silentDrop)
    and (hwState == "idle" implies reqPhase != "active")
    and (hwState != "idle" implies reqPhase == "active")

  invariant invInductive =
    invTypeOk
    and invWireOk
    and invNoBusyCorrupt
    and invZeroNoAlias
    and invSingleConsume
    and invUserIrqGate
    and invReqTerminal

  invariant noWitMrTwoSeg = not(hwState == "second")
  invariant noWitMrSyncCpl = not(syncCplCount >= 1)
  invariant noWitMrPassThru = not(hwState == "passthru")
  invariant noWitMrSeg2Reject = not(seg2Rejected)
}

module mrequest_i2c {
  import mrequest_i2c_model(MODE = "current_legacy", MUT_ID = 0).*
}

module mrequest_i2c_fixed {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 0).*
}

module mreq_mut1_no_dimof_check {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 1).*
}

module mreq_mut2_no_memset {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 2).*
}

module mreq_mut3_unmasked_cpl {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 3).*
}

module mreq_bug_zero_second {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 4).*
}

module mreq_bug_fini_stale_irq {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 5).*
}

module mreq_bug_tx_irq_leak {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 6).*
}

module mreq_bug_irq_dis_cpl_busy {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 7).*
}

module mreq_bug_seg2_reject_no_notify {
  import mrequest_i2c_model(MODE = "fixed", MUT_ID = 8).*
}
