// @quint-json {"repo": "vsf", "suite": "shell", "skip": ["vsf_linux_stdlib_mut_realloc_drop_slack", "vsf_linux_stdlib_mut_strtol_ub_overflow", "vsf_linux_stdlib_mut_strtod_bad_exp", "vsf_linux_stdlib_mut_fseek_keeps_unget", "vsf_linux_stdlib_mut_fseek_ignores_err", "vsf_linux_stdlib_mut_ftell_ignores_unget"], "entries": [{"id": "vsf_linux_stdlib_base", "main": "vsf_linux_stdlib", "expect": "pass", "invariants": ["invSafety"], "source": "vsf_linux_stdlib", "smoke": true}, {"id": "vsf_linux_stdlib_mut_realloc_oom_free", "main": "vsf_linux_stdlib_mut_realloc_oom_free", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_stdlib", "smoke": true}]}
module vsf_linux_stdlib_core {
  const MODE: str

  pure def minInt(a: int, b: int): int = if (a < b) a else b
  pure def usableOf(req: int): int = if (req <= 2) 2 else 4

  var allocAlive: bool
  var reqSize: int
  var usableSize: int
  var slackWritten: int
  var preservedBytes: int
  var heapUsage: int
  var heapBalance: int
  var uafOnOom: bool

  var parseErrHit: bool
  var ubHit: bool

  var fileOpen: bool
  var fdPos: int
  var hasUnget: bool
  var fileMismatch: bool

  var draining: bool

  val allVars = (
    allocAlive, reqSize, usableSize, slackWritten, preservedBytes,
    heapUsage, heapBalance, uafOnOom,
    parseErrHit, ubHit,
    fileOpen, fdPos, hasUnget, fileMismatch,
    draining
  )

  action init = all {
    allocAlive' = false,
    reqSize' = 0,
    usableSize' = 0,
    slackWritten' = 0,
    preservedBytes' = 0,
    heapUsage' = 0,
    heapBalance' = 0,
    uafOnOom' = false,
    parseErrHit' = false,
    ubHit' = false,
    fileOpen' = false,
    fdPos' = 0,
    hasUnget' = false,
    fileMismatch' = false,
    draining' = false,
  }

  action actStartDrain = all {
    not(draining),
    draining' = true,
    allocAlive' = allocAlive,
    reqSize' = reqSize,
    usableSize' = usableSize,
    slackWritten' = slackWritten,
    preservedBytes' = preservedBytes,
    heapUsage' = heapUsage,
    heapBalance' = heapBalance,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    fileOpen' = fileOpen,
    fdPos' = fdPos,
    hasUnget' = hasUnget,
    fileMismatch' = fileMismatch,
  }

  action actMalloc = all {
    not(draining),
    not(allocAlive),
    nondet req = oneOf(Set(1, 2, 3))
    val u = usableOf(req)
    all {
      allocAlive' = true,
      reqSize' = req,
      usableSize' = u,
      slackWritten' = req,
      preservedBytes' = req,
      heapUsage' = req,
      heapBalance' = 1,
      uafOnOom' = uafOnOom,
      parseErrHit' = parseErrHit,
      ubHit' = ubHit,
      fileOpen' = fileOpen,
      fdPos' = fdPos,
      hasUnget' = hasUnget,
      fileMismatch' = fileMismatch,
      draining' = draining,
    }
  }

  action actWriteSlack = all {
    not(draining),
    allocAlive,
    slackWritten < usableSize,
    allocAlive' = allocAlive,
    reqSize' = reqSize,
    usableSize' = usableSize,
    slackWritten' = usableSize,
    preservedBytes' = usableSize,
    heapUsage' = heapUsage,
    heapBalance' = heapBalance,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    fileOpen' = fileOpen,
    fdPos' = fdPos,
    hasUnget' = hasUnget,
    fileMismatch' = fileMismatch,
    draining' = draining,
  }

