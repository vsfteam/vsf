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
#define __VSF_WINSOUND_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "component/av/audio/driver/winsound/vsf_winsound.h"

#include <Windows.h>
#include "component/test/vsf_test/vsf_test.h"

static struct {
    bool returned;
    uintptr_t return_val;
    struct {
        uintptr_t param_slot;
        uint8_t local_buf[256];
    } frame;
    vsf_eda_t cur_eda;
    uint32_t irq_init_cnt;
} __g_ws_env;

void vsf_winsound_unit_assert_fail(const char *expr, const char *file, int line)
{
    (void)vsf_test_on_assert_fail(file, (uint32_t)line, expr);
    vsf_test_assert_fail_ctx(NULL, file, (uint32_t)line, __func__, expr, "true", "false");
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *vsf_heap_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return malloc(size);
}

void *vsf_heap_malloc(uint_fast32_t size)
{
    return malloc(size);
}

void vsf_heap_free(void *buffer)
{
    free(buffer);
}

void __vsf_arch_irq_init(vsf_arch_irq_thread_t *irq_thread, char *name,
                         vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority)
{
    (void)irq_thread;
    (void)name;
    (void)entry;
    (void)priority;
    __g_ws_env.irq_init_cnt++;
}

void __vsf_arch_irq_set_background(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_start(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_end(vsf_arch_irq_thread_t *irq_thread, bool is_terminate)
{
    (void)irq_thread;
    (void)is_terminate;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return &__g_ws_env.cur_eda;
}

uintptr_t __vsf_eda_get_local(vsf_eda_t *pthis)
{
    (void)pthis;
    return (uintptr_t)__g_ws_env.frame.local_buf;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    __g_ws_env.returned = true;
    __g_ws_env.return_val = return_value;
    return true;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)pthis;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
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
    VSF_TEST_ASSERT(local_buff_size <= sizeof(__g_ws_env.frame.local_buf));
    __g_ws_env.returned = false;
    __g_ws_env.return_val = 0;
    __g_ws_env.frame.param_slot = param;
    memset(__g_ws_env.frame.local_buf, 0, sizeof(__g_ws_env.frame.local_buf));
    if ((local_buff != 0) && (local_buff_size > 0)) {
        memcpy(__g_ws_env.frame.local_buf, (const void *)local_buff, local_buff_size);
    }
    if (evthandler != 0) {
        ((vsf_peda_evthandler_t)evthandler)((uintptr_t)__g_ws_env.frame.local_buf, VSF_EVT_INIT);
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

static void __close_winsound_handles(vk_winsound_dev_t *wdev)
{
    if (wdev->playback_ctx.hEvent != NULL) {
        CloseHandle(wdev->playback_ctx.hEvent);
        wdev->playback_ctx.hEvent = NULL;
    }
    if (wdev->capture_ctx.hEvent != NULL) {
        CloseHandle(wdev->capture_ctx.hEvent);
        wdev->capture_ctx.hEvent = NULL;
    }
}

static void __test_winsound_init_and_reinit(vsf_test_ctx_t *runner)
{
    memset(&__g_ws_env, 0, sizeof(__g_ws_env));

    vk_winsound_dev_t wdev = {
        .drv = &vk_winsound_drv,
        .hw_prio = vsf_arch_prio_0,
        .playback_dev_id = 3u,
        .use_playback_dev_id = true,
        .capture_dev_id = 5u,
        .use_capture_dev_id = true,
    };
    vk_av_control_value_t mute_val = { .uval16 = 0u };

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&wdev.use_as__vk_audio_dev_t));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_ws_env.irq_init_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.stream_num, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.stream[0].stream_index, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.stream[0].dir_in1out0, 0u);
    VSF_TEST_ASSERT_CTX(runner, wdev.stream[0].dev == &wdev.use_as__vk_audio_dev_t);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.stream[1].stream_index, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.stream[1].dir_in1out0, 1u);
    VSF_TEST_ASSERT_CTX(runner, wdev.stream[1].dev == &wdev.use_as__vk_audio_dev_t);

    /* Public device ID config survives vk_audio_init; volume defaults to 0xFFFFu */
    VSF_TEST_ASSERT_CTX(runner, wdev.use_playback_dev_id);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.playback_dev_id, 3u);
    VSF_TEST_ASSERT_CTX(runner, wdev.use_capture_dev_id);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.capture_dev_id, 5u);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.playback_ctx.volume, 0xFFFFu);

    /* Re-init is idempotent and does not clobber volume set via vk_audio_control */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_control(&wdev.use_as__vk_audio_dev_t, 0,
                                                          VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, mute_val));
    VSF_TEST_ASSERT_CTX(runner, __g_ws_env.returned && ((vsf_err_t)__g_ws_env.return_val == VSF_ERR_NONE));
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.playback_ctx.volume, 0u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&wdev.use_as__vk_audio_dev_t));
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_ws_env.irq_init_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev.playback_ctx.volume, 0u);

    __close_winsound_handles(&wdev);
}

