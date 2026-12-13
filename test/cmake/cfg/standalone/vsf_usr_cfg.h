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

/*============================ INCLUDES ======================================*/

#include <assert.h>

/*============================ MACROS ========================================*/

#ifndef VSF_ASSERT
#   define VSF_ASSERT(__EXPR)           assert(__EXPR)
#endif

#ifndef VSF_USE_KERNEL
#   define VSF_USE_KERNEL               DISABLED
#endif
#ifndef VSF_USE_HAL
#   define VSF_USE_HAL                  DISABLED
#endif
#ifndef VSF_USE_OSA_SERVICE
#   define VSF_USE_OSA_SERVICE          DISABLED
#endif
#ifndef VSF_USE_SIMPLE_STREAM
#   define VSF_USE_SIMPLE_STREAM        DISABLED
#endif
#ifndef VSF_USE_TRACE
#   define VSF_USE_TRACE                DISABLED
#endif
#ifndef VSF_USE_TEST
#   define VSF_USE_TEST                 ENABLED
#endif
#ifndef VSF_TEST_CFG_EMIT_MARKERS
#   define VSF_TEST_CFG_EMIT_MARKERS    DISABLED
#endif

#endif /* __VSF_USR_CFG_H__ */
