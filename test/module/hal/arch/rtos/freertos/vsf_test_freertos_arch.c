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

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#if defined(__has_include)
#if __has_include("FreeRTOS.h")
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#elif __has_include("freertos/FreeRTOS.h")
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#endif
#elif defined(__FREERTOS__)
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#endif

#if defined(VSF_ARCH_RTOS_MODEL_CONCURRENT) || defined(configUSE_PREEMPTION)

#if defined(__has_include)
#if __has_include("driver/gptimer.h")
#include "driver/gptimer.h"
#endif
#if __has_include("esp_timer.h")
#include "esp_timer.h"
#endif
#if __has_include("esp_rom_sys.h")
#include "esp_rom_sys.h"
#endif
#endif

#include <string.h>

/*============================ MACROS ========================================*/

#if defined(__has_include)
#if __has_include("driver/gptimer.h")
#define __VSF_TEST_FREERTOS_HAS_GPTIMER 1
#else
#define __VSF_TEST_FREERTOS_HAS_GPTIMER 0
#endif
#if __has_include("esp_timer.h")
#define __VSF_TEST_FREERTOS_HAS_ESP_TIMER 1
#else
#define __VSF_TEST_FREERTOS_HAS_ESP_TIMER 0
#endif
#if __has_include("esp_rom_sys.h")
#define __VSF_TEST_FREERTOS_HAS_ESP_ROM 1
#else
#define __VSF_TEST_FREERTOS_HAS_ESP_ROM 0
#endif
#else
#define __VSF_TEST_FREERTOS_HAS_GPTIMER   0
#define __VSF_TEST_FREERTOS_HAS_ESP_TIMER 0
#define __VSF_TEST_FREERTOS_HAS_ESP_ROM   0
#endif

#define __VSF_TEST_FREERTOS_CONC_COUNT        100u
#define __VSF_TEST_FREERTOS_LAT_SAMPLES       50u
#define __VSF_TEST_FREERTOS_BG_SAMPLES        50u
#define __VSF_TEST_FREERTOS_PERIOD_MS         5u
#define __VSF_TEST_FREERTOS_DT_MIN_US         4000u
#define __VSF_TEST_FREERTOS_P95_MAX_US        8000u
#define __VSF_TEST_FREERTOS_LAT_MAX_US        15000u
#define __VSF_TEST_FREERTOS_BG_LAT_MAX_US     20000u
#define __VSF_TEST_FREERTOS_STACK_FLOOR_BYTES 256u

#define __VSF_TEST_FREERTOS_EVT_TASK_POST     (VSF_EVT_USER + 1)
#define __VSF_TEST_FREERTOS_EVT_ISR_POST      (VSF_EVT_USER + 2)
#define __VSF_TEST_FREERTOS_EVT_ORDER_PING    (VSF_EVT_USER + 3)
#define __VSF_TEST_FREERTOS_EVT_AFFINITY_PING (VSF_EVT_USER + 4)

#ifdef VSF_ARCH_RTOS_CFG_CORE_ID
#define __VSF_TEST_FREERTOS_EXPECTED_CORE ((int)(VSF_ARCH_RTOS_CFG_CORE_ID))
#else
#define __VSF_TEST_FREERTOS_EXPECTED_CORE 0
#endif

