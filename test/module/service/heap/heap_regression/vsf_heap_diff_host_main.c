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

#include "vsf.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/*============================ MACROS ========================================*/

#define VSF_HEAP_DIFF_ARENA_BYTES   65536u
#define VSF_HEAP_DIFF_MAX_SLOTS     128u
#define VSF_HEAP_DIFF_ROUNDS        3u
#define VSF_HEAP_DIFF_STEPS_ROUND   50000u
#define VSF_HEAP_DIFF_SCAN_INTERVAL 2048u
#define VSF_HEAP_DIFF_SEED_INIT     0x51A7C0DE9E3779B9ULL

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_heap_diff_slot_t {
    uint8_t *ptr;
    uintptr_t mcb_start;
    uintptr_t mcb_end;
    uint32_t req_size;
    uint32_t align;
    uint32_t mcb_size;
    uint64_t fill_seed;
} vsf_heap_diff_slot_t;

typedef struct vsf_heap_diff_ctx_t {
    uint64_t rng;
    uint64_t next_fill_seed;
    uint32_t hdr_bytes;
    uint32_t mcb_align;
    uint32_t init_free;
    uint32_t all_size;
    uint32_t ref_used_size;
    uint32_t ref_max_used_size;
    uint32_t live_count;
    uint32_t op_malloc;
    uint32_t op_malloc_aligned;
    uint32_t op_realloc_grow;
    uint32_t op_realloc_shrink;
    uint32_t op_free;
    uint32_t op_oom;
    uint32_t op_realloc_oom;
    vsf_heap_diff_slot_t slots[VSF_HEAP_DIFF_MAX_SLOTS];
} vsf_heap_diff_ctx_t;

/*============================ PROTOTYPES ====================================*/

static uint64_t __vsf_heap_diff_next_u64(vsf_heap_diff_ctx_t *ctx);
static uint8_t __vsf_heap_diff_pattern(uint64_t seed, uint32_t offset);
static void __vsf_heap_diff_fill(uint8_t *ptr, uint32_t len, uint64_t seed);
static bool __vsf_heap_diff_verify_content(const uint8_t *ptr, uint32_t len, uint64_t seed, uint32_t *bad_off);
static uintptr_t __vsf_heap_diff_mcb_addr(const vsf_heap_diff_ctx_t *ctx, const uint8_t *ptr);
static uint32_t __vsf_heap_diff_mcb_size(const vsf_heap_diff_ctx_t *ctx, uint8_t *ptr);
static bool __vsf_heap_diff_check_non_overlap(const vsf_heap_diff_ctx_t *ctx, uintptr_t start, uintptr_t end,
                                              int32_t ignore_idx);
static bool __vsf_heap_diff_check_stats(const vsf_heap_diff_ctx_t *ctx, uint32_t step);
static bool __vsf_heap_diff_check_all_contents(const vsf_heap_diff_ctx_t *ctx, uint32_t step);
static uint32_t __vsf_heap_diff_pick_size(vsf_heap_diff_ctx_t *ctx);
static uint32_t __vsf_heap_diff_pick_align(vsf_heap_diff_ctx_t *ctx);
static void __vsf_heap_diff_reset_heap(vsf_heap_diff_ctx_t *ctx);
static bool __vsf_heap_diff_step_malloc(vsf_heap_diff_ctx_t *ctx, uint32_t step, bool aligned_api);
static bool __vsf_heap_diff_step_free(vsf_heap_diff_ctx_t *ctx, uint32_t step);
static bool __vsf_heap_diff_step_realloc(vsf_heap_diff_ctx_t *ctx, uint32_t step, bool allow_shrink);
static bool __vsf_heap_diff_drain_and_check(vsf_heap_diff_ctx_t *ctx, uint32_t round);
static bool __vsf_heap_diff_run_phase(vsf_heap_diff_ctx_t *ctx, bool allow_shrink, uint32_t *total_steps);

/*============================ LOCAL VARIABLES ===============================*/

static VSF_CAL_ALIGN(64) uint8_t __vsf_heap_diff_arena[VSF_HEAP_DIFF_ARENA_BYTES];
static vsf_heap_diff_ctx_t __vsf_heap_diff_ctx;

