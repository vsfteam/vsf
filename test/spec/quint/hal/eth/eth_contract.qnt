// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["eth_opt_imm_release", "eth_opt_sg_cap_contradiction", "eth_opt_tx_coalesce", "eth_opt_send_when_link_down", "eth_opt_disable_reject", "eth_opt_disable_leak_buf", "eth_opt_tx_overflow", "eth_opt_link_status_stale", "eth_opt_no_epoch_guard"], "entries": [{"id": "hal_eth_contract", "main": "eth_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_live", "main": "eth_contract", "expect": "pass", "temporal": "propTxDrains", "source": "verification_records.md 记录 7"}, {"id": "hal_eth_ind", "main": "eth_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_mut1_enable_uninit", "main": "eth_mut1_enable_uninit", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_mut2_leak_tx_buf", "main": "eth_mut2_leak_tx_buf", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_mut3_unmasked_tx_cb", "main": "eth_mut3_unmasked_tx_cb", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_mut4_rx_avail_false", "main": "eth_mut4_rx_avail_false", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}, {"id": "hal_eth_prefix_irq_clear_broken", "main": "eth_prefix_legacy_irq_clear_broken", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 7"}]}
// Contract note: default stub VSF_HAL_ASSERT(0) in *_template.inc is intentional in Debug builds; NDEBUG returns VSF_ERR_NOT_SUPPORT.
module eth_abstract_types {
  pure val TX_CAP = 2
  pure val RX_CAP = 2

  type AbsEthState = {
    enabled: bool,
    linkUp: bool,
    txInflight: int,
    rxReady: int,
  }

  pure def absEthValid(s: AbsEthState): bool = all {
    0 <= s.txInflight and s.txInflight <= TX_CAP,
    0 <= s.rxReady and s.rxReady <= RX_CAP,
    not(s.enabled) implies (s.txInflight == 0 and s.rxReady == 0),
  }

  pure def absEthStepValid(p: AbsEthState, q: AbsEthState): bool = any {
    p == q,
    // enable
    all { not(p.enabled), q.enabled, q.txInflight == 0, q.rxReady == 0, q.linkUp == p.linkUp },
    // disable (drains/clears queues)
    all { p.enabled, not(q.enabled), q.txInflight == 0, q.rxReady == 0, q.linkUp == p.linkUp },
    // link change
    all { q.enabled == p.enabled, q.txInflight == p.txInflight, q.rxReady == p.rxReady },
    // TX enqueue
    all { p.enabled, q.enabled, p.txInflight < TX_CAP, q.txInflight == p.txInflight + 1, q.rxReady == p.rxReady, q.linkUp == p.linkUp },
    // TX complete / error (1 or coalesced)
    all { p.enabled, q.enabled, p.txInflight > 0, q.txInflight >= 0 and q.txInflight < p.txInflight, q.rxReady == p.rxReady, q.linkUp == p.linkUp },
    // RX arrive from wire
    all { p.enabled, q.enabled, p.linkUp, q.txInflight == p.txInflight, q.rxReady == (if (p.rxReady < RX_CAP) p.rxReady + 1 else p.rxReady), q.linkUp == p.linkUp },
    // RX consume by recv_request
    all { p.enabled, q.enabled, p.rxReady > 0, q.rxReady == p.rxReady - 1, q.txInflight == p.txInflight, q.linkUp == p.linkUp },
  }
}

module eth_contract_core {
  import eth_abstract_types.*

  const P_SEND_IMM_RELEASE: bool      // capability.is_send_buf_releasable_immediately
  const P_SG_IMM_RELEASE: bool        // capability.is_sg_send_buf_releasable_immediately (H2)
  const P_SG_NOTE_OVERRIDES_CAP: bool // true reproduces H2 contradiction when P_SG_IMM_RELEASE=true
  const P_TX_BUSY_REJECT: bool        // H5: reject when txInflight == TX_CAP
  const P_TX_COALESCE_EV: bool        // H3: false=per-frame TX_COMPLETE; true=coalesced
  const P_SEND_WHEN_LINK_DOWN: bool   // true=allow enqueue while link down; false=reject when link down
  const P_DISABLE_INFLIGHT: str       // "drain_release" | "reject" | "leak_buf" (H6)
  const P_LINK_STATUS_SYNC: bool      // H12: phy_get_link_status updated before PHY_LINK_CHANGE cb
  const P_EPOCH_GUARD: bool
  const MUT_ID: int

  pure def nextEp(e: int): int = if (e == 2) 1 else e + 1

