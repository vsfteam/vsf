// @quint-json {"repo": "vsf", "suite": "service", "entries": [{"id": "vsf_trace_fini_safety", "main": "vsf_trace_fini", "expect": "pass", "invariants": ["invTraceFiniSafety"], "source": "source/service/trace/vsf_trace.c (PR #391 priority lattice)"}, {"id": "vsf_trace_fini_m1_unprotected_null_check", "main": "vsf_trace_fini_m1_unprotected_null_check", "expect": "violation", "invariants": ["invTraceFiniSafety"], "source": "source/service/trace/vsf_trace.c (PR #391 unprotected null check mutant)"}, {"id": "vsf_trace_fini_m2_disconnect_before_clear", "main": "vsf_trace_fini_m2_disconnect_before_clear", "expect": "violation", "invariants": ["invTraceFiniSafety"], "source": "source/service/trace/vsf_trace.c (PR #391 disconnect before clear mutant)"}]}
// Priority-lattice concurrency spec for VSF trace finish/output race (PR #391):
// Models __vsf_trace_output (producer, PRIO_EDA_LOW) concurrently preempted by
// vsf_trace_fini (shutdown, PRIO_HW_ISR) + reentrant __vsf_trace_output inside
// VSF_STREAM_ON_DISCONNECT callback.
module vsf_trace_fini_core {
  import vsf_prio_lattice.* from "../../common/vsf_prio_lattice"

  const MODE: str

  var curPrio: int
  var maskPrio: int

  // Producer (__vsf_trace_output) state at PRIO_EDA_LOW
  var outPc: str
  var outSawNonNull: bool
  var outSavedMask: int

  // Trace stream connection state (1 = connected, 0 = NULL/cleared)
  var streamPtr: int
  var disconnecting: bool

  // Safety fault flags
  var nullWriteErr: bool
  var disconnectInsideLock: bool
  var reentrantWriteDuringDisconnect: bool

  pure def enterIntMask(m: int): int = raiseIntMask(m)

  action init = all {
    curPrio' = PRIO_IDLE,
    maskPrio' = PRIO_IDLE,
    outPc' = "idle",
    outSawNonNull' = false,
    outSavedMask' = PRIO_IDLE,
    streamPtr' = 1,
    disconnecting' = false,
    nullWriteErr' = false,
    disconnectInsideLock' = false,
    reentrantWriteDuringDisconnect' = false,
  }

  // Producer starts __vsf_trace_output at PRIO_EDA_LOW
  action outStart = all {
    outPc == "idle",
    canPreempt(PRIO_EDA_LOW, curPrio, maskPrio),
    if (MODE == "m1_unprotected_null_check") {
      // Unfixed: checks __vsf_trace.stream != NULL BEFORE entering protect
      if (streamPtr != 0) all {
        curPrio' = PRIO_EDA_LOW,
        maskPrio' = maskPrio,
        outPc' = "pre_lock",
        outSawNonNull' = true,
        outSavedMask' = maskPrio,
        streamPtr' = streamPtr,
        disconnecting' = disconnecting,
        nullWriteErr' = nullWriteErr,
        disconnectInsideLock' = disconnectInsideLock,
        reentrantWriteDuringDisconnect' = reentrantWriteDuringDisconnect,
      } else {
        // Already NULL -> returns 0 cleanly
        all {
          curPrio' = curPrio,
          maskPrio' = maskPrio,
          outPc' = "idle",
          outSawNonNull' = false,
          outSavedMask' = outSavedMask,
          streamPtr' = streamPtr,
          disconnecting' = disconnecting,
          nullWriteErr' = nullWriteErr,
          disconnectInsideLock' = disconnectInsideLock,
          reentrantWriteDuringDisconnect' = reentrantWriteDuringDisconnect,
        }
      }
    } else {
      // Fixed: enters protect FIRST, checks stream inside critical section
      all {
        curPrio' = PRIO_EDA_LOW,
        maskPrio' = enterIntMask(maskPrio),
        outPc' = "in_lock",
        outSawNonNull' = (streamPtr != 0),
        outSavedMask' = maskPrio,
        streamPtr' = streamPtr,
        disconnecting' = disconnecting,
        nullWriteErr' = nullWriteErr,
        disconnectInsideLock' = disconnectInsideLock,
        reentrantWriteDuringDisconnect' = reentrantWriteDuringDisconnect,
      }
    }
  }

