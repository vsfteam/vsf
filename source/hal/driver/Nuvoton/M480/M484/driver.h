/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#   include "../__device.h"

#else

#   ifndef __HAL_DRIVER_NUVOTON_M484_H__
#       define __HAL_DRIVER_NUVOTON_M484_H__

/*============================ INCLUDES ======================================*/

#       include "hal/vsf_hal_cfg.h"
#       include "./device.h"
#       include "./interrupt_swi.h"
#       include "../common/gpio/gpio.h"
#       include "../common/dma/dma.h"
//#       include "../common/pm/pm.h"
#if VSF_USE_USB_DEVICE == ENABLED || VSF_USE_USB_HOST == ENABLED
#       include "../common/usb/usb.h"
#endif
#       include "../common/usart/usart.h"
#       include "../common/spi/spi.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ INCLUDES ======================================*/

#if VSF_HAL_USE_GPIO == ENABLED
#   include "hal/driver/common/template/vsf_template_gpio.h"

#   define VSF_GPIO_CFG_DEC_PREFIX                      vsf_hw
#   define VSF_GPIO_CFG_DEC_UPCASE_PREFIX               VSF_HW
#   include "hal/driver/common/gpio/gpio_template.h"
#endif

#if VSF_HAL_USE_DMA == ENABLED
#   include "hal/driver/common/template/vsf_template_dma.h"

#   define VSF_DMA_CFG_DEC_PREFIX                       vsf_hw
#   define VSF_DMA_CFG_DEC_UPCASE_PREFIX                VSF_HW
#   include "hal/driver/common/dma/dma_template.h"
#endif

#if VSF_HAL_USE_SPI == ENABLED
#   include "hal/driver/common/template/vsf_template_spi.h"

#   define VSF_SPI_CFG_DEC_PREFIX                       vsf_hw
#   define VSF_SPI_CFG_DEC_UPCASE_PREFIX                VSF_HW
#   include "hal/driver/common/spi/spi_template.h"
#endif

#if VSF_HAL_USE_USART == ENABLED
#   include "hal/driver/common/template/vsf_template_usart.h"

#   define VSF_USART_CFG_DEC_PREFIX                     vsf_hw
#   define VSF_USART_CFG_DEC_UPCASE_PREFIX              VSF_HW
#   include "hal/driver/common/usart/usart_template.h"
#endif

#   endif

#endif
/* EOF */
