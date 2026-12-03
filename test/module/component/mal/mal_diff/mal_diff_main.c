#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_MAL_CLASS_INHERIT__
#define __VSF_CACHED_MAL_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "component/mal/vsf_mal.h"

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_err_t vsf_kernel_start(void);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);

extern void mal_diff_assert_arm(bool enable);
extern jmp_buf *mal_diff_assert_jmpbuf(void);
extern const char *mal_diff_assert_last_file(void);
extern int mal_diff_assert_last_line(void);
extern void mal_diff_frame_pool_reset(void);
extern int mal_diff_frame_pool_in_use(void);
extern void mal_diff_heap_reset(void);
extern int mal_diff_heap_live(void);
extern int mal_diff_heap_alloc_total(void);
extern int mal_diff_heap_free_total(void);
extern void mal_diff_heap_set_fail_next(bool fail);

#define DIFF_QUEUE_NUM      2
#define DIFF_NODE_POOL_SIZE 64
#define MAL_TEST_SIZE       64
#define MAL_TEST_BLKSZ      16

static vsf_evtq_t diff_evtqs[DIFF_QUEUE_NUM];
static vsf_evt_node_t diff_node_pool[DIFF_NODE_POOL_SIZE];
static vsf_evt_node_t *diff_node_free;
static bool diff_swi_pending[DIFF_QUEUE_NUM];

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < DIFF_QUEUE_NUM)) {
        return &diff_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - diff_evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *this_ptr, vsf_prio_t priority)
{
    (void)this_ptr;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *this_ptr)
{
    int idx = (int)(this_ptr - diff_evtqs);
    if ((idx >= 0) && (idx < DIFF_QUEUE_NUM)) {
        diff_swi_pending[idx] = true;
    }
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = diff_node_free;
    if (node != NULL) {
        diff_node_free = (vsf_evt_node_t *)node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = (vsf_slist_node_t *)diff_node_free;
    diff_node_free = node;
}

static void diff_os_reset(void)
{
    memset(diff_evtqs, 0, sizeof(diff_evtqs));
    memset(diff_node_pool, 0, sizeof(diff_node_pool));
    diff_node_free = NULL;
    for (int i = 0; i < DIFF_NODE_POOL_SIZE; i++) {
        __vsf_os_free_evt_node(&diff_node_pool[i]);
    }
    memset(diff_swi_pending, 0, sizeof(diff_swi_pending));
    for (int i = 0; i < DIFF_QUEUE_NUM; i++) {
        vsf_evtq_init(&diff_evtqs[i]);
    }
    vsf_kernel_cfg_t cfg = {
        .highest_prio = vsf_prio_1,
        .systimer_arch_prio = vsf_arch_prio_0,
    };
    vsf_kernel_init(&cfg);
    vsf_kernel_start();
    mal_diff_frame_pool_reset();
    mal_diff_assert_arm(false);
}

static int diff_pump_all(void)
{
    int rounds = 0;
    while (diff_swi_pending[0] && (rounds < 512)) {
        diff_swi_pending[0] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&diff_evtqs[0]);
        vsf_evtq_poll(&diff_evtqs[0]);
        __vsf_set_cur_evtq(old);
        rounds++;
    }
    return rounds;
}

typedef enum {
    RUNNER_OP_INIT,
    RUNNER_OP_FINI,
    RUNNER_OP_READ,
    RUNNER_OP_WRITE,
    RUNNER_OP_ERASE,
} runner_op_t;

typedef struct {
    vsf_eda_t eda;
    vk_mal_t *mal;
    runner_op_t op;
    uint64_t addr;
    uint32_t size;
    uint8_t *buff;
    bool done;
    vsf_err_t call_err;
    intptr_t ret_val;
} mal_runner_t;

static void mal_runner_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    mal_runner_t *r = (mal_runner_t *)eda;
    switch (evt) {
    case VSF_EVT_INIT:
        switch (r->op) {
        case RUNNER_OP_INIT:
            r->call_err = vk_mal_init(r->mal);
            break;
        case RUNNER_OP_FINI:
            r->call_err = vk_mal_fini(r->mal);
            break;
        case RUNNER_OP_READ:
            r->call_err = vk_mal_read(r->mal, r->addr, r->size, r->buff);
            break;
        case RUNNER_OP_WRITE:
            r->call_err = vk_mal_write(r->mal, r->addr, r->size, r->buff);
            break;
        case RUNNER_OP_ERASE:
            r->call_err = vk_mal_erase(r->mal, r->addr, r->size);
            break;
        }
        if (r->call_err != VSF_ERR_NONE) {
            r->ret_val = r->call_err;
            r->done = true;
        }
        break;
    case VSF_EVT_RETURN:
        r->ret_val = (intptr_t)vsf_eda_get_return_value();
        r->done = true;
        break;
    }
}

static bool run_mal_op(vk_mal_t *mal, runner_op_t op, uint64_t addr, uint32_t size,
                       uint8_t *buff, vsf_err_t *call_err, intptr_t *ret_val)
{
    mal_runner_t r;
    memset(&r, 0, sizeof(r));
    r.mal = mal;
    r.op = op;
    r.addr = addr;
    r.size = size;
    r.buff = buff;
    r.eda.fn.evthandler = mal_runner_evthandler;
    vsf_err_t err = vsf_eda_init(&r.eda, vsf_prio_0);
    if (err != VSF_ERR_NONE) {
        return false;
    }
    diff_pump_all();
    if (call_err) {
        *call_err = r.call_err;
    }
    if (ret_val) {
        *ret_val = r.ret_val;
    }
    return r.done;
}

