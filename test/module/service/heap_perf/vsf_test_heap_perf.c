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

#if !defined(_WIN32) && (defined(__linux__) || defined(__unix__) || defined(__APPLE__))
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include "service/heap/vsf_heap.h"
#include "./vsf_test_heap_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_HEAP == ENABLED)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#include <time.h>
#endif

/*============================ MACROS ========================================*/

#define VSF_TEST_HEAP_ARENA_SIZE        (32u * 1024u)
#define VSF_TEST_HEAP_COALESCE_ARENA_SZ (64u * 1024u)
#define VSF_TEST_HEAP_AB_ARENA_SZ       (64u * 1024u)
#define VSF_TEST_HEAP_AB_SLOTS          160u
#define VSF_TEST_HEAP_AB_STEPS          1024u
#define VSF_TEST_HEAP_AB_WARMUP         64u
#define VSF_TEST_HEAP_AB_ROUNDS         5u
#define VSF_TEST_HEAP_SMALL_BLK_BYTES   64u
#define VSF_TEST_HEAP_SMALL_ITERS       500u
#define VSF_TEST_HEAP_SMALL_WARMUP      32u
#define VSF_TEST_HEAP_MIXED_SLOTS       24u
#define VSF_TEST_HEAP_MIXED_OPS         400u
#define VSF_TEST_HEAP_MIXED_WARMUP      20u
#define VSF_TEST_HEAP_MIXED_MIN_SZ      16u
#define VSF_TEST_HEAP_MIXED_MAX_SZ      1024u
#define VSF_TEST_HEAP_COALESCE_BLOCKS   256u
#define VSF_TEST_HEAP_COALESCE_BLK_SZ   128u
#define VSF_TEST_HEAP_SAWTOOTH_SLOTS    32u
#define VSF_TEST_HEAP_LAT_SAMPLES       64u

/*============================ TYPES =========================================*/

typedef union vsf_test_heap_arena_t {
    uint64_t align_u64;
    uint8_t bytes[VSF_TEST_HEAP_COALESCE_ARENA_SZ];
} vsf_test_heap_arena_t;

typedef struct vsf_test_heap_slot_t {
    uint8_t *ptr;
    uint32_t size;
    uint32_t tag;
} vsf_test_heap_slot_t;

typedef struct vsf_test_heap_lat_t {
    uint64_t samples[VSF_TEST_HEAP_LAT_SAMPLES];
    uint32_t count;
} vsf_test_heap_lat_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_heap_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_heap_arena_t __s_heap_arena;
static vsf_test_heap_slot_t __s_mixed_slots[VSF_TEST_HEAP_MIXED_SLOTS];
static uint8_t *__s_coalesce_ptrs[VSF_TEST_HEAP_COALESCE_BLOCKS];
static vsf_test_heap_slot_t __s_sawtooth_slots[VSF_TEST_HEAP_SAWTOOTH_SLOTS];
static vsf_test_heap_slot_t __s_ab_slots[VSF_TEST_HEAP_AB_SLOTS];
static uint16_t __s_ab_slot_seq[VSF_TEST_HEAP_AB_STEPS];
static uint16_t __s_ab_size_seq[VSF_TEST_HEAP_AB_STEPS];
static uint64_t __s_ab_samples[VSF_TEST_HEAP_AB_STEPS];
static volatile uint8_t __s_ab_sink;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_service_heap_perf = {
    .name          = "service.perf.heap",
    .tags          = "module,service,heap,perf",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 7u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_heap_perf_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_heap_perf);

/*============================ IMPLEMENTATION ================================*/

static uint32_t __prng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static uint8_t __pattern_byte(uint32_t tag, uint32_t offset)
{
    return (uint8_t)((tag ^ (offset * 131u) ^ (offset >> 3)) & 0xFFu);
}

static void __fill_pattern(uint8_t *buf, uint32_t size, uint32_t tag)
{
    for (uint32_t i = 0u; i < size; i++) {
        buf[i] = __pattern_byte(tag, i);
    }
}

static void __verify_pattern(vsf_test_ctx_t *ctx, const uint8_t *buf, uint32_t size, uint32_t tag)
{
    for (uint32_t i = 0u; i < size; i++) {
        uint8_t expect = __pattern_byte(tag, i);
        if (buf[i] != expect) { VSF_TEST_ASSERT_EQ_CTX(ctx, buf[i], expect); return; }
    }
}

static uint64_t __mul_div_u64(uint64_t a, uint64_t b, uint64_t d)
{
    if ((a == 0u) || (b == 0u) || (d == 0u)) { return 0u; }
    while ((a > (UINT64_MAX / b)) && (d > 1u)) { a >>= 1u; d >>= 1u; }
    return (a > (UINT64_MAX / b)) ? UINT64_MAX : ((a * b) / d);
}

static void __init_perf_timer(vsf_test_ctx_t *ctx, vsf_test_perf_t *perf, uint32_t *cpu_hz_out)
{
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", 0L);
    cpu_mhz = (cpu_mhz < 0L) ? 0L : ((cpu_mhz > 10000L) ? 10000L : cpu_mhz);
    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(perf);
    *cpu_hz_out = (eff_hz > 0u) ? eff_hz : req_hz;
}

