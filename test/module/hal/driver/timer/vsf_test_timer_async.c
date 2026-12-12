/*============================ INCLUDES ======================================*/

#include "vsf_test_timer_async.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_TIMER_ASYNC_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED)

static const vsf_test_timer_async_params_t __vsf_test_timer_async_params[VSF_TEST_TIMER_ASYNC_CASE_COUNT] = {
    VSF_TEST_TIMER_ASYNC_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_timer_async = {
    .name = "timer_async",
    .tags = "hal,timer,l1",
    .cap_req = "hal.timer",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_TIMER_ASYNC_CASE_COUNT,
    .params_stride = sizeof(vsf_test_timer_async_params_t),
    .timeout_ms = VSF_TEST_TIMER_ASYNC_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_timer_async_params,
    .run_fn = vsf_test_timer_async_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_timer_async);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_timer_async_data_t __vsf_test_timer_async_data;

/*============================ IMPLEMENTATION ================================*/

static void __timer_isr(void *target_ptr, vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(timer_ptr);
    if (irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        if (__vsf_test_timer_async_data.counter < VSF_TEST_TIMER_ASYNC_MAX_COUNTER) {
            __vsf_test_timer_async_data.counter++;
        }
    }
}

void vsf_test_timer_async_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_timer_async_params_t *p = (const vsf_test_timer_async_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_timer_t *timer = (vsf_timer_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("timer_async:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    __vsf_test_timer_async_data.counter = 0;

    vsf_timer_capability_t cap = vsf_timer_capability(timer);
    if (cap.channel_cnt < VSF_TEST_TIMER_ASYNC_MIN_CHANNEL_COUNT) {
        VSF_TEST_TRACE_ERROR("timer_async:channel_cnt too low (min=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_TIMER_ASYNC_MIN_CHANNEL_COUNT, (unsigned)cap.channel_cnt);
    }
    VSF_TEST_ASSERT(cap.channel_cnt >= VSF_TEST_TIMER_ASYNC_MIN_CHANNEL_COUNT);
    if (cap.timer_bitlen != VSF_TEST_TIMER_ASYNC_EXPECTED_BITLEN) {
        VSF_TEST_TRACE_ERROR("timer_async:timer_bitlen mismatch (expected=%u actual=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_TIMER_ASYNC_EXPECTED_BITLEN, (unsigned)cap.timer_bitlen);
    }
    VSF_TEST_ASSERT(cap.timer_bitlen == VSF_TEST_TIMER_ASYNC_EXPECTED_BITLEN);

    vsf_err_t err = vsf_timer_init(timer, &(vsf_timer_cfg_t){
        .period = VSF_TEST_TIMER_ASYNC_PERIOD_US,
        .isr    = {
            .handler_fn = __timer_isr,
            .target_ptr = NULL,
            .prio       = VSF_TEST_TIMER_ASYNC_PRIO,
        },
    });
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_timer_enable(timer)) {
    }

    /* --- Test 1: Async oneshot via channel_request_start --- */
    __vsf_test_timer_async_data.counter = 0;
    uint32_t period_buf = VSF_TEST_TIMER_ASYNC_PERIOD_US;
    err = vsf_timer_channel_request_start(timer, 0,
                                          &(vsf_timer_channel_request_t){
                                              .length = 1,
                                              .period_buffer = &period_buf,
                                          });
    VSF_TEST_ASSERT_ERR_NONE(err);

    vsf_timer_status_t status = vsf_timer_status(timer);
    VSF_TEST_ASSERT(status.value != 0);

    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_async_data.counter >= 1, VSF_TEST_TIMER_ASYNC_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_async_data.counter == 1);

    vsf_timer_irq_mask_t cleared = vsf_timer_irq_clear(timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    VSF_TEST_ASSERT(cleared == VSF_TIMER_IRQ_MASK_OVERFLOW);
    cleared = vsf_timer_irq_clear(timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    VSF_TEST_ASSERT(cleared == 0);

    status = vsf_timer_status(timer);
    VSF_TEST_ASSERT(status.value == 0);

    /* --- Test 2: Async periodic via channel_request_start --- */
    __vsf_test_timer_async_data.counter = 0;
    err = vsf_timer_channel_config(timer, 0,
                                   &(vsf_timer_channel_cfg_t){
                                       .mode = VSF_TEST_TIMER_ASYNC_MODE,
                                       .pulse = VSF_TEST_TIMER_ASYNC_PERIOD_US,
                                   });
    VSF_TEST_ASSERT_ERR_NONE(err);

    err = vsf_timer_channel_request_start(timer, 0,
                                          &(vsf_timer_channel_request_t){
                                              .length = 1,
                                              .period_buffer = &period_buf,
                                          });
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_async_data.counter >= VSF_TEST_TIMER_ASYNC_COUNT,
                        VSF_TEST_TIMER_ASYNC_PERIOD_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_async_data.counter == VSF_TEST_TIMER_ASYNC_COUNT);

    /* --- Test 3: Async stop via channel_request_stop --- */
    __vsf_test_timer_async_data.counter = 0;
    err = vsf_timer_channel_request_start(timer, 0,
                                          &(vsf_timer_channel_request_t){
                                              .length = 1,
                                              .period_buffer = &period_buf,
                                          });
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_WAIT_UNTIL(__vsf_test_timer_async_data.counter >= 3, VSF_TEST_TIMER_ASYNC_STOP_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_async_data.counter >= 3);

    err = vsf_timer_channel_request_stop(timer, 0);
    VSF_TEST_ASSERT_ERR_NONE(err);

    uint8_t count_after_stop = __vsf_test_timer_async_data.counter;
    vsf_test_delay_ms(VSF_TEST_TIMER_ASYNC_STOP_TIMEOUT_MS);
    VSF_TEST_ASSERT(__vsf_test_timer_async_data.counter == count_after_stop);

    VSF_TEST_TRACE_INFO("timer_async:pass" VSF_TRACE_CFG_LINEEND);

    vsf_timer_channel_stop(timer, 0);
    while (fsm_rt_cpl != vsf_timer_disable(timer)) {
    }
    vsf_timer_fini(timer);
}

#endif /* (VSF_TEST_TIMER_ASYNC_ENABLE == ENABLED) && (VSF_HAL_USE_TIMER == ENABLED) */
/* EOF */
