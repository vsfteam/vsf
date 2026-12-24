// @quint-json {"repo": "vsf", "suite": "utilities", "entries": [{"id": "vsf_simple_sscanf_base", "main": "vsf_simple_sscanf", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §simple_sscanf", "smoke": true}, {"id": "vsf_simple_sscanf_m_init_skip", "main": "vsf_simple_sscanf_m_init_skip", "expect": "violation", "invariants": ["invValsRef"], "source": "test/spec/quint/README.md §simple_sscanf", "smoke": true}, {"id": "vsf_simple_sscanf_m_i_base10", "main": "vsf_simple_sscanf_m_i_base10", "expect": "violation", "invariants": ["invValsRef"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_no_eof_fail", "main": "vsf_simple_sscanf_m_no_eof_fail", "expect": "violation", "invariants": ["invNoBadWrite"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_s_oob", "main": "vsf_simple_sscanf_m_s_oob", "expect": "violation", "invariants": ["invNoInputOob"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_lone_pct", "main": "vsf_simple_sscanf_m_lone_pct", "expect": "violation", "invariants": ["invNoFmtOob"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_star_todo", "main": "vsf_simple_sscanf_m_star_todo", "expect": "violation", "invariants": ["invRetRef"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_int_wrong_val", "main": "vsf_simple_sscanf_m_int_wrong_val", "expect": "violation", "invariants": ["invValsRef"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_str_swap_chars", "main": "vsf_simple_sscanf_m_str_swap_chars", "expect": "violation", "invariants": ["invValsRef"], "source": "VSF spec vsf_simple_sscanf"}]}
module vsf_simple_sscanf_ref {
  pure val C_NUL = 0
  pure val C_SP = 1
  pure val C_TAB = 2
  pure val C_PLUS = 3
  pure val C_MINUS = 4
  pure val C_0 = 5
  pure val C_1 = 6
  pure val C_7 = 7
  pure val C_8 = 8
  pure val C_X = 9
  pure val C_A = 10
  pure val C_Z = 11
  pure val C_PCT = 12
  pure val C_COLON = 13

  pure val D_WS = 1
  pure val D_LIT = 2
  pure val D_DEC = 3
  pure val D_INT = 4
  pure val D_UINT = 5
  pure val D_HEX = 6
  pure val D_OCT = 7
  pure val D_CHAR = 8
  pure val D_STR = 9
  pure val D_N = 10
  pure val D_LONE_PCT = 11

  pure val OUT_INT = 1
  pure val OUT_CHAR = 2
  pure val OUT_STR = 3
  pure val OUT_N = 4

  type FmtDir = {
    kind: int,
    width: int,
    suppress: bool,
    lit: int,
  }

  type OutItem = {
    kind: int,
    intVal: int,
    chars: List[int],
    nulTerminated: bool,
  }

  type IntParseRes = {
    ok: bool,
    eof: bool,
    nextPos: int,
    value: int,
  }

  type StrParseRes = {
    ok: bool,
    eof: bool,
    nextPos: int,
    chars: List[int],
  }

  type RefScanRes = {
    pos: int,
    assigned: int,
    failed: bool,
    eofFail: bool,
    outs: List[OutItem],
    ret: int,
  }

  pure def mkDir(kind: int, width: int, suppress: bool, lit: int): FmtDir =
    { kind: kind, width: width, suppress: suppress, lit: lit }

  pure def mkOutInt(v: int): OutItem =
    { kind: OUT_INT, intVal: v, chars: [], nulTerminated: false }

  pure def mkOutChar(cs: List[int]): OutItem =
    { kind: OUT_CHAR, intVal: 0, chars: cs, nulTerminated: false }

  pure def mkOutStr(cs: List[int], nulTerm: bool): OutItem =
    { kind: OUT_STR, intVal: 0, chars: if (nulTerm) cs.append(C_NUL) else cs, nulTerminated: nulTerm }

  pure def mkOutN(pos: int): OutItem =
    { kind: OUT_N, intVal: pos, chars: [], nulTerminated: false }

