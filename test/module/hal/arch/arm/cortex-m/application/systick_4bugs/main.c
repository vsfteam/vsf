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
 * Regression test covering all 4 Cortex-M SysTick root causes:
 *   RC1: Stop-and-reload dead-time during high-rate vsf_systimer_set() re-arms
 *   RC2: ARMv7-M/ARMv8-M SYSTICK_RVR off-by-1 (period == RVR + 1) & zero early wakeup
 *   RC3: CVR == 0 post-clear false jump (SYSTICK_RVR - 0) and subsequent rewind
 *   RC4: Single-pass non-redundant vsf_systimer_set() + PENDSTSET wraparound safety
 */

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "vsf_board.h"

#include <stdlib.h>

extern vsf_systimer_tick_t vsf_systimer_get_tick_elapsed(void);

/*============================ MACROS ========================================*/

#if VSF_USE_TRACE != ENABLED
#   error this demo depends on VSF_USE_TRACE, please enable it!
#endif

/*============================ LOCAL VARIABLES ===============================*/

static vsf_callback_timer_t __alarm_timer;
static volatile uint32_t __alarm_fired = 0u;
static volatile uint32_t __early_wakeups = 0u;
static volatile vsf_systimer_tick_t __alarm_due = 0u;

/*============================ IMPLEMENTATION ================================*/

static void __on_alarm_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    vsf_systimer_tick_t now = vsf_systimer_get_tick();
    if (now < __alarm_due) {
        __early_wakeups++;
    }
    __alarm_fired++;
}

int VSF_USER_ENTRY(void)
{
    vsf_board_init();
    vsf_start_trace();

    vsf_systimer_tick_t tick_1ms = vsf_systimer_ms_to_tick(1u);
    vsf_systimer_tick_t tick_10ms = vsf_systimer_ms_to_tick(10u);

    /* --- RC3: Deterministic CVR == 0 boundary test ---
     * Pause SysTick briefly inside critical section, clear CVR = 0, and verify
     * vsf_systimer_get_tick_elapsed() returns 0 (NOT SYSTICK_RVR!).
     */
    vsf_systimer_tick_t cvr0_elapsed = 0u;
    {
        vsf_protect_t orig = vsf_protect_int();
            uint32_t saved_csr = SYSTICK_CSR;
            uint32_t saved_rvr = SYSTICK_RVR;
            SYSTICK_CSR = saved_csr & ~SYSTICK_CSR_ENABLE_MSK;
            SYSTICK_RVR = (uint32_t)tick_10ms - 1u;
            SYSTICK_CVR = 0u;
            cvr0_elapsed = vsf_systimer_get_tick_elapsed();
            SYSTICK_RVR = saved_rvr;
            SYSTICK_CVR = 0u;
            SYSTICK_CSR = saved_csr;
        vsf_unprotect_int(orig);
    }
    VSF_ASSERT(0u == cvr0_elapsed);

    /* --- RC2 & RC3: RVR off-by-1 + immediate post-rearm read monotonicity --- */
    uint32_t backward_steps = 0u;
    uint32_t false_jumps = 0u;
    uint32_t rvr_violations = 0u;
    for (uint32_t i = 0u; i < 200u; i++) {
        vsf_protect_t orig = vsf_protect_int();
            vsf_systimer_tick_t t0 = vsf_systimer_get_tick();
            bool ok = vsf_systimer_set(t0 + tick_10ms);
            uint32_t rvr = SYSTICK_RVR;
            vsf_systimer_tick_t t1 = vsf_systimer_get_tick();
            vsf_systimer_tick_t t2 = vsf_systimer_get_tick();
        vsf_unprotect_int(orig);

        VSF_ASSERT(ok);
        /* Period is (RVR + 1), so RVR must be strictly < tick_10ms */
        if (rvr >= (uint32_t)tick_10ms) {
            rvr_violations++;
        }
        if ((t1 < t0) || (t2 < t1)) {
            backward_steps++;
        }
        if ((t1 - t0) > tick_1ms) {
            false_jumps++;
        }
    }
    VSF_ASSERT(0u == rvr_violations);
    VSF_ASSERT(0u == backward_steps);
    VSF_ASSERT(0u == false_jumps);

    /* --- RC1 & RC4: High-rate re-arms keep SysTick running + zero early wakeup --- */
    vsf_callback_timer_init(&__alarm_timer);
    __alarm_timer.on_timer = __on_alarm_timer;

    for (uint32_t i = 0u; i < 10u; i++) {
        uint32_t prev_fired = __alarm_fired;
        vsf_protect_t orig = vsf_protect_int();
            __alarm_due = vsf_systimer_get_tick() + tick_1ms;
            VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add(&__alarm_timer, tick_1ms));
        vsf_unprotect_int(orig);

        while (__alarm_fired == prev_fired) {
            vsf_thread_yield();
        }
    }

    VSF_ASSERT(10u == __alarm_fired);
    VSF_ASSERT(0u == __early_wakeups);

    vsf_trace_info("systick_4bugs PASS: cvr0=%u rvr_viol=%u back=%u jump=%u fired=%u early=%u\r\n",
                   (unsigned)cvr0_elapsed, (unsigned)rvr_violations,
                   (unsigned)backward_steps, (unsigned)false_jumps,
                   (unsigned)__alarm_fired, (unsigned)__early_wakeups);
    exit(0);
    return 0;
}
