#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_AUDIO_CLASS_IMPLEMENT
#define __VSF_AUDIO_DUMMY_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/vsf_service.h"
#include "component/av/vsf_av.h"

#ifdef TEST_BUG1_IS_LE
int test_bug1_is_le_compile(void)
{
    return VSF_AUDIO_DATA_TYPE_IS_LE(VSF_AUDIO_DATA_TYPE_LES16);
}
#endif

#define MOCK_STREAM_CAP     64
#define MOCK_HALF_CAP       32

typedef struct {
    vsf_stream_t base;
    uint8_t buf[MOCK_STREAM_CAP];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
    uint32_t cap;
    bool rx_connected;
    bool tx_connected;
    uint32_t read_cnt;
    uint32_t read_bytes;
} mock_stream_t;

typedef struct {
    bool fail_next_prepare;
    bool auto_dispatch_init;
    bool returned;
    uintptr_t return_val;
    vsf_peda_evthandler_t pending_fn;
    uintptr_t pending_param;
    struct {
        uintptr_t param_slot;
        uint8_t local_buf[256];
    } frame;
    vsf_eda_t cur_eda;
    uint32_t eda_init_cnt;
    uint32_t eda_fini_cnt;
    vsf_callback_timer_t *armed_timer;
    uint32_t armed_us;
    uint32_t timer_add_cnt;
} peda_env_t;

static peda_env_t g_peda;
static bool g_catch_assert = false;
static bool g_assert_hit = false;
static jmp_buf g_assert_jmp;

void audio_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_catch_assert) {
        g_assert_hit = true;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

static void check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        abort();
    }
}

#define CHECK(cond) check_true((cond), #cond, __LINE__)

static void peda_env_reset(void)
{
    memset(&g_peda, 0, sizeof(g_peda));
    g_peda.auto_dispatch_init = true;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return &g_peda.cur_eda;
}

