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

#define _CRT_SECURE_NO_WARNINGS
#include "sim_clock.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static uint32_t __xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) {
        x = 0x9E3779B9u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static bool __event_less(const sim_clock_t *clk, uint16_t slot_a, uint16_t slot_b)
{
    const sim_clock_event_t *a = &clk->events[slot_a];
    const sim_clock_event_t *b = &clk->events[slot_b];
    if (a->fire_tick != b->fire_tick) {
        return a->fire_tick < b->fire_tick;
    }
    return a->seq < b->seq;
}

static void __heap_swap(sim_clock_t *clk, size_t idx_a, size_t idx_b)
{
    uint16_t slot_a = clk->heap[idx_a];
    uint16_t slot_b = clk->heap[idx_b];
    clk->heap[idx_a] = slot_b;
    clk->heap[idx_b] = slot_a;
    clk->slot_to_heap[slot_a] = (int16_t)idx_b;
    clk->slot_to_heap[slot_b] = (int16_t)idx_a;
}

static void __heap_sift_up(sim_clock_t *clk, size_t idx)
{
    while (idx > 0u) {
        size_t parent = (idx - 1u) / 2u;
        if (!__event_less(clk, clk->heap[idx], clk->heap[parent])) {
            break;
        }
        __heap_swap(clk, idx, parent);
        idx = parent;
    }
}

static void __heap_sift_down(sim_clock_t *clk, size_t idx)
{
    while (true) {
        size_t left = idx * 2u + 1u;
        size_t right = left + 1u;
        size_t smallest = idx;

        if ((left < clk->heap_len) && __event_less(clk, clk->heap[left], clk->heap[smallest])) {
            smallest = left;
        }
        if ((right < clk->heap_len) && __event_less(clk, clk->heap[right], clk->heap[smallest])) {
            smallest = right;
        }
        if (smallest == idx) {
            break;
        }
        __heap_swap(clk, idx, smallest);
        idx = smallest;
    }
}

static sim_event_id_t __make_id(uint16_t slot, uint16_t gen)
{
    return ((uint32_t)gen << 16) | (uint32_t)(slot + 1u);
}

static bool __decode_id(sim_event_id_t id, uint16_t *out_slot, uint16_t *out_gen)
{
    uint32_t raw_slot = id & 0xFFFFu;
    if ((id == SIM_EVENT_ID_INVALID) || (raw_slot == 0u) || (raw_slot > SIM_CLOCK_MAX_EVENTS)) {
        return false;
    }
    *out_slot = (uint16_t)(raw_slot - 1u);
    *out_gen = (uint16_t)(id >> 16);
    return true;
}

static uint32_t __sample_jitter(sim_clock_t *clk)
{
    if (clk->jitter_max == 0u) {
        return 0u;
    }
    clk->jitter_schedule_cnt++;
    if ((clk->jitter_worst_period > 0u) && ((clk->jitter_schedule_cnt % clk->jitter_worst_period) == 0u)) {
        return clk->jitter_max;
    }
    uint32_t span = clk->jitter_max - clk->jitter_min + 1u;
    return clk->jitter_min + (__xorshift32(&clk->rng_state) % span);
}

static sim_event_id_t __schedule_internal(sim_clock_t *clk, uint64_t logical_due,
                                          bool apply_jitter, sim_clock_cb_t cb, void *ctx)
{
    if ((clk == NULL) || (cb == NULL) || (clk->heap_len >= SIM_CLOCK_MAX_EVENTS)) {
        return SIM_EVENT_ID_INVALID;
    }

    uint16_t slot = 0u;
    while ((slot < SIM_CLOCK_MAX_EVENTS) && clk->events[slot].active) {
        slot++;
    }
    if (slot >= SIM_CLOCK_MAX_EVENTS) {
        return SIM_EVENT_ID_INVALID;
    }

    uint64_t base_tick = (logical_due < clk->now_tick) ? clk->now_tick : logical_due;
    uint32_t jitter = apply_jitter ? __sample_jitter(clk) : 0u;
    uint64_t fire_tick = (UINT64_MAX - base_tick < (uint64_t)jitter)
                         ? UINT64_MAX
                         : (base_tick + (uint64_t)jitter);

    sim_clock_event_t *ev = &clk->events[slot];
    ev->fire_tick = fire_tick;
    ev->logical_due = base_tick;
    ev->seq = ++clk->next_seq;
    ev->cb = cb;
    ev->ctx = ctx;
    ev->gen = (uint16_t)((ev->gen + 1u) & 0xFFFFu);
    if (ev->gen == 0u) {
        ev->gen = 1u;
    }
    ev->active = true;

    size_t pos = clk->heap_len++;
    clk->heap[pos] = slot;
    clk->slot_to_heap[slot] = (int16_t)pos;
    __heap_sift_up(clk, pos);
    return __make_id(slot, ev->gen);
}

