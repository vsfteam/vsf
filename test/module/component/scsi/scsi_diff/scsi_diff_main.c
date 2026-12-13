#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_MAL_CLASS_INHERIT__
#define __VSF_SCSI_CLASS_INHERIT__
#define __VSF_VIRTUAL_SCSI_CLASS_INHERIT__
#define __VSF_MAL_SCSI_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "component/mal/vsf_mal.h"
#include "component/scsi/vsf_scsi.h"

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

extern void scsi_diff_assert_arm(bool enable);
extern jmp_buf *scsi_diff_assert_jmpbuf(void);
extern const char *scsi_diff_assert_last_file(void);
extern int scsi_diff_assert_last_line(void);
extern void scsi_diff_frame_pool_reset(void);
extern int scsi_diff_frame_pool_in_use(void);
extern int scsi_diff_heap_live(void);

#define DIFF_QUEUE_NUM      2
#define DIFF_NODE_POOL_SIZE 64
#define SCSI_BLK_SZ         32
#define SCSI_BLK_NUM        16
#define SCSI_MEM_BYTES      (SCSI_BLK_SZ * SCSI_BLK_NUM)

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
    scsi_diff_frame_pool_reset();
    scsi_diff_assert_arm(false);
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

typedef struct {
    vk_mal_t use_as__vk_mal_t;
    uint8_t *backing;
    uint32_t blksz;
    bool fail_init;
    bool fail_read;
    bool fail_write;
    int init_calls;
    int fini_calls;
    int read_calls;
    int write_calls;
    int buffer_calls;
    uint64_t last_addr;
    uint32_t last_size;
} mock_mal_t;

static uint_fast32_t mock_mal_blksz(vk_mal_t *mal, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op)
{
    (void)addr;
    (void)size;
    (void)op;
    return ((mock_mal_t *)mal)->blksz;
}

static bool mock_mal_buffer(vk_mal_t *mal, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op, vsf_mem_t *mem)
{
    (void)op;
    mock_mal_t *m = (mock_mal_t *)mal;
    m->buffer_calls++;
    m->last_addr = addr;
    m->last_size = size;
    if ((addr < mal->size) && (size <= mal->size - addr)) {
        mem->buffer = &m->backing[addr];
        mem->size = size;
        return true;
    }
    mem->buffer = NULL;
    mem->size = 0;
    return false;
}

dcl_vsf_peda_methods(static, mock_mal_init)
dcl_vsf_peda_methods(static, mock_mal_fini)
dcl_vsf_peda_methods(static, mock_mal_read)
dcl_vsf_peda_methods(static, mock_mal_write)

