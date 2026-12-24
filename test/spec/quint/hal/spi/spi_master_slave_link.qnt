// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_spi_master_slave_link", "main": "spi_master_slave_link", "expect": "pass", "invariants": ["invInductive"], "source": "Wave 2 Phase D1"}, {"id": "hal_spi_master_slave_link_wit_duplex", "main": "spi_master_slave_link", "expect": "violation", "invariants": ["noWitDuplexCpl"], "source": "Wave 2 Phase D1"}, {"id": "hal_spi_master_slave_link_wit_underrun", "main": "spi_master_slave_link", "expect": "violation", "invariants": ["noWitUnderrun"], "source": "Wave 2 Phase D1"}, {"id": "hal_spi_master_slave_link_wit_short_recovery", "main": "spi_master_slave_link", "expect": "violation", "invariants": ["noWitShortRecovery"], "source": "Wave 2 Phase D1"}, {"id": "hal_spi_master_slave_link_mut_leak_ring", "main": "spi_master_slave_link_mut_leak_ring", "expect": "violation", "invariants": ["invInductive"], "source": "Wave 2 Phase D1"}]}
module spi_master_slave_link_core {
  const MAX_LEN: int
  const MAX_TXN: int
  const MUT_LEAK_RING: bool

  var txnId: int
  var lastOp: str

  var nssActive: bool
  var mosiCount: int
  var misoCount: int
  var underruns: int

  var mEnabled: bool
  var mCsActive: bool
  var mActive: bool
  var mCount: int
  var mDone: int
  var mCplIrq: bool
  var mOutcome: str

  var sEnabled: bool
  var sReady: bool
  var sActive: bool
  var sCount: int
  var sDone: int
  var sSawNss: bool
  var sCplIrq: bool
  var sOutcome: str

  action init = all {
    txnId' = 1,
    lastOp' = "init",
    nssActive' = false,
    mosiCount' = 0,
    misoCount' = 0,
    underruns' = 0,
    mEnabled' = false,
    mCsActive' = false,
    mActive' = false,
    mCount' = 0,
    mDone' = 0,
    mCplIrq' = false,
    mOutcome' = "none",
    sEnabled' = false,
    sReady' = false,
    sActive' = false,
    sCount' = 0,
    sDone' = 0,
    sSawNss' = false,
    sCplIrq' = false,
    sOutcome' = "none",
  }

  action actEnableBoth = all {
    not(mEnabled) or not(sEnabled),
    mEnabled' = true,
    sEnabled' = true,
    lastOp' = "enable",
    txnId' = txnId,
    nssActive' = nssActive,
    mosiCount' = mosiCount, misoCount' = misoCount, underruns' = underruns,
    mCsActive' = mCsActive, mActive' = mActive, mCount' = mCount, mDone' = mDone,
    mCplIrq' = mCplIrq, mOutcome' = mOutcome,
    sReady' = sReady, sActive' = sActive, sCount' = sCount, sDone' = sDone,
    sSawNss' = sSawNss, sCplIrq' = sCplIrq, sOutcome' = sOutcome,
  }

  action actSlaveArm = {
    nondet cnt = oneOf(1.to(MAX_LEN))
    val cleanMosi = if (not(nssActive) and not(sReady)) 0 else mosiCount
    all {
      sEnabled,
      not(sActive),
      sOutcome == "none",
      sReady' = true,
      sActive' = true,
      sCount' = cnt,
      sDone' = 0,
      sSawNss' = nssActive,
      sCplIrq' = false,
      sOutcome' = "none",
      misoCount' = cnt,
      mosiCount' = cleanMosi,
      lastOp' = "slave_arm",
      txnId' = txnId,
      nssActive' = nssActive, underruns' = underruns,
      mEnabled' = mEnabled, mCsActive' = mCsActive, mActive' = mActive,
      mCount' = mCount, mDone' = mDone, mCplIrq' = mCplIrq, mOutcome' = mOutcome,
      sEnabled' = sEnabled,
    }
  }