void sim_clock_init(sim_clock_t *clk, uint64_t tick_hz, uint32_t tick32_offset)
{
    if (clk == NULL) {
        return;
    }
    memset(clk, 0, sizeof(*clk));
    clk->tick_hz = (tick_hz == 0u) ? 1000000ULL : tick_hz;
    clk->tick32_offset = tick32_offset;
    clk->rng_state = 0x5EED2026u;
    for (size_t i = 0u; i < SIM_CLOCK_MAX_EVENTS; i++) {
        clk->slot_to_heap[i] = -1;
    }
}

void sim_clock_reset(sim_clock_t *clk)
{
    if (clk == NULL) {
        return;
    }
    uint64_t hz = clk->tick_hz;
    uint32_t off = clk->tick32_offset;
    sim_clock_init(clk, hz, off);
}

void sim_clock_set_tick32_offset(sim_clock_t *clk, uint32_t offset)
{
    if (clk != NULL) {
        clk->tick32_offset = offset;
    }
}

uint32_t sim_clock_get_tick32(const sim_clock_t *clk)
{
    if (clk == NULL) {
        return 0u;
    }
    return (uint32_t)(clk->tick32_offset + (uint32_t)clk->now_tick);
}

uint64_t sim_clock_now(const sim_clock_t *clk)
{
    return (clk != NULL) ? clk->now_tick : 0u;
}

void sim_clock_set_jitter(sim_clock_t *clk, uint32_t min_ticks, uint32_t max_ticks, uint32_t seed)
{
    sim_clock_set_jitter_pattern(clk, min_ticks, max_ticks, seed, 0u);
}

void sim_clock_set_jitter_pattern(sim_clock_t *clk, uint32_t min_ticks, uint32_t max_ticks,
                                  uint32_t seed, uint32_t worst_period)
{
    if (clk == NULL) {
        return;
    }
    if (min_ticks > max_ticks) {
        uint32_t tmp = min_ticks;
        min_ticks = max_ticks;
        max_ticks = tmp;
    }
    clk->jitter_min = min_ticks;
    clk->jitter_max = max_ticks;
    clk->jitter_worst_period = worst_period;
    clk->jitter_schedule_cnt = 0u;
    clk->rng_state = (seed == 0u) ? 0x5EED2026u : seed;
}

uint32_t sim_clock_rand_u32(sim_clock_t *clk)
{
    if (clk == NULL) {
        return 0u;
    }
    return __xorshift32(&clk->rng_state);
}

uint32_t sim_clock_rand_range(sim_clock_t *clk, uint32_t lo, uint32_t hi)
{
    if (lo >= hi) {
        return lo;
    }
    return lo + (sim_clock_rand_u32(clk) % (hi - lo + 1u));
}

sim_event_id_t sim_clock_schedule_at(sim_clock_t *clk, uint64_t tick, sim_clock_cb_t cb, void *ctx)
{
    return __schedule_internal(clk, tick, true, cb, ctx);
}

sim_event_id_t sim_clock_schedule_at_exact(sim_clock_t *clk, uint64_t tick, sim_clock_cb_t cb, void *ctx)
{
    return __schedule_internal(clk, tick, false, cb, ctx);
}