static bool run_mal_op_expect_assert(vk_mal_t *mal, runner_op_t op, uint64_t addr,
                                     uint32_t size, uint8_t *buff)
{
    mal_diff_assert_arm(true);
    if (setjmp(*mal_diff_assert_jmpbuf()) == 0) {
        run_mal_op(mal, op, addr, size, buff, NULL, NULL);
        mal_diff_assert_arm(false);
        return false;
    }
    mal_diff_assert_arm(false);
    diff_os_reset();
    return true;
}

static uint_fast32_t fail_mal_blksz(vk_mal_t *mal, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op)
{
    (void)mal;
    (void)addr;
    (void)size;
    (void)op;
    return MAL_TEST_BLKSZ;
}

dcl_vsf_peda_methods(static, fail_mal_init)
dcl_vsf_peda_methods(static, fail_mal_fini)
dcl_vsf_peda_methods(static, fail_mal_read)
dcl_vsf_peda_methods(static, fail_mal_write)
dcl_vsf_peda_methods(static, fail_mal_erase)

__vsf_component_peda_ifs_entry(fail_mal_init, vk_mal_init)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(fail_mal_fini, vk_mal_fini)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(fail_mal_read, vk_mal_read)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_FAIL);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(fail_mal_write, vk_mal_write)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_FAIL);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(fail_mal_erase, vk_mal_erase)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_FAIL);
    vsf_peda_end();
}

static const vk_mal_drv_t fail_mal_drv = {
    .blksz = fail_mal_blksz,
    .init = (vsf_peda_evthandler_t)vsf_peda_func(fail_mal_init),
    .fini = (vsf_peda_evthandler_t)vsf_peda_func(fail_mal_fini),
    .read = (vsf_peda_evthandler_t)vsf_peda_func(fail_mal_read),
    .write = (vsf_peda_evthandler_t)vsf_peda_func(fail_mal_write),
    .erase = (vsf_peda_evthandler_t)vsf_peda_func(fail_mal_erase),
};

typedef enum {
    READ_MODE_FULL,
    READ_MODE_SHORT,
    READ_MODE_ERR,
    READ_MODE_SHORT_AT_ADDR,
} ctrl_read_mode_t;

typedef enum {
    WRITE_MODE_FULL,
    WRITE_MODE_SHORT,
    WRITE_MODE_ERR,
} ctrl_write_mode_t;

typedef struct {
    implement(vk_mal_t)
    uint8_t *buf;
    uint32_t blksz;
    ctrl_read_mode_t read_mode;
    ctrl_write_mode_t write_mode;
    uint32_t short_limit;
    uint32_t write_short_limit;
    uint64_t short_addr_min;
    vsf_err_t err_code;
    vsf_err_t write_err_code;
    vsf_err_t erase_err_code;
    bool erase_fail;
    uint32_t erase_calls;
    uint32_t write_calls;
} ctrl_mem_mal_t;

static uint_fast32_t ctrl_mem_mal_blksz(vk_mal_t *mal, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op)
{
    ctrl_mem_mal_t *p = (ctrl_mem_mal_t *)mal;
    (void)addr;
    (void)size;
    (void)op;
    return p->blksz;
}

dcl_vsf_peda_methods(static, ctrl_mem_mal_init)
dcl_vsf_peda_methods(static, ctrl_mem_mal_fini)
dcl_vsf_peda_methods(static, ctrl_mem_mal_read)
dcl_vsf_peda_methods(static, ctrl_mem_mal_write)
dcl_vsf_peda_methods(static, ctrl_mem_mal_erase)

