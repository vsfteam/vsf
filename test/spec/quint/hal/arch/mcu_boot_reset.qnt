// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mcu_boot_reset_contract", "main": "mcu_boot_reset", "expect": "pass", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset"}, {"id": "hal_mcu_boot_reset_mut1_no_clear_reset_flags", "main": "mcu_boot_reset_mut1_no_clear_reset_flags", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut1: no clear reset flags)"}, {"id": "hal_mcu_boot_reset_mut2_por_trusts_garbage_noinit", "main": "mcu_boot_reset_mut2_por_trusts_garbage_noinit", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut2: POR trusts garbage noinit)"}, {"id": "hal_mcu_boot_reset_mut3_persist_not_consumed", "main": "mcu_boot_reset_mut3_persist_not_consumed", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut3: persist not consumed)"}, {"id": "hal_mcu_boot_reset_mut4_jump_with_systick_on", "main": "mcu_boot_reset_mut4_jump_with_systick_on", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut4: jump with SysTick on)"}, {"id": "hal_mcu_boot_reset_mut5_pll_before_flash_wait", "main": "mcu_boot_reset_mut5_pll_before_flash_wait", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut5: PLL before Flash WS)"}, {"id": "hal_mcu_boot_reset_mut6_no_i2c_bus_recover", "main": "mcu_boot_reset_mut6_no_i2c_bus_recover", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut6: no I2C bus recover)"}, {"id": "hal_mcu_boot_reset_mut7_orphan_dma_after_sw_reset", "main": "mcu_boot_reset_mut7_orphan_dma_after_sw_reset", "expect": "violation", "invariants": ["invContract"], "source": "HAL arch spec mcu_boot_reset (mut7: orphan DMA after SW reset)"}, {"id": "hal_mcu_boot_reset_wit_composite_reset", "main": "mcu_boot_reset", "expect": "violation", "invariants": ["noWitCompositeReset"], "source": "HAL arch spec mcu_boot_reset (witness: POR->READY->WDT->READY->SW->READY)"}, {"id": "hal_mcu_boot_reset_wit_handover", "main": "mcu_boot_reset", "expect": "violation", "invariants": ["noWitHandover"], "source": "HAL arch spec mcu_boot_reset (witness: Bootloader->App handover)"}, {"id": "hal_mcu_boot_reset_wit_mid_xfer_recover", "main": "mcu_boot_reset", "expect": "violation", "invariants": ["noWitMidXferRecover"], "source": "HAL arch spec mcu_boot_reset (witness: mid-xfer reset->recover->next xfer)"}]}
// MCU Boot Sequence, Reset Cause, Retention Domain & Bus Recovery Formal Specification (Quint)
//
// Models 3 generic MCU boot/reset safety contracts:
//   1. Reset Cause x Retention Domain (cold POR vs warm NRST/SW/WDT/FAULT, latched flags, magic+CRC persist slot);
//   2. Boot Sequence & Bootloader -> App Handover (SP, Flash WS before PLL, .data/.bss, VTOR, IRQ mask, SysTick/DMA/NVIC quiesce);
//   3. Mid-Transfer Non-Graceful Reset & External Bus Recovery (9-SCL clock recovery + peripheral/DMA HW reset).

module mcu_boot_reset_core {
  const MUT_ID: int

  pure val MAX_RESETS = 2

  pure val CAUSES = Set("por", "nrst", "sw", "wdt", "fault")
  pure val WARM_CAUSES = Set("nrst", "sw", "wdt", "fault")
  pure val BUS_STATES = Set("idle", "xfer_active", "sda_stuck_low")
  pure val BOOT_STAGES = Set(
    "reset_entry",
    "sp_valid",
    "flash_ws_ok",
    "clock_pll",
    "mem_init",
    "vtor_ok",
    "arch_init",
    "hal_init",
    "ready"
  )

  pure def isWarmCause(c: str): bool = c.in(WARM_CAUSES)

  pure def isPreIrqStage(s: str): bool =
    s.in(Set("reset_entry", "sp_valid", "flash_ws_ok", "clock_pll", "mem_init"))

  pure def isPostMemStage(s: str): bool =
    s.in(Set("vtor_ok", "arch_init", "hal_init", "ready"))

  pure def nextCompositeStage(cur: int, cause: str): int =
    if (cur == 0 and cause == "por") 1
    else if (cur == 1 and cause == "wdt") 2
    else if (cur == 2 and cause == "sw") 3
    else cur

  // Bounded reset counter and active reset cause
  var resetCount: int
  var activeCause: str
  var resetLatch: Set[str]

