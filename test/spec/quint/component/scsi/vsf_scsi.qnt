// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_scsi_mut_rw_no_lba_bounds", "vsf_scsi_mut_mul_overflow", "vsf_scsi_mut_req_sense_oob", "vsf_scsi_mut_init_div_zero", "vsf_scsi_mut_buf_uninit_rw", "vsf_scsi_mut_fini_leak_mal", "vsf_scsi_mut_mal_err_stale_sense"], "entries": [{"id": "vsf_scsi_base", "main": "vsf_scsi", "expect": "pass", "invariants": ["invAll"], "source": "vsf_scsi"}, {"id": "vsf_scsi_mut_cdb16_len_overlap", "main": "vsf_scsi_mut_cdb16_len_overlap", "expect": "violation", "invariants": ["invAll"], "source": "vsf_scsi"}]}
module vsf_scsi_core {
  const MODE: str

  pure val NUM_BLOCKS = 4
  pure val BLOCK_SIZE = 2
  pure val BYTE_MOD = 16
  pure val ZERO_MEM = [0, 0, 0, 0]
  pure val WR_VALS = Set(1, 2)
  pure val PROBE_LBAS = Set(0, 1, 2, 3, 4)
  pure val PROBE_COUNTS = Set(0, 1, 2, 4, 8)
  pure val CDB_GROUPS = Set("cdb6", "cdb10", "cdb12", "cdb16")

  type ScsiState = {
    devState: str,
    malState: str,
    inflight: str,
    blockNum: int,
    blockSize: int,
    malBacking: List[int],
    refMem: List[int],
    reqLba: int,
    reqCount: int,
    reqVal: int,
    senseKey: str,
    asc: str,
    lastRet: int,
    lastOp: str,
    lastCapLba: int,
    readDataOk: bool,
    cdbParseError: bool,
    lbaOobError: bool,
    mulOverflowError: bool,
    replyOobError: bool,
    divZeroError: bool,
    uninitParamError: bool,
  }

  var scsi: ScsiState
  val vars = scsi

  pure def writeBlocks(mem: List[int], lba: int, count: int, v: int): List[int] =
    range(0, NUM_BLOCKS).foldl([], (acc, i) =>
      acc.append(if (i >= lba and i < lba + count) v else mem[i]))

  pure def readBlocks(mem: List[int], lba: int, count: int): List[int] =
    range(0, count).foldl([], (acc, i) => acc.append(mem[lba + i]))

  pure def inBoundsRw(lba: int, count: int, blkNum: int, blkSz: int): bool =
    lba >= 0 and count > 0 and lba < blkNum and lba + count <= blkNum and (count * blkSz) < BYTE_MOD

