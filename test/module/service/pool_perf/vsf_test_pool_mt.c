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

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#   define _POSIX_C_SOURCE 200809L
#endif

#include "./vsf_test_pool_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_POOL == ENABLED)

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#else
#   include <pthread.h>
#endif

/*============================ MACROS ========================================*/

#define VSF_TEST_POOL_MT_THREADS        4u
#define VSF_TEST_POOL_MT_OPS_PER_THREAD 50000u
#define VSF_TEST_POOL_MT_POOL_ITEMS     256u
#define VSF_TEST_POOL_MT_ITEM_SIZE      64u
#define VSF_TEST_POOL_MT_RING_SIZE      256u
#define VSF_TEST_POOL_MT_BITSET_WORDS   (VSF_TEST_POOL_MT_POOL_ITEMS / 32u)

/*============================ TYPES =========================================*/

typedef struct vsf_test_pool_mt_slot_t {
    uintptr_t ptr;
    uint32_t tag;
} vsf_test_pool_mt_slot_t;

typedef struct vsf_test_pool_mt_ctx_t {
    vsf_pool_t *pool;
    uintptr_t arena_base;
    atomic_uint_fast32_t owned_words[VSF_TEST_POOL_MT_BITSET_WORDS];
    atomic_uint_fast64_t alloc_ok;
    atomic_uint_fast64_t alloc_oom;
    atomic_uint_fast64_t free_ok;
    atomic_uint_fast64_t alias_errors;
    atomic_uint_fast64_t payload_errors;
    atomic_uint_fast64_t align_errors;
    vsf_test_pool_mt_slot_t ring[VSF_TEST_POOL_MT_RING_SIZE];
    uint32_t ring_head;
    uint32_t ring_tail;
    uint32_t ring_count;
#if defined(_WIN32)
    CRITICAL_SECTION pool_cs;
    CRITICAL_SECTION ring_cs;
#else
    pthread_mutex_t pool_mtx;
    pthread_mutex_t ring_mtx;
#endif
} vsf_test_pool_mt_ctx_t;

typedef struct vsf_test_pool_mt_worker_arg_t {
    vsf_test_pool_mt_ctx_t *mt;
    uint32_t tid;
} vsf_test_pool_mt_worker_arg_t;

/*============================ LOCAL VARIABLES ==============================*/

static vsf_pool_t __s_mt_pool;
static _Alignas(64) uint8_t __s_mt_arena[VSF_TEST_POOL_MT_POOL_ITEMS * VSF_TEST_POOL_MT_ITEM_SIZE];
static vsf_test_pool_mt_ctx_t *__s_active_mt_ctx = NULL;

/*============================ IMPLEMENTATION ================================*/

static vsf_protect_t __mt_region_enter(void)
{
    vsf_test_pool_mt_ctx_t *mt = __s_active_mt_ctx;
#if defined(_WIN32)
    EnterCriticalSection(&mt->pool_cs);
#else
    pthread_mutex_lock(&mt->pool_mtx);
#endif
    return 0;
}

static void __mt_region_leave(vsf_protect_t orig)
{
    vsf_test_pool_mt_ctx_t *mt = __s_active_mt_ctx;
    (void)orig;
#if defined(_WIN32)
    LeaveCriticalSection(&mt->pool_cs);
#else
    pthread_mutex_unlock(&mt->pool_mtx);
#endif
}

static const vsf_protect_region_t __s_mt_protect_region = {
    .enter = __mt_region_enter,
    .leave = __mt_region_leave,
};

static bool __mt_claim_slot(vsf_test_pool_mt_ctx_t *mt, uintptr_t ptr)
{
    if ((ptr < mt->arena_base) || ((ptr & (VSF_TEST_POOL_MT_ITEM_SIZE - 1u)) != 0u)) {
        atomic_fetch_add(&mt->align_errors, 1u);
        return false;
    }
    uintptr_t off = ptr - mt->arena_base;
    if ((off >= sizeof(__s_mt_arena)) || ((off % VSF_TEST_POOL_MT_ITEM_SIZE) != 0u)) {
        atomic_fetch_add(&mt->align_errors, 1u);
        return false;
    }
    uint32_t idx = (uint32_t)(off / VSF_TEST_POOL_MT_ITEM_SIZE);
    uint32_t word = idx / 32u;
    uint32_t bit = 1u << (idx % 32u);
    uint32_t prev = (uint32_t)atomic_fetch_or_explicit(&mt->owned_words[word], bit, memory_order_acq_rel);
    if ((prev & bit) != 0u) {
        atomic_fetch_add(&mt->alias_errors, 1u);
        return false;
    }
    return true;
}

