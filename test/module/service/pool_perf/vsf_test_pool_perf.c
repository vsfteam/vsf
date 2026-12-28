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

#include "./vsf_test_pool_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_POOL == ENABLED)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_POOL_LAT_SMALL_BLOCKS  16u
#define VSF_TEST_POOL_LAT_LARGE_BLOCKS  4096u
#define VSF_TEST_POOL_LAT_ITEM_SIZE     64u
#define VSF_TEST_POOL_LAT_SAMPLES       4096u
#define VSF_TEST_POOL_LAT_WARMUP        256u

#define VSF_TEST_POOL_DMA_SEGMENTS      3u
#define VSF_TEST_POOL_DMA_GUARD_BYTES   64u
#define VSF_TEST_POOL_DMA_BLOCKS_SEG    8u

#define VSF_TEST_POOL_STRESS_STEPS      200000u
#define VSF_TEST_POOL_STRESS_STAGE_BLKS 64u
#define VSF_TEST_POOL_STRESS_STAGES     5u
#define VSF_TEST_POOL_STRESS_MAX_BLKS   (VSF_TEST_POOL_STRESS_STAGE_BLKS * VSF_TEST_POOL_STRESS_STAGES)
#define VSF_TEST_POOL_STRESS_ITEM_SIZE  48u

#define VSF_TEST_POOL_EXTREME_CYCLES    10000u
#define VSF_TEST_POOL_EXTREME_OOM_SPAM  5000u

/*============================ TYPES =========================================*/

typedef struct vsf_test_pool_align_case_t {
    uint32_t item_size;
    uint16_t align;
    const char *label;
} vsf_test_pool_align_case_t;

typedef struct vsf_test_pool_seg_alloc_t {
    uint8_t *raw_backing;
    uint8_t *seg_ptr;
    uint32_t seg_size;
    uintptr_t aligned_start;
    uint32_t usable_size;
    uint32_t expected_blocks;
} vsf_test_pool_seg_alloc_t;

typedef struct vsf_test_pool_live_slot_t {
    uintptr_t ptr;
    uint32_t tag;
} vsf_test_pool_live_slot_t;

typedef struct vsf_test_pool_cb_state_t {
    uintptr_t expected_target;
    uint32_t expected_size;
    uint32_t call_count;
    bool mismatch;
} vsf_test_pool_cb_state_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_pool_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static vsf_pool_t __s_lat_small_pool;
static vsf_pool_t __s_lat_large_pool;
static _Alignas(64) uint8_t __s_lat_small_buf[VSF_TEST_POOL_LAT_SMALL_BLOCKS * VSF_TEST_POOL_LAT_ITEM_SIZE];
static _Alignas(64) uint8_t __s_lat_large_buf[VSF_TEST_POOL_LAT_LARGE_BLOCKS * VSF_TEST_POOL_LAT_ITEM_SIZE];
static uint64_t __s_lat_samples_ns[VSF_TEST_POOL_LAT_SAMPLES];
static uintptr_t __s_lat_drain_ptrs[VSF_TEST_POOL_LAT_LARGE_BLOCKS];

static vsf_pool_t __s_dma_pools[4];
static vsf_pool_t __s_stress_pool;
static _Alignas(16) uint8_t __s_stress_arenas[VSF_TEST_POOL_STRESS_STAGES]
                                             [VSF_TEST_POOL_STRESS_STAGE_BLKS * VSF_TEST_POOL_STRESS_ITEM_SIZE];
static vsf_test_pool_live_slot_t __s_stress_live[VSF_TEST_POOL_STRESS_MAX_BLKS];

static vsf_pool_t __s_extreme_one_pool;
static vsf_pool_t __s_extreme_oom_pool;
static vsf_pool_t __s_extreme_stat_pools[4];
static vsf_pool_t __s_extreme_heap_pool;
static vsf_pool_t __s_extreme_cap_pool;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_service_pool_perf = {
    .name          = "service.perf.pool",
    .tags          = "module,service,pool,perf",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 5u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_pool_perf_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_pool_perf);

/*============================ IMPLEMENTATION ================================*/

uint32_t vsf_test_pool_prng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

