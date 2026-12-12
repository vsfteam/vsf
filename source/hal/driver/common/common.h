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



/*============================ INCLUDES ======================================*/
#include "hal/vsf_hal_cfg.h"

#ifndef __HAL_DRIVER_COMMON_H__
#define __HAL_DRIVER_COMMON_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "template/vsf_template.h"

/*============================ MACROS ========================================*/
/*============================ INCLUDES ======================================*/

#    include "hal/driver/common/adc/adc_interface.h"
#    include "hal/driver/common/flash/flash_interface.h"
#    include "hal/driver/common/gpio/exti_gpio.h"
#    include "hal/driver/common/i2c/i2c_request.h"
#    include "hal/driver/common/i2c/mrequest_i2c.h"
#    include "hal/driver/common/i2c/multiplex_i2c.h"
#    include "hal/driver/common/spi/fifo2req_spi.h"
#    include "hal/driver/common/spi/gpio_cs_spi.h"
#    include "hal/driver/common/spi/multiplex_spi.h"
#    include "hal/driver/common/spi/spi_interface.h"
#    include "hal/driver/common/rng/multiplex_rng.h"
#    include "hal/driver/common/usart/fifo2req_usart.h"
#    include "hal/driver/common/usart/usart_interface.h"

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif
/* EOF */