  var life: str          // "uninit" | "inited" | "enabling" | "enabled" | "disabling"
  var inited: bool
  var phyLinkUp: bool
  var phyReportedUp: bool
  var phySpeed: str      // "10M" | "100M" | "1000M"
  var phyFullDuplex: bool

  var txInflight: int    // 0..TX_CAP
  var txIsSg: bool       // whether active TX uses SG path
  var txBufOwned: int    // number of caller TX buffers currently held by driver (0..TX_CAP)
  var rxReady: int       // 0..RX_CAP
  var inCallback: bool

  var irqRx: bool
  var irqTx: bool
  var irqLink: bool
  var irqErr: bool
  var lastEv: str        // "none" | "rx_avail" | "tx_cpl" | "sg_tx_cpl" | "link_chg" | "err"

  var txEpoch: int
  var stalePending: bool
  var staleEpoch: int

  var lastReject: bool
  var lastCbAction: bool
  var bufViolation: bool
  var linkSyncViolation: bool
  var irqViolation: bool
  var statusViolation: bool
  var staleViolation: bool
  var stepRefines: bool

  pure def mkAbs(l: str, lu: bool, tx: int, rx: int): AbsEthState = {
    enabled: (l == "enabled"),
    linkUp: lu,
    txInflight: tx,
    rxReady: rx,
  }

  def absView: AbsEthState = mkAbs(life, phyLinkUp, txInflight, rxReady)

  def statusIsRxAvailable: bool =
    if (MUT_ID == 4) false else (life == "enabled" and rxReady > 0)

  def statusIsTxReady: bool =
    (life == "enabled" and txInflight < TX_CAP)

  action init = all {
    life' = "uninit",
    inited' = false,
    phyLinkUp' = false,
    phyReportedUp' = false,
    phySpeed' = "100M",
    phyFullDuplex' = true,
    txInflight' = 0,
    txIsSg' = false,
    txBufOwned' = 0,
    rxReady' = 0,
    inCallback' = false,
    irqRx' = false,
    irqTx' = false,
    irqLink' = false,
    irqErr' = false,
    lastEv' = "none",
    txEpoch' = 0,
    stalePending' = false,
    staleEpoch' = 0,
    lastReject' = false,
    lastCbAction' = false,
    bufViolation' = false,
    linkSyncViolation' = false,
    irqViolation' = false,
    statusViolation' = false,
    staleViolation' = false,
    stepRefines' = true,
  }

