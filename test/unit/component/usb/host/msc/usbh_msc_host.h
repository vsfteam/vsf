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

#ifndef __USBH_MSC_HOST_H__
#define __USBH_MSC_HOST_H__

#include <stdbool.h>
#include <stdint.h>

#define __VSF_USBH_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "kernel/vsf_kernel.h"
#include "service/vsf_service.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/scsi/vsf_scsi.h"
#include "component/test/vsf_test/vsf_test.h"

#define USBH_MOCK_MAX_URBS      16u

typedef struct usbh_mock_hcd_state_t {
    uint32_t           alloc_urb_cnt;
    uint32_t           free_urb_cnt;
    uint32_t           submit_urb_cnt;
    uint32_t           submit_fail_cnt;
    uint32_t           scsi_new_cnt;
    uint32_t           scsi_del_cnt;
    vk_scsi_t         *last_scsi_new;
    vk_scsi_t         *last_scsi_del;

    bool               fail_next_submit;
    vsf_err_t          next_submit_err;

    vk_usbh_hcd_urb_t *submitted_urbs[USBH_MOCK_MAX_URBS];
    uint32_t           submitted_count;
} usbh_mock_hcd_state_t;

extern const vk_usbh_hcd_drv_t g_usbh_mock_hcd_drv;
extern usbh_mock_hcd_state_t g_usbh_mock;

void usbh_msc_host_boot(void);
void usbh_msc_host_reset(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs);
void usbh_msc_host_pump(void);
void usbh_msc_complete_urb(vk_usbh_hcd_urb_t *urb_hcd, int16_t status, uint32_t actual_length);
vk_usbh_hcd_urb_t *usbh_msc_pop_submitted(void);

#endif
