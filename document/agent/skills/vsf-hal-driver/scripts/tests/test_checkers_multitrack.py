"""Tests for multi-track (--arch-type) VSF HAL static checkers and check-specs."""

from __future__ import annotations

import shutil
import subprocess
import sys
import uuid
from pathlib import Path

import pytest

SCRIPTS_DIR = Path(__file__).resolve().parent.parent
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

from _lib.checker import EXIT_ERROR, EXIT_PASS, EXIT_WARNING, detect_arch_type
from check.audit import audit
from check.quality import check_file
from check.structure import check_header, check_source, load_spec

SKILL_DIR = SCRIPTS_DIR.parent
REPO_VSF_DRIVER_DIR = SKILL_DIR.parents[3] / "source" / "hal" / "driver"


@pytest.fixture
def tmp_path() -> Path:
    base = Path(__file__).resolve().parent / ".tmp_run" / uuid.uuid4().hex
    base.mkdir(parents=True, exist_ok=True)
    try:
        yield base
    finally:
        shutil.rmtree(base, ignore_errors=True)


# ---------------------------------------------------------------------------
# 1. Arch-type auto detection
# ---------------------------------------------------------------------------

def test_detect_arch_type_baremetal() -> None:
    p = Path("source/hal/driver/Artery/AT32F43X/common/spi/spi.c")
    assert detect_arch_type(p, "NVIC_EnableIRQ(spi_ptr->irqn);") == "baremetal"


def test_detect_arch_type_rtos_hosted() -> None:
    p1 = Path("source/hal/driver/Espressif/ESP32/spi/spi.c")
    assert detect_arch_type(p1, "") == "rtos_hosted"

    p2 = Path("custom/my_spi.c")
    assert detect_arch_type(p2, '#include "driver/spi_master.h"\n') == "rtos_hosted"
    assert detect_arch_type(p2, "if (xPortInIsrContext()) {}") == "rtos_hosted"


def test_detect_arch_type_host_sim() -> None:
    p1 = Path("source/hal/driver/x86/win/uart/uart.c")
    assert detect_arch_type(p1, "") == "host_sim"

    p2 = Path("vsf_private/component/simulation/vsf_sim_spi.c")
    assert detect_arch_type(p2, "") == "host_sim"

    p3 = Path("custom/bus_driver.c")
    assert detect_arch_type(p3, "#include <Windows.h>\n") == "host_sim"


# ---------------------------------------------------------------------------
# 2. Baremetal track: clean vs defective
# ---------------------------------------------------------------------------

def test_baremetal_clean_driver(tmp_path: Path) -> None:
    drv = tmp_path / "Artery" / "AT32F435" / "spi" / "spi.c"
    drv.parent.mkdir(parents=True)
    drv.write_text(
        """
#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_SPI == ENABLED
#include "hal/vsf_hal.h"
#include "hal/driver/vendor_driver.h"

#define VSF_SPI_CFG_IMP_PREFIX          vsf_hw
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX   VSF_HW

typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {
    vsf_spi_t vsf_spi;
    spi_type *reg;
    vsf_spi_isr_t isr;
    vsf_hw_peripheral_en_t en;
    vsf_hw_peripheral_rst_t rst;
    uint8_t irqn;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_init)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if (0 == cfg_ptr->clock_hz) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    vsf_hw_peripheral_enable(spi_ptr->en);
    reset_hw->reset &= ~spi_ptr->rst;
    spi_ptr->isr = cfg_ptr->isr;
    if (cfg_ptr->isr.handler_fn != NULL) {
        NVIC_SetPriority(spi_ptr->irqn, cfg_ptr->isr.prio);
        NVIC_EnableIRQ(spi_ptr->irqn);
    } else {
        NVIC_DisableIRQ(spi_ptr->irqn);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fini)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    NVIC_DisableIRQ(spi_ptr->irqn);
    spi_ptr->reg->ctrl2 &= ~0xFFu;
}
#endif
""",
        encoding="utf-8",
    )
    errs, warns, arch = check_file(drv, arch_type="auto")
    assert arch == "baremetal"
    assert errs == []
    assert warns == []


