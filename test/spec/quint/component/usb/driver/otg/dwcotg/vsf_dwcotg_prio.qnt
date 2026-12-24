// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_dwcotg_prio", "main": "vsf_dwcotg_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/component/usb/driver/otg/dwcotg/ (priority lattice)", "smoke": true}, {"id": "vsf_dwcotg_prio_mut_unprotected_rmw", "main": "vsf_dwcotg_prio_mut_unprotected_rmw", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/otg/dwcotg/ (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF DWCOTG driver
// (source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c & vsf_dwcotg_hcd.c).
// Models DWCOTG register/channel allocation & FIFO RX/TX between EDA (ep_transfer_send/recv)
// and DWCOTG HW ISR (GINTSTS RXFLVL / OEPINT / IEPINT / USBRST):
//   - PROTECT_MODE="int" (vsf_dwcotg_prio): SAFE
//       * Channel/EP state consistency between activeXferMask, fifoEmptyMsk, and epArmed
//       * Zero double-completion
//       * protect_int guards register RMW + strict LIFO protectStack
//   - PROTECT_MODE="sched" (vsf_dwcotg_prio_mut_unprotected_rmw): VIOLATION
//       * Using protect_sched around register RMW allows DWCOTG HW ISR (PRIO_HW_ISR = 3 > PRIO_SCHED_MAX = 2)
//         to preempt between read and write, causing RMW to clobber active transfer mask -> VIOLATES invAll!
module vsf_dwcotg_prio_core {
  import vsf_prio_lattice.* from "../../../../../common/vsf_prio_lattice"

  const PROTECT_MODE: str

  pure val EP_IN_1  = 1
  pure val EP_IN_2  = 2
  pure val EP_OUT_1 = 3
  pure val IN_EPS   = Set(EP_IN_1, EP_IN_2)
  pure val OUT_EPS  = Set(EP_OUT_1)
  pure val ALL_EPS  = Set(EP_IN_1, EP_IN_2, EP_OUT_1)
  pure val MAX_PROTECT_DEPTH = 4

  var curPrio: int
  var maskPrio: int
  var protectStack: List[int]

  var edaPc: str          // "idle" | "rmw_read"
  var edaTargetEp: int
  var edaSnapMask: Set[int]
  var edaSnapFifoMsk: Set[int]

  var activeXferMask: Set[int]  // models daintmsk / haintmsk / ep_mask
  var fifoEmptyMsk: Set[int]    // models dtknqr4_fifoemptymsk / NPTXFEM
  var epArmed: int -> bool
  var epRemain: int -> int
  var epCompleted: int -> bool

  var completions: int
  var resets: int
  var rmwClobbered: bool
  var doubleCompletion: bool
  var epStateInconsistent: bool
  var witIsrPreemptRmw: bool

  pure def enterProtectMask(m: int, mode: str): int =
    if (mode == "int") raiseIntMask(m)
    else raiseSchedMask(m)

  pure def canEnter(p: int, pc: str, cp: int, mp: int): bool =
    pc == "idle" and canPreempt(p, cp, mp)

  pure def canCont(p: int, pc: str, cp: int): bool =
    pc != "idle" and cp == p