static void __test_winsound_default_dev_and_control(vsf_test_ctx_t *runner)
{
    memset(&__g_ws_env, 0, sizeof(__g_ws_env));

    /* Default zero-initialized device leaves use_*_dev_id false (WAVE_MAPPER) */
    vk_winsound_dev_t wdev2 = {
        .drv = &vk_winsound_drv,
        .hw_prio = vsf_arch_prio_0,
    };
    vk_av_control_value_t half_val = { .uval16 = 0x8000u };

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&wdev2.use_as__vk_audio_dev_t));
    VSF_TEST_ASSERT_CTX(runner, !wdev2.use_playback_dev_id);
    VSF_TEST_ASSERT_CTX(runner, !wdev2.use_capture_dev_id);
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev2.playback_ctx.volume, 0xFFFFu);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_control(&wdev2.use_as__vk_audio_dev_t, 0,
                                                          VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, half_val));
    VSF_TEST_ASSERT_CTX(runner, __g_ws_env.returned && ((vsf_err_t)__g_ws_env.return_val == VSF_ERR_NONE));
    VSF_TEST_ASSERT_EQ_CTX(runner, wdev2.playback_ctx.volume, 0x8000u);

    /* Unsupported control on capture returns VSF_ERR_NOT_SUPPORT (does not hang EDA) */
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_control(&wdev2.use_as__vk_audio_dev_t, 1,
                                                          VSF_AUDIO_CTRL_VOLUME_PERCENTAGE, half_val));
    VSF_TEST_ASSERT_CTX(runner, __g_ws_env.returned && ((vsf_err_t)__g_ws_env.return_val == VSF_ERR_NOT_SUPPORT));

    __close_winsound_handles(&wdev2);
}

static void __test_winsound_invalid_format_assert(vsf_test_ctx_t *runner)
{
    memset(&__g_ws_env, 0, sizeof(__g_ws_env));

    vk_winsound_dev_t wdev2 = {
        .drv = &vk_winsound_drv,
        .hw_prio = vsf_arch_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_audio_init(&wdev2.use_as__vk_audio_dev_t));

    /* Invalid big-endian format must assert on playback start */
    uint8_t sbuf[256];
    vsf_mem_stream_t ms = { .op = &vsf_mem_stream_op, .buffer = sbuf, .size = sizeof(sbuf) };
    vsf_stream_init(&ms.use_as__vsf_stream_t);
    vk_audio_format_t bad_fmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_BES16,
        .channel_num = 2,
        .sample_rate = 480,
    };
    VSF_TEST_EXPECT_ASSERT_CTX(runner, (void)vk_audio_start(&wdev2.use_as__vk_audio_dev_t, 0,
                                                            &ms.use_as__vsf_stream_t, &bad_fmt));

    __close_winsound_handles(&wdev2);
}

static void __vsf_test_winsound_unit_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __test_winsound_init_and_reinit(runner);
        break;
    case 1u:
        __test_winsound_default_dev_and_control(runner);
        break;
    case 2u:
        __test_winsound_invalid_format_assert(runner);
        break;
    default:
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
        break;
    }
}

const vsf_test_suite_t vsf_test_winsound_unit = {
    .name       = "winsound_unit",
    .tags       = "unit,av,audio,winsound",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_winsound_unit_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_winsound_unit);
