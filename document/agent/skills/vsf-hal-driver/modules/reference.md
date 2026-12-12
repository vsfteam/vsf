# VSF HAL Driver Reference

Canonical API/type definitions live in `source/hal/driver/common/template/vsf_template_<periph>.h` (`vsf_template_hal_driver.h` for common macros). Never duplicate template bitfields or signatures in driver prose.

## 1. File Layout & Template Expansion

- `common/template/vsf_template_<periph>.h` — API declarations, default `mode` / `irq_mask` / `ctrl` / `cfg` / `status` / `capability` types
- `common/<periph>/<periph>_template.inc` — `IMP_LV0` instantiation & `VSF_<P>_CFG_REIMPLEMENT_API_*` defaults
- `common/<periph>/<periph>_interface.c` / `<periph>_common.c` — multi-class dispatch & common stubs
- `common/spi/gpio_cs_spi.{h,c}` — generic software GPIO CS wrapper (`VSF_HAL_USE_GPIO_CS_SPI`)
- `template/__series_name_a__/common/<periph>/<periph>.{h,c}` — baremetal driver skeletons

## 2. Parameterization, Includes & Prefix Macros

- **`device.h` owns all per-instance constants:** `_COUNT` / `_MASK` (mandatory for `acquire_from_all`), `_REG`, `_IRQN`, `_IRQHandler`, `_EN`, `_RST`, `_CLK`, `_TX_DMA_REQUEST`, `_RX_DMA_REQUEST`. Never hardcode literal addresses, IRQn names, or reset/clock bits in `.c`.
- **`.c` includes:** only `"hal/vsf_hal_cfg.h"`, `"hal/vsf_hal.h"`, `"hal/driver/vendor_driver.h"` (or IPCore headers). Vendor peripheral struct/reg headers live in `device.h` (or `__common.h`).
- **Header arch-info guard order:** keep `#if defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__) || defined(__VSF_HAL_SHOW_VENDOR_INFO__)` **outside** the `#ifndef __..._H__` include guard so the arch-info scan does not lock out declarations; never include `utilities/compiler/compiler.h` early inside `vsf_board_cfg.h`.
- **Macros:** template macros (`VSF_<P>_CFG_IMP_PREFIX`, `VSF_<P>_CFG_IMP_LV0`, `VSF_<P>_CFG_REIMPLEMENT_TYPE_*`, `VSF_<P>_CFG_REIMPLEMENT_API_*`) must precede `#include ".../<periph>_template.inc"`. Internal `.c` macros/helpers use `__` prefix (`__VSF_HW_*`); public chip constants in `device.h` use `VSF_HW_<PERIPH>_*`.

## 3. Core Driver Contracts

- **LV0 isolation:** hardware peripheral drivers (e.g. `spi/spi.c`) must NOT call peer peripheral drivers (`vsf_gpio_*`); compose software CS via `common/spi/gpio_cs_spi.{h,c}`.
- **Struct grouping:** group `vsf_hw_<periph>_t` state into nested sub-structs by lifecycle/ownership (`irq`, `xfer`, `master`, `slave`, `worker`), keeping `<= 12` ungrouped top-level fields.
- **No magic register bit-shifts:** extract numeric register shifts (`<< 6`, `0x0Fu << (`) into named `#define` macros in `.c`/`.h`.
- **C99 partial zero-init:** initialize `.channel = -1` explicitly in `IMP_LV0` and guard cleanup with `dma != NULL && ch >= 0`.
- **IPCore vs Direct:** IPCore drivers set `__VSF_HAL_<IP>_<P>_CLASS_INHERIT__` before `vsf_hal.h` and `implement(vsf_<ip>_<p>_t)` (no duplicate `vsf_<p>_t`); pure direct drivers omit class macros. Use `VSF_HAL_CHECK_MODE_LOOSE` and temporarily `#undef` aliased IRQ masks around `*_template.inc` if aliases exist.
- **Unimplemented stubs vs runtime negative checks:** unimplemented chip APIs do `VSF_HAL_ASSERT(0); return VSF_ERR_NOT_SUPPORT;` (or `0`). Runtime invalid-parameter checks (for negative tests) return `VSF_ERR_INVALID_PARAMETER` / `VSF_ERR_NOT_SUPPORT` **without** `VSF_HAL_ASSERT(false)`.
- **Conservative asserts:** assert non-NULL pointers, `reg != NULL`, range bounds, and unsupported mask bits (`0 == (irq_mask & ~__SUPPORTED)`). Never silently mask off unsupported bits.
- **Register side-effect & RMW:** cache register reads once per check/IRQ; wrap side-effect-only reads (clear-on-read, FIFO pop) in `static inline` helpers; never scatter bare `(void)reg->STATUS` casts (use `VSF_UNUSED_PARAM` for unused params).
- **Thin wrapper & non-blocking:** never emulate missing HW features or busy-wait on long transfers; short HW spin-waits (`while (!(reg->sts & BIT));`) require a comment stating max duration and reason.
- **`init()` vs board:** `init()` owns per-instance reset/clock/NVIC/registers; pinmux (`vsf_gpio_port_config_pins`) stays in `board/<board>/vsf_board.c`; chip-wide clocks/PLL live in `vsf_driver_init()`.
- **`get_configuration()`:** return cached config or reconstruct from HW registers; any invariant literal requires an explanatory comment or named macro.

## 4. Script & Quality Gate Reference

| Script / Tool | Purpose | Key Flags |
|---|---|---|
| `scripts/scaffold/{chip,peripheral,macros}.py` | Baremetal chip/peripheral/device.h scaffolding | `--driver-dir`, `--chip`, `--periph` |
| `scripts/util/enable.py` | Toggle `VSF_HAL_USE_*` in `vsf_usr_cfg.h` | `--enable`, `--disable` |
| `scripts/check/skeleton.py` | Verify baremetal `.c` against template anchors | `<template.c> <driver.c>` |
| `scripts/check/structure.py` | Verify header/source shape per `check-specs/*.yml` | `--periph`, `--side`, `--arch-type` |
| `scripts/check/quality.py` | Multi-track rules (`lv0-cross-periph-call`, `flat-driver-struct`, `magic-reg-shift`, `rtos-*`, `host-sim-*`) | `--arch-type {baremetal,rtos_hosted,host_sim,auto}` |
| `scripts/check/audit.py` | Cross-file port completeness (supports `common/` + `<Chip>/device.h` layouts) | `--chip`, `--driver-dir`, `--arch-type` |
| `qgate style autofix` | Repo C11, PLOOC `// clang-format off/on`, VSF sections | `--files <files...>` |

## 5. Companion Guides

- [tracks](tracks.md) | [concepts](concepts.md) | [conventions](conventions.md) | [porting](porting.md)
- [examples](examples.md) | [verification](verification.md) | [troubleshooting](troubleshooting.md) | [silicon-traps](silicon-traps.md)
- Peripherals: [usart](../peripherals/usart.md) | [gpio](../peripherals/gpio.md) | [exti](../peripherals/exti.md) | [dma](../peripherals/dma.md) | [spi](../peripherals/spi.md) | [i2c](../peripherals/i2c.md) | [flash](../peripherals/flash.md) | [usb](../peripherals/usb.md)
