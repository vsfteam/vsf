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

#define __VSF_HEAP_CLASS_INHERIT__
#include "./vsf_test_heap_fit.unit.h"

#include "component/test/vsf_test/vsf_test.h"
#include "vsf.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_HEAP_FIT_ARENA_MAX       32768u
#define VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES 14080u
#define VSF_TEST_HEAP_FIT_E1_FREE_BYTES   7424u
#define VSF_TEST_HEAP_FIT_E1_REQ_BYTES    5920u
#define VSF_TEST_HEAP_FIT_MAX_PINS        32u
#define VSF_TEST_HEAP_FIT_FREELIST_NUM    20u

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_TEST_HEAP_FIT_CHECK(__cond, __fmt, ...)                                            \
    do {                                                                                       \
        if (!(__cond)) {                                                                       \
            printf("    check failed: %s:%d  " __fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
            __vsf_test_heap_fit_fail_cnt++;                                                    \
        }                                                                                      \
    } while (0)

#define VSF_TEST_HEAP_FIT_CASE_END() VSF_TEST_ASSERT(__vsf_test_heap_fit_fail_cnt == 0u)

/*============================ TYPES =========================================*/

typedef struct vsf_test_heap_fit_pins_t {
    void *ptrs[VSF_TEST_HEAP_FIT_MAX_PINS];
    uint32_t count;
    uint32_t init_free;
    uint32_t hdr_bytes;
} vsf_test_heap_fit_pins_t;

typedef struct vsf_test_heap_fit_bucket_case_t {
    uint32_t size;
    uint32_t idx;
    uint32_t alloc_idx;
} vsf_test_heap_fit_bucket_case_t;

/*============================ PROTOTYPES ====================================*/

extern vsf_dlist_t *vsf_heap_get_freelist(vsf_heap_t *heap, uint_fast32_t size, bool is_alloc);
static uint32_t __vsf_test_heap_fit_mcb_hdr_bytes(void);
static void __vsf_test_heap_fit_setup_single_free(uint32_t arena_bytes, uint32_t target_free_block,
                                                  vsf_test_heap_fit_pins_t *pins);
static void __vsf_test_heap_fit_release_pins(vsf_test_heap_fit_pins_t *pins);
static void __vsf_test_heap_fit_case_e1_same_bucket_align8(void);
static void __vsf_test_heap_fit_case_align32_and_mcb_overhead(void);
static void __vsf_test_heap_fit_case_intra_bucket_first_fit(void);
static void __vsf_test_heap_fit_case_power_of_two_boundary(void);
static void __vsf_test_heap_fit_case_higher_bucket_fallback(void);
static void __vsf_test_heap_fit_case_no_fit_returns_null(void);
static void __vsf_test_heap_fit_case_weak_get_freelist_contract(void);

/*============================ LOCAL VARIABLES ===============================*/

static unsigned __vsf_test_heap_fit_fail_cnt;
static VSF_CAL_ALIGN(64) uint8_t __vsf_test_heap_fit_arena[VSF_TEST_HEAP_FIT_ARENA_MAX];

static const vsf_test_heap_fit_bucket_case_t __vsf_test_heap_fit_bucket_cases[] = {
    { 16u, 0u, 0u },
    { 31u, 0u, 1u },
    { 32u, 1u, 1u },
    { 63u, 1u, 2u },
    { 64u, 2u, 2u },
    { 4095u, 7u, 8u },
    { 4096u, 8u, 8u },
    { 5952u, 8u, 9u },
    { 7424u, 8u, 9u },
    { 8191u, 8u, 9u },
    { 8192u, 9u, 9u },
    { 1u << 25, VSF_TEST_HEAP_FIT_FREELIST_NUM - 1u, VSF_TEST_HEAP_FIT_FREELIST_NUM - 1u },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_test_heap_fit_mcb_hdr_bytes(void)
{
    memset(__vsf_test_heap_fit_arena, 0, 4096u);
    vsf_heap_init();
    vsf_heap_add_buffer(__vsf_test_heap_fit_arena, 4096u);

    void *probe = vsf_heap_malloc_aligned(4u, 8u);
    VSF_TEST_ASSERT(probe != NULL);

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    uint32_t usable = (uint32_t)vsf_heap_size((uint8_t *)probe);
    uint32_t hdr = st.used_size - usable;
    vsf_heap_free(probe);
    return hdr;
}

static void __vsf_test_heap_fit_setup_single_free(uint32_t arena_bytes, uint32_t target_free_block,
                                                  vsf_test_heap_fit_pins_t *pins)
{
    VSF_TEST_ASSERT(arena_bytes <= VSF_TEST_HEAP_FIT_ARENA_MAX);
    memset(pins, 0, sizeof(*pins));
    pins->hdr_bytes = __vsf_test_heap_fit_mcb_hdr_bytes();

    memset(__vsf_test_heap_fit_arena, 0, arena_bytes);
    vsf_heap_init();
    vsf_heap_add_buffer(__vsf_test_heap_fit_arena, arena_bytes);

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    pins->init_free = st.largest_free_block;
    VSF_TEST_ASSERT(pins->init_free >= target_free_block);

    uint32_t rem_carve = pins->init_free - target_free_block;
    while (rem_carve > 0u) {
        uint32_t chunk_mcb = rem_carve;
        if (chunk_mcb > 1024u) {
            chunk_mcb = (rem_carve - 1024u >= 64u) ? 1024u : rem_carve;
        }
        VSF_TEST_ASSERT(chunk_mcb > pins->hdr_bytes);
        VSF_TEST_ASSERT(pins->count < VSF_TEST_HEAP_FIT_MAX_PINS);
        void *p = vsf_heap_malloc_aligned(chunk_mcb - pins->hdr_bytes, 8u);
        VSF_TEST_ASSERT(p != NULL);
        pins->ptrs[pins->count++] = p;
        rem_carve -= chunk_mcb;
    }
}

static void __vsf_test_heap_fit_release_pins(vsf_test_heap_fit_pins_t *pins)
{
    for (uint32_t i = 0u; i < pins->count; i++) {
        vsf_heap_free(pins->ptrs[i]);
        pins->ptrs[i] = NULL;
    }
    pins->count = 0u;
}

static void __vsf_test_heap_fit_case_e1_same_bucket_align8(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    uint32_t hdr = __vsf_test_heap_fit_mcb_hdr_bytes();
    memset(__vsf_test_heap_fit_arena, 0, VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES);
    vsf_heap_init();
    vsf_heap_add_buffer(__vsf_test_heap_fit_arena, VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES);

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    uint32_t init_free = st.largest_free_block;
    uint32_t prefix_mcb = init_free - VSF_TEST_HEAP_FIT_E1_FREE_BYTES;
    void *pinned = vsf_heap_malloc_aligned(prefix_mcb - hdr, 8u);
    VSF_TEST_HEAP_FIT_CHECK(pinned != NULL, "prefix carve failed");

    vsf_heap_statistics(&st);
    VSF_TEST_HEAP_FIT_CHECK(st.all_size == VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES, "all_size=%u expected=%u", st.all_size,
                            VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES);
    VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == VSF_TEST_HEAP_FIT_E1_FREE_BYTES,
                            "largest_free_block=%u expected=%u", st.largest_free_block,
                            VSF_TEST_HEAP_FIT_E1_FREE_BYTES);

    uint32_t used_before = st.used_size;
    void *buf = vsf_heap_malloc_aligned(VSF_TEST_HEAP_FIT_E1_REQ_BYTES, 8u);
    VSF_TEST_HEAP_FIT_CHECK(buf != NULL, "alloc %u B (align 8) returned NULL with largest_free_block=%u B",
                            VSF_TEST_HEAP_FIT_E1_REQ_BYTES, st.largest_free_block);

    if (buf != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(((uintptr_t)buf & 7u) == 0u, "buf=%p not 8-byte aligned", buf);
        uint32_t usable = (uint32_t)vsf_heap_size((uint8_t *)buf);
        VSF_TEST_HEAP_FIT_CHECK(usable >= VSF_TEST_HEAP_FIT_E1_REQ_BYTES, "usable=%u < req=%u", usable,
                                VSF_TEST_HEAP_FIT_E1_REQ_BYTES);
        memset(buf, 0xA5, VSF_TEST_HEAP_FIT_E1_REQ_BYTES);

        vsf_heap_statistics(&st);
        uint32_t expected_mcb = (hdr + VSF_TEST_HEAP_FIT_E1_REQ_BYTES + 15u) & ~15u;
        VSF_TEST_HEAP_FIT_CHECK(st.used_size == used_before + expected_mcb, "used_size=%u expected=%u", st.used_size,
                                used_before + expected_mcb);
        VSF_TEST_HEAP_FIT_CHECK(st.max_used_size >= st.used_size, "max_used_size=%u < used_size=%u", st.max_used_size,
                                st.used_size);
        VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == VSF_TEST_HEAP_FIT_E1_FREE_BYTES - expected_mcb,
                                "rem largest_free_block=%u expected=%u", st.largest_free_block,
                                VSF_TEST_HEAP_FIT_E1_FREE_BYTES - expected_mcb);

        vsf_heap_free(buf);
        vsf_heap_statistics(&st);
        VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == VSF_TEST_HEAP_FIT_E1_FREE_BYTES,
                                "after free largest_free_block=%u expected=%u", st.largest_free_block,
                                VSF_TEST_HEAP_FIT_E1_FREE_BYTES);
    }

    if (pinned != NULL) {
        vsf_heap_free(pinned);
    }
    vsf_heap_statistics(&st);
    VSF_TEST_HEAP_FIT_CHECK(st.used_size == 0u && st.largest_free_block == init_free,
                            "full coalesce failed: used=%u largest=%u init=%u", st.used_size, st.largest_free_block,
                            init_free);

    VSF_TEST_HEAP_FIT_CASE_END();
}

