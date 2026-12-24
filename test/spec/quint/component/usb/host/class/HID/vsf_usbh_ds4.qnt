// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_ds4_safety", "main": "vsf_usbh_ds4", "expect": "pass", "invariants": ["invAll"]}, {"id": "vsf_usbh_ds4_inductive", "main": "vsf_usbh_ds4", "expect": "pass", "init": "initInductive", "invariants": ["invAll"]}, {"id": "vsf_usbh_ds4_inductive_count", "main": "vsf_usbh_ds4", "expect": "pass", "init": "initInductive", "step": "stutter", "invariants": ["invAll"]}, {"id": "vsf_usbh_ds4_liveness_probe", "main": "vsf_usbh_ds4", "expect": "pass", "temporal": "propProbeCompletes"}, {"id": "vsf_usbh_ds4_liveness_out", "main": "vsf_usbh_ds4", "expect": "pass", "temporal": "propOutCompletes"}, {"id": "vsf_usbh_ds4_liveness_in", "main": "vsf_usbh_ds4", "expect": "pass", "temporal": "propInReportProgress"}, {"id": "vsf_usbh_ds4_liveness_disconnect", "main": "vsf_usbh_ds4", "expect": "pass", "temporal": "propDisconnectReclaims"}, {"id": "vsf_usbh_ds4_mut_unknown_report_id", "main": "vsf_usbh_ds4_mut_unknown_report_id", "expect": "violation", "invariants": ["invNoBadReportId"]}, {"id": "vsf_usbh_ds4_mut_resubmit_on_cancel", "main": "vsf_usbh_ds4_mut_resubmit_on_cancel", "expect": "violation", "invariants": ["invNoResubmitOnErrorOrCancel"]}, {"id": "vsf_usbh_ds4_mut_out_fail_deadlock", "main": "vsf_usbh_ds4_mut_out_fail_deadlock", "expect": "violation", "invariants": ["invOutIdleMatchesUrb"]}, {"id": "vsf_usbh_ds4_mut_concurrent_out_race", "main": "vsf_usbh_ds4_mut_concurrent_out_race", "expect": "violation", "invariants": ["invNoOutRace"]}, {"id": "vsf_usbh_ds4_mut_unpaired_on_free", "main": "vsf_usbh_ds4_mut_unpaired_on_free", "expect": "violation", "invariants": ["invOnNewFreePaired"]}, {"id": "vsf_usbh_ds4_mut_set_idle_crit_leak", "main": "vsf_usbh_ds4_mut_set_idle_crit_leak", "expect": "violation", "invariants": ["invEp0CritClean"]}, {"id": "vsf_usbh_ds4_mut_probe_null_deref", "main": "vsf_usbh_ds4_mut_probe_null_deref", "expect": "violation", "invariants": ["invNoProbeNullDeref"]}, {"id": "vsf_usbh_ds4_mut_gyro_neg_lshift", "main": "vsf_usbh_ds4_mut_gyro_neg_lshift", "expect": "violation", "invariants": ["invNoGyroUb"]}, {"id": "vsf_usbh_ds4_mut_stuck_second_poll", "main": "vsf_usbh_ds4_mut_stuck_second_poll", "expect": "violation", "temporal": "propInReportProgress", "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_wit_two_consecutive_polls", "main": "vsf_usbh_ds4", "expect": "violation", "invariants": ["noWitnessTwoConsecutivePollsDone"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_wit_disconnect_second_poll_distinct", "main": "vsf_usbh_ds4", "expect": "violation", "invariants": ["noWitnessDisconnectSecondPollDistinct"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_wit_sensor_zero", "main": "vsf_usbh_ds4", "expect": "violation", "invariants": ["noWitnessSensorZero"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_wit_sensor_pos_distinct", "main": "vsf_usbh_ds4", "expect": "violation", "invariants": ["noWitnessSensorPosDistinct"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_wit_sensor_neg_distinct", "main": "vsf_usbh_ds4", "expect": "violation", "invariants": ["noWitnessSensorNegDistinct"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_wit_sensor_mixed_distinct", "main": "vsf_usbh_ds4", "expect": "violation", "invariants": ["noWitnessSensorMixedDistinct"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_mut_gyro_axis_swap", "main": "vsf_usbh_ds4_mut_gyro_axis_swap", "expect": "violation", "invariants": ["invSensorAxesMatch"], "source": "VSF spec vsf_usbh_ds4"}, {"id": "vsf_usbh_ds4_mut_gyro_scale_wrong", "main": "vsf_usbh_ds4_mut_gyro_scale_wrong", "expect": "violation", "invariants": ["invSensorValuesMatch"], "source": "VSF spec vsf_usbh_ds4"}]}
module vsf_usbh_ds4_core {
  const MODE: str

