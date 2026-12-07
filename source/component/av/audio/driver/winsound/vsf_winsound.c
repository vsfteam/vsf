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

#if VSF_USE_AUDIO == ENABLED && VSF_AUDIO_USE_WINSOUND == ENABLED

#define __VSF_AUDIO_CLASS_INHERIT__
#define __VSF_WINSOUND_CLASS_IMPLEMENT
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__

#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "./vsf_winsound.h"

#include <Windows.h>

#pragma comment(lib, "winmm.lib")

// Code from MSDN uses original naming conventions

/*============================ MACROS ========================================*/

#if VSF_WINSOUND_CFG_TRACE == ENABLED
#   define __vsf_winsound_trace(...)        vsf_trace(__VA_ARGS__)
#else
#   define __vsf_winsound_trace(...)
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

dcl_vsf_peda_methods(static, __vk_winsound_init)

#if VSF_AUDIO_USE_PLAYBACK == ENABLED
dcl_vsf_peda_methods(static, __vk_winsound_playback_control)
dcl_vsf_peda_methods(static, __vk_winsound_playback_start)
dcl_vsf_peda_methods(static, __vk_winsound_playback_stop)

static void __vk_winsound_playback_irq_thread(void *arg);
#endif

#if VSF_AUDIO_USE_CAPTURE == ENABLED
dcl_vsf_peda_methods(static, __vk_winsound_capture_control)
dcl_vsf_peda_methods(static, __vk_winsound_capture_start)
dcl_vsf_peda_methods(static, __vk_winsound_capture_stop)

static void __vk_winsound_capture_irq_thread(void *arg);
#endif

/*============================ GLOBAL VARIABLES ==============================*/

const vk_audio_drv_t vk_winsound_drv = {
    .init       = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_init),
};

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_AUDIO_USE_PLAYBACK == ENABLED
static const vk_audio_stream_drv_t __vk_winsound_stream_drv_playback = {
    .control    = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_playback_control),
    .start      = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_playback_start),
    .stop       = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_playback_stop),
};
#endif

#if VSF_AUDIO_USE_CAPTURE == ENABLED
static const vk_audio_stream_drv_t __vk_winsound_stream_drv_capture = {
    .control    = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_capture_control),
    .start      = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_capture_start),
    .stop       = (vsf_peda_evthandler_t)vsf_peda_func(__vk_winsound_capture_stop),
};
#endif

/*============================ IMPLEMENTATION ================================*/

__vsf_component_peda_ifs_entry(__vk_winsound_init, vk_audio_init)
{
    vsf_peda_begin();
    vk_winsound_dev_t *dev = vsf_container_of(&vsf_this, vk_winsound_dev_t, use_as__vk_audio_dev_t);
    uint_fast8_t stream_idx = 0;
#if VSF_AUDIO_USE_PLAYBACK == ENABLED
    vk_winsound_playback_ctx_t *playback_ctx = &dev->playback_ctx;
#endif
#if VSF_AUDIO_USE_CAPTURE == ENABLED
    vk_winsound_capture_ctx_t *capture_ctx = &dev->capture_ctx;
#endif

    switch (evt) {
    case VSF_EVT_INIT:
        if (!dev->is_inited) {
            dev->is_inited = true;

            dev->stream = dev->__stream;
#if VSF_AUDIO_USE_PLAYBACK == ENABLED
            playback_ctx->hEvent = CreateEvent(NULL, 0, 0, NULL);
            playback_ctx->volume = 0xFFFFu;
            dev->stream[stream_idx].stream_index = stream_idx;
            dev->stream[stream_idx].dir_in1out0 = 0;
            dev->stream[stream_idx].format.value = 0;
            dev->stream[stream_idx].drv = &__vk_winsound_stream_drv_playback;
            dev->stream[stream_idx].dev = &dev->use_as__vk_audio_dev_t;
            stream_idx++;
            __vsf_arch_irq_init(&playback_ctx->irq_thread, "winsound_play",
                        __vk_winsound_playback_irq_thread, dev->hw_prio);
#endif
#if VSF_AUDIO_USE_CAPTURE == ENABLED
            capture_ctx->hEvent = CreateEvent(NULL, 0, 0, NULL);
            dev->stream[stream_idx].stream_index = stream_idx;
            dev->stream[stream_idx].dir_in1out0 = 1;
            dev->stream[stream_idx].format.value = 0;
            dev->stream[stream_idx].drv = &__vk_winsound_stream_drv_capture;
            dev->stream[stream_idx].dev = &dev->use_as__vk_audio_dev_t;
            stream_idx++;
            __vsf_arch_irq_init(&capture_ctx->irq_thread, "winsound_capture",
                        __vk_winsound_capture_irq_thread, dev->hw_prio);
#endif
            dev->stream_num = stream_idx;
        }
        vsf_eda_return(VSF_ERR_NONE);
        break;
    }
    vsf_peda_end();
}