uint8_t vsf_test_pool_pattern_byte(uint32_t tag, uint32_t offset)
{
    return (uint8_t)((tag ^ (offset * 131u) ^ (offset >> 3)) & 0xFFu);
}

void vsf_test_pool_fill_pattern(uint8_t *buf, uint32_t size, uint32_t tag)
{
    for (uint32_t i = 0u; i < size; i++) {
        buf[i] = vsf_test_pool_pattern_byte(tag, i);
    }
}

bool vsf_test_pool_verify_pattern(const uint8_t *buf, uint32_t size, uint32_t tag)
{
    for (uint32_t i = 0u; i < size; i++) {
        if (buf[i] != vsf_test_pool_pattern_byte(tag, i)) {
            return false;
        }
    }
    return true;
}

void vsf_test_pool_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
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

static int __cmp_u64(const void *a, const void *b)
{
    uint64_t va = *(const uint64_t *)a;
    uint64_t vb = *(const uint64_t *)b;
    if (va < vb) {
        return -1;
    }
    if (va > vb) {
        return 1;
    }
    return 0;
}

static uint64_t __cycles_to_ns(uint64_t cycles, uint32_t cpu_hz)
{
    if ((cycles == 0u) || (cpu_hz == 0u)) {
        return 0u;
    }
    uint64_t secs = cycles / (uint64_t)cpu_hz;
    uint64_t rem = cycles % (uint64_t)cpu_hz;
    return (secs * 1000000000ULL) + ((rem * 1000000000ULL) / (uint64_t)cpu_hz);
}

static void __bench_pool_latency(vsf_test_ctx_t *ctx, vsf_pool_t *pool, uint8_t *buf, uint32_t block_cnt,
                                 const char *tag, vsf_test_perf_t *perf, uint32_t cpu_hz,
                                 uint64_t *p50_out, uint64_t *p99_out, uint64_t *max_out)
{
    vsf_pool_init(pool, VSF_TEST_POOL_LAT_ITEM_SIZE, 64u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer(
        pool, (uintptr_t)buf, block_cnt * VSF_TEST_POOL_LAT_ITEM_SIZE, VSF_TEST_POOL_LAT_ITEM_SIZE));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(pool), block_cnt);

    for (uint32_t w = 0u; w < block_cnt; w++) {
        __s_lat_drain_ptrs[w] = vsf_pool_alloc(pool);
        VSF_TEST_ASSERT_NE_CTX(ctx, __s_lat_drain_ptrs[w], 0u);
    }
    for (uint32_t w = 0u; w < block_cnt; w++) {
        vsf_pool_free(pool, __s_lat_drain_ptrs[w]);
    }
    for (uint32_t w = 0u; w < VSF_TEST_POOL_LAT_WARMUP; w++) {
        uintptr_t p = vsf_pool_alloc(pool);
        VSF_TEST_ASSERT_NE_CTX(ctx, p, 0u);
        vsf_pool_free(pool, p);
    }

    uint64_t sum_ns = 0u;
    for (uint32_t i = 0u; i < VSF_TEST_POOL_LAT_SAMPLES; i++) {
        uint64_t t0 = vsf_test_perf_cycles(perf);
        uintptr_t p = vsf_pool_alloc(pool);
        vsf_pool_free(pool, p);
        uint64_t t1 = vsf_test_perf_cycles(perf);
        VSF_TEST_ASSERT_NE_CTX(ctx, p, 0u);
        uint64_t ns = __cycles_to_ns(vsf_test_perf_elapsed_cycles(t0, t1), cpu_hz);
        __s_lat_samples_ns[i] = ns;
        sum_ns += ns;
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(pool), block_cnt);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(pool), 0u);

    qsort(__s_lat_samples_ns, VSF_TEST_POOL_LAT_SAMPLES, sizeof(uint64_t), __cmp_u64);
    uint64_t p50 = __s_lat_samples_ns[(VSF_TEST_POOL_LAT_SAMPLES * 50u) / 100u];
    uint64_t p99 = __s_lat_samples_ns[(VSF_TEST_POOL_LAT_SAMPLES * 99u) / 100u];
    uint64_t max_ns = __s_lat_samples_ns[VSF_TEST_POOL_LAT_SAMPLES - 1u];
    uint64_t ops_per_sec = (sum_ns > 0u) ? ((VSF_TEST_POOL_LAT_SAMPLES * 1000000000ULL) / sum_ns) : 0u;

    char key[64];
    snprintf(key, sizeof(key), "pool_lat_%s_p50_ns", tag);
    vsf_test_pool_emit_u64(ctx, key, p50);
    snprintf(key, sizeof(key), "pool_lat_%s_p99_ns", tag);
    vsf_test_pool_emit_u64(ctx, key, p99);
    snprintf(key, sizeof(key), "pool_lat_%s_max_ns", tag);
    vsf_test_pool_emit_u64(ctx, key, max_ns);
    snprintf(key, sizeof(key), "pool_lat_%s_ops_per_sec", tag);
    vsf_test_pool_emit_u64(ctx, key, ops_per_sec);

    *p50_out = p50;
    *p99_out = p99;
    *max_out = max_ns;
}

