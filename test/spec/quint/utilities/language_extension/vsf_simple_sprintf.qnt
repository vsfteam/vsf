// @quint-json {"repo": "vsf", "suite": "utilities", "entries": [{"id": "vsf_simple_sprintf_base", "main": "vsf_simple_sprintf", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §simple_sprintf", "smoke": true}, {"id": "vsf_simple_sprintf_cur_pct", "main": "vsf_simple_sprintf_cur_pct", "expect": "violation", "invariants": ["invNoFmtOob"], "source": "test/spec/quint/README.md §simple_sprintf", "smoke": true}, {"id": "vsf_simple_sprintf_cur_zero_sign", "main": "vsf_simple_sprintf_cur_zero_sign", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_cur_p_trunc", "main": "vsf_simple_sprintf_cur_p_trunc", "expect": "violation", "invariants": ["invNoBufOob"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_cur_str_wp", "main": "vsf_simple_sprintf_cur_str_wp", "expect": "violation", "invariants": ["invRefinement"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_m_no_nul_reserve", "main": "vsf_simple_sprintf_m_no_nul_reserve", "expect": "violation", "invariants": ["invNoBufOob"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_m_trunc_ret", "main": "vsf_simple_sprintf_m_trunc_ret", "expect": "violation", "invariants": ["invRetExact"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_m_skip_nul", "main": "vsf_simple_sprintf_m_skip_nul", "expect": "violation", "invariants": ["invNulTerminated"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_m_null_deref", "main": "vsf_simple_sprintf_m_null_deref", "expect": "violation", "invariants": ["invNoNullDeref"], "source": "test/spec/quint/README.md §simple_sprintf"}, {"id": "vsf_simple_sprintf_m_int_wrong_digit", "main": "vsf_simple_sprintf_m_int_wrong_digit", "expect": "violation", "invariants": ["invRefinement"], "source": "VSF spec vsf_simple_sprintf"}, {"id": "vsf_simple_sprintf_m_subfmt_wrong_char", "main": "vsf_simple_sprintf_m_subfmt_wrong_char", "expect": "violation", "invariants": ["invRefinement"], "source": "VSF spec vsf_simple_sprintf"}, {"id": "vsf_simple_sprintf_m_space_flag_ignore", "main": "vsf_simple_sprintf_m_space_flag_ignore", "expect": "violation", "invariants": ["invRefinement"], "source": "VSF spec vsf_simple_sprintf"}, {"id": "vsf_simple_sprintf_m_char_drop_width", "main": "vsf_simple_sprintf_m_char_drop_width", "expect": "violation", "invariants": ["invRefinement"], "source": "VSF spec vsf_simple_sprintf"}, {"id": "vsf_simple_sprintf_m_neg_star_width_drop", "main": "vsf_simple_sprintf_m_neg_star_width_drop", "expect": "violation", "invariants": ["invRefinement"], "source": "VSF spec vsf_simple_sprintf"}]}
module vsf_simple_sprintf_ref {
  pure val CH_NUL = 0
  pure val CH_SPACE = 32
  pure val CH_PCT = 37
  pure val CH_PLUS = 43
  pure val CH_MINUS = 45
  pure val CH_0 = 48
  pure val CH_A_UP = 65
  pure val CH_B_UP = 66
  pure val CH_X_UP = 88
  pure val CH_A_LO = 97
  pure val CH_B_LO = 98
  pure val CH_C_LO = 99
  pure val CH_D_LO = 100
  pure val CH_X_LO = 120

  pure val OP_LIT = 1
  pure val OP_PCT = 2
  pure val OP_CHAR = 3
  pure val OP_INT = 4
  pure val OP_STR = 5
  pure val OP_SUBFMT = 6

  type FmtOp = {
    kind: int,
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    spaceFlag: bool,
    altFlag: bool,
    strArg: List[int],
  }

  pure def mkOpSimple(kind: int): FmtOp = {
    kind: kind,
    v: 0,
    isSigned: false,
    radix: 10,
    upper: false,
    width: 0,
    prec: -1,
    zeroPad: false,
    alignLeft: false,
    plusFlag: false,
    spaceFlag: false,
    altFlag: false,
    strArg: [],
  }