static const uint32_t __vsf_heap_diff_align_choices[] = { 0u, 4u, 8u, 16u, 32u, 64u, 128u };

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

bool vsf_arch_low_level_init(void)
{
    return true;
}

vsf_gint_state_t vsf_get_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_enable_interrupt(void)
{
    return 0;
}

#if VSF_ARCH_PROVIDE_HEAP == ENABLED
void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    VSF_UNUSED_PARAM(size);
    VSF_UNUSED_PARAM(alignment);
    abort();
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    VSF_UNUSED_PARAM(buffer);
    VSF_UNUSED_PARAM(size);
    abort();
}

void vsf_arch_heap_free(void *buffer)
{
    VSF_UNUSED_PARAM(buffer);
    abort();
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    VSF_UNUSED_PARAM(buffer);
    abort();
}
#endif

static uint64_t __vsf_heap_diff_next_u64(vsf_heap_diff_ctx_t *ctx)
{
    uint64_t x = ctx->rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    ctx->rng = x;
    return x * 2685821657736338717ULL;
}

static uint8_t __vsf_heap_diff_pattern(uint64_t seed, uint32_t offset)
{
    uint64_t v = seed ^ ((uint64_t)offset * 0x9E3779B97F4A7C15ULL);
    v ^= v >> 33;
    return (uint8_t)((v & 0xFFu) ^ 0x5Au);
}

static void __vsf_heap_diff_fill(uint8_t *ptr, uint32_t len, uint64_t seed)
{
    for (uint32_t i = 0u; i < len; i++) {
        ptr[i] = __vsf_heap_diff_pattern(seed, i);
    }
}

static bool __vsf_heap_diff_verify_content(const uint8_t *ptr, uint32_t len, uint64_t seed, uint32_t *bad_off)
{
    for (uint32_t i = 0u; i < len; i++) {
        if (ptr[i] != __vsf_heap_diff_pattern(seed, i)) {
            if (bad_off != NULL) {
                *bad_off = i;
            }
            return false;
        }
    }
    return true;
}

static uintptr_t __vsf_heap_diff_mcb_addr(const vsf_heap_diff_ctx_t *ctx, const uint8_t *ptr)
{
    uintptr_t raw = (uintptr_t)ptr - (uintptr_t)ctx->hdr_bytes;
    return raw & ~(uintptr_t)(ctx->mcb_align - 1u);
}

static uint32_t __vsf_heap_diff_mcb_size(const vsf_heap_diff_ctx_t *ctx, uint8_t *ptr)
{
    uintptr_t mcb = __vsf_heap_diff_mcb_addr(ctx, ptr);
    uint32_t usable = (uint32_t)vsf_heap_size(ptr);
    return (uint32_t)((uintptr_t)ptr - mcb) + usable;
}

static bool __vsf_heap_diff_check_non_overlap(const vsf_heap_diff_ctx_t *ctx, uintptr_t start, uintptr_t end,
                                              int32_t ignore_idx)
{
    uintptr_t arena_lo = (uintptr_t)__vsf_heap_diff_arena;
    uintptr_t arena_hi = arena_lo + VSF_HEAP_DIFF_ARENA_BYTES;
    if ((start < arena_lo) || (end > arena_hi) || (start >= end)) {
        printf("FAIL: range [0x%" PRIxPTR ", 0x%" PRIxPTR ") outside arena [0x%" PRIxPTR ", 0x%" PRIxPTR ")\n", start,
               end, arena_lo, arena_hi);
        return false;
    }

    for (uint32_t i = 0u; i < ctx->live_count; i++) {
        if ((int32_t)i == ignore_idx) {
            continue;
        }
        if ((start < ctx->slots[i].mcb_end) && (ctx->slots[i].mcb_start < end)) {
            printf("FAIL: overlap [0x%" PRIxPTR ", 0x%" PRIxPTR ") with slot[%u] [0x%" PRIxPTR ", 0x%" PRIxPTR ")\n",
                   start, end, i, ctx->slots[i].mcb_start, ctx->slots[i].mcb_end);
            return false;
        }
    }
    return true;
}

