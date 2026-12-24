// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_base", "main": "vsf_usbh", "expect": "pass", "invariants": ["invLifecycle"], "temporal": "propEverySubmissionTerminates", "source": "test/spec/quint/README.md §USB 主机检查"}, {"id": "vsf_usbh_no_disconnect_gate", "main": "vsf_usbh_no_disconnect_gate", "expect": "violation", "invariants": ["invNoResubmitAfterClose"], "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_free_early", "main": "vsf_usbh_free_early", "expect": "violation", "invariants": ["invNoAccessAfterRelease"], "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_double_terminal", "main": "vsf_usbh_double_terminal", "expect": "violation", "invariants": ["invTerminalOwnership"], "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_completion_handled", "main": "vsf_usbh", "expect": "pass", "invariants": ["invLifecycle"], "temporal": "propEveryCompletionHandled", "source": "test/spec/quint/README.md §USB 主机检查"}, {"id": "vsf_usbh_drop_queued_notify", "main": "vsf_usbh_drop_queued_notify", "expect": "violation", "invariants": ["invNotificationAccounting"], "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_drop_queued_notify_liveness", "main": "vsf_usbh_drop_queued_notify", "expect": "violation", "invariants": ["invTerminalOwnership"], "temporal": "propEveryCompletionHandled", "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_duplicate_callback", "main": "vsf_usbh_duplicate_callback", "expect": "violation", "invariants": ["invDeliveryAtMostOnce"], "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_wrong_callback_gen", "main": "vsf_usbh_wrong_callback_gen", "expect": "violation", "invariants": ["invDeliveryGeneration"], "source": "test/spec/quint/README.md §USB 反例"}, {"id": "vsf_usbh_post_msg_fail_witness", "main": "vsf_usbh", "expect": "violation", "invariants": ["invNoPostMsgFailedWitness"], "source": "VSF spec vsf_usbh"}, {"id": "vsf_usbh_post_msg_fail_silent", "main": "vsf_usbh_post_msg_fail_silent", "expect": "violation", "invariants": ["invNotificationAccounting"], "source": "VSF spec vsf_usbh"}, {"id": "vsf_usbh_post_msg_fail_silent_liveness", "main": "vsf_usbh_post_msg_fail_silent", "expect": "violation", "invariants": ["invTerminalOwnership"], "temporal": "propEveryCompletionHandled", "source": "VSF spec vsf_usbh"}]}
module vsf_usbh_core {
  const MODE: str

  pure val IDS = 1.to(3)
  pure val initialTerminals = IDS.mapBy(_ => 0)
  pure val initialResults = IDS.mapBy(_ => "none")
  pure val initialRevoked = IDS.mapBy(_ => false)

  type Host = {
    direct: bool,
    irq: str,
    eda: str,
    unplugQueued: bool,
    closing: bool,
    cancel: bool,
    released: bool,
    submitted: int,
    inFlight: bool,
    notifyQueued: bool,
    completionOk: bool,
    terminals: int -> int,
    completedResult: int -> str,
    notifyGen: int,
    notifyResult: str,
    queuedGen: int,
    queuedResult: str,
    callbackGen: int,
    callbackResult: str,
    callbackPath: str,
    deliveries: int -> int,
    deliveredResult: int -> str,
    deliveryPath: int -> str,
    revoked: int -> bool,
    postFailed: int -> bool,
    submitRejected: bool,
    resubmitAfterClose: bool,
    accessedAfterRelease: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
  }

  var host: Host
  val vars = host

