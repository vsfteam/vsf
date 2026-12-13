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

#ifndef __VSF_HAL_DRIVER_COMMON_TIMER_TO_SYSTIMER_H__
#define __VSF_HAL_DRIVER_COMMON_TIMER_TO_SYSTIMER_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

/*
 * Enable VSF_SYSTIMER_CFG_USE_HAL_TIMER == ENABLED together with
 * VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_WITH_COMP_TIMER and define
 * VSF_SYSTIMER_CFG_HAL_TIMER (or VSF_SYSTIMER_CFG_HAL_TIMER_IDX) to back VSF's
 * 64-bit tickless systimer with a free-running 32-bit VSF HAL timer using
 * standard output-compare APIs (zero drift, zero ctrl extensions).
 *
 * Set VSF_SYSTIMER_CFG_HAL_TIMER_PREFIX to `vsf_hw` (default: `vsf`) to bypass
 * the multi-class wrapper and call the hardware driver directly for lowest
 * IRQ-disable latency.
 */
#ifndef VSF_SYSTIMER_CFG_USE_HAL_TIMER
#   define VSF_SYSTIMER_CFG_USE_HAL_TIMER       DISABLED
#endif

#ifndef VSF_SYSTIMER_CFG_HAL_TIMER_PREFIX
#   define VSF_SYSTIMER_CFG_HAL_TIMER_PREFIX    vsf_hw
#endif

#ifndef VSF_SYSTIMER_CFG_HAL_TIMER_PRIO
#   define VSF_SYSTIMER_CFG_HAL_TIMER_PRIO      vsf_arch_prio_0
#endif

#if !defined(VSF_SYSTIMER_CFG_HAL_TIMER) && defined(VSF_SYSTIMER_CFG_HAL_TIMER_IDX)
#   define VSF_SYSTIMER_CFG_HAL_TIMER           (&VSF_MCONNECT(vsf_hw_timer, VSF_SYSTIMER_CFG_HAL_TIMER_IDX))
#endif

/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif /* __VSF_HAL_DRIVER_COMMON_TIMER_TO_SYSTIMER_H__ */
