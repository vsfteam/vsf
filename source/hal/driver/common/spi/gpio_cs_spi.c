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

/*============================ INCLUDES ======================================*/

#define __VSF_HAL_USE_GPIO_CS_SPI_CLASS_IMPLEMENT
#include "hal/vsf_hal_cfg.h"

#if (VSF_HAL_USE_SPI == ENABLED) && (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_GPIO_CS_SPI == ENABLED)

#include "hal/driver/driver.h"
#include "./gpio_cs_spi.h"

/*============================ MACROS ========================================*/

#ifdef VSF_GPIO_CS_SPI_CFG_CALL_PREFIX
#undef VSF_SPI_CFG_PREFIX
#define VSF_SPI_CFG_PREFIX VSF_GPIO_CS_SPI_CFG_CALL_PREFIX
#endif

#define VSF_SPI_IMP_DEC_EXTERN_OP ENABLED

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_gpio_cs_spi_isr_handler(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_gpio_cs_spi_set_pin(const vsf_gpio_cs_spi_pin_t *pin, bool active)
{
    bool drive_high = active ? pin->active_high : !pin->active_high;
    if (drive_high) {
        vsf_gpio_set(pin->gpio, pin->pin_mask);
    } else {
        vsf_gpio_clear(pin->gpio, pin->pin_mask);
    }
}

static void __vsf_gpio_cs_spi_deassert_all(vsf_gpio_cs_spi_t *spi_ptr)
{
    if (!spi_ptr->is_master || !spi_ptr->is_sw_cs || (spi_ptr->cs_pins == NULL)) {
        spi_ptr->active_cs_mask = 0u;
        return;
    }

    for (uint8_t i = 0u; i < spi_ptr->cs_count; i++) {
        if ((spi_ptr->active_cs_mask & (1ULL << i)) != 0u) {
            __vsf_gpio_cs_spi_set_pin(&spi_ptr->cs_pins[i], false);
        }
    }
    spi_ptr->active_cs_mask = 0u;
}

static void __vsf_gpio_cs_spi_isr_handler(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    vsf_gpio_cs_spi_t *gpio_cs_spi_ptr = (vsf_gpio_cs_spi_t *)target_ptr;
    VSF_HAL_ASSERT(gpio_cs_spi_ptr != NULL);

    if (gpio_cs_spi_ptr->isr.handler_fn != NULL) {
        gpio_cs_spi_ptr->isr.handler_fn(gpio_cs_spi_ptr->isr.target_ptr, (vsf_spi_t *)gpio_cs_spi_ptr, irq_mask);
    }
}

vsf_err_t vsf_gpio_cs_spi_init(vsf_gpio_cs_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);
    VSF_HAL_ASSERT((spi_ptr->cs_count == 0u) || (spi_ptr->cs_pins != NULL));
    VSF_HAL_ASSERT(spi_ptr->cs_count <= VSF_GPIO_CS_SPI_CFG_MAX_CS_COUNT);

    vsf_spi_isr_t orig_isr = spi_ptr->isr;
    vsf_spi_cfg_t inner_cfg = *cfg_ptr;
    spi_ptr->isr = cfg_ptr->isr;
    if (cfg_ptr->isr.handler_fn != NULL) {
        inner_cfg.isr.handler_fn = __vsf_gpio_cs_spi_isr_handler;
        inner_cfg.isr.target_ptr = spi_ptr;
    }

    vsf_err_t err = vsf_spi_init(spi_ptr->spi, &inner_cfg);
    if (err != VSF_ERR_NONE) {
        spi_ptr->isr = orig_isr;
        return err;
    }

    spi_ptr->is_master = (cfg_ptr->mode & VSF_SPI_DIR_MODE_MASK) == VSF_SPI_MASTER;
    spi_ptr->is_sw_cs = (cfg_ptr->mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_SOFTWARE_MODE;
    spi_ptr->active_cs_mask = 0u;

    if (spi_ptr->is_master && spi_ptr->is_sw_cs) {
        for (uint8_t i = 0u; i < spi_ptr->cs_count; i++) {
            const vsf_gpio_cs_spi_pin_t *pin = &spi_ptr->cs_pins[i];
            VSF_HAL_ASSERT((pin->gpio != NULL) && (pin->pin_mask != 0u));

            // Preload inactive output latch before enabling push-pull output to avoid glitches.
            __vsf_gpio_cs_spi_set_pin(pin, false);
            vsf_gpio_cfg_t gpio_cfg = {
                .mode = VSF_GPIO_OUTPUT_PUSH_PULL,
            };
            (void)vsf_gpio_port_config_pins(pin->gpio, pin->pin_mask, &gpio_cfg);
        }
        if (spi_ptr->on_mode_change_fn != NULL) {
            spi_ptr->on_mode_change_fn(spi_ptr->mode_change_target_ptr, spi_ptr, VSF_GPIO_CS_SPI_PIN_MODE_MASTER_SW_CS,
                                       cfg_ptr);
        }
    } else if (spi_ptr->on_mode_change_fn != NULL) {
        spi_ptr->on_mode_change_fn(spi_ptr->mode_change_target_ptr, spi_ptr, VSF_GPIO_CS_SPI_PIN_MODE_HW_CS, cfg_ptr);
    }

    return VSF_ERR_NONE;
}

void vsf_gpio_cs_spi_fini(vsf_gpio_cs_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    __vsf_gpio_cs_spi_deassert_all(spi_ptr);
    vsf_spi_fini(spi_ptr->spi);
    if (spi_ptr->on_mode_change_fn != NULL) {
        spi_ptr->on_mode_change_fn(spi_ptr->mode_change_target_ptr, spi_ptr, VSF_GPIO_CS_SPI_PIN_MODE_FINI, NULL);
    }
    spi_ptr->isr = (vsf_spi_isr_t){ 0 };
    spi_ptr->is_master = false;
    spi_ptr->is_sw_cs = false;
}

vsf_err_t vsf_gpio_cs_spi_get_configuration(vsf_gpio_cs_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    vsf_err_t err = vsf_spi_get_configuration(spi_ptr->spi, cfg_ptr);
    if (err == VSF_ERR_NONE) {
        cfg_ptr->isr = spi_ptr->isr;
    }
    return err;
}

fsm_rt_t vsf_gpio_cs_spi_enable(vsf_gpio_cs_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    return vsf_spi_enable(spi_ptr->spi);
}

fsm_rt_t vsf_gpio_cs_spi_disable(vsf_gpio_cs_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    fsm_rt_t rt = vsf_spi_disable(spi_ptr->spi);
    if (rt == fsm_rt_cpl) {
        __vsf_gpio_cs_spi_deassert_all(spi_ptr);
    }
    return rt;
}

void vsf_gpio_cs_spi_irq_enable(vsf_gpio_cs_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    vsf_spi_irq_enable(spi_ptr->spi, irq_mask);
}

void vsf_gpio_cs_spi_irq_disable(vsf_gpio_cs_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    vsf_spi_irq_disable(spi_ptr->spi, irq_mask);
}

vsf_spi_irq_mask_t vsf_gpio_cs_spi_irq_clear(vsf_gpio_cs_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    return vsf_spi_irq_clear(spi_ptr->spi, irq_mask);
}

vsf_spi_status_t vsf_gpio_cs_spi_status(vsf_gpio_cs_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    return vsf_spi_status(spi_ptr->spi);
}

vsf_spi_capability_t vsf_gpio_cs_spi_capability(vsf_gpio_cs_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    vsf_spi_capability_t cap = vsf_spi_capability(spi_ptr->spi);
    if (spi_ptr->cs_count > 0u) {
        cap.support_software_cs = 1u;
        cap.cs_count = spi_ptr->cs_count;
    }
    return cap;
}

vsf_err_t vsf_gpio_cs_spi_cs_active(vsf_gpio_cs_spi_t *spi_ptr, uint_fast8_t index)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    if (spi_ptr->is_master && spi_ptr->is_sw_cs) {
        if (index >= spi_ptr->cs_count) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        const vsf_gpio_cs_spi_pin_t *pin = &spi_ptr->cs_pins[index];
        __vsf_gpio_cs_spi_set_pin(pin, true);
        vsf_err_t err = vsf_spi_cs_active(spi_ptr->spi, 0u);
        if (err == VSF_ERR_NONE) {
            spi_ptr->active_cs_mask |= (1ULL << index);
        } else {
            __vsf_gpio_cs_spi_set_pin(pin, false);
        }
        return err;
    }

    return vsf_spi_cs_active(spi_ptr->spi, index);
}

