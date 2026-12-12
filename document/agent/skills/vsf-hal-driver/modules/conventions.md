# Conventions (enforced by `scripts/check/quality.py --arch-type` & `qgate`)

## Universal Rules (All Tracks)

1. **No hardcoded instances (`baremetal`):** per-instance values (reg base, IRQn, clock/reset token, DMAMUX request ID) come from `device.h` macros expanded via `VSF_MCONNECT(..., __IDX)` in `IMP_LV0`. Never write `vsf_hw_uart0` or literal `DMAMUX_DMAREQ_ID_*` in driver `.c` bodies.
2. **Spin-wait annotated:** every `while (reg->flag);` must have a preceding `// < X us` comment explaining why and expected upper-bound duration.
3. **No pinmux in driver:** GPIO function selection belongs in `vsf_board.c` (using `vsf_gpio_port_config_pins()`), never in peripheral driver `.c` files.
4. **Unimplemented APIs, negative-path returns & honest capabilities:** unimplemented APIs return `VSF_ERR_NOT_SUPPORT` with `VSF_HAL_ASSERT(0)`. By contrast, runtime negative-input guards (invalid parameters, unsupported pin/alignment) that return `VSF_ERR_INVALID_PARAMETER` or `VSF_ERR_NOT_SUPPORT` must **not** place `VSF_HAL_ASSERT(false)` before the error return so negative tests execute cleanly. `capability()` must report only genuinely supported features/IRQs — never emulate missing features silently or advertise `~0` / `0xFFFFFFFF`.
5. **Config fields consumed or documented:** every field in `vsf_<periph>_cfg_t` passed to `init()` must be applied or documented with `// field_name intentionally unused: <reason>`.
6. **Mode/config bits map hardware registers (`baremetal`):** reimplement `vsf_<periph>_mode_t` / `irq_mask_t` in chip `.h` so values encode register bits directly (see `examples.md`). **Exception:** `host_sim` MUST NOT use `REIMPLEMENT_TYPE_*`.
7. **No debug logging in final driver:** strip `vsf_trace_info`, `vsf_trace_debug`, `printf`, etc., before marking the driver complete.
8. **Invalid frequency -> return error:** if `cfg_ptr->clock_hz` (or `baudrate`/`freq`) is 0 or out of range, return `VSF_ERR_INVALID_PARAMETER` (never silently substitute a default).
9. **No magic numbers:** use named macros or `device.h` constants (`VSF_HW_<PERIPH>_CHANNEL_COUNT`, etc.).
10. **`driver.h` includes chip-specific peripheral headers before template blocks:** include `<periph>/<periph>.h` before `#if VSF_HAL_USE_<PERIPH> == ENABLED` template includes.
11. **Document implemented vs. unimplemented capabilities:** block comment near top of `.c` listing hardware capabilities, implemented scope, and explicit `TODO` gaps.
12. **Repo C11, PLOOC, section & zero-mutable-global gates (`docs/coding-standards.md`):**
    - C11 minimal-scope declarations (no C89 variable hoisting, no bare `{ ... }` blocks, one statement per line).
    - Wrap `vsf_class` / `public_member` / `protected_member` / `private_member` blocks with `// clang-format off` / `// clang-format on`.
    - Follow standard VSF file section banners (`INCLUDES` → `MACROS` → `MACROFIED FUNCTIONS` → `TYPES` → `PROTOTYPES` → `LOCAL VARIABLES` → `GLOBAL VARIABLES` → `IMPLEMENTATION`).
    - **Zero newly added mutable global or function-static variables:** run `qgate style autofix --files <files>` and `qgate style vsf-sections --conventions` before commit.

## Multi-Chip Vendor Deduplication & Struct Grouping

13. **Shared chip-family `common/` + per-chip `device.h` (`Espressif` pattern):** put shared peripheral drivers, `driver.c`, `driver.h`, and default macros in `<Vendor>/common/{driver.c,driver.h,device.h}`; each chip directory (`ESP32`, `ESP32C3`, `ESP32S3`, `ESP32S31`) keeps only per-chip config macros in `<Chip>/device.h` (pin counts, reserved/strapping/missing masks, default pins) and `<Chip>/driver.h` (including `../common/driver.h`), dispatched by `<Vendor>/driver.h`. Never copy-paste identical drivers across family members.
14. **Anonymous-struct grouping (`AT32` pattern):** group large `vsf_hw_<periph>_t` structs into anonymous nested sub-structs by lifecycle/ownership (`hw`, `irq`, `xfer`, `op`, `worker`, `slave`) so ungrouped top-level fields stay `<= 12` (`quality.py` `flat-driver-struct`), e.g. `Artery/AT32F43X/common/{spi/spi.c,flash/flash.c}`.

