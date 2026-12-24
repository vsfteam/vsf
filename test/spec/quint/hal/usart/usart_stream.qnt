// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_usart_stream_base", "main": "usart_stream", "expect": "pass", "invariants": ["invUsartStream"], "source": "PR #370 vsf_usart_stream_init"}, {"id": "hal_usart_stream_m_skip_init_err", "main": "usart_stream_m_skip_init_err", "expect": "violation", "invariants": ["invUsartStream"], "source": "PR #370 vsf_usart_stream_init"}, {"id": "hal_usart_stream_m_single_shot_enable", "main": "usart_stream_m_single_shot_enable", "expect": "violation", "invariants": ["invUsartStream"], "source": "PR #370 vsf_usart_stream_init"}]}
module usart_stream_core {
  const MODE: str
  pure val MAX_ONGOING = 2

  type St = {
    phase: str,
    initRetOk: bool,
    ongoingRem: int,
    irqEnabled: bool,
    usartEnabled: bool,
    enableCalls: int,
    streamsConnected: bool,
    resultOk: bool,
    errAbortedClean: bool,
    enablePolledCpl: bool,
  }

  var st: St

  action init = all {
    st' = {
      phase: "idle",
      initRetOk: true,
      ongoingRem: 0,
      irqEnabled: false,
      usartEnabled: false,
      enableCalls: 0,
      streamsConnected: false,
      resultOk: false,
      errAbortedClean: true,
      enablePolledCpl: true,
    }
  }

  action startInit(initOk: bool, ongoingCnt: int): bool = all {
    st.phase == "idle",
    st' = {
      phase: "inited_hw",
      initRetOk: initOk,
      ongoingRem: ongoingCnt,
      irqEnabled: false,
      usartEnabled: false,
      enableCalls: 0,
      streamsConnected: false,
      resultOk: false,
      errAbortedClean: true,
      enablePolledCpl: true,
    }
  }

  action stepAfterHwInit: bool = all {
    st.phase == "inited_hw",
    if (not(st.initRetOk) and MODE != "skip_init_err") {
      st' = {
        ...st,
        phase: "done",
        resultOk: false,
        errAbortedClean: not(st.irqEnabled) and not(st.usartEnabled) and not(st.streamsConnected),
      }
    } else {
      st' = {
        ...st,
        phase: "irq_enabled",
        irqEnabled: true,
      }
    }
  }

  action stepEnablePoll: bool = all {
    st.phase == "irq_enabled",
    if (MODE == "single_shot_enable") {
      val cpl = st.ongoingRem == 0
      st' = {
        ...st,
        phase: "streams_connected",
        ongoingRem: if (st.ongoingRem > 0) st.ongoingRem - 1 else 0,
        usartEnabled: cpl,
        enableCalls: st.enableCalls + 1,
        streamsConnected: true,
        resultOk: true,
        enablePolledCpl: cpl,
      }
    } else if (st.ongoingRem > 0) {
      st' = {
        ...st,
        ongoingRem: st.ongoingRem - 1,
        enableCalls: st.enableCalls + 1,
      }
    } else {
      st' = {
        ...st,
        phase: "streams_connected",
        usartEnabled: true,
        enableCalls: st.enableCalls + 1,
        streamsConnected: true,
        resultOk: true,
      }
    }
  }

  action stepFinish: bool = all {
    st.phase == "streams_connected",
    st' = {
      ...st,
      phase: "done",
      errAbortedClean: st.initRetOk,
    }
  }

  action reset: bool = all {
    st.phase == "done",
    st' = {
      phase: "idle",
      initRetOk: true,
      ongoingRem: 0,
      irqEnabled: false,
      usartEnabled: false,
      enableCalls: 0,
      streamsConnected: false,
      resultOk: false,
      errAbortedClean: true,
      enablePolledCpl: true,
    }
  }

  action step = any {
    nondet ok = oneOf(Bool)
    nondet rem = oneOf(0.to(MAX_ONGOING))
    startInit(ok, rem),

    stepAfterHwInit,

    stepEnablePoll,

    stepFinish,

    reset,
  }

  val invInitErrNoSideEffects =
    (st.phase == "done" and not(st.initRetOk)) implies
      (not(st.irqEnabled) and not(st.usartEnabled) and not(st.streamsConnected) and not(st.resultOk))

  val invEnabledWhenConnected =
    st.streamsConnected implies (st.usartEnabled and st.irqEnabled and st.ongoingRem == 0)

  val invUsartStream = all {
    st.ongoingRem >= 0 and st.ongoingRem <= MAX_ONGOING,
    st.errAbortedClean,
    st.enablePolledCpl,
    invInitErrNoSideEffects,
    invEnabledWhenConnected,
  }
}

module usart_stream {
  import usart_stream_core(MODE = "fixed").*
}

module usart_stream_m_skip_init_err {
  import usart_stream_core(MODE = "skip_init_err").*
}

module usart_stream_m_single_shot_enable {
  import usart_stream_core(MODE = "single_shot_enable").*
}