  pure def mkOpChar(width: int, alignLeft: bool): FmtOp = {
    kind: OP_CHAR,
    v: 0,
    isSigned: false,
    radix: 10,
    upper: false,
    width: width,
    prec: -1,
    zeroPad: false,
    alignLeft: alignLeft,
    plusFlag: false,
    spaceFlag: false,
    altFlag: false,
    strArg: [],
  }

  pure def mkOpIntEx(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    spaceFlag: bool,
    altFlag: bool
  ): FmtOp = {
    kind: OP_INT,
    v: v,
    isSigned: isSigned,
    radix: radix,
    upper: upper,
    width: width,
    prec: prec,
    zeroPad: zeroPad,
    alignLeft: alignLeft,
    plusFlag: plusFlag,
    spaceFlag: spaceFlag,
    altFlag: altFlag,
    strArg: [],
  }

  pure def mkOpInt(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    altFlag: bool
  ): FmtOp =
    mkOpIntEx(v, isSigned, radix, upper, width, prec, zeroPad, alignLeft, plusFlag, false, altFlag)

  pure def mkOpStr(s: List[int], width: int, prec: int, alignLeft: bool): FmtOp = {
    kind: OP_STR,
    v: 0,
    isSigned: false,
    radix: 10,
    upper: false,
    width: width,
    prec: prec,
    zeroPad: false,
    alignLeft: alignLeft,
    plusFlag: false,
    spaceFlag: false,
    altFlag: false,
    strArg: s,
  }

  pure def digitChar(d: int, upper: bool): int =
    if (d < 10) CH_0 + d
    else (if (upper) CH_A_UP else CH_A_LO) + (d - 10)

  pure def encodeUnsigned(v: int, radix: int, upper: bool): List[int] = {
    if (v == 0) {
      [CH_0]
    } else {
      val d0 = v % radix
      val q1 = v / radix
      if (q1 == 0) {
        [digitChar(d0, upper)]
      } else {
        val d1 = q1 % radix
        val q2 = q1 / radix
        if (q2 == 0) {
          [digitChar(d1, upper), digitChar(d0, upper)]
        } else {
          val d2 = q2 % radix
          [digitChar(d2, upper), digitChar(d1, upper), digitChar(d0, upper)]
        }
      }
    }
  }

  pure def repeatChar(c: int, n: int): List[int] =
    if (n <= 0) []
    else range(0, n).foldl([], (acc, _) => acc.append(c))

  pure def listConcat(a: List[int], b: List[int]): List[int] =
    b.foldl(a, (acc, x) => acc.append(x))

  pure def listPrefix(xs: List[int], n: int): List[int] =
    if (n <= 0) []
    else if (n >= xs.length()) xs
    else range(0, n).foldl([], (acc, i) => acc.append(xs[i]))

  pure def listEq(a: List[int], b: List[int]): bool =
    a.length() == b.length()
    and range(0, a.length()).foldl(true, (ok, i) => ok and a[i] == b[i])

  pure def refFormatInt(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    spaceFlag: bool,
    altFlag: bool
  ): List[int] = {
    val effAlignLeft = alignLeft or width < 0
    val effWidth = if (width < 0) -width else width
    val isNeg = isSigned and v < 0
    val absV = if (isNeg) -v else v
    val rawDigits =
      if (absV == 0 and prec == 0) []
      else encodeUnsigned(absV, radix, upper)
    val sign =
      if (isNeg) [CH_MINUS]
      else if (isSigned and plusFlag) [CH_PLUS]
      else if (isSigned and spaceFlag) [CH_SPACE]
      else []
    val prefix =
      if (not(altFlag)) []
      else if (radix == 16 and absV != 0) [CH_0, if (upper) CH_X_UP else CH_X_LO]
      else if (radix == 8 and (rawDigits.length() == 0 or rawDigits[0] != CH_0)) [CH_0]
      else []
    val precZeros =
      if (prec >= 0 and prec > rawDigits.length()) prec - rawDigits.length()
      else 0
    val digitsWithPrec = listConcat(repeatChar(CH_0, precZeros), rawDigits)
    val contentLen = sign.length() + prefix.length() + digitsWithPrec.length()
    val padLen = if (effWidth > contentLen) effWidth - contentLen else 0
    val useZero = zeroPad and not(effAlignLeft) and (prec < 0)
    if (effAlignLeft) {
      listConcat(listConcat(listConcat(sign, prefix), digitsWithPrec), repeatChar(CH_SPACE, padLen))
    } else if (useZero) {
      listConcat(listConcat(listConcat(sign, prefix), repeatChar(CH_0, padLen)), digitsWithPrec)
    } else {
      listConcat(listConcat(listConcat(repeatChar(CH_SPACE, padLen), sign), prefix), digitsWithPrec)
    }
  }