uintptr_t __vsf_eda_get_local(vsf_eda_t *pthis)
{
    (void)pthis;
    return (uintptr_t)g_peda.frame.local_buf;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    g_peda.returned = true;
    g_peda.return_val = return_value;
    return true;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)pthis;
    (void)priority;
    (void)feature;
    g_peda.eda_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
    g_peda.eda_fini_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_post_evt_ex(vsf_eda_t *pthis, vsf_evt_t evt, bool force)
{
    (void)force;
    if (pthis != NULL && pthis->fn.evthandler != NULL) {
        pthis->fn.evthandler(pthis, evt);
    }
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_call_eda(
    uintptr_t evthandler,
    uintptr_t param,
    size_t local_size,
    size_t local_buff_size,
    uintptr_t local_buff)
{
    (void)local_size;
    if (g_peda.fail_next_prepare) {
        g_peda.fail_next_prepare = false;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    CHECK(local_buff_size <= sizeof(g_peda.frame.local_buf));
    g_peda.pending_fn = (vsf_peda_evthandler_t)evthandler;
    g_peda.pending_param = param;
    g_peda.returned = false;
    g_peda.return_val = 0;
    g_peda.frame.param_slot = param;
    memset(g_peda.frame.local_buf, 0, sizeof(g_peda.frame.local_buf));
    if (local_buff != 0 && local_buff_size > 0) {
        memcpy(g_peda.frame.local_buf, (const void *)local_buff, local_buff_size);
    }
    if (g_peda.auto_dispatch_init && g_peda.pending_fn != NULL) {
        g_peda.pending_fn((uintptr_t)g_peda.frame.local_buf, VSF_EVT_INIT);
    }
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_call_eda_ex_prepare(
    uintptr_t func, uintptr_t param, __vsf_eda_frame_state_t state, bool is_sub_call)
{
    (void)state;
    (void)is_sub_call;
    return __vsf_call_eda(func, param, 0, 0, 0);
}

vsf_err_t __vsf_eda_call_eda_ex(
    uintptr_t func, uintptr_t param, __vsf_eda_frame_state_t state, bool is_sub_call)
{
    (void)state;
    (void)is_sub_call;
    return __vsf_call_eda(func, param, 0, 0, 0);
}

void vsf_callback_timer_init(vsf_callback_timer_t *timer)
{
    memset(timer, 0, sizeof(*timer));
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

vsf_err_t vsf_callback_timer_add(vsf_callback_timer_t *timer, vsf_systimer_tick_t tick)
{
    g_peda.armed_timer = timer;
    g_peda.armed_us = (uint32_t)tick;
    g_peda.timer_add_cnt++;
    return VSF_ERR_NONE;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

static void mock_stream_init(mock_stream_t *ms, uint32_t cap)
{
    memset(ms, 0, sizeof(*ms));
    ms->cap = cap > MOCK_STREAM_CAP ? MOCK_STREAM_CAP : cap;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->rx_connected = true;
    if (stream->rx.evthandler != NULL) {
        stream->rx.evthandler(stream, stream->rx.param, VSF_STREAM_ON_CONNECT);
    }
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->tx_connected = true;
    if (stream->tx.evthandler != NULL) {
        stream->tx.evthandler(stream, stream->tx.param, VSF_STREAM_ON_CONNECT);
    }
}

void vsf_stream_disconnect_rx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->rx_connected = false;
    stream->rx.evthandler = NULL;
    stream->rx.param = NULL;
}

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    ms->tx_connected = false;
    stream->tx.evthandler = NULL;
    stream->tx.param = NULL;
}

uint_fast32_t vsf_stream_get_buff_size(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    return ms->cap;
}

uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    return ms->count;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    if (ms->head > 0 && ms->count > 0) {
        memmove(ms->buf, ms->buf + ms->head, ms->count);
        ms->head = 0;
        ms->tail = ms->count;
    } else if (ms->count == 0) {
        ms->head = 0;
        ms->tail = 0;
    }
    *ptr = ms->buf + ms->tail;
    return ms->cap - ms->tail;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    *ptr = ms->buf + ms->head;
    return ms->count;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    if (size > ms->count) {
        size = ms->count;
    }
    if (buf != NULL && size > 0) {
        memcpy(buf, ms->buf + ms->head, size);
    }
    ms->head += (uint32_t)size;
    ms->count -= (uint32_t)size;
    if (size > 0) {
        ms->read_cnt++;
        ms->read_bytes += (uint32_t)size;
    }
    if (ms->count == 0) {
        ms->head = 0;
        ms->tail = 0;
    }
    return size;
}

static void mock_stream_deliver_in(mock_stream_t *ms)
{
    if (ms->rx_connected && ms->base.rx.evthandler != NULL) {
        ms->base.rx.evthandler(&ms->base, ms->base.rx.param, VSF_STREAM_ON_IN);
    }
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_t *ms = (mock_stream_t *)stream;
    uint32_t avail = ms->cap - ms->tail;
    if (size > avail) {
        size = avail;
    }
    if (buf != NULL && size > 0) {
        memcpy(ms->buf + ms->tail, buf, size);
    }
    ms->tail += (uint32_t)size;
    ms->count += (uint32_t)size;
    return size;
}

uint_fast32_t vsf_stream_adapter_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    (void)stream;
    (void)evt;
    vsf_stream_adapter_t *adapter = (vsf_stream_adapter_t *)param;
    uint32_t moved = 0;
    uint32_t avail_tx = vsf_stream_get_data_size(adapter->stream_tx);
    uint8_t *wbuf = NULL;
    uint32_t avail_rx = vsf_stream_get_wbuf(adapter->stream_rx, &wbuf);
    uint32_t n = avail_tx < avail_rx ? avail_tx : avail_rx;
    if (n > 0) {
        vsf_stream_read(adapter->stream_tx, wbuf, n);
        vsf_stream_write(adapter->stream_rx, NULL, n);
        moved = n;
    }
    return moved;
}

typedef enum {
    ST_IDLE = 0,
    ST_STARTING,
    ST_RUNNING,
    ST_PAUSED,
    ST_STOPPING,
} stream_fsm_t;

typedef struct {
    bool inited;
    uint32_t init_calls;
    uint32_t start_calls[2];
    uint32_t stop_calls[2];
    uint32_t ctrl_calls[2];
    uint32_t stop_with_null_stream_calls;
    stream_fsm_t st[2];
    bool cb_armed[2];
    uint32_t cb_ok_cnt[2];
    bool mute[2];
    int16_t vol_db[2];
    uint16_t vol_pct[2];
    bool async_mode;
    bool fail_next_start;
    bool fail_next_ctrl;
    bool omit_ctrl_return;
    bool misroute_idx1_to_idx0;
    bool publish_in_init;
    bool publish_omit_index;
    vk_audio_stream_t *publish_streams;
    uint8_t publish_stream_num;
    uint32_t total_stop_calls;
    uint32_t total_ctrl_calls;
    uint32_t cb_attr_hits[2];
    bool ctrl_pending[2];
    vk_av_control_type_t pending_ctrl_type[2];
    vk_av_control_value_t pending_ctrl_val[2];
    vk_audio_stream_t *pending_stream[2];
} mock_drv_state_t;

static mock_drv_state_t g_drv;

static void mock_drv_reset(void)
{
    memset(&g_drv, 0, sizeof(g_drv));
}

static const vk_audio_stream_drv_t g_mock_stream_drv;

static void __mock_audio_init_fn(uintptr_t local_ptr, vsf_evt_t evt)
{
    (void)local_ptr;
    (void)evt;
    vk_audio_dev_t *dev = (vk_audio_dev_t *)g_peda.pending_param;
    g_drv.init_calls++;
    if (g_drv.publish_in_init && dev != NULL && g_drv.publish_streams != NULL) {
        dev->stream = g_drv.publish_streams;
        dev->stream_num = g_drv.publish_stream_num;
        for (uint8_t i = 0; i < g_drv.publish_stream_num; i++) {
            dev->stream[i].dir_in1out0 = (i & 1);
            dev->stream[i].drv = &g_mock_stream_drv;
            dev->stream[i].dev = dev;
            if (!g_drv.publish_omit_index) {
                dev->stream[i].stream_index = i;
            }
        }
    }
    if (!g_drv.async_mode) {
        g_drv.inited = true;
        vsf_eda_return(VSF_ERR_NONE);
    }
}

static void __mock_audio_start_fn(uintptr_t local_ptr, vsf_evt_t evt)
{
    (void)evt;
    vsf_peda_local(vk_audio_start) *local = (vsf_peda_local(vk_audio_start) *)local_ptr;
    vk_audio_stream_t *as = local->audio_stream;
    uint8_t idx = as->stream_index;
    CHECK(idx < 2);
    g_drv.start_calls[idx]++;
    g_drv.pending_stream[idx] = as;
    g_drv.st[idx] = ST_STARTING;
    if (!g_drv.async_mode) {
        if (g_drv.fail_next_start) {
            g_drv.fail_next_start = false;
            g_drv.st[idx] = ST_IDLE;
            as->stream = NULL;
            vsf_eda_return(VSF_ERR_FAIL);
        } else {
            g_drv.st[idx] = ST_RUNNING;
            vsf_eda_return(VSF_ERR_NONE);
        }
    }
}

static void __mock_audio_stop_fn(uintptr_t local_ptr, vsf_evt_t evt)
{
    (void)evt;
    vsf_peda_local(vk_audio_stop) *local = (vsf_peda_local(vk_audio_stop) *)local_ptr;
    vk_audio_stream_t *as = local->audio_stream;
    uint8_t idx = as->stream_index;
    CHECK(idx < 2);
    uint8_t eff_idx = (g_drv.misroute_idx1_to_idx0 && idx == 1) ? 0 : idx;
    vk_audio_stream_t *eff_as = (eff_idx == idx) ? as : &as->dev->stream[eff_idx];
    g_drv.total_stop_calls++;
    g_drv.stop_calls[eff_idx]++;
    if (eff_as->stream == NULL) {
        g_drv.stop_with_null_stream_calls++;
    }
    g_drv.pending_stream[eff_idx] = eff_as;
    g_drv.cb_armed[eff_idx] = false;
    g_drv.st[eff_idx] = ST_STOPPING;
    if (!g_drv.async_mode) {
        g_drv.st[eff_idx] = ST_IDLE;
        eff_as->stream = NULL;
        vsf_eda_return(VSF_ERR_NONE);
    }
}

static void __mock_audio_ctrl_fn(uintptr_t local_ptr, vsf_evt_t evt)
{
    (void)evt;
    vsf_peda_local(vk_audio_control) *local = (vsf_peda_local(vk_audio_control) *)local_ptr;
    vk_audio_stream_t *as = local->audio_stream;
    uint8_t idx = as->stream_index;
    CHECK(idx < 2);
    uint8_t eff_idx = (g_drv.misroute_idx1_to_idx0 && idx == 1) ? 0 : idx;
    g_drv.total_ctrl_calls++;
    g_drv.ctrl_calls[eff_idx]++;
    g_drv.ctrl_pending[eff_idx] = true;
    g_drv.pending_ctrl_type[eff_idx] = local->type;
    g_drv.pending_ctrl_val[eff_idx] = local->value;
    if (g_drv.omit_ctrl_return) {
        return;
    }
    if (!g_drv.async_mode) {
        if (g_drv.fail_next_ctrl) {
            g_drv.fail_next_ctrl = false;
            g_drv.ctrl_pending[eff_idx] = false;
            vsf_eda_return(VSF_ERR_FAIL);
            return;
        }
        if (local->type == VSF_AUDIO_CTRL_MUTE) {
            g_drv.mute[eff_idx] = local->value.enable;
        } else if (local->type == VSF_AUDIO_CTRL_VOLUME_DB) {
            g_drv.vol_db[eff_idx] = local->value.sval16;
        } else if (local->type == VSF_AUDIO_CTRL_VOLUME_PERCENTAGE) {
            g_drv.vol_pct[eff_idx] = local->value.uval16;
        }
        g_drv.ctrl_pending[eff_idx] = false;
        vsf_eda_return(VSF_ERR_NONE);
    }
}

static const vk_audio_drv_t g_mock_drv = {
    .init = __mock_audio_init_fn,
};

static const vk_audio_stream_drv_t g_mock_stream_drv = {
    .control = __mock_audio_ctrl_fn,
    .start   = __mock_audio_start_fn,
    .stop    = __mock_audio_stop_fn,
};

static void setup_mock_dev(vk_audio_dev_t *dev, vk_audio_stream_t *streams, uint8_t n)
{
    memset(dev, 0, sizeof(*dev));
    memset(streams, 0, sizeof(*streams) * n);
    dev->drv = &g_mock_drv;
    dev->stream_num = n;
    dev->stream = streams;
    for (uint8_t i = 0; i < n; i++) {
        streams[i].dir_in1out0 = (i & 1);
        streams[i].drv = &g_mock_stream_drv;
        streams[i].dev = dev;
    }
}

static bool expect_assert_fired(void (*fn)(void *), void *ctx)
{
    g_catch_assert = true;
    g_assert_hit = false;
    if (setjmp(g_assert_jmp) == 0) {
        fn(ctx);
    }
    g_catch_assert = false;
    return g_assert_hit;
}

static void test_format_macros(void)
{
    CHECK(VSF_AUDIO_DATA_TYPE_IS_INT(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(!VSF_AUDIO_DATA_TYPE_IS_FLOAT(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_SIGNED(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_UNSIGNED(VSF_AUDIO_DATA_TYPE_LEU16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_BE(VSF_AUDIO_DATA_TYPE_BES16));
    CHECK(!VSF_AUDIO_DATA_TYPE_IS_BE(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES8) == 8);
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES16) == 16);
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES24) == 24);
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES32) == 32);
    printf("[PASS] test_format_macros\n");
}