  action actMasterCsAssert = {
    val cleanMosi = if (not(sReady)) 0 else mosiCount
    val cleanMiso = if (not(sReady)) 0 else misoCount
    all {
      mEnabled,
      not(nssActive),
      not(mActive),
      mOutcome == "none",
      nssActive' = true,
      mCsActive' = true,
      mosiCount' = cleanMosi,
      misoCount' = cleanMiso,
      sSawNss' = if (sActive) true else sSawNss,
      lastOp' = "master_cs_active",
      txnId' = txnId,
      underruns' = underruns,
      mEnabled' = mEnabled, mActive' = mActive, mCount' = mCount, mDone' = mDone,
      mCplIrq' = mCplIrq, mOutcome' = mOutcome,
      sEnabled' = sEnabled, sReady' = sReady, sActive' = sActive,
      sCount' = sCount, sDone' = sDone,
      sCplIrq' = sCplIrq, sOutcome' = sOutcome,
    }
  }

  action actMasterStartXfer = {
    nondet cnt = oneOf(1.to(MAX_LEN))
    all {
      mEnabled,
      mCsActive,
      not(mActive),
      mOutcome == "none",
      mActive' = true,
      mCount' = cnt,
      mDone' = 0,
      mCplIrq' = false,
      mOutcome' = "none",
      lastOp' = "master_start_xfer",
      txnId' = txnId,
      nssActive' = nssActive,
      mosiCount' = mosiCount, misoCount' = misoCount, underruns' = underruns,
      mEnabled' = mEnabled, mCsActive' = mCsActive,
      sEnabled' = sEnabled, sReady' = sReady, sActive' = sActive,
      sCount' = sCount, sDone' = sDone, sSawNss' = sSawNss,
      sCplIrq' = sCplIrq, sOutcome' = sOutcome,
    }
  }

  action actMasterClockByte = {
    val hadMiso = misoCount > 0
    val nextMiso = if (hadMiso) misoCount - 1 else 0
    val nextUnderrun = if (hadMiso) underruns else underruns + 1
    val nextDone = mDone + 1
    val finished = nextDone == mCount
    all {
      mEnabled,
      mActive,
      mDone < mCount,
      mosiCount < MAX_LEN * 2,
      mDone' = nextDone,
      mActive' = not(finished),
      mCplIrq' = if (finished) true else mCplIrq,
      mOutcome' = if (finished) (if (hadMiso) "cpl" else "underrun") else mOutcome,
      misoCount' = nextMiso,
      mosiCount' = mosiCount + 1,
      underruns' = nextUnderrun,
      lastOp' = if (hadMiso) "clock_byte" else "clock_underrun",
      txnId' = txnId,
      nssActive' = nssActive,
      mEnabled' = mEnabled, mCsActive' = mCsActive, mCount' = mCount,
      sEnabled' = sEnabled, sReady' = sReady, sActive' = sActive,
      sCount' = sCount, sDone' = sDone, sSawNss' = sSawNss,
      sCplIrq' = sCplIrq, sOutcome' = sOutcome,
    }
  }

  action actSlaveDrainByte = {
    val nextDone = sDone + 1
    val finished = nextDone == sCount
    all {
      sEnabled,
      sActive,
      mosiCount > 0,
      sDone < sCount,
      sDone' = nextDone,
      mosiCount' = if (finished and not(nssActive) and not(MUT_LEAK_RING)) 0 else mosiCount - 1,
      sActive' = not(finished),
      sReady' = if (finished) false else sReady,
      sCplIrq' = if (finished) true else sCplIrq,
      sOutcome' = if (finished) "cpl" else sOutcome,
      sSawNss' = if (nssActive) true else sSawNss,
      lastOp' = "slave_drain",
      txnId' = txnId,
      nssActive' = nssActive,
      misoCount' = if (finished and not(nssActive) and not(MUT_LEAK_RING)) 0 else misoCount,
      underruns' = underruns,
      mEnabled' = mEnabled, mCsActive' = mCsActive, mActive' = mActive,
      mCount' = mCount, mDone' = mDone, mCplIrq' = mCplIrq, mOutcome' = mOutcome,
      sEnabled' = sEnabled, sCount' = sCount,
    }
  }

  action actMasterCsDeassert = {
    val wasActive = mActive
    val isShort = wasActive and (mDone < mCount)
    val nextMiso = if (MUT_LEAK_RING) misoCount else 0
    val nextMosi = if (MUT_LEAK_RING) mosiCount else (if (not(sReady)) 0 else mosiCount)
    all {
      mEnabled,
      nssActive,
      nssActive' = false,
      mCsActive' = false,
      mActive' = false,
      mCplIrq' = or(mCplIrq, wasActive),
      mOutcome' = if (isShort) "short" else mOutcome,
      misoCount' = nextMiso,
      mosiCount' = nextMosi,
      lastOp' = if (isShort) "master_cs_early_deassert" else "master_cs_inactive",
      txnId' = txnId,
      underruns' = underruns,
      mEnabled' = mEnabled, mCount' = mCount, mDone' = mDone,
      sEnabled' = sEnabled, sReady' = sReady, sActive' = sActive,
      sCount' = sCount, sDone' = sDone, sSawNss' = sSawNss,
      sCplIrq' = sCplIrq, sOutcome' = sOutcome,
    }
  }