  pure def refFormatChar(width: int, alignLeft: bool): List[int] = {
    val padLen = if (width > 1) width - 1 else 0
    if (alignLeft) listConcat([CH_X_LO], repeatChar(CH_SPACE, padLen))
    else listConcat(repeatChar(CH_SPACE, padLen), [CH_X_LO])
  }

  pure def refFormatStr(
    s: List[int],
    width: int,
    prec: int,
    alignLeft: bool
  ): List[int] = {
    val body = if (prec >= 0 and prec < s.length()) listPrefix(s, prec) else s
    val padLen = if (width > body.length()) width - body.length() else 0
    if (alignLeft) listConcat(body, repeatChar(CH_SPACE, padLen))
    else listConcat(repeatChar(CH_SPACE, padLen), body)
  }

  pure def refHexByte(b: int, upper: bool): List[int] =
    [digitChar(b / 16, upper), digitChar(b % 16, upper)]

  pure def refFormatSubFmt: List[int] =
    listConcat(listConcat(refHexByte(10, true), [CH_MINUS]), refHexByte(11, false))

  pure def refRenderOp(op: FmtOp): List[int] =
    if (op.kind == OP_LIT) [CH_A_LO]
    else if (op.kind == OP_PCT) [CH_PCT]
    else if (op.kind == OP_CHAR) refFormatChar(op.width, op.alignLeft)
    else if (op.kind == OP_INT)
      refFormatInt(
        op.v, op.isSigned, op.radix, op.upper,
        op.width, op.prec, op.zeroPad, op.alignLeft, op.plusFlag, op.spaceFlag, op.altFlag
      )
    else if (op.kind == OP_STR)
      refFormatStr(op.strArg, op.width, op.prec, op.alignLeft)
    else
      refFormatSubFmt

  pure def refIdeal(ops: List[FmtOp]): List[int] =
    ops.foldl([], (acc, op) => listConcat(acc, refRenderOp(op)))

  pure def refPayloadCap(strNull: bool, cap: int): int =
    if (strNull or cap <= 0) 0 else cap - 1

  pure def refExpectedBuf(ideal: List[int], strNull: bool, cap: int): List[int] =
    listPrefix(ideal, refPayloadCap(strNull, cap))

  pure def refExpectedNulPos(ideal: List[int], strNull: bool, cap: int): int =
    if (strNull or cap <= 0) -1
    else if (ideal.length() < cap - 1) ideal.length()
    else cap - 1
}

module vsf_simple_sprintf_core {
  import vsf_simple_sprintf_ref.*

  const MAX_ITEMS: int
  const MUT: str

  pure val CAP_SET = Set(0, 1, 2, 4, 6)
  pure val STR_EMPTY = []
  pure val STR_AB = [CH_A_LO, CH_B_LO]
  pure val STR_ABCD = [CH_A_LO, CH_B_LO, CH_C_LO, CH_D_LO]
  pure val PM_BYTES = [CH_0, CH_A_UP, CH_MINUS, CH_0, CH_B_LO]
  pure val PM_BYTES_BAD = [CH_0, CH_B_UP, CH_MINUS, CH_0, CH_B_LO]

  type St = {
    strNull: bool,
    cap: int,
    effCap: int,
    curpos: int,
    realsize: int,
    buf: List[int],
    ops: List[FmtOp],
    items: int,
    done: bool,
    ret: int,
    nulWritten: bool,
    nulPos: int,
    bufOob: bool,
    nullDeref: bool,
    fmtOob: bool,
    lastWasPct: bool,
    seenNegZeroPad: bool,
    seenStrWP: bool,
    seenAltHex: bool,
    seenPctEnd: bool,
    seenSubFmt: bool,
  }

  var st: St

