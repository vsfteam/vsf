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

#if defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__) || defined(__VSF_HAL_SHOW_VENDOR_INFO__)

#   include "./device.h"

#else

#ifndef __HAL_DRIVER_ARM_VERSATILEPB_H__
#define __HAL_DRIVER_ARM_VERSATILEPB_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "./device.h"

#include "./sdio/sdio.h"
#include "./uart/uart.h"
#include "./timer/timer.h"

#if VSF_HAL_USE_SDIO == ENABLED
#   include "hal/driver/common/template/vsf_template_sdio.h"

#   define VSF_SDIO_CFG_DEC_PREFIX              vsf_hw
#   define VSF_SDIO_CFG_DEC_UPCASE_PREFIX       VSF_HW
#   include "hal/driver/common/sdio/sdio_template.h"
#endif

#if VSF_HAL_USE_USART == ENABLED
#   include "hal/driver/common/template/vsf_template_usart.h"

#   define VSF_USART_CFG_DEC_PREFIX             vsf_hw
#   define VSF_USART_CFG_DEC_UPCASE_PREFIX      VSF_HW
#   include "hal/driver/common/usart/usart_template.h"
#endif

#if VSF_HAL_USE_TIMER == ENABLED
#   include "hal/driver/common/template/vsf_template_timer.h"

#   define VSF_TIMER_CFG_DEC_PREFIX             vsf_hw
#   define VSF_TIMER_CFG_DEC_UPCASE_PREFIX      VSF_HW
#   include "hal/driver/common/timer/timer_template.h"
#endif

/*============================ MACROS ========================================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
extern "C" {
#endif

extern bool vsf_driver_init(void);
extern void vsf_hw_versatilepb_irq_enable(IRQn_Type irqn);
extern void vsf_hw_versatilepb_irq_disable(IRQn_Type irqn);

#ifdef __cplusplus
}
#endif

#endif      // __HAL_DRIVER_ARM_VERSATILEPB_H__
#endif      // __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
/* EOF */
