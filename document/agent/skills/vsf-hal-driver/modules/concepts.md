# Concepts

- **LV0:** lowest-level HAL driver implementing `vsf_<periph>_*` (direct MMIO registers on baremetal, vendor SDK/RTOS wrappers on `rtos_hosted`, or IPC/virtual-wire backends on `host_sim`). LV1 (framework wrappers) and LV2 (application APIs) are out of scope. **Boundary note:** a bug inside the LV0 driver `.c`/`.h` is in scope; a crash in LV1 glue code that passes invalid state to a driver is an LV1 bug (use the `diagnose` skill or `vsf-bench`).
- **Three Execution Tracks (`--arch-type`):**
  - `baremetal`: Register + NVIC + clock/reset gating + DMAMUX (e.g., `AT32F435/F405`, `GD32H7XX`, `RP2040`, `STM32`).
  - `rtos_hosted`: RTOS/vendor SDK wrapper (e.g., `Espressif/ESP32` on ESP-IDF FreeRTOS). Uses `xPortInIsrContext()` + `*FromISR()`, internal DMA DRAM (`MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`), zero bare NVIC/RCC registers, honest `capability()`.
  - `host_sim`: PC Win/Linux cross-process virtual bus HAL (`vsf_sim_*`, `dcsim` pipe/IPC). Uses standard VSF template types directly (NO `REIMPLEMENT_TYPE_*`), line-rate pacing, fault injection, zero mutable global/function-static state.
  Details: [tracks](tracks.md).
- **IMP_LV0:** macro that expands into per-instance `struct` definitions and IRQ handler stubs (`_IRQHandler` or `VSF_HW_INTERRUPT`), driven by macros in `device.h` (baremetal) or instance descriptors (rtos_hosted / host_sim).
- **VSF_MCONNECT:** token-paste macro `VSF_MCONNECT(prefix, suffix, __IDX)` → `prefix##__IDX##suffix` for building per-instance names.
- **Complete driver checklist:** `device.h` instance macros + `<periph>/<periph>.{h,c}` + `driver.h` include & template block + `IMP_LV0` block + board pinmux + `vsf_usr_cfg.h` enable flag.
- **Exit code semantics:**
  - `structure.py`, `audit.py`, `quality.py`: exit `0` = clean pass; exit `2` = warnings only (review and proceed); exit `1` = errors that must be fixed; exit `3` = script/input error (`audit.py`).
  - `skeleton.py`: exit `0` = pass, `1` = mismatches, `2` = missing file.
- **Reimplement-type macros (`VSF_<PERIPH>_CFG_REIMPLEMENT_TYPE_*`):**
  Every VSF template header declares default enums and structs (mode bits, IRQ masks, config, status, capability, ctrl).
  - **Track A (`baremetal`):** Enable `REIMPLEMENT_TYPE_*` when hardware bitfields align cleanly with template enums (eliminates `if/else` translation in `.c`), or when extra fields/masks are needed.
  - **Track B (`rtos_hosted`):** Keep `REIMPLEMENT_TYPE_*` minimal or disabled unless the SDK genuinely requires extended config/capability fields.
  - **Track C (`host_sim`):** **FORBIDDEN.** Never enable `VSF_*_CFG_REIMPLEMENT_TYPE_*` in `host_sim` / emulated drivers (`hal/driver/template/README.md`).

  Pattern (baremetal only): set macro to `ENABLED`, define the type, then include template:
  ```c
  #define VSF_<PERIPH>_CFG_REIMPLEMENT_TYPE_IRQ_MASK     ENABLED
  typedef enum vsf_<periph>_irq_mask_t {
      VSF_<PERIPH>_IRQ_MASK_OVERFLOW = (0x01 << 0),
  } vsf_<periph>_irq_mask_t;
  #include "hal/driver/common/template/vsf_template_<periph>.h"
  ```
- **Honest Capability Contract:** `vsf_<periph>_capability()` must advertise **only** modes, IRQ bits, transfer limits, and features genuinely supported by both the hardware/SDK and this driver implementation. Never return all-ones (`0xFFFFFFFF` / `~0`) or stubbed capabilities.
