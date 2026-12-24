// @quint-json {"repo": "vsf", "suite": "kernel", "skip": ["vsf_kernel_simple_shell_mut_bmpevt_timeout_polling_stuck", "vsf_kernel_simple_shell_mut_yield_no_evt_check", "vsf_kernel_simple_shell_mut_delay_zero_arms_timer", "vsf_kernel_simple_shell_mut_sem_no_reset_on_cancel"], "entries": [{"id": "vsf_kernel_simple_shell_inv", "main": "vsf_kernel_simple_shell", "expect": "pass", "invariants": ["invAll"], "source": "kernel/shell/simple", "smoke": true}, {"id": "vsf_kernel_simple_shell_live_delay", "main": "vsf_kernel_simple_shell", "expect": "pass", "temporal": "propDelayCompletes", "source": "kernel/shell/simple"}, {"id": "vsf_kernel_simple_shell_mut_bmpevt_hardcoded_poll_evt", "main": "vsf_kernel_simple_shell_mut_bmpevt_hardcoded_poll_evt", "expect": "violation", "invariants": ["invAll"], "source": "kernel/shell/simple", "smoke": true}]}
module vsf_kernel_simple_shell_core {
  const MODE: str

  pure val MAX_SEM = 2
  pure val MAX_QUEUE = 2
  pure val BMP_BITS = Set(0, 1)

  type SimpleShellState = {
    waitKind: str,
    pollingState: bool,
    timerArmed: bool,
    semCount: int,
    queueLen: int,
    bmpSet: Set[int],
    bmpWant: Set[int],
    bmpAndOp: bool,
    lastReason: str,
    bmpevtTimeoutLostErr: bool,
    pollingStuckErr: bool,
    spuriousYieldErr: bool,
    delayZeroArmedErr: bool,
    semCountErr: bool,
    lastOp: str,
  }

  var st: SimpleShellState
  val vars = st

  pure def bmpMatch(bits: Set[int], want: Set[int], isAnd: bool): bool =
    if (want == Set()) false
    else if (isAnd) want.subseteq(bits)
    else want.intersect(bits) != Set()

