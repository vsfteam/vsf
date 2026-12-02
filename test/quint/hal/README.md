# VSF HAL Formal Specifications (Quint)

Formal contract and concurrency models for VSF HAL common drivers and templates, written in [Quint](https://github.com/informalsystems/quint) and checked with TLC.

## Directory Layout

Each subdirectory mirrors `source/hal/driver/common/<peripheral>/` and `source/hal/driver/common/template/vsf_template_<peripheral>.h`:

- `adc/`, `dac/`, `debug_stream/`, `dma/`, `eth/`, `exti/`, `flash/`, `gpio/`, `i2c/`, `i2s/`, `pm/`, `pwm/`, `rtc/`, `spi/`, `timer/`, `usart/`, `wdt/`

## Default Stub Assertion Contract

Template default stubs in `source/hal/driver/common/*/*_template.inc` intentionally execute `VSF_HAL_ASSERT(0)` in Debug builds so unimplemented optional operations fail fast during development. The graceful `VSF_ERR_NOT_SUPPORT` / `0` return values modeled in the Quint contracts apply to Release paths where assertions are disabled.

## Running Checks

Typecheck all HAL specifications:

```bash
for f in $(find test/quint/hal -name '*.qnt' | sort); do
  quint typecheck "$f"
done
```

Run TLC verification via `test/spec_regress/spec_regress.py`:

```bash
python3 test/spec_regress/spec_regress.py test/spec_regress/hal.yml --repo-root . --list
python3 test/spec_regress/spec_regress.py test/spec_regress/hal.yml --repo-root . --only hal_i2c_abstract_bus,hal_spi_abstract_bus
```