vsf_err_t vsf_gpio_cs_spi_cs_inactive(vsf_gpio_cs_spi_t *spi_ptr, uint_fast8_t index)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    if (spi_ptr->is_master && spi_ptr->is_sw_cs) {
        if (index >= spi_ptr->cs_count) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        vsf_err_t err = VSF_ERR_NONE;
        if ((spi_ptr->active_cs_mask & ~(1ULL << index)) == 0u) {
            err = vsf_spi_cs_inactive(spi_ptr->spi, 0u);
        }
        if (err == VSF_ERR_NONE) {
            __vsf_gpio_cs_spi_set_pin(&spi_ptr->cs_pins[index], false);
            spi_ptr->active_cs_mask &= ~(1ULL << index);
        }
        return err;
    }

    return vsf_spi_cs_inactive(spi_ptr->spi, index);
}

void vsf_gpio_cs_spi_fifo_transfer(vsf_gpio_cs_spi_t *spi_ptr, void *out_buffer_ptr, uint_fast32_t *out_offset_ptr,
                                   void *in_buffer_ptr, uint_fast32_t *in_offset_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    vsf_spi_fifo_transfer(spi_ptr->spi, out_buffer_ptr, out_offset_ptr, in_buffer_ptr, in_offset_ptr, count);
}

