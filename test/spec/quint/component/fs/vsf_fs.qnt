// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_fs_mut_mount_fail_union_corrupt", "vsf_fs_mut_open_frame_ref_leak", "vsf_fs_mut_write_realloc_oom_leak", "vsf_fs_mut_unmount_while_open", "vsf_fs_mut_mounted_err_swallow", "vsf_fs_mut_open_no_lock"], "entries": [{"id": "vsf_fs_base", "main": "vsf_fs", "expect": "pass", "invariants": ["invAll"], "source": "vsf_fs"}, {"id": "vsf_fs_mut_double_unlink_uaf", "main": "vsf_fs_mut_double_unlink_uaf", "expect": "violation", "invariants": ["invAll"], "source": "vsf_fs"}]}
module vsf_fs_core {
  const MODE: str

  pure val MAX_SIZE = 2
  pure val ZERO_DATA = [0, 0]
  pure val DATA_VALS = Set(1, 2)

  type FsState = {
    mpState: str,
    mpHasSubfsData: bool,
    mpRef: int,
    fileExists: bool,
    fileAllocated: bool,
    fileToUnlink: bool,
    fileRef: int,
    openHandles: int,
    fileSize: int,
    filePos: int,
    fileData: List[int],
    refData: List[int],
    heapLive: int,
    openLockOwner: int,
    worker1: str,
    worker2: str,
    lastOp: str,
    lastRet: int,
    uafError: bool,
    unionCorruptError: bool,
    unmountBusyError: bool,
    refLeakError: bool,
    reallocLeakError: bool,
    lockLeakError: bool,
    errSwallowError: bool,
  }

  var fs: FsState
  val vars = fs

  pure def writeByte(buf: List[int], idx: int, v: int): List[int] =
    range(0, MAX_SIZE).foldl([], (acc, i) =>
      acc.append(if (i == idx) v else buf[i]))

  pure def truncData(buf: List[int], newSz: int): List[int] =
    range(0, MAX_SIZE).foldl([], (acc, i) =>
      acc.append(if (i < newSz) buf[i] else 0))