  // Module 1: SRAM & Retention/Noinit Domain state
  var dataValid: bool
  var bssZero: bool
  var persistArmed: bool
  var persistMagicOk: bool
  var persistValid: bool
  var persistPending: bool
  var persistConsumed: bool

  // Module 2: Boot stage & Bootloader -> App Handover state
  var stage: str
  var inBootloader: bool
  var handoverDone: bool
  var spValid: bool
  var flashWaitOk: bool
  var pllActive: bool
  var vtorRelocated: bool
  var irqDisabled: bool
  var systickStopped: bool
  var dmaStopped: bool
  var nvicPendingCleared: bool

  // Module 3: External Bus & DMA hardware state
  var busState: str
  var dmaRunning: bool

  // Reachability witness tracking
  var compositeStage: int
  var midXferRecovered: bool
  var postRecoverXferDone: bool

  action init = all {
    resetCount' = 0,
    activeCause' = "por",
    resetLatch' = Set("por"),
    dataValid' = false,
    bssZero' = false,
    persistArmed' = false,
    persistMagicOk' = false,
    persistValid' = false,
    persistPending' = false,
    persistConsumed' = false,
    stage' = "reset_entry",
    inBootloader' = true,
    handoverDone' = false,
    spValid' = false,
    flashWaitOk' = false,
    pllActive' = false,
    vtorRelocated' = false,
    irqDisabled' = true,
    systickStopped' = true,
    dmaStopped' = true,
    nvicPendingCleared' = true,
    busState' = "idle",
    dmaRunning' = false,
    compositeStage' = 0,
    midXferRecovered' = false,
    postRecoverXferDone' = false,
  }

