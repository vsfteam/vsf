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

/*
 * Multi-priority NVIC nested preemption stress test for Cortex-M SysTick:
 *   - IRQ_HIGH (TIMER0,   IRQn=8,  NVIC prio 1) > SysTick (prio 2)
 *   - IRQ_MID  (TIMER1,   IRQn=9,  NVIC prio 2) == SysTick (prio 2)
 *   - IRQ_LOW  (DUALTIMER,IRQn=10, NVIC prio 3) < SysTick (prio 2)
 *   - Main Thread (lowest, preemptable by all 3 IRQs + SysTick)
 *
 * Exercises arbitrary interleaved/nested calls to vsf_systimer_get_tick(),
 * vsf_systimer_is_due(), and vsf_callback_timer_add/remove() across all 4
 * priority levels, including preempting SysTick_Handler itself right after
 * vsf_systimer_ovf_evt_handler() drops PRIMASK (via on_arch_systimer_tick_evt).
 */

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "vsf_board.h"

#include <stdlib.h>

/*============================ MACROS ========================================*/

#if VSF_USE_TRACE != ENABLED
#   error this demo depends on VSF_USE_TRACE, please enable it!
#endif

#define __IRQ_HIGH_NUM      ((IRQn_Type)8)   /* TIMER0_Handler */
#define __IRQ_MID_NUM       ((IRQn_Type)9)   /* TIMER1_Handler */
#define __IRQ_LOW_NUM       ((IRQn_Type)10)  /* DUALTIMER_Handler */

/*============================ LOCAL VARIABLES ===============================*/

static vsf_callback_timer_t __cb_thread;
static vsf_callback_timer_t __cb_high;
static vsf_callback_timer_t __cb_low;

static volatile uint32_t __in_low_irq = 0u;
static volatile uint32_t __in_mid_irq = 0u;
static volatile uint32_t __irq_high_cnt = 0u;
static volatile uint32_t __irq_mid_cnt = 0u;
static volatile uint32_t __irq_low_cnt = 0u;
static volatile uint32_t __nested_preempt_cnt = 0u;
static volatile uint32_t __systick_preempt_cnt = 0u;
static volatile uint32_t __backward_steps = 0u;
static volatile uint32_t __false_jumps = 0u;
static volatile uint32_t __early_wakeups = 0u;
static volatile uint32_t __cb_fired_cnt = 0u;
static volatile bool __test_active = false;
static volatile vsf_systimer_tick_t __global_last_tick = 0u;
static volatile vsf_systimer_tick_t __jump_limit = 0u;
static volatile vsf_systimer_tick_t __cb_due = 0u;

/*============================ IMPLEMENTATION ================================*/

static vsf_systimer_tick_t __sample_and_check_monotonic(void)
{
    vsf_systimer_tick_t t;
    vsf_protect_t orig = vsf_protect_int();
        t = vsf_systimer_get_tick();
        vsf_systimer_tick_t prev = __global_last_tick;
        if (t < prev) {
            __backward_steps++;
        } else if ((prev > 0u) && ((t - prev) > __jump_limit)) {
            __false_jumps++;
        }
        if (t > prev) {
            __global_last_tick = t;
        }
    vsf_unprotect_int(orig);
    return t;
}

static void __on_cb(vsf_callback_timer_t *timer)
{
    vsf_systimer_tick_t now = __sample_and_check_monotonic();
    if ((timer == &__cb_thread) && (now < __cb_due)) {
        __early_wakeups++;
    }
    __cb_fired_cnt++;
}

/* Hook called by vsf_systimer_ovf_evt_handler() right after dropping PRIMASK
 * and BEFORE vsf_systimer_evthandler(). Triggering __IRQ_HIGH_NUM here forces
 * hardware preemption of SysTick_Handler by a higher-priority IRQ!
 */
bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    if (__test_active) {
        (void)tick;
        (void)__sample_and_check_monotonic();
        __systick_preempt_cnt++;
        NVIC_SetPendingIRQ(__IRQ_HIGH_NUM);
    }
    return true;
}

VSF_CAL_ROOT VSF_CAL_ISR(TIMER0_Handler)
{
    if (__in_low_irq || __in_mid_irq) {
        __nested_preempt_cnt++;
    }
    __irq_high_cnt++;

    vsf_systimer_tick_t t0 = vsf_systimer_get_tick();
    (void)__sample_and_check_monotonic();
    (void)vsf_systimer_is_due(t0 + vsf_systimer_us_to_tick(50u));

    if ((__irq_high_cnt & 1u) == 0u) {
        (void)vsf_callback_timer_add_isr(&__cb_high, vsf_systimer_us_to_tick(500u));
    } else {
        (void)vsf_callback_timer_remove_isr(&__cb_high);
    }

    vsf_systimer_tick_t t1 = vsf_systimer_get_tick();
    if (t1 < t0) {
        __backward_steps++;
    }
    (void)__sample_and_check_monotonic();
}