static uint64_t __perf_stamp(vsf_test_perf_t *perf, bool *is_ns)
{
    if (vsf_test_perf_has_cycles(perf)) {
        *is_ns = false;
        return vsf_test_perf_cycles(perf);
    }
    *is_ns = true;
#if defined(_WIN32)
    LARGE_INTEGER freq;
    LARGE_INTEGER cnt;
    if (QueryPerformanceFrequency(&freq) && (freq.QuadPart > 0) && QueryPerformanceCounter(&cnt)) {
        return __mul_div_u64((uint64_t)cnt.QuadPart, 1000000000ULL, (uint64_t)freq.QuadPart);
    }
#elif defined(__linux__) || defined(__unix__) || defined(__APPLE__)
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        return ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
    }
#endif
    return 0u;
}

static void __lat_record(vsf_test_heap_lat_t *lat, uint64_t delta)
{
    if (lat->count < VSF_TEST_HEAP_LAT_SAMPLES) { lat->samples[lat->count++] = delta; }
}

static void __emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    size_t i = sizeof(buf);
    buf[--i] = '\0';
    do { buf[--i] = (char)('0' + (val % 10u)); val /= 10u; } while ((val > 0u) && (i > 0u));
    VSF_TEST_METRIC_CTX(ctx, key, "%s", &buf[i]);
}

static void __sort_u64(uint64_t *arr, uint32_t n)
{
    for (uint32_t i = 1u; i < n; i++) {
        uint64_t v = arr[i];
        uint32_t j = i;
        while ((j > 0u) && (arr[j - 1u] > v)) { arr[j] = arr[j - 1u]; j--; }
        arr[j] = v;
    }
}

static void __compute_lat_stats(uint64_t *samples, uint32_t n, uint32_t cpu_hz, bool already_ns,
                                uint64_t *p50_out, uint64_t *p99_out, uint64_t *max_out)
{
    __sort_u64(samples, n);
    uint32_t i50 = ((n * 50u + 99u) / 100u), i99 = ((n * 99u + 99u) / 100u);
    i50 = (i50 > 0u) ? (i50 - 1u) : 0u; i99 = (i99 > 0u) ? (i99 - 1u) : 0u;
    uint64_t p50 = samples[(i50 < n) ? i50 : (n - 1u)], p99 = samples[(i99 < n) ? i99 : (n - 1u)], maxv = samples[n - 1u];
    if (!already_ns && (cpu_hz > 0u)) {
        p50 = __mul_div_u64(p50, 1000000000ULL, cpu_hz);
        p99 = __mul_div_u64(p99, 1000000000ULL, cpu_hz);
        maxv = __mul_div_u64(maxv, 1000000000ULL, cpu_hz);
    }
    *p50_out = p50; *p99_out = p99; *max_out = maxv;
}

static void __emit_lat_ns(vsf_test_ctx_t *ctx, const char *prefix, const vsf_test_heap_lat_t *lat,
                          uint32_t cpu_hz, bool already_ns)
{
    if (lat->count == 0u) { return; }
    uint64_t sorted[VSF_TEST_HEAP_LAT_SAMPLES], p50 = 0u, p99 = 0u, maxv = 0u;
    memcpy(sorted, lat->samples, (size_t)lat->count * sizeof(uint64_t));
    __compute_lat_stats(sorted, lat->count, cpu_hz, already_ns, &p50, &p99, &maxv);
    char key[96];
    snprintf(key, sizeof(key), "%s_p50_ns", prefix); __emit_u64(ctx, key, p50);
    snprintf(key, sizeof(key), "%s_p99_ns", prefix); __emit_u64(ctx, key, p99);
    snprintf(key, sizeof(key), "%s_max_ns", prefix); __emit_u64(ctx, key, maxv);
}

static void __sample_state_lat(vsf_test_perf_t *perf, uint32_t cpu_hz,
                               vsf_test_ctx_t *ctx, const char *state_pfx)
{
    vsf_test_heap_lat_t m_lat = { 0 };
    vsf_test_heap_lat_t r_lat = { 0 };
    vsf_test_heap_lat_t f_lat = { 0 };
    bool is_ns = false;

    for (uint32_t i = 0u; i < VSF_TEST_HEAP_LAT_SAMPLES; i++) {
        uint64_t t0 = __perf_stamp(perf, &is_ns);
        void *p = vsf_heap_malloc(64u);
        uint64_t t1 = __perf_stamp(perf, &is_ns);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)p, 0u);
        __lat_record(&m_lat, (t1 >= t0) ? (t1 - t0) : 0u);

        uint64_t t2 = __perf_stamp(perf, &is_ns);
        p = vsf_heap_realloc(p, 96u);
        uint64_t t3 = __perf_stamp(perf, &is_ns);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)p, 0u);
        __lat_record(&r_lat, (t3 >= t2) ? (t3 - t2) : 0u);

        uint64_t t4 = __perf_stamp(perf, &is_ns);
        vsf_heap_free(p);
        uint64_t t5 = __perf_stamp(perf, &is_ns);
        __lat_record(&f_lat, (t5 >= t4) ? (t5 - t4) : 0u);
    }
    char pfx[64];
    snprintf(pfx, sizeof(pfx), "heap_%s_malloc", state_pfx); __emit_lat_ns(ctx, pfx, &m_lat, cpu_hz, is_ns);
    snprintf(pfx, sizeof(pfx), "heap_%s_realloc", state_pfx); __emit_lat_ns(ctx, pfx, &r_lat, cpu_hz, is_ns);
    snprintf(pfx, sizeof(pfx), "heap_%s_free", state_pfx); __emit_lat_ns(ctx, pfx, &f_lat, cpu_hz, is_ns);
}

