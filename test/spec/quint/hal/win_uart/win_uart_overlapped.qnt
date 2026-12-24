// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_win_uart_overlapped_fixed", "main": "win_uart_overlapped_fixed", "expect": "pass", "invariants": ["invAllSafe"], "temporal": "propDisableCompletes", "smoke": true, "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_no_cancel_io", "main": "win_uart_mut_no_cancel_io", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_no_rx_wake", "main": "win_uart_mut_no_rx_wake", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_fini_no_guard", "main": "win_uart_mut_fini_no_guard", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_evthandler_no_exit_guard", "main": "win_uart_mut_evthandler_no_exit_guard", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_rx_send_on_full", "main": "win_uart_mut_rx_send_on_full", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_null_event_close", "main": "win_uart_mut_null_event_close", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}, {"id": "hal_win_uart_mut_early_clear_irq_started", "main": "win_uart_mut_early_clear_irq_started", "expect": "violation", "invariants": ["invAllSafe"], "source": "source/hal/driver/x86/win/uart/uart.c"}]}
// Quint state-machine model for source/hal/driver/x86/win/uart/uart.c
// Models overlapped I/O lifecycle, CreateEvent failure handling, RX full-FIFO
// backpressure (pend vs send), CancelIoEx + two-thread exit handshake in
// vsf_hostos_usart_disable, evthandler/irq_enable teardown guards, and
// INVALID_HANDLE_VALUE safety in vsf_hostos_usart_fini.

module win_uart_overlapped_core {
  const MUT_NO_CANCEL_IO: bool
  const MUT_NO_RX_WAKE: bool
  const MUT_FINI_NO_GUARD: bool
  const MUT_EVTHANDLER_NO_EXIT_GUARD: bool
  const MUT_RX_SEND_ON_FULL: bool
  const MUT_NULL_EVENT_CLOSE: bool
  const MUT_EARLY_CLEAR_IRQ_STARTED: bool

  // Driver / handle state
  var handleValid: bool
  var irqStarted: bool
  var isToExit: bool
  var streamsAlive: bool
  var reqAlive: bool
  var cancelIssued: bool

  // Worker thread states:
  // rxState: "off" | "idle" | "wait_full" | "pending_io" | "exited"
  // txState: "off" | "wait_req" | "pending_io" | "exited"
  var rxState: str
  var txState: str
  var rxWakeSent: bool
  var txWakeSent: bool
  var rxBufFull: bool

  // Safety violation latches
  var closeInvalidHandleBug: bool
  var closeNullEventBug: bool
  var useAfterFiniBug: bool
  var rxSpinOnFullBug: bool
  var teardownStuckBug: bool

  action init = all {
    handleValid' = false,
    irqStarted' = false,
    isToExit' = false,
    streamsAlive' = false,
    reqAlive' = false,
    cancelIssued' = false,
    rxState' = "off",
    txState' = "off",
    rxWakeSent' = false,
    txWakeSent' = false,
    rxBufFull' = false,
    closeInvalidHandleBug' = false,
    closeNullEventBug' = false,
    useAfterFiniBug' = false,
    rxSpinOnFullBug' = false,
    teardownStuckBug' = false,
  }

  // vsf_hostos_usart_init: open valid handle (or fail leaving INVALID_HANDLE_VALUE)
  action actInit = {
    nondet openOk = oneOf(Set(false, true))
    all {
      not(irqStarted),
      handleValid' = openOk,
      irqStarted' = irqStarted,
      isToExit' = isToExit,
      streamsAlive' = streamsAlive,
      reqAlive' = reqAlive,
      cancelIssued' = false,
      rxState' = rxState,
      txState' = txState,
      rxWakeSent' = rxWakeSent,
      txWakeSent' = txWakeSent,
      rxBufFull' = rxBufFull,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = useAfterFiniBug,
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = teardownStuckBug,
    }
  }

