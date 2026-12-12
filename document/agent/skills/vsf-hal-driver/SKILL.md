---
name: vsf-hal-driver
description: Create, implement, audit, and debug VSF HAL LV0 drivers across baremetal (MMIO/DMAMUX), rtos_hosted (ESP-IDF/FreeRTOS), and host_sim (source/hal/driver/vsf/simbus/) tracks plus vsf_spec_runner / dual-board YAML regression.
metadata:
  version: "2.2"
  license: Apache-2.0
---

**UTILITY SKILL** — delegates build/program/test execution to `vsf-bench`. Read [tracks](modules/tracks.md) and [concepts](modules/concepts.md) first to select `--arch-type {baremetal,rtos_hosted,host_sim}`.

USE FOR:
- Implementing or auditing VSF HAL LV0 drivers across all three tracks (`Artery/AT32F43X/common/`, `Espressif/common/{driver.c,driver.h,device.h}` + `<Chip>/device.h`, `vsf/simbus/`)
- Composing generic LV1 wrappers (`common/spi/gpio_cs_spi.{h,c}`, `fifo2req_spi`, `multiplex_spi`, `exti_gpio`)
- Running `--arch-type` checks (`structure.py`, `quality.py`, `audit.py`), `qgate style autofix`, `vsf_spec_runner` (`vt seq`), SimBus dual-track replay, and dual-board YAML scenarios (`test/integration/hal/scenarios/*.yml`)

DO NOT USE FOR:
- Build/flash/test execution without driver edits (use `vsf-bench`)
- Board-only pinmux tweaks with no HAL `.c`/`.h` changes

## Quickstart

### 1. Select Track (`--arch-type`)

| Track | Key Rules | Guide |
|---|---|---|
| `baremetal` | `device.h` parameterization + `IMP_LV0` + `NVIC_SetPriority` before `EnableIRQ` + `DMAMUX` + LV0 isolation + grouped structs | [tracks](modules/tracks.md) |
| `rtos_hosted` | Zero `NVIC_*`/`RCC->`; `xPortInIsrContext()` + `*FromISR()`; `MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL`; honest `capability()` | [tracks](modules/tracks.md) |
| `host_sim` | `vsf/simbus/`: zero `REIMPLEMENT_TYPE_*`, zero mutable globals/statics, zero `NVIC_*`/MMIO, line-rate + fault injection | [tracks](modules/tracks.md) |

### 2. Implement & Audit (L1 → L4)

1. Scaffold baremetal driver if new: `scripts/scaffold/peripheral.py --driver-dir source/hal/driver --chip Vendor/Chip --periph <name>`.
2. Keep hardware `.c` drivers pure LV0 (no peer `vsf_gpio_*` calls; use `common/spi/gpio_cs_spi.{h,c}` for SW CS), group `vsf_hw_*_t` fields into anonymous nested sub-structs (`<= 12` flat fields), deduplicate chip families under `<Vendor>/common/` + `<Chip>/device.h`, and name all bit-shifts in `#define`s.
3. Keep pinmux in `board/<board>/vsf_board.c` (`vsf_gpio_port_config_pins()`).
4. Run L1–L4 gates per [verification](modules/verification.md) and the P0 porting checklist in [porting](modules/porting.md):
   - **L1:** `structure.py`, `quality.py`, `audit.py`, `qgate style autofix`, Quint specs (`test/spec/{quint,manifests,scripts}/`)
   - **L2:** `ctest` on `vsf/test` (`common_regression`, `driver/common`, `vsf_test_hal_simbus_dual`)
   - **L3:** `vsf-bench --pipeline <focused>` (`vsf_spec_runner` / `vt seq` in `source/component/test/vsf_test/`) + `vsf-bench-debug` SWD
   - **L4:** `vt_orchestrator.py --scenario vsf/test/integration/hal/scenarios/<periph>_dual.yml` (normal + `--swap-roles`)

### 3. Quick Triage

- **Silent baremetal peripheral:** check reset deassert, `vsf_hw_peripheral_enable`, `NVIC_SetPriority` before `EnableIRQ`, board pinmux.
- **RTOS-hosted panic / garbage DMA:** check `xPortInIsrContext()` + `*FromISR()`; verify `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`.
- **SPI Slave 0x00/0xFF first bytes:** arm RX/TX DMA before signaling `READY`; in `gpio_cs_spi`, use `on_mode_change_fn` for Slave AF / `fini` pull-up.
- **No serial markers:** `vsf-bench-debug {crash-dump,assert-catch,intc}` over SWD.
- **Script failures:** see [troubleshooting](modules/troubleshooting.md).

## Reference

- **[tracks](modules/tracks.md)** (required) | **[concepts](modules/concepts.md)** (required) | **[conventions](modules/conventions.md)** (required) | **[verification](modules/verification.md)** (required)
- [porting](modules/porting.md) | [examples](modules/examples.md) | [reference](modules/reference.md) | [silicon-traps](modules/silicon-traps.md) | [troubleshooting](modules/troubleshooting.md)
- Peripherals: [usart](peripherals/usart.md) | [gpio](peripherals/gpio.md) | [exti](peripherals/exti.md) | [dma](peripherals/dma.md) | [spi](peripherals/spi.md) | [i2c](peripherals/i2c.md) | [flash](peripherals/flash.md) | [usb](peripherals/usb.md)