  // Stage 1: reset_entry -> sp_valid
  action actBootSetSp = all {
    stage == "reset_entry",
    stage' = "sp_valid",
    spValid' = true,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    flashWaitOk' = flashWaitOk, pllActive' = pllActive, vtorRelocated' = vtorRelocated,
    irqDisabled' = irqDisabled, systickStopped' = systickStopped,
    dmaStopped' = dmaStopped, nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 2: sp_valid -> flash_ws_ok
  action actBootFlashWait = all {
    stage == "sp_valid",
    stage' = "flash_ws_ok",
    flashWaitOk' = true,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, pllActive' = pllActive, vtorRelocated' = vtorRelocated,
    irqDisabled' = irqDisabled, systickStopped' = systickStopped,
    dmaStopped' = dmaStopped, nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 3: flash_ws_ok -> clock_pll (Mutant 5 jumps directly from sp_valid without Flash WS)
  action actBootClockPll = all {
    (stage == "flash_ws_ok") or (MUT_ID == 5 and stage == "sp_valid"),
    stage' = "clock_pll",
    pllActive' = true,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, vtorRelocated' = vtorRelocated,
    irqDisabled' = irqDisabled, systickStopped' = systickStopped,
    dmaStopped' = dmaStopped, nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 4: clock_pll -> mem_init (.data/.bss initialization + retention magic+CRC check)
  action actBootMemInit = {
    val trustPorGarbage = (MUT_ID == 2 and activeCause == "por")
    val validWarmSlot = isWarmCause(activeCause) and persistMagicOk and persistArmed
    val nextPersistValid = trustPorGarbage or validWarmSlot
    all {
      stage == "clock_pll",
      stage' = "mem_init",
      dataValid' = true,
      bssZero' = true,
      persistValid' = nextPersistValid,
      persistPending' = nextPersistValid,
      persistConsumed' = false,
      resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
      persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
      inBootloader' = inBootloader, handoverDone' = handoverDone,
      spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
      vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
      systickStopped' = systickStopped, dmaStopped' = dmaStopped,
      nvicPendingCleared' = nvicPendingCleared,
      busState' = busState, dmaRunning' = dmaRunning,
      compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
      postRecoverXferDone' = postRecoverXferDone,
    }
  }

  // Stage 5: mem_init -> vtor_ok
  action actBootVtor = all {
    stage == "mem_init",
    stage' = "vtor_ok",
    vtorRelocated' = true,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    irqDisabled' = irqDisabled, systickStopped' = systickStopped,
    dmaStopped' = dmaStopped, nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 6: vtor_ok -> arch_init (clears hardware resetLatch unless Mutant 1)
  action actBootArchInit = all {
    stage == "vtor_ok",
    stage' = "arch_init",
    resetLatch' = if (MUT_ID == 1) resetLatch else Set(),
    resetCount' = resetCount, activeCause' = activeCause,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, dmaStopped' = dmaStopped,
    nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 7a: arch_init -> hal_init when bus and DMA are already clean
  action actBootArchToHal = all {
    stage == "arch_init",
    busState == "idle",
    not(dmaRunning),
    stage' = "hal_init",
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, dmaStopped' = dmaStopped,
    nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 7b: arch_init -> hal_init via 9-SCL bus recovery + peripheral/DMA HW reset
  action actBusRecover = all {
    stage == "arch_init",
    busState == "sda_stuck_low" or dmaRunning,
    stage' = "hal_init",
    busState' = if (MUT_ID == 6) busState else "idle",
    dmaRunning' = if (MUT_ID == 7) dmaRunning else false,
    dmaStopped' = if (MUT_ID == 7) dmaStopped else true,
    midXferRecovered' =
      if (MUT_ID != 6 and busState == "sda_stuck_low") true else midXferRecovered,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, nvicPendingCleared' = nvicPendingCleared,
    compositeStage' = compositeStage,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Stage 8: hal_init -> ready (unmasks IRQs and starts SysTick)
  action actBootHalInit = all {
    stage == "hal_init",
    stage' = "ready",
    irqDisabled' = false,
    systickStopped' = false,
    compositeStage' = nextCompositeStage(compositeStage, activeCause),
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, dmaStopped' = dmaStopped,
    nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    midXferRecovered' = midXferRecovered, postRecoverXferDone' = postRecoverXferDone,
  }

  // Ready: arm persistent fault/diagnostic slot in retention SRAM
  action actArmPersist = all {
    stage == "ready",
    not(persistArmed),
    not(persistPending),
    persistArmed' = true,
    persistMagicOk' = true,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    stage' = stage, inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, dmaStopped' = dmaStopped,
    nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Ready: consume pending retention record once (Mutant 3 forgets to clear pending flag)
  action actConsumePersist = all {
    stage == "ready",
    persistPending,
    persistConsumed' = true,
    persistPending' = if (MUT_ID == 3) true else false,
    persistArmed' = if (MUT_ID == 3) persistArmed else false,
    persistMagicOk' = if (MUT_ID == 3) persistMagicOk else false,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero, persistValid' = persistValid,
    stage' = stage, inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, dmaStopped' = dmaStopped,
    nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Ready (Bootloader): quiesce IRQ/SysTick/DMA/NVIC and relocate VTOR before jumping to App
  action actPrepareHandover = all {
    stage == "ready",
    inBootloader,
    busState == "idle",
    not(dmaRunning),
    not(irqDisabled),
    irqDisabled' = true,
    systickStopped' = if (MUT_ID == 4) false else true,
    dmaStopped' = true,
    nvicPendingCleared' = true,
    vtorRelocated' = true,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    stage' = stage, inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Ready (Bootloader): jump from Bootloader to App entry (Mutant 4 allows jump with SysTick on)
  action actHandoverToApp = all {
    stage == "ready",
    inBootloader,
    busState == "idle",
    irqDisabled,
    (MUT_ID == 4 or systickStopped),
    dmaStopped,
    nvicPendingCleared,
    vtorRelocated,
    inBootloader' = false,
    handoverDone' = true,
    stage' = "clock_pll",
    dataValid' = false,
    bssZero' = false,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, dmaStopped' = dmaStopped,
    nvicPendingCleared' = nvicPendingCleared,
    busState' = busState, dmaRunning' = dmaRunning,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Ready: start an external I2C/bus DMA transfer
  action actStartExternalXfer = all {
    stage == "ready",
    busState == "idle",
    not(dmaRunning),
    not(irqDisabled),
    busState' = "xfer_active",
    dmaRunning' = true,
    dmaStopped' = false,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    stage' = stage, inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, nvicPendingCleared' = nvicPendingCleared,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Ready: cleanly complete an active external transfer
  action actFinishExternalXfer = all {
    stage == "ready",
    busState == "xfer_active",
    busState' = "idle",
    dmaRunning' = false,
    dmaStopped' = true,
    postRecoverXferDone' = if (midXferRecovered) true else postRecoverXferDone,
    resetCount' = resetCount, activeCause' = activeCause, resetLatch' = resetLatch,
    dataValid' = dataValid, bssZero' = bssZero,
    persistArmed' = persistArmed, persistMagicOk' = persistMagicOk,
    persistValid' = persistValid, persistPending' = persistPending, persistConsumed' = persistConsumed,
    stage' = stage, inBootloader' = inBootloader, handoverDone' = handoverDone,
    spValid' = spValid, flashWaitOk' = flashWaitOk, pllActive' = pllActive,
    vtorRelocated' = vtorRelocated, irqDisabled' = irqDisabled,
    systickStopped' = systickStopped, nvicPendingCleared' = nvicPendingCleared,
    compositeStage' = compositeStage, midXferRecovered' = midXferRecovered,
  }

  // Reset from ready when bus is idle: cold POR
  action actPorReset = all {
    resetCount < MAX_RESETS,
    stage == "ready",
    busState == "idle",
    not(dmaRunning),
    resetCount' = resetCount + 1,
    activeCause' = "por",
    resetLatch' = Set("por"),
    stage' = "reset_entry",
    inBootloader' = true,
    spValid' = false,
    flashWaitOk' = false,
    pllActive' = false,
    dataValid' = false,
    bssZero' = false,
    vtorRelocated' = false,
    irqDisabled' = true,
    systickStopped' = true,
    dmaStopped' = true,
    nvicPendingCleared' = true,
    persistArmed' = false,
    persistMagicOk' = false,
    persistValid' = false,
    persistPending' = false,
    persistConsumed' = false,
    busState' = "idle",
    dmaRunning' = false,
    handoverDone' = handoverDone,
    compositeStage' = compositeStage,
    midXferRecovered' = midXferRecovered,
    postRecoverXferDone' = postRecoverXferDone,
  }

  // Reset from ready when bus is idle: warm reset (NRST / SW / WDT / FAULT)
  action actWarmReset = {
    nondet cause = oneOf(WARM_CAUSES)
    val armOnFault = (cause == "fault")
    all {
      resetCount < MAX_RESETS,
      stage == "ready",
      busState == "idle",
      not(dmaRunning),
      resetCount' = resetCount + 1,
      activeCause' = cause,
      resetLatch' = resetLatch.union(Set(cause)),
      stage' = "reset_entry",
      inBootloader' = true,
      spValid' = false,
      flashWaitOk' = false,
      pllActive' = false,
      dataValid' = false,
      bssZero' = false,
      vtorRelocated' = false,
      irqDisabled' = true,
      systickStopped' = true,
      dmaStopped' = true,
      nvicPendingCleared' = true,
      persistArmed' = (persistArmed or armOnFault),
      persistMagicOk' = (persistMagicOk or armOnFault),
      persistValid' = false,
      persistPending' = false,
      persistConsumed' = false,
      busState' = busState,
      dmaRunning' = dmaRunning,
      handoverDone' = handoverDone,
      compositeStage' = compositeStage,
      midXferRecovered' = midXferRecovered,
      postRecoverXferDone' = postRecoverXferDone,
    }
  }

  // Non-graceful preemption during active external transfer (leaves SDA stuck low and/or DMA running)
  action actMidXferReset = {
    nondet cause = oneOf(Set("wdt", "sw", "nrst"))
    val dmaSurvives = (cause == "wdt" or cause == "sw")
    all {
      resetCount < MAX_RESETS,
      stage == "ready",
      busState == "xfer_active",
      resetCount' = resetCount + 1,
      activeCause' = cause,
      resetLatch' = resetLatch.union(Set(cause)),
      stage' = "reset_entry",
      inBootloader' = true,
      spValid' = false,
      flashWaitOk' = false,
      pllActive' = false,
      dataValid' = false,
      bssZero' = false,
      vtorRelocated' = false,
      irqDisabled' = true,
      systickStopped' = true,
      nvicPendingCleared' = true,
      busState' = "sda_stuck_low",
      dmaRunning' = dmaSurvives,
      dmaStopped' = not(dmaSurvives),
      persistArmed' = persistArmed,
      persistMagicOk' = persistMagicOk,
      persistValid' = false,
      persistPending' = false,
      persistConsumed' = false,
      handoverDone' = handoverDone,
      compositeStage' = compositeStage,
      midXferRecovered' = midXferRecovered,
      postRecoverXferDone' = postRecoverXferDone,
    }
  }

  action step = any {
    actBootSetSp,
    actBootFlashWait,
    actBootClockPll,
    actBootMemInit,
    actBootVtor,
    actBootArchInit,
    actBootArchToHal,
    actBusRecover,
    actBootHalInit,
    actArmPersist,
    actConsumePersist,
    actPrepareHandover,
    actHandoverToApp,
    actStartExternalXfer,
    actFinishExternalXfer,
    actPorReset,
    actWarmReset,
    actMidXferReset,
  }

  // Type & domain invariant
  invariant invTypeOk = all {
    resetCount >= 0 and resetCount <= MAX_RESETS,
    activeCause.in(CAUSES),
    resetLatch.subseteq(CAUSES),
    stage.in(BOOT_STAGES),
    busState.in(BUS_STATES),
    compositeStage >= 0 and compositeStage <= 3,
  }

  // Module 1 invariants:
  // After POR without valid magic+CRC, noinit/persist slot is never trusted as valid
  invariant invColdClean =
    (activeCause == "por" and not(persistMagicOk)) implies not(persistValid or persistPending)

  // After WDT/SW/FAULT with armed persist slot, record survives and is consumed cleanly without infinite loop
  invariant invWarmPersist = all {
    persistPending implies persistValid,
    persistConsumed implies (persistValid and not(persistPending)),
    (isWarmCause(activeCause) and persistMagicOk and persistArmed
      and stage.in(Set("mem_init", "vtor_ok", "arch_init", "hal_init")))
      implies (persistValid and persistPending and not(persistConsumed)),
  }

  // Latched reset flags are cleared before ready, and no stale WDT flag leaks into a subsequent SW reset
  invariant invResetCauseClarity = all {
    (stage == "ready") implies (resetLatch == Set()),
    (activeCause == "sw") implies not(resetLatch.contains("wdt")),
  }

  // Module 2 invariants:
  invariant invFlashWaitBeforePll =
    pllActive implies flashWaitOk

  invariant invMemBeforeUse =
    isPostMemStage(stage) implies (dataValid and bssZero)

  invariant invIrqSafeOrder = all {
    isPreIrqStage(stage) implies irqDisabled,
    not(irqDisabled) implies (vtorRelocated and dataValid and bssZero),
  }

  invariant invHandoverClean =
    (not(inBootloader) and stage != "ready")
      implies (systickStopped and dmaStopped and nvicPendingCleared and vtorRelocated)

  // Module 3 invariants:
  invariant invBusCleanOnReady =
    (stage == "ready") implies (busState != "sda_stuck_low")

  invariant invNoOrphanDma =
    (stage == "ready" and busState != "xfer_active") implies not(dmaRunning)

  // Combined safety contract
  invariant invContract = all {
    invTypeOk,
    invColdClean,
    invWarmPersist,
    invResetCauseClarity,
    invFlashWaitBeforePll,
    invMemBeforeUse,
    invIrqSafeOrder,
    invHandoverClean,
    invBusCleanOnReady,
    invNoOrphanDma,
  }

  // Reachability witnesses (expect: violation in manifest)
  // 1. Reached POR -> READY -> WDT -> READY -> SW -> READY
  invariant noWitCompositeReset = (compositeStage != 3)

  // 2. Reached clean Bootloader -> App handover to READY
  invariant noWitHandover = not(not(inBootloader) and handoverDone and stage == "ready")

  // 3. Reached mid-transfer reset -> sda_stuck_low -> bus recovery -> READY -> next xfer
  invariant noWitMidXferRecover = not(postRecoverXferDone)
}

module mcu_boot_reset {
  import mcu_boot_reset_core(MUT_ID = 0).*
}

// Mutant 1: boot fails to clear latched hardware reset cause flags
module mcu_boot_reset_mut1_no_clear_reset_flags {
  import mcu_boot_reset_core(MUT_ID = 1).*
}

// Mutant 2: cold POR trusts uninitialized noinit SRAM without checking magic+CRC
module mcu_boot_reset_mut2_por_trusts_garbage_noinit {
  import mcu_boot_reset_core(MUT_ID = 2).*
}

// Mutant 3: persist record marked consumed without clearing pending retention slot
module mcu_boot_reset_mut3_persist_not_consumed {
  import mcu_boot_reset_core(MUT_ID = 3).*
}

// Mutant 4: bootloader jumps to app with SysTick still running
module mcu_boot_reset_mut4_jump_with_systick_on {
  import mcu_boot_reset_core(MUT_ID = 4).*
}

// Mutant 5: clock PLL enabled before Flash wait states are configured
module mcu_boot_reset_mut5_pll_before_flash_wait {
  import mcu_boot_reset_core(MUT_ID = 5).*
}

// Mutant 6: skips 9-SCL bus recovery after mid-transfer reset leaves SDA stuck low
module mcu_boot_reset_mut6_no_i2c_bus_recover {
  import mcu_boot_reset_core(MUT_ID = 6).*
}

// Mutant 7: core-only SW/WDT reset recovery clears bus without resetting orphan DMA
module mcu_boot_reset_mut7_orphan_dma_after_sw_reset {
  import mcu_boot_reset_core(MUT_ID = 7).*
}
