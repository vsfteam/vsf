# VSF HAL 3-Tier Spec-Driven Test Framework

Offline-generated, table-driven 3-tier test architecture covering all **18 VSF HAL peripherals**:
`adc, dac, dma, eth, exti, flash, gpio, i2c, i2s, pm, pwm, rng, rtc, sdio, spi, timer, usart, wdt`.

## Layout

| Tier | Location | Purpose | Target |
| :--- | :--- | :--- | :--- |
| **Shared Micro-Engine** | `source/component/test/vsf_test/vsf_spec_runner.{h,c}` | Declarative step runner (`VSF_SPEC_STEP_*`) & `vsf_spec_find_inst` | `vsf_test` |
| **Unit** | `test/unit/hal/test_hal_unit_<p>.c` | Template instantiation (`<p>_template.inc`), default capability & struct checks | `test_hal_unit_all` |
| **Module (Spec)** | `test/module/hal/spec/vsf_test_hal_spec_<p>.{h,c}` | Portable contract suites (lifecycle, capability, IRQ isolation, cancel/busy ownership) | `test_hal_spec_all` |
| **PC Spec-Mock** | `test/module/hal/spec/mock/hal_spec_mock_driver.{h,c}` | Host-side spec-compliant mock backends for all 18 peripherals | `test_hal_spec_all` |
| **Integration** | `test/integration/hal/vsf_test_hal_integ_<scenario>.c` | Paired & cross-peripheral integration scenarios (15 scenarios, all 18 peripherals) | `test_hal_integ_all` |
| **Differential C Harnesses** | `test/spec/diff/<domain>/` | Quint-coupled differential C harnesses & ITF trace replay drivers (`*_diff`, `*_itf_replay`) | `vsf_*_diff`, `vsf_mrequest_i2c_itf_replay` |
| **Catalog & Profiles** | `test/spec/manifests/hal_test_catalog.yml`, `test/spec/manifests/profiles/*.yml` | Single source of truth for generator & board capability filtering | `gen_hal_tests.py` |

## Declarative Step Tables

Module spec cases are pure data tables using `VSF_SPEC_STEP_*` macros executed by `vsf_spec_run_case()`:

```c
static const vsf_spec_step_t __steps_cancel_transfer_idempotent_no_stale_cb[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(4),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_BUSY(1),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CANCEL(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_EXPECT_CB(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};
```

On PC, `VSF_SPEC_STEP_EXPECT_CPL_EVENT(...)` / `VSF_SPEC_STEP_INJECT_ERR_EVENT(...)` triggers simulated completion/error IRQs via the registered mock hook. On real MCU boards, suites bind directly to board-registered `vsf_test_inst_t` handles (`"<p>"` or `"hal.<p>"`) and gracefully `VSF_TEST_SKIP` if an instance or capability is absent.

## Generator Usage (`test/spec/scripts/gen_hal_tests.py`)

```bash
# Regenerate all 18 peripherals across unit, module, and integration tiers
python test/spec/scripts/gen_hal_tests.py --all

# Verify checked-in files match generator + catalog (CI drift gate)
python test/spec/scripts/gen_hal_tests.py --check

# Generate subset by peripheral, tier, profile, or board capability YAML
python test/spec/scripts/gen_hal_tests.py --periph spi,i2c,gpio --tier module
python test/spec/scripts/gen_hal_tests.py --board test/spec/manifests/profiles/at32f435.yml --out-dir out/hal_tests
python test/spec/scripts/gen_hal_tests.py --profile bootstrap --tier unit

# Convert a Quint ITF trace into a static vsf_spec_step_t[] snippet
python test/spec/scripts/gen_hal_tests.py --itf path/to/trace.itf.json --periph spi --case itf_trace_0
```

## Zero-Manifest Auto-Discovery & External-Repo `--root` Usage

All three formal verification runners support `--root <spec_dir>` and `--source-root <src_dir>` for zero-manifest auto-discovery (both for standalone downstream repositories and for drop-in files alongside existing manifests without merge conflicts):

- **CBMC (`test/spec/cbmc/run_all.py`)**:
  - Discovers `**/*_cbmc.c` under `--root` (auto-enabled when `manifest.json` is absent or merged without duplicates when `--discover` / default discovery runs).
  - Derives `case` by stripping `_cbmc.c` and `group` from the first relative directory segment (`default` at top level).
  - Optional top-of-file directives: `/* @cbmc cfg=usb_ext unwind=10 defines=FOO=1,BAR extra_args=-std=gnu11 mutant=name:file:find->replace */` and `/* @cbmc-json {"mutants": [...]} */`.
  - External repo example: `python test/spec/cbmc/run_all.py --root path/to/cbmc_specs --source-root path/to/repo --cfg-dir path/to/cfg --list`
- **Frama-C ACSL WP (`test/spec/acsl/run_wp.py`)**:
  - Discovers `**/*_wp.c` under `--root` and auto-pairs sibling `*.acsl` files in the same directory (stem-matched when multiple `*_wp.c` share a directory).
  - Optional top-of-file directives: `/* @acsl unit=my_unit timeout=15 provers=qed,alt-ergo,z3 functions=fn1,fn2 extra_cpp=-DFOO=1 mutant=name:file:old->new */` and `/* @acsl-json {...} */`.
  - External repo example: `python test/spec/acsl/run_wp.py --root path/to/acsl_specs --source-root path/to/repo --cfg-dir path/to/cfg --list`
- **Quint (`test/spec/scripts/spec_regress.py`)**:
  - Accepts a directory path or `--root <dir>` (standalone or merged alongside a `.yml`/`.json` manifest via `--root`/`--discover`) to auto-discover `**/*.qnt`.
  - Parses `module <name>` declarations (skipping `const`-parameterized `*_core` and pure type modules), auto-classifying `_mut_` / `_m_` / `mut_` modules as `expect: violation` and others as `expect: pass`.
  - Optional header directives: `// @quint module=<name> expect=pass|violation invariant=<inv> smoke=true` (supports `--smoke` filtering).
  - External repo example: `python test/spec/scripts/spec_regress.py --root path/to/quint_specs --source-root path/to/repo --list`