  action actRealloc = all {
    not(draining),
    allocAlive,
    nondet newReq = oneOf(Set(0, 1, 2, 3, 4))
    nondet oom = oneOf(Set(false, true))
    if (newReq == 0) {
      all {
        allocAlive' = false,
        reqSize' = 0,
        usableSize' = 0,
        slackWritten' = 0,
        preservedBytes' = 0,
        heapUsage' = 0,
        heapBalance' = 0,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = hasUnget,
        fileMismatch' = fileMismatch,
        draining' = draining,
      }
    } else if (newReq <= usableSize) {
      val nextPreserved = minInt(slackWritten, newReq)
      all {
        allocAlive' = true,
        reqSize' = newReq,
        usableSize' = usableSize,
        slackWritten' = nextPreserved,
        preservedBytes' = nextPreserved,
        heapUsage' = newReq,
        heapBalance' = 1,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = hasUnget,
        fileMismatch' = fileMismatch,
        draining' = draining,
      }
    } else if (oom) {
      val freesOldOnOom = MODE == "mut_realloc_oom_free"
      all {
        allocAlive' = not(freesOldOnOom),
        reqSize' = if (freesOldOnOom) 0 else reqSize,
        usableSize' = if (freesOldOnOom) 0 else usableSize,
        slackWritten' = if (freesOldOnOom) 0 else slackWritten,
        preservedBytes' = if (freesOldOnOom) 0 else preservedBytes,
        heapUsage' = if (freesOldOnOom) 0 else heapUsage,
        heapBalance' = if (freesOldOnOom) 0 else heapBalance,
        uafOnOom' = (uafOnOom or freesOldOnOom),
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = hasUnget,
        fileMismatch' = fileMismatch,
        draining' = draining,
      }
    } else {
      val newU = usableOf(newReq)
      val copied =
        if (MODE == "mut_realloc_drop_slack") minInt(reqSize, newReq)
        else minInt(slackWritten, newReq)
      all {
        allocAlive' = true,
        reqSize' = newReq,
        usableSize' = newU,
        slackWritten' = minInt(slackWritten, newReq),
        preservedBytes' = copied,
        heapUsage' = newReq,
        heapBalance' = 1,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = hasUnget,
        fileMismatch' = fileMismatch,
        draining' = draining,
      }
    }
  }

  action actFree = all {
    allocAlive,
    allocAlive' = false,
    reqSize' = 0,
    usableSize' = 0,
    slackWritten' = 0,
    preservedBytes' = 0,
    heapUsage' = 0,
    heapBalance' = 0,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    fileOpen' = fileOpen,
    fdPos' = fdPos,
    hasUnget' = hasUnget,
    fileMismatch' = fileMismatch,
    draining' = draining,
  }

  action actStrtol = all {
    not(draining),
    nondet kind = oneOf(Set("VALID", "INT_MIN", "OVERFLOW"))
    val hitUb = (MODE == "mut_strtol_ub_overflow") and (kind == "INT_MIN")
    val hitErr = (MODE == "mut_strtol_ub_overflow") and (kind == "OVERFLOW")
    all {
      allocAlive' = allocAlive,
      reqSize' = reqSize,
      usableSize' = usableSize,
      slackWritten' = slackWritten,
      preservedBytes' = preservedBytes,
      heapUsage' = heapUsage,
      heapBalance' = heapBalance,
      uafOnOom' = uafOnOom,
      parseErrHit' = (parseErrHit or hitErr),
      ubHit' = (ubHit or hitUb),
      fileOpen' = fileOpen,
      fdPos' = fdPos,
      hasUnget' = hasUnget,
      fileMismatch' = fileMismatch,
      draining' = draining,
    }
  }

  action actStrtod = all {
    not(draining),
    nondet kind = oneOf(Set("VALID", "LEADING_DOT", "BAD_EXP"))
    val hitErr = (MODE == "mut_strtod_bad_exp") and (kind == "LEADING_DOT" or kind == "BAD_EXP")
    all {
      allocAlive' = allocAlive,
      reqSize' = reqSize,
      usableSize' = usableSize,
      slackWritten' = slackWritten,
      preservedBytes' = preservedBytes,
      heapUsage' = heapUsage,
      heapBalance' = heapBalance,
      uafOnOom' = uafOnOom,
      parseErrHit' = (parseErrHit or hitErr),
      ubHit' = ubHit,
      fileOpen' = fileOpen,
      fdPos' = fdPos,
      hasUnget' = hasUnget,
      fileMismatch' = fileMismatch,
      draining' = draining,
    }
  }