static void __run_case_o1_latency(vsf_test_ctx_t *ctx)
{
    vsf_test_perf_t perf;
    (void)vsf_test_perf_init(&perf, 0u);
    uint32_t cpu_hz = vsf_test_perf_cpu_hz(&perf);
    VSF_TEST_ASSERT_CTX(ctx, cpu_hz > 0u);

    uint64_t s_p50 = 0u, s_p99 = 0u, s_max = 0u;
    uint64_t l_p50 = 0u, l_p99 = 0u, l_max = 0u;
    __bench_pool_latency(ctx, &__s_lat_small_pool, __s_lat_small_buf, VSF_TEST_POOL_LAT_SMALL_BLOCKS,
                         "small16", &perf, cpu_hz, &s_p50, &s_p99, &s_max);
    __bench_pool_latency(ctx, &__s_lat_large_pool, __s_lat_large_buf, VSF_TEST_POOL_LAT_LARGE_BLOCKS,
                         "large4096", &perf, cpu_hz, &l_p50, &l_p99, &l_max);

    /* Confirm O(1) constant-time scaling: 256x block count must not scale linearly. */
    VSF_TEST_ASSERT_CTX(ctx, l_p50 <= ((s_p50 * 4u) + 50u));
    VSF_TEST_ASSERT_CTX(ctx, l_p99 <= ((s_p99 * 8u) + 250u));
}

static void __dma_item_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    vsf_test_pool_cb_state_t *st = (vsf_test_pool_cb_state_t *)target_ptr;
    if ((st == NULL) || (target_ptr != st->expected_target) || (item_ptr == 0u) || (item_size != st->expected_size)) {
        if (st != NULL) {
            st->mismatch = true;
        }
        return;
    }
    memset((void *)item_ptr, 0x5Au, (size_t)item_size);
    st->call_count++;
}

static void __verify_guard_and_gaps(vsf_test_ctx_t *ctx, const vsf_test_pool_seg_alloc_t *seg, uint32_t stride)
{
    const uint8_t *lead = seg->raw_backing;
    const uint8_t *trail = seg->seg_ptr + seg->seg_size;
    for (uint32_t i = 0u; i < VSF_TEST_POOL_DMA_GUARD_BYTES; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, lead[i], 0xC3u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, trail[i], 0x3Cu);
    }
    uint32_t head_pad = (uint32_t)(seg->aligned_start - (uintptr_t)seg->seg_ptr);
    for (uint32_t i = 0u; i < head_pad; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, seg->seg_ptr[i], 0xA5u);
    }
    uint32_t used_span = head_pad + (seg->expected_blocks * stride);
    for (uint32_t i = used_span; i < seg->seg_size; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, seg->seg_ptr[i], 0xA5u);
    }
}

