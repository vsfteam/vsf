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

#include "service/heap/vsf_heap.h"
#include "./vsf_test_heap_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_HEAP == ENABLED)

#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_HEAP_ARENA_SIZE        (32u * 1024u)
#define VSF_TEST_HEAP_COALESCE_ARENA_SZ (40u * 1024u)
#define VSF_TEST_HEAP_SMALL_BLK_BYTES   64u
#define VSF_TEST_HEAP_SMALL_ITERS       500u
#define VSF_TEST_HEAP_SMALL_WARMUP      32u
#define VSF_TEST_HEAP_MIXED_SLOTS       24u
#define VSF_TEST_HEAP_MIXED_OPS         400u
#define VSF_TEST_HEAP_MIXED_WARMUP      20u
#define VSF_TEST_HEAP_MIXED_MIN_SZ      16u
#define VSF_TEST_HEAP_MIXED_MAX_SZ      1024u
#define VSF_TEST_HEAP_COALESCE_BLOCKS   128u
#define VSF_TEST_HEAP_COALESCE_BLK_SZ   128u

/*============================ MACROFIED FUNCTIONS ===========================*/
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

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_heap_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static vsf_test_heap_arena_t __s_heap_arena;
static vsf_test_heap_slot_t __s_mixed_slots[VSF_TEST_HEAP_MIXED_SLOTS];
static uint8_t *__s_coalesce_ptrs[VSF_TEST_HEAP_COALESCE_BLOCKS];

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_service_heap_perf = {
    .name          = "service.perf.heap",
    .tags          = "module,service,heap,perf",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_heap_perf_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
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
        if (buf[i] != expect) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, buf[i], expect);
            return;
        }
    }
}

static void __init_perf_timer(vsf_test_ctx_t *ctx, vsf_test_perf_t *perf, uint32_t *cpu_hz_out)
{
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", 0L);
    if (cpu_mhz < 0L) {
        cpu_mhz = 0L;
    } else if (cpu_mhz > 10000L) {
        cpu_mhz = 10000L;
    }
    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(perf);
    *cpu_hz_out = (eff_hz > 0u) ? eff_hz : req_hz;
}

static uint64_t __calc_ops_per_sec(uint64_t ops, uint64_t cycles, uint32_t cpu_hz)
{
    if ((ops == 0u) || (cpu_hz == 0u)) {
        return 0u;
    }
    uint64_t denom = (cycles > 0u) ? cycles : 1u;
    uint64_t a = ops;
    uint64_t b = (uint64_t)cpu_hz;
    while ((a > (UINT64_MAX / b)) && (denom > 1u)) {
        a >>= 1u;
        denom >>= 1u;
    }
    if (a > (UINT64_MAX / b)) {
        return UINT64_MAX;
    }
    return (a * b) / denom;
}

static void __emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    char rev[24];
    size_t n = 0u;
    if (val == 0u) {
        buf[0] = '0';
        buf[1] = '\0';
    } else {
        while ((val > 0u) && (n < sizeof(rev))) {
            rev[n++] = (char)('0' + (val % 10u));
            val /= 10u;
        }
        for (size_t i = 0u; i < n; i++) {
            buf[i] = rev[n - 1u - i];
        }
        buf[n] = '\0';
    }
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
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