  // vsf_hostos_usart_fini: guard against closing INVALID_HANDLE_VALUE
  action actFini = {
    val badClose = not(handleValid) and MUT_FINI_NO_GUARD
    all {
      not(irqStarted),
      handleValid' = false,
      irqStarted' = irqStarted,
      isToExit' = isToExit,
      streamsAlive' = streamsAlive,
      reqAlive' = reqAlive,
      cancelIssued' = false,
      rxState' = rxState,
      txState' = txState,
      rxWakeSent' = rxWakeSent,
      txWakeSent' = txWakeSent,
      rxBufFull' = rxBufFull,
      closeInvalidHandleBug' = (closeInvalidHandleBug or badClose),
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = useAfterFiniBug,
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = teardownStuckBug,
    }
  }

  // vsf_hostos_usart_enable: connect streams, init irq_requests, start RX/TX threads
  // Also models CreateEvent returning NULL in either thread.
  action actEnable = {
    nondet rxEventOk = oneOf(Set(false, true))
    nondet txEventOk = oneOf(Set(false, true))
    val badNullClose = MUT_NULL_EVENT_CLOSE and (not(rxEventOk) or not(txEventOk))
    all {
      not(irqStarted),
      handleValid' = handleValid,
      irqStarted' = true,
      isToExit' = false,
      streamsAlive' = true,
      reqAlive' = true,
      cancelIssued' = false,
      rxState' = if (rxEventOk) "idle" else "exited",
      txState' = if (txEventOk) "wait_req" else "exited",
      rxWakeSent' = false,
      txWakeSent' = false,
      rxBufFull' = false,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = (closeNullEventBug or badNullClose),
      useAfterFiniBug' = useAfterFiniBug,
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = teardownStuckBug,
    }
  }

  // RX thread enters full-FIFO backpressure or starts overlapped ReadFile/WaitCommEvent
  action actRxWork = {
    nondet fifoFull = oneOf(Set(false, true))
    all {
      irqStarted,
      not(isToExit),
      rxState == "idle",
      handleValid' = handleValid,
      irqStarted' = irqStarted,
      isToExit' = isToExit,
      streamsAlive' = streamsAlive,
      reqAlive' = reqAlive,
      cancelIssued' = cancelIssued,
      rxState' = if (fifoFull) "wait_full" else (if (handleValid) "pending_io" else "exited"),
      txState' = txState,
      rxWakeSent' = false,
      txWakeSent' = txWakeSent,
      rxBufFull' = fifoFull,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = (useAfterFiniBug or not(streamsAlive)),
      rxSpinOnFullBug' = (rxSpinOnFullBug or (fifoFull and MUT_RX_SEND_ON_FULL)),
      teardownStuckBug' = teardownStuckBug,
    }
  }

  // RX thread completes overlapped ReadFile normally
  action actRxComplete = all {
    irqStarted,
    not(isToExit),
    rxState == "pending_io",
    handleValid' = handleValid,
    irqStarted' = irqStarted,
    isToExit' = isToExit,
    streamsAlive' = streamsAlive,
    reqAlive' = reqAlive,
    cancelIssued' = cancelIssued,
    rxState' = "idle",
    txState' = txState,
    rxWakeSent' = rxWakeSent,
    txWakeSent' = txWakeSent,
    rxBufFull' = rxBufFull,
    closeInvalidHandleBug' = closeInvalidHandleBug,
    closeNullEventBug' = closeNullEventBug,
    useAfterFiniBug' = (useAfterFiniBug or not(streamsAlive)),
    rxSpinOnFullBug' = rxSpinOnFullBug,
    teardownStuckBug' = teardownStuckBug,
  }

  // TX thread receives wake and enters overlapped WriteFile (or completes back to wait_req)
  action actTxWork = all {
    irqStarted,
    not(isToExit),
    txState == "wait_req",
    handleValid' = handleValid,
    irqStarted' = irqStarted,
    isToExit' = isToExit,
    streamsAlive' = streamsAlive,
    reqAlive' = reqAlive,
    cancelIssued' = cancelIssued,
    rxState' = rxState,
    txState' = if (handleValid) "pending_io" else "exited",
    rxWakeSent' = rxWakeSent,
    txWakeSent' = false,
    rxBufFull' = rxBufFull,
    closeInvalidHandleBug' = closeInvalidHandleBug,
    closeNullEventBug' = closeNullEventBug,
    useAfterFiniBug' = (useAfterFiniBug or not(streamsAlive)),
    rxSpinOnFullBug' = rxSpinOnFullBug,
    teardownStuckBug' = teardownStuckBug,
  }

