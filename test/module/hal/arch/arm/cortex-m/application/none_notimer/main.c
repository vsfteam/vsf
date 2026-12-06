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

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "vsf_board.h"

#include <stdlib.h>

/*============================ MACROS ========================================*/

#if VSF_USE_TRACE != ENABLED
#   error this demo depends on VSF_USE_TRACE, please enable it!
#endif

/*============================ TYPES =========================================*/

enum {
    __EVT_PING = VSF_EVT_USER + 1,
};

/*============================ LOCAL VARIABLES ===============================*/

static vsf_eda_t __eda_task;
static bool __started;
static uint32_t __pings;

/*============================ IMPLEMENTATION ================================*/

VSF_CAL_ROOT VSF_CAL_ISR(SysTick_Handler)
{
}

static void __eda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    switch (evt) {
    case VSF_EVT_INIT:
        VSF_ASSERT(VSF_ERR_NONE == vsf_eda_post_evt(eda, __EVT_PING));
        break;
    case __EVT_PING:
        __pings++;
        if (__pings < 3) {
            VSF_ASSERT(VSF_ERR_NONE == vsf_eda_post_evt(eda, __EVT_PING));
        } else {
            VSF_ASSERT(0 == SysTick->CTRL);
            VSF_ASSERT(0 == SysTick->LOAD);
            vsf_trace_info("none_notimer: pass" VSF_TRACE_CFG_LINEEND);
            exit(0);
        }
        break;
    }
}

int VSF_USER_ENTRY(void)
{
    if (__started) {
        return 0;
    }
    __started = true;

    vsf_board_init();
    vsf_start_trace();

    VSF_ASSERT(0 == SysTick->CTRL);
    VSF_ASSERT(0 == SysTick->LOAD);

    VSF_ASSERT(VSF_ERR_NONE == vsf_eda_start(&__eda_task, &(vsf_eda_cfg_t){
        .fn.evthandler          = __eda_evthandler,
        .priority               = vsf_prio_0,
    }));
    return 0;
}