  pure def isWs(c: int): bool =
    c == C_SP or c == C_TAB

  pure def digitVal(c: int, radix: int): int = {
    val d =
      if (c == C_0) 0
      else if (c == C_1) 1
      else if (c == C_7) 7
      else if (c == C_8) 8
      else if (c == C_A) 10
      else -1
    if (d >= 0 and d < radix) d else -1
  }

  pure def minInt(a: int, b: int): int =
    if (a < b) a else b

  pure def listSlice(xs: List[int], start: int, stop: int): List[int] =
    if (stop <= start) []
    else range(start, stop).foldl([], (acc, i) => acc.append(xs[i]))

  pure def skipWs(inp: List[int], start: int): int = {
    val n = inp.length()
    val res = range(start, n).foldl({ pos: start, stop: false }, (acc, i) => {
      if (acc.stop) acc
      else if (isWs(inp[i])) { pos: i + 1, stop: false }
      else { ...acc, stop: true }
    })
    res.pos
  }

  pure def parseDigits(inp: List[int], start: int, limit: int, radix: int): { nextPos: int, count: int, value: int } = {
    val res = range(start, limit).foldl({ nextPos: start, count: 0, value: 0, stop: false }, (acc, i) => {
      if (acc.stop) acc
      else {
        val d = digitVal(inp[i], radix)
        if (d < 0) { ...acc, stop: true }
        else { nextPos: i + 1, count: acc.count + 1, value: acc.value * radix + d, stop: false }
      }
    })
    { nextPos: res.nextPos, count: res.count, value: res.value }
  }

  pure def parseIntRef(inp: List[int], start: int, width: int, baseRadix: int): IntParseRes = {
    val n = inp.length()
    val p0 = skipWs(inp, start)
    if (p0 >= n) {
      { ok: false, eof: true, nextPos: p0, value: 0 }
    } else {
      val lim = if (width > 0) minInt(n, p0 + width) else n
      val hasSign = p0 < lim and (inp[p0] == C_PLUS or inp[p0] == C_MINUS)
      val neg = hasSign and inp[p0] == C_MINUS
      val p1 = if (hasSign) p0 + 1 else p0
      if (p1 >= lim) {
        { ok: false, eof: false, nextPos: p0, value: 0 }
      } else {
        val has0x =
          p1 + 1 < lim and inp[p1] == C_0 and inp[p1 + 1] == C_X
        val radix =
          if (baseRadix != 0) baseRadix
          else if (has0x) 16
          else if (inp[p1] == C_0) 8
          else 10
        val p2 =
          if ((baseRadix == 0 or baseRadix == 16) and has0x) p1 + 2
          else p1
        val d = parseDigits(inp, p2, lim, radix)
        if (d.count == 0) {
          { ok: false, eof: false, nextPos: p0, value: 0 }
        } else {
          val v = if (neg) -d.value else d.value
          { ok: true, eof: false, nextPos: d.nextPos, value: v }
        }
      }
    }
  }

  pure def parseStrRef(inp: List[int], start: int, width: int): StrParseRes = {
    val n = inp.length()
    val p0 = skipWs(inp, start)
    if (p0 >= n) {
      { ok: false, eof: true, nextPos: p0, chars: [] }
    } else {
      val lim = if (width > 0) minInt(n, p0 + width) else n
      val res = range(p0, lim).foldl({ nextPos: p0, chars: [], stop: false }, (acc, i) => {
        if (acc.stop) acc
        else if (isWs(inp[i])) { ...acc, stop: true }
        else { nextPos: i + 1, chars: acc.chars.append(inp[i]), stop: false }
      })
      if (res.chars.length() == 0) {
        { ok: false, eof: false, nextPos: p0, chars: [] }
      } else {
        { ok: true, eof: false, nextPos: res.nextPos, chars: res.chars }
      }
    }
  }