  action actTxComplete = all {
    irqStarted,
    not(isToExit),
    txState == "pending_io",
    handleValid' = handleValid,
    irqStarted' = irqStarted,
    isToExit' = isToExit,
    streamsAlive' = streamsAlive,
    reqAlive' = reqAlive,
    cancelIssued' = cancelIssued,
    rxState' = rxState,
    txState' = "wait_req",
    rxWakeSent' = rxWakeSent,
    txWakeSent' = txWakeSent,
    rxBufFull' = rxBufFull,
    closeInvalidHandleBug' = closeInvalidHandleBug,
    closeNullEventBug' = closeNullEventBug,
    useAfterFiniBug' = (useAfterFiniBug or not(streamsAlive)),
    rxSpinOnFullBug' = rxSpinOnFullBug,
    teardownStuckBug' = teardownStuckBug,
  }

  // __vsf_hostos_usart_evthandler: called on stream ON_IN / ON_OUT even around teardown
  action actEvtHandler = {
    val guarded = irqStarted and not(isToExit)
    val willSend = if (MUT_EVTHANDLER_NO_EXIT_GUARD) true else guarded
    val badSend = willSend and (not(reqAlive) or not(irqStarted) or isToExit)
    all {
      handleValid' = handleValid,
      irqStarted' = irqStarted,
      isToExit' = isToExit,
      streamsAlive' = streamsAlive,
      reqAlive' = reqAlive,
      cancelIssued' = cancelIssued,
      rxState' = if (willSend and rxState == "wait_full") "idle" else rxState,
      txState' = txState,
      rxWakeSent' = rxWakeSent,
      txWakeSent' = (txWakeSent or willSend),
      rxBufFull' = if (willSend and rxState == "wait_full") false else rxBufFull,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = (useAfterFiniBug or badSend),
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = teardownStuckBug,
    }
  }

  // vsf_hostos_usart_disable: request exit, CancelIoEx, wake rx/tx, wait until both exited
  action actDisableBeginOrPoll = {
    val doCancel = handleValid and not(MUT_NO_CANCEL_IO)
    val doRxWake = (rxState != "exited") and not(MUT_NO_RX_WAKE)
    val doTxWake = (txState != "exited")
    val bothExited = (rxState == "exited") and (txState == "exited")
    val earlyDestroy = MUT_EARLY_CLEAR_IRQ_STARTED and not(bothExited)
    val stuckOnPending = not(doCancel) and (rxState == "pending_io" or txState == "pending_io")
    val stuckOnRxFull = not(doRxWake) and (rxState == "wait_full")
    all {
      irqStarted,
      handleValid' = handleValid,
      irqStarted' = if (bothExited or earlyDestroy) false else true,
      isToExit' = true,
      streamsAlive' = if (bothExited or earlyDestroy) false else streamsAlive,
      reqAlive' = if (bothExited or earlyDestroy) false else reqAlive,
      cancelIssued' = (cancelIssued or doCancel),
      rxState' = if (bothExited) "off" else rxState,
      txState' = if (bothExited) "off" else txState,
      rxWakeSent' = if (bothExited) false else (rxWakeSent or doRxWake),
      txWakeSent' = if (bothExited) false else (txWakeSent or doTxWake),
      rxBufFull' = if (bothExited) false else rxBufFull,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = (useAfterFiniBug or earlyDestroy),
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = (teardownStuckBug or stuckOnPending or stuckOnRxFull),
    }
  }