def test_baremetal_catches_real_defects(tmp_path: Path) -> None:
    drv = tmp_path / "Artery" / "AT32F435" / "spi" / "spi.c"
    drv.parent.mkdir(parents=True)
    drv.write_text(
        """
vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_init)(vsf_hw_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr) {
    if (freq == 0) { freq = 1000000; }
    uint8_t req = DMAMUX_DMAREQ_ID_SPI1_TX;
    NVIC_EnableIRQ(SPI1_IRQn);
    return VSF_ERR_NONE;
}
void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_disable)(vsf_hw_spi_t *spi_ptr, vsf_spi_irq_mask_t mask) {
    NVIC_DisableIRQ(spi_ptr->irqn);
}
void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fini)(vsf_hw_spi_t *spi_ptr) {
    reg->CTRL2 &= ~1u;
    NVIC_DisableIRQ(spi_ptr->irqn);
}
""",
        encoding="utf-8",
    )
    errs, warns, arch = check_file(drv, arch_type="baremetal")
    assert arch == "baremetal"
    err_ids = {f.rule_id for f in errs}
    assert "silent-freq-default" in err_ids
    assert "hardcoded-clock" in err_ids
    assert "hardcoded-irq" in err_ids
    assert "nvic-priority-order" in err_ids
    assert "irq-disable-nvic-leak" in err_ids
    assert "fini-nvic-order" in err_ids


# ---------------------------------------------------------------------------
# 3. RTOS-hosted track (ESP32 FreeRTOS): zero baremetal false positives + defects
# ---------------------------------------------------------------------------

def test_rtos_hosted_clean_no_nvic_false_positives(tmp_path: Path) -> None:
    drv = tmp_path / "Espressif" / "ESP32" / "spi" / "spi.c"
    drv.parent.mkdir(parents=True)
    drv.write_text(
        """
#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_SPI == ENABLED
#include "hal/vsf_hal.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define VSF_SPI_CFG_IMP_PREFIX          vsf_hw
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX   VSF_HW

typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {
    vsf_spi_t vsf_spi;
    spi_device_handle_t dev;
    vsf_spi_isr_t isr;
    SemaphoreHandle_t done_sem;
    uint8_t *dma_buf;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);

static void IRAM_ATTR __vsf_hw_spi_post_isr(spi_transaction_t *trans)
{
    vsf_hw_spi_t *spi_ptr = (vsf_hw_spi_t *)trans->user;
    BaseType_t woken = pdFALSE;
    if (xPortInIsrContext()) {
        xSemaphoreGiveFromISR(spi_ptr->done_sem, &woken);
    } else {
        xSemaphoreGive(spi_ptr->done_sem);
    }
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_init)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if (0 == cfg_ptr->clock_hz) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    spi_ptr->dma_buf = heap_caps_malloc(256, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    return (spi_ptr->dma_buf != NULL) ? VSF_ERR_NONE : VSF_ERR_NOT_ENOUGH_RESOURCES;
}

vsf_spi_capability_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_capability)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return (vsf_spi_capability_t){
        .irq_mask = VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL,
        .support_hardware_cs = 1,
        .support_software_cs = 1,
        .cs_count = 3,
        .max_clock_hz = 40000000,
        .min_clock_hz = 100000,
    };
}
#define VSF_SPI_CFG_IMP_LV0(__IDX, __HAL_OP)
#include "hal/driver/common/spi/spi_template.inc"
#endif
""",
        encoding="utf-8",
    )
    errs, warns, arch = check_file(drv, arch_type="auto")
    assert arch == "rtos_hosted"
    assert errs == []
    assert warns == []


