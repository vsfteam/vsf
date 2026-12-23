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

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_AUDIO_CLASS_IMPLEMENT
#define __VSF_AUDIO_DUMMY_CLASS_IMPLEMENT
#define __VSF_AUDIO_I2S_CLASS_INHERIT__
#define __VSF_WAV_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "component/av/audio/driver/i2s/vsf_audio_i2s.h"
#include "component/test/vsf_test/vsf_test.h"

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

/*============================ IMPLEMENTATION ================================*/

void vsf_audio_unit_assert_fail(const char *expr, const char *file, int line)
{
    (void)vsf_test_on_assert_fail(file, (uint32_t)line, expr);
    vsf_test_assert_fail_ctx(NULL, file, (uint32_t)line, __func__, expr, "true", "false");
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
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
    VSF_TEST_ASSERT(local_buff_size <= sizeof(__g_peda.frame.local_buf));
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
    VSF_TEST_ASSERT(i2s_ptr != NULL);
    (void)cfg_ptr;
    __g_i2s_hw.inited = true;
    __g_i2s_hw.init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_tx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    VSF_TEST_ASSERT((i2s_ptr != NULL) && (cfg_ptr != NULL));
    __g_i2s_hw.tx_cfg = *cfg_ptr;
    __g_i2s_hw.tx_inited = true;
    __g_i2s_hw.tx_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_tx_start(vsf_i2s_t *i2s_ptr)
{
    VSF_TEST_ASSERT((i2s_ptr != NULL) && __g_i2s_hw.tx_inited);
    __g_i2s_hw.tx_started = true;
    __g_i2s_hw.tx_start_cnt++;
    return VSF_ERR_NONE;
}

void vsf_i2s_tx_fini(vsf_i2s_t *i2s_ptr)
{
    VSF_TEST_ASSERT(i2s_ptr != NULL);
    __g_i2s_hw.tx_started = false;
    __g_i2s_hw.tx_inited = false;
    __g_i2s_hw.tx_cfg.isr.handler_fn = NULL;
    __g_i2s_hw.tx_fini_cnt++;
}

vsf_err_t vsf_i2s_rx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    VSF_TEST_ASSERT((i2s_ptr != NULL) && (cfg_ptr != NULL));
    __g_i2s_hw.rx_cfg = *cfg_ptr;
    __g_i2s_hw.rx_inited = true;
    __g_i2s_hw.rx_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_rx_start(vsf_i2s_t *i2s_ptr)
{
    VSF_TEST_ASSERT((i2s_ptr != NULL) && __g_i2s_hw.rx_inited);
    __g_i2s_hw.rx_started = true;
    __g_i2s_hw.rx_start_cnt++;
    return VSF_ERR_NONE;
}

void vsf_i2s_rx_fini(vsf_i2s_t *i2s_ptr)
{
    VSF_TEST_ASSERT(i2s_ptr != NULL);
    __g_i2s_hw.rx_started = false;
    __g_i2s_hw.rx_inited = false;
    __g_i2s_hw.rx_cfg.isr.handler_fn = NULL;
    __g_i2s_hw.rx_fini_cnt++;
}

/*============================ UNIT TESTS ====================================*/

static void __test_format_macros_and_is_le(vsf_test_ctx_t *runner)
{
    VSF_TEST_ASSERT_CTX(runner, VSF_AUDIO_DATA_TYPE_IS_INT(VSF_AUDIO_DATA_TYPE_LES16));
    VSF_TEST_ASSERT_CTX(runner, !VSF_AUDIO_DATA_TYPE_IS_FLOAT(VSF_AUDIO_DATA_TYPE_LES16));
    VSF_TEST_ASSERT_CTX(runner, VSF_AUDIO_DATA_TYPE_IS_SIGNED(VSF_AUDIO_DATA_TYPE_LES16));
    VSF_TEST_ASSERT_CTX(runner, VSF_AUDIO_DATA_TYPE_IS_UNSIGNED(VSF_AUDIO_DATA_TYPE_LEU16));
    VSF_TEST_ASSERT_CTX(runner, VSF_AUDIO_DATA_TYPE_IS_LE(VSF_AUDIO_DATA_TYPE_LES16));
    VSF_TEST_ASSERT_CTX(runner, !VSF_AUDIO_DATA_TYPE_IS_LE(VSF_AUDIO_DATA_TYPE_BES16));
    VSF_TEST_ASSERT_CTX(runner, VSF_AUDIO_DATA_TYPE_IS_BE(VSF_AUDIO_DATA_TYPE_BES16));
    VSF_TEST_ASSERT_CTX(runner, !VSF_AUDIO_DATA_TYPE_IS_BE(VSF_AUDIO_DATA_TYPE_LES16));
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES8), 8);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES16), 16);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES24), 24);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_DATA_TYPE_BITLEN(VSF_AUDIO_DATA_TYPE_LES32), 32);
}

