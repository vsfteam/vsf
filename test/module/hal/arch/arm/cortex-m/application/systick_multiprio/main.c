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
 * vsf_systimer_is_due(), and ISR async vsf_callback_timer_add_due_isr()
 * submission + callback delivery (with thread-side cleanup after IRQs are
 * disabled) across all 4 priority levels, including preempting SysTick_Handler
 * itself right after vsf_systimer_ovf_evt_handler() drops PRIMASK (via
 * on_arch_systimer_tick_evt).
 */

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "vsf_board.h"
#include "hal/arch/__vsf_arch_interface.h"
#include "hal/arch/arm/cortex-m/SysTick/i_io_systick.h"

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
static vsf_callback_timer_t __cb_high_deliver;
static vsf_callback_timer_t __cb_mid_deliver;
static vsf_callback_timer_t __cb_low_deliver;
static vsf_callback_timer_t __cb_low;

static volatile uint32_t __in_low_irq = 0u;
static volatile uint32_t __in_mid_irq = 0u;
static volatile uint32_t __irq_high_cnt = 0u;
static volatile uint32_t __irq_mid_cnt = 0u;
static volatile uint32_t __irq_low_cnt = 0u;
static volatile uint32_t __nested_preempt_cnt = 0u;
static volatile uint32_t __triple_preempt_cnt = 0u;
static volatile uint32_t __systick_preempt_cnt = 0u;
static volatile uint32_t __observed_systick_preempt_cnt = 0u;
static volatile bool __in_systick_hook = false;
static volatile uint32_t __ovf_dispatch_cnt    = 0u;
static volatile uint32_t __backward_steps = 0u;
static volatile uint32_t __false_jumps = 0u;
static volatile uint32_t __early_wakeups = 0u;
static volatile uint32_t __cb_fired_cnt = 0u;
static volatile uint32_t __cb_thread_fired_cnt = 0u;
static volatile uint32_t __cb_high_armed = 0u;
static volatile uint32_t __cb_high_fired = 0u;
static volatile uint32_t __cb_mid_armed = 0u;
static volatile uint32_t __cb_mid_fired = 0u;
static volatile uint32_t __cb_low_armed = 0u;
static volatile uint32_t __cb_low_fired = 0u;
static volatile uint32_t __cb_isr_add_failures = 0u;
static volatile bool __test_active = false;
static volatile vsf_systimer_tick_t __global_last_tick = 0u;
static volatile vsf_systimer_tick_t __jump_limit = 0u;
static volatile vsf_systimer_tick_t __cb_due = 0u;
static volatile vsf_systimer_tick_t __cb_high_churn_due = 0u;
static volatile uint32_t __cb_high_churn_armed = 0u;
static volatile uint32_t __cb_high_churn_fired = 0u;
static volatile uint32_t __unexpected_callbacks = 0u;
static volatile vsf_systimer_tick_t __cb_high_due = 0u;
static volatile vsf_systimer_tick_t __cb_mid_due = 0u;
static volatile vsf_systimer_tick_t __cb_low_due = 0u;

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
    if (timer == &__cb_thread) {
        if (now < __cb_due) {
            __early_wakeups++;
        }
        __cb_thread_fired_cnt++;
    } else if (timer == &__cb_high) {
        if (!__cb_high_churn_armed) {
            __unexpected_callbacks++;
        } else if (now < __cb_high_churn_due) {
            __early_wakeups++;
        }
        __cb_high_churn_armed = 0u;
        __cb_high_churn_fired++;
    } else if (timer == &__cb_high_deliver) {
        if (now < __cb_high_due) {
            __early_wakeups++;
        }
        __cb_high_fired++;
    } else if (timer == &__cb_mid_deliver) {
        if (now < __cb_mid_due) {
            __early_wakeups++;
        }
        __cb_mid_fired++;
    } else if (timer == &__cb_low_deliver) {
        if (now < __cb_low_due) {
            __early_wakeups++;
        }
        __cb_low_fired++;
    }
    __cb_fired_cnt++;
}

/* Hook called by vsf_systimer_ovf_evt_handler() right after dropping PRIMASK
 * and BEFORE vsf_systimer_evthandler(). Triggering __IRQ_HIGH_NUM here forces
 * hardware preemption of SysTick_Handler by a higher-priority IRQ!
 */