static void __run_case_small_64b(vsf_test_ctx_t *ctx)
{
    long iters_cfg = vsf_test_param_get_int_ctx(ctx, "iters", (long)VSF_TEST_HEAP_SMALL_ITERS);
    if (iters_cfg < 1L) {
        iters_cfg = 1L;
    } else if (iters_cfg > 20000L) {
        iters_cfg = 20000L;
    }

    uint32_t iters = (uint32_t)iters_cfg;
    uint32_t warmup = VSF_TEST_HEAP_SMALL_WARMUP;
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t pair_stats;
    vsf_heap_statistics_t init_stats;
    vsf_heap_statistics_t end_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&pair_stats);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);

    uint64_t total_cycles = 0u;
    uint32_t total = warmup + iters;
    for (uint32_t i = 0u; i < total; i++) {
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
        if (i >= warmup) {
            uint64_t dt = vsf_test_perf_elapsed_cycles(t0, t1);
            vsf_test_perf_stats_record(&pair_stats, dt);
            total_cycles += dt;
        }
    }

    vsf_heap_statistics(&end_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, end_stats.largest_free_block, init_stats.largest_free_block);

    uint64_t ops_per_sec = __calc_ops_per_sec((uint64_t)iters, total_cycles, cpu_hz);
    vsf_test_perf_stats_emit(ctx, "heap_small_64b", &pair_stats, cpu_hz, 0u);
    __emit_u64(ctx, "heap_small_64b_ops_per_sec", ops_per_sec);
    __emit_u64(ctx, "heap_small_64b_largest_free_after", (uint64_t)end_stats.largest_free_block);
}

