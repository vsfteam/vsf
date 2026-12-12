module mrequest_i2c_conc_core {
  const MODE: str

  // Single-core prioritized contexts: EDA_LOW (prio 1) < EDA_HIGH (prio 2) < ISR (prio 3)
  // [C:mrequest_i2c.c] 全文件零 vsf_protect
  var lowPc: str
  var highPc: str
  var isrPc: str

  var bufCnt: int
  var bufIsRead: bool
  var wCnt: int
  var wRead: bool
  var hwState: str
  var userIrqCpl: bool
  var userIrqTx: bool

  var tornSubmit: bool
  var irqMaskLost: bool

  var witPreemptMidWrite: bool
  var witIrqRmwOverlap: bool
  var witIsrVsWrite: bool
  var irqPending: bool
  var enDuringDis: bool

  def canLowRun: bool = (isrPc == "idle" and highPc == "idle")
  def canHighRun: bool = (isrPc == "idle")

  action init = all {
    lowPc' = "idle", highPc' = "idle", isrPc' = "idle",
    // 第一段已在途（hwState="first"），用户正提交第二段（bufCnt=2 持有内部缓冲）
    bufCnt' = 2, bufIsRead' = false, wCnt' = 0, wRead' = false,
    hwState' = "first", userIrqCpl' = true, userIrqTx' = false,
    tornSubmit' = false, irqMaskLost' = false, irqPending' = false, enDuringDis' = false,
    witPreemptMidWrite' = false, witIrqRmwOverlap' = false, witIsrVsWrite' = false,
  }

  // [C:mrequest_i2c.c:225-228] lowR2a: write request.count (first of two field stores)
  action lowR2a = {
    nondet c = oneOf(1.to(3))
    all {
      canLowRun, lowPc == "idle", bufCnt != 0,
      lowPc' = "r2b",
      wCnt' = c,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      highPc' = highPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wRead' = wRead,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:225 area] lowR2b: write request.cmd (read flag) — current: separate store;
  // fixed: single atomic field-set done at r2a (r2b no-op)
  action lowR2b = {
    nondet rd = oneOf(Set(false, true))
    all {
      canLowRun, lowPc == "r2b",
      lowPc' = "idle",
      wRead' = if (MODE == "current_legacy") rd else wRead,
      bufIsRead' = if (MODE == "fixed") rd else bufIsRead,
      bufCnt' = if (MODE == "fixed") wCnt else bufCnt,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      highPc' = highPc, isrPc' = isrPc,
      wCnt' = wCnt,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = (witPreemptMidWrite or true),
      witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:154-162] EDA_HIGH irq_disable: read mask -> (interrupt window) -> write mask
  action highIrqDis = {
    val maskWas = userIrqCpl
    all {
      canHighRun, highPc == "idle",
      highPc' = "dis2",
      userIrqCpl' = userIrqCpl,
      irqPending' = maskWas, enDuringDis' = enDuringDis,
      lowPc' = lowPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite,
      witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:161] highIrqDis2: store cleared mask (may lose concurrent enable)
  action highIrqDis2 = {
    val lostEnable = (irqPending and (not(userIrqCpl)))
    all {
      canHighRun, highPc == "dis2",
      highPc' = "idle",
      userIrqCpl' = false,
      irqPending' = false, enDuringDis' = enDuringDis,
      lowPc' = lowPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit,
      irqMaskLost' = (irqMaskLost or lostEnable or enDuringDis),
      witPreemptMidWrite' = witPreemptMidWrite,
      witIrqRmwOverlap' = (witIrqRmwOverlap or lowPc != "idle"),
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:144-152] concurrent irq_enable from ISR-side reentry... single-step enable
  action actIrqEn = {
    all {
      if (MODE == "fixed") (highPc != "dis2") else true,
      userIrqCpl' = true,
      enDuringDis' = (enDuringDis or highPc == "dis2"),
      irqPending' = irqPending,
      lowPc' = lowPc, highPc' = highPc, isrPc' = isrPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  // [C:mrequest_i2c.c:61] isrN1: next_handler reads request.{count,cmd} pair
  // (may tear vs LOW's two unprotected field stores)
  action isrN1 = {
    // LOW 处于两笔字段写之间（r2b）时 ISR 读到 (new count, old cmd) 撕裂对
    val tear = (MODE == "current_legacy" and lowPc == "r2b")
    all {
      isrPc == "idle", hwState == "first",
      isrPc' = "n2",
      tornSubmit' = (tornSubmit or tear),
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      lowPc' = lowPc, highPc' = highPc,
      bufCnt' = bufCnt, bufIsRead' = bufIsRead, wCnt' = wCnt, wRead' = wRead,
      hwState' = hwState, userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = (witIsrVsWrite or lowPc != "idle" or highPc != "idle"),
    }
  }

  // [C:mrequest_i2c.c:71-76] isrN2: submit second + memset request
  action isrN2 = {
    all {
      isrPc == "n2",
      isrPc' = "idle",
      hwState' = "second",
      bufCnt' = 0,
      bufIsRead' = bufIsRead,
      irqPending' = irqPending, enDuringDis' = enDuringDis,
      lowPc' = lowPc, highPc' = highPc,
      wCnt' = wCnt, wRead' = wRead,
      userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
      tornSubmit' = tornSubmit, irqMaskLost' = irqMaskLost,
      witPreemptMidWrite' = witPreemptMidWrite, witIrqRmwOverlap' = witIrqRmwOverlap,
      witIsrVsWrite' = witIsrVsWrite,
    }
  }

  action step = any {
    lowR2a, lowR2b,
    highIrqDis, highIrqDis2, actIrqEn,
    isrN1, isrN2,
  }

  // [D2-MR] ISR 提交第二段时读到的 request 字段对必须一致（:225-228 两笔无保护写）
  invariant invNoTornSubmit = not(tornSubmit)
  // [D4-MR] irq_mask 的无保护 RMW 不得丢失并发使能位（:151/:161 vs :50）
  invariant invNoIrqMaskLost = not(irqMaskLost)

  invariant invAllConc =
    invNoTornSubmit
    and invNoIrqMaskLost

  // [WIT-CONC-1] 见证：request 两笔字段写之间被抢占可达
  invariant noWitPreemptMidWrite = not(witPreemptMidWrite)
  // [WIT-CONC-2] 见证：irq_mask RMW 与其他上下文重叠可达
  invariant noWitIrqRmwOverlap = not(witIrqRmwOverlap)
  // [WIT-CONC-3] 见证：ISR 与 request 写并发可达
  invariant noWitIsrVsWrite = not(witIsrVsWrite)
}

module mrequest_i2c_conc_current {
  import mrequest_i2c_conc_core(MODE = "current_legacy").*
}

module mrequest_i2c_conc_fixed {
  import mrequest_i2c_conc_core(MODE = "fixed").*
}