  pure val PHASES = Set(
    "detached",
    "probed",
    "set_idle_inflight",
    "ready",
    "disconnected"
  )
  pure val URB_STATES = Set("none", "idle", "in_flight", "freed")
  pure val OUT_CMDS = Set("none", "rumble", "led")
  pure val IN_GENS = Set(0, 1, 2)
  pure val IN_GEN_STATES = Set("none", "pending", "ok", "err", "disconnected")
  pure val SENSOR_SAMPLES = Set("zero", "pos_distinct", "neg_distinct", "mixed_distinct")
  pure val LAST_SENSOR_SAMPLES = Set("none", "zero", "pos_distinct", "neg_distinct", "mixed_distinct")

  type SensorEvent = {
    sType: str,
    sAxis: str,
    sVal: int,
  }

  pure def sampleHasNegGyro(sample: str): bool =
    sample == "neg_distinct" or sample == "mixed_distinct"

  pure def expectedSensors(sample: str): List[SensorEvent] =
    if (sample == "zero") [
      { sType: "acc", sAxis: "x", sVal: 0 },
      { sType: "acc", sAxis: "y", sVal: 0 },
      { sType: "acc", sAxis: "z", sVal: 0 },
      { sType: "gyro", sAxis: "pitch", sVal: 0 * 1024 },
      { sType: "gyro", sAxis: "yaw", sVal: 0 * 1024 },
      { sType: "gyro", sAxis: "roll", sVal: 0 * 1024 },
    ] else if (sample == "pos_distinct") [
      { sType: "acc", sAxis: "x", sVal: 101 },
      { sType: "acc", sAxis: "y", sVal: 202 },
      { sType: "acc", sAxis: "z", sVal: 303 },
      { sType: "gyro", sAxis: "pitch", sVal: 404 * 1024 },
      { sType: "gyro", sAxis: "yaw", sVal: 505 * 1024 },
      { sType: "gyro", sAxis: "roll", sVal: 606 * 1024 },
    ] else if (sample == "neg_distinct") [
      { sType: "acc", sAxis: "x", sVal: -101 },
      { sType: "acc", sAxis: "y", sVal: -202 },
      { sType: "acc", sAxis: "z", sVal: -303 },
      { sType: "gyro", sAxis: "pitch", sVal: -404 * 1024 },
      { sType: "gyro", sAxis: "yaw", sVal: -505 * 1024 },
      { sType: "gyro", sAxis: "roll", sVal: -606 * 1024 },
    ] else if (sample == "mixed_distinct") [
      { sType: "acc", sAxis: "x", sVal: -1234 },
      { sType: "acc", sAxis: "y", sVal: 0 },
      { sType: "acc", sAxis: "z", sVal: 2048 },
      { sType: "gyro", sAxis: "pitch", sVal: -7 * 1024 },
      { sType: "gyro", sAxis: "yaw", sVal: 0 * 1024 },
      { sType: "gyro", sAxis: "roll", sVal: 32767 * 1024 },
    ] else []

  pure def emittedSensorsFor(sample: str, mode: str): List[SensorEvent] = {
    val base = expectedSensors(sample)
    if (sample == "none") []
    else if (mode == "gyro_axis_swap") [
      base[0],
      base[1],
      base[2],
      { ...base[3], sAxis: "yaw" },
      { ...base[4], sAxis: "pitch" },
      base[5],
    ] else if (mode == "gyro_scale_wrong") [
      base[0],
      base[1],
      base[2],
      { ...base[3], sVal: base[3].sVal / 2 },
      { ...base[4], sVal: base[4].sVal / 2 },
      { ...base[5], sVal: base[5].sVal / 2 },
    ] else base
  }

  type UsbhDs4State = {
    phase: str,
    ds4Alloc: bool,
    onNewCalled: bool,
    ep0CritHeld: bool,
    outIdle: bool,
    outReportId: int,
    outDummyFF: bool,
    inUrb: str,
    outUrb: str,
    outCmd: str,
    inGen: int,
    inGen1: str,
    inGen2: str,
    lastSensorSample: str,
    emittedSensors: List[SensorEvent],
    badReportIdError: bool,
    resubmitError: bool,
    outRaceError: bool,
    onFreeMismatchError: bool,
    critLeakError: bool,
    probeNullDerefError: bool,
    gyroUbError: bool,
    lastOp: str,
  }

