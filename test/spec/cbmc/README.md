# VSF Bounded CBMC Harnesses

Bounded model checking (CBMC) harnesses mirroring the `source/` module layout (`utilities`, `kernel`, `service`, `hal`, `component`), plus group configuration headers under `test/spec/cbmc/cfg/`.

## Coverage Status

### Covered in CI (27 harnesses)

| Layer (`source/`) | Covered Modules |
| :--- | :--- |
| **`utilities/`** (4) | `template/vsf_list` (slist & dlist), `template/vsf_bitmap`, `language_extension/simple_sprintf` |
| **`kernel/`** (7) | `vsf_eda`, `vsf_eda_sync`, `vsf_teda`, `vsf_eda_bmpevt`, `vsf_eda_queue`, `vsf_os` + `vsf_evtq_list`, `delegate` |
| **`service/`** (10) | `heap/vsf_heap` (`service/heap/classes.c`), `pool/vsf_pool`, `fifo/vsf_fifo`, `ring_fifo`, `pbuf/vsf_pbuf` + `vsf_pbuf_pool`, `simple_stream` (`vsf_stream`, `mem_stream`, `block_stream`, `queue_stream`), `distbus/vsf_distbus` |
| **`hal/`** (4) | `driver/common/gpio/exti_gpio` + `remap/gpio`, `driver/common/spi/gpio_cs_spi`, `driver/common/usart/fifo2req_usart`, `driver/common/*` core dispatch (`usart`/`flash`/`dma`/`adc`/`timer`/`pwm`/`wdt`) |
| **`component/`** (2) | `usb/host/vsf_usbh` descriptor parsing + `class/HID`, `usb/host/class/HUB` |

### Not Covered Yet

1. **Deferred / pending upstream fixes or API alignment**:
   - `hal/driver/common/spi/fifo2req_spi`, `hal/utilities/i2c_util`
   - `component/usb/device` core (`vsf_usbd`), `class/{HID,DFU,UAC}`, `driver/otg/musb/fdrc`
   - `component/3rd-party/btstack` (`btstack_run_loop_vsf`)
   - `service/trace` (`vsf_trace`), full multi-operation `vsf_heap` proof (slow >90s; currently covered by fast `service/heap/classes.c`)
2. **Subsystems not yet modeled in CBMC**:
   - `utilities/`: `simple_sscanf`, `simple_swprintf`, `compiler/`
   - `kernel/`: `vsf_thread`, `vsf_pt`/`vsf_fsm`/`vsf_task`, `vsf_callback_timer`, `vsf_eda_malloc`
   - `service/`: `dynarr`, `json`, `loader/elf`, `stream` (`vsf_stream_writer`/`reader`)
   - `hal/`: `multiplex_{i2c,spi,rng}`, `mrequest_i2c`, `usart_stream`, `timer_to_pwm`, all vendor MCU drivers (`hal/driver/<vendor>/**`), `hal/arch/**`
   - `component/`: `usb/driver/{dwcotg,winusb_hcd,libusb_hcd,usbip_dcd}`, `usb/host/class/{BTHCI,UAC,MSC,CDC}`, `usb/device/class/{MSC,CDC}`, `av/audio`, `crypto`, `fs`, `mal`, `scsi`, `tcpip`, `ui/tgui`, `input`
   - `shell/`: `shell/sys/linux/**`, `shell/hal/sthal/**`

## Harness Groups

| Group | Directory | Harnesses | Config Profiles (`test/spec/cbmc/cfg/`) |
| :--- | :--- | :--- | :--- |
| **Utilities** | `test/spec/cbmc/utilities/` | 4 (`vsf_bitmap`, `vsf_dlist`, `vsf_list`, `vsf_sprintf`) | `core/vsf_usr_cfg.h` |
| **Kernel** | `test/spec/cbmc/kernel/` | 7 (`vsf_delegate`, `vsf_eda`, `vsf_eda_bmpevt`, `vsf_eda_queue`, `vsf_eda_sync`, `vsf_os_evtq_list`, `vsf_teda`) | `core/`, `core_ext/`, `edge/` |
| **Service** | `test/spec/cbmc/service/` | 10 (`vsf_block_stream`, `vsf_distbus`, `vsf_fifo`, `vsf_mem_stream`, `vsf_pbuf`, `vsf_pool`, `vsf_queue_stream`, `vsf_ring_fifo`, `vsf_stream`, plus `heap/classes.c`) | `core/`, `core_ext/`, `edge/`, `service/heap/vsf_usr_cfg.h` |
| **HAL** | `test/spec/cbmc/hal/` | 4 (`vsf_hal_core_dispatch`, `vsf_hal_gpio_exti`, `vsf_hal_spi_gpio_cs`, `vsf_hal_usart_fifo2req`) | `hal/{vsf_cbmc_hal_driver.h, vsf_usr_cfg.h}` |
| **Component** | `test/spec/cbmc/component/` | 2 (`vsf_usbh_desc`, `vsf_usbh_hub`) | `usb/`, `usb_ext/` (`vsf_cbmc_usb_driver.h`, `vsf_usr_cfg.h`) |