#if VSF_OS_CFG_PRIORITY_NUM >= 3
#define __VSF_TEST_FREERTOS_HIGH_PRIO vsf_prio_2
#define __VSF_TEST_FREERTOS_MID_PRIO  vsf_prio_1
#define __VSF_TEST_FREERTOS_LOW_PRIO  vsf_prio_0
#elif VSF_OS_CFG_PRIORITY_NUM == 2
#define __VSF_TEST_FREERTOS_HIGH_PRIO vsf_prio_1
#define __VSF_TEST_FREERTOS_MID_PRIO  vsf_prio_1
#define __VSF_TEST_FREERTOS_LOW_PRIO  vsf_prio_0
#else
#define __VSF_TEST_FREERTOS_HIGH_PRIO vsf_prio_0
#define __VSF_TEST_FREERTOS_MID_PRIO  vsf_prio_0
#define __VSF_TEST_FREERTOS_LOW_PRIO  vsf_prio_0
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_freertos_arch_state_t {
    vsf_teda_t main_teda;
    vsf_eda_t aux_eda_hi;
    vsf_eda_t aux_eda_mid;
    vsf_eda_t aux_eda_lo;
    vsf_test_ctx_t *tc;
    uint16_t case_idx;

    /* Case 0: concurrent ISR + FreeRTOS task post */
    TaskHandle_t poster_task;
    volatile uint32_t task_posted;
    volatile uint32_t task_post_err;
    volatile uint32_t isr_posted;
    volatile uint32_t isr_post_err;
    volatile uint32_t task_rx;
    volatile uint32_t isr_rx;
    volatile bool task_done;
    volatile bool isr_done;
#if __VSF_TEST_FREERTOS_HAS_GPTIMER
    gptimer_handle_t gptimer;
    bool gptimer_started;
    bool gptimer_enabled;
#else
    TimerHandle_t sw_timer;
#endif

    /* Case 1: wakeup order & latency bound */
    uint32_t lat_samples[__VSF_TEST_FREERTOS_LAT_SAMPLES];
    uint32_t lat_count;
    uint64_t t0_us;
    uint8_t order_log[2];
    volatile uint8_t order_idx;
    volatile bool order_ready;

    /* Case 2: core affinity & stack watermark */
    int main_task_core;
    uint32_t main_task_hwm;
    volatile int eda_cores[3];
    volatile uint32_t eda_hwm_bytes[3];
    volatile uint8_t eda_probe_done_mask;

    /* Case 3: background CPU load */
    TaskHandle_t bg_task;
    volatile bool bg_stop;
    volatile bool bg_done;
    volatile uint32_t bg_burn_acc;
    uint32_t bg_rx_count;
    uint32_t bg_min_us;
    uint32_t bg_max_us;
    uint32_t bg_stop_waits;
} vsf_test_freertos_arch_state_t;

/*============================ PROTOTYPES ====================================*/

static uint64_t __vsf_test_freertos_now_us(void);
static int __vsf_test_freertos_core_id(void);
static uint32_t __vsf_test_freertos_stack_hwm_bytes(void);
static void __vsf_test_freertos_cleanup_resources(vsf_test_freertos_arch_state_t *state);
static void __vsf_test_freertos_sort_u32(uint32_t *arr, uint32_t count);

#if __VSF_TEST_FREERTOS_HAS_GPTIMER
static bool __vsf_test_freertos_gptimer_cb(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata,
                                           void *user_data);
#else
static void __vsf_test_freertos_sw_timer_cb(TimerHandle_t timer);
#endif
static void __vsf_test_freertos_poster_task(void *arg);
static void __vsf_test_freertos_bg_load_task(void *arg);

static void __vsf_test_freertos_case0_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_order_hi_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_order_mid_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_order_lo_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_case1_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_affinity_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_case2_handler(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_freertos_case3_handler(vsf_eda_t *eda, vsf_evt_t evt);

static void __vsf_test_freertos_arch_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                         const char *kv);
static void __vsf_test_freertos_arch_teardown(vsf_test_ctx_t *runner, const void *inst);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_freertos_arch_state_t __vsf_test_freertos_state;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_freertos_arch_suite = {
    .name = "arch_rtos_freertos",
    .tags = "module,hal,arch,rtos,freertos",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_EDA,
    .case_count = 4u,
    .timeout_ms = 5000u,
    .run_fn = __vsf_test_freertos_arch_run,
    .teardown = __vsf_test_freertos_arch_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_freertos_arch_suite);

/*============================ IMPLEMENTATION ================================*/

static uint64_t __vsf_test_freertos_now_us(void)
{
#if __VSF_TEST_FREERTOS_HAS_ESP_TIMER
    int64_t t = esp_timer_get_time();
    return (t > 0) ? (uint64_t)t : 0ULL;
#else
    return (uint64_t)vsf_systimer_get_us();
#endif
}