  // Unfixed producer enters protect after reading stream != NULL
  action outEnterLockUnfixed = all {
    MODE == "m1_unprotected_null_check",
    outPc == "pre_lock",
    curPrio == PRIO_EDA_LOW,
    curPrio' = PRIO_EDA_LOW,
    maskPrio' = enterIntMask(maskPrio),
    outPc' = "in_lock",
    outSawNonNull' = outSawNonNull,
    outSavedMask' = maskPrio,
    streamPtr' = streamPtr,
    disconnecting' = disconnecting,
    nullWriteErr' = nullWriteErr,
    disconnectInsideLock' = disconnectInsideLock,
    reentrantWriteDuringDisconnect' = reentrantWriteDuringDisconnect,
  }

  // Producer executes stream write inside protect and releases lock
  action outWriteAndExit = all {
    outPc == "in_lock",
    curPrio == PRIO_EDA_LOW,
    val writes = outSawNonNull
    val badNull = writes and (streamPtr == 0)
    all {
      curPrio' = PRIO_IDLE,
      maskPrio' = outSavedMask,
      outPc' = "idle",
      outSawNonNull' = false,
      outSavedMask' = PRIO_IDLE,
      streamPtr' = streamPtr,
      disconnecting' = disconnecting,
      nullWriteErr' = (nullWriteErr or badNull),
      disconnectInsideLock' = disconnectInsideLock,
      reentrantWriteDuringDisconnect' = reentrantWriteDuringDisconnect,
    }
  }

  // Shutdown (PRIO_HW_ISR) preempts anytime maskPrio < PRIO_INT_MAX and runs vsf_trace_fini()
  // including VSF_STREAM_ON_DISCONNECT callback reentrant __vsf_trace_output()!
  action finiPreempt = all {
    streamPtr != 0,
    canPreempt(PRIO_HW_ISR, curPrio, maskPrio),
    if (MODE == "m2_disconnect_before_clear") {
      // Unfixed: calls vsf_stream_disconnect_tx(__vsf_trace.stream) BEFORE __vsf_trace.stream = NULL;
      // during VSF_STREAM_ON_DISCONNECT, reentrant __vsf_trace_output sees streamPtr != 0!
      val reentrantWrites = (streamPtr != 0)
      all {
        curPrio' = curPrio,
        maskPrio' = maskPrio,
        outPc' = outPc,
        outSawNonNull' = outSawNonNull,
        outSavedMask' = outSavedMask,
        streamPtr' = 0,
        disconnecting' = false,
        nullWriteErr' = nullWriteErr,
        disconnectInsideLock' = disconnectInsideLock,
        reentrantWriteDuringDisconnect' = (reentrantWriteDuringDisconnect or reentrantWrites),
      }
    } else {
      // Fixed: clears __vsf_trace.stream = NULL inside protect, unprotects, then disconnects
      // (so reentrant __vsf_trace_output inside VSF_STREAM_ON_DISCONNECT sees streamPtr == 0)
      val nextStream = 0
      val reentrantWrites = (nextStream != 0)
      all {
        curPrio' = curPrio,
        maskPrio' = maskPrio,
        outPc' = outPc,
        outSawNonNull' = outSawNonNull,
        outSavedMask' = outSavedMask,
        streamPtr' = nextStream,
        disconnecting' = false,
        nullWriteErr' = nullWriteErr,
        disconnectInsideLock' = disconnectInsideLock,
        reentrantWriteDuringDisconnect' = (reentrantWriteDuringDisconnect or reentrantWrites),
      }
    }
  }

  action step = any {
    outStart,
    outEnterLockUnfixed,
    outWriteAndExit,
    finiPreempt,
  }

  val invTraceFiniSafety = all {
    not(nullWriteErr),
    not(disconnectInsideLock),
    not(reentrantWriteDuringDisconnect),
  }
}

module vsf_trace_fini {
  import vsf_trace_fini_core(MODE = "fixed").*
}

module vsf_trace_fini_m1_unprotected_null_check {
  import vsf_trace_fini_core(MODE = "m1_unprotected_null_check").*
}

module vsf_trace_fini_m2_disconnect_before_clear {
  import vsf_trace_fini_core(MODE = "m2_disconnect_before_clear").*
}
