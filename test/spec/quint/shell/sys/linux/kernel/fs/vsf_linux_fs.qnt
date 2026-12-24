// @quint-json {"repo": "vsf", "suite": "shell", "skip": ["vsf_linux_fd_mut_leak_on_close", "vsf_linux_pipe_mut_write_no_epipe", "vsf_linux_pipe_mut_close_no_transfer", "vsf_linux_cache_seek_mut_seek_no_adj", "vsf_linux_poll_epoll_mut_poll_close_race"], "entries": [{"id": "vsf_linux_fd_safety", "main": "vsf_linux_fd", "expect": "pass", "invariants": ["invFdAll"], "source": "vsf_linux_fs", "smoke": true}, {"id": "vsf_linux_poll_epoll_safety", "main": "vsf_linux_poll_epoll", "expect": "pass", "invariants": ["invPollEpollAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_fd_mut_dup2_self_uaf", "main": "vsf_linux_fd_mut_dup2_self_uaf", "expect": "violation", "invariants": ["invFdAll"], "source": "vsf_linux_fs", "smoke": true}, {"id": "vsf_linux_fd_mut_f_dupfd_clobber", "main": "vsf_linux_fd_mut_f_dupfd_clobber", "expect": "violation", "invariants": ["invFdAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_fd_mut_setfd_or_only", "main": "vsf_linux_fd_mut_setfd_or_only", "expect": "violation", "invariants": ["invFdAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_pipe_safety", "main": "vsf_linux_pipe", "expect": "pass", "invariants": ["invPipeAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_pipe_mut_premature_eof", "main": "vsf_linux_pipe_mut_premature_eof", "expect": "violation", "invariants": ["invPipeAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_cache_seek_safety", "main": "vsf_linux_cache_seek", "expect": "pass", "invariants": ["invCacheAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_cache_seek_mut_write_stale", "main": "vsf_linux_cache_seek_mut_write_stale", "expect": "violation", "invariants": ["invCacheAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_cache_seek_mut_trunc_stale", "main": "vsf_linux_cache_seek_mut_trunc_stale", "expect": "violation", "invariants": ["invCacheAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_poll_epoll_mut_set_events_else_if", "main": "vsf_linux_poll_epoll_mut_set_events_else_if", "expect": "violation", "invariants": ["invPollEpollAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_poll_epoll_mut_epoll_mod_stale_cb", "main": "vsf_linux_poll_epoll_mut_epoll_mod_stale_cb", "expect": "violation", "invariants": ["invPollEpollAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_poll_epoll_mut_epoll_overwrite_slot0", "main": "vsf_linux_poll_epoll_mut_epoll_overwrite_slot0", "expect": "violation", "invariants": ["invPollEpollAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_poll_epoll_mut_epoll_timeout_dangling", "main": "vsf_linux_poll_epoll_mut_epoll_timeout_dangling", "expect": "violation", "invariants": ["invPollEpollAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_eventfd_safety", "main": "vsf_linux_eventfd", "expect": "pass", "invariants": ["invEventfdAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_eventfd_mut_sem_full_drain", "main": "vsf_linux_eventfd_mut_sem_full_drain", "expect": "violation", "invariants": ["invEventfdAll"], "source": "vsf_linux_fs"}, {"id": "vsf_linux_eventfd_mut_flags_clobber", "main": "vsf_linux_eventfd_mut_flags_clobber", "expect": "violation", "invariants": ["invEventfdAll"], "source": "vsf_linux_fs"}]}
module vsf_linux_fd_core {
  const MODE: str

  pure val FD_IDS: Set[int] = Set(0, 1, 2, 3)
  pure val PRIV_IDS: Set[int] = Set(0, 1, 2)

  var fdMap: int -> int
  var bitmap: Set[int]
  var fdFlags: int -> int
  var privRef: int -> int
  var privAlive: int -> bool
  var uafDetected: bool
  var leakDetected: bool
  var dup2WrongTarget: bool
  var cloexecStuck: bool
  var allocEnabled: bool
  var seenDup2Overwrite: bool
  var negRejectSeen: bool
  var negDomainOk: bool

  val fdVars = (
    fdMap, bitmap, fdFlags, privRef, privAlive,
    uafDetected, leakDetected, dup2WrongTarget, cloexecStuck,
    allocEnabled, seenDup2Overwrite, negRejectSeen, negDomainOk
  )

  pure def minFreeFd(bm: Set[int], minFd: int): int =
    if (minFd <= 0 and not(0.in(bm))) 0
    else if (minFd <= 1 and not(1.in(bm))) 1
    else if (minFd <= 2 and not(2.in(bm))) 2
    else if (minFd <= 3 and not(3.in(bm))) 3
    else -1

  pure def minFreePriv(alive: int -> bool): int =
    if (not(alive.get(0))) 0
    else if (not(alive.get(1))) 1
    else if (not(alive.get(2))) 2
    else -1

  action init = all {
    fdMap' = FD_IDS.mapBy(_ => -1),
    bitmap' = Set(),
    fdFlags' = FD_IDS.mapBy(_ => 0),
    privRef' = PRIV_IDS.mapBy(_ => 0),
    privAlive' = PRIV_IDS.mapBy(_ => false),
    uafDetected' = false,
    leakDetected' = false,
    dup2WrongTarget' = false,
    cloexecStuck' = false,
    allocEnabled' = true,
    seenDup2Overwrite' = false,
    negRejectSeen' = false,
    negDomainOk' = true,
  }