  pure def stackMonotonic(stk: List[int], topMask: int): bool =
    if (stk.length() == 0) true
    else stk[stk.length() - 1] <= topMask

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    protectStack' = List(),
    edaPc' = "idle",
    edaTargetEp' = 0,
    edaSnapMask' = Set(),
    edaSnapFifoMsk' = Set(),
    activeXferMask' = Set(),
    fifoEmptyMsk' = Set(),
    epArmed' = ALL_EPS.mapBy(_ => false),
    epRemain' = ALL_EPS.mapBy(_ => 0),
    epCompleted' = ALL_EPS.mapBy(_ => false),
    completions' = 0,
    resets' = 0,
    rmwClobbered' = false,
    doubleCompletion' = false,
    epStateInconsistent' = false,
    witIsrPreemptRmw' = false,
  }

  // [C:vsf_dwcotg_dcd.c:515,734 / vsf_dwcotg_hcd.c:437,976] EDA ep_transfer_send phase 1:
  // Enter protect, arm EP/channel descriptor, and read activeXferMask / fifoEmptyMsk for RMW.
  action edaEpTransferSendEnter(ep: int): bool = {
    nondet rem = oneOf(Set(1, 2))
    all {
      IN_EPS.contains(ep),
      canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
      not(epArmed.get(ep)),
      not(ep.in(activeXferMask)),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtectMask(maskPrio, PROTECT_MODE),
      protectStack' = protectStack.append(maskPrio),
      edaPc' = "rmw_read",
      edaTargetEp' = ep,
      edaSnapMask' = activeXferMask,
      edaSnapFifoMsk' = fifoEmptyMsk,
      epArmed' = epArmed.set(ep, true),
      epRemain' = epRemain.set(ep, rem),
      epCompleted' = epCompleted.set(ep, false),
      activeXferMask' = activeXferMask,
      fifoEmptyMsk' = fifoEmptyMsk,
      completions' = completions,
      resets' = resets,
      rmwClobbered' = rmwClobbered,
      doubleCompletion' = doubleCompletion,
      epStateInconsistent' = epStateInconsistent,
      witIsrPreemptRmw' = witIsrPreemptRmw,
    }
  }

  // [C:vsf_dwcotg_dcd.c:640 / vsf_dwcotg_hcd.c:437,976] EDA ep_transfer_recv phase 1:
  // Enter protect, arm OUT EP/channel descriptor, and read activeXferMask for RMW.
  action edaEpTransferRecvEnter(ep: int): bool = {
    nondet rem = oneOf(Set(1, 2))
    all {
      OUT_EPS.contains(ep),
      canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
      not(epArmed.get(ep)),
      not(ep.in(activeXferMask)),
      curPrio' = PRIO_EDA_LOW,
      maskPrio' = enterProtectMask(maskPrio, PROTECT_MODE),
      protectStack' = protectStack.append(maskPrio),
      edaPc' = "rmw_read",
      edaTargetEp' = ep,
      edaSnapMask' = activeXferMask,
      edaSnapFifoMsk' = fifoEmptyMsk,
      epArmed' = epArmed.set(ep, true),
      epRemain' = epRemain.set(ep, rem),
      epCompleted' = epCompleted.set(ep, false),
      activeXferMask' = activeXferMask,
      fifoEmptyMsk' = fifoEmptyMsk,
      completions' = completions,
      resets' = resets,
      rmwClobbered' = rmwClobbered,
      doubleCompletion' = doubleCompletion,
      epStateInconsistent' = epStateInconsistent,
      witIsrPreemptRmw' = witIsrPreemptRmw,
    }
  }

  // Phase 2: write back modified activeXferMask / fifoEmptyMsk & pop protectStack (LIFO)
  action edaXferRmwWrite = {
    val n = protectStack.length()
    val ep = edaTargetEp
    val nextMask = edaSnapMask.union(Set(ep))
    val nextFifo = if (IN_EPS.contains(ep)) edaSnapFifoMsk.union(Set(ep)) else edaSnapFifoMsk
    val clobMask = edaSnapMask != activeXferMask
    val clobFifo = edaSnapFifoMsk != fifoEmptyMsk
    val resetRace = not(epArmed.get(ep))
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "rmw_read",
      n >= 1,
      curPrio' = PRIO_IDLE,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaPc' = "idle",
      edaTargetEp' = 0,
      edaSnapMask' = Set(),
      edaSnapFifoMsk' = Set(),
      activeXferMask' = nextMask,
      fifoEmptyMsk' = nextFifo,
      rmwClobbered' = (rmwClobbered or clobMask or clobFifo),
      epStateInconsistent' = (epStateInconsistent or resetRace),
      epArmed' = epArmed,
      epRemain' = epRemain,
      epCompleted' = epCompleted,
      completions' = completions,
      resets' = resets,
      doubleCompletion' = doubleCompletion,
      witIsrPreemptRmw' = witIsrPreemptRmw,
    }
  }

  // [C:vsf_dwcotg_dcd.c:961 / vsf_dwcotg_hcd.c:1461] DWCOTG HW ISR GINTSTS.RXFLVL (PRIO_HW_ISR = 3):
  // Pops RX FIFO status/data for an armed OUT endpoint/channel.
  action isrRxflvl(ep: int): bool = {
    val rem = epRemain.get(ep)
    all {
      OUT_EPS.contains(ep),
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      ep.in(activeXferMask),
      epArmed.get(ep),
      rem > 0,
      epRemain' = epRemain.set(ep, rem - 1),
      witIsrPreemptRmw' = (witIsrPreemptRmw or (edaPc == "rmw_read")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaTargetEp' = edaTargetEp,
      edaSnapMask' = edaSnapMask, edaSnapFifoMsk' = edaSnapFifoMsk,
      activeXferMask' = activeXferMask, fifoEmptyMsk' = fifoEmptyMsk,
      epArmed' = epArmed, epCompleted' = epCompleted,
      completions' = completions, resets' = resets,
      rmwClobbered' = rmwClobbered, doubleCompletion' = doubleCompletion,
      epStateInconsistent' = epStateInconsistent,
    }
  }

  // [C:vsf_dwcotg_dcd.c:884 / vsf_dwcotg_hcd.c:1578] DWCOTG HW ISR GINTSTS.OEPINT (PRIO_HW_ISR = 3):
  // Completes OUT endpoint transfer and clears bit from activeXferMask.
  action isrOepint(ep: int): bool = {
    val dup = not(epArmed.get(ep)) or epCompleted.get(ep)
    all {
      OUT_EPS.contains(ep),
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      ep.in(activeXferMask),
      epRemain.get(ep) == 0,
      activeXferMask' = activeXferMask.exclude(Set(ep)),
      epArmed' = epArmed.set(ep, false),
      epCompleted' = epCompleted.set(ep, true),
      completions' = if (completions < 2) completions + 1 else completions,
      doubleCompletion' = (doubleCompletion or dup),
      witIsrPreemptRmw' = (witIsrPreemptRmw or (edaPc == "rmw_read")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaTargetEp' = edaTargetEp,
      edaSnapMask' = edaSnapMask, edaSnapFifoMsk' = edaSnapFifoMsk,
      fifoEmptyMsk' = fifoEmptyMsk, epRemain' = epRemain,
      resets' = resets, rmwClobbered' = rmwClobbered,
      epStateInconsistent' = epStateInconsistent,
    }
  }

  // [C:vsf_dwcotg_dcd.c:873 / vsf_dwcotg_hcd.c:1493] DWCOTG HW ISR GINTSTS.IEPINT TXFE (PRIO_HW_ISR = 3):
  // Pushes TX FIFO chunk and clears fifoEmptyMsk bit once FIFO feed is complete.
  action isrIepintTxfe(ep: int): bool = {
    val rem = epRemain.get(ep)
    val nextRem = rem - 1
    all {
      IN_EPS.contains(ep),
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      ep.in(fifoEmptyMsk),
      epArmed.get(ep),
      rem > 0,
      epRemain' = epRemain.set(ep, nextRem),
      fifoEmptyMsk' = if (nextRem == 0) fifoEmptyMsk.exclude(Set(ep)) else fifoEmptyMsk,
      witIsrPreemptRmw' = (witIsrPreemptRmw or (edaPc == "rmw_read")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaTargetEp' = edaTargetEp,
      edaSnapMask' = edaSnapMask, edaSnapFifoMsk' = edaSnapFifoMsk,
      activeXferMask' = activeXferMask, epArmed' = epArmed, epCompleted' = epCompleted,
      completions' = completions, resets' = resets,
      rmwClobbered' = rmwClobbered, doubleCompletion' = doubleCompletion,
      epStateInconsistent' = epStateInconsistent,
    }
  }

  // [C:vsf_dwcotg_dcd.c:828-863] DWCOTG HW ISR GINTSTS.IEPINT XFRC (PRIO_HW_ISR = 3):
  // Completes IN endpoint transfer and clears activeXferMask & fifoEmptyMsk bits.
  action isrIepintXfrc(ep: int): bool = {
    val dup = not(epArmed.get(ep)) or epCompleted.get(ep)
    all {
      IN_EPS.contains(ep),
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      ep.in(activeXferMask),
      epRemain.get(ep) == 0,
      activeXferMask' = activeXferMask.exclude(Set(ep)),
      fifoEmptyMsk' = fifoEmptyMsk.exclude(Set(ep)),
      epArmed' = epArmed.set(ep, false),
      epCompleted' = epCompleted.set(ep, true),
      completions' = if (completions < 2) completions + 1 else completions,
      doubleCompletion' = (doubleCompletion or dup),
      witIsrPreemptRmw' = (witIsrPreemptRmw or (edaPc == "rmw_read")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaTargetEp' = edaTargetEp,
      edaSnapMask' = edaSnapMask, edaSnapFifoMsk' = edaSnapFifoMsk,
      epRemain' = epRemain, resets' = resets,
      rmwClobbered' = rmwClobbered, epStateInconsistent' = epStateInconsistent,
    }
  }

  // [C:vsf_dwcotg_dcd.c:183,797] DWCOTG HW ISR GINTSTS.USBRST (PRIO_HW_ISR = 3):
  // Resets all active endpoints, transfer masks, and FIFO empty masks.
  action isrUsbrst = all {
    canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
    activeXferMask.size() > 0 or fifoEmptyMsk.size() > 0 or edaPc != "idle",
    activeXferMask' = Set(),
    fifoEmptyMsk' = Set(),
    epArmed' = ALL_EPS.mapBy(_ => false),
    epRemain' = ALL_EPS.mapBy(_ => 0),
    epCompleted' = ALL_EPS.mapBy(_ => false),
    resets' = if (resets < 2) resets + 1 else resets,
    witIsrPreemptRmw' = (witIsrPreemptRmw or (edaPc == "rmw_read")),
    curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
    edaPc' = edaPc, edaTargetEp' = edaTargetEp,
    edaSnapMask' = edaSnapMask, edaSnapFifoMsk' = edaSnapFifoMsk,
    completions' = completions, rmwClobbered' = rmwClobbered,
    doubleCompletion' = doubleCompletion, epStateInconsistent' = epStateInconsistent,
  }

  action step = any {
    edaEpTransferSendEnter(EP_IN_1),
    edaEpTransferSendEnter(EP_IN_2),
    edaEpTransferRecvEnter(EP_OUT_1),
    edaXferRmwWrite,
    isrRxflvl(EP_OUT_1),
    isrOepint(EP_OUT_1),
    isrIepintTxfe(EP_IN_1),
    isrIepintTxfe(EP_IN_2),
    isrIepintXfrc(EP_IN_1),
    isrIepintXfrc(EP_IN_2),
    isrUsbrst,
  }

  invariant invNoRmwClobber = not(rmwClobbered)

  invariant invNoDoubleCompletion = not(doubleCompletion)

  invariant invEpChannelConsistent = all {
    not(epStateInconsistent),
    (curPrio == PRIO_IDLE) implies ALL_EPS.forall(ep =>
      ep.in(activeXferMask) == epArmed.get(ep)
    ),
    ALL_EPS.forall(ep =>
      ep.in(fifoEmptyMsk) implies (IN_EPS.contains(ep) and epArmed.get(ep))
    ),
  }

  invariant invStrictLifoProtectStack = all {
    protectStack.length() <= MAX_PROTECT_DEPTH,
    stackMonotonic(protectStack, maskPrio),
    (curPrio == PRIO_IDLE) implies (
      protectStack.length() == 0 and maskPrio == PRIO_IDLE and edaPc == "idle"
    ),
    (curPrio != PRIO_IDLE) implies (protectStack.length() >= 1),
  }

  invariant invPrioDiscipline = all {
    Set(PRIO_IDLE, PRIO_EDA_LOW).contains(curPrio),
    Set(PRIO_IDLE, PRIO_SCHED_MAX, PRIO_INT_MAX).contains(maskPrio),
  }

  invariant invAll = all {
    invNoRmwClobber,
    invNoDoubleCompletion,
    invEpChannelConsistent,
    invStrictLifoProtectStack,
    invPrioDiscipline,
  }

  val witnessCompletions = completions > 0
  val witnessResets = resets > 0
  val witnessIsrPreemptRmw = witIsrPreemptRmw
}

// Positive: protect_int guards DWCOTG register RMW against HW ISR -> invAll PASS
module vsf_dwcotg_prio {
  import vsf_dwcotg_prio_core(PROTECT_MODE = "int").*
}

// Negative mutant: protect_sched around register RMW lets DWCOTG HW ISR clobber active transfer mask -> VIOLATES invAll!
module vsf_dwcotg_prio_mut_unprotected_rmw {
  import vsf_dwcotg_prio_core(PROTECT_MODE = "sched").*
}