  action actFopen = all {
    not(draining),
    not(fileOpen),
    fileOpen' = true,
    fdPos' = 0,
    hasUnget' = false,
    fileMismatch' = fileMismatch,
    allocAlive' = allocAlive,
    reqSize' = reqSize,
    usableSize' = usableSize,
    slackWritten' = slackWritten,
    preservedBytes' = preservedBytes,
    heapUsage' = heapUsage,
    heapBalance' = heapBalance,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    draining' = draining,
  }

  action actFread = all {
    not(draining),
    fileOpen,
    if (hasUnget) {
      all {
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = false,
        fileMismatch' = fileMismatch,
        allocAlive' = allocAlive,
        reqSize' = reqSize,
        usableSize' = usableSize,
        slackWritten' = slackWritten,
        preservedBytes' = preservedBytes,
        heapUsage' = heapUsage,
        heapBalance' = heapBalance,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        draining' = draining,
      }
    } else if (fdPos < 3) {
      all {
        fileOpen' = fileOpen,
        fdPos' = fdPos + 1,
        hasUnget' = false,
        fileMismatch' = fileMismatch,
        allocAlive' = allocAlive,
        reqSize' = reqSize,
        usableSize' = usableSize,
        slackWritten' = slackWritten,
        preservedBytes' = preservedBytes,
        heapUsage' = heapUsage,
        heapBalance' = heapBalance,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        draining' = draining,
      }
    } else {
      all {
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = hasUnget,
        fileMismatch' = fileMismatch,
        allocAlive' = allocAlive,
        reqSize' = reqSize,
        usableSize' = usableSize,
        slackWritten' = slackWritten,
        preservedBytes' = preservedBytes,
        heapUsage' = heapUsage,
        heapBalance' = heapBalance,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        draining' = draining,
      }
    }
  }

  action actUngetc = all {
    not(draining),
    fileOpen,
    not(hasUnget),
    fdPos > 0,
    fileOpen' = fileOpen,
    fdPos' = fdPos,
    hasUnget' = true,
    fileMismatch' = fileMismatch,
    allocAlive' = allocAlive,
    reqSize' = reqSize,
    usableSize' = usableSize,
    slackWritten' = slackWritten,
    preservedBytes' = preservedBytes,
    heapUsage' = heapUsage,
    heapBalance' = heapBalance,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    draining' = draining,
  }

  action actFseek = all {
    not(draining),
    fileOpen,
    nondet target = oneOf(Set(-1, 0, 1, 2))
    if (target < 0) {
      val badErr = MODE == "mut_fseek_ignores_err"
      all {
        fileOpen' = fileOpen,
        fdPos' = fdPos,
        hasUnget' = hasUnget,
        fileMismatch' = (fileMismatch or badErr),
        allocAlive' = allocAlive,
        reqSize' = reqSize,
        usableSize' = usableSize,
        slackWritten' = slackWritten,
        preservedBytes' = preservedBytes,
        heapUsage' = heapUsage,
        heapBalance' = heapBalance,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        draining' = draining,
      }
    } else {
      val staleUnget = hasUnget and (MODE == "mut_fseek_keeps_unget")
      all {
        fileOpen' = fileOpen,
        fdPos' = target,
        hasUnget' = if (MODE == "mut_fseek_keeps_unget") hasUnget else false,
        fileMismatch' = (fileMismatch or staleUnget),
        allocAlive' = allocAlive,
        reqSize' = reqSize,
        usableSize' = usableSize,
        slackWritten' = slackWritten,
        preservedBytes' = preservedBytes,
        heapUsage' = heapUsage,
        heapBalance' = heapBalance,
        uafOnOom' = uafOnOom,
        parseErrHit' = parseErrHit,
        ubHit' = ubHit,
        draining' = draining,
      }
    }
  }

