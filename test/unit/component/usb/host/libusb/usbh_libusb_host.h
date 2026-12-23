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

#ifndef __USBH_LIBUSB_HOST_H__
#define __USBH_LIBUSB_HOST_H__

#include <stdbool.h>
#include <stdint.h>

#define __VSF_USBH_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/test/vsf_test/vsf_test.h"

extern const vk_usbh_hcd_drv_t g_usbh_mock_hcd_drv;

void usbh_libusb_host_boot(void);
void usbh_libusb_host_reset(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs);
void usbh_libusb_host_pump(void);

#endif