  action init = {
    nondet direct = oneOf(Bool)
    host' = {
      direct: direct,
      irq: "idle",
      eda: "idle",
      unplugQueued: false,
      closing: false,
      cancel: false,
      released: false,
      submitted: 0,
      inFlight: false,
      notifyQueued: false,
      completionOk: false,
      terminals: initialTerminals,
      completedResult: initialResults,
      notifyGen: 0,
      notifyResult: "none",
      queuedGen: 0,
      queuedResult: "none",
      callbackGen: 0,
      callbackResult: "none",
      callbackPath: "none",
      deliveries: initialTerminals,
      deliveredResult: initialResults,
      deliveryPath: initialResults,
      revoked: initialRevoked,
      postFailed: initialRevoked,
      submitRejected: false,
      resubmitAfterClose: false,
      accessedAfterRelease: false,
      negRejectSeen: false,
      negDomainOk: true,
    }
  }

  pure def submitAllowed(s: Host): bool =
    not(s.inFlight) and s.submitted < IDS.size() and not(s.released)
      and (not(s.closing) or (MODE == "no_disconnect_gate" and not(s.cancel)))

  pure def issue(s: Host): Host = {
    ...s,
    submitted: s.submitted + 1,
    inFlight: true,
    resubmitAfterClose: s.resubmitAfterClose or (s.closing and s.submitted > 0),
  }

  action initialSubmit = all {
    host.irq == "idle" and host.eda == "idle" and host.submitted == 0 and not(host.closing),
    nondet ok = oneOf(Bool)
    host' = (if (ok) issue({ ...host, eda: "submit_return" })
      else { ...host, submitRejected: true }),
  }

  action returnFromSubmit = all {
    host.irq == "idle" and host.eda == "submit_return",
    host' = { ...host, eda: "idle" },
  }

  pure def terminal(s: Host): Host =
    { ...s, inFlight: false, terminals: s.terminals.set(s.submitted, s.terminals.get(s.submitted) + 1),
      accessedAfterRelease: s.accessedAfterRelease or s.released }

  action completeTransfer(fromIrq: bool): bool = all {
    host.irq == "idle" and host.inFlight and not(host.cancel),
    fromIrq or host.eda == "submit_return",
    nondet ok = oneOf(Bool)
    val res = if (ok) "ok" else "err"
    val completed = {
      ...terminal(host),
      completionOk: ok,
      completedResult: host.completedResult.set(host.submitted, res),
      notifyGen: host.submitted,
      notifyResult: res,
    }
    host' = (if (fromIrq) { ...completed, irq: "notify" } else { ...completed, eda: "notify" }),
  }

  action dispatch(fromIrq: bool): bool = all {
    if (fromIrq) host.irq == "notify" else (host.irq == "idle" and host.eda == "notify"),
    if (host.direct) {
      host' = {
        ...host,
        irq: if (fromIrq) "callback" else "idle",
        eda: if (fromIrq) host.eda else "callback",
        notifyGen: 0,
        notifyResult: "none",
        callbackGen: host.notifyGen,
        callbackResult: host.notifyResult,
        callbackPath: if (fromIrq) "direct" else "inline",
        accessedAfterRelease: host.accessedAfterRelease or host.released,
      }
    } else {
      nondet postOk = oneOf(Bool)
      val enqueue = postOk and MODE != "drop_queued_notify"
      val recordPostFail = not(postOk) and MODE != "post_msg_fail_silent" and MODE != "drop_queued_notify"
      host' = {
        ...host,
        irq: "idle",
        eda: if (fromIrq) host.eda else "idle",
        notifyGen: 0,
        notifyResult: "none",
        notifyQueued: host.notifyQueued or enqueue,
        queuedGen: if (enqueue) host.notifyGen else host.queuedGen,
        queuedResult: if (enqueue) host.notifyResult else host.queuedResult,
        postFailed: if (recordPostFail) host.postFailed.set(host.notifyGen, true) else host.postFailed,
        accessedAfterRelease: host.accessedAfterRelease or host.released,
      }
    },
  }

  action startQueuedCallback = all {
    host.irq == "idle" and host.eda == "idle" and host.notifyQueued and not(host.closing),
    val keepQueued = MODE == "duplicate_callback"
    host' = {
      ...host,
      eda: "callback",
      notifyQueued: keepQueued,
      queuedGen: if (keepQueued) host.queuedGen else 0,
      queuedResult: if (keepQueued) host.queuedResult else "none",
      callbackGen: host.queuedGen,
      callbackResult: host.queuedResult,
      callbackPath: "queued",
      accessedAfterRelease: host.accessedAfterRelease or host.released,
    },
  }

  action finishCallback(fromIrq: bool): bool = all {
    if (fromIrq) host.irq == "callback" else (host.irq == "idle" and host.eda == "callback"),
    nondet retry = oneOf(Bool)
    val targetGen =
      if (MODE == "wrong_callback_gen") (if (host.callbackGen == 1) 2 else host.callbackGen - 1)
      else host.callbackGen
    val returned = {
      ...host,
      irq: "idle",
      eda: if (fromIrq) host.eda else "idle",
      callbackGen: 0,
      callbackResult: "none",
      callbackPath: "none",
      deliveries: host.deliveries.set(targetGen, host.deliveries.get(targetGen) + 1),
      deliveredResult: host.deliveredResult.set(targetGen, host.callbackResult),
      deliveryPath: host.deliveryPath.set(targetGen, host.callbackPath),
      accessedAfterRelease: host.accessedAfterRelease or host.released,
    }
    host' = (if (retry and submitAllowed(host)) issue(returned) else returned),
  }

  action unplugIrq = all {
    host.irq == "idle" and not(host.unplugQueued) and not(host.closing),
    host' = { ...host, unplugQueued: true },
  }

  action beginDisconnect = all {
    host.irq == "idle" and host.eda == "idle" and host.unplugQueued and not(host.closing),
    host' = { ...host, closing: true, eda: "cancel_request" },
  }

  action requestCancel = all {
    host.irq == "idle" and host.eda == "cancel_request",
    host' = { ...host, cancel: true, eda: "reap",
      released: MODE == "free_early",
      terminals: if (MODE == "double_terminal" and host.submitted > 0 and not(host.inFlight))
        host.terminals.set(host.submitted, host.terminals.get(host.submitted) + 1)
        else host.terminals },
  }

  action retireCanceled = all {
    host.irq == "idle" and host.cancel and host.inFlight,
    host' = {
      ...terminal(host),
      completedResult: host.completedResult.set(host.submitted, "canceled"),
      revoked: host.revoked.set(host.submitted, true),
    },
  }

  action release = all {
    host.irq == "idle" and host.eda == "reap" and not(host.inFlight),
    host' = {
      ...host,
      released: true,
      notifyQueued: false,
      queuedGen: 0,
      queuedResult: "none",
      revoked: if (host.notifyQueued) host.revoked.set(host.queuedGen, true) else host.revoked,
      eda: "closed",
    },
  }

  action negSubmitDisconnectedOrInvalidDev: bool = all {
    host.closing or host.released or host.cancel,
    host' = { ...host,
      negRejectSeen: true,
      negDomainOk: host.negDomainOk and (host.closing or host.released or host.cancel),
    },
  }

  action negSubmitInvalidDevOrZeroMps: bool = {
    nondet badCase = oneOf(Set("invalid_dev", "zero_mps"))
    val rejected = badCase == "invalid_dev" or badCase == "zero_mps"
    all {
      rejected,
      host' = { ...host,
        negRejectSeen: true,
        negDomainOk: host.negDomainOk and rejected,
      },
    }
  }

  action step = any {
    initialSubmit,
    returnFromSubmit,
    completeTransfer(true),
    completeTransfer(false),
    dispatch(true),
    dispatch(false),
    startQueuedCallback,
    finishCallback(true),
    finishCallback(false),
    unplugIrq,
    beginDisconnect,
    requestCancel,
    retireCanceled,
    release,
    negSubmitDisconnectedOrInvalidDev,
    negSubmitInvalidDevOrZeroMps,
  }

  pure def isPendingNotify(s: Host, g: int): bool =
    (s.irq == "notify" or s.eda == "notify") and s.notifyGen == g

  pure def isQueuedNotify(s: Host, g: int): bool =
    s.notifyQueued and s.queuedGen == g

  pure def isInCallback(s: Host, g: int): bool =
    (s.irq == "callback" or s.eda == "callback") and s.callbackGen == g

  pure def isLiveCompleted(res: str): bool =
    res == "ok" or res == "err"

  val invNoResubmitAfterClose = not(host.resubmitAfterClose)
  val invNoAccessAfterRelease = not(host.accessedAfterRelease)

  val invTerminalOwnership = all {
    host.submitted >= 0 and host.submitted <= IDS.size(),
    IDS.forall(g =>
      host.terminals.get(g) == (if (g > host.submitted or (g == host.submitted and host.inFlight)) 0 else 1)
    ),
    host.eda == "closed" implies (host.released and not(host.inFlight) and not(host.notifyQueued)),
  }

  val invDeliveryAtMostOnce = IDS.forall(g =>
    host.deliveries.get(g) <= 1
      and not(host.deliveries.get(g) > 0 and host.revoked.get(g))
      and not(host.deliveries.get(g) > 0 and host.postFailed.get(g))
      and not(host.revoked.get(g) and host.postFailed.get(g))
  )

  val invDeliveryGeneration = all {
    (host.irq == "notify" or host.eda == "notify") implies (
      host.notifyGen == host.submitted and host.notifyGen > 0
        and isLiveCompleted(host.completedResult.get(host.notifyGen))
        and host.notifyResult == host.completedResult.get(host.notifyGen)
    ),
    host.notifyQueued implies (
      host.queuedGen == host.submitted and host.queuedGen > 0
        and not(host.direct)
        and isLiveCompleted(host.completedResult.get(host.queuedGen))
        and host.queuedResult == host.completedResult.get(host.queuedGen)
    ),
    (host.irq == "callback" or host.eda == "callback") implies (
      host.callbackGen == host.submitted and host.callbackGen > 0
        and isLiveCompleted(host.completedResult.get(host.callbackGen))
        and host.callbackResult == host.completedResult.get(host.callbackGen)
        and (host.callbackPath == "direct" or host.callbackPath == "inline" or host.callbackPath == "queued")
        and ((host.callbackPath == "queued") == not(host.direct))
    ),
    IDS.forall(g => all {
      (g > host.submitted or (g == host.submitted and host.inFlight)) implies (
        host.completedResult.get(g) == "none"
          and host.deliveries.get(g) == 0
          and host.deliveredResult.get(g) == "none"
          and host.deliveryPath.get(g) == "none"
          and not(host.revoked.get(g))
          and not(host.postFailed.get(g))
      ),
      (host.deliveries.get(g) > 0) implies (
        isLiveCompleted(host.completedResult.get(g))
          and host.deliveredResult.get(g) == host.completedResult.get(g)
          and (host.deliveryPath.get(g) == "direct" or host.deliveryPath.get(g) == "inline" or host.deliveryPath.get(g) == "queued")
          and ((host.deliveryPath.get(g) == "queued") == not(host.direct))
      ),
      (host.deliveries.get(g) == 0) implies (
        host.deliveredResult.get(g) == "none" and host.deliveryPath.get(g) == "none"
      ),
    }),
  }

  val invNotificationAccounting = all {
    IDS.forall(g => all {
      isLiveCompleted(host.completedResult.get(g)) implies (
        isPendingNotify(host, g)
          or isQueuedNotify(host, g)
          or isInCallback(host, g)
          or host.deliveries.get(g) == 1
          or host.revoked.get(g)
          or host.postFailed.get(g)
      ),
      (host.completedResult.get(g) == "canceled") implies (
        host.revoked.get(g)
          and not(host.postFailed.get(g))
          and host.deliveries.get(g) == 0
          and not(isPendingNotify(host, g))
          and not(isQueuedNotify(host, g))
          and not(isInCallback(host, g))
      ),
      host.revoked.get(g) implies host.closing,
      host.postFailed.get(g) implies (
        not(host.direct)
          and isLiveCompleted(host.completedResult.get(g))
          and not(isPendingNotify(host, g))
          and not(isQueuedNotify(host, g))
          and not(isInCallback(host, g))
      ),
      not(isQueuedNotify(host, g) and isInCallback(host, g)),
    }),
    host.eda == "closed" implies IDS.forall(g =>
      (g <= host.submitted) implies (host.deliveries.get(g) == 1 or host.revoked.get(g) or host.postFailed.get(g))
    ),
  }

  invariant invLifecycle = all {
    invNoResubmitAfterClose,
    invNoAccessAfterRelease,
    invTerminalOwnership,
    invDeliveryAtMostOnce,
    invDeliveryGeneration,
    invNotificationAccounting,
    host.negDomainOk,
  }

  val witnessDirect = host.irq == "callback"
  val witnessQueued = not(host.direct) and host.eda == "callback"
  val witnessInline = host.direct and host.eda == "callback"
  val witnessResubmit = host.submitted == 2 and host.inFlight
  val witnessReject = host.submitRejected and host.submitted == 0
  val witnessErrorCompletion = host.irq == "notify" and not(host.completionOk)
  val witnessCancel = host.closing and host.cancel and host.inFlight
  val witnessRelease = host.eda == "closed" and host.submitted > 0
  val witnessDeliveredDirect = host.deliveries.get(1) == 1 and host.deliveryPath.get(1) == "direct"
  val witnessDeliveredInline = host.deliveries.get(1) == 1 and host.deliveryPath.get(1) == "inline"
  val witnessDeliveredQueued = host.deliveries.get(1) == 1 and host.deliveryPath.get(1) == "queued"
  val witnessRevokedQueued = host.eda == "closed" and isLiveCompleted(host.completedResult.get(1)) and host.revoked.get(1)
  val witnessPostMsgFailed = IDS.exists(g => host.postFailed.get(g))
  val invNoPostMsgFailedWitness = not(witnessPostMsgFailed)

  temporal propEverySubmissionTerminates =
    (completeTransfer(true).weakFair(vars) and retireCanceled.weakFair(vars)) implies
      always(IDS.forall(g => (g <= host.submitted) implies eventually(host.terminals.get(g) == 1)))

  temporal propEveryCompletionHandled =
    (completeTransfer(true).weakFair(vars)
      and returnFromSubmit.weakFair(vars)
      and dispatch(true).weakFair(vars)
      and dispatch(false).weakFair(vars)
      and startQueuedCallback.weakFair(vars)
      and finishCallback(true).weakFair(vars)
      and finishCallback(false).weakFair(vars)
      and requestCancel.weakFair(vars)
      and retireCanceled.weakFair(vars)
      and release.weakFair(vars)) implies
      always(IDS.forall(g =>
        (g <= host.submitted) implies
          eventually(
            (host.deliveries.get(g) == 1 and host.deliveredResult.get(g) == host.completedResult.get(g))
              or host.revoked.get(g)
              or host.postFailed.get(g)
          )
      ))
}

module vsf_usbh {
  import vsf_usbh_core(MODE = "contract").*
}

module vsf_usbh_no_disconnect_gate {
  import vsf_usbh_core(MODE = "no_disconnect_gate").*
}

module vsf_usbh_free_early {
  import vsf_usbh_core(MODE = "free_early").*
}

module vsf_usbh_double_terminal {
  import vsf_usbh_core(MODE = "double_terminal").*
}

module vsf_usbh_drop_queued_notify {
  import vsf_usbh_core(MODE = "drop_queued_notify").*
}

module vsf_usbh_duplicate_callback {
  import vsf_usbh_core(MODE = "duplicate_callback").*
}

module vsf_usbh_wrong_callback_gen {
  import vsf_usbh_core(MODE = "wrong_callback_gen").*
}

module vsf_usbh_post_msg_fail_silent {
  import vsf_usbh_core(MODE = "post_msg_fail_silent").*
}
