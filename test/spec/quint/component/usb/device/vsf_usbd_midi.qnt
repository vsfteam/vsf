// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_usbd_midi_base", "main": "vsf_usbd_midi", "init": "init", "step": "step", "invariants": ["invAll"], "expect": "pass", "source": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "smoke": true}, {"id": "vsf_usbd_midi_mut_ring_overflow", "main": "vsf_usbd_midi_mut_ring_overflow", "init": "init", "step": "step", "invariants": ["invTxRingBounds"], "expect": "violation", "source": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "smoke": true}, {"id": "vsf_usbd_midi_mut_double_in_submit", "main": "vsf_usbd_midi_mut_double_in_submit", "init": "init", "step": "step", "invariants": ["invInFlightExclusive"], "expect": "violation", "source": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "smoke": true}, {"id": "vsf_usbd_midi_mut_cin_bad_len", "main": "vsf_usbd_midi_mut_cin_bad_len", "init": "init", "step": "step", "invariants": ["invCinTableSpec"], "expect": "violation", "source": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "smoke": true}, {"id": "vsf_usbd_midi_mut_rearm_after_fini", "main": "vsf_usbd_midi_mut_rearm_after_fini", "init": "init", "step": "step", "invariants": ["invActiveOwnership"], "expect": "violation", "source": "source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c", "smoke": true}]}
module vsf_usbd_midi_core {
  const MODE: str

  pure val TX_CAP = 4
  pure val MAX_STAGE = 2
  pure val ALL_CINS = 0.to(15)
  pure val SAMPLE_CINS = Set(0, 2, 5, 8, 9, 12, 15)
  pure val SAMPLE_CABLES = Set(0, 1, 15)
  pure val RX_SIZES = Set(0, 3, 4, 8, 11, 16)

  pure def specCinPayloadLen(cin: int): int =
    if (cin == 0 or cin == 1) 0
    else if (cin == 2 or cin == 6 or cin == 12 or cin == 13) 2
    else if (cin == 5 or cin == 15) 1
    else 3

  pure def implCinPayloadLen(cin: int): int =
    if (MODE == "mut_cin_bad_len" and cin == 12) 3
    else specCinPayloadLen(cin)

  pure def makeHeader(cable: int, cin: int): int =
    (cable % 16) * 16 + (cin % 16)

  pure def headerCable(hdr: int): int = hdr / 16
  pure def headerCin(hdr: int): int = hdr % 16

  type MidiState = {
    active: bool,
    outArmed: bool,
    inBusy: bool,
    txHead: int,
    txTail: int,
    txCount: int,
    txInFlight: int,
    lastCable: int,
    lastCin: int,
    lastPayloadLen: int,
    doubleSubmitError: bool,
    useAfterFiniError: bool,
    framingOobError: bool,
    lastOp: str,
  }

  var s: MidiState

  pure def isRingConsistent(st: MidiState): bool =
    0 <= st.txCount and st.txCount <= TX_CAP and
    0 <= st.txHead and st.txHead < TX_CAP and
    0 <= st.txTail and st.txTail < TX_CAP and
    st.txHead == (st.txTail + st.txCount) % TX_CAP

  pure def drainBatchSize(count: int): int =
    if (count <= 0) 0
    else if (count >= MAX_STAGE) MAX_STAGE
    else count

