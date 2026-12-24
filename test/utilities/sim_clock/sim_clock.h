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

#ifndef __VSF_TEST_SIM_CLOCK_H__
#define __VSF_TEST_SIM_CLOCK_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef SIM_CLOCK_MAX_EVENTS
#   define SIM_CLOCK_MAX_EVENTS         256u
#endif

#ifndef SIM_WAVE_MAX_SIGNALS
#   define SIM_WAVE_MAX_SIGNALS         16u
#endif

typedef uint32_t sim_event_id_t;
#define SIM_EVENT_ID_INVALID            ((sim_event_id_t)0u)

typedef struct sim_clock_t sim_clock_t;
typedef void (*sim_clock_cb_t)(sim_clock_t *clk, uint64_t tick, void *ctx);

typedef struct sim_clock_event_t {
    uint64_t       fire_tick;
    uint64_t       logical_due;
    uint64_t       seq;
    sim_clock_cb_t cb;
    void          *ctx;
    uint16_t       gen;
    bool           active;
} sim_clock_event_t;

struct sim_clock_t {
    uint64_t          now_tick;
    uint64_t          tick_hz;
    uint64_t          next_seq;
    uint64_t          total_fired;
    uint64_t          last_event_due;
    uint32_t          last_event_jitter;
    uint32_t          tick32_offset;
    uint32_t          jitter_min;
    uint32_t          jitter_max;
    uint32_t          jitter_worst_period;
    uint32_t          jitter_schedule_cnt;
    uint32_t          rng_state;
    size_t            heap_len;
    uint16_t          heap[SIM_CLOCK_MAX_EVENTS];
    int16_t           slot_to_heap[SIM_CLOCK_MAX_EVENTS];
    sim_clock_event_t events[SIM_CLOCK_MAX_EVENTS];
};

typedef struct sim_skew_clock_t {
    uint64_t ref_hz;
    uint64_t nominal_hz;
    uint64_t nom_reduced;
    int32_t  ppm;
    uint64_t eff_num;
    uint64_t denom;
    uint64_t accum;
    uint64_t ticks;
} sim_skew_clock_t;

typedef struct sim_wave_edge_t {
    uint64_t tick;
    uint8_t  signal_id;
    uint8_t  value;
} sim_wave_edge_t;

typedef struct sim_wave_pulse_stats_t {
    uint64_t high_count;
    uint64_t low_count;
    uint64_t period_count;
    uint64_t glitch_count;
    uint64_t edge_count;
    uint64_t min_high_ticks;
    uint64_t max_high_ticks;
    uint64_t min_low_ticks;
    uint64_t max_low_ticks;
    uint64_t min_period_ticks;
    uint64_t max_period_ticks;
    uint64_t min_edge_spacing_ticks;
    uint64_t last_high_ticks;
    uint64_t last_low_ticks;
    uint64_t last_period_ticks;
} sim_wave_pulse_stats_t;

typedef struct sim_wave_sig_state_t {
    char                   name[32];
    bool                   defined;
    uint8_t                init_val;
    uint8_t                cur_val;
    bool                   has_edge;
    bool                   has_rise;
    bool                   has_fall;
    uint64_t               last_edge_tick;
    uint64_t               last_rise_tick;
    uint64_t               last_fall_tick;
    sim_wave_pulse_stats_t stats;
} sim_wave_sig_state_t;

typedef struct sim_wave_t {
    sim_wave_edge_t     *edges;
    size_t               capacity;
    size_t               count;
    size_t               write_idx;
    bool                 ring_mode;
    bool                 overflowed;
    uint64_t             glitch_threshold_ticks;
    uint64_t             last_record_tick;
    sim_wave_sig_state_t signals[SIM_WAVE_MAX_SIGNALS];
} sim_wave_t;

/* Virtual Clock & Discrete-Event Queue */
void sim_clock_init(sim_clock_t *clk, uint64_t tick_hz, uint32_t tick32_offset);
void sim_clock_reset(sim_clock_t *clk);
void sim_clock_set_tick32_offset(sim_clock_t *clk, uint32_t offset);
uint32_t sim_clock_get_tick32(const sim_clock_t *clk);
uint64_t sim_clock_now(const sim_clock_t *clk);

/* Fault Injection & Deterministic PRNG */
void sim_clock_set_jitter(sim_clock_t *clk, uint32_t min_ticks, uint32_t max_ticks, uint32_t seed);
void sim_clock_set_jitter_pattern(sim_clock_t *clk, uint32_t min_ticks, uint32_t max_ticks,
                                  uint32_t seed, uint32_t worst_period);
uint32_t sim_clock_rand_u32(sim_clock_t *clk);
uint32_t sim_clock_rand_range(sim_clock_t *clk, uint32_t lo, uint32_t hi);

/* Event Scheduling & Stepping */
sim_event_id_t sim_clock_schedule_at(sim_clock_t *clk, uint64_t tick, sim_clock_cb_t cb, void *ctx);
sim_event_id_t sim_clock_schedule_at_exact(sim_clock_t *clk, uint64_t tick, sim_clock_cb_t cb, void *ctx);
sim_event_id_t sim_clock_schedule_after(sim_clock_t *clk, uint64_t delay_ticks, sim_clock_cb_t cb, void *ctx);
bool sim_clock_cancel(sim_clock_t *clk, sim_event_id_t id);
bool sim_clock_peek_next_tick(const sim_clock_t *clk, uint64_t *out_tick);
bool sim_clock_step_next(sim_clock_t *clk);
uint64_t sim_clock_run_until(sim_clock_t *clk, uint64_t target_tick);
size_t sim_clock_pending_count(const sim_clock_t *clk);

/* Clock Drift / PPM Skew Helper */
bool sim_skew_clock_init(sim_skew_clock_t *sc, uint64_t ref_hz, uint64_t nominal_hz, int32_t ppm);
bool sim_skew_clock_set_ppm(sim_skew_clock_t *sc, int32_t ppm);
uint64_t sim_skew_clock_advance(sim_skew_clock_t *sc, uint64_t ref_dt_ticks);
uint64_t sim_skew_clock_next_edge_ref_dt(const sim_skew_clock_t *sc);

/* Waveform Edge Recorder & VCD Export */
void sim_wave_init(sim_wave_t *wave, sim_wave_edge_t *buf, size_t capacity, bool ring_mode);
void sim_wave_define_signal(sim_wave_t *wave, uint8_t signal_id, const char *name, uint8_t init_val);
void sim_wave_set_glitch_threshold(sim_wave_t *wave, uint64_t min_pulse_ticks);
bool sim_wave_record(sim_wave_t *wave, uint64_t tick, uint8_t signal_id, uint8_t value);
bool sim_wave_measure_pulse(const sim_wave_t *wave, uint8_t signal_id,
                            uint64_t start_tick, uint64_t end_tick,
                            uint64_t glitch_threshold_ticks,
                            sim_wave_pulse_stats_t *out_stats);
bool sim_wave_get_signal_stats(const sim_wave_t *wave, uint8_t signal_id,
                               sim_wave_pulse_stats_t *out_stats);
bool sim_wave_dump_vcd(const sim_wave_t *wave, const char *path, uint64_t timescale_ns);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_SIM_CLOCK_H__ */