static bool __vsf_heap_diff_check_stats(const vsf_heap_diff_ctx_t *ctx, uint32_t step)
{
    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);

    if (st.all_size != ctx->all_size) {
        printf("FAIL step %u: all_size=%u expected=%u\n", step, st.all_size, ctx->all_size);
        return false;
    }
    if (st.used_size != ctx->ref_used_size) {
        printf("FAIL step %u: used_size=%u expected=%u\n", step, st.used_size, ctx->ref_used_size);
        return false;
    }
    if (st.max_used_size != ctx->ref_max_used_size) {
        printf("FAIL step %u: max_used_size=%u expected=%u\n", step, st.max_used_size, ctx->ref_max_used_size);
        return false;
    }
    uint32_t free_total = ctx->init_free - ctx->ref_used_size;
    if (st.largest_free_block > free_total) {
        printf("FAIL step %u: largest_free_block=%u > free_total=%u\n", step, st.largest_free_block, free_total);
        return false;
    }
    if ((free_total == 0u) && (st.largest_free_block != 0u)) {
        printf("FAIL step %u: free_total=0 but largest_free_block=%u\n", step, st.largest_free_block);
        return false;
    }
    if ((free_total > 0u) && (st.largest_free_block == 0u)) {
        printf("FAIL step %u: free_total=%u but largest_free_block=0\n", step, free_total);
        return false;
    }
    return true;
}

static bool __vsf_heap_diff_check_all_contents(const vsf_heap_diff_ctx_t *ctx, uint32_t step)
{
    for (uint32_t i = 0u; i < ctx->live_count; i++) {
        uint32_t bad_off = 0u;
        if (!__vsf_heap_diff_verify_content(ctx->slots[i].ptr, ctx->slots[i].req_size, ctx->slots[i].fill_seed,
                                            &bad_off)) {
            printf("FAIL step %u: content corrupted in slot[%u] ptr=%p size=%u at offset=%u\n", step, i,
                   (void *)ctx->slots[i].ptr, ctx->slots[i].req_size, bad_off);
            return false;
        }
    }
    return true;
}

static uint32_t __vsf_heap_diff_pick_size(vsf_heap_diff_ctx_t *ctx)
{
    uint64_t r = __vsf_heap_diff_next_u64(ctx);
    uint32_t cls = (uint32_t)(r & 7u);
    r >>= 3;
    if (cls < 3u) {
        return 1u + (uint32_t)(r % 64u);
    }
    if (cls < 6u) {
        return 65u + (uint32_t)(r % 512u);
    }
    if (cls == 6u) {
        return 577u + (uint32_t)(r % 2048u);
    }
    return 2625u + (uint32_t)(r % 6144u);
}

static uint32_t __vsf_heap_diff_pick_align(vsf_heap_diff_ctx_t *ctx)
{
    uint64_t r = __vsf_heap_diff_next_u64(ctx);
    return __vsf_heap_diff_align_choices[r % dimof(__vsf_heap_diff_align_choices)];
}

static void __vsf_heap_diff_reset_heap(vsf_heap_diff_ctx_t *ctx)
{
    memset(__vsf_heap_diff_arena, 0, sizeof(__vsf_heap_diff_arena));
    vsf_heap_init();
    vsf_heap_add_buffer(__vsf_heap_diff_arena, VSF_HEAP_DIFF_ARENA_BYTES);

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    ctx->all_size = st.all_size;
    ctx->init_free = st.largest_free_block;
    ctx->mcb_align = 1u << VSF_HEAP_CFG_MCB_ALIGN_BIT;
    ctx->ref_used_size = 0u;
    ctx->ref_max_used_size = 0u;
    ctx->live_count = 0u;

    void *probe = vsf_heap_malloc_aligned(4u, 8u);
    if (probe == NULL) {
        printf("FAIL: initial probe allocation failed\n");
        exit(1);
    }
    vsf_heap_statistics(&st);
    uint32_t usable = (uint32_t)vsf_heap_size((uint8_t *)probe);
    ctx->hdr_bytes = st.used_size - usable;
    vsf_heap_free(probe);

    memset(__vsf_heap_diff_arena, 0, sizeof(__vsf_heap_diff_arena));
    vsf_heap_init();
    vsf_heap_add_buffer(__vsf_heap_diff_arena, VSF_HEAP_DIFF_ARENA_BYTES);
    vsf_heap_statistics(&st);
    ctx->all_size = st.all_size;
    ctx->init_free = st.largest_free_block;
}

