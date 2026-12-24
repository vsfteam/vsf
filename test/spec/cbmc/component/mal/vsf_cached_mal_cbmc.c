/* @cbmc-json {"name": "vsf_cached_mal", "group": "component", "sources": [], "flags": ["-std=gnu11"], "unwind": 4, "cfg": "mal", "lower_plooc": true, "mutants": [{"name": "revert_clean_fini_free", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "find": "        } else {\n            if (pthis->cache != NULL) {\n                vsf_heap_free(pthis->cache);\n                pthis->cache = NULL;\n            }\n            pthis->cache_valid = false;\n            vsf_eda_return(VSF_ERR_NONE);\n        }", "replace": "        } else {\n            vsf_eda_return(VSF_ERR_NONE);\n        }"}, {"name": "revert_read_mask_backend", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "find": "            int32_t result = (int32_t)vsf_eda_get_return_value();\n            if (result < 0) {\n                vsf_eda_return(result);\n                break;\n            }\n            uint32_t done = vsf_min((uint32_t)result, vsf_local.req_size);\n            vsf_local.rsize += done;\n            if ((done < vsf_local.req_size) || !pthis->cache_valid || (0 == cur_size)) {\n                vsf_eda_return(vsf_local.rsize);\n                break;\n            }", "replace": "            if (!pthis->cache_valid || (0 == cur_size)) {\n                vsf_eda_return(vsf_local.size);\n                break;\n            }"}, {"name": "revert_write_load_valid_early", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "find": "            uint64_t aligned_addr = cur_addr & ~((uint64_t)pthis->cache_size - 1);\n            pthis->cache_pos = cur_addr - aligned_addr;\n            pthis->cache_addr = aligned_addr;\n            vsf_local.is_loading = true;", "replace": "            uint64_t aligned_addr = cur_addr & ~((uint64_t)pthis->cache_size - 1);\n            pthis->cache_valid = true;\n            pthis->cache_pos = cur_addr - aligned_addr;\n            pthis->cache_addr = aligned_addr;\n            vsf_local.is_loading = true;"}, {"name": "revert_write_erase_err_drop_cache", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "find": "            if (result < 0) {\n                vsf_local.is_sync_erasing = false;\n                vsf_local.is_loading = false;\n                vsf_eda_return(result);\n                break;\n            }", "replace": "            (void)result;"}, {"name": "revert_erase_early_invalidate", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "find": "    case VSF_EVT_INIT: {\n            vsf_err_t err = vk_mal_erase(pthis->host_mal, vsf_local.addr, vsf_local.size);\n            if (err < 0) {\n                vsf_eda_return(err);\n            }\n        }\n        break;\n    case VSF_EVT_RETURN: {\n            vsf_err_t err = (vsf_err_t)vsf_eda_get_return_value();\n            if ((VSF_ERR_NONE == err) && pthis->cache_valid && (pthis->cache != NULL)) {\n                if (    (vsf_local.addr < pthis->cache_addr + pthis->cache_size)\n                    &&  (   (0 == vsf_local.size)\n                        ||  (vsf_local.addr >= pthis->cache_addr)\n                        ||  (pthis->cache_addr - vsf_local.addr < vsf_local.size))) {\n                    pthis->cache_valid = false;\n                }\n            }\n            vsf_eda_return(err);\n        }", "replace": "    case VSF_EVT_INIT:\n        if (pthis->cache_valid && (vsf_local.addr == pthis->cache_addr) && (pthis->cache != NULL)) {\n            pthis->cache_valid = false;\n        }\n        vk_mal_erase(pthis->host_mal, vsf_local.addr, vsf_local.size);\n        break;\n    case VSF_EVT_RETURN:\n        vsf_eda_return(vsf_eda_get_return_value());"}]} */
/* Direct-link CBMC proof for real VSF component/mal/driver/cached_mal/vsf_cached_mal.c:
 * 1. Clean fini and error-path fini always free cache (alloc_live == 0, cache == NULL).
 * 2. Read path propagates backend negative errors and short reads (including cross-block).
 * 3. Write path preserves valid dirty cache on erase error, keeps cache_valid == false
 *    when block load fails or short-reads, and rejects short writebacks.
 * 4. Erase path invalidates cache_valid ONLY AFTER backend erase succeeds on an
 *    overlapping range (including size == 0 erase-all). */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_MAL_CLASS_INHERIT__