#if VSF_AUDIO_USE_PLAYBACK == ENABLED
static void __vk_winsound_playback_free_buffers(vk_winsound_playback_ctx_t *playback_ctx)
{
    for (uint_fast8_t i = 0; i < dimof(playback_ctx->buffer); i++) {
        if (playback_ctx->buffer[i].buffer != NULL) {
            vsf_heap_free(playback_ctx->buffer[i].buffer);
            playback_ctx->buffer[i].buffer = NULL;
        }
        playback_ctx->buffer[i].prepared = false;
    }
}

static void __vk_winsound_playback_close_hw(vk_winsound_playback_ctx_t *playback_ctx)
{
    if (playback_ctx->hwo != NULL) {
        waveOutReset(playback_ctx->hwo);
        for (uint_fast8_t i = 0; i < dimof(playback_ctx->buffer); i++) {
            if (playback_ctx->buffer[i].prepared) {
                waveOutUnprepareHeader(playback_ctx->hwo,
                    (LPWAVEHDR)&playback_ctx->buffer[i].header, sizeof(WAVEHDR));
                playback_ctx->buffer[i].prepared = false;
            }
        }
        waveOutClose(playback_ctx->hwo);
        playback_ctx->hwo = NULL;
    }
    playback_ctx->buffer_taken = 0;
    playback_ctx->fill_idx = 0;
    playback_ctx->play_idx = 0;
}

__vsf_component_peda_ifs_entry(__vk_winsound_playback_control, vk_audio_control)
{
    vsf_peda_begin();
    vk_winsound_dev_t *dev = vsf_container_of(&vsf_this, vk_winsound_dev_t, use_as__vk_audio_dev_t);

    switch (evt) {
    case VSF_EVT_INIT:
        if (VSF_AUDIO_CTRL_VOLUME_PERCENTAGE == vsf_local.type) {
            uint16_t vol = vsf_local.value.uval16;
            HWAVEOUT hwo = NULL;
            vsf_protect_t orig = vsf_protect_int();
                dev->playback_ctx.volume = vol;
                if (dev->playback_ctx.is_playing) {
                    hwo = (HWAVEOUT)dev->playback_ctx.hwo;
                }
            vsf_unprotect_int(orig);
            if (hwo != NULL) {
                waveOutSetVolume(hwo, ((DWORD)vol << 16) | (DWORD)vol);
            }
            vsf_eda_return(VSF_ERR_NONE);
        } else {
            vsf_eda_return(VSF_ERR_NOT_SUPPORT);
        }
        break;
    }
    vsf_peda_end();
}

static void __vk_winsound_playback_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    vk_audio_stream_t *audio_stream = param;
    vk_winsound_dev_t *dev = vsf_container_of(audio_stream->dev, vk_winsound_dev_t, use_as__vk_audio_dev_t);
    vk_winsound_playback_ctx_t *playback_ctx = &dev->playback_ctx;

    VSF_AV_ASSERT((audio_stream != NULL) && (stream != NULL));
    switch (evt) {
    case VSF_STREAM_ON_CONNECT:
    case VSF_STREAM_ON_IN:
        if (playback_ctx->is_playing && (stream == audio_stream->stream)) {
            SetEvent(playback_ctx->hEvent);
        }
        break;
    default:
        VSF_AV_ASSERT(false);
        break;
    }
}

