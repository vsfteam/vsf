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

#if VSF_USE_USB_DEVICE == ENABLED || VSF_USE_USB_HOST == ENABLED

#if VSF_USE_USB_HOST == ENABLED
#   include "./ohci/ohci.h"
#endif
#if VSF_USE_USB_DEVICE == ENABLED
#   include "./dc/usbd_hs.h"
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/

#if VSF_USE_USB_HOST == ENABLED
#define ____USB_HC_IMPLEMENT(__N, __TYPE)                                       \
static const m480_##__TYPE##_const_t __USB_HC##__N##_const = {                  \
    VSF_HW_USB_HC##__N##_CONFIG                                                 \
};                                                                              \
m480_##__TYPE##_t USB_HC##__N##_IP = {                                          \
    .param = &__USB_HC##__N##_const,                                            \
};                                                                              \
VSF_CAL_ROOT VSF_CAL_ISR(VSF_HW_USB_HC##__N##_IRQHandler)                       \
{                                                                               \
    m480_##__TYPE##_irq(&USB_HC##__N##_IP);                                     \
}

#define __USB_HC_IMPLEMENT(__N, __TYPE)     ____USB_HC_IMPLEMENT(__N, __TYPE)
#define USB_HC_IMPLEMENT(__N, __VALUE)      __USB_HC_IMPLEMENT(__N, VSF_HW_USB_HC##__N##_TYPE)
#endif

#if VSF_USE_USB_DEVICE == ENABLED
#define __USB_DC_IMPLEMENT(__N, __TYPE)                                         \
static const m480_##__TYPE##_const_t __USB_DC##__N##_const = {                  \
    .ep_num = VSF_HW_USB_DC##__N##_EP_NUM,                                      \
    VSF_HW_USB_DC##__N##_CONFIG                                                 \
};                                                                              \
m480_##__TYPE##_t USB_DC##__N = {                                               \
    .param = &__USB_DC##__N##_const                                             \
};                                                                              \
VSF_CAL_ROOT VSF_CAL_ISR(VSF_HW_USB_DC##__N##_IRQHandler)                       \
{                                                                               \
    m480_##__TYPE##_irq(&USB_DC##__N);                                          \
}

#define _USB_DC_IMPLEMENT(__N, __TYPE)      __USB_DC_IMPLEMENT(__N, __TYPE)
#define USB_DC_IMPLEMENT(__N, __VALUE)      _USB_DC_IMPLEMENT(__N, VSF_HW_USB_DC##__N##_TYPE)
#endif

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

#if VSF_USE_USB_HOST == ENABLED && VSF_HW_USB_HC_COUNT > 0
// vsf-qa: allow-hal-mutable-static (M480 OHCI peripheral instance object)
VSF_MREPEAT(VSF_HW_USB_HC_COUNT, USB_HC_IMPLEMENT, NULL)
#endif
#if VSF_USE_USB_DEVICE == ENABLED && VSF_HW_USB_DC_COUNT > 0
// vsf-qa: allow-hal-mutable-static (M480 HSUSBD peripheral instance object)
VSF_MREPEAT(VSF_HW_USB_DC_COUNT, USB_DC_IMPLEMENT, NULL)
#endif

#endif