def test_rtos_hosted_catches_blocking_isr_and_baremetal_leak(tmp_path: Path) -> None:
    drv = tmp_path / "Espressif" / "ESP32" / "i2c" / "i2c.c"
    drv.parent.mkdir(parents=True)
    drv.write_text(
        """
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"

static void __vsf_hw_i2c_isr(void *arg)
{
    vTaskDelay(10);
    xSemaphoreTake(arg, portMAX_DELAY);
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_init)(vsf_hw_i2c_t *ptr, vsf_i2c_cfg_t *cfg)
{
    RCC->APB1ENR |= 1u;
    NVIC_EnableIRQ(31);
    void *dma_buf = heap_caps_malloc(128, MALLOC_CAP_SPIRAM);
    return VSF_ERR_NONE;
}
""",
        encoding="utf-8",
    )
    errs, warns, arch = check_file(drv, arch_type="rtos_hosted")
    assert arch == "rtos_hosted"
    err_ids = {f.rule_id for f in errs}
    warn_ids = {f.rule_id for f in warns}
    assert "rtos-isr-blocking-api" in err_ids
    assert "rtos-baremetal-rcc" in err_ids
    assert "rtos-baremetal-nvic" in err_ids
    assert "rtos-dma-heap-cap" in warn_ids


# ---------------------------------------------------------------------------
# 4. Host simulation track (PC virtual bus HAL): clean vs defective
# ---------------------------------------------------------------------------

def test_host_sim_clean_header_and_source(tmp_path: Path) -> None:
    hdr = tmp_path / "simulation" / "vsf_sim_spi.h"
    src = tmp_path / "simulation" / "vsf_sim_spi.c"
    hdr.parent.mkdir(parents=True)

    hdr.write_text(
        """
#ifndef __VSF_SIM_SPI_H__
#define __VSF_SIM_SPI_H__
#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_SPI == ENABLED
#include "hal/driver/common/template/vsf_template_spi.h"
typedef struct vsf_sim_spi_t vsf_sim_spi_t;
#endif
#endif
""",
        encoding="utf-8",
    )
    src.write_text(
        """
#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_SPI == ENABLED
#include "hal/vsf_hal.h"
#include "./vsf_sim_spi.h"

#define VSF_SPI_CFG_IMP_PREFIX          vsf_sim
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX   VSF_SIM

typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {
    vsf_spi_t vsf_spi;
    vsf_spi_isr_t isr;
    uint32_t clock_hz;
    bool slave_tx_preloaded;
    bool inject_underrun;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_init)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    if (0 == cfg_ptr->clock_hz) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    spi_ptr->clock_hz = cfg_ptr->clock_hz;
    spi_ptr->isr = cfg_ptr->isr;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fini)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_enable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_disable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_enable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_UNUSED_PARAM(irq_mask);
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_disable)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    vsf_spi_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_UNUSED_PARAM(irq_mask);
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_request_transfer)(
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) *spi_ptr,
    void *out_buf, void *in_buf, uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_UNUSED_PARAM(out_buf);
    VSF_UNUSED_PARAM(in_buf);
    VSF_UNUSED_PARAM(count);
    return VSF_ERR_NONE;
}

#define VSF_SPI_CFG_IMP_LV0(__IDX, __HAL_OP)
#include "hal/driver/common/spi/spi_template.inc"
#endif
""",
        encoding="utf-8",
    )

    errs_h, warns_h, arch_h = check_file(hdr, arch_type="auto")
    errs_c, warns_c, arch_c = check_file(src, arch_type="auto")
    assert arch_h == "host_sim"
    assert arch_c == "host_sim"
    assert errs_h == [] and warns_h == []
    assert errs_c == [] and warns_c == []

    spec = load_spec("spi", SCRIPTS_DIR / "check")
    res_h = check_header(str(hdr), spec, arch_type="host_sim")
    res_c = check_source(str(src), spec, arch_type="host_sim")
    assert res_h.errors == 0
    assert res_c.errors == 0


