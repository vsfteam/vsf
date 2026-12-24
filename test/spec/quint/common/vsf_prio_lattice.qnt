// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_prio_lattice_check", "main": "vsf_prio_lattice_check", "expect": "pass", "invariants": ["invSelfCheck"], "smoke": true}]}
// VSF canonical unified monotonic priority-lattice model.
// Single-core execution contexts ordered by hardware/scheduler priority:
//   0: PRIO_IDLE
//   1: PRIO_EDA_LOW   (normal EDA / task context)
//   2: PRIO_EDA_HIGH  (highest EDA / SWI priority == PRIO_SCHED_MAX)
//   3: PRIO_HW_ISR    (hardware interrupt above scheduler lock)
//   4: PRIO_INT_MAX   (interrupt lock ceiling: vsf_protect_int())
module vsf_prio_lattice {
  pure val PRIO_IDLE      = 0
  pure val PRIO_EDA_LOW   = 1
  pure val PRIO_EDA_HIGH  = 2
  pure val PRIO_SCHED_MAX = 2
  pure val PRIO_HW_ISR    = 3
  pure val PRIO_INT_MAX   = 4

  pure def effPrio(curPrio: int, maskPrio: int): int =
    if (curPrio >= maskPrio) curPrio else maskPrio

  pure def canPreempt(nextPrio: int, curPrio: int, maskPrio: int): bool =
    nextPrio > effPrio(curPrio, maskPrio)

  pure def raiseSchedMask(maskPrio: int): int =
    if (maskPrio >= PRIO_SCHED_MAX) maskPrio else PRIO_SCHED_MAX

  pure def raiseIntMask(maskPrio: int): int =
    PRIO_INT_MAX

  // Canonical self-check properties of the unified monotonic priority lattice
  pure val prioLatticeSelfCheck: bool = all {
    // HW ISR CAN preempt vsf_protect_sched()
    canPreempt(PRIO_HW_ISR, PRIO_EDA_LOW, PRIO_SCHED_MAX) == true,
    // Higher EDA CANNOT preempt vsf_protect_sched()
    canPreempt(PRIO_EDA_HIGH, PRIO_EDA_LOW, PRIO_SCHED_MAX) == false,
    // HW ISR CANNOT preempt vsf_protect_int()
    canPreempt(PRIO_HW_ISR, PRIO_EDA_LOW, PRIO_INT_MAX) == false,
    // Same-priority run-to-completion (RTC)
    canPreempt(PRIO_HW_ISR, PRIO_HW_ISR, 0) == false,
    // Monotonicity of mask-raising helpers
    raiseSchedMask(PRIO_IDLE) == PRIO_SCHED_MAX,
    raiseSchedMask(PRIO_INT_MAX) == PRIO_INT_MAX,
    raiseIntMask(PRIO_IDLE) == PRIO_INT_MAX,
    raiseIntMask(PRIO_SCHED_MAX) == PRIO_INT_MAX,
  }
}

module vsf_prio_lattice_check {
  import vsf_prio_lattice.*

  var ok: bool

  action init = all {
    ok' = prioLatticeSelfCheck,
  }

  action step = all {
    ok' = (ok and prioLatticeSelfCheck),
  }

  invariant invSelfCheck = ok and prioLatticeSelfCheck
}