## Prerequisites

- `arm-none-eabi-gcc` (or compatible GCC preprocessor for Cortex-M33 ABI)
- `cbmc` (with `cadical` SAT solver)
- Initialized VSF `PLOOC` submodule (`source/utilities/3rd-party/PLOOC/raw`) for harnesses that include `vsf_utilities.h` / `ooc_class.h`

## Running with CBMC

Each harness is preprocessed against `source/` and its `cfg/<profile>` directory, then checked with `cbmc`:

```bash
# 1. Preprocess harness and required VSF C translation units
arm-none-eabi-gcc -E -std=c11 -mcpu=cortex-m33 -mthumb \
    -Itest/spec/cbmc/cfg/<profile> -Isource -fms-extensions <extra-defines> \
    test/spec/cbmc/<module>/<harness>.c -o <out>/<harness>.i

# 2. Run bounded proof
cbmc --arch armel --os linux --gcc --c11 --unwind <N> \
    --unwinding-assertions --slice-formula --sat-solver cadical \
    <out>/*.i

# 3. Run coverage check (for reachability witnesses)
cbmc --arch armel --os linux --gcc --c11 --unwind <N> \
    --cover cover <out>/*.i
```

> **Note:** Harnesses using PLOOC anonymous struct/union inheritance (`lower_plooc=True` in `run_all.py`) require `-fms-extensions` during preprocessing; when targeting versions of `cbmc` that reject MS anonymous member syntax in `.i` files, expand `union { T use_as__T; T; };` into standard C11 anonymous `struct`/`union` blocks before passing `.i` to `cbmc`.

### Per-Case Sources, Config Profiles, Defines, and Unwind Bounds

