// @quint-json {"repo": "vsf", "suite": "component", "entries": [{"id": "vsf_input_gamepad_safety", "main": "vsf_input_gamepad", "expect": "pass", "invariants": ["Safety"], "source": "VSF spec vsf_input_gamepad"}, {"id": "vsf_input_gamepad_witness_two_changed", "main": "vsf_input_gamepad", "expect": "violation", "invariants": ["noWitnessTwoChanged"], "source": "VSF spec vsf_input_gamepad"}, {"id": "vsf_input_gamepad_witness_identical", "main": "vsf_input_gamepad", "expect": "violation", "invariants": ["noWitnessIdenticalReports"], "source": "VSF spec vsf_input_gamepad"}, {"id": "vsf_input_gamepad_m_drop_changed_field", "main": "vsf_input_gamepad_m_drop_changed_field", "expect": "violation", "invariants": ["invFieldCoverage"], "source": "VSF spec vsf_input_gamepad"}, {"id": "vsf_input_gamepad_m_early_dummy", "main": "vsf_input_gamepad_m_early_dummy", "expect": "violation", "invariants": ["invBatchOrder"], "source": "VSF spec vsf_input_gamepad"}]}
module vsf_input_gamepad_core {
  const NUM_FIELDS: int
  const MAX_VAL: int
  const MAX_BATCHES: int
  const MODE: str

  type GamepadEvent = {
    id: int,
    pre: int,
    cur: int,
  }

  pure val GAMEPAD_ID_DUMMY: int = 0
  pure val FIELD_IDS: Set[int] = 1.to(NUM_FIELDS)
  pure val VALS: Set[int] = 0.to(MAX_VAL)
  pure val REPORTS: Set[int -> int] = FIELD_IDS.setOfMaps(VALS)
  pure val ZERO_REPORT: int -> int = FIELD_IDS.mapBy(_ => 0)

  var phase: str
  var batchCount: int
  var preReport: int -> int
  var curReport: int -> int
  var cursor: int
  var eventSent: bool
  var dummySent: bool
  var emitted: List[GamepadEvent]

  pure def changedIds(pre: int -> int, cur: int -> int): Set[int] =
    FIELD_IDS.filter(id => cur.get(id) != pre.get(id))

  pure def unchangedIds(pre: int -> int, cur: int -> int): Set[int] =
    FIELD_IDS.filter(id => cur.get(id) == pre.get(id))

  pure def fieldEvents(evts: List[GamepadEvent]): List[GamepadEvent] =
    evts.select(e => e.id != GAMEPAD_ID_DUMMY)

  pure def dummyEvents(evts: List[GamepadEvent]): List[GamepadEvent] =
    evts.select(e => e.id == GAMEPAD_ID_DUMMY)

  pure def fieldEventIdSet(evts: List[GamepadEvent]): Set[int] =
    fieldEvents(evts).foldl(Set(), (acc, e) => acc.union(Set(e.id)))

  action init = all {
    phase' = "idle",
    batchCount' = 0,
    preReport' = ZERO_REPORT,
    curReport' = ZERO_REPORT,
    cursor' = 0,
    eventSent' = false,
    dummySent' = false,
    emitted' = [],
  }

  action actStartBatch = all {
    phase == "idle",
    batchCount < MAX_BATCHES,
    nondet pre = oneOf(REPORTS)
    nondet cur = oneOf(REPORTS)
    all {
      phase' = "scanning",
      batchCount' = batchCount + 1,
      preReport' = pre,
      curReport' = cur,
      cursor' = NUM_FIELDS,
      eventSent' = false,
      dummySent' = false,
      emitted' = [],
    }
  }

  action actScanField = all {
    phase == "scanning",
    cursor > 0,
    val idx = cursor
    val preVal = preReport.get(idx)
    val curVal = curReport.get(idx)
    val changed = curVal != preVal
    val dropField = MODE == "drop_changed_field" and idx == 1
    val emitField = changed and not(dropField)
    val evt = { id: idx, pre: preVal, cur: curVal }
    val dummyEvt = { id: GAMEPAD_ID_DUMMY, pre: preVal, cur: curVal }
    val sendEarlyDummy = MODE == "early_dummy" and emitField and not(dummySent)
    val nextEmitted =
      if (emitField)
        (if (sendEarlyDummy) emitted.append(evt).append(dummyEvt) else emitted.append(evt))
      else
        emitted
    all {
      phase' = "scanning",
      batchCount' = batchCount,
      preReport' = preReport,
      curReport' = curReport,
      cursor' = cursor - 1,
      eventSent' = (eventSent or emitField),
      dummySent' = (dummySent or sendEarlyDummy),
      emitted' = nextEmitted,
    }
  }