static void __vsf_test_heap_fit_case_align32_and_mcb_overhead(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    vsf_test_heap_fit_pins_t pins;
    __vsf_test_heap_fit_setup_single_free(VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES, VSF_TEST_HEAP_FIT_E1_FREE_BYTES, &pins);

    void *p32 = vsf_heap_malloc_aligned(VSF_TEST_HEAP_FIT_E1_REQ_BYTES, 32u);
    VSF_TEST_HEAP_FIT_CHECK(p32 != NULL, "alloc 5920 B with align 32 returned NULL");
    if (p32 != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(((uintptr_t)p32 & 31u) == 0u, "p32=%p not 32-byte aligned", p32);
        VSF_TEST_HEAP_FIT_CHECK(vsf_heap_size((uint8_t *)p32) >= VSF_TEST_HEAP_FIT_E1_REQ_BYTES, "usable < 5920");
        vsf_heap_free(p32);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    uint32_t hdr = __vsf_test_heap_fit_mcb_hdr_bytes();
    uint32_t edge_arena = (hdr == 24u) ? 16400u : 16384u;
    __vsf_test_heap_fit_setup_single_free(edge_arena, 8176u, &pins);

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == 8176u, "largest=%u expected=8176", st.largest_free_block);

    uint32_t exact_req_32 = (hdr == 24u) ? (8176u - 32u) : (8176u - 16u);
    void *too_big = vsf_heap_malloc_aligned(exact_req_32 + 4u, 32u);
    VSF_TEST_HEAP_FIT_CHECK(too_big == NULL, "overflowing mcb+align32 unexpectedly succeeded");

    void *exact_fit = vsf_heap_malloc_aligned(exact_req_32, 32u);
    VSF_TEST_HEAP_FIT_CHECK(exact_fit != NULL, "exact fit %u B (align 32) in 8176 B block returned NULL", exact_req_32);
    if (exact_fit != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(((uintptr_t)exact_fit & 31u) == 0u, "exact_fit=%p not 32-byte aligned", exact_fit);
        VSF_TEST_HEAP_FIT_CHECK(vsf_heap_size((uint8_t *)exact_fit) >= exact_req_32, "exact_fit usable < %u",
                                exact_req_32);
        vsf_heap_free(exact_fit);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    uint32_t split_arena = (hdr == 24u) ? 16384u : 16400u;
    __vsf_test_heap_fit_setup_single_free(split_arena, 8144u, &pins);
    uint32_t split_overhead = (hdr == 24u) ? 80u : 64u;
    uint32_t split_usable = 8144u - split_overhead;

    void *no_headroom = vsf_heap_malloc_aligned(split_usable + 16u, 32u);
    VSF_TEST_HEAP_FIT_CHECK(no_headroom == NULL, "expected NULL when front-split overhead exceeds 8144 B block");
    vsf_heap_statistics(&st);
    VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == 8144u, "failed align32 attempt mutated freelist: largest=%u",
                            st.largest_free_block);

    void *split_ok = vsf_heap_malloc_aligned(split_usable, 32u);
    VSF_TEST_HEAP_FIT_CHECK(split_ok != NULL, "front-split %u B (align 32) in 8144 B block returned NULL",
                            split_usable);
    if (split_ok != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(((uintptr_t)split_ok & 31u) == 0u, "split_ok=%p not 32-byte aligned", split_ok);
        vsf_heap_free(split_ok);
        vsf_heap_statistics(&st);
        VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == 8144u,
                                "front-split block did not coalesce back to 8144: largest=%u", st.largest_free_block);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    VSF_TEST_HEAP_FIT_CASE_END();
}

