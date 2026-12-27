// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_input_touchscreen_inv", "main": "vsf_input_touchscreen", "expect": "pass", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_stale_down_on_up", "main": "vsf_input_touchscreen_m_stale_down_on_up", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_oob_coord_accept", "main": "vsf_input_touchscreen_m_oob_coord_accept", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_orphan_move_down", "main": "vsf_input_touchscreen_m_orphan_move_down", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_pack_shift_clobber", "main": "vsf_input_touchscreen_m_pack_shift_clobber", "expect": "violation", "init": "init", "step": "step", "invariants": ["invPackingSymmetry"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_signed_shift_y", "main": "vsf_input_touchscreen_m_signed_shift_y", "expect": "violation", "init": "init", "step": "step", "invariants": ["invPackingSymmetry"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}]}
module vsf_input_touchscreen_core {
  const NUM_FINGERS: int
  const X_WIDTH: int
  const Y_HEIGHT: int
  const MAX_PRESSURE: int
  const MODE: str

  pure val U8_MOD: int = 256
  pure val U16_MOD: int = 65536
  pure val I16_SIGN_BIT: int = 32768
  pure val EVT_ID_BITS: int = 32
  pure val VALU64_BITS: int = 64

  // Models C bit-field packing in vsf_input_touchscreen_set:
  //   evt->id         = (uint32_t)(uint8_t)id | ((uint32_t)(!!is_down) << 8)
  //   evt->cur.valu64 = (uint64_t)(uint16_t)x
  //                   | ((uint64_t)(uint16_t)y << 16)
  //                   | ((uint64_t)(uint16_t)pressure << 32)
  //                   | ((uint64_t)(!!xy_valid) << 48)
  // valu64 is represented as four 16-bit unsigned lanes (w0..w3) so all arithmetic stays within 32-bit TLC int.
  type PackedTouchEvt = {
    idWord: int,
    valu64W0: int,
    valu64W1: int,
    valu64W2: int,
    valu64W3: int,
    boundsOk: bool,
    signUb: bool,
  }

  type UnpackedTouchEvt = {
    id: int,
    isDown: bool,
    x: int,
    y: int,
    pressure: int,
    xyValid: bool,
  }

  type FingerState = {
    id: int,
    active: bool,
    pairedDown: bool,
    x: int,
    y: int,
    pressure: int,
    xyValid: bool,
    packed: PackedTouchEvt,
  }

  type TouchEvent = {
    emitted: bool,
    kind: str,
    id: int,
    isDown: bool,
    x: int,
    y: int,
    pressure: int,
    xyValid: bool,
  }

  pure val FINGER_IDS: Set[int] = 0.to(NUM_FINGERS - 1)
  pure val X_VALID: Set[int] = 0.to(X_WIDTH - 1)
  pure val Y_VALID: Set[int] = 0.to(Y_HEIGHT - 1)
  pure val X_ALL: Set[int] = (-1).to(X_WIDTH)
  pure val Y_ALL: Set[int] = (-1).to(Y_HEIGHT)
  pure val PRESSURES_ACTIVE: Set[int] = 1.to(MAX_PRESSURE)

  pure def maskU8(v: int): int = ((v % U8_MOD) + U8_MOD) % U8_MOD
  pure def maskU16(v: int): int = ((v % U16_MOD) + U16_MOD) % U16_MOD
  pure def boolBit(b: bool): int = if (b) 1 else 0

  pure def shiftBoundsOk(shift: int, width: int, wordBits: int): bool =
    shift >= 0 and width > 0 and (shift + width) <= wordBits

  pure val CLEAR_EVT: TouchEvent = {
    emitted: false,
    kind: "none",
    id: 0,
    isDown: false,
    x: 0,
    y: 0,
    pressure: 0,
    xyValid: false,
  }

  var connected: bool
  var fingers: int -> FingerState
  var lastEvt: TouchEvent

  pure def coordValid(x: int, y: int): bool =
    (x >= 0 and x < X_WIDTH) and (y >= 0 and y < Y_HEIGHT)