  action init = {
    s' = {
      active: false,
      outArmed: false,
      inBusy: false,
      txHead: 0,
      txTail: 0,
      txCount: 0,
      txInFlight: 0,
      lastCable: 0,
      lastCin: 0,
      lastPayloadLen: 0,
      doubleSubmitError: false,
      useAfterFiniError: false,
      framingOobError: false,
      lastOp: "boot",
    }
  }

  action actInit = all {
    not(s.active),
    s' = {
      ...s,
      active: true,
      outArmed: true,
      inBusy: false,
      txHead: 0,
      txTail: 0,
      txCount: 0,
      txInFlight: 0,
      lastOp: "init",
    },
  }

  action actFini = all {
    s.active,
    s' = {
      ...s,
      active: false,
      outArmed: false,
      inBusy: false,
      txHead: 0,
      txTail: 0,
      txCount: 0,
      txInFlight: 0,
      lastOp: "fini",
    },
  }

  action actEncodeDecodeCheck = {
    nondet cable = oneOf(SAMPLE_CABLES)
    nondet cin = oneOf(SAMPLE_CINS)
    val hdr = makeHeader(cable, cin)
    val decCable = headerCable(hdr)
    val decCin = headerCin(hdr)
    val plen = implCinPayloadLen(decCin)
    all {
      s' = {
        ...s,
        lastCable: decCable,
        lastCin: decCin,
        lastPayloadLen: plen,
        lastOp: "codec",
      },
    }
  }

  action actBulkOutComplete = {
    nondet rxLen = oneOf(RX_SIZES)
    val pkts = rxLen / 4
    val oob = (pkts * 4) > rxLen
    val rearm = if (MODE == "mut_rearm_after_fini") true else s.active
    all {
      s.outArmed,
      s' = {
        ...s,
        outArmed: rearm,
        useAfterFiniError: s.useAfterFiniError or (not(s.active) and rearm),
        framingOobError: s.framingOobError or oob,
        lastOp: "bulk_out",
      },
    }
  }

  action actSendPacket = {
    nondet cable = oneOf(SAMPLE_CABLES)
    nondet cin = oneOf(SAMPLE_CINS)
    val plen = implCinPayloadLen(cin)
    val canAccept =
      if (MODE == "mut_ring_overflow") s.active
      else (s.active and s.txCount < TX_CAP)
    all {
      canAccept,
      val nextHead = (s.txHead + 1) % TX_CAP
      val nextCount = s.txCount + 1
      val shouldKick = (MODE == "mut_double_in_submit") or not(s.inBusy)
      val doubleSub = s.inBusy and shouldKick
      if (shouldKick) {
        val batch = drainBatchSize(nextCount)
        s' = {
          ...s,
          txHead: nextHead,
          txTail: (s.txTail + batch) % TX_CAP,
          txCount: nextCount - batch,
          inBusy: true,
          txInFlight: batch,
          lastCable: cable,
          lastCin: cin,
          lastPayloadLen: plen,
          doubleSubmitError: s.doubleSubmitError or doubleSub,
          lastOp: "send_kick",
        }
      } else {
        s' = {
          ...s,
          txHead: nextHead,
          txCount: nextCount,
          lastCable: cable,
          lastCin: cin,
          lastPayloadLen: plen,
          lastOp: "send_queue",
        }
      },
    }
  }

  action actBulkInComplete = all {
    s.inBusy,
    if (s.active and s.txCount > 0) {
      val batch = drainBatchSize(s.txCount)
      s' = {
        ...s,
        txTail: (s.txTail + batch) % TX_CAP,
        txCount: s.txCount - batch,
        txInFlight: batch,
        inBusy: true,
        lastOp: "bulk_in_next",
      }
    } else {
      s' = {
        ...s,
        txInFlight: 0,
        inBusy: false,
        lastOp: "bulk_in_done",
      }
    },
  }

  action actStallAfterFiniOut = all {
    not(s.active),
    MODE == "mut_rearm_after_fini",
    s' = {
      ...s,
      outArmed: true,
      useAfterFiniError: true,
      lastOp: "fini_rearm_bug",
    },
  }

  action step = any {
    actInit,
    actFini,
    actEncodeDecodeCheck,
    actBulkOutComplete,
    actSendPacket,
    actBulkInComplete,
    actStallAfterFiniOut,
  }

  val invCinTableSpec: bool =
    ALL_CINS.forall(c => implCinPayloadLen(c) == specCinPayloadLen(c)) and
    0 <= s.lastPayloadLen and s.lastPayloadLen <= 3 and
    0 <= s.lastCable and s.lastCable <= 15 and
    0 <= s.lastCin and s.lastCin <= 15

  val invTxRingBounds: bool = isRingConsistent(s)

  val invInFlightExclusive: bool =
    not(s.doubleSubmitError) and
    (if (s.inBusy) (1 <= s.txInFlight and s.txInFlight <= MAX_STAGE) else s.txInFlight == 0)

  val invActiveOwnership: bool =
    not(s.useAfterFiniError) and
    (not(s.active) implies (not(s.outArmed) and not(s.inBusy) and s.txCount == 0 and s.txInFlight == 0))

  val invFramingSafety: bool = not(s.framingOobError)

  val invAll: bool =
    invCinTableSpec and
    invTxRingBounds and
    invInFlightExclusive and
    invActiveOwnership and
    invFramingSafety
}

module vsf_usbd_midi {
  import vsf_usbd_midi_core(MODE = "fixed").*
}

module vsf_usbd_midi_mut_ring_overflow {
  import vsf_usbd_midi_core(MODE = "mut_ring_overflow").*
}

module vsf_usbd_midi_mut_double_in_submit {
  import vsf_usbd_midi_core(MODE = "mut_double_in_submit").*
}

module vsf_usbd_midi_mut_cin_bad_len {
  import vsf_usbd_midi_core(MODE = "mut_cin_bad_len").*
}

module vsf_usbd_midi_mut_rearm_after_fini {
  import vsf_usbd_midi_core(MODE = "mut_rearm_after_fini").*
}
