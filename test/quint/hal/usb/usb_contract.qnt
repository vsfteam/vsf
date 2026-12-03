module usb_contract_core {
  const MUT_ID: int

  pure val MAX_GEN: int = 3

  var devInited: bool
  var ep0St: str
  var epStalled: bool
  var ep0SetupPending: bool
  var busResetPending: bool
  var ep1Configured: bool
  var ep1St: str
  var ep1Dir: str
  var bufOwned: bool
  var ep1Gen: int
  var ep1EvtPending: bool
  var ep1EvtDir: str
  var ep1EvtGen: int
  var ep1AbortedGen: int
  var inCallback: bool
  var cbKind: str
  var cbResubmitted: bool
  var resetAbortedInflight: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def flagNot(a: bool): bool = not(a)
  pure def intsEq(a: int, b: int): bool = a == b
  pure def intsLt(a: int, b: int): bool = a < b
  pure def flagImplies(a: bool, b: bool): bool = a implies b

  action init = all {
    devInited' = false,
    ep0St' = "idle",
    epStalled' = false,
    ep0SetupPending' = false,
    busResetPending' = false,
    ep1Configured' = false,
    ep1St' = "idle",
    ep1Dir' = "none",
    bufOwned' = false,
    ep1Gen' = 0,
    ep1EvtPending' = false,
    ep1EvtDir' = "none",
    ep1EvtGen' = 0,
    ep1AbortedGen' = 0,
    inCallback' = false,
    cbKind' = "none",
    cbResubmitted' = false,
    resetAbortedInflight' = false,
  }

  action actUsbInit: bool = all {
    flagNot(devInited),
    devInited' = true,
    ep0St' = "idle",
    epStalled' = false,
    ep0SetupPending' = false,
    busResetPending' = false,
    ep1Configured' = false,
    ep1St' = "idle",
    ep1Dir' = "none",
    bufOwned' = false,
    ep1Gen' = 0,
    ep1EvtPending' = false,
    ep1EvtDir' = "none",
    ep1EvtGen' = 0,
    ep1AbortedGen' = 0,
    inCallback' = false,
    cbKind' = "none",
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actBusReset: bool = all {
    devInited,
    flagNot(inCallback),
    devInited' = devInited,
    ep0St' = "idle",
    epStalled' = false,
    ep0SetupPending' = false,
    busResetPending' = true,
    ep1Configured' = false,
    ep1St' = "idle",
    ep1Dir' = "none",
    bufOwned' = false,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = false,
    ep1EvtDir' = "none",
    ep1EvtGen' = 0,
    ep1AbortedGen' = if (ep1St != "idle") ep1Gen else ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = flagOr(resetAbortedInflight, ep1St == "inflight"),
  }

  action actEpAdd: bool = all {
    devInited,
    flagNot(ep1Configured),
    ep1Configured' = true,
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actEpSend: bool = all {
    devInited,
    ep1Configured,
    ep1St == "idle",
    flagNot(bufOwned),
    intsLt(ep1Gen, MAX_GEN),
    ep1St' = "inflight",
    ep1Dir' = "send",
    bufOwned' = true,
    ep1Gen' = ep1Gen + 1,
    cbResubmitted' = flagOr(cbResubmitted, flagAnd(inCallback, cbKind == "ep1_cpl")),
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actEpRecv: bool = all {
    devInited,
    ep1Configured,
    ep1St == "idle",
    flagNot(bufOwned),
    intsLt(ep1Gen, MAX_GEN),
    ep1St' = "inflight",
    ep1Dir' = "recv",
    bufOwned' = true,
    ep1Gen' = ep1Gen + 1,
    cbResubmitted' = flagOr(cbResubmitted, flagAnd(inCallback, cbKind == "ep1_cpl")),
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actHwXferDone: bool = {
    val active = ep1St == "inflight"
    val evDir = if (ep1Dir == "send") "in" else "out"
    all {
      devInited,
      flagNot(inCallback),
      flagNot(ep1EvtPending),
      flagOr(active, MUT_ID == 1),
      ep1St' = if (active) "cpl_pending" else ep1St,
      ep1EvtPending' = true,
      ep1EvtDir' = evDir,
      ep1EvtGen' = if (active) ep1Gen else 0,
      devInited' = devInited,
      ep0St' = ep0St,
      epStalled' = epStalled,
      ep0SetupPending' = ep0SetupPending,
      busResetPending' = busResetPending,
      ep1Configured' = ep1Configured,
      ep1Dir' = ep1Dir,
      bufOwned' = bufOwned,
      ep1Gen' = ep1Gen,
      ep1AbortedGen' = ep1AbortedGen,
      inCallback' = inCallback,
      cbKind' = cbKind,
      cbResubmitted' = cbResubmitted,
      resetAbortedInflight' = resetAbortedInflight,
    }
  }

  action actHwStaleGenCpl: bool = {
    val evDir = if (ep1Dir == "send") "in" else "out"
    all {
      MUT_ID == 3,
      devInited,
      flagNot(inCallback),
      ep1St == "inflight",
      flagNot(ep1EvtPending),
      ep1AbortedGen > 0,
      intsLt(ep1AbortedGen, ep1Gen),
      ep1St' = "cpl_pending",
      ep1EvtPending' = true,
      ep1EvtDir' = evDir,
      ep1EvtGen' = ep1AbortedGen,
      devInited' = devInited,
      ep0St' = ep0St,
      epStalled' = epStalled,
      ep0SetupPending' = ep0SetupPending,
      busResetPending' = busResetPending,
      ep1Configured' = ep1Configured,
      ep1Dir' = ep1Dir,
      bufOwned' = bufOwned,
      ep1Gen' = ep1Gen,
      ep1AbortedGen' = ep1AbortedGen,
      inCallback' = inCallback,
      cbKind' = cbKind,
      cbResubmitted' = cbResubmitted,
      resetAbortedInflight' = resetAbortedInflight,
    }
  }

  action actDeliverEp1Evt: bool = all {
    flagNot(inCallback),
    ep1EvtPending,
    inCallback' = true,
    cbKind' = "ep1_cpl",
    ep1EvtPending' = false,
    ep1EvtDir' = "none",
    ep1EvtGen' = 0,
    ep1St' = "idle",
    ep1Dir' = "none",
    bufOwned' = false,
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1Gen' = ep1Gen,
    ep1AbortedGen' = ep1AbortedGen,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actDeliverSetupEvt: bool = all {
    flagNot(inCallback),
    ep0SetupPending,
    inCallback' = true,
    cbKind' = "setup",
    ep0SetupPending' = false,
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actDeliverResetEvt: bool = all {
    flagNot(inCallback),
    busResetPending,
    inCallback' = true,
    cbKind' = "reset",
    busResetPending' = false,
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    ep0SetupPending' = ep0SetupPending,
    ep1Configured' = ep1Configured,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actCbReturn: bool = all {
    inCallback,
    inCallback' = false,
    cbKind' = "none",
    devInited' = devInited,
    ep0St' = ep0St,
    epStalled' = epStalled,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actHwSetup: bool = all {
    devInited,
    flagNot(inCallback),
    ep0St' = "setup",
    epStalled' = false,
    ep0SetupPending' = true,
    ep1EvtPending' = if (MUT_ID == 2) false else ep1EvtPending,
    ep1EvtDir' = if (MUT_ID == 2) "none" else ep1EvtDir,
    ep1EvtGen' = if (MUT_ID == 2) 0 else ep1EvtGen,
    devInited' = devInited,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1AbortedGen' = ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actSetStall: bool = all {
    devInited,
    epStalled' = true,
    devInited' = devInited,
    ep0St' = ep0St,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action actClearStall: bool = all {
    devInited,
    epStalled' = false,
    devInited' = devInited,
    ep0St' = ep0St,
    ep0SetupPending' = ep0SetupPending,
    busResetPending' = busResetPending,
    ep1Configured' = ep1Configured,
    ep1St' = ep1St,
    ep1Dir' = ep1Dir,
    bufOwned' = bufOwned,
    ep1Gen' = ep1Gen,
    ep1EvtPending' = ep1EvtPending,
    ep1EvtDir' = ep1EvtDir,
    ep1EvtGen' = ep1EvtGen,
    ep1AbortedGen' = ep1AbortedGen,
    inCallback' = inCallback,
    cbKind' = cbKind,
    cbResubmitted' = cbResubmitted,
    resetAbortedInflight' = resetAbortedInflight,
  }

  action step = any {
    actUsbInit,
    actBusReset,
    actEpAdd,
    actEpSend,
    actEpRecv,
    actHwXferDone,
    actHwStaleGenCpl,
    actDeliverEp1Evt,
    actDeliverSetupEvt,
    actDeliverResetEvt,
    actCbReturn,
    actHwSetup,
    actSetStall,
    actClearStall,
  }

  invariant invU2BufferOwnership =
    (bufOwned iff ep1St != "idle")
    and ((ep1Dir != "none") iff ep1St != "idle")

  invariant invU3NoDupCpl =
    (ep1EvtPending iff ep1St == "cpl_pending")
    and flagImplies(ep1EvtPending,
          intsEq(ep1EvtGen, ep1Gen)
          and ep1EvtGen > 0
          and flagOr(flagAnd(ep1Dir == "send", ep1EvtDir == "in"),
                     flagAnd(ep1Dir == "recv", ep1EvtDir == "out")))
    and flagImplies(flagNot(ep1EvtPending),
          intsEq(ep1EvtGen, 0) and ep1EvtDir == "none")

  invariant invU4EvtCtx =
    (inCallback iff cbKind != "none")
    and flagImplies(cbKind == "setup", flagNot(ep0SetupPending))
    and flagImplies(cbKind == "ep1_cpl", flagNot(ep1EvtPending))
    and flagImplies(cbKind == "reset", flagNot(busResetPending))

  invariant invU5SetupClearsStall =
    flagImplies(ep0SetupPending, ep0St == "setup")

  invariant invU6GenBound =
    flagImplies(ep1St != "idle", ep1Gen > 0)
    and ep1AbortedGen <= ep1Gen

  invariant invInductive =
    invU2BufferOwnership
    and invU3NoDupCpl
    and invU4EvtCtx
    and invU5SetupClearsStall
    and invU6GenBound

  invariant invInductiveApalache =
    devInited.in(Set(false, true))
    and ep0St.in(Set("idle", "setup", "data_in", "data_out", "status"))
    and epStalled.in(Set(false, true))
    and ep0SetupPending.in(Set(false, true))
    and busResetPending.in(Set(false, true))
    and ep1Configured.in(Set(false, true))
    and ep1St.in(Set("idle", "inflight", "cpl_pending"))
    and ep1Dir.in(Set("none", "send", "recv"))
    and bufOwned.in(Set(false, true))
    and ep1Gen.in(0.to(MAX_GEN))
    and ep1EvtPending.in(Set(false, true))
    and ep1EvtDir.in(Set("none", "in", "out"))
    and ep1EvtGen.in(0.to(MAX_GEN))
    and ep1AbortedGen.in(0.to(MAX_GEN))
    and inCallback.in(Set(false, true))
    and cbKind.in(Set("none", "setup", "ep1_cpl", "reset"))
    and cbResubmitted.in(Set(false, true))
    and resetAbortedInflight.in(Set(false, true))
    and invInductive

  invariant noWitUsbCbResub = flagNot(cbResubmitted)
  invariant noWitUsbResetAbort = flagNot(resetAbortedInflight)
  invariant noWitUsbEp0Ep1Coexist = flagNot(flagAnd(ep0SetupPending, ep1EvtPending))
}

module usb_contract {
  import usb_contract_core(MUT_ID = 0).*
}

module usb_mut1_no_completion {
  import usb_contract_core(MUT_ID = 1).*
}

module usb_mut2_setup_swallows_ep1_cpl {
  import usb_contract_core(MUT_ID = 2).*
}

module usb_mut3_stale_gen_misdelivery {
  import usb_contract_core(MUT_ID = 3).*
}
