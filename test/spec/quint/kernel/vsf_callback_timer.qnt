// @quint-json {"repo": "vsf", "suite": "kernel", "entries": [{"id": "vsf_callback_timer_no_isr", "main": "vsf_callback_timer_no_isr", "expect": "pass", "invariants": ["invAll"], "temporal": "propAllFired", "source": "test/spec/quint/README.md §回调定时器 检查", "smoke": true}, {"id": "vsf_callback_timer_full", "main": "vsf_callback_timer", "expect": "violation", "invariants": ["invAll"], "source": "test/spec/quint/README.md §回调定时器 现行 C 缺陷（ISR add 后 remove 的虚假回调）", "smoke": true}, {"id": "vsf_callback_timer_m_fire_keeps_due", "main": "vsf_callback_timer_m_fire_keeps_due", "expect": "violation", "invariants": ["invConservation"], "source": "test/spec/quint/README.md §回调定时器 检查"}, {"id": "vsf_callback_timer_m_addreq_lost", "main": "vsf_callback_timer_m_addreq_lost", "expect": "violation", "temporal": "propAllFired", "source": "test/spec/quint/README.md §回调定时器 检查"}, {"id": "vsf_callback_timer_m_drain_eats", "main": "vsf_callback_timer_m_drain_eats", "expect": "violation", "temporal": "propAllFired", "source": "test/spec/quint/README.md §回调定时器 检查"}, {"id": "vsf_callback_timer_fixed_isr_remove", "main": "vsf_callback_timer_fixed", "expect": "pass", "invariants": ["invAll"], "temporal": "propAllFired", "source": "test/spec/quint/README.md §回调定时器 修复记录（VSF spec / VSF spec fixed 档）"}, {"id": "vsf_callback_timer_m_cancel_unaccounted", "main": "vsf_callback_timer_m_cancel_unaccounted", "expect": "violation", "invariants": ["invAll"], "source": "VSF spec vsf_callback_timer"}, {"id": "vsf_callback_timer_m_cancel_unaccounted_live", "main": "vsf_callback_timer_m_cancel_unaccounted", "expect": "violation", "temporal": "propAllFired", "source": "VSF spec vsf_callback_timer"}]}
module vsf_callback_timer_core {
  const MUT: str
  const ENV: str

  pure val TIMERS = 0.to(1)
  pure val MAXOPS = 10
  pure val MAXADD = 3

  type Tmr = {
    armed: bool,
    done: bool,
    addReq: bool,
    reqVoided: bool,
    addCount: int,
    firedCount: int,
    cancelledCount: int,
  }

  type St = {
    tmrs: int -> Tmr,
    ops: int,
    spuriousSeen: bool,
    negRejectSeen: bool,
    negDomainOk: bool,
  }

  var st: St

  pure val idleTmr: Tmr = {
    armed: false, done: false, addReq: false, reqVoided: false,
    addCount: 0, firedCount: 0, cancelledCount: 0,
  }

