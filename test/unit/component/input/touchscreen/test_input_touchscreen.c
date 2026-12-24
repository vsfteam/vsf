#include "component/input/vsf_input.h"
#include "component/test/vsf_test/vsf_test.h"

#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void input_ts_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "INPUT_TS ASSERT FAIL %s:%d: %s\n", file, line, expr);
    abort();
}

static struct {
    uint32_t calls;
    vk_input_type_t last_type;
    uint8_t last_id;
    bool last_down;
    uint16_t last_pressure;
    uint16_t last_x;
    uint16_t last_y;
    bool last_xy_valid;
} g_ts_obs;

static void on_ts_notifier(vk_input_notifier_t *notifier, vk_input_type_t type, vk_input_evt_t *evt)
{
    (void)notifier;
    g_ts_obs.calls++;
    g_ts_obs.last_type = type;
    if (type == VSF_INPUT_TYPE_TOUCHSCREEN) {
        vk_touchscreen_evt_t *ts_evt = (vk_touchscreen_evt_t *)evt;
        g_ts_obs.last_id = vsf_input_touchscreen_get_id(ts_evt);
        g_ts_obs.last_down = vsf_input_touchscreen_is_down(ts_evt);
        g_ts_obs.last_pressure = vsf_input_touchscreen_get_pressure(ts_evt);
        g_ts_obs.last_x = vsf_input_touchscreen_get_x(ts_evt);
        g_ts_obs.last_y = vsf_input_touchscreen_get_y(ts_evt);
        g_ts_obs.last_xy_valid = vsf_input_touchscreen_is_xy_valid(ts_evt);
    }
}

static void verify_pack_i16_case(vsf_test_ctx_t *ctx, uint8_t id, bool is_down,
                                 uint16_t pressure, int16_t x, int16_t y, bool xy_valid)
{
    vk_touchscreen_evt_t evt;
    memset(&evt, 0, sizeof(evt));
    vsf_input_touchscreen_set(&evt, id, is_down, pressure, (uint16_t)x, (uint16_t)y, xy_valid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_id(&evt), id);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&evt), is_down);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_pressure(&evt), pressure);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int16_t)vsf_input_touchscreen_get_x(&evt), x);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int16_t)vsf_input_touchscreen_get_y(&evt), y);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_xy_valid(&evt), xy_valid);

    /* Direct signed int16_t arguments (without explicit uint16_t cast) must also neither UB nor clobber high bits. */
    memset(&evt, 0, sizeof(evt));
    vsf_input_touchscreen_set(&evt, id, is_down, pressure, x, y, xy_valid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_id(&evt), id);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&evt), is_down);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_pressure(&evt), pressure);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int16_t)vsf_input_touchscreen_get_x(&evt), x);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int16_t)vsf_input_touchscreen_get_y(&evt), y);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_xy_valid(&evt), xy_valid);
}

static void run_case_bitpack_and_sign_ub(vsf_test_ctx_t *ctx)
{
    verify_pack_i16_case(ctx, 0u, true, 120u, -40, -25, true);
    verify_pack_i16_case(ctx, 1u, false, 0u, INT16_MIN, INT16_MIN, false);
    verify_pack_i16_case(ctx, 255u, true, 65535u, -1, -1, true);
    verify_pack_i16_case(ctx, 3u, true, 512u, 0, 0, true);
    verify_pack_i16_case(ctx, 4u, false, 0u, 32767, 32767, true);

    static const uint16_t u16_edges[] = { 0u, 32767u, 32768u, 65535u };
    for (size_t i = 0u; i < dimof(u16_edges); i++) {
        for (size_t j = 0u; j < dimof(u16_edges); j++) {
            vk_touchscreen_evt_t evt;
            memset(&evt, 0, sizeof(evt));
            vsf_input_touchscreen_set(&evt, (uint8_t)(i + 1u), ((j & 1u) != 0u),
                                      (uint16_t)(0xA500u + j), u16_edges[i], u16_edges[j]);
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_id(&evt), (uint8_t)(i + 1u));
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&evt), ((j & 1u) != 0u));
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_pressure(&evt), (uint16_t)(0xA500u + j));
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_x(&evt), u16_edges[i]);
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_y(&evt), u16_edges[j]);
            VSF_TEST_ASSERT_CTX(ctx, vsf_input_touchscreen_is_xy_valid(&evt));
        }
    }
}

static void run_case_input_notifier_dispatch(vsf_test_ctx_t *ctx)
{
    memset(&g_ts_obs, 0, sizeof(g_ts_obs));
    vk_input_notifier_t notifier = {
        .on_evt = on_ts_notifier,
        .mask = (1u << VSF_INPUT_TYPE_TOUCHSCREEN),
    };
    vk_input_notifier_register(&notifier);

    vk_touchscreen_evt_t evt = { 0 };
    evt.info.width = 240u;
    evt.info.height = 160u;

    vsf_input_touchscreen_set(&evt, 2u, true, 777u, (uint16_t)-40, (uint16_t)-25, true);
    vsf_input_on_evt(VSF_INPUT_TYPE_TOUCHSCREEN, &evt.use_as__vk_input_evt_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.calls, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.last_id, 2u);
    VSF_TEST_ASSERT_CTX(ctx, g_ts_obs.last_down);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.last_pressure, 777u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int16_t)g_ts_obs.last_x, -40);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (int16_t)g_ts_obs.last_y, -25);
    VSF_TEST_ASSERT_CTX(ctx, g_ts_obs.last_xy_valid);

    vsf_input_touchscreen_set(&evt, 7u, false, 0u, 32768u, 65535u, false);
    vsf_input_on_evt(VSF_INPUT_TYPE_TOUCHSCREEN, &evt.use_as__vk_input_evt_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.calls, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.last_id, 7u);
    VSF_TEST_ASSERT_CTX(ctx, !g_ts_obs.last_down);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.last_pressure, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.last_x, 32768u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_ts_obs.last_y, 65535u);
    VSF_TEST_ASSERT_CTX(ctx, !g_ts_obs.last_xy_valid);

    vk_input_notifier_unregister(&notifier);
}

static void __test_input_ts_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    if (case_idx == 0u) {
        run_case_bitpack_and_sign_ub(ctx);
    } else if (case_idx == 1u) {
        run_case_input_notifier_dispatch(ctx);
    } else {
        VSF_TEST_ASSERT_CTX(ctx, false);
    }
}

const vsf_test_suite_t vsf_test_input_touchscreen = {
    .name          = "input.unit.touchscreen",
    .tags          = "unit,input,touchscreen",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_input_ts_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_input_touchscreen);