static void __vk_winsound_playback_irq_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    vk_winsound_playback_ctx_t *playback_ctx = vsf_container_of(irq_thread, vk_winsound_playback_ctx_t, irq_thread);

    __vsf_arch_irq_set_background(irq_thread);
    while (1) {
        WaitForSingleObject(playback_ctx->hEvent, INFINITE);

        vsf_eda_t *stop_eda = NULL;
        bool is_playing = false;
        __vsf_arch_irq_start(irq_thread);
            stop_eda = playback_ctx->stop_eda;
            is_playing = playback_ctx->is_playing;
        __vsf_arch_irq_end(irq_thread, false);

        if (stop_eda != NULL) {
            __vk_winsound_playback_close_hw(playback_ctx);
            __vsf_arch_irq_start(irq_thread);
                playback_ctx->stop_eda = NULL;
                vsf_eda_post_evt(stop_eda, VSF_EVT_USER);
            __vsf_arch_irq_end(irq_thread, false);
            continue;
        }
        if (!is_playing) {
            continue;
        }
        VSF_AV_ASSERT(playback_ctx->hwo != NULL);

        while (playback_ctx->buffer_taken > 0) {
            vk_winsound_playback_buffer_t *wb = &playback_ctx->buffer[playback_ctx->play_idx];
            WAVEHDR *header = (WAVEHDR *)&wb->header;
            if (!(header->dwFlags & WHDR_DONE)) {
                break;
            }
            playback_ctx->play_idx = (uint8_t)((playback_ctx->play_idx + 1u) % dimof(playback_ctx->buffer));
            playback_ctx->buffer_taken--;
            __vsf_winsound_trace(VSF_TRACE_DEBUG, "%d [winsound]: playback evt %d %p %d\r\n",
                vsf_systimer_get_ms(), header->dwFlags, header, playback_ctx->buffer_taken);
        }

        while (playback_ctx->buffer_taken < dimof(playback_ctx->buffer)) {
            vk_winsound_playback_buffer_t *wb = &playback_ctx->buffer[playback_ctx->fill_idx];
            uint32_t got = 0;

            __vsf_arch_irq_start(irq_thread);
                if (playback_ctx->is_playing) {
                    VSF_AV_ASSERT(  (NULL == playback_ctx->stop_eda)
                                &&  (playback_ctx->audio_stream != NULL)
                                &&  (playback_ctx->audio_stream->stream != NULL));
                    vsf_stream_t *stream = playback_ctx->audio_stream->stream;
                    uint32_t frame_size = playback_ctx->frame_size;
                    uint32_t avail = ((uint32_t)vsf_stream_get_data_size(stream) / frame_size) * frame_size;
                    uint32_t want = 0;

                    if (avail >= playback_ctx->period_bytes) {
                        want = playback_ctx->period_bytes;
                    } else if ((0 == playback_ctx->buffer_taken) && (avail > 0)) {
                        want = avail;
                    } else {
                        vsf_stream_read(stream, NULL, 0);
                    }

                    while (got < want) {
                        uint32_t n = (uint32_t)vsf_stream_read(stream, wb->buffer + got, want - got);
                        if (0 == n) {
                            break;
                        }
                        got += n;
                    }
                    got = (got / frame_size) * frame_size;
                }
            __vsf_arch_irq_end(irq_thread, false);

            if (0 == got) {
                break;
            }

            WAVEHDR *header = (WAVEHDR *)&wb->header;
            header->dwBufferLength = got;
            header->dwFlags &= ~WHDR_DONE;
            if (MMSYSERR_NOERROR != waveOutWrite(playback_ctx->hwo, header, sizeof(WAVEHDR))) {
                break;
            }
            playback_ctx->fill_idx = (uint8_t)((playback_ctx->fill_idx + 1u) % dimof(playback_ctx->buffer));
            playback_ctx->buffer_taken++;
            __vsf_winsound_trace(VSF_TRACE_DEBUG, "%d [winsound]: play stream: %d bytes %p %d\r\n",
                vsf_systimer_get_ms(), got, header, playback_ctx->buffer_taken);
        }
    }
}