  pure def stepRefDir(acc: RefScanRes, d: FmtDir, inp: List[int]): RefScanRes = {
    val n = inp.length()
    if (acc.failed) {
      acc
    } else if (d.kind == D_WS) {
      { ...acc, pos: skipWs(inp, acc.pos) }
    } else if (d.kind == D_LIT) {
      val p = if (d.lit == C_PCT) skipWs(inp, acc.pos) else acc.pos
      if (p >= n) {
        { ...acc, pos: p, failed: true, eofFail: acc.assigned == 0 }
      } else if (inp[p] == d.lit) {
        { ...acc, pos: p + 1 }
      } else {
        { ...acc, pos: p, failed: true, eofFail: false }
      }
    } else if (d.kind == D_DEC or d.kind == D_INT or d.kind == D_UINT or d.kind == D_HEX or d.kind == D_OCT) {
      val rdx =
        if (d.kind == D_DEC or d.kind == D_UINT) 10
        else if (d.kind == D_INT) 0
        else if (d.kind == D_HEX) 16
        else 8
      val r = parseIntRef(inp, acc.pos, d.width, rdx)
      if (not(r.ok)) {
        { ...acc, pos: r.nextPos, failed: true, eofFail: acc.assigned == 0 and r.eof }
      } else if (d.suppress) {
        { ...acc, pos: r.nextPos }
      } else {
        { ...acc, pos: r.nextPos, assigned: acc.assigned + 1, outs: acc.outs.append(mkOutInt(r.value)) }
      }
    } else if (d.kind == D_CHAR) {
      val w = if (d.width > 0) d.width else 1
      if (acc.pos + w > n) {
        { ...acc, failed: true, eofFail: acc.assigned == 0 }
      } else if (d.suppress) {
        { ...acc, pos: acc.pos + w }
      } else {
        {
          ...acc,
          pos: acc.pos + w,
          assigned: acc.assigned + 1,
          outs: acc.outs.append(mkOutChar(listSlice(inp, acc.pos, acc.pos + w))),
        }
      }
    } else if (d.kind == D_STR) {
      val r = parseStrRef(inp, acc.pos, d.width)
      if (not(r.ok)) {
        { ...acc, pos: r.nextPos, failed: true, eofFail: acc.assigned == 0 and r.eof }
      } else if (d.suppress) {
        { ...acc, pos: r.nextPos }
      } else {
        {
          ...acc,
          pos: r.nextPos,
          assigned: acc.assigned + 1,
          outs: acc.outs.append(mkOutStr(r.chars, true)),
        }
      }
    } else if (d.kind == D_N) {
      if (d.suppress) acc
      else { ...acc, outs: acc.outs.append(mkOutN(acc.pos)) }
    } else {
      { ...acc, failed: true, eofFail: false }
    }
  }

  pure def refScan(fmt: List[FmtDir], inp: List[int]): RefScanRes = {
    val initAcc = { pos: 0, assigned: 0, failed: false, eofFail: false, outs: [], ret: 0 }
    val fin = fmt.foldl(initAcc, (acc, d) => stepRefDir(acc, d, inp))
    val ret = if (fin.eofFail and fin.assigned == 0) -1 else fin.assigned
    { ...fin, ret: ret }
  }

  pure def listIntEq(a: List[int], b: List[int]): bool =
    a.length() == b.length()
    and range(0, a.length()).foldl(true, (ok, k) => ok and a[k] == b[k])

  pure def outItemEq(a: OutItem, b: OutItem): bool =
    a.kind == b.kind
    and a.intVal == b.intVal
    and a.nulTerminated == b.nulTerminated
    and listIntEq(a.chars, b.chars)

  pure def outsEq(a: List[OutItem], b: List[OutItem]): bool =
    a.length() == b.length()
    and range(0, a.length()).foldl(true, (ok, k) => ok and outItemEq(a[k], b[k]))
}

module vsf_simple_sscanf_core {
  import vsf_simple_sscanf_ref.*
  const MUT: str

