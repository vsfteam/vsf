// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mux_i2c_state_count_reach", "main": "multiplex_i2c_state_count", "expect": "pass", "step": "stepNoIrq", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 03"}, {"id": "hal_mux_i2c_state_count_inv", "main": "multiplex_i2c_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 03"}, {"id": "hal_mux_i2c_state_count_cover", "main": "multiplex_i2c_state_count", "expect": "pass", "init": "initAllRaw", "step": "stepNoop", "invariants": ["invHandCover"], "source": "verification_records.md 记录 03（反向包含 9,474,084 态，约 155 s）"}]}
module multiplex_i2c_state_count {
  import i2c_abstract_bus_types.* from "./i2c_abstract_bus"
  import multiplex_i2c_core(MODE = "fixed", HW_DISABLE_STOP = false, HW_ERR_AUTO_STOP = false, MUT_ID = 0, SAME_CFG = false).* from "./multiplex_i2c"

  action stepNoIrq = any {
    actInit(0),
    actInit(1),
    actEnable(0),
    actEnable(1),
    actDisable(0),
    actDisable(1),
    actRequest(0),
    actRequest(1),
    actHwByte,
    actHwFinishOk,
    actHwFinishErr,
    actLateStopDetect,
  }

  invariant invSmallInductive =
    invInductive
    and not(v0.irqCpl) and not(v0.irqErr) and v0.lastEv == "none"
    and not(v1.irqCpl) and not(v1.irqErr) and v1.lastEv == "none"
    and not(muxIrqCpl) and not(muxIrqErr)
    and not(lastReject) and not(lastCbResubmit)
    and (staleStopPending implies hwEnabled)
    and (staleStopOwner == 0 implies (v0.inited and v0.rState != "none"))
    and (staleStopOwner == 1 implies (v1.inited and v1.rState != "none"))
    and (v0.rState == "none" implies v0.reqEpoch == 0)
    and (v1.rState == "none" implies v1.reqEpoch == 0)
    and ((v0.rState == "running" and hwBus != "open") implies v0.cmdStart)
    and ((v1.rState == "running" and hwBus != "open") implies v1.cmdStart)
    and (hwTransferred == 1 implies (v0.rState != "none" or v1.rState != "none"))
    and (not(hwReqActive) and hwBus == "open" implies hwTransferred == 1)
    and (not(hwReqActive) and (v0.rState == "none" and v1.rState == "none") implies (hwBus == "idle" and hwTransferred == 0))
    and (hwBus == "unknown" implies (v0.rState != "none" or v1.rState != "none"))

  pure val VALID_INSTS: Set[VInst] =
    tuples(
      tuples(Set(false, true), Set(false, true), Set("none", "queued", "running", "open", "done_cpl", "done_err"), Set(false, true)),
      tuples(Set(false, true), 0.to(1), 0.to(1), 0.to(2))
    ).map(p => {
      inited: p._1._1,
      enabled: p._1._2,
      irqCpl: false,
      irqErr: false,
      rState: p._1._3,
      cmdStart: p._1._4,
      cmdStop: p._2._1,
      transferred: p._2._2,
      savedCount: p._2._3,
      lastEv: "none",
      reqEpoch: p._2._4,
    }).filter(v => instStructOk(v))

  pure val STALE_STOP_TUPLES: Set[(bool, int, int)] =
    tuples(Set(false, true), Set(-1, 0, 1), 0.to(2))

  pure def handPred(
    a0: VInst, a1: VInst, rh: int, ih: int, w: int,
    he: bool, hb: str, hra: bool, hrs: bool, htr: int,
    ssp: bool, sso: int, sse: int
  ): bool = all {
    (rh == -1 implies (w == -1 and not(hra))),
    (w != -1 implies (w != rh and rh != -1)),
    ((a0.rState == "running" or a0.rState == "open") iff (rh == 0)),
    ((a1.rState == "running" or a1.rState == "open") iff (rh == 1)),
    ((a0.rState == "queued") iff (w == 0)),
    ((a1.rState == "queued") iff (w == 1)),
    (ih != -1 implies (a0.inited or a1.inited)),
    (ih == 0 implies a0.inited),
    (ih == 1 implies a1.inited),
    (rh != -1 implies ih == rh),
    (hra implies ((rh == 0 and hrs == a0.cmdStop and htr == a0.transferred) or (rh == 1 and hrs == a1.cmdStop and htr == a1.transferred))),
    (not(hra) implies not(hrs)),
    (not(a0.inited) and not(a1.inited) implies (hb == "idle" and htr == 0)),
    ((a0.rState == "open" or a1.rState == "open") iff (hb == "open" and not(hra))),
    (hb == "open" implies rh != -1),
    ((a0.rState == "running" and hb != "open") implies a0.cmdStart),
    ((a1.rState == "running" and hb != "open") implies a1.cmdStart),
    (ssp implies (sso.in(Set(0, 1)) and sse.in(Set(1, 2)))),
    (not(ssp) implies (sso == -1 and sse == 0)),
    (ssp implies he),
    (sso == 0 implies (a0.inited and a0.rState != "none")),
    (sso == 1 implies (a1.inited and a1.rState != "none")),
    (htr == 1 implies (a0.rState != "none" or a1.rState != "none")),
    (not(hra) and hb == "open" implies htr == 1),
    (not(hra) and a0.rState == "none" and a1.rState == "none" implies (hb == "idle" and htr == 0)),
    (hb == "unknown" implies (a0.rState != "none" or a1.rState != "none")),
    absStateValid(vAbs(a0, hb == "open" and rh == 0)),
    absStateValid(vAbs(a1, hb == "open" and rh == 1)),
  }

