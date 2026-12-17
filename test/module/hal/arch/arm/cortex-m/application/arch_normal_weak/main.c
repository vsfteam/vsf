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

#define __EXT_IRQ_NUM                                   TIMER0_IRQn

/*============================ LOCAL VARIABLES ===============================*/

static volatile uint32_t __hook_calls;
static volatile uint32_t __ext_irq_cnt;
static volatile bool __trigger_preempt_rearm;
static volatile vsf_systimer_tick_t __preempt_target_ticks;
static volatile uint32_t __rvr_after_preempt;

/*============================ IMPLEMENTATION ================================*/

bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    VSF_UNUSED_PARAM(tick);
    __hook_calls++;
    if (__trigger_preempt_rearm) {
        __trigger_preempt_rearm = false;
        NVIC_SetPendingIRQ(__EXT_IRQ_NUM);
        __DSB();
        __ISB();
    }
    return true;
}

/* Intentionally do NOT override vsf_systimer_evthandler() so the default weak
 * implementation in vsf_arch_abstraction.c is exercised directly.
 */

VSF_CAL_ROOT VSF_CAL_ISR(TIMER0_Handler)
{
    __ext_irq_cnt++;
    if (0u != __preempt_target_ticks) {
        vsf_systimer_tick_t target = __preempt_target_ticks;
        __preempt_target_ticks = 0u;
        VSF_ASSERT(vsf_systimer_set(vsf_systimer_get() + target));
        __rvr_after_preempt = SYSTICK_RVR;
    }
}

int main(void)
{
    vsf_board_init();

    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_init());
    VSF_ASSERT(VSF_ERR_NONE == vsf_systimer_start());

    /* Scenario 1: default weak vsf_systimer_evthandler() re-idles SysTick on
     * normal expiry.
     */
    __hook_calls = 0u;
    VSF_ASSERT(vsf_systimer_set(vsf_systimer_get() + vsf_systimer_ms_to_tick(2u)));
    while (__hook_calls < 1u) {
    }
    VSF_ASSERT(0xFFFFFFu == SYSTICK_RVR);

    /* Scenario 2: reset_counter_value() preserves both latched wraps and
     * sub-period elapsed ticks so monotonicity and deadlines never regress.
     */
    {
        vsf_gint_state_t orig = vsf_disable_interrupt();
            vsf_systimer_tick_t t_before = vsf_systimer_get();
            vsf_systimer_tick_t period_20ms = vsf_systimer_ms_to_tick(20u);
            vsf_systimer_tick_t delay_2ms = vsf_systimer_ms_to_tick(2u);
            VSF_ASSERT(vsf_systimer_set(t_before + period_20ms));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            vsf_systimer_tick_t t_wrap = vsf_systimer_get();
            while ((vsf_systimer_get() - t_wrap) < delay_2ms) {
            }
            VSF_ASSERT(vsf_systimer_low_level_check_pending());
            vsf_systimer_reset_counter_value();
            VSF_ASSERT(vsf_systimer_low_level_check_pending());
            VSF_ASSERT((vsf_systimer_get() - t_before) >= (period_20ms + delay_2ms));
            vsf_systimer_set_idle();
            vsf_systimer_tick_t t2 = vsf_systimer_get();
            VSF_ASSERT(t2 >= (t_before + period_20ms + delay_2ms));
        vsf_set_interrupt(orig);
    }

    /* Scenario 3: idle_needed guard against high-priority IRQ rearm preemption.
     * Give __EXT_IRQ_NUM higher NVIC priority than SysTick so it preempts
     * on_arch_systimer_tick_evt() and arms a new 10 ms deadline BEFORE the weak
     * vsf_systimer_evthandler() runs. Removing the idle_needed guard overwrites
     * SYSTICK_RVR with 0xFFFFFF and fails this assertion.
     */
    NVIC_SetPriority(SysTick_IRQn, 2u);
    NVIC_SetPriority(__EXT_IRQ_NUM, 1u);
    NVIC_ClearPendingIRQ(__EXT_IRQ_NUM);
    NVIC_EnableIRQ(__EXT_IRQ_NUM);
    __hook_calls = 0u;
    __ext_irq_cnt = 0u;
    __rvr_after_preempt = 0u;
    __preempt_target_ticks = vsf_systimer_ms_to_tick(10u);
    __trigger_preempt_rearm = true;
    VSF_ASSERT(vsf_systimer_set(vsf_systimer_get() + vsf_systimer_ms_to_tick(2u)));
    while (__hook_calls < 1u) {
    }
    VSF_ASSERT(1u == __ext_irq_cnt);
    VSF_ASSERT((0u != __rvr_after_preempt) && (__rvr_after_preempt < 0xFFFFFFu));
    VSF_ASSERT(SYSTICK_RVR == __rvr_after_preempt);
    /* Confirm the newly armed 10 ms deadline actually fires */
    while (__hook_calls < 2u) {
    }

    NVIC_DisableIRQ(__EXT_IRQ_NUM);
    printf("arch_normal_weak: pass\n");
    exit(0);
    return 0;
}