static bool __vsf_heap_diff_step_malloc(vsf_heap_diff_ctx_t *ctx, uint32_t step, bool aligned_api)
{
    uint32_t req = __vsf_heap_diff_pick_size(ctx);
    uint32_t align = aligned_api ? __vsf_heap_diff_pick_align(ctx) : (uint32_t)VSF_HEAP_ALIGN;
    uint8_t *ptr = aligned_api ? (uint8_t *)vsf_heap_malloc_aligned(req, align) : (uint8_t *)vsf_heap_malloc(req);

    if (aligned_api) {
        ctx->op_malloc_aligned++;
    } else {
        ctx->op_malloc++;
    }

    if (ptr == NULL) {
        ctx->op_oom++;
        return __vsf_heap_diff_check_stats(ctx, step);
    }

    if ((align > 0u) && (((uintptr_t)ptr & (uintptr_t)(align - 1u)) != 0u)) {
        printf("FAIL step %u: ptr=%p not aligned to %u\n", step, (void *)ptr, align);
        return false;
    }

    uint32_t usable = (uint32_t)vsf_heap_size(ptr);
    if (usable < req) {
        printf("FAIL step %u: usable=%u < req=%u\n", step, usable, req);
        return false;
    }

    uintptr_t mcb_start = __vsf_heap_diff_mcb_addr(ctx, ptr);
    uint32_t mcb_size = __vsf_heap_diff_mcb_size(ctx, ptr);
    uintptr_t mcb_end = mcb_start + mcb_size;

    if (!__vsf_heap_diff_check_non_overlap(ctx, mcb_start, mcb_end, -1)) {
        return false;
    }

    uint64_t fill_seed = ++ctx->next_fill_seed;
    __vsf_heap_diff_fill(ptr, req, fill_seed);

    vsf_heap_diff_slot_t *slot = &ctx->slots[ctx->live_count++];
    slot->ptr = ptr;
    slot->mcb_start = mcb_start;
    slot->mcb_end = mcb_end;
    slot->req_size = req;
    slot->align = align;
    slot->mcb_size = mcb_size;
    slot->fill_seed = fill_seed;

    ctx->ref_used_size += mcb_size;
    if (ctx->ref_used_size > ctx->ref_max_used_size) {
        ctx->ref_max_used_size = ctx->ref_used_size;
    }

    return __vsf_heap_diff_check_stats(ctx, step);
}

static bool __vsf_heap_diff_step_free(vsf_heap_diff_ctx_t *ctx, uint32_t step)
{
    uint32_t idx = (uint32_t)(__vsf_heap_diff_next_u64(ctx) % ctx->live_count);
    vsf_heap_diff_slot_t slot = ctx->slots[idx];
    uint32_t bad_off = 0u;

    if (!__vsf_heap_diff_verify_content(slot.ptr, slot.req_size, slot.fill_seed, &bad_off)) {
        printf("FAIL step %u: content corrupted before free slot[%u] ptr=%p off=%u\n", step, idx, (void *)slot.ptr,
               bad_off);
        return false;
    }

    vsf_heap_free(slot.ptr);
    ctx->op_free++;
    ctx->ref_used_size -= slot.mcb_size;
    ctx->slots[idx] = ctx->slots[--ctx->live_count];

    return __vsf_heap_diff_check_stats(ctx, step);
}