def test_host_sim_catches_reimplement_type_and_mutable_globals(tmp_path: Path) -> None:
    hdr = tmp_path / "simulation" / "vsf_sim_spi.h"
    src = tmp_path / "simulation" / "vsf_sim_spi.c"
    hdr.parent.mkdir(parents=True)

    hdr.write_text(
        """
#if VSF_HAL_USE_SPI == ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_TYPE_MODE ENABLED
#include "hal/driver/common/template/vsf_template_spi.h"
#endif
""",
        encoding="utf-8",
    )
    src.write_text(
        """
static uint32_t g_bad_mutable_counter = 0;

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_enable)(vsf_sim_spi_t *p, vsf_spi_irq_mask_t m)
{
    static int local_leak = 0;
    local_leak++;
    NVIC_EnableIRQ(1);
}
""",
        encoding="utf-8",
    )
    errs_h, _, _ = check_file(hdr, arch_type="host_sim")
    errs_c, warns_c, _ = check_file(src, arch_type="host_sim")
    assert any(f.rule_id == "host-sim-reimplement-type" for f in errs_h)
    assert any(f.rule_id == "host-sim-hw-register-access" for f in errs_c)
    assert any(f.rule_id == "host-sim-mutable-global" for f in errs_c)
    assert any(f.rule_id == "host-sim-mutable-global" for f in warns_c)

    spec = load_spec("spi", SCRIPTS_DIR / "check")
    res_h = check_header(str(hdr), spec, arch_type="host_sim")
    assert res_h.errors >= 1


# ---------------------------------------------------------------------------
# 5. Real repository smoke tests across AT32F402_405, AT32F43X, and ESP32
# ---------------------------------------------------------------------------

@pytest.mark.parametrize("periph", ["dma", "exti", "flash", "spi", "i2c"])
def test_real_at32f402_405_structure(periph: str) -> None:
    base = REPO_VSF_DRIVER_DIR / "Artery" / "AT32F402_405" / "common" / periph
    if not base.is_dir():
        pytest.skip(f"Missing real driver dir: {base}")
    spec = load_spec(periph, SCRIPTS_DIR / "check")
    res_h = check_header(str(base / f"{periph}.h"), spec, arch_type="baremetal")
    res_c = check_source(str(base / f"{periph}.c"), spec, arch_type="baremetal")
    assert res_h.errors == 0
    assert res_c.errors == 0


def test_real_at32f43x_usb_structure() -> None:
    base = REPO_VSF_DRIVER_DIR / "Artery" / "AT32F43X" / "common" / "usb"
    if not base.is_dir():
        pytest.skip(f"Missing real USB driver dir: {base}")
    spec = load_spec("usb", SCRIPTS_DIR / "check")
    res_h = check_header(str(base / "usb.h"), spec, arch_type="baremetal")
    res_c = check_source(str(base / "usb.c"), spec, arch_type="baremetal")
    assert res_h.errors == 0
    assert res_c.errors == 0


def test_real_at32f402_405_and_esp32_audit() -> None:
    if not REPO_VSF_DRIVER_DIR.is_dir():
        pytest.skip("Driver dir not present")
    rc_at32 = audit("Artery/AT32F402_405", REPO_VSF_DRIVER_DIR, None, None, arch_type="auto")
    assert rc_at32 in (EXIT_PASS, EXIT_WARNING)

    rc_esp = audit("Espressif/ESP32", REPO_VSF_DRIVER_DIR, None, None, arch_type="auto")
    assert rc_esp in (EXIT_PASS, EXIT_WARNING)

    errs_esp_dev, warns_esp_dev, arch_esp = check_file(
        REPO_VSF_DRIVER_DIR / "Espressif" / "ESP32" / "device.h", arch_type="auto"
    )
    assert arch_esp == "rtos_hosted"
    assert errs_esp_dev == [] and warns_esp_dev == []


