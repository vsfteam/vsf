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

#ifndef __USBIP_STD_MAIN_H__
#define __USBIP_STD_MAIN_H__

#include "usbip_e2e_harness.h"

#ifdef __cplusplus
extern "C" {
#endif

extern bool usbip_std_dev_start(usbip_e2e_t **out_e2e);
extern void usbip_std_dev_stop(void);
extern void usbip_std_dev_handle_cmd(const char *line);

#ifdef __cplusplus
}
#endif

#endif /* __USBIP_STD_MAIN_H__ */