__vsf_component_peda_ifs_entry(__vk_winsound_playback_start, vk_audio_start)
{
    vsf_peda_begin();
    vk_winsound_dev_t *dev = vsf_container_of(&vsf_this, vk_winsound_dev_t, use_as__vk_audio_dev_t);
    vk_winsound_playback_ctx_t *playback_ctx = &dev->playback_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            uint8_t bitlen = VSF_AUDIO_DATA_TYPE_BITLEN(audio_stream->format.datatype.value);
            bool format_valid = VSF_AUDIO_DATA_TYPE_IS_INT(audio_stream->format.datatype.value)
                            &&  VSF_AUDIO_DATA_TYPE_IS_LE(audio_stream->format.datatype.value)
                            &&  (audio_stream->format.channel_num > 0)
                            &&  (audio_stream->format.sample_rate > 0)
                            &&  (   ((8 == bitlen) && VSF_AUDIO_DATA_TYPE_IS_UNSIGNED(audio_stream->format.datatype.value))
                                ||  (((16 == bitlen) || (24 == bitlen) || (32 == bitlen)) && VSF_AUDIO_DATA_TYPE_IS_SIGNED(audio_stream->format.datatype.value)));
            WAVEFORMATEX wfx    = {
                .wFormatTag     = WAVE_FORMAT_PCM,
                .nChannels      = audio_stream->format.channel_num,
                .nSamplesPerSec = audio_stream->format.sample_rate * 100,
                .wBitsPerSample = bitlen,
            };

            switch (wfx.wFormatTag) {
            case WAVE_FORMAT_PCM:
                wfx.nBlockAlign     = wfx.nChannels * wfx.wBitsPerSample / 8;
                wfx.nAvgBytesPerSec = wfx.nBlockAlign * wfx.nSamplesPerSec;
                break;
            }

            VSF_AV_ASSERT(  !playback_ctx->is_playing
                        &&  format_valid
                        &&  (wfx.nBlockAlign > 0));

            uint32_t period_frames = (wfx.nSamplesPerSec * VSF_WINSOUND_CFG_PLAYBACK_BUFFER_MS) / 1000u;
            VSF_AV_ASSERT(period_frames > 0);
            playback_ctx->period_bytes = period_frames * wfx.nBlockAlign;

            UINT dev_id = dev->use_playback_dev_id ? (UINT)dev->playback_dev_id : WAVE_MAPPER;
            if (MMSYSERR_NOERROR != waveOutOpen((LPHWAVEOUT)&playback_ctx->hwo, dev_id, &wfx, (DWORD_PTR)playback_ctx->hEvent, 0L, CALLBACK_EVENT)) {
                goto do_return_fail;
            }
            waveOutSetVolume((HWAVEOUT)playback_ctx->hwo,
                ((DWORD)playback_ctx->volume << 16) | (DWORD)playback_ctx->volume);

            for (uint_fast8_t i = 0; i < dimof(playback_ctx->buffer); i++) {
                playback_ctx->buffer[i].buffer = vsf_heap_malloc(playback_ctx->period_bytes);
                if (NULL == playback_ctx->buffer[i].buffer) {
                    VSF_AV_ASSERT(false);
                    goto do_return_fail;
                }
                WAVEHDR *header = (WAVEHDR *)&playback_ctx->buffer[i].header;
                memset(header, 0, sizeof(*header));
                header->lpData = (LPSTR)playback_ctx->buffer[i].buffer;
                header->dwBufferLength = playback_ctx->period_bytes;
                if (MMSYSERR_NOERROR != waveOutPrepareHeader(playback_ctx->hwo, header, sizeof(WAVEHDR))) {
                    goto do_return_fail;
                }
                playback_ctx->buffer[i].prepared = true;
            }

            playback_ctx->frame_size = (uint8_t)wfx.nBlockAlign;
            playback_ctx->fill_idx = 0;
            playback_ctx->play_idx = 0;
            playback_ctx->buffer_taken = 0;
            playback_ctx->stop_eda = NULL;
            playback_ctx->audio_stream = audio_stream;
            playback_ctx->is_playing = true;
            audio_stream->stream->rx.param = audio_stream;
            audio_stream->stream->rx.evthandler = __vk_winsound_playback_evthandler;
            vsf_stream_connect_rx(audio_stream->stream);
            SetEvent(playback_ctx->hEvent);

            vsf_eda_return(VSF_ERR_NONE);
            return;

        do_return_fail:
            __vk_winsound_playback_close_hw(playback_ctx);
            __vk_winsound_playback_free_buffers(playback_ctx);
            audio_stream->stream = NULL;
            vsf_eda_return(VSF_ERR_FAIL);
            return;
        }
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__vk_winsound_playback_stop, vk_audio_stop)
{
    vsf_peda_begin();
    vk_winsound_dev_t *dev = vsf_container_of(&vsf_this, vk_winsound_dev_t, use_as__vk_audio_dev_t);
    vk_winsound_playback_ctx_t *playback_ctx = &dev->playback_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            vsf_stream_t *stream = audio_stream->stream;
            VSF_AV_ASSERT(  playback_ctx->is_playing
                        &&  (stream != NULL)
                        &&  (NULL == playback_ctx->stop_eda));
            stream->rx.evthandler = NULL;
            stream->rx.param = NULL;
            vsf_stream_disconnect_rx(stream);
            vsf_protect_t orig = vsf_protect_int();
                playback_ctx->is_playing = false;
                playback_ctx->audio_stream = NULL;
                playback_ctx->stop_eda = vsf_eda_get_cur();
            vsf_unprotect_int(orig);
            SetEvent(playback_ctx->hEvent);
            break;
        }
    case VSF_EVT_USER:
        __vk_winsound_playback_free_buffers(playback_ctx);
        audio_stream->stream = NULL;
        vsf_eda_return(VSF_ERR_NONE);
        break;
    }
    vsf_peda_end();
}
#endif

