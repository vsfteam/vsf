/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_AUDIO_CLASS_IMPLEMENT
#define __VSF_AUDIO_DUMMY_CLASS_IMPLEMENT
#define __VSF_AUDIO_I2S_CLASS_INHERIT__
#define __VSF_WAV_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "component/av/audio/driver/i2s/vsf_audio_i2s.h"

/*============================ TYPES =========================================*/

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
    uint32_t timer_remove_cnt;
} peda_env_t;

typedef struct {
    bool inited;
    bool tx_inited;
    bool tx_started;
    bool rx_inited;
    bool rx_started;
    uint32_t init_cnt;
    uint32_t tx_init_cnt;
    uint32_t tx_start_cnt;
    uint32_t tx_fini_cnt;
    uint32_t rx_init_cnt;
    uint32_t rx_start_cnt;
    uint32_t rx_fini_cnt;
    vsf_i2s_cfg_t tx_cfg;
    vsf_i2s_cfg_t rx_cfg;
} mock_i2s_hw_t;

/*============================ LOCAL VARIABLES ===============================*/

static peda_env_t __g_peda;
static mock_i2s_hw_t __g_i2s_hw;
static bool __g_catch_assert = false;
static bool __g_assert_hit = false;
static jmp_buf __g_assert_jmp;

/*============================ IMPLEMENTATION ================================*/

