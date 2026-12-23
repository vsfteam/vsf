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

#ifndef __USBH_USBIP_HCD_H__
#define __USBH_USBIP_HCD_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define USBH_USBIP_VERSION          0x0111u
#define USBH_USBIP_OP_REQ_DEVLIST   0x8005u
#define USBH_USBIP_OP_REP_DEVLIST   0x0005u
#define USBH_USBIP_OP_REQ_IMPORT    0x8003u
#define USBH_USBIP_OP_REP_IMPORT    0x0003u
#define USBH_USBIP_CMD_SUBMIT       0x0001u
#define USBH_USBIP_CMD_UNLINK       0x0002u
#define USBH_USBIP_RET_SUBMIT       0x0003u
#define USBH_USBIP_RET_UNLINK       0x0004u

/*============================ TYPES =========================================*/

typedef struct vk_usbh_usbip_hcd_param_t {
    const char *host;
    uint16_t port;
    vsf_arch_prio_t priority;
} vk_usbh_usbip_hcd_param_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vk_usbh_hcd_drv_t vk_usbh_usbip_hcd_drv;

/*============================ PROTOTYPES ====================================*/

extern void usbh_usbip_hcd_rh_detach(vk_usbh_hcd_t *hcd);
extern void usbh_usbip_hcd_rh_attach(vk_usbh_hcd_t *hcd, enum usb_device_speed_t speed);
extern void usbh_usbip_hcd_shutdown(vk_usbh_hcd_t *hcd);
extern uint32_t usbh_usbip_hcd_get_submit_count(vk_usbh_hcd_t *hcd);
extern uint32_t usbh_usbip_hcd_get_complete_count(vk_usbh_hcd_t *hcd);

#ifdef __cplusplus
}
#endif

#endif /* __USBH_USBIP_HCD_H__ */