static int __vsf_test_freertos_core_id(void)
{
#if defined(xPortGetCoreID) || defined(ESP_PLATFORM)
    return (int)xPortGetCoreID();
#else
    return 0;
#endif
}

static uint32_t __vsf_test_freertos_stack_hwm_bytes(void)
{
    UBaseType_t hwm = uxTaskGetStackHighWaterMark(NULL);
    return (uint32_t)hwm * (uint32_t)sizeof(StackType_t);
}

static void __vsf_test_freertos_cleanup_resources(vsf_test_freertos_arch_state_t *state)
{
    if (state == NULL) {
        return;
    }

#if __VSF_TEST_FREERTOS_HAS_GPTIMER
    if (state->gptimer != NULL) {
        if (state->gptimer_started) {
            (void)gptimer_stop(state->gptimer);
            state->gptimer_started = false;
        }
        if (state->gptimer_enabled) {
            (void)gptimer_disable(state->gptimer);
            state->gptimer_enabled = false;
        }
        (void)gptimer_del_timer(state->gptimer);
        state->gptimer = NULL;
    }
#else
    if (state->sw_timer != NULL) {
        (void)xTimerStop(state->sw_timer, pdMS_TO_TICKS(50));
        (void)xTimerDelete(state->sw_timer, pdMS_TO_TICKS(50));
        state->sw_timer = NULL;
    }
#endif

    if ((state->poster_task != NULL) && !state->task_done) {
        vTaskDelete(state->poster_task);
    }
    state->poster_task = NULL;

    if (state->bg_task != NULL) {
        state->bg_stop = true;
        if (!state->bg_done) {
            for (uint32_t i = 0u; (i < 50u) && !state->bg_done; i++) {
                vTaskDelay(1);
            }
            if (!state->bg_done) {
                vTaskDelete(state->bg_task);
            }
        }
        state->bg_task = NULL;
    }
}

static void __vsf_test_freertos_sort_u32(uint32_t *arr, uint32_t count)
{
    for (uint32_t i = 1u; i < count; i++) {
        uint32_t key = arr[i];
        uint32_t j = i;
        while ((j > 0u) && (arr[j - 1u] > key)) {
            arr[j] = arr[j - 1u];
            j--;
        }
        arr[j] = key;
    }
}

#if __VSF_TEST_FREERTOS_HAS_GPTIMER
static bool __vsf_test_freertos_gptimer_cb(gptimer_handle_t timer, const gptimer_alarm_event_data_t *edata,
                                           void *user_data)
{
    VSF_UNUSED_PARAM(edata);
    vsf_test_freertos_arch_state_t *state = (vsf_test_freertos_arch_state_t *)user_data;
    if (state == NULL) {
        return false;
    }

    if (state->isr_posted < __VSF_TEST_FREERTOS_CONC_COUNT) {
        if (vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_TEST_FREERTOS_EVT_ISR_POST) == VSF_ERR_NONE) {
            state->isr_posted++;
        } else {
            state->isr_post_err++;
        }
    }

    if (state->isr_posted >= __VSF_TEST_FREERTOS_CONC_COUNT) {
        state->isr_done = true;
        (void)gptimer_stop(timer);
    }
    return false;
}
#else
static void __vsf_test_freertos_sw_timer_cb(TimerHandle_t timer)
{
    vsf_test_freertos_arch_state_t *state = (vsf_test_freertos_arch_state_t *)pvTimerGetTimerID(timer);
    if (state == NULL) {
        return;
    }
    if (state->isr_posted < __VSF_TEST_FREERTOS_CONC_COUNT) {
        if (vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_TEST_FREERTOS_EVT_ISR_POST) == VSF_ERR_NONE) {
            state->isr_posted++;
        } else {
            state->isr_post_err++;
        }
    }
    if (state->isr_posted >= __VSF_TEST_FREERTOS_CONC_COUNT) {
        state->isr_done = true;
        (void)xTimerStop(timer, 0);
    }
}
#endif

