// @quint-json {"repo": "vsf", "suite": "utilities", "entries": [{"id": "vsf_simple_sscanf_base", "main": "vsf_simple_sscanf", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §simple_sscanf", "smoke": true}, {"id": "vsf_simple_sscanf_m_init_skip", "main": "vsf_simple_sscanf_m_init_skip", "expect": "violation", "invariants": ["invValsRef"], "source": "test/spec/quint/README.md §simple_sscanf", "smoke": true}, {"id": "vsf_simple_sscanf_m_i_base10", "main": "vsf_simple_sscanf_m_i_base10", "expect": "violation", "invariants": ["invValsRef"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_no_eof_fail", "main": "vsf_simple_sscanf_m_no_eof_fail", "expect": "violation", "invariants": ["invNoBadWrite"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_s_oob", "main": "vsf_simple_sscanf_m_s_oob", "expect": "violation", "invariants": ["invNoInputOob"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_lone_pct", "main": "vsf_simple_sscanf_m_lone_pct", "expect": "violation", "invariants": ["invNoFmtOob"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_star_todo", "main": "vsf_simple_sscanf_m_star_todo", "expect": "violation", "invariants": ["invRetRef"], "source": "test/spec/quint/README.md §simple_sscanf"}, {"id": "vsf_simple_sscanf_m_int_wrong_val", "main": "vsf_simple_sscanf_m_int_wrong_val", "expect": "violation", "invariants": ["invValsRef"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_str_swap_chars", "main": "vsf_simple_sscanf_m_str_swap_chars", "expect": "violation", "invariants": ["invValsRef"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_skip_space_oob", "main": "vsf_simple_sscanf_m_skip_space_oob", "expect": "violation", "invariants": ["invNoInputOob"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_signed_isspace", "main": "vsf_simple_sscanf_m_signed_isspace", "expect": "violation", "invariants": ["invNoUbCharClass"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_0x_prefix_accept", "main": "vsf_simple_sscanf_m_0x_prefix_accept", "expect": "violation", "invariants": ["invRetRef"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_scanset_empty_ok", "main": "vsf_simple_sscanf_m_scanset_empty_ok", "expect": "violation", "invariants": ["invNoBadWrite"], "source": "VSF spec vsf_simple_sscanf"}, {"id": "vsf_simple_sscanf_m_len_mod_ignore", "main": "vsf_simple_sscanf_m_len_mod_ignore", "expect": "violation", "invariants": ["invValsRef"], "source": "VSF spec vsf_simple_sscanf"}]}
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
  pure val C_HI = 14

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
  pure val D_SCANSET = 12
  pure val D_LONE_STAR = 13

  pure val LEN_HH = -2
  pure val LEN_H = -1
  pure val LEN_DEF = 0
  pure val LEN_L = 1
  pure val LEN_LL = 2

  pure val OUT_INT = 1
  pure val OUT_CHAR = 2
  pure val OUT_STR = 3
  pure val OUT_N = 4

  type FmtDir = {
    kind: int,
    width: int,
    suppress: bool,
    lit: int,
    lenMod: int,
    scanNeg: bool,
    scanTag: int,
  }

  type OutItem = {
    kind: int,
    intVal: int,
    lenMod: int,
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

  pure def mkDirEx(
    kind: int,
    width: int,
    suppress: bool,
    lit: int,
    lenMod: int,
    scanNeg: bool,
    scanTag: int
  ): FmtDir =
    {
      kind: kind,
      width: width,
      suppress: suppress,
      lit: lit,
      lenMod: lenMod,
      scanNeg: scanNeg,
      scanTag: scanTag,
    }

  pure def mkDir(kind: int, width: int, suppress: bool, lit: int): FmtDir =
    mkDirEx(kind, width, suppress, lit, LEN_DEF, false, 0)

  pure def mkDirLen(kind: int, width: int, suppress: bool, lit: int, lenMod: int): FmtDir =
    mkDirEx(kind, width, suppress, lit, lenMod, false, 0)

  pure def mkScanDir(width: int, suppress: bool, scanNeg: bool, scanTag: int): FmtDir =
    mkDirEx(D_SCANSET, width, suppress, 0, LEN_DEF, scanNeg, scanTag)

  pure def mkOutIntLen(v: int, lenMod: int): OutItem =
    { kind: OUT_INT, intVal: v, lenMod: lenMod, chars: [], nulTerminated: false }

  pure def mkOutInt(v: int): OutItem =
    mkOutIntLen(v, LEN_DEF)

  pure def mkOutChar(cs: List[int]): OutItem =
    { kind: OUT_CHAR, intVal: 0, lenMod: LEN_DEF, chars: cs, nulTerminated: false }

  pure def mkOutStr(cs: List[int], nulTerm: bool): OutItem =
    { kind: OUT_STR, intVal: 0, lenMod: LEN_DEF, chars: if (nulTerm) cs.append(C_NUL) else cs, nulTerminated: nulTerm }

  pure def mkOutNLen(pos: int, lenMod: int): OutItem =
    { kind: OUT_N, intVal: pos, lenMod: lenMod, chars: [], nulTerminated: false }

  pure def mkOutN(pos: int): OutItem =
    mkOutNLen(pos, LEN_DEF)

  pure def isWs(c: int): bool =
    c == C_SP or c == C_TAB

  pure def isInSeq(c: int, scanTag: int): bool =
    if (scanTag == 1) (c == C_A or c == C_Z)
    else if (scanTag == 2) (c == C_0 or c == C_1)
    else false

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

  pure def effLimit(inpLen: int, bufSize: int): int =
    if (bufSize >= 0 and bufSize < inpLen) bufSize else inpLen

  pure def listSlice(xs: List[int], start: int, stop: int): List[int] =
    if (stop <= start) []
    else range(start, stop).foldl([], (acc, i) => acc.append(xs[i]))

  pure def skipWs(inp: List[int], start: int, n: int): int = {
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

  pure def parseIntRef(inp: List[int], start: int, n: int, width: int, baseRadix: int): IntParseRes = {
    val p0 = skipWs(inp, start, n)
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
        val has0x = p1 + 1 < lim and inp[p1] == C_0 and inp[p1 + 1] == C_X
        val bad0x = (baseRadix == 0 or baseRadix == 16) and has0x and (p1 + 2 >= lim or digitVal(inp[p1 + 2], 16) < 0)
        if (bad0x) {
          { ok: false, eof: false, nextPos: p0, value: 0 }
        } else {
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
  }

  pure def parseStrRef(inp: List[int], start: int, n: int, width: int): StrParseRes = {
    val p0 = skipWs(inp, start, n)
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

  pure def parseScanSetRef(inp: List[int], start: int, n: int, width: int, scanNeg: bool, scanTag: int): StrParseRes = {
    if (start >= n) {
      { ok: false, eof: true, nextPos: start, chars: [] }
    } else {
      val lim = if (width > 0) minInt(n, start + width) else n
      val res = range(start, lim).foldl({ nextPos: start, chars: [], stop: false }, (acc, i) => {
        if (acc.stop) acc
        else {
          val inSeq = isInSeq(inp[i], scanTag)
          val matchCh = (scanNeg and not(inSeq)) or (not(scanNeg) and inSeq)
          if (not(matchCh)) { ...acc, stop: true }
          else { nextPos: i + 1, chars: acc.chars.append(inp[i]), stop: false }
        }
      })
      if (res.chars.length() == 0) {
        { ok: false, eof: false, nextPos: start, chars: [] }
      } else {
        { ok: true, eof: false, nextPos: res.nextPos, chars: res.chars }
      }
    }
  }

  pure def stepRefDir(acc: RefScanRes, d: FmtDir, inp: List[int], n: int): RefScanRes = {
    if (acc.failed) {
      acc
    } else if (d.kind == D_WS) {
      { ...acc, pos: skipWs(inp, acc.pos, n) }
    } else if (d.kind == D_LIT) {
      val p = if (d.lit == C_PCT) skipWs(inp, acc.pos, n) else acc.pos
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
      val r = parseIntRef(inp, acc.pos, n, d.width, rdx)
      if (not(r.ok)) {
        { ...acc, pos: r.nextPos, failed: true, eofFail: acc.assigned == 0 and r.eof }
      } else if (d.suppress) {
        { ...acc, pos: r.nextPos }
      } else {
        { ...acc, pos: r.nextPos, assigned: acc.assigned + 1, outs: acc.outs.append(mkOutIntLen(r.value, d.lenMod)) }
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
      val r = parseStrRef(inp, acc.pos, n, d.width)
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
    } else if (d.kind == D_SCANSET) {
      val r = parseScanSetRef(inp, acc.pos, n, d.width, d.scanNeg, d.scanTag)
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
      else { ...acc, outs: acc.outs.append(mkOutNLen(acc.pos, d.lenMod)) }
    } else {
      { ...acc, failed: true, eofFail: false }
    }
  }

  pure def refScanEx(fmt: List[FmtDir], inp: List[int], bufSize: int): RefScanRes = {
    val n = effLimit(inp.length(), bufSize)
    val initAcc = { pos: 0, assigned: 0, failed: false, eofFail: false, outs: [], ret: 0 }
    val fin = fmt.foldl(initAcc, (acc, d) => stepRefDir(acc, d, inp, n))
    val ret = if (fin.eofFail and fin.assigned == 0) -1 else fin.assigned
    { ...fin, ret: ret }
  }

  pure def refScan(fmt: List[FmtDir], inp: List[int]): RefScanRes =
    refScanEx(fmt, inp, -1)

  pure def listIntEq(a: List[int], b: List[int]): bool =
    a.length() == b.length()
    and range(0, a.length()).foldl(true, (ok, k) => ok and a[k] == b[k])

  pure def outItemEq(a: OutItem, b: OutItem): bool =
    a.kind == b.kind
    and a.intVal == b.intVal
    and a.lenMod == b.lenMod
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
    [mkDirLen(D_DEC, 0, false, 0, LEN_HH)],
    [mkDirLen(D_DEC, 0, false, 0, LEN_H), mkDirLen(D_N, 0, false, 0, LEN_HH)],
    [mkScanDir(2, false, false, 1)],
    [mkScanDir(0, false, true, 2)],
    [mkDir(D_DEC, 0, false, 0), mkDir(D_LONE_STAR, 0, false, 0)],
    [mkDir(D_DEC, 0, false, 0)],
    [mkDir(D_STR, 0, false, 0)],
  ]

  pure val FMT_BOUNDS: List[int] = [
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, 0, 2,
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
    [C_0, C_X, C_Z],
    [C_SP, C_HI, C_1],
  ]

  pure val FMT_IDS = Set(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22)
  pure val INP_IDS = Set(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13)

  type ScanSt = {
    fmtId: int,
    inpId: int,
    bufSize: int,
    fi: int,
    si: int,
    assigned: int,
    outs: List[OutItem],
    done: bool,
    ret: int,
    oobInput: bool,
    oobFmt: bool,
    badWrite: bool,
    ubCharClass: bool,
  }

  var st: ScanSt

  pure def implIsSpace(c: int): bool =
    c == C_SP or c == C_TAB

  pure def implHasSignedCharUb(inp: List[int], start: int, n: int): bool =
    if (MUT != "m_signed_isspace") false
    else range(start, n).foldl({ hit: false, stop: false }, (acc, i) => {
      if (acc.stop) acc
      else if (inp[i] == C_HI) { hit: true, stop: true }
      else if (implIsSpace(inp[i])) acc
      else { ...acc, stop: true }
    }).hit

  pure def implSkipSpace(inp: List[int], start: int, n: int): int = {
    val scan = range(start, n).foldl({ idx: start, halted: false }, (acc, i) => {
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

  pure def implScanInt(inp: List[int], start: int, len: int, width: int, baseRadix: int): IntParseRes = {
    val p0 = implSkipSpace(inp, start, len)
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
        val badHexPref =
          (MUT != "m_0x_prefix_accept")
          and (baseRadix == 0 or baseRadix == 16)
          and hasHexPref
          and (afterSign + 2 >= endBound or implDecodeDigit(inp[afterSign + 2], 16) < 0)
        if (badHexPref) {
          { ok: false, eof: false, nextPos: p0, value: 0 }
        } else {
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
          val finalCnt =
            if (MUT == "m_0x_prefix_accept" and (baseRadix == 0 or baseRadix == 16) and hasHexPref and loop.cnt == 0) 1
            else loop.cnt
          val finalPos =
            if (MUT == "m_0x_prefix_accept" and (baseRadix == 0 or baseRadix == 16) and hasHexPref and loop.cnt == 0) afterSign + 1
            else loop.pos
          if (finalCnt == 0) {
            { ok: false, eof: false, nextPos: p0, value: 0 }
          } else {
            val signedVal = if (neg) -loop.acc else loop.acc
            val outVal = if (MUT == "m_int_wrong_val") signedVal + 1 else signedVal
            { ok: true, eof: false, nextPos: finalPos, value: outVal }
          }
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

  pure def implScanStr(inp: List[int], start: int, len: int, width: int): StrParseRes = {
    val p0 = implSkipSpace(inp, start, len)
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

  pure def implScanSet(inp: List[int], start: int, len: int, width: int, scanNeg: bool, scanTag: int): StrParseRes = {
    if (start >= len) {
      { ok: false, eof: true, nextPos: start, chars: [] }
    } else {
      val endBound = if (width > 0 and start + width < len) start + width else len
      val loop = range(start, endBound).foldl({ pos: start, buf: [], stopped: false }, (st0, i) => {
        if (st0.stopped) st0
        else {
          val hit = isInSeq(inp[i], scanTag)
          val matchCh = (scanNeg and not(hit)) or (not(scanNeg) and hit)
          if (not(matchCh)) { ...st0, stopped: true }
          else { pos: i + 1, buf: st0.buf.append(inp[i]), stopped: false }
        }
      })
      if (loop.buf.length() == 0) {
        { ok: false, eof: false, nextPos: start, chars: [] }
      } else {
        { ok: true, eof: false, nextPos: loop.pos, chars: loop.buf }
      }
    }
  }

  pure def implCopyChars(inp: List[int], start: int, count: int): List[int] =
    range(start, start + count).foldl([], (acc, i) => acc.append(inp[i]))

  action init = {
    nondet fId = oneOf(FMT_IDS)
    nondet iId = oneOf(INP_IDS)
    val bSize = FMT_BOUNDS[fId]
    val inp = INP_CASES[iId]
    val n = effLimit(inp.length(), bSize)
    val initOob = (MUT == "m_skip_space_oob") and (bSize == 0)
    val initUb = implHasSignedCharUb(inp, 0, n)
    val initSi = if (MUT == "cur_init_skip") implSkipSpace(inp, 0, n) else 0
    all {
      st' = {
        fmtId: fId,
        inpId: iId,
        bufSize: bSize,
        fi: 0,
        si: initSi,
        assigned: 0,
        outs: [],
        done: false,
        ret: 0,
        oobInput: initOob,
        oobFmt: false,
        badWrite: false,
        ubCharClass: initUb,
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
    val n = effLimit(inp.length(), s.bufSize)
    if (s.fi >= fmt.length()) {
      finish(s, false)
    } else {
      val d = fmt[s.fi]
      val nextFi = s.fi + 1
      val effLenMod = if (MUT == "m_len_mod_ignore") LEN_DEF else d.lenMod
      if (d.kind == D_WS) {
        val oobSkip = (MUT == "m_skip_space_oob") and (s.si >= n)
        val ubSkip = implHasSignedCharUb(inp, s.si, n)
        { ...s, fi: nextFi, si: implSkipSpace(inp, s.si, n), oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
      } else if (d.kind == D_LIT) {
        val oobSkip = (MUT == "m_skip_space_oob") and (d.lit == C_PCT) and (s.si >= n)
        val ubSkip = (d.lit == C_PCT) and implHasSignedCharUb(inp, s.si, n)
        val p = if (d.lit == C_PCT) implSkipSpace(inp, s.si, n) else s.si
        if (p >= n) {
          finish({ ...s, fi: nextFi, si: p, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }, true)
        } else if (inp[p] == d.lit) {
          { ...s, fi: nextFi, si: p + 1, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
        } else {
          finish({ ...s, fi: nextFi, si: p, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }, false)
        }
      } else if (d.kind == D_DEC or d.kind == D_INT or d.kind == D_UINT or d.kind == D_HEX or d.kind == D_OCT) {
        val oobSkip = (MUT == "m_skip_space_oob") and (s.si >= n)
        val ubSkip = implHasSignedCharUb(inp, s.si, n)
        val rdx =
          if (d.kind == D_DEC or d.kind == D_UINT) 10
          else if (d.kind == D_INT) (if (MUT == "cur_i_base10") 10 else 0)
          else if (d.kind == D_HEX) 16
          else 8
        val r = implScanInt(inp, s.si, n, d.width, rdx)
        if (d.suppress and MUT == "cur_star_todo") {
          finish({ ...s, fi: nextFi, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }, false)
        } else if (not(r.ok)) {
          if (MUT == "cur_no_eof_fail") {
            if (d.suppress) {
              { ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
            } else {
              { ...s, fi: nextFi, si: r.nextPos, assigned: s.assigned + 1,
                outs: s.outs.append(mkOutIntLen(0, effLenMod)), badWrite: true,
                oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
            }
          } else {
            finish({ ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }, r.eof)
          }
        } else if (d.suppress) {
          { ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
        } else {
          { ...s, fi: nextFi, si: r.nextPos, assigned: s.assigned + 1,
            outs: s.outs.append(mkOutIntLen(r.value, effLenMod)),
            oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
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
        val oobSkip = (MUT == "m_skip_space_oob") and (s.si >= n)
        val ubSkip = implHasSignedCharUb(inp, s.si, n)
        if (MUT == "cur_s_oob") {
          val effW = if (d.width > 0) d.width - 1 else 0
          val r = implScanStr(inp, s.si, n, effW)
          val hitOob = (d.width == 0) and (r.nextPos == n)
          if (hitOob) {
            finish({ ...s, fi: nextFi, si: r.nextPos, oobInput: true, ubCharClass: s.ubCharClass or ubSkip }, false)
          } else if (not(r.ok)) {
            finish({ ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }, r.eof)
          } else if (d.suppress) {
            { ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
          } else {
            {
              ...s,
              fi: nextFi,
              si: r.nextPos,
              assigned: s.assigned + 1,
              outs: s.outs.append(mkOutStr(r.chars, true)),
              oobInput: s.oobInput or oobSkip,
              ubCharClass: s.ubCharClass or ubSkip,
            }
          }
        } else {
          val r = implScanStr(inp, s.si, n, d.width)
          if (not(r.ok)) {
            finish({ ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }, r.eof)
          } else if (d.suppress) {
            { ...s, fi: nextFi, si: r.nextPos, oobInput: s.oobInput or oobSkip, ubCharClass: s.ubCharClass or ubSkip }
          } else {
            {
              ...s,
              fi: nextFi,
              si: r.nextPos,
              assigned: s.assigned + 1,
              outs: s.outs.append(mkOutStr(r.chars, true)),
              oobInput: s.oobInput or oobSkip,
              ubCharClass: s.ubCharClass or ubSkip,
            }
          }
        }
      } else if (d.kind == D_SCANSET) {
        val r = implScanSet(inp, s.si, n, d.width, d.scanNeg, d.scanTag)
        if (not(r.ok)) {
          if (MUT == "m_scanset_empty_ok" and not(r.eof) and not(d.suppress)) {
            { ...s, fi: nextFi, si: r.nextPos, assigned: s.assigned + 1,
              outs: s.outs.append(mkOutStr([], true)), badWrite: true }
          } else {
            finish({ ...s, fi: nextFi, si: r.nextPos }, r.eof)
          }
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
      } else if (d.kind == D_N) {
        if (d.suppress) { ...s, fi: nextFi }
        else { ...s, fi: nextFi, outs: s.outs.append(mkOutNLen(s.si, effLenMod)) }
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
  val effLen = effLimit(curInp.length(), st.bufSize)

  invariant invNoInputOob = not(st.oobInput)
  invariant invNoFmtOob = not(st.oobFmt)
  invariant invNoBadWrite = not(st.badWrite)
  invariant invNoUbCharClass = not(st.ubCharClass)
  invariant invBounds =
    st.fi >= 0 and st.fi <= curFmt.length()
    and st.si >= 0 and st.si <= effLen
    and st.assigned >= 0
  invariant invStrNulTerminated =
    st.outs.foldl(true, (ok, outEntry) =>
      ok and (outEntry.kind != OUT_STR or (
        outEntry.nulTerminated
        and outEntry.chars.length() >= 2
        and outEntry.chars[outEntry.chars.length() - 1] == C_NUL
      ))
    )
  invariant invRetRef = if (not(st.done)) true else {
    val rr = refScanEx(curFmt, curInp, st.bufSize)
    st.ret == rr.ret
  }
  invariant invValsRef = if (not(st.done)) true else {
    val rr = refScanEx(curFmt, curInp, st.bufSize)
    outsEq(st.outs, rr.outs) and st.si == rr.pos
  }

  invariant invAll = all {
    invNoInputOob,
    invNoFmtOob,
    invNoBadWrite,
    invNoUbCharClass,
    invBounds,
    invStrNulTerminated,
    invRetRef,
    invValsRef,
  }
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

module vsf_simple_sscanf_m_skip_space_oob {
  import vsf_simple_sscanf_core(MUT = "m_skip_space_oob").*
}

module vsf_simple_sscanf_m_signed_isspace {
  import vsf_simple_sscanf_core(MUT = "m_signed_isspace").*
}

module vsf_simple_sscanf_m_0x_prefix_accept {
  import vsf_simple_sscanf_core(MUT = "m_0x_prefix_accept").*
}

module vsf_simple_sscanf_m_scanset_empty_ok {
  import vsf_simple_sscanf_core(MUT = "m_scanset_empty_ok").*
}

module vsf_simple_sscanf_m_len_mod_ignore {
  import vsf_simple_sscanf_core(MUT = "m_len_mod_ignore").*
}
