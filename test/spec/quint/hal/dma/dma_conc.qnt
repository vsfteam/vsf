// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_dma_conc_fixed", "main": "dma_conc_fixed", "expect": "pass", "invariants": ["invAllConc"], "source": "verification_records.md 记录 8", "smoke": true}, {"id": "hal_dma_conc_current", "main": "dma_conc_current_unprot", "expect": "violation", "invariants": ["invAllConc"], "source": "verification_records.md 记录 8"}]}
module dma_conc_core {
  // DMA 通道申请/释放并发模型(保护区拆分 + 单核三优先级上下文)
  // 对应 source/hal/driver/common/dma/dma_common.c(纯分发, 零 vsf_protect)与
  // vsf_template_dma.h(未规定 channel_acquire/release 的调用上下文安全性)。
  // 参考实现: Artery/AT32F402_405/common/dma/dma.c:133-141 用 vsf_protect_int()
  // 保护 channel_mask 的查空闲+置位 —— 即 "fixed" 模式。
  // "current_unprot" 模式拆开 check-then-set: LOW 读空闲通道后被 HIGH 抢占,
  // 恢复后仍按陈旧结果置位并写回 hint->channel, 复现双重分配。

  const MODE: str   // "fixed"(保护区原子 check+set) | "current_unprot"(无保护拆分)

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  var lowPc: str            // "idle" | "acq_p2"
  var lowPick: int          // LOW 在 check 阶段读到的候选通道
  var highPc: str

  var lowHolds0: bool
  var lowHolds1: bool
  var highHolds0: bool
  var highHolds1: bool

  var hwRun0: bool
  var hwRun1: bool

  var doubleAlloc: bool     // 两上下文同时持有同一通道
  var orphanRun: bool       // 在途传输的通道已无拥有者(release 竞态)

  var witConcAcq: bool      // 见证: HIGH 抢占 LOW 申请中段可达
  var witDualHold: bool     // 见证: 两通道被同时分别持有可达
  var witRelAcq: bool       // 见证: release 后同通道可再分配可达

  def canLowRun: bool = (highPc == "idle")

  action init = all {
    lowPc' = "idle", lowPick' = -1,
    highPc' = "idle",
    lowHolds0' = false, lowHolds1' = false,
    highHolds0' = false, highHolds1' = false,
    hwRun0' = false, hwRun1' = false,
    doubleAlloc' = false,
    orphanRun' = false,
    witConcAcq' = false, witDualHold' = false, witRelAcq' = false,
  }

  // [AT32 dma.c:133-137] LOW acquire 阶段 1: 读空闲通道(check)
  // fixed 模式下与阶段 2 同在 vsf_protect_int() 内, 无抢占窗口, P1 直接消失
  action lowAcqP1 = {
    nondet pick = oneOf(Set(0, 1))
    all {
      canLowRun, lowPc == "idle",
      MODE == "current_unprot",
      lowPc' = "acq_p2",
      lowPick' = pick,
      highPc' = highPc,
      lowHolds0' = lowHolds0, lowHolds1' = lowHolds1,
      highHolds0' = highHolds0, highHolds1' = highHolds1,
      hwRun0' = hwRun0, hwRun1' = hwRun1,
      doubleAlloc' = doubleAlloc, orphanRun' = orphanRun,
      witConcAcq' = witConcAcq, witDualHold' = witDualHold, witRelAcq' = witRelAcq,
    }
  }

  // [AT32 dma.c:139-141] LOW acquire 阶段 2: 置位并写回 hint(fixed 下与 P1 原子)
  // current_unprot: 按陈旧 check 结果无条件置位(位图 OR 不报错, 双方各认各的)
  action lowAcqP2 = {
    val c = lowPick
    val staleTaken = (if (c == 0) highHolds0 else highHolds1)
    val dbl = staleTaken
    all {
      lowPc == "acq_p2",
      lowPc' = "idle",
      lowPick' = lowPick,
      lowHolds0' = if (c == 0) true else lowHolds0,
      lowHolds1' = if (c == 1) true else lowHolds1,
      highHolds0' = highHolds0, highHolds1' = highHolds1,
      hwRun0' = hwRun0, hwRun1' = hwRun1,
      doubleAlloc' = (doubleAlloc or dbl),
      orphanRun' = orphanRun,
      witConcAcq' = true,
      witDualHold' = witDualHold, witRelAcq' = witRelAcq,
      highPc' = highPc,
    }
  }

  // fixed 模式原子 acquire: check+set 一次完成, 不可能按陈旧结果置位
  action lowAcqAtomic = {
    nondet pick = oneOf(Set(0, 1))
    val free = not(if (pick == 0) (lowHolds0 or highHolds0) else (lowHolds1 or highHolds1))
    all {
      canLowRun, lowPc == "idle",
      MODE == "fixed",
      free,
      lowPc' = "idle", lowPick' = pick,
      lowHolds0' = if (pick == 0) true else lowHolds0,
      lowHolds1' = if (pick == 1) true else lowHolds1,
      highHolds0' = highHolds0, highHolds1' = highHolds1,
      hwRun0' = hwRun0, hwRun1' = hwRun1,
      doubleAlloc' = doubleAlloc, orphanRun' = orphanRun,
      witConcAcq' = witConcAcq, witDualHold' = witDualHold, witRelAcq' = witRelAcq,
      highPc' = highPc,
    }
  }

