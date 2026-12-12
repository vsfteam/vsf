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

#ifndef __VSF_SIM_BUS_HAL_CFG_H__
#define __VSF_SIM_BUS_HAL_CFG_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

/*============================ MACROS ========================================*/

#ifndef VSF_SIM_BUS_HAL_CFG_USART_NUM
#define VSF_SIM_BUS_HAL_CFG_USART_NUM 2u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_SPI_NUM
#define VSF_SIM_BUS_HAL_CFG_SPI_NUM 2u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_I2C_NUM
#define VSF_SIM_BUS_HAL_CFG_I2C_NUM 2u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE
#define VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE 4096u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE
#define VSF_SIM_BUS_HAL_CFG_USART_FIFO_SIZE 256u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE
#define VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE 4096u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE
#define VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE 512u
#endif

#ifndef VSF_SIM_BUS_HAL_CFG_LOCK_TIMEOUT_MS
#define VSF_SIM_BUS_HAL_CFG_LOCK_TIMEOUT_MS 2000u
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#endif

#endif
