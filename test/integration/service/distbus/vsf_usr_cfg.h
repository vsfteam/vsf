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

#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

/*============================ MACROS ========================================*/

#define VSF_ARCH_LIMIT_NO_SET_STACK
#define VSF_USE_HAL                     DISABLED
#define VSF_USE_SIMPLE_STREAM           DISABLED
#define VSF_USE_DYNARR                  DISABLED
#define VSF_USE_DYNSTACK                DISABLED
#define VSF_USE_DISTBUS                 ENABLED
#define VSF_DISTBUS_CFG_DEBUG           DISABLED
#define VSF_DISTBUS_CFG_DEBUG_MSG       DISABLED

#include "kernel_host/vsf_usr_cfg.h"

#endif /* __VSF_USR_CFG_H__ */