static void __test_core_bounds_rollback_and_idle_stop_assert(vsf_test_ctx_t *runner)
{
    __peda_env_reset();

    vk_audio_dummy_dev_t ddev = { .drv = &vk_audio_dummy_drv };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&ddev.use_as__vk_audio_dev_t));
    VSF_TEST_ASSERT_EQ_CTX(runner, ddev.stream_num, 2);

    vk_av_control_value_t ctrl_zero = { .uval16 = 0u };
    VSF_TEST_EXPECT_ASSERT_CTX(runner, (void)vk_audio_control(NULL, 0, VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, ctrl_zero));
    VSF_TEST_EXPECT_ASSERT_CTX(runner, (void)vk_audio_stop(NULL, 0));

    VSF_TEST_EXPECT_ASSERT_CTX(runner, (void)vk_audio_control(&ddev.use_as__vk_audio_dev_t, 2,
                                                              VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, ctrl_zero));
    VSF_TEST_EXPECT_ASSERT_CTX(runner, (void)vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 2));
    VSF_TEST_EXPECT_ASSERT_CTX(runner, (void)vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0));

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
    VSF_TEST_ASSERT_ERR_CTX(runner,
                            vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &ms.use_as__vsf_stream_t, &fmt),
                            VSF_ERR_NOT_ENOUGH_RESOURCES);
    VSF_TEST_ASSERT_CTX(runner, ddev.stream[0].stream == NULL);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner,
                                 vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &ms.use_as__vsf_stream_t, &fmt));
    VSF_TEST_ASSERT_CTX(runner, ddev.stream[0].stream == &ms.use_as__vsf_stream_t);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0));
    VSF_TEST_ASSERT_CTX(runner, ddev.stream[0].stream == NULL);
}

static void __test_ticktock_ring_wrap_zerofill_and_fini(vsf_test_ctx_t *runner)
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
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&audio_tx.use_as__vsf_stream_t, burst, sizeof(burst)),
                           sizeof(burst));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_get_data_size(&tick_rx.use_as__vsf_stream_t), 64);

    uint8_t sink[32];
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_read(&tick_rx.use_as__vsf_stream_t, sink, 20), 20);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&audio_tx.use_as__vsf_stream_t, burst, 8), 8);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_read(&tick_rx.use_as__vsf_stream_t, sink, 32), 32);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_get_data_size(&tick_rx.use_as__vsf_stream_t), 64);

    vsf_audio_ticktock_stream_adapter_fini(&adapter);
    VSF_TEST_ASSERT_CTX(runner, tick_rx.use_as__vsf_stream_t.tx.evthandler == NULL);
    VSF_TEST_ASSERT_CTX(runner, tick_rx.use_as__vsf_stream_t.tx.param == NULL);
    VSF_TEST_ASSERT_CTX(runner, audio_tx.use_as__vsf_stream_t.rx.evthandler == NULL);
    VSF_TEST_ASSERT_CTX(runner, audio_tx.use_as__vsf_stream_t.rx.param == NULL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_peda.eda_fini_cnt, 1u);
}

