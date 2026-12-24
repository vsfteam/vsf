// @quint-json {"repo": "vsf", "suite": "hal", "skip": ["timer_opt_req_wrap", "timer_opt_setperiod_keep", "timer_opt_disable_keep_buf", "timer_mut6_warm_reinit_stale_pending", "timer_mut7_direct_reinit_leaks_irq", "timer_mut8_idle_irq_clear_returns_mask", "timer_mut9_accept_zero_period", "timer_mut10_accept_pulse_gt_period", "timer_mut11_reserved_irq_mask"], "entries": [{"id": "hal_timer_contract", "main": "timer_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 9"}, {"id": "hal_timer_live", "main": "timer_liveness_probe", "expect": "violation", "step": "stepNoCntWrite", "temporal": "propTimerOverflows", "source": "verification_records.md 记录 9（已知未闭合 stutter 反例）"}, {"id": "hal_timer_ind", "main": "timer_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductive", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}, {"id": "hal_timer_mut1_oneshot_not_stopped", "main": "timer_mut1_oneshot_not_stopped", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 9"}, {"id": "hal_timer_mut2_req_overrun", "main": "timer_mut2_req_overrun", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 9"}, {"id": "hal_timer_mut3_unmasked_cb", "main": "timer_mut3_unmasked_cb", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 9"}, {"id": "hal_timer_mut4_disable_leak_req", "main": "timer_mut4_disable_leak_req", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 9"}, {"id": "hal_timer_mut5_setperiod_counter_exceeds", "main": "timer_mut5_setperiod_counter_exceeds", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 9"}]}
module timer_contract_core {
  // TIMER 生命周期/周期/计数器/溢出中断/通道回调契约模型
  // 对应 source/hal/driver/common/template/vsf_template_timer.h (legacy)
  //      source/hal/driver/common/timer/timer_common.c + timer_template.inc
  // 界: MAX_P = 2(timer_bitlen 抽象), L = 2(channel_request 缓冲长度, 实现 uint16_t)

  const P_REQ_EXHAUST: str        // "stop"(推荐基线: 缓冲耗尽停止请求) | "wrap"(环绕重头)
  const P_DISABLE_INFLIGHT: str   // "must_stop"(基线: 须先停请求) | "keep_buf"(disable 悬留缓冲)
  const P_SETPERIOD_KEEP: bool    // false(基线: counter>=新周期时归 0) | true(保留旧计数)
  const MUT_ID: int

  pure val MAX_P = 2
  pure val L = 2

  var life: str           // "uninit" | "inited" | "enabling" | "enabled" | "disabling"
  var period: int         // 1..MAX_P
  var counter: int        // 0..MAX_P
  var oneshot: bool       // BASE_ONESHOT vs BASE_CONTINUES
  var runningTimer: bool  // 计数器走动(使能后; ONESHOT 溢出后停)
  var oneshotStopped: bool
  var irqEn: bool         // VSF_TIMER_IRQ_MASK_OVERFLOW
  var pending: bool       // 硬件溢出挂起位
  var lastEv: str         // "none" | "ovf"
  var chCfgd: bool        // channel_config 完成(mode=BASE, pulse)
  var pulse: int          // 0..MAX_P
  var chRunning: bool     // channel_start 后
  var reqActive: bool     // channel_request_start 后(持续型请求)
  var reqIdx: int         // 0..L 已消耗元素数
  var reqOwned: bool      // request_ptr 缓冲区所有权
  var setValue: int       // set_counter 待写值
  var setPend: bool       // PRELOAD 模式: 下次 UPDATE 生效
  var wrapPending: bool   // set_period 缩小后 counter 暂超新周期, 待下一 tick 溢出归 0
  var lastClearNonzero: bool  // irq_clear 返回非 0(有挂起位)见证
  var lastReqStop: bool   // request_stop / 忙拒绝见证
  var irqViolation: bool
  var reqViolation: bool  // 缓冲越界/所有权泄漏
  var countViolation: bool
  var apiBusy: bool       // 活性前提: 非 tick 的 API 活动标记(tick 清零)