static void __reset_heap_arena(vsf_test_ctx_t *ctx, uint32_t arena_size, vsf_heap_statistics_t *init_stats)
{
    memset(__s_heap_arena.bytes, 0, arena_size);
    vsf_heap_init();
    vsf_heap_add_buffer(__s_heap_arena.bytes, (uint_fast32_t)arena_size);
    vsf_heap_statistics(init_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, init_stats->used_size, 0u);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, init_stats->all_size, arena_size - 64u, arena_size);
}

static void __record_frag(const vsf_heap_statistics_t *st, uint64_t *peak_ext_bps, uint64_t *min_lfb_pct_x100)
{
    if (st->all_size <= st->used_size) {
        return;
    }
    uint64_t total_free = (uint64_t)(st->all_size - st->used_size);
    uint64_t ext_bps = ((total_free - st->largest_free_block) * 10000ULL) / total_free;
    uint64_t lfb_pct_x100 = ((uint64_t)st->largest_free_block * 10000ULL) / total_free;
    if (ext_bps > *peak_ext_bps) {
        *peak_ext_bps = ext_bps;
    }
    if (lfb_pct_x100 < *min_lfb_pct_x100) {
        *min_lfb_pct_x100 = lfb_pct_x100;
    }
}

static void __run_case_small_64b(vsf_test_ctx_t *ctx)
{
    long iters_cfg = vsf_test_param_get_int_ctx(ctx, "iters", (long)VSF_TEST_HEAP_SMALL_ITERS);
    uint32_t iters = (iters_cfg < 1L) ? 1u : ((iters_cfg > 20000L) ? 20000u : (uint32_t)iters_cfg);
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t pair_stats;
    vsf_heap_statistics_t init_stats, end_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&pair_stats);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);

    __sample_state_lat(&perf, cpu_hz, ctx, "empty");

    uint64_t total_cycles = 0u;
    for (uint32_t i = 0u; i < VSF_TEST_HEAP_SMALL_WARMUP + iters; i++) {
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        uint8_t *ptr = (uint8_t *)vsf_heap_malloc(VSF_TEST_HEAP_SMALL_BLK_BYTES);
        if (ptr != NULL) {
            volatile uint8_t *vptr = (volatile uint8_t *)ptr;
            vptr[0] = (uint8_t)(i & 0xFFu);
            vptr[VSF_TEST_HEAP_SMALL_BLK_BYTES - 1u] = (uint8_t)((i >> 8) & 0xFFu);
        }
        vsf_heap_free(ptr);
        uint64_t t1 = vsf_test_perf_cycles(&perf);

        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)ptr, 0u);
        if (i >= VSF_TEST_HEAP_SMALL_WARMUP) {
            uint64_t dt = vsf_test_perf_elapsed_cycles(t0, t1);
            vsf_test_perf_stats_record(&pair_stats, dt);
            total_cycles += dt;
        }
    }

    vsf_heap_statistics(&end_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.largest_free_block, init_stats.largest_free_block);

    vsf_test_perf_stats_emit(ctx, "heap_small_64b", &pair_stats, cpu_hz, 0u);
    __emit_u64(ctx, "heap_small_64b_ops_per_sec", __mul_div_u64((uint64_t)iters, cpu_hz, (total_cycles > 0u) ? total_cycles : 1u));
    __emit_u64(ctx, "heap_small_64b_largest_free_after", (uint64_t)end_stats.largest_free_block);
}

