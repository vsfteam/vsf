# VSF Frama-C ACSL / WP and Eva Proofs

Declarative formal verification harnesses for VSF HAL common drivers, utilities, and templates, using **Frama-C 34.0** (WP + RTE + Alt-Ergo/Z3 and Eva).

## Architecture (Zero Regex Splicing)

1. **Shared PLOOC C Preprocessor (`test/spec/scripts/vsf_cpp_plooc.py`)**
   - Shared across both CBMC (`test/spec/cbmc/run_all.py`) and Frama-C (`-cpp-command`).
   - Runs `gcc -E -C` (preserving `/*@ ... */` ACSL comments) and lowers Microsoft-extension PLOOC inheritance (`union { T use_as__T; T; };`) to standard C11 anonymous blocks.
2. **Pure C/ACSL Harnesses (`test/spec/acsl/hal/`)**
   - **Declaration-site contract merging**: `*_wp.c` declares function prototypes with `/*@ ... */` contracts and `#include`s the real unmodified `source/hal/...` `.c`/`.inc` file (allowing contracts on both public and `static` helpers with zero source modification).
   - **Indirect call resolution (`-acsl-import`)**: `*_calls.acsl` files use Frama-C's `acsl-import` (`at indirect_call 1: calls ...;`) to bind operation-table and callback function pointers without splicing annotations into `source/`.
   - **Shared configuration (`test/spec/acsl/cfg/vsf_usr_cfg.h`)**: Enables all covered HAL modules and provides `VSF_ACSL_COUNT_ASSERTS` for template default assertion counting.
3. **Declarative Manifest & Shared Runner (`manifest.json` + `run_wp.py`)**
   - `test/spec/acsl/manifest.json` declares all 29 units (`mode`, `files`, `cpp_args`, `wp_args`/`eva_args`, `functions`, `provers`, `timeout`, and negative `mutants`).
   - `test/spec/acsl/run_wp.py` runs units in parallel, validates `-wp-report-json` (0 failed/timeout goals on positive runs, `>= 1` failed goal on every declared negative mutant), and validates Eva output markers.

Downstream repositories can reuse the shared foundation with their own manifest without duplicating Python scripts:

```bash
python3 path/to/vsf/test/spec/acsl/run_wp.py \
    --manifest path/to/private_manifest.json \
    --repo-root path/to/private_repo \
    --jobs 4
```

## Coverage Status

### Covered in CI (29 units)

| Module (`source/hal/`) | Units | What Is Verified |
| :--- | :--- | :--- |
| **`driver/common/rtc/`** | `system_rtc`, `eva_rtc` | `_vsf_rtc_is_valid`, `vsf_rtc_tm_is_valid`, `vsf_rtc_tm_is_epoch_time` range contracts + boundary mutants (`weekday_6`, `epoch_1900`) + Eva value analysis |
| **`driver/common/spi/`** | `fifo2req_spi`, `bus_inline_spi`, `bus_dispatch_spi` | `cancel_transfer` / `get_transferred_count` + `omit_rx_reset` mutant; inline data-width helpers; 17-API op-table dispatch + `spi_swap_request_buffers` mutant |
| **`driver/common/usart/`** | `bus_usart`, `bus_inline_usart`, `bus_dispatch_usart` | `fifo2req_usart` `request_rx`/`cancel`/`get_count` + `omit_rx_irq_disable` mutant; inline width & break helpers; 21-API op-table dispatch |
| **`driver/common/i2c/`** | `bus_i2c_request`, `bus_dispatch_i2c` | Per-byte `i2c_request` IRQ progression & master request; 17-API op-table dispatch |
| **`driver/common/pwm/`** | `analog_pwm_conv`, `analog_pwm_timer` | `vsf_pwm_set_{ns,us,ms}` scaling + `wrong_scale` mutant; `timer_to_pwm` `vsf_hw_pwm_set` + `wrong_mask` mutant |
| **`driver/common/{adc,dac,i2s,dma,timer,pwm}/`** | `analog_dispatch_*` (6), `analog_defaults_*` (6) | Op-table dispatch (including `adc_wrong_count` mutant) and template default capabilities/assertions (including `default_timer_wrong_bitlen` mutant) |
| **`utilities/remap/{adc,dac,i2s,dma,pwm}/`** | `analog_remap_*` (5) | Remapped forwarding to target instances + `remap_dma_wrong_address` mutant |

> Note: `test/spec/acsl/hal/spi/fifo2req_spi/` is preserved untouched from upstream; `fifo2req_spi_wp.c` provides the manifest-driven equivalent without requiring `.git` history.

### Not Covered Yet

- Other HAL common drivers (`gpio`, `exti`, `flash`, `wdt`, `eth`, `sdio`, `rng`, `pm`), `multiplex_{i2c,spi,rng}`, `mrequest_i2c`, `usart_stream` (partially covered by CBMC / Quint).
- Vendor MCU drivers (`source/hal/driver/<vendor>/**`) and `source/hal/arch/**`.
- Kernel, service, and component layers (covered by `test/spec/cbmc/` and `test/spec/quint/`).

## Running Locally

```bash
python3 test/spec/acsl/run_wp.py --list
python3 test/spec/acsl/run_wp.py --jobs 4
python3 test/spec/acsl/run_wp.py --unit system_rtc,bus_usart
```
