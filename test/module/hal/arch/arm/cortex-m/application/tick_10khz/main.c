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

/*============================ LOCAL VARIABLES ===============================*/

static vsf_teda_t __teda_task;
static vsf_callback_timer_t __cb_timer;
static bool __started;

static volatile uint32_t __teda_steps;
static volatile uint32_t __cb_steps;
static volatile vsf_systimer_tick_t __teda_due;
static volatile vsf_systimer_tick_t __cb_due;

/*============================ IMPLEMENTATION ================================*/

static void __try_finish(void)
{
    if ((2 == __teda_steps) && (2 == __cb_steps)) {
        VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);
        vsf_trace_info("tick_10khz: pass" VSF_TRACE_CFG_LINEEND);
        exit(0);
    }
}

static void __on_cb_timer(vsf_callback_timer_t *timer)
{
    vsf_systimer_tick_t now = vsf_systimer_get_tick();
    VSF_ASSERT(now >= __cb_due);
    __cb_steps++;
    if (1 == __cb_steps) {
        __cb_due = now + vsf_systimer_us_to_tick(600);
        VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_us(timer, 600));
    } else {
        __try_finish();
    }
}

static void __teda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);

    switch (evt) {
    case VSF_EVT_INIT:
        __teda_due = vsf_systimer_get_tick() + vsf_systimer_us_to_tick(500);
        VSF_ASSERT(VSF_ERR_NONE == vsf_teda_set_timer_us(500));
        break;
    case VSF_EVT_TIMER: {
        vsf_systimer_tick_t now = vsf_systimer_get_tick();
        VSF_ASSERT(now >= __teda_due);
        __teda_steps++;
        if (1 == __teda_steps) {
            __teda_due = now + vsf_systimer_ms_to_tick(2);
            VSF_ASSERT(VSF_ERR_NONE == vsf_teda_set_timer_ms(2));
        } else {
            __try_finish();
        }
        break;
    }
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

    VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);
    VSF_ASSERT(0 == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
    VSF_ASSERT(10000UL == vsf_systimer_get_freq());
    VSF_ASSERT(10 == vsf_systimer_ms_to_tick(1));
    VSF_ASSERT(5 == vsf_systimer_us_to_tick(500));
    VSF_ASSERT(500 == vsf_systimer_tick_to_us(5));
    VSF_ASSERT(2 == vsf_systimer_tick_to_ms(25));

    vsf_callback_timer_init(&__cb_timer);
    __cb_timer.on_timer = __on_cb_timer;
    __cb_due = vsf_systimer_us_to_tick(300);
    VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_us(&__cb_timer, 300));

    VSF_ASSERT(VSF_ERR_NONE == vsf_teda_start(&__teda_task, &(vsf_eda_cfg_t){
        .fn.evthandler          = __teda_evthandler,
        .priority               = vsf_prio_0,
    }));

    vsf_systimer_prio_set(vsf_arch_prio_0);
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_start());
    VSF_ASSERT(0 != (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
    return 0;
}