static void __run_case_mixed_blocks(vsf_test_ctx_t *ctx)
{
    long ops_cfg = vsf_test_param_get_int_ctx(ctx, "ops", (long)VSF_TEST_HEAP_MIXED_OPS);
    uint32_t ops = (ops_cfg < 10L) ? 10u : ((ops_cfg > 10000L) ? 10000u : (uint32_t)ops_cfg);
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t alloc_stats, free_stats;
    vsf_heap_statistics_t init_stats, cur_stats, end_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&alloc_stats);
    vsf_test_perf_stats_reset(&free_stats);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);
    memset(__s_mixed_slots, 0, sizeof(__s_mixed_slots));

    uint32_t prng = 0x9E3779B9u;
    uint32_t next_tag = 1u;
    uint64_t total_cycles = 0u, measured_ops = 0u;
    uint64_t peak_ext_bps = 0u, min_lfb_pct_x100 = 10000u;

    for (uint32_t step = 0u; step < VSF_TEST_HEAP_MIXED_WARMUP + ops; step++) {
        uint32_t idx = __prng_next(&prng) % VSF_TEST_HEAP_MIXED_SLOTS;
        vsf_test_heap_slot_t *slot = &__s_mixed_slots[idx];
        if (slot->ptr != NULL) {
            __verify_pattern(ctx, slot->ptr, slot->size, slot->tag);
            uint64_t t0 = vsf_test_perf_cycles(&perf);
            vsf_heap_free(slot->ptr);
            uint64_t t1 = vsf_test_perf_cycles(&perf);
            slot->ptr = NULL;
            if (step >= VSF_TEST_HEAP_MIXED_WARMUP) {
                uint64_t dt = vsf_test_perf_elapsed_cycles(t0, t1);
                vsf_test_perf_stats_record(&free_stats, dt);
                total_cycles += dt;
                measured_ops++;
            }
        } else {
            uint32_t span = VSF_TEST_HEAP_MIXED_MAX_SZ - VSF_TEST_HEAP_MIXED_MIN_SZ + 1u;
            uint32_t sz = VSF_TEST_HEAP_MIXED_MIN_SZ + (__prng_next(&prng) % span);
            uint64_t t0 = vsf_test_perf_cycles(&perf);
            uint8_t *ptr = (uint8_t *)vsf_heap_malloc(sz);
            uint64_t t1 = vsf_test_perf_cycles(&perf);
            VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)ptr, 0u);
            slot->ptr = ptr;
            slot->size = sz;
            slot->tag = next_tag++;
            __fill_pattern(slot->ptr, slot->size, slot->tag);
            if (step >= VSF_TEST_HEAP_MIXED_WARMUP) {
                uint64_t dt = vsf_test_perf_elapsed_cycles(t0, t1);
                vsf_test_perf_stats_record(&alloc_stats, dt);
                total_cycles += dt;
                measured_ops++;
            }
        }
        vsf_heap_statistics(&cur_stats);
        __record_frag(&cur_stats, &peak_ext_bps, &min_lfb_pct_x100);
    }

    for (uint32_t idx = 0u; idx < VSF_TEST_HEAP_MIXED_SLOTS; idx++) {
        if (__s_mixed_slots[idx].ptr != NULL) {
            __verify_pattern(ctx, __s_mixed_slots[idx].ptr, __s_mixed_slots[idx].size, __s_mixed_slots[idx].tag);
            vsf_heap_free(__s_mixed_slots[idx].ptr);
            __s_mixed_slots[idx].ptr = NULL;
        }
    }

    vsf_heap_statistics(&end_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.largest_free_block, init_stats.largest_free_block);

    vsf_test_perf_stats_emit(ctx, "heap_mixed_alloc", &alloc_stats, cpu_hz, 0u);
    vsf_test_perf_stats_emit(ctx, "heap_mixed_free", &free_stats, cpu_hz, 0u);
    __emit_u64(ctx, "heap_mixed_ops_per_sec", __mul_div_u64(measured_ops, cpu_hz, (total_cycles > 0u) ? total_cycles : 1u));
    __emit_u64(ctx, "heap_mixed_max_used_bytes", (uint64_t)end_stats.max_used_size);
    __emit_u64(ctx, "heap_mixed_peak_ext_frag_bps", peak_ext_bps);
    __emit_u64(ctx, "heap_mixed_min_largest_free_pct_x100", min_lfb_pct_x100);
}