  var st: UsbhDs4State
  val vars = st

  action init = {
    st' = {
      phase: "detached",
      ds4Alloc: false,
      onNewCalled: false,
      ep0CritHeld: false,
      outIdle: false,
      outReportId: 0,
      outDummyFF: false,
      inUrb: "none",
      outUrb: "none",
      outCmd: "none",
      inGen: 0,
      inGen1: "none",
      inGen2: "none",
      lastSensorSample: "none",
      emittedSensors: [],
      badReportIdError: false,
      resubmitError: false,
      outRaceError: false,
      onFreeMismatchError: false,
      critLeakError: false,
      probeNullDerefError: false,
      gyroUbError: false,
      lastOp: "none",
    }
  }

  pure def doDisconnect(s: UsbhDs4State, op: str): UsbhDs4State = {
    val badOnFree = (MODE == "unpaired_on_free") and not(s.onNewCalled)
    val leakCrit = (MODE == "set_idle_crit_leak") and s.ep0CritHeld
    {
      ...s,
      phase: "disconnected",
      ds4Alloc: false,
      onNewCalled: false,
      ep0CritHeld: if (leakCrit) true else false,
      outIdle: false,
      outReportId: 0,
      outDummyFF: false,
      inUrb: if (s.inUrb == "none") "none" else "freed",
      outUrb: if (s.outUrb == "none") "none" else "freed",
      outCmd: "none",
      inGen1: if (s.inGen1 == "pending") "disconnected" else s.inGen1,
      inGen2: if (s.inGen2 == "pending") "disconnected" else s.inGen2,
      lastSensorSample: "none",
      emittedSensors: [],
      onFreeMismatchError: s.onFreeMismatchError or badOnFree,
      critLeakError: s.critLeakError or leakCrit,
      lastOp: op,
    }
  }

  action probe = all {
    st.phase == "detached" or st.phase == "disconnected",
    nondet vidPidHidMatch = oneOf(Bool)
    nondet hidProbeOk = oneOf(Bool)
    if (not(vidPidHidMatch)) {
      st' = {
        ...st,
        phase: "detached",
        ds4Alloc: false,
        onNewCalled: false,
        ep0CritHeld: false,
        outIdle: false,
        outReportId: 0,
        outDummyFF: false,
        inUrb: "none",
        outUrb: "none",
        outCmd: "none",
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastSensorSample: "none",
        emittedSensors: [],
        lastOp: "probe_no_match",
      }
    } else if (hidProbeOk) {
      st' = {
        ...st,
        phase: "probed",
        ds4Alloc: true,
        onNewCalled: false,
        ep0CritHeld: false,
        outIdle: true,
        outReportId: 5,
        outDummyFF: true,
        inUrb: "none",
        outUrb: "none",
        outCmd: "none",
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastSensorSample: "none",
        emittedSensors: [],
        lastOp: "probe_ok",
      }
    } else {
      val nullDeref = MODE == "probe_null_deref"
      st' = {
        ...st,
        phase: "detached",
        ds4Alloc: false,
        onNewCalled: false,
        ep0CritHeld: false,
        outIdle: false,
        outReportId: 0,
        outDummyFF: false,
        inUrb: "none",
        outUrb: "none",
        outCmd: "none",
        inGen: 0,
        inGen1: "none",
        inGen2: "none",
        lastSensorSample: "none",
        emittedSensors: [],
        probeNullDerefError: st.probeNullDerefError or nullDeref,
        lastOp: "probe_hid_fail",
      }
    }
  }

  action startSetIdle = all {
    st.phase == "probed",
    nondet submitOk = oneOf(Bool)
    if (submitOk) {
      st' = {
        ...st,
        phase: "set_idle_inflight",
        ep0CritHeld: true,
        lastOp: "set_idle_submit",
      }
    } else {
      val s1 = { ...st, ep0CritHeld: true }
      if (MODE == "set_idle_crit_leak") {
        st' = doDisconnect(s1, "set_idle_submit_fail")
      } else {
        st' = doDisconnect({ ...s1, ep0CritHeld: false }, "set_idle_submit_fail")
      }
    }
  }

  action setIdleComplete = all {
    st.phase == "set_idle_inflight",
    nondet status = oneOf(Set("ok", "stall", "canceled"))
    nondet inSubmitOk = oneOf(Bool)
    if (status == "canceled") {
      st' = doDisconnect({ ...st, ep0CritHeld: false }, "set_idle_canceled")
    } else {
      st' = {
        ...st,
        phase: "ready",
        ep0CritHeld: false,
        onNewCalled: true,
        inUrb: if (inSubmitOk) "in_flight" else "idle",
        inGen: if (inSubmitOk) 1 else 0,
        inGen1: if (inSubmitOk) "pending" else "none",
        inGen2: "none",
        lastSensorSample: "none",
        emittedSensors: [],
        lastOp: if (inSubmitOk) "ready_polling" else "ready_in_idle",
      }
    }
  }

  action inSubmit = all {
    st.phase == "ready",
    st.inUrb == "idle",
    nondet submitOk = oneOf(Bool)
    val nextGen = if (submitOk) (if (st.inGen == 0) 1 else if (st.inGen == 1) 2 else st.inGen) else st.inGen
    val nextGen1 = if (submitOk and st.inGen == 0) "pending" else st.inGen1
    val nextGen2 = if (submitOk and st.inGen == 1) "pending" else st.inGen2
    st' = {
      ...st,
      inUrb: if (submitOk) "in_flight" else "idle",
      inGen: nextGen,
      inGen1: nextGen1,
      inGen2: nextGen2,
      lastOp: if (submitOk) "in_submit_ok" else "in_submit_fail",
    }
  }

  action inComplete = all {
    st.phase == "ready",
    st.inUrb == "in_flight",
    not(MODE == "stuck_second_poll" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "pending"),
    nondet status = oneOf(Set("ok", "err", "canceled"))
    nondet lenKind = oneOf(Set("exact64", "short", "over"))
    nondet reportId = oneOf(Set("id01", "unknown"))
    nondet sensorSample = oneOf(SENSOR_SAMPLES)
    nondet resubmitOk = oneOf(Bool)
    if (status == "ok") {
      val lenOk = lenKind == "exact64"
      val idOk = reportId == "id01"
      val willParse = lenOk and (idOk or MODE == "accept_unknown_id")
      val badId = lenOk and not(idOk) and (MODE == "accept_unknown_id")
      val badGyro = willParse and sampleHasNegGyro(sensorSample) and (MODE == "gyro_neg_lshift")
      val op =
        if (willParse) (if (resubmitOk) "in_parsed_resubmit" else "in_parsed_no_resubmit")
        else if (not(lenOk)) (if (resubmitOk) "in_short_ignored" else "in_ignored_no_resubmit")
        else (if (resubmitOk) "in_unknown_id_ignored" else "in_ignored_no_resubmit")
      val nextGen = if (st.inGen == 1 and resubmitOk) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "ok" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1 and resubmitOk) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "ok"
        else st.inGen2
      st' = {
        ...st,
        inUrb: if (resubmitOk) "in_flight" else "idle",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        lastSensorSample: if (willParse) sensorSample else "none",
        emittedSensors: if (willParse) emittedSensorsFor(sensorSample, MODE) else [],
        badReportIdError: st.badReportIdError or badId,
        gyroUbError: st.gyroUbError or badGyro,
        lastOp: op,
      }
    } else {
      val badResubmit = MODE == "resubmit_on_cancel"
      val nextGen = if (st.inGen == 1 and badResubmit) 2 else st.inGen
      val nextGen1 = if (st.inGen == 1) "err" else st.inGen1
      val nextGen2 =
        if (st.inGen == 1 and badResubmit) "pending"
        else if (st.inGen == 2 and st.inGen2 == "pending") "err"
        else st.inGen2
      st' = {
        ...st,
        inUrb: if (badResubmit) "in_flight" else "idle",
        inGen: nextGen,
        inGen1: nextGen1,
        inGen2: nextGen2,
        lastSensorSample: "none",
        emittedSensors: [],
        resubmitError: st.resubmitError or badResubmit,
        lastOp: if (status == "canceled") "in_canceled" else "in_err",
      }
    }
  }

  action outRequest = all {
    st.phase == "ready",
    nondet cmd = oneOf(Set("rumble", "led"))
    nondet sendOk = oneOf(Bool)
    if (st.outIdle) {
      if (sendOk) {
        st' = {
          ...st,
          outIdle: false,
          outUrb: "in_flight",
          outCmd: cmd,
          lastOp: if (cmd == "rumble") "out_rumble_sent" else "out_led_sent",
        }
      } else {
        val deadlockBug = MODE == "out_fail_deadlock"
        st' = {
          ...st,
          outIdle: if (deadlockBug) false else true,
          outUrb: if (st.outUrb == "none") "idle" else st.outUrb,
          outCmd: "none",
          lastOp: "out_send_fail",
        }
      }
    } else {
      val raceBug = MODE == "concurrent_out_race"
      st' = {
        ...st,
        outRaceError: st.outRaceError or raceBug,
        outCmd: if (raceBug) cmd else st.outCmd,
        lastOp: "out_busy_reject",
      }
    }
  }

  action outComplete = all {
    st.phase == "ready",
    st.outUrb == "in_flight",
    nondet ok = oneOf(Bool)
    st' = {
      ...st,
      outIdle: true,
      outUrb: "idle",
      outCmd: "none",
      lastOp: if (ok) "out_done_ok" else "out_done_err",
    }
  }

  action disconnect = all {
    st.phase.in(Set("probed", "set_idle_inflight", "ready")),
    val hadInFlight = (st.inUrb == "in_flight") or (st.outUrb == "in_flight")
    val op =
      if (st.phase == "probed" or st.phase == "set_idle_inflight") "disconnect_during_probe"
      else if (hadInFlight) "disconnect_inflight"
      else "disconnect_idle"
    st' = doDisconnect(st, op),
  }

  action step = any {
    probe,
    startSetIdle,
    setIdleComplete,
    inSubmit,
    inComplete,
    outRequest,
    outComplete,
    disconnect,
  }

  action stutter = {
    st' = st
  }

  val invTypeOk = all {
    st.phase.in(PHASES),
    st.inUrb.in(URB_STATES),
    st.outUrb.in(URB_STATES),
    st.outCmd.in(OUT_CMDS),
    st.outReportId.in(Set(0, 5)),
    st.inGen.in(IN_GENS),
    st.inGen1.in(IN_GEN_STATES),
    st.inGen2.in(IN_GEN_STATES),
    st.lastSensorSample.in(LAST_SENSOR_SAMPLES),
  }

  val invInGenLedger = all {
    (st.phase == "detached" or st.phase == "probed" or st.phase == "set_idle_inflight") implies (
      st.inGen == 0 and st.inGen1 == "none" and st.inGen2 == "none"
    ),
    (st.phase == "ready") implies (
      ((st.inGen == 0) implies (st.inGen1 == "none" and st.inGen2 == "none" and st.inUrb != "in_flight"))
        and ((st.inGen == 1) implies (
          st.inGen1.in(Set("pending", "ok", "err"))
            and st.inGen2 == "none"
            and ((st.inGen1 == "pending") == (st.inUrb == "in_flight"))
        ))
        and ((st.inGen == 2) implies (
          st.inGen1.in(Set("ok", "err"))
            and st.inGen2.in(Set("pending", "ok", "err"))
            and ((st.inGen2 == "pending") implies (st.inUrb == "in_flight"))
        ))
    ),
    (st.phase == "disconnected") implies (
      ((st.inGen == 0) implies (st.inGen1 == "none" and st.inGen2 == "none"))
        and ((st.inGen == 1) implies (st.inGen1.in(Set("ok", "err", "disconnected")) and st.inGen2 == "none"))
        and ((st.inGen == 2) implies (st.inGen1.in(Set("ok", "err")) and st.inGen2.in(Set("ok", "err", "disconnected"))))
    ),
  }

  val invLifecycleConsistency = all {
    (st.phase == "detached") implies (
      not(st.ds4Alloc) and not(st.onNewCalled) and not(st.ep0CritHeld)
        and not(st.outIdle) and st.outReportId == 0 and not(st.outDummyFF)
        and st.inUrb == "none" and st.outUrb == "none" and st.outCmd == "none"
    ),
    (st.phase == "disconnected") implies (
      not(st.ds4Alloc) and not(st.onNewCalled) and not(st.ep0CritHeld)
        and not(st.outIdle) and st.outReportId == 0 and not(st.outDummyFF)
        and st.inUrb.in(Set("none", "freed"))
        and st.outUrb.in(Set("none", "freed"))
        and st.outCmd == "none"
    ),
    (st.phase == "probed") implies (
      st.ds4Alloc and not(st.onNewCalled) and not(st.ep0CritHeld)
        and st.outIdle and st.outReportId == 5 and st.outDummyFF
        and st.inUrb == "none" and st.outUrb == "none" and st.outCmd == "none"
    ),
    (st.phase == "set_idle_inflight") implies (
      st.ds4Alloc and not(st.onNewCalled) and st.ep0CritHeld
        and st.outIdle and st.outReportId == 5 and st.outDummyFF
        and st.inUrb == "none" and st.outUrb == "none" and st.outCmd == "none"
    ),
    (st.phase == "ready") implies (
      st.ds4Alloc and st.onNewCalled and not(st.ep0CritHeld)
        and st.outReportId == 5 and st.outDummyFF
        and st.inUrb.in(Set("idle", "in_flight"))
        and st.outUrb.in(Set("none", "idle", "in_flight"))
        and ((st.outUrb == "in_flight") implies st.outCmd.in(Set("rumble", "led")))
        and ((st.outUrb != "in_flight") implies (st.outCmd == "none"))
    ),
  }

  val invOutIdleMatchesUrb =
    (st.phase == "ready") implies (st.outIdle == (st.outUrb != "in_flight"))

  val invOutHeaderFixed =
    st.ds4Alloc implies (st.outReportId == 5 and st.outDummyFF)

  val invNoBadReportId = not(st.badReportIdError)
  val invNoResubmitOnErrorOrCancel = not(st.resubmitError)
  val invNoOutRace = not(st.outRaceError)
  val invOnNewFreePaired = not(st.onFreeMismatchError)
  val invEp0CritClean =
    not(st.critLeakError) and ((st.phase != "set_idle_inflight") implies not(st.ep0CritHeld))
  val invNoProbeNullDeref = not(st.probeNullDerefError)
  val invNoGyroUb = not(st.gyroUbError)

  val invSensorEventCount = all {
    (st.phase != "ready") implies (st.lastSensorSample == "none" and st.emittedSensors.length() == 0),
    (st.lastSensorSample == "none") implies (st.emittedSensors.length() == 0),
    (st.lastSensorSample != "none") implies (st.emittedSensors.length() == 6),
  }

  val invSensorAxesMatch =
    (st.lastSensorSample != "none") implies (
      st.emittedSensors.length() == 6 and 0.to(5).forall(i =>
        st.emittedSensors[i].sType == expectedSensors(st.lastSensorSample)[i].sType
          and st.emittedSensors[i].sAxis == expectedSensors(st.lastSensorSample)[i].sAxis
      )
    )

  val invSensorValuesMatch =
    (st.lastSensorSample != "none") implies (
      st.emittedSensors.length() == 6 and 0.to(5).forall(i =>
        st.emittedSensors[i].sVal == expectedSensors(st.lastSensorSample)[i].sVal
      )
    )

  invariant invAll = all {
    invTypeOk,
    invLifecycleConsistency,
    invInGenLedger,
    invOutIdleMatchesUrb,
    invOutHeaderFixed,
    invNoBadReportId,
    invNoResubmitOnErrorOrCancel,
    invNoOutRace,
    invOnNewFreePaired,
    invEp0CritClean,
    invNoProbeNullDeref,
    invNoGyroUb,
    invSensorEventCount,
    invSensorAxesMatch,
    invSensorValuesMatch,
  }

  action initInductive = {
    nondet phase = oneOf(PHASES)
    nondet ds4Alloc = oneOf(Bool)
    nondet onNewCalled = oneOf(Bool)
    nondet ep0CritHeld = oneOf(Bool)
    nondet outIdle = oneOf(Bool)
    nondet outReportId = oneOf(Set(0, 5))
    nondet outDummyFF = oneOf(Bool)
    nondet inUrb = oneOf(URB_STATES)
    nondet outUrb = oneOf(URB_STATES)
    nondet outCmd = oneOf(OUT_CMDS)
    val sensorPool = if (phase == "ready") LAST_SENSOR_SAMPLES else Set("none")
    nondet lastSensorSample = oneOf(sensorPool)
    val ledgerPool =
      if (phase == "ready") (
        if (inUrb == "in_flight") Set(
          (1, "pending", "none"),
          (2, "ok", "pending"),
          (2, "ok", "ok"),
          (2, "ok", "err"),
          (2, "err", "pending"),
          (2, "err", "ok"),
          (2, "err", "err")
        ) else Set(
          (0, "none", "none"),
          (1, "ok", "none"),
          (1, "err", "none"),
          (2, "ok", "ok"),
          (2, "ok", "err"),
          (2, "err", "ok"),
          (2, "err", "err")
        )
      ) else if (phase == "disconnected") Set(
        (0, "none", "none"),
        (1, "ok", "none"),
        (1, "err", "none"),
        (1, "disconnected", "none"),
        (2, "ok", "ok"),
        (2, "ok", "err"),
        (2, "ok", "disconnected"),
        (2, "err", "ok"),
        (2, "err", "err"),
        (2, "err", "disconnected")
      ) else Set((0, "none", "none"))
    nondet ledger = oneOf(ledgerPool)
    val c: UsbhDs4State = {
      phase: phase,
      ds4Alloc: ds4Alloc,
      onNewCalled: onNewCalled,
      ep0CritHeld: ep0CritHeld,
      outIdle: outIdle,
      outReportId: outReportId,
      outDummyFF: outDummyFF,
      inUrb: inUrb,
      outUrb: outUrb,
      outCmd: outCmd,
      inGen: ledger._1,
      inGen1: ledger._2,
      inGen2: ledger._3,
      lastSensorSample: lastSensorSample,
      emittedSensors: expectedSensors(lastSensorSample),
      badReportIdError: false,
      resubmitError: false,
      outRaceError: false,
      onFreeMismatchError: false,
      critLeakError: false,
      probeNullDerefError: false,
      gyroUbError: false,
      lastOp: "none",
    }
    all {
      (c.phase == "detached") implies (
        not(c.ds4Alloc) and not(c.onNewCalled) and not(c.ep0CritHeld)
          and not(c.outIdle) and c.outReportId == 0 and not(c.outDummyFF)
          and c.inUrb == "none" and c.outUrb == "none" and c.outCmd == "none"
      ),
      (c.phase == "disconnected") implies (
        not(c.ds4Alloc) and not(c.onNewCalled) and not(c.ep0CritHeld)
          and not(c.outIdle) and c.outReportId == 0 and not(c.outDummyFF)
          and c.inUrb.in(Set("none", "freed"))
          and c.outUrb.in(Set("none", "freed"))
          and c.outCmd == "none"
      ),
      (c.phase == "probed") implies (
        c.ds4Alloc and not(c.onNewCalled) and not(c.ep0CritHeld)
          and c.outIdle and c.outReportId == 5 and c.outDummyFF
          and c.inUrb == "none" and c.outUrb == "none" and c.outCmd == "none"
      ),
      (c.phase == "set_idle_inflight") implies (
        c.ds4Alloc and not(c.onNewCalled) and c.ep0CritHeld
          and c.outIdle and c.outReportId == 5 and c.outDummyFF
          and c.inUrb == "none" and c.outUrb == "none" and c.outCmd == "none"
      ),
      (c.phase == "ready") implies (
        c.ds4Alloc and c.onNewCalled and not(c.ep0CritHeld)
          and c.outReportId == 5 and c.outDummyFF
          and c.inUrb.in(Set("idle", "in_flight"))
          and c.outUrb.in(Set("none", "idle", "in_flight"))
          and (c.outIdle == (c.outUrb != "in_flight"))
          and ((c.outUrb == "in_flight") implies c.outCmd.in(Set("rumble", "led")))
          and ((c.outUrb != "in_flight") implies (c.outCmd == "none"))
      ),
      st' = c,
    }
  }

  val witnessReadyPolling =
    st.phase == "ready" and st.inUrb == "in_flight" and st.lastOp == "ready_polling"
  val witnessInParsed =
    st.phase == "ready" and st.inUrb == "in_flight" and st.lastOp == "in_parsed_resubmit"
  val witnessInShortIgnored =
    st.phase == "ready" and st.inUrb == "in_flight" and st.lastOp == "in_short_ignored"
  val witnessInUnknownIdIgnored =
    st.phase == "ready" and st.inUrb == "in_flight" and st.lastOp == "in_unknown_id_ignored"
  val witnessOutDone =
    st.phase == "ready" and st.outIdle and st.outUrb == "idle" and st.lastOp == "out_done_ok"
  val witnessOutBusyRejected =
    st.phase == "ready" and not(st.outIdle) and st.outUrb == "in_flight" and st.lastOp == "out_busy_reject"
  val witnessDisconnectInFlight =
    st.phase == "disconnected" and not(st.ds4Alloc) and st.lastOp == "disconnect_inflight"
  val witnessDisconnectDuringProbe =
    st.phase == "disconnected" and not(st.ds4Alloc) and not(st.ep0CritHeld) and st.lastOp == "disconnect_during_probe"
  val witnessTwoConsecutivePollsDone =
    st.phase == "ready" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "ok"
  val witnessDisconnectSecondPollDistinct =
    st.phase == "disconnected" and st.inGen == 2 and st.inGen1 == "ok" and st.inGen2 == "disconnected"
  val witnessSensorZero =
    st.phase == "ready" and st.lastSensorSample == "zero" and st.emittedSensors.length() == 6
  val witnessSensorPosDistinct =
    st.phase == "ready" and st.lastSensorSample == "pos_distinct" and st.emittedSensors.length() == 6
  val witnessSensorNegDistinct =
    st.phase == "ready" and st.lastSensorSample == "neg_distinct" and st.emittedSensors.length() == 6
  val witnessSensorMixedDistinct =
    st.phase == "ready" and st.lastSensorSample == "mixed_distinct" and st.emittedSensors.length() == 6

  val noWitnessReadyPolling = not(witnessReadyPolling)
  val noWitnessInParsed = not(witnessInParsed)
  val noWitnessInShortIgnored = not(witnessInShortIgnored)
  val noWitnessInUnknownIdIgnored = not(witnessInUnknownIdIgnored)
  val noWitnessOutDone = not(witnessOutDone)
  val noWitnessOutBusyRejected = not(witnessOutBusyRejected)
  val noWitnessDisconnectInFlight = not(witnessDisconnectInFlight)
  val noWitnessDisconnectDuringProbe = not(witnessDisconnectDuringProbe)
  val noWitnessTwoConsecutivePollsDone = not(witnessTwoConsecutivePollsDone)
  val noWitnessDisconnectSecondPollDistinct = not(witnessDisconnectSecondPollDistinct)
  val noWitnessSensorZero = not(witnessSensorZero)
  val noWitnessSensorPosDistinct = not(witnessSensorPosDistinct)
  val noWitnessSensorNegDistinct = not(witnessSensorNegDistinct)
  val noWitnessSensorMixedDistinct = not(witnessSensorMixedDistinct)

  temporal propProbeCompletes =
    (startSetIdle.weakFair(vars) and setIdleComplete.weakFair(vars)) implies
      always(
        st.phase.in(Set("probed", "set_idle_inflight")) implies
          eventually(st.phase == "ready" or st.phase == "disconnected")
      )

  temporal propOutCompletes =
    outComplete.weakFair(vars) implies
      always(
        (st.phase == "ready" and st.outUrb == "in_flight") implies
          eventually(st.outUrb != "in_flight")
      )

  temporal propInReportProgress =
    inComplete.weakFair(vars) implies
      (always(
        (st.inGen1 == "pending") implies
          eventually(st.inGen1.in(Set("ok", "err", "disconnected")))
      ) and always(
        (st.inGen2 == "pending") implies
          eventually(st.inGen2.in(Set("ok", "err", "disconnected")))
      ))

  temporal propDisconnectReclaims =
    disconnect.weakFair(vars) implies
      always(
        st.ds4Alloc implies eventually(st.phase == "disconnected" and not(st.ds4Alloc))
      )
}