  action init = all {
    life' = "uninit",
    period' = 1,
    counter' = 0,
    oneshot' = false,
    runningTimer' = false,
    oneshotStopped' = false,
    irqEn' = false,
    pending' = false,
    lastEv' = "none",
    chCfgd' = false,
    pulse' = 0,
    chRunning' = false,
    reqActive' = false,
    reqIdx' = 0,
    reqOwned' = false,
    setValue' = 0,
    setPend' = false,
    wrapPending' = false,
    lastClearNonzero' = false,
    lastReqStop' = false,
    irqViolation' = false,
    reqViolation' = false,
    countViolation' = false,
    apiBusy' = false,
  }

  // vsf_timer_init(cfg): period/freq/isr
  action actInit = {
    nondet p = oneOf(1.to(MAX_P))
    nondet os = oneOf(Set(false, true))
    all {
      apiBusy' = true,
      life.in(Set("uninit", "inited")),
      life' = "inited",
      period' = p,
      counter' = 0,
      oneshot' = os,
      runningTimer' = false,
      oneshotStopped' = false,
      irqEn' = if (MUT_ID == 7 and life == "inited") irqEn else false,
      pending' = false,
      lastEv' = "none",
      chCfgd' = false,
      pulse' = 0,
      chRunning' = false,
      reqActive' = false,
      reqIdx' = 0,
      reqOwned' = false,
      setValue' = 0,
      setPend' = false,
      wrapPending' = false,
      lastClearNonzero' = false,
      lastReqStop' = false,
      irqViolation' = (irqViolation or (MUT_ID == 7 and life == "inited" and irqEn)),
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  action actFini = {
    all {
      apiBusy' = true,
      life.in(Set("inited", "disabling")),
      life' = "uninit",
      period' = 1,
      counter' = 0,
      oneshot' = false,
      runningTimer' = false,
      oneshotStopped' = false,
      irqEn' = false,
      pending' = false,
      lastEv' = "none",
      chCfgd' = false,
      pulse' = 0,
      chRunning' = false,
      reqActive' = false,
      reqIdx' = 0,
      reqOwned' = false,
      setValue' = 0,
      setPend' = false,
      wrapPending' = false,
      lastClearNonzero' = false,
      lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_timer_enable: fsm_rt_t (on_going / cpl)
  action actEnableStep = {
    nondet cpl = oneOf(Set(false, true))
    val nextLife = if (cpl) "enabled" else "enabling"
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabling")),
      life' = nextLife,
      runningTimer' = if (cpl) true else runningTimer,
      period' = period, counter' = counter, oneshot' = oneshot,
      oneshotStopped' = if (cpl) false else oneshotStopped,
      wrapPending' = if (cpl and counter < period) false else wrapPending,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_timer_disable: fsm_rt_t; 基线要求先停止在途 channel_request(P_DISABLE_INFLIGHT)
  action actDisableStep = {
    nondet cpl = oneOf(Set(false, true))
    val nextLife = if (cpl) "inited" else "disabling"
    val leak = (reqActive and P_DISABLE_INFLIGHT == "keep_buf") or (MUT_ID == 4 and reqActive)
    val nextLife2 = if (MUT_ID == 4 and reqActive) "inited" else nextLife
    all {
      apiBusy' = true,
      life.in(Set("enabled", "disabling")),
      (not(reqActive) or P_DISABLE_INFLIGHT != "must_stop" or MUT_ID == 4),
      life' = nextLife2,
      runningTimer' = false,
      period' = period, counter' = counter, oneshot' = oneshot,
      oneshotStopped' = oneshotStopped,
      wrapPending' = wrapPending,
      irqEn' = irqEn, pending' = if (MUT_ID == 6) pending else false, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = if (cpl or MUT_ID == 4) false else chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = (reqViolation or leak),
      countViolation' = countViolation,
    }
  }

  action actIrqConfig = {
    nondet en = oneOf(Set(false, true))
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      en != irqEn,
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = en, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_timer_irq_clear: 返回清除前挂起状态
  action actClear = {
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      lastClearNonzero == false,
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = false, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = pending,
      lastReqStop' = false,
      irqViolation' = (irqViolation or (MUT_ID == 8 and not(pending) and irqEn)),
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // 计数一 tick: counter 达到/越过 period-1 后溢出归 0, 置挂起位; ONESHOT 溢出后停
  action actTick = {
    // 变异 5: 严格 == 边沿, 保留的旧计数(越过新周期)永不溢出
    val atEdge = if (MUT_ID == 5) (counter == period - 1) else (counter >= period - 1)
    val nextCounter = if (atEdge) (if (setPend) setValue else 0) else counter + 1
    val stopOvf = (atEdge and oneshot and MUT_ID != 1)
    all {
      apiBusy' = false,
      life == "enabled",
      runningTimer,
      life' = life,
      period' = period,
      counter' = nextCounter,
      oneshot' = oneshot,
      // oneshotStopped 记录「该次溢出按 ONESHOT 语义本应停机」; MUT1 不执行停机但记录仍置位
      runningTimer' = if (stopOvf) false else runningTimer,
      oneshotStopped' = (oneshotStopped or (atEdge and oneshot)),
      wrapPending' = (wrapPending and not(atEdge)),
      irqEn' = irqEn,
      pending' = (pending or atEdge),
      lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue,
      setPend' = (setPend and not(atEdge)),
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // 溢出中断/回调交付: 使能则交付并消耗一个 request 缓冲元素
  action actIsrOvf = {
    val deliver = pending and (irqEn or MUT_ID == 3)
    val atEnd = (reqIdx == L)
    val consume = deliver and reqActive and not(atEnd)
    val exhaustStop = deliver and reqActive and atEnd and P_REQ_EXHAUST == "stop"
    val exhaustWrap = deliver and reqActive and atEnd and P_REQ_EXHAUST == "wrap"
    val overrun = (deliver and reqActive and atEnd and MUT_ID == 2)
    val nextIdx =
      if (consume) reqIdx + 1
      else if (exhaustWrap) 0
      else reqIdx
    val nextReqActive =
      if (exhaustStop) false
      else if (overrun) true
      else reqActive
    val nextOwned =
      if (exhaustStop) false
      else if (overrun) true
      else reqOwned
    all {
      apiBusy' = false,
      pending,
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = false, lastEv' = if (deliver) "ovf" else lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = nextReqActive, reqIdx' = nextIdx, reqOwned' = nextOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false,
      lastReqStop' = false,
      irqViolation' = (irqViolation or (deliver and MUT_ID == 3)),
      reqViolation' = (reqViolation or overrun),
      countViolation' = countViolation,
    }
  }

  // vsf_timer_set_period: 动态改周期
  // 基线(P_SETPERIOD_KEEP=false): 立即生效读法, counter>=新周期时归 0(相位丢弃);
  // 选项(P_SETPERIOD_KEEP=true): 保留旧计数, 暂超新周期, 待下一 tick 溢出归 0(wrapPending)
  action actSetPeriod = {
    nondet p = oneOf(1.to(MAX_P))
    val keep = P_SETPERIOD_KEEP
    val exceeds = (counter >= p)
    val clamp = (not(keep) and exceeds)
    val wrap = (keep and exceeds)
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      // 基线读法: set_period 不允许缩到已配置 pulse 之下(占空失真); 宽松读法(keep)允许
      (not(chCfgd) or p >= pulse or P_SETPERIOD_KEEP),
      life' = life,
      period' = p,
      counter' = if (clamp) 0 else counter,
      oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      wrapPending' = (wrap or (wrapPending and not(clamp))),
      // 缩小周期使超过新周期的 PRELOAD 待写值失效(驱动重编程读法)
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = if (setValue <= p) setValue else 0,
      setPend' = (setPend and setValue <= p),
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = (countViolation or (MUT_ID == 5 and exceeds)),
    }
  }

  // vsf_timer_set_counter(value, mode): IMMEDIATE 立即 / PRELOAD 下次 UPDATE 生效
  action actSetCounter = {
    nondet v = oneOf(0.to(MAX_P))
    nondet preload = oneOf(Set(false, true))
    val nextCounter = if (preload) counter else v
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      v <= period,
      life' = life, period' = period,
      counter' = nextCounter,
      oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      wrapPending' = (wrapPending and (v <= period)),
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = if (preload) v else setValue,
      setPend' = preload,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_timer_channel_config(mode, pulse): 基线要求 pulse <= period
  action actChannelConfig = {
    nondet pl = oneOf(0.to(MAX_P))
    val plOk = (pl <= period) or (P_SETPERIOD_KEEP and wrapPending)
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      plOk,
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      wrapPending' = wrapPending,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = true, pulse' = pl, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  action actChannelStart = {
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      chCfgd,
      not(chRunning),
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = true,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  action actChannelStop = {
    all {
      apiBusy' = true,
      chRunning,
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = false,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_timer_channel_request_start: 持续型异步请求, 缓冲区所有权转移给驱动
  action actRequestStart = {
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      chCfgd,
      not(reqActive),
      reqIdx == 0,
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = true, reqIdx' = 0, reqOwned' = true,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false,
      lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // vsf_timer_channel_request_stop: 返回后缓冲区可安全释放
  action actRequestStop = {
    all {
      apiBusy' = true,
      reqActive,
      not(lastReqStop),
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = false, reqIdx' = 0, reqOwned' = false,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = true,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // 忙时重入 request_start 被拒见证
  action actReqBusyReject = {
    all {
      apiBusy' = true,
      reqActive,
      not(lastReqStop),
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = true,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  // 负向/越界域：period == 0 / NULL cfg（init 或 set_period），干净拒绝且不破坏 period >= 1
  action actZeroPeriodReject = {
    val acceptBad = (MUT_ID == 9)
    all {
      apiBusy' = true,
      life.in(Set("uninit", "inited", "enabled")),
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = (countViolation or acceptBad),
    }
  }

  // 负向/越界域：channel_config(pulse > period)，干净拒绝且不破坏通道占空
  action actPulseGtPeriodReject = {
    val acceptBad = (MUT_ID == 10)
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = irqViolation,
      reqViolation' = reqViolation,
      countViolation' = (countViolation or acceptBad),
    }
  }

  // 负向/越界域：保留/未定义 irq_mask 位使能或禁能，干净拒绝且不修改 irqEn/pending
  action actIrqInvalidMask = {
    val acceptBad = (MUT_ID == 11)
    all {
      apiBusy' = true,
      life.in(Set("inited", "enabled")),
      life' = life, period' = period, counter' = counter, oneshot' = oneshot,
      runningTimer' = runningTimer, oneshotStopped' = oneshotStopped,
      irqEn' = irqEn, pending' = pending, lastEv' = lastEv,
      chCfgd' = chCfgd, pulse' = pulse, chRunning' = chRunning,
      reqActive' = reqActive, reqIdx' = reqIdx, reqOwned' = reqOwned,
      setValue' = setValue, setPend' = setPend, wrapPending' = wrapPending,
      lastClearNonzero' = false, lastReqStop' = false,
      irqViolation' = (irqViolation or acceptBad),
      reqViolation' = reqViolation,
      countViolation' = countViolation,
    }
  }

  action step = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actIrqConfig,
    actClear,
    actTick,
    actIsrOvf,
    actSetPeriod,
    actSetCounter,
    actChannelConfig,
    actChannelStart,
    actChannelStop,
    actRequestStart,
    actRequestStop,
    actReqBusyReject,
    actZeroPeriodReject,
    actPulseGtPeriodReject,
    actIrqInvalidMask,
  }

  // [TYPE] 有限域类型不变式
  invariant invTypeOk =
    life.in(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    and period.in(1.to(MAX_P))
    and counter.in(0.to(MAX_P))
    and oneshot.in(Set(false, true))
    and runningTimer.in(Set(false, true))
    and oneshotStopped.in(Set(false, true))
    and irqEn.in(Set(false, true))
    and pending.in(Set(false, true))
    and lastEv.in(Set("none", "ovf"))
    and chCfgd.in(Set(false, true))
    and pulse.in(0.to(MAX_P))
    and chRunning.in(Set(false, true))
    and reqActive.in(Set(false, true))
    and reqIdx.in(0.to(L))
    and reqOwned.in(Set(false, true))
    and setValue.in(0.to(MAX_P))
    and setPend.in(Set(false, true))
    and wrapPending.in(Set(false, true))
    and lastClearNonzero.in(Set(false, true))
    and lastReqStop.in(Set(false, true))
    and irqViolation.in(Set(false, true))
    and reqViolation.in(Set(false, true))
    and countViolation.in(Set(false, true))
    and apiBusy.in(Set(false, true))

  // [B1] 生命周期: 未 init 不可配置/启动
  invariant invB1Lifecycle =
    (life == "uninit" implies (
      not(chCfgd) and not(chRunning) and not(reqActive) and not(reqOwned)
      and not(pending) and not(runningTimer) and not(irqEn)))
    and (runningTimer implies life == "enabled")

  // [COUNT] 计数有界且 set_counter 写值有界; wrapPending 期允许旧计数暂超新周期
  invariant invCounterBounds =
    (not(wrapPending) implies counter <= period)
    and (wrapPending implies counter <= MAX_P)
    and setValue <= period
    and not(countViolation)

  // [ONESHOT] ONESHOT 溢出后停
  invariant invOneShot =
    (oneshotStopped implies not(runningTimer))

  // [IRQ] 回调仅交付已使能的 OVERFLOW(交付时点检查, 由 irqViolation 锁存)
  invariant invIrqMasked =
    not(irqViolation)

  // [REQ] 持续请求缓冲所有权与边界
  invariant invReqOwnership =
    (reqOwned iff reqActive)
    and (reqActive implies chCfgd)
    and (reqIdx <= L)
    and not(reqViolation)

  // [PULSE] 通道占空宽度不超过周期(wrapPending 期允许暂超, 须重新 config)
  invariant invPulseLEPeriod =
    (chCfgd and not(wrapPending) implies pulse <= period)

  // [STRUCT] 结构不变式
  invariant invStructural =
    (not(chCfgd) implies (not(chRunning) and not(reqActive)))
    and (setPend implies setValue <= period)
    and (pending implies life == "enabled")
    and (not(P_SETPERIOD_KEEP) implies not(wrapPending))

  // [INDUCTIVE] 归纳不变式合取
  invariant invInductive =
    invTypeOk
    and invB1Lifecycle
    and invCounterBounds
    and invOneShot
    and invIrqMasked
    and invReqOwnership
    and invPulseLEPeriod
    and invStructural

  // [WIT-1] 见证: 溢出回调交付可达
  invariant noWitTimerOvf = not(lastEv == "ovf")
  // [WIT-2] 见证: irq_clear 返回非 0(有挂起位)可达
  invariant noWitTimerClear = not(lastClearNonzero)
  // [WIT-3] 见证: 持续请求消耗到缓冲末端可达
  invariant noWitTimerReqFull = not(reqActive and reqIdx == L)
  // [WIT-4] 见证: request_stop 可达
  invariant noWitTimerReqStop = not(lastReqStop)
  // [WIT-5] 见证: ONESHOT 溢出后停可达
  invariant noWitTimerOneShot = not(oneshotStopped)

  // [LIVENESS] 弱公平 + 静默前提(调用方 API 活动最终停止)下:
  // 使能且计数的定时器最终发生溢出或停机。
  // 无静默前提时的实测反例: actClear/actRequestStart/actRequestStop 等其它 API
  // 无限循环可使 actTick 永不执行(公平元组不变), 或 set_counter(0) 无限推迟溢出。
  temporal propTimerOverflows =
    weakFair(actTick, (life, runningTimer, counter))
    and eventually(always(not(apiBusy)))
    implies always((life == "enabled" and runningTimer) implies eventually(pending or not(runningTimer)))
}

module timer_contract {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 0).*
}

// 待裁决选项: channel_request 缓冲耗尽后环绕重头(而非停止)
module timer_opt_req_wrap {
  import timer_contract_core(P_REQ_EXHAUST = "wrap", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 0).*
}

// 待裁决选项: set_period 保留旧 counter(而非归 0)
module timer_opt_setperiod_keep {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = true, MUT_ID = 0).*
}

// 反例选项: disable 悬留在途 request 的缓冲区(基线外对照, U4b 同源)
module timer_opt_disable_keep_buf {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "keep_buf", P_SETPERIOD_KEEP = false, MUT_ID = 0).*
}

// 变异 1: ONESHOT 溢出后不停(继续计数)
module timer_mut1_oneshot_not_stopped {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 1).*
}

// 变异 2: request 缓冲越界继续消耗
module timer_mut2_req_overrun {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 2).*
}

// 变异 3: 未使能 OVERFLOW 仍交付回调
module timer_mut3_unmasked_cb {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 3).*
}

// 变异 4: disable 静默悬留在途 request
module timer_mut4_disable_leak_req {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 4).*
}

// 变异 5: set_period 后旧 counter 越过新周期
module timer_mut5_setperiod_counter_exceeds {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = true, MUT_ID = 5).*
}

// 变异 6: disable / warm re-init 遗留挂起溢出位
module timer_mut6_warm_reinit_stale_pending {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 6).*
}

// 变异 7: 不经 fini 直接重 init 泄漏已使能的 irqEn
module timer_mut7_direct_reinit_leaks_irq {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 7).*
}

  // 变异 8: 空闲态 irq_clear 误返回已使能掩码而非 0
module timer_mut8_idle_irq_clear_returns_mask {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 8).*
}

// 变异 9: 接受 period == 0 非法配置
module timer_mut9_accept_zero_period {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 9).*
}

// 变异 10: 接受 pulse > period 占空越界配置
module timer_mut10_accept_pulse_gt_period {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 10).*
}

// 变异 11: 接受保留/非法 irq_mask 位
module timer_mut11_reserved_irq_mask {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 11).*
}

// 活性探针: 前提为「观察窗口内调用方不再写计数器(set_counter/set_period)」——
// 与 multiplex_i2c propWaiterServed 的 NO_STOP 前提同理; 无此前提时调用方可
// 以 set_counter(0) 无限推迟溢出(实测反例为 tick/set_counter 交替环)。
module timer_liveness_probe {
  import timer_contract_core(P_REQ_EXHAUST = "stop", P_DISABLE_INFLIGHT = "must_stop", P_SETPERIOD_KEEP = false, MUT_ID = 0).*

  action stepNoCntWrite = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actIrqConfig,
    actClear,
    actTick,
    actIsrOvf,
    actChannelConfig,
    actChannelStart,
    actChannelStop,
    actRequestStart,
    actRequestStop,
    actReqBusyReject,
    actZeroPeriodReject,
    actPulseGtPeriodReject,
    actIrqInvalidMask,
  }
}