__vsf_component_peda_ifs_entry(ctrl_mem_mal_init, vk_mal_init)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(ctrl_mem_mal_fini, vk_mal_fini)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(ctrl_mem_mal_read, vk_mal_read)
{
    vsf_peda_begin();
    ctrl_mem_mal_t *p = (ctrl_mem_mal_t *)&vsf_this;
    uint64_t addr = vsf_local.addr;
    uint32_t size = vsf_local.size;
    if (p->read_mode == READ_MODE_ERR) {
        vsf_eda_return(p->err_code);
    } else if (p->read_mode == READ_MODE_SHORT) {
        uint32_t n = vsf_min(size, p->short_limit);
        if (n > 0) {
            memcpy(vsf_local.buff, p->buf + addr, n);
        }
        vsf_eda_return((int32_t)n);
    } else if ((p->read_mode == READ_MODE_SHORT_AT_ADDR) && (addr >= p->short_addr_min)) {
        uint32_t n = vsf_min(size, p->short_limit);
        if (n > 0) {
            memcpy(vsf_local.buff, p->buf + addr, n);
        }
        vsf_eda_return((int32_t)n);
    } else {
        memcpy(vsf_local.buff, p->buf + addr, size);
        vsf_eda_return((int32_t)size);
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(ctrl_mem_mal_write, vk_mal_write)
{
    vsf_peda_begin();
    ctrl_mem_mal_t *p = (ctrl_mem_mal_t *)&vsf_this;
    p->write_calls++;
    if (p->write_mode == WRITE_MODE_ERR) {
        vsf_eda_return(p->write_err_code);
    } else if (p->write_mode == WRITE_MODE_SHORT) {
        uint32_t n = vsf_min(vsf_local.size, p->write_short_limit);
        if (n > 0) {
            memcpy(p->buf + vsf_local.addr, vsf_local.buff, n);
        }
        vsf_eda_return((int32_t)n);
    } else {
        memcpy(p->buf + vsf_local.addr, vsf_local.buff, vsf_local.size);
        vsf_eda_return((int32_t)vsf_local.size);
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(ctrl_mem_mal_erase, vk_mal_erase)
{
    vsf_peda_begin();
    ctrl_mem_mal_t *p = (ctrl_mem_mal_t *)&vsf_this;
    p->erase_calls++;
    if (p->erase_fail) {
        vsf_eda_return(p->erase_err_code);
    } else {
        uint32_t sz = vsf_local.size ? vsf_local.size : (uint32_t)(p->size - vsf_local.addr);
        memset(p->buf + vsf_local.addr, 0xFF, sz);
        vsf_eda_return(VSF_ERR_NONE);
    }
    vsf_peda_end();
}

static const vk_mal_drv_t ctrl_mem_mal_drv = {
    .blksz = ctrl_mem_mal_blksz,
    .init = (vsf_peda_evthandler_t)vsf_peda_func(ctrl_mem_mal_init),
    .fini = (vsf_peda_evthandler_t)vsf_peda_func(ctrl_mem_mal_fini),
    .read = (vsf_peda_evthandler_t)vsf_peda_func(ctrl_mem_mal_read),
    .write = (vsf_peda_evthandler_t)vsf_peda_func(ctrl_mem_mal_write),
    .erase = (vsf_peda_evthandler_t)vsf_peda_func(ctrl_mem_mal_erase),
};

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); \
        return 1; \
    } \
} while (0)

static int g_defects_confirmed = 0;

static void record_defect(const char *id, const char *detail)
{
    g_defects_confirmed++;
    printf("[CONFIRMED_DEFECT %s] %s\n", id, detail);
}

static int test_mem_mal_basic_and_bounds(void)
{
    diff_os_reset();
    uint8_t backing[MAL_TEST_SIZE];
    uint8_t ref[MAL_TEST_SIZE];
    uint8_t io[MAL_TEST_SIZE];
    memset(backing, 0x33, sizeof(backing));
    memset(ref, 0x33, sizeof(ref));

    vk_mem_mal_t mem_mal;
    memset(&mem_mal, 0, sizeof(mem_mal));
    mem_mal.drv = &vk_mem_mal_drv;
    mem_mal.mem.buffer = backing;
    mem_mal.mem.size = MAL_TEST_SIZE;
    mem_mal.blksz = MAL_TEST_BLKSZ;

    intptr_t ret = -1;
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "mem_mal init done");
    CHECK(ret == VSF_ERR_NONE, "mem_mal init ok");
    CHECK(mem_mal.size == MAL_TEST_SIZE, "mem_mal size set");
    CHECK(vk_mal_blksz(&mem_mal.use_as__vk_mal_t, 0, 0, VSF_MAL_OP_READ) == MAL_TEST_BLKSZ, "mem_mal blksz");

    for (int i = 0; i < 20; i++) {
        io[i] = (uint8_t)(0xA0 + i);
    }
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_WRITE, 5, 20, io, NULL, &ret), "mem_mal write done");
    CHECK(ret == 20, "mem_mal write ret");
    memcpy(ref + 5, io, 20);

    memset(io, 0, sizeof(io));
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_READ, 0, MAL_TEST_SIZE, io, NULL, &ret), "mem_mal read done");
    CHECK(ret == MAL_TEST_SIZE, "mem_mal read ret");
    CHECK(memcmp(io, ref, MAL_TEST_SIZE) == 0, "mem_mal read matches ref");

    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_ERASE, 16, 16, NULL, NULL, &ret), "mem_mal erase range");
    CHECK(ret == VSF_ERR_NONE, "mem_mal erase range ret");
    memset(ref + 16, 0xFF, 16);
    CHECK(memcmp(backing, ref, MAL_TEST_SIZE) == 0, "mem_mal erase range matches ref");

    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_ERASE, 0, 0, NULL, NULL, &ret), "mem_mal erase all");
    CHECK(ret == VSF_ERR_NONE, "mem_mal erase all ret");
    memset(ref, 0xFF, MAL_TEST_SIZE);
    CHECK(memcmp(backing, ref, MAL_TEST_SIZE) == 0, "mem_mal erase all matches ref");

    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 0, io, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal read size=0 rejected");
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_WRITE, 0, 0, io, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal write size=0 rejected");
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_READ, MAL_TEST_SIZE, 1, io, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal read oob rejected");
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_WRITE, MAL_TEST_SIZE - 4, 8, io, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal write oob rejected");
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_ERASE, MAL_TEST_SIZE + 1, 1, NULL, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal erase oob rejected");

    vsf_mem_t prep;
    bool prep_ok = vk_mal_prepare_buffer(&mem_mal.use_as__vk_mal_t, MAL_TEST_SIZE + 32, 16, VSF_MAL_OP_READ, &prep);
    CHECK(!prep_ok, "mem_mal buffer oob rejected");
    prep_ok = vk_mal_prepare_buffer(&mem_mal.use_as__vk_mal_t, UINT64_MAX - 3ULL, 8, VSF_MAL_OP_READ, &prep);
    CHECK(!prep_ok, "mem_mal buffer wraparound rejected");

    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_READ, UINT64_MAX - 3ULL, 8, io, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal read wraparound rejected");
    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_WRITE, UINT64_MAX - 3ULL, 8, io, NULL, &ret) && (ret == VSF_ERR_INVALID_PARAMETER), "mem_mal write wraparound rejected");

    CHECK(run_mal_op(&mem_mal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "mem_mal fini done");
    CHECK(ret == VSF_ERR_NONE, "mem_mal fini ok");
    CHECK(mal_diff_frame_pool_in_use() == 0, "no leaked eda frames");
    return 0;
}

