// @quint-json {"repo": "vsf", "suite": "shell", "entries": [{"id": "vsf_linux_pthread_once_rwinit_safety", "main": "vsf_linux_pthread_once_rwinit", "expect": "pass", "invariants": ["invSafety"], "source": "vsf_linux_pthread_once_rwinit", "smoke": true}, {"id": "vsf_linux_pthread_once_rwinit_mut_once_early_inited", "main": "vsf_linux_pthread_once_rwinit_mut_once_early_inited", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_pthread_once_rwinit", "smoke": true}, {"id": "vsf_linux_pthread_once_rwinit_mut_once_mutex_leak", "main": "vsf_linux_pthread_once_rwinit_mut_once_mutex_leak", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_pthread_once_rwinit"}, {"id": "vsf_linux_pthread_once_rwinit_mut_rwinit_zero_max", "main": "vsf_linux_pthread_once_rwinit_mut_rwinit_zero_max", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_pthread_once_rwinit"}, {"id": "vsf_linux_pthread_once_rwinit_mut_exit_neg_tid_spin", "main": "vsf_linux_pthread_once_rwinit_mut_exit_neg_tid_spin", "expect": "violation", "invariants": ["invSafety"], "source": "vsf_linux_pthread_once_rwinit"}]}
module vsf_linux_pthread_once_rwinit_core {
  const MODE: str

  type State = {
    onceMutexHeld: bool,
    onceInited: bool,
    onceCompleted: bool,
    onceErr: bool,
    rwSyncMax: int,
    rwWaiterPending: bool,
    rwWakeOverrunErr: bool,
    exitSpinErr: bool,
  }

  var st: State

  action init = {
    st' = {
      onceMutexHeld: false,
      onceInited: false,
      onceCompleted: false,
      onceErr: false,
      rwSyncMax: if (MODE == "rwinit_zero_max") 0 else 1,
      rwWaiterPending: false,
      rwWakeOverrunErr: false,
      exitSpinErr: false,
    }
  }

  action actOnceCancel = all {
    not(st.onceInited),
    not(st.onceMutexHeld),
    val earlySet = MODE == "once_early_inited"
    val leakMtx = MODE == "once_mutex_leak"
    st' = {
      ...st,
      onceMutexHeld: leakMtx,
      onceInited: earlySet,
      onceErr: st.onceErr or earlySet or leakMtx,
    },
  }

  action actOnceComplete = all {
    not(st.onceInited),
    not(st.onceMutexHeld),
    st' = {
      ...st,
      onceMutexHeld: false,
      onceInited: true,
      onceCompleted: true,
    },
  }

  action actRwPend = all {
    not(st.rwWaiterPending),
    st' = {
      ...st,
      rwWaiterPending: true,
    },
  }

  action actRwUnlockWake = all {
    st.rwWaiterPending,
    val overrun = st.rwSyncMax <= 0
    st' = {
      ...st,
      rwWaiterPending: overrun,
      rwWakeOverrunErr: st.rwWakeOverrunErr or overrun,
    },
  }

  action actExitNegTid = {
    val spins = MODE == "exit_neg_tid_spin"
    st' = {
      ...st,
      exitSpinErr: st.exitSpinErr or spins,
    }
  }

  action step = any {
    actOnceCancel,
    actOnceComplete,
    actRwPend,
    actRwUnlockWake,
    actExitNegTid,
  }

  val invSafety =
    not(st.onceErr)
      and (st.onceInited implies st.onceCompleted)
      and not(st.onceMutexHeld)
      and not(st.rwWakeOverrunErr)
      and not(st.exitSpinErr)
}

module vsf_linux_pthread_once_rwinit {
  import vsf_linux_pthread_once_rwinit_core(MODE = "clean").*
}

module vsf_linux_pthread_once_rwinit_mut_once_early_inited {
  import vsf_linux_pthread_once_rwinit_core(MODE = "once_early_inited").*
}

module vsf_linux_pthread_once_rwinit_mut_once_mutex_leak {
  import vsf_linux_pthread_once_rwinit_core(MODE = "once_mutex_leak").*
}

module vsf_linux_pthread_once_rwinit_mut_rwinit_zero_max {
  import vsf_linux_pthread_once_rwinit_core(MODE = "rwinit_zero_max").*
}

module vsf_linux_pthread_once_rwinit_mut_exit_neg_tid_spin {
  import vsf_linux_pthread_once_rwinit_core(MODE = "exit_neg_tid_spin").*
}
