/*============================ INCLUDES ======================================*/

#include "vsf_test_timer_oneshot.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_TIMER_ONESHOT_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED)

static const vsf_test_timer_oneshot_params_t __vsf_test_timer_oneshot_params[VSF_TEST_TIMER_ONESHOT_CASE_COUNT] = {
    VSF_TEST_TIMER_ONESHOT_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_timer_oneshot = {
    .name = "timer_oneshot",
    .tags = "hal,timer,l1",
    .cap_req = "hal.timer",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_TIMER_ONESHOT_CASE_COUNT,
    .params_stride = sizeof(vsf_test_timer_oneshot_params_t),
    .timeout_ms = VSF_TEST_TIMER_ONESHOT_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_timer_oneshot_params,
    .run_fn = vsf_test_timer_oneshot_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_timer_oneshot);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_timer_oneshot_data_t __vsf_test_timer_oneshot_data;

/*============================ IMPLEMENTATION ================================*/

static void __timer_isr(void *target_ptr, vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(timer_ptr);
    if (irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        __vsf_test_timer_oneshot_data.fired = true;
    }
}

void vsf_test_timer_oneshot_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_timer_oneshot_params_t *p = (const vsf_test_timer_oneshot_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_timer_t *timer = (vsf_timer_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("timer_oneshot:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    __vsf_test_timer_oneshot_data.fired = false;

    vsf_timer_capability_t cap = vsf_timer_capability(timer);
    if (cap.channel_cnt < VSF_TEST_TIMER_ONESHOT_MIN_CHANNEL_COUNT) {
        VSF_TEST_TRACE_ERROR("timer_oneshot:channel_cnt too low (min=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_TIMER_ONESHOT_MIN_CHANNEL_COUNT, (unsigned)cap.channel_cnt);
    }
    VSF_TEST_ASSERT(cap.channel_cnt >= VSF_TEST_TIMER_ONESHOT_MIN_CHANNEL_COUNT);
    if (cap.timer_bitlen != VSF_TEST_TIMER_ONESHOT_EXPECTED_BITLEN) {
        VSF_TEST_TRACE_ERROR("timer_oneshot:timer_bitlen mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_TIMER_ONESHOT_EXPECTED_BITLEN, (unsigned)cap.timer_bitlen);
    }
    VSF_TEST_ASSERT(cap.timer_bitlen == VSF_TEST_TIMER_ONESHOT_EXPECTED_BITLEN);

    vsf_err_t err = vsf_timer_init(timer, &(vsf_timer_cfg_t){
        .period = VSF_TEST_TIMER_ONESHOT_PERIOD_US,
        .isr    = {
            .handler_fn = __timer_isr,
            .target_ptr = NULL,
            .prio       = VSF_TEST_TIMER_ONESHOT_PRIO,
        },
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("timer_oneshot:vsf_timer_init failed (err=%d) (period_us=%lu)" VSF_TRACE_CFG_LINEEND,
                             (int)err, (unsigned long)VSF_TEST_TIMER_ONESHOT_PERIOD_US);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_timer_enable(timer)) {
    }

    err = vsf_timer_channel_config(timer, 0,
                                   &(vsf_timer_channel_cfg_t){
                                       .mode = VSF_TEST_TIMER_ONESHOT_MODE,
                                       .pulse = VSF_TEST_TIMER_ONESHOT_PERIOD_US,
                                   });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR(
            "timer_oneshot:vsf_timer_channel_config failed (err=%d) (ch=%u mode=0x%x)" VSF_TRACE_CFG_LINEEND, (int)err,
            0, (unsigned)VSF_TEST_TIMER_ONESHOT_MODE);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    err = vsf_timer_channel_start(timer, 0);
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_oneshot_data.fired, VSF_TEST_TIMER_ONESHOT_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_oneshot_data.fired);

    /* Oneshot contract: must not fire a second time after expiration. */
    __vsf_test_timer_oneshot_data.fired = false;
    uint32_t quiet_ms = ((uint32_t)VSF_TEST_TIMER_ONESHOT_PERIOD_US / 1000u) * 2u + 5u;
    if (quiet_ms > VSF_TEST_TIMER_ONESHOT_TIMEOUT_MS) {
        quiet_ms = VSF_TEST_TIMER_ONESHOT_TIMEOUT_MS;
    }
    vsf_test_delay_ms(quiet_ms);
    VSF_TEST_ASSERT(!__vsf_test_timer_oneshot_data.fired);

    vsf_timer_channel_stop(timer, 0);
    while (fsm_rt_cpl != vsf_timer_disable(timer)) {
    }
    vsf_timer_fini(timer);

    /* Warm re-init check: second oneshot cycle must fire cleanly after fini/init. */
    __vsf_test_timer_oneshot_data.fired = false;
    err = vsf_timer_init(timer, &(vsf_timer_cfg_t){
        .period = VSF_TEST_TIMER_ONESHOT_PERIOD_US,
        .isr    = {
            .handler_fn = __timer_isr,
            .target_ptr = NULL,
            .prio       = VSF_TEST_TIMER_ONESHOT_PRIO,
        },
    });
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_timer_enable(timer)) {
    }
    err = vsf_timer_channel_config(timer, 0,
                                   &(vsf_timer_channel_cfg_t){
                                       .mode  = VSF_TEST_TIMER_ONESHOT_MODE,
                                       .pulse = VSF_TEST_TIMER_ONESHOT_PERIOD_US,
                                   });
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_timer_channel_start(timer, 0);
    VSF_TEST_ASSERT_ERR_NONE(err);
    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_oneshot_data.fired, VSF_TEST_TIMER_ONESHOT_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_oneshot_data.fired);

    VSF_TEST_TRACE_INFO("timer_oneshot:pass" VSF_TRACE_CFG_LINEEND);

    vsf_timer_channel_stop(timer, 0);
    while (fsm_rt_cpl != vsf_timer_disable(timer)) {
    }
    vsf_timer_fini(timer);
}

#endif /* (VSF_TEST_TIMER_ONESHOT_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED) */
/* EOF */
