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

#ifndef __USBD_USBIP_ITF_COMMON_H__
#define __USBD_USBIP_ITF_COMMON_H__

#include "usbip_e2e_harness.h"
#include <stdbool.h>
#include <stdint.h>

typedef bool (*usbd_usbip_itf_ext_cmd_fn)(usbip_e2e_t *e2e, const char *line, void *ctx);

int usbd_usbip_itf_hex_decode(const char *hex, uint8_t *out, uint32_t cap);
void usbd_usbip_itf_print_rep(const usbip_e2e_urb_rep_t *rep);
int usbd_usbip_itf_run_loop(usbip_e2e_t *e2e, const usbip_e2e_cfg_t *cfg,
                            usbd_usbip_itf_ext_cmd_fn ext_fn, void *ctx);

#endif /* __USBD_USBIP_ITF_COMMON_H__ */
