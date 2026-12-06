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
#include "hal/arch/__vsf_arch_interface.h"
#include "hal/arch/arm/cortex-m/SysTick/i_io_systick.h"

#include <stdio.h>
#include <stdlib.h>

/*============================ MACROS ========================================*/

#define __SYSTICK_MAX_RELOAD                            ((1UL << 24) - 1UL)

/*============================ LOCAL VARIABLES ===============================*/

static volatile uint32_t __evt_calls;
static volatile uint32_t __hook_calls;
static volatile bool __suppress_evthandler;
static volatile vsf_systimer_tick_t __last_evt_tick;
static volatile vsf_systimer_tick_t __next_due;

/*============================ IMPLEMENTATION ================================*/

bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    VSF_ASSERT(15 == vsf_get_interrupt_id());
    VSF_ASSERT(tick >= __last_evt_tick);
    __hook_calls++;
    return !__suppress_evthandler;
}

void vsf_systimer_evthandler(vsf_systimer_tick_t tick)
{
    __last_evt_tick = tick;
    __evt_calls++;
    if (0 != __next_due) {
        vsf_systimer_tick_t due = __next_due;
        __next_due = 0;
        VSF_ASSERT(vsf_systimer_set(due));
    } else {
        vsf_systimer_set_idle();
    }
}

int main(void)
{
    vsf_board_init();
    VSF_ASSERT(vsf_arch_init());
    VSF_ASSERT(0 == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));

    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_init());
    VSF_ASSERT(0 == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
    VSF_ASSERT(__SYSTICK_MAX_RELOAD == SYSTICK_RVR);
    VSF_ASSERT(!vsf_systimer_low_level_check_pending());

    VSF_ASSERT(VSF_SYSTIMER_FREQ == vsf_systimer_get_freq());
    VSF_ASSERT((VSF_SYSTIMER_FREQ / 10000UL) == vsf_systimer_us_to_tick(100));
    VSF_ASSERT((VSF_SYSTIMER_FREQ / 500UL) == vsf_systimer_ms_to_tick(2));
    VSF_ASSERT(100 == vsf_systimer_tick_to_us(VSF_SYSTIMER_FREQ / 10000UL));
    VSF_ASSERT(2 == vsf_systimer_tick_to_ms(VSF_SYSTIMER_FREQ / 500UL));

    vsf_systimer_prio_set(vsf_arch_prio_0);
    vsf_enable_interrupt();
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_start());
    VSF_ASSERT(0 != (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));

    vsf_systimer_tick_t step = vsf_systimer_ms_to_tick(2);
    vsf_systimer_tick_t due1 = vsf_systimer_get() + step;
    __next_due = due1 + step;
    VSF_ASSERT(vsf_systimer_set(due1));
    VSF_ASSERT(SYSTICK_RVR < __SYSTICK_MAX_RELOAD);

    while (__evt_calls < 2) {
        vsf_arch_sleep(0);
    }
    VSF_ASSERT(2 == __hook_calls);
    VSF_ASSERT(__last_evt_tick >= (due1 + step));
    VSF_ASSERT(__SYSTICK_MAX_RELOAD == SYSTICK_RVR);

    __suppress_evthandler = true;
    VSF_ASSERT(vsf_systimer_set(vsf_systimer_get() + vsf_systimer_ms_to_tick(1)));
    while (__hook_calls < 3) {
        vsf_arch_sleep(0);
    }
    VSF_ASSERT(2 == __evt_calls);
    __suppress_evthandler = false;
    vsf_systimer_set_idle();

    printf("arch_normal: pass\n");
    exit(0);
    return 0;
}