#define __VSF_CACHED_MAL_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "component/mal/vsf_mal.h"
#include "component/mal/driver/cached_mal/vsf_cached_mal.h"

static vk_cached_mal_t *__g_cbmc_pthis = NULL;

#undef __implement_vsf_peda1
#define __implement_vsf_peda1(__name)                                           \
    void vsf_peda_func(__name)(struct vsf_peda_local(__name) *vsf_plocal,       \
                               vsf_evt_t evt)                                   \
    {                                                                           \
        vsf_peda_param(__name) *vsf_pthis =                                     \
            (vsf_peda_param(__name) *)&__g_cbmc_pthis->use_as__vk_mal_t;        \
        VSF_UNUSED_PARAM(vsf_pthis);                                            \
        VSF_KERNEL_ASSERT(NULL != vsf_pthis || NULL != vsf_plocal);

#include "component/mal/driver/cached_mal/vsf_cached_mal.c"

_Static_assert(sizeof(struct vsf_peda_local(__vk_cached_mal_fini)) <=
               ((sizeof(vsf_peda_arg(vk_mal_fini)) + 7u) & ~7u) + 4u,
               "fini_local_size must cover __vk_cached_mal_fini locals");
_Static_assert(sizeof(struct vsf_peda_local(__vk_cached_mal_read)) <=
               ((sizeof(vsf_peda_arg(vk_mal_read)) + 7u) & ~7u) + 8u,
               "read_local_size must cover __vk_cached_mal_read locals");
_Static_assert(sizeof(struct vsf_peda_local(__vk_cached_mal_write)) <=
               ((sizeof(vsf_peda_arg(vk_mal_write)) + 7u) & ~7u) + 8u,
               "write_local_size must cover __vk_cached_mal_write locals");

#define CBMC_CAP    12u
#define CBMC_BLKSZ  4u

static uint8_t      __g_cache_mem[CBMC_BLKSZ];
static uint32_t     __g_alloc_live = 0u;
static bool         __g_heap_fail = false;

static bool         __g_returned = false;
static intptr_t     __g_ret_val = 0;
static intptr_t     __g_child_ret = 0;

static uint32_t     __g_blksz_ret = CBMC_BLKSZ;
static uint32_t     __g_read_cnt = 0u;
static uint32_t     __g_write_cnt = 0u;
static uint32_t     __g_erase_cnt = 0u;
static uint64_t     __g_last_read_addr = 0u;
static uint32_t     __g_last_read_size = 0u;
static uint64_t     __g_last_write_addr = 0u;
static uint32_t     __g_last_write_size = 0u;
static uint64_t     __g_last_erase_addr = 0u;
static uint32_t     __g_last_erase_size = 0u;
static vsf_err_t    __g_next_read_call_err = VSF_ERR_NONE;
static vsf_err_t    __g_next_write_call_err = VSF_ERR_NONE;
static vsf_err_t    __g_next_erase_call_err = VSF_ERR_NONE;

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static int32_t __nondet_i32(void)
{
    int32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __nondet_bool(void)
{
    bool v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __env_reset(vk_cached_mal_t *cmal, vk_mal_t *host, uint32_t blksz)
{
    memset(cmal, 0, sizeof(*cmal));
    memset(host, 0, sizeof(*host));
    host->size = CBMC_CAP;
    cmal->drv = &vk_cached_mal_drv;
    cmal->size = CBMC_CAP;
    cmal->host_mal = host;
    __g_cbmc_pthis = cmal;

    __g_alloc_live = 0u;
    __g_heap_fail = false;
    __g_returned = false;
    __g_ret_val = 0;
    __g_child_ret = 0;
    __g_blksz_ret = blksz;
    __g_read_cnt = 0u;
    __g_write_cnt = 0u;
    __g_erase_cnt = 0u;
    __g_next_read_call_err = VSF_ERR_NONE;
    __g_next_write_call_err = VSF_ERR_NONE;
    __g_next_erase_call_err = VSF_ERR_NONE;
}

void *vsf_heap_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size == CBMC_BLKSZ, "cache allocation uses blksz");
    if (__g_heap_fail) {
        return NULL;
    }
    __g_alloc_live++;
    return __g_cache_mem;
}

void vsf_heap_free(void *ptr)
{
    __CPROVER_assert(ptr == __g_cache_mem, "free receives allocated cache pointer");
    __CPROVER_assert(__g_alloc_live > 0u, "no double free on cache");
    __g_alloc_live--;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    __g_returned = true;
    __g_ret_val = (intptr_t)return_value;
    return true;
}

uintptr_t vsf_eda_get_return_value(void)
{
    return (uintptr_t)__g_child_ret;
}

uint_fast32_t vk_mal_blksz(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op)
{
    (void)pthis;
    (void)addr;
    (void)size;
    (void)op;
    return __g_blksz_ret;
}

bool vk_mal_prepare_buffer(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op, vsf_mem_t *mem)
{
    (void)pthis;
    (void)addr;
    (void)size;
    (void)op;
    mem->buffer = NULL;
    mem->size = 0u;
    return false;
}

vsf_err_t vk_mal_read(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, uint8_t *buff)
{
    (void)pthis;
    (void)buff;
    __g_read_cnt++;
    __g_last_read_addr = addr;
    __g_last_read_size = size;
    return __g_next_read_call_err;
}

vsf_err_t vk_mal_write(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, uint8_t *buff)
{
    (void)pthis;
    (void)buff;
    __g_write_cnt++;
    __g_last_write_addr = addr;
    __g_last_write_size = size;
    return __g_next_write_call_err;
}

vsf_err_t vk_mal_erase(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size)
{
    (void)pthis;
    __g_erase_cnt++;
    __g_last_erase_addr = addr;
    __g_last_erase_size = size;
    return __g_next_erase_call_err;
}

static void __init_mal(vk_cached_mal_t *cmal, vk_mal_t *host, uint32_t blksz)
{
    __env_reset(cmal, host, blksz);
    struct vsf_peda_local(__vk_cached_mal_init) l;
    memset(&l, 0, sizeof(l));
    vsf_peda_func(__vk_cached_mal_init)(&l, VSF_EVT_INIT);
    __CPROVER_assert(__g_returned && (__g_ret_val == VSF_ERR_NONE), "init succeeds");
}

static void __verify_fini_lifecycle(void)
{
    vk_cached_mal_t cmal;
    vk_mal_t host;

    /* 1. Clean fini releases cache without leaking */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    __CPROVER_assert(__g_alloc_live == 1u, "init allocates 1 cache block");
    {
        struct vsf_peda_local(__vk_cached_mal_fini) l;
        memset(&l, 0, sizeof(l));
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_fini)(&l, VSF_EVT_INIT);
        __CPROVER_assert(__g_returned && (__g_ret_val == VSF_ERR_NONE), "clean fini returns VSF_ERR_NONE");
        __CPROVER_assert(__g_alloc_live == 0u, "clean fini frees cache block");
        __CPROVER_assert(cmal.cache == NULL, "clean fini clears cache ptr");
    }

    /* 2. Dirty fini with symbolic erase/write errors frees cache and reports error */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    cmal.cache_valid = true;
    cmal.cache_addr = 0u;
    cmal.cache_pos = 2u;
    {
        struct vsf_peda_local(__vk_cached_mal_fini) l;
        memset(&l, 0, sizeof(l));
        bool erase_fail = __nondet_bool();
        bool write_fail = __nondet_bool();
        bool write_short = __nondet_bool();
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_fini)(&l, VSF_EVT_INIT);
        __CPROVER_assert(!__g_returned && (__g_erase_cnt == 1u), "dirty fini starts erase");

        __g_child_ret = erase_fail ? VSF_ERR_FAIL : VSF_ERR_NONE;
        vsf_peda_func(__vk_cached_mal_fini)(&l, VSF_EVT_RETURN);
        if (erase_fail) {
            __CPROVER_assert(__g_returned && (__g_ret_val < 0), "fini erase fail returns < 0");
            __CPROVER_assert(__g_write_cnt == 0u, "fini erase fail skips write");
            __CPROVER_assert(__g_alloc_live == 0u && cmal.cache == NULL, "fini erase fail frees cache");
        } else {
            __CPROVER_assert(!__g_returned && (__g_write_cnt == 1u), "fini erase ok starts write");
            __g_child_ret = write_fail ? VSF_ERR_FAIL : (write_short ? (intptr_t)(CBMC_BLKSZ - 1u) : (intptr_t)CBMC_BLKSZ);
            vsf_peda_func(__vk_cached_mal_fini)(&l, VSF_EVT_RETURN);
            __CPROVER_assert(__g_returned, "fini write completion returns");
            __CPROVER_assert(__g_alloc_live == 0u && cmal.cache == NULL && !cmal.cache_valid,
                             "dirty fini frees cache and clears valid");
            if (write_fail || write_short) {
                __CPROVER_assert(__g_ret_val < 0, "fini write failure/short returns < 0");
            } else {
                __CPROVER_assert(__g_ret_val == VSF_ERR_NONE, "fini write ok returns VSF_ERR_NONE");
            }
        }
    }
}