| Harness | Config (`cfg/<profile>`) | VSF Sources | Extra Defines / Flags | `--unwind` |
| :--- | :--- | :--- | :--- | ---: |
| `utilities/template/vsf_list_cbmc.c` | `core` | `source/utilities/template/vsf_list.c` | — | 6 |
| `utilities/template/vsf_dlist_cbmc.c` | `core` | `source/utilities/template/vsf_list.c` | — | 6 |
| `utilities/template/vsf_bitmap_cbmc.c` | `core` | `source/utilities/template/vsf_bitmap.c`, `source/hal/arch/vsf_arch_abstraction.c` | — | 34 |
| `utilities/language_extension/vsf_sprintf_cbmc.c` | `core` | `source/utilities/language_extension/simple_sprintf.c` | `-DVSF_CBMC_USE_SPRINTF=1` | 6 |
| `kernel/vsf_eda_cbmc.c` | `core` | `source/kernel/vsf_eda.c`, `source/kernel/vsf_evtq_array.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_KERNEL=1` | 6 |
| `kernel/vsf_eda_sync_cbmc.c` | `core` | `source/kernel/vsf_eda.c`, `source/kernel/vsf_evtq_array.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_KERNEL=1` | 6 |
| `kernel/vsf_teda_cbmc.c` | `core` | `source/kernel/vsf_eda.c`, `source/kernel/vsf_evtq_array.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_KERNEL=1 -DVSF_CBMC_USE_TIMER=1` | 4 |
| `kernel/vsf_os_evtq_list_cbmc.c` | `core_ext` | `source/kernel/vsf_os.c`, `source/kernel/vsf_evtq_list.c`, `source/kernel/vsf_eda_slist_queue.c`, `source/service/pool/vsf_pool.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_OS_EVTQ_LIST=1 -std=gnu11` | 2 |
| `kernel/vsf_eda_bmpevt_cbmc.c` | `edge` | `source/kernel/vsf_eda.c`, `source/kernel/vsf_evtq_array.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_BMPEVT=1 -std=gnu11` | 6 |
| `kernel/vsf_eda_queue_cbmc.c` | `edge` | `source/kernel/vsf_eda.c`, `source/kernel/vsf_evtq_array.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_EDA_QUEUE=1 -DVSF_CBMC_USE_PREEMPT=1 -std=gnu11` | 6 |
| `kernel/vsf_delegate_cbmc.c` | `edge` | `source/utilities/language_extension/delegate.c` | — | 4 |
| `service/fifo/vsf_ring_fifo_cbmc.c` | `core` | `source/utilities/template/vsf_queue.c`, `source/service/simple_stream/fifo_stream/vsf_fifo_stream.c` | — | 8 |
| `service/fifo/vsf_fifo_cbmc.c` | `core_ext` | `source/service/fifo/vsf_fifo.c` | — | 8 |
| `service/pbuf/vsf_pbuf_cbmc.c` | `core_ext` | `source/service/pbuf/vsf_pbuf.c`, `source/service/pbuf/vsf_pbuf_pool.c`, `source/service/pool/vsf_pool.c` | `-DVSF_CBMC_USE_PBUF=1` | 5 |
| `service/pool/vsf_pool_cbmc.c` | `core` | `source/service/pool/vsf_pool.c` | — | 9 |
| `service/simple_stream/vsf_stream_cbmc.c` | `core` | `source/service/simple_stream/fifo_stream/vsf_fifo_stream.c` | — | 6 |
| `service/simple_stream/vsf_mem_stream_cbmc.c` | `core` | — | `-DVSF_CBMC_USE_PREEMPT=1` | 10 |
| `service/simple_stream/vsf_block_stream_cbmc.c` | `core_ext` | `source/service/simple_stream/vsf_simple_stream.c`, `source/service/simple_stream/block_stream/vsf_block_stream.c`, `source/service/fifo/vsf_fifo.c` | — | 2 |
| `service/simple_stream/vsf_queue_stream_cbmc.c` | `core_ext` | `source/service/simple_stream/queue_stream/vsf_queue_stream.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_QUEUE_STREAM=1` | 4 |
| `service/distbus/vsf_distbus_cbmc.c` | `edge` | `source/service/distbus/vsf_distbus.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_DISTBUS=1` | 20 |
| `hal/gpio/vsf_hal_gpio_exti_cbmc.c` | `hal` | `source/hal/driver/common/gpio/exti_gpio.c`, `source/hal/utilities/remap/gpio/vsf_remapped_gpio.c`, `source/utilities/template/vsf_bitmap.c`, `source/hal/arch/vsf_arch_abstraction.c` | `-DVSF_GPIO_CFG_PREFIX=mock -std=gnu11` | 2 |
| `hal/spi/vsf_hal_spi_gpio_cs_cbmc.c` | `hal` | `source/hal/driver/common/spi/spi_common.c`, `source/hal/driver/common/gpio/gpio_common.c`, `source/hal/driver/common/spi/gpio_cs_spi.c` | `-DVSF_SPI_CFG_PREFIX=mock -std=gnu11` | 4 |
| `hal/usart/vsf_hal_usart_fifo2req_cbmc.c` | `hal` | `source/hal/driver/common/usart/fifo2req_usart.c` | `-DVSF_USART_CFG_PREFIX=mock -DVSF_USART_CFG_MULTI_CLASS=0 -DVSF_FIFO2REQ_USART_CFG_MULTI_CLASS=0 -std=gnu11` | 2 |
| `hal/common/vsf_hal_core_dispatch_cbmc.c` | `hal` | `source/hal/driver/common/{usart,flash,dma,adc,timer,pwm,wdt}/*_common.c` | `-std=gnu11` | 2 |
| `component/usb/host/vsf_usbh_desc_cbmc.c` | `usb` | `source/component/usb/host/vsf_usbh.c`, `source/component/usb/host/class/HID/vsf_usbh_HID.c`, `source/utilities/template/vsf_list.c`, `source/utilities/template/vsf_bitmap.c`, `source/hal/arch/vsf_arch_abstraction.c` | `-DVSF_CBMC_USE_USBH=1 -DVSF_CBMC_USE_KERNEL=1 -std=gnu11` | 6 |
| `component/usb/host/class/HUB/vsf_usbh_hub_cbmc.c` | `usb_ext` | `source/component/usb/host/class/HUB/vsf_usbh_HUB.c`, `source/utilities/template/vsf_list.c` | `-DVSF_CBMC_USE_USBH_HUB=1 -DVSF_CBMC_USE_KERNEL=1 -std=gnu11` | 2 |

For `service/heap/`, run `python test/spec/cbmc/service/heap/run.py`.

To run the CI-verified passing suite in parallel:

```bash
python3 test/spec/cbmc/run_all.py -j 8
```

## Monotonic Priority-Lattice Preemption & Mutant Negative-Proof

- Shared preemption model header: `test/spec/cbmc/common/vsf_cbmc_prio_preempt.h` (`VSF_CBMC_PRIO_IDLE`, `VSF_CBMC_PRIO_SCHED`, `VSF_CBMC_PRIO_INT`, `vsf_cbmc_protect_raise()`, `vsf_cbmc_protect_restore()`, `VSF_CBMC_MAYBE_PREEMPT()`, and lock-leak assertions).
- Harnesses with `/* @cbmc ... */` / `/* @cbmc-json {...} */` `"mutants"` directives can be checked via `--verify-mutants` (each mutant must fail CBMC verification; surviving mutants fail the run):

```bash
python3 test/spec/cbmc/run_all.py --case vsf_mem_stream,vsf_eda_queue --verify-mutants --timeout 180
```