  pure def emitOne(s: St, ch: int): St = {
    val nextReal = s.realsize + 1
    if (nextReal <= s.effCap) {
      if (s.strNull) {
        { ...s, realsize: nextReal, curpos: s.curpos + 1, nullDeref: true }
      } else if (s.curpos < 0 or s.curpos >= s.cap) {
        { ...s, realsize: nextReal, curpos: s.curpos + 1, bufOob: true }
      } else {
        { ...s, realsize: nextReal, curpos: s.curpos + 1, buf: s.buf.append(ch) }
      }
    } else {
      { ...s, realsize: nextReal }
    }
  }

  pure def emitList(s: St, xs: List[int]): St =
    xs.foldl(s, (acc, c) => emitOne(acc, c))

  pure def implDigit(d: int, upper: bool): int =
    if (d < 10) 48 + d
    else if (upper) 65 + (d - 10)
    else 97 + (d - 10)

  pure def implRevDigits(v: int, radix: int, upper: bool): List[int] =
    if (v == 0) [48]
    else {
      val r0 = v % radix
      val q0 = v / radix
      if (q0 == 0) [implDigit(r0, upper)]
      else {
        val r1 = q0 % radix
        val q1 = q0 / radix
        if (q1 == 0) [implDigit(r0, upper), implDigit(r1, upper)]
        else [implDigit(r0, upper), implDigit(r1, upper), implDigit(q1 % radix, upper)]
      }
    }

  pure def implReverse(xs: List[int]): List[int] = {
    val n = xs.length()
    range(0, n).foldl([], (acc, i) => acc.append(xs[n - 1 - i]))
  }

  pure def implCorruptLastDigit(digits: List[int]): List[int] = {
    val n = digits.length()
    if (n == 0) digits
    else {
      val last = digits[n - 1]
      val bad = if (last == CH_0) CH_0 + 1 else CH_0
      range(0, n - 1).foldl([], (acc, i) => acc.append(digits[i])).append(bad)
    }
  }

  pure def implFormatInt(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    spaceFlag: bool,
    altFlag: bool
  ): List[int] = {
    val effAlignLeft = if (MUT == "m_neg_star_width_drop") alignLeft else (alignLeft or width < 0)
    val effWidth = if (width < 0) -width else width
    val neg = isSigned and v < 0
    val mag = if (neg) -v else v
    val baseDigits =
      if (mag == 0 and prec == 0) []
      else implReverse(implRevDigits(mag, radix, upper))
    val digits =
      if (MUT == "m_int_wrong_digit") implCorruptLastDigit(baseDigits)
      else baseDigits
    val signBytes =
      if (neg) [CH_MINUS]
      else if (isSigned and plusFlag) [CH_PLUS]
      else if (isSigned and spaceFlag and MUT != "m_space_flag_ignore") [CH_SPACE]
      else []
    val altBytes =
      if (not(altFlag)) []
      else if (radix == 16 and mag != 0) [CH_0, if (upper) CH_X_UP else CH_X_LO]
      else if (radix == 8 and (digits.length() == 0 or digits[0] != CH_0)) [CH_0]
      else []
    val pZeros = if (prec > digits.length()) prec - digits.length() else 0
    val numPart = listConcat(repeatChar(CH_0, pZeros), digits)
    val totalLen = signBytes.length() + altBytes.length() + numPart.length()
    val padCount = if (effWidth > totalLen) effWidth - totalLen else 0
    val zeroFill = zeroPad and not(effAlignLeft) and (prec < 0)
    val leadBytes = listConcat(signBytes, altBytes)
    if (effAlignLeft) {
      listConcat(listConcat(leadBytes, numPart), repeatChar(CH_SPACE, padCount))
    } else if (zeroFill) {
      listConcat(listConcat(leadBytes, repeatChar(CH_0, padCount)), numPart)
    } else {
      listConcat(listConcat(repeatChar(CH_SPACE, padCount), leadBytes), numPart)
    }
  }

  pure def implFormatChar(width: int, alignLeft: bool): List[int] = {
    val pad = if (MUT == "m_char_drop_width" or width <= 1) 0 else width - 1
    if (alignLeft) listConcat([CH_X_LO], repeatChar(CH_SPACE, pad))
    else listConcat(repeatChar(CH_SPACE, pad), [CH_X_LO])
  }