  action init = {
    fs' = {
      mpState: "dir",
      mpHasSubfsData: false,
      mpRef: 1,
      fileExists: false,
      fileAllocated: false,
      fileToUnlink: false,
      fileRef: 0,
      openHandles: 0,
      fileSize: 0,
      filePos: 0,
      fileData: ZERO_DATA,
      refData: ZERO_DATA,
      heapLive: 0,
      openLockOwner: 0,
      worker1: "idle",
      worker2: "idle",
      lastOp: "none",
      lastRet: 0,
      uafError: false,
      unionCorruptError: false,
      unmountBusyError: false,
      refLeakError: false,
      reallocLeakError: false,
      lockLeakError: false,
      errSwallowError: false,
    }
  }

  action vfsMountReq = {
    nondet frameOk = oneOf(Bool)
    all {
      fs.mpState == "dir",
      not(fs.fileAllocated),
      fs.openHandles == 0,
      fs.worker1 == "idle",
      fs.worker2 == "idle",
      if (frameOk) {
        fs' = {
          ...fs,
          mpState: "mounting",
          mpHasSubfsData: true,
          lastOp: "mount_req",
          lastRet: 0,
        }
      } else {
        val leaveCorrupt = (MODE == "mount_fail_union_corrupt")
        fs' = {
          ...fs,
          mpState: "dir",
          mpHasSubfsData: leaveCorrupt,
          unionCorruptError: fs.unionCorruptError or leaveCorrupt,
          lastOp: "mount_frame_fail",
          lastRet: -1,
        }
      }
    }
  }

  action vfsMountDone = {
    nondet subfsOk = oneOf(Bool)
    all {
      fs.mpState == "mounting",
      if (subfsOk) {
        fs' = {
          ...fs,
          mpState: "mounted",
          mpHasSubfsData: true,
          lastOp: "mount_ok",
          lastRet: 0,
        }
      } else {
        fs' = {
          ...fs,
          mpState: "dir",
          mpHasSubfsData: false,
          lastOp: "mount_fail",
          lastRet: -1,
        }
      }
    }
  }

  action vfsUnmountReq = {
    val busy = fs.openHandles > 0
    val allowBusy = (MODE == "unmount_while_open")
    all {
      fs.mpState == "mounted",
      fs.worker1 == "idle",
      fs.worker2 == "idle",
      if (busy and not(allowBusy)) {
        fs' = {
          ...fs,
          lastOp: "unmount_busy_reject",
          lastRet: -1,
        }
      } else {
        fs' = {
          ...fs,
          mpState: "unmounting",
          unmountBusyError: fs.unmountBusyError or busy,
          lastOp: "unmount_req",
          lastRet: 0,
        }
      }
    }
  }

  action vfsUnmountDone = {
    nondet subfsOk = oneOf(Bool)
    val swallow = (not(subfsOk)) and (MODE == "mounted_err_swallow")
    all {
      fs.mpState == "unmounting",
      fs' = {
        ...fs,
        mpState: "dir",
        mpHasSubfsData: false,
        lastOp: if (subfsOk) "unmount_ok" else "unmount_err",
        lastRet: if (subfsOk or swallow) 0 else -1,
        errSwallowError: fs.errSwallowError or swallow,
      },
    }
  }

  action vfsCreateFile = all {
    fs.mpState == "dir",
    not(fs.fileAllocated),
    fs.worker1 == "idle",
    fs.worker2 == "idle",
    fs' = {
      ...fs,
      fileExists: true,
      fileAllocated: true,
      fileToUnlink: false,
      fileRef: 1,
      openHandles: 0,
      fileSize: 0,
      filePos: 0,
      fileData: ZERO_DATA,
      refData: ZERO_DATA,
      heapLive: 1,
      lastOp: "create_ok",
      lastRet: 0,
    },
  }

  action vfsOpenStart = {
    nondet wid = oneOf(Set(1, 2))
    nondet frameOk = oneOf(Bool)
    val isIdle = if (wid == 1) fs.worker1 == "idle" else fs.worker2 == "idle"
    val canAcquire = (fs.openLockOwner == 0) or (MODE == "open_no_lock")
    val nextWState = if (canAcquire) "holding" else "waiting"
    val leakRef = (not(frameOk)) and (MODE == "open_frame_ref_leak")
    all {
      isIdle,
      fs.mpState == "dir" or fs.mpState == "mounted",
      fs.openHandles < 2,
      if (not(frameOk)) {
        fs' = {
          ...fs,
          mpRef: if (leakRef) fs.mpRef + 1 else fs.mpRef,
          refLeakError: fs.refLeakError or leakRef,
          lastOp: "open_frame_fail",
          lastRet: -1,
        }
      } else {
        fs' = {
          ...fs,
          mpRef: fs.mpRef + 1,
          openLockOwner: if (canAcquire) wid else fs.openLockOwner,
          worker1: if (wid == 1) nextWState else fs.worker1,
          worker2: if (wid == 2) nextWState else fs.worker2,
          lastOp: if (canAcquire) "open_lock_got" else "open_lock_wait",
          lastRet: 0,
        }
      }
    }
  }

  action vfsOpenFinish = {
    nondet wid = oneOf(Set(1, 2))
    nondet pathKind = oneOf(Set("valid", "missing", "bad_div"))
    val isHolder = if (wid == 1) fs.worker1 == "holding" else fs.worker2 == "holding"
    val otherWaiting = if (wid == 1) fs.worker2 == "waiting" else fs.worker1 == "waiting"
    val otherWid = if (wid == 1) 2 else 1
    val nextLockOwner = if (otherWaiting) otherWid else 0
    val nextW1 =
      if (wid == 1) "idle"
      else if (fs.worker1 == "waiting" and nextLockOwner == 1) "holding"
      else fs.worker1
    val nextW2 =
      if (wid == 2) "idle"
      else if (fs.worker2 == "waiting" and nextLockOwner == 2) "holding"
      else fs.worker2
    val canOpenFile =
      (pathKind == "valid") and
      ((fs.mpState == "dir" and fs.fileExists and not(fs.fileToUnlink)) or (fs.mpState == "mounted")) and
      (fs.openHandles < 2)
    all {
      isHolder,
      if (canOpenFile) {
        fs' = {
          ...fs,
          fileRef: if (fs.mpState == "dir") fs.fileRef + 1 else fs.fileRef,
          openHandles: fs.openHandles + 1,
          openLockOwner: nextLockOwner,
          worker1: nextW1,
          worker2: nextW2,
          lastOp: "open_ok",
          lastRet: 0,
        }
      } else {
        fs' = {
          ...fs,
          mpRef: if (fs.mpRef > 1) fs.mpRef - 1 else fs.mpRef,
          openLockOwner: nextLockOwner,
          worker1: nextW1,
          worker2: nextW2,
          lastOp: if (pathKind == "bad_div") "open_bad_path" else "open_fail_cleanup",
          lastRet: -1,
        }
      }
    }
  }

  action vfsCloseHandle = all {
    fs.openHandles > 0,
    if (fs.mpState == "mounted") {
      fs' = {
        ...fs,
        mpRef: if (fs.mpRef > 1) fs.mpRef - 1 else fs.mpRef,
        openHandles: fs.openHandles - 1,
        lastOp: "close_mounted",
        lastRet: 0,
      }
    } else {
      val nextRef = if (fs.fileRef > 0) fs.fileRef - 1 else 0
      val nextHandles = fs.openHandles - 1
      val shouldFree = (nextRef == 0) and fs.fileToUnlink
      fs' = {
        ...fs,
        mpRef: if (fs.mpRef > 1) fs.mpRef - 1 else fs.mpRef,
        fileRef: nextRef,
        openHandles: nextHandles,
        fileExists: if (shouldFree) false else fs.fileExists,
        fileAllocated: if (shouldFree) false else fs.fileAllocated,
        fileToUnlink: if (shouldFree) false else fs.fileToUnlink,
        fileSize: if (shouldFree) 0 else fs.fileSize,
        filePos: if (shouldFree) 0 else fs.filePos,
        fileData: if (shouldFree) ZERO_DATA else fs.fileData,
        refData: if (shouldFree) ZERO_DATA else fs.refData,
        heapLive: if (shouldFree) 0 else fs.heapLive,
        lastOp: if (shouldFree) "close_deferred_free" else "close_ok",
        lastRet: 0,
      }
    }
  }

  action vfsUnlinkFile = all {
    fs.mpState == "dir",
    fs.fileExists,
    fs.worker1 == "idle",
    fs.worker2 == "idle",
    if (fs.fileRef > 1) {
      if (not(fs.fileToUnlink)) {
        fs' = {
          ...fs,
          fileRef: fs.fileRef - 1,
          fileToUnlink: true,
          lastOp: "unlink_deferred",
          lastRet: 0,
        }
      } else {
        fs' = {
          ...fs,
          lastOp: "unlink_already_marked",
          lastRet: -1,
        }
      }
    } else if (fs.openHandles == 0) {
      fs' = {
        ...fs,
        fileExists: false,
        fileAllocated: false,
        fileToUnlink: false,
        fileRef: 0,
        fileSize: 0,
        filePos: 0,
        fileData: ZERO_DATA,
        refData: ZERO_DATA,
        heapLive: 0,
        lastOp: "unlink_immediate",
        lastRet: 0,
      }
    } else {
      val buggyFree = (MODE == "double_unlink_uaf")
      fs' = {
        ...fs,
        fileExists: if (buggyFree) false else fs.fileExists,
        fileAllocated: if (buggyFree) false else fs.fileAllocated,
        fileRef: if (buggyFree) 0 else fs.fileRef,
        heapLive: if (buggyFree) 0 else fs.heapLive,
        uafError: fs.uafError or buggyFree,
        lastOp: if (buggyFree) "unlink_uaf_bug" else "unlink_already_marked",
        lastRet: if (buggyFree) 0 else -1,
      }
    }
  }

  action vfsWriteByte = {
    nondet v = oneOf(DATA_VALS)
    nondet oom = oneOf(Bool)
    all {
      fs.mpState == "dir",
      fs.fileAllocated,
      fs.openHandles > 0,
      fs.filePos < MAX_SIZE,
      fs.worker1 == "idle",
      fs.worker2 == "idle",
      if (oom and fs.filePos + 1 > fs.fileSize) {
        val leakRealloc = (MODE == "write_realloc_oom_leak")
        fs' = {
          ...fs,
          fileSize: if (leakRealloc) 0 else fs.fileSize,
          filePos: if (leakRealloc) 0 else fs.filePos,
          reallocLeakError: fs.reallocLeakError or leakRealloc,
          lastOp: "write_oom",
          lastRet: -1,
        }
      } else {
        val nextSz = if (fs.filePos + 1 > fs.fileSize) fs.filePos + 1 else fs.fileSize
        val nextData = writeByte(fs.fileData, fs.filePos, v)
        fs' = {
          ...fs,
          fileSize: nextSz,
          filePos: fs.filePos + 1,
          fileData: nextData,
          refData: nextData,
          lastOp: "write_ok",
          lastRet: 1,
        }
      }
    }
  }

  action vfsReadByte = all {
    fs.mpState == "dir",
    fs.fileAllocated,
    fs.openHandles > 0,
    fs.filePos < fs.fileSize,
    fs.worker1 == "idle",
    fs.worker2 == "idle",
    fs' = {
      ...fs,
      filePos: fs.filePos + 1,
      lastOp: "read_ok",
      lastRet: 1,
    },
  }

  action vfsSeekPos = {
    nondet newPos = oneOf(Set(0, 1, 2))
    all {
      fs.mpState == "dir",
      fs.fileAllocated,
      fs.openHandles > 0,
      fs.worker1 == "idle",
      fs.worker2 == "idle",
      if (newPos > fs.fileSize) {
        fs' = {
          ...fs,
          lastOp: "seek_oob_reject",
          lastRet: -1,
        }
      } else {
        fs' = {
          ...fs,
          filePos: newPos,
          lastOp: "seek_ok",
          lastRet: 0,
        }
      }
    }
  }

  action vfsSetSize = {
    nondet newSz = oneOf(Set(0, 1, 2))
    all {
      fs.mpState == "dir",
      fs.fileAllocated,
      fs.openHandles > 0,
      fs.worker1 == "idle",
      fs.worker2 == "idle",
      fs' = {
        ...fs,
        fileSize: newSz,
        filePos: if (fs.filePos > newSz) newSz else fs.filePos,
        fileData: truncData(fs.fileData, newSz),
        refData: truncData(fs.refData, newSz),
        lastOp: "setsize_ok",
        lastRet: 0,
      },
    }
  }

  action step = any {
    vfsMountReq,
    vfsMountDone,
    vfsUnmountReq,
    vfsUnmountDone,
    vfsCreateFile,
    vfsOpenStart,
    vfsOpenFinish,
    vfsCloseHandle,
    vfsUnlinkFile,
    vfsWriteByte,
    vfsReadByte,
    vfsSeekPos,
    vfsSetSize,
  }

  val invRefAndNoUaf = all {
    not(fs.uafError),
    not(fs.refLeakError),
    (fs.mpState == "dir" and fs.openHandles > 0) implies (fs.fileAllocated and fs.fileRef >= fs.openHandles),
    (not(fs.fileAllocated)) implies (fs.fileRef == 0 and fs.heapLive == 0 and (fs.mpState == "dir" implies fs.openHandles == 0)),
    fs.mpRef >= 1,
  }

  val invMountAndUnion = all {
    not(fs.unionCorruptError),
    not(fs.unmountBusyError),
    (fs.mpState == "dir") implies not(fs.mpHasSubfsData),
    (fs.mpState == "mounted") implies fs.mpHasSubfsData,
  }

  val invLockAndConcurrency = all {
    not(fs.lockLeakError),
    not(fs.worker1 == "holding" and fs.worker2 == "holding"),
    (fs.worker1 == "idle" and fs.worker2 == "idle") implies (fs.openLockOwner == 0),
  }

  val invDataAndPos = all {
    fs.filePos >= 0 and fs.filePos <= fs.fileSize and fs.fileSize <= MAX_SIZE,
    fs.fileData == fs.refData,
    not(fs.reallocLeakError),
    not(fs.errSwallowError),
  }

  val invAll = all {
    invRefAndNoUaf,
    invMountAndUnion,
    invLockAndConcurrency,
    invDataAndPos,
  }

  val witnessMountedOk = fs.mpState == "mounted" and fs.lastOp == "mount_ok"
  val witnessDeferredUnlinkCleanup = not(fs.fileAllocated) and fs.heapLive == 0 and fs.lastOp == "close_deferred_free"
  val witnessConcurrentOpenSerialized = fs.worker1 == "holding" and fs.worker2 == "waiting"
  val witnessWriteReadSeekCoherent = fs.lastOp == "read_ok" and fs.fileData == fs.refData and fs.fileSize > 0
  val witnessAbnormalOpenCleanup = fs.lastOp == "open_fail_cleanup" and fs.openLockOwner == 0

  val notWitnessMountedOk = not(witnessMountedOk)
  val notWitnessDeferredUnlinkCleanup = not(witnessDeferredUnlinkCleanup)
  val notWitnessConcurrentOpenSerialized = not(witnessConcurrentOpenSerialized)
  val notWitnessWriteReadSeekCoherent = not(witnessWriteReadSeekCoherent)
  val notWitnessAbnormalOpenCleanup = not(witnessAbnormalOpenCleanup)

  temporal propMountTerminates =
    vfsMountDone.weakFair(vars) implies
      always((fs.mpState == "mounting") implies eventually(fs.mpState == "mounted" or fs.mpState == "dir"))

  temporal propUnmountTerminates =
    vfsUnmountDone.weakFair(vars) implies
      always((fs.mpState == "unmounting") implies eventually(fs.mpState == "dir"))

  temporal propOpenHolderReleases =
    vfsOpenFinish.weakFair(vars) implies
      always((fs.worker1 == "holding") implies eventually(fs.worker1 == "idle"))

  temporal propDeferredUnlinkReclaims =
    vfsCloseHandle.weakFair(vars) implies
      always((fs.fileToUnlink and fs.openHandles > 0) implies
        eventually(not(fs.fileAllocated) and fs.heapLive == 0))
}

module vsf_fs {
  import vsf_fs_core(MODE = "contract").*
}

module vsf_fs_mut_double_unlink_uaf {
  import vsf_fs_core(MODE = "double_unlink_uaf").*
}

module vsf_fs_mut_mount_fail_union_corrupt {
  import vsf_fs_core(MODE = "mount_fail_union_corrupt").*
}

module vsf_fs_mut_open_frame_ref_leak {
  import vsf_fs_core(MODE = "open_frame_ref_leak").*
}

module vsf_fs_mut_write_realloc_oom_leak {
  import vsf_fs_core(MODE = "write_realloc_oom_leak").*
}

module vsf_fs_mut_unmount_while_open {
  import vsf_fs_core(MODE = "unmount_while_open").*
}

module vsf_fs_mut_mounted_err_swallow {
  import vsf_fs_core(MODE = "mounted_err_swallow").*
}

module vsf_fs_mut_open_no_lock {
  import vsf_fs_core(MODE = "open_no_lock").*
}
