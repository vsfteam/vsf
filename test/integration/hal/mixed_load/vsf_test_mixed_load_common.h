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

#ifndef __VSF_TEST_MIXED_LOAD_COMMON_H__
#define __VSF_TEST_MIXED_LOAD_COMMON_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_spec_runner.h"
#include "component/test/vsf_test/vsf_test.h"
#include "vsf_test_hal_spec_flash.h"

#if defined(__has_include)
#if __has_include("FreeRTOS.h")
#include "FreeRTOS.h"
#include "task.h"
#elif __has_include("freertos/FreeRTOS.h")
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif
#elif defined(__FREERTOS__)
#include "FreeRTOS.h"
#include "task.h"
#endif

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED)

#include <string.h>

/*============================ MACROS ========================================*/

#if defined(VSF_ARCH_RTOS_MODEL_CONCURRENT) || defined(configUSE_PREEMPTION) || defined(tskKERNEL_VERSION_NUMBER)
#define __VSF_TEST_MIXED_LOAD_HAS_FREERTOS 1
#else
#define __VSF_TEST_MIXED_LOAD_HAS_FREERTOS 0
#endif

#if (VSF_USE_HEAP == ENABLED) && (VSF_HEAP_CFG_STATISTICS == ENABLED) && \
    ((VSF_USE_ARCH_HEAP != ENABLED) || (VSF_ARCH_HEAP_HAS_STATISTICS == ENABLED))
#define __VSF_TEST_MIXED_LOAD_HAS_HEAP_STATS 1
#else
#define __VSF_TEST_MIXED_LOAD_HAS_HEAP_STATS 0
#endif

#if VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE == ENABLED
#define __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE 1
#else
#define __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE 0
#endif

#if VSF_OS_CFG_PRIORITY_NUM >= 3
#define __VSF_TEST_MIXED_LOAD_TIMER_PRIO  vsf_prio_2
#define __VSF_TEST_MIXED_LOAD_PERIPH_PRIO vsf_prio_1
#define __VSF_TEST_MIXED_LOAD_BG_PRIO     vsf_prio_0
#elif VSF_OS_CFG_PRIORITY_NUM >= 2
#define __VSF_TEST_MIXED_LOAD_TIMER_PRIO  vsf_prio_1
#define __VSF_TEST_MIXED_LOAD_PERIPH_PRIO vsf_prio_1
#define __VSF_TEST_MIXED_LOAD_BG_PRIO     vsf_prio_0
#else
#define __VSF_TEST_MIXED_LOAD_TIMER_PRIO  vsf_prio_0
#define __VSF_TEST_MIXED_LOAD_PERIPH_PRIO vsf_prio_0
#define __VSF_TEST_MIXED_LOAD_BG_PRIO     vsf_prio_0
#endif

#if (VSF_HAL_USE_USART == ENABLED) && defined(VSF_HW_USART_CTRL_SET_LOOPBACK)
#define __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK 1
#else
#define __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK 0
#endif

#define VSF_TEST_MIXED_LOAD_DEFAULT_DUR_MS 3000u
#define VSF_TEST_MIXED_LOAD_MIN_DUR_MS     50u
#define VSF_TEST_MIXED_LOAD_MAX_DUR_MS     290000u
#define VSF_TEST_MIXED_LOAD_SUITE_TMO_MS   300000u
#define VSF_TEST_MIXED_LOAD_PERIOD_MS      5u
#define VSF_TEST_MIXED_LOAD_FLASH_MS       2u
#define VSF_TEST_MIXED_LOAD_PERIPH_PACE_MS 1u
#define VSF_TEST_MIXED_LOAD_STOP_GUARD_MS  500u
#define VSF_TEST_MIXED_LOAD_MAX_STALL_US   100000u
#define VSF_TEST_MIXED_LOAD_HEAP_SLOTS     4u
#define VSF_TEST_MIXED_LOAD_STACK_MIN_B    512u
#define VSF_TEST_MIXED_LOAD_XFER_LEN       64u
#define VSF_TEST_MIXED_LOAD_FLASH_CHUNK    256u
#define VSF_TEST_MIXED_LOAD_FLASH_CHUNKS   4u
#define VSF_TEST_MIXED_LOAD_USART_BAUD     2000000UL
#define VSF_TEST_MIXED_LOAD_SPI_HZ         10000000UL

