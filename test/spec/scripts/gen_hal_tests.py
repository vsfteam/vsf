#!/usr/bin/env python3
"""Offline 3-Tier Spec-Driven HAL Test Generator for VSF.

Generates clean, table-driven C test files from test/spec/manifests/hal_test_catalog.yml:
  - Unit layer:        test/unit/hal/test_hal_unit_<p>.c
  - Module spec layer: test/module/hal/spec/vsf_test_hal_spec_<p>.{h,c}
  - Integration layer: test/integration/hal/vsf_test_hal_integ_<scenario>.c
  - Quint ITF replay:  --itf <trace.itf.json> --periph <p> --case <name>
"""

import argparse
import json
import os
import sys
from pathlib import Path

try:
    import yaml
except ImportError:
    yaml = None

ALL_PERIPHS = [
    "adc", "dac", "dma", "eth", "exti", "flash", "gpio", "i2c", "i2s",
    "pm", "pwm", "rng", "rtc", "sdio", "spi", "timer", "usart", "wdt",
]

APACHE_HEADER = """\
/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/
"""

def _assert_u16_arg0(val, op_name: str):
    if isinstance(val, bool):
        raise ValueError(f"{op_name} arg0 cannot be bool: {val!r}")
    if isinstance(val, int):
        if val < 0 or val > 0xFFFF:
            raise ValueError(f"{op_name} direct arg0 exceeds 16-bit limit (0..0xFFFF): {val}")
        return val
    s = str(val).strip()
    try:
        ival = int(s, 0)
    except ValueError:
        return val
    if ival < 0 or ival > 0xFFFF:
        raise ValueError(f"{op_name} direct arg0 exceeds 16-bit limit (0..0xFFFF): {val!r}")
    return val


def _is_sym_len(val) -> bool:
    return isinstance(val, str) and val.strip().startswith("VSF_SPEC_LEN_")


def _step_start_xfer(a):
    a0 = a[0] if len(a) > 0 else 0
    a1 = a[1] if len(a) > 1 else 0
    if _is_sym_len(a0):
        return f"VSF_SPEC_STEP_START_XFER_SYM({a0}, {a1})"
    _assert_u16_arg0(a0, "START_XFER")
    return f"VSF_SPEC_STEP_START_XFER({a0}, {a1})"


def _step_flash_rw(op_name: str, a):
    a0 = a[0] if len(a) > 0 else 0
    a1 = a[1] if len(a) > 1 else 0
    if _is_sym_len(a0):
        return f"VSF_SPEC_STEP_{op_name}_SYM({a0}, {a1})"
    _assert_u16_arg0(a0, op_name)
    return f"VSF_SPEC_STEP_{op_name}({a0}, {a1})"


def _step_expect_len(op_name: str, a):
    a0 = a[0] if a else 0
    if _is_sym_len(a0):
        return f"VSF_SPEC_STEP_{op_name}_SYM({a0})"
    _assert_u16_arg0(a0, op_name)
    return f"VSF_SPEC_STEP_{op_name}({a0})"


def _step_u16_only(op_name: str, macro_name: str, default_val, a):
    a0 = a[0] if a else default_val
    _assert_u16_arg0(a0, op_name)
    return f"{macro_name}({a0})"


def _step_u16_u32(op_name: str, macro_name: str, a):
    a0 = a[0] if len(a) > 0 else 0
    a1 = a[1] if len(a) > 1 else 0
    _assert_u16_arg0(a0, op_name)
    return f"{macro_name}({a0}, {a1})"


def _step_wait_cb(a):
    a0 = a[0] if a else 50
    _assert_u16_arg0(a0, "WAIT_CB")
    mask = a[1] if len(a) > 1 else "0u"
    return f"VSF_SPEC_STEP_WAIT_CB({a0}, {mask})"


def _step_sim_hw_event(a):
    a0 = a[0] if a else 1
    _assert_u16_arg0(a0, "SIM_HW_EVENT")
    if isinstance(a0, int) and a0 == 2:
        return f"VSF_SPEC_STEP_INJECT_ERR_EVENT({a0})"
    return f"VSF_SPEC_STEP_EXPECT_CPL_EVENT({a0})"


STEP_MACROS = {
    "INIT": lambda a: f"VSF_SPEC_STEP_INIT({a[0] if a else 0})",
    "FINI": lambda a: "VSF_SPEC_STEP_FINI()",
    "ENABLE": lambda a: "VSF_SPEC_STEP_ENABLE()",
    "DISABLE": lambda a: "VSF_SPEC_STEP_DISABLE()",
    "DISABLE_ONCE": lambda a: "VSF_SPEC_STEP_DISABLE_ONCE()",
    "IRQ_ENABLE": lambda a: f"VSF_SPEC_STEP_IRQ_ENABLE({a[0] if a else 0})",
    "IRQ_DISABLE": lambda a: f"VSF_SPEC_STEP_IRQ_DISABLE({a[0] if a else 0})",
    "CAP_CHECK": lambda a: f"VSF_SPEC_STEP_CAP_CHECK({a[0] if a else 0})",
    "START_XFER": _step_start_xfer,
    "CANCEL": lambda a: "VSF_SPEC_STEP_CANCEL()",
    "EXPECT_CPL_EVENT": lambda a: _step_u16_only("EXPECT_CPL_EVENT", "VSF_SPEC_STEP_EXPECT_CPL_EVENT", 1, a),
    "INJECT_ERR_EVENT": lambda a: _step_u16_only("INJECT_ERR_EVENT", "VSF_SPEC_STEP_INJECT_ERR_EVENT", 2, a),
    "SIM_HW_EVENT": _step_sim_hw_event,
    "WAIT_CB": _step_wait_cb,
    "DELAY_MS": lambda a: _step_u16_only("DELAY_MS", "VSF_SPEC_STEP_DELAY_MS", 1, a),
    "EXPECT_BUSY": lambda a: _step_u16_only("EXPECT_BUSY", "VSF_SPEC_STEP_EXPECT_BUSY", 0, a),
    "EXPECT_CB": lambda a: _step_u16_only("EXPECT_CB", "VSF_SPEC_STEP_EXPECT_CB", 0, a),
    "EXPECT_ERR": lambda a: f"VSF_SPEC_STEP_EXPECT_ERR({a[0] if a else 0})",
    "EXPECT_DATA": lambda a: _step_expect_len("EXPECT_DATA", a),
    "EXPECT_TX_CNT": lambda a: _step_expect_len("EXPECT_TX_CNT", a),
    "CUSTOM": lambda a: _step_u16_u32("CUSTOM", "VSF_SPEC_STEP_CUSTOM", a),
    "SET_PATTERN": lambda a: f"VSF_SPEC_STEP_SET_PATTERN({a[0] if a else 0})",
    "FLASH_ERASE_SECTOR": lambda a: f"VSF_SPEC_STEP_FLASH_ERASE_SECTOR({a[0] if a else 0})",
    "FLASH_WRITE": lambda a: _step_flash_rw("FLASH_WRITE", a),
    "FLASH_READ": lambda a: _step_flash_rw("FLASH_READ", a),
    "SET_SEED": lambda a: f"VSF_SPEC_STEP_SET_SEED({a[0] if a else 0})",
    "RAND_RANGE": lambda a: _step_u16_u32("RAND_RANGE", "VSF_SPEC_STEP_RAND_RANGE", a),
    "LOOP_BEGIN": lambda a: _step_u16_only("LOOP_BEGIN", "VSF_SPEC_STEP_LOOP_BEGIN", 1, a),
    "LOOP_END": lambda a: "VSF_SPEC_STEP_LOOP_END()",
    "SIGNAL_PEER": lambda a: _step_u16_u32("SIGNAL_PEER", "VSF_SPEC_STEP_SIGNAL_PEER", a),
    "WAIT_PEER": lambda a: _step_u16_u32("WAIT_PEER", "VSF_SPEC_STEP_WAIT_PEER", a),
}

# Exact per-peripheral reimplement disable flags needed by <p>_template.inc for unit checks
UNIT_REIMPL_MACROS = {
    "adc": [
        "VSF_ADC_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_ADC_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_ADC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_ADC_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "dac": [
        "VSF_DAC_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_DAC_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_DAC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_DAC_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "dma": [
        "VSF_DMA_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_DMA_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_DMA_CFG_REIMPLEMENT_API_SG_CONFIG_DESC ENABLED",
        "VSF_DMA_CFG_REIMPLEMENT_API_SG_START ENABLED",
        "VSF_DMA_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_DMA_CFG_REIMPLEMENT_API_CHANNEL_GET_CONFIGURATION ENABLED",
        "VSF_DMA_CFG_REIMPLEMENT_API_CHANNEL_ACQUIRE_FROM_ALL ENABLED",
    ],
    "eth": [
        "VSF_ETH_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_ETH_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_ETH_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "exti": [
        "VSF_EXTI_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
        "VSF_EXTI_CFG_REIMPLEMENT_API_CTRL ENABLED",
    ],
    "flash": [
        "VSF_FLASH_CFG_CAPABILITY_MAX_SIZE (64u * 1024u)",
        "VSF_FLASH_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_FLASH_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_FLASH_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_FLASH_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "gpio": [
        "VSF_GPIO_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_SET_INPUT ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_SET_OUTPUT ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_SWITCH_DIRECTION ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_SET ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_CLEAR ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_OUTPUT_AND_SET ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_OUTPUT_AND_CLEAR ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_GET_PIN_CONFIGURATION ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_READ_OUTPUT_REGISTER ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_PORTS_CONFIG_PIN ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_PORTS_CONFIG_PINS ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_EXTI_IRQ_GET_CONFIGURATION ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_EXTI_IRQ_CLEAR ENABLED",
        "VSF_GPIO_CFG_REIMPLEMENT_API_CTRL ENABLED",
    ],
    "i2c": [
        "VSF_I2C_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_I2C_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_I2C_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_I2C_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "i2s": [
        "VSF_I2S_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_I2S_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_I2S_CFG_REIMPLEMENT_API_TX_GET_CONFIGURATION ENABLED",
        "VSF_I2S_CFG_REIMPLEMENT_API_RX_GET_CONFIGURATION ENABLED",
        "VSF_I2S_CFG_REIMPLEMENT_API_CTRL ENABLED",
    ],
    "pm": [
        "VSF_PM_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
    ],
    "pwm": [
        "VSF_PWM_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_PWM_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_PWM_CFG_REIMPLEMENT_API_IRQ_ENABLE ENABLED",
        "VSF_PWM_CFG_REIMPLEMENT_API_IRQ_DISABLE ENABLED",
        "VSF_PWM_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
        "VSF_PWM_CFG_REIMPLEMENT_API_CTRL ENABLED",
    ],
    "rng": [
        "VSF_RNG_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_RNG_CFG_REIMPLEMENT_API_CTRL ENABLED",
    ],
    "rtc": [
        "VSF_RTC_CFG_CAPABILITY_IRQ_MASK VSF_RTC_IRQ_ALL_BITS_MASK",
        "VSF_RTC_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_RTC_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_RTC_CFG_REIMPLEMENT_API_CTRL ENABLED",
    ],
    "sdio": [
        "VSF_SDIO_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_SDIO_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_SDIO_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_SDIO_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "spi": [
        "VSF_SPI_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_SPI_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_SPI_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_SPI_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "timer": [
        "VSF_TIMER_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_STATUS ENABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL ENABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_GET_COUNTER ENABLED",
        "VSF_TIMER_CFG_REIMPLEMENT_API_SET_COUNTER ENABLED",
    ],
    "usart": [
        "VSF_USART_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_USART_CFG_REIMPLEMENT_API_REQUEST ENABLED",
        "VSF_USART_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_USART_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
        "VSF_USART_CFG_REIMPLEMENT_API_IRQ_CLEAR ENABLED",
    ],
    "wdt": [
        "VSF_WDT_CFG_REIMPLEMENT_API_CAPABILITY DISABLED",
        "VSF_WDT_CFG_REIMPLEMENT_API_CTRL ENABLED",
        "VSF_WDT_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED",
    ],
}


def load_yaml(path: Path) -> dict:
    if yaml is None:
        raise RuntimeError("PyYAML is required to load catalog/profile YAML files")
    with open(path, "r", encoding="utf-8") as f:
        return yaml.safe_load(f)