def test_cli_entrypoints_three_tracks(tmp_path: Path) -> None:
    sim_h = tmp_path / "simulation" / "vsf_sim_i2c.h"
    sim_c = tmp_path / "simulation" / "vsf_sim_i2c.c"
    sim_h.parent.mkdir(parents=True)
    sim_h.write_text(
        """
#if VSF_HAL_USE_I2C == ENABLED
#include "hal/driver/common/template/vsf_template_i2c.h"
typedef struct vsf_sim_i2c_t vsf_sim_i2c_t;
#endif
""",
        encoding="utf-8",
    )
    sim_c.write_text(
        """
#if VSF_HAL_USE_I2C == ENABLED
#define VSF_I2C_CFG_IMP_PREFIX vsf_sim
#define VSF_I2C_CFG_IMP_UPCASE_PREFIX VSF_SIM
typedef struct VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) {
    vsf_i2c_t vsf_i2c;
    uint32_t clock_hz;
} VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t);
vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_init)(vsf_sim_i2c_t *p, vsf_i2c_cfg_t *c) {
    VSF_HAL_ASSERT(NULL != p);
    return VSF_ERR_NONE;
}
void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_fini)(vsf_sim_i2c_t *p) { VSF_HAL_ASSERT(NULL != p); }
fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_enable)(vsf_sim_i2c_t *p) { return fsm_rt_cpl; }
fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_disable)(vsf_sim_i2c_t *p) { return fsm_rt_cpl; }
void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_enable)(vsf_sim_i2c_t *p, vsf_i2c_irq_mask_t m) {}
void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_disable)(vsf_sim_i2c_t *p, vsf_i2c_irq_mask_t m) {}
vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_request)(vsf_sim_i2c_t *p, uint16_t a, vsf_i2c_cmd_t cmd, uint_fast16_t n, uint8_t *b) {
    return VSF_ERR_NONE;
}
vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_request)(vsf_sim_i2c_t *p, bool tx, uint_fast16_t n, uint8_t *b) {
    return VSF_ERR_NONE;
}
#define VSF_I2C_CFG_IMP_LV0(__IDX, __HAL_OP)
#include "hal/driver/common/i2c/i2c_template.inc"
#endif
""",
        encoding="utf-8",
    )

    p_qual = subprocess.run(
        [sys.executable, str(SCRIPTS_DIR / "check" / "quality.py"), "--arch-type", "host_sim", str(sim_h), str(sim_c)],
        capture_output=True, text=True, check=False,
    )
    assert p_qual.returncode == 0, p_qual.stdout + p_qual.stderr

    p_str_h = subprocess.run(
        [sys.executable, str(SCRIPTS_DIR / "check" / "structure.py"), "--periph", "i2c", "--side", "header", "--arch-type", "host_sim", str(sim_h)],
        capture_output=True, text=True, check=False,
    )
    assert p_str_h.returncode in (0, 2), p_str_h.stdout + p_str_h.stderr

    p_str_c = subprocess.run(
        [sys.executable, str(SCRIPTS_DIR / "check" / "structure.py"), "--periph", "i2c", "--side", "source", "--arch-type", "host_sim", str(sim_c)],
        capture_output=True, text=True, check=False,
    )
    assert p_str_c.returncode in (0, 2), p_str_c.stdout + p_str_c.stderr


# ---------------------------------------------------------------------------
# 6. GPIO output alternatives (write vs set+clear) & host_sim dynamic vtable
# ---------------------------------------------------------------------------