static void test_normal_lifecycle(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    mock_stream_t s_play, s_cap;
    mock_stream_init(&s_play, MOCK_STREAM_CAP);
    mock_stream_init(&s_cap, MOCK_STREAM_CAP);
    setup_mock_dev(&dev, streams, 2);

    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
    CHECK(g_drv.inited);
    CHECK(streams[0].stream_index == 0);
    CHECK(streams[1].stream_index == 1);

    vk_audio_format_t fmt48 = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    CHECK(vk_audio_start(&dev, 0, &s_play.base, &fmt48) == VSF_ERR_NONE);
    CHECK(streams[0].stream == &s_play.base);
    CHECK(streams[0].format.sample_rate == 480);
    CHECK(g_drv.st[0] == ST_RUNNING);

    vk_av_control_value_t v;
    v.enable = true;
    CHECK(vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_MUTE, v) == VSF_ERR_NONE);
    CHECK(g_drv.mute[0] == true);
    v.sval16 = -256;
    CHECK(vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_VOLUME_DB, v) == VSF_ERR_NONE);
    CHECK(g_drv.vol_db[0] == -256);
    v.uval16 = 32768;
    CHECK(vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, v) == VSF_ERR_NONE);
    CHECK(g_drv.vol_pct[0] == 32768);

    CHECK(vk_audio_start(&dev, 1, &s_cap.base, &fmt48) == VSF_ERR_NONE);
    CHECK(g_drv.st[1] == ST_RUNNING);

    CHECK(vk_audio_stop(&dev, 0) == VSF_ERR_NONE);
    CHECK(g_drv.st[0] == ST_IDLE);
    CHECK(streams[0].stream == NULL);

    CHECK(vk_audio_stop(&dev, 1) == VSF_ERR_NONE);
    CHECK(g_drv.st[1] == ST_IDLE);
    CHECK(streams[1].stream == NULL);

    printf("[PASS] test_normal_lifecycle\n");
}