__vsf_component_peda_ifs_entry(mock_mal_init, vk_mal_init)
{
    vsf_peda_begin();
    mock_mal_t *m = (mock_mal_t *)&vsf_this;
    m->init_calls++;
    vsf_eda_return(m->fail_init ? VSF_ERR_FAIL : VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(mock_mal_fini, vk_mal_fini)
{
    vsf_peda_begin();
    mock_mal_t *m = (mock_mal_t *)&vsf_this;
    m->fini_calls++;
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(mock_mal_read, vk_mal_read)
{
    vsf_peda_begin();
    mock_mal_t *m = (mock_mal_t *)&vsf_this;
    m->read_calls++;
    m->last_addr = vsf_local.addr;
    m->last_size = vsf_local.size;
    if (m->fail_read) {
        vsf_eda_return(VSF_ERR_FAIL);
    } else if ((vsf_local.addr < m->use_as__vk_mal_t.size) &&
               (vsf_local.size <= m->use_as__vk_mal_t.size - vsf_local.addr)) {
        memcpy(vsf_local.buff, &m->backing[vsf_local.addr], vsf_local.size);
        vsf_eda_return((int32_t)vsf_local.size);
    } else {
        vsf_eda_return(VSF_ERR_INVALID_RANGE);
    }
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(mock_mal_write, vk_mal_write)
{
    vsf_peda_begin();
    mock_mal_t *m = (mock_mal_t *)&vsf_this;
    m->write_calls++;
    m->last_addr = vsf_local.addr;
    m->last_size = vsf_local.size;
    if (m->fail_write) {
        vsf_eda_return(VSF_ERR_FAIL);
    } else if ((vsf_local.addr < m->use_as__vk_mal_t.size) &&
               (vsf_local.size <= m->use_as__vk_mal_t.size - vsf_local.addr)) {
        memcpy(&m->backing[vsf_local.addr], vsf_local.buff, vsf_local.size);
        vsf_eda_return((int32_t)vsf_local.size);
    } else {
        vsf_eda_return(VSF_ERR_INVALID_RANGE);
    }
    vsf_peda_end();
}

static const vk_mal_drv_t mock_mal_drv = {
    .blksz  = mock_mal_blksz,
    .buffer = mock_mal_buffer,
    .init   = (vsf_peda_evthandler_t)vsf_peda_func(mock_mal_init),
    .fini   = (vsf_peda_evthandler_t)vsf_peda_func(mock_mal_fini),
    .read   = (vsf_peda_evthandler_t)vsf_peda_func(mock_mal_read),
    .write  = (vsf_peda_evthandler_t)vsf_peda_func(mock_mal_write),
};

typedef enum {
    SCSI_OP_INIT,
    SCSI_OP_FINI,
    SCSI_OP_EXEC,
} scsi_runner_op_t;

typedef struct {
    vsf_eda_t eda;
    vk_scsi_t *scsi;
    scsi_runner_op_t op;
    uint8_t *cbd;
    vsf_mem_t *mem;
    bool done;
    vsf_err_t call_err;
    intptr_t ret_val;
} scsi_runner_t;

static void scsi_runner_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    scsi_runner_t *r = (scsi_runner_t *)eda;
    switch (evt) {
    case VSF_EVT_INIT:
        switch (r->op) {
        case SCSI_OP_INIT:
            r->call_err = vk_scsi_init(r->scsi);
            break;
        case SCSI_OP_FINI:
            r->call_err = vk_scsi_fini(r->scsi);
            break;
        case SCSI_OP_EXEC:
            r->call_err = vk_scsi_execute(r->scsi, r->cbd, r->mem);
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

static bool run_scsi_op(vk_scsi_t *scsi, scsi_runner_op_t op, uint8_t *cbd, vsf_mem_t *mem,
                        vsf_err_t *call_err, intptr_t *ret_val)
{
    scsi_runner_t r;
    memset(&r, 0, sizeof(r));
    r.scsi = scsi;
    r.op = op;
    r.cbd = cbd;
    r.mem = mem;
    r.eda.fn.evthandler = scsi_runner_evthandler;
    if (vsf_eda_init(&r.eda, vsf_prio_0) != VSF_ERR_NONE) {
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

static uint32_t rng_state = 0x5C511234U;
static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static int checks_passed = 0;
static int defects_reproduced = 0;

static void require_true(bool cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        exit(1);
    }
    checks_passed++;
}

static void init_scsi_env(vk_mal_scsi_t *ms, vk_virtual_scsi_param_t *param,
                          mock_mal_t *mal, uint8_t *backing, uint32_t blk_num, uint32_t blk_sz)
{
    memset(ms, 0, sizeof(*ms));
    memset(param, 0, sizeof(*param));
    memset(mal, 0, sizeof(*mal));
    mal->use_as__vk_mal_t.drv = &mock_mal_drv;
    mal->use_as__vk_mal_t.size = (uint64_t)blk_num * blk_sz;
    mal->backing = backing;
    mal->blksz = blk_sz;

    memcpy(param->vendor, "VSFTEAM ", 8);
    memcpy(param->product, "MAL_SCSI_DIFF   ", 16);
    memcpy(param->revision, "0001", 4);
    param->serial = "SN01";
    param->removable = true;
    param->type = SCSI_PDT_DIRECT_ACCESS_BLOCK;

    ms->drv = &vk_virtual_scsi_drv;
    ms->param = param;
    ms->virtual_scsi_drv = &vk_mal_virtual_scsi_drv;
    ms->mal = &mal->use_as__vk_mal_t;
}

static void test_positive_contract_and_fuzz(void)
{
    diff_os_reset();
    uint8_t backing[SCSI_MEM_BYTES];
    uint8_t ref_mem[SCSI_MEM_BYTES];
    memset(backing, 0, sizeof(backing));
    memset(ref_mem, 0, sizeof(ref_mem));

    vk_mal_scsi_t ms;
    vk_virtual_scsi_param_t param;
    mock_mal_t mal;
    init_scsi_env(&ms, &param, &mal, backing, SCSI_BLK_NUM, SCSI_BLK_SZ);

    vsf_err_t cerr;
    intptr_t ret;
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_INIT, NULL, NULL, &cerr, &ret), "init done");
    require_true(cerr == VSF_ERR_NONE && ret == VSF_ERR_NONE, "init ok");
    require_true(param.block_size == SCSI_BLK_SZ && param.block_num == SCSI_BLK_NUM, "init geometry");

    uint8_t cbd[16];
    vsf_mem_t mem;

    memset(cbd, 0, sizeof(cbd));
    cbd[0] = SCSI_GROUPCODE6 | SCSI_CMDCODE_TEST_UNIT_READY;
    require_true(vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd, &mem), "tur prep buf");
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "tur done");
    require_true(ret == 0, "tur ok");

    memset(cbd, 0, sizeof(cbd));
    cbd[0] = SCSI_GROUPCODE6 | SCSI_CMDCODE_INQUIRY;
    require_true(vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd, &mem), "inq prep");
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "inq done");
    require_true(ret == 36 && mem.buffer[1] == 0x80 && memcmp(&mem.buffer[8], "VSFTEAM ", 8) == 0, "inq std");

    memset(cbd, 0, sizeof(cbd));
    cbd[0] = SCSI_GROUPCODE6 | SCSI_CMDCODE_INQUIRY;
    cbd[1] = 0x01;
    cbd[2] = 0x80;
    require_true(vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd, &mem), "inq vpd80 prep");
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "inq vpd80 done");
    require_true(ret == 9 && mem.buffer[1] == 0x80 && memcmp(&mem.buffer[4], "SN01", 4) == 0, "inq vpd80");

    memset(cbd, 0, sizeof(cbd));
    cbd[0] = SCSI_GROUPCODE10_1 | SCSI_CMDCODE_READ_CAPACITY;
    require_true(vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd, &mem), "rcap prep");
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "rcap done");
    require_true(ret == 8 && get_unaligned_be32(&mem.buffer[0]) == SCSI_BLK_NUM - 1 &&
                 get_unaligned_be32(&mem.buffer[4]) == SCSI_BLK_SZ, "rcap values");

    memset(cbd, 0, sizeof(cbd));
    cbd[0] = SCSI_GROUPCODE6 | SCSI_CMDCODE_INQUIRY;
    cbd[2] = 0x01;
    require_true(vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd, &mem), "inq bad page prep");
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "inq bad page done");
    require_true(ret == VSF_ERR_FAIL, "inq bad page err");

    memset(cbd, 0, sizeof(cbd));
    cbd[0] = SCSI_GROUPCODE6 | SCSI_CMDCODE_REQUEST_SENSE;
    cbd[4] = 18;
    require_true(vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd, &mem), "req sense prep");
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "req sense done");
    require_true(ret == 18 && mem.buffer[2] == SCSI_SENSEKEY_ILLEGAL_REQUEST &&
                 mem.buffer[12] == SCSI_ASC_INVALID_FIELD_IN_COMMAND, "req sense matches");

    uint8_t io_buf[SCSI_MEM_BYTES];
    for (int iter = 0; iter < 500; iter++) {
        uint32_t lba = rng_next() % SCSI_BLK_NUM;
        uint32_t max_cnt = SCSI_BLK_NUM - lba;
        uint32_t cnt = 1 + (rng_next() % max_cnt);
        if (cnt > 4) {
            cnt = 4;
        }
        bool is_write = (rng_next() & 1U) != 0;
        uint32_t grp_sel = rng_next() % 3;
        memset(cbd, 0, sizeof(cbd));
        uint8_t code = is_write ? SCSI_CMDCODE_WRITE : SCSI_CMDCODE_READ;
        if (grp_sel == 0) {
            cbd[0] = SCSI_GROUPCODE6 | code;
            put_unaligned_be16((uint16_t)lba, &cbd[2]);
            cbd[4] = (uint8_t)cnt;
        } else if (grp_sel == 1) {
            cbd[0] = SCSI_GROUPCODE10_1 | code;
            put_unaligned_be32(lba, &cbd[2]);
            put_unaligned_be16((uint16_t)cnt, &cbd[7]);
        } else {
            cbd[0] = SCSI_GROUPCODE12 | code;
            put_unaligned_be32(lba, &cbd[2]);
            put_unaligned_be32(cnt, &cbd[6]);
        }
        uint32_t bytes = cnt * SCSI_BLK_SZ;
        if (is_write) {
            for (uint32_t i = 0; i < bytes; i++) {
                io_buf[i] = (uint8_t)(rng_next() & 0xFFU);
            }
        } else {
            memset(io_buf, 0xA5, bytes);
        }
        mem.buffer = io_buf;
        mem.size = bytes;
        require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "rw done");
        require_true(ret == (intptr_t)bytes, "rw byte count");
        if (is_write) {
            memcpy(&ref_mem[lba * SCSI_BLK_SZ], io_buf, bytes);
        } else {
            require_true(memcmp(io_buf, &ref_mem[lba * SCSI_BLK_SZ], bytes) == 0, "read matches ref");
        }
    }
    require_true(memcmp(backing, ref_mem, SCSI_MEM_BYTES) == 0, "backing matches ref");
    require_true(scsi_diff_frame_pool_in_use() == 0, "no frame leak");
    require_true(scsi_diff_heap_live() == 0, "no heap leak");
}