  action actSlaveCsEnd = {
    val canDrain = if (mosiCount < sCount - sDone) mosiCount else (sCount - sDone)
    val nextDone = sDone + canDrain
    val isShort = nextDone < sCount
    val nextMosi = if (MUT_LEAK_RING) (mosiCount - canDrain) else 0
    val nextMiso = if (MUT_LEAK_RING) misoCount else 0
    all {
      sEnabled,
      sActive,
      sSawNss,
      not(nssActive),
      sDone' = nextDone,
      sActive' = false,
      sReady' = false,
      mosiCount' = nextMosi,
      misoCount' = nextMiso,
      sCplIrq' = true,
      sOutcome' = if (isShort) "short" else "cpl",
      sSawNss' = true,
      lastOp' = if (isShort) "slave_short_end" else "slave_cs_end",
      txnId' = txnId,
      nssActive' = nssActive, underruns' = underruns,
      mEnabled' = mEnabled, mCsActive' = mCsActive, mActive' = mActive,
      mCount' = mCount, mDone' = mDone, mCplIrq' = mCplIrq, mOutcome' = mOutcome,
      sEnabled' = sEnabled, sCount' = sCount,
    }
  }

  action actNextTxn = all {
    mEnabled,
    sEnabled,
    not(nssActive),
    not(mActive),
    not(sActive),
    (mOutcome != "none") or (sOutcome != "none"),
    txnId < MAX_TXN,
    txnId' = txnId + 1,
    mCount' = 0,
    mDone' = 0,
    mCplIrq' = false,
    mOutcome' = "none",
    sCount' = 0,
    sDone' = 0,
    sReady' = false,
    sSawNss' = false,
    sCplIrq' = false,
    sOutcome' = "none",
    lastOp' = "next_txn",
    nssActive' = nssActive,
    mosiCount' = mosiCount, misoCount' = misoCount, underruns' = underruns,
    mEnabled' = mEnabled, mCsActive' = mCsActive, mActive' = mActive,
    sEnabled' = sEnabled, sActive' = sActive,
  }

  action step = any {
    actEnableBoth,
    actSlaveArm,
    actMasterCsAssert,
    actMasterStartXfer,
    actMasterClockByte,
    actSlaveDrainByte,
    actMasterCsDeassert,
    actSlaveCsEnd,
    actNextTxn,
  }

  invariant invBounds = all {
    txnId >= 1 and txnId <= MAX_TXN,
    0 <= mDone and mDone <= mCount and mCount <= MAX_LEN,
    0 <= sDone and sDone <= sCount and sCount <= MAX_LEN,
    0 <= mosiCount and mosiCount <= MAX_LEN * 2,
    0 <= misoCount and misoCount <= MAX_LEN,
    underruns >= 0,
    not(mActive) and (mOutcome == "cpl") implies (mDone == mCount),
    not(mActive) and (mOutcome == "short") implies (mDone < mCount),
    not(sActive) and (sOutcome == "short") implies (sDone < sCount),
    not(sActive) and (sOutcome == "cpl") implies (sDone == sCount),
  }

  invariant invCleanBusAfterCs = all {
    (not(nssActive) and not(mActive) and not(sActive) and (mOutcome != "none" or sOutcome != "none"))
      implies (misoCount == 0 and mosiCount == 0),
  }

  invariant invInductive = all {
    invBounds,
    invCleanBusAfterCs,
  }

  invariant noWitDuplexCpl = not(mOutcome == "cpl" and sOutcome == "cpl" and txnId == MAX_TXN)
  invariant noWitUnderrun = (underruns == 0)
  invariant noWitShortRecovery = not(txnId > 1 and mOutcome == "cpl" and sOutcome == "cpl")
}

module spi_master_slave_link {
  import spi_master_slave_link_core(MAX_LEN = 2, MAX_TXN = 2, MUT_LEAK_RING = false).*
}

module spi_master_slave_link_mut_leak_ring {
  import spi_master_slave_link_core(MAX_LEN = 2, MAX_TXN = 2, MUT_LEAK_RING = true).*
}
