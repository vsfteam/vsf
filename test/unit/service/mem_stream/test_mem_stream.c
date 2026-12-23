#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_MEM_STREAM_CLASS_IMPLEMENT

#include "service/simple_stream/vsf_simple_stream.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

describe_mem_stream(s_race_ms, 8)

typedef enum race_hook_mode_t {
    RACE_HOOK_NONE = 0,
    RACE_HOOK_INJECT_WRITE_ON_SECOND_ENTER,
    RACE_HOOK_INJECT_DRAIN_ON_FIRST_LEAVE,
} race_hook_mode_t;

static race_hook_mode_t s_hook_mode = RACE_HOOK_NONE;
static uint32_t s_enter_count = 0u;
static uint32_t s_leave_count = 0u;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    s_enter_count++;
    if ((s_hook_mode == RACE_HOOK_INJECT_WRITE_ON_SECOND_ENTER) && (s_enter_count == 2u)) {
        s_hook_mode = RACE_HOOK_NONE;
        const uint8_t extra[2] = { 'X', 'Y' };
        vsf_stream_write(&s_race_ms.use_as__vsf_stream_t, (uint8_t *)extra, sizeof(extra));
    }
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    s_leave_count++;
    if ((s_hook_mode == RACE_HOOK_INJECT_DRAIN_ON_FIRST_LEAVE) && (s_leave_count == 1u)) {
        s_hook_mode = RACE_HOOK_NONE;
        uint8_t drain[4] = { 0 };
        vsf_stream_read(&s_race_ms.use_as__vsf_stream_t, drain, sizeof(drain));
    }
    return state;
}

static void __init_race_stream(void)
{
    s_hook_mode = RACE_HOOK_NONE;
    s_enter_count = 0u;
    s_leave_count = 0u;
    s_race_ms.align = 1u;
    VSF_STREAM_INIT(&s_race_ms);
    VSF_STREAM_CONNECT_TX(&s_race_ms);
    VSF_STREAM_CONNECT_RX(&s_race_ms);
}

static void __test_mem_stream_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0: {
        /* Regression for task-1722: read must check current data_size (not stale snapshot) before resetting rpos/wpos. */
        __init_race_stream();
        const uint8_t init_data[4] = { 'A', 'B', 'C', 'D' };
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_WRITE(&s_race_ms, (uint8_t *)init_data, 4u), 4u);

        s_enter_count = 0u;
        s_hook_mode = RACE_HOOK_INJECT_WRITE_ON_SECOND_ENTER;
        uint8_t out1[4] = { 0 };
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_READ(&s_race_ms, out1, 4u), 4u);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, out1, init_data, 4u);

        /* Concurrently written "XY" must remain intact and NOT be replaced by stale "AB". */
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_GET_DATA_SIZE(&s_race_ms), 2u);
        uint8_t out2[2] = { 0 };
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_READ(&s_race_ms, out2, 2u), 2u);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, out2, ((const uint8_t[]){ 'X', 'Y' }), 2u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_GET_DATA_SIZE(&s_race_ms), 0u);
        break;
    }
    case 1: {
        /* Regression for task-1730: get_wbuf must read wpos and set is_writing inside the same critical section. */
        __init_race_stream();
        const uint8_t init_data[4] = { '1', '2', '3', '4' };
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_WRITE(&s_race_ms, (uint8_t *)init_data, 4u), 4u);

        s_leave_count = 0u;
        s_hook_mode = RACE_HOOK_INJECT_DRAIN_ON_FIRST_LEAVE;
        uint8_t *wptr = NULL;
        uint_fast32_t wlen = VSF_STREAM_GET_WBUF(&s_race_ms, &wptr);
        VSF_TEST_ASSERT_CTX(ctx, (wptr != NULL) && (wlen == 4u));
        /* The concurrent drain saw is_writing=true, so wpos stayed at 4 (matching wptr). */
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_race_ms.wpos, 4u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_race_ms.data_size, 0u);

        wptr[0] = 'Z';
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_WRITE(&s_race_ms, wptr, 1u), 1u);
        uint8_t ch = 0u;
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_STREAM_READ(&s_race_ms, &ch, 1u), 1u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ch, 'Z');
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_race_ms.rpos, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_race_ms.wpos, 0u);
        break;
    }
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_mem_stream = {
    .name          = "service.unit.mem_stream",
    .tags          = "unit,service,mem_stream",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_mem_stream_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_mem_stream);
