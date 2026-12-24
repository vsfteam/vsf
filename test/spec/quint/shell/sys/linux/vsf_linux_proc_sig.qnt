// @quint-json {"repo": "vsf", "suite": "shell", "skip": ["vsf_linux_proc_sig_mut_fd_leak_on_exit", "vsf_linux_proc_sig_mut_stale_trigger_node", "vsf_linux_proc_sig_mut_dwork_stale_tick"], "entries": [{"id": "vsf_linux_proc_sig_safety", "main": "vsf_linux_proc_sig", "expect": "pass", "invariants": ["invSafety"], "source": "vsf_linux_proc_sig", "smoke": true}, {"id": "vsf_linux_proc_sig_mut_self_ppid", "main": "vsf_linux_proc_sig_mut_self_ppid", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_proc_sig", "smoke": true}, {"id": "vsf_linux_proc_sig_mut_wnohang_blocks", "main": "vsf_linux_proc_sig_mut_wnohang_blocks", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_proc_sig", "smoke": true}, {"id": "vsf_linux_proc_sig_mut_unblock_no_deliver", "main": "vsf_linux_proc_sig_mut_unblock_no_deliver", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_proc_sig", "smoke": true}, {"id": "vsf_linux_proc_sig_mut_mod_dwork_lock_leak", "main": "vsf_linux_proc_sig_mut_mod_dwork_lock_leak", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_proc_sig", "smoke": true}]}
module vsf_linux_proc_sig_core {
  const MODE: str

  pure val SIG_USR1: int = 1
  pure val SIG_INT: int = 2
  pure val ALL_SIGS: Set[int] = Set(SIG_USR1, SIG_INT)
  pure val ALL_WORKS: Set[int] = Set(0, 1)

  pure val WAIT_OK_PID: int = 2
  pure val WAIT_WNOHANG_BUSY: int = 0
  pure val WAIT_ERR: int = -1

  var subsys: str
  var procState: str
  var procInList: bool
  var procInChildList: bool
  var procPpid: int
  var procExitCode: int
  var thrState: str
  var parentWaitState: str
  var lastWaitRet: int
  var expectedWaitRet: int

  var sigMask: Set[int]
  var sigPending: Set[int]
  var sigIntHandler: str
  var lastDeliveredSig: int
  var triggerArmed: bool
  var triggerInList: bool
  var triggerEarlyWake: bool

  var fdCount: int
  var fdPrivRef: int

  var dworkQueued: Set[int]
  var dworkOrderOk: bool
  var irqLockDepth: int
  var negRejectSeen: bool
  var negDomainOk: bool

  action init = {
    nondet s = oneOf(Set("PROC_WAIT_FD", "SIG_TRIG", "WORKQUEUE"))
    all {
      subsys' = s,
      procState' = if (s == "SIG_TRIG") "RUNNING" else "NONE",
      procInList' = (s == "SIG_TRIG"),
      procInChildList' = (s == "SIG_TRIG"),
      procPpid' = if (s == "SIG_TRIG") 1 else 0,
      procExitCode' = 0,
      thrState' = "NONE",
      parentWaitState' = "IDLE",
      lastWaitRet' = 0,
      expectedWaitRet' = 0,
      sigMask' = Set(),
      sigPending' = Set(),
      sigIntHandler' = "DFL",
      lastDeliveredSig' = 0,
      triggerArmed' = false,
      triggerInList' = false,
      triggerEarlyWake' = false,
      fdCount' = 0,
      fdPrivRef' = 0,
      dworkQueued' = Set(),
      dworkOrderOk' = true,
      irqLockDepth' = 0,
      negRejectSeen' = false,
      negDomainOk' = true,
    }
  }