module vsf_usbh_ds4 {
  import vsf_usbh_ds4_core(MODE = "contract").*
}

module vsf_usbh_ds4_mut_unknown_report_id {
  import vsf_usbh_ds4_core(MODE = "accept_unknown_id").*
}

module vsf_usbh_ds4_mut_resubmit_on_cancel {
  import vsf_usbh_ds4_core(MODE = "resubmit_on_cancel").*
}

module vsf_usbh_ds4_mut_out_fail_deadlock {
  import vsf_usbh_ds4_core(MODE = "out_fail_deadlock").*
}

module vsf_usbh_ds4_mut_concurrent_out_race {
  import vsf_usbh_ds4_core(MODE = "concurrent_out_race").*
}

module vsf_usbh_ds4_mut_unpaired_on_free {
  import vsf_usbh_ds4_core(MODE = "unpaired_on_free").*
}

module vsf_usbh_ds4_mut_set_idle_crit_leak {
  import vsf_usbh_ds4_core(MODE = "set_idle_crit_leak").*
}

module vsf_usbh_ds4_mut_probe_null_deref {
  import vsf_usbh_ds4_core(MODE = "probe_null_deref").*
}

module vsf_usbh_ds4_mut_gyro_neg_lshift {
  import vsf_usbh_ds4_core(MODE = "gyro_neg_lshift").*
}

module vsf_usbh_ds4_mut_stuck_second_poll {
  import vsf_usbh_ds4_core(MODE = "stuck_second_poll").*
}

module vsf_usbh_ds4_mut_gyro_axis_swap {
  import vsf_usbh_ds4_core(MODE = "gyro_axis_swap").*
}

module vsf_usbh_ds4_mut_gyro_scale_wrong {
  import vsf_usbh_ds4_core(MODE = "gyro_scale_wrong").*
}