static void __verify_read_propagation(void)
{
    vk_cached_mal_t cmal;
    vk_mal_t host;
    uint8_t buf[CBMC_CAP];

    /* 1. Uncached read propagates backend error and short read */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    {
        uint32_t sz = __nondet_u32();
        __CPROVER_assume((sz >= 1u) && (sz <= CBMC_CAP));
        struct vsf_peda_local(__vk_cached_mal_read) l;
        memset(&l, 0, sizeof(l));
        l.addr = 0u;
        l.size = sz;
        l.buff = buf;
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_read)(&l, VSF_EVT_INIT);
        __CPROVER_assert(!__g_returned && (__g_read_cnt == 1u), "uncached read invokes backend");

        int32_t bret = __nondet_i32();
        __CPROVER_assume((bret == VSF_ERR_FAIL) || ((bret >= 0) && ((uint32_t)bret <= sz)));
        __g_child_ret = bret;
        vsf_peda_func(__vk_cached_mal_read)(&l, VSF_EVT_RETURN);
        __CPROVER_assert(__g_returned, "uncached read finishes");
        __CPROVER_assert(__g_ret_val == (intptr_t)bret, "uncached read propagates exact result");
    }

    /* 2. Cross-block read [0, 12) around cached [4, 8): short pre-read stops; short post-read sums */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    cmal.cache_valid = true;
    cmal.cache_addr = 4u;
    cmal.cache_pos = 2u;
    {
        struct vsf_peda_local(__vk_cached_mal_read) l;
        memset(&l, 0, sizeof(l));
        l.addr = 0u;
        l.size = CBMC_CAP;
        l.buff = buf;
        bool pre_short = __nondet_bool();
        bool post_err = __nondet_bool();
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_read)(&l, VSF_EVT_INIT);
        __CPROVER_assert(!__g_returned && (__g_last_read_addr == 0u) && (__g_last_read_size == 4u),
                         "cross read fetches pre-cache slice first");

        if (pre_short) {
            __g_child_ret = 2;
            vsf_peda_func(__vk_cached_mal_read)(&l, VSF_EVT_RETURN);
            __CPROVER_assert(__g_returned && (__g_ret_val == 2), "pre-cache short read stops early");
        } else {
            __g_child_ret = 4;
            vsf_peda_func(__vk_cached_mal_read)(&l, VSF_EVT_RETURN);
            __CPROVER_assert(!__g_returned && (__g_last_read_addr == 8u) && (__g_last_read_size == 4u),
                             "cross read copies cache and fetches post-cache slice");
            __g_child_ret = post_err ? VSF_ERR_FAIL : 1;
            vsf_peda_func(__vk_cached_mal_read)(&l, VSF_EVT_RETURN);
            __CPROVER_assert(__g_returned, "cross read completes after post-cache");
            if (post_err) {
                __CPROVER_assert(__g_ret_val < 0, "post-cache error propagates < 0");
            } else {
                __CPROVER_assert(__g_ret_val == 9, "post-cache short read returns 4+4+1");
            }
        }
    }
}