def _write_minimal_gpio_driver(path: Path, body: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        f"""
#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_GPIO == ENABLED
#define VSF_GPIO_CFG_IMP_PREFIX vsf_hw
#define VSF_GPIO_CFG_IMP_UPCASE_PREFIX VSF_HW
typedef struct VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t) {{
    vsf_gpio_t vsf_gpio;
}} VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_t);
vsf_gpio_pin_mask_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_read)(vsf_hw_gpio_t *p) {{
    VSF_HAL_ASSERT(NULL != p);
    return (vsf_gpio_pin_mask_t)p->reg->idt;
}}
vsf_err_t VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_port_config_pins)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_cfg_t *c) {{
    VSF_HAL_ASSERT(NULL != p);
    VSF_HAL_ASSERT(NULL != c);
    p->reg->cfgr = c->mode & m;
    return VSF_ERR_NONE;
}}
{body}
#define VSF_GPIO_CFG_IMP_LV0(__IDX, __HAL_OP)
#include "hal/driver/common/gpio/gpio_template.inc"
#endif
""",
        encoding="utf-8",
    )


def test_gpio_write_satisfies_set_clear_template_contract(tmp_path: Path) -> None:
    spec = load_spec("gpio", SCRIPTS_DIR / "check")

    drv_write = tmp_path / "write_only" / "gpio.c"
    _write_minimal_gpio_driver(
        drv_write,
        "void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_write)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_pin_mask_t v) {}",
    )
    assert check_source(str(drv_write), spec, arch_type="baremetal").errors == 0

    drv_set_clear = tmp_path / "set_clear" / "gpio.c"
    _write_minimal_gpio_driver(
        drv_set_clear,
        """
void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m) {}
void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_clear)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m) {}
""",
    )
    assert check_source(str(drv_set_clear), spec, arch_type="baremetal").errors == 0

    # Negative: _gpio_set_direction must NOT satisfy gpio_set, and missing _gpio_clear/_gpio_write must FAIL
    drv_missing_clear = tmp_path / "missing_clear" / "gpio.c"
    _write_minimal_gpio_driver(
        drv_missing_clear,
        """
void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set_direction)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_pin_mask_t d) {}
void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m) {}
""",
    )
    assert check_source(str(drv_missing_clear), spec, arch_type="baremetal").errors >= 1

    drv_neither = tmp_path / "neither" / "gpio.c"
    _write_minimal_gpio_driver(
        drv_neither,
        "void VSF_MCONNECT(VSF_GPIO_CFG_IMP_PREFIX, _gpio_set_direction)(vsf_hw_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_pin_mask_t d) {}",
    )
    assert check_source(str(drv_neither), spec, arch_type="baremetal").errors >= 1


