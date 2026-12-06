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
#include "hal/arch/arm/cortex-m/SysTick/i_io_systick.h"

#include <stdlib.h>

/*============================ MACROS ========================================*/

#if VSF_USE_TRACE != ENABLED
#   error this demo depends on VSF_USE_TRACE, please enable it!
#endif

#define __SYSTICK_MAX_RELOAD                            ((1UL << 24) - 1UL)

/*============================ LOCAL VARIABLES ===============================*/

static vsf_teda_t __teda_task;
static vsf_callback_timer_t __cb_timer;

static volatile uint32_t __teda_steps;
static volatile uint32_t __cb_steps;
static volatile vsf_systimer_tick_t __teda_due;
static volatile vsf_systimer_tick_t __cb_due;

/*============================ IMPLEMENTATION ================================*/

bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    VSF_UNUSED_PARAM(tick);
    vsf_systimer_on_tick();
    return true;
}

static void __on_cb_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    VSF_ASSERT(vsf_systimer_get_tick() >= __cb_due);
    __cb_steps++;
}

static void __teda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);

    switch (evt) {
    case VSF_EVT_INIT:
        __teda_due = vsf_systimer_get_tick() + vsf_systimer_ms_to_tick(2);
        VSF_ASSERT(VSF_ERR_NONE == vsf_teda_set_timer_ms(2));
        VSF_ASSERT(SYSTICK_RVR < __SYSTICK_MAX_RELOAD);
        break;
    case VSF_EVT_TIMER:
        VSF_ASSERT(vsf_systimer_get_tick() >= __teda_due);
        __teda_steps++;
        break;
    }
}

int VSF_USER_ENTRY(void)
{
    vsf_board_init();
    vsf_start_trace();

    VSF_ASSERT(0 == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
    VSF_ASSERT(__SYSTICK_MAX_RELOAD == SYSTICK_RVR);

    vsf_systimer_prio_set(vsf_arch_prio_0);
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_start());
    VSF_ASSERT(0 != (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));

    vsf_callback_timer_init(&__cb_timer);
    __cb_timer.on_timer = __on_cb_timer;
    __cb_due = vsf_systimer_get_tick() + vsf_systimer_ms_to_tick(3);
    VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_ms(&__cb_timer, 3));

    VSF_ASSERT(VSF_ERR_NONE == vsf_teda_start(&__teda_task, &(vsf_eda_cfg_t){
        .fn.evthandler          = __teda_evthandler,
        .priority               = vsf_prio_0,
    }));

    while ((__teda_steps < 1) || (__cb_steps < 1)) {
        vsf_thread_delay_ms(2);
    }
    VSF_ASSERT(__SYSTICK_MAX_RELOAD == SYSTICK_RVR);

    vsf_trace_info("normal_tick: pass" VSF_TRACE_CFG_LINEEND);
    exit(0);
    return 0;
}
