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

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_MAL_CLASS_INHERIT__
#define __VSF_CACHED_MAL_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/mal/vsf_mal.h"
#include "kernel/vsf_os.h"
#include "component/test/vsf_test/vsf_test.h"

#define MAL_TEST_CAP        64u
#define MAL_TEST_BLKSZ      8u
#define MAL_TEST_EVT_NODES  32u

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);

typedef enum {
    OP_INIT = 0,
    OP_FINI,
    OP_READ,
    OP_WRITE,
    OP_ERASE,
} mal_op_kind_t;

typedef struct {
    uint8_t     backing[MAL_TEST_CAP];
    uint32_t    blksz;
    uint32_t    read_calls;
    uint32_t    write_calls;
    uint32_t    erase_calls;
    int32_t     next_read_ret;
    int32_t     next_write_ret;
    int32_t     next_erase_ret;
    uint32_t    read_ok_before_fail;
    uint32_t    write_ok_before_fail;
    uint32_t    erase_ok_before_fail;
    bool        fail_read_armed;
    bool        fail_write_armed;
    bool        fail_erase_armed;
} mock_host_mal_t;

typedef struct {
    vsf_eda_t       eda;
    vk_mal_t       *target;
    mal_op_kind_t   op;
    uint64_t        addr;
    uint32_t        size;
    uint8_t        *buff;
    bool            done;
    intptr_t        result;
} mal_caller_t;

static vsf_evtq_t       __g_evtq;
static vsf_evt_node_t   __g_evt_nodes[MAL_TEST_EVT_NODES];
static vsf_evt_node_t  *__g_free_evt_node = NULL;
static bool             __g_runnable = false;
static uint32_t         __g_irq_depth = 0u;
static uint32_t         __g_sched_depth = 0u;

static uint32_t         __g_heap_allocs = 0u;
static uint32_t         __g_heap_frees = 0u;
static int32_t          __g_heap_live = 0;
static bool             __g_heap_fail_next = false;

static mock_host_mal_t  __g_host;
static vk_mal_t         __g_host_mal;
static vk_cached_mal_t  __g_cached_mal;

void vsf_mal_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    fprintf(stderr, "UNEXPECTED vsf_kernel_err_report(%d)\n", (int)err);
    fflush(stderr);
    _Exit(1);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)__g_irq_depth++;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    VSF_ASSERT(__g_irq_depth == ((uint32_t)level + 1u));
    __g_irq_depth = (uint32_t)level;
    return (vsf_gint_state_t)__g_irq_depth;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)__g_sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    VSF_ASSERT(__g_sched_depth == ((uint32_t)level + 1u));
    __g_sched_depth = (uint32_t)level;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8u); i++) {
        if ((a & ((uintalu_t)1 << i)) != 0u) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    VSF_ASSERT((uint32_t)priority == 0u);
    return &__g_evtq;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *evtq)
{
    (void)evtq;
    return vsf_prio_0;
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *evtq, vsf_prio_t priority)
{
    (void)evtq;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *evtq)
{
    (void)evtq;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *evtq)
{
    (void)evtq;
    __g_runnable = true;
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = __g_free_evt_node;
    VSF_ASSERT(node != NULL);
    __g_free_evt_node = node->use_as__vsf_slist_node_t.next;
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = __g_free_evt_node;
    __g_free_evt_node = node;
}

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    local_size = (local_size + sizeof(uintalu_t) - 1u) & ~(sizeof(uintalu_t) - 1u);
    __vsf_eda_frame_t *frame = (__vsf_eda_frame_t *)calloc(
        1u, sizeof(__vsf_eda_frame_t) + local_size + sizeof(uintalu_t));
    VSF_ASSERT(frame != NULL);
    *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size) = 0xDEADBEEFu;
    frame->state.local_size = local_size;
    return frame;
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    size_t local_size = (frame->state.local_size + sizeof(uintalu_t) - 1u) & ~(sizeof(uintalu_t) - 1u);
    uintalu_t canary = *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size);
    VSF_ASSERT(canary == 0xDEADBEEFu);
    free(frame);
}