  pure def packFinger(id: int, active: bool, isDown: bool, x: int, y: int, p: int, valid: bool): FingerState = {
    val idU8 = maskU8(id)
    val downBit = boolBit(isDown)
    val xU16 = maskU16(x)
    val yU16 = maskU16(y)
    val pU16 = maskU16(p)
    val validBit = boolBit(valid)

    val idShift = 0
    val downShift = 8
    val xShift = 0
    val yShift = if (MODE == "pack_shift_clobber") 17 else 16
    val pShift = 32
    val validShift = 48

    val allShiftsValid = and {
      shiftBoundsOk(idShift, 8, EVT_ID_BITS),
      shiftBoundsOk(downShift, 1, EVT_ID_BITS),
      shiftBoundsOk(xShift, 16, VALU64_BITS),
      shiftBoundsOk(yShift, 16, VALU64_BITS),
      shiftBoundsOk(pShift, 16, VALU64_BITS),
      shiftBoundsOk(validShift, 1, VALU64_BITS),
      (idShift + 8) <= downShift,
      (xShift + 16) <= yShift,
      (yShift + 16) <= pShift,
      (pShift + 16) <= validShift,
    }

    val widthFit = and {
      id >= 0 and id < U8_MOD,
      x >= 0 and x < U16_MOD,
      y >= 0 and y < U16_MOD,
      p >= 0 and p < U16_MOD,
    }

    // Modeling missing (uint16_t) cast before (y << 16): negative or bit-15-set values
    // trigger signed-shift UB and sign-extend 0xFFFF into upper lanes valu64W2/W3.
    val yShiftSignedUb = (MODE == "signed_shift_y") and (y < 0 or y >= I16_SIGN_BIT)
    val xNegSignExt = (MODE == "signed_shift_y") and (x < 0)
    val signExtW1 = if (xNegSignExt) 65535 else 0
    val signExtUpper = if (xNegSignExt or yShiftSignedUb) 65535 else 0

    val w1Raw = if (yShift == 16) yU16 else maskU16(yU16 * 2)
    val w1Packed = if (signExtW1 != 0) 65535 else w1Raw
    val w2Packed = if (signExtUpper != 0) 65535 else pU16
    val w3Packed = if (signExtUpper != 0) 65535 else validBit

    {
      id: id,
      active: active,
      pairedDown: isDown,
      x: x,
      y: y,
      pressure: p,
      xyValid: valid,
      packed: {
        idWord: idU8 + downBit * U8_MOD,
        valu64W0: xU16,
        valu64W1: w1Packed,
        valu64W2: w2Packed,
        valu64W3: w3Packed,
        boundsOk: allShiftsValid and widthFit,
        signUb: yShiftSignedUb or xNegSignExt,
      },
    }
  }

  pure def unpackFinger(f: FingerState): UnpackedTouchEvt = {
    val pk = f.packed
    {
      id: pk.idWord % U8_MOD,
      isDown: ((pk.idWord / U8_MOD) % U8_MOD) != 0,
      x: pk.valu64W0 % U16_MOD,
      y: pk.valu64W1 % U16_MOD,
      pressure: pk.valu64W2 % U16_MOD,
      xyValid: (pk.valu64W3 % 2) != 0,
    }
  }

  pure def clearFinger(id: int): FingerState =
    packFinger(id, false, false, 0, 0, 0, false)

  action init = all {
    connected' = false,
    fingers' = FINGER_IDS.mapBy(id => clearFinger(id)),
    lastEvt' = CLEAR_EVT,
  }

  action actConnect = all {
    not(connected),
    connected' = true,
    fingers' = fingers,
    lastEvt' = CLEAR_EVT,
  }