  pure val FMT_CASES: List[List[FmtDir]] = [
    [mkDir(D_DEC, 0, false, 0)],
    [mkDir(D_INT, 0, false, 0)],
    [mkDir(D_UINT, 0, false, 0)],
    [mkDir(D_HEX, 0, false, 0)],
    [mkDir(D_OCT, 0, false, 0)],
    [mkDir(D_DEC, 2, false, 0)],
    [mkDir(D_CHAR, 0, false, 0)],
    [mkDir(D_STR, 0, false, 0)],
    [mkDir(D_STR, 2, false, 0)],
    [mkDir(D_DEC, 0, true, 0), mkDir(D_DEC, 0, false, 0)],
    [mkDir(D_DEC, 0, false, 0), mkDir(D_N, 0, false, 0)],
    [mkDir(D_LIT, 0, false, C_PCT), mkDir(D_DEC, 0, false, 0)],
    [mkDir(D_LIT, 0, false, C_COLON), mkDir(D_DEC, 0, false, 0)],
    [mkDir(D_DEC, 0, false, 0), mkDir(D_WS, 0, false, 0), mkDir(D_DEC, 0, false, 0)],
    [mkDir(D_DEC, 0, false, 0), mkDir(D_LONE_PCT, 0, false, 0)],
    [mkDir(D_CHAR, 2, false, 0)],
  ]

  pure val INP_CASES: List[List[int]] = [
    [],
    [C_SP],
    [C_SP, C_1],
    [C_MINUS, C_7],
    [C_0, C_X, C_1, C_A],
    [C_0, C_1, C_0],
    [C_1, C_7, C_8],
    [C_Z],
    [C_PCT, C_1],
    [C_COLON, C_1],
    [C_1, C_SP, C_7],
    [C_A, C_Z],
  ]

  pure val FMT_IDS = Set(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)
  pure val INP_IDS = Set(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11)

  type ScanSt = {
    fmtId: int,
    inpId: int,
    fi: int,
    si: int,
    assigned: int,
    outs: List[OutItem],
    done: bool,
    ret: int,
    oobInput: bool,
    oobFmt: bool,
    badWrite: bool,
  }

  var st: ScanSt

  pure def implIsSpace(c: int): bool =
    c == C_SP or c == C_TAB

  pure def implSkipSpace(inp: List[int], start: int): int = {
    val len = inp.length()
    val scan = range(start, len).foldl({ idx: start, halted: false }, (acc, i) => {
      if (acc.halted) acc
      else if (implIsSpace(inp[i])) { idx: i + 1, halted: false }
      else { ...acc, halted: true }
    })
    scan.idx
  }

  pure def implDecodeDigit(c: int, radix: int): int = {
    val raw =
      if (c == C_0) 0
      else if (c == C_1) 1
      else if (c == C_7) 7
      else if (c == C_8) 8
      else if (c == C_A) 10
      else -1
    if (raw >= 0 and raw < radix) raw else -1
  }

  pure def implScanInt(inp: List[int], start: int, width: int, baseRadix: int): IntParseRes = {
    val len = inp.length()
    val p0 = implSkipSpace(inp, start)
    if (p0 >= len) {
      { ok: false, eof: true, nextPos: p0, value: 0 }
    } else {
      val endBound = if (width > 0 and p0 + width < len) p0 + width else len
      val neg = inp[p0] == C_MINUS
      val afterSign = if (inp[p0] == C_PLUS or inp[p0] == C_MINUS) p0 + 1 else p0
      if (afterSign >= endBound) {
        { ok: false, eof: false, nextPos: p0, value: 0 }
      } else {
        val hasHexPref = afterSign + 1 < endBound and inp[afterSign] == C_0 and inp[afterSign + 1] == C_X
        val effRadix =
          if (baseRadix != 0) baseRadix
          else if (hasHexPref) 16
          else if (inp[afterSign] == C_0) 8
          else 10
        val digitStart =
          if ((baseRadix == 0 or baseRadix == 16) and hasHexPref) afterSign + 2
          else afterSign
        val loop = range(digitStart, endBound).foldl({ pos: digitStart, cnt: 0, acc: 0, stopped: false }, (st0, i) => {
          if (st0.stopped) st0
          else {
            val dv = implDecodeDigit(inp[i], effRadix)
            if (dv < 0) { ...st0, stopped: true }
            else { pos: i + 1, cnt: st0.cnt + 1, acc: st0.acc * effRadix + dv, stopped: false }
          }
        })
        if (loop.cnt == 0) {
          { ok: false, eof: false, nextPos: p0, value: 0 }
        } else {
          val signedVal = if (neg) -loop.acc else loop.acc
          val outVal = if (MUT == "m_int_wrong_val") signedVal + 1 else signedVal
          { ok: true, eof: false, nextPos: loop.pos, value: outVal }
        }
      }
    }
  }