void *vsf_heap_malloc(uint_fast32_t size)
{
    if (__g_heap_fail_next) {
        __g_heap_fail_next = false;
        return NULL;
    }
    void *ptr = malloc((size_t)size);
    VSF_ASSERT(ptr != NULL);
    __g_heap_allocs++;
    __g_heap_live++;
    return ptr;
}

void vsf_heap_free(void *ptr)
{
    VSF_ASSERT(ptr != NULL);
    VSF_ASSERT(__g_heap_live > 0);
    __g_heap_frees++;
    __g_heap_live--;
    free(ptr);
}

static uint_fast32_t __mock_host_blksz(vk_mal_t *mal, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op)
{
    (void)mal;
    (void)addr;
    (void)size;
    (void)op;
    return __g_host.blksz;
}

__vsf_component_peda_ifs_entry(__mock_host_init, vk_mal_init)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_host_fini, vk_mal_fini)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_host_read, vk_mal_read)
{
    vsf_peda_begin();
    __g_host.read_calls++;
    if (__g_host.fail_read_armed) {
        if (__g_host.read_ok_before_fail == 0u) {
            __g_host.fail_read_armed = false;
            int32_t ret = __g_host.next_read_ret;
            if (ret > 0) {
                uint32_t n = (uint32_t)ret < vsf_local.size ? (uint32_t)ret : vsf_local.size;
                memcpy(vsf_local.buff, &__g_host.backing[vsf_local.addr], n);
            }
            vsf_eda_return(ret);
            return;
        }
        __g_host.read_ok_before_fail--;
    }
    VSF_ASSERT(vsf_local.addr + vsf_local.size <= MAL_TEST_CAP);
    memcpy(vsf_local.buff, &__g_host.backing[vsf_local.addr], vsf_local.size);
    vsf_eda_return((intptr_t)vsf_local.size);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_host_write, vk_mal_write)
{
    vsf_peda_begin();
    __g_host.write_calls++;
    if (__g_host.fail_write_armed) {
        if (__g_host.write_ok_before_fail == 0u) {
            __g_host.fail_write_armed = false;
            int32_t ret = __g_host.next_write_ret;
            if (ret > 0) {
                uint32_t n = (uint32_t)ret < vsf_local.size ? (uint32_t)ret : vsf_local.size;
                memcpy(&__g_host.backing[vsf_local.addr], vsf_local.buff, n);
            }
            vsf_eda_return(ret);
            return;
        }
        __g_host.write_ok_before_fail--;
    }
    VSF_ASSERT(vsf_local.addr + vsf_local.size <= MAL_TEST_CAP);
    memcpy(&__g_host.backing[vsf_local.addr], vsf_local.buff, vsf_local.size);
    vsf_eda_return((intptr_t)vsf_local.size);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__mock_host_erase, vk_mal_erase)
{
    vsf_peda_begin();
    __g_host.erase_calls++;
    if (__g_host.fail_erase_armed) {
        if (__g_host.erase_ok_before_fail == 0u) {
            __g_host.fail_erase_armed = false;
            vsf_eda_return(__g_host.next_erase_ret);
            return;
        }
        __g_host.erase_ok_before_fail--;
    }
    uint32_t sz = (0u == vsf_local.size) ? (uint32_t)(MAL_TEST_CAP - vsf_local.addr) : vsf_local.size;
    VSF_ASSERT(vsf_local.addr + sz <= MAL_TEST_CAP);
    memset(&__g_host.backing[vsf_local.addr], 0xFF, sz);
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

#if     __IS_COMPILER_GCC__
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wcast-function-type"
#endif

static const vk_mal_drv_t __mock_host_drv = {
    .blksz  = __mock_host_blksz,
    .init   = (vsf_peda_evthandler_t)vsf_peda_func(__mock_host_init),
    .fini   = (vsf_peda_evthandler_t)vsf_peda_func(__mock_host_fini),
    .read   = (vsf_peda_evthandler_t)vsf_peda_func(__mock_host_read),
    .write  = (vsf_peda_evthandler_t)vsf_peda_func(__mock_host_write),
    .erase  = (vsf_peda_evthandler_t)vsf_peda_func(__mock_host_erase),
};

#if     __IS_COMPILER_GCC__
#   pragma GCC diagnostic pop
#endif

static void __pump_kernel(void)
{
    uint32_t budget = 128u;
    while (__g_runnable) {
        VSF_ASSERT(budget-- > 0u);
        __g_runnable = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__g_evtq);
        vsf_evtq_poll(&__g_evtq);
        __vsf_set_cur_evtq(old);
        VSF_ASSERT((__g_irq_depth == 0u) && (__g_sched_depth == 0u));
    }
}