sim_event_id_t sim_clock_schedule_after(sim_clock_t *clk, uint64_t delay_ticks, sim_clock_cb_t cb, void *ctx)
{
    if (clk == NULL) {
        return SIM_EVENT_ID_INVALID;
    }
    uint64_t due = (UINT64_MAX - clk->now_tick < delay_ticks)
                   ? UINT64_MAX
                   : (clk->now_tick + delay_ticks);
    return __schedule_internal(clk, due, true, cb, ctx);
}

bool sim_clock_cancel(sim_clock_t *clk, sim_event_id_t id)
{
    uint16_t slot = 0u;
    uint16_t gen = 0u;
    if ((clk == NULL) || !__decode_id(id, &slot, &gen)) {
        return false;
    }
    sim_clock_event_t *ev = &clk->events[slot];
    if (!ev->active || (ev->gen != gen) || (clk->slot_to_heap[slot] < 0)) {
        return false;
    }

    size_t pos = (size_t)clk->slot_to_heap[slot];
    size_t last = clk->heap_len - 1u;
    if (pos != last) {
        __heap_swap(clk, pos, last);
    }
    clk->heap_len--;
    clk->slot_to_heap[slot] = -1;
    ev->active = false;

    if (pos < clk->heap_len) {
        __heap_sift_up(clk, pos);
        __heap_sift_down(clk, (size_t)clk->slot_to_heap[clk->heap[pos]]);
    }
    return true;
}

bool sim_clock_peek_next_tick(const sim_clock_t *clk, uint64_t *out_tick)
{
    if ((clk == NULL) || (clk->heap_len == 0u)) {
        return false;
    }
    if (out_tick != NULL) {
        *out_tick = clk->events[clk->heap[0]].fire_tick;
    }
    return true;
}

bool sim_clock_step_next(sim_clock_t *clk)
{
    if ((clk == NULL) || (clk->heap_len == 0u)) {
        return false;
    }
    uint16_t slot = clk->heap[0];
    sim_clock_event_t ev = clk->events[slot];

    size_t last = clk->heap_len - 1u;
    if (last > 0u) {
        __heap_swap(clk, 0u, last);
    }
    clk->heap_len--;
    clk->slot_to_heap[slot] = -1;
    clk->events[slot].active = false;
    if (clk->heap_len > 0u) {
        __heap_sift_down(clk, 0u);
    }

    if (ev.fire_tick > clk->now_tick) {
        clk->now_tick = ev.fire_tick;
    }
    clk->last_event_due = ev.logical_due;
    clk->last_event_jitter = (uint32_t)(clk->now_tick - ev.logical_due);
    clk->total_fired++;
    ev.cb(clk, clk->now_tick, ev.ctx);
    return true;
}

uint64_t sim_clock_run_until(sim_clock_t *clk, uint64_t target_tick)
{
    if (clk == NULL) {
        return 0u;
    }
    uint64_t fired = 0u;
    uint64_t next_tick = 0u;
    while (sim_clock_peek_next_tick(clk, &next_tick) && (next_tick <= target_tick)) {
        if (sim_clock_step_next(clk)) {
            fired++;
        }
    }
    if (target_tick > clk->now_tick) {
        clk->now_tick = target_tick;
    }
    return fired;
}

size_t sim_clock_pending_count(const sim_clock_t *clk)
{
    return (clk != NULL) ? clk->heap_len : 0u;
}

