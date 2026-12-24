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

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#if VSF_HAL_USE_DEBUG_STREAM == ENABLED
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#endif
#include "hal/arch/__vsf_arch_interface.h"
#include "hal/vsf_hal.h"
#include "service/vsf_service.h"

#include <stdio.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_HEAP_CAPS
#define VSF_HW_HEAP_CAPS (MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

#if VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_REQUEST_RESPONSE
// vsf-qa: allow-hal-mutable-static (singleton ESP-IDF systimer handle)
static esp_timer_handle_t __vsf_espressif_systimer = NULL;
#endif

/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

#if VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_REQUEST_RESPONSE

static void __vsf_espressif_systimer_cb(void *arg)
{
    VSF_UNUSED_PARAM(arg);
    vsf_systimer_timeout_evt_handler(vsf_systimer_get());
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (vsf_systimer_tick_t)esp_timer_get_time();
}

vsf_err_t vsf_systimer_init(void)
{
    if (__vsf_espressif_systimer != NULL) {
        return VSF_ERR_NONE;
    }

    const esp_timer_create_args_t args = {
        .callback = __vsf_espressif_systimer_cb,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "vsf_systimer",
        .skip_unhandled_events = false,
    };
    esp_err_t err = esp_timer_create(&args, &__vsf_espressif_systimer);
    VSF_HAL_ASSERT(err == ESP_OK);
    return (err == ESP_OK) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

vsf_err_t vsf_systimer_start(void)
{
    if (__vsf_espressif_systimer == NULL) {
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

void vsf_systimer_set_idle(void)
{
    if (__vsf_espressif_systimer != NULL) {
        (void)esp_timer_stop(__vsf_espressif_systimer);
    }
}

bool vsf_systimer_set(vsf_systimer_tick_t due)
{
    if (__vsf_espressif_systimer == NULL) {
        return false;
    }

    vsf_systimer_tick_t cur = vsf_systimer_get();
    int32_t diff = (int32_t)(due - cur);
    if (diff <= 0) {
        return false;
    }

    (void)esp_timer_stop(__vsf_espressif_systimer);
    esp_err_t err = esp_timer_start_once(__vsf_espressif_systimer, (uint64_t)(uint32_t)diff);
    return (err == ESP_OK);
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return ((int32_t)(vsf_systimer_get() - due) >= 0);
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)((uint64_t)time_ms * 1000ULL);
}

vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick / 1000UL;
}

void vsf_systimer_prio_set(vsf_arch_prio_t priority)
{
    VSF_UNUSED_PARAM(priority);
}

#endif  // VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_REQUEST_RESPONSE

#if VSF_ARCH_PROVIDE_HEAP == ENABLED

static uint_fast32_t __vsf_espressif_pow2_align(uint_fast32_t alignment)
{
    uint_fast32_t pow2 = sizeof(void *);
    while (pow2 < alignment) {
        pow2 <<= 1;
    }
    return pow2;
}

void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    if (size == 0) {
        size = 1;
    }
    if (alignment <= sizeof(void *)) {
        return heap_caps_malloc(size, VSF_HW_HEAP_CAPS);
    }
    return heap_caps_aligned_alloc(__vsf_espressif_pow2_align(alignment), size, VSF_HW_HEAP_CAPS);
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    return heap_caps_realloc(buffer, size, VSF_HW_HEAP_CAPS);
}

void vsf_arch_heap_free(void *buffer)
{
    if (buffer != NULL) {
        heap_caps_free(buffer);
    }
}

unsigned int vsf_arch_heap_alignment(void)
{
    return sizeof(void *);
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    if (buffer == NULL) {
        return 0;
    }
    return (uint_fast32_t)heap_caps_get_allocated_size(buffer);
}

#if VSF_ARCH_HEAP_HAS_STATISTICS == ENABLED
void vsf_arch_heap_statistics(vsf_arch_heap_statistics_t *statistics)
{
    multi_heap_info_t info;
    if (statistics == NULL) {
        return;
    }
    heap_caps_get_info(&info, VSF_HW_HEAP_CAPS);
    statistics->all_size = (uint32_t)(info.total_free_bytes + info.total_allocated_bytes);
    statistics->used_size = (uint32_t)info.total_allocated_bytes;
}
#endif

#endif  // VSF_ARCH_PROVIDE_HEAP

#if VSF_HAL_USE_DEBUG_STREAM == ENABLED

static void __VSF_DEBUG_STREAM_TX_INIT(void)
{
}

static void __VSF_DEBUG_STREAM_TX_WRITE_BLOCKED(uint8_t *buf, uint_fast32_t size)
{
    if ((buf == NULL) || (size == 0)) {
        return;
    }
    (void)fwrite(buf, 1, size, stdout);
    if (memchr(buf, '\n', size) != NULL) {
        (void)fflush(stdout);
    }
}

#include "hal/driver/common/debug_stream/debug_stream_tx_blocked.inc"

#endif  // VSF_HAL_USE_DEBUG_STREAM

bool vsf_driver_init(void)
{
#if SOC_WIFI_SUPPORTED && VSF_USE_WIFI == ENABLED && VSF_USE_TCPIP == ENABLED
    vsf_esp_wifi_driver_prepare();
#endif
    return true;
}

/* EOF */