  // [AT32 dma.c:157-161] LOW release: 原子清位并停通道硬件
  action lowRelease(c: int): bool = {
    val mine = (if (c == 0) lowHolds0 else lowHolds1)
    all {
      canLowRun, lowPc == "idle",
      mine,
      lowHolds0' = if (c == 0) false else lowHolds0,
      lowHolds1' = if (c == 1) false else lowHolds1,
      highHolds0' = highHolds0, highHolds1' = highHolds1,
      hwRun0' = if (c == 0) false else hwRun0,
      hwRun1' = if (c == 1) false else hwRun1,
      orphanRun' = (orphanRun or (if (c == 0) (hwRun0 and highHolds0) else (hwRun1 and highHolds1))),
      doubleAlloc' = doubleAlloc,
      witRelAcq' = true,
      witConcAcq' = witConcAcq, witDualHold' = witDualHold,
      lowPc' = "idle", lowPick' = lowPick, highPc' = highPc,
    }
  }

  // HIGH acquire(可抢占保护区外的 LOW); HIGH 为最高 EDA, 单步原子
  action highAcquire = {
    nondet pick = oneOf(Set(0, 1))
    val held = (if (pick == 0) (lowHolds0 or highHolds0) else (lowHolds1 or highHolds1))
    val grantOk = (MODE == "fixed") or true
    all {
      highPc == "idle",
      grantOk or not(held),
      // fixed: 只在无人持有时授予; current: HIGH 同样按可能陈旧的位图授予
      (MODE == "fixed") implies not(held),
      highPc' = "idle",
      lowPc' = lowPc, lowPick' = lowPick,
      lowHolds0' = lowHolds0, lowHolds1' = lowHolds1,
      highHolds0' = if (pick == 0) true else highHolds0,
      highHolds1' = if (pick == 1) true else highHolds1,
      hwRun0' = hwRun0, hwRun1' = hwRun1,
      doubleAlloc' = (doubleAlloc or ((pick == 0 and lowHolds0) or (pick == 1 and lowHolds1))),
      orphanRun' = orphanRun,
      witConcAcq' = (witConcAcq or lowPc == "acq_p2"),
      witDualHold' = witDualHold, witRelAcq' = witRelAcq,
    }
  }

  action highRelease(c: int): bool = {
    val mine = (if (c == 0) highHolds0 else highHolds1)
    all {
      highPc == "idle",
      mine,
      lowHolds0' = lowHolds0, lowHolds1' = lowHolds1,
      highHolds0' = if (c == 0) false else highHolds0,
      highHolds1' = if (c == 1) false else highHolds1,
      hwRun0' = if (c == 0) false else hwRun0,
      hwRun1' = if (c == 1) false else hwRun1,
      orphanRun' = (orphanRun or (if (c == 0) (hwRun0 and lowHolds0) else (hwRun1 and lowHolds1))),
      doubleAlloc' = doubleAlloc,
      witRelAcq' = true,
      witConcAcq' = witConcAcq, witDualHold' = witDualHold,
      lowPc' = lowPc, lowPick' = lowPick, highPc' = "idle",
    }
  }

  // 在已持有通道上 start 传输
  action highStart(c: int): bool = {
    val mine = (if (c == 0) highHolds0 else highHolds1)
    all {
      highPc == "idle",
      mine,
      lowPc' = lowPc, lowPick' = lowPick, highPc' = "idle",
      lowHolds0' = lowHolds0, lowHolds1' = lowHolds1,
      highHolds0' = highHolds0, highHolds1' = highHolds1,
      hwRun0' = if (c == 0) true else hwRun0,
      hwRun1' = if (c == 1) true else hwRun1,
      doubleAlloc' = doubleAlloc, orphanRun' = orphanRun,
      witConcAcq' = witConcAcq,
      witDualHold' = (witDualHold or (lowHolds0 and highHolds1) or (lowHolds1 and highHolds0) or (hwRun0 and hwRun1) or (hwRun0 and highHolds1) or (hwRun1 and highHolds0)),
      witRelAcq' = witRelAcq,
    }
  }

  action step = any {
    lowAcqP1,
    lowAcqP2,
    lowAcqAtomic,
    lowRelease(0),
    lowRelease(1),
    highAcquire,
    highRelease(0),
    highRelease(1),
    highStart(0),
    highStart(1),
  }

  // [ALLOC-1] 双重分配: 任一通道不得被两个上下文同时持有
  invariant invNoDoubleAlloc = not(doubleAlloc)
  // [ALLOC-2] 在途传输必须有拥有者(release 竞态不得遗留孤儿传输)
  invariant invNoOrphanRun =
    (hwRun0 implies (lowHolds0 or highHolds0))
    and (hwRun1 implies (lowHolds1 or highHolds1))
    and not(orphanRun)
  // [ALLOC-ALL] 并发全性质合取
  invariant invAllConc =
    invNoDoubleAlloc
    and invNoOrphanRun

  // [WIT-1] HIGH 抢占 LOW 申请中段可达
  invariant noWitConcAcq = not(witConcAcq)
  // [WIT-2] 两通道被同时分别持有可达
  invariant noWitDualHold = not(witDualHold)
  // [WIT-3] release 后通道可再分配可达
  invariant noWitRelAcq = not(witRelAcq)
}

module dma_conc_fixed {
  import dma_conc_core(MODE = "fixed").*
}

module dma_conc_current_unprot {
  import dma_conc_core(MODE = "current_unprot").*
}