/* Portable C99 128-bit addition + multiplication + division by uint64_t */
static void __mul_u64_to_u128(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    uint64_t a_lo = (uint32_t)a;
    uint64_t a_hi = a >> 32;
    uint64_t b_lo = (uint32_t)b;
    uint64_t b_hi = b >> 32;

    uint64_t p00 = a_lo * b_lo;
    uint64_t p01 = a_lo * b_hi;
    uint64_t p10 = a_hi * b_lo;
    uint64_t p11 = a_hi * b_hi;

    uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
    *lo = (p00 & 0xFFFFFFFFULL) | (mid << 32);
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

static void __div_u128_by_u64(uint64_t hi, uint64_t lo, uint64_t divisor,
                              uint64_t *out_q, uint64_t *out_r)
{
    if (hi == 0u) {
        *out_q = lo / divisor;
        *out_r = lo % divisor;
        return;
    }
    uint64_t q = 0u;
    uint64_t r = hi % divisor;
    for (int i = 63; i >= 0; i--) {
        uint64_t carry = (r >> 63) & 1u;
        r = (r << 1) | ((lo >> i) & 1u);
        if ((carry != 0u) || (r >= divisor)) {
            r -= divisor;
            q |= (1ULL << i);
        }
    }
    *out_q = q;
    *out_r = r;
}

static uint64_t __gcd_u64(uint64_t a, uint64_t b)
{
    while (b != 0u) {
        uint64_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

bool sim_skew_clock_init(sim_skew_clock_t *sc, uint64_t ref_hz, uint64_t nominal_hz, int32_t ppm)
{
    if ((sc == NULL) || (ref_hz == 0u) || (nominal_hz == 0u) || (ppm <= -1000000)) {
        return false;
    }
    uint64_t g = __gcd_u64(ref_hz, nominal_hz);
    uint64_t ref_red = ref_hz / g;
    uint64_t nom_red = nominal_hz / g;
    if (ref_red > (UINT64_MAX / 1000000ULL)) {
        return false;
    }
    memset(sc, 0, sizeof(*sc));
    sc->ref_hz = ref_hz;
    sc->nominal_hz = nominal_hz;
    sc->nom_reduced = nom_red;
    sc->denom = ref_red * 1000000ULL;
    return sim_skew_clock_set_ppm(sc, ppm);
}

bool sim_skew_clock_set_ppm(sim_skew_clock_t *sc, int32_t ppm)
{
    if ((sc == NULL) || (ppm <= -1000000)) {
        return false;
    }
    int64_t scale = 1000000LL + (int64_t)ppm;
    if ((scale <= 0) || (sc->nom_reduced > (UINT64_MAX / (uint64_t)scale))) {
        return false;
    }
    sc->ppm = ppm;
    sc->eff_num = sc->nom_reduced * (uint64_t)scale;
    return true;
}

uint64_t sim_skew_clock_advance(sim_skew_clock_t *sc, uint64_t ref_dt_ticks)
{
    if ((sc == NULL) || (sc->denom == 0u) || (ref_dt_ticks == 0u)) {
        return 0u;
    }
    uint64_t hi = 0u;
    uint64_t lo = 0u;
    __mul_u64_to_u128(ref_dt_ticks, sc->eff_num, &hi, &lo);
    uint64_t new_lo = lo + sc->accum;
    if (new_lo < lo) {
        hi++;
    }
    uint64_t delta = 0u;
    uint64_t rem = 0u;
    __div_u128_by_u64(hi, new_lo, sc->denom, &delta, &rem);
    sc->accum = rem;
    sc->ticks += delta;
    return delta;
}

uint64_t sim_skew_clock_next_edge_ref_dt(const sim_skew_clock_t *sc)
{
    if ((sc == NULL) || (sc->eff_num == 0u)) {
        return 0u;
    }
    uint64_t rem_num = sc->denom - sc->accum;
    return (rem_num + sc->eff_num - 1u) / sc->eff_num;
}

static void __init_stats(sim_wave_pulse_stats_t *st)
{
    memset(st, 0, sizeof(*st));
    st->min_high_ticks = UINT64_MAX;
    st->min_low_ticks = UINT64_MAX;
    st->min_period_ticks = UINT64_MAX;
    st->min_edge_spacing_ticks = UINT64_MAX;
}

static void __update_stats_on_edge(sim_wave_sig_state_t *sig, uint64_t tick, uint8_t val,
                                   uint64_t glitch_thresh)
{
    sim_wave_pulse_stats_t *st = &sig->stats;
    st->edge_count++;

    if (sig->has_edge) {
        uint64_t spacing = tick - sig->last_edge_tick;
        if (spacing < st->min_edge_spacing_ticks) {
            st->min_edge_spacing_ticks = spacing;
        }
        if ((spacing == 0u) || (spacing < glitch_thresh)) {
            st->glitch_count++;
        }
    }

    if (val != 0u) {
        if (sig->has_fall) {
            uint64_t low_w = tick - sig->last_fall_tick;
            st->low_count++;
            st->last_low_ticks = low_w;
            if (low_w < st->min_low_ticks) {
                st->min_low_ticks = low_w;
            }
            if (low_w > st->max_low_ticks) {
                st->max_low_ticks = low_w;
            }
        }
        if (sig->has_rise) {
            uint64_t period = tick - sig->last_rise_tick;
            st->period_count++;
            st->last_period_ticks = period;
            if (period < st->min_period_ticks) {
                st->min_period_ticks = period;
            }
            if (period > st->max_period_ticks) {
                st->max_period_ticks = period;
            }
        }
        sig->has_rise = true;
        sig->last_rise_tick = tick;
    } else {
        if (sig->has_rise) {
            uint64_t high_w = tick - sig->last_rise_tick;
            st->high_count++;
            st->last_high_ticks = high_w;
            if (high_w < st->min_high_ticks) {
                st->min_high_ticks = high_w;
            }
            if (high_w > st->max_high_ticks) {
                st->max_high_ticks = high_w;
            }
        }
        sig->has_fall = true;
        sig->last_fall_tick = tick;
    }

    sig->has_edge = true;
    sig->last_edge_tick = tick;
    sig->cur_val = val;
}

void sim_wave_init(sim_wave_t *wave, sim_wave_edge_t *buf, size_t capacity, bool ring_mode)
{
    if (wave == NULL) {
        return;
    }
    memset(wave, 0, sizeof(*wave));
    wave->edges = buf;
    wave->capacity = capacity;
    wave->ring_mode = ring_mode;
    wave->glitch_threshold_ticks = 1u;
    for (size_t i = 0u; i < SIM_WAVE_MAX_SIGNALS; i++) {
        __init_stats(&wave->signals[i].stats);
    }
}

void sim_wave_define_signal(sim_wave_t *wave, uint8_t signal_id, const char *name, uint8_t init_val)
{
    if ((wave == NULL) || (signal_id >= SIM_WAVE_MAX_SIGNALS)) {
        return;
    }
    sim_wave_sig_state_t *sig = &wave->signals[signal_id];
    memset(sig, 0, sizeof(*sig));
    __init_stats(&sig->stats);
    sig->defined = true;
    sig->init_val = init_val ? 1u : 0u;
    sig->cur_val = sig->init_val;
    if (name != NULL) {
        snprintf(sig->name, sizeof(sig->name), "%s", name);
    } else {
        snprintf(sig->name, sizeof(sig->name), "sig%u", (unsigned)signal_id);
    }
}

void sim_wave_set_glitch_threshold(sim_wave_t *wave, uint64_t min_pulse_ticks)
{
    if (wave != NULL) {
        wave->glitch_threshold_ticks = min_pulse_ticks;
    }
}

bool sim_wave_record(sim_wave_t *wave, uint64_t tick, uint8_t signal_id, uint8_t value)
{
    if ((wave == NULL) || (signal_id >= SIM_WAVE_MAX_SIGNALS)) {
        return false;
    }
    sim_wave_sig_state_t *sig = &wave->signals[signal_id];
    if (!sig->defined) {
        sim_wave_define_signal(wave, signal_id, NULL, 0u);
    }
    if (sig->has_edge && (tick < sig->last_edge_tick)) {
        return false;
    }
    uint8_t norm_val = value ? 1u : 0u;
    if (tick > wave->last_record_tick) {
        wave->last_record_tick = tick;
    }
    if (sig->has_edge && (sig->cur_val == norm_val)) {
        return true;
    }
    if (!sig->has_edge && (sig->init_val == norm_val)) {
        return true;
    }

    __update_stats_on_edge(sig, tick, norm_val, wave->glitch_threshold_ticks);
    if ((wave->edges != NULL) && (wave->capacity > 0u)) {
        if (wave->count < wave->capacity) {
            wave->edges[wave->write_idx].tick = tick;
            wave->edges[wave->write_idx].signal_id = signal_id;
            wave->edges[wave->write_idx].value = norm_val;
            wave->write_idx = (wave->write_idx + 1u) % wave->capacity;
            wave->count++;
        } else if (wave->ring_mode) {
            wave->edges[wave->write_idx].tick = tick;
            wave->edges[wave->write_idx].signal_id = signal_id;
            wave->edges[wave->write_idx].value = norm_val;
            wave->write_idx = (wave->write_idx + 1u) % wave->capacity;
            wave->overflowed = true;
        } else {
            wave->overflowed = true;
            return false;
        }
    }
    return true;
}

bool sim_wave_measure_pulse(const sim_wave_t *wave, uint8_t signal_id,
                            uint64_t start_tick, uint64_t end_tick,
                            uint64_t glitch_threshold_ticks,
                            sim_wave_pulse_stats_t *out_stats)
{
    if ((wave == NULL) || (out_stats == NULL) || (signal_id >= SIM_WAVE_MAX_SIGNALS) ||
        (wave->edges == NULL) || (wave->count == 0u)) {
        return false;
    }

    sim_wave_sig_state_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    __init_stats(&tmp.stats);

    size_t start_pos = (wave->count == wave->capacity && wave->ring_mode) ? wave->write_idx : 0u;
    for (size_t i = 0u; i < wave->count; i++) {
        size_t idx = (start_pos + i) % wave->capacity;
        const sim_wave_edge_t *e = &wave->edges[idx];
        if ((e->signal_id != signal_id) || (e->tick < start_tick) || (e->tick > end_tick)) {
            continue;
        }
        __update_stats_on_edge(&tmp, e->tick, e->value, glitch_threshold_ticks);
    }

    *out_stats = tmp.stats;
    return tmp.stats.edge_count > 0u;
}

bool sim_wave_get_signal_stats(const sim_wave_t *wave, uint8_t signal_id,
                               sim_wave_pulse_stats_t *out_stats)
{
    if ((wave == NULL) || (out_stats == NULL) || (signal_id >= SIM_WAVE_MAX_SIGNALS)) {
        return false;
    }
    *out_stats = wave->signals[signal_id].stats;
    return wave->signals[signal_id].defined;
}

bool sim_wave_dump_vcd(const sim_wave_t *wave, const char *path, uint64_t timescale_ns)
{
    if ((wave == NULL) || (path == NULL)) {
        return false;
    }
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return false;
    }
    uint64_t ts = (timescale_ns == 0u) ? 1u : timescale_ns;
    fprintf(fp, "$version sim_clock 1.0 $end\n");
    fprintf(fp, "$timescale %" PRIu64 "ns $end\n", ts);
    fprintf(fp, "$scope module sim $end\n");
    for (size_t i = 0u; i < SIM_WAVE_MAX_SIGNALS; i++) {
        if (wave->signals[i].defined) {
            fprintf(fp, "$var wire 1 %c %s $end\n", (char)('!' + i), wave->signals[i].name);
        }
    }
    fprintf(fp, "$upscope $end\n");
    fprintf(fp, "$enddefinitions $end\n");
    fprintf(fp, "$dumpvars\n");
    for (size_t i = 0u; i < SIM_WAVE_MAX_SIGNALS; i++) {
        if (wave->signals[i].defined) {
            fprintf(fp, "%u%c\n", (unsigned)wave->signals[i].init_val, (char)('!' + i));
        }
    }
    fprintf(fp, "$end\n");

    if ((wave->edges != NULL) && (wave->count > 0u)) {
        size_t start_pos = (wave->count == wave->capacity && wave->ring_mode) ? wave->write_idx : 0u;
        uint64_t cur_t = UINT64_MAX;
        for (size_t i = 0u; i < wave->count; i++) {
            size_t idx = (start_pos + i) % wave->capacity;
            const sim_wave_edge_t *e = &wave->edges[idx];
            if (e->tick != cur_t) {
                cur_t = e->tick;
                fprintf(fp, "#%" PRIu64 "\n", cur_t);
            }
            fprintf(fp, "%u%c\n", (unsigned)e->value, (char)('!' + e->signal_id));
        }
    }

    int rc = fclose(fp);
    return rc == 0;
}
