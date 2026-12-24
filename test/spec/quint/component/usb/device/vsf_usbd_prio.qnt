// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_prio", "main": "vsf_usbd_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/component/usb/device/vsf_usbd.c (priority lattice)", "smoke": true}, {"id": "vsf_usbd_prio_mut_sched_vs_ep_isr", "main": "vsf_usbd_prio_mut_sched_vs_ep_isr", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/device/vsf_usbd.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF USB Device stack (source/component/usb/device/vsf_usbd.c).
// Models USBD EDA (submit_trans, cancel_trans, disconnect) racing with USB HW ISR (EP_DONE, USB_RESET, SUSPEND):
//   - PROTECT_ARM_MODE="int", PROTECT_CANCEL_MODE="int" (vsf_usbd_prio): SAFE
//       * Zero EP state tearing
//       * Zero use-after-cancel completion callback
//       * Strict LIFO protectStack discipline across nested vsf_protect_int()
//   - PROTECT_CANCEL_MODE="sched" (vsf_usbd_prio_mut_sched_vs_ep_isr): VIOLATION
//       * Using vsf_protect_sched() (PRIO_SCHED_MAX = 2) during cancel_trans allows
//         USB EP HW ISR (PRIO_HW_ISR = 3) to preempt after trans_list removal and fire stale callback!
module vsf_usbd_prio_core {
  import vsf_prio_lattice.* from "../../../common/vsf_prio_lattice"

  const PROTECT_ARM_MODE: str
  const PROTECT_CANCEL_MODE: str

  pure val MAX_PROTECT_DEPTH = 4
  pure val MAX_TRANS = 3

  var curPrio: int
  var maskPrio: int
  var protectStack: List[int]

  var edaPc: str
  var edaHighPc: str
  var edaHighSavedPrio: int

  var connected: bool
  var busSuspended: bool
  var epState: str        // "IDLE" | "ARMING" | "ARMED" | "CANCELING"
  var transActive: bool   // trans present on dev->trans_list & callback valid
  var hwArmed: bool       // DCD hardware endpoint armed
  var transGen: int
  var hwGen: int
  var completedCount: int
  var cancelledCount: int