static void __mal_caller_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    mal_caller_t *c = (mal_caller_t *)eda;
    vsf_err_t err = VSF_ERR_NONE;

    switch (evt) {
    case VSF_EVT_INIT:
        switch (c->op) {
        case OP_INIT:  err = vk_mal_init(c->target); break;
        case OP_FINI:  err = vk_mal_fini(c->target); break;
        case OP_READ:  err = vk_mal_read(c->target, c->addr, c->size, c->buff); break;
        case OP_WRITE: err = vk_mal_write(c->target, c->addr, c->size, c->buff); break;
        case OP_ERASE: err = vk_mal_erase(c->target, c->addr, c->size); break;
        }
        if (err < 0) {
            c->result = (intptr_t)err;
            c->done = true;
        }
        break;
    case VSF_EVT_RETURN:
        c->result = (intptr_t)vsf_eda_get_return_value();
        c->done = true;
        break;
    }
}

static intptr_t __run_mal(mal_op_kind_t op, uint64_t addr, uint32_t size, uint8_t *buff)
{
    mal_caller_t caller;
    memset(&caller, 0, sizeof(caller));
    caller.eda.fn.evthandler = __mal_caller_evthandler;
    caller.target = &__g_cached_mal.use_as__vk_mal_t;
    caller.op = op;
    caller.addr = addr;
    caller.size = size;
    caller.buff = buff;
    VSF_ASSERT(vsf_eda_init(&caller.eda, vsf_prio_0) == VSF_ERR_NONE);
    __pump_kernel();
    VSF_ASSERT(caller.done);
    return caller.result;
}

static void __env_reset(uint32_t blksz)
{
    __g_irq_depth = 0u;
    __g_sched_depth = 0u;
    __g_free_evt_node = NULL;
    memset(__g_evt_nodes, 0, sizeof(__g_evt_nodes));
    for (uint32_t i = 0u; i < MAL_TEST_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__g_evt_nodes[i]);
    }
    __g_runnable = false;
    vsf_evtq_init(&__g_evtq);
    const vsf_kernel_cfg_t kcfg = { 1u, 1u };
    vsf_kernel_init(&kcfg);
    VSF_ASSERT(vsf_kernel_start() == VSF_ERR_NONE);
    __pump_kernel();

    __g_heap_allocs = 0u;
    __g_heap_frees = 0u;
    __g_heap_live = 0;
    __g_heap_fail_next = false;

    memset(&__g_host, 0, sizeof(__g_host));
    for (uint32_t i = 0u; i < MAL_TEST_CAP; i++) {
        __g_host.backing[i] = (uint8_t)(0xA0u + i);
    }
    __g_host.blksz = blksz;

    memset(&__g_host_mal, 0, sizeof(__g_host_mal));
    __g_host_mal.drv = &__mock_host_drv;
    __g_host_mal.size = MAL_TEST_CAP;

    memset(&__g_cached_mal, 0, sizeof(__g_cached_mal));
    __g_cached_mal.drv = &vk_cached_mal_drv;
    __g_cached_mal.size = MAL_TEST_CAP;
    __g_cached_mal.host_mal = &__g_host_mal;
}