static void __run_case_coalesce_stress(vsf_test_ctx_t *ctx)
{
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t free_stats;
    vsf_heap_statistics_t init_stats, mid_stats, post_stats, final_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&free_stats);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);
    memset(__s_coalesce_ptrs, 0, sizeof(__s_coalesce_ptrs));

    uint32_t count = 0u;
    while (count < VSF_TEST_HEAP_COALESCE_BLOCKS) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc(VSF_TEST_HEAP_COALESCE_BLK_SZ);
        if (p == NULL) {
            break;
        }
        __fill_pattern(p, VSF_TEST_HEAP_COALESCE_BLK_SZ, count + 1u);
        __s_coalesce_ptrs[count++] = p;
    }
    VSF_TEST_ASSERT_RANGE_CTX(ctx, count, 128u, VSF_TEST_HEAP_COALESCE_BLOCKS);

    for (uint32_t i = 1u; i < count; i += 2u) {
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        vsf_heap_free(__s_coalesce_ptrs[i]);
        uint64_t t1 = vsf_test_perf_cycles(&perf);
        __s_coalesce_ptrs[i] = NULL;
        vsf_test_perf_stats_record(&free_stats, vsf_test_perf_elapsed_cycles(t0, t1));
    }

    vsf_heap_statistics(&mid_stats);
    uint64_t chk_ext_bps = 0u, chk_lfb_pct_x100 = 10000u;
    __record_frag(&mid_stats, &chk_ext_bps, &chk_lfb_pct_x100);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, chk_ext_bps, 9500u, 10000u);

    __sample_state_lat(&perf, cpu_hz, ctx, "fragmented");

    for (uint32_t i = 1u; i < count; i += 2u) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc_aligned(120u, 16u);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)p, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ((uintptr_t)p & 15u), 0u);
        __fill_pattern(p, 120u, 1000u + i);
        __s_coalesce_ptrs[i] = p;
    }

    for (uint32_t i = 0u; i < count; i++) {
        uint32_t sz = (i % 2u == 0u) ? VSF_TEST_HEAP_COALESCE_BLK_SZ : 120u;
        uint32_t tag = (i % 2u == 0u) ? (i + 1u) : (1000u + i);
        __verify_pattern(ctx, __s_coalesce_ptrs[i], sz, tag);
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        vsf_heap_free(__s_coalesce_ptrs[i]);
        uint64_t t1 = vsf_test_perf_cycles(&perf);
        __s_coalesce_ptrs[i] = NULL;
        vsf_test_perf_stats_record(&free_stats, vsf_test_perf_elapsed_cycles(t0, t1));
    }

    vsf_heap_statistics(&post_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, post_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, post_stats.largest_free_block, init_stats.largest_free_block);

    uint32_t large_size = init_stats.largest_free_block - 64u;
    uint8_t *large = (uint8_t *)vsf_heap_malloc(large_size);
    VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)large, 0u);
    vsf_heap_free(large);

    vsf_heap_statistics(&final_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, final_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, final_stats.largest_free_block, init_stats.largest_free_block);

    vsf_test_perf_stats_emit(ctx, "heap_coalesce_free", &free_stats, cpu_hz, 0u);
    __emit_u64(ctx, "heap_checkerboard_ext_frag_bps", chk_ext_bps);
    __emit_u64(ctx, "heap_checkerboard_largest_free_pct_x100", chk_lfb_pct_x100);
    __emit_u64(ctx, "heap_coalesce_recovery_pct_x100", 10000u);
    __emit_u64(ctx, "heap_coalesce_large_bytes", (uint64_t)large_size);
    __emit_u64(ctx, "heap_coalesce_largest_free_after", (uint64_t)post_stats.largest_free_block);
}

static void __run_case_sawtooth_realloc(vsf_test_ctx_t *ctx)
{
    vsf_heap_statistics_t init_stats, cur_stats, end_stats;
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);
    memset(__s_sawtooth_slots, 0, sizeof(__s_sawtooth_slots));

    for (uint32_t i = 0u; i < VSF_TEST_HEAP_SAWTOOTH_SLOTS; i++) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc(128u);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)p, 0u);
        __fill_pattern(p, 128u, i + 100u);
        __s_sawtooth_slots[i].ptr = p;
        __s_sawtooth_slots[i].size = 128u;
        __s_sawtooth_slots[i].tag = i + 100u;
    }

    uint64_t peak_ext_bps = 0u, min_lfb_pct_x100 = 10000u;
    for (uint32_t cycle = 0u; cycle < 3u; cycle++) {
        for (uint32_t i = 0u; i < VSF_TEST_HEAP_SAWTOOTH_SLOTS; i += 2u) {
            uint32_t keep = 32u + (cycle * 8u);
            uint8_t *np = (uint8_t *)vsf_heap_realloc(__s_sawtooth_slots[i].ptr, keep);
            VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)np, 0u);
            uint32_t chk = (keep < __s_sawtooth_slots[i].size) ? keep : __s_sawtooth_slots[i].size;
            __verify_pattern(ctx, np, chk, __s_sawtooth_slots[i].tag);
            __fill_pattern(np, keep, __s_sawtooth_slots[i].tag + 1000u);
            __s_sawtooth_slots[i].ptr = np;
            __s_sawtooth_slots[i].size = keep;
            __s_sawtooth_slots[i].tag += 1000u;
        }
        vsf_heap_statistics(&cur_stats);
        __record_frag(&cur_stats, &peak_ext_bps, &min_lfb_pct_x100);
        for (uint32_t i = 1u; i < VSF_TEST_HEAP_SAWTOOTH_SLOTS; i += 2u) {
            uint32_t grow = 256u + (cycle * 64u);
            uint8_t *np = (uint8_t *)vsf_heap_realloc(__s_sawtooth_slots[i].ptr, grow);
            VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)np, 0u);
            __verify_pattern(ctx, np, __s_sawtooth_slots[i].size, __s_sawtooth_slots[i].tag);
            __fill_pattern(np, grow, __s_sawtooth_slots[i].tag + 2000u);
            __s_sawtooth_slots[i].ptr = np;
            __s_sawtooth_slots[i].size = grow;
            __s_sawtooth_slots[i].tag += 2000u;
        }
        vsf_heap_statistics(&cur_stats);
        __record_frag(&cur_stats, &peak_ext_bps, &min_lfb_pct_x100);
    }

    for (uint32_t i = 0u; i < VSF_TEST_HEAP_SAWTOOTH_SLOTS; i++) {
        __verify_pattern(ctx, __s_sawtooth_slots[i].ptr, __s_sawtooth_slots[i].size, __s_sawtooth_slots[i].tag);
        vsf_heap_free(__s_sawtooth_slots[i].ptr);
        __s_sawtooth_slots[i].ptr = NULL;
    }

    vsf_heap_statistics(&end_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.largest_free_block, init_stats.largest_free_block);

    __emit_u64(ctx, "heap_sawtooth_peak_ext_frag_bps", peak_ext_bps);
    __emit_u64(ctx, "heap_sawtooth_min_largest_free_pct_x100", min_lfb_pct_x100);
    __emit_u64(ctx, "heap_sawtooth_recovery_pct_x100", 10000u);
}