  action actFtell = all {
    not(draining),
    fileOpen,
    val expectedPos = fdPos - (if (hasUnget) 1 else 0)
    val observedPos = if (MODE == "mut_ftell_ignores_unget") fdPos else expectedPos
    all {
      fileOpen' = fileOpen,
      fdPos' = fdPos,
      hasUnget' = hasUnget,
      fileMismatch' = (fileMismatch or (observedPos != expectedPos)),
      allocAlive' = allocAlive,
      reqSize' = reqSize,
      usableSize' = usableSize,
      slackWritten' = slackWritten,
      preservedBytes' = preservedBytes,
      heapUsage' = heapUsage,
      heapBalance' = heapBalance,
      uafOnOom' = uafOnOom,
      parseErrHit' = parseErrHit,
      ubHit' = ubHit,
      draining' = draining,
    }
  }

  action actFclose = all {
    fileOpen,
    fileOpen' = false,
    fdPos' = 0,
    hasUnget' = false,
    fileMismatch' = fileMismatch,
    allocAlive' = allocAlive,
    reqSize' = reqSize,
    usableSize' = usableSize,
    slackWritten' = slackWritten,
    preservedBytes' = preservedBytes,
    heapUsage' = heapUsage,
    heapBalance' = heapBalance,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    draining' = draining,
  }

  action actStutter = all {
    allocAlive' = allocAlive,
    reqSize' = reqSize,
    usableSize' = usableSize,
    slackWritten' = slackWritten,
    preservedBytes' = preservedBytes,
    heapUsage' = heapUsage,
    heapBalance' = heapBalance,
    uafOnOom' = uafOnOom,
    parseErrHit' = parseErrHit,
    ubHit' = ubHit,
    fileOpen' = fileOpen,
    fdPos' = fdPos,
    hasUnget' = hasUnget,
    fileMismatch' = fileMismatch,
    draining' = draining,
  }

  action step = any {
    actStartDrain,
    actMalloc,
    actWriteSlack,
    actRealloc,
    actFree,
    actStrtol,
    actStrtod,
    actFopen,
    actFread,
    actUngetc,
    actFseek,
    actFtell,
    actFclose,
    actStutter,
  }

  val invReallocOomSafe = not(uafOnOom)

  val invUsablePreserved =
    allocAlive implies (
      preservedBytes >= slackWritten
      and reqSize <= usableSize
      and heapUsage == reqSize
      and heapBalance == 1
    )

  val invHeapCleanWhenFreed =
    not(allocAlive) implies (heapUsage == 0 and heapBalance == 0)

  val invParseClean =
    not(parseErrHit) and not(ubHit)

  val invFileContract =
    not(fileMismatch)

  val invSafety =
    invReallocOomSafe
    and invUsablePreserved
    and invHeapCleanWhenFreed
    and invParseClean
    and invFileContract

  temporal propDrain =
    (actFree.weakFair(allVars) and actFclose.weakFair(allVars)) implies always(
      draining implies eventually(
        not(allocAlive) and not(fileOpen) and heapUsage == 0 and heapBalance == 0
      )
    )
}

module vsf_linux_stdlib {
  import vsf_linux_stdlib_core(MODE = "clean").*
}

module vsf_linux_stdlib_mut_realloc_oom_free {
  import vsf_linux_stdlib_core(MODE = "mut_realloc_oom_free").*
}

module vsf_linux_stdlib_mut_realloc_drop_slack {
  import vsf_linux_stdlib_core(MODE = "mut_realloc_drop_slack").*
}

module vsf_linux_stdlib_mut_strtol_ub_overflow {
  import vsf_linux_stdlib_core(MODE = "mut_strtol_ub_overflow").*
}

module vsf_linux_stdlib_mut_strtod_bad_exp {
  import vsf_linux_stdlib_core(MODE = "mut_strtod_bad_exp").*
}

module vsf_linux_stdlib_mut_fseek_keeps_unget {
  import vsf_linux_stdlib_core(MODE = "mut_fseek_keeps_unget").*
}

module vsf_linux_stdlib_mut_fseek_ignores_err {
  import vsf_linux_stdlib_core(MODE = "mut_fseek_ignores_err").*
}

module vsf_linux_stdlib_mut_ftell_ignores_unget {
  import vsf_linux_stdlib_core(MODE = "mut_ftell_ignores_unget").*
}
