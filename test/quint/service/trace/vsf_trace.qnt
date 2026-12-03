module vsf_trace_core {
  const CAPS: int
  const BUFSZ: int
  const MAXN: int
  const MUT: str
  const COLOR: bool
  const MAXOPS: int

  pure val MAXSTEPS = 24
  pure val LVL_NONE = 0
  pure val LVL_ERR = 1
  pure val LVL_INFO = 3
  pure val LVLSET = Set(LVL_NONE, LVL_ERR, LVL_INFO)
  pure val PROT = MUT != "noprot"

  type LogT = {
    mid: int,
    b: int,
  }

  type EntT = {
    mid: int,
    fmtRet: int,
    gen: int,
    req: int,
    got: int,
    fmtRes: str,
    inp: List[int],
    ctx: str,
    lvl: int,
    full: bool,
    inited: bool,
  }

  type RegT = {
    on: bool,
    mid: int,
    fmtRet: int,
    gen: int,
    req: int,
    got: int,
    fmtRes: str,
    inp: List[int],
    lvl: int,
  }

  type OrdT = {
    lt: int,
    li: int,
    ok: bool,
  }

  type St = {
    inited: bool,
    lock: str,
    stageT: str,
    stageI: str,
    pendT: int,
    pendI: int,
    rgT: RegT,
    rgI: RegT,
    nextMid: int,
    ledger: List[EntT],
    log: List[LogT],
    ops: int,
    steps: int,
  }

  var st: St

  action init = all {
    st' = {
      inited: false, lock: "none",
      stageT: "idle", stageI: "idle",
      pendT: 0, pendI: 0,
      rgT: { on: false, mid: 0, fmtRet: 0, gen: 0, req: 0, got: 0, fmtRes: "ok", inp: [], lvl: 0 },
      rgI: { on: false, mid: 0, fmtRet: 0, gen: 0, req: 0, got: 0, fmtRes: "ok", inp: [], lvl: 0 },
      nextMid: 1,
      ledger: [],
      log: [],
      ops: 0, steps: 0,
    },
  }

  pure def getRg(s: St, c: str): RegT = if (c == "t") s.rgT else s.rgI
  pure def setRg(s: St, c: str, r: RegT): St =
    if (c == "t") { ...s, rgT: r } else { ...s, rgI: r }
  pure def getStage(s: St, c: str): str = if (c == "t") s.stageT else s.stageI
  pure def setStage(s: St, c: str, v: str): St =
    if (c == "t") { ...s, stageT: v } else { ...s, stageI: v }
  pure def getPend(s: St, c: str): int = if (c == "t") s.pendT else s.pendI
  pure def setPend(s: St, c: str, v: int): St =
    if (c == "t") { ...s, pendT: v } else { ...s, pendI: v }
  pure def free(s: St): int = CAPS - s.log.length()
  pure def colorLen(lvl: int): int = if (lvl == LVL_NONE) 0 else 1
  pure def withSteps(s: St): St = { ...s, steps: s.steps + 1 }

  pure def byteVal(mid: int, idx: int): int = mid * 10 + idx + 1

  pure def mkInput(mid: int, n: int): List[int] =
    range(0, n).foldl([], (acc, k) => acc.append(byteVal(mid, k)))

  pure def pushAuxTrunc(s: St, n: int): St =
    range(0, n).foldl(s, (acc, k) =>
      if (free(acc) > 0) { ...acc, log: acc.log.append({ mid: 0, b: 0 }) } else acc)

  pure def appendByte(s: St, c: str): St = {
    val r = getRg(s, c)
    val raw = if (r.got < r.inp.length()) r.inp[r.got] else -1
    val outB = if (MUT == "corrupt" and r.got == 0) raw + 100 else raw
    val s1 = { ...s, log: s.log.append({ mid: r.mid, b: outB }) }
    setRg(s1, c, { ...r, got: r.got + 1 })
  }

  pure def finalize(s: St, c: str): St = {
    val r = getRg(s, c)
    val full = free(s) == 0
    val s1 = {
      ...s,
      ledger: s.ledger.append({
        mid: r.mid, fmtRet: r.fmtRet, gen: r.gen, req: r.req, got: r.got,
        fmtRes: r.fmtRes, inp: r.inp, ctx: c, lvl: r.lvl, full: full, inited: s.inited,
      }),
    }
    val s2 = setRg(s1, c, {
      on: false, mid: r.mid, fmtRet: r.fmtRet, gen: r.gen, req: r.req, got: r.got,
      fmtRes: r.fmtRes, inp: r.inp, lvl: r.lvl,
    })
    val s3 = if (PROT) { ...s2, lock: "none" } else s2
    if (COLOR and s3.inited) pushAuxTrunc(s3, 1) else s3
  }

  action traceInit(): bool = {
    if (PROT and st.lock != "none") {
      all { false, st' = st }
    } else {
      all {
        st.ops < MAXOPS,
        st.steps < MAXSTEPS,
        st' = withSteps(
          pushAuxTrunc(
            { ...st, inited: true, ops: st.ops + 1 },
            if (COLOR) 2 else 0)),
      }
    }
  }

  action traceFini(): bool = {
    if (PROT and st.lock != "none") {
      all { false, st' = st }
    } else {
      all {
        st.ops < MAXOPS,
        st.steps < MAXSTEPS,
        st' = withSteps({ ...st, inited: false, ops: st.ops + 1 }),
      }
    }
  }

  action setLevel(c: str, lvl: int): bool = {
    if (PROT and st.lock != "none") {
      all { false, st' = st }
    } else {
      all {
        LVLSET.contains(lvl),
        getStage(st, c) == "idle",
        st.ops < MAXOPS,
        st.steps < MAXSTEPS,
        st' = withSteps(
          pushAuxTrunc(
            setPend(setStage({ ...st, ops: st.ops + 1 }, c, "colored"), c, lvl),
            if (COLOR and st.inited) colorLen(lvl) else 0)),
      }
    }
  }

  action argEnter(c: str, n: int): bool = {
    if (PROT and st.lock != "none") {
      all { false, st' = st }
    } else {
      val gen = if (n <= BUFSZ) n else BUFSZ
      val req = if (MUT == "sink_len_under" and gen >= 1) gen - 1
                else if (MUT == "sink_len_over") gen + 1
                else n
      val res = if (n <= BUFSZ) "ok" else "trunc"
      all {
        n >= 1,
        n <= MAXN,
        getStage(st, c) == "colored",
        st.ops < MAXOPS,
        st.steps < MAXSTEPS,
        st' = withSteps(
          setRg(
            setStage(
              if (PROT) { ...st, lock: c, nextMid: st.nextMid + 1 }
              else { ...st, nextMid: st.nextMid + 1 },
              c, "idle"),
            c,
            {
              on: true, mid: st.nextMid, fmtRet: n, gen: gen, req: req, got: 0,
              fmtRes: res, inp: mkInput(st.nextMid, gen), lvl: getPend(st, c),
            })),
      }
    }
  }

  action argEnterTrunc(c: str): bool = {
    if (PROT and st.lock != "none") {
      all { false, st' = st }
    } else {
      val fmtRet = BUFSZ + 1
      val gen = BUFSZ
      val req = if (MUT == "sink_len_trunc_over") fmtRet else gen
      all {
        getStage(st, c) == "colored",
        st.ops < MAXOPS,
        st.steps < MAXSTEPS,
        st' = withSteps(
          setRg(
            setStage(
              if (PROT) { ...st, lock: c, nextMid: st.nextMid + 1 }
              else { ...st, nextMid: st.nextMid + 1 },
              c, "idle"),
            c,
            {
              on: true, mid: st.nextMid, fmtRet: fmtRet, gen: gen, req: req, got: 0,
              fmtRes: "trunc", inp: mkInput(st.nextMid, gen), lvl: getPend(st, c),
            })),
      }
    }
  }

  action argEnterFail(c: str): bool = {
    if (PROT and st.lock != "none") {
      all { false, st' = st }
    } else {
      val req = if (MUT == "sink_len_fail_nonzero") 1 else 0
      all {
        getStage(st, c) == "colored",
        st.ops < MAXOPS,
        st.steps < MAXSTEPS,
        st' = withSteps(
          setRg(
            setStage(
              if (PROT) { ...st, lock: c, nextMid: st.nextMid + 1 }
              else { ...st, nextMid: st.nextMid + 1 },
              c, "idle"),
            c,
            {
              on: true, mid: st.nextMid, fmtRet: -1, gen: 0, req: req, got: 0,
              fmtRes: "fail", inp: [], lvl: getPend(st, c),
            })),
      }
    }
  }

  action argByte(c: str): bool = {
    if (st.inited and free(st) > 0) {
      all {
        getRg(st, c).on,
        getRg(st, c).got < getRg(st, c).req,
        st.steps < MAXSTEPS,
        st' = withSteps(appendByte(st, c)),
      }
    } else {
      all {
        getRg(st, c).on,
        getRg(st, c).got < getRg(st, c).req,
        st.steps < MAXSTEPS,
        st' = withSteps(finalize(st, c)),
      }
    }
  }

  action argExit(c: str): bool = all {
    getRg(st, c).on,
    getRg(st, c).got == getRg(st, c).req,
    not(MUT == "isr_nofin" and c == "i"),
    st.steps < MAXSTEPS,
    st' = withSteps(finalize(st, c)),
  }

  action step = any {
    traceInit,
    traceFini,
    setLevel("t", LVL_NONE), setLevel("t", LVL_ERR), setLevel("t", LVL_INFO),
    setLevel("i", LVL_NONE), setLevel("i", LVL_ERR), setLevel("i", LVL_INFO),
    argEnter("t", 1), argEnter("t", 2), argEnter("t", 3),
    argEnter("i", 1), argEnter("i", 2), argEnter("i", 3),
    argEnterTrunc("t"), argEnterTrunc("i"),
    argEnterFail("t"), argEnterFail("i"),
    argByte("t"), argByte("i"),
    argExit("t"), argExit("i"),
  }

  pure def countMid(l: List[LogT], m: int): int =
    range(0, l.length()).foldl(0, (a, k) =>
      a + (if (l[k].mid == m) 1 else 0))

  pure def sepBetween(l: List[LogT], i: int, k: int): bool =
    range(i + 1, k).foldl(false, (a, j) => a or l[j].mid != l[i].mid)

  pure def noSplit(l: List[LogT]): bool =
    range(0, l.length()).foldl(true, (ok, i) =>
      ok and range(i + 1, l.length()).foldl(true, (ok2, k) =>
        ok2 and not(l[i].mid > 0 and l[i].mid == l[k].mid and sepBetween(l, i, k))))

  pure def reqBoundsOk(r: int): bool = all { r >= 0, r <= BUFSZ }

  pure def fmtLenOk(fmtRet: int, gen: int, req: int, fmtRes: str, inp: List[int]): bool = all {
    gen >= 0,
    gen <= BUFSZ,
    inp.length() == gen,
    req >= 0,
    req <= gen,
    if (fmtRet < 0) {
      gen == 0 and req == 0 and fmtRes == "fail"
    } else if (fmtRet <= BUFSZ) {
      gen == fmtRet and req == gen and fmtRes == "ok"
    } else {
      gen == BUFSZ and (req == gen or req == 0) and fmtRes == "trunc"
    },
  }

  invariant invFmtLen = all {
    range(0, st.ledger.length()).foldl(true, (ok, k) => {
      val e = st.ledger[k]
      ok and fmtLenOk(e.fmtRet, e.gen, e.req, e.fmtRes, e.inp)
    }),
    not(st.rgT.on) or fmtLenOk(st.rgT.fmtRet, st.rgT.gen, st.rgT.req, st.rgT.fmtRes, st.rgT.inp),
    not(st.rgI.on) or fmtLenOk(st.rgI.fmtRet, st.rgI.gen, st.rgI.req, st.rgI.fmtRes, st.rgI.inp),
  }

  invariant invRunContig = noSplit(st.log)

  invariant invReqBound = all {
    range(0, st.ledger.length()).foldl(true, (ok, k) =>
      ok and reqBoundsOk(st.ledger[k].req)),
    not(st.rgT.on) or reqBoundsOk(st.rgT.req),
    not(st.rgI.on) or reqBoundsOk(st.rgI.req),
  }

  invariant invLedgerAcc = all {
    range(0, st.ledger.length()).foldl(true, (ok, k) => {
      val e = st.ledger[k]
      ok and e.got >= 0 and e.got <= e.req and countMid(st.log, e.mid) == e.got
    }),
    not(st.rgT.on) or countMid(st.log, st.rgT.mid) == st.rgT.got,
    not(st.rgI.on) or countMid(st.log, st.rgI.mid) == st.rgI.got,
  }

  invariant invSinkCap = st.log.length() <= CAPS

  pure def midOrderFin(lg: List[EntT]): OrdT =
    lg.foldl({ lt: 0, li: 0, ok: true }, (acc, e) => {
      if (e.ctx == "t") {
        { lt: e.mid, li: acc.li, ok: acc.ok and e.mid > acc.lt }
      } else {
        { lt: acc.lt, li: e.mid, ok: acc.ok and e.mid > acc.li }
      }
    })

  invariant invMidOrder = all {
    midOrderFin(st.ledger).ok,
    not(st.rgT.on) or st.rgT.mid > midOrderFin(st.ledger).lt,
    not(st.rgI.on) or st.rgI.mid > midOrderFin(st.ledger).li,
  }

  pure def sinkBytesOf(l: List[LogT], m: int): List[int] =
    l.foldl([], (acc, x) => if (x.mid == m) acc.append(x.b) else acc)

  pure def prefixOf(xs: List[int], k: int): List[int] =
    range(0, k).foldl([], (acc, i) => acc.append(xs[i]))

  pure def prefixOk(l: List[LogT], mid: int, inp: List[int], gen: int, req: int, got: int): bool = all {
    inp.length() == gen,
    got >= 0,
    got <= req,
    got <= gen,
    sinkBytesOf(l, mid) == prefixOf(inp, got),
  }

  invariant invPrefix = all {
    range(0, st.ledger.length()).foldl(true, (ok, k) => {
      val e = st.ledger[k]
      ok and prefixOk(st.log, e.mid, e.inp, e.gen, e.req, e.got) and
        (e.got == e.req or e.full or not(e.inited))
    }),
    not(st.rgT.on) or prefixOk(st.log, st.rgT.mid, st.rgT.inp, st.rgT.gen, st.rgT.req, st.rgT.got),
    not(st.rgI.on) or prefixOk(st.log, st.rgI.mid, st.rgI.inp, st.rgI.gen, st.rgI.req, st.rgI.got),
  }

  invariant invAll = all {
    invRunContig, invReqBound, invFmtLen, invLedgerAcc, invSinkCap, invMidOrder, invPrefix,
  }

  val vars = (st)

  val witnessTruncated = range(0, st.ledger.length()).foldl(false, (a, k) =>
    a or (st.ledger[k].got > 0 and st.ledger[k].got < st.ledger[k].req))

  val witnessDropped = range(0, st.ledger.length()).foldl(false, (a, k) =>
    a or (st.ledger[k].got == 0 and st.ledger[k].full))

  val witnessNoFilter = range(0, st.ledger.length()).foldl(false, (a, k) =>
    a or (st.ledger[k].lvl == LVL_NONE and st.ledger[k].got > 0))

  val witnessConc = all {
    range(0, st.ledger.length()).foldl(false, (a, k) =>
      a or (st.ledger[k].ctx == "t" and st.ledger[k].got > 0)),
    range(0, st.ledger.length()).foldl(false, (a, k) =>
      a or (st.ledger[k].ctx == "i" and st.ledger[k].got > 0)),
  }

  val witnessFmtOk = range(0, st.ledger.length()).foldl(false, (a, k) =>
    a or (st.ledger[k].fmtRes == "ok" and st.ledger[k].gen == st.ledger[k].fmtRet and st.ledger[k].got == st.ledger[k].req and st.ledger[k].gen > 0))

  val witnessFmtTrunc = range(0, st.ledger.length()).foldl(false, (a, k) =>
    a or (st.ledger[k].fmtRes == "trunc" and st.ledger[k].fmtRet > BUFSZ and st.ledger[k].gen == BUFSZ and st.ledger[k].req == BUFSZ))

  val witnessFmtFail = range(0, st.ledger.length()).foldl(false, (a, k) =>
    a or (st.ledger[k].fmtRes == "fail" and st.ledger[k].fmtRet < 0 and st.ledger[k].gen == 0 and st.ledger[k].req == 0 and st.ledger[k].got == 0))

  temporal propDone =
    (argByte("t").weakFair(vars) and argExit("t").weakFair(vars) and
     argByte("i").weakFair(vars) and argExit("i").weakFair(vars)) implies
    always((st.rgT.on implies eventually(not(st.rgT.on))) and
           (st.rgI.on implies eventually(not(st.rgI.on))))
}

module vsf_trace {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "prot", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_live {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "prot", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_nocolor {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "prot", COLOR = false, MAXOPS = 5).*
}

module vsf_trace_m_noprot {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "noprot", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_bigmsg {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 3, MUT = "prot", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_corrupt {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "corrupt", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_isr_nofin {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "isr_nofin", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_sink_len_over {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "sink_len_over", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_sink_len_under {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "sink_len_under", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_sink_len_trunc_over {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "sink_len_trunc_over", COLOR = true, MAXOPS = 5).*
}

module vsf_trace_m_sink_len_fail_nonzero {
  import vsf_trace_core(CAPS = 6, BUFSZ = 2, MAXN = 2, MUT = "sink_len_fail_nonzero", COLOR = true, MAXOPS = 5).*
}