static bool __vsf_heap_diff_step_realloc(vsf_heap_diff_ctx_t *ctx, uint32_t step, bool allow_shrink)
{
    uint32_t idx = (uint32_t)(__vsf_heap_diff_next_u64(ctx) % ctx->live_count);
    vsf_heap_diff_slot_t old_slot = ctx->slots[idx];
    uint32_t new_req = __vsf_heap_diff_pick_size(ctx);
    uint32_t old_usable = (uint32_t)vsf_heap_size(old_slot.ptr);

    if (!allow_shrink && (new_req <= old_usable)) {
        new_req = old_usable + 16u + (uint32_t)(__vsf_heap_diff_next_u64(ctx) % 512u);
    }

    uint32_t bad_off = 0u;
    if (!__vsf_heap_diff_verify_content(old_slot.ptr, old_slot.req_size, old_slot.fill_seed, &bad_off)) {
        printf("FAIL step %u: content corrupted before realloc slot[%u] ptr=%p off=%u\n", step, idx,
               (void *)old_slot.ptr, bad_off);
        return false;
    }

    uint32_t req_align = old_slot.align;
    uint8_t *new_ptr;
    if (req_align == (uint32_t)VSF_HEAP_ALIGN) {
        new_ptr = (uint8_t *)vsf_heap_realloc(old_slot.ptr, new_req);
    } else {
        new_ptr = (uint8_t *)vsf_heap_realloc_aligned(old_slot.ptr, new_req, req_align);
    }
    if (new_req < old_slot.req_size) {
        ctx->op_realloc_shrink++;
    } else {
        ctx->op_realloc_grow++;
    }

    if (new_ptr == NULL) {
        ctx->op_realloc_oom++;
        if (!__vsf_heap_diff_check_stats(ctx, step)) {
            return false;
        }
        if ((vsf_heap_size(old_slot.ptr) != old_usable)
        ||  !__vsf_heap_diff_verify_content(old_slot.ptr, old_slot.req_size, old_slot.fill_seed, &bad_off)) {
            printf("FAIL step %u: realloc OOM changed the original allocation\n", step);
            return false;
        }
        return true;
    }

    if ((req_align > 0u) && (((uintptr_t)new_ptr & (uintptr_t)(req_align - 1u)) != 0u)) {
        printf("FAIL step %u: realloc ptr=%p not aligned to %u\n", step, (void *)new_ptr, req_align);
        return false;
    }

    uint32_t usable = (uint32_t)vsf_heap_size(new_ptr);
    if (usable < new_req) {
        printf("FAIL step %u: realloc usable=%u < new_req=%u\n", step, usable, new_req);
        return false;
    }

    uintptr_t new_mcb_start = __vsf_heap_diff_mcb_addr(ctx, new_ptr);
    uint32_t new_mcb_size = __vsf_heap_diff_mcb_size(ctx, new_ptr);
    uintptr_t new_mcb_end = new_mcb_start + new_mcb_size;

    if (!__vsf_heap_diff_check_non_overlap(ctx, new_mcb_start, new_mcb_end, (int32_t)idx)) {
        return false;
    }

    uint32_t keep_len = (old_slot.req_size < new_req) ? old_slot.req_size : new_req;
    if (!__vsf_heap_diff_verify_content(new_ptr, keep_len, old_slot.fill_seed, &bad_off)) {
        printf("FAIL step %u: realloc did not preserve content old=%u new=%u bad_off=%u\n", step, old_slot.req_size,
               new_req, bad_off);
        return false;
    }

    uint64_t new_seed = ++ctx->next_fill_seed;
    __vsf_heap_diff_fill(new_ptr, new_req, new_seed);

    ctx->ref_used_size -= old_slot.mcb_size;
    ctx->ref_used_size += new_mcb_size;
    if (ctx->ref_used_size > ctx->ref_max_used_size) {
        ctx->ref_max_used_size = ctx->ref_used_size;
    }
    if ((new_ptr != old_slot.ptr) && ((ctx->ref_used_size + old_slot.mcb_size) > ctx->ref_max_used_size)) {
        ctx->ref_max_used_size = ctx->ref_used_size + old_slot.mcb_size;
    }

    ctx->slots[idx].ptr = new_ptr;
    ctx->slots[idx].mcb_start = new_mcb_start;
    ctx->slots[idx].mcb_end = new_mcb_end;
    ctx->slots[idx].req_size = new_req;
    ctx->slots[idx].align = req_align;
    ctx->slots[idx].mcb_size = new_mcb_size;
    ctx->slots[idx].fill_seed = new_seed;

    return __vsf_heap_diff_check_stats(ctx, step);
}