VSF_CAL_ROOT VSF_CAL_ISR(TIMER1_Handler)
{
    __in_mid_irq = 1u;
    if (__in_low_irq) {
        __nested_preempt_cnt++;
    }
    __irq_mid_cnt++;

    vsf_systimer_tick_t t0 = vsf_systimer_get_tick();
    (void)__sample_and_check_monotonic();

    /* Trigger higher-prio IRQ while inside mid-prio IRQ */
    NVIC_SetPendingIRQ(__IRQ_HIGH_NUM);

    vsf_systimer_tick_t t1 = vsf_systimer_get_tick();
    if (t1 < t0) {
        __backward_steps++;
    }
    (void)__sample_and_check_monotonic();
    __in_mid_irq = 0u;
}

VSF_CAL_ROOT VSF_CAL_ISR(DUALTIMER_Handler)
{
    __in_low_irq = 1u;
    __irq_low_cnt++;

    vsf_systimer_tick_t t0 = vsf_systimer_get_tick();
    (void)__sample_and_check_monotonic();

    (void)vsf_callback_timer_add_isr(&__cb_low, vsf_systimer_us_to_tick(800u));
    /* Trigger both mid-prio and high-prio IRQs to force 3-level nesting */
    NVIC_SetPendingIRQ(__IRQ_MID_NUM);
    (void)vsf_callback_timer_remove_isr(&__cb_low);

    vsf_systimer_tick_t t1 = vsf_systimer_get_tick();
    if (t1 < t0) {
        __backward_steps++;
    }
    (void)__sample_and_check_monotonic();
    __in_low_irq = 0u;
}

int VSF_USER_ENTRY(void)
{
    vsf_board_init();
    vsf_start_trace();

    __jump_limit = vsf_systimer_ms_to_tick(50u);
    vsf_systimer_tick_t tick_1ms = vsf_systimer_ms_to_tick(1u);

    vsf_callback_timer_init(&__cb_thread);
    __cb_thread.on_timer = __on_cb;
    vsf_callback_timer_init(&__cb_high);
    __cb_high.on_timer = __on_cb;
    vsf_callback_timer_init(&__cb_low);
    __cb_low.on_timer = __on_cb;

    /* Configure distinct NVIC priorities: HIGH(1) > SysTick(2) == MID(2) > LOW(3) */
    NVIC_SetPriority(SysTick_IRQn, 2u);
    NVIC_SetPriority(__IRQ_HIGH_NUM, 1u);
    NVIC_SetPriority(__IRQ_MID_NUM,  2u);
    NVIC_SetPriority(__IRQ_LOW_NUM,  3u);
    NVIC_EnableIRQ(__IRQ_HIGH_NUM);
    NVIC_EnableIRQ(__IRQ_MID_NUM);
    NVIC_EnableIRQ(__IRQ_LOW_NUM);

    __global_last_tick = vsf_systimer_get_tick();
    __test_active = true;

    vsf_systimer_tick_t thread_last = __global_last_tick;
    for (uint32_t i = 0u; i < 150u; i++) {
        vsf_systimer_tick_t t = vsf_systimer_get_tick();
        if (t < thread_last) {
            __backward_steps++;
        }
        thread_last = t;
        (void)__sample_and_check_monotonic();

        /* Trigger 3-level nested IRQ storm */
        NVIC_SetPendingIRQ(__IRQ_LOW_NUM);

        if ((i % 15u) == 0u) {
            uint32_t prev_fired = __cb_fired_cnt;
            __cb_due = vsf_systimer_get_tick() + tick_1ms;
            VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add(&__cb_thread, tick_1ms));

            while (__cb_fired_cnt == prev_fired) {
                (void)__sample_and_check_monotonic();
                vsf_thread_yield();
            }
        }
    }

    __test_active = false;
    NVIC_DisableIRQ(__IRQ_HIGH_NUM);
    NVIC_DisableIRQ(__IRQ_MID_NUM);
    NVIC_DisableIRQ(__IRQ_LOW_NUM);
    (void)vsf_callback_timer_remove(&__cb_high);
    (void)vsf_callback_timer_remove(&__cb_low);

    VSF_ASSERT(__irq_high_cnt > 100u);
    VSF_ASSERT(__irq_mid_cnt  > 100u);
    VSF_ASSERT(__irq_low_cnt  > 100u);
    VSF_ASSERT(__nested_preempt_cnt > 100u);
    VSF_ASSERT(__systick_preempt_cnt > 0u);
    VSF_ASSERT(0u == __backward_steps);
    VSF_ASSERT(0u == __false_jumps);
    VSF_ASSERT(0u == __early_wakeups);

    vsf_trace_info("systick_multiprio PASS: hi=%u mid=%u lo=%u nested=%u st_pre=%u back=%u jump=%u early=%u\r\n",
                   (unsigned)__irq_high_cnt, (unsigned)__irq_mid_cnt, (unsigned)__irq_low_cnt,
                   (unsigned)__nested_preempt_cnt, (unsigned)__systick_preempt_cnt,
                   (unsigned)__backward_steps, (unsigned)__false_jumps, (unsigned)__early_wakeups);
    exit(0);
    return 0;
}