def gen_unit_c(periph: str, entry: dict) -> str:
    P = periph.upper()
    inc_path = entry["template_inc"].replace("source/", "")
    uc = entry.get("unit_checks", {})
    cap_field = uc.get("cap_field", "__none__")
    cap_expect = uc.get("cap_expect", 0)
    cap_field2 = uc.get("cap_field2")
    cap_expect2 = uc.get("cap_expect2")

    macros = [
        f"#define VSF_{P}_CFG_IMP_PREFIX         vsf_mockunit",
        f"#define VSF_{P}_CFG_IMP_UPCASE_PREFIX  VSF_MOCKUNIT",
        f"#define VSF_{P}_CFG_IMP_EXTERN_OP      DISABLED",
    ] + [f"#define {m}" for m in UNIT_REIMPL_MACROS[periph]]

    if periph == "pm":
        type_block = (
            "typedef struct vsf_pm_capability_t {\n"
            "    uint32_t power_domain_mask;\n"
            "} vsf_pm_capability_t;\n\n"
            "typedef struct vsf_mockunit_pm_t {\n"
            "    uint32_t dummy;\n"
            "} vsf_mockunit_pm_t;"
        )
        run_body = (
            "    vsf_mockunit_pm_t dev;\n"
            "    memset(&dev, 0, sizeof(dev));\n"
            "    vsf_pm_capability_t cap = vsf_mockunit_pm_capability(&dev);\n"
            "    VSF_TEST_ASSERT_EQ(cap.power_domain_mask, 0u);"
        )
    elif periph == "exti":
        type_block = (
            f"typedef struct vsf_mockunit_{periph}_t {{\n"
            f"    vsf_{periph}_t use_as__vsf_{periph}_t;\n"
            f"}} vsf_mockunit_{periph}_t;"
        )
        run_body = (
            "    VSF_TEST_ASSERT(sizeof(vsf_exti_t) > 0u);\n"
            "    VSF_TEST_ASSERT(sizeof(vsf_exti_capability_t) > 0u);\n"
            "    VSF_TEST_ASSERT(sizeof(vsf_exti_status_t) > 0u);"
        )
    else:
        type_block = (
            f"typedef struct vsf_mockunit_{periph}_t {{\n"
            f"    vsf_{periph}_t use_as__vsf_{periph}_t;\n"
            f"}} vsf_mockunit_{periph}_t;"
        )
        checks = [
            f"    vsf_mockunit_{periph}_t dev;",
            "    memset(&dev, 0, sizeof(dev));",
            f"    vsf_{periph}_capability_t cap = vsf_mockunit_{periph}_capability(&dev);",
            f"    VSF_TEST_ASSERT(sizeof(vsf_{periph}_t) > 0u);",
            f"    VSF_TEST_ASSERT(sizeof(cap) > 0u);",
        ]
        if cap_field != "__none__":
            checks.append(f"    VSF_TEST_ASSERT_EQ((uint32_t)cap.{cap_field}, {cap_expect}u);")
        if cap_field2 is not None:
            checks.append(f"    VSF_TEST_ASSERT_EQ((uint32_t)cap.{cap_field2}, {cap_expect2}u);")
        run_body = "\n".join(checks)

    macros_str = "\n".join(macros)
    extra_inc = '#include "hal/driver/common/template/vsf_template_exti.h"\n' if periph == "exti" else ""
    return f"""{APACHE_HEADER}
/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
{extra_inc}#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

{type_block}

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_unit_{periph}_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ INCLUDES ======================================*/

{macros_str}
#include "{inc_path}"

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_unit_{periph} = {{
    .name       = "hal_unit_{periph}",
    .tags       = "unit,hal,{periph}",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_unit_{periph}_run,
}};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_unit_{periph});

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_unit_{periph}_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
{run_body}
}}
"""


