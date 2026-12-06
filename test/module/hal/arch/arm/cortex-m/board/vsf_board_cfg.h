/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

//! \note User Level Board Configuration (MPS2 AN500 / CMSDK_CM7)

#ifndef __VSF_BOARD_CFG_H__
#define __VSF_BOARD_CFG_H__

/*============================ MACROS ========================================*/

/*----------------------------------------------------------------------------*
 * Architecture Configurations                                                *
 *----------------------------------------------------------------------------*/

#define VSF_SYSTIMER_FREQ                               (25UL * 1000 * 1000)
#define VSF_ARCH_CFG_CALLSTACK_TRACE                    ENABLED

extern void vsf_board_assert_failed(const char *expr, const char *file, int line);
#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_board_assert_failed(#__EXPR, __FILE__, __LINE__);               \
        }                                                                       \
    } while (0)

/*----------------------------------------------------------------------------*
 * Hal Driver Configurations                                                  *
 *----------------------------------------------------------------------------*/

#ifndef VSF_HAL_USE_DEBUG_STREAM
#   define VSF_HAL_USE_DEBUG_STREAM                     ENABLED
#endif

/*----------------------------------------------------------------------------*
 * Kernel & Service Configurations                                            *
 *----------------------------------------------------------------------------*/

#define VSF_OS_CFG_EVTQ_POOL_SIZE                       32
#define VSF_OS_CFG_EDA_FRAME_POOL_SIZE                  8
#define VSF_OS_CFG_EDA_FRAME_POOL_EXTRA_SIZE            64
#define VSF_OS_CFG_MAIN_STACK_SIZE                      2048
#define VSF_POOL_CFG_FEED_ON_HEAP                       DISABLED

#ifndef VSF_USE_HEAP
#   define VSF_USE_HEAP                                 DISABLED
#endif

#endif      // __VSF_BOARD_CFG_H__
/* EOF */