  pure def implSwapFirstTwo(cs: List[int]): List[int] = {
    val n = cs.length()
    if (n < 2) cs
    else {
      val restChars = if (n > 2) range(2, n).foldl([], (acc, i) => acc.append(cs[i])) else []
      restChars.foldl([cs[1], cs[0]], (acc, x) => acc.append(x))
    }
  }

  pure def implScanStr(inp: List[int], start: int, width: int): StrParseRes = {
    val len = inp.length()
    val p0 = implSkipSpace(inp, start)
    if (p0 >= len) {
      { ok: false, eof: true, nextPos: p0, chars: [] }
    } else {
      val endBound = if (width > 0 and p0 + width < len) p0 + width else len
      val loop = range(p0, endBound).foldl({ pos: p0, buf: [], stopped: false }, (st0, i) => {
        if (st0.stopped) st0
        else if (implIsSpace(inp[i])) { ...st0, stopped: true }
        else { pos: i + 1, buf: st0.buf.append(inp[i]), stopped: false }
      })
      if (loop.buf.length() == 0) {
        { ok: false, eof: false, nextPos: p0, chars: [] }
      } else {
        val outBuf =
          if (MUT == "m_str_swap_chars") implSwapFirstTwo(loop.buf)
          else loop.buf
        { ok: true, eof: false, nextPos: loop.pos, chars: outBuf }
      }
    }
  }

  pure def implCopyChars(inp: List[int], start: int, count: int): List[int] =
    range(start, start + count).foldl([], (acc, i) => acc.append(inp[i]))