static void __vsf_test_freertos_poster_task(void *arg)
{
    vsf_test_freertos_arch_state_t *state = (vsf_test_freertos_arch_state_t *)arg;
    for (uint32_t i = 0u; i < __VSF_TEST_FREERTOS_CONC_COUNT; i++) {
        if (vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_TEST_FREERTOS_EVT_TASK_POST) == VSF_ERR_NONE) {
            state->task_posted++;
        } else {
            state->task_post_err++;
        }
#if __VSF_TEST_FREERTOS_HAS_ESP_ROM
        esp_rom_delay_us(150u);
#endif
        if ((i & 7u) == 7u) {
            vTaskDelay(1);
        }
    }
    state->task_done = true;
    state->poster_task = NULL;
    vTaskDelete(NULL);
}

static void __vsf_test_freertos_bg_load_task(void *arg)
{
    vsf_test_freertos_arch_state_t *state = (vsf_test_freertos_arch_state_t *)arg;
    uint32_t acc = 1u;
    while (!state->bg_stop) {
        for (uint32_t i = 0u; i < 512u; i++) {
            acc = (acc * 1664525u + 1013904223u) ^ i;
        }
        state->bg_burn_acc = acc;
    }
    state->bg_done = true;
    state->bg_task = NULL;
    vTaskDelete(NULL);
}

static void __vsf_test_freertos_case0_finish(vsf_test_freertos_arch_state_t *state, bool ok)
{
    __vsf_test_freertos_cleanup_resources(state);
    uint32_t total_rx = state->task_rx + state->isr_rx;
    vsf_test_metric("conc_task_rx", "%lu", (unsigned long)state->task_rx);
    vsf_test_metric("conc_isr_rx", "%lu", (unsigned long)state->isr_rx);
    vsf_test_metric("conc_total_rx", "%lu", (unsigned long)total_rx);

    if (!ok) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "isr_and_task_concurrent_post", "200/200", "bad");
        vsf_test_finish(state->tc, VSF_TEST_RESULT_FAIL);
    } else {
        vsf_test_finish(state->tc, VSF_TEST_RESULT_PASS);
    }
    vsf_eda_return();
}

