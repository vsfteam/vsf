// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_json_safety", "main": "vsf_json", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §json", "smoke": true}, {"id": "vsf_json_gen_safety", "main": "vsf_json_gen", "expect": "pass", "step": "gstep", "invariants": ["invAll"], "source": "test/spec/quint/README.md §json"}, {"id": "vsf_json_d_escquote", "main": "vsf_json", "expect": "violation", "invariants": ["invNoEscClose"], "source": "test/spec/quint/README.md §json 现行 C 缺陷", "smoke": true}, {"id": "vsf_json_d_oob", "main": "vsf_json", "expect": "violation", "invariants": ["invNoOob"], "source": "test/spec/quint/README.md §json 现行 C 缺陷"}, {"id": "vsf_json_d_unescape", "main": "vsf_json", "expect": "violation", "invariants": ["invUnescapeEqRef"], "source": "test/spec/quint/README.md §json 现行 C 缺陷"}, {"id": "vsf_json_d_roundtrip", "main": "vsf_json_gen_rt", "expect": "violation", "step": "gstep", "invariants": ["invRoundTrip"], "source": "test/spec/quint/README.md §json 现行 C 缺陷"}, {"id": "vsf_json_w_assert", "main": "vsf_json", "expect": "violation", "invariants": ["not(witnessAssert)"], "source": "test/spec/quint/README.md §json 见证"}, {"id": "vsf_json_w_buffull", "main": "vsf_json_gen", "expect": "violation", "step": "gstep", "invariants": ["not(witnessBufFull)"], "source": "test/spec/quint/README.md §json 见证"}, {"id": "vsf_json_m_noesc", "main": "vsf_json_m_noesc", "expect": "violation", "step": "gstep", "invariants": ["invRoundTrip"], "source": "test/spec/quint/README.md §json 变异"}, {"id": "vsf_json_fixed_safety", "main": "vsf_json_fixed", "expect": "pass", "invariants": ["invAll", "invNoEscClose", "invNoOob", "invUnescapeEqRef"], "source": "test/spec/quint/README.md §json fixed 档"}, {"id": "vsf_json_gen_fixed_safety", "main": "vsf_json_gen_fixed", "expect": "pass", "step": "gstep", "invariants": ["invAll", "invRoundTrip"], "source": "test/spec/quint/README.md §json fixed 档"}, {"id": "vsf_json_w_close_assert", "main": "vsf_json_fixed", "expect": "violation", "invariants": ["not(witnessCloseAssert)"], "source": "VSF spec vsf_json"}, {"id": "vsf_json_m_nonul", "main": "vsf_json_m_nonul", "expect": "violation", "invariants": ["invAll", "invUnescapeEqRef"], "source": "VSF spec vsf_json"}, {"id": "vsf_json_numfmt", "main": "vsf_json_numfmt", "expect": "pass", "step": "nstep", "invariants": ["invFmtAll"], "source": "VSF spec vsf_json"}, {"id": "vsf_json_numfmt_witness", "main": "vsf_json_numfmt", "expect": "violation", "step": "nstep", "invariants": ["not(witnessTruncRejected)"], "source": "VSF spec vsf_json"}, {"id": "vsf_json_m_numfmt_unchecked", "main": "vsf_json_m_numfmt_unchecked", "expect": "violation", "step": "nstep", "invariants": ["invCbLenInBounds"], "source": "VSF spec vsf_json"}]}
module vsf_json_ref {
  pure val SYM_A = 1
  pure val SYM_N = 2
  pure val SYM_B = 3
  pure val SYM_F = 4
  pure val SYM_Q = 5
  pure val SYM_BS = 6
  pure val NUL = 0
  pure val PAST = -1

  pure def escCode(s: int): int =
    if (s == SYM_Q) 34
    else if (s == SYM_BS) 92
    else if (s == SYM_B) 8
    else if (s == SYM_F) 12
    else if (s == SYM_N) 10
    else -1

  pure def rawCode(s: int): int =
    if (s == SYM_A) 97
    else if (s == SYM_N) 110
    else if (s == SYM_B) 98
    else if (s == SYM_F) 102
    else -1

  type UnescT = {
    res: List[int],
    esc: bool,
    closed: bool,
    ok: bool,
  }