static int test_cached_mal_defects(void)
{
    diff_os_reset();
    mal_diff_heap_reset();

    uint8_t backing[MAL_TEST_SIZE];
    uint8_t io[MAL_TEST_SIZE];
    memset(backing, 0x11, sizeof(backing));

    vk_mem_mal_t host;
    memset(&host, 0, sizeof(host));
    host.drv = &vk_mem_mal_drv;
    host.mem.buffer = backing;
    host.mem.size = MAL_TEST_SIZE;
    host.blksz = MAL_TEST_BLKSZ;

    vk_cached_mal_t cmal;
    memset(&cmal, 0, sizeof(cmal));
    cmal.drv = &vk_cached_mal_drv;
    cmal.host_mal = &host.use_as__vk_mal_t;

    intptr_t ret = -1;
    CHECK(run_mal_op(&host.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "host init");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "cmal init");
    CHECK(ret == VSF_ERR_NONE, "cmal init ok");
    CHECK(mal_diff_heap_live() == 1, "cmal allocated cache");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "cmal clean fini");
    CHECK(ret == VSF_ERR_NONE, "cmal clean fini ret");
    if (mal_diff_heap_live() == 1 && cmal.cache != NULL) {
        record_defect("C1a", "vsf_cached_mal.c:117-122 __vk_cached_mal_fini leaks pthis->cache when !cache_valid");
        vsf_heap_free(cmal.cache);
        cmal.cache = NULL;
    }

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "cmal re-init");
    uint8_t pat[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 18, 4, pat, NULL, &ret), "cmal partial write block 1");
    CHECK(ret == 4, "cmal partial write ret");
    CHECK(cmal.cache_valid && cmal.cache_addr == 16, "cmal cached block 1");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_ERASE, 0, 0, NULL, NULL, &ret), "cmal erase-all");
    memset(io, 0, sizeof(io));
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 18, 4, io, NULL, &ret), "cmal read after erase-all");
    if (io[0] == 0xAA && io[1] == 0xBB && cmal.cache_valid) {
        record_defect("C4", "vsf_cached_mal.c:279 __vk_cached_mal_erase only checks addr==cache_addr; erase(0,0) leaves stale cache_valid=true and returns pre-erase data");
    }

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "cmal dirty fini");
    if (ret == (intptr_t)MAL_TEST_BLKSZ) {
        record_defect("C7", "vsf_cached_mal.c:127,133 __vk_cached_mal_fini returns vk_mal_write byte count (16) instead of VSF_ERR_NONE (0)");
    }
    if (cmal.cache == NULL && cmal.cache_valid) {
        record_defect("C1b", "vsf_cached_mal.c:131-133 __vk_cached_mal_fini frees cache and sets cache=NULL but leaves cache_valid=true (NULL deref on repeated fini/read)");
        pid_t pid = fork();
        if (pid == 0) {
            uint8_t tmp[4];
            run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 16, 4, tmp, NULL, NULL);
            _exit(0);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        CHECK(WIFSIGNALED(status) || (WIFEXITED(status) && WEXITSTATUS(status) != 0), "C1b child crash confirmed");
        cmal.cache_valid = false;
    }

    vk_mal_t fhost;
    memset(&fhost, 0, sizeof(fhost));
    fhost.drv = &fail_mal_drv;
    fhost.size = MAL_TEST_SIZE;
    vk_cached_mal_t fcmal;
    memset(&fcmal, 0, sizeof(fcmal));
    fcmal.drv = &vk_cached_mal_drv;
    fcmal.host_mal = &fhost;

    CHECK(run_mal_op(&fcmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "fcmal init");
    CHECK(run_mal_op(&fcmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 4, io, NULL, &ret), "fcmal read on failing host");
    if (ret == 4) {
        record_defect("C6", "vsf_cached_mal.c:160-162,226-229 __vk_cached_mal_read/write ignore host_mal error return (<0) and report full size success");
    }
    vsf_heap_free(fcmal.cache);
    fcmal.cache = NULL;
    CHECK(mal_diff_heap_live() == 0, "no heap leaks after cleanup");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "cmal init for C9");
    bool zero_read_asserted_when_clean = run_mal_op_expect_assert(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 0, io);
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 2, 2, pat, NULL, &ret), "cmal dirty for C9");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 0, io, NULL, &ret), "cmal zero read when cache_valid");
    if (zero_read_asserted_when_clean && ret == 0) {
        record_defect("C9", "vsf_cached_mal.c:152-162 size=0 read asserts in host_mal when !cache_valid but succeeds returning 0 when cache_valid");
    }
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "cmal fini C9");
    cmal.cache_valid = false;
    CHECK(mal_diff_heap_live() == 0, "heap clean");

    vk_reentrant_mal_t rmal;
    memset(&rmal, 0, sizeof(rmal));
    rmal.drv = &vk_reentrant_mal_drv;
    rmal.mal = &host.use_as__vk_mal_t;
    vsf_mutex_t mtx;
    memset(&mtx, 0, sizeof(mtx));
    vsf_eda_mutex_init(&mtx);
    rmal.mutex = &mtx;
    if (vk_reentrant_mal_drv.erase == NULL) {
        record_defect("R1", "vsf_mal.c:72-80 vk_reentrant_mal_drv omits .erase (NULL), asserting on vk_mal_erase");
    }
    CHECK(run_mal_op_expect_assert(&rmal.use_as__vk_mal_t, RUNNER_OP_ERASE, 0, 16, NULL), "reentrant_mal erase asserts");
    return 0;
}

