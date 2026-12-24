// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_input_touchscreen_inv", "main": "vsf_input_touchscreen", "expect": "pass", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_stale_down_on_up", "main": "vsf_input_touchscreen_m_stale_down_on_up", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_oob_coord_accept", "main": "vsf_input_touchscreen_m_oob_coord_accept", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}, {"id": "vsf_input_touchscreen_m_orphan_move_down", "main": "vsf_input_touchscreen_m_orphan_move_down", "expect": "violation", "init": "init", "step": "step", "invariants": ["invSafety"], "backend": "tlc", "source": "source/component/input/protocol/vsf_input_touchscreen.h", "smoke": true}]}
module vsf_input_touchscreen_core {
  const NUM_FINGERS: int
  const X_WIDTH: int
  const Y_HEIGHT: int
  const MAX_PRESSURE: int
  const MODE: str

  type FingerState = {
    active: bool,
    pairedDown: bool,
    x: int,
    y: int,
    pressure: int,
    xyValid: bool,
    packedX: int,
    packedY: int,
    packedP: int,
    packedValid: bool,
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

  pure val CLEAR_FINGER: FingerState = {
    active: false,
    pairedDown: false,
    x: 0,
    y: 0,
    pressure: 0,
    xyValid: false,
    packedX: 0,
    packedY: 0,
    packedP: 0,
    packedValid: false,
  }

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

  pure def packFinger(active: bool, pairedDown: bool, x: int, y: int, p: int, valid: bool): FingerState = {
    active: active,
    pairedDown: pairedDown,
    x: x,
    y: y,
    pressure: p,
    xyValid: valid,
    packedX: x,
    packedY: y,
    packedP: p,
    packedValid: valid,
  }

  action init = all {
    connected' = false,
    fingers' = FINGER_IDS.mapBy(_ => CLEAR_FINGER),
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
    val yPool = if (MODE == "oob_coord_accept") Y_ALL else Y_VALID
    nondet x = oneOf(xPool)
    nondet y = oneOf(yPool)
    nondet p = oneOf(PRESSURES_ACTIVE)
    all {
      not(f.active),
      fingers' = fingers.set(id, packFinger(true, true, x, y, p, true)),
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
      fingers' = fingers.set(id, packFinger(true, nextPaired, x, y, p, true)),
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
      fingers' = fingers.set(id, packFinger(nextActive, false, f.x, f.y, 0, true)),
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
        FINGER_IDS.mapBy(_ => CLEAR_FINGER),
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
      f.packedX == f.x and f.packedY == f.y and f.packedP == f.pressure and f.packedValid == f.xyValid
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