static void __vsf_test_freertos_case0_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == VSF_EVT_INIT) {
#if __VSF_TEST_FREERTOS_HAS_GPTIMER
        gptimer_config_t gt_cfg = {
            .clk_src = GPTIMER_CLK_SRC_DEFAULT,
            .direction = GPTIMER_COUNT_UP,
            .resolution_hz = 1000000u,
            .intr_priority = 0,
        };
        if (gptimer_new_timer(&gt_cfg, &state->gptimer) != ESP_OK) {
            __vsf_test_freertos_case0_finish(state, false);
            return;
        }
        gptimer_event_callbacks_t cbs = {
            .on_alarm = __vsf_test_freertos_gptimer_cb,
        };
        gptimer_alarm_config_t alarm_cfg = {
            .alarm_count = 250u,
            .reload_count = 0u,
            .flags.auto_reload_on_alarm = true,
        };
        if ((gptimer_register_event_callbacks(state->gptimer, &cbs, state) != ESP_OK) ||
            (gptimer_enable(state->gptimer) != ESP_OK)) {
            __vsf_test_freertos_case0_finish(state, false);
            return;
        }
        state->gptimer_enabled = true;
        if (gptimer_set_alarm_action(state->gptimer, &alarm_cfg) != ESP_OK) {
            __vsf_test_freertos_case0_finish(state, false);
            return;
        }
#else
        state->sw_timer = xTimerCreate("vt_conc_tmr", 1, pdTRUE, state, __vsf_test_freertos_sw_timer_cb);
        if (state->sw_timer == NULL) {
            __vsf_test_freertos_case0_finish(state, false);
            return;
        }
#endif

        UBaseType_t task_prio = tskIDLE_PRIORITY + VSF_ARCH_RTOS_CFG_BASE_PRIORITY + 2;
        if (task_prio >= configMAX_PRIORITIES) {
            task_prio = configMAX_PRIORITIES - 1;
        }
#ifdef VSF_ARCH_RTOS_CFG_CORE_ID
        BaseType_t cr = xTaskCreatePinnedToCore(__vsf_test_freertos_poster_task, "vt_conc_task", 3072u, state,
                                                task_prio, &state->poster_task, VSF_ARCH_RTOS_CFG_CORE_ID);
#else
        BaseType_t cr = xTaskCreate(__vsf_test_freertos_poster_task, "vt_conc_task", 3072u, state, task_prio,
                                    &state->poster_task);
#endif
        if (cr != pdPASS) {
            __vsf_test_freertos_case0_finish(state, false);
            return;
        }

#if __VSF_TEST_FREERTOS_HAS_GPTIMER
        if (gptimer_start(state->gptimer) != ESP_OK) {
            __vsf_test_freertos_case0_finish(state, false);
            return;
        }
        state->gptimer_started = true;
#else
        (void)xTimerStart(state->sw_timer, 0);
#endif
        (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(2000u));
    } else if (evt == __VSF_TEST_FREERTOS_EVT_TASK_POST) {
        state->task_rx++;
        if ((state->task_rx == __VSF_TEST_FREERTOS_CONC_COUNT) && (state->isr_rx == __VSF_TEST_FREERTOS_CONC_COUNT) &&
            state->task_done && state->isr_done) {
            (void)vsf_teda_cancel_timer();
            bool ok = (state->task_post_err == 0u) && (state->isr_post_err == 0u);
            __vsf_test_freertos_case0_finish(state, ok);
        }
    } else if (evt == __VSF_TEST_FREERTOS_EVT_ISR_POST) {
        state->isr_rx++;
        if ((state->task_rx == __VSF_TEST_FREERTOS_CONC_COUNT) && (state->isr_rx == __VSF_TEST_FREERTOS_CONC_COUNT) &&
            state->task_done && state->isr_done) {
            (void)vsf_teda_cancel_timer();
            bool ok = (state->task_post_err == 0u) && (state->isr_post_err == 0u);
            __vsf_test_freertos_case0_finish(state, ok);
        }
    } else if (evt == VSF_EVT_TIMER) {
        bool ok = (state->task_rx == __VSF_TEST_FREERTOS_CONC_COUNT) &&
                  (state->isr_rx == __VSF_TEST_FREERTOS_CONC_COUNT) &&
                  (state->task_posted == __VSF_TEST_FREERTOS_CONC_COUNT) &&
                  (state->isr_posted == __VSF_TEST_FREERTOS_CONC_COUNT) && (state->task_post_err == 0u) &&
                  (state->isr_post_err == 0u);
        __vsf_test_freertos_case0_finish(state, ok);
    }
}

