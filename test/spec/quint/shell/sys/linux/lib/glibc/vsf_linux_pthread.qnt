// @quint-json {"repo": "vsf", "suite": "shell", "skip": ["vsf_linux_pthread_mut_rwlock_try_leak_pend", "vsf_linux_pthread_mut_mutex_timedlock_timeout_owns", "vsf_linux_pthread_mut_testcancel_ignores_disable", "vsf_linux_pthread_mut_sem_timedwait_ret_neg_errno"], "entries": [{"id": "vsf_linux_pthread_safety", "main": "vsf_linux_pthread", "expect": "pass", "invariants": ["invSafety"], "source": "vsf_linux_pthread", "smoke": true}, {"id": "vsf_linux_pthread_mut_rwlock_unlock_wrong_eda", "main": "vsf_linux_pthread_mut_rwlock_unlock_wrong_eda", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_pthread", "smoke": true}]}
module vsf_linux_pthread_core {
  const MODE: str

  pure val T1: int = 1
  pure val T2: int = 2
  pure val TIDS: Set[int] = Set(T1, T2)
  pure val KEYS: Set[int] = Set(0)

  pure val SEM_OK: int = 0
  pure val SEM_ERR: int = -1
  pure val SEM_NEG_ETIMEDOUT: int = -110

  var subsys: str
  var tState: int -> str
  var tCancelEnabled: int -> bool
  var tCancelPending: int -> bool
  var tCancelledWhileDisabled: bool

  var keyAlloc: Set[int]
  var tlsVal: int -> int

  var mtxOwner: int
  var mtxRecCnt: int
  var mtxWaiters: Set[int]
  var mtxTimedLockFalseAcquire: bool

  var condWaiters: Set[int]

  var rwReaders: Set[int]
  var rwWriter: int
  var rwRdList: Set[int]
  var rwWrList: Set[int]
  var rwRdPend: Set[int]
  var rwWrPend: Set[int]
  var rwRdPendCnt: int
  var rwWrPendCnt: int

  var semInit: bool
  var semCount: int
  var semWaiters: Set[int]
  var semLastRet: int
  var semExpectedRet: int
  var negRejectSeen: bool
  var negDomainOk: bool

  pure def isActive(st: str): bool =
    st == "RUNNING" or st == "DETACHED"

  action init = {
    nondet s = oneOf(Set("THR_TLS_CANCEL", "MTX_COND", "RWLOCK", "SEM"))
    all {
      subsys' = s,
      tState' = Map(T1 -> "RUNNING", T2 -> if (s == "THR_TLS_CANCEL") "IDLE" else "RUNNING"),
      tCancelEnabled' = Map(T1 -> true, T2 -> true),
      tCancelPending' = Map(T1 -> false, T2 -> false),
      tCancelledWhileDisabled' = false,
      keyAlloc' = Set(),
      tlsVal' = Map(T1 -> 0, T2 -> 0),
      mtxOwner' = 0,
      mtxRecCnt' = 0,
      mtxWaiters' = Set(),
      mtxTimedLockFalseAcquire' = false,
      condWaiters' = Set(),
      rwReaders' = Set(),
      rwWriter' = 0,
      rwRdList' = Set(),
      rwWrList' = Set(),
      rwRdPend' = Set(),
      rwWrPend' = Set(),
      rwRdPendCnt' = 0,
      rwWrPendCnt' = 0,
      semInit' = true,
      semCount' = 1,
      semWaiters' = Set(),
      semLastRet' = SEM_OK,
      semExpectedRet' = SEM_OK,
      negRejectSeen' = false,
      negDomainOk' = true,
    }
  }