static void __test_dummy_rearm_stop_unbind_and_capture(vsf_test_ctx_t *runner)
{
    __peda_env_reset();

    vk_audio_dummy_dev_t ddev = { .drv = &vk_audio_dummy_drv };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&ddev.use_as__vk_audio_dev_t));

    vk_av_control_value_t ctrl_val = { .enable = true };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_control(&ddev.use_as__vk_audio_dev_t, 0, VSF_AUDIO_CTRL_MUTE, ctrl_val));
    VSF_TEST_ASSERT_CTX(runner, __g_peda.returned && ((vsf_err_t)__g_peda.return_val == VSF_ERR_NOT_SUPPORT));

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

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &sa.use_as__vsf_stream_t, &fmt));
    uint8_t pcm16[16];
    memset(pcm16, 0x33, sizeof(pcm16));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&sa.use_as__vsf_stream_t, pcm16, 16), 16);
    VSF_TEST_ASSERT_CTX(runner, !ddev.playback_ctx.is_timing);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&sa.use_as__vsf_stream_t, pcm16, 16), 16);
    VSF_TEST_ASSERT_CTX(runner, ddev.playback_ctx.is_timing);
    VSF_TEST_ASSERT_CTX(runner, __g_peda.armed_timer != NULL);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_get_data_size(&sa.use_as__vsf_stream_t), 0);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0));
    VSF_TEST_ASSERT_CTX(runner, __g_peda.armed_timer == NULL);
    VSF_TEST_ASSERT_CTX(runner, !vsf_stream_is_rx_connected(&sa.use_as__vsf_stream_t));
    VSF_TEST_ASSERT_CTX(runner, sa.use_as__vsf_stream_t.rx.evthandler == NULL);
    VSF_TEST_ASSERT_CTX(runner, sa.use_as__vsf_stream_t.rx.param == NULL);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_start(&ddev.use_as__vk_audio_dev_t, 0, &sb.use_as__vsf_stream_t, &fmt));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&sb.use_as__vsf_stream_t, pcm16, 16), 16);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&sa.use_as__vsf_stream_t, pcm16, 16), 16);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_get_data_size(&sb.use_as__vsf_stream_t), 16);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 0));

    vk_audio_format_t cap_fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 1,
        .sample_rate = 48,
    };
    memset(buf_cap, 0xAA, sizeof(buf_cap));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_start(&ddev.use_as__vk_audio_dev_t, 1, &scap.use_as__vsf_stream_t, &cap_fmt));
    VSF_TEST_ASSERT_CTX(runner, __g_peda.armed_timer != NULL);
    __g_peda.armed_timer->on_timer(__g_peda.armed_timer);
    uint32_t cap_bytes = (uint32_t)vsf_stream_get_data_size(&scap.use_as__vsf_stream_t);
    VSF_TEST_ASSERT_EQ_CTX(runner, cap_bytes, 96u);
    uint8_t verify_zero[96];
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_read(&scap.use_as__vsf_stream_t, verify_zero, sizeof(verify_zero)),
                           sizeof(verify_zero));
    for (size_t i = 0; i < sizeof(verify_zero); i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, verify_zero[i], 0u);
    }
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&ddev.use_as__vk_audio_dev_t, 1));
    VSF_TEST_ASSERT_CTX(runner, !vsf_stream_is_tx_connected(&scap.use_as__vsf_stream_t));
}