static void test_reproduce_defects(void)
{
    diff_os_reset();
    uint8_t backing[SCSI_MEM_BYTES];
    memset(backing, 0x33, sizeof(backing));
    vk_mal_scsi_t ms;
    vk_virtual_scsi_param_t param;
    mock_mal_t mal;
    init_scsi_env(&ms, &param, &mal, backing, SCSI_BLK_NUM, SCSI_BLK_SZ);

    vsf_err_t cerr;
    intptr_t ret;
    require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_INIT, NULL, NULL, &cerr, &ret), "defect env init");

    {
        uint8_t cbd16[16];
        memset(cbd16, 0, sizeof(cbd16));
        cbd16[0] = SCSI_GROUPCODE16 | SCSI_CMDCODE_READ;
        put_unaligned_be64(3ULL, &cbd16[2]);
        put_unaligned_be32(1U, &cbd16[10]);
        uint64_t addr = 0;
        uint32_t size = 0;
        bool ok = vk_scsi_get_rw_param(cbd16, &addr, &size);
        require_true(ok && addr == 3ULL && size == 1U,
                     "SCSI-1: READ(16) decodes addr=3 size=1");
        defects_reproduced++;
    }

    {
        uint8_t cbd6[6] = { SCSI_GROUPCODE6 | SCSI_CMDCODE_READ, 0x01, 0x00, 0x02, 0x01, 0x00 };
        uint64_t addr = 0;
        uint32_t size = 0;
        bool ok = vk_scsi_get_rw_param(cbd6, &addr, &size);
        require_true(ok && addr == 0x10002ULL && size == 1U,
                     "SCSI-2: READ(6) preserves upper 5 LBA bits in cbd[1]");
        defects_reproduced++;
    }

    {
        uint8_t cbd10[10];
        memset(cbd10, 0, sizeof(cbd10));
        cbd10[0] = SCSI_GROUPCODE10_1 | SCSI_CMDCODE_READ;
        put_unaligned_be32(SCSI_BLK_NUM, &cbd10[2]);
        put_unaligned_be16(1, &cbd10[7]);
        uint8_t buf[SCSI_BLK_SZ];
        vsf_mem_t mem = { .buffer = buf, .size = sizeof(buf) };
        int prev_reads = mal.read_calls;
        require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd10, &mem, &cerr, &ret), "oob read done");
        require_true(ret == VSF_ERR_FAIL && mal.read_calls == prev_reads &&
                     ms.sense_key == SCSI_SENSEKEY_ILLEGAL_REQUEST &&
                     ms.asc == SCSI_ASC_ADDRESS_OUT_OF_RANGE,
                     "SCSI-3a: OOB LBA rejected with ILLEGAL_REQUEST/ADDRESS_OUT_OF_RANGE");
        defects_reproduced++;
    }

    {
        uint8_t cbd12[12];
        memset(cbd12, 0, sizeof(cbd12));
        cbd12[0] = SCSI_GROUPCODE12 | SCSI_CMDCODE_READ;
        put_unaligned_be32(0, &cbd12[2]);
        put_unaligned_be32(0x08000001U, &cbd12[6]);
        uint8_t buf[SCSI_BLK_SZ];
        vsf_mem_t mem = { .buffer = buf, .size = sizeof(buf) };
        int prev_reads = mal.read_calls;
        require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd12, &mem, &cerr, &ret), "mul ov read done");
        require_true(ret == VSF_ERR_FAIL && mal.read_calls == prev_reads &&
                     ms.sense_key == SCSI_SENSEKEY_ILLEGAL_REQUEST &&
                     ms.asc == SCSI_ASC_ADDRESS_OUT_OF_RANGE,
                     "SCSI-3b: oversized count rejected without 32-bit wrap");
        defects_reproduced++;
    }

    {
        uint8_t cbd[6] = { SCSI_GROUPCODE6 | SCSI_CMDCODE_REQUEST_SENSE, 0, 0, 0, 4, 0 };
        uint8_t *small_buf = malloc(4);
        memset(small_buf, 0xAA, 4);
        vsf_mem_t mem = { .buffer = small_buf, .size = 4 };
        require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd, &mem, &cerr, &ret), "req sense short done");
        require_true(ret == 4 && small_buf[0] == 0x70 && small_buf[2] == SCSI_SENSEKEY_ILLEGAL_REQUEST,
                     "SCSI-4: REQUEST_SENSE(len=4) bounded without OOB write");
        free(small_buf);
        defects_reproduced++;
    }

    {
        uint8_t cbd_gesn[10];
        memset(cbd_gesn, 0, sizeof(cbd_gesn));
        cbd_gesn[0] = SCSI_GROUPCODE10_2 | SCSI_CMDCODE_GET_EVENT_STATUS_NOTIFY;
        vsf_mem_t mem = { .buffer = NULL, .size = 0 };
        int prev_buf_calls = mal.buffer_calls;
        bool ok = vk_scsi_prepare_buffer(&ms.use_as__vk_scsi_t, cbd_gesn, &mem);
        require_true(ok && mal.buffer_calls == prev_buf_calls && mem.buffer == ms.reply,
                     "SCSI-5: opcode 0x4A uses reply buffer instead of mal.buffer");
        defects_reproduced++;
    }

    {
        mal.fail_read = true;
        ms.sense_key = SCSI_SENSEKEY_NO_SENSE;
        ms.asc = SCSI_ASC_NONE;
        uint8_t cbd10[10];
        memset(cbd10, 0, sizeof(cbd10));
        cbd10[0] = SCSI_GROUPCODE10_1 | SCSI_CMDCODE_READ;
        put_unaligned_be32(0, &cbd10[2]);
        put_unaligned_be16(1, &cbd10[7]);
        uint8_t buf[SCSI_BLK_SZ];
        vsf_mem_t mem = { .buffer = buf, .size = sizeof(buf) };
        require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_EXEC, cbd10, &mem, &cerr, &ret), "mal fail read done");
        require_true(ret == VSF_ERR_FAIL && ms.sense_key == SCSI_SENSEKEY_MEDIUM_ERROR,
                     "SCSI-6: MAL read failure sets MEDIUM_ERROR sense");
        mal.fail_read = false;
        defects_reproduced++;
    }

    {
        int prev_fini = mal.fini_calls;
        require_true(run_scsi_op(&ms.use_as__vk_scsi_t, SCSI_OP_FINI, NULL, NULL, &cerr, &ret), "scsi fini done");
        require_true(ret == VSF_ERR_NONE && mal.fini_calls == prev_fini + 1,
                     "SCSI-7: vk_scsi_fini invokes vk_mal_fini");
        defects_reproduced++;
    }

    {
        diff_os_reset();
        vk_mal_scsi_t ms2;
        vk_virtual_scsi_param_t param2;
        mock_mal_t mal2;
        init_scsi_env(&ms2, &param2, &mal2, backing, SCSI_BLK_NUM, 0);
        mal2.fail_init = true;
        require_true(run_scsi_op(&ms2.use_as__vk_scsi_t, SCSI_OP_INIT, NULL, NULL, &cerr, &ret), "failed mal_init done");
        require_true(ret == VSF_ERR_FAIL && param2.block_size == 0 && param2.block_num == 0,
                     "SCSI-8: failed mal_init + blksz=0 returns error without div-by-zero");
        defects_reproduced++;
    }
}

int main(void)
{
    test_positive_contract_and_fuzz();
    test_reproduce_defects();
    printf("PASS: scsi_diff checks=%d defects_reproduced=%d\n", checks_passed, defects_reproduced);
    return 0;
}