bool on_arch_systimer_tick_evt(vsf_systimer_tick_t tick)
{
    __ovf_dispatch_cnt++;
    if (__test_active) {
        (void)tick;
        (void)__sample_and_check_monotonic();
        __systick_preempt_cnt++;
        __in_systick_hook = true;
        NVIC_SetPendingIRQ(__IRQ_HIGH_NUM);
        __DSB();
        __ISB();
        __in_systick_hook = false;
    }
    return true;
}

VSF_CAL_ROOT VSF_CAL_ISR(TIMER0_Handler)
{
    if (__in_systick_hook) {
        __observed_systick_preempt_cnt++;
    }
    if (__in_low_irq || __in_mid_irq) {
        __nested_preempt_cnt++;
    }
    if (__in_low_irq && __in_mid_irq) {
        __triple_preempt_cnt++;
    }
    __irq_high_cnt++;

    vsf_systimer_tick_t t0 = vsf_systimer_get_tick();
    (void)__sample_and_check_monotonic();
    (void)vsf_systimer_is_due(t0 + vsf_systimer_us_to_tick(50u));

    if ((0u == __cb_high_churn_armed) && __test_active) {
        vsf_systimer_tick_t churn_due = vsf_systimer_get_tick() + vsf_systimer_us_to_tick(500u);
        __cb_high_churn_due = churn_due;
        __cb_high_churn_armed = 1u;
        if (VSF_ERR_NONE != vsf_callback_timer_add_due_isr(&__cb_high, churn_due)) {
            __cb_high_churn_armed = 0u;
            __cb_isr_add_failures++;
        }
    }
    if ((0u == __cb_high_armed) && __test_active) {
        __cb_high_armed = 1u;
        __cb_high_due = vsf_systimer_get_tick() + vsf_systimer_us_to_tick(400u);
        if (VSF_ERR_NONE != vsf_callback_timer_add_due_isr(&__cb_high_deliver, __cb_high_due)) {
            __cb_isr_add_failures++;
        }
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

    if ((0u == __cb_mid_armed) && __test_active) {
        __cb_mid_armed = 1u;
        __cb_mid_due = vsf_systimer_get_tick() + vsf_systimer_us_to_tick(600u);
        if (VSF_ERR_NONE != vsf_callback_timer_add_due_isr(&__cb_mid_deliver, __cb_mid_due)) {
            __cb_isr_add_failures++;
        }
    }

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

    /* Trigger both mid-prio and high-prio IRQs to force 3-level nesting */
    NVIC_SetPendingIRQ(__IRQ_MID_NUM);

    if ((0u == __cb_low_armed) && __test_active) {
        __cb_low_armed = 1u;
        __cb_low_due = vsf_systimer_get_tick() + vsf_systimer_us_to_tick(800u);
        if (VSF_ERR_NONE != vsf_callback_timer_add_due_isr(&__cb_low_deliver, __cb_low_due)) {
            __cb_isr_add_failures++;
        }
    }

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
    vsf_callback_timer_init(&__cb_high_deliver);
    __cb_high_deliver.on_timer = __on_cb;
    vsf_callback_timer_init(&__cb_mid_deliver);
    __cb_mid_deliver.on_timer = __on_cb;
    vsf_callback_timer_init(&__cb_low_deliver);
    __cb_low_deliver.on_timer = __on_cb;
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
            uint32_t prev_fired = __cb_thread_fired_cnt;
            __cb_due = vsf_systimer_get_tick() + tick_1ms;
            VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_due(&__cb_thread, __cb_due));

            while (__cb_thread_fired_cnt == prev_fired) {
                (void)__sample_and_check_monotonic();
                vsf_thread_yield();
            }
        }
    }

    /* Ensure all 3 uncancelable IRQ-armed timers actually deliver */
    while ((0u == __cb_high_fired) || (0u == __cb_mid_fired) || (0u == __cb_low_fired)) {
        (void)__sample_and_check_monotonic();
        vsf_thread_yield();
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
    VSF_ASSERT(__triple_preempt_cnt > 100u);
    VSF_ASSERT(__systick_preempt_cnt > 0u);
    VSF_ASSERT(__observed_systick_preempt_cnt > 0u);
    VSF_ASSERT(__cb_high_fired == 1u);
    VSF_ASSERT(__cb_mid_fired  == 1u);
    VSF_ASSERT(__cb_low_fired  == 1u);
    VSF_ASSERT(0u == __cb_isr_add_failures);
    VSF_ASSERT(0u == __unexpected_callbacks);
    VSF_ASSERT(__cb_high_churn_fired > 0u);
    VSF_ASSERT(0u == __backward_steps);
    VSF_ASSERT(0u == __false_jumps);
    VSF_ASSERT(0u == __early_wakeups);

    /* Deterministic P0 #1 regression:
     * NVIC clears PENDSTSET upon entering SysTick_Handler, BEFORE SysTick
     * executes CPSID i. If IRQ_HIGH preempts in that window and calls
     * vsf_systimer_set(now + 100000), COUNTFLAG is still 1, so rearm()
     * accounts the old short wrap and consumes COUNTFLAG. When SysTick_Handler
     * resumes, ovf_ack() returns false and MUST NOT add the new 100000 reload!
     */
    {
        vsf_gint_state_t orig = vsf_disable_interrupt();
            vsf_systimer_tick_t short_period = vsf_systimer_ms_to_tick(5u);
            vsf_systimer_tick_t long_period  = vsf_systimer_ms_to_tick(50u);
            vsf_systimer_tick_t t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            /* Wait until SysTick hardware wraps once (PENDSTSET & COUNTFLAG set) */
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            /* Simulate NVIC exception entry clearing PENDSTSET and setting
             * SHCSR.SYSTICKACT before SysTick_Handler executes CPSID i.
             */
            SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
#ifdef SCB_SHCSR_SYSTICKACT_Msk
            SCB->SHCSR |= SCB_SHCSR_SYSTICKACT_Msk;
#endif
            /* Preempting IRQ_HIGH reads time (must include wrapped short_period) */
            vsf_systimer_tick_t t_pre = vsf_systimer_get();
            VSF_ASSERT((t_pre - t_base) >= short_period);
            /* Preempting IRQ_HIGH rearms to a much larger reload (50 ms) */
            VSF_ASSERT(vsf_systimer_set(t_pre + long_period));
            uint32_t rvr_armed = SYSTICK_RVR;
            /* SysTick_Handler now resumes and calls vsf_systimer_ovf_evt_handler():
             * - ovf_ack() returns 0 -> MUST NOT add long_period & MUST keep TICKINT=1
             * - MUST NOT clobber the newly armed RVR with set_idle() (P1-4)!
             * - MUST STILL dispatch on_arch_systimer_tick_evt() (kills M13 / versaloon #1)!
             */
            uint32_t disp_before = __ovf_dispatch_cnt;
            vsf_systimer_ovf_evt_handler();
#ifdef SCB_SHCSR_SYSTICKACT_Msk
            SCB->SHCSR &= ~SCB_SHCSR_SYSTICKACT_Msk;
#endif
            VSF_ASSERT(__ovf_dispatch_cnt == (disp_before + 1u));
            VSF_ASSERT(0u != (SYSTICK_CSR & ENABLE_SYSTICK_INTERRUPT));
            VSF_ASSERT(SYSTICK_RVR == rvr_armed);
            vsf_systimer_tick_t t_post = vsf_systimer_get();
            VSF_ASSERT(t_post >= t_pre);
            VSF_ASSERT((t_post - t_pre) < (long_period / 2u));
            vsf_systimer_set_idle();
        vsf_set_interrupt(orig);
    }

    /* Deterministic M07/M09/M11/M15 regressions (mutation-driven hardening):
     * - M07: int_disable() must latch COUNTFLAG before clearing it via CSR read.
     * - M09: rearm() must deduplicate PENDSTSET against already-latched wrap_cnt.
     * - M11: rearm() called inside SysTick_Handler AFTER ovf_ack() must NOT
     *        interfere with accounting of the next SysTick interrupt.
     * - M15: ovf_ack() must clear PENDSTSET.
     */
    {
        vsf_gint_state_t orig = vsf_disable_interrupt();
            vsf_systimer_tick_t short_period = vsf_systimer_ms_to_tick(5u);
            vsf_systimer_tick_t long_period  = vsf_systimer_ms_to_tick(50u);

            /* M07: wrap -> clear PENDSTCLR -> int_disable() must preserve COUNTFLAG */
            vsf_systimer_tick_t t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
            vsf_systimer_low_level_int_disable();
            VSF_ASSERT((vsf_systimer_get() - t_base) >= short_period);
            vsf_systimer_set_idle();

            /* M09: wrap -> get() latches wrap_cnt=1 while PENDSTSET=1 -> rearm must NOT add 2x */
            t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            vsf_systimer_tick_t t_get = vsf_systimer_get();
            VSF_ASSERT(0u != (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk));
            VSF_ASSERT(vsf_systimer_set(t_get + long_period));
            vsf_systimer_tick_t t_after_rearm = vsf_systimer_get();
            /* Verify rearm() did not double-count short_period relative to t_get */
            VSF_ASSERT((t_after_rearm - t_get) < (short_period / 2u));
            vsf_systimer_set_idle();

            /* M15: ovf_ack() must clear PENDSTSET */
            t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            VSF_ASSERT(vsf_systimer_low_level_ovf_ack() >= 1u);
            VSF_ASSERT(0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk));
            vsf_systimer_set_idle();

            /* Stateless check: rearm() after ovf_ack() while SYSTICKACT=1 must NOT
             * affect the next SysTick interrupt's ovf_ack()!
             */
#ifdef SCB_SHCSR_SYSTICKACT_Msk
            t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            SCB->SHCSR |= SCB_SHCSR_SYSTICKACT_Msk;
            VSF_ASSERT(vsf_systimer_low_level_ovf_ack() >= 1u);
            VSF_ASSERT(vsf_systimer_set(vsf_systimer_get() + short_period));
            SCB->SHCSR &= ~SCB_SHCSR_SYSTICKACT_Msk;
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            VSF_ASSERT(vsf_systimer_low_level_ovf_ack() >= 1u);
            vsf_systimer_set_idle();
#endif
        vsf_set_interrupt(orig);
    }

    /* Deterministic multi-wrap preemption regression (2nd wrap re-sets PENDSTSET):
     * Even if SysTick wraps a second time during the preemption window so
     * PENDSTSET is 1 again when HighPrio ISR calls rearm(), rearm() consumes all
     * latched wraps and clears PENDSTCLR so the resumed ovf_ack() returns 0
     * (zero double-counting).
     */