#define VSF_TEST_MIXED_LOAD_EVT_PING       (VSF_EVT_USER + 1)
#define VSF_TEST_MIXED_LOAD_EVT_PONG       (VSF_EVT_USER + 2)
#define VSF_TEST_MIXED_LOAD_EVT_STOP       (VSF_EVT_USER + 3)
#define VSF_TEST_MIXED_LOAD_EVT_DMA_CPL    (VSF_EVT_USER + 4)
#define VSF_TEST_MIXED_LOAD_EVT_USART_TX   (VSF_EVT_USER + 5)
#define VSF_TEST_MIXED_LOAD_EVT_USART_RX   (VSF_EVT_USER + 6)
#define VSF_TEST_MIXED_LOAD_EVT_SPI_CPL    (VSF_EVT_USER + 7)
#define VSF_TEST_MIXED_LOAD_EVT_WKR_DONE   (VSF_EVT_USER + 8)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_test_mixed_load_periph_kind_t {
    VSF_TEST_MIXED_LOAD_PERIPH_NONE = 0,
    VSF_TEST_MIXED_LOAD_PERIPH_DMA,
    VSF_TEST_MIXED_LOAD_PERIPH_USART,
    VSF_TEST_MIXED_LOAD_PERIPH_SPI,
} vsf_test_mixed_load_periph_kind_t;

typedef struct vsf_test_mixed_load_slot_t {
    uint8_t *ptr;
    uint16_t size;
    uint8_t seed;
} vsf_test_mixed_load_slot_t;

#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
typedef struct vsf_test_mixed_load_msg_t {
    implement(vsf_slist_node_t) uint32_t seq;
} vsf_test_mixed_load_msg_t;
#endif

typedef struct vsf_test_mixed_load_state_t {
    vsf_teda_t timer_teda;
    vsf_teda_t periph_teda;
    vsf_teda_t flash_teda;
    vsf_eda_t bg_eda;
    vsf_test_ctx_t *runner;

#if __VSF_TEST_MIXED_LOAD_HAS_MSG_QUEUE
    vsf_msg_queue_t req_queue;
    vsf_msg_queue_t rsp_queue;
    vsf_test_mixed_load_msg_t msg_node;
#endif

    vsf_test_mixed_load_slot_t slots[VSF_TEST_MIXED_LOAD_HEAP_SLOTS];

    const vsf_test_inst_t *periph_inst;
    vsf_test_mixed_load_periph_kind_t periph_kind;
    uint8_t periph_tx_buf[VSF_TEST_MIXED_LOAD_XFER_LEN] VSF_CAL_ALIGN(16);
    uint8_t periph_rx_buf[VSF_TEST_MIXED_LOAD_XFER_LEN] VSF_CAL_ALIGN(16);
    uint32_t periph_expected_crc;
    uint32_t periph_xfers;
    uint32_t periph_err;
    uint8_t dma_ch;
    bool dma_acquired;
    bool periph_inited;
    bool periph_inflight;
    bool usart_tx_cpl;
    bool usart_rx_cpl;
    bool periph_active;
    bool periph_stopped;
    bool periph_stopping;

    const vsf_test_inst_t *flash_inst;
    const vsf_board_flash_test_region_t *flash_region;
    uint8_t flash_buf[VSF_TEST_MIXED_LOAD_FLASH_CHUNK] VSF_CAL_ALIGN(16);
    uint32_t flash_ref_crc[VSF_TEST_MIXED_LOAD_FLASH_CHUNKS];
    uint32_t flash_chunk_len;
    uint32_t flash_chunk_cnt;
    uint32_t flash_reads;
    uint32_t flash_err;
    bool flash_inited;
    bool flash_active;
    bool flash_stopped;
    bool flash_stopping;

    uint32_t dur_ms;
    uint32_t actual_dur_ms;
    uint64_t load_start_us;
    uint64_t last_tick_us;
    uint32_t ticks;
    uint32_t max_jitter_us;
    uint32_t stall_count;

    uint32_t alloc_cycles;
    uint32_t heap_corrupt;
    uint32_t heap_alloc_fail;
    uint32_t heap_before;
    uint32_t heap_after;

    uint32_t tx_seq;
    uint32_t expected_bg_seq;
    uint32_t expected_pong_seq;
    uint32_t seq_ok;
    uint32_t seq_err;
    uint32_t bg_err;

    uint32_t min_stack_hwm;
    bool has_stack_hwm;
    bool ping_in_flight;
    bool bg_active;
    bool bg_stopped;
    bool stopping;
    bool settling;
    bool finished;
} vsf_test_mixed_load_state_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern vsf_test_mixed_load_state_t __vsf_test_mixed_load_state;