#if VSF_AUDIO_USE_CAPTURE == ENABLED
__vsf_component_peda_ifs_entry(__vk_winsound_capture_control, vk_audio_control)
{
    vsf_peda_begin();
    switch (evt) {
    case VSF_EVT_INIT:
        vsf_eda_return(VSF_ERR_NOT_SUPPORT);
        break;
    }
    vsf_peda_end();
}

static void __vk_winsound_capture_free_buffers(vk_winsound_capture_ctx_t *capture_ctx)
{
    for (uint_fast8_t i = 0; i < dimof(capture_ctx->buffer); i++) {
        if (capture_ctx->buffer[i].buffer != NULL) {
            vsf_heap_free(capture_ctx->buffer[i].buffer);
            capture_ctx->buffer[i].buffer = NULL;
        }
        capture_ctx->buffer[i].prepared = false;
    }
}

static void __vk_winsound_capture_close_hw(vk_winsound_capture_ctx_t *capture_ctx)
{
    if (capture_ctx->hwi != NULL) {
        waveInStop(capture_ctx->hwi);
        waveInReset(capture_ctx->hwi);
        for (uint_fast8_t i = 0; i < dimof(capture_ctx->buffer); i++) {
            if (capture_ctx->buffer[i].prepared) {
                waveInUnprepareHeader(capture_ctx->hwi,
                    (LPWAVEHDR)&capture_ctx->buffer[i].header, sizeof(WAVEHDR));
                capture_ctx->buffer[i].prepared = false;
            }
        }
        waveInClose(capture_ctx->hwi);
        capture_ctx->hwi = NULL;
    }
    capture_ctx->next_buffer = 0;
}