typedef struct {
    vk_audio_dev_t *dev;
    uint_fast8_t idx;
    vsf_stream_t *stream;
    vk_audio_format_t *fmt;
} start_args_t;

static void call_start_wrapper(void *ctx)
{
    start_args_t *a = (start_args_t *)ctx;
    (void)vk_audio_start(a->dev, a->idx, a->stream, a->fmt);
}

static void call_init_null_wrapper(void *ctx)
{
    (void)ctx;
    (void)vk_audio_init(NULL);
}

static void test_boundaries_and_reentrancy(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    mock_stream_t s_play;
    mock_stream_init(&s_play, MOCK_STREAM_CAP);
    setup_mock_dev(&dev, streams, 2);

    CHECK(expect_assert_fired(call_init_null_wrapper, NULL));
    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 441,
    };

    start_args_t a_null_stream = { &dev, 0, NULL, &fmt };
    CHECK(expect_assert_fired(call_start_wrapper, &a_null_stream));

    start_args_t a_null_fmt = { &dev, 0, &s_play.base, NULL };
    CHECK(expect_assert_fired(call_start_wrapper, &a_null_fmt));

    start_args_t a_oob = { &dev, 2, &s_play.base, &fmt };
    CHECK(expect_assert_fired(call_start_wrapper, &a_oob));

    CHECK(vk_audio_start(&dev, 0, &s_play.base, &fmt) == VSF_ERR_NONE);
    start_args_t a_dup = { &dev, 0, &s_play.base, &fmt };
    CHECK(expect_assert_fired(call_start_wrapper, &a_dup));

    CHECK(vk_audio_stop(&dev, 0) == VSF_ERR_NONE);
    printf("[PASS] test_boundaries_and_reentrancy\n");
}

static void test_bug4_start_fail_leak(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    mock_stream_t s_play;
    mock_stream_init(&s_play, MOCK_STREAM_CAP);
    setup_mock_dev(&dev, streams, 2);
    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    g_peda.fail_next_prepare = true;
    vsf_err_t err = vk_audio_start(&dev, 0, &s_play.base, &fmt);
    CHECK(err == VSF_ERR_NOT_ENOUGH_RESOURCES);
    CHECK(streams[0].stream == &s_play.base);

    start_args_t retry = { &dev, 0, &s_play.base, &fmt };
    CHECK(expect_assert_fired(call_start_wrapper, &retry));
    printf("[BUG-4 CONFIRMED] vsf_audio.c:103-108 stream pointer leaked on failed vk_audio_start\n");
}

static void test_bug5_stop_idle_unguarded(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    setup_mock_dev(&dev, streams, 2);
    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);

    CHECK(streams[0].stream == NULL);
    CHECK(vk_audio_stop(&dev, 0) == VSF_ERR_NONE);
    CHECK(g_drv.stop_calls[0] == 1);
    CHECK(g_drv.stop_with_null_stream_calls == 1);
    printf("[BUG-5 CONFIRMED] vsf_audio.c:115-123 vk_audio_stop dispatches drv->stop on idle stream (stream==NULL)\n");
}

static void test_dummy_driver_bugs(void)
{
    peda_env_reset();

    vk_audio_dummy_dev_t ddev;
    memset(&ddev, 0, sizeof(ddev));
    ddev.drv = &vk_audio_dummy_drv;
    ddev.__stream[0].stream_index = 99;

    CHECK(vk_audio_init(&ddev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);
    CHECK(ddev.__stream[0].stream_index == 99);
    printf("[BUG-6 CONFIRMED] vsf_audio.c:63-68 stream_index loop runs before drv->init populates dev->stream\n");

    CHECK(ddev.stream_num == 1);
    printf("[BUG-7 CONFIRMED] vsf_audio_dummy.c:54,76,102 VSF_AUDIO_USE_CATURE typo disables capture (stream_num==1)\n");

    ddev.__stream[0].stream_index = 0;

    vk_av_control_value_t val = { .enable = true };
    CHECK(vk_audio_control(&ddev.use_as__vk_audio_dev_t, 0, VSF_AUDIO_CTRL_MUTE, val) == VSF_ERR_NONE);
    CHECK(!g_peda.returned);
    printf("[BUG-8 CONFIRMED] vsf_audio_dummy.c:116-120 __vk_audio_dummy_playback_control omits vsf_eda_return()\n");

    mock_stream_t s_play;
    mock_stream_init(&s_play, MOCK_STREAM_CAP);
    uint8_t pcm[MOCK_HALF_CAP];
    memset(pcm, 0x5A, sizeof(pcm));
    vsf_stream_write(&s_play.base, pcm, MOCK_HALF_CAP);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &s_play.base, &fmt) == VSF_ERR_NONE);
    CHECK(g_peda.armed_timer != NULL);
    CHECK(g_peda.timer_add_cnt == 1);

    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);
    CHECK(ddev.stream[0].stream == NULL);
    CHECK(g_peda.armed_timer != NULL && g_peda.armed_timer->on_timer != NULL);
    g_peda.armed_timer->on_timer(g_peda.armed_timer);
    CHECK(!ddev.playback_ctx.is_timing);
    printf("[BUG-9 CONFIRMED] vsf_audio_dummy.c:218-221 stop clears stream without cancelling armed timer\n");
}