#ifdef SCB_SHCSR_SYSTICKACT_Msk
    {
        vsf_gint_state_t orig = vsf_disable_interrupt();
            vsf_systimer_tick_t short_period = vsf_systimer_ms_to_tick(2u);
            vsf_systimer_tick_t long_period  = vsf_systimer_ms_to_tick(50u);
            vsf_systimer_tick_t t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            vsf_systimer_tick_t actual_period = (vsf_systimer_tick_t)SYSTICK_RVR + 1u;
            /* 1st wrap sets PENDSTSET + COUNTFLAG */
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            /* Simulate NVIC accepting SysTick_Handler (clears PENDSTSET, sets SYSTICKACT)
             * and latching 1st wrap before 2nd wrap arrives.
             */
            SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
            SCB->SHCSR |= SCB_SHCSR_SYSTICKACT_Msk;
            vsf_systimer_tick_t t_wrap1 = vsf_systimer_get();
            VSF_ASSERT((t_wrap1 - t_base) >= short_period);
            /* Wait for 2nd wrap to re-set PENDSTSET while SYSTICKACT=1 */
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            vsf_systimer_tick_t t_pre = vsf_systimer_get();
            VSF_ASSERT((t_pre - t_base) >= (short_period + actual_period));
            VSF_ASSERT(vsf_systimer_set(t_pre + long_period));
            VSF_ASSERT(0u == vsf_systimer_low_level_ovf_ack());
            SCB->SHCSR &= ~SCB_SHCSR_SYSTICKACT_Msk;
            vsf_systimer_set_idle();
        vsf_set_interrupt(orig);
    }