static void __vsf_test_heap_fit_case_intra_bucket_first_fit(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    uint32_t hdr = __vsf_test_heap_fit_mcb_hdr_bytes();
    vsf_test_heap_fit_pins_t pins;
    __vsf_test_heap_fit_setup_single_free(20480u, 12288u, &pins);

    void *blk_large = vsf_heap_malloc_aligned(7424u - hdr, 8u);
    void *guard = vsf_heap_malloc_aligned(256u - hdr, 8u);
    void *blk_small = vsf_heap_malloc_aligned(4608u - hdr, 8u);
    VSF_TEST_HEAP_FIT_CHECK(blk_large != NULL && guard != NULL && blk_small != NULL, "intra-bucket setup failed");

    vsf_heap_free(blk_large);
    vsf_heap_free(blk_small);

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    VSF_TEST_HEAP_FIT_CHECK(st.largest_free_block == 7424u, "largest_free_block=%u expected=7424",
                            st.largest_free_block);

    void *picked = vsf_heap_malloc_aligned(VSF_TEST_HEAP_FIT_E1_REQ_BYTES, 8u);
    VSF_TEST_HEAP_FIT_CHECK(picked != NULL,
                            "intra-bucket first-fit failed to skip 4608 B head block and hit 7424 B block");
    if (picked != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(picked == blk_large, "picked=%p expected second freelist node %p", picked, blk_large);
        vsf_heap_free(picked);
    }

    if (guard != NULL) {
        vsf_heap_free(guard);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    VSF_TEST_HEAP_FIT_CASE_END();
}

static void __vsf_test_heap_fit_case_power_of_two_boundary(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    vsf_test_heap_fit_pins_t pins;
    __vsf_test_heap_fit_setup_single_free(VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES, 4608u, &pins);

    void *p_req_pow2 = vsf_heap_malloc_aligned(4096u, 8u);
    VSF_TEST_HEAP_FIT_CHECK(p_req_pow2 != NULL, "power-of-two request 4096 B failed with 4608 B free block");
    if (p_req_pow2 != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(((uintptr_t)p_req_pow2 & 7u) == 0u, "not 8-byte aligned");
        VSF_TEST_HEAP_FIT_CHECK(vsf_heap_size((uint8_t *)p_req_pow2) >= 4096u, "usable < 4096");
        vsf_heap_free(p_req_pow2);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    __vsf_test_heap_fit_setup_single_free(VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES, 4096u, &pins);
    uint32_t exact_mcb_pow2_req = 4096u - ((pins.hdr_bytes + 15u) & ~15u);
    void *p_mcb_pow2 = vsf_heap_malloc_aligned(exact_mcb_pow2_req, 8u);
    VSF_TEST_HEAP_FIT_CHECK(p_mcb_pow2 != NULL, "exact 4096 B MCB request (%u B payload) failed on 4096 B free block",
                            exact_mcb_pow2_req);
    if (p_mcb_pow2 != NULL) {
        vsf_heap_free(p_mcb_pow2);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    VSF_TEST_HEAP_FIT_CASE_END();
}

static void __vsf_test_heap_fit_case_higher_bucket_fallback(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    vsf_test_heap_fit_pins_t pins;
    __vsf_test_heap_fit_setup_single_free(VSF_TEST_HEAP_FIT_ARENA_MAX, 20480u, &pins);

    void *from_higher_empty = vsf_heap_malloc_aligned(VSF_TEST_HEAP_FIT_E1_REQ_BYTES, 8u);
    VSF_TEST_HEAP_FIT_CHECK(from_higher_empty != NULL,
                            "alloc 5920 B failed when only [16384,32768) bucket had 20480 B block");
    if (from_higher_empty != NULL) {
        vsf_heap_free(from_higher_empty);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    uint32_t hdr = __vsf_test_heap_fit_mcb_hdr_bytes();
    __vsf_test_heap_fit_setup_single_free(24576u, 15104u, &pins);
    void *small_in_own_bucket = vsf_heap_malloc_aligned(4608u - hdr, 8u);
    void *guard = vsf_heap_malloc_aligned(256u - hdr, 8u);
    void *large_in_next_bucket = vsf_heap_malloc_aligned(10240u - hdr, 8u);
    VSF_TEST_HEAP_FIT_CHECK(small_in_own_bucket != NULL && guard != NULL && large_in_next_bucket != NULL,
                            "higher-bucket fallback setup failed");

    vsf_heap_free(small_in_own_bucket);
    vsf_heap_free(large_in_next_bucket);

    void *from_next = vsf_heap_malloc_aligned(VSF_TEST_HEAP_FIT_E1_REQ_BYTES, 8u);
    VSF_TEST_HEAP_FIT_CHECK(from_next != NULL,
                            "failed to advance from insufficient [4096,8192) block to [8192,16384) block");
    if (from_next != NULL) {
        VSF_TEST_HEAP_FIT_CHECK(from_next == large_in_next_bucket, "from_next=%p expected %p", from_next,
                                large_in_next_bucket);
        vsf_heap_free(from_next);
    }
    if (guard != NULL) {
        vsf_heap_free(guard);
    }
    __vsf_test_heap_fit_release_pins(&pins);

    VSF_TEST_HEAP_FIT_CASE_END();
}

static void __vsf_test_heap_fit_case_no_fit_returns_null(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    vsf_test_heap_fit_pins_t pins;
    __vsf_test_heap_fit_setup_single_free(VSF_TEST_HEAP_FIT_E1_DTHEAP_BYTES, 5120u, &pins);

    vsf_heap_statistics_t before = { 0 };
    vsf_heap_statistics(&before);
    void *nope = vsf_heap_malloc_aligned(VSF_TEST_HEAP_FIT_E1_REQ_BYTES, 8u);
    VSF_TEST_HEAP_FIT_CHECK(nope == NULL, "expected NULL when largest free block is 5120 B < 5920 B");

    vsf_heap_statistics_t after = { 0 };
    vsf_heap_statistics(&after);
    VSF_TEST_HEAP_FIT_CHECK(after.used_size == before.used_size, "used_size changed on failed alloc: %u -> %u",
                            before.used_size, after.used_size);
    VSF_TEST_HEAP_FIT_CHECK(after.largest_free_block == 5120u, "largest_free_block=%u expected=5120",
                            after.largest_free_block);
    __vsf_test_heap_fit_release_pins(&pins);

    __vsf_test_heap_fit_setup_single_free(4096u, 0u, &pins);
    vsf_heap_statistics(&before);
    VSF_TEST_HEAP_FIT_CHECK(before.largest_free_block == 0u, "expected empty freelist, got largest=%u",
                            before.largest_free_block);
    void *nope_empty = vsf_heap_malloc_aligned(64u, 8u);
    VSF_TEST_HEAP_FIT_CHECK(nope_empty == NULL, "expected NULL on full heap");
    vsf_heap_statistics(&after);
    VSF_TEST_HEAP_FIT_CHECK(after.used_size == before.used_size && after.largest_free_block == 0u,
                            "stats mutated on full-heap alloc failure");
    __vsf_test_heap_fit_release_pins(&pins);

    VSF_TEST_HEAP_FIT_CASE_END();
}

static void __vsf_test_heap_fit_case_weak_get_freelist_contract(void)
{
    __vsf_test_heap_fit_fail_cnt = 0u;

    vsf_dlist_t lists[VSF_TEST_HEAP_FIT_FREELIST_NUM] = { { 0 } };
    vsf_heap_t probe = { 0 };
    probe.freelist = &lists[0];
    probe.freelist_num = VSF_TEST_HEAP_FIT_FREELIST_NUM;
    __vsf_heap_init(&probe);

    VSF_TEST_HEAP_FIT_CHECK(probe.get_freelist == vsf_heap_get_freelist, "default get_freelist hook was not installed");

    for (size_t i = 0u; i < dimof(__vsf_test_heap_fit_bucket_cases); i++) {
        uint32_t sz = __vsf_test_heap_fit_bucket_cases[i].size;
        uint32_t exp_idx = __vsf_test_heap_fit_bucket_cases[i].idx;
        vsf_dlist_t *ins = vsf_heap_get_freelist(&probe, sz, false);
        vsf_dlist_t *alc = vsf_heap_get_freelist(&probe, sz, true);
        uint32_t exp_alloc_idx = __vsf_test_heap_fit_bucket_cases[i].alloc_idx;
        VSF_TEST_HEAP_FIT_CHECK(ins == &lists[exp_idx], "is_alloc=false size=%u got idx=%td expected=%u", sz,
                                ins - &lists[0], exp_idx);
        VSF_TEST_HEAP_FIT_CHECK(alc == &lists[exp_alloc_idx], "is_alloc=true size=%u got idx=%td expected=%u", sz,
                                alc - &lists[0], exp_alloc_idx);
    }

    VSF_TEST_HEAP_FIT_CASE_END();
}

void vsf_test_heap_fit_register(void)
{
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_e1_same_bucket_align8, "e1_same_bucket_align8");
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_align32_and_mcb_overhead, "align32_and_mcb_overhead");
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_intra_bucket_first_fit, "intra_bucket_first_fit");
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_power_of_two_boundary, "power_of_two_boundary");
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_higher_bucket_fallback, "higher_bucket_fallback");
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_no_fit_returns_null, "no_fit_returns_null");
    vsf_test_add_simple_case(__vsf_test_heap_fit_case_weak_get_freelist_contract, "weak_get_freelist_contract");
}