  pure def implFormatStr(
    s: List[int],
    width: int,
    prec: int,
    alignLeft: bool
  ): List[int] = {
    val slen = s.length()
    val take = if (prec >= 0 and prec < slen) prec else slen
    val bodyBytes = range(0, take).foldl([], (acc, i) => acc.append(s[i]))
    val pad = if (width > take) width - take else 0
    if (alignLeft) listConcat(bodyBytes, repeatChar(CH_SPACE, pad))
    else listConcat(repeatChar(CH_SPACE, pad), bodyBytes)
  }

  pure def implSubFmtBytes: List[int] =
    if (MUT == "m_subfmt_wrong_char") PM_BYTES_BAD
    else PM_BYTES

  pure def curFormatInt(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    altFlag: bool
  ): List[int] = {
    val isNeg = isSigned and v < 0
    val absV = if (isNeg) -v else v
    val rawDigits = implReverse(implRevDigits(absV, radix, upper))
    val hasSign = isNeg or plusFlag
    val prefix = if (altFlag) [CH_0, if (upper) CH_X_UP else CH_X_LO] else []
    val actualWidth = rawDigits.length() + (if (hasSign) 1 else 0)
    val padLen = if (width > actualWidth) width - actualWidth else 0
    val sign = if (hasSign) [if (isNeg) CH_MINUS else CH_PLUS] else []
    val leftPad =
      if (not(alignLeft)) repeatChar(if (zeroPad) CH_0 else CH_SPACE, padLen)
      else []
    val rightPad =
      if (alignLeft) repeatChar(CH_SPACE, padLen)
      else []
    listConcat(listConcat(listConcat(listConcat(prefix, leftPad), sign), rawDigits), rightPad)
  }

  pure def curFormatStr(
    s: List[int],
    width: int,
    prec: int,
    alignLeft: bool
  ): List[int] = {
    val actualLen = s.length()
    val w1 = if (width < actualLen) actualLen else width
    val w2 = if (prec >= 0 and w1 > prec) prec else w1
    val leadPad = if (not(alignLeft) and actualLen < w2) repeatChar(CH_SPACE, w2 - actualLen) else []
    val bodyLen = if (actualLen < w2) actualLen else w2
    val body = listPrefix(s, bodyLen)
    val trailPad = if (alignLeft and w2 > bodyLen) repeatChar(CH_SPACE, w2 - bodyLen) else []
    listConcat(listConcat(leadPad, body), trailPad)
  }