static uint32_t rng_state = 0x5A17C0DEu;
static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static int test_cached_mal_random_diff(void)
{
    diff_os_reset();
    mal_diff_heap_reset();

    uint8_t backing[MAL_TEST_SIZE];
    uint8_t ref[MAL_TEST_SIZE];
    uint8_t wbuf[MAL_TEST_SIZE];
    uint8_t rbuf[MAL_TEST_SIZE];

    for (int i = 0; i < MAL_TEST_SIZE; i++) {
        backing[i] = (uint8_t)(i * 3 + 7);
        ref[i] = backing[i];
    }

    vk_mem_mal_t host;
    memset(&host, 0, sizeof(host));
    host.drv = &vk_mem_mal_drv;
    host.mem.buffer = backing;
    host.mem.size = MAL_TEST_SIZE;
    host.blksz = MAL_TEST_BLKSZ;

    vk_cached_mal_t cmal;
    memset(&cmal, 0, sizeof(cmal));
    cmal.drv = &vk_cached_mal_drv;
    cmal.host_mal = &host.use_as__vk_mal_t;

    intptr_t ret = -1;
    CHECK(run_mal_op(&host.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "fuzz host init");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "fuzz cmal init");

    const int N_OPS = 5000;
    int reads = 0, writes = 0, erases = 0;
    for (int step = 0; step < N_OPS; step++) {
        uint32_t op_pick = rng_next() % 10;
        if (op_pick < 5) {
            uint32_t addr = rng_next() % MAL_TEST_SIZE;
            uint32_t max_sz = MAL_TEST_SIZE - addr;
            uint32_t sz = (rng_next() % max_sz) + 1;
            for (uint32_t i = 0; i < sz; i++) {
                wbuf[i] = (uint8_t)(rng_next() & 0xFF);
            }
            CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, addr, sz, wbuf, NULL, &ret), "fuzz write done");
            CHECK(ret == (intptr_t)sz, "fuzz write ret");
            memcpy(ref + addr, wbuf, sz);
            writes++;
        } else if (op_pick < 9) {
            uint32_t addr = rng_next() % MAL_TEST_SIZE;
            uint32_t max_sz = MAL_TEST_SIZE - addr;
            uint32_t sz = (rng_next() % max_sz) + 1;
            memset(rbuf, 0x5A, sizeof(rbuf));
            CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, addr, sz, rbuf, NULL, &ret), "fuzz read done");
            CHECK(ret == (intptr_t)sz, "fuzz read ret");
            CHECK(memcmp(rbuf, ref + addr, sz) == 0, "fuzz read matches ref_mem");
            reads++;
        } else {
            uint32_t blk = rng_next() % (MAL_TEST_SIZE / MAL_TEST_BLKSZ);
            uint32_t addr = blk * MAL_TEST_BLKSZ;
            CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_ERASE, addr, MAL_TEST_BLKSZ, NULL, NULL, &ret), "fuzz erase done");
            CHECK(ret == VSF_ERR_NONE, "fuzz erase ret");
            memset(ref + addr, 0xFF, MAL_TEST_BLKSZ);
            erases++;
        }
    }

    memset(rbuf, 0, sizeof(rbuf));
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, MAL_TEST_SIZE, rbuf, NULL, &ret), "fuzz final read");
    CHECK(memcmp(rbuf, ref, MAL_TEST_SIZE) == 0, "fuzz final full image matches ref_mem");

    bool was_dirty = cmal.cache_valid;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "fuzz fini");
    if (!was_dirty && cmal.cache != NULL) {
        vsf_heap_free(cmal.cache);
        cmal.cache = NULL;
    }
    cmal.cache_valid = false;
    CHECK(memcmp(backing, ref, MAL_TEST_SIZE) == 0, "fuzz backing matches ref_mem after fini flush");
    CHECK(mal_diff_heap_live() == 0, "fuzz no heap leak");
    CHECK(mal_diff_frame_pool_in_use() == 0, "fuzz no frame leak");

    printf("random_diff PASS: ops=%d (reads=%d writes=%d erases=%d)\n", N_OPS, reads, writes, erases);
    return 0;
}

