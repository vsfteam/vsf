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

#ifndef __VSF_TEST_RT_OBS_H__
#define __VSF_TEST_RT_OBS_H__

/*============================ INCLUDES ======================================*/

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ TYPES =========================================*/

/* 1. Independent dual-clock observation (reference clock vs DUT timebase) */
typedef struct vsf_test_rt_clock_ops_t {
    uint64_t (*ref_time_us)(void *ctx);
    uint64_t (*dut_time_us)(void *ctx);
    void *ctx;
} vsf_test_rt_clock_ops_t;

typedef struct vsf_test_rt_drift_result_t {
    uint64_t ref_elapsed_us;
    uint64_t dut_elapsed_us;
    int64_t drift_us;
    int64_t drift_ppm;
    bool valid;
} vsf_test_rt_drift_result_t;

/* 2. Low-perturbation in-memory event ring (no hot-path logging; overflow invalidates run) */
typedef struct vsf_test_rt_event_t {
    uint64_t timestamp_us;
    uint32_t sequence;
    uint16_t event;
    uint8_t context;
    uint8_t cpu;
} vsf_test_rt_event_t;

typedef struct vsf_test_rt_trace_t {
    vsf_test_rt_event_t *buf;
    uint32_t capacity;
    uint32_t count;
    uint32_t overflow_count;
} vsf_test_rt_trace_t;

/* 3. External liveness supervisor (driven by reference clock, independent of DUT scheduler) */
typedef struct vsf_test_rt_liveness_t {
    uint32_t accepted;
    uint32_t completed;
    uint32_t cancelled;
    uint32_t inflight;
    uint64_t last_progress_ref_us;
    uint64_t max_no_progress_us;
} vsf_test_rt_liveness_t;

/*============================ IMPLEMENTATION ================================*/

static inline void vsf_test_rt_trace_init(vsf_test_rt_trace_t *tr, vsf_test_rt_event_t *buf, uint32_t capacity)
{
    if (tr == NULL) {
        return;
    }
    tr->buf = buf;
    tr->capacity = capacity;
    tr->count = 0u;
    tr->overflow_count = 0u;
}

static inline void vsf_test_rt_trace_push(vsf_test_rt_trace_t *tr, uint64_t ts_us, uint32_t seq,
                                          uint16_t evt, uint8_t ctx_id, uint8_t cpu_id)
{
    if ((tr == NULL) || (tr->buf == NULL)) {
        return;
    }
    if (tr->count < tr->capacity) {
        vsf_test_rt_event_t *e = &tr->buf[tr->count++];
        e->timestamp_us = ts_us;
        e->sequence = seq;
        e->event = evt;
        e->context = ctx_id;
        e->cpu = cpu_id;
    } else {
        tr->overflow_count++;
    }
}

static inline bool vsf_test_rt_trace_valid(const vsf_test_rt_trace_t *tr)
{
    return (tr != NULL) && (tr->overflow_count == 0u);
}

static inline void vsf_test_rt_liveness_init(vsf_test_rt_liveness_t *lv, uint64_t start_ref_us)
{
    if (lv == NULL) {
        return;
    }
    memset(lv, 0, sizeof(*lv));
    lv->last_progress_ref_us = start_ref_us;
}

static inline void vsf_test_rt_liveness_accept(vsf_test_rt_liveness_t *lv)
{
    if (lv != NULL) {
        lv->accepted++;
        lv->inflight++;
    }
}

static inline void vsf_test_rt_liveness_complete(vsf_test_rt_liveness_t *lv, uint64_t ref_us)
{
    if (lv == NULL) {
        return;
    }
    if (ref_us >= lv->last_progress_ref_us) {
        uint64_t gap = ref_us - lv->last_progress_ref_us;
        if (gap > lv->max_no_progress_us) {
            lv->max_no_progress_us = gap;
        }
        lv->last_progress_ref_us = ref_us;
    }
    lv->completed++;
    if (lv->inflight > 0u) {
        lv->inflight--;
    }
}

static inline void vsf_test_rt_liveness_cancel(vsf_test_rt_liveness_t *lv, uint64_t ref_us)
{
    if (lv == NULL) {
        return;
    }
    if (ref_us >= lv->last_progress_ref_us) {
        uint64_t gap = ref_us - lv->last_progress_ref_us;
        if (gap > lv->max_no_progress_us) {
            lv->max_no_progress_us = gap;
        }
        lv->last_progress_ref_us = ref_us;
    }
    lv->cancelled++;
    if (lv->inflight > 0u) {
        lv->inflight--;
    }
}

static inline void vsf_test_rt_liveness_poll(vsf_test_rt_liveness_t *lv, uint64_t ref_us)
{
    if ((lv == NULL) || (ref_us < lv->last_progress_ref_us)) {
        return;
    }
    uint64_t gap = ref_us - lv->last_progress_ref_us;
    if (gap > lv->max_no_progress_us) {
        lv->max_no_progress_us = gap;
    }
}

static inline vsf_test_rt_drift_result_t vsf_test_rt_calc_drift(uint64_t ref_start_us, uint64_t ref_end_us,
                                                                uint64_t dut_start_us, uint64_t dut_end_us)
{
    vsf_test_rt_drift_result_t r;
    memset(&r, 0, sizeof(r));
    if ((ref_end_us <= ref_start_us) || (dut_end_us < dut_start_us)) {
        r.valid = false;
        return r;
    }
    r.ref_elapsed_us = ref_end_us - ref_start_us;
    r.dut_elapsed_us = dut_end_us - dut_start_us;
    r.drift_us = (int64_t)r.dut_elapsed_us - (int64_t)r.ref_elapsed_us;
    /* ppm = (dut - ref) * 1,000,000 / ref (overflow-safe for windows up to ~9,000 s) */
    r.drift_ppm = (r.drift_us * 1000000LL) / (int64_t)r.ref_elapsed_us;
    r.valid = true;
    return r;
}

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_RT_OBS_H__ */
