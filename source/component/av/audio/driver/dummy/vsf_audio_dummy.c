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

/*============================ INCLUDES ======================================*/

#include "../../../vsf_av_cfg.h"

#if VSF_USE_AUDIO == ENABLED && VSF_AUDIO_USE_DUMMY == ENABLED

#define __VSF_AUDIO_CLASS_INHERIT__
#define __VSF_AUDIO_DUMMY_CLASS_IMPLEMENT
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "./vsf_audio_dummy.h"

#include <string.h>

/*============================ MACROS ========================================*/

#if VSF_AUDIO_DUMMY_CFG_TRACE == ENABLED
#   define __vsf_audio_dummy_trace(...)         vsf_trace(__VA_ARGS__)
#else
#   define __vsf_audio_dummy_trace(...)
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

dcl_vsf_peda_methods(static, __vk_audio_dummy_init)

#if VSF_AUDIO_USE_PLAYBACK == ENABLED
dcl_vsf_peda_methods(static, __vk_audio_dummy_playback_control)
dcl_vsf_peda_methods(static, __vk_audio_dummy_playback_start)
dcl_vsf_peda_methods(static, __vk_audio_dummy_playback_stop)

static void __vk_audio_dummy_playback_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt);
#endif

#if VSF_AUDIO_USE_CAPTURE == ENABLED
dcl_vsf_peda_methods(static, __vk_audio_dummy_capture_control)
dcl_vsf_peda_methods(static, __vk_audio_dummy_capture_start)
dcl_vsf_peda_methods(static, __vk_audio_dummy_capture_stop)
#endif

/*============================ GLOBAL VARIABLES ==============================*/

const vk_audio_drv_t vk_audio_dummy_drv = {
    .init       = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_init),
};

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_AUDIO_USE_PLAYBACK == ENABLED
static const vk_audio_stream_drv_t __vk_audio_dummy_stream_drv_playback = {
    .control    = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_playback_control),
    .start      = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_playback_start),
    .stop       = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_playback_stop),
};
#endif

#if VSF_AUDIO_USE_CAPTURE == ENABLED
static const vk_audio_stream_drv_t __vk_audio_dummy_stream_drv_capture = {
    .control    = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_capture_control),
    .start      = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_capture_start),
    .stop       = (vsf_peda_evthandler_t)vsf_peda_func(__vk_audio_dummy_capture_stop),
};
#endif

/*============================ IMPLEMENTATION ================================*/

__vsf_component_peda_ifs_entry(__vk_audio_dummy_init, vk_audio_init)
{
    vsf_peda_begin();
    vk_audio_dummy_dev_t *dev = vsf_container_of(&vsf_this, vk_audio_dummy_dev_t, use_as__vk_audio_dev_t);

    switch (evt) {
    case VSF_EVT_INIT:
        if (0 == dev->stream_num) {
            dev->stream = dev->__stream;
#if VSF_AUDIO_USE_PLAYBACK == ENABLED
            dev->stream[dev->stream_num].stream_index = dev->stream_num;
            dev->stream[dev->stream_num].dir_in1out0 = 0;
            dev->stream[dev->stream_num].format.value = 0;
            dev->stream[dev->stream_num].drv = &__vk_audio_dummy_stream_drv_playback;
            dev->stream[dev->stream_num].dev = &dev->use_as__vk_audio_dev_t;
            dev->stream_num++;
#endif
#if VSF_AUDIO_USE_CAPTURE == ENABLED
            dev->stream[dev->stream_num].stream_index = dev->stream_num;
            dev->stream[dev->stream_num].dir_in1out0 = 1;
            dev->stream[dev->stream_num].format.value = 0;
            dev->stream[dev->stream_num].drv = &__vk_audio_dummy_stream_drv_capture;
            dev->stream[dev->stream_num].dev = &dev->use_as__vk_audio_dev_t;
            dev->stream_num++;
#endif
        }
        vsf_eda_return(VSF_ERR_NONE);
        break;
    }
    vsf_peda_end();
}

#if VSF_AUDIO_USE_PLAYBACK == ENABLED
__vsf_component_peda_ifs_entry(__vk_audio_dummy_playback_control, vk_audio_control)
{
    vsf_peda_begin();
    switch (evt) {
    case VSF_EVT_INIT:
        vsf_eda_return(VSF_ERR_NOT_SUPPORT);
        break;
    }
    vsf_peda_end();
}

static void __vk_audio_dummy_ontimer(vsf_callback_timer_t *timer)
{
    vk_audio_dummy_playback_ctx_t *playback_ctx = vsf_container_of(timer, vk_audio_dummy_playback_ctx_t, timer);
    vk_audio_stream_t *audio_stream;

    __vsf_audio_dummy_trace(VSF_TRACE_DEBUG, "%d [audio_dummy]: on_timer\r\n", vsf_systimer_get_ms());

    vsf_protect_t orig = vsf_protect_int();
        if (!playback_ctx->is_playing) {
            vsf_unprotect_int(orig);
            return;
        }
        playback_ctx->is_timing = false;
        audio_stream = playback_ctx->audio_stream;
    vsf_unprotect_int(orig);

    VSF_AV_ASSERT((audio_stream != NULL) && (audio_stream->stream != NULL));
    __vk_audio_dummy_playback_evthandler(audio_stream->stream, audio_stream, VSF_STREAM_ON_IN);
}