static bool __vsf_heap_diff_drain_and_check(vsf_heap_diff_ctx_t *ctx, uint32_t round)
{
    while (ctx->live_count > 0u) {
        if (!__vsf_heap_diff_step_free(ctx, 0xF0000000u + round)) {
            return false;
        }
    }

    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    if (st.used_size != 0u) {
        printf("FAIL round %u drain: used_size=%u expected=0\n", round, st.used_size);
        return false;
    }
    if (st.largest_free_block != ctx->init_free) {
        printf("FAIL round %u drain: largest_free_block=%u expected=%u\n", round, st.largest_free_block,
               ctx->init_free);
        return false;
    }

    void *full = vsf_heap_malloc_aligned(ctx->init_free - ctx->hdr_bytes, 8u);
    if (full == NULL) {
        printf("FAIL round %u drain: full-capacity allocation (%u B) failed\n", round, ctx->init_free - ctx->hdr_bytes);
        return false;
    }
    vsf_heap_free(full);

    vsf_heap_statistics(&st);
    if ((st.used_size != 0u) || (st.largest_free_block != ctx->init_free)) {
        printf("FAIL round %u post-full-alloc: used=%u largest=%u expected=0/%u\n", round, st.used_size,
               st.largest_free_block, ctx->init_free);
        return false;
    }
    return true;
}

static bool __vsf_heap_diff_run_phase(vsf_heap_diff_ctx_t *ctx, bool allow_shrink, uint32_t *total_steps)
{
    for (uint32_t round = 0u; round < VSF_HEAP_DIFF_ROUNDS; round++) {
        __vsf_heap_diff_reset_heap(ctx);
        for (uint32_t s = 0u; s < VSF_HEAP_DIFF_STEPS_ROUND; s++) {
            uint64_t r = __vsf_heap_diff_next_u64(ctx);
            uint32_t act = (uint32_t)(r % 100u);
            bool ok;

            if ((ctx->live_count == 0u) || ((ctx->live_count < VSF_HEAP_DIFF_MAX_SLOTS) && (act < 42u))) {
                ok = __vsf_heap_diff_step_malloc(ctx, *total_steps, (act & 1u) != 0u);
            } else if ((ctx->live_count > 0u) && (act < 68u)) {
                ok = __vsf_heap_diff_step_realloc(ctx, *total_steps, allow_shrink);
            } else {
                ok = __vsf_heap_diff_step_free(ctx, *total_steps);
            }

            if (!ok) {
                return false;
            }
            if ((s % VSF_HEAP_DIFF_SCAN_INTERVAL) == (VSF_HEAP_DIFF_SCAN_INTERVAL - 1u)) {
                if (!__vsf_heap_diff_check_all_contents(ctx, *total_steps)) {
                    return false;
                }
            }
            (*total_steps)++;
        }
        if (!__vsf_heap_diff_drain_and_check(ctx, round)) {
            return false;
        }
    }
    return true;
}

static bool __vsf_heap_diff_check_realloc_oom(vsf_heap_diff_ctx_t *ctx)
{
    __vsf_heap_diff_reset_heap(ctx);
    uint8_t *ptr = vsf_heap_malloc_aligned(64u, 8u);
    if (ptr == NULL) {
        printf("FAIL realloc OOM: setup allocation failed\n");
        return false;
    }
    __vsf_heap_diff_fill(ptr, 64u, VSF_HEAP_DIFF_SEED_INIT);
    uint32_t usable = (uint32_t)vsf_heap_size(ptr);
    uint32_t used = __vsf_heap_diff_mcb_size(ctx, ptr);
    if (vsf_heap_realloc_aligned(ptr, ctx->init_free, 8u) != NULL) {
        printf("FAIL realloc OOM: request %u B unexpectedly succeeded\n", ctx->init_free);
        return false;
    }
    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    if (st.used_size != used) {
        printf("FAIL realloc OOM: returned NULL, used_size=%u expected=%u\n", st.used_size, used);
        return false;
    }
    if ((vsf_heap_size(ptr) != usable)
    ||  !__vsf_heap_diff_verify_content(ptr, 64u, VSF_HEAP_DIFF_SEED_INIT, NULL)) {
        printf("FAIL realloc OOM: original capacity or payload changed\n");
        return false;
    }
    vsf_heap_free(ptr);
    if (!__vsf_heap_diff_drain_and_check(ctx, 0u)) {
        return false;
    }
    printf("PASS realloc OOM: request %u B returned NULL, retained %u B occupied and 64 B payload\n",
           ctx->init_free, used);
    return true;
}

