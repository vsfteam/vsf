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

#define __EXPECTED_RVR                                  (VSF_SYSTIMER_FREQ / VSF_SYSTIMER_RESOLUTION)

/*============================ LOCAL VARIABLES ===============================*/

static volatile uint32_t __hook_ticks;
static volatile uint32_t __on_tick_calls;
static volatile bool __gate_on_tick;

/*============================ IMPLEMENTATION ================================*/

bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    VSF_ASSERT(15 == vsf_get_interrupt_id());
    __hook_ticks++;
    VSF_ASSERT(tick == __hook_ticks);
    return !__gate_on_tick;
}

void vsf_systimer_on_tick(void)
{
    __on_tick_calls++;
}

int main(void)
{
    vsf_board_init();
    vsf_board_ref_timer_start();

    VSF_ASSERT(vsf_arch_init());
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_init());

    // SysTick RVR is configured on init, but counter remains disabled until start.
    VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);
    VSF_ASSERT(0 == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
    VSF_ASSERT(0 == vsf_systimer_get());

    uint32_t ref_start = vsf_board_ref_timer_get_cycles();
    while ((vsf_board_ref_timer_get_cycles() - ref_start) < (__EXPECTED_RVR * 2)) {
    }
    VSF_ASSERT(0 == vsf_systimer_get());
    VSF_ASSERT(0 == __hook_ticks);

    VSF_ASSERT(VSF_SYSTIMER_RESOLUTION == vsf_systimer_get_freq());
    VSF_ASSERT(1 == vsf_systimer_ms_to_tick(1));
    VSF_ASSERT(1 == vsf_systimer_us_to_tick(200));
    VSF_ASSERT(4 == vsf_systimer_us_to_tick(4000));
    VSF_ASSERT(9 == vsf_systimer_tick_to_ms(9));
    VSF_ASSERT(9000 == vsf_systimer_tick_to_us(9));

    vsf_systimer_prio_set(vsf_arch_prio_0);
    vsf_enable_interrupt();
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_start());
    VSF_ASSERT(0 != (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));

    while (vsf_systimer_get() < 5) {
        vsf_arch_sleep(0);
    }
    VSF_ASSERT(__hook_ticks >= 5);
    VSF_ASSERT(__on_tick_calls == __hook_ticks);
    VSF_ASSERT(vsf_systimer_is_due(5));

    __gate_on_tick = true;
    uint32_t frozen = __on_tick_calls;
    vsf_systimer_tick_t target = vsf_systimer_get() + 3;
    while (!vsf_systimer_is_due(target)) {
        vsf_arch_sleep(0);
    }
    VSF_ASSERT(frozen == __on_tick_calls);
    VSF_ASSERT(__EXPECTED_RVR == SYSTICK_RVR);

    printf("arch_tick: pass\n");
    exit(0);
    return 0;
}
