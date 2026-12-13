/*============================ INCLUDES ======================================*/

#include "vsf_test_timer_periodic.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_TIMER_PERIODIC_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED)

static const vsf_test_timer_periodic_params_t __vsf_test_timer_periodic_params[VSF_TEST_TIMER_PERIODIC_CASE_COUNT] = {
    VSF_TEST_TIMER_PERIODIC_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_timer_periodic = {
    .name = "timer_periodic",
    .tags = "hal,timer,l1",
    .cap_req = "hal.timer",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_TIMER_PERIODIC_CASE_COUNT,
    .params_stride = sizeof(vsf_test_timer_periodic_params_t),
    .timeout_ms = VSF_TEST_TIMER_PERIODIC_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_timer_periodic_params,
    .run_fn = vsf_test_timer_periodic_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_timer_periodic);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_timer_periodic_data_t __vsf_test_timer_periodic_data;

/*============================ IMPLEMENTATION ================================*/

static void __timer_isr(void *target_ptr, vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(timer_ptr);
    if (irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        if (__vsf_test_timer_periodic_data.counter < VSF_TEST_TIMER_PERIODIC_COUNT) {
            __vsf_test_timer_periodic_data.counter++;
        }
    }
}

void vsf_test_timer_periodic_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_timer_periodic_params_t *p = (const vsf_test_timer_periodic_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_timer_t *timer = (vsf_timer_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("timer_periodic:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    __vsf_test_timer_periodic_data.counter = 0;

    vsf_timer_capability_t cap = vsf_timer_capability(timer);
    if (cap.channel_cnt < VSF_TEST_TIMER_PERIODIC_MIN_CHANNEL_COUNT) {
        VSF_TEST_TRACE_ERROR("timer_periodic:channel_cnt too low (min=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_TIMER_PERIODIC_MIN_CHANNEL_COUNT, (unsigned)cap.channel_cnt);
    }
    VSF_TEST_ASSERT(cap.channel_cnt >= VSF_TEST_TIMER_PERIODIC_MIN_CHANNEL_COUNT);
    if (cap.timer_bitlen != VSF_TEST_TIMER_PERIODIC_EXPECTED_BITLEN) {
        VSF_TEST_TRACE_ERROR("timer_periodic:timer_bitlen mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_TIMER_PERIODIC_EXPECTED_BITLEN, (unsigned)cap.timer_bitlen);
    }
    VSF_TEST_ASSERT(cap.timer_bitlen == VSF_TEST_TIMER_PERIODIC_EXPECTED_BITLEN);

#ifdef VSF_TIMER_SET_COUNTER_IMMEDIATE
    /* Bitlen truth check (general for any timer_bitlen in [2, 32]):
     * Verify the hardware counter actually implements its claimed MSB
     * (bit N-1, where N = cap.timer_bitlen). Writing (1 << (N-1)) into the
     * counter with period = ((1 << N) - 2) catches any narrower hardware
     * truncation (e.g. 16-bit wrap on a claimed 32-bit timer, or 24-bit
     * wrap on a claimed 32-bit timer, or 8-bit wrap on a claimed 16-bit timer)
     * without assuming 16-bit is a special case.
     */
    VSF_TEST_ASSERT((cap.timer_bitlen >= 2u) && (cap.timer_bitlen <= 32u));
    {
        const uint32_t max_val      = (cap.timer_bitlen >= 32u) ? 0xFFFFFFFFu : ((1u << cap.timer_bitlen) - 1u);
        const uint32_t probe_start  = 1u << (cap.timer_bitlen - 1u);
        const uint32_t probe_period = max_val - 1u;
        vsf_err_t probe_err = vsf_timer_init(timer, &(vsf_timer_cfg_t){
            .period = probe_period,
            .freq   = 1000000u,
        });
        VSF_TEST_ASSERT_ERR_NONE(probe_err);
        VSF_TEST_ASSERT_ERR_NONE(vsf_timer_set_counter(timer, probe_start, VSF_TIMER_SET_COUNTER_IMMEDIATE));
        uint32_t probe_cnt = vsf_timer_get_counter(timer);
        if ((probe_cnt < probe_start) || (probe_cnt > probe_period)) {
            VSF_TEST_TRACE_ERROR("timer_periodic:bitlen truth mismatch (bitlen=%u start=0x%lx readback=0x%lx period=0x%lx)"
                                 VSF_TRACE_CFG_LINEEND,
                                 (unsigned)cap.timer_bitlen, (unsigned long)probe_start,
                                 (unsigned long)probe_cnt, (unsigned long)probe_period);
        }
        VSF_TEST_ASSERT(probe_cnt >= probe_start);
        VSF_TEST_ASSERT(probe_cnt <= probe_period);
        vsf_timer_fini(timer);
    }
#endif

    vsf_err_t err = vsf_timer_init(timer, &(vsf_timer_cfg_t){
        .period = VSF_TEST_TIMER_PERIODIC_PERIOD_US,
        .freq   = VSF_TEST_TIMER_PERIODIC_FREQ_HZ,
        .isr    = {
            .handler_fn = __timer_isr,
            .target_ptr = NULL,
            .prio       = VSF_TEST_TIMER_PERIODIC_PRIO,
        },
    });
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_timer_enable(timer)) {
    }

    err = vsf_timer_channel_config(timer, 0,
                                   &(vsf_timer_channel_cfg_t){
                                       .mode = VSF_TEST_TIMER_PERIODIC_MODE,
                                       .pulse = VSF_TEST_TIMER_PERIODIC_PERIOD_US,
                                   });
    VSF_TEST_ASSERT_ERR_NONE(err);

#if VSF_TEST_TIMER_PERIODIC_CHECK_TIMING == ENABLED
    vsf_systimer_tick_t start_tick = vsf_systimer_get_tick();
#endif
    err = vsf_timer_channel_start(timer, 0);
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_periodic_data.counter >= VSF_TEST_TIMER_PERIODIC_COUNT,
                        VSF_TEST_TIMER_PERIODIC_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_periodic_data.counter == VSF_TEST_TIMER_PERIODIC_COUNT);

#if VSF_TEST_TIMER_PERIODIC_CHECK_TIMING == ENABLED
    {
        vsf_systimer_tick_t elapsed_ticks = vsf_systimer_get_tick() - start_tick;
        uint32_t elapsed_us  = (uint32_t)vsf_systimer_tick_to_us(elapsed_ticks);
        uint32_t expected_us = (uint32_t)VSF_TEST_TIMER_PERIODIC_PERIOD_US * (uint32_t)VSF_TEST_TIMER_PERIODIC_COUNT;
        uint32_t tol_us      = (expected_us * VSF_TEST_TIMER_PERIODIC_TOLERANCE_PCT) / 100u + 2000u;
        uint32_t min_us      = (expected_us > tol_us) ? (expected_us - tol_us) : 0u;
        uint32_t max_us      = expected_us + tol_us;
        if ((elapsed_us < min_us) || (elapsed_us > max_us)) {
            VSF_TEST_TRACE_ERROR("timer_periodic:prescaler/clock mismatch (expected=%lu us actual=%lu us tol=%lu us)"
                                 VSF_TRACE_CFG_LINEEND,
                                 (unsigned long)expected_us, (unsigned long)elapsed_us, (unsigned long)tol_us);
        }
        VSF_TEST_ASSERT((elapsed_us >= min_us) && (elapsed_us <= max_us));
    }
#endif

    vsf_timer_channel_stop(timer, 0);
    while (fsm_rt_cpl != vsf_timer_disable(timer)) {
    }
    vsf_timer_fini(timer);

    /* Warm re-init check: verify second init/enable/run cycle works cleanly with no stale state. */
    __vsf_test_timer_periodic_data.counter = 0;
    err = vsf_timer_init(timer, &(vsf_timer_cfg_t){
        .period = VSF_TEST_TIMER_PERIODIC_PERIOD_US,
        .freq   = VSF_TEST_TIMER_PERIODIC_FREQ_HZ,
        .isr    = {
            .handler_fn = __timer_isr,
            .target_ptr = NULL,
            .prio       = VSF_TEST_TIMER_PERIODIC_PRIO,
        },
    });
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_timer_enable(timer)) {
    }
    err = vsf_timer_channel_config(timer, 0,
                                   &(vsf_timer_channel_cfg_t){
                                       .mode  = VSF_TEST_TIMER_PERIODIC_MODE,
                                       .pulse = VSF_TEST_TIMER_PERIODIC_PERIOD_US,
                                   });
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_timer_channel_start(timer, 0);
    VSF_TEST_ASSERT_ERR_NONE(err);
    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_periodic_data.counter >= 1u, VSF_TEST_TIMER_PERIODIC_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_periodic_data.counter >= 1u);

    VSF_TEST_TRACE_INFO("timer_periodic:pass" VSF_TRACE_CFG_LINEEND);

    vsf_timer_channel_stop(timer, 0);
    while (fsm_rt_cpl != vsf_timer_disable(timer)) {
    }
    vsf_timer_fini(timer);
}

#endif /* (VSF_TEST_TIMER_PERIODIC_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED) */
/* EOF */