  pure def unescSpec(l: List[int]): UnescT = {
    val fin = l.foldl({ res: [], esc: false, closed: false, ok: true }, (acc, s) => {
      if (not(acc.ok)) {
        acc
      } else if (acc.closed) {
        { ...acc, ok: false }
      } else if (acc.esc) {
        val code = escCode(s)
        if (code < 0) {
          { ...acc, ok: false }
        } else {
          { ...acc, res: acc.res.append(code), esc: false }
        }
      } else if (s == SYM_Q) {
        { ...acc, closed: true }
      } else if (s == SYM_BS) {
        { ...acc, esc: true }
      } else {
        val code = rawCode(s)
        if (code < 0) {
          { ...acc, ok: false }
        } else {
          { ...acc, res: acc.res.append(code) }
        }
      }
    })
    { ...fin, ok: fin.ok and fin.closed and not(fin.esc) }
  }

  pure def unescSpecBounded(l: List[int], cap: int): UnescT = {
    val u = unescSpec(l)
    { ...u, ok: u.ok and u.res.length() < cap }
  }

  pure def resEq(a: List[int], b: List[int]): bool =
    a.length() == b.length()
    and range(0, a.length()).foldl(true, (ok, k) => ok and a[k] == b[k])
}

module vsf_json_parse_core {
  import vsf_json_ref.*
  const LEN: int
  const MAXOPS: int
  const MUT: str

  type PSt = {
    res: List[int],
    esc: bool,
    nul: bool,
    oob: bool,
    escClose: bool,
    asserted: bool,
    closeAsserted: bool,
    done: bool,
    ret: int,
    inAcc: List[int],
    ops: int,
  }

  var st: PSt

  action init = all {
    st' = {
      res: [], esc: false, nul: false, oob: false, escClose: false,
      asserted: false, closeAsserted: false, done: false, ret: 0, inAcc: [], ops: 0,
    },
  }

  pure def finish(s: PSt, ret: int): PSt = { ...s, done: true, ret: ret }

  pure def writeByte(s: PSt, b: int): PSt = {
    if (s.res.length() < LEN) {
      { ...s, res: s.res.append(b) }
    } else {
      finish({ ...s, asserted: true }, -2)
    }
  }

  pure def closeStr(s: PSt): PSt = {
    if (MUT == "nonul") {
      finish(s, s.res.length() + 1)
    } else if (s.res.length() < LEN) {
      finish(s, s.res.length() + 1)
    } else {
      finish({ ...s, asserted: true, closeAsserted: true }, -2)
    }
  }

  pure def escQExit(s: PSt): PSt = {
    val s1 = writeByte(s, 34)
    if (s1.done) {
      s1
    } else {
      closeStr({ ...s1, escClose: true })
    }
  }

  action consume(s: int): bool = {
    if (st.done) {
      all { false, st' = st }
    } else if (s == PAST) {
      all {
        st.nul,
        st.ops < MAXOPS,
        st' = { ...finish(st, 0), oob: true, ops: st.ops + 1 },
      }
    } else if (st.nul) {
      all {
        st.ops < MAXOPS,
        st' = { ...finish(st, 0), oob: true, inAcc: st.inAcc.append(s), ops: st.ops + 1 },
      }
    } else if (st.esc) {
      if (s == NUL) {
        all {
          st.ops < MAXOPS,
          st' = { ...finish(st, -1), inAcc: st.inAcc.append(s), nul: true, esc: false, ops: st.ops + 1 },
        }
      } else if (s == SYM_Q) {
        if (MUT != "cur") {
          all {
            st.ops < MAXOPS,
            st' = { ...writeByte({ ...st, esc: false }, 34),
                inAcc: st.inAcc.append(s), ops: st.ops + 1 },
          }
        } else {
          all {
            st.ops < MAXOPS,
            st' = escQExit({ ...st, inAcc: st.inAcc.append(s), ops: st.ops + 1 }),
          }
        }
      } else if (s.in(Set(SYM_BS, SYM_B, SYM_F, SYM_N))) {
        all {
          st.ops < MAXOPS,
          st' = { ...writeByte({ ...st, esc: false }, escCode(s)),
              inAcc: st.inAcc.append(s), ops: st.ops + 1 },
        }
      } else {
        all {
          st.ops < MAXOPS,
          st' = { ...finish(st, -1), inAcc: st.inAcc.append(s), esc: false, ops: st.ops + 1 },
        }
      }
    } else if (s == SYM_Q) {
      all {
        st.ops < MAXOPS,
        st' = closeStr({ ...st, inAcc: st.inAcc.append(s), ops: st.ops + 1 }),
      }
    } else if (s == SYM_BS) {
      all {
        st.ops < MAXOPS,
        st' = { ...st, esc: true, inAcc: st.inAcc.append(s), ops: st.ops + 1 },
      }
    } else if (s == NUL) {
      if (MUT != "cur") {
        all {
          st.ops < MAXOPS,
          st' = { ...finish(st, -1), inAcc: st.inAcc.append(s), nul: true, ops: st.ops + 1 },
        }
      } else {
        all {
          st.ops < MAXOPS,
          st' = { ...writeByte(st, 0), nul: true, inAcc: st.inAcc.append(s), ops: st.ops + 1 },
        }
      }
    } else {
      all {
        s.in(Set(SYM_A, SYM_N, SYM_B, SYM_F)),
        st.ops < MAXOPS,
        st' = { ...writeByte(st, rawCode(s)), inAcc: st.inAcc.append(s), ops: st.ops + 1 },
      }
    }
  }

  action step = any {
    consume(SYM_A), consume(SYM_N), consume(SYM_B), consume(SYM_F),
    consume(SYM_Q), consume(SYM_BS),
    consume(NUL), consume(PAST),
  }

  val vars = (st)

  val witnessAssert = st.asserted

  val witnessCloseAssert = st.closeAsserted and st.res.length() == LEN

  invariant invNoOob = not(st.oob)

  invariant invNoEscClose = not(st.escClose)

  val refUnesc = unescSpecBounded(st.inAcc, LEN)

  invariant invUnescapeEqRef = not(st.done) or st.ret < 0
      or (refUnesc.ok and resEq(st.res, refUnesc.res) and st.ret == st.res.length() + 1)

  invariant invAll = all {
    st.res.length() <= LEN,
    st.ops <= MAXOPS,
    st.done implies (st.ret != 0 or st.oob or st.asserted),
    (st.done and st.ret > 0) implies (st.res.length() <= LEN - 1 and st.ret <= LEN),
  }
}