  val handOk = handPred(
    v0, v1, reqHolder, initedHolder, waiter,
    hwEnabled, hwBus, hwReqActive, hwReqStop, hwTransferred,
    staleStopPending, staleStopOwner, staleStopEpoch
  )

  invariant invHandCover = invSmallInductive implies handOk

  action initAllInv = {
    nondet a0 = oneOf(VALID_INSTS)
    nondet a1 = oneOf(VALID_INSTS)
    nondet rh = oneOf(Set(-1, 0, 1))
    nondet ih = oneOf(Set(-1, 0, 1))
    nondet w = oneOf(Set(-1, 0, 1))
    nondet hb = oneOf(Set("idle", "open", "unknown"))
    nondet htr = oneOf(0.to(1))
    nondet ss = oneOf(STALE_STOP_TUPLES)
    val he = (a0.enabled or a1.enabled)
    val hra = (a0.rState == "running" or a1.rState == "running")
    val hrs = if (a0.rState == "running") a0.cmdStop else if (a1.rState == "running") a1.cmdStop else false
    val hirq = (a0.inited or a1.inited)
    val ssp = ss._1
    val sso = ss._2
    val sse = ss._3
    all {
      handPred(a0, a1, rh, ih, w, he, hb, hra, hrs, htr, ssp, sso, sse),
      v0' = a0,
      v1' = a1,
      reqHolder' = rh,
      initedHolder' = ih,
      waiter' = w,
      muxIrqCpl' = false,
      muxIrqErr' = false,
      hwEnabled' = he,
      hwBus' = hb,
      hwReqActive' = hra,
      hwReqStop' = hrs,
      hwTransferred' = htr,
      hwIrqCplEn' = hirq,
      hwIrqErrEn' = hirq,
      hwIsrTarget' = -1,
      hwStalled' = false,
      staleStopPending' = ssp,
      staleStopOwner' = sso,
      staleStopEpoch' = sse,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = false,
      wireOk' = true,
      refineOk' = true,
    }
  }

  action initAllRaw = {
    nondet a0 = oneOf(VALID_INSTS)
    nondet a1 = oneOf(VALID_INSTS)
    nondet rh = oneOf(Set(-1, 0, 1))
    nondet ih = oneOf(Set(-1, 0, 1))
    nondet w = oneOf(Set(-1, 0, 1))
    nondet hb = oneOf(Set("idle", "open", "unknown"))
    nondet htr = oneOf(0.to(1))
    nondet ss = oneOf(STALE_STOP_TUPLES)
    val he = (a0.enabled or a1.enabled)
    val hra = (a0.rState == "running" or a1.rState == "running")
    val hrs = if (a0.rState == "running") a0.cmdStop else if (a1.rState == "running") a1.cmdStop else false
    val hirq = (a0.inited or a1.inited)
    val ssp = ss._1
    val sso = ss._2
    val sse = ss._3
    all {
      v0' = a0,
      v1' = a1,
      reqHolder' = rh,
      initedHolder' = ih,
      waiter' = w,
      muxIrqCpl' = false,
      muxIrqErr' = false,
      hwEnabled' = he,
      hwBus' = hb,
      hwReqActive' = hra,
      hwReqStop' = hrs,
      hwTransferred' = htr,
      hwIrqCplEn' = hirq,
      hwIrqErrEn' = hirq,
      hwIsrTarget' = -1,
      hwStalled' = false,
      staleStopPending' = ssp,
      staleStopOwner' = sso,
      staleStopEpoch' = sse,
      lastReject' = false,
      lastCbResubmit' = false,
      staleViolation' = false,
      wireOk' = true,
      refineOk' = true,
    }
  }

  action stepNoop = all {
    v0' = v0, v1' = v1, reqHolder' = reqHolder, initedHolder' = initedHolder, waiter' = waiter,
    muxIrqCpl' = muxIrqCpl, muxIrqErr' = muxIrqErr, hwEnabled' = hwEnabled, hwBus' = hwBus,
    hwReqActive' = hwReqActive, hwReqStop' = hwReqStop, hwTransferred' = hwTransferred,
    hwIrqCplEn' = hwIrqCplEn, hwIrqErrEn' = hwIrqErrEn, hwIsrTarget' = hwIsrTarget, hwStalled' = hwStalled,
    staleStopPending' = staleStopPending, staleStopOwner' = staleStopOwner, staleStopEpoch' = staleStopEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit, staleViolation' = staleViolation,
    wireOk' = wireOk, refineOk' = refineOk,
  }
}