/*============================ PROTOTYPES ====================================*/

extern bool __vsf_test_mixed_load_periph_setup(vsf_test_mixed_load_state_t *state);
extern void __vsf_test_mixed_load_periph_teardown(vsf_test_mixed_load_state_t *state);
extern void __vsf_test_mixed_load_periph_handler(vsf_eda_t *eda, vsf_evt_t evt);
extern bool __vsf_test_mixed_load_flash_setup(vsf_test_mixed_load_state_t *state);
extern void __vsf_test_mixed_load_flash_teardown(vsf_test_mixed_load_state_t *state);
extern void __vsf_test_mixed_load_flash_handler(vsf_eda_t *eda, vsf_evt_t evt);

/*============================ IMPLEMENTATION ================================*/

static inline uint64_t __vsf_test_mixed_load_now_us(void)
{
    if (vsf_test_has_uptime()) {
        return vsf_test_uptime_us();
    }
    return (uint64_t)vsf_systimer_get_us();
}

static inline uint32_t __vsf_test_mixed_load_fnv1a(const uint8_t *buf, size_t len)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0u; i < len; i++) {
        hash ^= (uint32_t)buf[i];
        hash *= 16777619u;
    }
    return hash;
}

static inline void __vsf_test_mixed_load_sample_stack(vsf_test_mixed_load_state_t *state)
{
#if __VSF_TEST_MIXED_LOAD_HAS_FREERTOS
    UBaseType_t hwm = uxTaskGetStackHighWaterMark(NULL);
    uint32_t hwm_bytes = (uint32_t)hwm * (uint32_t)sizeof(StackType_t);
    if (!state->has_stack_hwm || (hwm_bytes < state->min_stack_hwm)) {
        state->min_stack_hwm = hwm_bytes;
        state->has_stack_hwm = true;
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static inline const vsf_test_inst_t *__vsf_test_mixed_load_find_inst(vsf_test_ctx_t *runner, const char *cap_tag)
{
    if ((runner == NULL) || (runner->engine == NULL) || (cap_tag == NULL)) {
        return NULL;
    }
    const vsf_test_t *eng = runner->engine;
    for (uint16_t i = 0u; i < eng->instance_count; i++) {
        const vsf_test_inst_t *inst = eng->instances[i];
        if ((inst != NULL) && (inst->cap_tag != NULL) && (inst->handle != NULL) &&
            (strcmp(inst->cap_tag, cap_tag) == 0)) {
            return inst;
        }
    }
    return NULL;
}

static inline void __vsf_test_mixed_load_hw_cfg(vsf_test_ctx_t *runner, const vsf_test_inst_t *inst, bool init)
{
    if ((runner == NULL) || (runner->engine == NULL) || (runner->engine->port == NULL) ||
        (runner->engine->port->hw_config == NULL) || (inst == NULL)) {
        return;
    }
    runner->engine->port->hw_config(runner->engine->port->target, inst->cap_tag, inst, init);
}

static inline void __vsf_test_mixed_load_fill_slot(uint8_t *buf, uint16_t size, uint8_t seed)
{
    for (uint16_t i = 0u; i < size; i++) {
        buf[i] = (uint8_t)((uint32_t)seed + ((uint32_t)i * 13u));
    }
}

static inline bool __vsf_test_mixed_load_verify_slot(const uint8_t *buf, uint16_t size, uint8_t seed)
{
    for (uint16_t i = 0u; i < size; i++) {
        uint8_t expected = (uint8_t)((uint32_t)seed + ((uint32_t)i * 13u));
        if (buf[i] != expected) {
            return false;
        }
    }
    return true;
}

static inline uint32_t __vsf_test_mixed_load_heap_free_bytes(void)
{
#if __VSF_TEST_MIXED_LOAD_HAS_HEAP_STATS
    vsf_heap_statistics_t stats;
    memset(&stats, 0, sizeof(stats));
    vsf_heap_statistics(&stats);
    return (stats.all_size >= stats.used_size) ? (stats.all_size - stats.used_size) : 0u;
#else
    return 0u;
#endif
}

static inline void __vsf_test_mixed_load_flush_slots(vsf_test_mixed_load_state_t *state)
{
#if VSF_USE_HEAP == ENABLED
    for (uint32_t i = 0u; i < VSF_TEST_MIXED_LOAD_HEAP_SLOTS; i++) {
        vsf_test_mixed_load_slot_t *slot = &state->slots[i];
        if (slot->ptr != NULL) {
            if (!__vsf_test_mixed_load_verify_slot(slot->ptr, slot->size, slot->seed)) {
                state->heap_corrupt++;
            }
            vsf_heap_free(slot->ptr);
            slot->ptr = NULL;
            slot->size = 0u;
            slot->seed = 0u;
        }
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static inline void __vsf_test_mixed_load_heap_step(vsf_test_mixed_load_state_t *state)
{
#if VSF_USE_HEAP == ENABLED
    static const uint16_t sizes[] = {
        32u, 48u, 64u, 96u, 128u, 192u, 256u,
    };
    uint32_t idx = state->alloc_cycles % VSF_TEST_MIXED_LOAD_HEAP_SLOTS;
    vsf_test_mixed_load_slot_t *slot = &state->slots[idx];

    if (slot->ptr != NULL) {
        if (!__vsf_test_mixed_load_verify_slot(slot->ptr, slot->size, slot->seed)) {
            state->heap_corrupt++;
        }
        vsf_heap_free(slot->ptr);
        slot->ptr = NULL;
        slot->size = 0u;
        slot->seed = 0u;
    }

    uint16_t size = sizes[state->alloc_cycles % dimof(sizes)];
    uint8_t *buf = (uint8_t *)vsf_heap_malloc(size);
    if (buf == NULL) {
        state->heap_alloc_fail++;
    } else {
        uint8_t seed = (uint8_t)((state->alloc_cycles * 37u + 0x5Au) & 0xFFu);
        __vsf_test_mixed_load_fill_slot(buf, size, seed);
        slot->ptr = buf;
        slot->size = size;
        slot->seed = seed;
    }
    state->alloc_cycles++;
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static inline void __vsf_test_mixed_load_fill_xfer(vsf_test_mixed_load_state_t *state, uint32_t seq)
{
    const size_t body_len = VSF_TEST_MIXED_LOAD_XFER_LEN - sizeof(uint32_t);
    uint32_t x = (seq * 0x9E3779B9u) ^ 0xA55AA55Au;
    for (size_t i = 0u; i < body_len; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state->periph_tx_buf[i] = (uint8_t)((x ^ (uint32_t)i) & 0xFFu);
    }

    uint32_t crc = __vsf_test_mixed_load_fnv1a(state->periph_tx_buf, body_len);
    state->periph_expected_crc = crc;
    state->periph_tx_buf[body_len + 0u] = (uint8_t)(crc & 0xFFu);
    state->periph_tx_buf[body_len + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    state->periph_tx_buf[body_len + 2u] = (uint8_t)((crc >> 16) & 0xFFu);
    state->periph_tx_buf[body_len + 3u] = (uint8_t)((crc >> 24) & 0xFFu);
    memset(state->periph_rx_buf, 0, sizeof(state->periph_rx_buf));
}

static inline bool __vsf_test_mixed_load_verify_xfer(const vsf_test_mixed_load_state_t *state, bool check_rx)
{
    const size_t body_len = VSF_TEST_MIXED_LOAD_XFER_LEN - sizeof(uint32_t);
    if (!check_rx) {
        return __vsf_test_mixed_load_fnv1a(state->periph_tx_buf, body_len) == state->periph_expected_crc;
    }
    if (memcmp(state->periph_rx_buf, state->periph_tx_buf, VSF_TEST_MIXED_LOAD_XFER_LEN) != 0) {
        return false;
    }
    uint32_t rx_crc = __vsf_test_mixed_load_fnv1a(state->periph_rx_buf, body_len);
    uint32_t trailer = (uint32_t)state->periph_rx_buf[body_len + 0u] |
                       ((uint32_t)state->periph_rx_buf[body_len + 1u] << 8) |
                       ((uint32_t)state->periph_rx_buf[body_len + 2u] << 16) |
                       ((uint32_t)state->periph_rx_buf[body_len + 3u] << 24);
    return (rx_crc == state->periph_expected_crc) && (trailer == state->periph_expected_crc);
}

#endif /* (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == \
          ENABLED) */

#endif /* __VSF_TEST_MIXED_LOAD_COMMON_H__ */
