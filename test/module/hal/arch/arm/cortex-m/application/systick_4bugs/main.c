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
#include "hal/arch/__vsf_arch_interface.h"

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
static volatile uint32_t __ref_early_wakeups = 0u;
static volatile vsf_systimer_tick_t __alarm_due = 0u;
#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
static volatile uint32_t __alarm_ref_start = 0u;
static volatile uint32_t __alarm_ref_delay = 0u;
#endif

/*============================ IMPLEMENTATION ================================*/

static void __on_alarm_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    vsf_systimer_tick_t now = vsf_systimer_get_tick();
    if (now < __alarm_due) {
        __early_wakeups++;
    }
#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
    if (__alarm_ref_delay > 0u) {
        uint32_t ref_elapsed = __alarm_ref_start - CMSDK_TIMER0->VALUE;
        if (ref_elapsed < __alarm_ref_delay) {
            __ref_early_wakeups++;
        }
    }
#endif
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

    /* --- RC1, RC2 & RC3: RVR off-by-1 + immediate post-rearm monotonicity +
     * independent hardware reference clock dead-time bound (CMSDK_TIMER0).
     */
    uint32_t backward_steps = 0u;
    uint32_t false_jumps = 0u;
    uint32_t rvr_violations = 0u;
#ifdef CMSDK_TIMER0
    CMSDK_TIMER0->CTRL = 0u;
    CMSDK_TIMER0->RELOAD = 0xFFFFFFFFu;
    CMSDK_TIMER0->VALUE = 0xFFFFFFFFu;
    CMSDK_TIMER0->CTRL = 1u;
    vsf_protect_t ref_orig0 = vsf_protect_int();
        uint32_t ref_t0 = CMSDK_TIMER0->VALUE;
        vsf_systimer_tick_t sys_t0 = vsf_systimer_get_tick();
    vsf_unprotect_int(ref_orig0);
#endif
    for (uint32_t i = 0u; i < 200u; i++) {
        vsf_protect_t orig = vsf_protect_int();
#ifdef CMSDK_TIMER0
            uint32_t ref_iter0 = CMSDK_TIMER0->VALUE;
#endif
            vsf_systimer_tick_t t0 = vsf_systimer_get_tick();
            bool ok = vsf_systimer_set(t0 + tick_10ms);
            uint32_t rvr = SYSTICK_RVR;
            vsf_systimer_tick_t t1 = vsf_systimer_get_tick();
            vsf_systimer_tick_t t2 = vsf_systimer_get_tick();
#ifdef CMSDK_TIMER0
            uint32_t ref_iter1 = CMSDK_TIMER0->VALUE;
#endif
        vsf_unprotect_int(orig);

        VSF_ASSERT(ok);
        /* Period is (RVR + 1), so RVR must be strictly < tick_10ms */
        if (rvr >= (uint32_t)tick_10ms) {
            rvr_violations++;
        }
        if ((t1 < t0) || (t2 < t1)) {
            backward_steps++;
        }
#ifdef CMSDK_TIMER0
        uint32_t ref_iter_elapsed = ref_iter0 - ref_iter1;
#   ifdef VSF_TEST_SYSTIMER_ICOUNT
        vsf_systimer_tick_t jump_tol = 256u;
#   else
        /* Default QEMU samples CMSDK_TIMER0 and SysTick against separate host
         * wall-clock reads; allow 2 ms host jitter while still catching the
         * 10 ms RC3 false-jump bug with 5x margin.
         */
        vsf_systimer_tick_t jump_tol = tick_1ms * 2u;
#   endif
        if ((t1 - t0) > ((vsf_systimer_tick_t)ref_iter_elapsed + jump_tol)) {
            false_jumps++;
        }
#else
        if ((t1 - t0) > tick_1ms) {
            false_jumps++;
        }
#endif
        /* Let SysTick run for ~40 us (1000 ref ticks) between rearms so the
         * stop window is a small fraction of elapsed time in both default QEMU
         * and -icount, while a bloated stop window still fails the ratio check.
         */
#ifdef CMSDK_TIMER0
        uint32_t wait_start = CMSDK_TIMER0->VALUE;
        while ((wait_start - CMSDK_TIMER0->VALUE) < 1000u) {
        }
#endif
    }
#ifdef CMSDK_TIMER0
    vsf_protect_t ref_orig1 = vsf_protect_int();
        uint32_t ref_t1 = CMSDK_TIMER0->VALUE;
        vsf_systimer_tick_t sys_t1 = vsf_systimer_get_tick();
    vsf_unprotect_int(ref_orig1);
    CMSDK_TIMER0->CTRL = 0u;
    uint32_t d_ref = ref_t0 - ref_t1;
    uint64_t d_sys = (uint64_t)(sys_t1 - sys_t0);