  // Threads observe is_to_exit + CancelIoEx / irq_request wake and exit cleanly
  action actRxExit = {
    val canUnblock =
      (rxState == "idle") or
      (rxState == "wait_full" and rxWakeSent) or
      (rxState == "pending_io" and cancelIssued)
    all {
      isToExit,
      rxState != "exited",
      rxState != "off",
      canUnblock,
      handleValid' = handleValid,
      irqStarted' = irqStarted,
      isToExit' = isToExit,
      streamsAlive' = streamsAlive,
      reqAlive' = reqAlive,
      cancelIssued' = cancelIssued,
      rxState' = "exited",
      txState' = txState,
      rxWakeSent' = rxWakeSent,
      txWakeSent' = txWakeSent,
      rxBufFull' = rxBufFull,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = (useAfterFiniBug or not(reqAlive)),
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = teardownStuckBug,
    }
  }

  action actTxExit = {
    val canUnblock =
      (txState == "wait_req" and txWakeSent) or
      (txState == "pending_io" and cancelIssued)
    all {
      isToExit,
      txState != "exited",
      txState != "off",
      canUnblock,
      handleValid' = handleValid,
      irqStarted' = irqStarted,
      isToExit' = isToExit,
      streamsAlive' = streamsAlive,
      reqAlive' = reqAlive,
      cancelIssued' = cancelIssued,
      rxState' = rxState,
      txState' = "exited",
      rxWakeSent' = rxWakeSent,
      txWakeSent' = txWakeSent,
      rxBufFull' = rxBufFull,
      closeInvalidHandleBug' = closeInvalidHandleBug,
      closeNullEventBug' = closeNullEventBug,
      useAfterFiniBug' = (useAfterFiniBug or not(reqAlive)),
      rxSpinOnFullBug' = rxSpinOnFullBug,
      teardownStuckBug' = teardownStuckBug,
    }
  }

  action actTeardownStep = any {
    actRxExit,
    actTxExit,
    actDisableBeginOrPoll,
  }

  action step = any {
    actInit,
    actFini,
    actEnable,
    actRxWork,
    actRxComplete,
    actTxWork,
    actTxComplete,
    actEvtHandler,
    actTeardownStep,
  }

  // Safety invariants
  invariant invNoCloseInvalidHandle = not(closeInvalidHandleBug)
  invariant invNoCloseNullEvent = not(closeNullEventBug)
  invariant invNoUseAfterFini = not(useAfterFiniBug)
  invariant invNoRxSpinOnFull = not(rxSpinOnFullBug)
  invariant invNoTeardownStuck = not(teardownStuckBug)
  invariant invResourcesAliveWhileThreadsRun =
    ((rxState != "off" and rxState != "exited") or (txState != "off" and txState != "exited"))
      implies (irqStarted and streamsAlive and reqAlive)

  invariant invAllSafe = all {
    invNoCloseInvalidHandle,
    invNoCloseNullEvent,
    invNoUseAfterFini,
    invNoRxSpinOnFull,
    invNoTeardownStuck,
    invResourcesAliveWhileThreadsRun,
  }

  // Liveness: once disable sets isToExit, teardown eventually completes cleanly
  temporal propDisableCompletes =
    weakFair(actTeardownStep, (irqStarted, isToExit, streamsAlive, reqAlive, cancelIssued, rxState, txState, rxWakeSent, txWakeSent))
    implies always((irqStarted and isToExit) implies eventually(not(irqStarted) and not(streamsAlive) and not(reqAlive)))
}

module win_uart_overlapped_fixed {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_no_cancel_io {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = true,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_no_rx_wake {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = true,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_fini_no_guard {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = true,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_evthandler_no_exit_guard {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = true,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_rx_send_on_full {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = true,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_null_event_close {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = true,
    MUT_EARLY_CLEAR_IRQ_STARTED = false
  ).*
}

module win_uart_mut_early_clear_irq_started {
  import win_uart_overlapped_core(
    MUT_NO_CANCEL_IO = false,
    MUT_NO_RX_WAKE = false,
    MUT_FINI_NO_GUARD = false,
    MUT_EVTHANDLER_NO_EXIT_GUARD = false,
    MUT_RX_SEND_ON_FULL = false,
    MUT_NULL_EVENT_CLOSE = false,
    MUT_EARLY_CLEAR_IRQ_STARTED = true
  ).*
}
