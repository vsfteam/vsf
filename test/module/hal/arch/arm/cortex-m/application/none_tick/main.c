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

/*============================ LOCAL VARIABLES ===============================*/

static volatile vsf_systimer_tick_t __usr_ticks;
static vsf_callback_timer_t __cb_timer;
static volatile uint32_t __cb_steps;

/*============================ IMPLEMENTATION ================================*/

VSF_CAL_ROOT VSF_CAL_ISR(SysTick_Handler)
{
    __usr_ticks++;
    vsf_systimer_on_tick();
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return __usr_ticks;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return ((vsf_systimer_tick_signed_t)(__usr_ticks - due) >= 0);
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (0 == time_ms) ? 1 : time_ms;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    vsf_systimer_tick_t ticks = time_us / 1000U;
    return (0 == ticks) ? 1 : ticks;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick)
{
    return tick * 1000ULL;
}

static void __on_cb_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    __cb_steps++;
}

int VSF_USER_ENTRY(void)
{
    vsf_board_init();
    vsf_start_trace();

    VSF_ASSERT(0 == SysTick->CTRL);
    VSF_ASSERT(0 == SysTick->LOAD);

    vsf_callback_timer_init(&__cb_timer);
    __cb_timer.on_timer = __on_cb_timer;
    VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_ms(&__cb_timer, 3));

    NVIC_SetPriority(SysTick_IRQn, (uint32_t)vsf_arch_prio_0);
    SysTick_Config(VSF_SYSTIMER_FREQ / 1000UL);

    while ((__cb_steps < 1) || (__usr_ticks < 4)) {
        vsf_thread_delay_ms(1);
    }

    vsf_trace_info("none_tick: pass" VSF_TRACE_CFG_LINEEND);
    exit(0);
    return 0;
}