static void __test_clean_fini_no_leak(vsf_test_ctx_t *runner)
{
    __env_reset(MAL_TEST_BLKSZ);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 1);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache != NULL);

    /* Clean fini (cache_valid == false) must free cache without leaking */
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_frees, 1u);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache == NULL);
    VSF_TEST_ASSERT_CTX(runner, !__g_cached_mal.cache_valid);

    /* OOM on init returns VSF_ERR_NOT_ENOUGH_RESOURCES with 0 live allocations */
    __env_reset(MAL_TEST_BLKSZ);
    __g_heap_fail_next = true;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NOT_ENOUGH_RESOURCES);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
}

static void __test_read_error_and_short_propagation(vsf_test_ctx_t *runner)
{
    uint8_t buf[24];
    uint8_t wdata[4] = { 0x11u, 0x22u, 0x33u, 0x44u };

    __env_reset(MAL_TEST_BLKSZ);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);

    /* 1. Uncached backend error propagates (< 0), not fake size */
    __g_host.fail_read_armed = true;
    __g_host.next_read_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 0u, 8u, buf), VSF_ERR_FAIL);

    /* 2. Uncached short read propagates actual byte count */
    __g_host.fail_read_armed = true;
    __g_host.next_read_ret = 3;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 0u, 8u, buf), 3);

    /* Populate cache at block [8, 16) with [8..12) modified */
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 8u, 4u, wdata), 4);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache_valid);

    /* 3. Cross-block read [4, 20): pre-cache short read stops early at 2 */
    __g_host.fail_read_armed = true;
    __g_host.read_ok_before_fail = 0u;
    __g_host.next_read_ret = 2;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 4u, 16u, buf), 2);

    /* 4. Cross-block read [4, 20): post-cache short read returns 4 + 8 + 1 = 13 */
    memset(buf, 0, sizeof(buf));
    __g_host.fail_read_armed = true;
    __g_host.read_ok_before_fail = 1u;
    __g_host.next_read_ret = 1;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 4u, 16u, buf), 13);
    VSF_TEST_ASSERT_EQ_CTX(runner, buf[4], 0x11u);
    VSF_TEST_ASSERT_EQ_CTX(runner, buf[11], (uint8_t)(0xA0u + 15u));
    VSF_TEST_ASSERT_EQ_CTX(runner, buf[12], (uint8_t)(0xA0u + 16u));

    /* 5. Cross-block read [4, 20): post-cache error returns negative error */
    __g_host.fail_read_armed = true;
    __g_host.read_ok_before_fail = 1u;
    __g_host.next_read_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 4u, 16u, buf), VSF_ERR_FAIL);

    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
}

static void __test_write_load_and_writeback_errors(vsf_test_ctx_t *runner)
{
    uint8_t wdata[8] = { 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u };
    uint8_t rbuf[8];

    __env_reset(MAL_TEST_BLKSZ);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);

    /* 1. Load-on-partial-write backend read error must keep cache_valid == false */
    __g_host.fail_read_armed = true;
    __g_host.next_read_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 1u, 2u, wdata), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, !__g_cached_mal.cache_valid);

    /* 2. Load-on-partial-write short read must return VSF_ERR_FAIL and keep cache_valid == false */
    __g_host.fail_read_armed = true;
    __g_host.next_read_ret = 4;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 1u, 2u, wdata), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, !__g_cached_mal.cache_valid);

    /* 3. Sequential write filling block: erase failure preserves dirty cache and skips write */
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 0u, 4u, wdata), 4);
    uint32_t writes_before = __g_host.write_calls;
    __g_host.fail_erase_armed = true;
    __g_host.next_erase_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 4u, 4u, wdata + 4u), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_host.write_calls, writes_before);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache_valid);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 0u, 8u, rbuf), 8);
    VSF_TEST_ASSERT_EQ_CTX(runner, memcmp(rbuf, wdata, 8u), 0);

    /* 4. Eviction writeback short write returns VSF_ERR_FAIL instead of claiming success */
    __g_host.fail_write_armed = true;
    __g_host.next_write_ret = 4;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 16u, 4u, wdata), VSF_ERR_FAIL);

    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
}