static void test_dummy_stop_rx_unbind(void)
{
    peda_env_reset();

    vk_audio_dummy_dev_t ddev;
    memset(&ddev, 0, sizeof(ddev));
    ddev.drv = &vk_audio_dummy_drv;
    CHECK(vk_audio_init(&ddev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);
    ddev.__stream[0].stream_index = 0;

    mock_stream_t stream_a, stream_b;
    mock_stream_init(&stream_a, MOCK_STREAM_CAP);
    mock_stream_init(&stream_b, MOCK_STREAM_CAP);

    uint8_t pcm_a[MOCK_HALF_CAP], pcm_b[MOCK_HALF_CAP];
    memset(pcm_a, 0x11, sizeof(pcm_a));
    memset(pcm_b, 0x22, sizeof(pcm_b));
    vsf_stream_write(&stream_a.base, pcm_a, MOCK_HALF_CAP);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };

    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &stream_a.base, &fmt) == VSF_ERR_NONE);
    CHECK(stream_a.rx_connected);
    CHECK(stream_a.base.rx.evthandler != NULL);
    CHECK(stream_a.read_cnt == 1);
    CHECK(stream_a.read_bytes == MOCK_HALF_CAP);
    CHECK(vsf_stream_get_data_size(&stream_a.base) == 0);
    void (*old_rx_cb)(vsf_stream_t *, void *, vsf_stream_evt_t) = stream_a.base.rx.evthandler;
    void *old_rx_param = stream_a.base.rx.param;

    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);
    CHECK(ddev.stream[0].stream == NULL);
    CHECK(!stream_a.rx_connected);
    CHECK(stream_a.base.rx.evthandler == NULL);
    CHECK(stream_a.base.rx.param == NULL);

    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &stream_b.base, &fmt) == VSF_ERR_NONE);
    CHECK(ddev.stream[0].stream == &stream_b.base);
    CHECK(stream_b.rx_connected);
    CHECK(stream_b.read_cnt == 0);
    CHECK(!ddev.playback_ctx.is_timing);

    vsf_stream_write(&stream_b.base, pcm_b, MOCK_HALF_CAP);
    CHECK(vsf_stream_get_data_size(&stream_b.base) == MOCK_HALF_CAP);

    vsf_stream_write(&stream_a.base, pcm_a, MOCK_HALF_CAP);
    mock_stream_deliver_in(&stream_a);
    old_rx_cb(&stream_a.base, old_rx_param, VSF_STREAM_ON_IN);
    CHECK(vsf_stream_get_data_size(&stream_b.base) == MOCK_HALF_CAP);
    CHECK(stream_b.read_cnt == 0);
    CHECK(stream_b.read_bytes == 0);
    CHECK(stream_a.read_cnt == 1);
    CHECK(!ddev.playback_ctx.is_timing);

    mock_stream_deliver_in(&stream_b);
    CHECK(stream_b.read_cnt == 1);
    CHECK(stream_b.read_bytes == MOCK_HALF_CAP);
    CHECK(vsf_stream_get_data_size(&stream_b.base) == 0);
    CHECK(ddev.playback_ctx.is_timing);

    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);
    CHECK(!stream_b.rx_connected);
    CHECK(stream_b.base.rx.evthandler == NULL);
    CHECK(stream_b.base.rx.param == NULL);
    printf("[PASS] test_dummy_stop_rx_unbind\n");
}

static void test_ticktock_adapters(void)
{
    peda_env_reset();

    mock_stream_t audio_buf, ticktock_buf;
    mock_stream_init(&audio_buf, MOCK_STREAM_CAP);
    mock_stream_init(&ticktock_buf, MOCK_STREAM_CAP);

    vsf_audio_ticktock_stream_adapter_t adapter = {
        VSF_STREAM_ADAPTER_INIT(&audio_buf.base, &ticktock_buf.base, MOCK_HALF_CAP, MOCK_HALF_CAP)
    };
    vsf_audio_playback_ticktock_stream_adapter_init(&adapter);
    CHECK(vsf_stream_get_data_size(&ticktock_buf.base) == MOCK_STREAM_CAP);
    vsf_audio_ticktock_stream_adapter_fini(&adapter);
    CHECK(!audio_buf.rx_connected && !ticktock_buf.tx_connected);

    mock_stream_init(&audio_buf, MOCK_STREAM_CAP);
    mock_stream_init(&ticktock_buf, MOCK_STREAM_CAP);
    uint8_t full[MOCK_STREAM_CAP];
    memset(full, 0x33, sizeof(full));
    vsf_stream_write(&ticktock_buf.base, full, MOCK_STREAM_CAP);

    vsf_audio_ticktock_stream_adapter_t cap_adapter = {
        VSF_STREAM_ADAPTER_INIT(&ticktock_buf.base, &audio_buf.base, MOCK_HALF_CAP, MOCK_HALF_CAP)
    };
    vsf_audio_capture_ticktock_stream_adapter_init(&cap_adapter);
    CHECK(vsf_stream_get_data_size(&audio_buf.base) == MOCK_STREAM_CAP);
    vsf_audio_ticktock_stream_adapter_fini(&cap_adapter);
    printf("[PASS] test_ticktock_adapters\n");
}

typedef struct {
    bool inited;
    stream_fsm_t st[2];
    bool bound[2];
    uint16_t rate[2];
    bool cb_armed[2];
    bool mute[2];
    int16_t vol_db[2];
    uint16_t vol_pct[2];
    bool ctrl_pending[2];
    vk_av_control_type_t ctrl_type[2];
    vk_av_control_value_t ctrl_val[2];
} ref_model_t;

