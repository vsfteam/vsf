# VSF Frama-C ACSL / WP and Eva Proofs

Declarative formal verification harnesses for VSF HAL common drivers, utilities, and templates, using **Frama-C 34.0** (WP + RTE + Alt-Ergo/Z3 and Eva).

## Architecture (Inline Single Source of Truth)

1. **Inline ACSL Contracts in `source/hal/`**
   - Machine-checked `/*@ ... */` preconditions, postconditions, frame (`assigns`), and behavior contracts live **directly inline in `source/hal/`** right above the real C and template functions they specify:
     - `source/hal/arch/vsf_arch_abstraction.h` (`vsf_disable_interrupt` / `vsf_set_interrupt` ghost priority lattice: `0 = idle`, `1..VSF_ACSL_PRIO_SCHED_MAX = EDA/SWI`, `> VSF_ACSL_PRIO_SCHED_MAX = HW ISR mask`, `eff_prio = max(cur_prio, mask_prio)`)
     - `source/hal/driver/common/{rtc,spi,usart,i2c,pwm}/*` (`rtc_common.c`, `fifo2req_spi.c`, `fifo2req_usart.c`, `i2c_request.c`, `pwm_common.c`, `timer_to_pwm.inc`, `vsf_template_spi.h`, `vsf_template_usart.h`)
     - `source/hal/driver/common/{i2c,spi,usart,adc,dac,i2s,dma,timer,pwm}/*_common.c` (public op-table dispatch preconditions)
     - `source/hal/driver/common/{adc,dac,i2s,dma,timer,pwm}/*_template.inc` (template default capability & unsupported-API contracts)
     - `source/hal/utilities/remap/{adc,dac,i2s,dma,pwm}/vsf_remapped_*.c` (remapped target preconditions)
   - Normal compilers and Doxygen ignore `/*@ ... */` comments (`/**` / `/*!` are never used for ACSL).
2. **Shared PLOOC C Preprocessor (`test/spec/scripts/vsf_cpp_plooc.py`)**
   - Shared across both CBMC (`test/spec/cbmc/run_all.py`) and Frama-C (`-cpp-command`).
   - Runs `gcc -E -C` (preserving `/*@ ... */` comments from `source/hal/`) and lowers Microsoft-extension PLOOC inheritance (`union { T use_as__T; T; };`) to standard C11 anonymous blocks.
3. **Thin Verification Harnesses (`test/spec/acsl/hal/` — 1:1 mirror of `source/hal/`)**
   - `test/spec/acsl/hal/` strictly mirrors the `source/hal/` directory tree (`driver/common/{rtc,spi,usart,i2c,adc,dac,i2s,dma,timer,pwm,template}/` and `utilities/remap/{adc,dac,i2s,dma,pwm}/`).
   - `*_wp.c` files act as thin proof harnesses: setting up test stubs, ghost declarations, `#include`ing the real `source/hal/...` implementation, and holding harness-specific mock-oracle forwarding clauses (without duplicating contracts already inline in `source/hal/`).
   - **Indirect call resolution (`-acsl-import`)**: `*_calls.acsl` files use Frama-C's `acsl-import` (`at indirect_call 1: calls ...;`) to bind operation-table and callback function pointers without splicing harness symbols into `source/`.
   - **Shared configuration (`test/spec/acsl/cfg/vsf_usr_cfg.h`)**: Enables all covered HAL modules and provides `VSF_ACSL_COUNT_ASSERTS` for template default assertion counting.
4. **Zero-Manifest Auto-Discovery & Embedded Directives (`run_wp.py`)**
   - `test/spec/acsl/run_wp.py` auto-discovers `**/*_wp.c` and `**/*_eva.c` under `--root` (default: `test/spec/acsl`), auto-pairs sibling `*.acsl` files, and reads embedded `/* @acsl ... */` / `/* @acsl-json {...} */` metadata (`unit`, `mode`, `cpp_args`/`extra_cpp`, `wp_args`/`eva_args`, `functions`, `provers`, `timeout`, and negative `mutants`).
   - `test/spec/acsl/run_wp.py` runs units in parallel, validates `-wp-report-json` (0 failed/timeout goals on positive runs, `>= 1` failed goal on every declared negative mutant), and validates Eva output markers.

Downstream repositories can reuse the shared foundation with zero central manifest files:

```bash
python3 path/to/vsf/test/spec/acsl/run_wp.py \
    --root path/to/private_specs/acsl \
    --source-root path/to/private_repo \
    --cfg-dir path/to/private_cfg \
    --jobs 4
```

## Coverage Status

### Covered in CI (29 units)

| Module (`source/hal/`) | Units | What Is Verified |
| :--- | :--- | :--- |
| **`arch/`** | Shared by `fifo2req_spi`, `bus_usart`, `bus_i2c_request` | `vsf_disable_interrupt` / `vsf_set_interrupt` critical-section priority-lattice frame & state transitions |
| **`driver/common/rtc/`** | `system_rtc`, `eva_rtc` | `_vsf_rtc_is_valid`, `vsf_rtc_tm_is_valid`, `vsf_rtc_tm_is_epoch_time` range contracts + boundary mutants (`weekday_6`, `epoch_1900`) + Eva value analysis |
| **`driver/common/template/`** | `bus_inline_spi`, `bus_inline_usart` | Inline SPI data-width & USART width/break helpers (`vsf_template_spi.h`, `vsf_template_usart.h`) |
| **`driver/common/spi/`** | `fifo2req_spi`, `bus_dispatch_spi` | `cancel_transfer` / `get_transferred_count` + `omit_rx_reset` mutant; 17-API op-table dispatch + `spi_swap_request_buffers` mutant |
| **`driver/common/usart/`** | `bus_usart`, `bus_dispatch_usart` | `fifo2req_usart` `request_rx`/`cancel`/`get_count` + `omit_rx_irq_disable` mutant; 21-API op-table dispatch |
| **`driver/common/i2c/`** | `bus_i2c_request`, `bus_dispatch_i2c` | Per-byte `i2c_request` IRQ progression & master request; 17-API op-table dispatch |
| **`driver/common/pwm/`** | `analog_pwm_conv`, `analog_pwm_timer` | `vsf_pwm_set_{ns,us,ms}` scaling + `wrong_scale` mutant; `timer_to_pwm` `vsf_hw_pwm_set` + `wrong_mask` mutant |
| **`driver/common/{adc,dac,i2s,dma,timer,pwm}/`** | `analog_dispatch_*` (6), `analog_defaults_*` (6) | Op-table dispatch (including `adc_wrong_count` mutant) and template default capabilities/assertions (including `default_timer_wrong_bitlen` mutant) |
| **`utilities/remap/{adc,dac,i2s,dma,pwm}/`** | `analog_remap_*` (5) | Remapped forwarding to target instances + `remap_dma_wrong_address` mutant |

### Not Covered Yet

- Other HAL common drivers (`gpio`, `exti`, `flash`, `wdt`, `eth`, `sdio`, `rng`, `pm`), `multiplex_{i2c,spi,rng}`, `mrequest_i2c`, `usart_stream` (partially covered by CBMC / Quint).
- Vendor MCU drivers (`source/hal/driver/<vendor>/**`) and `source/hal/arch/<vendor>/**`.
- Kernel, service, and component layers (covered by `test/spec/cbmc/` and `test/spec/quint/`).

## Running Locally

```bash
python3 test/spec/acsl/run_wp.py --list
python3 test/spec/acsl/run_wp.py --jobs 4
python3 test/spec/acsl/run_wp.py --unit system_rtc,bus_usart
```