  action init = {
    st' = {
      waitKind: "idle",
      pollingState: false,
      timerArmed: false,
      semCount: 0,
      queueLen: 0,
      bmpSet: Set(),
      bmpWant: Set(),
      bmpAndOp: false,
      lastReason: "none",
      bmpevtTimeoutLostErr: false,
      pollingStuckErr: false,
      spuriousYieldErr: false,
      delayZeroArmedErr: false,
      semCountErr: false,
      lastOp: "init",
    }
  }

  action delayZero = all {
    st.waitKind == "idle",
    not(st.pollingState),
    if (MODE == "delay_zero_arms_timer") {
      st' = {
        ...st,
        waitKind: "delay",
        pollingState: true,
        timerArmed: true,
        delayZeroArmedErr: true,
        lastOp: "delay_zero",
      }
    } else {
      st' = {
        ...st,
        lastReason: "timer",
        lastOp: "delay_zero",
      }
    },
  }

  action delayStart = all {
    st.waitKind == "idle",
    not(st.pollingState),
    st' = {
      ...st,
      waitKind: "delay",
      pollingState: true,
      timerArmed: true,
      lastReason: "pending",
      lastOp: "delay_start",
    },
  }

  action yieldStart = all {
    st.waitKind == "idle",
    not(st.pollingState),
    st' = {
      ...st,
      waitKind: "yield",
      pollingState: true,
      timerArmed: false,
      lastReason: "pending",
      lastOp: "yield_start",
    },
  }

  action yieldResume = all {
    st.waitKind == "yield",
    st.pollingState,
    st' = {
      ...st,
      waitKind: "idle",
      pollingState: false,
      lastReason: "yield",
      lastOp: "yield_resume",
    },
  }

  action spuriousEvt = all {
    st.waitKind != "idle",
    if (st.waitKind == "yield" and MODE == "yield_no_evt_check") {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: false,
        lastReason: "yield",
        spuriousYieldErr: true,
        lastOp: "spurious_yield",
      }
    } else {
      st' = {
        ...st,
        lastOp: "spurious_ignored",
      }
    },
  }

  action semPost = all {
    if (st.waitKind == "sem") {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: false,
        timerArmed: false,
        lastReason: "get",
        lastOp: "sem_post_wake",
      }
    } else if (st.semCount < MAX_SEM) {
      st' = {
        ...st,
        semCount: st.semCount + 1,
        lastOp: "sem_post_inc",
      }
    } else {
      st' = { ...st, lastOp: "sem_post_full" }
    },
  }

  action semPend = {
    nondet timed = oneOf(Set(false, true))
    all {
      st.waitKind == "idle",
      not(st.pollingState),
      if (st.semCount > 0) {
        st' = {
          ...st,
          semCount: st.semCount - 1,
          lastReason: "get",
          lastOp: "sem_pend_fast",
        }
      } else {
        st' = {
          ...st,
          waitKind: "sem",
          pollingState: true,
          timerArmed: timed,
          lastReason: "pending",
          lastOp: "sem_pend_block",
        }
      },
    }
  }

  action semCancel = all {
    st.waitKind == "sem",
    st.pollingState,
    if (MODE == "sem_no_reset_on_cancel") {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: true,
        timerArmed: false,
        lastReason: "cancel",
        pollingStuckErr: true,
        lastOp: "sem_cancel",
      }
    } else {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: false,
        timerArmed: false,
        lastReason: "cancel",
        lastOp: "sem_cancel",
      }
    },
  }

  action bmpSetBit = {
    nondet bit = oneOf(BMP_BITS)
    val nextBits = st.bmpSet.union(Set(bit))
    all {
      if (st.waitKind == "bmpevt" and bmpMatch(nextBits, st.bmpWant, st.bmpAndOp)) {
        st' = {
          ...st,
          waitKind: "idle",
          pollingState: false,
          timerArmed: false,
          bmpSet: nextBits.exclude(st.bmpWant),
          bmpWant: Set(),
          lastReason: "get",
          lastOp: "bmp_set_wake",
        }
      } else {
        st' = {
          ...st,
          bmpSet: nextBits,
          lastOp: "bmp_set",
        }
      },
    }
  }

  action bmpResetBit = {
    nondet bit = oneOf(BMP_BITS)
    all {
      st' = {
        ...st,
        bmpSet: st.bmpSet.exclude(Set(bit)),
        lastOp: "bmp_reset",
      },
    }
  }

  action bmpWait = {
    nondet want = oneOf(Set(Set(0), Set(1), Set(0, 1)))
    nondet isAnd = oneOf(Set(false, true))
    nondet timed = oneOf(Set(false, true))
    all {
      st.waitKind == "idle",
      not(st.pollingState),
      if (bmpMatch(st.bmpSet, want, isAnd)) {
        st' = {
          ...st,
          bmpSet: st.bmpSet.exclude(want),
          lastReason: "get",
          lastOp: "bmp_wait_fast",
        }
      } else {
        st' = {
          ...st,
          waitKind: "bmpevt",
          pollingState: true,
          timerArmed: timed,
          bmpWant: want,
          bmpAndOp: isAnd,
          lastReason: "pending",
          lastOp: "bmp_wait_block",
        }
      },
    }
  }

  action queueSend = all {
    if (st.waitKind == "queue") {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: false,
        timerArmed: false,
        lastReason: "get",
        lastOp: "queue_send_wake",
      }
    } else if (st.queueLen < MAX_QUEUE) {
      st' = {
        ...st,
        queueLen: st.queueLen + 1,
        lastOp: "queue_send",
      }
    } else {
      st' = { ...st, lastOp: "queue_full" }
    },
  }

  action queueRecv = {
    nondet timed = oneOf(Set(false, true))
    all {
      st.waitKind == "idle",
      not(st.pollingState),
      if (st.queueLen > 0) {
        st' = {
          ...st,
          queueLen: st.queueLen - 1,
          lastReason: "get",
          lastOp: "queue_recv_fast",
        }
      } else {
        st' = {
          ...st,
          waitKind: "queue",
          pollingState: true,
          timerArmed: timed,
          lastReason: "pending",
          lastOp: "queue_recv_block",
        }
      },
    }
  }

  action timerFire = all {
    st.timerArmed,
    st.waitKind.in(Set("delay", "sem", "bmpevt", "queue")),
    if (st.waitKind == "bmpevt" and MODE == "bmpevt_hardcoded_poll_evt") {
      st' = {
        ...st,
        timerArmed: false,
        lastReason: "pending",
        bmpevtTimeoutLostErr: true,
        lastOp: "timer_bmp_lost",
      }
    } else if (st.waitKind == "bmpevt" and MODE == "bmpevt_timeout_polling_stuck") {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: true,
        timerArmed: false,
        bmpWant: Set(),
        lastReason: "timeout",
        pollingStuckErr: true,
        lastOp: "timer_bmp_stuck",
      }
    } else {
      st' = {
        ...st,
        waitKind: "idle",
        pollingState: false,
        timerArmed: false,
        bmpWant: Set(),
        lastReason: if (st.waitKind == "delay") "timer" else "timeout",
        lastOp: "timer_fire",
      }
    },
  }

  action step = any {
    delayZero,
    delayStart,
    yieldStart,
    yieldResume,
    spuriousEvt,
    semPost,
    semPend,
    semCancel,
    bmpSetBit,
    bmpResetBit,
    bmpWait,
    queueSend,
    queueRecv,
    timerFire,
  }

  val invTypeOk = all {
    st.waitKind.in(Set("idle", "delay", "yield", "sem", "bmpevt", "queue")),
    st.semCount >= 0 and st.semCount <= MAX_SEM,
    st.queueLen >= 0 and st.queueLen <= MAX_QUEUE,
    st.bmpSet.subseteq(BMP_BITS),
    st.bmpWant.subseteq(BMP_BITS),
    st.timerArmed implies st.waitKind.in(Set("delay", "sem", "bmpevt", "queue")),
    (st.waitKind == "delay") implies st.timerArmed,
  }

  val invPollingStateConsistent =
    st.pollingState == (st.waitKind != "idle")

  val invNoErrors = all {
    not(st.bmpevtTimeoutLostErr),
    not(st.pollingStuckErr),
    not(st.spuriousYieldErr),
    not(st.delayZeroArmedErr),
    not(st.semCountErr),
  }

  val invAll = all {
    invTypeOk,
    invPollingStateConsistent,
    invNoErrors,
  }

  temporal propDelayCompletes =
    timerFire.weakFair(vars) implies
      always((st.waitKind == "delay") implies eventually(st.waitKind == "idle"))

  temporal propTimedSyncCompletes =
    timerFire.weakFair(vars) implies
      always((st.waitKind.in(Set("sem", "bmpevt", "queue")) and st.timerArmed) implies
        eventually(st.waitKind == "idle"))

  temporal propYieldCompletes =
    yieldResume.weakFair(vars) implies
      always((st.waitKind == "yield") implies eventually(st.waitKind == "idle"))
}

module vsf_kernel_simple_shell {
  import vsf_kernel_simple_shell_core(MODE = "contract").*
}

module vsf_kernel_simple_shell_mut_bmpevt_hardcoded_poll_evt {
  import vsf_kernel_simple_shell_core(MODE = "bmpevt_hardcoded_poll_evt").*
}

module vsf_kernel_simple_shell_mut_bmpevt_timeout_polling_stuck {
  import vsf_kernel_simple_shell_core(MODE = "bmpevt_timeout_polling_stuck").*
}

module vsf_kernel_simple_shell_mut_yield_no_evt_check {
  import vsf_kernel_simple_shell_core(MODE = "yield_no_evt_check").*
}

module vsf_kernel_simple_shell_mut_delay_zero_arms_timer {
  import vsf_kernel_simple_shell_core(MODE = "delay_zero_arms_timer").*
}

module vsf_kernel_simple_shell_mut_sem_no_reset_on_cancel {
  import vsf_kernel_simple_shell_core(MODE = "sem_no_reset_on_cancel").*
}
