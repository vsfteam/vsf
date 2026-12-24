// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_crc_fixed_w4", "main": "vsf_crc_fixed_w4", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §Hash / CRC"}, {"id": "vsf_crc_fixed_w8", "main": "vsf_crc_fixed_w8", "expect": "pass", "invariants": ["invAll"], "source": "test/spec/quint/README.md §Hash / CRC"}, {"id": "vsf_crc_cur32_w8", "main": "vsf_crc_cur32_w8", "expect": "violation", "invariants": ["invRefEq"], "source": "test/spec/quint/README.md §Hash / CRC 现行 C 缺陷 1"}, {"id": "vsf_crc_cur64_w8", "main": "vsf_crc_cur64_w8", "expect": "violation", "invariants": ["invNoSignedShiftUb"], "source": "test/spec/quint/README.md §Hash / CRC 现行 C 缺陷 2"}, {"id": "vsf_crc_m_wrong_shift", "main": "vsf_crc_m_wrong_shift", "expect": "violation", "invariants": ["invRefEq"], "source": "test/spec/quint/README.md §Hash / CRC 变异"}, {"id": "vsf_crc_m_no_xor_poly", "main": "vsf_crc_m_no_xor_poly", "expect": "violation", "invariants": ["invRefEq"], "source": "test/spec/quint/README.md §Hash / CRC 变异"}, {"id": "vsf_crc_m_no_final_mask", "main": "vsf_crc_m_no_final_mask", "expect": "violation", "invariants": ["invRange"], "source": "test/spec/quint/README.md §Hash / CRC 变异"}, {"id": "vsf_crc_w8_witness_multi", "main": "vsf_crc_fixed_w8", "expect": "violation", "invariants": ["invNoMultiChunkWitness"], "source": "test/spec/quint/README.md §Hash / CRC 见证"}, {"id": "vsf_crc_w8_witness_zero", "main": "vsf_crc_fixed_w8", "expect": "violation", "invariants": ["invNoZeroLenWitness"], "source": "test/spec/quint/README.md §Hash / CRC 见证"}, {"id": "vsf_crc_m_zero_xor", "main": "vsf_crc_m_zero_xor", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §Hash / CRC 变异"}, {"id": "vsf_crc_m_wrong_next_init", "main": "vsf_crc_m_wrong_next_init", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §Hash / CRC 变异"}]}
module vsf_crc_core {
  const BITLEN: int
  const POLY: int
  const MUT: str
  const MAXLEN: int

  pure val WORD_BITS = 8
  pure val NIB_BITS = 4
  pure val NIB_SET = Set(0, 1, 5, 8, 15)
  pure val INIT_SET = Set(0, 5, 15, 21)

  pure def pow2(k: int): int =
    range(0, k).foldl(1, (acc, _) => acc * 2)

  pure def bitAt(x: int, k: int): int =
    (x / pow2(k)) % 2

  pure def xorInt(a: int, b: int, width: int, mut: str): int =
    if (mut == "zero_xor") 0
    else range(0, width).foldl(0, (acc, k) => {
      val ba = bitAt(a, k)
      val bb = bitAt(b, k)
      if (ba != bb) acc + pow2(k) else acc
    })

  pure def modPow2(x: int, width: int): int =
    x % pow2(width)

  pure def intToPoly(v: int, width: int): Set[int] =
    range(0, width).foldl({ q: v, degs: Set() }, (acc, d) => {
      q: acc.q / 2,
      degs: if (acc.q % 2 == 1) acc.degs.union(Set(d)) else acc.degs,
    }).degs

  pure def polyToInt(p: Set[int], width: int): int =
    range(0, width).foldl(0, (acc, stepIdx) =>
      acc * 2 + (if (p.contains(width - 1 - stepIdx)) 1 else 0)
    )

  pure def polyAdd(a: Set[int], b: Set[int]): Set[int] =
    a.exclude(b).union(b.exclude(a))

  pure def polyShift(a: Set[int], k: int): Set[int] =
    a.map(d => d + k)

  pure def msgPoly(nibs: List[int]): Set[int] = {
    val n = nibs.length()
    range(0, n).foldl(Set(), (acc, j) =>
      polyAdd(acc, polyShift(intToPoly(nibs[j], NIB_BITS), (n - 1 - j) * NIB_BITS))
    )
  }

  pure def polyLongDivRem(dividend: Set[int], genPoly: Set[int], degGen: int, quotTerms: int): Set[int] =
    range(0, quotTerms).foldl(dividend, (rem, stepIdx) => {
      val k = quotTerms - 1 - stepIdx
      if (rem.contains(k + degGen)) polyAdd(rem, polyShift(genPoly, k))
      else rem
    })

  pure def polyCrcRef(seed: int, nibs: List[int], bitlen: int, poly: int): int = {
    val n = nibs.length()
    val initPoly = intToPoly(seed, bitlen)
    val dividend = polyAdd(
      polyShift(initPoly, n * NIB_BITS),
      polyShift(msgPoly(nibs), bitlen)
    )
    val genPoly = intToPoly(poly, bitlen).union(Set(bitlen))
    val remPoly = polyLongDivRem(dividend, genPoly, bitlen, n * NIB_BITS)
    polyToInt(remPoly, bitlen)
  }