static uint32_t xorshift32(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static void assert_model_eq(const ref_model_t *ref, const vk_audio_stream_t *streams)
{
    CHECK(ref->inited == g_drv.inited);
    for (int i = 0; i < 2; i++) {
        CHECK(ref->st[i] == g_drv.st[i]);
        CHECK(ref->bound[i] == (streams[i].stream != NULL));
        if (ref->bound[i]) {
            CHECK(ref->rate[i] == streams[i].format.sample_rate);
        }
        CHECK(ref->cb_armed[i] == g_drv.cb_armed[i]);
        CHECK(ref->mute[i] == g_drv.mute[i]);
        CHECK(ref->vol_db[i] == g_drv.vol_db[i]);
        CHECK(ref->vol_pct[i] == g_drv.vol_pct[i]);
        CHECK(ref->ctrl_pending[i] == g_drv.ctrl_pending[i]);
    }
}

static void test_randomized_diff(void)
{
    const uint32_t seeds[5] = { 0x12345678u, 0xCAFEBABEu, 0xDEADBEEFu, 0xA5A55A5Au, 0x01020304u };
    uint32_t total_steps = 0;

    for (int si = 0; si < 5; si++) {
        uint32_t rng = seeds[si];
        peda_env_reset();
        mock_drv_reset();
        g_drv.async_mode = true;

        vk_audio_dev_t dev;
        vk_audio_stream_t streams[2];
        mock_stream_t mstreams[2];
        mock_stream_init(&mstreams[0], MOCK_STREAM_CAP);
        mock_stream_init(&mstreams[1], MOCK_STREAM_CAP);
        setup_mock_dev(&dev, streams, 2);

        ref_model_t ref;
        memset(&ref, 0, sizeof(ref));

        bool init_in_flight = false;

        for (int step = 0; step < 1000; step++) {
            uint32_t op = xorshift32(&rng) % 10;
            uint8_t idx = (uint8_t)(xorshift32(&rng) & 1u);

            if (!ref.inited) {
                if (!init_in_flight) {
                    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
                    init_in_flight = true;
                } else {
                    g_drv.inited = true;
                    vsf_eda_return(VSF_ERR_NONE);
                    ref.inited = true;
                    init_in_flight = false;
                }
                assert_model_eq(&ref, streams);
                total_steps++;
                continue;
            }

            switch (op) {
            case 0:
            case 1:
                if (ref.st[idx] == ST_IDLE && !ref.bound[idx]) {
                    vk_audio_format_t fmt = {
                        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
                        .channel_num = 2,
                        .sample_rate = (xorshift32(&rng) & 1u) ? 480 : 441,
                    };
                    CHECK(vk_audio_start(&dev, idx, &mstreams[idx].base, &fmt) == VSF_ERR_NONE);
                    ref.st[idx] = ST_STARTING;
                    ref.bound[idx] = true;
                    ref.rate[idx] = fmt.sample_rate;
                }
                break;
            case 2:
                if (ref.st[idx] == ST_STARTING) {
                    bool ok = (xorshift32(&rng) % 4) != 0;
                    if (ok) {
                        g_drv.st[idx] = ST_RUNNING;
                        ref.st[idx] = ST_RUNNING;
                    } else {
                        g_drv.st[idx] = ST_IDLE;
                        streams[idx].stream = NULL;
                        ref.st[idx] = ST_IDLE;
                        ref.bound[idx] = false;
                        ref.rate[idx] = 0;
                    }
                }
                break;
            case 3:
                if (ref.st[idx] == ST_RUNNING) {
                    g_drv.st[idx] = ST_PAUSED;
                    g_drv.cb_armed[idx] = false;
                    ref.st[idx] = ST_PAUSED;
                    ref.cb_armed[idx] = false;
                }
                break;
            case 4:
                if (ref.st[idx] == ST_PAUSED) {
                    g_drv.st[idx] = ST_RUNNING;
                    ref.st[idx] = ST_RUNNING;
                }
                break;
            case 5:
                if (ref.st[idx] == ST_RUNNING || ref.st[idx] == ST_PAUSED) {
                    CHECK(vk_audio_stop(&dev, idx) == VSF_ERR_NONE);
                    ref.st[idx] = ST_STOPPING;
                    ref.cb_armed[idx] = false;
                }
                break;
            case 6:
                if (ref.st[idx] == ST_STOPPING) {
                    g_drv.st[idx] = ST_IDLE;
                    streams[idx].stream = NULL;
                    ref.st[idx] = ST_IDLE;
                    ref.bound[idx] = false;
                    ref.rate[idx] = 0;
                }
                break;
            case 7:
                if (!ref.ctrl_pending[idx]) {
                    uint32_t kind = xorshift32(&rng) % 3;
                    vk_av_control_value_t val = { 0 };
                    vk_av_control_type_t ct;
                    if (kind == 0) {
                        ct = VSF_AUDIO_CTRL_MUTE;
                        val.enable = (xorshift32(&rng) & 1u) != 0;
                    } else if (kind == 1) {
                        ct = VSF_AUDIO_CTRL_VOLUME_DB;
                        val.sval16 = (int16_t)(xorshift32(&rng) & 0x7FFFu);
                    } else {
                        ct = VSF_AUDIO_CTRL_VOLUME_PERCENTAGE;
                        val.uval16 = (uint16_t)(xorshift32(&rng) & 0xFFFFu);
                    }
                    CHECK(vk_audio_control(&dev, idx, ct, val) == VSF_ERR_NONE);
                    ref.ctrl_pending[idx] = true;
                    ref.ctrl_type[idx] = ct;
                    ref.ctrl_val[idx] = val;
                }
                break;
            case 8:
                if (ref.ctrl_pending[idx]) {
                    if (ref.ctrl_type[idx] == VSF_AUDIO_CTRL_MUTE) {
                        g_drv.mute[idx] = ref.ctrl_val[idx].enable;
                        ref.mute[idx] = ref.ctrl_val[idx].enable;
                    } else if (ref.ctrl_type[idx] == VSF_AUDIO_CTRL_VOLUME_DB) {
                        g_drv.vol_db[idx] = ref.ctrl_val[idx].sval16;
                        ref.vol_db[idx] = ref.ctrl_val[idx].sval16;
                    } else {
                        g_drv.vol_pct[idx] = ref.ctrl_val[idx].uval16;
                        ref.vol_pct[idx] = ref.ctrl_val[idx].uval16;
                    }
                    g_drv.ctrl_pending[idx] = false;
                    ref.ctrl_pending[idx] = false;
                }
                break;
            case 9:
                if (ref.st[idx] == ST_RUNNING) {
                    if (!ref.cb_armed[idx]) {
                        g_drv.cb_armed[idx] = true;
                        ref.cb_armed[idx] = true;
                    } else {
                        CHECK(streams[idx].stream != NULL);
                        g_drv.cb_armed[idx] = false;
                        g_drv.cb_ok_cnt[idx]++;
                        ref.cb_armed[idx] = false;
                    }
                }
                break;
            }
            assert_model_eq(&ref, streams);
            total_steps++;
        }
    }
    printf("[PASS] test_randomized_diff (%u steps across 5 seeds)\n", total_steps);
}

static void repro_null_dev(void)
{
    vk_av_control_value_t v = { .enable = true };
    (void)vk_audio_control(NULL, 0, VSF_AUDIO_CTRL_MUTE, v);
}

static void repro_oob_control(void)
{
    peda_env_reset();
    mock_drv_reset();
    vk_audio_dev_t dev;
    vk_audio_stream_t *streams = calloc(2, sizeof(*streams));
    CHECK(streams != NULL);
    setup_mock_dev(&dev, streams, 2);
    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
    vk_av_control_value_t v = { .enable = true };
    (void)vk_audio_control(&dev, 2, VSF_AUDIO_CTRL_MUTE, v);
    free(streams);
}

static void repro_oob_stop(void)
{
    peda_env_reset();
    mock_drv_reset();
    vk_audio_dev_t dev;
    vk_audio_stream_t *streams = calloc(2, sizeof(*streams));
    CHECK(streams != NULL);
    setup_mock_dev(&dev, streams, 2);
    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
    (void)vk_audio_stop(&dev, 2);
    free(streams);
}

static bool check_stream_indices_valid(const vk_audio_dev_t *dev)
{
    if (dev == NULL || dev->stream == NULL || dev->stream_num == 0) {
        return false;
    }
    for (uint8_t i = 0; i < dev->stream_num; i++) {
        if (dev->stream[i].stream_index != i) {
            return false;
        }
    }
    return true;
}

static bool fire_mock_stream_cb(vk_audio_dev_t *dev, uint8_t expected_idx)
{
    vk_audio_stream_t *as = &dev->stream[expected_idx];
    uint8_t pub_idx = as->stream_index;
    if (pub_idx != expected_idx || pub_idx >= 2) {
        return false;
    }
    g_drv.cb_attr_hits[pub_idx]++;
    return true;
}

static void test_per_index_isolation(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    mock_stream_t s_play, s_cap;
    mock_stream_init(&s_play, MOCK_STREAM_CAP);
    mock_stream_init(&s_cap, MOCK_STREAM_CAP);
    setup_mock_dev(&dev, streams, 2);

    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);

    vk_audio_format_t fmt_play = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    vk_audio_format_t fmt_cap = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 1,
        .sample_rate = 441,
    };

    CHECK(vk_audio_start(&dev, 0, &s_play.base, &fmt_play) == VSF_ERR_NONE);
    CHECK(vk_audio_start(&dev, 1, &s_cap.base, &fmt_cap) == VSF_ERR_NONE);
    CHECK(g_drv.st[0] == ST_RUNNING && g_drv.st[1] == ST_RUNNING);
    CHECK(streams[0].stream == &s_play.base && streams[1].stream == &s_cap.base);
    CHECK(streams[0].format.sample_rate == 480 && streams[1].format.sample_rate == 441);

    vk_av_control_value_t v;
    v.enable = true;
    CHECK(vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_MUTE, v) == VSF_ERR_NONE);
    v.sval16 = -256;
    CHECK(vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_VOLUME_DB, v) == VSF_ERR_NONE);
    v.uval16 = 32768;
    CHECK(vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, v) == VSF_ERR_NONE);
    CHECK(g_drv.ctrl_calls[0] == 3 && g_drv.ctrl_calls[1] == 0);
    CHECK(g_drv.mute[0] == true && g_drv.vol_db[0] == -256 && g_drv.vol_pct[0] == 32768);
    CHECK(g_drv.mute[1] == false && g_drv.vol_db[1] == 0 && g_drv.vol_pct[1] == 0);

    v.enable = true;
    CHECK(vk_audio_control(&dev, 1, VSF_AUDIO_CTRL_MUTE, v) == VSF_ERR_NONE);
    v.sval16 = -128;
    CHECK(vk_audio_control(&dev, 1, VSF_AUDIO_CTRL_VOLUME_DB, v) == VSF_ERR_NONE);
    v.uval16 = 16384;
    CHECK(vk_audio_control(&dev, 1, VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, v) == VSF_ERR_NONE);
    CHECK(g_drv.ctrl_calls[0] == 3 && g_drv.ctrl_calls[1] == 3);
    CHECK(g_drv.mute[0] == true && g_drv.vol_db[0] == -256 && g_drv.vol_pct[0] == 32768);
    CHECK(g_drv.mute[1] == true && g_drv.vol_db[1] == -128 && g_drv.vol_pct[1] == 16384);

    CHECK(vk_audio_stop(&dev, 0) == VSF_ERR_NONE);
    CHECK(g_drv.st[0] == ST_IDLE && streams[0].stream == NULL);
    CHECK(g_drv.st[1] == ST_RUNNING && streams[1].stream == &s_cap.base);
    CHECK(streams[1].format.sample_rate == 441);
    CHECK(g_drv.mute[1] == true && g_drv.vol_db[1] == -128 && g_drv.vol_pct[1] == 16384);
    CHECK(g_drv.stop_calls[0] == 1 && g_drv.stop_calls[1] == 0);

    CHECK(vk_audio_stop(&dev, 1) == VSF_ERR_NONE);
    CHECK(g_drv.st[1] == ST_IDLE && streams[1].stream == NULL);
    CHECK(g_drv.stop_calls[1] == 1);

    CHECK(vk_audio_start(&dev, 0, &s_play.base, &fmt_play) == VSF_ERR_NONE);
    CHECK(vk_audio_start(&dev, 1, &s_cap.base, &fmt_cap) == VSF_ERR_NONE);
    uint32_t ctrl_before = g_drv.total_ctrl_calls;
    uint32_t stop_before = g_drv.total_stop_calls;
    g_drv.misroute_idx1_to_idx0 = true;

    v.sval16 = -512;
    CHECK(vk_audio_control(&dev, 1, VSF_AUDIO_CTRL_VOLUME_DB, v) == VSF_ERR_NONE);
    CHECK(g_drv.total_ctrl_calls == ctrl_before + 1);
    CHECK(g_drv.vol_db[0] == -512 && g_drv.vol_db[1] == -128);

    CHECK(vk_audio_stop(&dev, 1) == VSF_ERR_NONE);
    CHECK(g_drv.total_stop_calls == stop_before + 1);
    CHECK(g_drv.st[0] == ST_IDLE && g_drv.st[1] == ST_RUNNING);

    g_drv.misroute_idx1_to_idx0 = false;
    CHECK(vk_audio_stop(&dev, 1) == VSF_ERR_NONE);
    printf("[PASS] test_per_index_isolation\n");
}