  action actFingerDown = all {
    connected,
    nondet id = oneOf(FINGER_IDS)
    val f = fingers.get(id)
    val xPool = if (MODE == "oob_coord_accept") X_ALL else X_VALID
    val yPool =
      if (MODE == "oob_coord_accept") Y_ALL
      else if (MODE == "signed_shift_y") Set(0, 1, 32768)
      else Y_VALID
    nondet x = oneOf(xPool)
    nondet y = oneOf(yPool)
    nondet p = oneOf(PRESSURES_ACTIVE)
    all {
      not(f.active),
      fingers' = fingers.set(id, packFinger(id, true, true, x, y, p, true)),
      connected' = true,
      lastEvt' = {
        emitted: true,
        kind: "DOWN",
        id: id,
        isDown: true,
        x: x,
        y: y,
        pressure: p,
        xyValid: true,
      },
    }
  }

  action actFingerMove = all {
    connected,
    nondet id = oneOf(FINGER_IDS)
    val f = fingers.get(id)
    nondet x = oneOf(X_VALID)
    nondet y = oneOf(Y_VALID)
    nondet p = oneOf(PRESSURES_ACTIVE)
    val allowOrphan = (MODE == "orphan_move_down") and not(f.active)
    val nextPaired = if (allowOrphan) f.pairedDown else true
    all {
      f.active or allowOrphan,
      fingers' = fingers.set(id, packFinger(id, true, nextPaired, x, y, p, true)),
      connected' = true,
      lastEvt' = {
        emitted: true,
        kind: "MOVE",
        id: id,
        isDown: true,
        x: x,
        y: y,
        pressure: p,
        xyValid: true,
      },
    }
  }

  action actFingerUp = all {
    connected,
    nondet id = oneOf(FINGER_IDS)
    val f = fingers.get(id)
    val nextActive = MODE == "stale_down_on_up"
    all {
      f.active,
      fingers' = fingers.set(id, packFinger(id, nextActive, false, f.x, f.y, 0, true)),
      connected' = true,
      lastEvt' = {
        emitted: true,
        kind: "UP",
        id: id,
        isDown: false,
        x: f.x,
        y: f.y,
        pressure: 0,
        xyValid: true,
      },
    }
  }

  action actDisconnectReset = all {
    connected,
    connected' = false,
    fingers' =
      if (MODE == "stale_down_on_up")
        fingers
      else
        FINGER_IDS.mapBy(id => clearFinger(id)),
    lastEvt' = CLEAR_EVT,
  }

  action step = any {
    actConnect,
    actFingerDown,
    actFingerMove,
    actFingerUp,
    actDisconnectReset,
  }

  val invFingerBounds =
    FINGER_IDS.forall(id =>
      val f = fingers.get(id)
      and {
        f.active implies and {
          coordValid(f.x, f.y),
          f.pressure >= 1 and f.pressure <= MAX_PRESSURE,
          f.xyValid,
          f.pairedDown,
        },
        not(f.active) implies (f.pressure == 0 and not(f.pairedDown)),
      }
    )

  val invDisconnectedClear =
    not(connected) implies FINGER_IDS.forall(id =>
      val f = fingers.get(id)
      not(f.active) and not(f.pairedDown) and f.pressure == 0
    )

  val invPackingSymmetry =
    FINGER_IDS.forall(id =>
      val f = fingers.get(id)
      val u = unpackFinger(f)
      and {
        f.packed.boundsOk,
        not(f.packed.signUb),
        u.id == f.id,
        u.isDown == f.pairedDown,
        u.x == f.x,
        u.y == f.y,
        u.pressure == f.pressure,
        u.xyValid == f.xyValid,
      }
    )

  val invEventPairing =
    lastEvt.emitted implies and {
      lastEvt.id.in(FINGER_IDS),
      (lastEvt.kind == "DOWN") implies and {
        lastEvt.isDown,
        coordValid(lastEvt.x, lastEvt.y),
        lastEvt.pressure >= 1 and lastEvt.pressure <= MAX_PRESSURE,
        fingers.get(lastEvt.id).active,
        fingers.get(lastEvt.id).pairedDown,
      },
      (lastEvt.kind == "MOVE") implies and {
        lastEvt.isDown,
        coordValid(lastEvt.x, lastEvt.y),
        lastEvt.pressure >= 1 and lastEvt.pressure <= MAX_PRESSURE,
        fingers.get(lastEvt.id).active,
        fingers.get(lastEvt.id).pairedDown,
      },
      (lastEvt.kind == "UP") implies and {
        not(lastEvt.isDown),
        lastEvt.pressure == 0,
        not(fingers.get(lastEvt.id).active),
        not(fingers.get(lastEvt.id).pairedDown),
      },
    }

  val invSafety =
    invFingerBounds and invDisconnectedClear and invPackingSymmetry and invEventPairing
}

module vsf_input_touchscreen {
  import vsf_input_touchscreen_core(
    NUM_FINGERS = 2,
    X_WIDTH = 3,
    Y_HEIGHT = 2,
    MAX_PRESSURE = 2,
    MODE = "contract"
  ).*
}

module vsf_input_touchscreen_m_stale_down_on_up {
  import vsf_input_touchscreen_core(
    NUM_FINGERS = 2,
    X_WIDTH = 3,
    Y_HEIGHT = 2,
    MAX_PRESSURE = 2,
    MODE = "stale_down_on_up"
  ).*
}

module vsf_input_touchscreen_m_oob_coord_accept {
  import vsf_input_touchscreen_core(
    NUM_FINGERS = 2,
    X_WIDTH = 3,
    Y_HEIGHT = 2,
    MAX_PRESSURE = 2,
    MODE = "oob_coord_accept"
  ).*
}

module vsf_input_touchscreen_m_orphan_move_down {
  import vsf_input_touchscreen_core(
    NUM_FINGERS = 2,
    X_WIDTH = 3,
    Y_HEIGHT = 2,
    MAX_PRESSURE = 2,
    MODE = "orphan_move_down"
  ).*
}

module vsf_input_touchscreen_m_pack_shift_clobber {
  import vsf_input_touchscreen_core(
    NUM_FINGERS = 2,
    X_WIDTH = 3,
    Y_HEIGHT = 2,
    MAX_PRESSURE = 2,
    MODE = "pack_shift_clobber"
  ).*
}

module vsf_input_touchscreen_m_signed_shift_y {
  import vsf_input_touchscreen_core(
    NUM_FINGERS = 2,
    X_WIDTH = 3,
    Y_HEIGHT = 2,
    MAX_PRESSURE = 2,
    MODE = "signed_shift_y"
  ).*
}