## Track A (`baremetal`) IRQ, Clock/Reset & DMA Rules

15. **IRQ & clock/reset in `init()`:** deassert reset + enable peripheral clock gate (e.g., `vsf_hw_peripheral_enable(...)` or `clock_hw->enable |= clk_bit`), then set priority (`NVIC_SetPriority(irqn, cfg_ptr->prio)`) **before** `NVIC_EnableIRQ(irqn)`. When `cfg_ptr->isr.handler_fn == NULL`, call `NVIC_DisableIRQ(irqn)`.
16. **IRQ in `fini()` & `irq_disable()` separation:** `fini()` calls `NVIC_DisableIRQ(irqn)` **before** aborting DMA or clearing peripheral `IER` bits. `_<periph>_irq_disable()` clears **only** peripheral-level interrupt enable bits (`reg->IER &= ~mask`), never `NVIC_DisableIRQ()`.
17. **DMA exhaustion, C99 zero-init & D-Cache boundary:** on channel exhaustion return `VSF_ERR_NOT_ENOUGH_RESOURCES` / `VSF_ERR_NOT_AVAILABLE` immediately (no silent FIFO fallback). `acquire_from_all()` bypasses `vsf_dma_init()`, so `channel_acquire()` must self-enable clock/DMAMUX `tblsel = 1`, `fini()` gates off clock only when `channel_mask == 0`, and polling mode allows `isr.handler_fn == NULL && prio == vsf_arch_prio_invalid`. Explicitly initialize `dma.channel = -1` in `IMP_LV0` structs (C99 zero-init otherwise fills `0`) and guard cleanup with `dma != NULL && channel >= 0`. Caller maintains D-Cache (`vsf_arch_dcache_*`) or passes non-cached memory aliases; driver enforces hardware alignment without re-flushing caller lines in ISR.

## Track B (`rtos_hosted`) Rules

18. **No baremetal NVIC/RCC & SMP init critical-section safety:** never call `NVIC_*` or touch `RCC->` / `CRM->` / `reset_hw->` — delegate to the vendor SDK / RTOS driver. Do not call SMP `portENTER_CRITICAL` inside `vsf_disable_interrupt()` during `vsf_os.c` init (track init flag + per-core virtual interrupt state instead).
19. **ISR-safe delivery (`xPortInIsrContext` & binary semaphore):** SDK callbacks in hard ISR context (`IRAM_ATTR`) must never call blocking RTOS/libc APIs (`vTaskDelay`, `xSemaphoreTake`, `malloc`, `free`). Guard with `xPortInIsrContext()` and call `*FromISR()` variants; prefer `xSemaphoreCreateBinary` + `FromISR` over `xTimerPendFunctionCallFromISR` (avoids `Tmr Svc` queue overflow), separate IRQ stacks per `core_id`, and degrade cleanly to plain `*FromISR()` when `irq[core].pos < 0`.
20. **Internal DMA DRAM binding:** allocate DMA buffers/descriptors with `heap_caps_malloc(..., MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)` (never `MALLOC_CAP_SPIRAM` or unverified plain `malloc`).

## Track C (`host_sim`) Rules

21. **No `REIMPLEMENT_TYPE_*` & safe arch-info guard:** `host_sim` drivers must inherit `vsf_template_<periph>.h` types verbatim (`VSF_*_CFG_REIMPLEMENT_TYPE_*` forbidden). Place `#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)` outside the header include guard when `VSF_DRIVER_HEADER` pulls in peripheral templates (`vsf_template_exti.h` is not included by `vsf_template.h` directly).
22. **Zero mutable global or function-static state:** all runtime state, FIFOs, pacing timestamps, and fault-injection knobs live inside the driver instance struct (whether instantiated via static `IMP_LV0` or dynamic `vsf_sim_<periph>_t` + `vsf_<periph>_op_t` vtable) so dual-process / multi-instance simulations stay completely isolated.
