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

#ifndef __VSF_USR_CFG_HEAP_HOST_H__
#define __VSF_USR_CFG_HEAP_HOST_H__

/*============================ INCLUDES ======================================*/

#include <assert.h>

/*============================ MACROS ========================================*/

#ifndef VSF_ASSERT
#   define VSF_ASSERT(__EXPR)               assert(__EXPR)
#endif
#ifndef VSF_SERVICE_ASSERT
#   define VSF_SERVICE_ASSERT(__EXPR)       assert(__EXPR)
#endif

#ifndef VSF_USE_KERNEL
#   define VSF_USE_KERNEL                   DISABLED
#endif
#ifndef VSF_USE_HAL
#   define VSF_USE_HAL                      DISABLED
#endif
#ifndef VSF_USE_OSA_SERVICE
#   define VSF_USE_OSA_SERVICE              DISABLED
#endif
#ifndef VSF_USE_SIMPLE_STREAM
#   define VSF_USE_SIMPLE_STREAM            DISABLED
#endif
#ifndef VSF_USE_TRACE
#   define VSF_USE_TRACE                    DISABLED
#endif
#ifndef VSF_USE_POOL
#   define VSF_USE_POOL                     DISABLED
#endif
#ifndef VSF_USE_DYNARR
#   define VSF_USE_DYNARR                   DISABLED
#endif
#ifndef VSF_USE_DYNSTACK
#   define VSF_USE_DYNSTACK                 DISABLED
#endif

#ifndef VSF_USE_HEAP
#   define VSF_USE_HEAP                     ENABLED
#endif
#ifndef VSF_USE_ARCH_HEAP
#   define VSF_USE_ARCH_HEAP                DISABLED
#endif
#ifndef VSF_HEAP_SIZE
#   define VSF_HEAP_SIZE                    (32u * 1024u)
#endif
#ifndef VSF_HEAP_CFG_PROTECT_LEVEL
#   define VSF_HEAP_CFG_PROTECT_LEVEL       none
#endif
#ifndef VSF_HEAP_CFG_STATISTICS
#   define VSF_HEAP_CFG_STATISTICS          ENABLED
#endif
#ifndef VSF_HEAP_CFG_MCB_MAGIC_EN
#   define VSF_HEAP_CFG_MCB_MAGIC_EN        ENABLED
#endif
#ifndef VSF_HEAP_CFG_MCB_ALIGN_BIT
#   define VSF_HEAP_CFG_MCB_ALIGN_BIT       3
#endif
#ifndef VSF_SYSTIMER_CFG_IMPL_MODE
#   define VSF_SYSTIMER_CFG_IMPL_MODE       VSF_SYSTIMER_IMPL_NONE
#endif
#ifndef VSF_ARCH_LIMIT_NO_SET_STACK
#   define VSF_ARCH_LIMIT_NO_SET_STACK
#endif

#ifndef VSF_USE_TEST
#   define VSF_USE_TEST                     ENABLED
#endif
#ifndef VSF_TEST_CFG_PORT_STDIO
#   define VSF_TEST_CFG_PORT_STDIO          ENABLED
#endif
#ifndef VSF_TEST_CFG_EMIT_MARKERS
#   define VSF_TEST_CFG_EMIT_MARKERS        DISABLED
#endif

#endif /* __VSF_USR_CFG_HEAP_HOST_H__ */