static void __mt_release_and_free(vsf_test_pool_mt_ctx_t *mt, uintptr_t ptr, uint32_t tag)
{
    if (!vsf_test_pool_verify_pattern((const uint8_t *)ptr, VSF_TEST_POOL_MT_ITEM_SIZE, tag)) {
        atomic_fetch_add(&mt->payload_errors, 1u);
    }
    uintptr_t off = ptr - mt->arena_base;
    uint32_t idx = (uint32_t)(off / VSF_TEST_POOL_MT_ITEM_SIZE);
    uint32_t word = idx / 32u;
    uint32_t bit = 1u << (idx % 32u);
    uint32_t prev = (uint32_t)atomic_fetch_and_explicit(&mt->owned_words[word], ~bit, memory_order_acq_rel);
    if ((prev & bit) == 0u) {
        atomic_fetch_add(&mt->alias_errors, 1u);
    }
    vsf_pool_free(mt->pool, ptr);
    atomic_fetch_add(&mt->free_ok, 1u);
}

static bool __mt_ring_push(vsf_test_pool_mt_ctx_t *mt, uintptr_t ptr, uint32_t tag)
{
    bool pushed = false;
#if defined(_WIN32)
    EnterCriticalSection(&mt->ring_cs);
#else
    pthread_mutex_lock(&mt->ring_mtx);
#endif
    if (mt->ring_count < VSF_TEST_POOL_MT_RING_SIZE) {
        mt->ring[mt->ring_tail].ptr = ptr;
        mt->ring[mt->ring_tail].tag = tag;
        mt->ring_tail = (mt->ring_tail + 1u) % VSF_TEST_POOL_MT_RING_SIZE;
        mt->ring_count++;
        pushed = true;
    }
#if defined(_WIN32)
    LeaveCriticalSection(&mt->ring_cs);
#else
    pthread_mutex_unlock(&mt->ring_mtx);
#endif
    return pushed;
}

static bool __mt_ring_pop(vsf_test_pool_mt_ctx_t *mt, vsf_test_pool_mt_slot_t *out)
{
    bool popped = false;
#if defined(_WIN32)
    EnterCriticalSection(&mt->ring_cs);
#else
    pthread_mutex_lock(&mt->ring_mtx);
#endif
    if (mt->ring_count > 0u) {
        *out = mt->ring[mt->ring_head];
        mt->ring_head = (mt->ring_head + 1u) % VSF_TEST_POOL_MT_RING_SIZE;
        mt->ring_count--;
        popped = true;
    }
#if defined(_WIN32)
    LeaveCriticalSection(&mt->ring_cs);
#else
    pthread_mutex_unlock(&mt->ring_mtx);
#endif
    return popped;
}

static void __mt_worker_run(vsf_test_pool_mt_worker_arg_t *arg)
{
    vsf_test_pool_mt_ctx_t *mt = arg->mt;
    uint32_t prng = 0x13579BDFu ^ ((arg->tid + 1u) * 0x9E3779B9u);
    uint32_t tag_seq = (arg->tid << 24) | 1u;
    vsf_test_pool_mt_slot_t local[8] = { { 0u, 0u } };
    uint32_t local_cnt = 0u;

    for (uint32_t op = 0u; op < VSF_TEST_POOL_MT_OPS_PER_THREAD; op++) {
        uint32_t r = vsf_test_pool_prng_next(&prng);
        if ((r & 3u) == 0u) {
            vsf_test_pool_mt_slot_t item;
            if (__mt_ring_pop(mt, &item)) {
                __mt_release_and_free(mt, item.ptr, item.tag);
                continue;
            }
        }
        if ((local_cnt >= 8u) || ((local_cnt > 0u) && ((r & 1u) != 0u))) {
            uint32_t pick = (r >> 4) % local_cnt;
            vsf_test_pool_mt_slot_t chosen = local[pick];
            local[pick] = local[--local_cnt];
            __mt_release_and_free(mt, chosen.ptr, chosen.tag);
            continue;
        }
        uintptr_t p = vsf_pool_alloc(mt->pool);
        if (p == 0u) {
            atomic_fetch_add(&mt->alloc_oom, 1u);
            continue;
        }
        if (__mt_claim_slot(mt, p)) {
            uint32_t tag = tag_seq++;
            vsf_test_pool_fill_pattern((uint8_t *)p, VSF_TEST_POOL_MT_ITEM_SIZE, tag);
            atomic_fetch_add(&mt->alloc_ok, 1u);
            if (((r >> 8) & 1u) != 0u && __mt_ring_push(mt, p, tag)) {
                continue;
            }
            local[local_cnt].ptr = p;
            local[local_cnt].tag = tag;
            local_cnt++;
        }
    }
    while (local_cnt > 0u) {
        --local_cnt;
        __mt_release_and_free(mt, local[local_cnt].ptr, local[local_cnt].tag);
    }
}

#if defined(_WIN32)
static DWORD WINAPI __mt_worker_entry(LPVOID param)
{
    __mt_worker_run((vsf_test_pool_mt_worker_arg_t *)param);
    return 0;
}
#else
static void *__mt_worker_entry(void *param)
{
    __mt_worker_run((vsf_test_pool_mt_worker_arg_t *)param);
    return NULL;
}
#endif

