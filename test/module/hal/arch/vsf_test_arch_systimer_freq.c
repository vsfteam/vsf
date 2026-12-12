/*============================ INCLUDES ======================================*/

#include "vsf_test_arch_systimer_freq.h"

/*============================ EMBEDDED SUITE ==============================*/

#if VSF_TEST_ARCH_SYSTIMER_FREQ_ENABLE == ENABLED

static const vsf_test_arch_systimer_freq_params_t __vsf_test_arch_systimer_freq_params[VSF_TEST_ARCH_SYSTIMER_FREQ_CASE_COUNT] = {
    VSF_TEST_ARCH_SYSTIMER_FREQ_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_arch_systimer_freq = {
    .name          = "arch_systimer_freq",
    .tags          = "hal,arch,l0,systimer",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = VSF_TEST_ARCH_SYSTIMER_FREQ_CASE_COUNT,
    .params_stride = sizeof(vsf_test_arch_systimer_freq_params_t),
    .timeout_ms    = VSF_TEST_ARCH_SYSTIMER_FREQ_TIMEOUT_MS,
    .params_table  = __vsf_test_arch_systimer_freq_params,
    .run_fn        = vsf_test_arch_systimer_freq_run,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_arch_systimer_freq);

#endif

/*============================ IMPLEMENTATION ================================*/

#if VSF_TEST_ARCH_SYSTIMER_FREQ_ENABLE == ENABLED

void vsf_test_arch_systimer_freq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    VSF_TEST_TRACE_INFO("arch_systimer_freq:start" VSF_TRACE_CFG_LINEEND);

    /* Verify systimer frequency via serial pulse markers.
     *
     * Firmware prints a marker, busy-waits a known number of systimer ticks,
     * then prints a second marker.  The host run() function timestamps the
     * wall-clock arrival of each marker via time.monotonic() and computes the
     * independent frequency::
     *
     *   measured_freq = expected_ticks / (t1 - t0)
     *
     * If the clock tree feeding the systimer is misconfigured, the host-
     * measured marker gap will reveal the actual tick rate independently
     * of what vsf_systimer_get_freq() reports.
     */
    uint32_t freq = vsf_systimer_get_freq();
    VSF_TEST_ASSERT(freq > 0u);
    vsf_systimer_tick_t wait_ticks = vsf_systimer_ms_to_tick(
        VSF_TEST_ARCH_SYSTIMER_FREQ_SERIAL_WAIT_MS);

    VSF_TEST_METRIC("reported_freq_hz", "%lu", (unsigned long)freq);
    VSF_TEST_TRACE_INFO("arch_systimer_freq:reported_freq=%lu Hz"
                        VSF_TRACE_CFG_LINEEND, (unsigned long)freq);
    VSF_TEST_TRACE_INFO("arch_systimer_freq:pulse_start wait_ms=%lu wait_ticks=%llu"
                        VSF_TRACE_CFG_LINEEND,
                        (unsigned long)VSF_TEST_ARCH_SYSTIMER_FREQ_SERIAL_WAIT_MS,
                        (unsigned long long)wait_ticks);

    vsf_systimer_tick_t target = vsf_systimer_get() + wait_ticks;
    while (vsf_systimer_get() < target) {
    }

    VSF_TEST_TRACE_INFO("arch_systimer_freq:pulse_end" VSF_TRACE_CFG_LINEEND);
    VSF_TEST_TRACE_INFO("arch_systimer_freq:pass" VSF_TRACE_CFG_LINEEND);
}

#endif /* VSF_TEST_ARCH_SYSTIMER_FREQ_ENABLE == ENABLED */

/* EOF */
