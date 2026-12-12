# Three-Track Architecture Guide (`baremetal`, `rtos_hosted`, `host_sim`)

Pass `--arch-type {baremetal,rtos_hosted,host_sim,auto}` to `scripts/check/*.py`.

| Dimension | Track A: `baremetal` | Track B: `rtos_hosted` | Track C: `host_sim` |
|---|---|---|---|
| **In-Tree Refs** | `Artery/AT32F43X/common/`, `AT32F402_405`, `GD32H7XX`, `RP2040` | `Espressif/common/{driver.c,driver.h,device.h}` + `<Chip>/device.h` (`ESP32`/`C3`/`S3`/`S31`) | `source/hal/driver/vsf/simbus/`, `x86/win` |
| **Underlying I/O** | MMIO + `device.h` macros | Vendor RTOS SDK (`driver/*.h`) | Cross-process IPC / shared memory (`vsf_sim_bus_ipc.c`) |
| **IRQ / Sync** | `NVIC_*` + `IMP_LV0` + `vsf_hal_irq_enter/leave` | SDK ISR callbacks + `xPortInIsrContext()` + `*FromISR()` | Worker / event loop; zero `NVIC_*` |
| **Clock & Reset** | `init()` enables clock & deasserts reset via `device.h` | Owned by vendor SDK | Virtual line-rate / baudrate pacing |
| **DMA & Memory** | `DMAMUX` + `acquire_from_all`; caller owns `vsf_arch_dcache_*` | `MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL`; no SPIRAM | In-memory copy over virtual bus |
| **`REIMPLEMENT_TYPE_*`** | Encouraged (register-aligned bits) | Minimal / optional | **FORBIDDEN** (standard template types only) |
| **Globals** | `IMP_LV0` instances only | Instance struct owns handles/semaphores/DMA | **Zero mutable globals or function statics** |

## Track Rules

- **Track A (`baremetal`):**
  - Parameterize `_REG`, `_IRQN`, `_EN`, `_RST`, `_TX/RX_DMA_REQUEST` in `device.h`; keep `spi.c`/`i2c.c` pure LV0 (software CS uses `common/spi/gpio_cs_spi.{h,c}`).
  - `init()`: validate zero `clock_hz`/`baudrate` -> `VSF_ERR_INVALID_PARAMETER`, deassert reset, enable clock, program regs, `NVIC_SetPriority` before `NVIC_EnableIRQ` (or `NVIC_DisableIRQ` if `handler_fn == NULL`).
  - `fini()`: `NVIC_DisableIRQ` before aborting DMA and releasing resources (`channel = -1` in `IMP_LV0`). `irq_disable()` clears only peripheral IE bits.
  - `vsf_dma_channel_acquire_from_all()` self-enables DMA clock + `DMAMUX tblsel = 1`; polling DMA allows `handler_fn == NULL && prio == vsf_arch_prio_invalid`.

- **Track B (`rtos_hosted`):**
  - Zero `NVIC_*` or `RCC->`/`CRM->`. Guard RTOS sync calls in SDK callbacks with `xPortInIsrContext()` + `*FromISR()`; never block or `malloc` in ISR.
  - Allocate DMA bounce buffers with `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`.
  - Negative parameter checks return `VSF_ERR_INVALID_PARAMETER` / `VSF_ERR_NOT_SUPPORT` **without** `VSF_HAL_ASSERT(false)`. Report honest `capability()`.

- **Track C (`host_sim`):**
  - Zero `REIMPLEMENT_TYPE_*`, zero mutable globals/function statics, zero `NVIC_*`/MMIO.
  - Supports static `IMP_LV0` or dynamic `vsf_sim_<periph>_t` + `vsf_<periph>_op_t` (`VSF_<P>_APIS`).
  - Place `#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)` outside header include guards.
  - Yield on `VSF_ERR_BUSY` retries; toggle `READY` phase on SPI slave reload; never cancel an already-armed MISO slot inside `send()`.

For silicon/SDK-specific traps, see [silicon-traps](silicon-traps.md).
