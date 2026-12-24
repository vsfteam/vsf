// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_usart_remap_base", "main": "usart_remap", "expect": "pass", "invariants": ["invUsartRemap"], "source": "PR #363 vsf_remapped_usart_ctrl"}, {"id": "hal_usart_remap_m_ctrl_self_recurse", "main": "usart_remap_m_ctrl_self_recurse", "expect": "violation", "invariants": ["invUsartRemap"], "source": "PR #363 vsf_remapped_usart_ctrl"}, {"id": "hal_usart_remap_m_ctrl_drop_forward", "main": "usart_remap_m_ctrl_drop_forward", "expect": "violation", "invariants": ["invUsartRemap"], "source": "PR #363 vsf_remapped_usart_ctrl"}]}
module usart_remap_core {
  const MODE: str
  pure val MAX_DEPTH = 3

  type St = {
    phase: str,
    pendingInstance: str,
    pendingCtrl: int,
    hops: int,
    targetCtrlCalls: int,
    lastTargetCtrl: int,
    selfRecursed: bool,
    droppedForward: bool,
  }

  var st: St

  action init = all {
    st' = {
      phase: "idle",
      pendingInstance: "none",
      pendingCtrl: 0,
      hops: 0,
      targetCtrlCalls: 0,
      lastTargetCtrl: 0,
      selfRecursed: false,
      droppedForward: false,
    }
  }

  action callRemappedCtrl(ctrlId: int): bool = all {
    st.phase == "idle",
    st' = {
      phase: "in_remapped",
      pendingInstance: "remapped",
      pendingCtrl: ctrlId,
      hops: 1,
      targetCtrlCalls: st.targetCtrlCalls,
      lastTargetCtrl: st.lastTargetCtrl,
      selfRecursed: false,
      droppedForward: false,
    }
  }

  action dispatchFromRemapped: bool = all {
    st.phase == "in_remapped",
    if (MODE == "ctrl_self_recurse") {
      val nextHops = st.hops + 1
      st' = {
        ...st,
        phase: if (nextHops >= MAX_DEPTH) "done" else "in_remapped",
        pendingInstance: "remapped",
        hops: nextHops,
        selfRecursed: true,
      }
    } else if (MODE == "ctrl_drop_forward") {
      st' = {
        ...st,
        phase: "done",
        pendingInstance: "none",
        droppedForward: true,
      }
    } else {
      st' = {
        ...st,
        phase: "done",
        pendingInstance: "target",
        hops: st.hops + 1,
        targetCtrlCalls: st.targetCtrlCalls + 1,
        lastTargetCtrl: st.pendingCtrl,
      }
    }
  }

  action reset: bool = all {
    st.phase == "done",
    st' = {
      phase: "idle",
      pendingInstance: "none",
      pendingCtrl: 0,
      hops: 0,
      targetCtrlCalls: 0,
      lastTargetCtrl: 0,
      selfRecursed: false,
      droppedForward: false,
    }
  }

  action step = any {
    nondet cid = oneOf(Set(1, 2, 3))
    callRemappedCtrl(cid),

    dispatchFromRemapped,

    reset,
  }

  val invNoSelfRecursion =
    not(st.selfRecursed) and
    (st.phase == "in_remapped" implies st.hops == 1)

  val invTargetForwarded =
    (st.phase == "done") implies (
      not(st.droppedForward) and
      st.targetCtrlCalls == 1 and
      st.lastTargetCtrl == st.pendingCtrl and
      st.pendingInstance == "target"
    )

  val invUsartRemap = all {
    invNoSelfRecursion,
    invTargetForwarded,
  }
}

module usart_remap {
  import usart_remap_core(MODE = "fixed").*
}

module usart_remap_m_ctrl_self_recurse {
  import usart_remap_core(MODE = "ctrl_self_recurse").*
}

module usart_remap_m_ctrl_drop_forward {
  import usart_remap_core(MODE = "ctrl_drop_forward").*
}