static void __test_i2s_pingpong_underrun_silence_and_stop(vsf_test_ctx_t *runner)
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
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&idev.use_as__vk_audio_dev_t));
    VSF_TEST_ASSERT_CTX(runner, __g_i2s_hw.inited);

    uint8_t sbuf[64];
    vsf_mem_stream_t pstream = { .op = &vsf_mem_stream_op, .buffer = sbuf, .size = sizeof(sbuf) };
    vsf_stream_init(&pstream.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&pstream.use_as__vsf_stream_t);

    vk_audio_format_t fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 480,
    };

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_start(&idev.use_as__vk_audio_dev_t, 0, &pstream.use_as__vsf_stream_t, &fmt));
    VSF_TEST_ASSERT_CTX(runner, !__g_i2s_hw.tx_started);

    uint8_t pkt8[8];
    memset(pkt8, 0x42, sizeof(pkt8));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&pstream.use_as__vsf_stream_t, pkt8, 8), 8);
    VSF_TEST_ASSERT_CTX(runner, !__g_i2s_hw.tx_started);

    uint8_t pkt16[16];
    memset(pkt16, 0x55, sizeof(pkt16));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&pstream.use_as__vsf_stream_t, pkt16, 16), 16);
    VSF_TEST_ASSERT_CTX(runner, __g_i2s_hw.tx_started);
    VSF_TEST_ASSERT_CTX(runner, __g_i2s_hw.tx_cfg.buffer == dma_pingpong);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_cfg.buffer_size, 32u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_cfg.data_sample_rate, 48000u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_cfg.hw_sample_rate, 48000u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_cfg.mode & VSF_I2S_MODE_MASTER, VSF_I2S_MODE_MASTER);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_get_data_size(&pstream.use_as__vsf_stream_t), 0);

    for (int i = 0; i < 8; i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, dma_pingpong[i], 0x42u);
    }
    for (int i = 8; i < 24; i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, dma_pingpong[i], 0x55u);
    }
    for (int i = 24; i < 32; i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, dma_pingpong[i], 0x00u);
    }

    vsf_i2s_isr_handler_t *saved_isr = __g_i2s_hw.tx_cfg.isr.handler_fn;
    void *saved_target = __g_i2s_hw.tx_cfg.isr.target_ptr;
    VSF_TEST_ASSERT_CTX(runner, saved_isr != NULL);

    saved_isr(saved_target, &hw_i2s, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER);
    for (int i = 0; i < 16; i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, dma_pingpong[i], 0x00u);
    }

    uint8_t pkt12[12];
    memset(pkt12, 0x99, sizeof(pkt12));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&pstream.use_as__vsf_stream_t, pkt12, 12), 12);
    saved_isr(saved_target, &hw_i2s, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER);
    for (int i = 16; i < 28; i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, dma_pingpong[i], 0x99u);
    }
    for (int i = 28; i < 32; i++) {
        VSF_TEST_ASSERT_EQ_CTX(runner, dma_pingpong[i], 0x00u);
    }

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&idev.use_as__vk_audio_dev_t, 0));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_fini_cnt, 1u);
    VSF_TEST_ASSERT_CTX(runner, !__g_i2s_hw.tx_started);
    VSF_TEST_ASSERT_CTX(runner, !vsf_stream_is_rx_connected(&pstream.use_as__vsf_stream_t));
    VSF_TEST_ASSERT_CTX(runner, pstream.use_as__vsf_stream_t.rx.evthandler == NULL);
    VSF_TEST_ASSERT_CTX(runner, idev.stream[0].stream == NULL);

    VSF_TEST_EXPECT_ASSERT_CTX(runner, saved_isr(saved_target, &hw_i2s, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER));
}