  action init = {
    nondet isNull = oneOf(Set(false, true))
    nondet capVal = oneOf(CAP_SET)
    val effCapVal =
      if (MUT == "m_null_deref") (if (capVal > 0) capVal - 1 else 0)
      else if (isNull or capVal == 0) 0
      else if (MUT == "m_no_nul_reserve") capVal
      else capVal - 1
    val initCurpos =
      if (MUT == "m_null_deref") (if (capVal == 0) -1 else 0)
      else if (isNull or capVal == 0) -1
      else 0
    all {
      (not(isNull) or capVal == 0 or capVal == 4),
      st' = {
        strNull: isNull,
        cap: capVal,
        effCap: effCapVal,
        curpos: initCurpos,
        realsize: 0,
        buf: [],
        ops: [],
        items: 0,
        done: false,
        ret: 0,
        nulWritten: false,
        nulPos: -1,
        bufOob: false,
        nullDeref: false,
        fmtOob: false,
        lastWasPct: false,
        seenNegZeroPad: false,
        seenStrWP: false,
        seenAltHex: false,
        seenPctEnd: false,
        seenSubFmt: false,
      },
    }
  }

  action stepLiteral = all {
    not(st.done),
    st.items < MAX_ITEMS,
    st' = {
      ...emitOne(st, CH_A_LO),
      ops: st.ops.append(mkOpSimple(OP_LIT)),
      items: st.items + 1,
      lastWasPct: false,
    },
  }

  action stepPercent = all {
    not(st.done),
    st.items < MAX_ITEMS,
    st' = {
      ...emitOne(st, CH_PCT),
      ops: st.ops.append(mkOpSimple(OP_PCT)),
      items: st.items + 1,
      lastWasPct: true,
    },
  }

  action stepCharEx(width: int, alignLeft: bool): bool = all {
    not(st.done),
    st.items < MAX_ITEMS,
    st' = {
      ...emitList(st, implFormatChar(width, alignLeft)),
      ops: st.ops.append(mkOpChar(width, alignLeft)),
      items: st.items + 1,
      lastWasPct: false,
    },
  }

  action stepChar = stepCharEx(0, false)

  action stepIntEx(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    spaceFlag: bool,
    altFlag: bool
  ): bool = {
    val implOut =
      if (MUT == "cur_zero_sign") curFormatInt(v, isSigned, radix, upper, width, prec, zeroPad, alignLeft, plusFlag, altFlag)
      else implFormatInt(v, isSigned, radix, upper, width, prec, zeroPad, alignLeft, plusFlag, spaceFlag, altFlag)
    all {
      not(st.done),
      st.items < MAX_ITEMS,
      st' = {
        ...emitList(st, implOut),
        ops: st.ops.append(mkOpIntEx(v, isSigned, radix, upper, width, prec, zeroPad, alignLeft, plusFlag, spaceFlag, altFlag)),
        items: st.items + 1,
        lastWasPct: false,
        seenNegZeroPad: st.seenNegZeroPad or (isSigned and v < 0 and zeroPad and width > 0),
        seenAltHex: st.seenAltHex or (altFlag and radix == 16),
      },
    }
  }

  action stepInt(
    v: int,
    isSigned: bool,
    radix: int,
    upper: bool,
    width: int,
    prec: int,
    zeroPad: bool,
    alignLeft: bool,
    plusFlag: bool,
    altFlag: bool
  ): bool =
    stepIntEx(v, isSigned, radix, upper, width, prec, zeroPad, alignLeft, plusFlag, false, altFlag)

  action stepStr(s: List[int], width: int, prec: int, alignLeft: bool): bool = {
    val implOut =
      if (MUT == "cur_str_wp") curFormatStr(s, width, prec, alignLeft)
      else implFormatStr(s, width, prec, alignLeft)
    all {
      not(st.done),
      st.items < MAX_ITEMS,
      st' = {
        ...emitList(st, implOut),
        ops: st.ops.append(mkOpStr(s, width, prec, alignLeft)),
        items: st.items + 1,
        lastWasPct: false,
        seenStrWP: st.seenStrWP or (width > 0 and prec >= 0),
      },
    }
  }

  action stepSubFmt = {
    val subBytes = implSubFmtBytes
    val subLen = subBytes.length()
    val sEmitted = emitList(st, subBytes)
    val sCur =
      if (MUT == "cur_p_trunc") {
        val nextCurpos =
          if (st.curpos < 0) subLen
          else st.curpos + subLen
        { ...sEmitted, curpos: nextCurpos }
      } else {
        sEmitted
      }
    all {
      not(st.done),
      st.items < MAX_ITEMS,
      st' = {
        ...sCur,
        ops: st.ops.append(mkOpSimple(OP_SUBFMT)),
        items: st.items + 1,
        lastWasPct: false,
        seenSubFmt: true,
      },
    }
  }

  action finish = {
    val sPct =
      if (MUT == "cur_pct" and st.lastWasPct) {
        { ...emitOne(st, CH_NUL), fmtOob: true }
      } else {
        st
      }
    val doWriteNul = (sPct.curpos >= 0) and (MUT != "m_skip_nul")
    val hitNull = doWriteNul and sPct.strNull
    val hitOob = doWriteNul and not(sPct.strNull) and (sPct.curpos >= sPct.cap)
    val retVal =
      if (MUT == "m_trunc_ret") sPct.buf.length()
      else sPct.realsize
    all {
      not(st.done),
      st' = {
        ...sPct,
        done: true,
        ret: retVal,
        nulWritten: doWriteNul and not(hitNull) and not(hitOob),
        nulPos: if (doWriteNul and not(hitNull) and not(hitOob)) sPct.curpos else -1,
        nullDeref: sPct.nullDeref or hitNull,
        bufOob: sPct.bufOob or hitOob,
        seenPctEnd: sPct.seenPctEnd or sPct.lastWasPct,
      },
    }
  }

  action step = any {
    stepLiteral,
    stepPercent,
    stepCharEx(2, true),
    stepInt(0, true, 10, false, 0, -1, false, false, false, false),
    stepInt(-5, true, 10, false, 4, -1, true, false, false, false),
    stepInt(5, true, 10, false, 4, -1, false, true, true, false),
    stepIntEx(5, true, 10, false, -3, -1, false, false, false, true, false),
    stepInt(5, true, 10, false, 4, 2, true, false, false, false),
    stepInt(15, false, 16, true, 0, -1, false, false, false, true),
    stepInt(0, false, 16, false, 0, -1, false, false, false, true),
    stepInt(8, false, 8, false, 0, -1, false, false, false, true),
    stepStr(STR_EMPTY, 0, -1, false),
    stepStr(STR_AB, 4, -1, false),
    stepStr(STR_ABCD, 4, 2, false),
    stepSubFmt,
    finish,
  }

  val vars = (st)
  val refOut = refIdeal(st.ops)

  invariant invNoBufOob = not(st.bufOob)
  invariant invNoNullDeref = not(st.nullDeref)
  invariant invNoFmtOob = not(st.fmtOob)
  invariant invBufBounds = st.buf.length() <= refPayloadCap(st.strNull, st.cap)
  invariant invRetExact = st.done implies (st.ret == refOut.length())
  invariant invNulTerminated = st.done implies (
    if (st.strNull or st.cap == 0) (not(st.nulWritten) and st.nulPos == -1)
    else (st.nulWritten and st.nulPos == refExpectedNulPos(refOut, st.strNull, st.cap) and st.nulPos < st.cap)
  )
  invariant invRefinement = st.done implies (
    st.ret == refOut.length()
    and listEq(st.buf, refExpectedBuf(refOut, st.strNull, st.cap))
  )

  invariant invAll = all {
    invNoBufOob,
    invNoNullDeref,
    invNoFmtOob,
    invBufBounds,
    invRetExact,
    invNulTerminated,
    invRefinement,
  }

  invariant invNotWitnessTruncated = not(st.done and not(st.strNull) and st.cap > 0 and st.ret >= st.cap)
  invariant invNotWitnessNullStr = not(st.done and st.strNull and st.ret > 0)
  invariant invNotWitnessZeroSize = not(st.done and not(st.strNull) and st.cap == 0 and st.ret > 0)
  invariant invNotWitnessSizeOne = not(st.done and not(st.strNull) and st.cap == 1 and st.ret > 0 and st.nulPos == 0)
  invariant invNotWitnessNegZeroPad = not(st.done and st.seenNegZeroPad)
  invariant invNotWitnessStrWP = not(st.done and st.seenStrWP)
  invariant invNotWitnessAltHex = not(st.done and st.seenAltHex)
  invariant invNotWitnessPctEnd = not(st.done and st.seenPctEnd)
  invariant invNotWitnessSubFmt = not(st.done and st.seenSubFmt and not(st.strNull) and st.cap == 2)
}