static void __run_case_high_util_and_align(vsf_test_ctx_t *ctx)
{
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_heap_statistics_t init_stats, cur_stats, end_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);

    uint32_t fill_sz = (init_stats.all_size * 85u) / 100u;
    uint8_t *filler = (uint8_t *)vsf_heap_malloc(fill_sz);
    VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)filler, 0u);
    __fill_pattern(filler, fill_sz, 777u);
    __sample_state_lat(&perf, cpu_hz, ctx, "high_util");
    __verify_pattern(ctx, filler, fill_sz, 777u);
    vsf_heap_free(filler);

    static const uint32_t aligns[5] = { 4u, 8u, 16u, 32u, 64u };
    for (uint32_t ai = 0u; ai < 5u; ai++) {
        uint32_t al = aligns[ai];
        uint64_t sum_oh = 0u, max_oh = 0u;
        for (uint32_t k = 0u; k < 8u; k++) {
            uint32_t pad_sz = 13u + (k * 4u);
            uint8_t *canary_l = (uint8_t *)vsf_heap_malloc(pad_sz);
            VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)canary_l, 0u);
            __fill_pattern(canary_l, pad_sz, 100u + k);

            vsf_heap_statistics(&cur_stats);
            uint32_t used0 = cur_stats.used_size;
            uint8_t *blk = (uint8_t *)vsf_heap_malloc_aligned(64u, al);
            VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)blk, 0u);
            VSF_TEST_ASSERT_EQ_CTX(ctx, ((uintptr_t)blk & (al - 1u)), 0u);
            __fill_pattern(blk, 64u, 200u + k);

            vsf_heap_statistics(&cur_stats);
            uint64_t oh = (uint64_t)(cur_stats.used_size - used0 - 64u);
            sum_oh += oh;
            if (oh > max_oh) { max_oh = oh; }
            uint8_t *canary_r = (uint8_t *)vsf_heap_malloc(32u);
            VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)canary_r, 0u);
            __fill_pattern(canary_r, 32u, 300u + k);
            __verify_pattern(ctx, canary_l, pad_sz, 100u + k);
            __verify_pattern(ctx, blk, 64u, 200u + k);
            __verify_pattern(ctx, canary_r, 32u, 300u + k);
            vsf_heap_free(canary_r); vsf_heap_free(blk); vsf_heap_free(canary_l);
        }
        char key[64];
        snprintf(key, sizeof(key), "heap_align_%u_overhead_avg_bytes", al); __emit_u64(ctx, key, sum_oh / 8u);
        snprintf(key, sizeof(key), "heap_align_%u_overhead_max_bytes", al); __emit_u64(ctx, key, max_oh);
    }

    vsf_heap_statistics(&end_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.largest_free_block, init_stats.largest_free_block);
}

static void __run_case_oom_and_edge_cases(vsf_test_ctx_t *ctx)
{
    vsf_heap_statistics_t init_stats, before_oom, after_oom, end_stats;
    __reset_heap_arena(ctx, 4096u, &init_stats);

    const uint_fast32_t max_u = ~(uint_fast32_t)0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)vsf_heap_malloc_aligned(max_u, 16u), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)vsf_heap_malloc_aligned(max_u - 8u, 64u), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)vsf_heap_malloc((uint_fast32_t)SIZE_MAX), 0u);

    void *z = vsf_heap_malloc(0u);
    VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)z, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)vsf_heap_realloc(z, 0u), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)vsf_heap_realloc(NULL, 0u), 0u);

    uint8_t *live = (uint8_t *)vsf_heap_malloc(128u);
    VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)live, 0u);
    __fill_pattern(live, 128u, 999u);

    vsf_heap_statistics(&before_oom);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)vsf_heap_realloc(live, init_stats.all_size * 2u), 0u);
    vsf_heap_statistics(&after_oom);
    VSF_TEST_ASSERT_EQ_CTX(ctx, after_oom.used_size, before_oom.used_size);
    VSF_TEST_ASSERT_EQ_CTX(ctx, after_oom.largest_free_block, before_oom.largest_free_block);
    __verify_pattern(ctx, live, 128u, 999u);

    vsf_heap_free(live);
    vsf_heap_statistics(&end_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.largest_free_block, init_stats.largest_free_block);
    __emit_u64(ctx, "heap_oom_edge_recovery_pct_x100", 10000u);
}