static void __run_single_dma_align_case(vsf_test_ctx_t *ctx, uint32_t idx, const vsf_test_pool_align_case_t *ac)
{
    static const uint32_t offsets[VSF_TEST_POOL_DMA_SEGMENTS] = { 1u, 3u, 7u };
    vsf_test_pool_seg_alloc_t segs[VSF_TEST_POOL_DMA_SEGMENTS];
    uint16_t eff_align = (ac->align >= (uint16_t)sizeof(void *)) ? ac->align : (uint16_t)sizeof(void *);
    uint32_t stride = (ac->item_size + eff_align - 1u) & ~(uint32_t)(eff_align - 1u);
    vsf_test_pool_cb_state_t cb_st = {
        .expected_target = 0u,
        .expected_size = stride,
        .call_count = 0u,
        .mismatch = false,
    };
    cb_st.expected_target = (uintptr_t)&cb_st;
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)ac->label,
        .target_ptr = (uintptr_t)&cb_st,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    vsf_pool_t *pool = &__s_dma_pools[idx];
    uint32_t total_blocks = 0u;
    uint32_t total_raw_seg_bytes = 0u;

    vsf_pool_init(pool, ac->item_size, eff_align, &cfg);

    for (uint32_t s = 0u; s < VSF_TEST_POOL_DMA_SEGMENTS; s++) {
        uint32_t raw_seg_sz = (VSF_TEST_POOL_DMA_BLOCKS_SEG * stride) + eff_align;
        uint32_t backing_sz = VSF_TEST_POOL_DMA_GUARD_BYTES + offsets[s] + raw_seg_sz + VSF_TEST_POOL_DMA_GUARD_BYTES;
        uint8_t *backing = (uint8_t *)vsf_heap_malloc_aligned_imp(backing_sz, eff_align);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)backing, 0u);

        memset(backing, 0xC3, VSF_TEST_POOL_DMA_GUARD_BYTES);
        uint8_t *seg_ptr = backing + VSF_TEST_POOL_DMA_GUARD_BYTES + offsets[s];
        memset(seg_ptr, 0xA5, raw_seg_sz);
        memset(seg_ptr + raw_seg_sz, 0x3C, VSF_TEST_POOL_DMA_GUARD_BYTES);
        /* Note: raw_backing points just before seg_ptr so guard checks cover [-GUARD..0). */
        uint8_t *lead_guard = seg_ptr - VSF_TEST_POOL_DMA_GUARD_BYTES;
        memset(lead_guard, 0xC3, VSF_TEST_POOL_DMA_GUARD_BYTES);

        uintptr_t raw_addr = (uintptr_t)seg_ptr;
        uintptr_t aligned_addr = (raw_addr + (eff_align - 1u)) & ~(uintptr_t)(eff_align - 1u);
        uint32_t head_pad = (uint32_t)(aligned_addr - raw_addr);
        uint32_t usable = raw_seg_sz - head_pad;
        uint32_t nblks = usable / stride;
        VSF_TEST_ASSERT_CTX(ctx, nblks > 0u);

        segs[s].raw_backing = lead_guard;
        segs[s].seg_ptr = seg_ptr;
        segs[s].seg_size = raw_seg_sz;
        segs[s].aligned_start = aligned_addr;
        segs[s].usable_size = usable;
        segs[s].expected_blocks = nblks;
        total_blocks += nblks;
        total_raw_seg_bytes += raw_seg_sz;

        VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer_ex(pool, aligned_addr, usable, stride, __dma_item_init_cb));
        segs[s].raw_backing = backing;
    }

    VSF_TEST_ASSERT_CTX(ctx, !cb_st.mismatch);
    VSF_TEST_ASSERT_EQ_CTX(ctx, cb_st.call_count, total_blocks);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(pool), total_blocks);

    uintptr_t *held = (uintptr_t *)calloc(total_blocks, sizeof(uintptr_t));
    VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)held, 0u);

    for (uint32_t b = 0u; b < total_blocks; b++) {
        uintptr_t p = vsf_pool_alloc(pool);
        VSF_TEST_ASSERT_NE_CTX(ctx, p, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, p & (uintptr_t)(ac->align - 1u), 0u);
        held[b] = p;
        vsf_test_pool_fill_pattern((uint8_t *)p, ac->item_size, 0x1000u + b);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_alloc(pool), 0u);

    for (uint32_t b = 0u; b < total_blocks; b++) {
        VSF_TEST_ASSERT_CTX(ctx, vsf_test_pool_verify_pattern((const uint8_t *)held[b], ac->item_size, 0x1000u + b));
        vsf_pool_free(pool, held[b]);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(pool), total_blocks);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(pool), 0u);

    for (uint32_t s = 0u; s < VSF_TEST_POOL_DMA_SEGMENTS; s++) {
        vsf_test_pool_seg_alloc_t check = segs[s];
        check.raw_backing = segs[s].seg_ptr - VSF_TEST_POOL_DMA_GUARD_BYTES;
        __verify_guard_and_gaps(ctx, &check, stride);
        vsf_heap_free_imp(segs[s].raw_backing);
    }
    free(held);

    uint64_t payload_bytes = (uint64_t)total_blocks * (uint64_t)ac->item_size;
    uint64_t total_with_meta = (uint64_t)total_raw_seg_bytes + (uint64_t)sizeof(vsf_pool_t);
    uint64_t util_x100 = (payload_bytes * 10000ULL) / (uint64_t)total_raw_seg_bytes;
    uint64_t util_meta_x100 = (payload_bytes * 10000ULL) / total_with_meta;
    uint64_t overhead_x100 = ((total_with_meta - payload_bytes) * 100ULL) / (uint64_t)total_blocks;

    char key[64];
    snprintf(key, sizeof(key), "pool_dma_%s_blocks", ac->label);
    vsf_test_pool_emit_u64(ctx, key, total_blocks);
    snprintf(key, sizeof(key), "pool_dma_%s_util_pct_x100", ac->label);
    vsf_test_pool_emit_u64(ctx, key, util_x100);
    snprintf(key, sizeof(key), "pool_dma_%s_util_meta_pct_x100", ac->label);
    vsf_test_pool_emit_u64(ctx, key, util_meta_x100);
    snprintf(key, sizeof(key), "pool_dma_%s_overhead_bpb_x100", ac->label);
    vsf_test_pool_emit_u64(ctx, key, overhead_x100);
}