#endif

    /* Deterministic P0 #2 regression:
     * Wrap while TICKINT == 0 sets COUNTFLAG without setting PENDSTSET.
     * Both vsf_systimer_get() and rearm() MUST still account the full period!
     */
    {
        vsf_gint_state_t orig = vsf_disable_interrupt();
            vsf_systimer_tick_t short_period = vsf_systimer_ms_to_tick(2u);
            vsf_systimer_tick_t t_base = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_base + short_period));
            vsf_systimer_tick_t actual_period = (vsf_systimer_tick_t)SYSTICK_RVR + 1u;
            vsf_systimer_low_level_int_disable();
            /* Observe CVR wrap without reading SYSTICK_CSR (preserving COUNTFLAG) */
            uint32_t prev_cvr = 0u;
            while (0u == prev_cvr) {
                prev_cvr = SYSTICK_CVR;
            }
            for (;;) {
                uint32_t cur_cvr = SYSTICK_CVR;
                if ((cur_cvr > prev_cvr) || (0u == cur_cvr)) {
                    break;
                }
                prev_cvr = cur_cvr;
            }
            /* PENDSTSET must be 0 (TICKINT was 0), yet get() must see the 1st wrap! */
            VSF_ASSERT(0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk));
            vsf_systimer_tick_t t_after1 = vsf_systimer_get();
            VSF_ASSERT((t_after1 - t_base) >= short_period);
            /* Wait for a 2nd wrap while TICKINT is STILL 0 (starve2 multi-wrap):
             * wrap counter must preserve BOTH wraps (not collapse to bool)!
             */
            prev_cvr = 0u;
            while (0u == prev_cvr) {
                prev_cvr = SYSTICK_CVR;
            }
            for (;;) {
                uint32_t cur_cvr = SYSTICK_CVR;
                if ((cur_cvr > prev_cvr) || (0u == cur_cvr)) {
                    break;
                }
                prev_cvr = cur_cvr;
            }
            VSF_ASSERT(0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk));
            vsf_systimer_tick_t t_after2 = vsf_systimer_get();
            VSF_ASSERT((t_after2 - t_base) >= (short_period + actual_period));
            vsf_systimer_set_idle();
            vsf_systimer_tick_t t_idle = vsf_systimer_get();
            VSF_ASSERT(t_idle >= t_after2);
            /* Upper bound catches multi-wrap double-counting during rearm() */
            VSF_ASSERT((t_idle - t_after2) < actual_period);
        vsf_set_interrupt(orig);
    }

    /* Deterministic low_level_disable() & reset_counter_value() regressions:
     * Verify low_level_disable() stops SysTick and reports latched wraps
     * without discarding unaccounted wraps needed by rearm()/get(), and
     * reset_counter_value() preserves both latched wraps and sub-period ticks.
     */
    {
        vsf_gint_state_t orig = vsf_disable_interrupt();
            vsf_systimer_tick_t short_period = vsf_systimer_ms_to_tick(2u);
            vsf_systimer_tick_t t_after = vsf_systimer_get();
            VSF_ASSERT(vsf_systimer_set(t_after + short_period));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            bool dis1 = vsf_systimer_low_level_disable();
            VSF_ASSERT(dis1);
            VSF_ASSERT(0u == (SYSTICK_CSR & SYSTICK_CSR_ENABLE_MSK));
            vsf_systimer_set_idle();
            vsf_systimer_tick_t t_after_dis = vsf_systimer_get();
            VSF_ASSERT((t_after_dis - t_after) >= short_period);

            /* Explicit reset_counter_value() preserves latched wrap accounting. */
            VSF_ASSERT(vsf_systimer_set(vsf_systimer_get() + short_period));
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            VSF_ASSERT(vsf_systimer_low_level_disable());
            SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
            vsf_systimer_reset_counter_value();
            vsf_systimer_low_level_enable();
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
            }
            VSF_ASSERT(vsf_systimer_low_level_check_pending());
            VSF_ASSERT(vsf_systimer_low_level_disable());
            VSF_ASSERT(vsf_systimer_low_level_ovf_ack() >= 2u);
            VSF_ASSERT(0u == vsf_systimer_low_level_ovf_ack());
            vsf_systimer_set_idle();
        vsf_set_interrupt(orig);
    }

    vsf_trace_info("systick_multiprio PASS: hi=%u mid=%u lo=%u nested=%u st_pre=%u back=%u jump=%u early=%u\r\n",
                   (unsigned)__irq_high_cnt, (unsigned)__irq_mid_cnt, (unsigned)__irq_low_cnt,
                   (unsigned)__nested_preempt_cnt, (unsigned)__systick_preempt_cnt,
                   (unsigned)__backward_steps, (unsigned)__false_jumps, (unsigned)__early_wakeups);
    exit(0);
    return 0;
}