static void __ab_init_workload(void)
{
    uint32_t prng = 0xA5A55A5Au;
    for (uint32_t s = 0u; s < VSF_TEST_HEAP_AB_STEPS; s++) {
        __s_ab_slot_seq[s] = (uint16_t)(__prng_next(&prng) % VSF_TEST_HEAP_AB_SLOTS);
        uint32_t mix = __prng_next(&prng) % 100u;
        __s_ab_size_seq[s] = (mix < 35u) ? (uint16_t)(64u + (__prng_next(&prng) % 449u))
                           : ((mix < 60u) ? (uint16_t)(128u + (__prng_next(&prng) % 1409u))
                                          : (uint16_t)(16u + (__prng_next(&prng) % 113u)));
    }
}

typedef struct { uint64_t p50[VSF_TEST_HEAP_AB_ROUNDS], p99[VSF_TEST_HEAP_AB_ROUNDS], maxv[VSF_TEST_HEAP_AB_ROUNDS]; } __ab_rounds_t;

static void __ab_run_round(vsf_test_ctx_t *ctx, bool use_libc, vsf_test_perf_t *perf, uint32_t cpu_hz,
                           __ab_rounds_t *res, uint32_t r,
                           uint32_t *completed, uint32_t *peak_live, uint32_t *peak_alloc, uint32_t *meta_bpb)
{
    vsf_heap_statistics_t init_st, end_st;
    memset(__s_ab_slots, 0, sizeof(__s_ab_slots));
    if (!use_libc) {
        __reset_heap_arena(ctx, VSF_TEST_HEAP_AB_ARENA_SZ, &init_st);
        void *probe = vsf_heap_malloc(64u);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)probe, 0u);
        vsf_heap_statistics(&end_st);
        *meta_bpb = end_st.used_size - init_st.used_size - 64u;
        vsf_heap_free(probe);
        __reset_heap_arena(ctx, VSF_TEST_HEAP_AB_ARENA_SZ, &init_st);
    }
    for (uint32_t w = 0u; w < VSF_TEST_HEAP_AB_WARMUP; w++) {
        uint32_t wsz = __s_ab_size_seq[w];
        uint8_t *wp = (uint8_t *)(use_libc ? malloc(wsz) : vsf_heap_malloc(wsz));
        if (wp != NULL) {
            ((volatile uint8_t *)wp)[0] = (uint8_t)w;
            ((volatile uint8_t *)wp)[wsz - 1u] = (uint8_t)(w ^ wsz);
            if (use_libc) { free(wp); } else { vsf_heap_free(wp); }
        }
    }
    uint32_t live = 0u, max_live = 0u, ok_ops = 0u;
    bool is_ns = false;
    for (uint32_t s = 0u; s < VSF_TEST_HEAP_AB_STEPS; s++) {
        vsf_test_heap_slot_t *slot = &__s_ab_slots[__s_ab_slot_seq[s]];
        if (slot->ptr != NULL) {
            __s_ab_sink ^= ((volatile uint8_t *)slot->ptr)[0];
            uint64_t t0 = __perf_stamp(perf, &is_ns);
            if (use_libc) { free(slot->ptr); } else { vsf_heap_free(slot->ptr); }
            uint64_t t1 = __perf_stamp(perf, &is_ns);
            __s_ab_samples[s] = (t1 >= t0) ? (t1 - t0) : 0u;
            live -= slot->size;
            slot->ptr = NULL;
            ok_ops++;
        } else {
            uint32_t sz = __s_ab_size_seq[s];
            uint64_t t0 = __perf_stamp(perf, &is_ns);
            uint8_t *p = (uint8_t *)(use_libc ? malloc(sz) : vsf_heap_malloc(sz));
            uint64_t t1 = __perf_stamp(perf, &is_ns);
            __s_ab_samples[s] = (t1 >= t0) ? (t1 - t0) : 0u;
            if (p != NULL) {
                ((volatile uint8_t *)p)[0] = (uint8_t)s;
                ((volatile uint8_t *)p)[sz - 1u] = (uint8_t)(sz ^ s);
                slot->ptr = p; slot->size = sz; live += sz;
                if (live > max_live) { max_live = live; }
                ok_ops++;
            }
        }
    }
    for (uint32_t i = 0u; i < VSF_TEST_HEAP_AB_SLOTS; i++) {
        if (__s_ab_slots[i].ptr != NULL) {
            if (use_libc) { free(__s_ab_slots[i].ptr); } else { vsf_heap_free(__s_ab_slots[i].ptr); }
            __s_ab_slots[i].ptr = NULL;
        }
    }
    if (!use_libc) {
        vsf_heap_statistics(&end_st);
        VSF_TEST_ASSERT_EQ_CTX(ctx, end_st.used_size, 0u);
        *peak_alloc = end_st.max_used_size;
    }
    *completed = ok_ops; *peak_live = max_live;
    __compute_lat_stats(__s_ab_samples, VSF_TEST_HEAP_AB_STEPS, cpu_hz, is_ns, &res->p50[r], &res->p99[r], &res->maxv[r]);
}