static void __run_case_dma_alignment(vsf_test_ctx_t *ctx)
{
    static const vsf_test_pool_align_case_t cases[4] = {
        { 16u,  4u,  "16x4"   },
        { 32u,  8u,  "32x8"   },
        { 64u,  32u, "64x32"  },
        { 128u, 64u, "128x64" },
    };
    for (uint32_t i = 0u; i < 4u; i++) {
        __run_single_dma_align_case(ctx, i, &cases[i]);
        VSF_TEST_ASSERT_CTX(ctx, vsf_pool_get_count(&__s_dma_pools[i]) > 0u);
    }
}

static void __stress_item_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    vsf_test_pool_cb_state_t *st = (vsf_test_pool_cb_state_t *)target_ptr;
    st->call_count++;
    uint8_t *bytes = (uint8_t *)item_ptr;
    if (item_size > sizeof(void *)) {
        memset(bytes + sizeof(void *), 0xEE, (size_t)item_size - sizeof(void *));
    }
}

static void __run_case_stateful_stress(vsf_test_ctx_t *ctx)
{
    vsf_test_pool_cb_state_t cb_st = { 0u, VSF_TEST_POOL_STRESS_ITEM_SIZE, 0u, false };
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"pool_stress_200k",
        .target_ptr = (uintptr_t)&cb_st,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    vsf_pool_init(&__s_stress_pool, VSF_TEST_POOL_STRESS_ITEM_SIZE, 16u, &cfg);
    VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer_ex(
        &__s_stress_pool, (uintptr_t)__s_stress_arenas[0], sizeof(__s_stress_arenas[0]),
        VSF_TEST_POOL_STRESS_ITEM_SIZE, __stress_item_init_cb));

    uint32_t stage = 1u;
    uint32_t total = VSF_TEST_POOL_STRESS_STAGE_BLKS;
    uint32_t live_cnt = 0u;
    uint32_t hwm = 0u;
    uint32_t prng = 0xCAFEBABEu;
    uint32_t tag_seq = 1u;
    uint64_t alloc_ok = 0u;
    uint64_t alloc_oom = 0u;
    uint64_t free_ops = 0u;

    for (uint32_t step = 0u; step < VSF_TEST_POOL_STRESS_STEPS; step++) {
        if ((stage < VSF_TEST_POOL_STRESS_STAGES) && ((step + 1u) % 40000u == 0u)) {
            VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer_ex(
                &__s_stress_pool, (uintptr_t)__s_stress_arenas[stage], sizeof(__s_stress_arenas[stage]),
                VSF_TEST_POOL_STRESS_ITEM_SIZE, __stress_item_init_cb));
            stage++;
            total += VSF_TEST_POOL_STRESS_STAGE_BLKS;
        }
        uint32_t r = vsf_test_pool_prng_next(&prng);
        bool try_alloc = (live_cnt == 0u) || ((r % 100u) < 55u);
        if (try_alloc) {
            uintptr_t p = vsf_pool_alloc(&__s_stress_pool);
            if (p == 0u) {
                VSF_TEST_ASSERT_EQ_CTX(ctx, live_cnt, total);
                alloc_oom++;
            } else {
                VSF_TEST_ASSERT_CTX(ctx, live_cnt < total);
                uint32_t tag = tag_seq++;
                vsf_test_pool_fill_pattern((uint8_t *)p, VSF_TEST_POOL_STRESS_ITEM_SIZE, tag);
                __s_stress_live[live_cnt].ptr = p;
                __s_stress_live[live_cnt].tag = tag;
                live_cnt++;
                alloc_ok++;
                if (live_cnt > hwm) {
                    hwm = live_cnt;
                }
            }
        } else {
            uint32_t pick = (r >> 8) % live_cnt;
            vsf_test_pool_live_slot_t slot = __s_stress_live[pick];
            VSF_TEST_ASSERT_CTX(ctx, vsf_test_pool_verify_pattern(
                (const uint8_t *)slot.ptr, VSF_TEST_POOL_STRESS_ITEM_SIZE, slot.tag));
            __s_stress_live[pick] = __s_stress_live[--live_cnt];
            vsf_pool_free(&__s_stress_pool, slot.ptr);
            free_ops++;
        }
        uint16_t free_now = (uint16_t)vsf_pool_get_count(&__s_stress_pool);
        uint16_t used_now = vsf_test_pool_used_cnt(&__s_stress_pool);
        VSF_TEST_ASSERT_EQ_CTX(ctx, used_now, (uint16_t)live_cnt);
        VSF_TEST_ASSERT_EQ_CTX(ctx, (uint32_t)used_now + (uint32_t)free_now, total);
    }

    while (live_cnt > 0u) {
        --live_cnt;
        VSF_TEST_ASSERT_CTX(ctx, vsf_test_pool_verify_pattern(
            (const uint8_t *)__s_stress_live[live_cnt].ptr,
            VSF_TEST_POOL_STRESS_ITEM_SIZE, __s_stress_live[live_cnt].tag));
        vsf_pool_free(&__s_stress_pool, __s_stress_live[live_cnt].ptr);
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, cb_st.call_count, VSF_TEST_POOL_STRESS_MAX_BLKS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_stress_pool), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(&__s_stress_pool), total);
    VSF_TEST_ASSERT_CTX(ctx, alloc_oom > 0u);

    vsf_test_pool_emit_u64(ctx, "pool_stress_steps", VSF_TEST_POOL_STRESS_STEPS);
    vsf_test_pool_emit_u64(ctx, "pool_stress_alloc_ok", alloc_ok);
    vsf_test_pool_emit_u64(ctx, "pool_stress_alloc_oom", alloc_oom);
    vsf_test_pool_emit_u64(ctx, "pool_stress_free_ok", free_ops);
    vsf_test_pool_emit_u64(ctx, "pool_stress_hwm", hwm);
}