  action init = all {
    st' = {
      tmrs: TIMERS.mapBy(_ => idleTmr),
      ops: 0,
      spuriousSeen: false,
      negRejectSeen: false,
      negDomainOk: true,
    },
  }

  // 任务侧 add_due（vsf_eda_timer.c:292-326）：due!=0 拒绝，入 callback_timq
  action addTask(t: int): bool = {
    val tm = st.tmrs.get(t)
    all {
      st.ops < MAXOPS,
      not(tm.armed), not(tm.done), not(tm.addReq),
      st' = { ...st, ops: st.ops + 1,
        tmrs: st.tmrs.set(t, { ...tm, armed: true, addCount: tm.addCount + 1 }) },
    }
  }

  // ISR 侧 add_due_isr（vsf_eda_timer.c:350-361）：置 due 后投内核任务
  action addIsr(t: int): bool = {
    val tm = st.tmrs.get(t)
    all {
      ENV != "no_isr",
      st.ops < MAXOPS,
      not(tm.armed), not(tm.done), not(tm.addReq),
      st' = { ...st, ops: st.ops + 1,
        tmrs: st.tmrs.set(t, { ...tm, addReq: true, addCount: tm.addCount + 1 }) },
    }
  }

  // remove（vsf_eda_timer.c:334-347）：due!=0 即清，done 相位的 timer 已不在
  // callback_timq，remove 为空操作，模型禁用（等价可观察行为）
  action removeTask(t: int): bool = {
    val tm = st.tmrs.get(t)
    all {
      tm.armed or (tm.addReq and not(tm.reqVoided)),
      st' = { ...st,
        tmrs: st.tmrs.set(t, { ...tm, armed: false, reqVoided: tm.addReq,
          cancelledCount: tm.cancelledCount + (if (tm.armed) 1 else 0) }) },
    }
  }

  // 内核任务 VSF_KERNEL_EVT_CALLBACK_TIMER_ADD（vsf_eda.c:1105-1123）：
  // now >= due 立即回调，否则转正常 add；due==0（已被 remove 清零）时
  // now >= 0 恒真 → 回调已移除的 timer（现行 C 缺陷路径）
  action kernelRunAdd(t: int): bool = {
    val tm = st.tmrs.get(t)
    if (tm.reqVoided and MUT == "current") {
      all {
        tm.addReq,
        st' = { ...st, spuriousSeen: true,
          tmrs: st.tmrs.set(t, { ...tm, addReq: false, reqVoided: false,
            firedCount: tm.firedCount + 1 }) },
      }
    } else if (tm.reqVoided and MUT == "fix_isr_remove") {
      all {
        tm.addReq,
        st' = { ...st,
          tmrs: st.tmrs.set(t, { ...tm, addReq: false, reqVoided: false,
            cancelledCount: tm.cancelledCount + 1 }) },
      }
    } else if (tm.reqVoided and MUT == "cancel_unaccounted") {
      all {
        tm.addReq,
        st' = { ...st,
          tmrs: st.tmrs.set(t, { ...tm, addReq: false, reqVoided: false }) },
      }
    } else if (MUT == "addreq_lost") {
      all {
        tm.addReq,
        st' = { ...st,
          tmrs: st.tmrs.set(t, { ...tm, addReq: false, reqVoided: false }) },
      }
    } else {
      nondet fireNow = oneOf(Bool)
      all {
        tm.addReq,
        st' = { ...st,
          tmrs: st.tmrs.set(t, { ...tm, addReq: false,
            firedCount: tm.firedCount + (if (fireNow) 1 else 0),
            armed: if (fireNow) false else true }) },
      }
    }
  }

  // 内核任务 VSF_EVT_TIMER 遍历（vsf_eda.c:1037-1059）：armed 移入 done 队
  action drain(t: int): bool = {
    val tm = st.tmrs.get(t)
    all {
      tm.armed,
      st' = { ...st,
        tmrs: st.tmrs.set(t, { ...tm, armed: false,
          done: if (MUT == "drain_eats") false else true }) },
    }
  }

  // VSF_KERNEL_EVT_CALLBACK_TIMER 处理（vsf_eda.c:1090-1103）：done 队逐个回调
  action callbackRun(t: int): bool = {
    val tm = st.tmrs.get(t)
    all {
      tm.done,
      st' = { ...st,
        tmrs: st.tmrs.set(t, { ...tm, done: if (MUT == "fire_keeps_due") tm.done else false,
          firedCount: tm.firedCount + 1,
          reqVoided: false }) },
    }
  }

  // 负向边界：未入队时取消、已入队时重复 add、due<=0 零 tick 边界均应干净拒绝且不破坏计数
  action negCancelNotQueued(t: int): bool = {
    val tm = st.tmrs.get(t)
    val notQueued = not(tm.armed) and not(tm.addReq)
    all {
      notQueued,
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and notQueued,
      },
    }
  }

  action negReaddQueued(t: int): bool = {
    val tm = st.tmrs.get(t)
    val alreadyQueued = tm.armed or tm.done or tm.addReq
    all {
      alreadyQueued,
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and alreadyQueued,
      },
    }
  }

  action negZeroTickDue(t: int): bool = {
    val tm = st.tmrs.get(t)
    val dueTicks = 0
    all {
      not(tm.armed), not(tm.done), not(tm.addReq),
      dueTicks <= 0,
      st' = { ...st,
        negRejectSeen: true,
        negDomainOk: st.negDomainOk and (dueTicks <= 0),
      },
    }
  }

  action step = any {
    addTask(0), addTask(1),
    addIsr(0), addIsr(1),
    removeTask(0), removeTask(1),
    kernelRunAdd(0), kernelRunAdd(1),
    drain(0), drain(1),
    callbackRun(0), callbackRun(1),
    negCancelNotQueued(0), negCancelNotQueued(1),
    negReaddQueued(0), negReaddQueued(1),
    negZeroTickDue(0), negZeroTickDue(1),
  }

  def activeInFlight(tm: Tmr): int =
    (if (tm.armed) 1 else 0) + (if (tm.done) 1 else 0) + (if (tm.addReq) 1 else 0)

  val invConservation = all {
    st.spuriousSeen == false,
    st.negDomainOk,
    TIMERS.forall(t => {
      val tm = st.tmrs.get(t)
      all {
        tm.firedCount <= tm.addCount,
        tm.cancelledCount <= tm.addCount,
        tm.addCount == tm.firedCount + tm.cancelledCount + activeInFlight(tm),
        not(tm.armed and tm.done),
        not(tm.armed and tm.addReq),
        not(tm.done and tm.addReq),
        tm.reqVoided implies tm.addReq,
      }
    }),
  }

  invariant invAll = invConservation

  val witnessSpurious = st.spuriousSeen
  val witnessBothQueued = 0.to(1).forall(t =>
    st.tmrs.get(t).armed or st.tmrs.get(t).done or st.tmrs.get(t).addReq)

  def outstanding(t: int): bool = {
    val tm = st.tmrs.get(t)
    tm.armed or tm.done or tm.addReq
      or tm.firedCount + tm.cancelledCount < tm.addCount
  }

  val vars = (st)

  temporal propAllFired =
    (drain(0).strongFair(vars) and drain(1).strongFair(vars)
      and callbackRun(0).strongFair(vars) and callbackRun(1).strongFair(vars)
      and kernelRunAdd(0).strongFair(vars) and kernelRunAdd(1).strongFair(vars)) implies
    always((st.ops == MAXOPS)
      implies eventually(TIMERS.forall(t => not(outstanding(t)))))
}

module vsf_callback_timer {
  import vsf_callback_timer_core(MUT = "current", ENV = "full").*
}

module vsf_callback_timer_no_isr {
  import vsf_callback_timer_core(MUT = "current", ENV = "no_isr").*
}

module vsf_callback_timer_m_fire_keeps_due {
  import vsf_callback_timer_core(MUT = "fire_keeps_due", ENV = "no_isr").*
}

module vsf_callback_timer_m_addreq_lost {
  import vsf_callback_timer_core(MUT = "addreq_lost", ENV = "full").*
}

module vsf_callback_timer_m_drain_eats {
  import vsf_callback_timer_core(MUT = "drain_eats", ENV = "no_isr").*
}

module vsf_callback_timer_fixed {
  import vsf_callback_timer_core(MUT = "fix_isr_remove", ENV = "full").*
}

module vsf_callback_timer_m_cancel_unaccounted {
  import vsf_callback_timer_core(MUT = "cancel_unaccounted", ENV = "full").*
}