static void __run_case_mixed_blocks(vsf_test_ctx_t *ctx)
{
    long ops_cfg = vsf_test_param_get_int_ctx(ctx, "ops", (long)VSF_TEST_HEAP_MIXED_OPS);
    if (ops_cfg < 10L) {
        ops_cfg = 10L;
    } else if (ops_cfg > 10000L) {
        ops_cfg = 10000L;
    }

    uint32_t ops = (uint32_t)ops_cfg;
    uint32_t warmup = VSF_TEST_HEAP_MIXED_WARMUP;
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t alloc_stats;
    vsf_test_perf_stats_t free_stats;
    vsf_heap_statistics_t init_stats;
    vsf_heap_statistics_t end_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&alloc_stats);
    vsf_test_perf_stats_reset(&free_stats);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_ARENA_SIZE, &init_stats);
    memset(__s_mixed_slots, 0, sizeof(__s_mixed_slots));

    uint32_t prng = 0x9E3779B9u;
    uint32_t next_tag = 1u;
    uint64_t total_cycles = 0u;
    uint64_t measured_ops = 0u;
    uint32_t total_steps = warmup + ops;

    for (uint32_t step = 0u; step < total_steps; step++) {
        uint32_t idx = __prng_next(&prng) % VSF_TEST_HEAP_MIXED_SLOTS;
        vsf_test_heap_slot_t *slot = &__s_mixed_slots[idx];

        if (slot->ptr != NULL) {
            __verify_pattern(ctx, slot->ptr, slot->size, slot->tag);
            uint64_t t0 = vsf_test_perf_cycles(&perf);
            vsf_heap_free(slot->ptr);
            uint64_t t1 = vsf_test_perf_cycles(&perf);
            slot->ptr = NULL;
            slot->size = 0u;
            slot->tag = 0u;

            if (step >= warmup) {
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

            if (step >= warmup) {
                uint64_t dt = vsf_test_perf_elapsed_cycles(t0, t1);
                vsf_test_perf_stats_record(&alloc_stats, dt);
                total_cycles += dt;
                measured_ops++;
            }
        }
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

    uint64_t ops_per_sec = __calc_ops_per_sec(measured_ops, total_cycles, cpu_hz);
    vsf_test_perf_stats_emit(ctx, "heap_mixed_alloc", &alloc_stats, cpu_hz, 0u);
    vsf_test_perf_stats_emit(ctx, "heap_mixed_free", &free_stats, cpu_hz, 0u);
    __emit_u64(ctx, "heap_mixed_ops_per_sec", ops_per_sec);
    __emit_u64(ctx, "heap_mixed_max_used_bytes", (uint64_t)end_stats.max_used_size);
}

static void __run_case_coalesce_stress(vsf_test_ctx_t *ctx)
{
    uint32_t cpu_hz = 0u;
    vsf_test_perf_t perf;
    vsf_test_perf_stats_t free_stats;
    vsf_heap_statistics_t init_stats;
    vsf_heap_statistics_t mid_stats;
    vsf_heap_statistics_t post_stats;
    vsf_heap_statistics_t final_stats;

    __init_perf_timer(ctx, &perf, &cpu_hz);
    vsf_test_perf_stats_reset(&free_stats);
    __reset_heap_arena(ctx, VSF_TEST_HEAP_COALESCE_ARENA_SZ, &init_stats);
    memset(__s_coalesce_ptrs, 0, sizeof(__s_coalesce_ptrs));

    for (uint32_t i = 0u; i < VSF_TEST_HEAP_COALESCE_BLOCKS; i++) {
        uint8_t *p = (uint8_t *)vsf_heap_malloc(VSF_TEST_HEAP_COALESCE_BLK_SZ);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)p, 0u);
        __fill_pattern(p, VSF_TEST_HEAP_COALESCE_BLK_SZ, i + 1u);
        __s_coalesce_ptrs[i] = p;
    }

    /* Phase 1: free odd blocks to create checkerboard fragmentation. */
    for (uint32_t i = 1u; i < VSF_TEST_HEAP_COALESCE_BLOCKS; i += 2u) {
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        vsf_heap_free(__s_coalesce_ptrs[i]);
        uint64_t t1 = vsf_test_perf_cycles(&perf);
        __s_coalesce_ptrs[i] = NULL;
        vsf_test_perf_stats_record(&free_stats, vsf_test_perf_elapsed_cycles(t0, t1));
    }

    vsf_heap_statistics(&mid_stats);
    VSF_TEST_ASSERT_NE_CTX(ctx, mid_stats.used_size, 0u);

    /* Phase 2: verify surviving even blocks, then free them to force full coalescing. */
    for (uint32_t i = 0u; i < VSF_TEST_HEAP_COALESCE_BLOCKS; i += 2u) {
        __verify_pattern(ctx, __s_coalesce_ptrs[i], VSF_TEST_HEAP_COALESCE_BLK_SZ, i + 1u);
        uint64_t t0 = vsf_test_perf_cycles(&perf);
        vsf_heap_free(__s_coalesce_ptrs[i]);
        uint64_t t1 = vsf_test_perf_cycles(&perf);
        __s_coalesce_ptrs[i] = NULL;
        vsf_test_perf_stats_record(&free_stats, vsf_test_perf_elapsed_cycles(t0, t1));
    }

    vsf_heap_statistics(&post_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, post_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, post_stats.largest_free_block, init_stats.largest_free_block);

    /* Phase 3: allocate a single large block (~80% of the 40 KiB arena, fitting in the 32 KiB bucket) to prove coalescing. */
    uint32_t large_size = 32700u;
    uint8_t *large = (uint8_t *)vsf_heap_malloc(large_size);
    VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)large, 0u);
    large[0] = 0x5Au;
    large[large_size - 1u] = 0xA5u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, large[0], 0x5Au);
    VSF_TEST_ASSERT_EQ_CTX(ctx, large[large_size - 1u], 0xA5u);
    vsf_heap_free(large);

    vsf_heap_statistics(&final_stats);
    VSF_TEST_ASSERT_EQ_CTX(ctx, final_stats.used_size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, final_stats.largest_free_block, init_stats.largest_free_block);

    vsf_test_perf_stats_emit(ctx, "heap_coalesce_free", &free_stats, cpu_hz, 0u);
    __emit_u64(ctx, "heap_coalesce_large_bytes", (uint64_t)large_size);
    __emit_u64(ctx, "heap_coalesce_largest_free_after", (uint64_t)post_stats.largest_free_block);
}

static void __vsf_test_heap_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __run_case_small_64b(ctx);
        break;
    case 1u:
        __run_case_mixed_blocks(ctx);
        break;
    case 2u:
        __run_case_coalesce_stress(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED && VSF_USE_HEAP == ENABLED */