static void __run_case_extreme_boundaries(vsf_test_ctx_t *ctx)
{
    static _Alignas(16) uint8_t one_buf[32];
    vsf_pool_init(&__s_extreme_one_pool, 32u, 16u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer(&__s_extreme_one_pool, (uintptr_t)one_buf, sizeof(one_buf), 32u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(&__s_extreme_one_pool), 1u);
    for (uint32_t i = 0u; i < VSF_TEST_POOL_EXTREME_CYCLES; i++) {
        uintptr_t p = vsf_pool_alloc(&__s_extreme_one_pool);
        VSF_TEST_ASSERT_NE_CTX(ctx, p, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_alloc(&__s_extreme_one_pool), 0u);
        vsf_test_pool_fill_pattern((uint8_t *)p, 32u, i + 1u);
        VSF_TEST_ASSERT_CTX(ctx, vsf_test_pool_verify_pattern((const uint8_t *)p, 32u, i + 1u));
        vsf_pool_free(&__s_extreme_one_pool, p);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_extreme_one_pool), 0u);
    }

    static _Alignas(16) uint8_t oom_buf[4u * 32u];
    uintptr_t kept[4];
    vsf_pool_init(&__s_extreme_oom_pool, 32u, 16u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer(&__s_extreme_oom_pool, (uintptr_t)oom_buf, sizeof(oom_buf), 32u));
    for (uint32_t i = 0u; i < 4u; i++) {
        kept[i] = vsf_pool_alloc(&__s_extreme_oom_pool);
        VSF_TEST_ASSERT_NE_CTX(ctx, kept[i], 0u);
        vsf_test_pool_fill_pattern((uint8_t *)kept[i], 32u, 0x500u + i);
    }
    for (uint32_t i = 0u; i < VSF_TEST_POOL_EXTREME_OOM_SPAM; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_alloc(&__s_extreme_oom_pool), 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_extreme_oom_pool), 4u);
    }
    for (uint32_t i = 0u; i < 4u; i++) {
        VSF_TEST_ASSERT_CTX(ctx, vsf_test_pool_verify_pattern((const uint8_t *)kept[i], 32u, 0x500u + i));
        vsf_pool_free(&__s_extreme_oom_pool, kept[i]);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_extreme_oom_pool), 0u);

    static const uint32_t sizes[4] = { 16u, 32u, 64u, 128u };
    static const uint16_t aligns[4] = { 4u, 8u, 32u, 64u };
    for (uint32_t i = 0u; i < 4u; i++) {
        vsf_pool_cfg_t cfg = { .pool_name_str = (const uint8_t *)"stat_pool" };
        vsf_pool_init(&__s_extreme_stat_pools[i], sizes[i], aligns[i], &cfg);
        const vsf_pool_info_t *info = vsf_test_pool_stat_info(&__s_extreme_stat_pools[i]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, info->item_size, sizes[i]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, info->u15_align, aligns[i]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, info->is_no_feed_on_heap, 0u);
    }

    vsf_test_pool_cb_state_t hcb = { 0u, 64u, 0u, false };
    vsf_pool_cfg_t hcfg = { .target_ptr = (uintptr_t)&hcb, .item_init_fn = __stress_item_init_cb };
    vsf_pool_init(&__s_extreme_heap_pool, 64u, 32u, &hcfg);
    uintptr_t hp = vsf_pool_alloc(&__s_extreme_heap_pool);
    VSF_TEST_ASSERT_NE_CTX(ctx, hp, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, hp & 31u, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, hcb.call_count, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_extreme_heap_pool), 1u);
    vsf_pool_free(&__s_extreme_heap_pool, hp);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_extreme_heap_pool), 0u);
    uintptr_t hp_reuse = vsf_pool_alloc(&__s_extreme_heap_pool);
    VSF_TEST_ASSERT_EQ_CTX(ctx, hp_reuse, hp);
    VSF_TEST_ASSERT_EQ_CTX(ctx, hcb.call_count, 1u);
    vsf_pool_free(&__s_extreme_heap_pool, hp_reuse);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_extreme_heap_pool), 0u);
    vsf_heap_free_imp((void *)hp);

    uint8_t dummy[64];
    vsf_pool_init(&__s_extreme_cap_pool, 16u, 8u, NULL);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_pool_add_buffer(
        &__s_extreme_cap_pool, (uintptr_t)dummy, ((uint32_t)UINT16_MAX + 1u) * 16u, 16u));
}

static void __vsf_test_pool_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __run_case_o1_latency(ctx);
        break;
    case 1u:
        __run_case_dma_alignment(ctx);
        break;
    case 2u:
        __run_case_stateful_stress(ctx);
        break;
    case 3u:
        __run_case_extreme_boundaries(ctx);
        break;
    case 4u:
        vsf_test_pool_run_mt_stress(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED && VSF_USE_POOL == ENABLED */