  action actCreateT2 = all {
    subsys == "THR_TLS_CANCEL",
    tState.get(T2) == "IDLE",
    nondet detached = oneOf(Set(false, true))
    all {
      subsys' = subsys,
      tState' = tState.set(T2, if (detached) "DETACHED" else "RUNNING"),
      tCancelEnabled' = tCancelEnabled.set(T2, true),
      tCancelPending' = tCancelPending.set(T2, false),
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actDetachT2 = all {
    subsys == "THR_TLS_CANCEL",
    tState.get(T2) == "RUNNING",
    subsys' = subsys,
    tState' = tState.set(T2, "DETACHED"),
    tCancelEnabled' = tCancelEnabled,
    tCancelPending' = tCancelPending,
    tCancelledWhileDisabled' = tCancelledWhileDisabled,
    keyAlloc' = keyAlloc,
    tlsVal' = tlsVal,
    mtxOwner' = mtxOwner,
    mtxRecCnt' = mtxRecCnt,
    mtxWaiters' = mtxWaiters,
    mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
    condWaiters' = condWaiters,
    rwReaders' = rwReaders,
    rwWriter' = rwWriter,
    rwRdList' = rwRdList,
    rwWrList' = rwWrList,
    rwRdPend' = rwRdPend,
    rwWrPend' = rwWrPend,
    rwRdPendCnt' = rwRdPendCnt,
    rwWrPendCnt' = rwWrPendCnt,
    semInit' = semInit,
    semCount' = semCount,
    semWaiters' = semWaiters,
    semLastRet' = semLastRet,
    semExpectedRet' = semExpectedRet,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actExitT2 = all {
    isActive(tState.get(T2)),
    mtxOwner != T2,
    not(T2.in(mtxWaiters)),
    not(T2.in(condWaiters)),
    not(T2.in(rwReaders)),
    rwWriter != T2,
    not(T2.in(rwRdPend)),
    not(T2.in(rwWrPend)),
    not(T2.in(semWaiters)),
    val nextSt = if (tState.get(T2) == "DETACHED") "IDLE" else "ZOMBIE"
    all {
      subsys' = subsys,
      tState' = tState.set(T2, nextSt),
      tCancelEnabled' = tCancelEnabled.set(T2, true),
      tCancelPending' = tCancelPending.set(T2, false),
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal.set(T2, 0),
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actJoinT2 = all {
    tState.get(T2) == "ZOMBIE",
    subsys' = subsys,
    tState' = tState.set(T2, "IDLE"),
    tCancelEnabled' = tCancelEnabled,
    tCancelPending' = tCancelPending,
    tCancelledWhileDisabled' = tCancelledWhileDisabled,
    keyAlloc' = keyAlloc,
    tlsVal' = tlsVal,
    mtxOwner' = mtxOwner,
    mtxRecCnt' = mtxRecCnt,
    mtxWaiters' = mtxWaiters,
    mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
    condWaiters' = condWaiters,
    rwReaders' = rwReaders,
    rwWriter' = rwWriter,
    rwRdList' = rwRdList,
    rwWrList' = rwWrList,
    rwRdPend' = rwRdPend,
    rwWrPend' = rwWrPend,
    rwRdPendCnt' = rwRdPendCnt,
    rwWrPendCnt' = rwWrPendCnt,
    semInit' = semInit,
    semCount' = semCount,
    semWaiters' = semWaiters,
    semLastRet' = semLastRet,
    semExpectedRet' = semExpectedRet,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actSetCancelState = all {
    subsys == "THR_TLS_CANCEL",
    isActive(tState.get(T2)),
    nondet en = oneOf(Set(false, true))
    all {
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled.set(T2, en),
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actCancelT2 = all {
    subsys == "THR_TLS_CANCEL",
    isActive(tState.get(T2)),
    not(tCancelPending.get(T2)),
    subsys' = subsys,
    tState' = tState,
    tCancelEnabled' = tCancelEnabled,
    tCancelPending' = tCancelPending.set(T2, true),
    tCancelledWhileDisabled' = tCancelledWhileDisabled,
    keyAlloc' = keyAlloc,
    tlsVal' = tlsVal,
    mtxOwner' = mtxOwner,
    mtxRecCnt' = mtxRecCnt,
    mtxWaiters' = mtxWaiters,
    mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
    condWaiters' = condWaiters,
    rwReaders' = rwReaders,
    rwWriter' = rwWriter,
    rwRdList' = rwRdList,
    rwWrList' = rwWrList,
    rwRdPend' = rwRdPend,
    rwWrPend' = rwWrPend,
    rwRdPendCnt' = rwRdPendCnt,
    rwWrPendCnt' = rwWrPendCnt,
    semInit' = semInit,
    semCount' = semCount,
    semWaiters' = semWaiters,
    semLastRet' = semLastRet,
    semExpectedRet' = semExpectedRet,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actTestCancelT2 = all {
    subsys == "THR_TLS_CANCEL",
    isActive(tState.get(T2)),
    tCancelPending.get(T2),
    val en = tCancelEnabled.get(T2)
    val doCancel = en or (MODE == "mut_testcancel_ignores_disable")
    val nextSt = if (doCancel) (if (tState.get(T2) == "DETACHED") "IDLE" else "ZOMBIE") else tState.get(T2)
    all {
      subsys' = subsys,
      tState' = tState.set(T2, nextSt),
      tCancelEnabled' = if (doCancel) tCancelEnabled.set(T2, true) else tCancelEnabled,
      tCancelPending' = if (doCancel) tCancelPending.set(T2, false) else tCancelPending,
      tCancelledWhileDisabled' = (tCancelledWhileDisabled or (doCancel and not(en))),
      keyAlloc' = keyAlloc,
      tlsVal' = if (doCancel) tlsVal.set(T2, 0) else tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actKeyCreate = all {
    subsys == "THR_TLS_CANCEL",
    not(0.in(keyAlloc)),
    subsys' = subsys,
    tState' = tState,
    tCancelEnabled' = tCancelEnabled,
    tCancelPending' = tCancelPending,
    tCancelledWhileDisabled' = tCancelledWhileDisabled,
    keyAlloc' = Set(0),
    tlsVal' = tlsVal,
    mtxOwner' = mtxOwner,
    mtxRecCnt' = mtxRecCnt,
    mtxWaiters' = mtxWaiters,
    mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
    condWaiters' = condWaiters,
    rwReaders' = rwReaders,
    rwWriter' = rwWriter,
    rwRdList' = rwRdList,
    rwWrList' = rwWrList,
    rwRdPend' = rwRdPend,
    rwWrPend' = rwWrPend,
    rwRdPendCnt' = rwRdPendCnt,
    rwWrPendCnt' = rwWrPendCnt,
    semInit' = semInit,
    semCount' = semCount,
    semWaiters' = semWaiters,
    semLastRet' = semLastRet,
    semExpectedRet' = semExpectedRet,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actSetSpecific = all {
    subsys == "THR_TLS_CANCEL",
    0.in(keyAlloc),
    nondet t = oneOf(TIDS)
    all {
      isActive(tState.get(t)),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal.set(t, t),
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actMutexLock = all {
    subsys == "MTX_COND",
    nondet t = oneOf(TIDS)
    val canAcquire = (mtxOwner == 0)
    val isRelock = (mtxOwner == t and mtxRecCnt < 2)
    all {
      isActive(tState.get(t)),
      not(t.in(mtxWaiters)),
      not(t.in(condWaiters)),
      (mtxOwner == 0 or (mtxOwner == t and mtxRecCnt < 2) or mtxOwner != t),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = if (canAcquire) t else mtxOwner,
      mtxRecCnt' = if (canAcquire) 1 else if (isRelock) mtxRecCnt + 1 else mtxRecCnt,
      mtxWaiters' = if (canAcquire or isRelock) mtxWaiters else mtxWaiters.union(Set(t)),
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actMutexTimedLockTimeout = all {
    subsys == "MTX_COND",
    nondet t = oneOf(TIDS)
    all {
      t.in(mtxWaiters),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters.exclude(Set(t)),
      mtxTimedLockFalseAcquire' = (mtxTimedLockFalseAcquire or MODE == "mut_mutex_timedlock_timeout_owns"),
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actMutexUnlock = all {
    subsys == "MTX_COND",
    mtxOwner != 0,
    val release = mtxRecCnt == 1
    val hasWaiter = mtxWaiters != Set()
    val nextOwner = if (not(release)) mtxOwner else if (hasWaiter) (if (T1.in(mtxWaiters)) T1 else T2) else 0
    val nextRec = if (not(release)) mtxRecCnt - 1 else if (hasWaiter) 1 else 0
    val nextWaiters = if (release and hasWaiter) mtxWaiters.exclude(Set(nextOwner)) else mtxWaiters
    all {
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = nextOwner,
      mtxRecCnt' = nextRec,
      mtxWaiters' = nextWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actCondWait = all {
    subsys == "MTX_COND",
    mtxOwner != 0,
    mtxRecCnt == 1,
    val t = mtxOwner
    val hasWaiter = mtxWaiters != Set()
    val nextOwner = if (hasWaiter) (if (T1.in(mtxWaiters)) T1 else T2) else 0
    val nextRec = if (hasWaiter) 1 else 0
    val nextWaiters = if (hasWaiter) mtxWaiters.exclude(Set(nextOwner)) else mtxWaiters
    all {
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = nextOwner,
      mtxRecCnt' = nextRec,
      mtxWaiters' = nextWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters.union(Set(t)),
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actCondBroadcast = all {
    subsys == "MTX_COND",
    condWaiters != Set(),
    val woke = condWaiters
    val first = if (T1.in(woke)) T1 else T2
    val nextOwner = if (mtxOwner == 0) first else mtxOwner
    val nextRec = if (mtxOwner == 0) 1 else mtxRecCnt
    val nextMtxWaiters = if (mtxOwner == 0) mtxWaiters.union(woke.exclude(Set(first))) else mtxWaiters.union(woke)
    all {
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = nextOwner,
      mtxRecCnt' = nextRec,
      mtxWaiters' = nextMtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = Set(),
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actRwRdLock = all {
    subsys == "RWLOCK",
    nondet t = oneOf(TIDS)
    val blocked = (rwWriter != 0 or rwRdPendCnt > 0 or rwWrPendCnt > 0)
    all {
      isActive(tState.get(t)),
      not(t.in(rwReaders)),
      rwWriter != t,
      not(t.in(rwRdPend)),
      not(t.in(rwWrPend)),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = if (blocked) rwReaders else rwReaders.union(Set(t)),
      rwWriter' = rwWriter,
      rwRdList' = if (blocked) rwRdList else rwRdList.union(Set(t)),
      rwWrList' = rwWrList,
      rwRdPend' = if (blocked) rwRdPend.union(Set(t)) else rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = if (blocked) rwRdPendCnt + 1 else rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actRwWrLock = all {
    subsys == "RWLOCK",
    nondet t = oneOf(TIDS)
    val blocked = (rwWriter != 0 or rwReaders != Set() or rwWrPendCnt > 0)
    all {
      isActive(tState.get(t)),
      not(t.in(rwReaders)),
      rwWriter != t,
      not(t.in(rwRdPend)),
      not(t.in(rwWrPend)),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = if (blocked) rwWriter else t,
      rwRdList' = rwRdList,
      rwWrList' = if (blocked) rwWrList else Set(t),
      rwRdPend' = rwRdPend,
      rwWrPend' = if (blocked) rwWrPend.union(Set(t)) else rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = if (blocked) rwWrPendCnt + 1 else rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actRwTryFail = all {
    subsys == "RWLOCK",
    nondet t = oneOf(TIDS)
    val leakPend = MODE == "mut_rwlock_try_leak_pend"
    all {
      isActive(tState.get(t)),
      not(t.in(rwReaders)),
      rwWriter != t,
      not(t.in(rwRdPend)),
      not(t.in(rwWrPend)),
      (rwWriter != 0 or rwReaders != Set()),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = if (leakPend) rwWrPendCnt + 1 else rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actRwUnlock = all {
    subsys == "RWLOCK",
    nondet t = oneOf(TIDS)
    val wasReader = t.in(rwReaders)
    val postReaders = if (wasReader) rwReaders.exclude(Set(t)) else rwReaders
    val postWriter = if (wasReader) rwWriter else 0
    val postRdList = if (wasReader) rwRdList.exclude(Set(t)) else rwRdList
    val postWrList = if (wasReader) rwWrList else Set()
    val wakeWr = (rwWrPend != Set() and postReaders == Set() and postWriter == 0)
    val wokenWr = if (T1.in(rwWrPend)) T1 else T2
    val wakeRd = (not(wakeWr) and rwRdPend != Set() and postWriter == 0)
    val wokenRd = if (T1.in(rwRdPend)) T1 else T2
    val enqueuedWr = if (MODE == "mut_rwlock_unlock_wrong_eda") t else wokenWr
    val enqueuedRd = if (MODE == "mut_rwlock_unlock_wrong_eda") t else wokenRd
    all {
      (t.in(rwReaders) or rwWriter == t),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = if (wakeRd) postReaders.union(Set(wokenRd)) else postReaders,
      rwWriter' = if (wakeWr) wokenWr else postWriter,
      rwRdList' = if (wakeRd) postRdList.union(Set(enqueuedRd)) else postRdList,
      rwWrList' = if (wakeWr) Set(enqueuedWr) else postWrList,
      rwRdPend' = if (wakeRd) rwRdPend.exclude(Set(wokenRd)) else rwRdPend,
      rwWrPend' = if (wakeWr) rwWrPend.exclude(Set(wokenWr)) else rwWrPend,
      rwRdPendCnt' = if (wakeRd) rwRdPendCnt - 1 else rwRdPendCnt,
      rwWrPendCnt' = if (wakeWr) rwWrPendCnt - 1 else rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSemWait = all {
    subsys == "SEM",
    semInit,
    nondet t = oneOf(TIDS)
    val got = semCount > 0
    all {
      isActive(tState.get(t)),
      not(t.in(semWaiters)),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = if (got) semCount - 1 else 0,
      semWaiters' = if (got) semWaiters else semWaiters.union(Set(t)),
      semLastRet' = if (got) SEM_OK else semLastRet,
      semExpectedRet' = if (got) SEM_OK else semExpectedRet,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSemTimedWaitTimeout = all {
    subsys == "SEM",
    semInit,
    semCount == 0,
    nondet t = oneOf(TIDS)
    val ret = if (MODE == "mut_sem_timedwait_ret_neg_errno") SEM_NEG_ETIMEDOUT else SEM_ERR
    all {
      isActive(tState.get(t)),
      not(t.in(semWaiters)),
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = ret,
      semExpectedRet' = SEM_ERR,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actSemPost = all {
    subsys == "SEM",
    semInit,
    semCount < 2,
    val hasWaiter = semWaiters != Set()
    val woken = if (T1.in(semWaiters)) T1 else T2
    all {
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = if (hasWaiter) 0 else semCount + 1,
      semWaiters' = if (hasWaiter) semWaiters.exclude(Set(woken)) else semWaiters,
      semLastRet' = SEM_OK,
      semExpectedRet' = SEM_OK,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actStutterDrained = all {
    tState.get(T2) == "IDLE",
    mtxOwner == 0,
    mtxWaiters == Set(),
    condWaiters == Set(),
    rwWriter == 0,
    rwReaders == Set(),
    rwRdPend == Set(),
    rwWrPend == Set(),
    semWaiters == Set(),
    subsys' = subsys,
    tState' = tState,
    tCancelEnabled' = tCancelEnabled,
    tCancelPending' = tCancelPending,
    tCancelledWhileDisabled' = tCancelledWhileDisabled,
    keyAlloc' = keyAlloc,
    tlsVal' = tlsVal,
    mtxOwner' = mtxOwner,
    mtxRecCnt' = mtxRecCnt,
    mtxWaiters' = mtxWaiters,
    mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
    condWaiters' = condWaiters,
    rwReaders' = rwReaders,
    rwWriter' = rwWriter,
    rwRdList' = rwRdList,
    rwWrList' = rwWrList,
    rwRdPend' = rwRdPend,
    rwWrPend' = rwWrPend,
    rwRdPendCnt' = rwRdPendCnt,
    rwWrPendCnt' = rwWrPendCnt,
    semInit' = semInit,
    semCount' = semCount,
    semWaiters' = semWaiters,
    semLastRet' = semLastRet,
    semExpectedRet' = semExpectedRet,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action negJoinInvalidOrDetached = {
    val badJoin = subsys == "THR_TLS_CANCEL" and (tState.get(T2) == "DETACHED" or tState.get(T2) == "IDLE")
    all {
      badJoin,
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and badJoin),
    }
  }

  action negUnlockUnownedMutex = {
    nondet t = oneOf(TIDS)
    val unowned = subsys == "MTX_COND" and mtxOwner != t
    all {
      unowned,
      subsys' = subsys,
      tState' = tState,
      tCancelEnabled' = tCancelEnabled,
      tCancelPending' = tCancelPending,
      tCancelledWhileDisabled' = tCancelledWhileDisabled,
      keyAlloc' = keyAlloc,
      tlsVal' = tlsVal,
      mtxOwner' = mtxOwner,
      mtxRecCnt' = mtxRecCnt,
      mtxWaiters' = mtxWaiters,
      mtxTimedLockFalseAcquire' = mtxTimedLockFalseAcquire,
      condWaiters' = condWaiters,
      rwReaders' = rwReaders,
      rwWriter' = rwWriter,
      rwRdList' = rwRdList,
      rwWrList' = rwWrList,
      rwRdPend' = rwRdPend,
      rwWrPend' = rwWrPend,
      rwRdPendCnt' = rwRdPendCnt,
      rwWrPendCnt' = rwWrPendCnt,
      semInit' = semInit,
      semCount' = semCount,
      semWaiters' = semWaiters,
      semLastRet' = semLastRet,
      semExpectedRet' = semExpectedRet,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and unowned),
    }
  }

  action step = any {
    actCreateT2,
    actDetachT2,
    actExitT2,
    actJoinT2,
    actSetCancelState,
    actCancelT2,
    actTestCancelT2,
    actKeyCreate,
    actSetSpecific,
    actMutexLock,
    actMutexTimedLockTimeout,
    actMutexUnlock,
    actCondWait,
    actCondBroadcast,
    actRwRdLock,
    actRwWrLock,
    actRwTryFail,
    actRwUnlock,
    actSemWait,
    actSemTimedWaitTimeout,
    actSemPost,
    negJoinInvalidOrDetached,
    negUnlockUnownedMutex,
  }

  action stepDrain = any {
    actCondBroadcast,
    actMutexUnlock,
    actRwUnlock,
    actSemPost,
    actExitT2,
    actJoinT2,
    actStutterDrained,
  }

  val invMutexSafety = all {
    mtxOwner == 0 implies mtxRecCnt == 0,
    mtxOwner != 0 implies mtxRecCnt >= 1,
    not(mtxTimedLockFalseAcquire),
    mtxWaiters.forall(t => t != mtxOwner),
  }

  val invRwlockSafety = all {
    rwWriter != 0 implies rwReaders == Set(),
    rwRdList == rwReaders,
    rwWriter == 0 implies rwWrList == Set(),
    rwWriter != 0 implies rwWrList == Set(rwWriter),
    rwRdPendCnt == rwRdPend.size(),
    rwWrPendCnt == rwWrPend.size(),
  }

  val invCancelSafety =
    not(tCancelledWhileDisabled)

  val invSemSafety = all {
    semCount >= 0,
    semWaiters != Set() implies semCount == 0,
    semLastRet == semExpectedRet,
  }

  val invTlsCleanup =
    TIDS.forall(t =>
      (tState.get(t) == "IDLE" or tState.get(t) == "ZOMBIE") implies tlsVal.get(t) == 0
    )

  val invSafety = all {
    invMutexSafety,
    invRwlockSafety,
    invCancelSafety,
    invSemSafety,
    invTlsCleanup,
    negDomainOk,
  }

  val vars = (
    subsys, tState, tCancelEnabled, tCancelPending, tCancelledWhileDisabled,
    keyAlloc, tlsVal, mtxOwner, mtxRecCnt, mtxWaiters, mtxTimedLockFalseAcquire,
    condWaiters, rwReaders, rwWriter, rwRdList, rwWrList, rwRdPend, rwWrPend,
    rwRdPendCnt, rwWrPendCnt, semInit, semCount, semWaiters, semLastRet, semExpectedRet,
    negRejectSeen, negDomainOk
  )

  temporal propDrain =
    stepDrain.weakFair(vars) implies eventually(
      tState.get(T2) == "IDLE" and mtxOwner == 0 and mtxWaiters == Set()
        and condWaiters == Set() and rwWriter == 0 and rwReaders == Set()
        and semWaiters == Set()
    )

  val noWitnessRwWriter = not(rwWriter != 0)
  val noWitnessMtxRelock = not(mtxRecCnt == 2)
  val noWitnessCondWait = not(condWaiters != Set())
  val noWitnessSemWait = not(semWaiters != Set())
}

module vsf_linux_pthread {
  import vsf_linux_pthread_core(MODE = "clean").*
}

module vsf_linux_pthread_mut_rwlock_unlock_wrong_eda {
  import vsf_linux_pthread_core(MODE = "mut_rwlock_unlock_wrong_eda").*
}

module vsf_linux_pthread_mut_rwlock_try_leak_pend {
  import vsf_linux_pthread_core(MODE = "mut_rwlock_try_leak_pend").*
}

module vsf_linux_pthread_mut_mutex_timedlock_timeout_owns {
  import vsf_linux_pthread_core(MODE = "mut_mutex_timedlock_timeout_owns").*
}

module vsf_linux_pthread_mut_testcancel_ignores_disable {
  import vsf_linux_pthread_core(MODE = "mut_testcancel_ignores_disable").*
}

module vsf_linux_pthread_mut_sem_timedwait_ret_neg_errno {
  import vsf_linux_pthread_core(MODE = "mut_sem_timedwait_ret_neg_errno").*
}