#ifdef VSF_TEST_SYSTIMER_ICOUNT
    /* Under QEMU -icount, CMSDK_TIMER0 and SysTick share deterministic virtual
     * instruction time. A healthy rearm achieves >99% ratio; a 90% floor
     * deterministically kills stop-window dead-time bloat (e.g. a 1000-nop
     * stall drops the ratio to ~84%, a 1000-volatile loop to ~44%) without
     * flaking on default QEMU host wall-clock jitter.
     */
    if (d_ref > 1000u) {
        VSF_ASSERT(d_sys >= (((uint64_t)d_ref * 90ULL) / 100ULL));
        /* Upper fast-drift bound catches over-compensation (e.g. COMP=64 -> +5.35%) */
        VSF_ASSERT(d_sys <= ((uint64_t)d_ref + 512ULL));
    }
#else
    (void)d_ref;
    (void)d_sys;
#endif
#endif
    VSF_ASSERT(0u == rvr_violations);
    VSF_ASSERT(0u == backward_steps);
    VSF_ASSERT(0u == false_jumps);

#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
    /* --- Rollover-boundary torn-read sweep (P1-01) ---
     * Continuously polls vsf_systimer_get_tick() across SysTick 1->0 wraps
     * with IRQs masked and verifies against independent CMSDK_TIMER0 that
     * software time never jumps forward by an extra period (kills any
     * regression that omits w2 != w1 zeroing in low_level_get_elapsed()).
     */
    {
        CMSDK_TIMER0->CTRL = 0u;
        CMSDK_TIMER0->RELOAD = 0xFFFFFFFFu;
        CMSDK_TIMER0->VALUE = 0xFFFFFFFFu;
        CMSDK_TIMER0->CTRL = CMSDK_TIMER_CTRL_EN_Msk;

        vsf_protect_t orig = vsf_protect_int();
        uint32_t torn_jumps = 0u;
        uint32_t torn_backwards = 0u;
        for (uint32_t i = 0u; i < 600u; i++) {
            uint32_t period = 5000u + i;
            vsf_systimer_tick_t t_base = vsf_systimer_get_tick();
            VSF_ASSERT(vsf_systimer_set(t_base + period));
            uint32_t ref0 = CMSDK_TIMER0->VALUE;
            vsf_systimer_tick_t sys0 = vsf_systimer_get_tick();
            vsf_systimer_tick_t prev = sys0;
            uint32_t thresh = 200u + (i % 97u);
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
                uint32_t cvr = SYSTICK_CVR;
                if ((0u != cvr) && (cvr <= thresh)) {
                    uint32_t ref_now = CMSDK_TIMER0->VALUE;
                    vsf_systimer_tick_t sys_now = vsf_systimer_get_tick();
                    if (sys_now < prev) {
                        torn_backwards++;
                    }
                    uint32_t ref_el = ref0 - ref_now;
                    if ((sys_now - sys0) > ((vsf_systimer_tick_t)ref_el + 128u)) {
                        torn_jumps++;
                    }
                    prev = sys_now;
                }
            }
            uint32_t ref_end = CMSDK_TIMER0->VALUE;
            vsf_systimer_tick_t sys_end = vsf_systimer_get_tick();
            if (sys_end < prev) {
                torn_backwards++;
            }
            if ((sys_end - sys0) > ((vsf_systimer_tick_t)(ref0 - ref_end) + 128u)) {
                torn_jumps++;
            }
        }
        vsf_systimer_set_idle();
        vsf_unprotect_int(orig);
        CMSDK_TIMER0->CTRL = 0u;

        VSF_ASSERT(0u == torn_backwards);
        VSF_ASSERT(0u == torn_jumps);

        /* Direct low-level rollover-boundary lower-bound scan (P1-02):
         * Verifies elapsed + cvr_before >= period directly on low_level_rearm()
         * and low_level_get_elapsed() across rollover windows (kills mutants
         * that drop post-stop COUNTFLAG wraps++ or return w1 instead of w2).
         */
        uint32_t rearm_wrap_hits = 0u;
        uint32_t get_wrap_hits = 0u;
        orig = vsf_protect_int();
        for (uint32_t i = 0u; i < 160u; i++) {
            vsf_systimer_tick_t period = 4000u + (i * 7u);
            vsf_systimer_tick_t req = period;
            (void)vsf_systimer_low_level_rearm(period, &req);
            uint32_t thresh = 1u + (i % 80u);
            uint32_t cvr_before = 0u;
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
                uint32_t c = SYSTICK_CVR;
                if ((0u != c) && (c <= thresh)) {
                    cvr_before = c;
                    break;
                }
            }
            if (0u != cvr_before) {
                vsf_systimer_tick_t next_req = period;
                vsf_systimer_tick_t el = vsf_systimer_low_level_rearm(period, &next_req);
                VSF_ASSERT((el + cvr_before) >= period);
                if (el >= period) {
                    rearm_wrap_hits++;
                }
            }

            req = period;
            (void)vsf_systimer_low_level_rearm(period, &req);
            cvr_before = 0u;
            while (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
                uint32_t c = SYSTICK_CVR;
                if ((0u != c) && (c <= thresh)) {
                    cvr_before = c;
                    break;
                }
            }
            if (0u != cvr_before) {
                vsf_systimer_tick_t el = vsf_systimer_low_level_get_elapsed(period);
                VSF_ASSERT((el + cvr_before) >= period);
                if (el >= period) {
                    get_wrap_hits++;
                }
            }
        }
        vsf_systimer_set_idle();
        vsf_unprotect_int(orig);
        VSF_ASSERT(rearm_wrap_hits > 0u);
        VSF_ASSERT(get_wrap_hits > 0u);
    }