static void __vsf_test_freertos_order_hi_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == __VSF_TEST_FREERTOS_EVT_ORDER_PING) {
        /* Post low priority first, then medium priority, while running at highest VSF priority. */
        (void)vsf_eda_post_evt(&state->aux_eda_lo, __VSF_TEST_FREERTOS_EVT_ORDER_PING);
        (void)vsf_eda_post_evt(&state->aux_eda_mid, __VSF_TEST_FREERTOS_EVT_ORDER_PING);
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_order_mid_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == __VSF_TEST_FREERTOS_EVT_ORDER_PING) {
        uint8_t idx = state->order_idx;
        if (idx < 2u) {
            state->order_log[idx] = 1u;
        }
        state->order_idx = idx + 1u;
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_order_lo_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == __VSF_TEST_FREERTOS_EVT_ORDER_PING) {
        uint8_t idx = state->order_idx;
        if (idx < 2u) {
            state->order_log[idx] = 0u;
        }
        state->order_idx = idx + 1u;
        state->order_ready = true;
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_case1_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == VSF_EVT_INIT) {
        vsf_eda_cfg_t hi_cfg = { .fn.evthandler = __vsf_test_freertos_order_hi_handler,
                                 .priority = __VSF_TEST_FREERTOS_HIGH_PRIO };
        vsf_eda_cfg_t mid_cfg = { .fn.evthandler = __vsf_test_freertos_order_mid_handler,
                                  .priority = __VSF_TEST_FREERTOS_MID_PRIO };
        vsf_eda_cfg_t lo_cfg = { .fn.evthandler = __vsf_test_freertos_order_lo_handler,
                                 .priority = __VSF_TEST_FREERTOS_LOW_PRIO };

        (void)vsf_eda_start(&state->aux_eda_hi, &hi_cfg);
        (void)vsf_eda_start(&state->aux_eda_mid, &mid_cfg);
        (void)vsf_eda_start(&state->aux_eda_lo, &lo_cfg);
        (void)vsf_eda_post_evt(&state->aux_eda_hi, __VSF_TEST_FREERTOS_EVT_ORDER_PING);

        state->t0_us = __vsf_test_freertos_now_us();
        (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(__VSF_TEST_FREERTOS_PERIOD_MS));
    } else if (evt == VSF_EVT_TIMER) {
        uint64_t now_us = __vsf_test_freertos_now_us();
        uint32_t dt_us = (uint32_t)(now_us - state->t0_us);

        if (state->lat_count < __VSF_TEST_FREERTOS_LAT_SAMPLES) {
            state->lat_samples[state->lat_count++] = dt_us;
        }

        if (state->lat_count < __VSF_TEST_FREERTOS_LAT_SAMPLES) {
            state->t0_us = __vsf_test_freertos_now_us();
            (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(__VSF_TEST_FREERTOS_PERIOD_MS));
            return;
        }

        __vsf_test_freertos_sort_u32(state->lat_samples, __VSF_TEST_FREERTOS_LAT_SAMPLES);
        uint32_t min_us = state->lat_samples[0];
        uint32_t p50_us = state->lat_samples[(__VSF_TEST_FREERTOS_LAT_SAMPLES - 1u) / 2u];
        uint32_t p95_idx = ((__VSF_TEST_FREERTOS_LAT_SAMPLES * 95u) + 99u) / 100u - 1u;
        uint32_t p95_us = state->lat_samples[p95_idx];
        uint32_t max_us = state->lat_samples[__VSF_TEST_FREERTOS_LAT_SAMPLES - 1u];

        vsf_test_metric("lat_p50_us", "%lu unit=us", (unsigned long)p50_us);
        vsf_test_metric("lat_p95_us", "%lu unit=us", (unsigned long)p95_us);
        vsf_test_metric("lat_max_us", "%lu unit=us", (unsigned long)max_us);

        bool order_ok = state->order_ready && (state->order_idx == 2u);
#if VSF_OS_CFG_PRIORITY_NUM >= 2
        order_ok = order_ok && (state->order_log[0] == 1u) && (state->order_log[1] == 0u);
#endif
        bool bound_ok = (min_us >= __VSF_TEST_FREERTOS_DT_MIN_US) && (p95_us <= __VSF_TEST_FREERTOS_P95_MAX_US) &&
                        (max_us <= __VSF_TEST_FREERTOS_LAT_MAX_US);
        bool ok = order_ok && bound_ok;

        if (!ok) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "wakeup_order_and_latency_bound",
                                 "order_ok,dt>=4000,p95<=8000,max<=15000", "out_of_bound");
        }
        vsf_test_finish(state->tc, ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_affinity_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == __VSF_TEST_FREERTOS_EVT_AFFINITY_PING) {
        uint8_t slot = 0u;
        if (eda == &state->aux_eda_mid) {
            slot = 1u;
        } else if (eda == &state->aux_eda_hi) {
            slot = 2u;
        }
        state->eda_cores[slot] = __vsf_test_freertos_core_id();
        state->eda_hwm_bytes[slot] = __vsf_test_freertos_stack_hwm_bytes();
        state->eda_probe_done_mask |= (uint8_t)(1u << slot);

        if (state->eda_probe_done_mask == 0x07u) {
            (void)vsf_eda_post_evt(&state->main_teda.use_as__vsf_eda_t, __VSF_TEST_FREERTOS_EVT_AFFINITY_PING);
        }
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_case2_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == VSF_EVT_INIT) {
        vsf_eda_cfg_t lo_cfg = { .fn.evthandler = __vsf_test_freertos_affinity_handler,
                                 .priority = __VSF_TEST_FREERTOS_LOW_PRIO };
        vsf_eda_cfg_t mid_cfg = { .fn.evthandler = __vsf_test_freertos_affinity_handler,
                                  .priority = __VSF_TEST_FREERTOS_MID_PRIO };
        vsf_eda_cfg_t hi_cfg = { .fn.evthandler = __vsf_test_freertos_affinity_handler,
                                 .priority = __VSF_TEST_FREERTOS_HIGH_PRIO };

        (void)vsf_eda_start(&state->aux_eda_lo, &lo_cfg);
        (void)vsf_eda_start(&state->aux_eda_mid, &mid_cfg);
        (void)vsf_eda_start(&state->aux_eda_hi, &hi_cfg);

        (void)vsf_eda_post_evt(&state->aux_eda_lo, __VSF_TEST_FREERTOS_EVT_AFFINITY_PING);
        (void)vsf_eda_post_evt(&state->aux_eda_mid, __VSF_TEST_FREERTOS_EVT_AFFINITY_PING);
        (void)vsf_eda_post_evt(&state->aux_eda_hi, __VSF_TEST_FREERTOS_EVT_AFFINITY_PING);
        (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(500u));
    } else if ((evt == __VSF_TEST_FREERTOS_EVT_AFFINITY_PING) || (evt == VSF_EVT_TIMER)) {
        if (evt == __VSF_TEST_FREERTOS_EVT_AFFINITY_PING) {
            (void)vsf_teda_cancel_timer();
        }

        int self_core = __vsf_test_freertos_core_id();
        uint32_t self_hwm = __vsf_test_freertos_stack_hwm_bytes();
        uint32_t min_hwm = self_hwm;
        if (state->main_task_hwm < min_hwm) {
            min_hwm = state->main_task_hwm;
        }
        bool core_ok = (state->eda_probe_done_mask == 0x07u) && (self_core == __VSF_TEST_FREERTOS_EXPECTED_CORE) &&
                       (state->main_task_core == __VSF_TEST_FREERTOS_EXPECTED_CORE);
        for (uint8_t i = 0u; i < 3u; i++) {
            if (state->eda_cores[i] != __VSF_TEST_FREERTOS_EXPECTED_CORE) {
                core_ok = false;
            }
            if (state->eda_hwm_bytes[i] < min_hwm) {
                min_hwm = state->eda_hwm_bytes[i];
            }
        }

        vsf_test_metric("vsf_core_id", "%d", self_core);
        vsf_test_metric("stack_hwm", "%lu unit=bytes", (unsigned long)min_hwm);

        bool ok = core_ok && (min_hwm >= __VSF_TEST_FREERTOS_STACK_FLOOR_BYTES);
        if (!ok) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "core_affinity_and_stack_watermark",
                                 "core==expected,stack_hwm>=256", "bad");
        }
        vsf_test_finish(state->tc, ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_case3_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;

    if (evt == VSF_EVT_INIT) {
        state->bg_min_us = UINT32_MAX;
        UBaseType_t bg_prio = tskIDLE_PRIORITY + 1;
#ifdef VSF_ARCH_RTOS_CFG_CORE_ID
        BaseType_t cr = xTaskCreatePinnedToCore(__vsf_test_freertos_bg_load_task, "vt_bg_burn", 2048u, state, bg_prio,
                                                &state->bg_task, VSF_ARCH_RTOS_CFG_CORE_ID);
#else
        BaseType_t cr = xTaskCreate(__vsf_test_freertos_bg_load_task, "vt_bg_burn", 2048u, state, bg_prio,
                                    &state->bg_task);
#endif
        if (cr != pdPASS) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "bg_task_create", "pdPASS", "fail");
            vsf_test_finish(state->tc, VSF_TEST_RESULT_FAIL);
            vsf_eda_return();
            return;
        }
        state->t0_us = __vsf_test_freertos_now_us();
        (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(__VSF_TEST_FREERTOS_PERIOD_MS));
    } else if (evt == VSF_EVT_TIMER) {
        if (state->bg_rx_count < __VSF_TEST_FREERTOS_BG_SAMPLES) {
            uint64_t now_us = __vsf_test_freertos_now_us();
            uint32_t dt_us = (uint32_t)(now_us - state->t0_us);
            if (dt_us < state->bg_min_us) {
                state->bg_min_us = dt_us;
            }
            if (dt_us > state->bg_max_us) {
                state->bg_max_us = dt_us;
            }
            state->bg_rx_count++;

            if (state->bg_rx_count < __VSF_TEST_FREERTOS_BG_SAMPLES) {
                state->t0_us = __vsf_test_freertos_now_us();
                (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(__VSF_TEST_FREERTOS_PERIOD_MS));
                return;
            }
            state->bg_stop = true;
        }

        if (!state->bg_done && (state->bg_stop_waits < 50u)) {
            state->bg_stop_waits++;
            (void)vsf_teda_set_timer_ex(&state->main_teda, vsf_systimer_ms_to_tick(2u));
            return;
        }

        __vsf_test_freertos_cleanup_resources(state);
        vsf_test_metric("bg_load_rx", "%lu", (unsigned long)state->bg_rx_count);
        vsf_test_metric("bg_load_max_us", "%lu unit=us", (unsigned long)state->bg_max_us);

        bool ok = (state->bg_rx_count == __VSF_TEST_FREERTOS_BG_SAMPLES) &&
                  (state->bg_min_us >= __VSF_TEST_FREERTOS_DT_MIN_US) &&
                  (state->bg_max_us <= __VSF_TEST_FREERTOS_BG_LAT_MAX_US) && state->bg_done;
        if (!ok) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "background_load_no_event_loss",
                                 "rx==50,max<=20000,bg_done", "bad");
        }
        vsf_test_finish(state->tc, ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
        vsf_eda_return();
    }
}

