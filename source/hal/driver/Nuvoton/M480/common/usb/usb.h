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

#ifndef __HAL_DRIVER_NUVOTON_M480_USB_H__
#define __HAL_DRIVER_NUVOTON_M480_USB_H__

/*============================ INCLUDES ======================================*/
#include "hal/vsf_hal_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED || VSF_USE_USB_HOST == ENABLED

#include "../../__device.h"
#if VSF_USE_USB_HOST == ENABLED
#   include "./ohci/ohci.h"
#endif
#if VSF_USE_USB_DEVICE == ENABLED
#   include "./dc/usbd_hs.h"
#endif

/*============================ MACROS ========================================*/

#if VSF_USE_USB_HOST == ENABLED
#   define ____USB_HC_DEF(__N, __TYPE)                                          \
        extern m480_##__TYPE##_t USB_HC##__N##_IP;                              \
        extern const i_usb_hc_ip_t VSF_USB_HC##__N##_IP;
#   define __USB_HC_DEF(__N, __TYPE)        ____USB_HC_DEF(__N, __TYPE)
#   define USB_HC_DEF(__N, __VALUE)         __USB_HC_DEF(__N, VSF_HW_USB_HC##__N##_TYPE)
#endif

#if VSF_USE_USB_DEVICE == ENABLED
#   define ____USB_DC_DEF(__N, __TYPE)                                          \
        extern m480_##__TYPE##_t USB_DC##__N;                                   \
        extern const i_usb_dc_t VSF_USB_DC##__N;
#   define __USB_DC_DEF(__N, __TYPE)        ____USB_DC_DEF(__N, __TYPE)
#   define USB_DC_DEF(__N, __VALUE)         __USB_DC_DEF(__N, VSF_HW_USB_DC##__N##_TYPE)
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/

#if VSF_USE_USB_HOST == ENABLED && VSF_HW_USB_HC_COUNT > 0
VSF_MREPEAT(VSF_HW_USB_HC_COUNT, USB_HC_DEF, NULL)
#endif
#if VSF_USE_USB_DEVICE == ENABLED && VSF_HW_USB_DC_COUNT > 0
VSF_MREPEAT(VSF_HW_USB_DC_COUNT, USB_DC_DEF, NULL)
#endif

/*============================ INCLUDES ======================================*/
/*============================ PROTOTYPES ====================================*/

#endif
#endif
/* EOF */