static int test_cached_mal_read_completion(void)
{
    diff_os_reset();
    mal_diff_heap_reset();

    uint8_t backing[MAL_TEST_SIZE];
    uint8_t ref[MAL_TEST_SIZE];
    uint8_t io[MAL_TEST_SIZE];
    for (int i = 0; i < MAL_TEST_SIZE; i++) {
        backing[i] = (uint8_t)(0x20 + i);
        ref[i] = backing[i];
    }

    ctrl_mem_mal_t host;
    memset(&host, 0, sizeof(host));
    host.drv = &ctrl_mem_mal_drv;
    host.size = MAL_TEST_SIZE;
    host.buf = backing;
    host.blksz = MAL_TEST_BLKSZ;
    host.read_mode = READ_MODE_FULL;
    host.err_code = VSF_ERR_FAIL;

    vk_cached_mal_t cmal;
    memset(&cmal, 0, sizeof(cmal));
    cmal.drv = &vk_cached_mal_drv;
    cmal.host_mal = &host.use_as__vk_mal_t;

    intptr_t ret = -1;
    CHECK(run_mal_op(&host.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "ctrl host init");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "ctrl cmal init");
    CHECK(ret == VSF_ERR_NONE, "ctrl cmal init ok");

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_FULL;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 12, io, NULL, &ret), "uncached full read done");
    CHECK(ret == 12, "uncached full read ret");
    CHECK(memcmp(io, ref, 12) == 0, "uncached full read data");

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_SHORT;
    host.short_limit = 5;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 12, io, NULL, &ret), "uncached short read done");
    CHECK(ret == 5, "uncached short read ret");
    CHECK(memcmp(io, ref, 5) == 0, "uncached short read prefix");
    for (int i = 5; i < 12; i++) {
        CHECK(io[i] == 0xEE, "uncached short read tail untouched");
    }

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_ERR;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 12, io, NULL, &ret), "uncached err read done");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "uncached err read ret");
    for (int i = 0; i < 12; i++) {
        CHECK(io[i] == 0xEE, "uncached err read buf untouched");
    }

    host.read_mode = READ_MODE_FULL;
    uint8_t pat[4] = {0xA1, 0xA2, 0xA3, 0xA4};
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat, NULL, &ret), "prime cache block 1");
    CHECK(ret == 4, "prime cache write ret");
    CHECK(cmal.cache_valid && cmal.cache_addr == 16, "cache valid on block 1");
    memcpy(ref + 16, pat, 4);

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_SHORT;
    host.short_limit = 2;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 12, 8, io, NULL, &ret), "prefix short + cache done");
    CHECK(ret == 2, "prefix short + cache ret");
    CHECK(memcmp(io, ref + 12, 2) == 0, "prefix short + cache valid prefix");
    for (int i = 2; i < 8; i++) {
        CHECK(io[i] == 0xEE, "prefix short + cache tail untouched");
    }

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_ERR;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 12, 8, io, NULL, &ret), "prefix err + cache done");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "prefix err + cache ret");
    for (int i = 0; i < 8; i++) {
        CHECK(io[i] == 0xEE, "prefix err + cache buf untouched");
    }

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_SHORT;
    host.short_limit = 3;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 28, 10, io, NULL, &ret), "cache + suffix short done");
    CHECK(ret == 7, "cache + suffix short ret");
    CHECK(memcmp(io, ref + 28, 7) == 0, "cache + suffix short valid prefix");
    for (int i = 7; i < 10; i++) {
        CHECK(io[i] == 0xEE, "cache + suffix short tail untouched");
    }

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_ERR;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 28, 10, io, NULL, &ret), "cache + suffix err done");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "cache + suffix err ret");

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_SHORT_AT_ADDR;
    host.short_addr_min = 32;
    host.short_limit = 2;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 12, 26, io, NULL, &ret), "pre + cache + suffix short done");
    CHECK(ret == 22, "pre + cache + suffix short ret");
    CHECK(memcmp(io, ref + 12, 22) == 0, "pre + cache + suffix short valid prefix");
    for (int i = 22; i < 26; i++) {
        CHECK(io[i] == 0xEE, "pre + cache + suffix short tail untouched");
    }

    memset(io, 0xEE, sizeof(io));
    host.read_mode = READ_MODE_FULL;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 12, 26, io, NULL, &ret), "pre + cache + suffix full done");
    CHECK(ret == 26, "pre + cache + suffix full ret");
    CHECK(memcmp(io, ref + 12, 26) == 0, "pre + cache + suffix full data");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "ctrl cmal fini");
    cmal.cache_valid = false;
    CHECK(mal_diff_heap_live() == 0, "ctrl cmal no heap leak");
    CHECK(mal_diff_frame_pool_in_use() == 0, "ctrl cmal no frame leak");

    printf("read_completion PASS\n");
    return 0;
}

static int test_cached_mal_clean_fini(void)
{
    diff_os_reset();
    mal_diff_heap_reset();

    uint8_t backing[MAL_TEST_SIZE];
    memset(backing, 0x44, sizeof(backing));

    ctrl_mem_mal_t host;
    memset(&host, 0, sizeof(host));
    host.drv = &ctrl_mem_mal_drv;
    host.size = MAL_TEST_SIZE;
    host.buf = backing;
    host.blksz = MAL_TEST_BLKSZ;
    host.read_mode = READ_MODE_FULL;
    host.write_mode = WRITE_MODE_FULL;

    vk_cached_mal_t cmal;
    memset(&cmal, 0, sizeof(cmal));
    cmal.drv = &vk_cached_mal_drv;
    cmal.host_mal = &host.use_as__vk_mal_t;

    intptr_t ret = -1;
    CHECK(run_mal_op(&host.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "clean_fini host init");
    for (int round = 1; round <= 2; round++) {
        CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "clean_fini cmal init");
        CHECK(ret == VSF_ERR_NONE, "clean_fini cmal init ok");
        CHECK(cmal.cache != NULL && !cmal.cache_valid, "clean_fini cache allocated and invalid");
        CHECK(mal_diff_heap_alloc_total() == round && mal_diff_heap_free_total() == round - 1 && mal_diff_heap_live() == 1, "clean_fini alloc count");

        CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "clean_fini cmal fini");
        CHECK(ret == VSF_ERR_NONE, "clean_fini cmal fini ok");
        CHECK(cmal.cache == NULL && !cmal.cache_valid, "clean_fini cache cleared");
        CHECK(mal_diff_heap_alloc_total() == round && mal_diff_heap_free_total() == round && mal_diff_heap_live() == 0, "clean_fini freed exactly once");
        CHECK(host.erase_calls == 0 && host.write_calls == 0, "clean_fini no backend io");
    }

    CHECK(mal_diff_frame_pool_in_use() == 0, "clean_fini no frame leak");
    printf("clean_fini PASS\n");
    return 0;
}