  action actOpen = {
    val fd = minFreeFd(bitmap, 0)
    val p = minFreePriv(privAlive)
    all {
      allocEnabled,
      fd != -1,
      p != -1,
      fdMap' = fdMap.set(fd, p),
      bitmap' = bitmap.union(Set(fd)),
      fdFlags' = fdFlags.set(fd, 0),
      privRef' = privRef.set(p, 1),
      privAlive' = privAlive.set(p, true),
      uafDetected' = uafDetected,
      leakDetected' = leakDetected,
      dup2WrongTarget' = dup2WrongTarget,
      cloexecStuck' = cloexecStuck,
      allocEnabled' = allocEnabled,
      seenDup2Overwrite' = seenDup2Overwrite,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actDupMin = {
    nondet oldFd = oneOf(FD_IDS)
    nondet minFd = oneOf(FD_IDS)
    val oldPriv = fdMap.get(oldFd)
    val targetOccupied = minFd.in(bitmap)
    val nextFd = minFreeFd(bitmap, minFd)
    all {
      allocEnabled,
      oldPriv != -1,
      if (MODE == "f_dupfd_clobber" and targetOccupied) {
        all {
          fdMap' = fdMap,
          bitmap' = bitmap,
          fdFlags' = fdFlags,
          privRef' = privRef,
          privAlive' = privAlive,
          uafDetected' = uafDetected,
          leakDetected' = leakDetected,
          dup2WrongTarget' = true,
          cloexecStuck' = cloexecStuck,
          allocEnabled' = allocEnabled,
          seenDup2Overwrite' = seenDup2Overwrite,
          negRejectSeen' = negRejectSeen,
          negDomainOk' = negDomainOk,
        }
      } else all {
        nextFd != -1,
        fdMap' = fdMap.set(nextFd, oldPriv),
        bitmap' = bitmap.union(Set(nextFd)),
        fdFlags' = fdFlags.set(nextFd, 0),
        privRef' = privRef.set(oldPriv, privRef.get(oldPriv) + 1),
        privAlive' = privAlive,
        uafDetected' = uafDetected,
        leakDetected' = leakDetected,
        dup2WrongTarget' = dup2WrongTarget,
        cloexecStuck' = cloexecStuck,
        allocEnabled' = allocEnabled,
        seenDup2Overwrite' = seenDup2Overwrite,
        negRejectSeen' = negRejectSeen,
        negDomainOk' = negDomainOk,
      },
    }
  }

  action actDup2 = {
    nondet oldFd = oneOf(FD_IDS)
    nondet newFd = oneOf(FD_IDS)
    val oldPriv = fdMap.get(oldFd)
    val dstPriv = fdMap.get(newFd)
    all {
      allocEnabled,
      oldPriv != -1,
      if (oldFd == newFd) {
        if (MODE == "dup2_self_uaf" and privRef.get(oldPriv) == 1) {
          all {
            fdMap' = fdMap,
            bitmap' = bitmap,
            fdFlags' = fdFlags,
            privRef' = privRef,
            privAlive' = privAlive,
            uafDetected' = true,
            leakDetected' = leakDetected,
            dup2WrongTarget' = dup2WrongTarget,
            cloexecStuck' = cloexecStuck,
            allocEnabled' = allocEnabled,
            seenDup2Overwrite' = seenDup2Overwrite,
            negRejectSeen' = negRejectSeen,
            negDomainOk' = negDomainOk,
          }
        } else {
          all {
            fdMap' = fdMap,
            bitmap' = bitmap,
            fdFlags' = fdFlags,
            privRef' = privRef,
            privAlive' = privAlive,
            uafDetected' = uafDetected,
            leakDetected' = leakDetected,
            dup2WrongTarget' = dup2WrongTarget,
            cloexecStuck' = cloexecStuck,
            allocEnabled' = allocEnabled,
            seenDup2Overwrite' = seenDup2Overwrite,
            negRejectSeen' = negRejectSeen,
            negDomainOk' = negDomainOk,
          }
        }
      } else if (dstPriv == -1) {
        all {
          fdMap' = fdMap.set(newFd, oldPriv),
          bitmap' = bitmap.union(Set(newFd)),
          fdFlags' = fdFlags.set(newFd, 0),
          privRef' = privRef.set(oldPriv, privRef.get(oldPriv) + 1),
          privAlive' = privAlive,
          uafDetected' = uafDetected,
          leakDetected' = leakDetected,
          dup2WrongTarget' = dup2WrongTarget,
          cloexecStuck' = cloexecStuck,
          allocEnabled' = allocEnabled,
          seenDup2Overwrite' = seenDup2Overwrite,
          negRejectSeen' = negRejectSeen,
          negDomainOk' = negDomainOk,
        }
      } else if (dstPriv == oldPriv) {
        all {
          fdMap' = fdMap,
          bitmap' = bitmap,
          fdFlags' = fdFlags.set(newFd, 0),
          privRef' = privRef,
          privAlive' = privAlive,
          uafDetected' = uafDetected,
          leakDetected' = leakDetected,
          dup2WrongTarget' = dup2WrongTarget,
          cloexecStuck' = cloexecStuck,
          allocEnabled' = allocEnabled,
          seenDup2Overwrite' = true,
          negRejectSeen' = negRejectSeen,
          negDomainOk' = negDomainOk,
        }
      } else {
        val dstNewRef = privRef.get(dstPriv) - 1
        val nextRef = privRef.set(dstPriv, dstNewRef).set(oldPriv, privRef.get(oldPriv) + 1)
        val nextAlive = if (dstNewRef == 0) privAlive.set(dstPriv, false) else privAlive
        all {
          fdMap' = fdMap.set(newFd, oldPriv),
          bitmap' = bitmap,
          fdFlags' = fdFlags.set(newFd, 0),
          privRef' = nextRef,
          privAlive' = nextAlive,
          uafDetected' = uafDetected,
          leakDetected' = leakDetected,
          dup2WrongTarget' = dup2WrongTarget,
          cloexecStuck' = cloexecStuck,
          allocEnabled' = allocEnabled,
          seenDup2Overwrite' = true,
          negRejectSeen' = negRejectSeen,
          negDomainOk' = negDomainOk,
        }
      },
    }
  }

  action actSetFdFlags = {
    nondet fd = oneOf(FD_IDS)
    nondet valFlag = oneOf(Set(0, 1))
    val p = fdMap.get(fd)
    val prevFlag = fdFlags.get(fd)
    val nextFlag = if (MODE == "setfd_or_only") (if (prevFlag == 1 or valFlag == 1) 1 else 0) else valFlag
    all {
      allocEnabled,
      p != -1,
      fdMap' = fdMap,
      bitmap' = bitmap,
      fdFlags' = fdFlags.set(fd, nextFlag),
      privRef' = privRef,
      privAlive' = privAlive,
      uafDetected' = uafDetected,
      leakDetected' = leakDetected,
      dup2WrongTarget' = dup2WrongTarget,
      cloexecStuck' = (cloexecStuck or (valFlag == 0 and nextFlag != 0)),
      allocEnabled' = allocEnabled,
      seenDup2Overwrite' = seenDup2Overwrite,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actClose = {
    nondet fd = oneOf(FD_IDS)
    val p = fdMap.get(fd)
    val newRef = if (p != -1) privRef.get(p) - 1 else 0
    all {
      p != -1,
      fdMap' = fdMap.set(fd, -1),
      bitmap' = bitmap.exclude(Set(fd)),
      fdFlags' = fdFlags.set(fd, 0),
      privRef' = privRef.set(p, newRef),
      privAlive' = if (newRef == 0 and MODE != "leak_on_close") privAlive.set(p, false) else privAlive,
      uafDetected' = uafDetected,
      leakDetected' = (leakDetected or (newRef == 0 and MODE == "leak_on_close")),
      dup2WrongTarget' = dup2WrongTarget,
      cloexecStuck' = cloexecStuck,
      allocEnabled' = allocEnabled,
      seenDup2Overwrite' = seenDup2Overwrite,
      negRejectSeen' = negRejectSeen,
      negDomainOk' = negDomainOk,
    }
  }

  action actStopAlloc = all {
    allocEnabled,
    fdMap' = fdMap,
    bitmap' = bitmap,
    fdFlags' = fdFlags,
    privRef' = privRef,
    privAlive' = privAlive,
    uafDetected' = uafDetected,
    leakDetected' = leakDetected,
    dup2WrongTarget' = dup2WrongTarget,
    cloexecStuck' = cloexecStuck,
    allocEnabled' = false,
    seenDup2Overwrite' = seenDup2Overwrite,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action actStutter = all {
    fdMap' = fdMap,
    bitmap' = bitmap,
    fdFlags' = fdFlags,
    privRef' = privRef,
    privAlive' = privAlive,
    uafDetected' = uafDetected,
    leakDetected' = leakDetected,
    dup2WrongTarget' = dup2WrongTarget,
    cloexecStuck' = cloexecStuck,
    allocEnabled' = allocEnabled,
    seenDup2Overwrite' = seenDup2Overwrite,
    negRejectSeen' = negRejectSeen,
    negDomainOk' = negDomainOk,
  }

  action negInvalidOrClosedFdRw = {
    nondet fd = oneOf(Set(-1, 0, 1, 2, 3, 4))
    val isBadFd = if (FD_IDS.contains(fd)) fdMap.get(fd) == -1 else true
    all {
      isBadFd,
      fdMap' = fdMap,
      bitmap' = bitmap,
      fdFlags' = fdFlags,
      privRef' = privRef,
      privAlive' = privAlive,
      uafDetected' = uafDetected,
      leakDetected' = leakDetected,
      dup2WrongTarget' = dup2WrongTarget,
      cloexecStuck' = cloexecStuck,
      allocEnabled' = allocEnabled,
      seenDup2Overwrite' = seenDup2Overwrite,
      negRejectSeen' = true,
      negDomainOk' = (negDomainOk and isBadFd),
    }
  }

  action step = any {
    actOpen,
    actDupMin,
    actDup2,
    actSetFdFlags,
    actClose,
    actStopAlloc,
    negInvalidOrClosedFdRw,
    actStutter,
  }

  val invBitmapSync =
    bitmap == FD_IDS.filter(fd => fdMap.get(fd) != -1)

  val invRefExact =
    PRIV_IDS.forall(p => privRef.get(p) == FD_IDS.filter(fd => fdMap.get(fd) == p).size())

  val invAliveMatch =
    PRIV_IDS.forall(p => privAlive.get(p) == (privRef.get(p) > 0))

  val invFdAll =
    invBitmapSync
      and invRefExact
      and invAliveMatch
      and not(uafDetected)
      and not(leakDetected)
      and not(dup2WrongTarget)
      and not(cloexecStuck)
      and negDomainOk

  val noWitnessDup2Overwrite = not(seenDup2Overwrite)

  temporal propFdDrain =
    actClose.weakFair(fdVars) implies
      always(not(allocEnabled) implies eventually(
        bitmap == Set() and PRIV_IDS.forall(p => not(privAlive.get(p)))
      ))
}

module vsf_linux_pipe_core {
  const MODE: str

  pure val PIPE_CAP: int = 2

  var rxOpen: bool
  var txOpen: bool
  var bufLen: int
  var owner: str
  var rxStickyPollin: bool
  var rxPollin: bool
  var txPollout: bool
  var doubleFree: bool
  var epipeViolation: bool
  var eofViolation: bool
  var seenEpipe: bool
  var seenEof: bool

  val pipeVars = (
    rxOpen, txOpen, bufLen, owner,
    rxStickyPollin, rxPollin, txPollout,
    doubleFree, epipeViolation, eofViolation,
    seenEpipe, seenEof
  )

  action init = all {
    rxOpen' = true,
    txOpen' = true,
    bufLen' = 0,
    owner' = "rx",
    rxStickyPollin' = false,
    rxPollin' = false,
    txPollout' = true,
    doubleFree' = false,
    epipeViolation' = false,
    eofViolation' = false,
    seenEpipe' = false,
    seenEof' = false,
  }

  action actWrite = all {
    txOpen,
    if (not(rxOpen)) {
      if (MODE == "write_no_epipe") {
        all {
          rxOpen' = rxOpen,
          txOpen' = txOpen,
          bufLen' = if (bufLen < PIPE_CAP) bufLen + 1 else bufLen,
          owner' = owner,
          rxStickyPollin' = rxStickyPollin,
          rxPollin' = rxPollin,
          txPollout' = txPollout,
          doubleFree' = doubleFree,
          epipeViolation' = true,
          eofViolation' = eofViolation,
          seenEpipe' = seenEpipe,
          seenEof' = seenEof,
        }
      } else {
        all {
          rxOpen' = rxOpen,
          txOpen' = txOpen,
          bufLen' = bufLen,
          owner' = owner,
          rxStickyPollin' = rxStickyPollin,
          rxPollin' = rxPollin,
          txPollout' = txPollout,
          doubleFree' = doubleFree,
          epipeViolation' = epipeViolation,
          eofViolation' = eofViolation,
          seenEpipe' = true,
          seenEof' = seenEof,
        }
      }
    } else all {
      bufLen < PIPE_CAP,
      rxOpen' = rxOpen,
      txOpen' = txOpen,
      bufLen' = bufLen + 1,
      owner' = owner,
      rxStickyPollin' = rxStickyPollin,
      rxPollin' = true,
      txPollout' = (bufLen + 1 < PIPE_CAP),
      doubleFree' = doubleFree,
      epipeViolation' = epipeViolation,
      eofViolation' = eofViolation,
      seenEpipe' = seenEpipe,
      seenEof' = seenEof,
    },
  }

  action actRead = all {
    rxOpen,
    if (bufLen > 0) {
      all {
        rxOpen' = rxOpen,
        txOpen' = txOpen,
        bufLen' = bufLen - 1,
        owner' = owner,
        rxStickyPollin' = rxStickyPollin,
        rxPollin' = (bufLen - 1 > 0 or rxStickyPollin),
        txPollout' = true,
        doubleFree' = doubleFree,
        epipeViolation' = epipeViolation,
        eofViolation' = eofViolation,
        seenEpipe' = seenEpipe,
        seenEof' = seenEof,
      }
    } else if (not(txOpen)) {
      all {
        rxOpen' = rxOpen,
        txOpen' = txOpen,
        bufLen' = 0,
        owner' = owner,
        rxStickyPollin' = rxStickyPollin,
        rxPollin' = rxStickyPollin,
        txPollout' = txPollout,
        doubleFree' = doubleFree,
        epipeViolation' = epipeViolation,
        eofViolation' = eofViolation,
        seenEpipe' = seenEpipe,
        seenEof' = true,
      }
    } else {
      all {
        rxOpen' = rxOpen,
        txOpen' = txOpen,
        bufLen' = bufLen,
        owner' = owner,
        rxStickyPollin' = rxStickyPollin,
        rxPollin' = rxPollin,
        txPollout' = txPollout,
        doubleFree' = doubleFree,
        epipeViolation' = epipeViolation,
        eofViolation' = eofViolation,
        seenEpipe' = seenEpipe,
        seenEof' = seenEof,
      }
    },
  }

  action actCheckEof = {
    val reportedEof =
      if (MODE == "premature_eof") not(txOpen)
      else (not(txOpen) and bufLen == 0)
    val expectedEof = (not(txOpen) and bufLen == 0)
    all {
      rxOpen,
      rxOpen' = rxOpen,
      txOpen' = txOpen,
      bufLen' = bufLen,
      owner' = owner,
      rxStickyPollin' = rxStickyPollin,
      rxPollin' = rxPollin,
      txPollout' = txPollout,
      doubleFree' = doubleFree,
      epipeViolation' = epipeViolation,
      eofViolation' = (eofViolation or (reportedEof != expectedEof)),
      seenEpipe' = seenEpipe,
      seenEof' = seenEof,
    }
  }

  action actCloseRx = all {
    rxOpen,
    rxOpen' = false,
    txOpen' = txOpen,
    bufLen' = 0,
    owner' =
      if (MODE == "close_no_transfer") "freed"
      else if (txOpen) "tx"
      else "freed",
    rxStickyPollin' = rxStickyPollin,
    rxPollin' = false,
    txPollout' = txPollout,
    doubleFree' = (doubleFree or (MODE == "close_no_transfer" and txOpen)),
    epipeViolation' = epipeViolation,
    eofViolation' = eofViolation,
    seenEpipe' = seenEpipe,
    seenEof' = seenEof,
  }

  action actCloseTx = all {
    txOpen,
    rxOpen' = rxOpen,
    txOpen' = false,
    bufLen' = bufLen,
    owner' = if (owner == "tx") "freed" else owner,
    rxStickyPollin' = if (rxOpen) true else rxStickyPollin,
    rxPollin' = if (rxOpen) true else rxPollin,
    txPollout' = false,
    doubleFree' = doubleFree,
    epipeViolation' = epipeViolation,
    eofViolation' = eofViolation,
    seenEpipe' = seenEpipe,
    seenEof' = seenEof,
  }

  action actStutter = all {
    rxOpen' = rxOpen,
    txOpen' = txOpen,
    bufLen' = bufLen,
    owner' = owner,
    rxStickyPollin' = rxStickyPollin,
    rxPollin' = rxPollin,
    txPollout' = txPollout,
    doubleFree' = doubleFree,
    epipeViolation' = epipeViolation,
    eofViolation' = eofViolation,
    seenEpipe' = seenEpipe,
    seenEof' = seenEof,
  }

  action step = any {
    actWrite,
    actRead,
    actCheckEof,
    actCloseRx,
    actCloseTx,
    actStutter,
  }

  action stepDrain = any {
    actRead,
    actCloseTx,
    actCloseRx,
    actStutter,
  }

  val invPipeAll =
    bufLen >= 0
      and bufLen <= PIPE_CAP
      and ((not(rxOpen) and not(txOpen)) implies (owner == "freed"))
      and ((rxOpen or txOpen) implies (owner != "freed"))
      and ((rxOpen and not(txOpen)) implies (rxStickyPollin and rxPollin))
      and not(doubleFree)
      and not(epipeViolation)
      and not(eofViolation)

  val noWitnessEpipe = not(seenEpipe)
  val noWitnessEof = not(seenEof)

  temporal propPipeDrain =
    (actCloseTx.weakFair(pipeVars) and actCloseRx.weakFair(pipeVars)) implies
      eventually(not(rxOpen) and not(txOpen) and owner == "freed" and bufLen == 0)
}

module vsf_linux_cache_seek_core {
  const MODE: str

  pure val MAX_SIZE: int = 4
  pure val CACHE_CAP: int = 2
  pure val CACHE_THRESH: int = 2

  var fileBytes: int -> int
  var fileSize: int
  var physPos: int
  var cacheSize: int
  var cacheOffset: int
  var cachePos: int
  var cacheBytes: int -> int
  var refBytes: int -> int
  var refSize: int
  var refPos: int
  var dataMismatch: bool
  var posMismatch: bool

  pure def hasCache(cs: int, co: int): bool =
    cs > 0 and co < cs

  pure def logicalPos(cs: int, co: int, cp: int, pp: int): int =
    if (hasCache(cs, co)) cp + co else pp

  action init = all {
    fileBytes' = Map(0 -> 1, 1 -> 2, 2 -> 1, 3 -> 2),
    fileSize' = 3,
    physPos' = 0,
    cacheSize' = 0,
    cacheOffset' = 0,
    cachePos' = 0,
    cacheBytes' = Map(0 -> 0, 1 -> 0),
    refBytes' = Map(0 -> 1, 1 -> 2, 2 -> 1, 3 -> 2),
    refSize' = 3,
    refPos' = 0,
    dataMismatch' = false,
    posMismatch' = false,
  }

  action actReadSmall = {
    val refHasByte = refPos < refSize
    val expectedByte = if (refHasByte) refBytes.get(refPos) else -1
    val nextRefPos = if (refHasByte) refPos + 1 else refPos
    if (hasCache(cacheSize, cacheOffset)) {
      val actualByte = cacheBytes.get(cacheOffset)
      val nextOff = cacheOffset + 1
      all {
        fileBytes' = fileBytes,
        fileSize' = fileSize,
        physPos' = physPos,
        cacheSize' = cacheSize,
        cacheOffset' = nextOff,
        cachePos' = cachePos,
        cacheBytes' = cacheBytes,
        refBytes' = refBytes,
        refSize' = refSize,
        refPos' = nextRefPos,
        dataMismatch' = (dataMismatch or (not(refHasByte) or actualByte != expectedByte)),
        posMismatch' = posMismatch,
      }
    } else {
      val avail = if (fileSize > physPos) fileSize - physPos else 0
      val fill = if (avail >= CACHE_CAP) CACHE_CAP else avail
      if (fill == 0) {
        all {
          fileBytes' = fileBytes,
          fileSize' = fileSize,
          physPos' = physPos,
          cacheSize' = cacheSize,
          cacheOffset' = cacheOffset,
          cachePos' = cachePos,
          cacheBytes' = cacheBytes,
          refBytes' = refBytes,
          refSize' = refSize,
          refPos' = nextRefPos,
          dataMismatch' = (dataMismatch or refHasByte),
          posMismatch' = posMismatch,
        }
      } else {
        val c0 = fileBytes.get(physPos)
        val c1 = if (fill >= 2) fileBytes.get(physPos + 1) else 0
        all {
          fileBytes' = fileBytes,
          fileSize' = fileSize,
          physPos' = physPos + fill,
          cacheSize' = fill,
          cacheOffset' = 1,
          cachePos' = physPos,
          cacheBytes' = Map(0 -> c0, 1 -> c1),
          refBytes' = refBytes,
          refSize' = refSize,
          refPos' = nextRefPos,
          dataMismatch' = (dataMismatch or (not(refHasByte) or c0 != expectedByte)),
          posMismatch' = posMismatch,
        }
      }
    }
  }

  action actWriteOne = {
    nondet newVal = oneOf(Set(1, 2))
    val refWriteOk = refPos < MAX_SIZE
    val nextRefBytes = if (refWriteOk) refBytes.set(refPos, newVal) else refBytes
    val nextRefPos = if (refWriteOk) refPos + 1 else refPos
    val nextRefSize = if (refWriteOk and nextRefPos > refSize) nextRefPos else refSize
    if (MODE == "write_stale_cache") {
      val wPos = physPos
      val wOk = wPos < MAX_SIZE
      all {
        refWriteOk,
        fileBytes' = if (wOk) fileBytes.set(wPos, newVal) else fileBytes,
        fileSize' = if (wOk and wPos + 1 > fileSize) wPos + 1 else fileSize,
        physPos' = if (wOk) wPos + 1 else wPos,
        cacheSize' = cacheSize,
        cacheOffset' = cacheOffset,
        cachePos' = cachePos,
        cacheBytes' = cacheBytes,
        refBytes' = nextRefBytes,
        refSize' = nextRefSize,
        refPos' = nextRefPos,
        dataMismatch' = dataMismatch,
        posMismatch' = posMismatch,
      }
    } else {
      val lPos = logicalPos(cacheSize, cacheOffset, cachePos, physPos)
      val wOk = lPos < MAX_SIZE
      all {
        refWriteOk,
        fileBytes' = if (wOk) fileBytes.set(lPos, newVal) else fileBytes,
        fileSize' = if (wOk and lPos + 1 > fileSize) lPos + 1 else fileSize,
        physPos' = if (wOk) lPos + 1 else lPos,
        cacheSize' = 0,
        cacheOffset' = 0,
        cachePos' = lPos,
        cacheBytes' = cacheBytes,
        refBytes' = nextRefBytes,
        refSize' = nextRefSize,
        refPos' = nextRefPos,
        dataMismatch' = dataMismatch,
        posMismatch' = posMismatch,
      }
    }
  }

  action actLseek = {
    nondet whence = oneOf(Set("SET", "CUR", "END"))
    nondet delta = oneOf(Set(-2, -1, 0, 1, 2, 3))
    val refTarget =
      if (whence == "SET") delta
      else if (whence == "CUR") refPos + delta
      else refSize + delta
    val refValid = (refTarget >= 0 and refTarget <= MAX_SIZE)
    val nextRefPos = if (refValid) refTarget else refPos
    if (whence == "CUR" and hasCache(cacheSize, cacheOffset)) {
      val inCache = (delta + cacheOffset >= 0 and delta + cacheOffset < cacheSize)
      if (inCache) {
        val newOff = cacheOffset + delta
        val retPos = cachePos + newOff
        all {
          fileBytes' = fileBytes,
          fileSize' = fileSize,
          physPos' = physPos,
          cacheSize' = cacheSize,
          cacheOffset' = newOff,
          cachePos' = cachePos,
          cacheBytes' = cacheBytes,
          refBytes' = refBytes,
          refSize' = refSize,
          refPos' = nextRefPos,
          dataMismatch' = dataMismatch,
          posMismatch' = (posMismatch or not(refValid) or retPos != nextRefPos),
        }
      } else {
        val adjDelta =
          if (MODE == "seek_no_cache_adjust") delta
          else delta - (cacheSize - cacheOffset)
        val physTarget = physPos + adjDelta
        val physValid = (physTarget >= 0 and physTarget <= MAX_SIZE)
        all {
          fileBytes' = fileBytes,
          fileSize' = fileSize,
          physPos' = if (physValid) physTarget else physPos,
          cacheSize' = if (physValid) 0 else cacheSize,
          cacheOffset' = if (physValid) 0 else cacheOffset,
          cachePos' = cachePos,
          cacheBytes' = cacheBytes,
          refBytes' = refBytes,
          refSize' = refSize,
          refPos' = nextRefPos,
          dataMismatch' = dataMismatch,
          posMismatch' = (posMismatch or (physValid != refValid) or (physValid and physTarget != nextRefPos)),
        }
      }
    } else {
      val physTarget =
        if (whence == "SET") delta
        else if (whence == "CUR") physPos + delta
        else fileSize + delta
      val physValid = (physTarget >= 0 and physTarget <= MAX_SIZE)
      all {
        fileBytes' = fileBytes,
        fileSize' = fileSize,
        physPos' = if (physValid) physTarget else physPos,
        cacheSize' = if (physValid) 0 else cacheSize,
        cacheOffset' = if (physValid) 0 else cacheOffset,
        cachePos' = cachePos,
        cacheBytes' = cacheBytes,
        refBytes' = refBytes,
        refSize' = refSize,
        refPos' = nextRefPos,
        dataMismatch' = dataMismatch,
        posMismatch' = (posMismatch or (physValid != refValid) or (physValid and physTarget != nextRefPos)),
      }
    }
  }

  action actFtruncate = {
    nondet newSize = oneOf(Set(0, 1, 2, 3))
    val lPos = logicalPos(cacheSize, cacheOffset, cachePos, physPos)
    all {
      fileBytes' = fileBytes,
      fileSize' = newSize,
      physPos' = if (MODE == "trunc_stale_cache") physPos else lPos,
      cacheSize' = if (MODE == "trunc_stale_cache") cacheSize else 0,
      cacheOffset' = if (MODE == "trunc_stale_cache") cacheOffset else 0,
      cachePos' = cachePos,
      cacheBytes' = cacheBytes,
      refBytes' = refBytes,
      refSize' = newSize,
      refPos' = refPos,
      dataMismatch' = dataMismatch,
      posMismatch' = posMismatch,
    }
  }

  action step = any {
    actReadSmall,
    actWriteOne,
    actLseek,
    actFtruncate,
  }

  val invCacheAll =
    not(dataMismatch)
      and not(posMismatch)
      and logicalPos(cacheSize, cacheOffset, cachePos, physPos) == refPos
      and fileSize == refSize
      and cacheOffset >= 0
      and cacheOffset <= cacheSize
      and cacheSize <= CACHE_CAP
}

module vsf_linux_poll_epoll_core {
  const MODE: str

  pure val FDS: Set[int] = Set(0, 1)
  pure val EV_NONE: int = 0
  pure val EV_IN: int = 1
  pure val EV_OUT: int = 2
  pure val EV_BOTH: int = 3

  var fdOpen: int -> bool
  var privEvents: int -> int
  var cb0Owner: int -> str
  var cb0Mask: int -> int
  var cb1Owner: int -> str
  var cb1Mask: int -> int
  var epReg: int -> bool
  var epMask: int -> int
  var epReady: Set[int]
  var epWaitState: str
  var epTrigPtrValid: bool
  var pollState: str
  var pollFd: int
  var pollMask: int
  var epTrigDangling: bool
  var epOutputOverwrite: bool
  var cbStarved: bool
  var cbUafOrLeak: bool
  var epModStaleMask: bool

  val peVars = (
    fdOpen, privEvents, cb0Owner, cb0Mask, cb1Owner, cb1Mask,
    epReg, epMask, epReady, epWaitState, epTrigPtrValid,
    pollState, pollFd, pollMask,
    epTrigDangling, epOutputOverwrite, cbStarved, cbUafOrLeak, epModStaleMask
  )

  pure def maskMatches(ev: int, mask: int): bool =
    ((ev == EV_IN or ev == EV_BOTH) and (mask == EV_IN or mask == EV_BOTH))
      or ((ev == EV_OUT or ev == EV_BOTH) and (mask == EV_OUT or mask == EV_BOTH))

  pure def bitOr(a: int, b: int): int =
    if (a == EV_BOTH or b == EV_BOTH) EV_BOTH
    else if (a == EV_NONE) b
    else if (b == EV_NONE) a
    else if (a == b) a
    else EV_BOTH

  action init = all {
    fdOpen' = Map(0 -> true, 1 -> true),
    privEvents' = Map(0 -> EV_NONE, 1 -> EV_NONE),
    cb0Owner' = Map(0 -> "none", 1 -> "none"),
    cb0Mask' = Map(0 -> EV_NONE, 1 -> EV_NONE),
    cb1Owner' = Map(0 -> "none", 1 -> "none"),
    cb1Mask' = Map(0 -> EV_NONE, 1 -> EV_NONE),
    epReg' = Map(0 -> false, 1 -> false),
    epMask' = Map(0 -> EV_NONE, 1 -> EV_NONE),
    epReady' = Set(),
    epWaitState' = "IDLE",
    epTrigPtrValid' = false,
    pollState' = "IDLE",
    pollFd' = -1,
    pollMask' = EV_NONE,
    epTrigDangling' = false,
    epOutputOverwrite' = false,
    cbStarved' = false,
    cbUafOrLeak' = false,
    epModStaleMask' = false,
  }

  action actEpollAdd = {
    nondet fd = oneOf(FDS)
    nondet mask = oneOf(Set(EV_IN, EV_OUT))
    val slot0Free = cb0Owner.get(fd) == "none"
    val slot1Free = cb1Owner.get(fd) == "none"
    val immediate = maskMatches(privEvents.get(fd), mask)
    all {
      fdOpen.get(fd),
      not(epReg.get(fd)),
      slot0Free or slot1Free,
      fdOpen' = fdOpen,
      privEvents' = privEvents,
      cb0Owner' = if (slot0Free) cb0Owner.set(fd, "epoll") else cb0Owner,
      cb0Mask' = if (slot0Free) cb0Mask.set(fd, mask) else cb0Mask,
      cb1Owner' = if (not(slot0Free)) cb1Owner.set(fd, "epoll") else cb1Owner,
      cb1Mask' = if (not(slot0Free)) cb1Mask.set(fd, mask) else cb1Mask,
      epReg' = epReg.set(fd, true),
      epMask' = epMask.set(fd, mask),
      epReady' = if (immediate) epReady.union(Set(fd)) else epReady,
      epWaitState' = if (immediate and epWaitState == "WAIT") "IDLE" else epWaitState,
      epTrigPtrValid' = if (immediate and epWaitState == "WAIT") false else epTrigPtrValid,
      pollState' = pollState,
      pollFd' = pollFd,
      pollMask' = pollMask,
      epTrigDangling' = (epTrigDangling or (immediate and epTrigPtrValid and epWaitState == "IDLE")),
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = cbStarved,
      cbUafOrLeak' = cbUafOrLeak,
      epModStaleMask' = epModStaleMask,
    }
  }

  action actEpollMod = {
    nondet fd = oneOf(FDS)
    nondet mask = oneOf(Set(EV_IN, EV_OUT))
    val inSlot0 = cb0Owner.get(fd) == "epoll"
    val inSlot1 = cb1Owner.get(fd) == "epoll"
    val nextCb0Mask = if (inSlot0 and MODE != "epoll_mod_stale_cb") cb0Mask.set(fd, mask) else cb0Mask
    val nextCb1Mask = if (inSlot1 and MODE != "epoll_mod_stale_cb") cb1Mask.set(fd, mask) else cb1Mask
    val stale =
      (inSlot0 and nextCb0Mask.get(fd) != mask)
        or (inSlot1 and nextCb1Mask.get(fd) != mask)
    val immediate = maskMatches(privEvents.get(fd), mask)
    all {
      fdOpen.get(fd),
      epReg.get(fd),
      mask != epMask.get(fd),
      fdOpen' = fdOpen,
      privEvents' = privEvents,
      cb0Owner' = cb0Owner,
      cb0Mask' = nextCb0Mask,
      cb1Owner' = cb1Owner,
      cb1Mask' = nextCb1Mask,
      epReg' = epReg,
      epMask' = epMask.set(fd, mask),
      epReady' = if (immediate) epReady.union(Set(fd)) else epReady,
      epWaitState' = if (immediate and epWaitState == "WAIT") "IDLE" else epWaitState,
      epTrigPtrValid' = if (immediate and epWaitState == "WAIT") false else epTrigPtrValid,
      pollState' = pollState,
      pollFd' = pollFd,
      pollMask' = pollMask,
      epTrigDangling' = (epTrigDangling or (immediate and epTrigPtrValid and epWaitState == "IDLE")),
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = cbStarved,
      cbUafOrLeak' = cbUafOrLeak,
      epModStaleMask' = (epModStaleMask or stale),
    }
  }

  action actEpollDel = {
    nondet fd = oneOf(FDS)
    val inSlot0 = cb0Owner.get(fd) == "epoll"
    val inSlot1 = cb1Owner.get(fd) == "epoll"
    all {
      epReg.get(fd),
      fdOpen' = fdOpen,
      privEvents' = privEvents,
      cb0Owner' = if (inSlot0) cb0Owner.set(fd, "none") else cb0Owner,
      cb0Mask' = if (inSlot0) cb0Mask.set(fd, EV_NONE) else cb0Mask,
      cb1Owner' = if (inSlot1) cb1Owner.set(fd, "none") else cb1Owner,
      cb1Mask' = if (inSlot1) cb1Mask.set(fd, EV_NONE) else cb1Mask,
      epReg' = epReg.set(fd, false),
      epMask' = epMask.set(fd, EV_NONE),
      epReady' = epReady.exclude(Set(fd)),
      epWaitState' = epWaitState,
      epTrigPtrValid' = epTrigPtrValid,
      pollState' = pollState,
      pollFd' = pollFd,
      pollMask' = pollMask,
      epTrigDangling' = epTrigDangling,
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = cbStarved,
      cbUafOrLeak' = cbUafOrLeak,
      epModStaleMask' = epModStaleMask,
    }
  }

  action actEpollWait = all {
    epWaitState == "IDLE",
    if (epReady.size() > 0) {
      all {
        fdOpen' = fdOpen,
        privEvents' = privEvents,
        cb0Owner' = cb0Owner,
        cb0Mask' = cb0Mask,
        cb1Owner' = cb1Owner,
        cb1Mask' = cb1Mask,
        epReg' = epReg,
        epMask' = epMask,
        epReady' = Set(),
        epWaitState' = "IDLE",
        epTrigPtrValid' = epTrigPtrValid,
        pollState' = pollState,
        pollFd' = pollFd,
        pollMask' = pollMask,
        epTrigDangling' = epTrigDangling,
        epOutputOverwrite' = (epOutputOverwrite or (MODE == "epoll_overwrite_slot0" and epReady.size() > 1)),
        cbStarved' = cbStarved,
        cbUafOrLeak' = cbUafOrLeak,
        epModStaleMask' = epModStaleMask,
      }
    } else {
      all {
        fdOpen' = fdOpen,
        privEvents' = privEvents,
        cb0Owner' = cb0Owner,
        cb0Mask' = cb0Mask,
        cb1Owner' = cb1Owner,
        cb1Mask' = cb1Mask,
        epReg' = epReg,
        epMask' = epMask,
        epReady' = epReady,
        epWaitState' = "WAIT",
        epTrigPtrValid' = true,
        pollState' = pollState,
        pollFd' = pollFd,
        pollMask' = pollMask,
        epTrigDangling' = epTrigDangling,
        epOutputOverwrite' = epOutputOverwrite,
        cbStarved' = cbStarved,
        cbUafOrLeak' = cbUafOrLeak,
        epModStaleMask' = epModStaleMask,
      }
    },
  }

  action actEpollTimeout = all {
    epWaitState == "WAIT",
    fdOpen' = fdOpen,
    privEvents' = privEvents,
    cb0Owner' = cb0Owner,
    cb0Mask' = cb0Mask,
    cb1Owner' = cb1Owner,
    cb1Mask' = cb1Mask,
    epReg' = epReg,
    epMask' = epMask,
    epReady' = epReady,
    epWaitState' = "IDLE",
    epTrigPtrValid' = (MODE == "epoll_timeout_dangling_trig"),
    pollState' = pollState,
    pollFd' = pollFd,
    pollMask' = pollMask,
    epTrigDangling' = epTrigDangling,
    epOutputOverwrite' = epOutputOverwrite,
    cbStarved' = cbStarved,
    cbUafOrLeak' = cbUafOrLeak,
    epModStaleMask' = epModStaleMask,
  }

  action actPollStart = {
    nondet fd = oneOf(FDS)
    nondet mask = oneOf(Set(EV_IN, EV_OUT))
    val slot0Free = cb0Owner.get(fd) == "none"
    val slot1Free = cb1Owner.get(fd) == "none"
    all {
      pollState == "IDLE",
      fdOpen.get(fd),
      not(maskMatches(privEvents.get(fd), mask)),
      slot0Free or slot1Free,
      fdOpen' = fdOpen,
      privEvents' = privEvents,
      cb0Owner' = if (slot0Free) cb0Owner.set(fd, "poll") else cb0Owner,
      cb0Mask' = if (slot0Free) cb0Mask.set(fd, mask) else cb0Mask,
      cb1Owner' = if (not(slot0Free)) cb1Owner.set(fd, "poll") else cb1Owner,
      cb1Mask' = if (not(slot0Free)) cb1Mask.set(fd, mask) else cb1Mask,
      epReg' = epReg,
      epMask' = epMask,
      epReady' = epReady,
      epWaitState' = epWaitState,
      epTrigPtrValid' = epTrigPtrValid,
      pollState' = "WAIT",
      pollFd' = fd,
      pollMask' = mask,
      epTrigDangling' = epTrigDangling,
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = cbStarved,
      cbUafOrLeak' = cbUafOrLeak,
      epModStaleMask' = epModStaleMask,
    }
  }

  action actPollFinish = {
    val fd = pollFd
    val closedDuringWait = not(fdOpen.get(fd))
    val inSlot0 = cb0Owner.get(fd) == "poll"
    val inSlot1 = cb1Owner.get(fd) == "poll"
    val leaked = (MODE == "poll_close_race" and closedDuringWait)
    all {
      pollState == "WAIT",
      fdOpen' = fdOpen,
      privEvents' = privEvents,
      cb0Owner' = if (inSlot0 and not(leaked)) cb0Owner.set(fd, "none") else cb0Owner,
      cb0Mask' = if (inSlot0 and not(leaked)) cb0Mask.set(fd, EV_NONE) else cb0Mask,
      cb1Owner' = if (inSlot1 and not(leaked)) cb1Owner.set(fd, "none") else cb1Owner,
      cb1Mask' = if (inSlot1 and not(leaked)) cb1Mask.set(fd, EV_NONE) else cb1Mask,
      epReg' = epReg,
      epMask' = epMask,
      epReady' = epReady,
      epWaitState' = epWaitState,
      epTrigPtrValid' = epTrigPtrValid,
      pollState' = "IDLE",
      pollFd' = -1,
      pollMask' = EV_NONE,
      epTrigDangling' = epTrigDangling,
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = cbStarved,
      cbUafOrLeak' = (cbUafOrLeak or leaked),
      epModStaleMask' = epModStaleMask,
    }
  }

  action actSetEvent = {
    nondet fd = oneOf(FDS)
    nondet ev = oneOf(Set(EV_IN, EV_OUT))
    val nextEv = bitOr(privEvents.get(fd), ev)
    val match0 = cb0Owner.get(fd) != "none" and maskMatches(nextEv, cb0Mask.get(fd))
    val match1 = cb1Owner.get(fd) != "none" and maskMatches(nextEv, cb1Mask.get(fd))
    val starved = (MODE == "set_events_else_if" and match0 and match1)
    val epNotified =
      (match0 and cb0Owner.get(fd) == "epoll")
        or (not(starved) and match1 and cb1Owner.get(fd) == "epoll")
    val pollNotified =
      (match0 and cb0Owner.get(fd) == "poll")
        or (not(starved) and match1 and cb1Owner.get(fd) == "poll")
    all {
      fdOpen.get(fd),
      fdOpen' = fdOpen,
      privEvents' = privEvents.set(fd, nextEv),
      cb0Owner' = cb0Owner,
      cb0Mask' = cb0Mask,
      cb1Owner' = cb1Owner,
      cb1Mask' = cb1Mask,
      epReg' = epReg,
      epMask' = epMask,
      epReady' = if (epNotified) epReady.union(Set(fd)) else epReady,
      epWaitState' = if (epNotified and epWaitState == "WAIT") "IDLE" else epWaitState,
      epTrigPtrValid' = if (epNotified and epWaitState == "WAIT") false else epTrigPtrValid,
      pollState' = if (pollNotified and pollState == "WAIT" and pollFd == fd) "IDLE" else pollState,
      pollFd' = if (pollNotified and pollState == "WAIT" and pollFd == fd) -1 else pollFd,
      pollMask' = if (pollNotified and pollState == "WAIT" and pollFd == fd) EV_NONE else pollMask,
      epTrigDangling' = (epTrigDangling or (epNotified and epTrigPtrValid and epWaitState == "IDLE")),
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = (cbStarved or starved),
      cbUafOrLeak' = cbUafOrLeak,
      epModStaleMask' = epModStaleMask,
    }
  }

  action actConcurrentClose = {
    nondet fd = oneOf(FDS)
    all {
      fdOpen.get(fd),
      fdOpen' = fdOpen.set(fd, false),
      privEvents' = privEvents,
      cb0Owner' = cb0Owner,
      cb0Mask' = cb0Mask,
      cb1Owner' = cb1Owner,
      cb1Mask' = cb1Mask,
      epReg' = epReg,
      epMask' = epMask,
      epReady' = epReady,
      epWaitState' = epWaitState,
      epTrigPtrValid' = epTrigPtrValid,
      pollState' = pollState,
      pollFd' = pollFd,
      pollMask' = pollMask,
      epTrigDangling' = epTrigDangling,
      epOutputOverwrite' = epOutputOverwrite,
      cbStarved' = cbStarved,
      cbUafOrLeak' = cbUafOrLeak,
      epModStaleMask' = epModStaleMask,
    }
  }

  action actStutter = all {
    fdOpen' = fdOpen,
    privEvents' = privEvents,
    cb0Owner' = cb0Owner,
    cb0Mask' = cb0Mask,
    cb1Owner' = cb1Owner,
    cb1Mask' = cb1Mask,
    epReg' = epReg,
    epMask' = epMask,
    epReady' = epReady,
    epWaitState' = epWaitState,
    epTrigPtrValid' = epTrigPtrValid,
    pollState' = pollState,
    pollFd' = pollFd,
    pollMask' = pollMask,
    epTrigDangling' = epTrigDangling,
    epOutputOverwrite' = epOutputOverwrite,
    cbStarved' = cbStarved,
    cbUafOrLeak' = cbUafOrLeak,
    epModStaleMask' = epModStaleMask,
  }

  action step = any {
    actEpollAdd,
    actEpollMod,
    actEpollDel,
    actEpollWait,
    actEpollTimeout,
    actPollStart,
    actPollFinish,
    actSetEvent,
    actConcurrentClose,
    actStutter,
  }

  action initEpollReady = all {
    fdOpen' = Map(0 -> true, 1 -> true),
    privEvents' = Map(0 -> EV_IN, 1 -> EV_OUT),
    cb0Owner' = Map(0 -> "epoll", 1 -> "epoll"),
    cb0Mask' = Map(0 -> EV_IN, 1 -> EV_OUT),
    cb1Owner' = Map(0 -> "none", 1 -> "none"),
    cb1Mask' = Map(0 -> EV_NONE, 1 -> EV_NONE),
    epReg' = Map(0 -> true, 1 -> true),
    epMask' = Map(0 -> EV_IN, 1 -> EV_OUT),
    epReady' = Set(0, 1),
    epWaitState' = "IDLE",
    epTrigPtrValid' = false,
    pollState' = "IDLE",
    pollFd' = -1,
    pollMask' = EV_NONE,
    epTrigDangling' = false,
    epOutputOverwrite' = false,
    cbStarved' = false,
    cbUafOrLeak' = false,
    epModStaleMask' = false,
  }

  action stepEpollDrain = any {
    actEpollWait,
    actEpollTimeout,
    actStutter,
  }

  val invPollEpollAll =
    not(epTrigDangling)
      and not(epOutputOverwrite)
      and not(cbStarved)
      and not(cbUafOrLeak)
      and not(epModStaleMask)

  temporal propEpollDrain =
    (actEpollWait.weakFair(peVars) and actEpollTimeout.weakFair(peVars)) implies
      eventually(epReady == Set() and epWaitState == "IDLE")
}

module vsf_linux_fd {
  import vsf_linux_fd_core(MODE = "clean").*
}

module vsf_linux_fd_mut_dup2_self_uaf {
  import vsf_linux_fd_core(MODE = "dup2_self_uaf").*
}

module vsf_linux_fd_mut_f_dupfd_clobber {
  import vsf_linux_fd_core(MODE = "f_dupfd_clobber").*
}

module vsf_linux_fd_mut_setfd_or_only {
  import vsf_linux_fd_core(MODE = "setfd_or_only").*
}

module vsf_linux_fd_mut_leak_on_close {
  import vsf_linux_fd_core(MODE = "leak_on_close").*
}

module vsf_linux_pipe {
  import vsf_linux_pipe_core(MODE = "clean").*
}

module vsf_linux_pipe_mut_write_no_epipe {
  import vsf_linux_pipe_core(MODE = "write_no_epipe").*
}

module vsf_linux_pipe_mut_premature_eof {
  import vsf_linux_pipe_core(MODE = "premature_eof").*
}

module vsf_linux_pipe_mut_close_no_transfer {
  import vsf_linux_pipe_core(MODE = "close_no_transfer").*
}

module vsf_linux_cache_seek {
  import vsf_linux_cache_seek_core(MODE = "clean").*
}

module vsf_linux_cache_seek_mut_write_stale {
  import vsf_linux_cache_seek_core(MODE = "write_stale_cache").*
}

module vsf_linux_cache_seek_mut_seek_no_adj {
  import vsf_linux_cache_seek_core(MODE = "seek_no_cache_adjust").*
}

module vsf_linux_cache_seek_mut_trunc_stale {
  import vsf_linux_cache_seek_core(MODE = "trunc_stale_cache").*
}

module vsf_linux_poll_epoll {
  import vsf_linux_poll_epoll_core(MODE = "clean").*
}

module vsf_linux_poll_epoll_mut_set_events_else_if {
  import vsf_linux_poll_epoll_core(MODE = "set_events_else_if").*
}

module vsf_linux_poll_epoll_mut_epoll_mod_stale_cb {
  import vsf_linux_poll_epoll_core(MODE = "epoll_mod_stale_cb").*
}

module vsf_linux_poll_epoll_mut_epoll_overwrite_slot0 {
  import vsf_linux_poll_epoll_core(MODE = "epoll_overwrite_slot0").*
}

module vsf_linux_poll_epoll_mut_epoll_timeout_dangling {
  import vsf_linux_poll_epoll_core(MODE = "epoll_timeout_dangling_trig").*
}

module vsf_linux_poll_epoll_mut_poll_close_race {
  import vsf_linux_poll_epoll_core(MODE = "poll_close_race").*
}

module vsf_linux_eventfd_core {
  const MODE: str

  pure val MAX_COUNT: int = 4

  var counter: int
  var efdSem: bool
  var privNonblock: bool
  var privSharedPolluted: bool
  var fdCloexec: bool
  var pollin: bool
  var semViolation: bool
  var flagsViolation: bool
  var pollinViolation: bool

  action init = {
    nondet initCnt = oneOf(Set(0, 1, 2))
    nondet initSem = oneOf(Set(false, true))
    nondet initNb = oneOf(Set(false, true))
    nondet initCloexec = oneOf(Set(false, true))
    val badFlags = (MODE == "flags_clobber")
    val semFlag = if (badFlags) false else initSem
    val cloexecFlag = if (badFlags) false else initCloexec
    val polluted = (badFlags and (initSem or initCloexec))
    val initPollin = if (badFlags) false else (initCnt > 0)
    all {
      counter' = initCnt,
      efdSem' = semFlag,
      privNonblock' = initNb,
      privSharedPolluted' = polluted,
      fdCloexec' = cloexecFlag,
      pollin' = initPollin,
      semViolation' = (initSem and not(semFlag)),
      flagsViolation' = (polluted or (initCloexec and not(cloexecFlag))),
      pollinViolation' = ((initCnt > 0) and not(initPollin)),
    }
  }

  action actWrite = {
    nondet addVal = oneOf(Set(1, 2))
    val nextCnt = if (counter + addVal > MAX_COUNT) MAX_COUNT else counter + addVal
    all {
      counter < MAX_COUNT,
      counter' = nextCnt,
      efdSem' = efdSem,
      privNonblock' = privNonblock,
      privSharedPolluted' = privSharedPolluted,
      fdCloexec' = fdCloexec,
      pollin' = true,
      semViolation' = semViolation,
      flagsViolation' = flagsViolation,
      pollinViolation' = pollinViolation,
    }
  }

  action actRead = all {
    counter > 0,
    val fullDrainBug = (MODE == "sem_full_drain")
    val nextCnt = if (efdSem and not(fullDrainBug)) counter - 1 else 0
    val nextPollin = if (fullDrainBug) false else (nextCnt > 0)
    all {
      counter' = nextCnt,
      efdSem' = efdSem,
      privNonblock' = privNonblock,
      privSharedPolluted' = privSharedPolluted,
      fdCloexec' = fdCloexec,
      pollin' = nextPollin,
      semViolation' = (semViolation or (efdSem and nextCnt != counter - 1)),
      flagsViolation' = flagsViolation,
      pollinViolation' = (pollinViolation or ((nextCnt > 0) != nextPollin)),
    }
  }

  action step = any {
    actWrite,
    actRead,
  }

  val invEventfdAll =
    counter >= 0
      and counter <= MAX_COUNT
      and not(privSharedPolluted)
      and not(semViolation)
      and not(flagsViolation)
      and not(pollinViolation)
      and (pollin == (counter > 0))
}

module vsf_linux_eventfd {
  import vsf_linux_eventfd_core(MODE = "clean").*
}

module vsf_linux_eventfd_mut_sem_full_drain {
  import vsf_linux_eventfd_core(MODE = "sem_full_drain").*
}

module vsf_linux_eventfd_mut_flags_clobber {
  import vsf_linux_eventfd_core(MODE = "flags_clobber").*
}