static void __mt_ctx_init(vsf_test_ctx_t *ctx, vsf_test_pool_mt_ctx_t *mt)
{
    memset(mt, 0, sizeof(*mt));
    mt->pool = &__s_mt_pool;
    mt->arena_base = (uintptr_t)__s_mt_arena;
#if defined(_WIN32)
    InitializeCriticalSection(&mt->pool_cs);
    InitializeCriticalSection(&mt->ring_cs);
#else
    pthread_mutexattr_t rec_attr;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutexattr_init(&rec_attr), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutexattr_settype(&rec_attr, PTHREAD_MUTEX_RECURSIVE), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_init(&mt->pool_mtx, &rec_attr), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutexattr_destroy(&rec_attr), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_init(&mt->ring_mtx, NULL), 0);
#endif
}

static void __mt_ctx_destroy(vsf_test_pool_mt_ctx_t *mt)
{
#if defined(_WIN32)
    DeleteCriticalSection(&mt->ring_cs);
    DeleteCriticalSection(&mt->pool_cs);
#else
    pthread_mutex_destroy(&mt->ring_mtx);
    pthread_mutex_destroy(&mt->pool_mtx);
#endif
}

void vsf_test_pool_run_mt_stress(vsf_test_ctx_t *ctx)
{
    vsf_test_pool_mt_ctx_t mt;
    vsf_test_pool_mt_worker_arg_t args[VSF_TEST_POOL_MT_THREADS];
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"pool_mt_tsan",
        .target_ptr = 0u,
        .region_ptr = (vsf_protect_region_t *)&__s_mt_protect_region,
        .item_init_fn = NULL,
    };

    __mt_ctx_init(ctx, &mt);
    __s_active_mt_ctx = &mt;
    vsf_pool_init(&__s_mt_pool, VSF_TEST_POOL_MT_ITEM_SIZE, VSF_TEST_POOL_MT_ITEM_SIZE, &cfg);
    VSF_TEST_ASSERT_CTX(ctx, vsf_pool_add_buffer(
        &__s_mt_pool, (uintptr_t)__s_mt_arena, sizeof(__s_mt_arena), VSF_TEST_POOL_MT_ITEM_SIZE));

#if defined(_WIN32)
    HANDLE threads[VSF_TEST_POOL_MT_THREADS];
    for (uint32_t i = 0u; i < VSF_TEST_POOL_MT_THREADS; i++) {
        args[i].mt = &mt;
        args[i].tid = i;
        threads[i] = CreateThread(NULL, 0, __mt_worker_entry, &args[i], 0, NULL);
        VSF_TEST_ASSERT_NE_CTX(ctx, (uintptr_t)threads[i], 0u);
    }
    WaitForMultipleObjects(VSF_TEST_POOL_MT_THREADS, threads, TRUE, INFINITE);
    for (uint32_t i = 0u; i < VSF_TEST_POOL_MT_THREADS; i++) {
        CloseHandle(threads[i]);
    }
#else
    pthread_t threads[VSF_TEST_POOL_MT_THREADS];
    for (uint32_t i = 0u; i < VSF_TEST_POOL_MT_THREADS; i++) {
        args[i].mt = &mt;
        args[i].tid = i;
        VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&threads[i], NULL, __mt_worker_entry, &args[i]), 0);
    }
    for (uint32_t i = 0u; i < VSF_TEST_POOL_MT_THREADS; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_join(threads[i], NULL), 0);
    }
#endif

    vsf_test_pool_mt_slot_t rem;
    while (__mt_ring_pop(&mt, &rem)) {
        __mt_release_and_free(&mt, rem.ptr, rem.tag);
    }
    for (uint32_t w = 0u; w < VSF_TEST_POOL_MT_BITSET_WORDS; w++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, (uint32_t)atomic_load(&mt.owned_words[w]), 0u);
    }

    uint64_t ok_cnt = (uint64_t)atomic_load(&mt.alloc_ok);
    uint64_t free_cnt = (uint64_t)atomic_load(&mt.free_ok);
    uint64_t oom_cnt = (uint64_t)atomic_load(&mt.alloc_oom);
    VSF_TEST_ASSERT_CTX(ctx, ok_cnt > 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ok_cnt, free_cnt);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uint64_t)atomic_load(&mt.alias_errors), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uint64_t)atomic_load(&mt.payload_errors), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (uint64_t)atomic_load(&mt.align_errors), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pool_get_count(&__s_mt_pool), VSF_TEST_POOL_MT_POOL_ITEMS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_test_pool_used_cnt(&__s_mt_pool), 0u);

    vsf_test_pool_emit_u64(ctx, "pool_mt_threads", VSF_TEST_POOL_MT_THREADS);
    vsf_test_pool_emit_u64(ctx, "pool_mt_alloc_ok", ok_cnt);
    vsf_test_pool_emit_u64(ctx, "pool_mt_free_ok", free_cnt);
    vsf_test_pool_emit_u64(ctx, "pool_mt_alloc_oom", oom_cnt);
    vsf_test_pool_emit_u64(ctx, "pool_mt_alias_errors", 0u);
    vsf_test_pool_emit_u64(ctx, "pool_mt_leaked_items", vsf_test_pool_used_cnt(&__s_mt_pool));

    __s_active_mt_ctx = NULL;
    __mt_ctx_destroy(&mt);
}

#endif /* VSF_USE_TEST == ENABLED && VSF_USE_POOL == ENABLED */
