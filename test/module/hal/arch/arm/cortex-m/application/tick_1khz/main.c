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

#define __EXPECTED_RVR                                  (VSF_SYSTIMER_FREQ / VSF_SYSTIMER_RESOLUTION)

/*============================ TYPES =========================================*/

declare_vsf_thread(__worker_thread_t)
define_vsf_thread(__worker_thread_t, 1024,
    uint32_t steps;
    uint32_t interval_ms;
)

/*============================ LOCAL VARIABLES ===============================*/

static vsf_teda_t __teda_task;
static vsf_callback_timer_t __cb_timer;
static __worker_thread_t __worker_thread = {
    .steps          = 0,
    .interval_ms    = 3,
};

static volatile uint32_t __arch_ticks;
static volatile uint32_t __teda_steps;
static volatile uint32_t __cb_steps;
static volatile vsf_systimer_tick_t __teda_due;
static volatile vsf_systimer_tick_t __cb_due;

/*============================ IMPLEMENTATION ================================*/

bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    __arch_ticks++;
    VSF_ASSERT(tick == __arch_ticks);
    return true;
}

implement_vsf_thread(__worker_thread_t)
{
    for (uint32_t i = 0; i < 2; i++) {
        vsf_systimer_tick_t start = vsf_systimer_get_tick();
        vsf_thread_delay_ms(vsf_pthis->interval_ms);
        VSF_ASSERT((vsf_systimer_get_tick() - start) >= vsf_pthis->interval_ms);
        vsf_pthis->steps++;
    }
}

static void __on_cb_timer(vsf_callback_timer_t *timer)
{
    vsf_systimer_tick_t now = vsf_systimer_get_tick();
    VSF_ASSERT(now >= __cb_due);
    __cb_steps++;
    if (1 == __cb_steps) {
        __cb_due = now + vsf_systimer_ms_to_tick(4);
        VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_ms(timer, 4));
    }
}

static void __teda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);

    switch (evt) {
    case VSF_EVT_INIT:
        __teda_due = vsf_systimer_get_tick() + vsf_systimer_ms_to_tick(2);
        VSF_ASSERT(VSF_ERR_NONE == vsf_teda_set_timer_ms(2));
        VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);
        break;
    case VSF_EVT_TIMER: {
        vsf_systimer_tick_t now = vsf_systimer_get_tick();
        VSF_ASSERT(now >= __teda_due);
        VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);
        __teda_steps++;
        if (1 == __teda_steps) {
            __teda_due = now + vsf_systimer_ms_to_tick(3);
            VSF_ASSERT(VSF_ERR_NONE == vsf_teda_set_timer_ms(3));
        }
        break;
    }
    }
}

int VSF_USER_ENTRY(void)
{
    vsf_board_init();
    vsf_start_trace();

    // In tick mode, vsf_systimer_init() configures RVR without enabling SysTick;
    // user starts periodic SysTick explicitly via vsf_systimer_start().
    VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);
    VSF_ASSERT(0 == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
    VSF_ASSERT(0 == vsf_systimer_get_tick());
    VSF_ASSERT(VSF_SYSTIMER_RESOLUTION == vsf_systimer_get_freq());

    vsf_systimer_prio_set(vsf_arch_prio_0);
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_start());
    VSF_ASSERT(0 != (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));

    vsf_callback_timer_init(&__cb_timer);
    __cb_timer.on_timer = __on_cb_timer;
    __cb_due = vsf_systimer_get_tick() + vsf_systimer_ms_to_tick(2);
    VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_ms(&__cb_timer, 2));

    VSF_ASSERT(VSF_ERR_NONE == vsf_teda_start(&__teda_task, &(vsf_eda_cfg_t){
        .fn.evthandler          = __teda_evthandler,
        .priority               = vsf_prio_0,
    }));

    init_vsf_thread(__worker_thread_t, &__worker_thread, vsf_prio_0);

    while ((__teda_steps < 2) || (__cb_steps < 2) || (__worker_thread.steps < 2)) {
        vsf_thread_delay_ms(2);
    }
    VSF_ASSERT(__arch_ticks >= 6);
    VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);

    vsf_trace_info("tick_1khz: pass" VSF_TRACE_CFG_LINEEND);
    exit(0);
    return 0;
}