static void __test_i2s_sample_rate_100hz_to_hz(vsf_test_ctx_t *runner)
{
    __peda_env_reset();

    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_SAMPLE_RATE_TO_HZ(480), 48000u);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_HZ_TO_SAMPLE_RATE(48000u), 480u);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_SAMPLE_RATE_TO_HZ(441), 44100u);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_AUDIO_HZ_TO_SAMPLE_RATE(44100u), 441u);

    vsf_i2s_t hw_i2s = { .id = 2 };
    uint8_t dma_pingpong[32] = { 0 };
    vk_audio_i2s_dev_t idev = {
        .drv = &vk_audio_i2s_drv,
        .i2s = &hw_i2s,
        .i2s_mode = VSF_I2S_MODE_MASTER | VSF_I2S_STANDARD_PHILIPS,
        .playback_buffer = dma_pingpong,
        .playback_buffer_size = sizeof(dma_pingpong),
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&idev.use_as__vk_audio_dev_t));
    VSF_TEST_ASSERT_EQ_CTX(runner, idev.stream_num, 2u);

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
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_start(&idev.use_as__vk_audio_dev_t, 0, &pstream.use_as__vsf_stream_t, &pfmt));
    uint8_t zeros[32] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&pstream.use_as__vsf_stream_t, zeros, sizeof(zeros)),
                           (int_fast32_t)sizeof(zeros));
    VSF_TEST_ASSERT_CTX(runner, __g_i2s_hw.tx_started);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_cfg.data_sample_rate, 48000u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.tx_cfg.hw_sample_rate, 96000u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&idev.use_as__vk_audio_dev_t, 0));

    vk_audio_format_t cfmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2,
        .sample_rate = 441,
    };
    idev.capture.hw_sample_rate = 0;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_start(&idev.use_as__vk_audio_dev_t, 1, &cstream.use_as__vsf_stream_t, &cfmt));
    VSF_TEST_ASSERT_CTX(runner, __g_i2s_hw.rx_started);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.rx_cfg.data_sample_rate, 44100u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_i2s_hw.rx_cfg.hw_sample_rate, 44100u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_stop(&idev.use_as__vk_audio_dev_t, 1));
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

static void __test_wav_pcm_8bit_unsigned_and_16bit_signed(vsf_test_ctx_t *runner)
{
    __peda_env_reset();

    vk_audio_dummy_dev_t ddev = { .drv = &vk_audio_dummy_drv };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&ddev.use_as__vk_audio_dev_t));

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
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_wav_playback_start(&wav8));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&ws8.use_as__vsf_stream_t, wav8_hdr, sizeof(wav8_hdr)),
                           sizeof(wav8_hdr));
    VSF_TEST_ASSERT_EQ_CTX(runner, wav8.format.datatype.value, VSF_AUDIO_DATA_TYPE_LEU8);
    VSF_TEST_ASSERT_EQ_CTX(runner, wav8.format.sample_rate, 480u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_wav_playback_stop(&wav8));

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
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_wav_playback_start(&wav16));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&ws16.use_as__vsf_stream_t, wav16_hdr, sizeof(wav16_hdr)),
                           sizeof(wav16_hdr));
    VSF_TEST_ASSERT_EQ_CTX(runner, wav16.format.datatype.value, VSF_AUDIO_DATA_TYPE_LES16);
    VSF_TEST_ASSERT_EQ_CTX(runner, wav16.format.sample_rate, 441u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_wav_playback_stop(&wav16));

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
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_wav_playback_start(&wav_bad));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_stream_write(&ws_bad.use_as__vsf_stream_t, bad_hdr, sizeof(bad_hdr)),
                           sizeof(bad_hdr));
    VSF_TEST_ASSERT_ERR_CTX(runner, wav_bad.result, VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, ddev.stream[0].stream == NULL);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_wav_playback_stop(&wav_bad));
}

static void __vsf_test_audio_unit_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __test_format_macros_and_is_le(runner);
        break;
    case 1u:
        __test_core_bounds_rollback_and_idle_stop_assert(runner);
        break;
    case 2u:
        __test_ticktock_ring_wrap_zerofill_and_fini(runner);
        break;
    case 3u:
        __test_dummy_rearm_stop_unbind_and_capture(runner);
        break;
    case 4u:
        __test_i2s_pingpong_underrun_silence_and_stop(runner);
        break;
    case 5u:
        __test_i2s_sample_rate_100hz_to_hz(runner);
        break;
    case 6u:
        __test_wav_pcm_8bit_unsigned_and_16bit_signed(runner);
        break;
    default:
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
        break;
    }
}

const vsf_test_suite_t vsf_test_audio_unit = {
    .name       = "audio_unit",
    .tags       = "unit,av,audio",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 7u,
    .run_fn     = __vsf_test_audio_unit_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_audio_unit);