void vsf_audio_unit_assert_fail(const char *expr, const char *file, int line)
{
    if (__g_catch_assert) {
        __g_assert_hit = true;
        longjmp(__g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        _Exit(1);
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

static bool __expect_assert_fired(void (*fn)(void *), void *ctx)
{
    __g_catch_assert = true;
    __g_assert_hit = false;
    if (setjmp(__g_assert_jmp) == 0) {
        fn(ctx);
    }
    __g_catch_assert = false;
    return __g_assert_hit;
}

static void __peda_env_reset(void)
{
    memset(&__g_peda, 0, sizeof(__g_peda));
    memset(&__g_i2s_hw, 0, sizeof(__g_i2s_hw));
    __g_peda.auto_dispatch_init = true;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return &__g_peda.cur_eda;
}

uintptr_t __vsf_eda_get_local(vsf_eda_t *pthis)
{
    (void)pthis;
    return (uintptr_t)__g_peda.frame.local_buf;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    __g_peda.returned = true;
    __g_peda.return_val = return_value;
    return true;
}

uintptr_t vsf_eda_get_return_value(void)
{
    return __g_peda.return_val;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __g_peda.eda_init_cnt++;
    if ((pthis != NULL) && (pthis->fn.evthandler != NULL)) {
        pthis->fn.evthandler(pthis, VSF_EVT_INIT);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
    __g_peda.eda_fini_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_post_evt_ex(vsf_eda_t *pthis, vsf_evt_t evt, bool force)
{
    (void)force;
    if ((pthis != NULL) && (pthis->fn.evthandler != NULL)) {
        pthis->fn.evthandler(pthis, evt);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    return __vsf_eda_post_evt_ex(pthis, evt, false);
}

vsf_err_t __vsf_call_eda(uintptr_t evthandler, uintptr_t param, size_t local_size,
                         size_t local_buff_size, uintptr_t local_buff)
{
    (void)local_size;
    if (__g_peda.fail_next_prepare) {
        __g_peda.fail_next_prepare = false;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    CHECK(local_buff_size <= sizeof(__g_peda.frame.local_buf));
    __g_peda.pending_fn = (vsf_peda_evthandler_t)evthandler;
    __g_peda.pending_param = param;
    __g_peda.returned = false;
    __g_peda.return_val = 0;
    __g_peda.frame.param_slot = param;
    memset(__g_peda.frame.local_buf, 0, sizeof(__g_peda.frame.local_buf));
    if ((local_buff != 0) && (local_buff_size > 0)) {
        memcpy(__g_peda.frame.local_buf, (const void *)local_buff, local_buff_size);
    }
    if (__g_peda.auto_dispatch_init && (__g_peda.pending_fn != NULL)) {
        __g_peda.pending_fn((uintptr_t)__g_peda.frame.local_buf, VSF_EVT_INIT);
    }
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_call_eda_ex_prepare(uintptr_t func, uintptr_t param,
                                        __vsf_eda_frame_state_t state, bool is_sub_call)
{
    (void)state;
    (void)is_sub_call;
    return __vsf_call_eda(func, param, 0, 0, 0);
}

vsf_err_t __vsf_eda_call_eda_ex(uintptr_t func, uintptr_t param,
                                __vsf_eda_frame_state_t state, bool is_sub_call)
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

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)(time_ms * 1000u);
}

vsf_err_t vsf_callback_timer_add(vsf_callback_timer_t *timer, vsf_systimer_tick_t tick)
{
    __g_peda.armed_timer = timer;
    __g_peda.armed_us = (uint32_t)tick;
    __g_peda.timer_add_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_callback_timer_remove(vsf_callback_timer_t *timer)
{
    if (__g_peda.armed_timer == timer) {
        __g_peda.armed_timer = NULL;
        __g_peda.armed_us = 0;
    }
    __g_peda.timer_remove_cnt++;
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

vsf_err_t vsf_i2s_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    CHECK(i2s_ptr != NULL);
    (void)cfg_ptr;
    __g_i2s_hw.inited = true;
    __g_i2s_hw.init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_tx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    CHECK((i2s_ptr != NULL) && (cfg_ptr != NULL));
    __g_i2s_hw.tx_cfg = *cfg_ptr;
    __g_i2s_hw.tx_inited = true;
    __g_i2s_hw.tx_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_tx_start(vsf_i2s_t *i2s_ptr)
{
    CHECK((i2s_ptr != NULL) && __g_i2s_hw.tx_inited);
    __g_i2s_hw.tx_started = true;
    __g_i2s_hw.tx_start_cnt++;
    return VSF_ERR_NONE;
}

void vsf_i2s_tx_fini(vsf_i2s_t *i2s_ptr)
{
    CHECK(i2s_ptr != NULL);
    __g_i2s_hw.tx_started = false;
    __g_i2s_hw.tx_inited = false;
    __g_i2s_hw.tx_cfg.isr.handler_fn = NULL;
    __g_i2s_hw.tx_fini_cnt++;
}

vsf_err_t vsf_i2s_rx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    CHECK((i2s_ptr != NULL) && (cfg_ptr != NULL));
    __g_i2s_hw.rx_cfg = *cfg_ptr;
    __g_i2s_hw.rx_inited = true;
    __g_i2s_hw.rx_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_rx_start(vsf_i2s_t *i2s_ptr)
{
    CHECK((i2s_ptr != NULL) && __g_i2s_hw.rx_inited);
    __g_i2s_hw.rx_started = true;
    __g_i2s_hw.rx_start_cnt++;
    return VSF_ERR_NONE;
}

void vsf_i2s_rx_fini(vsf_i2s_t *i2s_ptr)
{
    CHECK(i2s_ptr != NULL);
    __g_i2s_hw.rx_started = false;
    __g_i2s_hw.rx_inited = false;
    __g_i2s_hw.rx_cfg.isr.handler_fn = NULL;
    __g_i2s_hw.rx_fini_cnt++;
}

/*============================ UNIT TESTS ====================================*/

static void __test_format_macros_and_is_le(void)
{
    CHECK(VSF_AUDIO_DATA_TYPE_IS_INT(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(!VSF_AUDIO_DATA_TYPE_IS_FLOAT(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_SIGNED(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_UNSIGNED(VSF_AUDIO_DATA_TYPE_LEU16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_LE(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(!VSF_AUDIO_DATA_TYPE_IS_LE(VSF_AUDIO_DATA_TYPE_BES16));
    CHECK(VSF_AUDIO_DATA_TYPE_IS_BE(VSF_AUDIO_DATA_TYPE_BES16));
    CHECK(!VSF_AUDIO_DATA_TYPE_IS_BE(VSF_AUDIO_DATA_TYPE_LES16));
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES8) == 8);
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES16) == 16);
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES24) == 24);
    CHECK(VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES32) == 32);
    printf("[PASS] format_macros_and_is_le\n");
}

typedef struct {
    vk_audio_dev_t *dev;
    uint_fast8_t idx;
} dev_idx_args_t;

static void __call_control_oob(void *ctx)
{
    dev_idx_args_t *a = ctx;
    vk_av_control_value_t v = { .uval16 = 0 };
    (void)vk_audio_control(a->dev, a->idx, VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, v);
}

static void __call_stop_oob_or_idle(void *ctx)
{
    dev_idx_args_t *a = ctx;
    (void)vk_audio_stop(a->dev, a->idx);
}

static void __test_core_bounds_rollback_and_idle_stop_assert(void)
{
    __peda_env_reset();

    vk_audio_dummy_dev_t ddev = { .drv = &vk_audio_dummy_drv };
    CHECK(vk_audio_init(&ddev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);
    CHECK(ddev.stream_num == 2);

    dev_idx_args_t null_dev = { NULL, 0 };
    CHECK(__expect_assert_fired(__call_control_oob, &null_dev));
    CHECK(__expect_assert_fired(__call_stop_oob_or_idle, &null_dev));

    dev_idx_args_t oob = { &ddev.use_as__vk_audio_dev_t, 2 };
    CHECK(__expect_assert_fired(__call_control_oob, &oob));
    CHECK(__expect_assert_fired(__call_stop_oob_or_idle, &oob));

    dev_idx_args_t idle_stop = { &ddev.use_as__vk_audio_dev_t, 0 };
    CHECK(__expect_assert_fired(__call_stop_oob_or_idle, &idle_stop));

    uint8_t sbuf[64];
    vsf_mem_stream_t ms = {
        .op = &vsf_mem_stream_op,
        .buffer = sbuf,
        .size = sizeof(sbuf),
    };
    vsf_stream_init(&ms.use_as__vsf_stream_t);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };

    __g_peda.fail_next_prepare = true;
    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &ms.use_as__vsf_stream_t, &fmt) ==
          VSF_ERR_NOT_ENOUGH_RESOURCES);
    CHECK(ddev.stream[0].stream == NULL);

    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &ms.use_as__vsf_stream_t, &fmt) == VSF_ERR_NONE);
    CHECK(ddev.stream[0].stream == &ms.use_as__vsf_stream_t);
    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);
    CHECK(ddev.stream[0].stream == NULL);

    printf("[PASS] core_bounds_rollback_and_idle_stop_assert\n");
}

static void __test_ticktock_ring_wrap_zerofill_and_fini(void)
{
    __peda_env_reset();

    uint8_t tx_mem[64];
    uint8_t rx_mem[64];
    vsf_mem_stream_t audio_tx = { .op = &vsf_mem_stream_op, .buffer = tx_mem, .size = sizeof(tx_mem) };
    vsf_mem_stream_t tick_rx = { .op = &vsf_mem_stream_op, .buffer = rx_mem, .size = sizeof(rx_mem) };
    vsf_stream_init(&audio_tx.use_as__vsf_stream_t);
    vsf_stream_init(&tick_rx.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&audio_tx.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&tick_rx.use_as__vsf_stream_t);

    vsf_audio_ticktock_stream_adapter_t adapter = {
        VSF_STREAM_ADAPTER_INIT(&audio_tx.use_as__vsf_stream_t, &tick_rx.use_as__vsf_stream_t, 4, 4)
    };
    vsf_audio_playback_ticktock_stream_adapter_init(&adapter);

    uint8_t burst[20];
    memset(burst, 0x77, sizeof(burst));
    CHECK(vsf_stream_write(&audio_tx.use_as__vsf_stream_t, burst, sizeof(burst)) == sizeof(burst));
    CHECK(vsf_stream_get_data_size(&tick_rx.use_as__vsf_stream_t) == 64);

    uint8_t sink[32];
    CHECK(vsf_stream_read(&tick_rx.use_as__vsf_stream_t, sink, 20) == 20);
    CHECK(vsf_stream_write(&audio_tx.use_as__vsf_stream_t, burst, 8) == 8);
    CHECK(vsf_stream_read(&tick_rx.use_as__vsf_stream_t, sink, 32) == 32);
    CHECK(vsf_stream_get_data_size(&tick_rx.use_as__vsf_stream_t) == 64);

    vsf_audio_ticktock_stream_adapter_fini(&adapter);
    CHECK(tick_rx.use_as__vsf_stream_t.tx.evthandler == NULL);
    CHECK(tick_rx.use_as__vsf_stream_t.tx.param == NULL);
    CHECK(audio_tx.use_as__vsf_stream_t.rx.evthandler == NULL);
    CHECK(audio_tx.use_as__vsf_stream_t.rx.param == NULL);
    CHECK(__g_peda.eda_fini_cnt == 1);

    printf("[PASS] ticktock_ring_wrap_zerofill_and_fini\n");
}

static void __test_dummy_rearm_stop_unbind_and_capture(void)
{
    __peda_env_reset();

    vk_audio_dummy_dev_t ddev = { .drv = &vk_audio_dummy_drv };
    CHECK(vk_audio_init(&ddev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);

    vk_av_control_value_t ctrl_val = { .enable = true };
    CHECK(vk_audio_control(&ddev.use_as__vk_audio_dev_t, 0, VSF_AUDIO_CTRL_MUTE, ctrl_val) == VSF_ERR_NONE);
    CHECK(__g_peda.returned && ((vsf_err_t)__g_peda.return_val == VSF_ERR_NOT_SUPPORT));

    uint8_t buf_a[64], buf_b[64], buf_cap[192];
    vsf_mem_stream_t sa = { .op = &vsf_mem_stream_op, .buffer = buf_a, .size = sizeof(buf_a) };
    vsf_mem_stream_t sb = { .op = &vsf_mem_stream_op, .buffer = buf_b, .size = sizeof(buf_b) };
    vsf_mem_stream_t scap = { .op = &vsf_mem_stream_op, .buffer = buf_cap, .size = sizeof(buf_cap) };
    vsf_stream_init(&sa.use_as__vsf_stream_t);
    vsf_stream_init(&sb.use_as__vsf_stream_t);
    vsf_stream_init(&scap.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&sa.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&sb.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&scap.use_as__vsf_stream_t);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };

    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &sa.use_as__vsf_stream_t, &fmt) == VSF_ERR_NONE);
    uint8_t pcm16[16];
    memset(pcm16, 0x33, sizeof(pcm16));
    CHECK(vsf_stream_write(&sa.use_as__vsf_stream_t, pcm16, 16) == 16);
    CHECK(!ddev.playback_ctx.is_timing);
    CHECK(vsf_stream_write(&sa.use_as__vsf_stream_t, pcm16, 16) == 16);
    CHECK(ddev.playback_ctx.is_timing);
    CHECK(__g_peda.armed_timer != NULL);
    CHECK(vsf_stream_get_data_size(&sa.use_as__vsf_stream_t) == 0);

    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);
    CHECK(__g_peda.armed_timer == NULL);
    CHECK(!vsf_stream_is_rx_connected(&sa.use_as__vsf_stream_t));
    CHECK(sa.use_as__vsf_stream_t.rx.evthandler == NULL);
    CHECK(sa.use_as__vsf_stream_t.rx.param == NULL);

    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &sb.use_as__vsf_stream_t, &fmt) == VSF_ERR_NONE);
    CHECK(vsf_stream_write(&sb.use_as__vsf_stream_t, pcm16, 16) == 16);
    CHECK(vsf_stream_write(&sa.use_as__vsf_stream_t, pcm16, 16) == 16);
    CHECK(vsf_stream_get_data_size(&sb.use_as__vsf_stream_t) == 16);
    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);

    vk_audio_format_t cap_fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 1,
        .sample_rate = 48,
    };
    memset(buf_cap, 0xAA, sizeof(buf_cap));
    CHECK(vk_audio_start(&ddev.use_as__vk_audio_dev_t, 1, &scap.use_as__vsf_stream_t, &cap_fmt) == VSF_ERR_NONE);
    CHECK(__g_peda.armed_timer != NULL);
    __g_peda.armed_timer->on_timer(__g_peda.armed_timer);
    uint32_t cap_bytes = (uint32_t)vsf_stream_get_data_size(&scap.use_as__vsf_stream_t);
    CHECK(cap_bytes == 96);
    uint8_t verify_zero[96];
    CHECK(vsf_stream_read(&scap.use_as__vsf_stream_t, verify_zero, sizeof(verify_zero)) == sizeof(verify_zero));
    for (size_t i = 0; i < sizeof(verify_zero); i++) {
        CHECK(verify_zero[i] == 0);
    }
    CHECK(vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 1) == VSF_ERR_NONE);
    CHECK(!vsf_stream_is_tx_connected(&scap.use_as__vsf_stream_t));

    printf("[PASS] dummy_rearm_stop_unbind_and_capture\n");
}