static bool __vk_audio_dummy_playback(vk_audio_dummy_dev_t *dev)
{
    vk_audio_dummy_playback_ctx_t *playback_ctx = &dev->playback_ctx;
    vk_audio_stream_t *audio_stream = playback_ctx->audio_stream;
    vsf_stream_t *stream = audio_stream->stream;
    vk_audio_format_t *audio_format = &audio_stream->format;
    uint_fast32_t frame_size = playback_ctx->frame_size;
    // data threshold is half buffer for tick-tock operation
    uint_fast32_t audio_data_size_threshold = ((vsf_stream_get_buff_size(stream) >> 1) / frame_size) * frame_size;
    if (0 == audio_data_size_threshold) {
        audio_data_size_threshold = frame_size;
    }

    // __vk_audio_dummy_playback_buffer can be called in stream evthandler and on_timer event,
    //  with different priority, so need protect here
    vsf_protect_t orig = vsf_protect_int();
    if (!playback_ctx->is_playing || playback_ctx->is_timing) {
        vsf_unprotect_int(orig);
        return false;
    }
    if (vsf_stream_get_data_size(stream) >= audio_data_size_threshold) {
        playback_ctx->is_timing = true;
        vsf_unprotect_int(orig);

        uint_fast32_t nsamples = audio_data_size_threshold / frame_size;
        vsf_stream_read(stream, NULL, audio_data_size_threshold);
        vsf_callback_timer_add_us(&playback_ctx->timer,
            (uint_fast32_t)((uint64_t)nsamples * 10000ULL / audio_format->sample_rate));
        return true;
    }
    vsf_unprotect_int(orig);
    vsf_stream_read(stream, NULL, 0);
    return false;
}

static void __vk_audio_dummy_playback_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    vk_audio_stream_t *audio_stream = param;
    vk_audio_stream_t *audio_stream_base = audio_stream - audio_stream->stream_index;
    vk_audio_dummy_dev_t *dev = vsf_container_of(audio_stream_base, vk_audio_dummy_dev_t, __stream);
    vk_audio_dummy_playback_ctx_t *playback_ctx = &dev->playback_ctx;

    VSF_AV_ASSERT((audio_stream != NULL) && (stream != NULL));
    switch (evt) {
    case VSF_STREAM_ON_CONNECT:
    case VSF_STREAM_ON_IN:
        if (playback_ctx->is_playing && (stream == audio_stream->stream)) {
            __vsf_audio_dummy_trace(VSF_TRACE_DEBUG, "%d [audio_dummy]: play stream evthandler\r\n", vsf_systimer_get_ms());
            __vk_audio_dummy_playback(dev);
        }
        break;
    }
}

__vsf_component_peda_ifs_entry(__vk_audio_dummy_playback_start, vk_audio_start)
{
    vsf_peda_begin();
    vk_audio_dummy_dev_t *dev = vsf_container_of(&vsf_this, vk_audio_dummy_dev_t, use_as__vk_audio_dev_t);
    vk_audio_dummy_playback_ctx_t *playback_ctx = &dev->playback_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            uint_fast32_t frame_size = audio_stream->format.channel_num
                        * (VSF_AUDIO_DATA_TYPE_BITLEN(audio_stream->format.datatype.value) >> 3);
            VSF_AV_ASSERT(  !playback_ctx->is_playing
                        &&  (frame_size > 0)
                        &&  (audio_stream->format.sample_rate > 0));

            playback_ctx->frame_size = (uint32_t)frame_size;
            playback_ctx->audio_stream = audio_stream;
            playback_ctx->is_playing = true;
            playback_ctx->is_timing = false;
            vsf_callback_timer_init(&playback_ctx->timer);
            playback_ctx->timer.on_timer = __vk_audio_dummy_ontimer;
            audio_stream->stream->rx.param = audio_stream;
            audio_stream->stream->rx.evthandler = __vk_audio_dummy_playback_evthandler;
            vsf_stream_connect_rx(audio_stream->stream);
            if (vsf_stream_get_data_size(audio_stream->stream)) {
                __vk_audio_dummy_playback_evthandler(audio_stream->stream, audio_stream, VSF_STREAM_ON_IN);
            }

            vsf_eda_return(VSF_ERR_NONE);
            break;
        }
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__vk_audio_dummy_playback_stop, vk_audio_stop)
{
    vsf_peda_begin();
    vk_audio_dummy_dev_t *dev = vsf_container_of(&vsf_this, vk_audio_dummy_dev_t, use_as__vk_audio_dev_t);
    vk_audio_dummy_playback_ctx_t *playback_ctx = &dev->playback_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            vsf_stream_t *stream = audio_stream->stream;
            VSF_AV_ASSERT(playback_ctx->is_playing && (stream != NULL));
            vsf_protect_t orig = vsf_protect_int();
                playback_ctx->is_playing = false;
                playback_ctx->is_timing = false;
                playback_ctx->audio_stream = NULL;
            vsf_unprotect_int(orig);
            vsf_callback_timer_remove(&playback_ctx->timer);
            stream->rx.evthandler = NULL;
            stream->rx.param = NULL;
            vsf_stream_disconnect_rx(stream);
            audio_stream->stream = NULL;
            vsf_eda_return(VSF_ERR_NONE);
            break;
        }
    }
    vsf_peda_end();
}
#endif