static void __verify_write_and_erase_coherence(void)
{
    vk_cached_mal_t cmal;
    vk_mal_t host;
    uint8_t wbuf[CBMC_BLKSZ] = { 1u, 2u, 3u, 4u };

    /* 1. Write load error/short must NOT set cache_valid = true */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    {
        struct vsf_peda_local(__vk_cached_mal_write) l;
        memset(&l, 0, sizeof(l));
        l.addr = 1u;
        l.size = 2u;
        l.buff = wbuf;
        bool load_err = __nondet_bool();
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_write)(&l, VSF_EVT_INIT);
        __CPROVER_assert(!__g_returned && !cmal.cache_valid && (__g_read_cnt == 1u),
                         "load-on-write keeps cache_valid false while reading");
        __g_child_ret = load_err ? VSF_ERR_FAIL : (intptr_t)(CBMC_BLKSZ - 1u);
        vsf_peda_func(__vk_cached_mal_write)(&l, VSF_EVT_RETURN);
        __CPROVER_assert(__g_returned && (__g_ret_val < 0) && !cmal.cache_valid,
                         "load error or short read fails without marking cache_valid");
    }

    /* 2. Sync erase error preserves cache_valid and does NOT call vk_mal_write */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    cmal.cache_valid = true;
    cmal.cache_addr = 0u;
    cmal.cache_pos = 2u;
    {
        struct vsf_peda_local(__vk_cached_mal_write) l;
        memset(&l, 0, sizeof(l));
        l.addr = 2u;
        l.size = 2u;
        l.buff = wbuf;
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_write)(&l, VSF_EVT_INIT);
        __CPROVER_assert(!__g_returned && (__g_erase_cnt == 1u), "full block triggers erase");
        __g_child_ret = VSF_ERR_FAIL;
        vsf_peda_func(__vk_cached_mal_write)(&l, VSF_EVT_RETURN);
        __CPROVER_assert(__g_returned && (__g_ret_val < 0), "erase failure returns < 0");
        __CPROVER_assert(__g_write_cnt == 0u, "erase failure skips write");
        __CPROVER_assert(cmal.cache_valid, "erase failure preserves dirty cache");
    }

    /* 3. Erase path: invalidates ONLY AFTER backend erase succeeds on overlapping range */
    __init_mal(&cmal, &host, CBMC_BLKSZ);
    cmal.cache_valid = true;
    cmal.cache_addr = 4u;
    cmal.cache_pos = 2u;
    {
        uint32_t e_addr = __nondet_u32();
        uint32_t e_size = __nondet_u32();
        __CPROVER_assume((e_addr == 0u) || (e_addr == 4u) || (e_addr == 8u));
        __CPROVER_assume((e_size == 0u) || (e_size == 4u) || (e_size == 8u));
        __CPROVER_assume((e_size == 0u) || (e_addr + e_size <= CBMC_CAP));

        struct vsf_peda_local(__vk_cached_mal_erase) l;
        memset(&l, 0, sizeof(l));
        l.addr = e_addr;
        l.size = e_size;
        bool erase_ok = __nondet_bool();
        __g_returned = false;
        vsf_peda_func(__vk_cached_mal_erase)(&l, VSF_EVT_INIT);
        __CPROVER_assert(!__g_returned && cmal.cache_valid,
                         "erase never drops cache_valid before backend completes");

        __g_child_ret = erase_ok ? VSF_ERR_NONE : VSF_ERR_FAIL;
        vsf_peda_func(__vk_cached_mal_erase)(&l, VSF_EVT_RETURN);
        __CPROVER_assert(__g_returned, "erase returns");
        uint32_t eff_sz = (e_size == 0u) ? (CBMC_CAP - e_addr) : e_size;
        bool overlaps = (e_addr < 8u) && (e_addr + eff_sz > 4u);
        if (!erase_ok) {
            __CPROVER_assert(cmal.cache_valid && (__g_ret_val < 0),
                             "failed erase keeps valid cache");
        } else {
            __CPROVER_assert(cmal.cache_valid == !overlaps,
                             "succeeded erase invalidates iff range overlaps cached block");
        }
    }
}

int main(void)
{
    __verify_fini_lifecycle();
    __verify_read_propagation();
    __verify_write_and_erase_coherence();
    return 0;
}