static void __vsf_test_freertos_arch_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg,
                                         const char *kv)
{
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);

    vsf_test_freertos_arch_state_t *state = &__vsf_test_freertos_state;
    __vsf_test_freertos_cleanup_resources(state);
    memset(state, 0, sizeof(*state));
    state->tc = runner;
    state->case_idx = case_idx;
    state->main_task_core = __vsf_test_freertos_core_id();
    state->main_task_hwm = __vsf_test_freertos_stack_hwm_bytes();

    vsf_eda_evthandler_t handler = NULL;
    vsf_prio_t prio = __VSF_TEST_FREERTOS_MID_PRIO;
    switch (case_idx) {
    case 0u:
        handler = __vsf_test_freertos_case0_handler;
        break;
    case 1u:
        handler = __vsf_test_freertos_case1_handler;
        break;
    case 2u:
        handler = __vsf_test_freertos_case2_handler;
        prio = __VSF_TEST_FREERTOS_LOW_PRIO;
        break;
    case 3u:
        handler = __vsf_test_freertos_case3_handler;
        break;
    default:
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "case_idx < 4", "0..3", "invalid");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
        return;
    }

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = handler,
        .priority = prio,
    };
    if (vsf_teda_start(&state->main_teda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_teda_start", "VSF_ERR_NONE", "err");
        vsf_test_finish(runner, VSF_TEST_RESULT_FAIL);
    }
}

static void __vsf_test_freertos_arch_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    __vsf_test_freertos_cleanup_resources(&__vsf_test_freertos_state);
}

#else

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef int __vsf_test_freertos_arch_unused_t;

/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#endif /* defined(VSF_ARCH_RTOS_MODEL_CONCURRENT) || defined(configUSE_PREEMPTION) */

/* EOF */