static int test_cached_mal_writeback_completion(void)
{
    diff_os_reset();
    mal_diff_heap_reset();

    uint8_t backing[MAL_TEST_SIZE];
    uint8_t io[MAL_TEST_SIZE];
    uint8_t pat0[4] = {0x11, 0x22, 0x33, 0x44};
    uint8_t pat1[4] = {0x55, 0x66, 0x77, 0x88};
    uint8_t full_blk[MAL_TEST_BLKSZ];
    memset(backing, 0x20, sizeof(backing));
    memset(full_blk, 0x99, sizeof(full_blk));

    ctrl_mem_mal_t host;
    memset(&host, 0, sizeof(host));
    host.drv = &ctrl_mem_mal_drv;
    host.size = MAL_TEST_SIZE;
    host.buf = backing;
    host.blksz = MAL_TEST_BLKSZ;
    host.read_mode = READ_MODE_FULL;
    host.write_mode = WRITE_MODE_FULL;
    host.err_code = VSF_ERR_FAIL;
    host.write_err_code = VSF_ERR_FAIL;
    host.erase_err_code = VSF_ERR_FAIL;

    vk_cached_mal_t cmal;
    memset(&cmal, 0, sizeof(cmal));
    cmal.drv = &vk_cached_mal_drv;
    cmal.host_mal = &host.use_as__vk_mal_t;

    intptr_t ret = -1;
    CHECK(run_mal_op(&host.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "wb host init");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "wb cmal init");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 0, 4, pat0, NULL, &ret), "wb prime block 0");
    CHECK(ret == 4 && cmal.cache_valid && cmal.cache_addr == 0, "wb block 0 cached");

    host.erase_calls = 0;
    host.write_calls = 0;
    host.erase_fail = true;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat1, NULL, &ret), "wb evict erase err done");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "wb evict erase err ret");
    CHECK(host.erase_calls == 1 && host.write_calls == 0, "wb evict erase err skips write");
    CHECK(cmal.cache_valid && cmal.cache_addr == 0, "wb evict erase err keeps pending cache");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 4, io, NULL, &ret), "wb read after evict erase err");
    CHECK(ret == 4 && memcmp(io, pat0, 4) == 0, "wb pending data readable after erase err");

    host.erase_fail = false;
    host.write_mode = WRITE_MODE_ERR;
    host.erase_calls = 0;
    host.write_calls = 0;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat1, NULL, &ret), "wb evict write err done");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "wb evict write err ret");
    CHECK(host.erase_calls == 1 && host.write_calls == 1, "wb evict write err stages");
    CHECK(cmal.cache_valid && cmal.cache_addr == 0, "wb evict write err keeps pending cache");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 4, io, NULL, &ret), "wb read after evict write err");
    CHECK(ret == 4 && memcmp(io, pat0, 4) == 0, "wb pending data readable after write err");

    host.write_mode = WRITE_MODE_SHORT;
    host.write_short_limit = 5;
    host.erase_calls = 0;
    host.write_calls = 0;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat1, NULL, &ret), "wb evict short write done");
    CHECK((int32_t)ret < 0, "wb evict short write fails");
    CHECK(host.erase_calls == 1 && host.write_calls == 1, "wb evict short write stages");
    CHECK(cmal.cache_valid && cmal.cache_addr == 0, "wb evict short write keeps pending cache");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 0, 4, io, NULL, &ret), "wb read after evict short write");
    CHECK(ret == 4 && memcmp(io, pat0, 4) == 0, "wb pending data readable after short write");

    host.write_mode = WRITE_MODE_FULL;
    host.erase_calls = 0;
    host.write_calls = 0;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat1, NULL, &ret), "wb evict retry ok");
    CHECK(ret == 4 && host.erase_calls == 1 && host.write_calls == 1, "wb evict retry flushed block 0");
    CHECK(memcmp(backing, pat0, 4) == 0, "wb block 0 committed to backing");
    CHECK(cmal.cache_valid && cmal.cache_addr == 16, "wb block 1 now cached");

    host.erase_fail = true;
    host.erase_calls = 0;
    host.write_calls = 0;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "wb fini erase err");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "wb fini erase err ret");
    CHECK(host.erase_calls == 1 && host.write_calls == 0, "wb fini erase err skips write");
    CHECK(cmal.cache == NULL && !cmal.cache_valid && mal_diff_heap_live() == 0, "wb fini erase err frees cache");

    host.erase_fail = false;
    host.write_mode = WRITE_MODE_FULL;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "wb reinit for direct");
    host.erase_fail = true;
    host.erase_calls = 0;
    host.write_calls = 0;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 32, MAL_TEST_BLKSZ, full_blk, NULL, &ret), "wb direct erase err");
    CHECK((int32_t)ret == VSF_ERR_FAIL && host.erase_calls == 1 && host.write_calls == 0, "wb direct erase err skips write");

    host.erase_fail = false;
    host.write_mode = WRITE_MODE_SHORT;
    host.write_short_limit = 5;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 32, MAL_TEST_BLKSZ, full_blk, NULL, &ret), "wb direct short write");
    CHECK(ret == 5, "wb direct short write returns actual bytes");

    host.write_mode = WRITE_MODE_ERR;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 32, MAL_TEST_BLKSZ, full_blk, NULL, &ret), "wb direct write err");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "wb direct write err ret");

    host.write_mode = WRITE_MODE_FULL;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat1, NULL, &ret), "wb prime for fini write err");
    host.write_mode = WRITE_MODE_ERR;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "wb fini write err");
    CHECK((int32_t)ret == VSF_ERR_FAIL && cmal.cache == NULL && !cmal.cache_valid && mal_diff_heap_live() == 0, "wb fini write err ret and free");

    host.write_mode = WRITE_MODE_FULL;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "wb reinit for fini short");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 16, 4, pat1, NULL, &ret), "wb prime for fini short");
    host.write_mode = WRITE_MODE_SHORT;
    host.write_short_limit = 5;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "wb fini short write");
    CHECK((int32_t)ret == VSF_ERR_FAIL && cmal.cache == NULL && !cmal.cache_valid && mal_diff_heap_live() == 0, "wb fini short write fails and frees");

    CHECK(mal_diff_frame_pool_in_use() == 0, "wb no frame leak");
    printf("writeback_completion PASS\n");
    return 0;
}