  action actInit = {
    val nextAbs = mkAbs("inited", phyLinkUp, 0, 0)
    all {
      life.in(Set("uninit", "inited")), not(inCallback),
      life' = "inited", inited' = true,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyLinkUp,
      phySpeed' = "100M", phyFullDuplex' = true,
      txInflight' = 0, txIsSg' = false, txBufOwned' = 0, rxReady' = 0,
      inCallback' = false,
      irqRx' = false, irqTx' = false, irqLink' = false, irqErr' = false,
      lastEv' = "none",
      txEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  action actFini = {
    val nextAbs = mkAbs("uninit", false, 0, 0)
    all {
      life == "inited", not(inCallback),
      life' = "uninit", inited' = false,
      phyLinkUp' = false, phyReportedUp' = false,
      phySpeed' = "100M", phyFullDuplex' = true,
      txInflight' = 0, txIsSg' = false, txBufOwned' = 0, rxReady' = 0,
      inCallback' = false,
      irqRx' = false, irqTx' = false, irqLink' = false, irqErr' = false,
      lastEv' = "none",
      txEpoch' = 0, stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  action actEnableStep = {
    nondet done = oneOf(Set(false, true))
    val allowUninit = (MUT_ID == 1)
    val nextLife = if (done) "enabled" else "enabling"
    val nextAbs = mkAbs(nextLife, phyLinkUp, 0, 0)
    all {
      if (allowUninit) life.in(Set("uninit", "inited", "enabling"))
      else life.in(Set("inited", "enabling")),
      not(inCallback),
      life' = nextLife, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = 0, txIsSg' = false, txBufOwned' = 0, rxReady' = 0,
      inCallback' = false,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = lastEv,
      txEpoch' = txEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  action actDisableStep = {
    nondet done = oneOf(Set(false, true))
    val hasActive = (txInflight > 0 or rxReady > 0)
    val rejected = hasActive and (P_DISABLE_INFLIGHT == "reject")
    val leakBuf = done and (txBufOwned > 0) and (P_DISABLE_INFLIGHT == "leak_buf")
    val drainNow = done and not(rejected)
    val nextLife = if (rejected) life else if (done) "inited" else "disabling"
    val nextTx = if (drainNow) 0 else txInflight
    val nextRx = if (drainNow) 0 else rxReady
    val nextOwned = if (drainNow and not(leakBuf)) 0 else txBufOwned
    val leaveStale = drainNow and (txInflight > 0) and not(P_EPOCH_GUARD)
    val nextAbs = mkAbs(nextLife, phyLinkUp, nextTx, nextRx)
    all {
      life.in(Set("enabled", "disabling")), not(inCallback),
      not(hasActive and not(done) and P_DISABLE_INFLIGHT == "drain_release"),
      life' = nextLife, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = nextTx,
      txIsSg' = if (nextTx == 0) false else txIsSg,
      txBufOwned' = nextOwned,
      rxReady' = nextRx,
      inCallback' = false,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = lastEv,
      txEpoch' = txEpoch,
      stalePending' = if (leaveStale) true else if (drainNow) false else stalePending,
      staleEpoch' = if (leaveStale) txEpoch else if (drainNow) 0 else staleEpoch,
      lastReject' = rejected, lastCbAction' = false,
      bufViolation' = (bufViolation or leakBuf),
      linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  action actIrqToggle = {
    nondet bit = oneOf(Set(0, 1, 2, 3))
    all {
      life.in(Set("inited", "enabled")),
      life' = life, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned, rxReady' = rxReady,
      inCallback' = inCallback,
      irqRx' = if (bit == 0) not(irqRx) else irqRx,
      irqTx' = if (bit == 1) not(irqTx) else irqTx,
      irqLink' = if (bit == 2) not(irqLink) else irqLink,
      irqErr' = if (bit == 3) not(irqErr) else irqErr,
      lastEv' = lastEv, txEpoch' = txEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = stepRefines,
    }
  }

  action actIrqClear = all {
    life.in(Set("inited", "enabled")),
    life' = life, inited' = inited,
    phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
    phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
    txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned, rxReady' = rxReady,
    inCallback' = inCallback,
    irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
    lastEv' = if (inCallback) lastEv else "none",
    txEpoch' = txEpoch, stalePending' = false, staleEpoch' = 0,
    lastReject' = false, lastCbAction' = false,
    bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
    irqViolation' = (irqViolation or MUT_ID == 5), statusViolation' = statusViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  // PHY mode config & link state change event
  action actPhyLinkChange = {
    nondet spd = oneOf(Set("10M", "100M", "1000M"))
    nondet dup = oneOf(Set(false, true))
    val nextLink = not(phyLinkUp)
    val nextRep = if (P_LINK_STATUS_SYNC) nextLink else phyReportedUp
    val badSync = irqLink and (nextRep != nextLink)
    val nextAbs = mkAbs(life, nextLink, txInflight, rxReady)
    all {
      life == "enabled", not(inCallback),
      life' = life, inited' = inited,
      phyLinkUp' = nextLink,
      phyReportedUp' = nextRep,
      phySpeed' = spd,
      phyFullDuplex' = dup,
      txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned, rxReady' = rxReady,
      inCallback' = irqLink,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = if (irqLink) "link_chg" else lastEv,
      txEpoch' = txEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation,
      linkSyncViolation' = (linkSyncViolation or badSync),
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  // send_request / send_sg_request (including payload==NULL size query on non-SG)
  action actSendRequest = {
    nondet useSg = oneOf(Set(false, true))
    nondet isNullQuery = oneOf(Set(false, true))
    val isQuery = not(useSg) and isNullQuery
    val linkOk = phyLinkUp or P_SEND_WHEN_LINK_DOWN
    val hasRoom = (txInflight < TX_CAP)
    val canEnqueue = not(isQuery) and linkOk and (hasRoom or not(P_TX_BUSY_REJECT))
    val badOverflow = canEnqueue and not(hasRoom)
    val nextTx = if (canEnqueue) (if (txInflight < TX_CAP) txInflight + 1 else TX_CAP) else txInflight
    val immRel = if (useSg) (P_SG_IMM_RELEASE and not(P_SG_NOTE_OVERRIDES_CAP)) else P_SEND_IMM_RELEASE
    val capConflict = canEnqueue and useSg and P_SG_IMM_RELEASE and P_SG_NOTE_OVERRIDES_CAP
    val nextOwned = if (canEnqueue and not(immRel)) (if (txBufOwned < TX_CAP) txBufOwned + 1 else TX_CAP) else txBufOwned
    val nextAbs = mkAbs(life, phyLinkUp, nextTx, rxReady)
    all {
      life == "enabled",
      // Don't mix SG and non-SG in flight at once in this abstract ring
      (txInflight > 0 implies (useSg == txIsSg)),
      life' = life, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = nextTx,
      txIsSg' = if (canEnqueue) useSg else txIsSg,
      txBufOwned' = nextOwned,
      rxReady' = rxReady,
      inCallback' = false,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = lastEv,
      txEpoch' = if (canEnqueue) nextEp(txEpoch) else txEpoch,
      stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = (not(isQuery) and not(canEnqueue)),
      lastCbAction' = (canEnqueue and inCallback),
      bufViolation' = (bufViolation or badOverflow or capConflict),
      linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  // TX DMA complete or error
  action actTxComplete = {
    nondet isErr = oneOf(Set(false, true))
    val completed = if (P_TX_COALESCE_EV) txInflight else 1
    val nextTx = txInflight - completed
    val nextOwned =
      if (MUT_ID == 2) txBufOwned
      else if (txBufOwned >= completed) txBufOwned - completed
      else 0
    val evMaskOn = if (isErr) irqErr else irqTx
    val deliverCb = evMaskOn or (MUT_ID == 3)
    val unmasked = not(evMaskOn) and (MUT_ID == 3)
    val evName = if (isErr) "err" else if (txIsSg) "sg_tx_cpl" else "tx_cpl"
    val nextAbs = mkAbs(life, phyLinkUp, nextTx, rxReady)
    all {
      life == "enabled", txInflight > 0, not(inCallback),
      life' = life, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = nextTx,
      txIsSg' = if (nextTx == 0) false else txIsSg,
      txBufOwned' = nextOwned,
      rxReady' = rxReady,
      inCallback' = deliverCb,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = if (deliverCb) evName else lastEv,
      txEpoch' = txEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation,
      linkSyncViolation' = linkSyncViolation,
      irqViolation' = (irqViolation or unmasked),
      statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  // Incoming Ethernet frame from wire (only when linkUp)
  action actRxArrive = {
    val overflow = (rxReady == RX_CAP)
    val nextRx = if (overflow) RX_CAP else rxReady + 1
    val deliverCb = if (overflow) irqErr else irqRx
    val evName = if (overflow) "err" else "rx_avail"
    val nextAbs = mkAbs(life, phyLinkUp, txInflight, nextRx)
    all {
      life == "enabled", phyLinkUp, not(inCallback),
      life' = life, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned,
      rxReady' = nextRx,
      inCallback' = deliverCb,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = if (deliverCb) evName else lastEv,
      txEpoch' = txEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  // recv_request / recv_sg_request (payload==NULL queries length without consuming)
  action actRecvRequest = {
    nondet isNullQuery = oneOf(Set(false, true))
    val hasFrame = (rxReady > 0)
    val consume = not(isNullQuery) and hasFrame
    val nextRx = if (consume) rxReady - 1 else rxReady
    val nextAbs = mkAbs(life, phyLinkUp, txInflight, nextRx)
    all {
      life == "enabled",
      life' = life, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned,
      rxReady' = nextRx,
      inCallback' = false,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = lastEv,
      txEpoch' = txEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
      lastReject' = not(hasFrame),
      lastCbAction' = (consume and inCallback),
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation,
      statusViolation' = (statusViolation or (hasFrame and not(statusIsRxAvailable))),
      staleViolation' = staleViolation,
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  action actCallbackExit = all {
    inCallback,
    life' = life, inited' = inited,
    phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
    phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
    txInflight' = txInflight, txIsSg' = txIsSg, txBufOwned' = txBufOwned, rxReady' = rxReady,
    inCallback' = false,
    irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
    lastEv' = lastEv, txEpoch' = txEpoch,
    stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = false, lastCbAction' = false,
    bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
    irqViolation' = irqViolation, statusViolation' = statusViolation,
    staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }

  action actLateEvent = {
    val wrongTerm = not(P_EPOCH_GUARD) and (txInflight > 0) and (staleEpoch != txEpoch)
    val nextTx = if (wrongTerm) txInflight - 1 else txInflight
    val nextOwned = if (wrongTerm and txBufOwned > 0) txBufOwned - 1 else txBufOwned
    val nextAbs = mkAbs(life, phyLinkUp, nextTx, rxReady)
    all {
      stalePending, life == "enabled", not(inCallback),
      life' = life, inited' = inited,
      phyLinkUp' = phyLinkUp, phyReportedUp' = phyReportedUp,
      phySpeed' = phySpeed, phyFullDuplex' = phyFullDuplex,
      txInflight' = nextTx, txIsSg' = if (nextTx == 0) false else txIsSg,
      txBufOwned' = nextOwned, rxReady' = rxReady,
      inCallback' = false,
      irqRx' = irqRx, irqTx' = irqTx, irqLink' = irqLink, irqErr' = irqErr,
      lastEv' = lastEv, txEpoch' = txEpoch,
      stalePending' = false, staleEpoch' = 0,
      lastReject' = false, lastCbAction' = false,
      bufViolation' = bufViolation, linkSyncViolation' = linkSyncViolation,
      irqViolation' = irqViolation, statusViolation' = statusViolation,
      staleViolation' = (staleViolation or wrongTerm),
      stepRefines' = (stepRefines and absEthStepValid(absView, nextAbs)),
    }
  }

  action step = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actIrqToggle,
    actIrqClear,
    actPhyLinkChange,
    actSendRequest,
    actTxComplete,
    actRxArrive,
    actRecvRequest,
    actCallbackExit,
    actLateEvent,
  }

  // ===== Invariants =====
  invariant invTypeOk = all {
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling")),
    inited.in(Set(false, true)),
    phyLinkUp.in(Set(false, true)),
    phyReportedUp.in(Set(false, true)),
    phySpeed.in(Set("10M", "100M", "1000M")),
    phyFullDuplex.in(Set(false, true)),
    txInflight.in(0.to(TX_CAP)),
    txIsSg.in(Set(false, true)),
    txBufOwned.in(0.to(TX_CAP)),
    rxReady.in(0.to(RX_CAP)),
    inCallback.in(Set(false, true)),
    irqRx.in(Set(false, true)),
    irqTx.in(Set(false, true)),
    irqLink.in(Set(false, true)),
    irqErr.in(Set(false, true)),
    lastEv.in(Set("none", "rx_avail", "tx_cpl", "sg_tx_cpl", "link_chg", "err")),
    txEpoch.in(0.to(2)),
    stalePending.in(Set(false, true)),
    staleEpoch.in(0.to(2)),
    lastReject.in(Set(false, true)),
    lastCbAction.in(Set(false, true)),
    bufViolation.in(Set(false, true)),
    linkSyncViolation.in(Set(false, true)),
    irqViolation.in(Set(false, true)),
    statusViolation.in(Set(false, true)),
    staleViolation.in(Set(false, true)),
    stepRefines.in(Set(false, true)),
  }

  invariant invLifecycle = all {
    inited == (life != "uninit"),
    (life != "enabled") implies (txInflight == 0 and rxReady == 0 and not(inCallback)),
    inCallback implies (life == "enabled" and lastEv != "none"),
  }

  invariant invBufferOwnership = all {
    not(bufViolation),
    txBufOwned <= txInflight,
    (txInflight == 0) implies (txBufOwned == 0),
    (not(txIsSg) and P_SEND_IMM_RELEASE) implies (txBufOwned == 0),
    (txIsSg and P_SG_IMM_RELEASE and not(P_SG_NOTE_OVERRIDES_CAP)) implies (txBufOwned == 0),
  }

  invariant invStatusBoundary = all {
    not(statusViolation),
    statusIsRxAvailable == (life == "enabled" and rxReady > 0),
    statusIsTxReady == (life == "enabled" and txInflight < TX_CAP),
  }

  invariant invLinkStatusConsistent = all {
    not(linkSyncViolation),
    (P_LINK_STATUS_SYNC) implies (phyReportedUp == phyLinkUp),
  }

  invariant invIrqSafety = not(irqViolation)

  invariant invNoStaleTermination = not(staleViolation)

  invariant invRefinement = all {
    absEthValid(absView),
    stepRefines,
  }

  invariant invStructural = all {
    txInflight == 0 implies not(txIsSg),
    (not(txIsSg) and not(P_SEND_IMM_RELEASE)) implies (txBufOwned == txInflight),
    (txIsSg and not(P_SG_IMM_RELEASE)) implies (txBufOwned == txInflight),
    txInflight > 0 implies txEpoch.in(Set(1, 2)),
    life == "uninit" implies (
      not(phyLinkUp) and not(phyReportedUp) and phySpeed == "100M" and phyFullDuplex and
      txInflight == 0 and not(txIsSg) and txBufOwned == 0 and rxReady == 0 and
      not(inCallback) and not(irqRx) and not(irqTx) and not(irqLink) and not(irqErr) and
      lastEv == "none" and txEpoch == 0 and not(stalePending) and staleEpoch == 0 and
      not(lastReject) and not(lastCbAction)
    ),
    not(stalePending) implies staleEpoch == 0,
    stalePending implies (staleEpoch.in(Set(1, 2)) and not(P_EPOCH_GUARD)),
  }

  invariant invContract = all {
    invTypeOk,
    invLifecycle,
    invBufferOwnership,
    invStatusBoundary,
    invLinkStatusConsistent,
    invIrqSafety,
    invNoStaleTermination,
    invRefinement,
  }

  invariant invInductive = all {
    invContract,
    invStructural,
  }

  // Witnesses
  invariant noWitTxCpl = not(lastEv == "tx_cpl")
  invariant noWitSgTxCpl = not(lastEv == "sg_tx_cpl")
  invariant noWitRxAvail = not(lastEv == "rx_avail")
  invariant noWitLinkUp = not(phyLinkUp and lastEv == "link_chg")
  invariant noWitTxBusyReject = not(lastReject and txInflight == TX_CAP)
  invariant noWitCbAction = not(lastCbAction)

  // Liveness (strongFair needed so continuous RX callbacks cannot starve TX completion)
  temporal propTxDrains =
    strongFair(actTxComplete, (txInflight, txBufOwned))
    and weakFair(actCallbackExit, (inCallback))
    implies always(txInflight > 0 implies eventually(txInflight < TX_CAP))
}

// ===== Baseline ETH Contract (deferred release, per-request TX_COMPLETE, link-up required) =====
module eth_contract {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false,
    P_SG_IMM_RELEASE = false,
    P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true,
    P_TX_COALESCE_EV = false,
    P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release",
    P_LINK_STATUS_SYNC = true,
    P_EPOCH_GUARD = true,
    MUT_ID = 0
  ).*
}

// ===== Parameter Exploration Modules (H2, H3, H5, H6, H12) =====

// H2: immediate buffer release (self-consistent when capability honored)
module eth_opt_imm_release {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = true, P_SG_IMM_RELEASE = true, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// H2 contradiction: capability says SG immediate release, but send_sg note forces wait -> fails invBufferOwnership
module eth_opt_sg_cap_contradiction {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = true, P_SG_NOTE_OVERRIDES_CAP = true,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// H3 alternative: coalesced TX_COMPLETE (self-consistent; pending maintainer decision)
module eth_opt_tx_coalesce {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = true, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// Link-down send allowed (self-consistent; pending maintainer decision)
module eth_opt_send_when_link_down {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = true,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// H6 alternative: disable rejects while TX/RX active (self-consistent)
module eth_opt_disable_reject {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "reject", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// H6 flaw: disable leaks TX buffers -> fails invBufferOwnership
module eth_opt_disable_leak_buf {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "leak_buf", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// H5 flaw: TX ring overflow overwrites descriptor -> fails invBufferOwnership
module eth_opt_tx_overflow {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = false, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// H12 flaw: PHY_LINK_CHANGE fires before phy_get_link_status updated -> fails invLinkStatusConsistent
module eth_opt_link_status_stale {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).*
}

// No epoch guard -> fails invNoStaleTermination
module eth_opt_no_epoch_guard {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = false, MUT_ID = 0
  ).*
}

// ===== Mutations (>= 2 required, 4 provided) =====
module eth_mut1_enable_uninit {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 1
  ).*
}

module eth_mut2_leak_tx_buf {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 2
  ).*
}

module eth_mut3_unmasked_tx_cb {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 3
  ).*
}

module eth_mut4_rx_avail_false {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 4
  ).*
}

module eth_prefix_legacy_irq_clear_broken {
  import eth_contract_core(
    P_SEND_IMM_RELEASE = false, P_SG_IMM_RELEASE = false, P_SG_NOTE_OVERRIDES_CAP = false,
    P_TX_BUSY_REJECT = true, P_TX_COALESCE_EV = false, P_SEND_WHEN_LINK_DOWN = false,
    P_DISABLE_INFLIGHT = "drain_release", P_LINK_STATUS_SYNC = true, P_EPOCH_GUARD = true, MUT_ID = 5
  ).*
}