  action actCreateProcess = all {
    subsys == "PROC_WAIT_FD",
    procState == "NONE",
    parentWaitState == "IDLE",
    subsys' = subsys,
    procState' = "CREATED",
    procInList' = true,
    procInChildList' = true,
    procPpid' = if (MODE == "mut_self_ppid") 2 else 1,
    procExitCode' = 0,
    thrState' = "NONE",
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = Set(),
    sigPending' = Set(),
    sigIntHandler' = "DFL",
    lastDeliveredSig' = 0,
    triggerArmed' = false,
    triggerInList' = false,
    triggerEarlyWake' = false,
    fdCount' = 0,
    fdPrivRef' = 0,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actStartProcess = all {
    subsys == "PROC_WAIT_FD",
    procState == "CREATED",
    subsys' = subsys,
    procState' = "RUNNING",
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actCreateThread = all {
    subsys == "PROC_WAIT_FD",
    procState == "RUNNING",
    thrState == "NONE",
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = "RUNNING",
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actDetachThread = all {
    subsys == "PROC_WAIT_FD",
    thrState == "RUNNING",
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = "DETACHED",
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actThreadExit = all {
    subsys == "PROC_WAIT_FD",
    thrState == "RUNNING" or thrState == "DETACHED",
    val nextThr = if (thrState == "DETACHED") "NONE" else "EXITED"
    all {
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = nextThr,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actJoinThread = all {
    subsys == "PROC_WAIT_FD",
    thrState == "EXITED",
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = "NONE",
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actFdOpen = all {
    subsys == "PROC_WAIT_FD",
    procState == "RUNNING" or procState == "DAEMON",
    fdCount < 2,
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount + 1,
    fdPrivRef' = fdPrivRef + 1,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actFdClose = all {
    subsys == "PROC_WAIT_FD",
    procState == "RUNNING" or procState == "DAEMON",
    fdCount > 0,
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount - 1,
    fdPrivRef' = fdPrivRef - 1,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actSigAction = all {
    subsys == "SIG_TRIG",
    procState == "RUNNING",
    nondet h = oneOf(Set("DFL", "IGN", "CATCH"))
    all {
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = h,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSigBlock = all {
    subsys == "SIG_TRIG",
    procState == "RUNNING",
    nondet s = oneOf(ALL_SIGS)
    all {
      not(s.in(sigMask)),
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask.union(Set(s)),
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSigUnblock = all {
    subsys == "SIG_TRIG",
    procState == "RUNNING",
    nondet s = oneOf(ALL_SIGS)
    val nextMask = sigMask.exclude(Set(s))
    val wasPending = s.in(sigPending)
    val deliverNow = wasPending and MODE != "mut_unblock_no_deliver"
    val nextPending = if (deliverNow) sigPending.exclude(Set(s)) else sigPending
    val killByDfl = deliverNow and s == SIG_INT and sigIntHandler == "DFL"
    all {
      s.in(sigMask),
      subsys' = subsys,
      procState' = if (killByDfl) "ZOMBIE" else procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = if (killByDfl) (128 + SIG_INT) else procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = nextMask,
      sigPending' = if (killByDfl) Set() else nextPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = if (deliverNow) s else lastDeliveredSig,
      triggerArmed' = if (deliverNow) false else triggerArmed,
      triggerInList' = if (deliverNow) false else triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = if (killByDfl) 0 else fdCount,
      fdPrivRef' = if (killByDfl) 0 else fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actKill = all {
    subsys == "SIG_TRIG",
    procState == "RUNNING",
    nondet s = oneOf(ALL_SIGS)
    val masked = s.in(sigMask)
    val killByDfl = not(masked) and s == SIG_INT and sigIntHandler == "DFL"
    all {
      subsys' = subsys,
      procState' = if (killByDfl) "ZOMBIE" else procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = if (killByDfl) (128 + SIG_INT) else procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = if (masked) sigPending.union(Set(s)) else if (killByDfl) Set() else sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = if (masked) lastDeliveredSig else s,
      triggerArmed' = if (masked) triggerArmed else false,
      triggerInList' = if (masked) triggerInList else false,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = if (killByDfl) 0 else fdCount,
      fdPrivRef' = if (killByDfl) 0 else fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actTriggerEarlySignal = all {
    subsys == "SIG_TRIG",
    procState == "RUNNING",
    not(triggerArmed),
    not(triggerEarlyWake),
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = false,
    triggerInList' = false,
    triggerEarlyWake' = true,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actTriggerPend = all {
    subsys == "SIG_TRIG",
    procState == "RUNNING",
    not(triggerArmed),
    val immediate = triggerEarlyWake
    all {
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = not(immediate),
      triggerInList' = if (immediate) (MODE == "mut_stale_trigger_node") else true,
      triggerEarlyWake' = false,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actTriggerWake = all {
    subsys == "SIG_TRIG",
    triggerArmed,
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = false,
    triggerInList' = false,
    triggerEarlyWake' = false,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actDaemonize = all {
    subsys == "PROC_WAIT_FD",
    procState == "RUNNING",
    subsys' = subsys,
    procState' = "DAEMON",
    procInList' = procInList,
    procInChildList' = false,
    procPpid' = 0,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = if (parentWaitState != "IDLE") "IDLE" else parentWaitState,
    lastWaitRet' = if (parentWaitState != "IDLE") WAIT_OK_PID else lastWaitRet,
    expectedWaitRet' = if (parentWaitState != "IDLE") WAIT_OK_PID else expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = false,
    triggerInList' = false,
    triggerEarlyWake' = false,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actExitProcess = all {
    procState == "RUNNING" or procState == "DAEMON",
    thrState == "NONE",
    not(triggerArmed),
    val isDaemon = procState == "DAEMON"
    val nextFdCount = if (MODE == "mut_fd_leak_on_exit") fdCount else 0
    val nextFdRef = if (MODE == "mut_fd_leak_on_exit") fdPrivRef else 0
    all {
      subsys' = subsys,
      procState' = if (isDaemon) "NONE" else "ZOMBIE",
      procInList' = not(isDaemon),
      procInChildList' = procInChildList,
      procPpid' = if (isDaemon) 0 else procPpid,
      procExitCode' = 42,
      thrState' = "NONE",
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = Set(),
      sigPending' = Set(),
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = false,
      triggerInList' = false,
      triggerEarlyWake' = false,
      fdCount' = nextFdCount,
      fdPrivRef' = nextFdRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actWaitpidWnohang = all {
    subsys == "PROC_WAIT_FD",
    parentWaitState == "IDLE",
    procState == "RUNNING" or procState == "ZOMBIE",
    procInChildList,
    val isZombie = procState == "ZOMBIE"
    val bugBlock = (not(isZombie) and MODE == "mut_wnohang_blocks")
    all {
      subsys' = subsys,
      procState' = if (isZombie) "NONE" else procState,
      procInList' = if (isZombie) false else procInList,
      procInChildList' = if (isZombie) false else procInChildList,
      procPpid' = if (isZombie) 0 else procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = if (bugBlock) "WAIT_ANY" else "IDLE",
      lastWaitRet' = if (isZombie) WAIT_OK_PID else if (bugBlock) WAIT_ERR else WAIT_WNOHANG_BUSY,
      expectedWaitRet' = if (isZombie) WAIT_OK_PID else WAIT_WNOHANG_BUSY,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actWaitpidBlocking = all {
    parentWaitState == "IDLE",
    procState == "RUNNING" or procState == "ZOMBIE",
    procInChildList,
    val isZombie = procState == "ZOMBIE"
    all {
      subsys' = subsys,
      procState' = if (isZombie) "NONE" else procState,
      procInList' = if (isZombie) false else procInList,
      procInChildList' = if (isZombie) false else procInChildList,
      procPpid' = if (isZombie) 0 else procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = if (isZombie) "IDLE" else "WAIT_PID",
      lastWaitRet' = if (isZombie) WAIT_OK_PID else lastWaitRet,
      expectedWaitRet' = if (isZombie) WAIT_OK_PID else expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actParentReapWoken = all {
    parentWaitState != "IDLE",
    procState == "ZOMBIE",
    subsys' = subsys,
    procState' = "NONE",
    procInList' = false,
    procInChildList' = false,
    procPpid' = 0,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = "IDLE",
    lastWaitRet' = WAIT_OK_PID,
    expectedWaitRet' = WAIT_OK_PID,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actQueueDelayedWork = all {
    subsys == "WORKQUEUE",
    nondet w = oneOf(ALL_WORKS)
    nondet delay = oneOf(Set(1, 2))
    val staleBug = (MODE == "mut_dwork_stale_tick" and dworkQueued != Set() and delay == 2)
    all {
      not(w.in(dworkQueued)),
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued.union(Set(w)),
      dworkOrderOk' = (dworkOrderOk and not(staleBug)),
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actModDelayedWork = all {
    subsys == "WORKQUEUE",
    nondet w = oneOf(ALL_WORKS)
    val wasQueued = w.in(dworkQueued)
    val lockLeak = (not(wasQueued) and MODE == "mut_mod_dwork_lock_leak")
    all {
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued.union(Set(w)),
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = if (lockLeak) irqLockDepth + 1 else irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actRunDelayedWork = all {
    subsys == "WORKQUEUE",
    nondet w = oneOf(ALL_WORKS)
    all {
      w.in(dworkQueued),
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued.exclude(Set(w)),
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actStutterDrained = all {
    procState == "NONE",
    thrState == "NONE",
    parentWaitState == "IDLE",
    dworkQueued == Set(),
    subsys' = subsys,
    procState' = procState,
    procInList' = procInList,
    procInChildList' = procInChildList,
    procPpid' = procPpid,
    procExitCode' = procExitCode,
    thrState' = thrState,
    parentWaitState' = parentWaitState,
    lastWaitRet' = lastWaitRet,
    expectedWaitRet' = expectedWaitRet,
    sigMask' = sigMask,
    sigPending' = sigPending,
    sigIntHandler' = sigIntHandler,
    lastDeliveredSig' = lastDeliveredSig,
    triggerArmed' = triggerArmed,
    triggerInList' = triggerInList,
    triggerEarlyWake' = triggerEarlyWake,
    fdCount' = fdCount,
    fdPrivRef' = fdPrivRef,
    dworkQueued' = dworkQueued,
    dworkOrderOk' = dworkOrderOk,
    irqLockDepth' = irqLockDepth,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action negInvalidSigNum = {
    nondet badSig = oneOf(Set(-1, 0, 99))
    val invalid = not(ALL_SIGS.contains(badSig))
    all {
      invalid,
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and invalid),
    }
  }

  action negKillInvalidPid = {
    nondet pid = oneOf(Set(-1, 0, 99))
    val badPid = (pid <= 0) or (procState == "NONE")
    all {
      badPid,
      subsys' = subsys,
      procState' = procState,
      procInList' = procInList,
      procInChildList' = procInChildList,
      procPpid' = procPpid,
      procExitCode' = procExitCode,
      thrState' = thrState,
      parentWaitState' = parentWaitState,
      lastWaitRet' = lastWaitRet,
      expectedWaitRet' = expectedWaitRet,
      sigMask' = sigMask,
      sigPending' = sigPending,
      sigIntHandler' = sigIntHandler,
      lastDeliveredSig' = lastDeliveredSig,
      triggerArmed' = triggerArmed,
      triggerInList' = triggerInList,
      triggerEarlyWake' = triggerEarlyWake,
      fdCount' = fdCount,
      fdPrivRef' = fdPrivRef,
      dworkQueued' = dworkQueued,
      dworkOrderOk' = dworkOrderOk,
      irqLockDepth' = irqLockDepth,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and badPid),
    }
  }

  action step = any {
    actCreateProcess,
    actStartProcess,
    actCreateThread,
    actDetachThread,
    actThreadExit,
    actJoinThread,
    actFdOpen,
    actFdClose,
    actSigAction,
    actSigBlock,
    actSigUnblock,
    actKill,
    actTriggerEarlySignal,
    actTriggerPend,
    actTriggerWake,
    actDaemonize,
    actExitProcess,
    actWaitpidWnohang,
    actWaitpidBlocking,
    actParentReapWoken,
    actQueueDelayedWork,
    actModDelayedWork,
    actRunDelayedWork,
    negInvalidSigNum,
    negKillInvalidPid,
  }

  action stepDrain = any {
    actStartProcess,
    actThreadExit,
    actJoinThread,
    actTriggerWake,
    actExitProcess,
    actParentReapWoken,
    actWaitpidBlocking,
    actRunDelayedWork,
    actStutterDrained,
  }

  val invPpidValid =
    (procState != "NONE" and procInChildList) implies procPpid == 1

  val invListConsistency = all {
    procState == "NONE" implies (not(procInList) and not(procInChildList)),
    procState == "DAEMON" implies (procInList and not(procInChildList)),
    (procState == "CREATED" or procState == "RUNNING" or procState == "ZOMBIE") implies procInList,
  }

  val invFdCleanupOnExit =
    (procState == "ZOMBIE" or procState == "NONE") implies (fdCount == 0 and fdPrivRef == 0)

  val invTriggerListClean =
    not(triggerArmed) implies not(triggerInList)

  val invWaitRetMatch =
    lastWaitRet == expectedWaitRet

  val invNoUnmaskedPending =
    procState == "RUNNING" implies sigPending.exclude(sigMask) == Set()

  val invWorkqueueSafety =
    dworkOrderOk and irqLockDepth == 0

  val invSafety = all {
    invPpidValid,
    invListConsistency,
    invFdCleanupOnExit,
    invTriggerListClean,
    invWaitRetMatch,
    invNoUnmaskedPending,
    invWorkqueueSafety,
    negDomainOk,
  }

  val vars = (
    subsys, procState, procInList, procInChildList, procPpid, procExitCode,
    thrState, parentWaitState, lastWaitRet, expectedWaitRet,
    sigMask, sigPending, sigIntHandler, lastDeliveredSig,
    triggerArmed, triggerInList, triggerEarlyWake,
    fdCount, fdPrivRef, dworkQueued, dworkOrderOk, irqLockDepth,
    negRejectSeen, negDomainOk
  )

  temporal propDrain =
    stepDrain.weakFair(vars) implies eventually(
      procState == "NONE" and thrState == "NONE" and parentWaitState == "IDLE"
        and dworkQueued == Set() and fdCount == 0
    )

  val noWitnessZombie = not(procState == "ZOMBIE")
  val noWitnessDaemon = not(procState == "DAEMON")
  val noWitnessSigPending = not(sigPending != Set())
  val noWitnessEarlyTrigger = not(triggerEarlyWake)
}

module vsf_linux_proc_sig {
  import vsf_linux_proc_sig_core(MODE = "clean").*
}

module vsf_linux_proc_sig_mut_self_ppid {
  import vsf_linux_proc_sig_core(MODE = "mut_self_ppid").*
}

module vsf_linux_proc_sig_mut_wnohang_blocks {
  import vsf_linux_proc_sig_core(MODE = "mut_wnohang_blocks").*
}

module vsf_linux_proc_sig_mut_unblock_no_deliver {
  import vsf_linux_proc_sig_core(MODE = "mut_unblock_no_deliver").*
}

module vsf_linux_proc_sig_mut_fd_leak_on_exit {
  import vsf_linux_proc_sig_core(MODE = "mut_fd_leak_on_exit").*
}

module vsf_linux_proc_sig_mut_stale_trigger_node {
  import vsf_linux_proc_sig_core(MODE = "mut_stale_trigger_node").*
}

module vsf_linux_proc_sig_mut_dwork_stale_tick {
  import vsf_linux_proc_sig_core(MODE = "mut_dwork_stale_tick").*
}

module vsf_linux_proc_sig_mut_mod_dwork_lock_leak {
  import vsf_linux_proc_sig_core(MODE = "mut_mod_dwork_lock_leak").*
}