  action init = {
    nondet fId = oneOf(FMT_IDS)
    nondet iId = oneOf(INP_IDS)
    val inp = INP_CASES[iId]
    val initSi = if (MUT == "cur_init_skip") implSkipSpace(inp, 0) else 0
    all {
      st' = {
        fmtId: fId,
        inpId: iId,
        fi: 0,
        si: initSi,
        assigned: 0,
        outs: [],
        done: false,
        ret: 0,
        oobInput: false,
        oobFmt: false,
        badWrite: false,
      },
    }
  }

  pure def finish(s: ScanSt, eofFail: bool): ScanSt = {
    val ret =
      if (eofFail and s.assigned == 0 and MUT != "cur_no_eof_fail") -1
      else s.assigned
    { ...s, done: true, ret: ret }
  }

  pure def execDir(s: ScanSt): ScanSt = {
    val fmt = FMT_CASES[s.fmtId]
    val inp = INP_CASES[s.inpId]
    val n = inp.length()
    if (s.fi >= fmt.length()) {
      finish(s, false)
    } else {
      val d = fmt[s.fi]
      val nextFi = s.fi + 1
      if (d.kind == D_WS) {
        { ...s, fi: nextFi, si: implSkipSpace(inp, s.si) }
      } else if (d.kind == D_LIT) {
        val p = if (d.lit == C_PCT) implSkipSpace(inp, s.si) else s.si
        if (p >= n) {
          finish({ ...s, fi: nextFi, si: p }, true)
        } else if (inp[p] == d.lit) {
          { ...s, fi: nextFi, si: p + 1 }
        } else {
          finish({ ...s, fi: nextFi, si: p }, false)
        }
      } else if (d.kind == D_DEC or d.kind == D_INT or d.kind == D_UINT or d.kind == D_HEX or d.kind == D_OCT) {
        val rdx =
          if (d.kind == D_DEC or d.kind == D_UINT) 10
          else if (d.kind == D_INT) (if (MUT == "cur_i_base10") 10 else 0)
          else if (d.kind == D_HEX) 16
          else 8
        val r = implScanInt(inp, s.si, d.width, rdx)
        if (d.suppress and MUT == "cur_star_todo") {
          finish({ ...s, fi: nextFi }, false)
        } else if (not(r.ok)) {
          if (MUT == "cur_no_eof_fail") {
            if (d.suppress) {
              { ...s, fi: nextFi, si: r.nextPos }
            } else {
              { ...s, fi: nextFi, si: r.nextPos, assigned: s.assigned + 1,
                outs: s.outs.append(mkOutInt(0)), badWrite: true }
            }
          } else {
            finish({ ...s, fi: nextFi, si: r.nextPos }, r.eof)
          }
        } else if (d.suppress) {
          { ...s, fi: nextFi, si: r.nextPos }
        } else {
          { ...s, fi: nextFi, si: r.nextPos, assigned: s.assigned + 1, outs: s.outs.append(mkOutInt(r.value)) }
        }
      } else if (d.kind == D_CHAR) {
        val w = if (d.width > 0) d.width else 1
        if (s.si + w > n) {
          finish({ ...s, fi: nextFi }, true)
        } else if (d.suppress) {
          { ...s, fi: nextFi, si: s.si + w }
        } else {
          {
            ...s,
            fi: nextFi,
            si: s.si + w,
            assigned: s.assigned + 1,
            outs: s.outs.append(mkOutChar(implCopyChars(inp, s.si, w))),
          }
        }
      } else if (d.kind == D_STR) {
        if (MUT == "cur_s_oob") {
          val effW = if (d.width > 0) d.width - 1 else 0
          val r = implScanStr(inp, s.si, effW)
          val hitOob = (d.width == 0) and (r.nextPos == n)
          if (hitOob) {
            finish({ ...s, fi: nextFi, si: r.nextPos, oobInput: true }, false)
          } else if (not(r.ok)) {
            finish({ ...s, fi: nextFi, si: r.nextPos }, r.eof)
          } else if (d.suppress) {
            { ...s, fi: nextFi, si: r.nextPos }
          } else {
            {
              ...s,
              fi: nextFi,
              si: r.nextPos,
              assigned: s.assigned + 1,
              outs: s.outs.append(mkOutStr(r.chars, true)),
            }
          }
        } else {
          val r = implScanStr(inp, s.si, d.width)
          if (not(r.ok)) {
            finish({ ...s, fi: nextFi, si: r.nextPos }, r.eof)
          } else if (d.suppress) {
            { ...s, fi: nextFi, si: r.nextPos }
          } else {
            {
              ...s,
              fi: nextFi,
              si: r.nextPos,
              assigned: s.assigned + 1,
              outs: s.outs.append(mkOutStr(r.chars, true)),
            }
          }
        }
      } else if (d.kind == D_N) {
        if (d.suppress) { ...s, fi: nextFi }
        else { ...s, fi: nextFi, outs: s.outs.append(mkOutN(s.si)) }
      } else {
        if (MUT == "cur_lone_pct") {
          finish({ ...s, fi: nextFi, oobFmt: true }, false)
        } else {
          finish({ ...s, fi: nextFi }, false)
        }
      }
    }
  }

  action step = all {
    not(st.done),
    st' = execDir(st),
  }

  val curFmt = FMT_CASES[st.fmtId]
  val curInp = INP_CASES[st.inpId]
  val refRes = refScan(curFmt, curInp)

  invariant invNoInputOob = not(st.oobInput)
  invariant invNoFmtOob = not(st.oobFmt)
  invariant invNoBadWrite = not(st.badWrite)
  invariant invBounds =
    st.fi >= 0 and st.fi <= curFmt.length()
    and st.si >= 0 and st.si <= curInp.length()
    and st.assigned >= 0
  invariant invStrNulTerminated =
    st.outs.foldl(true, (ok, outEntry) =>
      ok and (outEntry.kind != OUT_STR or (
        outEntry.nulTerminated
        and outEntry.chars.length() >= 2
        and outEntry.chars[outEntry.chars.length() - 1] == C_NUL
      ))
    )
  invariant invRetRef = st.done implies (st.ret == refRes.ret)
  invariant invValsRef = st.done implies (outsEq(st.outs, refRes.outs) and st.si == refRes.pos)

  invariant invAll = all {
    invNoInputOob,
    invNoFmtOob,
    invNoBadWrite,
    invBounds,
    invStrNulTerminated,
    invRetRef,
    invValsRef,
  }

  val witnessIntDec = st.done and st.fmtId == 0 and st.inpId == 3 and st.ret == 1 and outsEq(st.outs, [mkOutInt(-7)])
  val witnessIntAutoHex = st.done and st.fmtId == 1 and st.inpId == 4 and st.ret == 1 and outsEq(st.outs, [mkOutInt(26)])
  val witnessIntAutoOct = st.done and st.fmtId == 1 and st.inpId == 5 and st.ret == 1 and outsEq(st.outs, [mkOutInt(8)])
  val witnessWidthInt = st.done and st.fmtId == 5 and st.inpId == 6 and st.ret == 1 and outsEq(st.outs, [mkOutInt(17)]) and st.si == 2
  val witnessCharWs = st.done and st.fmtId == 6 and st.inpId == 2 and st.ret == 1 and outsEq(st.outs, [mkOutChar([C_SP])]) and st.si == 1
  val witnessStrWidth = st.done and st.fmtId == 8 and st.inpId == 11 and st.ret == 1 and outsEq(st.outs, [mkOutStr([C_A, C_Z], true)]) and st.si == 2
  val witnessSuppress = st.done and st.fmtId == 9 and st.inpId == 10 and st.ret == 1 and outsEq(st.outs, [mkOutInt(7)])
  val witnessCountN = st.done and st.fmtId == 10 and st.inpId == 10 and st.ret == 1 and outsEq(st.outs, [mkOutInt(1), mkOutN(1)])
  val witnessPercentLit = st.done and st.fmtId == 11 and st.inpId == 8 and st.ret == 1 and outsEq(st.outs, [mkOutInt(1)])
  val witnessEofEmpty = st.done and st.fmtId == 0 and st.inpId == 0 and st.ret == -1
  val witnessMatchFail = st.done and st.fmtId == 0 and st.inpId == 7 and st.ret == 0
  val witnessTrailingPct = st.done and st.fmtId == 14 and st.inpId == 10 and st.ret == 1 and outsEq(st.outs, [mkOutInt(1)]) and not(st.oobFmt)
}

module vsf_simple_sscanf {
  import vsf_simple_sscanf_core(MUT = "fixed").*
}

module vsf_simple_sscanf_m_init_skip {
  import vsf_simple_sscanf_core(MUT = "cur_init_skip").*
}

module vsf_simple_sscanf_m_i_base10 {
  import vsf_simple_sscanf_core(MUT = "cur_i_base10").*
}

module vsf_simple_sscanf_m_no_eof_fail {
  import vsf_simple_sscanf_core(MUT = "cur_no_eof_fail").*
}

module vsf_simple_sscanf_m_s_oob {
  import vsf_simple_sscanf_core(MUT = "cur_s_oob").*
}

module vsf_simple_sscanf_m_lone_pct {
  import vsf_simple_sscanf_core(MUT = "cur_lone_pct").*
}

module vsf_simple_sscanf_m_star_todo {
  import vsf_simple_sscanf_core(MUT = "cur_star_todo").*
}

module vsf_simple_sscanf_m_int_wrong_val {
  import vsf_simple_sscanf_core(MUT = "m_int_wrong_val").*
}

module vsf_simple_sscanf_m_str_swap_chars {
  import vsf_simple_sscanf_core(MUT = "m_str_swap_chars").*
}
