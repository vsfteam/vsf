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

#ifndef __VSF_USR_CFG_KERNEL_HOST_H__
#define __VSF_USR_CFG_KERNEL_HOST_H__

/*============================ INCLUDES ======================================*/

#include <assert.h>

/*============================ MACROS ========================================*/

#ifndef VSF_ASSERT
#   define VSF_ASSERT(__EXPR)                           assert(__EXPR)
#endif
#ifndef VSF_KERNEL_ASSERT
#   define VSF_KERNEL_ASSERT(__EXPR)                    assert(__EXPR)
#endif

#ifndef VSF_USE_KERNEL
#   define VSF_USE_KERNEL                               ENABLED
#endif
#ifndef VSF_USE_HEAP
#   define VSF_USE_HEAP                                 DISABLED
#endif
#ifndef VSF_USE_TRACE
#   define VSF_USE_TRACE                                DISABLED
#endif

#ifndef VSF_KERNEL_CFG_SUPPORT_THREAD
#   define VSF_KERNEL_CFG_SUPPORT_THREAD                DISABLED
#endif
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL
#   define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL          DISABLED
#endif
#ifndef VSF_KERNEL_CFG_EDA_CPU_USAGE
#   define VSF_KERNEL_CFG_EDA_CPU_USAGE                 DISABLED
#endif
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_TIMER
#   define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER             ENABLED
#endif
#ifndef VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER
#   define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER        ENABLED
#endif
#ifndef VSF_KERNEL_CFG_CALLBACK_TIMER_SUPPORT_ISR
#   define VSF_KERNEL_CFG_CALLBACK_TIMER_SUPPORT_ISR    ENABLED
#endif
#ifndef VSF_KERNEL_CFG_SUPPORT_SYNC
#   define VSF_KERNEL_CFG_SUPPORT_SYNC                  ENABLED
#endif
#ifndef VSF_SYNC_CFG_SUPPORT_ISR
#   define VSF_SYNC_CFG_SUPPORT_ISR                     ENABLED
#endif
#ifndef VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE
#   define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE             ENABLED
#endif
#ifndef VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY
#   define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY          1
#endif

#ifndef VSF_SYSTIMER_CFG_IMPL_MODE
#   define VSF_SYSTIMER_CFG_IMPL_MODE                   VSF_SYSTIMER_IMPL_TICK_MODE
#endif

#ifndef VSF_DEV_SWI_NUM
#   define VSF_DEV_SWI_NUM                              2
#endif
#ifndef VSF_OS_CFG_PRIORITY_NUM
#   define VSF_OS_CFG_PRIORITY_NUM                      2
#endif

#ifndef VSF_USE_TEST
#   define VSF_USE_TEST                                 ENABLED
#endif
#ifndef VSF_TEST_CFG_PORT_STDIO
#   define VSF_TEST_CFG_PORT_STDIO                      ENABLED
#endif
#ifndef VSF_TEST_CFG_EMIT_MARKERS
#   define VSF_TEST_CFG_EMIT_MARKERS                    DISABLED
#endif

#endif /* __VSF_USR_CFG_KERNEL_HOST_H__ */