static void __vk_winsound_capture_irq_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    vk_winsound_capture_ctx_t *capture_ctx = vsf_container_of(irq_thread, vk_winsound_capture_ctx_t, irq_thread);

    __vsf_arch_irq_set_background(irq_thread);
    while (1) {
        WaitForSingleObject(capture_ctx->hEvent, INFINITE);

        vsf_eda_t *stop_eda = NULL;
        bool is_capturing = false;
        __vsf_arch_irq_start(irq_thread);
            stop_eda = capture_ctx->stop_eda;
            is_capturing = capture_ctx->is_capturing;
        __vsf_arch_irq_end(irq_thread, false);

        if (stop_eda != NULL) {
            __vk_winsound_capture_close_hw(capture_ctx);
            __vsf_arch_irq_start(irq_thread);
                capture_ctx->stop_eda = NULL;
                vsf_eda_post_evt(stop_eda, VSF_EVT_USER);
            __vsf_arch_irq_end(irq_thread, false);
            continue;
        }
        if (!is_capturing) {
            continue;
        }
        VSF_AV_ASSERT(capture_ctx->hwi != NULL);

        while (1) {
            vk_winsound_capture_buffer_t *wb = &capture_ctx->buffer[capture_ctx->next_buffer];
            WAVEHDR *header = (WAVEHDR *)&wb->header;
            if (!(header->dwFlags & WHDR_DONE)) {
                break;
            }

            uint_fast32_t size = header->dwBytesRecorded;
            bool keep_running = false;
            __vsf_arch_irq_start(irq_thread);
                if (capture_ctx->is_capturing) {
                    VSF_AV_ASSERT(  (NULL == capture_ctx->stop_eda)
                                &&  (capture_ctx->audio_stream != NULL)
                                &&  (capture_ctx->audio_stream->stream != NULL));
                    keep_running = true;
                    if (size > 0) {
                        vsf_stream_write(capture_ctx->audio_stream->stream, wb->buffer, size);
                    }
                }
            __vsf_arch_irq_end(irq_thread, false);

            if (!keep_running) {
                break;
            }

            header->dwFlags &= ~WHDR_DONE;
            header->dwBytesRecorded = 0;
            header->dwBufferLength = capture_ctx->buffer_size;
            if (MMSYSERR_NOERROR != waveInAddBuffer(capture_ctx->hwi, header, sizeof(WAVEHDR))) {
                break;
            }
            capture_ctx->next_buffer = (uint8_t)((capture_ctx->next_buffer + 1u) % dimof(capture_ctx->buffer));
        }
    }
}

