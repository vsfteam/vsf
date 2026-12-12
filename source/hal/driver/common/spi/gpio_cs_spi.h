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

#ifndef __HAL_DRIVER_GPIO_CS_SPI_H__
#define __HAL_DRIVER_GPIO_CS_SPI_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#ifndef VSF_HAL_USE_GPIO_CS_SPI
#define VSF_HAL_USE_GPIO_CS_SPI ENABLED
#endif

#if (VSF_HAL_USE_SPI == ENABLED) && (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_GPIO_CS_SPI == ENABLED)

#if defined(__VSF_HAL_USE_GPIO_CS_SPI_CLASS_IMPLEMENT)
#undef __VSF_HAL_USE_GPIO_CS_SPI_CLASS_IMPLEMENT
#define __VSF_CLASS_IMPLEMENT__
#elif defined(__VSF_HAL_USE_GPIO_CS_SPI_CLASS_INHERIT__)
#undef __VSF_HAL_USE_GPIO_CS_SPI_CLASS_INHERIT__
#define __VSF_CLASS_INHERIT__
#endif

#include "utilities/ooc_class.h"

/*============================ MACROS ========================================*/

#ifndef VSF_GPIO_CS_SPI_CFG_MULTI_CLASS
#define VSF_GPIO_CS_SPI_CFG_MULTI_CLASS VSF_SPI_CFG_MULTI_CLASS
#endif

#ifndef VSF_GPIO_CS_SPI_CFG_MAX_CS_COUNT
#define VSF_GPIO_CS_SPI_CFG_MAX_CS_COUNT 63u
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#if VSF_GPIO_CS_SPI_CFG_MULTI_CLASS == ENABLED
#define __describe_gpio_cs_spi_op() .use_as__vsf_spi_t = { .op = &vsf_gpio_cs_spi_op },
#else
#define __describe_gpio_cs_spi_op()
#endif

#define __describe_gpio_cs_spi(__name, __spi, __cs_pins, __cs_count, ...)                           \
    vsf_gpio_cs_spi_t __name = { __describe_gpio_cs_spi_op().spi = (__spi), .cs_pins = (__cs_pins), \
                                 .cs_count = (__cs_count), __VA_ARGS__ };

#define describe_gpio_cs_spi(__name, __spi, __cs_pins, __cs_count, ...) \
    __describe_gpio_cs_spi(__name, __spi, __cs_pins, __cs_count, __VA_ARGS__)

/*============================ TYPES =========================================*/

typedef enum vsf_gpio_cs_spi_pin_mode_t {
    VSF_GPIO_CS_SPI_PIN_MODE_MASTER_SW_CS = 0,
    VSF_GPIO_CS_SPI_PIN_MODE_HW_CS,
    VSF_GPIO_CS_SPI_PIN_MODE_FINI,
} vsf_gpio_cs_spi_pin_mode_t;

typedef struct vsf_gpio_cs_spi_pin_t {
    vsf_gpio_t *gpio;
    vsf_gpio_pin_mask_t pin_mask;
    bool active_high;
} vsf_gpio_cs_spi_pin_t;

typedef struct vsf_gpio_cs_spi_t vsf_gpio_cs_spi_t;

typedef void vsf_gpio_cs_spi_mode_change_handler_t(void *target_ptr, vsf_gpio_cs_spi_t *spi_ptr,
                                                   vsf_gpio_cs_spi_pin_mode_t pin_mode, vsf_spi_cfg_t *cfg_ptr);

// clang-format off
vsf_class(vsf_gpio_cs_spi_t) {
    public_member(
#if VSF_GPIO_CS_SPI_CFG_MULTI_CLASS == ENABLED
        implement(vsf_spi_t)
#endif
        vsf_spi_t                             *spi;
        const vsf_gpio_cs_spi_pin_t           *cs_pins;
        uint8_t                                cs_count;
        vsf_gpio_cs_spi_mode_change_handler_t *on_mode_change_fn;
        void                                  *mode_change_target_ptr;
    )

    private_member(
        vsf_spi_isr_t isr;
        uint64_t      active_cs_mask;
        bool          is_master;
        bool          is_sw_cs;
    )
};
// clang-format on

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ INCLUDES ======================================*/

#define VSF_SPI_CFG_DEC_PREFIX        vsf_gpio_cs
#define VSF_SPI_CFG_DEC_UPCASE_PREFIX VSF_GPIO_CS
#define VSF_SPI_CFG_DEC_EXTERN_OP     ENABLED
#include "hal/driver/common/spi/spi_template.h"

/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

#endif

#endif
/* EOF */