static void __test_erase_failure_coherence(vsf_test_ctx_t *runner)
{
    uint8_t wdata[4] = { 0x5Au, 0x5Bu, 0x5Cu, 0x5Du };
    uint8_t rbuf[8];

    __env_reset(MAL_TEST_BLKSZ);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 8u, 4u, wdata), 4);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache_valid);

    /* 1. Failed erase must NOT invalidate cache; read must still return dirty cached bytes */
    __g_host.fail_erase_armed = true;
    __g_host.next_erase_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_ERASE, 8u, 8u, NULL), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache_valid);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 8u, 8u, rbuf), 8);
    VSF_TEST_ASSERT_EQ_CTX(runner, memcmp(rbuf, wdata, 4u), 0);

    /* 2. Non-overlapping erase succeeds and preserves cached block [8, 16) */
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_ERASE, 0u, 8u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache_valid);

    /* 3. Multi-block erase [0, 16) overlaps cached block [8, 16) and invalidates AFTER success */
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_ERASE, 0u, 16u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_CTX(runner, !__g_cached_mal.cache_valid);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_READ, 8u, 8u, rbuf), 8);
    VSF_TEST_ASSERT_EQ_CTX(runner, rbuf[0], 0xFFu);

    /* 4. size == 0 (erase all) invalidates cached block after backend erase succeeds */
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 16u, 4u, wdata), 4);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache_valid);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_ERASE, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_CTX(runner, !__g_cached_mal.cache_valid);

    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
}

static void __test_fini_flush_errors_and_passthrough(vsf_test_ctx_t *runner)
{
    uint8_t wdata[4] = { 0xDEu, 0xADu, 0xBEu, 0xEFu };

    /* 1. fini dirty cache: erase error frees cache and returns error without writing */
    __env_reset(MAL_TEST_BLKSZ);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 0u, 4u, wdata), 4);
    __g_host.fail_erase_armed = true;
    __g_host.next_erase_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_host.write_calls, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache == NULL);

    /* 2. fini dirty cache: short write frees cache and returns VSF_ERR_FAIL */
    __env_reset(MAL_TEST_BLKSZ);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 0u, 4u, wdata), 4);
    __g_host.fail_write_armed = true;
    __g_host.next_write_ret = 4;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache == NULL);

    /* 3. Pass-through mode (blksz == 0 -> cache == NULL) propagates write error/short */
    __env_reset(0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_INIT, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_CTX(runner, __g_cached_mal.cache == NULL);
    __g_host.fail_write_armed = true;
    __g_host.next_write_ret = 2;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 0u, 4u, wdata), 2);
    __g_host.fail_write_armed = true;
    __g_host.next_write_ret = VSF_ERR_FAIL;
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_WRITE, 0u, 4u, wdata), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, __run_mal(OP_FINI, 0u, 0u, NULL), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(runner, __g_heap_live, 0);
}

static void __vsf_test_cached_mal_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u: __test_clean_fini_no_leak(runner); break;
    case 1u: __test_read_error_and_short_propagation(runner); break;
    case 2u: __test_write_load_and_writeback_errors(runner); break;
    case 3u: __test_erase_failure_coherence(runner); break;
    case 4u: __test_fini_flush_errors_and_passthrough(runner); break;
    default: VSF_TEST_SKIP_CTX(runner, "invalid_case"); break;
    }
}

const vsf_test_suite_t vsf_test_cached_mal_unit = {
    .name       = "cached_mal_unit",
    .tags       = "unit,component,mal",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 5u,
    .run_fn     = __vsf_test_cached_mal_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_cached_mal_unit);
