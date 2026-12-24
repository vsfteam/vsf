// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbh_prio", "main": "vsf_usbh_prio", "expect": "pass", "invariants": ["invAll"], "source": "source/component/usb/host/vsf_usbh.c (priority lattice)", "smoke": true}, {"id": "vsf_usbh_prio_mut_free_inflight_urb", "main": "vsf_usbh_prio_mut_free_inflight_urb", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/host/vsf_usbh.c (priority lattice)", "smoke": true}]}
// Priority-lattice concurrency spec for VSF USB Host stack (source/component/usb/host/vsf_usbh.c).
// Models USBH EDA (submit_urb, free_urb, disconnect_dev) racing with HCD HW ISR (URB_COMPLETE, PORT_DISCONNECT):
//   - PROTECT_MODE="int" (vsf_usbh_prio): SAFE
//       * Zero URB UAF (URB never freed while in-flight on HCD or active in completion)
//       * Bounded URB ownership: FREE | SUBMITTED | COMPLETING
//       * protect_int guards URB state transitions + strict LIFO protectStack
//   - PROTECT_MODE="sched" (vsf_usbh_prio_mut_free_inflight_urb): VIOLATION
//       * Freeing URB on disconnect with only protect_sched allows HCD HW ISR (PRIO_HW_ISR = 3 > PRIO_SCHED_MAX = 2)
//         to preempt, access the URB, and leave completion racing with free -> VIOLATES invAll!
module vsf_usbh_prio_core {
  import vsf_prio_lattice.* from "../../../common/vsf_prio_lattice"

  const PROTECT_MODE: str

  pure val MAX_PROTECT_DEPTH = 4
  pure val MAX_URBS = 3

  var curPrio: int
  var maskPrio: int
  var protectStack: List[int]

  var edaPc: str          // "idle" | "submit_arm" | "free_crit"
  var urbOwner: str       // "FREE" | "SUBMITTED" | "COMPLETING"
  var hwInFlight: bool
  var urbCallbackPending: bool
  var portConnected: bool
  var devAttached: bool
  var urbGen: int
  var hwGen: int

  var submittedCount: int
  var completedCount: int
  var freedOnDisconnectCount: int