  action actFinishBatch = all {
    phase == "scanning",
    cursor == 0,
    val needDummy = eventSent and not(dummySent)
    val dummyEvt = { id: GAMEPAD_ID_DUMMY, pre: 0, cur: 0 }
    all {
      phase' = "done",
      batchCount' = batchCount,
      preReport' = preReport,
      curReport' = curReport,
      cursor' = 0,
      eventSent' = eventSent,
      dummySent' = (dummySent or needDummy),
      emitted' = if (needDummy) emitted.append(dummyEvt) else emitted,
    }
  }

  action actResetIdle = all {
    phase == "done",
    batchCount < MAX_BATCHES,
    phase' = "idle",
    batchCount' = batchCount,
    preReport' = ZERO_REPORT,
    curReport' = ZERO_REPORT,
    cursor' = 0,
    eventSent' = false,
    dummySent' = false,
    emitted' = [],
  }

  action actStutter = all {
    phase == "done",
    batchCount == MAX_BATCHES,
    phase' = phase,
    batchCount' = batchCount,
    preReport' = preReport,
    curReport' = curReport,
    cursor' = cursor,
    eventSent' = eventSent,
    dummySent' = dummySent,
    emitted' = emitted,
  }

  action step = any {
    actStartBatch,
    actScanField,
    actFinishBatch,
    actResetIdle,
    actStutter,
  }

  val invFieldValuesValid =
    fieldEvents(emitted).indices().forall(i => {
      val e = fieldEvents(emitted)[i]
      and {
        e.id.in(changedIds(preReport, curReport)),
        e.pre == preReport.get(e.id),
        e.cur == curReport.get(e.id),
      }
    })

  val invFieldUnique =
    fieldEvents(emitted).length() == fieldEventIdSet(emitted).size()

  val invFieldComplete =
    (phase == "done") implies and {
      fieldEventIdSet(emitted) == changedIds(preReport, curReport),
      fieldEventIdSet(emitted).intersect(unchangedIds(preReport, curReport)) == Set(),
    }

  val invFieldCoverage =
    invFieldValuesValid and invFieldUnique and invFieldComplete

  val invDummyOnlyAfterScan =
    (phase != "done") implies (dummyEvents(emitted).length() == 0)

  val invDummyCountAndPosition =
    (phase == "done") implies (
      if (changedIds(preReport, curReport) != Set())
        and {
          dummyEvents(emitted).length() == 1,
          emitted.length() >= 2,
          emitted[emitted.length() - 1].id == GAMEPAD_ID_DUMMY,
        }
      else
        and {
          dummyEvents(emitted).length() == 0,
          emitted.length() == 0,
        }
    )

  val invBatchOrder =
    invDummyOnlyAfterScan and invDummyCountAndPosition

  val Safety =
    invFieldCoverage and invBatchOrder

  val witnessTwoChanged =
    phase == "done" and changedIds(preReport, curReport).size() >= 2

  val noWitnessTwoChanged =
    not(witnessTwoChanged)

  val witnessIdenticalReports =
    phase == "done" and changedIds(preReport, curReport).size() == 0

  val noWitnessIdenticalReports =
    not(witnessIdenticalReports)
}

module vsf_input_gamepad {
  import vsf_input_gamepad_core(
    NUM_FIELDS = 3,
    MAX_VAL = 2,
    MAX_BATCHES = 1,
    MODE = "fixed"
  ).*
}

module vsf_input_gamepad_m_drop_changed_field {
  import vsf_input_gamepad_core(
    NUM_FIELDS = 3,
    MAX_VAL = 2,
    MAX_BATCHES = 1,
    MODE = "drop_changed_field"
  ).*
}

module vsf_input_gamepad_m_early_dummy {
  import vsf_input_gamepad_core(
    NUM_FIELDS = 3,
    MAX_VAL = 2,
    MAX_BATCHES = 1,
    MODE = "early_dummy"
  ).*
}