  action init = {
    scsi' = {
      devState: "uninit",
      malState: "uninit",
      inflight: "none",
      blockNum: 0,
      blockSize: 0,
      malBacking: ZERO_MEM,
      refMem: ZERO_MEM,
      reqLba: 0,
      reqCount: 0,
      reqVal: 0,
      senseKey: "no_sense",
      asc: "none",
      lastRet: 0,
      lastOp: "none",
      lastCapLba: -1,
      readDataOk: true,
      cdbParseError: false,
      lbaOobError: false,
      mulOverflowError: false,
      replyOobError: false,
      divZeroError: false,
      uninitParamError: false,
    }
  }

  action scsiInitReq = all {
    scsi.devState == "uninit",
    scsi.inflight == "none",
    scsi' = {
      ...scsi,
      devState: "initing",
      lastRet: 0,
      lastOp: "init_req",
    },
  }

  action scsiInitDone = {
    nondet outcome = oneOf(Set("ok_media", "ok_empty", "mal_fail"))
    val divZero = (outcome == "mal_fail") and (MODE == "init_div_zero")
    all {
      scsi.devState == "initing",
      scsi.inflight == "none",
      if (outcome == "ok_media") {
        scsi' = {
          ...scsi,
          devState: "ready",
          malState: "ready",
          blockNum: NUM_BLOCKS,
          blockSize: BLOCK_SIZE,
          senseKey: "no_sense",
          asc: "none",
          lastRet: 0,
          lastOp: "init_ok",
        }
      } else if (outcome == "ok_empty") {
        scsi' = {
          ...scsi,
          devState: "ready",
          malState: "ready",
          blockNum: 0,
          blockSize: BLOCK_SIZE,
          senseKey: "no_sense",
          asc: "none",
          lastRet: 0,
          lastOp: "init_empty",
        }
      } else {
        scsi' = {
          ...scsi,
          devState: "uninit",
          malState: "uninit",
          blockNum: 0,
          blockSize: 0,
          lastRet: -1,
          lastOp: "init_fail",
          divZeroError: scsi.divZeroError or divZero,
        }
      }
    }
  }

  action scsiFiniReq = all {
    scsi.devState == "ready",
    scsi.inflight == "none",
    scsi' = {
      ...scsi,
      devState: "fining",
      lastRet: 0,
      lastOp: "fini_req",
    },
  }

  action scsiFiniDone = {
    val nextMalState = if (MODE == "fini_leak_mal") scsi.malState else "uninit"
    all {
      scsi.devState == "fining",
      scsi.inflight == "none",
      scsi' = {
        ...scsi,
        devState: "uninit",
        malState: nextMalState,
        blockNum: 0,
        blockSize: 0,
        senseKey: "no_sense",
        asc: "none",
        lastRet: 0,
        lastOp: "fini_ok",
      },
    }
  }

  action scsiTestUnitReady = all {
    scsi.devState == "ready",
    scsi.inflight == "none",
    if (scsi.blockNum == 0) {
      scsi' = {
        ...scsi,
        senseKey: "not_ready",
        asc: "medium_not_present",
        lastRet: -1,
        lastOp: "tur_not_ready",
      }
    } else {
      scsi' = {
        ...scsi,
        senseKey: "no_sense",
        asc: "none",
        lastRet: 0,
        lastOp: "tur_ok",
      }
    }
  }

  action scsiReadCapacity = all {
    scsi.devState == "ready",
    scsi.inflight == "none",
    if (scsi.blockNum == 0) {
      scsi' = {
        ...scsi,
        senseKey: "not_ready",
        asc: "medium_not_present",
        lastRet: -1,
        lastCapLba: -1,
        lastOp: "read_cap_zero",
      }
    } else {
      scsi' = {
        ...scsi,
        senseKey: "no_sense",
        asc: "none",
        lastRet: 8,
        lastCapLba: scsi.blockNum - 1,
        lastOp: "read_cap_ok",
      }
    }
  }

  action scsiInquiry = {
    nondet evpd = oneOf(Bool)
    nondet page = oneOf(Set(0, 128, 255))
    nondet replyCap = oneOf(Set(3, 5, 36))
    all {
      scsi.devState == "ready",
      scsi.inflight == "none",
      if (not(evpd)) {
        if (page != 0) {
          scsi' = {
            ...scsi,
            senseKey: "illegal_request",
            asc: "invalid_field",
            lastRet: -1,
            lastOp: "inq_invalid_page",
          }
        } else if (replyCap < 36) {
          scsi' = {
            ...scsi,
            senseKey: "illegal_request",
            asc: "invalid_field",
            lastRet: -1,
            lastOp: "inq_short_buf",
          }
        } else {
          scsi' = {
            ...scsi,
            senseKey: "no_sense",
            asc: "none",
            lastRet: 36,
            lastOp: "inq_std_ok",
          }
        }
      } else {
        if (page == 0 and replyCap >= 5) {
          scsi' = {
            ...scsi,
            senseKey: "no_sense",
            asc: "none",
            lastRet: 5,
            lastOp: "inq_vpd0_ok",
          }
        } else if (page == 128 and replyCap >= 5) {
          scsi' = {
            ...scsi,
            senseKey: "no_sense",
            asc: "none",
            lastRet: 5,
            lastOp: "inq_vpd80_ok",
          }
        } else {
          scsi' = {
            ...scsi,
            senseKey: "illegal_request",
            asc: "invalid_field",
            lastRet: -1,
            lastOp: "inq_vpd_err",
          }
        }
      }
    }
  }

  action scsiRequestSense = {
    nondet allocLen = oneOf(Set(4, 18))
    val replyCap = allocLen
    val writesOob = (MODE == "req_sense_oob") and (replyCap < 13)
    all {
      scsi.devState == "ready",
      scsi.inflight == "none",
      scsi' = {
        ...scsi,
        lastRet: if (allocLen < 18) allocLen else 18,
        lastOp: "req_sense",
        replyOobError: scsi.replyOobError or writesOob,
      },
    }
  }

  action scsiPrepareBuffer = {
    nondet kind = oneOf(Set("rw_valid", "non_rw", "g10_2_alias"))
    val triggersUninit = (kind == "g10_2_alias") and (MODE == "buf_uninit_rw")
    all {
      scsi.devState == "ready",
      scsi.inflight == "none",
      scsi' = {
        ...scsi,
        lastRet: if (kind == "non_rw") 36 else 0,
        lastOp: "prep_buf",
        uninitParamError: scsi.uninitParamError or triggersUninit,
      },
    }
  }

  action scsiInvalidCmd = all {
    scsi.devState == "ready",
    scsi.inflight == "none",
    scsi' = {
      ...scsi,
      senseKey: "illegal_request",
      asc: "invalid_cmd",
      lastRet: -1,
      lastOp: "invalid_cmd",
    },
  }

  action scsiReadReq = {
    nondet grp = oneOf(CDB_GROUPS)
    nondet lba = oneOf(PROBE_LBAS)
    nondet count = oneOf(PROBE_COUNTS)
    val cdbBad = (grp == "cdb16") and (lba > 0) and (MODE == "cdb16_len_overlap")
    val byteSize = count * scsi.blockSize
    val mulOv = count > 0 and byteSize >= BYTE_MOD
    val isOob = (scsi.blockNum == 0) or (lba >= scsi.blockNum) or (count == 0) or (lba + count > scsi.blockNum)
    val bypassBounds = (MODE == "rw_no_lba_bounds") and (count > 0) and not(mulOv)
    val bypassMul = (MODE == "mul_overflow") and mulOv
    val accepted =
      if (cdbBad) false
      else if (bypassBounds) true
      else if (bypassMul) true
      else inBoundsRw(lba, count, scsi.blockNum, scsi.blockSize)
    all {
      scsi.devState == "ready",
      scsi.inflight == "none",
      if (cdbBad) {
        scsi' = {
          ...scsi,
          cdbParseError: true,
          lastRet: -1,
          lastOp: "read_cdb_bad",
        }
      } else if (not(accepted)) {
        scsi' = {
          ...scsi,
          senseKey: if (scsi.blockNum == 0) "not_ready" else "illegal_request",
          asc: if (scsi.blockNum == 0) "medium_not_present" else "addr_oob",
          lastRet: -1,
          lastOp: "read_oob_reject",
        }
      } else if (isOob or mulOv) {
        scsi' = {
          ...scsi,
          lbaOobError: scsi.lbaOobError or isOob,
          mulOverflowError: scsi.mulOverflowError or mulOv,
          lastOp: "read_bad_accepted",
        }
      } else {
        scsi' = {
          ...scsi,
          malState: "busy_read",
          inflight: "read",
          reqLba: lba,
          reqCount: count,
          lastRet: 0,
          lastOp: if (grp == "cdb16") "read16_req" else "read_req",
        }
      }
    }
  }

  action scsiReadDone = {
    nondet malOk = oneOf(Bool)
    val got = readBlocks(scsi.malBacking, scsi.reqLba, scsi.reqCount)
    val exp = readBlocks(scsi.refMem, scsi.reqLba, scsi.reqCount)
    val keepStaleSense = (MODE == "mal_err_stale_sense")
    all {
      scsi.devState == "ready",
      scsi.inflight == "read",
      scsi.malState == "busy_read",
      if (malOk) {
        scsi' = {
          ...scsi,
          malState: "ready",
          inflight: "none",
          reqLba: 0,
          reqCount: 0,
          senseKey: "no_sense",
          asc: "none",
          lastRet: scsi.reqCount * scsi.blockSize,
          lastOp: if (scsi.lastOp == "read16_req") "read16_ok" else "read_ok",
          readDataOk: scsi.readDataOk and (got == exp),
        }
      } else {
        scsi' = {
          ...scsi,
          malState: "ready",
          inflight: "none",
          reqLba: 0,
          reqCount: 0,
          senseKey: if (keepStaleSense) scsi.senseKey else "medium_error",
          asc: if (keepStaleSense) scsi.asc else "none",
          lastRet: -1,
          lastOp: "read_mal_err",
        }
      }
    }
  }

  action scsiWriteReq = {
    nondet grp = oneOf(CDB_GROUPS)
    nondet lba = oneOf(PROBE_LBAS)
    nondet count = oneOf(PROBE_COUNTS)
    nondet v = oneOf(WR_VALS)
    val cdbBad = (grp == "cdb16") and (lba > 0) and (MODE == "cdb16_len_overlap")
    val byteSize = count * scsi.blockSize
    val mulOv = count > 0 and byteSize >= BYTE_MOD
    val isOob = (scsi.blockNum == 0) or (lba >= scsi.blockNum) or (count == 0) or (lba + count > scsi.blockNum)
    val bypassBounds = (MODE == "rw_no_lba_bounds") and (count > 0) and not(mulOv)
    val bypassMul = (MODE == "mul_overflow") and mulOv
    val accepted =
      if (cdbBad) false
      else if (bypassBounds) true
      else if (bypassMul) true
      else inBoundsRw(lba, count, scsi.blockNum, scsi.blockSize)
    all {
      scsi.devState == "ready",
      scsi.inflight == "none",
      if (cdbBad) {
        scsi' = {
          ...scsi,
          cdbParseError: true,
          lastRet: -1,
          lastOp: "write_cdb_bad",
        }
      } else if (not(accepted)) {
        scsi' = {
          ...scsi,
          senseKey: if (scsi.blockNum == 0) "not_ready" else "illegal_request",
          asc: if (scsi.blockNum == 0) "medium_not_present" else "addr_oob",
          lastRet: -1,
          lastOp: "write_oob_reject",
        }
      } else if (isOob or mulOv) {
        scsi' = {
          ...scsi,
          lbaOobError: scsi.lbaOobError or isOob,
          mulOverflowError: scsi.mulOverflowError or mulOv,
          lastOp: "write_bad_accepted",
        }
      } else {
        scsi' = {
          ...scsi,
          malState: "busy_write",
          inflight: "write",
          reqLba: lba,
          reqCount: count,
          reqVal: v,
          lastRet: 0,
          lastOp: "write_req",
        }
      }
    }
  }

  action scsiWriteDone = {
    nondet malOk = oneOf(Bool)
    val nextMem = writeBlocks(scsi.malBacking, scsi.reqLba, scsi.reqCount, scsi.reqVal)
    val keepStaleSense = (MODE == "mal_err_stale_sense")
    all {
      scsi.devState == "ready",
      scsi.inflight == "write",
      scsi.malState == "busy_write",
      if (malOk) {
        scsi' = {
          ...scsi,
          malState: "ready",
          inflight: "none",
          malBacking: nextMem,
          refMem: nextMem,
          reqLba: 0,
          reqCount: 0,
          reqVal: 0,
          senseKey: "no_sense",
          asc: "none",
          lastRet: scsi.reqCount * scsi.blockSize,
          lastOp: "write_ok",
        }
      } else {
        scsi' = {
          ...scsi,
          malState: "ready",
          inflight: "none",
          reqLba: 0,
          reqCount: 0,
          reqVal: 0,
          senseKey: if (keepStaleSense) scsi.senseKey else "medium_error",
          asc: if (keepStaleSense) scsi.asc else "none",
          lastRet: -1,
          lastOp: "write_mal_err",
        }
      }
    }
  }

  action step = any {
    scsiInitReq,
    scsiInitDone,
    scsiFiniReq,
    scsiFiniDone,
    scsiTestUnitReady,
    scsiReadCapacity,
    scsiInquiry,
    scsiRequestSense,
    scsiPrepareBuffer,
    scsiInvalidCmd,
    scsiReadReq,
    scsiReadDone,
    scsiWriteReq,
    scsiWriteDone,
  }

  val invLifecycle = all {
    (scsi.devState == "ready") implies (scsi.malState != "uninit" and scsi.blockSize > 0),
    (scsi.devState == "uninit") implies (scsi.malState == "uninit" and scsi.inflight == "none" and scsi.blockNum == 0),
    (scsi.devState == "initing") implies (scsi.malState == "uninit" and scsi.inflight == "none"),
    (scsi.devState == "fining") implies (scsi.inflight == "none"),
  }

  val invSingleInflight = all {
    (scsi.inflight == "read") == (scsi.malState == "busy_read"),
    (scsi.inflight == "write") == (scsi.malState == "busy_write"),
    (scsi.inflight != "none") implies (scsi.devState == "ready"),
  }

  val invCdbAndBoundsSafety = all {
    not(scsi.cdbParseError),
    not(scsi.lbaOobError),
    not(scsi.mulOverflowError),
    not(scsi.replyOobError),
    not(scsi.divZeroError),
    not(scsi.uninitParamError),
  }

  val invDataCoherence = all {
    scsi.malBacking == scsi.refMem,
    scsi.readDataOk,
  }

  val invSenseConsistency = all {
    (scsi.lastOp.in(Set("read_mal_err", "write_mal_err", "read_oob_reject", "write_oob_reject", "invalid_cmd", "tur_not_ready", "read_cap_zero", "inq_invalid_page", "inq_vpd_err"))) implies (scsi.senseKey != "no_sense" and scsi.lastRet < 0),
    (scsi.lastOp == "read_cap_ok") implies (scsi.lastCapLba == scsi.blockNum - 1 and scsi.senseKey == "no_sense"),
  }

  val invAll = all {
    invLifecycle,
    invSingleInflight,
    invCdbAndBoundsSafety,
    invDataCoherence,
    invSenseConsistency,
  }

  val witnessRead16Ok = scsi.devState == "ready" and scsi.lastOp == "read16_ok" and scsi.readDataOk
  val witnessWriteOk = scsi.devState == "ready" and scsi.lastOp == "write_ok" and scsi.malBacking != ZERO_MEM
  val witnessReadOobRejected = scsi.devState == "ready" and scsi.lastOp == "read_oob_reject" and scsi.senseKey == "illegal_request" and scsi.asc == "addr_oob"
  val witnessRequestSenseAfterError = scsi.devState == "ready" and scsi.lastOp == "req_sense" and scsi.senseKey != "no_sense"
  val witnessReadCapZeroMedia = scsi.devState == "ready" and scsi.lastOp == "read_cap_zero" and scsi.senseKey == "not_ready"
  val witnessInquiryVpd80 = scsi.devState == "ready" and scsi.lastOp == "inq_vpd80_ok" and scsi.lastRet == 5

  val notWitnessRead16Ok = not(witnessRead16Ok)
  val notWitnessWriteOk = not(witnessWriteOk)
  val notWitnessReadOobRejected = not(witnessReadOobRejected)
  val notWitnessRequestSenseAfterError = not(witnessRequestSenseAfterError)
  val notWitnessReadCapZeroMedia = not(witnessReadCapZeroMedia)
  val notWitnessInquiryVpd80 = not(witnessInquiryVpd80)

  temporal propInitTerminates =
    scsiInitDone.weakFair(vars) implies
      always((scsi.devState == "initing") implies eventually(scsi.devState == "ready" or scsi.devState == "uninit"))

  temporal propFiniTerminates =
    scsiFiniDone.weakFair(vars) implies
      always((scsi.devState == "fining") implies eventually(scsi.devState == "uninit" and scsi.malState == "uninit"))

  temporal propReadTerminates =
    scsiReadDone.weakFair(vars) implies
      always((scsi.inflight == "read") implies eventually(scsi.inflight == "none"))

  temporal propWriteTerminates =
    scsiWriteDone.weakFair(vars) implies
      always((scsi.inflight == "write") implies eventually(scsi.inflight == "none"))
}

module vsf_scsi {
  import vsf_scsi_core(MODE = "contract").*
}

module vsf_scsi_mut_cdb16_len_overlap {
  import vsf_scsi_core(MODE = "cdb16_len_overlap").*
}

module vsf_scsi_mut_rw_no_lba_bounds {
  import vsf_scsi_core(MODE = "rw_no_lba_bounds").*
}

module vsf_scsi_mut_mul_overflow {
  import vsf_scsi_core(MODE = "mul_overflow").*
}

module vsf_scsi_mut_req_sense_oob {
  import vsf_scsi_core(MODE = "req_sense_oob").*
}

module vsf_scsi_mut_init_div_zero {
  import vsf_scsi_core(MODE = "init_div_zero").*
}

module vsf_scsi_mut_buf_uninit_rw {
  import vsf_scsi_core(MODE = "buf_uninit_rw").*
}

module vsf_scsi_mut_fini_leak_mal {
  import vsf_scsi_core(MODE = "fini_leak_mal").*
}

module vsf_scsi_mut_mal_err_stale_sense {
  import vsf_scsi_core(MODE = "mal_err_stale_sense").*
}