  var urbUaf: bool
  var urbFreedInFlight: bool
  var witFreePreempted: bool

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
    urbOwner' = "FREE",
    hwInFlight' = false,
    urbCallbackPending' = false,
    portConnected' = true,
    devAttached' = true,
    urbGen' = 0,
    hwGen' = 0,
    submittedCount' = 0,
    completedCount' = 0,
    freedOnDisconnectCount' = 0,
    urbUaf' = false,
    urbFreedInFlight' = false,
    witFreePreempted' = false,
  }

  // Re-enumerate device after disconnect & cleanup
  action edaAttachDev = all {
    curPrio == PRIO_IDLE,
    not(devAttached),
    urbOwner == "FREE",
    not(hwInFlight),
    not(urbCallbackPending),
    portConnected' = true,
    devAttached' = true,
    curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
    edaPc' = edaPc, urbOwner' = urbOwner, hwInFlight' = hwInFlight,
    urbCallbackPending' = urbCallbackPending, urbGen' = urbGen, hwGen' = hwGen,
    submittedCount' = submittedCount, completedCount' = completedCount,
    freedOnDisconnectCount' = freedOnDisconnectCount,
    urbUaf' = urbUaf, urbFreedInFlight' = urbFreedInFlight,
    witFreePreempted' = witFreePreempted,
  }

  // [C:vsf_usbh.c:720-761] submit_urb phase 1: enter protect_int & transition FREE -> SUBMITTED
  action edaSubmitUrbEnter = all {
    canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
    urbGen < MAX_URBS,
    devAttached,
    portConnected,
    urbOwner == "FREE",
    not(hwInFlight),
    not(urbCallbackPending),
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = raiseIntMask(maskPrio),
    protectStack' = protectStack.append(maskPrio),
    edaPc' = "submit_arm",
    urbOwner' = "SUBMITTED",
    urbGen' = urbGen + 1,
    submittedCount' = submittedCount + 1,
    hwInFlight' = hwInFlight,
    urbCallbackPending' = urbCallbackPending,
    portConnected' = portConnected,
    devAttached' = devAttached,
    hwGen' = hwGen,
    completedCount' = completedCount,
    freedOnDisconnectCount' = freedOnDisconnectCount,
    urbUaf' = urbUaf,
    urbFreedInFlight' = urbFreedInFlight,
    witFreePreempted' = witFreePreempted,
  }

  // submit_urb phase 2: arm HCD hardware channel & exit protect_int (LIFO pop)
  action edaSubmitUrbCommit = {
    val n = protectStack.length()
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "submit_arm",
      n >= 1,
      curPrio' = PRIO_IDLE,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaPc' = "idle",
      hwInFlight' = true,
      hwGen' = urbGen,
      urbOwner' = urbOwner,
      urbCallbackPending' = urbCallbackPending,
      portConnected' = portConnected,
      devAttached' = devAttached,
      urbGen' = urbGen,
      submittedCount' = submittedCount,
      completedCount' = completedCount,
      freedOnDisconnectCount' = freedOnDisconnectCount,
      urbUaf' = urbUaf,
      urbFreedInFlight' = urbFreedInFlight,
      witFreePreempted' = witFreePreempted,
    }
  }

  // HCD HW ISR PORT_DISCONNECT (PRIO_HW_ISR = 3)
  action isrPortDisconnect = all {
    canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
    portConnected,
    portConnected' = false,
    curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
    edaPc' = edaPc, urbOwner' = urbOwner, hwInFlight' = hwInFlight,
    urbCallbackPending' = urbCallbackPending, devAttached' = devAttached,
    urbGen' = urbGen, hwGen' = hwGen,
    submittedCount' = submittedCount, completedCount' = completedCount,
    freedOnDisconnectCount' = freedOnDisconnectCount,
    urbUaf' = urbUaf, urbFreedInFlight' = urbFreedInFlight,
    witFreePreempted' = witFreePreempted,
  }

  // [C:vsf_usbh.c:572-609] disconnect_dev: detach device after port disconnect
  action edaDisconnectDev = all {
    canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
    devAttached,
    not(portConnected),
    devAttached' = false,
    curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
    edaPc' = edaPc, urbOwner' = urbOwner, hwInFlight' = hwInFlight,
    urbCallbackPending' = urbCallbackPending, portConnected' = portConnected,
    urbGen' = urbGen, hwGen' = hwGen,
    submittedCount' = submittedCount, completedCount' = completedCount,
    freedOnDisconnectCount' = freedOnDisconnectCount,
    urbUaf' = urbUaf, urbFreedInFlight' = urbFreedInFlight,
    witFreePreempted' = witFreePreempted,
  }

  // [C:vsf_usbh.c:439-450] free_urb on disconnect phase 1: enter protect (int vs sched)
  // Under PROTECT_MODE="sched", PRIO_HW_ISR (3) > PRIO_SCHED_MAX (2) can preempt while URB is still in-flight!
  action edaFreeUrbEnter = all {
    canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
    not(devAttached) or not(portConnected),
    urbOwner == "SUBMITTED",
    not(urbCallbackPending),
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = enterProtectMask(maskPrio, PROTECT_MODE),
    protectStack' = protectStack.append(maskPrio),
    edaPc' = "free_crit",
    urbOwner' = urbOwner,
    hwInFlight' = hwInFlight,
    urbCallbackPending' = urbCallbackPending,
    portConnected' = portConnected,
    devAttached' = devAttached,
    urbGen' = urbGen,
    hwGen' = hwGen,
    submittedCount' = submittedCount,
    completedCount' = completedCount,
    freedOnDisconnectCount' = freedOnDisconnectCount,
    urbUaf' = urbUaf,
    urbFreedInFlight' = urbFreedInFlight,
    witFreePreempted' = witFreePreempted,
  }

  // free_urb on disconnect phase 2: disarm HCD channel, transition to FREE & pop protectStack (LIFO)
  action edaFreeUrbCommit = {
    val n = protectStack.length()
    val racedWithIsr = urbCallbackPending or (urbOwner != "SUBMITTED") or not(hwInFlight)
    all {
      canCont(PRIO_EDA_LOW, edaPc, curPrio),
      edaPc == "free_crit",
      n >= 1,
      curPrio' = PRIO_IDLE,
      maskPrio' = protectStack[n - 1],
      protectStack' = protectStack.slice(0, n - 1),
      edaPc' = "idle",
      hwInFlight' = false,
      urbOwner' = "FREE",
      freedOnDisconnectCount' = freedOnDisconnectCount + 1,
      urbUaf' = (urbUaf or racedWithIsr),
      urbFreedInFlight' = (urbFreedInFlight or urbCallbackPending),
      urbCallbackPending' = urbCallbackPending,
      portConnected' = portConnected,
      devAttached' = devAttached,
      urbGen' = urbGen,
      hwGen' = hwGen,
      submittedCount' = submittedCount,
      completedCount' = completedCount,
      witFreePreempted' = witFreePreempted,
    }
  }

  // [C:vsf_usbh.c:252-265] HCD HW ISR URB_COMPLETE (PRIO_HW_ISR = 3):
  // Accesses URB, transitions SUBMITTED -> COMPLETING, posts completion callback.
  action isrUrbComplete = {
    val badState = (urbOwner != "SUBMITTED") or (hwGen != urbGen) or urbCallbackPending
    val preemptedFree = (edaPc == "free_crit")
    all {
      canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
      hwInFlight,
      hwInFlight' = false,
      urbOwner' = "COMPLETING",
      urbCallbackPending' = true,
      urbUaf' = (urbUaf or badState or preemptedFree),
      witFreePreempted' = (witFreePreempted or preemptedFree),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, portConnected' = portConnected, devAttached' = devAttached,
      urbGen' = urbGen, hwGen' = hwGen,
      submittedCount' = submittedCount, completedCount' = completedCount,
      freedOnDisconnectCount' = freedOnDisconnectCount,
      urbFreedInFlight' = urbFreedInFlight,
    }
  }

  // USBH EDA completion callback retires COMPLETING -> FREE
  action edaCompleteCallback = {
    val freedTooEarly = (urbOwner == "FREE")
    all {
      canEnter(PRIO_EDA_LOW, edaPc, curPrio, maskPrio),
      urbCallbackPending,
      urbCallbackPending' = false,
      urbOwner' = "FREE",
      completedCount' = completedCount + 1,
      urbUaf' = (urbUaf or freedTooEarly),
      curPrio' = curPrio, maskPrio' = maskPrio, protectStack' = protectStack,
      edaPc' = edaPc, hwInFlight' = hwInFlight,
      portConnected' = portConnected, devAttached' = devAttached,
      urbGen' = urbGen, hwGen' = hwGen,
      submittedCount' = submittedCount,
      freedOnDisconnectCount' = freedOnDisconnectCount,
      urbFreedInFlight' = urbFreedInFlight,
      witFreePreempted' = witFreePreempted,
    }
  }

  action step = any {
    edaAttachDev,
    edaSubmitUrbEnter,
    edaSubmitUrbCommit,
    isrPortDisconnect,
    edaDisconnectDev,
    edaFreeUrbEnter,
    edaFreeUrbCommit,
    isrUrbComplete,
    edaCompleteCallback,
  }

  invariant invNoUrbUaf = all {
    not(urbUaf),
    not(urbFreedInFlight),
    (urbOwner == "FREE") implies (not(hwInFlight) and not(urbCallbackPending)),
  }

  invariant invBoundedUrbOwnership = all {
    Set("FREE", "SUBMITTED", "COMPLETING").contains(urbOwner),
    hwInFlight implies (urbOwner == "SUBMITTED"),
    urbCallbackPending implies (urbOwner == "COMPLETING"),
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
    invNoUrbUaf,
    invBoundedUrbOwnership,
    invStrictLifoProtectStack,
    invPrioDiscipline,
  }

  val witnessSubmitted = submittedCount > 0
  val witnessCompleted = completedCount > 0
  val witnessFreedOnDisconnect = freedOnDisconnectCount > 0
  val witnessFreePreempted = witFreePreempted
}

// Positive: protect_int guards URB free/disconnect against HCD HW ISR -> invAll PASS
module vsf_usbh_prio {
  import vsf_usbh_prio_core(PROTECT_MODE = "int").*
}

// Negative mutant: protect_sched during free_urb on disconnect lets HCD HW ISR preempt and access URB -> VIOLATES invAll!
module vsf_usbh_prio_mut_free_inflight_urb {
  import vsf_usbh_prio_core(PROTECT_MODE = "sched").*
}