module vsf_simple_sprintf {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "fixed").*
}

module vsf_simple_sprintf_cur_pct {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "cur_pct").*
}

module vsf_simple_sprintf_cur_zero_sign {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "cur_zero_sign").*
}

module vsf_simple_sprintf_cur_p_trunc {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "cur_p_trunc").*
}

module vsf_simple_sprintf_cur_str_wp {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "cur_str_wp").*
}

module vsf_simple_sprintf_m_no_nul_reserve {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_no_nul_reserve").*
}

module vsf_simple_sprintf_m_trunc_ret {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_trunc_ret").*
}

module vsf_simple_sprintf_m_skip_nul {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_skip_nul").*
}

module vsf_simple_sprintf_m_null_deref {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_null_deref").*
}

module vsf_simple_sprintf_m_int_wrong_digit {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_int_wrong_digit").*
}

module vsf_simple_sprintf_m_subfmt_wrong_char {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_subfmt_wrong_char").*
}

module vsf_simple_sprintf_m_space_flag_ignore {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_space_flag_ignore").*
}

module vsf_simple_sprintf_m_char_drop_width {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_char_drop_width").*
}

module vsf_simple_sprintf_m_neg_star_width_drop {
  import vsf_simple_sprintf_core(MAX_ITEMS = 2, MUT = "m_neg_star_width_drop").*
}