module vsf_json {
  import vsf_json_parse_core(LEN = 5, MAXOPS = 8, MUT = "cur").*
}

module vsf_json_fixed {
  import vsf_json_parse_core(LEN = 5, MAXOPS = 8, MUT = "fixed").*
}

module vsf_json_m_nonul {
  import vsf_json_parse_core(LEN = 5, MAXOPS = 8, MUT = "nonul").*
}

module vsf_json_gen_core {
  import vsf_json_ref.*
  const CB: int
  const MAXOPS: int
  const MUT: str

  pure val V_A = 97
  pure val V_Q = 34
  pure val V_BS = 92
  pure val V_B = 8
  pure val V_F = 12
  pure val V_N = 10
  pure val VSET = Set(V_A, V_Q, V_BS, V_B, V_F, V_N)

  pure def genUnit(v: int): List[int] = {
    if (v == V_Q) {
      if (MUT == "noesc") [SYM_Q] else [SYM_BS, SYM_Q]
    } else if (v == V_F) {
      if (MUT == "fixed") [SYM_BS, SYM_F] else [SYM_BS, SYM_B]
    } else if (v == V_BS) {
      [SYM_BS, SYM_BS]
    } else if (v == V_B) {
      [SYM_BS, SYM_B]
    } else if (v == V_N) {
      [SYM_BS, SYM_N]
    } else {
      [SYM_A]
    }
  }

  type GSt = {
    acc: List[int],
    jb: List[int],
    used: int,
    failed: bool,
    done: bool,
    ops: int,
  }

  var gt: GSt