vsf_err_t vsf_gpio_cs_spi_request_transfer(vsf_gpio_cs_spi_t *spi_ptr, void *out_buffer_ptr, void *in_buffer_ptr,
                                           uint_fast32_t count)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    return vsf_spi_request_transfer(spi_ptr->spi, out_buffer_ptr, in_buffer_ptr, count);
}

vsf_err_t vsf_gpio_cs_spi_cancel_transfer(vsf_gpio_cs_spi_t *spi_ptr)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    vsf_err_t err = vsf_spi_cancel_transfer(spi_ptr->spi);
    if (err == VSF_ERR_NONE) {
        __vsf_gpio_cs_spi_deassert_all(spi_ptr);
    }
    return err;
}

void vsf_gpio_cs_spi_get_transferred_count(vsf_gpio_cs_spi_t *spi_ptr, uint_fast32_t *sent_count,
                                           uint_fast32_t *received_count)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    vsf_spi_get_transferred_count(spi_ptr->spi, sent_count, received_count);
}

vsf_err_t vsf_gpio_cs_spi_ctrl(vsf_gpio_cs_spi_t *spi_ptr, vsf_spi_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(spi_ptr != NULL);
    VSF_HAL_ASSERT(spi_ptr->spi != NULL);

    return vsf_spi_ctrl(spi_ptr->spi, ctrl, param);
}

/*============================ INCLUDES ======================================*/

#define VSF_SPI_CFG_IMP_PREFIX                        vsf_gpio_cs
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX                 VSF_GPIO_CS
#define VSF_SPI_CFG_IMP_EXTERN_OP                     ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#include "hal/driver/common/spi/spi_template.inc"

#endif
/* EOF */