#if VSF_AUDIO_USE_CAPTURE == ENABLED
__vsf_component_peda_ifs_entry(__vk_audio_dummy_capture_control, vk_audio_control)
{
    vsf_peda_begin();
    switch (evt) {
    case VSF_EVT_INIT:
        vsf_eda_return(VSF_ERR_NOT_SUPPORT);
        break;
    }
    vsf_peda_end();
}

static void __vk_audio_dummy_capture_ontimer(vsf_callback_timer_t *timer)
{
    vk_audio_dummy_capture_ctx_t *capture_ctx = vsf_container_of(timer, vk_audio_dummy_capture_ctx_t, timer);

    __vsf_audio_dummy_trace(VSF_TRACE_DEBUG, "%d [audio_dummy]: capture on_timer\r\n", vsf_systimer_get_ms());

    if (!capture_ctx->is_capturing) {
        return;
    }
    VSF_AV_ASSERT((capture_ctx->audio_stream != NULL) && (capture_ctx->audio_stream->stream != NULL));

    vsf_stream_t *stream = capture_ctx->audio_stream->stream;
    uint_fast32_t frame_size = capture_ctx->frame_size;
    uint_fast32_t remain = capture_ctx->bytes_per_tick;
    while (remain >= frame_size) {
        uint8_t *buffer = NULL;
        uint_fast32_t size = vsf_stream_get_wbuf(stream, &buffer);
        size = (vsf_min(size, remain) / frame_size) * frame_size;
        if (0 == size) {
            break;
        }
        VSF_AV_ASSERT(buffer != NULL);
        memset(buffer, 0, size);
        uint_fast32_t written = vsf_stream_write(stream, NULL, size);
        VSF_AV_ASSERT(written == size);
        remain -= written;
    }
    if (capture_ctx->is_capturing) {
        vsf_callback_timer_add_ms(&capture_ctx->timer, VSF_AUDIO_DUMMY_CFG_CAPTURE_TICK_MS);
    }
}

__vsf_component_peda_ifs_entry(__vk_audio_dummy_capture_start, vk_audio_start)
{
    vsf_peda_begin();
    vk_audio_dummy_dev_t *dev = vsf_container_of(&vsf_this, vk_audio_dummy_dev_t, use_as__vk_audio_dev_t);
    vk_audio_dummy_capture_ctx_t *capture_ctx = &dev->capture_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;
    vk_audio_format_t *audio_format = &audio_stream->format;
    uint_fast32_t frame_size;
    uint_fast32_t frames_per_tick;

    switch (evt) {
    case VSF_EVT_INIT:
        frame_size = audio_format->channel_num * (VSF_AUDIO_DATA_TYPE_BITLEN(audio_format->datatype.value) >> 3);
        frames_per_tick = ((uint_fast32_t)audio_format->sample_rate * VSF_AUDIO_DUMMY_CFG_CAPTURE_TICK_MS) / 10;
        VSF_AV_ASSERT(  !capture_ctx->is_capturing
                    &&  (frame_size > 0)
                    &&  (frames_per_tick > 0));

        capture_ctx->frame_size = (uint32_t)frame_size;
        capture_ctx->bytes_per_tick = (uint32_t)(frames_per_tick * frame_size);
        capture_ctx->audio_stream = audio_stream;
        capture_ctx->is_capturing = true;
        vsf_callback_timer_init(&capture_ctx->timer);
        capture_ctx->timer.on_timer = __vk_audio_dummy_capture_ontimer;
        vsf_stream_connect_tx(audio_stream->stream);
        vsf_callback_timer_add_ms(&capture_ctx->timer, VSF_AUDIO_DUMMY_CFG_CAPTURE_TICK_MS);

        vsf_eda_return(VSF_ERR_NONE);
        break;
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__vk_audio_dummy_capture_stop, vk_audio_stop)
{
    vsf_peda_begin();
    vk_audio_dummy_dev_t *dev = vsf_container_of(&vsf_this, vk_audio_dummy_dev_t, use_as__vk_audio_dev_t);
    vk_audio_dummy_capture_ctx_t *capture_ctx = &dev->capture_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            vsf_stream_t *stream = audio_stream->stream;
            VSF_AV_ASSERT(capture_ctx->is_capturing && (stream != NULL));
            capture_ctx->is_capturing = false;
            capture_ctx->audio_stream = NULL;
            vsf_callback_timer_remove(&capture_ctx->timer);
            stream->tx.evthandler = NULL;
            stream->tx.param = NULL;
            vsf_stream_disconnect_tx(stream);
            audio_stream->stream = NULL;
            vsf_eda_return(VSF_ERR_NONE);
            break;
        }
    }
    vsf_peda_end();
}
#endif

#endif