  action init = all {
    CB >= 2,
    gt' = {
      acc: [], jb: [SYM_Q], used: 1, failed: false, done: false, ops: 0,
    },
  }

  pure def sink(s: GSt, bytes: List[int]): GSt = {
    val n = bytes.length()
    if (CB - s.used < n + 1) {
      { ...s, failed: true }
    } else {
      { ...s, jb: s.jb.concat(bytes), used: s.used + n }
    }
  }

  action genChar(v: int): bool = all {
    not(gt.done),
    not(gt.failed),
    gt.ops < MAXOPS,
    v.in(VSET),
    gt' = { ...sink(gt, genUnit(v)), acc: gt.acc.append(v), ops: gt.ops + 1 },
  }

  action endGen(): bool = all {
    not(gt.done),
    not(gt.failed),
    gt.ops < MAXOPS,
    gt' = {
      ...sink(gt, [SYM_Q]),
      done: not(sink(gt, [SYM_Q]).failed),
      ops: gt.ops + 1,
    },
  }

  action gstep = any {
    genChar(V_A), genChar(V_Q), genChar(V_BS),
    genChar(V_B), genChar(V_F), genChar(V_N),
    endGen,
  }

  val gvars = (gt)

  val witnessBufFull = gt.failed

  val rtUnesc = unescSpec(gt.jb.slice(1, gt.jb.length()))

  invariant invRoundTrip = not(gt.done) or gt.failed
      or (rtUnesc.ok and resEq(rtUnesc.res, gt.acc))

  invariant invAll = all {
    gt.used <= CB - 1,
    gt.jb.length() == gt.used,
    gt.done implies (gt.failed or gt.jb[gt.jb.length() - 1] == SYM_Q),
  }
}

module vsf_json_gen {
  import vsf_json_gen_core(CB = 4, MAXOPS = 4, MUT = "std").*
}

module vsf_json_gen_fixed {
  import vsf_json_gen_core(CB = 16, MAXOPS = 4, MUT = "fixed").*
}

module vsf_json_gen_rt {
  import vsf_json_gen_core(CB = 16, MAXOPS = 4, MUT = "std").*
}

module vsf_json_m_noesc {
  import vsf_json_gen_core(CB = 16, MAXOPS = 4, MUT = "noesc").*
}

module vsf_json_numfmt_core {
  const BUF_CAP: int
  const MAX_REQ: int
  const MAXOPS: int
  const MUT: str

  type NSt = {
    cbCalled: bool,
    lastCbLen: int,
    lastReqLen: int,
    lastTrunc: bool,
    lastRet: int,
    result: bool,
    ops: int,
  }

  var nt: NSt

  action init = all {
    BUF_CAP >= 2,
    MAX_REQ >= BUF_CAP,
    nt' = {
      cbCalled: false,
      lastCbLen: 0,
      lastReqLen: 0,
      lastTrunc: false,
      lastRet: 0,
      result: true,
      ops: 0,
    },
  }

  action fmtNum(reqLen: int, cbFail: bool): bool = {
    val invalid = reqLen < 0 or reqLen >= BUF_CAP
    val trunc = reqLen >= BUF_CAP
    if (MUT == "fixed" and invalid) {
      all {
        nt.ops < MAXOPS,
        nt' = {
          cbCalled: false,
          lastCbLen: 0,
          lastReqLen: reqLen,
          lastTrunc: trunc,
          lastRet: -1,
          result: false,
          ops: nt.ops + 1,
        },
      }
    } else {
      all {
        nt.ops < MAXOPS,
        nt' = {
          cbCalled: true,
          lastCbLen: reqLen,
          lastReqLen: reqLen,
          lastTrunc: trunc,
          lastRet: if (cbFail) -1 else 0,
          result: if (cbFail) false else nt.result,
          ops: nt.ops + 1,
        },
      }
    }
  }

  action nstep = {
    nondet reqLen = (-1).to(MAX_REQ).oneOf()
    nondet cbFail = Set(false, true).oneOf()
    fmtNum(reqLen, cbFail)
  }

  val nvars = (nt)

  val witnessTruncRejected = nt.lastTrunc and not(nt.cbCalled) and nt.lastRet < 0 and not(nt.result)

  invariant invCbLenInBounds = not(nt.cbCalled) or (nt.lastCbLen >= 0 and nt.lastCbLen < BUF_CAP)

  invariant invFmtAll = all {
    nt.ops <= MAXOPS,
    invCbLenInBounds,
    (nt.lastTrunc and not(nt.cbCalled)) implies (nt.lastRet < 0 and not(nt.result)),
  }
}

module vsf_json_numfmt {
  import vsf_json_numfmt_core(BUF_CAP = 8, MAX_REQ = 12, MAXOPS = 4, MUT = "fixed").*
}

module vsf_json_m_numfmt_unchecked {
  import vsf_json_numfmt_core(BUF_CAP = 8, MAX_REQ = 12, MAXOPS = 4, MUT = "unchecked_len").*
}