__vsf_component_peda_ifs_entry(__vk_winsound_capture_start, vk_audio_start)
{
    vsf_peda_begin();
    vk_winsound_dev_t *dev = vsf_container_of(&vsf_this, vk_winsound_dev_t, use_as__vk_audio_dev_t);
    vk_winsound_capture_ctx_t *capture_ctx = &dev->capture_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            uint8_t bitlen = VSF_AUDIO_DATA_TYPE_BITLEN(audio_stream->format.datatype.value);
            bool format_valid = VSF_AUDIO_DATA_TYPE_IS_INT(audio_stream->format.datatype.value)
                            &&  VSF_AUDIO_DATA_TYPE_IS_LE(audio_stream->format.datatype.value)
                            &&  (audio_stream->format.channel_num > 0)
                            &&  (audio_stream->format.sample_rate > 0)
                            &&  (   ((8 == bitlen) && VSF_AUDIO_DATA_TYPE_IS_UNSIGNED(audio_stream->format.datatype.value))
                                ||  (((16 == bitlen) || (24 == bitlen) || (32 == bitlen)) && VSF_AUDIO_DATA_TYPE_IS_SIGNED(audio_stream->format.datatype.value)));
            WAVEFORMATEX wfx    = {
                .wFormatTag     = WAVE_FORMAT_PCM,
                .nChannels      = audio_stream->format.channel_num,
                .nSamplesPerSec = audio_stream->format.sample_rate * 100,
                .wBitsPerSample = bitlen,
            };

            switch (wfx.wFormatTag) {
            case WAVE_FORMAT_PCM:
                wfx.nBlockAlign     = wfx.nChannels * wfx.wBitsPerSample / 8;
                wfx.nAvgBytesPerSec = wfx.nBlockAlign * wfx.nSamplesPerSec;
                break;
            }

            VSF_AV_ASSERT(  !capture_ctx->is_capturing
                        &&  format_valid
                        &&  (wfx.nBlockAlign > 0));

            uint_fast32_t buffer_size = vsf_stream_get_buff_size(audio_stream->stream) / dimof(capture_ctx->buffer);
            buffer_size = (buffer_size / wfx.nBlockAlign) * wfx.nBlockAlign;
            VSF_AV_ASSERT(buffer_size > 0);

            UINT dev_id = dev->use_capture_dev_id ? (UINT)dev->capture_dev_id : WAVE_MAPPER;
            if (MMSYSERR_NOERROR != waveInOpen((LPHWAVEIN)&capture_ctx->hwi, dev_id, &wfx, (DWORD_PTR)capture_ctx->hEvent, 0L, CALLBACK_EVENT)) {
                goto do_return_fail;
            }

            for (uint_fast8_t i = 0; i < dimof(capture_ctx->buffer); i++) {
                capture_ctx->buffer[i].buffer = vsf_heap_malloc(buffer_size);
                if (NULL == capture_ctx->buffer[i].buffer) {
                    VSF_AV_ASSERT(false);
                    goto do_return_fail;
                }
                WAVEHDR *header = (WAVEHDR *)&capture_ctx->buffer[i].header;
                memset(header, 0, sizeof(*header));
                header->lpData = (LPSTR)capture_ctx->buffer[i].buffer;
                header->dwBufferLength = (DWORD)buffer_size;
                if (MMSYSERR_NOERROR != waveInPrepareHeader(capture_ctx->hwi, header, sizeof(WAVEHDR))) {
                    goto do_return_fail;
                }
                capture_ctx->buffer[i].prepared = true;
                if (MMSYSERR_NOERROR != waveInAddBuffer(capture_ctx->hwi, header, sizeof(WAVEHDR))) {
                    goto do_return_fail;
                }
            }

            capture_ctx->buffer_size = (uint32_t)buffer_size;
            capture_ctx->audio_stream = audio_stream;
            capture_ctx->next_buffer = 0;
            capture_ctx->stop_eda = NULL;

            audio_stream->stream->tx.param = audio_stream;
            audio_stream->stream->tx.evthandler = NULL;
            vsf_stream_connect_tx(audio_stream->stream);

            capture_ctx->is_capturing = true;
            if (MMSYSERR_NOERROR != waveInStart(capture_ctx->hwi)) {
                capture_ctx->is_capturing = false;
                vsf_stream_disconnect_tx(audio_stream->stream);
                goto do_return_fail;
            }

            __vsf_winsound_trace(VSF_TRACE_DEBUG, "%d [winsound]: capture started %d Hz %d ch %d bit, %d bytes x %d\r\n",
                vsf_systimer_get_ms(), (int)wfx.nSamplesPerSec, (int)wfx.nChannels, (int)wfx.wBitsPerSample,
                (int)buffer_size, (int)dimof(capture_ctx->buffer));

            vsf_eda_return(VSF_ERR_NONE);
            return;

        do_return_fail:
            __vk_winsound_capture_close_hw(capture_ctx);
            __vk_winsound_capture_free_buffers(capture_ctx);
            audio_stream->stream = NULL;
            vsf_eda_return(VSF_ERR_FAIL);
            return;
        }
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__vk_winsound_capture_stop, vk_audio_stop)
{
    vsf_peda_begin();
    vk_winsound_dev_t *dev = vsf_container_of(&vsf_this, vk_winsound_dev_t, use_as__vk_audio_dev_t);
    vk_winsound_capture_ctx_t *capture_ctx = &dev->capture_ctx;
    vk_audio_stream_t *audio_stream = vsf_local.audio_stream;

    switch (evt) {
    case VSF_EVT_INIT: {
            VSF_AV_ASSERT(  capture_ctx->is_capturing
                        &&  (audio_stream->stream != NULL)
                        &&  (NULL == capture_ctx->stop_eda));
            vsf_protect_t orig = vsf_protect_int();
                capture_ctx->is_capturing = false;
                capture_ctx->audio_stream = NULL;
                capture_ctx->stop_eda = vsf_eda_get_cur();
            vsf_unprotect_int(orig);
            SetEvent(capture_ctx->hEvent);
            break;
        }
    case VSF_EVT_USER: {
            vsf_stream_t *stream = audio_stream->stream;
            VSF_AV_ASSERT(stream != NULL);
            __vk_winsound_capture_free_buffers(capture_ctx);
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
