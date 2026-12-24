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

#ifndef __ESP_USB_DCD_H__
#define __ESP_USB_DCD_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "soc/soc_caps.h"

#if SOC_USB_OTG_SUPPORTED && VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_DWCOTG == ENABLED

#include "hal/driver/common/template/vsf_template_usb.h"
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ GLOBAL VARIABLES ==============================*/

extern vk_dwcotg_dcd_t g_esp_dwcotg_dcd;

#ifdef __cplusplus
}
#endif

#endif /* SOC_USB_OTG_SUPPORTED && VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_DWCOTG == ENABLED */
#endif /* __ESP_USB_DCD_H__ */
