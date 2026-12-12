# VSF HAL Formal Specifications (Quint)

Formal contract and concurrency models for VSF HAL common drivers and templates, written in [Quint](https://github.com/informalsystems/quint) and checked with TLC.

## Directory Layout

Each subdirectory mirrors `source/hal/driver/common/<peripheral>/` and `source/hal/driver/common/template/vsf_template_<peripheral>.h`:

- `adc/`, `dac/`, `debug_stream/`, `dma/`, `eth/`, `exti/`, `flash/`, `gpio/`, `i2c/`, `i2s/`, `pm/`, `pwm/`, `rtc/`, `spi/`, `timer/`, `usart/`, `wdt/`

## Default Stub Assertion Contract

Template default stubs in `source/hal/driver/common/*/*_template.inc` intentionally execute `VSF_HAL_ASSERT(0)` in Debug builds so unimplemented optional operations fail fast during development. The graceful `VSF_ERR_NOT_SUPPORT` / `0` return values modeled in the Quint contracts apply to Release paths where assertions are disabled.

## Synchronous Cancel & `disable()` Buffer Ownership Contract

VSF HAL defines **synchronous cancel** and **`disable()` `fsm_rt_cpl` ownership release** as the top-level baseline contract across asynchronous peripherals (SPI, USART, I2C, DMA, ADC, DAC, I2S, ETH, Flash):

1. **Failed request**: if a `request` / `start` call returns an error (`!= VSF_ERR_NONE`), buffer ownership never transfers to the driver.
2. **Synchronous `cancel`**: when `cancel_*()` returns `VSF_ERR_NONE`, the driver guarantees hardware/DMA has stopped accessing the buffers, ownership is immediately returned to the caller, and no completion (`CPL`) callback will fire for the cancelled request. Calling `cancel_*()` while idle is idempotent (`VSF_ERR_NONE`), and transferred counts remain queryable until the next request.
3. **`disable()` ownership release**: calling `disable()` while busy is permitted; while `disable()` returns `fsm_rt_on_going`, buffers remain owned by the driver. Once `disable()` returns `fsm_rt_cpl`, hardware/DMA is fully stopped, buffer ownership is unconditionally returned to the caller, and no stale completion callbacks will fire.
4. **`fini()` teardown**: `fini()` releases all remaining buffer ownership and resets internal state.

## Running Checks

Typecheck all HAL specifications:

```bash
for f in $(find test/spec/quint/hal -name '*.qnt' | sort); do
  quint typecheck "$f"
done
```

Run TLC verification via `test/spec/scripts/spec_regress.py`:

```bash
python3 test/spec/scripts/spec_regress.py test/spec/manifests/hal.yml --repo-root . --list
python3 test/spec/scripts/spec_regress.py test/spec/manifests/hal.yml --repo-root . --only hal_i2c_abstract_bus,hal_spi_abstract_bus
```