static int test_cached_mal_erase_failure_coherence(void)
{
    diff_os_reset();
    mal_diff_heap_reset();

    uint8_t backing[MAL_TEST_SIZE];
    uint8_t io[MAL_TEST_SIZE];
    uint8_t pat[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    memset(backing, 0x11, sizeof(backing));

    ctrl_mem_mal_t host;
    memset(&host, 0, sizeof(host));
    host.drv = &ctrl_mem_mal_drv;
    host.size = MAL_TEST_SIZE;
    host.buf = backing;
    host.blksz = MAL_TEST_BLKSZ;
    host.read_mode = READ_MODE_FULL;
    host.write_mode = WRITE_MODE_FULL;
    host.erase_err_code = VSF_ERR_FAIL;

    vk_cached_mal_t cmal;
    memset(&cmal, 0, sizeof(cmal));
    cmal.drv = &vk_cached_mal_drv;
    cmal.host_mal = &host.use_as__vk_mal_t;

    intptr_t ret = -1;
    CHECK(run_mal_op(&host.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "erase_coh host init");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_INIT, 0, 0, NULL, NULL, &ret), "erase_coh cmal init");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 18, 4, pat, NULL, &ret), "erase_coh write block 1");
    CHECK(ret == 4 && cmal.cache_valid && cmal.cache_addr == 16, "erase_coh block 1 cached");

    host.erase_fail = true;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_ERASE, 16, 16, NULL, NULL, &ret), "erase_coh erase single fail");
    CHECK((int32_t)ret == VSF_ERR_FAIL, "erase_coh single fail ret");
    CHECK(cmal.cache_valid && cmal.cache_addr == 16, "erase_coh single fail keeps cache");
    memset(io, 0, sizeof(io));
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 18, 4, io, NULL, &ret), "erase_coh read after fail");
    CHECK(ret == 4 && memcmp(io, pat, 4) == 0, "erase_coh readback matches accepted data");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_ERASE, 0, 0, NULL, NULL, &ret), "erase_coh erase-all fail");
    CHECK((int32_t)ret == VSF_ERR_FAIL && cmal.cache_valid, "erase_coh erase-all fail keeps cache");

    host.erase_fail = false;
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_ERASE, 16, 16, NULL, NULL, &ret), "erase_coh retry ok");
    CHECK(ret == VSF_ERR_NONE && !cmal.cache_valid, "erase_coh retry ok invalidates cache");
    memset(io, 0, sizeof(io));
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_READ, 18, 4, io, NULL, &ret), "erase_coh read after retry ok");
    CHECK(ret == 4 && io[0] == 0xFF && io[1] == 0xFF && io[2] == 0xFF && io[3] == 0xFF, "erase_coh erased bytes read");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_WRITE, 18, 4, pat, NULL, &ret), "erase_coh rewrite block 1");
    CHECK(cmal.cache_valid && cmal.cache_addr == 16, "erase_coh block 1 recached");
    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_ERASE, 0, 32, NULL, NULL, &ret), "erase_coh multi-block ok");
    CHECK(ret == VSF_ERR_NONE && !cmal.cache_valid, "erase_coh multi-block invalidates cache");

    CHECK(run_mal_op(&cmal.use_as__vk_mal_t, RUNNER_OP_FINI, 0, 0, NULL, NULL, &ret), "erase_coh fini");
    CHECK(ret == VSF_ERR_NONE && mal_diff_heap_live() == 0 && mal_diff_frame_pool_in_use() == 0, "erase_coh clean teardown");
    printf("erase_failure_coherence PASS\n");
    return 0;
}

int main(void)
{
    if (test_mem_mal_basic_and_bounds() != 0) {
        return 1;
    }
    if (test_cached_mal_defects() != 0) {
        return 1;
    }
    if (test_cached_mal_read_completion() != 0) {
        return 1;
    }
    if (test_cached_mal_clean_fini() != 0) {
        return 1;
    }
    if (test_cached_mal_writeback_completion() != 0) {
        return 1;
    }
    if (test_cached_mal_erase_failure_coherence() != 0) {
        return 1;
    }
    if (test_cached_mal_random_diff() != 0) {
        return 1;
    }
    printf("mal_diff ALL PASS (confirmed_defects=%d)\n", g_defects_confirmed);
    return 0;
}