#endif

    /* --- RC2 exact (P2 #4): Direct low-level rearm RVR == req - 1 & 24-bit saturation ---
     * Kills off-by-1 mutants (RVR = req instead of req - 1) deterministically
     * even under QEMU -icount or fast silicon where wall-clock delta may be 0.
     */
    {
        vsf_protect_t orig = vsf_protect_int();
            vsf_systimer_tick_t req = 100000u;
            (void)vsf_systimer_low_level_rearm(0u, &req);
            uint32_t rvr_exact = SYSTICK_RVR;
            VSF_ASSERT(100000u == req);
            VSF_ASSERT(99999u == rvr_exact);

            vsf_systimer_tick_t req_sat = 0xFFFFFFu;
            (void)vsf_systimer_low_level_rearm(0u, &req_sat);
            uint32_t rvr_sat = SYSTICK_RVR;
            VSF_ASSERT(0x1000000u == req_sat);
            VSF_ASSERT(0xFFFFFFu == rvr_sat);

            vsf_systimer_set_idle();
        vsf_unprotect_int(orig);
    }

    /* --- RC1 & RC4: High-rate re-arms keep SysTick running + zero early wakeup --- */
    vsf_callback_timer_init(&__alarm_timer);
    __alarm_timer.on_timer = __on_alarm_timer;

#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
    CMSDK_TIMER0->CTRL = 0u;
    CMSDK_TIMER0->RELOAD = 0xFFFFFFFFu;
    CMSDK_TIMER0->VALUE = 0xFFFFFFFFu;
    CMSDK_TIMER0->CTRL = 1u;
#endif
    for (uint32_t i = 0u; i < 10u; i++) {
        uint32_t prev_fired = __alarm_fired;
        vsf_protect_t orig = vsf_protect_int();
            __alarm_due = vsf_systimer_get_tick() + tick_1ms;
#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
            __alarm_ref_start = CMSDK_TIMER0->VALUE;
            __alarm_ref_delay = (uint32_t)tick_1ms;
#endif
            VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add(&__alarm_timer, tick_1ms));
        vsf_unprotect_int(orig);

        while (__alarm_fired == prev_fired) {
            vsf_thread_yield();
        }
    }

    VSF_ASSERT(10u == __alarm_fired);
    VSF_ASSERT(0u == __early_wakeups);
    VSF_ASSERT(0u == __ref_early_wakeups);

    /* --- Short-delay callback timer zero-early-wakeup check --- */
    {
        uint32_t prev_fired = __alarm_fired;
        vsf_protect_t orig2 = vsf_protect_int();
            __alarm_due = vsf_systimer_get_tick() + 200u;
#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
            __alarm_ref_start = CMSDK_TIMER0->VALUE;
            __alarm_ref_delay = 200u;
#endif
            VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_due(&__alarm_timer, __alarm_due));
        vsf_unprotect_int(orig2);

        while (__alarm_fired == prev_fired) {
            vsf_thread_yield();
        }
        VSF_ASSERT(11u == __alarm_fired);
        VSF_ASSERT(0u == __early_wakeups);
        VSF_ASSERT(0u == __ref_early_wakeups);
    }
#if defined(CMSDK_TIMER0) && defined(VSF_TEST_SYSTIMER_ICOUNT)
    __alarm_ref_delay = 0u;
    CMSDK_TIMER0->CTRL = 0u;
#endif

    /* --- Running-SysTick boundary reset_counter_value() wrap-preservation sweep ---
     * Sweep 200 timings near the SysTick rollover boundary with SysTick running
     * and interrupts masked. Every hardware PENDSTSET wrap must be captured by
     * vsf_systimer_low_level_check_pending() (zero wraps lost to CVR=0).
     */
    {
        uint32_t lost = 0u;
        vsf_gint_state_t orig = vsf_disable_interrupt();
        for (uint32_t iter = 0u; iter < 200u; iter++) {
            vsf_systimer_tick_t reload = 5000u;
            (void)vsf_systimer_low_level_rearm(0u, &reload);
            uint32_t threshold = 200u - iter;
            while (0u == SYSTICK_CVR) {
            }
            while ((SYSTICK_CVR > threshold) && (0u == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk))) {
            }
            vsf_systimer_reset_counter_value();
            if ((0u != (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) &&
                !vsf_systimer_low_level_check_pending()) {
                lost++;
            }
        }
        vsf_systimer_set_idle();
        vsf_set_interrupt(orig);
        VSF_ASSERT(0u == lost);
    }

    vsf_trace_info("systick_4bugs PASS: cvr0=%u rvr_viol=%u back=%u jump=%u fired=%u early=%u\r\n",
                   (unsigned)cvr0_elapsed, (unsigned)rvr_violations,
                   (unsigned)backward_steps, (unsigned)false_jumps,
                   (unsigned)__alarm_fired, (unsigned)__early_wakeups);
    exit(0);
    return 0;
}