static bool __vsf_heap_diff_check_realloc_shrink(vsf_heap_diff_ctx_t *ctx)
{
    __vsf_heap_diff_reset_heap(ctx);
    uint8_t *ptr = vsf_heap_malloc_aligned(128u, 8u);
    if (ptr == NULL) {
        printf("FAIL realloc shrink: setup allocation failed\n");
        return false;
    }
    __vsf_heap_diff_fill(ptr, 128u, VSF_HEAP_DIFF_SEED_INIT);
    uint32_t old_mcb_size = __vsf_heap_diff_mcb_size(ctx, ptr);
    if (vsf_heap_realloc_aligned(ptr, 64u, 8u) != ptr) {
        printf("FAIL realloc shrink: request changed the pointer\n");
        return false;
    }
    uint32_t kept_size = __vsf_heap_diff_mcb_size(ctx, ptr);
    uint32_t expected_free = ctx->init_free - kept_size;
    vsf_heap_statistics_t st = { 0 };
    vsf_heap_statistics(&st);
    if ((kept_size >= old_mcb_size) || (st.used_size != kept_size)
    ||  (st.largest_free_block != expected_free)) {
        printf("FAIL realloc shrink: largest_free_block=%u expected=%u, used_size=%u expected=%u\n",
               st.largest_free_block, expected_free, st.used_size, kept_size);
        return false;
    }
    if (!__vsf_heap_diff_verify_content(ptr, 64u, VSF_HEAP_DIFF_SEED_INIT, NULL)) {
        printf("FAIL realloc shrink: retained payload changed\n");
        return false;
    }
    vsf_heap_free(ptr);
    if (!__vsf_heap_diff_drain_and_check(ctx, 0u)) {
        return false;
    }
    printf("PASS realloc shrink: 128 to 64 B, largest_free_block=%u, used_size=%u\n",
           st.largest_free_block, st.used_size);
    return true;
}

int main(void)
{
    struct timespec t0, t1;
    timespec_get(&t0, TIME_UTC);

    vsf_heap_diff_ctx_t *ctx = &__vsf_heap_diff_ctx;
    memset(ctx, 0, sizeof(*ctx));
    ctx->rng = VSF_HEAP_DIFF_SEED_INIT;

    bool oom_ok = __vsf_heap_diff_check_realloc_oom(ctx);
    bool shrink_ok = __vsf_heap_diff_check_realloc_shrink(ctx);
    if (!oom_ok || !shrink_ok) {
        return 1;
    }

    uint32_t total_steps = 0u;
    if (!__vsf_heap_diff_run_phase(ctx, false, &total_steps)) {
        return 1;
    }
    if (!__vsf_heap_diff_run_phase(ctx, true, &total_steps)) {
        return 1;
    }

    timespec_get(&t1, TIME_UTC);
    double elapsed_ms = ((double)(t1.tv_sec - t0.tv_sec) * 1000.0) + ((double)(t1.tv_nsec - t0.tv_nsec) / 1000000.0);

    printf(
        "vsf_heap diff stress: steps=%u malloc=%u malloc_aligned=%u realloc_grow=%u realloc_shrink=%u free=%u "
        "oom=%u realloc_oom=%u elapsed=%.1f ms -> PASS\n",
        total_steps, ctx->op_malloc, ctx->op_malloc_aligned, ctx->op_realloc_grow, ctx->op_realloc_shrink, ctx->op_free,
        ctx->op_oom, ctx->op_realloc_oom, elapsed_ms);
    return 0;
}