def test_host_sim_dynamic_vtable_positive_and_negative(tmp_path: Path) -> None:
    spec = load_spec("spi", SCRIPTS_DIR / "check")
    sim_dir = tmp_path / "simulation"
    sim_dir.mkdir(parents=True)

    hdr = sim_dir / "vsf_sim_spi.h"
    src = sim_dir / "vsf_sim_spi.c"
    hdr.write_text(
        """
#ifndef __VSF_SIM_SPI_H__
#define __VSF_SIM_SPI_H__
#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_SPI == ENABLED
#include "hal/driver/common/template/vsf_template_spi.h"
#endif
vsf_declare_class(vsf_sim_spi_t)
vsf_class(vsf_sim_spi_t) {
    public_member(
        vsf_spi_t vsf_spi;
    )
};
#endif
""",
        encoding="utf-8",
    )
    valid_src = """
#include "./vsf_sim_spi.h"
#if VSF_HAL_USE_SPI == ENABLED
static const vsf_spi_op_t __vsf_sim_spi_op = {
    VSF_SPI_APIS(vsf_sim_spi)
};
vsf_err_t vsf_sim_spi_init(vsf_sim_spi_t *p, vsf_spi_cfg_t *c) { return VSF_ERR_NONE; }
void vsf_sim_spi_fini(vsf_sim_spi_t *p) {}
fsm_rt_t vsf_sim_spi_enable(vsf_sim_spi_t *p) { return fsm_rt_cpl; }
fsm_rt_t vsf_sim_spi_disable(vsf_sim_spi_t *p) { return fsm_rt_cpl; }
void vsf_sim_spi_irq_enable(vsf_sim_spi_t *p, vsf_spi_irq_mask_t m) {}
void vsf_sim_spi_irq_disable(vsf_sim_spi_t *p, vsf_spi_irq_mask_t m) {}
vsf_err_t vsf_sim_spi_request_transfer(vsf_sim_spi_t *p, void *o, void *i, uint_fast32_t n) { return VSF_ERR_NONE; }
#endif
"""
    src.write_text(valid_src, encoding="utf-8")

    assert check_header(str(hdr), spec, arch_type="host_sim").errors == 0
    assert check_source(str(src), spec, arch_type="host_sim").errors == 0
    errs_c, warns_c, arch_c = check_file(src, arch_type="auto")
    assert arch_c == "host_sim"
    assert errs_c == [] and warns_c == []

    # Negative 1: dynamic vtable in baremetal mode is NOT exempt from IMP_LV0/template.inc
    assert check_source(str(src), spec, arch_type="baremetal").errors >= 1

    # Negative 2: missing required API in host_sim dynamic vtable must still FAIL
    src_missing_api = sim_dir / "vsf_sim_spi_missing_api.c"
    (sim_dir / "vsf_sim_spi_missing_api.h").write_text(hdr.read_text(encoding="utf-8"), encoding="utf-8")
    src_missing_api.write_text(valid_src.replace("vsf_sim_spi_init", "vsf_sim_spi_other"), encoding="utf-8")
    assert check_source(str(src_missing_api), spec, arch_type="host_sim").errors >= 1

    # Negative 3: host_sim driver with neither IMP_LV0 nor vsf_spi_op_t must FAIL
    src_no_inst = sim_dir / "vsf_sim_spi_no_inst.c"
    (sim_dir / "vsf_sim_spi_no_inst.h").write_text(hdr.read_text(encoding="utf-8"), encoding="utf-8")
    src_no_inst.write_text(valid_src.replace("vsf_spi_op_t", "uint32_t"), encoding="utf-8")
    assert check_source(str(src_no_inst), spec, arch_type="host_sim").errors >= 1

    # Negative 4: REIMPLEMENT_TYPE_* in host_sim header must still FAIL
    hdr_reimpl = sim_dir / "vsf_sim_spi_bad.h"
    hdr_reimpl.write_text(
        "#if VSF_HAL_USE_SPI == ENABLED\n#define VSF_SPI_CFG_REIMPLEMENT_TYPE_MODE ENABLED\n#endif\n",
        encoding="utf-8",
    )
    assert check_header(str(hdr_reimpl), spec, arch_type="host_sim").errors >= 1


# ---------------------------------------------------------------------------
# 7. Deterministic quality rules: LV0 isolation, flat struct, magic shift
# ---------------------------------------------------------------------------

def test_lv0_isolation_cross_periph_call(tmp_path: Path) -> None:
    bad_spi = tmp_path / "Artery" / "AT32F43X" / "common" / "spi" / "spi.c"
    bad_spi.parent.mkdir(parents=True)
    bad_spi.write_text(
        """
void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_cs_active)(vsf_hw_spi_t *spi_ptr, uint_fast8_t idx)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    vsf_gpio_clear(spi_ptr->cs_gpio, 1u << 4);
}
""",
        encoding="utf-8",
    )
    errs, _, _ = check_file(bad_spi, arch_type="baremetal")
    assert any(f.rule_id == "lv0-cross-periph-call" for f in errs)

    # Generic LV1 wrapper under driver/common/ is allowed to compose SPI + GPIO
    common_wrap = tmp_path / "source" / "hal" / "driver" / "common" / "spi" / "gpio_cs_spi.c"
    common_wrap.parent.mkdir(parents=True)
    common_wrap.write_text(
        """
void vsf_gpio_cs_spi_cs_active(vsf_gpio_cs_spi_t *spi_ptr, uint_fast8_t idx)
{
    vsf_gpio_clear(spi_ptr->cs_pins[idx].gpio, spi_ptr->cs_pins[idx].pin_mask);
}
""",
        encoding="utf-8",
    )
    errs_wrap, _, _ = check_file(common_wrap, arch_type="baremetal")
    assert not any(f.rule_id == "lv0-cross-periph-call" for f in errs_wrap)