static uint64_t __ab_emit_rounds(vsf_test_ctx_t *ctx, const char *who, __ab_rounds_t *res)
{
    __sort_u64(res->p50, VSF_TEST_HEAP_AB_ROUNDS);
    __sort_u64(res->p99, VSF_TEST_HEAP_AB_ROUNDS);
    __sort_u64(res->maxv, VSF_TEST_HEAP_AB_ROUNDS);
    uint64_t m50 = res->p50[2], m99 = res->p99[2], mx = res->maxv[2];
    char key[64];
    snprintf(key, sizeof(key), "heap_ab_%s_p50_ns", who); __emit_u64(ctx, key, m50);
    snprintf(key, sizeof(key), "heap_ab_%s_p50_min_ns", who); __emit_u64(ctx, key, res->p50[0]);
    snprintf(key, sizeof(key), "heap_ab_%s_p50_max_ns", who); __emit_u64(ctx, key, res->p50[4]);
    snprintf(key, sizeof(key), "heap_ab_%s_p99_ns", who); __emit_u64(ctx, key, m99);
    snprintf(key, sizeof(key), "heap_ab_%s_max_ns", who); __emit_u64(ctx, key, mx);
    snprintf(key, sizeof(key), "heap_ab_%s_max_p50_ratio_x100", who);
    __emit_u64(ctx, key, (mx * 100ULL) / (m50 > 0u ? m50 : 1u));
    return m50;
}

static void __run_case_ab_embedded_workload(vsf_test_ctx_t *ctx)
{
    uint32_t cpu_hz = 0u, peak_live = 0u, peak_alloc = 0u, meta_bpb = 0u, completed = 0u;
    vsf_test_perf_t perf;
    __ab_rounds_t vsf_res = { 0 }, libc_res = { 0 };
    __init_perf_timer(ctx, &perf, &cpu_hz);
    __ab_init_workload();
    for (uint32_t r = 0u; r < VSF_TEST_HEAP_AB_ROUNDS; r++) {
        uint32_t c_tmp = 0u, pl_tmp = 0u, pa_tmp = 0u, mb_tmp = 0u;
        bool libc_first = ((r & 1u) != 0u);
        if (libc_first) {
            __ab_run_round(ctx, true, &perf, cpu_hz, &libc_res, r, &c_tmp, &pl_tmp, &pa_tmp, &mb_tmp);
            __ab_run_round(ctx, false, &perf, cpu_hz, &vsf_res, r, &completed, &peak_live, &peak_alloc, &meta_bpb);
        } else {
            __ab_run_round(ctx, false, &perf, cpu_hz, &vsf_res, r, &completed, &peak_live, &peak_alloc, &meta_bpb);
            __ab_run_round(ctx, true, &perf, cpu_hz, &libc_res, r, &c_tmp, &pl_tmp, &pa_tmp, &mb_tmp);
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, c_tmp, VSF_TEST_HEAP_AB_STEPS);
    }
    uint64_t vm50 = __ab_emit_rounds(ctx, "vsf", &vsf_res);
    uint64_t lm50 = __ab_emit_rounds(ctx, "libc", &libc_res);
    __emit_u64(ctx, "heap_ab_speed_ratio_vsf_over_libc_x100", (vm50 * 100ULL) / (lm50 > 0u ? lm50 : 1u));
    __emit_u64(ctx, "heap_ab_vsf_peak_live_bytes", peak_live);
    __emit_u64(ctx, "heap_ab_vsf_peak_alloc_bytes", peak_alloc);
    __emit_u64(ctx, "heap_ab_vsf_inflation_x100", ((uint64_t)peak_alloc * 100ULL) / (peak_live > 0u ? peak_live : 1u));
    __emit_u64(ctx, "heap_ab_vsf_meta_bytes_per_block", meta_bpb);
    __emit_u64(ctx, "heap_ab_vsf_survival_pct_x100", ((uint64_t)completed * 10000ULL) / VSF_TEST_HEAP_AB_STEPS);
    __emit_u64(ctx, "heap_ab_ops_completed", completed);
    __emit_u64(ctx, "heap_ab_ops_attempted", VSF_TEST_HEAP_AB_STEPS);
}

typedef void (*__heap_perf_case_fn_t)(vsf_test_ctx_t *ctx);

static void __vsf_test_heap_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    static const __heap_perf_case_fn_t __cases[7] = {
        __run_case_small_64b, __run_case_mixed_blocks, __run_case_coalesce_stress,
        __run_case_sawtooth_realloc, __run_case_high_util_and_align,
        __run_case_oom_and_edge_cases, __run_case_ab_embedded_workload,
    };
    VSF_UNUSED_PARAM(inst); VSF_UNUSED_PARAM(kv);
    if (case_idx < 7u) { __cases[case_idx](ctx); } else { VSF_TEST_SKIP_CTX(ctx, "invalid_case"); }
}

#endif /* VSF_USE_TEST == ENABLED && VSF_USE_HEAP == ENABLED */