typedef struct {
    vsf_i2s_isr_handler_t *fn;
    void *target;
    vsf_i2s_t *i2s;
} i2s_isr_call_t;

static void __call_i2s_isr(void *ctx)
{
    i2s_isr_call_t *c = ctx;
    c->fn(c->target, c->i2s, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER);
}

static void __test_i2s_pingpong_underrun_silence_and_stop(void)
{
    __peda_env_reset();

    vsf_i2s_t hw_i2s = { .id = 1 };
    uint8_t dma_pingpong[32];
    memset(dma_pingpong, 0xEE, sizeof(dma_pingpong));

    vk_audio_i2s_dev_t idev = {
        .drv = &vk_audio_i2s_drv,
        .i2s = &hw_i2s,
        .i2s_mode = VSF_I2S_MODE_MASTER | VSF_I2S_STANDARD_PHILIPS,
        .playback_buffer = dma_pingpong,
        .playback_buffer_size = sizeof(dma_pingpong),
    };
    CHECK(vk_audio_init(&idev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);
    CHECK(__g_i2s_hw.inited);

    uint8_t sbuf[64];
    vsf_mem_stream_t pstream = { .op = &vsf_mem_stream_op, .buffer = sbuf, .size = sizeof(sbuf) };
    vsf_stream_init(&pstream.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&pstream.use_as__vsf_stream_t);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };

    CHECK(vk_audio_start(&idev.use_as__vk_audio_dev_t, 0, &pstream.use_as__vsf_stream_t, &fmt) == VSF_ERR_NONE);
    CHECK(!__g_i2s_hw.tx_started);

    uint8_t pkt8[8];
    memset(pkt8, 0x42, sizeof(pkt8));
    CHECK(vsf_stream_write(&pstream.use_as__vsf_stream_t, pkt8, 8) == 8);
    CHECK(!__g_i2s_hw.tx_started);

    uint8_t pkt16[16];
    memset(pkt16, 0x55, sizeof(pkt16));
    CHECK(vsf_stream_write(&pstream.use_as__vsf_stream_t, pkt16, 16) == 16);
    CHECK(__g_i2s_hw.tx_started);
    CHECK(__g_i2s_hw.tx_cfg.buffer == dma_pingpong);
    CHECK(__g_i2s_hw.tx_cfg.buffer_size == 32);
    CHECK(__g_i2s_hw.tx_cfg.data_sample_rate == 48000u);
    CHECK(__g_i2s_hw.tx_cfg.hw_sample_rate == 48000u);
    CHECK((__g_i2s_hw.tx_cfg.mode & VSF_I2S_MODE_MASTER) == VSF_I2S_MODE_MASTER);
    CHECK(vsf_stream_get_data_size(&pstream.use_as__vsf_stream_t) == 0);

    for (int i = 0; i < 8; i++) {
        CHECK(dma_pingpong[i] == 0x42);
    }
    for (int i = 8; i < 24; i++) {
        CHECK(dma_pingpong[i] == 0x55);
    }
    for (int i = 24; i < 32; i++) {
        CHECK(dma_pingpong[i] == 0x00);
    }

    vsf_i2s_isr_handler_t *saved_isr = __g_i2s_hw.tx_cfg.isr.handler_fn;
    void *saved_target = __g_i2s_hw.tx_cfg.isr.target_ptr;
    CHECK(saved_isr != NULL);

    saved_isr(saved_target, &hw_i2s, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER);
    for (int i = 0; i < 16; i++) {
        CHECK(dma_pingpong[i] == 0x00);
    }

    uint8_t pkt12[12];
    memset(pkt12, 0x99, sizeof(pkt12));
    CHECK(vsf_stream_write(&pstream.use_as__vsf_stream_t, pkt12, 12) == 12);
    saved_isr(saved_target, &hw_i2s, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER);
    for (int i = 16; i < 28; i++) {
        CHECK(dma_pingpong[i] == 0x99);
    }
    for (int i = 28; i < 32; i++) {
        CHECK(dma_pingpong[i] == 0x00);
    }

    CHECK(vk_audio_stop(&idev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);
    CHECK(__g_i2s_hw.tx_fini_cnt == 1);
    CHECK(!__g_i2s_hw.tx_started);
    CHECK(!vsf_stream_is_rx_connected(&pstream.use_as__vsf_stream_t));
    CHECK(pstream.use_as__vsf_stream_t.rx.evthandler == NULL);
    CHECK(idev.stream[0].stream == NULL);

    i2s_isr_call_t bogus_isr = { saved_isr, saved_target, &hw_i2s };
    CHECK(__expect_assert_fired(__call_i2s_isr, &bogus_isr));

    printf("[PASS] i2s_pingpong_underrun_silence_and_stop\n");
}

static void __test_i2s_sample_rate_100hz_to_hz(void)
{
    __peda_env_reset();

    vsf_i2s_t hw_i2s = { .id = 2 };
    uint8_t dma_pingpong[32] = { 0 };
    vk_audio_i2s_dev_t idev = {
        .drv = &vk_audio_i2s_drv,
        .i2s = &hw_i2s,
        .i2s_mode = VSF_I2S_MODE_MASTER | VSF_I2S_STANDARD_PHILIPS,
        .playback_buffer = dma_pingpong,
        .playback_buffer_size = sizeof(dma_pingpong),
    };
    CHECK(vk_audio_init(&idev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);
    CHECK(idev.stream_num == 2);

    uint8_t pbuf[64], cbuf[64];
    vsf_mem_stream_t pstream = { .op = &vsf_mem_stream_op, .buffer = pbuf, .size = sizeof(pbuf) };
    vsf_mem_stream_t cstream = { .op = &vsf_mem_stream_op, .buffer = cbuf, .size = sizeof(cbuf) };
    vsf_stream_init(&pstream.use_as__vsf_stream_t);
    vsf_stream_init(&cstream.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&pstream.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&cstream.use_as__vsf_stream_t);

    vk_audio_format_t pfmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    idev.playback.hw_sample_rate = 960;
    CHECK(vk_audio_start(&idev.use_as__vk_audio_dev_t, 0, &pstream.use_as__vsf_stream_t, &pfmt) == VSF_ERR_NONE);
    uint8_t zeros[32] = { 0 };
    CHECK(vsf_stream_write(&pstream.use_as__vsf_stream_t, zeros, sizeof(zeros)) == sizeof(zeros));
    CHECK(__g_i2s_hw.tx_started);
    CHECK(__g_i2s_hw.tx_cfg.data_sample_rate == 48000u);
    CHECK(__g_i2s_hw.tx_cfg.hw_sample_rate == 96000u);
    CHECK(vk_audio_stop(&idev.use_as__vk_audio_dev_t, 0) == VSF_ERR_NONE);

    vk_audio_format_t cfmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 441,
    };
    idev.capture.hw_sample_rate = 0;
    CHECK(vk_audio_start(&idev.use_as__vk_audio_dev_t, 1, &cstream.use_as__vsf_stream_t, &cfmt) == VSF_ERR_NONE);
    CHECK(__g_i2s_hw.rx_started);
    CHECK(__g_i2s_hw.rx_cfg.data_sample_rate == 44100u);
    CHECK(__g_i2s_hw.rx_cfg.hw_sample_rate == 44100u);
    CHECK(vk_audio_stop(&idev.use_as__vk_audio_dev_t, 1) == VSF_ERR_NONE);

    printf("[PASS] i2s_sample_rate_100hz_to_hz\n");
}

static void __write_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void __write_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void __build_wav_header(uint8_t out[44], uint16_t ch, uint32_t rate, uint16_t bits)
{
    uint16_t align = (uint16_t)(ch * (bits / 8u));
    memcpy(out + 0, "RIFF", 4);
    __write_le32(out + 4, 36u);
    memcpy(out + 8, "WAVE", 4);
    memcpy(out + 12, "fmt ", 4);
    __write_le32(out + 16, 16u);
    __write_le16(out + 20, 1u);
    __write_le16(out + 22, ch);
    __write_le32(out + 24, rate);
    __write_le32(out + 28, rate * align);
    __write_le16(out + 32, align);
    __write_le16(out + 34, bits);
    memcpy(out + 36, "data", 4);
    __write_le32(out + 40, 0u);
}

static void __test_wav_pcm_8bit_unsigned_and_16bit_signed(void)
{
    __peda_env_reset();

    vk_audio_dummy_dev_t ddev = { .drv = &vk_audio_dummy_drv };
    CHECK(vk_audio_init(&ddev.use_as__vk_audio_dev_t) == VSF_ERR_NONE);

    uint8_t wav8_hdr[44], sbuf8[128];
    __build_wav_header(wav8_hdr, 1, 48000, 8);
    vsf_mem_stream_t ws8 = { .op = &vsf_mem_stream_op, .buffer = sbuf8, .size = sizeof(sbuf8) };
    vsf_stream_init(&ws8.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&ws8.use_as__vsf_stream_t);

    vk_wav_t wav8 = {
        .audio_dev = &ddev.use_as__vk_audio_dev_t,
        .stream = &ws8.use_as__vsf_stream_t,
        .audio_stream = 0,
    };
    CHECK(vk_wav_playback_start(&wav8) == VSF_ERR_NONE);
    CHECK(vsf_stream_write(&ws8.use_as__vsf_stream_t, wav8_hdr, sizeof(wav8_hdr)) == sizeof(wav8_hdr));
    CHECK(wav8.format.datatype.value == VSF_AUDIO_DATA_TYPE_LEU8);
    CHECK(wav8.format.sample_rate == 480);
    CHECK(vk_wav_playback_stop(&wav8) == VSF_ERR_NONE);

    uint8_t wav16_hdr[44], sbuf16[128];
    __build_wav_header(wav16_hdr, 2, 44100, 16);
    vsf_mem_stream_t ws16 = { .op = &vsf_mem_stream_op, .buffer = sbuf16, .size = sizeof(sbuf16) };
    vsf_stream_init(&ws16.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&ws16.use_as__vsf_stream_t);

    vk_wav_t wav16 = {
        .audio_dev = &ddev.use_as__vk_audio_dev_t,
        .stream = &ws16.use_as__vsf_stream_t,
        .audio_stream = 0,
    };
    CHECK(vk_wav_playback_start(&wav16) == VSF_ERR_NONE);
    CHECK(vsf_stream_write(&ws16.use_as__vsf_stream_t, wav16_hdr, sizeof(wav16_hdr)) == sizeof(wav16_hdr));
    CHECK(wav16.format.datatype.value == VSF_AUDIO_DATA_TYPE_LES16);
    CHECK(wav16.format.sample_rate == 441);
    CHECK(vk_wav_playback_stop(&wav16) == VSF_ERR_NONE);

    /* Corrupt RIFF header must set VSF_ERR_FAIL and NOT start the audio device */
    uint8_t bad_hdr[44], sbuf_bad[128];
    __build_wav_header(bad_hdr, 2, 48000, 16);
    memcpy(bad_hdr, "NOPE", 4);
    vsf_mem_stream_t ws_bad = { .op = &vsf_mem_stream_op, .buffer = sbuf_bad, .size = sizeof(sbuf_bad) };
    vsf_stream_init(&ws_bad.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&ws_bad.use_as__vsf_stream_t);
    vk_wav_t wav_bad = {
        .audio_dev = &ddev.use_as__vk_audio_dev_t,
        .stream = &ws_bad.use_as__vsf_stream_t,
        .audio_stream = 0,
    };
    CHECK(vk_wav_playback_start(&wav_bad) == VSF_ERR_NONE);
    CHECK(vsf_stream_write(&ws_bad.use_as__vsf_stream_t, bad_hdr, sizeof(bad_hdr)) == sizeof(bad_hdr));
    CHECK(wav_bad.result == VSF_ERR_FAIL);
    CHECK(ddev.stream[0].stream == NULL);
    CHECK(vk_wav_playback_stop(&wav_bad) == VSF_ERR_NONE);

    printf("[PASS] wav_pcm_8bit_unsigned_and_16bit_signed\n");
}

int main(void)
{
    __test_format_macros_and_is_le();
    __test_core_bounds_rollback_and_idle_stop_assert();
    __test_ticktock_ring_wrap_zerofill_and_fini();
    __test_dummy_rearm_stop_unbind_and_capture();
    __test_i2s_pingpong_underrun_silence_and_stop();
    __test_i2s_sample_rate_100hz_to_hz();
    __test_wav_pcm_8bit_unsigned_and_16bit_signed();
    printf("ALL VSF AUDIO UNIT TESTS PASSED\n");
    return 0;
}
