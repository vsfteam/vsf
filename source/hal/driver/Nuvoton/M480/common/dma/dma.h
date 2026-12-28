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

#ifndef __HAL_DRIVER_NUVOTON_M480_DMA_H__
#define __HAL_DRIVER_NUVOTON_M480_DMA_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "../../__device.h"

#if VSF_HAL_USE_DMA == ENABLED

#include "hal/driver/common/template/vsf_template_hal_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_DMA_CFG_REIMPLEMENT_TYPE_ADDR           ENABLED

#define M484_DMA_REQUEST_MAX_SIZE                   65536u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if VSF_DMA_CFG_REIMPLEMENT_TYPE_ADDR == ENABLED
typedef uintptr_t vsf_dma_addr_t;
#endif

/*============================ INCLUDES ======================================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif /* VSF_HAL_USE_DMA == ENABLED */
#endif /* __HAL_DRIVER_NUVOTON_M480_DMA_H__ */
/* EOF */