  var epStateTorn: bool
  var staleCallback: bool
  var witCancelPreempted: bool
  var witNestedProtect: bool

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
      and (if (stk.length() >= 2) stk[0] <= stk[1] else true)

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    protectStack' = List(),
    edaPc' = "idle",
    edaHighPc' = "idle",
    edaHighSavedPrio' = PRIO_IDLE,
    connected' = true,
    busSuspended' = false,
    epState' = "IDLE",
    transActive' = false,
    hwArmed' = false,
    transGen' = 0,
    hwGen' = 0,
    completedCount' = 0,
    cancelledCount' = 0,
    epStateTorn' = false,
    staleCallback' = false,
    witCancelPreempted' = false,
    witNestedProtect' = false,
  }

  // [C:vsf_usbd.c:295-369] vk_usbd_ep_send/recv phase 1: enter outer protect & insert trans on trans_list
  action edaSubmitEnter = all {
    canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
    transGen < MAX_TRANS,
    connected,
    not(busSuspended),
    epState == "IDLE",
    not(transActive),
    not(hwArmed),
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = enterProtectMask(maskPrio, PROTECT_ARM_MODE),
    protectStack' = protectStack.append(maskPrio),
    edaPc' = "submit_arm",
    epState' = "ARMING",
    transActive' = true,
    transGen' = transGen + 1,
    edaHighPc' = edaHighPc,
    edaHighSavedPrio' = edaHighSavedPrio,
    connected' = connected,
    busSuspended' = busSuspended,
    hwArmed' = hwArmed,
    hwGen' = hwGen,
    completedCount' = completedCount,
    cancelledCount' = cancelledCount,
    epStateTorn' = epStateTorn,
    staleCallback' = staleCallback,
    witCancelPreempted' = witCancelPreempted,
    witNestedProtect' = witNestedProtect,
  }

  // [C:vsf_usbd.c -> DCD arm] phase 2: enter nested inner protect & arm hardware EP
  action edaSubmitInnerArm = {
    val torn = not(connected) or busSuspended or not(transActive) or epState != "ARMING"
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "submit_arm",
      maskPrio' = enterProtectMask(maskPrio, PROTECT_ARM_MODE),
      protectStack' = protectStack.append(maskPrio),
      edaPc' = "submit_unprot_inner",
      epState' = "ARMED",
      hwArmed' = true,
      hwGen' = transGen,
      epStateTorn' = (epStateTorn or torn),
      witNestedProtect' = true,
      curPrio' = curPrio,
      edaHighPc' = edaHighPc,
      edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected,
      busSuspended' = busSuspended,
      transActive' = transActive,
      transGen' = transGen,
      completedCount' = completedCount,
      cancelledCount' = cancelledCount,
      staleCallback' = staleCallback,
      witCancelPreempted' = witCancelPreempted,
    }
  }

  // Phase 3: pop inner protect frame (strict LIFO)
  action edaSubmitUnprotInner = {
    val n = protectStack.length()
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "submit_unprot_inner",
      n >= 2,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaPc' = "submit_unprot_outer",
      curPrio' = curPrio,
      edaHighPc' = edaHighPc,
      edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected,
      busSuspended' = busSuspended,
      epState' = epState,
      transActive' = transActive,
      hwArmed' = hwArmed,
      transGen' = transGen,
      hwGen' = hwGen,
      completedCount' = completedCount,
      cancelledCount' = cancelledCount,
      epStateTorn' = epStateTorn,
      staleCallback' = staleCallback,
      witCancelPreempted' = witCancelPreempted,
      witNestedProtect' = witNestedProtect,
    }
  }

  // Phase 4: pop outer protect frame (strict LIFO) and return to idle
  action edaSubmitCommit = {
    val n = protectStack.length()
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "submit_unprot_outer",
      n >= 1,
      curPrio' = PRIO_IDLE,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaPc' = "idle",
      edaHighPc' = edaHighPc,
      edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected,
      busSuspended' = busSuspended,
      epState' = epState,
      transActive' = transActive,
      hwArmed' = hwArmed,
      transGen' = transGen,
      hwGen' = hwGen,
      completedCount' = completedCount,
      cancelledCount' = cancelledCount,
      epStateTorn' = epStateTorn,
      staleCallback' = staleCallback,
      witCancelPreempted' = witCancelPreempted,
      witNestedProtect' = witNestedProtect,
    }
  }

  // [C:vsf_usbd.c:194-205,221-244] cancel_trans phase 1: enter protect & unlink trans from trans_list
  // Under PROTECT_CANCEL_MODE="sched", maskPrio only rises to PRIO_SCHED_MAX (2), leaving HW ISR (3) unmasked!
  action edaCancelEnter = all {
    canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
    epState == "ARMED",
    transActive,
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = enterProtectMask(maskPrio, PROTECT_CANCEL_MODE),
    protectStack' = protectStack.append(maskPrio),
    edaPc' = "cancel_disarm",
    epState' = "CANCELING",
    transActive' = false,
    edaHighPc' = edaHighPc,
    edaHighSavedPrio' = edaHighSavedPrio,
    connected' = connected,
    busSuspended' = busSuspended,
    hwArmed' = hwArmed,
    transGen' = transGen,
    hwGen' = hwGen,
    completedCount' = completedCount,
    cancelledCount' = cancelledCount,
    epStateTorn' = epStateTorn,
    staleCallback' = staleCallback,
    witCancelPreempted' = witCancelPreempted,
    witNestedProtect' = witNestedProtect,
  }

  // cancel_trans phase 2: disarm hardware EP & exit protect (LIFO pop)
  action edaCancelCommit = {
    val n = protectStack.length()
    val raced = (epState != "CANCELING") or transActive
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "cancel_disarm",
      n >= 1,
      curPrio' = PRIO_IDLE,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaPc' = "idle",
      epState' = "IDLE",
      hwArmed' = false,
      cancelledCount' = cancelledCount + 1,
      epStateTorn' = (epStateTorn or raced),
      edaHighPc' = edaHighPc,
      edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected,
      busSuspended' = busSuspended,
      transActive' = transActive,
      transGen' = transGen,
      hwGen' = hwGen,
      completedCount' = completedCount,
      staleCallback' = staleCallback,
      witCancelPreempted' = witCancelPreempted,
      witNestedProtect' = witNestedProtect,
    }
  }

  // [C:vsf_usbd.c:1132-1151] vk_usbd_disconnect phase 1 (PRIO_EDA_HIGH): enter protect_int & detach trans_list
  action edaDisconnectEnter = all {
    canEnter(PRIO_EDA_HIGH, edaHighPc, curPrio, maskPrio),
    connected,
    edaHighSavedPrio' = curPrio,
    curPrio' = PRIO_EDA_HIGH,
    maskPrio' = raiseIntMask(maskPrio),
    protectStack' = protectStack.append(maskPrio),
    edaHighPc' = "disconnect_crit",
    transActive' = false,
    epState' = if (epState == "ARMED") "CANCELING" else epState,
    edaPc' = edaPc,
    connected' = connected,
    busSuspended' = busSuspended,
    hwArmed' = hwArmed,
    transGen' = transGen,
    hwGen' = hwGen,
    completedCount' = completedCount,
    cancelledCount' = cancelledCount,
    epStateTorn' = epStateTorn,
    staleCallback' = staleCallback,
    witCancelPreempted' = witCancelPreempted,
    witNestedProtect' = witNestedProtect,
  }

  // vk_usbd_disconnect phase 2: disarm HW, disconnect & pop protectStack (LIFO)
  action edaDisconnectCommit = {
    val n = protectStack.length()
    all {
      canCont(PRIO_EDA_HIGH, edaHighPc, curPrio),
      edaHighPc == "disconnect_crit",
      n >= 1,
      curPrio' = edaHighSavedPrio,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaHighPc' = "idle",
      connected' = false,
      busSuspended' = false,
      epState' = "IDLE",
      hwArmed' = false,
      transActive' = false,
      edaPc' = edaPc,
      edaHighSavedPrio' = edaHighSavedPrio,
      transGen' = transGen,
      hwGen' = hwGen,
      completedCount' = completedCount,
      cancelledCount' = cancelledCount,
      epStateTorn' = epStateTorn,
      staleCallback' = staleCallback,
      witCancelPreempted' = witCancelPreempted,
      witNestedProtect' = witNestedProtect,
    }
  }

  // Reconnect USB device when idle
  action edaReconnect = all {
    curPrio == PRIO_IDLE,
    not(connected),
    connected' = true,
    busSuspended' = false,
    epState' = "IDLE",
    curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
    edaPc' = edaPc, edaHighPc' = edaHighPc, edaHighSavedPrio' = edaHighSavedPrio,
    transActive' = transActive, hwArmed' = hwArmed,
    transGen' = transGen, hwGen' = hwGen,
    completedCount' = completedCount, cancelledCount' = cancelledCount,
    epStateTorn' = epStateTorn, staleCallback' = staleCallback,
    witCancelPreempted' = witCancelPreempted, witNestedProtect' = witNestedProtect,
  }

  // [C:vsf_usbd.c:1065-1119] USB HW ISR EP_DONE (PRIO_HW_ISR = 3):
  // Fires completion callback if hwArmed. Preempts PRIO_EDA_LOW under protect_sched!
  action isrEpDone = {
    val useAfterCancel = not(transActive) or (epState != "ARMED") or (hwGen != transGen)
    val midArmOrCancel = (epState == "ARMING") or (epState == "CANCELING")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      connected,
      not(busSuspended),
      hwArmed,
      hwArmed' = false,
      transActive' = false,
      epState' = if (epState == "ARMED") "IDLE" else epState,
      completedCount' = completedCount + 1,
      staleCallback' = (staleCallback or useAfterCancel),
      epStateTorn' = (epStateTorn or midArmOrCancel),
      witCancelPreempted' = (witCancelPreempted or (edaPc == "cancel_disarm")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaHighPc' = edaHighPc, edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected, busSuspended' = busSuspended,
      transGen' = transGen, hwGen' = hwGen, cancelledCount' = cancelledCount,
      witNestedProtect' = witNestedProtect,
    }
  }

  // [C:vsf_usbd.c:997-1052] USB HW ISR USB_RESET (PRIO_HW_ISR = 3)
  action isrUsbReset = {
    val midCrit = (epState == "ARMING") or (epState == "CANCELING")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      connected,
      busSuspended' = false,
      epState' = "IDLE",
      transActive' = false,
      hwArmed' = false,
      epStateTorn' = (epStateTorn or midCrit),
      witCancelPreempted' = (witCancelPreempted or (edaPc == "cancel_disarm")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaHighPc' = edaHighPc, edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected, transGen' = transGen, hwGen' = hwGen,
      completedCount' = completedCount, cancelledCount' = cancelledCount,
      staleCallback' = staleCallback, witNestedProtect' = witNestedProtect,
    }
  }

  // [C:vsf_usbd.c:989-995] USB HW ISR SUSPEND (PRIO_HW_ISR = 3)
  action isrSuspend = {
    val midCrit = (epState == "ARMING") or (epState == "CANCELING")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      connected,
      not(busSuspended),
      busSuspended' = true,
      epStateTorn' = (epStateTorn or midCrit),
      witCancelPreempted' = (witCancelPreempted or (edaPc == "cancel_disarm")),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, edaHighPc' = edaHighPc, edaHighSavedPrio' = edaHighSavedPrio,
      connected' = connected, epState' = epState, transActive' = transActive,
      hwArmed' = hwArmed, transGen' = transGen, hwGen' = hwGen,
      completedCount' = completedCount, cancelledCount' = cancelledCount,
      staleCallback' = staleCallback, witNestedProtect' = witNestedProtect,
    }
  }

  // USB HW ISR RESUME (PRIO_HW_ISR = 3)
  action isrResume = all {
    canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
    connected,
    busSuspended,
    busSuspended' = false,
    curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
    edaPc' = edaPc, edaHighPc' = edaHighPc, edaHighSavedPrio' = edaHighSavedPrio,
    connected' = connected, epState' = epState, transActive' = transActive,
    hwArmed' = hwArmed, transGen' = transGen, hwGen' = hwGen,
    completedCount' = completedCount, cancelledCount' = cancelledCount,
    epStateTorn' = epStateTorn, staleCallback' = staleCallback,
    witCancelPreempted' = witCancelPreempted, witNestedProtect' = witNestedProtect,
  }

  action step = any {
    edaSubmitEnter,
    edaSubmitInnerArm,
    edaSubmitUnprotInner,
    edaSubmitCommit,
    edaCancelEnter,
    edaCancelCommit,
    edaDisconnectEnter,
    edaDisconnectCommit,
    edaReconnect,
    isrEpDone,
    isrUsbReset,
    isrSuspend,
    isrResume,
  }

  invariant invNoEpStateTearing = all {
    not(epStateTorn),
    (curPrio == PRIO_IDLE) implies (epState == "IDLE" or epState == "ARMED"),
    (epState == "IDLE") implies (not(transActive) and not(hwArmed)),
    (epState == "ARMED") implies (transActive and hwArmed and hwGen == transGen),
  }

  invariant invNoUseAfterCancelCallback = not(staleCallback)

  invariant invStrictLifoProtectStack = all {
    protectStack.length() <= MAX_PROTECT_DEPTH,
    stackMonotonic(protectStack, maskPrio),
    (curPrio == PRIO_IDLE) implies (
      protectStack.length() == 0 and maskPrio == PRIO_IDLE
      and edaPc == "idle" and edaHighPc == "idle"
    ),
    (curPrio != PRIO_IDLE) implies (protectStack.length() >= 1),
  }

  invariant invPrioDiscipline = all {
    Set(PRIO_IDLE, PRIO_EDA_LOW, PRIO_EDA_HIGH).contains(curPrio),
    Set(PRIO_IDLE, PRIO_SCHED_MAX, PRIO_INT_MAX).contains(maskPrio),
  }

  invariant invAll = all {
    invNoEpStateTearing,
    invNoUseAfterCancelCallback,
    invStrictLifoProtectStack,
    invPrioDiscipline,
  }

  val witnessCompleted = completedCount > 0
  val witnessCancelled = cancelledCount > 0
  val witnessNestedProtect = witNestedProtect
  val witnessCancelPreempted = witCancelPreempted
}

// Positive: protect_int across EP arm & cancel blocks USB HW ISR -> invAll PASS
module vsf_usbd_prio {
  import vsf_usbd_prio_core(PROTECT_ARM_MODE = "int", PROTECT_CANCEL_MODE = "int").*
}

// Negative mutant: protect_sched during cancel_trans allows EP HW ISR to preempt and fire stale callback -> VIOLATES invAll!
module vsf_usbd_prio_mut_sched_vs_ep_isr {
  import vsf_usbd_prio_core(PROTECT_ARM_MODE = "int", PROTECT_CANCEL_MODE = "sched").*
}
