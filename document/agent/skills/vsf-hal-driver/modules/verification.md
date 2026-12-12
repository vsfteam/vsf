# Four-Level Verification Protocol (L1 → L4)

Progress L1 → L4 without skipping levels; catch structural/protocol bugs offline before claiming physical boards.

| Level | Scope | Environment | Gate / Pass Criterion |
|---|---|---|---|
| **L1** | Offline contract, static checks, Quint & `qgate` | Host Python + `qgate` | `structure.py` + `quality.py` + `audit.py` exit `0`/`2`; `test/spec/scripts/` Quint checks & `qgate style autofix` clean |
| **L2** | PC virtual bus HAL (`vsf/source/hal/driver/vsf/simbus/`) | PC `ctest` (`vsf/test`) | `common_regression` + `driver/common` diff + SimBus dual-track replay (`hal_simbus_*_dual`) pass |
| **L3** | Single-board `vsf_spec_runner` (`vt seq`) + SWD | One board + `vsf-bench` | Focused `hal_spec_<periph>` / `vt seq` passes, then full `vsf-test` passes |
| **L4** | Dual-board physical loopback YAML | `--board A --board B` (`vt_orchestrator.py`) | `test/integration/hal/scenarios/*.yml` (normal + `--swap-roles`) pass |

## L1 — Static Checks, Quint Specs & `qgate`

```bash
SCRIPTS=document/agent/skills/vsf-hal-driver/scripts
python $SCRIPTS/check/skeleton.py <template.c> <driver.c>
python $SCRIPTS/check/structure.py --periph <periph> --side header|source --arch-type auto <file>
python $SCRIPTS/check/quality.py --arch-type auto <file.c> <file.h>
python $SCRIPTS/check/audit.py --chip <Vendor/Chip> --arch-type auto --driver-dir <driver_dir>
pytest $SCRIPTS/tests/test_checkers_multitrack.py
python -m qgate style autofix --files <files...>
```

- Exit codes: `0` = pass, `2` = warnings only, `1`/`3` = error.
- Spec & mutation tooling: `vsf/test/spec/{quint,manifests,scripts}/` (e.g. `test/spec/scripts/c_mutate.py`, Quint models in `test/spec/quint/hal/`).

## L2 — PC Regression & SimBus Dual-Track Replay

```bash
cmake -S vsf/test -B .scratch/vsf_test_build -G Ninja
cmake --build .scratch/vsf_test_build
ctest --test-dir .scratch/vsf_test_build --output-on-failure
```

Covers `test/module/hal/common_regression/` (incl. `test_gpio_cs_spi`), `test/module/hal/driver/common/`, `test/module/hal/spec/`, and `test/integration/hal/vsf_test_hal_simbus_dual.c` (`hal_simbus_spi_dual`, `hal_simbus_i2c_dual`, `hal_simbus_usart_dual`).

## L3 — Single-Board `vsf_spec_runner` (`vt seq`) & SWD

1. Check board leases first: `vsf-bench --list-boards --hardware-map board/hardware-map.yml`.
2. Run focused pipeline (`vsf-bench --pipeline <focused> --hardware-map board/hardware-map.yml`), or interactive `vt seq` commands backed by `source/component/test/vsf_test/{vsf_spec_runner,vsf_spec_seq}.c`.
3. On stall/fault, inspect over SWD: `vsf-bench-debug {live,intc,crash-dump,assert-catch,peripheral} --board <board> --hardware-map board/hardware-map.yml`.

## L4 — Dual-Board YAML Scenarios

Run cross-chip loopback (`at32f435` ↔ `esp32_link`) in both role orientations:

```bash
PYTHONPATH=tools python -m vsf_bench.vsf_test.vt_orchestrator --scenario <vsf-root>/test/integration/hal/scenarios/spi_dual.yml --hardware-map board/hardware-map.yml
PYTHONPATH=tools python -m vsf_bench.vsf_test.vt_orchestrator --scenario <vsf-root>/test/integration/hal/scenarios/spi_dual.yml --swap-roles --hardware-map board/hardware-map.yml
```

Available scenarios in `vsf/test/integration/hal/scenarios/`: `spi_dual.yml`, `i2c_dual.yml`, `usart_dual.yml`, `gpio_sync_dual.yml` (or pipeline `dual_mcu_hal_spi_link_test`). For the full new-chip P0 verification checklist, see [porting](porting.md#new-chip-porting-p0-verification-checklist).