def test_flat_driver_struct_grouping(tmp_path: Path) -> None:
    flat_spi = tmp_path / "Artery" / "AT32F43X" / "common" / "spi" / "spi.c"
    flat_spi.parent.mkdir(parents=True)
    flat_fields = "\n".join(f"    uint32_t field_{i};" for i in range(14))
    flat_spi.write_text(
        f"""
typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {{
    vsf_spi_t vsf_spi;
{flat_fields}
}} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);
""",
        encoding="utf-8",
    )
    _, warns_flat, _ = check_file(flat_spi, arch_type="baremetal")
    assert any(f.rule_id == "flat-driver-struct" for f in warns_flat)

    grouped_spi = tmp_path / "Artery" / "AT32F43X" / "common" / "spi" / "spi_grouped.c"
    grouped_spi.write_text(
        """
typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {
    vsf_spi_t vsf_spi;
    vsf_spi_cfg_t cfg;
    struct {
        vsf_spi_isr_t isr;
        vsf_spi_irq_mask_t mask;
    } irq;
    struct {
        uint32_t count;
        bool is_busy;
        uint8_t dummy_tx[4];
        uint8_t dummy_rx[4];
    } xfer;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);
""",
        encoding="utf-8",
    )
    _, warns_grouped, _ = check_file(grouped_spi, arch_type="baremetal")
    assert not any(f.rule_id == "flat-driver-struct" for f in warns_grouped)


def test_magic_reg_shift_outside_define(tmp_path: Path) -> None:
    drv = tmp_path / "Artery" / "AT32F43X" / "common" / "i2c" / "i2c.c"
    drv.parent.mkdir(parents=True)
    drv.write_text(
        """
#define VSF_HW_I2C_NAMED_BIT    (1u << 6)
#define VSF_HW_I2C_CLR_MASK     (0x0Fu << 8)

void vsf_hw_i2c_cfg(vsf_hw_i2c_t *ptr, uint32_t ch)
{
    ptr->reg->ctrl1 |= (1u << 6);
    ptr->reg->clr = 0x0Fu << (ch * 4u);
    ptr->reg->ctrl2 |= VSF_HW_I2C_NAMED_BIT;
}
""",
        encoding="utf-8",
    )
    _, warns, _ = check_file(drv, arch_type="baremetal")
    shift_warns = [f for f in warns if f.rule_id == "magic-reg-shift"]
    assert len(shift_warns) == 2
    assert {f.line for f in shift_warns} == {7, 8}


def test_real_at32f43x_and_espressif_clean_audit_and_spi() -> None:
    if not REPO_VSF_DRIVER_DIR.is_dir():
        pytest.skip("Driver dir not present")
    rc_at43x = audit("Artery/AT32F43X", REPO_VSF_DRIVER_DIR, None, None, arch_type="auto")
    assert rc_at43x in (EXIT_PASS, EXIT_WARNING)

    for rel in (
        Path("Artery/AT32F43X/common/spi/spi.c"),
        Path("Espressif/common/spi/spi.c"),
    ):
        errs, warns, _ = check_file(REPO_VSF_DRIVER_DIR / rel, arch_type="auto")
        assert not any(f.rule_id == "lv0-cross-periph-call" for f in errs), errs
        assert not any(f.rule_id in ("flat-driver-struct", "magic-reg-shift") for f in warns), warns