def _spec_adapter_block(periph: str) -> str:
    """Return concise, portable per-peripheral exec_step adapter calling real vsf_<p>_* HAL APIs."""
    if periph in ("adc", "dac", "eth", "i2c", "spi", "usart"):
        # Standard lifecycle + irq + async transfer + status peripherals
        isr_sigs = {
            "adc": "static void __vsf_hal_spec_adc_isr(void *target_ptr, vsf_adc_t *dev_ptr, vsf_adc_irq_mask_t irq_mask)",
            "dac": "static void __vsf_hal_spec_dac_isr(void *target_ptr, vsf_dac_t *dev_ptr, vsf_dac_irq_mask_t irq_mask)",
            "eth": "static void __vsf_hal_spec_eth_isr(void *target_ptr, vsf_eth_t *dev_ptr, vsf_eth_irq_mask_t irq_mask)",
            "i2c": "static void __vsf_hal_spec_i2c_isr(void *target_ptr, vsf_i2c_t *dev_ptr, vsf_i2c_irq_mask_t irq_mask)",
            "spi": "static void __vsf_hal_spec_spi_isr(void *target_ptr, vsf_spi_t *dev_ptr, vsf_spi_irq_mask_t irq_mask)",
            "usart": "static void __vsf_hal_spec_usart_isr(void *target_ptr, vsf_usart_t *dev_ptr, vsf_usart_irq_mask_t irq_mask)",
        }
        cfg_inits = {
            "adc": "vsf_adc_cfg_t cfg = { .mode = (vsf_adc_mode_t)step->arg1, .isr = { __vsf_hal_spec_adc_isr, state, vsf_arch_prio_0 }, .clock_hz = 1000000u };",
            "dac": "vsf_dac_cfg_t cfg = { .isr = { __vsf_hal_spec_dac_isr, state, vsf_arch_prio_0 } };",
            "eth": "vsf_eth_cfg_t cfg = { .mode = (vsf_eth_mode_t)step->arg1, .isr = { __vsf_hal_spec_eth_isr, state, vsf_arch_prio_0 } };",
            "i2c": (
                "long param_clk = vsf_test_param_get_int(\"clock_hz\", 0L);\n"
                "        uint32_t clk_hz = (param_clk > 0L) ? (uint32_t)param_clk : ((step->arg1 > 0u) ? step->arg1 : 100000u);\n"
                "        long param_addr = vsf_test_param_get_int(\"addr\", 0L);\n"
                "        uint16_t saddr = (param_addr > 0L) ? (uint16_t)param_addr : ((state->custom_buf[0] != 0u) ? (uint16_t)state->custom_buf[0] : 0x50u);\n"
                "        state->clock_hz = clk_hz;\n"
                "        state->custom_buf[0] = (uint8_t)saddr;\n"
                "        vsf_i2c_mode_t spd = (clk_hz >= 400000u) ? VSF_I2C_SPEED_FAST_MODE : VSF_I2C_SPEED_STANDARD_MODE;\n"
                "        vsf_i2c_mode_t dir = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? VSF_I2C_MODE_SLAVE : VSF_I2C_MODE_MASTER;\n"
                "        vsf_i2c_cfg_t cfg = { .mode = dir | spd | VSF_I2C_ADDR_7_BITS, .clock_hz = clk_hz, .slave_addr = saddr, .isr = { __vsf_hal_spec_i2c_isr, state, vsf_arch_prio_0 } };"
            ),
            "spi": (
                "static const vsf_spi_mode_t __spi_modes[4] = { VSF_SPI_MODE_0, VSF_SPI_MODE_1, VSF_SPI_MODE_2, VSF_SPI_MODE_3 };\n"
                "        uint32_t mode_idx = (state->spi_mode < 4u) ? state->spi_mode : 0u;\n"
                "        vsf_spi_mode_t dir_mode = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? VSF_SPI_SLAVE : VSF_SPI_MASTER;\n"
                "        vsf_spi_mode_t cs_mode = (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? VSF_SPI_CS_HARDWARE_MODE : VSF_SPI_CS_SOFTWARE_MODE;\n"
                "        vsf_spi_cfg_t cfg = { .mode = dir_mode | VSF_SPI_DATASIZE_8 | cs_mode | __spi_modes[mode_idx] | VSF_SPI_MSB_FIRST, .clock_hz = state->clock_hz, .isr = { __vsf_hal_spec_spi_isr, state, vsf_arch_prio_0 } };"
            ),
            "usart": (
                "long param_baud = vsf_test_param_get_int(\"baudrate\", 0L);\n"
                "        uint32_t baud = (param_baud > 0L) ? (uint32_t)param_baud : ((step->arg1 > 0u) ? step->arg1 : 115200u);\n"
                "        state->clock_hz = baud;\n"
                "        state->custom_buf[0] = 0u;\n"
                "        state->custom_buf[1] = 0u;\n"
                "        state->custom_buf[2] = 0u;\n"
                "        state->custom_buf[3] = 0u;\n"
                "        vsf_usart_cfg_t cfg = { .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE, .baudrate = baud, .isr = { __vsf_hal_spec_usart_isr, state, vsf_arch_prio_0 } };"
            ),
        }
        xfer_calls = {
            "adc": "state->tx_len = step->arg0;\n        return vsf_adc_channel_request(dev, state->rx_buf, step->arg0);",
            "dac": "state->tx_len = step->arg0;\n        return vsf_dac_channel_request(dev, state->tx_buf, step->arg0);",
            "eth": "state->tx_len = step->arg0;\n        vsf_eth_send_buf_desc_t desc = { .payload = state->tx_buf, .len = step->arg0 };\n        return vsf_eth_send_request(dev, &desc);",
            "i2c": (
                "uint16_t addr = (state->custom_buf[0] != 0u) ? (uint16_t)state->custom_buf[0] : 0x50u;\n"
                "        state->tx_len = step->arg0;\n"
                "        if (step->arg1 == 0u) {\n"
                "            state->last_read_len = 0u;\n"
                "            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->tx_buf : NULL);\n"
                "        } else if (step->arg1 == 1u) {\n"
                "            state->last_read_len = step->arg0;\n"
                "            if (step->arg0 > 0u) { memset(state->rx_buf, 0, step->arg0); }\n"
                "            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_READ | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->rx_buf : NULL);\n"
                "        } else if (step->arg1 == 2u) {\n"
                "            state->last_read_len = step->arg0;\n"
                "            if (step->arg0 > 0u) { memset(state->rx_buf, 0, step->arg0); }\n"
                "            return vsf_i2c_slave_request(dev, false, (uint_fast16_t)step->arg0, state->rx_buf);\n"
                "        } else if (step->arg1 == 3u) {\n"
                "            state->last_read_len = 0u;\n"
                "            return vsf_i2c_slave_request(dev, true, (uint_fast16_t)step->arg0, state->tx_buf);\n"
                "        } else if (step->arg1 == 4u) {\n"
                "            state->last_read_len = 0u;\n"
                "            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->tx_buf : NULL);\n"
                "        } else if (step->arg1 == 5u) {\n"
                "            state->last_read_len = step->arg0;\n"
                "            if (step->arg0 > 0u) { memset(state->rx_buf, 0, step->arg0); }\n"
                "            return vsf_i2c_master_request(dev, addr, VSF_I2C_CMD_READ | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP, (uint_fast16_t)step->arg0, (step->arg0 > 0u) ? state->rx_buf : NULL);\n"
                "        }\n"
                "        return VSF_ERR_INVALID_PARAMETER;"
            ),
            "spi": "state->tx_len = step->arg0;\n        return vsf_spi_request_transfer(dev, state->tx_buf, state->rx_buf, step->arg0);",
            "usart": (
                "vsf_usart_capability_t cap = vsf_usart_capability(dev);\n"
                "        uint32_t xlen = vsf_spec_resolve_sym_len(step->arg0, step->flags, cap.txfifo_depth, 1u, VSF_SPEC_BUF_SIZE);\n"
                "        if (step->arg1 == 1u) {\n"
                "            state->last_read_len = xlen;\n"
                "            state->custom_buf[1] = 1u;\n"
                "            state->custom_buf[2] = 0u;\n"
                "            if (xlen > 0u) { memset(state->rx_buf, 0, xlen); }\n"
                "            return vsf_usart_request_rx(dev, state->rx_buf, xlen);\n"
                "        } else if (step->arg1 == 2u) {\n"
                "            state->tx_len = xlen;\n"
                "            state->custom_buf[1] = 2u;\n"
                "            return vsf_usart_request_tx(dev, state->tx_buf, xlen);\n"
                "        }\n"
                "        state->tx_len = xlen;\n"
                "        state->custom_buf[1] = 0u;\n"
                "        return vsf_usart_request_tx(dev, state->tx_buf, xlen);"
            ),
        }
        cancel_calls = {
            "spi": "return vsf_spi_cancel_transfer(dev);",
            "usart": "return vsf_usart_cancel_tx(dev);",
        }.get(periph, "return VSF_ERR_NONE;")

        if periph == "eth":
            cap_irq_field = "cap.support_irq_mask"
            busy_case = "state->busy = (uint8_t)vsf_eth_status(dev).use_as__vsf_peripheral_status_t.is_busy;\n        return VSF_ERR_NONE;"
        else:
            cap_irq_field = "cap.irq_mask"
            busy_case = f"state->busy = (uint8_t)vsf_{periph}_status(dev).is_busy;\n        return VSF_ERR_NONE;"

        extra_custom = ""
        sync_fn = ""
        if periph == "spi":
            extra_custom = (
                "    case VSF_SPEC_OP_CUSTOM:\n"
                "        if ((step->arg0 == 1u) && !vsf_spec_is_mock(state->spec_runner) && (state->loopback == 0u)) {\n"
                '            *skip_reason = "no_loopback";\n'
                "        } else if (step->arg0 == 2u) {\n"
                "            if (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) {\n"
                "#ifdef VSF_HW_SPI_CTRL_GET_SLAVE_ARMED\n"
                "                bool armed = false;\n"
                "                uint64_t t0_us = vsf_test_uptime_us();\n"
                "                uint32_t polls = 0u;\n"
                "                while (true) {\n"
                "                    if ((vsf_spi_ctrl(dev, VSF_HW_SPI_CTRL_GET_SLAVE_ARMED, &armed) != VSF_ERR_NONE) || armed) {\n"
                "                        break;\n"
                "                    }\n"
                "                    if (vsf_test_has_uptime()) {\n"
                "                        if ((vsf_test_uptime_us() - t0_us) >= 200000ULL) {\n"
                "                            break;\n"
                "                        }\n"
                "                    } else if (polls >= 200u) {\n"
                "                        break;\n"
                "                    }\n"
                "                    vsf_test_delay_ms(1u);\n"
                "                    if ((state->runner != NULL) && (state->runner->engine != NULL) &&\n"
                "                        (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {\n"
                "                        state->runner->engine->port->wdt_feed();\n"
                "                    }\n"
                "                    polls++;\n"
                "                }\n"
                "                VSF_TEST_ASSERT(armed);\n"
                "#endif\n"
                "                state->armed_ts_us = vsf_test_uptime_us();\n"
                '                const char *txn = vsf_test_param_get("txn", NULL);\n'
                "                if ((txn != NULL) && (txn[0] != '\\0')) {\n"
                '                    VSF_TEST_STEP("armed", "role=slave mode=%lu txn=%s", (unsigned long)state->spi_mode, txn);\n'
                "                } else {\n"
                '                    VSF_TEST_STEP("armed", "role=slave mode=%lu", (unsigned long)state->spi_mode);\n'
                "                }\n"
                "            }\n"
                "        } else if (step->arg0 == 3u) {\n"
                "            if (state->role == (uint32_t)VSF_SPEC_ROLE_MASTER) {\n"
                "                return vsf_spi_cs_active(dev, 0u);\n"
                "            }\n"
                "        } else if (step->arg0 == 4u) {\n"
                "            if (state->role == (uint32_t)VSF_SPEC_ROLE_MASTER) {\n"
                "                return vsf_spi_cs_inactive(dev, 0u);\n"
                "            }\n"
                "        }\n"
                "        return VSF_ERR_NONE;\n"
            )
            sync_fn = (
                "\nstatic void __vsf_hal_spec_spi_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)\n"
                "{\n"
                "    vsf_spi_t *dev = (vsf_spi_t *)inst_ptr;\n"
                "    uint_fast32_t tx_cnt = 0u;\n"
                "    uint_fast32_t rx_cnt = 0u;\n"
                "    vsf_spi_get_transferred_count(dev, &tx_cnt, &rx_cnt);\n"
                "    state->actual_tx_cnt = (uint32_t)tx_cnt;\n"
                "    state->actual_rx_cnt = (uint32_t)rx_cnt;\n"
                "    state->rx_len = (uint32_t)rx_cnt;\n"
                "}\n"
            )
        elif periph == "i2c":
            extra_custom = (
                "    case VSF_SPEC_OP_CUSTOM:\n"
                '        if ((step->arg0 == 1u) && !vsf_spec_is_mock(state->spec_runner) && (vsf_test_param_get_int("peer", 0L) == 0L)) {\n'
                '            *skip_reason = "no_peer";\n'
                "        } else if (step->arg0 == 2u) {\n"
                "            state->armed_ts_us = vsf_test_uptime_us();\n"
                "            if (state->runner != NULL) {\n"
                '                const char *txn = vsf_test_param_get("txn", NULL);\n'
                "                if ((txn != NULL) && (txn[0] != '\\0')) {\n"
                '                    VSF_TEST_STEP("armed", "role=%s hz=%lu addr=0x%02x txn=%s",\n'
                '                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",\n'
                "                                  (unsigned long)state->clock_hz, (unsigned)state->custom_buf[0], txn);\n"
                "                } else {\n"
                '                    VSF_TEST_STEP("armed", "role=%s hz=%lu addr=0x%02x",\n'
                '                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",\n'
                "                                  (unsigned long)state->clock_hz, (unsigned)state->custom_buf[0]);\n"
                "                }\n"
                "            }\n"
                "        } else if (step->arg0 == 3u) {\n"
                "            if ((step->arg1 == 0u) || (step->arg1 > VSF_SPEC_BUF_SIZE)) {\n"
                "                return VSF_ERR_INVALID_PARAMETER;\n"
                "            }\n"
                "            memset(state->rx_buf, 0, step->arg1);\n"
                "            state->last_read_len = step->arg1;\n"
                "            return vsf_i2c_slave_request(dev, false, (uint_fast16_t)step->arg1, state->rx_buf);\n"
                "        } else if ((step->arg0 == 4u) || (step->arg0 == 6u)) {\n"
                "            uint32_t exp_mask = step->arg1;\n"
                "            if (exp_mask == 1u) {\n"
                "                exp_mask = (step->arg0 == 6u) ? (uint32_t)VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK\n"
                "                                              : (uint32_t)VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;\n"
                "            } else if (exp_mask == 2u) {\n"
                "                exp_mask = (uint32_t)VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE;\n"
                "            }\n"
                "            if ((state->cb_mask_accum & exp_mask) != exp_mask) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "            if ((step->arg0 == 6u) && ((state->cb_mask_accum & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) != 0u)) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "            state->cb_cnt = 0u;\n"
                "            state->cb_mask_accum = 0u;\n"
                "            state->evt_head = 0u;\n"
                "            state->evt_tail = 0u;\n"
                "            state->evt_count = 0u;\n"
                "            state->xfer_active = 0u;\n"
                "        } else if (step->arg0 == 5u) {\n"
                "            state->custom_buf[0] = (uint8_t)(step->arg1 & 0x7Fu);\n"
                "        } else if (step->arg0 == 7u) {\n"
                "            if (step->arg1 == 0u) {\n"
                "                state->cb_cnt = 0u;\n"
                "                state->cb_mask_accum = 0u;\n"
                "                state->evt_head = 0u;\n"
                "                state->evt_tail = 0u;\n"
                "                state->evt_count = 0u;\n"
                "                state->xfer_active = 0u;\n"
                "            } else if ((state->cb_mask_accum & step->arg1) != step->arg1) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "        } else if (step->arg0 == 8u) {\n"
                "            if ((step->arg1 == 0u) || (step->arg1 > VSF_SPEC_BUF_SIZE)) {\n"
                "                return VSF_ERR_INVALID_PARAMETER;\n"
                "            }\n"
                "            if (memcmp(state->rx_buf, state->rx_expect_buf, step->arg1) != 0) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "            state->rx_len = step->arg1;\n"
                "            state->actual_rx_cnt = step->arg1;\n"
                "        }\n"
                "        return VSF_ERR_NONE;\n"
            )
            sync_fn = (
                "\nstatic void __vsf_hal_spec_i2c_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)\n"
                "{\n"
                "    vsf_i2c_t *dev = (vsf_i2c_t *)inst_ptr;\n"
                "    if (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) {\n"
                "        uint_fast16_t cnt = vsf_i2c_slave_get_transferred_count(dev);\n"
                "        if (state->last_read_len > 0u) {\n"
                "            state->rx_len = (uint32_t)cnt;\n"
                "            state->actual_rx_cnt = (uint32_t)cnt;\n"
                "        } else {\n"
                "            state->actual_tx_cnt = (uint32_t)cnt;\n"
                "        }\n"
                "        return;\n"
                "    }\n"
                "    uint_fast16_t cnt = vsf_i2c_master_get_transferred_count(dev);\n"
                "    if (state->last_read_len > 0u) {\n"
                "        state->rx_len = (uint32_t)cnt;\n"
                "        state->actual_rx_cnt = (uint32_t)cnt;\n"
                "    } else {\n"
                "        state->actual_tx_cnt = (uint32_t)cnt;\n"
                "    }\n"
                "}\n"
            )
        elif periph == "usart":
            extra_custom = (
                "    case VSF_SPEC_OP_CUSTOM:\n"
                "        if (step->arg0 == 1u) {\n"
                "            vsf_usart_capability_t cap = vsf_usart_capability(dev);\n"
                "            uint32_t rlen = (step->arg1 > 0u) ? step->arg1 : (uint32_t)cap.rxfifo_depth;\n"
                "            if ((rlen == 0u) || (rlen > VSF_SPEC_BUF_SIZE)) {\n"
                "                return VSF_ERR_INVALID_PARAMETER;\n"
                "            }\n"
                "            memset(state->rx_buf, 0, rlen);\n"
                "            state->last_read_len = rlen;\n"
                "            state->custom_buf[1] = 2u;\n"
                "            state->custom_buf[2] = 0u;\n"
                "            return vsf_usart_request_rx(dev, state->rx_buf, rlen);\n"
                "        } else if (step->arg0 == 2u) {\n"
                "            state->armed_ts_us = vsf_test_uptime_us();\n"
                "            if (state->runner != NULL) {\n"
                '                const char *txn = vsf_test_param_get("txn", NULL);\n'
                "                if ((txn != NULL) && (txn[0] != '\\0')) {\n"
                '                    VSF_TEST_STEP("armed", "role=%s baud=%lu txn=%s",\n'
                '                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",\n'
                "                                  (unsigned long)state->clock_hz, txn);\n"
                "                } else {\n"
                '                    VSF_TEST_STEP("armed", "role=%s baud=%lu",\n'
                '                                  (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) ? "slave" : "master",\n'
                "                                  (unsigned long)state->clock_hz);\n"
                "                }\n"
                "            }\n"
                "        } else if (step->arg0 == 3u) {\n"
                "            return vsf_usart_ctrl(dev, VSF_USART_CTRL_SEND_BREAK, NULL);\n"
                "        } else if (step->arg0 == 4u) {\n"
                "            uint8_t dummy[32];\n"
                "            while (vsf_usart_rxfifo_read(dev, dummy, sizeof(dummy)) > 0u) {\n"
                "            }\n"
                "            state->cb_cnt = 0u;\n"
                "            state->cb_mask_accum = 0u;\n"
                "            state->evt_head = 0u;\n"
                "            state->evt_tail = 0u;\n"
                "            state->evt_count = 0u;\n"
                "            state->xfer_active = 0u;\n"
                "            state->custom_buf[2] = 0u;\n"
                "            state->custom_buf[3] = 0u;\n"
                "        } else if (step->arg0 == 5u) {\n"
                "            uint32_t exp_mask = step->arg1;\n"
                "            if (exp_mask == 1u) {\n"
                "                exp_mask = (uint32_t)(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);\n"
                "            } else if (exp_mask == 2u) {\n"
                "                if (state->custom_buf[3] == 0u) {\n"
                "                    return VSF_ERR_FAIL;\n"
                "                }\n"
                "                exp_mask = (uint32_t)VSF_USART_IRQ_MASK_BREAK_ERR;\n"
                "            }\n"
                "            if ((state->cb_mask_accum & exp_mask) != exp_mask) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "        } else if (step->arg0 == 6u) {\n"
                "            int_fast32_t rcnt = vsf_usart_get_rx_count(dev);\n"
                "            if ((rcnt < 0) || ((uint32_t)rcnt != step->arg1) || (step->arg1 > VSF_SPEC_BUF_SIZE)) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "            if (memcmp(state->rx_buf, state->rx_expect_buf, step->arg1) != 0) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "            state->rx_len = (uint32_t)rcnt;\n"
                "            state->actual_rx_cnt = (uint32_t)rcnt;\n"
                "        } else if (step->arg0 == 7u) {\n"
                "            uint32_t limit_ms = (step->arg1 > 0u) ? step->arg1 : 50u;\n"
                "            uint64_t t0_us = vsf_test_uptime_us();\n"
                "            uint32_t polls = 0u;\n"
                "            while (vsf_usart_status(dev).is_tx_busy != 0u) {\n"
                "                if (vsf_test_has_uptime()) {\n"
                "                    if ((vsf_test_uptime_us() - t0_us) >= ((uint64_t)limit_ms * 1000ULL)) {\n"
                "                        return VSF_ERR_FAIL;\n"
                "                    }\n"
                "                } else if (polls >= limit_ms) {\n"
                "                    return VSF_ERR_FAIL;\n"
                "                }\n"
                "                vsf_test_delay_ms(1u);\n"
                "                polls++;\n"
                "            }\n"
                "            state->busy = 0u;\n"
                "        } else if (step->arg0 == 8u) {\n"
                "            uint32_t limit_ms = (step->arg1 > 0u) ? step->arg1 : 1000u;\n"
                "            uint64_t t0_us = vsf_test_uptime_us();\n"
                "            uint32_t polls = 0u;\n"
                "            while (state->custom_buf[3] == 0u) {\n"
                "                if (vsf_test_has_uptime()) {\n"
                "                    if ((vsf_test_uptime_us() - t0_us) >= ((uint64_t)limit_ms * 1000ULL)) {\n"
                "                        return VSF_ERR_FAIL;\n"
                "                    }\n"
                "                } else if (polls >= limit_ms) {\n"
                "                    return VSF_ERR_FAIL;\n"
                "                }\n"
                "                vsf_test_delay_ms(1u);\n"
                "                if ((state->runner != NULL) && (state->runner->engine != NULL) &&\n"
                "                    (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {\n"
                "                    state->runner->engine->port->wdt_feed();\n"
                "                }\n"
                "                polls++;\n"
                "            }\n"
                "        } else if (step->arg0 == 9u) {\n"
                "            uint32_t limit_ms = (step->arg1 > 0u) ? step->arg1 : 2000u;\n"
                "            uint32_t need = (uint32_t)(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);\n"
                "            uint64_t t0_us = vsf_test_uptime_us();\n"
                "            uint32_t polls = 0u;\n"
                "            while ((state->cb_mask_accum & need) != need) {\n"
                "                if (vsf_test_has_uptime()) {\n"
                "                    if ((vsf_test_uptime_us() - t0_us) >= ((uint64_t)limit_ms * 1000ULL)) {\n"
                "                        return VSF_ERR_FAIL;\n"
                "                    }\n"
                "                } else if (polls >= limit_ms) {\n"
                "                    return VSF_ERR_FAIL;\n"
                "                }\n"
                "                vsf_test_delay_ms(1u);\n"
                "                if ((state->runner != NULL) && (state->runner->engine != NULL) &&\n"
                "                    (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {\n"
                "                    state->runner->engine->port->wdt_feed();\n"
                "                }\n"
                "                polls++;\n"
                "            }\n"
                "            if (state->evt_overflow != 0u) {\n"
                "                return VSF_ERR_FAIL;\n"
                "            }\n"
                "            __vsf_hal_spec_usart_sync_cnt(dev, state);\n"
                '            VSF_TEST_METRIC("tx_cnt", "%lu", (unsigned long)state->actual_tx_cnt);\n'
                '            VSF_TEST_METRIC("rx_cnt", "%lu", (unsigned long)state->actual_rx_cnt);\n'
                "            if ((state->armed_ts_us > 0u) && vsf_test_has_uptime()) {\n"
                "                uint64_t elapsed_us = vsf_test_uptime_us() - state->armed_ts_us;\n"
                '                VSF_TEST_METRIC("xfer_us", "%llu", (unsigned long long)elapsed_us);\n'
                "                state->armed_ts_us = 0u;\n"
                "            }\n"
                "            state->evt_head = 0u;\n"
                "            state->evt_tail = 0u;\n"
                "            state->evt_count = 0u;\n"
                "            state->busy = 0u;\n"
                "            state->xfer_active = 0u;\n"
                "        }\n"
                "        return VSF_ERR_NONE;\n"
            )
            sync_fn = (
                "\nstatic void __vsf_hal_spec_usart_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)\n"
                "{\n"
                "    vsf_usart_t *dev = (vsf_usart_t *)inst_ptr;\n"
                "    int_fast32_t tx_cnt = vsf_usart_get_tx_count(dev);\n"
                "    int_fast32_t rx_cnt = vsf_usart_get_rx_count(dev);\n"
                "    state->actual_tx_cnt = (tx_cnt >= 0) ? (uint32_t)tx_cnt : 0u;\n"
                "    state->actual_rx_cnt = (rx_cnt >= 0) ? (uint32_t)rx_cnt : 0u;\n"
                "    if ((state->last_read_len > 0u) || (state->custom_buf[1] == 1u) || (state->custom_buf[1] == 2u)) {\n"
                "        state->rx_len = state->actual_rx_cnt;\n"
                "    }\n"
                "}\n"
            )

        init_ret = f"return vsf_{periph}_init(dev, &cfg);"
        if periph == "spi":
            init_ret = (
                "vsf_err_t err = vsf_spi_init(dev, &cfg);\n"
                "        if ((err == VSF_ERR_NONE) && (state->role == (uint32_t)VSF_SPEC_ROLE_MASTER)) {\n"
                "            vsf_spi_cfg_t actual_cfg = { 0 };\n"
                "            if (vsf_spi_get_configuration(dev, &actual_cfg) == VSF_ERR_NONE) {\n"
                '                VSF_TEST_METRIC("sck_hz", "%lu", (unsigned long)actual_cfg.clock_hz);\n'
                "            }\n"
                "        }\n"
                "        return err;"
            )

        isr_body = "    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);\n"
        if periph == "i2c":
            isr_body = (
                "    vsf_i2c_irq_mask_t terminal = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE\n"
                "                                | VSF_I2C_IRQ_MASK_MASTER_ERR\n"
                "                                | VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE;\n"
                "    vsf_spec_on_irq(state, (uint32_t)irq_mask, (irq_mask & terminal) != 0);\n"
            )
        elif periph == "usart":
            isr_body = (
                "    bool clear_busy = true;\n"
                "    if ((irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) != 0) {\n"
                "        state->custom_buf[3]++;\n"
                "    }\n"
                "    if ((state->custom_buf[1] == 2u) && ((irq_mask & VSF_USART_IRQ_MASK_BREAK_ERR) == 0)) {\n"
                "        if ((irq_mask & VSF_USART_IRQ_MASK_RX_CPL) != 0) {\n"
                "            state->custom_buf[2] |= 1u;\n"
                "        }\n"
                "        if ((irq_mask & VSF_USART_IRQ_MASK_TX_CPL) != 0) {\n"
                "            state->custom_buf[2] |= 2u;\n"
                "        }\n"
                "        clear_busy = ((state->custom_buf[2] & 3u) == 3u);\n"
                "    }\n"
                "    vsf_spec_on_irq(state, (uint32_t)irq_mask, clear_busy);\n"
            )

        irq_en_stmt = f"vsf_{periph}_irq_enable(dev, (vsf_{periph}_irq_mask_t)step->arg1); return VSF_ERR_NONE;"
        if periph == "i2c":
            irq_en_stmt = (
                "{\n"
                "        vsf_i2c_irq_mask_t m = (vsf_i2c_irq_mask_t)step->arg1;\n"
                "        if (step->arg1 == 0u) {\n"
                "            vsf_i2c_capability_t cap = vsf_i2c_capability(dev);\n"
                "            if (state->role == (uint32_t)VSF_SPEC_ROLE_SLAVE) {\n"
                "                m = (vsf_i2c_irq_mask_t)(cap.irq_mask & VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE);\n"
                "            } else {\n"
                "                m = (vsf_i2c_irq_mask_t)(cap.irq_mask & (VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR));\n"
                "            }\n"
                "        }\n"
                "        vsf_i2c_irq_enable(dev, m);\n"
                "        return VSF_ERR_NONE;\n"
                "    }"
            )
        elif periph == "usart":
            irq_en_stmt = (
                "{\n"
                "        vsf_usart_irq_mask_t m = (vsf_usart_irq_mask_t)step->arg1;\n"
                "        if (step->arg1 == 0u) {\n"
                "            vsf_usart_capability_t cap = vsf_usart_capability(dev);\n"
                "            m = (vsf_usart_irq_mask_t)(cap.irq_mask & (VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_BREAK_ERR));\n"
                "        }\n"
                "        vsf_usart_irq_enable(dev, m);\n"
                "        return VSF_ERR_NONE;\n"
                "    }"
            )

        return (
            f"{isr_sigs[periph]}\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            f"{isr_body}"
            "}\n"
            f"{sync_fn}\n"
            f"static vsf_err_t __vsf_hal_spec_{periph}_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            f"    vsf_{periph}_t *dev = (vsf_{periph}_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_CAP_CHECK: {\n"
            f"        vsf_{periph}_capability_t cap = vsf_{periph}_capability(dev);\n"
            f"        if ((step->arg1 != 0u) && ({cap_irq_field} == 0u)) {{\n"
            f'            *skip_reason = "cap:{periph}";\n'
            "        }\n"
            "        return VSF_ERR_NONE;\n"
            "    }\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            f"        {cfg_inits[periph]}\n"
            f"        {init_ret}\n"
            "    }\n"
            f"    case VSF_SPEC_OP_FINI: vsf_{periph}_fini(dev); return VSF_ERR_NONE;\n"
            f"    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_{periph}_enable(dev));\n"
            f"    case VSF_SPEC_OP_DISABLE:\n"
            f"    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_{periph}_disable(dev));\n"
            f"    case VSF_SPEC_OP_IRQ_ENABLE: {irq_en_stmt}\n"
            f"    case VSF_SPEC_OP_IRQ_DISABLE: vsf_{periph}_irq_disable(dev, (vsf_{periph}_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            f"    case VSF_SPEC_OP_START_XFER: {xfer_calls[periph]}\n"
            f"    case VSF_SPEC_OP_CANCEL: {cancel_calls}\n"
            f"    case VSF_SPEC_OP_EXPECT_BUSY: {busy_case}\n"
            f"{extra_custom}"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "dma":
        return (
            "static void __vsf_hal_spec_dma_isr(void *target_ptr, vsf_dma_t *dev_ptr, int8_t ch, vsf_dma_irq_mask_t irq_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    VSF_UNUSED_PARAM(ch);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);\n"
            "}\n\n"
            "static void __vsf_hal_spec_dma_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)\n"
            "{\n"
            "    vsf_dma_t *dev = (vsf_dma_t *)inst_ptr;\n"
            "    uint8_t ch = (uint8_t)(uintptr_t)state->user_ptr;\n"
            "    uint32_t cnt = vsf_dma_channel_get_transferred_count(dev, ch);\n"
            "    state->actual_tx_cnt = cnt;\n"
            "    state->actual_rx_cnt = cnt;\n"
            "    state->rx_len = cnt;\n"
            "}\n\n"
            "static bool __vsf_hal_spec_dma_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)\n"
            "{\n"
            "    vsf_dma_t *dev = (vsf_dma_t *)inst_ptr;\n"
            "    uint8_t ch = (uint8_t)(uintptr_t)state->user_ptr;\n"
            "    if (state->xfer_active != 0u) {\n"
            "        vsf_err_t cancel_err = vsf_dma_channel_cancel(dev, ch);\n"
            "        VSF_UNUSED_PARAM(cancel_err);\n"
            "        uint32_t polls = 0u;\n"
            "        while (vsf_dma_channel_status(dev, ch).is_busy && (polls < timeout_ms)) {\n"
            "            vsf_test_delay_ms(1u);\n"
            "            if ((state->runner != NULL) && (state->runner->engine != NULL) && (state->runner->engine->port != NULL) && (state->runner->engine->port->wdt_feed != NULL)) {\n"
            "                state->runner->engine->port->wdt_feed();\n"
            "            }\n"
            "            polls++;\n"
            "        }\n"
            "        if (vsf_dma_channel_status(dev, ch).is_busy) {\n"
            "            return false;\n"
            "        }\n"
            "        state->xfer_active = 0u;\n"
            "    }\n"
            "    if (state->aux_acquired != 0u) {\n"
            "        vsf_dma_channel_release(dev, ch);\n"
            "        state->aux_acquired = 0u;\n"
            "    }\n"
            "    if (state->inited != 0u) {\n"
            "        vsf_dma_fini(dev);\n"
            "        state->inited = 0u;\n"
            "    }\n"
            "    return true;\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_dma_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_dma_t *dev = (vsf_dma_t *)inst_ptr;\n"
            "    uint8_t ch = (uint8_t)(uintptr_t)state->user_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_dma_cfg_t cfg = { .prio = vsf_arch_prio_0 };\n"
            "        return vsf_dma_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_dma_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_CUSTOM: {\n"
            "        if ((step->arg0 == 1u) || (step->arg0 == 3u)) {\n"
            "            vsf_dma_channel_hint_t hint = { .channel = (int8_t)step->arg1, .prio = vsf_arch_prio_0 };\n"
            "            vsf_err_t err = vsf_dma_channel_acquire(dev, &hint);\n"
            "            if (err != VSF_ERR_NONE) { return err; }\n"
            "            state->user_ptr = (void *)(uintptr_t)(uint8_t)hint.channel;\n"
            "            state->aux_acquired = 1u;\n"
            "            vsf_dma_channel_mode_t mode = (step->arg0 == 3u)\n"
            "                ? (VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_NO_CHANGE | VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1)\n"
            "                : (VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT | VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1);\n"
            "            vsf_dma_channel_cfg_t ch_cfg = { .mode = mode, .isr = { __vsf_hal_spec_dma_isr, state }, .irq_mask = VSF_DMA_IRQ_MASK_CPL, .prio = vsf_arch_prio_0 };\n"
            "            return vsf_dma_channel_config(dev, (uint8_t)hint.channel, &ch_cfg);\n"
            "        }\n"
            "        vsf_dma_channel_release(dev, ch);\n"
            "        state->aux_acquired = 0u;\n"
            "        return VSF_ERR_NONE;\n"
            "    }\n"
            "    case VSF_SPEC_OP_START_XFER: {\n"
            "        uint32_t cnt = vsf_spec_resolve_sym_len(step->arg0, step->flags, 1u, 1u, VSF_SPEC_BUF_SIZE);\n"
            "        if (vsf_spec_is_mock(state->spec_runner) && (cnt > (uint32_t)VSF_SPEC_BUF_SIZE)) {\n"
            "            cnt = (uint32_t)VSF_SPEC_BUF_SIZE;\n"
            "        }\n"
            "        state->tx_len = (cnt <= (uint32_t)VSF_SPEC_BUF_SIZE) ? cnt : (uint32_t)VSF_SPEC_BUF_SIZE;\n"
            "        return vsf_dma_channel_start(dev, ch, (vsf_dma_addr_t)state->tx_buf, (vsf_dma_addr_t)state->rx_buf, cnt);\n"
            "    }\n"
            "    case VSF_SPEC_OP_CANCEL: return vsf_dma_channel_cancel(dev, ch);\n"
            "    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_dma_channel_status(dev, ch).is_busy; return VSF_ERR_NONE;\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "exti":
        return (
            "static void __vsf_hal_spec_exti_isr(void *target_ptr, vsf_exti_t *dev_ptr, vsf_exti_channel_mask_t ch_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)ch_mask, false);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_exti_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_exti_t *dev = (vsf_exti_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_err_t err = vsf_exti_init(dev);\n"
            "        if (err != VSF_ERR_NONE) { return err; }\n"
            "        vsf_exti_channel_cfg_t ch_cfg = { .mode = VSF_EXTI_MODE_RISING, .handler_fn = __vsf_hal_spec_exti_isr, .target_ptr = state, .prio = vsf_arch_prio_0 };\n"
            "        return vsf_exti_config_channels(dev, 1u, &ch_cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_exti_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_IRQ_ENABLE: return vsf_exti_irq_enable(dev, (vsf_exti_channel_mask_t)step->arg1);\n"
            "    case VSF_SPEC_OP_IRQ_DISABLE: return vsf_exti_irq_disable(dev, (vsf_exti_channel_mask_t)step->arg1);\n"
            "    case VSF_SPEC_OP_CUSTOM: return vsf_exti_trigger(dev, (vsf_exti_channel_mask_t)step->arg1);\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "flash":
        return (
            "static void __vsf_hal_spec_flash_isr(void *target_ptr, vsf_flash_t *dev_ptr, vsf_flash_irq_mask_t irq_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);\n"
            "}\n\n"
            "static const vsf_board_flash_test_region_t *__vsf_hal_spec_flash_safe_region(const vsf_spec_flash_ctx_t *fctx, const char **skip_reason)\n"
            "{\n"
            "    const vsf_board_flash_test_region_t *region = vsf_spec_flash_get_region(fctx);\n"
            "    if ((region == NULL) || (region->size == 0u)) {\n"
            '        *skip_reason = "flash_unsafe_region";\n'
            "        return NULL;\n"
            "    }\n"
            "    return region;\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_flash_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    vsf_flash_t *dev = (vsf_flash_t *)inst_ptr;\n"
            "    vsf_spec_flash_ctx_t *fctx = (state->spec_runner != NULL) ? (vsf_spec_flash_ctx_t *)state->spec_runner->ext_ctx : NULL;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_flash_cfg_t cfg = { .isr = { __vsf_hal_spec_flash_isr, state, vsf_arch_prio_0 } };\n"
            "        return vsf_flash_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_flash_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_flash_enable(dev));\n"
            "    case VSF_SPEC_OP_DISABLE:\n"
            "    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_flash_disable(dev));\n"
            "    case VSF_SPEC_OP_IRQ_ENABLE: vsf_flash_irq_enable(dev, (vsf_flash_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_IRQ_DISABLE: vsf_flash_irq_disable(dev, (vsf_flash_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_FLASH_ERASE_SECTOR: {\n"
            "        if ((fctx != NULL) && !vsf_spec_flash_consume_erase(fctx)) { return VSF_ERR_NOT_ENOUGH_RESOURCES; }\n"
            "        const vsf_board_flash_test_region_t *region = __vsf_hal_spec_flash_safe_region(fctx, skip_reason);\n"
            "        if (region == NULL) { return VSF_ERR_NONE; }\n"
            "        vsf_flash_capability_t cap = vsf_flash_capability(dev);\n"
            "        uint32_t esz = (cap.erase_sector_size > 0u) ? cap.erase_sector_size : 4096u;\n"
            "        uint32_t wsz = (cap.write_sector_size > 0u) ? cap.write_sector_size : 1u;\n"
            "        uint32_t rel_off = step->arg1;\n"
            "        if (!vsf_spec_flash_validate_rel_region(rel_off, esz, region->offset, region->size, esz, region->size)) {\n"
            "            return VSF_ERR_INVALID_RANGE;\n"
            "        }\n"
            "        vsf_err_t err = vsf_flash_erase_one_sector(dev, region->offset + rel_off);\n"
            "        if (err == VSF_ERR_NONE) {\n"
            "            vsf_spec_flash_clear_erased(fctx, rel_off, esz, wsz);\n"
            "        }\n"
            "        return err;\n"
            "    }\n"
            "    case VSF_SPEC_OP_FLASH_WRITE: {\n"
            "        const vsf_board_flash_test_region_t *region = __vsf_hal_spec_flash_safe_region(fctx, skip_reason);\n"
            "        if (region == NULL) { return VSF_ERR_NONE; }\n"
            "        uint32_t rel_off = step->arg1;\n"
            "        if ((rel_off >= region->size) || (rel_off > (UINT32_MAX - region->offset))) {\n"
            "            return VSF_ERR_INVALID_RANGE;\n"
            "        }\n"
            "        vsf_flash_capability_t cap = vsf_flash_capability(dev);\n"
            "        uint32_t wsz = (cap.write_sector_size > 0u) ? cap.write_sector_size : 1u;\n"
            "        uint32_t align = (cap.none_sector_aligned_write != 0u) ? 1u : wsz;\n"
            "        uint32_t rem = region->size - rel_off;\n"
            "        uint32_t len = vsf_spec_resolve_sym_len(step->arg0, step->flags, align, align, rem);\n"
            "        if (!vsf_spec_flash_validate_rel_region(rel_off, len, region->offset, region->size, align, VSF_SPEC_BUF_SIZE)) {\n"
            "            return VSF_ERR_INVALID_RANGE;\n"
            "        }\n"
            "        if (!vsf_spec_flash_check_written(fctx, rel_off, len, wsz)) {\n"
            "            return VSF_ERR_FAIL;\n"
            "        }\n"
            "        uint32_t cb_before = state->cb_cnt;\n"
            "        state->tx_len = len;\n"
            "        vsf_err_t err = (len > wsz)\n"
            "            ? vsf_flash_write_multi_sector(dev, region->offset + rel_off, state->tx_buf, len)\n"
            "            : vsf_flash_write_one_sector(dev, region->offset + rel_off, state->tx_buf, len);\n"
            "        if ((err == VSF_ERR_NONE) && (state->allow_sync_cb == 0u) && (state->cb_cnt != cb_before)) {\n"
            "            return VSF_ERR_FAIL;\n"
            "        }\n"
            "        if (err == VSF_ERR_NONE) {\n"
            "            vsf_spec_flash_mark_written(fctx, rel_off, len, wsz);\n"
            "        }\n"
            "        return err;\n"
            "    }\n"
            "    case VSF_SPEC_OP_FLASH_READ: {\n"
            "        const vsf_board_flash_test_region_t *region = __vsf_hal_spec_flash_safe_region(fctx, skip_reason);\n"
            "        if (region == NULL) { return VSF_ERR_NONE; }\n"
            "        uint32_t rel_off = step->arg1;\n"
            "        if ((rel_off >= region->size) || (rel_off > (UINT32_MAX - region->offset))) {\n"
            "            return VSF_ERR_INVALID_RANGE;\n"
            "        }\n"
            "        vsf_flash_capability_t cap = vsf_flash_capability(dev);\n"
            "        uint32_t wsz = (cap.write_sector_size > 0u) ? cap.write_sector_size : 1u;\n"
            "        uint32_t ralign = (cap.none_sector_aligned_read != 0u) ? 1u : wsz;\n"
            "        uint32_t rem = region->size - rel_off;\n"
            "        uint32_t rlen = vsf_spec_resolve_sym_len(step->arg0, step->flags, ralign, ralign, rem);\n"
            "        if (!vsf_spec_flash_validate_rel_region(rel_off, rlen, region->offset, region->size, ralign, VSF_SPEC_BUF_SIZE)) {\n"
            "            return VSF_ERR_INVALID_RANGE;\n"
            "        }\n"
            "        memset(state->rx_buf, 0, rlen);\n"
            "        uint32_t cb_before = state->cb_cnt;\n"
            "        vsf_err_t err = (rlen > wsz)\n"
            "            ? vsf_flash_read_multi_sector(dev, region->offset + rel_off, state->rx_buf, rlen)\n"
            "            : vsf_flash_read_one_sector(dev, region->offset + rel_off, state->rx_buf, rlen);\n"
            "        if ((err == VSF_ERR_NONE) && (state->allow_sync_cb == 0u) && (state->cb_cnt != cb_before)) {\n"
            "            return VSF_ERR_FAIL;\n"
            "        }\n"
            "        if (err == VSF_ERR_NONE) {\n"
            "            state->rx_len = rlen;\n"
            "            state->last_read_len = rlen;\n"
            "        }\n"
            "        return err;\n"
            "    }\n"
            "    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_flash_status(dev).is_busy; return VSF_ERR_NONE;\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "gpio":
        return (
            "static vsf_err_t __vsf_hal_spec_gpio_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    vsf_gpio_t *dev = (vsf_gpio_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_CAP_CHECK: {\n"
            "        vsf_gpio_capability_t cap = vsf_gpio_capability(dev);\n"
            '        if ((step->arg1 != 0u) && (cap.pin_count == 0u)) { *skip_reason = "cap:gpio"; }\n'
            "        return VSF_ERR_NONE;\n"
            "    }\n"
            "    case VSF_SPEC_OP_CUSTOM:\n"
            "        if (!vsf_spec_is_mock(state->spec_runner)) {\n"
            '            *skip_reason = "no_loopback";\n'
            "            return VSF_ERR_NONE;\n"
            "        }\n"
            "        if (step->arg0 == 1u) {\n"
            "            vsf_gpio_set_output(dev, (vsf_gpio_pin_mask_t)step->arg1);\n"
            "        } else if (step->arg0 == 2u) {\n"
            "            vsf_gpio_write(dev, 0x05u, (vsf_gpio_pin_mask_t)step->arg1);\n"
            "            vsf_gpio_pin_mask_t rd = vsf_gpio_read(dev);\n"
            "            state->rx_len = ((rd & 0x05u) == (step->arg1 & 0x05u)) ? 1u : 0u;\n"
            "            state->rx_buf[0] = state->tx_buf[0];\n"
            "        } else if (step->arg0 == 3u) {\n"
            "            vsf_gpio_toggle(dev, (vsf_gpio_pin_mask_t)step->arg1);\n"
            "            vsf_gpio_clear(dev, 0x02u);\n"
            "            vsf_gpio_pin_mask_t rd = vsf_gpio_read(dev);\n"
            "            state->rx_len = ((rd & 0x02u) == 0u) ? 2u : 0u;\n"
            "            state->rx_buf[0] = state->tx_buf[0];\n"
            "            state->rx_buf[1] = state->tx_buf[1];\n"
            "        }\n"
            "        return VSF_ERR_NONE;\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "i2s":
        return (
            "static void __vsf_hal_spec_i2s_isr(void *target_ptr, vsf_i2s_t *dev_ptr, vsf_i2s_irq_mask_t irq_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_i2s_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_i2s_t *dev = (vsf_i2s_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_i2s_cfg_t cfg = { .mode = VSF_I2S_MODE_MASTER, .data_sample_rate = 48000u, .isr = { __vsf_hal_spec_i2s_isr, state, vsf_arch_prio_0 } };\n"
            "        return vsf_i2s_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_i2s_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_i2s_enable(dev));\n"
            "    case VSF_SPEC_OP_DISABLE:\n"
            "    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_i2s_disable(dev));\n"
            "    case VSF_SPEC_OP_START_XFER: state->tx_len = step->arg0; return vsf_i2s_tx_start(dev);\n"
            "    case VSF_SPEC_OP_EXPECT_BUSY: state->busy = (uint8_t)vsf_i2s_status(dev).use_as__vsf_peripheral_status_t.is_busy; return VSF_ERR_NONE;\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "pm":
        return (
            "static vsf_err_t __vsf_hal_spec_pm_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(state);\n"
            "    VSF_UNUSED_PARAM(step);\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    return (inst_ptr != NULL) ? VSF_ERR_NONE : VSF_ERR_INVALID_PTR;\n"
            "}"
        )

    if periph == "pwm":
        return (
            "static void __vsf_hal_spec_pwm_isr(void *target_ptr, vsf_pwm_t *dev_ptr, vsf_pwm_irq_mask_t irq_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, false);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_pwm_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_pwm_t *dev = (vsf_pwm_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_pwm_cfg_t cfg = { .freq = 10000u, .isr = { __vsf_hal_spec_pwm_isr, state, vsf_arch_prio_0 } };\n"
            "        return vsf_pwm_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_pwm_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_pwm_enable(dev));\n"
            "    case VSF_SPEC_OP_DISABLE:\n"
            "    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_pwm_disable(dev));\n"
            "    case VSF_SPEC_OP_IRQ_ENABLE: vsf_pwm_irq_enable(dev, (vsf_pwm_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_IRQ_DISABLE: vsf_pwm_irq_disable(dev, (vsf_pwm_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_CUSTOM: return vsf_pwm_set(dev, 0u, 100u, step->arg1);\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "rng":
        return (
            "static void __vsf_hal_spec_rng_cb(void *param, uint32_t *buffer, uint32_t num)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(buffer);\n"
            "    VSF_UNUSED_PARAM(num);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)param;\n"
            "    vsf_spec_on_irq(state, 1u, true);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_rng_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_rng_t *dev = (vsf_rng_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: return vsf_rng_init(dev);\n"
            "    case VSF_SPEC_OP_FINI: vsf_rng_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_START_XFER: state->tx_len = step->arg0; return vsf_rng_generate_request(dev, (uint32_t *)state->rx_buf, step->arg0, state, __vsf_hal_spec_rng_cb);\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "rtc":
        return (
            "static void __vsf_hal_spec_rtc_isr(void *target_ptr, vsf_rtc_t *dev_ptr, vsf_rtc_irq_mask_t irq_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, false);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_rtc_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_rtc_t *dev = (vsf_rtc_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_rtc_cfg_t cfg = { .isr = { __vsf_hal_spec_rtc_isr, state, vsf_arch_prio_0 } };\n"
            "        return vsf_rtc_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_rtc_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_rtc_enable(dev));\n"
            "    case VSF_SPEC_OP_DISABLE:\n"
            "    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_rtc_disable(dev));\n"
            "    case VSF_SPEC_OP_CUSTOM: {\n"
            "        if (step->arg0 == 1u) { return vsf_rtc_set_time(dev, (vsf_rtc_time_t)step->arg1, 0u); }\n"
            "        vsf_rtc_time_t sec = 0u;\n"
            "        vsf_rtc_time_t ms = 0u;\n"
            "        vsf_err_t err = vsf_rtc_get_time(dev, &sec, &ms);\n"
            "        if ((err == VSF_ERR_NONE) && (sec < (vsf_rtc_time_t)step->arg1)) { return VSF_ERR_FAIL; }\n"
            "        return err;\n"
            "    }\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "sdio":
        return (
            "static void __vsf_hal_spec_sdio_isr(void *target_ptr, vsf_sdio_t *dev_ptr, vsf_sdio_irq_mask_t irq_mask, vsf_sdio_reqsts_t status, uint32_t resp[4])\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    VSF_UNUSED_PARAM(status);\n"
            "    VSF_UNUSED_PARAM(resp);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, true);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_sdio_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_sdio_t *dev = (vsf_sdio_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            '    case VSF_SPEC_OP_INIT: {\n'
            '        vsf_sdio_cfg_t cfg = { .mode = SDIO_MODE_HOST, .isr = { __vsf_hal_spec_sdio_isr, state, vsf_arch_prio_0 } };\n'
            '        return vsf_sdio_init(dev, &cfg);\n'
            '    }\n'
            "    case VSF_SPEC_OP_FINI: vsf_sdio_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_IRQ_ENABLE: vsf_sdio_irq_enable(dev, (vsf_sdio_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_IRQ_DISABLE: vsf_sdio_irq_disable(dev, (vsf_sdio_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_START_XFER: {\n"
            "        state->tx_len = step->arg0;\n"
            "        vsf_sdio_req_t req = { .cmd = 0u, .arg = 0u, .op = 0u, .block_size_bits = 9u, .buffer = state->rx_buf, .count = step->arg0 };\n"
            "        return vsf_sdio_host_request(dev, &req);\n"
            "    }\n"
            "    case VSF_SPEC_OP_CUSTOM:\n"
            "        if (step->arg0 == 1u) { return vsf_sdio_set_clock(dev, step->arg1, false); }\n"
            "        return vsf_sdio_set_bus_width(dev, (uint8_t)step->arg1);\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "timer":
        return (
            "static void __vsf_hal_spec_timer_isr(void *target_ptr, vsf_timer_t *dev_ptr, vsf_timer_irq_mask_t irq_mask)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, (uint32_t)irq_mask, false);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_timer_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_timer_t *dev = (vsf_timer_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_timer_cfg_t cfg = { .period = 1000u, .freq = 1000000u, .isr = { __vsf_hal_spec_timer_isr, state, vsf_arch_prio_0 } };\n"
            "        return vsf_timer_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_timer_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_timer_enable(dev));\n"
            "    case VSF_SPEC_OP_DISABLE:\n"
            "    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_timer_disable(dev));\n"
            "    case VSF_SPEC_OP_IRQ_ENABLE: vsf_timer_irq_enable(dev, (vsf_timer_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_IRQ_DISABLE: vsf_timer_irq_disable(dev, (vsf_timer_irq_mask_t)step->arg1); return VSF_ERR_NONE;\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    if periph == "wdt":
        return (
            "static void __vsf_hal_spec_wdt_isr(void *target_ptr, vsf_wdt_t *dev_ptr)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(dev_ptr);\n"
            "    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;\n"
            "    vsf_spec_on_irq(state, 1u, false);\n"
            "}\n\n"
            "static vsf_err_t __vsf_hal_spec_wdt_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)\n"
            "{\n"
            "    VSF_UNUSED_PARAM(skip_reason);\n"
            "    vsf_wdt_t *dev = (vsf_wdt_t *)inst_ptr;\n"
            "    switch (step->op) {\n"
            "    case VSF_SPEC_OP_INIT: {\n"
            "        vsf_wdt_cfg_t cfg = { .mode = VSF_WDT_MODE_NO_EARLY_WAKEUP, .max_ms = 500u, .isr = { __vsf_hal_spec_wdt_isr, state, vsf_arch_prio_0 } };\n"
            "        return vsf_wdt_init(dev, &cfg);\n"
            "    }\n"
            "    case VSF_SPEC_OP_FINI: vsf_wdt_fini(dev); return VSF_ERR_NONE;\n"
            "    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_wdt_enable(dev));\n"
            "    case VSF_SPEC_OP_DISABLE:\n"
            "    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_wdt_disable(dev));\n"
            "    case VSF_SPEC_OP_CUSTOM: vsf_wdt_feed(dev); return VSF_ERR_NONE;\n"
            "    default: return VSF_ERR_NONE;\n"
            "    }\n"
            "}"
        )

    raise ValueError(f"Unsupported peripheral: {periph}")


def gen_module_h(periph: str) -> str:
    P = periph.upper()
    extra_inc = '#include "hal/driver/common/template/vsf_template_exti.h"\n' if periph == "exti" else ""
    link_decl = ""
    if periph in ("spi", "i2c", "usart"):
        link_decl = f"extern const vsf_test_suite_t vsf_test_hal_spec_{periph}_link;\n"
    return f"""{APACHE_HEADER}
#ifndef __VSF_TEST_HAL_SPEC_{P}_H__
#define __VSF_TEST_HAL_SPEC_{P}_H__

/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
{extra_inc}#include "component/test/vsf_test/vsf_spec_runner.h"

#ifdef __cplusplus
extern "C" {{
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/

#if VSF_HAL_USE_{P} == ENABLED
extern const vsf_spec_ops_t vsf_test_hal_spec_{periph}_ops;
extern const vsf_test_suite_t vsf_test_hal_spec_{periph};
{link_decl}#endif

/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}}
#endif

#endif /* __VSF_TEST_HAL_SPEC_{P}_H__ */
"""


def gen_module_c(periph: str, entry: dict) -> str:
    P = periph.upper()
    cases = entry["module_cases"]

    step_tables = []
    case_entries = []
    for c in cases:
        cname = c["name"]
        steps_lines = []
        for s in c["steps"]:
            op = s[0]
            args = s[1:]
            steps_lines.append(f"    {STEP_MACROS[op](args)},")
        step_tables.append(
            f"static const vsf_spec_step_t __steps_{cname}[] = {{\n"
            + "\n".join(steps_lines)
            + "\n};"
        )
        case_entries.append(f'    {{ "{cname}", __steps_{cname}, (uint16_t)dimof(__steps_{cname}) }},')

    tables_str = "\n\n".join(step_tables)
    cases_str = "\n".join(case_entries)
    adapter = _spec_adapter_block(periph)

    cleanup_field = "    .cleanup       = __vsf_hal_spec_dma_cleanup,\n" if periph == "dma" else ""
    sync_cnt_field = f"    .sync_xfer_cnt = __vsf_hal_spec_{periph}_sync_cnt,\n" if periph in ("spi", "i2c", "usart", "dma") else ""
    spi_link_block = ""
    if periph == "spi":
        spi_link_block = """
#if !defined(VSF_TEST_HAL_SPEC_SPI_LINK_ENABLE) || VSF_TEST_HAL_SPEC_SPI_LINK_ENABLE
static const vsf_spec_step_t __steps_spi_link_16b_duplex[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(3, 0),
    VSF_SPEC_STEP_START_XFER(16, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(0, VSF_SPI_IRQ_MASK_CPL),
    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_DATA(16),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_spi_link_cases[] = {
    { "spi_link_16b_duplex", __steps_spi_link_16b_duplex, (uint16_t)dimof(__steps_spi_link_16b_duplex) },
};

static void __vsf_test_hal_spec_spi_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

const vsf_test_suite_t vsf_test_hal_spec_spi_link = {
    .name       = "hal_spec_spi_link",
    .tags       = "module,hal,spec,spi,link",
    .cap_req    = "hal.spi.link",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_spec_spi_link_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_spi_link);

static void __vsf_test_hal_spec_spi_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.spi.link", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_spi_link_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_spi_ops, dev, &__vsf_hal_spec_spi_link_cases[case_idx]);
}
#endif
"""
    elif periph == "i2c":
        spi_link_block = """
#if !defined(VSF_TEST_HAL_SPEC_I2C_LINK_ENABLE) || VSF_TEST_HAL_SPEC_I2C_LINK_ENABLE
static const vsf_spec_step_t __steps_i2c_link_100k_master_write[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_i2c_link_400k_master_write[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_INIT(400000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_i2c_link_repeated_start[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(4, 4),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(4),
    VSF_SPEC_STEP_START_XFER(4, 5),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_DATA(4),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_i2c_link_nack_and_recovery[] = {
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_CUSTOM(5, 0x43u),
    VSF_SPEC_STEP_INIT(100000u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR),
    VSF_SPEC_STEP_START_XFER(0, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_INJECT_ERR_EVENT(2),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_CUSTOM(6, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(5, 0x42u),
    VSF_SPEC_STEP_START_XFER(8, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
    VSF_SPEC_STEP_EXPECT_TX_CNT(8),
    VSF_SPEC_STEP_EXPECT_BUSY(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_i2c_link_cases[] = {
    { "i2c_link_100k_master_write", __steps_i2c_link_100k_master_write, (uint16_t)dimof(__steps_i2c_link_100k_master_write) },
    { "i2c_link_400k_master_write", __steps_i2c_link_400k_master_write, (uint16_t)dimof(__steps_i2c_link_400k_master_write) },
    { "i2c_link_repeated_start", __steps_i2c_link_repeated_start, (uint16_t)dimof(__steps_i2c_link_repeated_start) },
    { "i2c_link_nack_and_recovery", __steps_i2c_link_nack_and_recovery, (uint16_t)dimof(__steps_i2c_link_nack_and_recovery) },
};

static void __vsf_test_hal_spec_i2c_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

const vsf_test_suite_t vsf_test_hal_spec_i2c_link = {
    .name       = "hal_spec_i2c_link",
    .tags       = "module,hal,spec,i2c,link",
    .cap_req    = "hal.i2c.link",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_i2c_link_cases),
    .run_fn     = __vsf_test_hal_spec_i2c_link_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_i2c_link);

static void __vsf_test_hal_spec_i2c_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.i2c.link", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_i2c_link_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_i2c_ops, dev, &__vsf_hal_spec_i2c_link_cases[case_idx]);
}
#endif
"""
    elif periph == "usart":
        spi_link_block = """
#if !defined(VSF_TEST_HAL_SPEC_USART_LINK_ENABLE) || VSF_TEST_HAL_SPEC_USART_LINK_ENABLE
static const vsf_spec_step_t __steps_usart_link_115200_duplex[] = {
    VSF_SPEC_STEP_INIT(115200u),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_BREAK_ERR),
    VSF_SPEC_STEP_CUSTOM(1, 16),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_START_XFER(16, 2),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_USART_IRQ_MASK_RX_CPL),
    VSF_SPEC_STEP_WAIT_CB(500, VSF_USART_IRQ_MASK_TX_CPL),
    VSF_SPEC_STEP_CUSTOM(7, 50),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_TX_CNT(16),
    VSF_SPEC_STEP_EXPECT_DATA(16),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_usart_link_cases[] = {
    { "usart_link_115200_duplex", __steps_usart_link_115200_duplex, (uint16_t)dimof(__steps_usart_link_115200_duplex) },
};

static void __vsf_test_hal_spec_usart_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

const vsf_test_suite_t vsf_test_hal_spec_usart_link = {
    .name       = "hal_spec_usart_link",
    .tags       = "module,hal,spec,usart,link",
    .cap_req    = "hal.usart.link",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_usart_link_cases),
    .run_fn     = __vsf_test_hal_spec_usart_link_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_usart_link);

static void __vsf_test_hal_spec_usart_link_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.usart.link", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_usart_link_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_usart_ops, dev, &__vsf_hal_spec_usart_link_cases[case_idx]);
}
#endif
"""

    return f"""{APACHE_HEADER}
/*============================ INCLUDES ======================================*/

#include "vsf_test_hal_spec_{periph}.h"

#if VSF_HAL_USE_{P} == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_{periph}_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

{tables_str}

static const vsf_spec_case_t __vsf_hal_spec_{periph}_cases[] = {{
{cases_str}
}};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

{adapter}

const vsf_spec_ops_t vsf_test_hal_spec_{periph}_ops = {{
    .periph_name   = "{periph}",
    .exec_step     = __vsf_hal_spec_{periph}_exec,
{cleanup_field}{sync_cnt_field}}};

const vsf_test_suite_t vsf_test_hal_spec_{periph} = {{
    .name       = "hal_spec_{periph}",
    .tags       = "module,hal,spec,{periph}",
    .cap_req    = "hal.{periph}",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_{periph}_cases),
    .run_fn     = __vsf_test_hal_spec_{periph}_run,
}};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_{periph});

static void __vsf_test_hal_spec_{periph}_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.{periph}", 0u);
    if (dev == NULL) {{
        return;
    }}
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_{periph}_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_{periph}_ops, dev, &__vsf_hal_spec_{periph}_cases[case_idx]);
}}
{spi_link_block}
#endif /* VSF_HAL_USE_{P} == ENABLED */
"""


def _integ_body(scenario: dict) -> str:
    name = scenario["name"]
    periphs = scenario["periphs"]
    p0 = periphs[0]
    if scenario.get("min_instances", 1) >= 2:
        lookup = (
            f'    void *dev0 = vsf_spec_find_inst(runner, "{p0}", 0u);\n'
            f'    void *dev1 = vsf_spec_find_inst(runner, "{p0}", 1u);\n'
            "    VSF_TEST_ASSERT(dev0 != NULL);\n"
            "    VSF_TEST_ASSERT(dev1 != NULL);\n"
        )
    elif len(periphs) >= 2:
        p1 = periphs[1]
        lookup = (
            f'    void *dev0 = vsf_spec_find_inst(runner, "{p0}", 0u);\n'
            f'    void *dev1 = vsf_spec_find_inst(runner, "{p1}", 0u);\n'
            "    VSF_TEST_ASSERT(dev0 != NULL);\n"
            "    VSF_TEST_ASSERT(dev1 != NULL);\n"
        )
    else:
        lookup = (
            f'    void *dev0 = vsf_spec_find_inst(runner, "{p0}", 0u);\n'
            "    VSF_TEST_ASSERT(dev0 != NULL);\n"
        )

    bodies = {
        "spi_master_slave": lookup + (
            "    vsf_spi_t *master = (vsf_spi_t *)dev0;\n"
            "    vsf_spi_t *slave = (vsf_spi_t *)dev1;\n"
            "    vsf_spi_cfg_t mcfg = { .mode = VSF_SPI_MASTER | VSF_SPI_DATASIZE_8, .clock_hz = 1000000u };\n"
            "    vsf_spi_cfg_t scfg = { .mode = VSF_SPI_SLAVE | VSF_SPI_DATASIZE_8, .clock_hz = 1000000u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_init(master, &mcfg));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_init(slave, &scfg));\n"
            "    while (fsm_rt_cpl != vsf_spi_enable(master)) {}\n"
            "    while (fsm_rt_cpl != vsf_spi_enable(slave)) {}\n"
            "    uint8_t tx[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };\n"
            "    uint8_t rx[8] = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_request_transfer(master, tx, rx, sizeof(tx)));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_spi_cancel_transfer(master));\n"
            "    while (fsm_rt_cpl != vsf_spi_disable(slave)) {}\n"
            "    while (fsm_rt_cpl != vsf_spi_disable(master)) {}\n"
            "    vsf_spi_fini(slave);\n"
            "    vsf_spi_fini(master);"
        ),
        "i2c_master_slave": lookup + (
            "    vsf_i2c_t *master = (vsf_i2c_t *)dev0;\n"
            "    vsf_i2c_t *slave = (vsf_i2c_t *)dev1;\n"
            "    vsf_i2c_cfg_t mcfg = { .mode = VSF_I2C_MODE_MASTER, .clock_hz = 100000u };\n"
            "    vsf_i2c_cfg_t scfg = { .mode = VSF_I2C_MODE_SLAVE, .clock_hz = 100000u, .slave_addr = 0x50u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_init(master, &mcfg));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_init(slave, &scfg));\n"
            "    while (fsm_rt_cpl != vsf_i2c_enable(master)) {}\n"
            "    while (fsm_rt_cpl != vsf_i2c_enable(slave)) {}\n"
            "    uint8_t buf[4] = { 0x11u, 0x22u, 0x33u, 0x44u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_i2c_master_request(master, 0x50u, VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP, sizeof(buf), buf));\n"
            "    while (fsm_rt_cpl != vsf_i2c_disable(slave)) {}\n"
            "    while (fsm_rt_cpl != vsf_i2c_disable(master)) {}\n"
            "    vsf_i2c_fini(slave);\n"
            "    vsf_i2c_fini(master);"
        ),
        "usart_duplex": lookup + (
            "    vsf_usart_t *u0 = (vsf_usart_t *)dev0;\n"
            "    vsf_usart_t *u1 = (vsf_usart_t *)dev1;\n"
            "    vsf_usart_cfg_t cfg = { .mode = VSF_USART_8_BIT_LENGTH, .baudrate = 115200u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_init(u0, &cfg));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_init(u1, &cfg));\n"
            "    while (fsm_rt_cpl != vsf_usart_enable(u0)) {}\n"
            "    while (fsm_rt_cpl != vsf_usart_enable(u1)) {}\n"
            "    uint8_t msg[4] = { 'V', 'S', 'F', '!' };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_request_tx(u0, msg, sizeof(msg)));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_usart_cancel_tx(u0));\n"
            "    while (fsm_rt_cpl != vsf_usart_disable(u1)) {}\n"
            "    while (fsm_rt_cpl != vsf_usart_disable(u0)) {}\n"
            "    vsf_usart_fini(u1);\n"
            "    vsf_usart_fini(u0);"
        ),
        "dma_xfer": lookup + (
            "    vsf_dma_t *dma = (vsf_dma_t *)dev0;\n"
            "    vsf_dma_cfg_t cfg = { .prio = vsf_arch_prio_0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_init(dma, &cfg));\n"
            "    vsf_dma_channel_hint_t hint = { .channel = 0, .prio = vsf_arch_prio_0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_acquire(dma, &hint));\n"
            "    uint8_t src[8] = { 9, 8, 7, 6, 5, 4, 3, 2 };\n"
            "    uint8_t dst[8] = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_start(dma, (uint8_t)hint.channel, (vsf_dma_addr_t)src, (vsf_dma_addr_t)dst, sizeof(src)));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_cancel(dma, (uint8_t)hint.channel));\n"
            "    vsf_dma_channel_release(dma, (uint8_t)hint.channel);\n"
            "    vsf_dma_fini(dma);"
        ),
        "gpio_exti": lookup + (
            "    vsf_gpio_t *gpio = (vsf_gpio_t *)dev0;\n"
            "    vsf_exti_t *exti = (vsf_exti_t *)dev1;\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_init(exti));\n"
            "    vsf_gpio_set_output(gpio, 0x01u);\n"
            "    vsf_gpio_set(gpio, 0x01u);\n"
            "    VSF_TEST_ASSERT_EQ(vsf_gpio_read(gpio) & 0x01u, 0x01u);\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_irq_enable(exti, 0x01u));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_trigger(exti, 0x01u));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_exti_irq_disable(exti, 0x01u));\n"
            "    vsf_exti_fini(exti);"
        ),
        "timer_pwm": lookup + (
            "    vsf_timer_t *tmr = (vsf_timer_t *)dev0;\n"
            "    vsf_pwm_t *pwm = (vsf_pwm_t *)dev1;\n"
            "    vsf_timer_cfg_t tcfg = { .period = 1000u, .freq = 1000000u };\n"
            "    vsf_pwm_cfg_t pcfg = { .freq = 10000u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_timer_init(tmr, &tcfg));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_pwm_init(pwm, &pcfg));\n"
            "    while (fsm_rt_cpl != vsf_timer_enable(tmr)) {}\n"
            "    while (fsm_rt_cpl != vsf_pwm_enable(pwm)) {}\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_pwm_set(pwm, 0u, 100u, 50u));\n"
            "    while (fsm_rt_cpl != vsf_pwm_disable(pwm)) {}\n"
            "    while (fsm_rt_cpl != vsf_timer_disable(tmr)) {}\n"
            "    vsf_pwm_fini(pwm);\n"
            "    vsf_timer_fini(tmr);"
        ),
        "adc_dac_loop": lookup + (
            "    vsf_adc_t *adc = (vsf_adc_t *)dev0;\n"
            "    vsf_dac_t *dac = (vsf_dac_t *)dev1;\n"
            "    vsf_adc_cfg_t acfg = { .clock_hz = 1000000u };\n"
            "    vsf_dac_cfg_t dcfg = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_adc_init(adc, &acfg));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_dac_init(dac, &dcfg));\n"
            "    while (fsm_rt_cpl != vsf_dac_enable(dac)) {}\n"
            "    while (fsm_rt_cpl != vsf_adc_enable(adc)) {}\n"
            "    uint16_t sample[4] = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_adc_channel_request(adc, sample, 4u));\n"
            "    while (fsm_rt_cpl != vsf_adc_disable(adc)) {}\n"
            "    while (fsm_rt_cpl != vsf_dac_disable(dac)) {}\n"
            "    vsf_dac_fini(dac);\n"
            "    vsf_adc_fini(adc);"
        ),
        "flash_rw": lookup + (
            "    vsf_flash_t *flash = (vsf_flash_t *)dev0;\n"
            "    vsf_flash_cfg_t cfg = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_init(flash, &cfg));\n"
            "    while (fsm_rt_cpl != vsf_flash_enable(flash)) {}\n"
            "    uint8_t wr[16] = { 0xA5u, 0x5Au, 0x01u, 0x02u };\n"
            "    uint8_t rd[16] = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_erase_one_sector(flash, 0u));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_write_one_sector(flash, 0u, wr, sizeof(wr)));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_flash_read_one_sector(flash, 0u, rd, sizeof(rd)));\n"
            "    VSF_TEST_ASSERT_MEM_EQ(rd, wr, sizeof(wr));\n"
            "    while (fsm_rt_cpl != vsf_flash_disable(flash)) {}\n"
            "    vsf_flash_fini(flash);"
        ),
        "wdt_reset": lookup + (
            "    vsf_wdt_t *wdt = (vsf_wdt_t *)dev0;\n"
            "    vsf_wdt_cfg_t cfg = { .mode = VSF_WDT_MODE_NO_EARLY_WAKEUP, .max_ms = 500u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_wdt_init(wdt, &cfg));\n"
            "    while (fsm_rt_cpl != vsf_wdt_enable(wdt)) {}\n"
            "    vsf_wdt_feed(wdt);\n"
            "    if (vsf_wdt_capability(wdt).support_disable) {\n"
            "        while (fsm_rt_cpl != vsf_wdt_disable(wdt)) {}\n"
            "    }\n"
            "    vsf_wdt_fini(wdt);"
        ),
        "rtc_alarm": lookup + (
            "    vsf_rtc_t *rtc = (vsf_rtc_t *)dev0;\n"
            "    vsf_rtc_cfg_t cfg = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_rtc_init(rtc, &cfg));\n"
            "    while (fsm_rt_cpl != vsf_rtc_enable(rtc)) {}\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_rtc_set_time(rtc, 1700000000u, 0u));\n"
            "    vsf_rtc_time_t sec = 0u;\n"
            "    vsf_rtc_time_t ms = 0u;\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_rtc_get_time(rtc, &sec, &ms));\n"
            "    VSF_TEST_ASSERT(sec >= 1700000000u);\n"
            "    while (fsm_rt_cpl != vsf_rtc_disable(rtc)) {}\n"
            "    vsf_rtc_fini(rtc);"
        ),
        "rng_sample": lookup + (
            "    vsf_rng_t *rng = (vsf_rng_t *)dev0;\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_rng_init(rng));\n"
            "    uint32_t words[4] = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_rng_generate_request(rng, words, 4u, NULL, NULL));\n"
            "    vsf_rng_fini(rng);"
        ),
        "i2s_stream": lookup + (
            "    vsf_i2s_t *i2s = (vsf_i2s_t *)dev0;\n"
            "    vsf_i2s_cfg_t cfg = { .mode = VSF_I2S_MODE_MASTER, .data_sample_rate = 48000u };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_i2s_init(i2s, &cfg));\n"
            "    while (fsm_rt_cpl != vsf_i2s_enable(i2s)) {}\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_i2s_tx_start(i2s));\n"
            "    while (fsm_rt_cpl != vsf_i2s_disable(i2s)) {}\n"
            "    vsf_i2s_fini(i2s);"
        ),
        "eth_frame": lookup + (
            "    vsf_eth_t *eth = (vsf_eth_t *)dev0;\n"
            "    vsf_eth_cfg_t cfg = { 0 };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_eth_init(eth, &cfg));\n"
            "    while (fsm_rt_cpl != vsf_eth_enable(eth)) {}\n"
            "    uint8_t frame[16] = { 0xFFu, 0xFFu, 0xFFu, 0xFFu };\n"
            "    vsf_eth_send_buf_desc_t desc = { .payload = frame, .len = sizeof(frame) };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_eth_send_request(eth, &desc));\n"
            "    while (fsm_rt_cpl != vsf_eth_disable(eth)) {}\n"
            "    vsf_eth_fini(eth);"
        ),
        "sdio_cmd": lookup + (
            "    vsf_sdio_t *sdio = (vsf_sdio_t *)dev0;\n"
            "    vsf_sdio_cfg_t cfg = { .mode = SDIO_MODE_HOST };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_init(sdio, &cfg));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_set_clock(sdio, 400000u, false));\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_set_bus_width(sdio, 4u));\n"
            "    uint8_t buf[16] = { 0 };\n"
            "    vsf_sdio_req_t req = { .cmd = 0u, .arg = 0u, .op = 0u, .block_size_bits = 9u, .buffer = buf, .count = sizeof(buf) };\n"
            "    VSF_TEST_ASSERT_ERR_NONE(vsf_sdio_host_request(sdio, &req));\n"
            "    vsf_sdio_fini(sdio);"
        ),
        "pm_mode": lookup + (
            "    VSF_TEST_ASSERT(dev0 != NULL);"
        ),
    }
    return bodies[name]


def gen_integ_c(scenario: dict) -> str:
    name = scenario["name"]
    periphs = scenario["periphs"]
    guards = " && ".join(f"(VSF_HAL_USE_{p.upper()} == ENABLED)" for p in periphs)
    tags = "integration,hal," + ",".join(periphs)
    body = _integ_body(scenario)
    extra_inc = '#include "hal/driver/common/template/vsf_template_exti.h"\n' if "exti" in periphs else ""

    return f"""{APACHE_HEADER}
/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
{extra_inc}#include "component/test/vsf_test/vsf_spec_runner.h"

#if {guards}

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_integ_{name}_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_{name} = {{
    .name       = "hal_integ_{name}",
    .tags       = "{tags}",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn     = __vsf_test_hal_integ_{name}_run,
}};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_{name});

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_hal_integ_{name}_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
{body}
}}

#endif /* {guards} */
"""


def itf_int(val):
    if isinstance(val, int):
        return val
    if isinstance(val, dict) and "#bigint" in val:
        return int(val["#bigint"])
    return int(val)


def convert_itf_to_c(
    itf_path: Path,
    periph: str,
    case_name: str,
    target: str = "mock",
    expect_violation_step: int | None = None,
) -> str:
    data = json.loads(itf_path.read_text(encoding="utf-8"))
    raw_states = data.get("states", [])
    if not isinstance(raw_states, list) or len(raw_states) < 2:
        raise ValueError(f"ITF trace {itf_path.name} must contain at least 2 states")

    states = [{k.split("::")[-1]: v for k, v in s.items()} for s in raw_states]
    wait_ms = 500 if target == "hw" else 50
    known_fields = {
        "inited", "enabled", "busy", "cancelled", "reqLen", "irqMask", "irq_mask",
        "cbCount", "cb_cnt", "lastErr", "last_err", "action", "actionTaken",
        "errInjected", "err_injected", "violation", "expectFail",
    }

    steps = []
    violation_step_idx = expect_violation_step
    for i in range(1, len(states)):
        prev = states[i - 1]
        cur = states[i]

        for key in set(prev.keys()) | set(cur.keys()):
            if key.startswith("#") or key in ("meta",):
                continue
            if prev.get(key) != cur.get(key) and key not in known_fields:
                raise ValueError(f"Unknown ITF field transition at state {i}: {key!r} ({prev.get(key)!r} -> {cur.get(key)!r})")

        action = cur.get("actionTaken") or cur.get("action")
        step_emitted = False

        if action is not None:
            act = str(action).strip().lower()
            if act in ("init",):
                steps.append("VSF_SPEC_STEP_INIT(0)")
                step_emitted = True
            elif act in ("fini",):
                steps.append("VSF_SPEC_STEP_FINI()")
                step_emitted = True
            elif act in ("enable",):
                steps.append("VSF_SPEC_STEP_ENABLE()")
                step_emitted = True
            elif act in ("disable",):
                steps.append("VSF_SPEC_STEP_DISABLE()")
                step_emitted = True
            elif act in ("disable_once", "disableonce"):
                steps.append("VSF_SPEC_STEP_DISABLE_ONCE()")
                step_emitted = True
            elif act in ("irq_enable", "irqenable"):
                mask = itf_int(cur.get("irqMask", cur.get("irq_mask", 1)))
                steps.append(f"VSF_SPEC_STEP_IRQ_ENABLE({mask})")
                step_emitted = True
            elif act in ("irq_disable", "irqdisable"):
                mask = itf_int(cur.get("irqMask", cur.get("irq_mask", 1)))
                steps.append(f"VSF_SPEC_STEP_IRQ_DISABLE({mask})")
                step_emitted = True
            elif act in ("start_xfer", "request_transfer", "transfer", "startxfer"):
                cnt = itf_int(cur.get("reqLen", 8))
                steps.append(f"VSF_SPEC_STEP_START_XFER({cnt}, 0)")
                step_emitted = True
            elif act in ("cancel", "cancel_transfer"):
                steps.append("VSF_SPEC_STEP_CANCEL()")
                step_emitted = True
            elif act in ("complete", "hw_cpl", "isr_cpl"):
                steps.append("VSF_SPEC_STEP_EXPECT_CPL_EVENT(1)")
                steps.append(f"VSF_SPEC_STEP_WAIT_CB({wait_ms}, 0u)")
                steps.append("VSF_SPEC_STEP_EXPECT_BUSY(0)")
                step_emitted = True
            elif act in ("err_event", "hw_err", "nack"):
                steps.append("VSF_SPEC_STEP_INJECT_ERR_EVENT(2)")
                steps.append(f"VSF_SPEC_STEP_WAIT_CB({wait_ms}, 0u)")
                steps.append("VSF_SPEC_STEP_EXPECT_BUSY(0)")
                step_emitted = True
            elif act in ("stutter", "noop", "idle"):
                step_emitted = True
            else:
                raise ValueError(f"Unknown ITF action at state {i}: {action!r}")
        else:
            handled = set()
            if not prev.get("inited") and cur.get("inited"):
                steps.append("VSF_SPEC_STEP_INIT(0)")
                handled.add("inited")
                step_emitted = True
            if not prev.get("enabled") and cur.get("enabled"):
                steps.append("VSF_SPEC_STEP_ENABLE()")
                handled.add("enabled")
                step_emitted = True
            if prev.get("enabled") and not cur.get("enabled"):
                if cur.get("busy"):
                    steps.append("VSF_SPEC_STEP_DISABLE_ONCE()")
                else:
                    steps.append("VSF_SPEC_STEP_DISABLE()")
                handled.add("enabled")
                step_emitted = True
            if prev.get("inited") and not cur.get("inited"):
                steps.append("VSF_SPEC_STEP_FINI()")
                handled.add("inited")
                step_emitted = True
            if not prev.get("busy") and cur.get("busy"):
                cnt = itf_int(cur.get("reqLen", 8)) if "reqLen" in cur else 8
                steps.append(f"VSF_SPEC_STEP_START_XFER({cnt}, 0)")
                handled.update(("busy", "reqLen"))
                step_emitted = True
            if prev.get("busy") and not cur.get("busy"):
                if cur.get("cancelled"):
                    steps.append("VSF_SPEC_STEP_CANCEL()")
                    handled.add("cancelled")
                elif cur.get("errInjected") or cur.get("err_injected"):
                    steps.append("VSF_SPEC_STEP_INJECT_ERR_EVENT(2)")
                    steps.append(f"VSF_SPEC_STEP_WAIT_CB({wait_ms}, 0u)")
                    handled.update(("errInjected", "err_injected", "cbCount", "cb_cnt"))
                else:
                    steps.append("VSF_SPEC_STEP_EXPECT_CPL_EVENT(1)")
                    steps.append(f"VSF_SPEC_STEP_WAIT_CB({wait_ms}, 0u)")
                    handled.update(("cbCount", "cb_cnt"))
                steps.append("VSF_SPEC_STEP_EXPECT_BUSY(0)")
                handled.add("busy")
                step_emitted = True

            for fld in ("irqMask", "irq_mask"):
                if prev.get(fld) != cur.get(fld):
                    pm = itf_int(prev.get(fld, 0))
                    cm = itf_int(cur.get(fld, 0))
                    if (cm & ~pm) != 0:
                        steps.append(f"VSF_SPEC_STEP_IRQ_ENABLE({cm & ~pm})")
                    if (pm & ~cm) != 0:
                        steps.append(f"VSF_SPEC_STEP_IRQ_DISABLE({pm & ~cm})")
                    handled.add(fld)
                    step_emitted = True

            for key in set(prev.keys()) | set(cur.keys()):
                if key.startswith("#") or key in handled or key in ("violation", "expectFail", "lastErr", "last_err"):
                    continue
                if prev.get(key) != cur.get(key):
                    raise ValueError(
                        f"Ambiguous or unhandled state transition at state {i}: {key!r} ({prev.get(key)!r} -> {cur.get(key)!r})"
                    )

        if cur.get("violation") or cur.get("expectFail"):
            if violation_step_idx is None:
                violation_step_idx = max(0, len(steps) - 1)

        if not step_emitted:
            raise ValueError(f"Unrecognized transition at state {i}")

    if not steps:
        raise ValueError(f"ITF trace {itf_path.name} produced zero executable steps")

    if violation_step_idx is not None:
        oracle_comment = (
            f"/* Oracle: MUTANT trace (expected violation at step {violation_step_idx}, target={target}) */"
        )
        oracle_macro = f"#define __ITF_CASE_{case_name.upper()}_EXPECT_VIOLATION_STEP {violation_step_idx}u"
    else:
        oracle_comment = f"/* Oracle: NORMAL trace (expected all steps PASS, target={target}) */"
        oracle_macro = f"#define __ITF_CASE_{case_name.upper()}_EXPECT_PASS 1"

    lines = "\n".join(f"    {s}," for s in steps)
    return (
        f"/* Generated from ITF trace {itf_path.name} for {periph} */\n"
        f"{oracle_comment}\n"
        f"{oracle_macro}\n"
        f"static const vsf_spec_step_t __steps_{case_name}[] = {{\n"
        f"{lines}\n"
        f"}};\n"
    )


def write_or_check(path: Path, content: str, check_only: bool, mismatches: list):
    norm_new = content.replace("\r\n", "\n")
    if check_only:
        if not path.exists():
            mismatches.append(f"MISSING: {path}")
            return
        norm_old = path.read_text(encoding="utf-8").replace("\r\n", "\n")
        if norm_old != norm_new:
            mismatches.append(f"DRIFT: {path}")
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(norm_new, encoding="utf-8", newline="\n")


def main() -> int:
    vsf_root = Path(__file__).resolve().parents[3]
    ap = argparse.ArgumentParser(description="Generate 3-tier spec-driven VSF HAL tests.")
    ap.add_argument("--all", action="store_true", help="Regenerate all 18 peripherals across all tiers")
    ap.add_argument("--periph", default=None, help="Comma-separated peripheral subset (e.g. spi,i2c,gpio)")
    ap.add_argument("--tier", choices=["unit", "module", "integration", "all"], default="all")
    ap.add_argument("--profile", choices=["bootstrap", "contract", "integration", "full"], default="full")
    ap.add_argument("--board", default=None, help="Board HAL YAML profile to filter peripherals/scenarios")
    ap.add_argument("--itf", default=None, help="Quint ITF JSON trace file to convert to vsf_spec_step_t[]")
    ap.add_argument("--itf-dir", default=None, help="Directory of exported <id>.itf.json traces for --export-jsonl")
    ap.add_argument("--export-jsonl", default=None, help="Export deterministic 182-entry .jsonl trace bundle")
    ap.add_argument("--verify-pc-exe", default=None, help="Optional PC test_hal_spec_all binary to verify --export-jsonl")
    ap.add_argument("--target", choices=["mock", "hw"], default="mock", help="Target mode for --itf replay")
    ap.add_argument("--expect-violation-step", type=int, default=None, help="Expected failing step index for mutant ITF trace")
    ap.add_argument("--case", default="itf_case", help="Case name for --itf output")
    ap.add_argument("--out-dir", default=None, help="Custom output root directory (default: vsf/test)")
    ap.add_argument("--check", action="store_true", help="Verify checked-in files match generator output")
    args = ap.parse_args()

    if args.export_jsonl:
        spec_dir = str(vsf_root / "test/spec/scripts")
        if spec_dir not in sys.path:
            sys.path.insert(0, spec_dir)
        from itf_translators import export_jsonl_bundle, verify_bundle_pc_replay

        reg_path = vsf_root / "test/spec/manifests/hal_violation_registry.yml"
        itf_dir = Path(args.itf_dir) if args.itf_dir else None
        out_jsonl = Path(args.export_jsonl)
        records = export_jsonl_bundle(reg_path, out_jsonl, itf_dir=itf_dir)
        print(f"Exported {len(records)} records -> {out_jsonl}")
        if args.verify_pc_exe:
            summary = verify_bundle_pc_replay(out_jsonl, Path(args.verify_pc_exe))
            print(json.dumps(summary, indent=2))
            if summary["failures"]:
                for f in summary["failures"]:
                    print(f"FAIL: {f}", file=sys.stderr)
                return 1
        return 0

    catalog = load_yaml(vsf_root / "test/spec/manifests/hal_test_catalog.yml")

    if args.itf:
        periph = (args.periph or "spi").split(",")[0].strip()
        snippet = convert_itf_to_c(
            Path(args.itf),
            periph,
            args.case,
            target=args.target,
            expect_violation_step=args.expect_violation_step,
        )
        if args.out_dir:
            out_file = Path(args.out_dir) / f"vsf_test_hal_itf_{periph}_{args.case}.h"
            out_file.parent.mkdir(parents=True, exist_ok=True)
            out_file.write_text(snippet, encoding="utf-8", newline="\n")
            print(f"Wrote {out_file}")
        else:
            print(snippet)
        return 0

    selected = list(ALL_PERIPHS)
    if args.periph:
        selected = [p.strip() for p in args.periph.split(",") if p.strip()]
    if args.board:
        board_cfg = load_yaml(Path(args.board))
        board_periphs = set(board_cfg.get("peripherals", []))
        selected = [p for p in selected if p in board_periphs]
    if args.profile in ("bootstrap", "contract"):
        selected = [
            p for p in selected
            if args.profile in catalog["peripherals"][p].get("profiles", ["full"])
        ]

    out_root = Path(args.out_dir) if args.out_dir else (vsf_root / "test")
    mismatches = []
    count = 0

    for p in selected:
        entry = catalog["peripherals"][p]
        if args.tier in ("unit", "all"):
            write_or_check(out_root / f"unit/hal/test_hal_unit_{p}.c", gen_unit_c(p, entry), args.check, mismatches)
            count += 1
        if args.tier in ("module", "all"):
            write_or_check(out_root / f"module/hal/spec/vsf_test_hal_spec_{p}.h", gen_module_h(p), args.check, mismatches)
            write_or_check(out_root / f"module/hal/spec/vsf_test_hal_spec_{p}.c", gen_module_c(p, entry), args.check, mismatches)
            count += 2

    if args.tier in ("integration", "all"):
        sel_set = set(selected)
        for sc in catalog["integration_scenarios"]:
            if all(p in sel_set for p in sc["periphs"]):
                write_or_check(out_root / f"integration/hal/vsf_test_hal_integ_{sc['name']}.c", gen_integ_c(sc), args.check, mismatches)
                count += 1

    if args.check:
        if mismatches:
            for m in mismatches:
                print(m, file=sys.stderr)
            print(f"CHECK FAILED: {len(mismatches)} file(s) out of sync.", file=sys.stderr)
            return 1
        print(f"CHECK PASS: {count} generated files are 100% up-to-date.")
        return 0

    print(f"Generated {count} files in {out_root} (periphs={len(selected)}, tier={args.tier}, profile={args.profile}).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