static void test_init_published_stream_table(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    mock_stream_t s0, s1;
    mock_stream_init(&s0, MOCK_STREAM_CAP);
    mock_stream_init(&s1, MOCK_STREAM_CAP);
    setup_mock_dev(&dev, streams, 2);
    streams[0].stream_index = 77;
    streams[1].stream_index = 88;

    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
    CHECK(check_stream_indices_valid(&dev));
    CHECK(fire_mock_stream_cb(&dev, 0) && fire_mock_stream_cb(&dev, 1));
    CHECK(g_drv.cb_attr_hits[0] == 1 && g_drv.cb_attr_hits[1] == 1);

    peda_env_reset();
    mock_drv_reset();
    memset(&dev, 0, sizeof(dev));
    memset(streams, 0, sizeof(streams));
    dev.drv = &g_mock_drv;
    streams[0].stream_index = 91;
    streams[1].stream_index = 92;
    g_drv.publish_in_init = true;
    g_drv.publish_omit_index = false;
    g_drv.publish_streams = streams;
    g_drv.publish_stream_num = 2;

    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
    CHECK(check_stream_indices_valid(&dev));
    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    CHECK(vk_audio_start(&dev, 0, &s0.base, &fmt) == VSF_ERR_NONE);
    CHECK(vk_audio_start(&dev, 1, &s1.base, &fmt) == VSF_ERR_NONE);
    CHECK(fire_mock_stream_cb(&dev, 0) && fire_mock_stream_cb(&dev, 1));
    CHECK(g_drv.cb_attr_hits[0] == 1 && g_drv.cb_attr_hits[1] == 1);
    CHECK(vk_audio_stop(&dev, 0) == VSF_ERR_NONE);
    CHECK(vk_audio_stop(&dev, 1) == VSF_ERR_NONE);

    peda_env_reset();
    mock_drv_reset();
    memset(&dev, 0, sizeof(dev));
    memset(streams, 0, sizeof(streams));
    dev.drv = &g_mock_drv;
    streams[0].stream_index = 99;
    streams[1].stream_index = 98;
    g_drv.publish_in_init = true;
    g_drv.publish_omit_index = true;
    g_drv.publish_streams = streams;
    g_drv.publish_stream_num = 2;

    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);
    CHECK(dev.stream == streams && dev.stream_num == 2);
    CHECK(!check_stream_indices_valid(&dev));
    CHECK(!fire_mock_stream_cb(&dev, 0));
    CHECK(!fire_mock_stream_cb(&dev, 1));
    printf("[PASS] test_init_published_stream_table\n");
}