  pure def crcNibbleImpl(cur: int, nib: int, bitlen: int, poly: int, mut: str): int = {
    val shift = if (mut == "wrong_shift") 0 else bitlen - NIB_BITS
    val msb = pow2(bitlen - 1)
    val w = bitlen + 2
    val start = xorInt(cur, nib * pow2(shift), w, mut)
    range(0, NIB_BITS).foldl(start, (acc, _) => {
      val hi = (acc / msb) % 2
      val shifted = modPow2(acc * 2, w)
      if (hi == 1 and mut != "no_xor_poly") xorInt(shifted, poly, w, mut) else shifted
    })
  }

  pure def finalMask(valIn: int, bitlen: int, mut: str): int =
    if (mut == "cur32" and bitlen == WORD_BITS) 0
    else if (mut == "no_final_mask") valIn
    else modPow2(valIn, bitlen)

  pure def crcSingleShotImpl(seed: int, nibs: List[int], bitlen: int, poly: int, mut: str): int = {
    val finalRaw = nibs.foldl(seed, (acc, nib) => crcNibbleImpl(acc, nib, bitlen, poly, mut))
    finalMask(finalRaw, bitlen, mut)
  }

  type St = {
    seed: int,
    input: List[int],
    raw: int,
    rem: int,
    refRem: int,
    singleRem: int,
    inCall: bool,
    chunks: int,
    curChunkLen: int,
    nonEmptyChunks: int,
    zeroLenChunks: int,
    signedUbHit: bool,
  }

  var st: St

  action init = {
    nondet seed = oneOf(INIT_SET)
    val cleanSeed = modPow2(seed, BITLEN)
    all {
      st' = {
        seed: seed,
        input: List(),
        raw: seed,
        rem: cleanSeed,
        refRem: polyCrcRef(seed, List(), BITLEN, POLY),
        singleRem: crcSingleShotImpl(seed, List(), BITLEN, POLY, MUT),
        inCall: true,
        chunks: 1,
        curChunkLen: 0,
        nonEmptyChunks: 0,
        zeroLenChunks: 0,
        signedUbHit: false,
      },
    }
  }

  action feedByte = {
    nondet nib = oneOf(NIB_SET)
    val nextInput = st.input.append(nib)
    val nextRaw = crcNibbleImpl(st.raw, nib, BITLEN, POLY, MUT)
    val nextRef = polyCrcRef(st.seed, nextInput, BITLEN, POLY)
    val nextSingle = crcSingleShotImpl(st.seed, nextInput, BITLEN, POLY, MUT)
    val ub = (MUT == "cur32" or MUT == "cur64") and (BITLEN == WORD_BITS) and (nib >= 8)
    all {
      st.inCall,
      st.input.length() < MAXLEN,
      st' = {
        ...st,
        input: nextInput,
        raw: nextRaw,
        rem: finalMask(nextRaw, BITLEN, MUT),
        refRem: nextRef,
        singleRem: nextSingle,
        curChunkLen: st.curChunkLen + 1,
        signedUbHit: st.signedUbHit or ub,
      },
    }
  }

  action finishCall = all {
    st.inCall,
    st' = {
      ...st,
      inCall: false,
      rem: finalMask(st.raw, BITLEN, MUT),
      nonEmptyChunks: if (st.curChunkLen > 0) st.nonEmptyChunks + 1 else st.nonEmptyChunks,
      zeroLenChunks: if (st.curChunkLen == 0) st.zeroLenChunks + 1 else st.zeroLenChunks,
    },
  }

  action startNextChunk = all {
    not(st.inCall),
    st.input.length() < MAXLEN,
    st.chunks < 3,
    st' = {
      ...st,
      inCall: true,
      raw: if (MUT == "wrong_next_init") st.seed else st.rem,
      chunks: st.chunks + 1,
      curChunkLen: 0,
    },
  }

  action step = any {
    feedByte,
    finishCall,
    startNextChunk,
  }

  invariant invRange = st.rem >= 0 and st.rem < pow2(BITLEN)
  invariant invRefEq = st.rem == st.refRem
  invariant invChunkEq = st.rem == st.singleRem
  invariant invNoSignedShiftUb = not(st.signedUbHit)

  invariant invAll = all {
    invRange,
    invRefEq,
    invChunkEq,
    invNoSignedShiftUb,
  }

  val witnessMultiChunk = not(st.inCall) and st.nonEmptyChunks >= 2 and st.input.length() >= 2
  val witnessZeroLen = not(st.inCall) and st.zeroLenChunks >= 1 and st.curChunkLen == 0

  invariant invNoMultiChunkWitness = not(witnessMultiChunk)
  invariant invNoZeroLenWitness = not(witnessZeroLen)
}

module vsf_crc_fixed_w4 {
  import vsf_crc_core(BITLEN = 4, POLY = 3, MUT = "fixed", MAXLEN = 3).*
}

module vsf_crc_fixed_w8 {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "fixed", MAXLEN = 3).*
}

module vsf_crc_cur32_w8 {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "cur32", MAXLEN = 2).*
}

module vsf_crc_cur64_w8 {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "cur64", MAXLEN = 2).*
}

module vsf_crc_m_wrong_shift {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "wrong_shift", MAXLEN = 2).*
}

module vsf_crc_m_no_xor_poly {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "no_xor_poly", MAXLEN = 2).*
}

module vsf_crc_m_no_final_mask {
  import vsf_crc_core(BITLEN = 4, POLY = 3, MUT = "no_final_mask", MAXLEN = 2).*
}

module vsf_crc_m_zero_xor {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "zero_xor", MAXLEN = 2).*
}

module vsf_crc_m_wrong_next_init {
  import vsf_crc_core(BITLEN = 8, POLY = 7, MUT = "wrong_next_init", MAXLEN = 2).*
}