static void test_control_submit_vs_completion(void)
{
    peda_env_reset();
    mock_drv_reset();

    vk_audio_dev_t dev;
    vk_audio_stream_t streams[2];
    setup_mock_dev(&dev, streams, 2);
    CHECK(vk_audio_init(&dev) == VSF_ERR_NONE);

    vk_av_control_value_t v_on = { .enable = true };
    vk_av_control_value_t v_off = { .enable = false };

    vsf_err_t submit_err = vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_MUTE, v_on);
    CHECK(submit_err == VSF_ERR_NONE);
    CHECK(g_peda.returned && (vsf_err_t)g_peda.return_val == VSF_ERR_NONE);
    CHECK(!g_drv.ctrl_pending[0] && g_drv.mute[0] == true);

    g_drv.fail_next_ctrl = true;
    submit_err = vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_MUTE, v_off);
    CHECK(submit_err == VSF_ERR_NONE);
    CHECK(g_peda.returned && (vsf_err_t)g_peda.return_val == VSF_ERR_FAIL);
    CHECK(!g_drv.ctrl_pending[0] && g_drv.mute[0] == true);

    g_peda.fail_next_prepare = true;
    g_peda.returned = false;
    submit_err = vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_MUTE, v_off);
    CHECK(submit_err == VSF_ERR_NOT_ENOUGH_RESOURCES);
    CHECK(!g_peda.returned);
    CHECK(!g_drv.ctrl_pending[0] && g_drv.mute[0] == true);

    g_drv.omit_ctrl_return = true;
    submit_err = vk_audio_control(&dev, 0, VSF_AUDIO_CTRL_MUTE, v_off);
    CHECK(submit_err == VSF_ERR_NONE);
    CHECK(!g_peda.returned);
    CHECK(g_drv.ctrl_pending[0]);
    CHECK(g_drv.mute[0] == true);

    printf("[PASS] test_control_submit_vs_completion\n");
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "--repro-null-dev") == 0) {
            repro_null_dev();
            return 0;
        }
        if (strcmp(argv[1], "--repro-oob-control") == 0) {
            repro_oob_control();
            return 0;
        }
        if (strcmp(argv[1], "--repro-oob-stop") == 0) {
            repro_oob_stop();
            return 0;
        }
    }

    test_format_macros();
    test_normal_lifecycle();
    test_per_index_isolation();
    test_init_published_stream_table();
    test_control_submit_vs_completion();
    test_boundaries_and_reentrancy();
    test_bug4_start_fail_leak();
    test_bug5_stop_idle_unguarded();
    test_dummy_driver_bugs();
    test_dummy_stop_rx_unbind();
    test_ticktock_adapters();
    test_randomized_diff();
    printf("ALL AUDIO DIFF TESTS PASSED\n");
    return 0;
}
