#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_MAL_CLASS_INHERIT__
#define __VSF_FS_CLASS_INHERIT__
#define __VSF_MEMFS_CLASS_INHERIT__
#define __VSF_MALFS_CLASS_INHERIT__

#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "component/mal/vsf_mal.h"
#include "component/fs/vsf_fs.h"
#include "component/fs/driver/memfs/vsf_memfs.h"
#include "component/fs/driver/malfs/vsf_malfs.h"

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

extern void fs_diff_assert_arm(bool enable);
extern jmp_buf *fs_diff_assert_jmpbuf(void);
extern void fs_diff_frame_pool_reset(void);
extern void fs_diff_frame_set_fail_after(int count);
extern int fs_diff_frame_pool_in_use(void);
extern void fs_diff_heap_set_realloc_fail_next(bool fail);
extern int fs_diff_heap_live(void);

#define DIFF_QUEUE_NUM      2
#define DIFF_NODE_POOL_SIZE 64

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

static void diff_os_init(void)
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
    fs_diff_frame_pool_reset();
    fs_diff_assert_arm(false);
    vk_fs_init();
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
    FS_OP_CREATE,
    FS_OP_OPEN,
    FS_OP_CLOSE,
    FS_OP_READ,
    FS_OP_WRITE,
    FS_OP_SEEK,
    FS_OP_SETSIZE,
    FS_OP_UNLINK,
    FS_OP_RENAME,
    FS_OP_MOUNT,
    FS_OP_UNMOUNT,
    FS_OP_MAL_INIT,
    FS_OP_MALFS_READ,
    FS_OP_MALFS_WRITE,
} fs_runner_op_t;

typedef struct {
    vsf_eda_t eda;
    fs_runner_op_t op;
    vk_file_t *dir;
    vk_file_t *dir2;
    vk_file_t **out_file;
    const char *name;
    const char *name2;
    vk_file_attr_t attr;
    uint8_t *buff;
    uint32_t size;
    int64_t offset;
    vk_file_whence_t whence;
    const vk_fs_op_t *fsop;
    void *fsdata;
    vk_mal_t *mal;
    __vk_malfs_info_t *malfs_info;
    uint64_t block_addr;
    uint32_t block_num;
    bool done;
    vsf_err_t call_err;
    intptr_t ret_val;
} fs_runner_t;

static void fs_runner_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    fs_runner_t *r = (fs_runner_t *)eda;
    switch (evt) {
    case VSF_EVT_INIT:
        switch (r->op) {
        case FS_OP_CREATE:
            r->call_err = vk_file_create(r->dir, r->name, r->attr);
            break;
        case FS_OP_OPEN:
            r->call_err = vk_file_open(r->dir, r->name, r->out_file);
            break;
        case FS_OP_CLOSE:
            r->call_err = vk_file_close(r->dir);
            break;
        case FS_OP_READ:
            r->call_err = vk_file_read(r->dir, r->buff, r->size);
            break;
        case FS_OP_WRITE:
            r->call_err = vk_file_write(r->dir, r->buff, r->size);
            break;
        case FS_OP_SEEK:
            r->call_err = vk_file_seek(r->dir, r->offset, r->whence);
            break;
        case FS_OP_SETSIZE:
            r->call_err = vk_file_setsize(r->dir, (uint64_t)r->offset);
            break;
        case FS_OP_UNLINK:
            r->call_err = vk_file_unlink(r->dir, r->name);
            break;
        case FS_OP_RENAME:
            r->call_err = vk_file_rename(r->dir, r->name, r->dir2, r->name2);
            break;
        case FS_OP_MOUNT:
            r->call_err = vk_fs_mount(r->dir, r->fsop, r->fsdata);
            break;
        case FS_OP_UNMOUNT:
            r->call_err = vk_fs_unmount(r->dir);
            break;
        case FS_OP_MAL_INIT:
            r->call_err = vk_mal_init(r->mal);
            break;
        case FS_OP_MALFS_READ:
            r->call_err = __vk_malfs_read(r->malfs_info, r->block_addr, r->block_num, r->buff);
            break;
        case FS_OP_MALFS_WRITE:
            r->call_err = __vk_malfs_write(r->malfs_info, r->block_addr, r->block_num, r->buff);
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

static bool run_fs(fs_runner_t *r)
{
    r->done = false;
    r->call_err = VSF_ERR_NONE;
    r->ret_val = 0;
    r->eda.fn.evthandler = fs_runner_evthandler;
    if (vsf_eda_init(&r->eda, vsf_prio_0) != VSF_ERR_NONE) {
        return false;
    }
    diff_pump_all();
    return r->done;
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

static vsf_err_t do_create(vk_file_t *dir, const char *name, vk_file_attr_t attr)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_CREATE;
    r.dir = dir;
    r.name = name;
    r.attr = attr;
    require_true(run_fs(&r), "create done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_open(vk_file_t *dir, const char *name, vk_file_t **out)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_OPEN;
    r.dir = dir;
    r.name = name;
    r.out_file = out;
    require_true(run_fs(&r), "open done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_close(vk_file_t *file)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_CLOSE;
    r.dir = file;
    require_true(run_fs(&r), "close done");
    return (vsf_err_t)r.ret_val;
}

static intptr_t do_read(vk_file_t *file, uint8_t *buff, uint32_t size)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_READ;
    r.dir = file;
    r.buff = buff;
    r.size = size;
    require_true(run_fs(&r), "read done");
    return r.ret_val;
}

static intptr_t do_write(vk_file_t *file, uint8_t *buff, uint32_t size)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_WRITE;
    r.dir = file;
    r.buff = buff;
    r.size = size;
    require_true(run_fs(&r), "write done");
    return r.ret_val;
}

static vsf_err_t do_seek(vk_file_t *file, int64_t offset, vk_file_whence_t whence)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_SEEK;
    r.dir = file;
    r.offset = offset;
    r.whence = whence;
    require_true(run_fs(&r), "seek done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_setsize(vk_file_t *file, uint64_t sz)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_SETSIZE;
    r.dir = file;
    r.offset = (int64_t)sz;
    require_true(run_fs(&r), "setsize done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_unlink(vk_file_t *dir, const char *name)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_UNLINK;
    r.dir = dir;
    r.name = name;
    require_true(run_fs(&r), "unlink done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_rename(vk_file_t *olddir, const char *oldname, vk_file_t *newdir, const char *newname)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_RENAME;
    r.dir = olddir;
    r.name = oldname;
    r.dir2 = newdir;
    r.name2 = newname;
    require_true(run_fs(&r), "rename done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_mount(vk_file_t *dir, const vk_fs_op_t *fsop, void *fsdata)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_MOUNT;
    r.dir = dir;
    r.fsop = fsop;
    r.fsdata = fsdata;
    require_true(run_fs(&r), "mount done");
    return (vsf_err_t)r.ret_val;
}

static vsf_err_t do_unmount(vk_file_t *dir)
{
    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_UNMOUNT;
    r.dir = dir;
    require_true(run_fs(&r), "unmount done");
    return (vsf_err_t)r.ret_val;
}

dcl_vsf_peda_methods(static, fail_unmount_mount)
dcl_vsf_peda_methods(static, fail_unmount_unmount)

typedef struct {
    vk_fs_info_t info;
} dummy_subfs_t;

__vsf_component_peda_ifs_entry(fail_unmount_mount, vk_fs_mount)
{
    vsf_peda_begin();
    vk_vfs_file_t *dir = (vk_vfs_file_t *)&vsf_this;
    dummy_subfs_t *s = (dummy_subfs_t *)dir->subfs.data;
    dir->subfs.root = &s->info.root;
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(fail_unmount_unmount, vk_fs_unmount)
{
    vsf_peda_begin();
    vsf_eda_return(VSF_ERR_FAIL);
    vsf_peda_end();
}

static const vk_fs_op_t fail_unmount_fsop = {
    .fn_mount   = (vsf_peda_evthandler_t)vsf_peda_func(fail_unmount_mount),
    .fn_unmount = (vsf_peda_evthandler_t)vsf_peda_func(fail_unmount_unmount),
    .fn_rename  = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
    .fop = {
        .fn_close   = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_succeed),
        .fn_read    = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_write   = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_setsize = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_setpos  = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
    },
    .dop = {
        .fn_lookup  = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_create  = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_unlink  = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_chmod   = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
    },
};

static void test_vfs_lifecycle_and_io(void)
{
    int base_heap = fs_diff_heap_live();
    vk_file_t *root = NULL;
    require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE && root != NULL, "open root");
    uint32_t root_ref0 = vk_file_get_ref(root);

    require_true(do_create(root, "alpha.txt", VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE) == VSF_ERR_NONE, "create alpha");
    require_true(do_create(root, "alpha.txt", VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE) == VSF_ERR_ALREADY_EXISTS, "dup create");

    vk_file_t *f = NULL;
    require_true(do_open(root, "alpha.txt", &f) == VSF_ERR_NONE && f != NULL, "open alpha");
    require_true(vk_file_get_ref(f) == 2 && vk_file_get_ref(root) == root_ref0 + 1, "refcount after open");

    uint8_t wbuf[13] = "hello_vsffs!";
    uint8_t rbuf[16];
    require_true(do_write(f, wbuf, 12) == 12, "write 12");
    require_true(vk_file_tell(f) == 12 && f->size == 12, "tell & size");
    require_true(do_seek(f, -13, VSF_FILE_SEEK_CUR) == VSF_ERR_INVALID_PARAMETER, "seek negative rejected");
    require_true(do_seek(f, 0, VSF_FILE_SEEK_SET) == VSF_ERR_NONE && vk_file_tell(f) == 0, "seek 0");
    memset(rbuf, 0, sizeof(rbuf));
    require_true(do_read(f, rbuf, 12) == 12 && memcmp(rbuf, wbuf, 12) == 0, "read matches write");

    require_true(do_setsize(f, 6) == VSF_ERR_NONE && f->size == 6 && vk_file_tell(f) == 6, "setsize shrink clamps pos");
    require_true(do_setsize(f, 10) == VSF_ERR_NONE && f->size == 10, "setsize grow");
    require_true(do_seek(f, 6, VSF_FILE_SEEK_SET) == VSF_ERR_NONE, "seek 6");
    memset(rbuf, 0xFF, sizeof(rbuf));
    require_true(do_read(f, rbuf, 4) == 4 && rbuf[0] == 0 && rbuf[3] == 0, "grown bytes zeroed");

    require_true(do_rename(root, "alpha.txt", root, "beta.txt") == VSF_ERR_NONE, "rename alpha->beta");
    require_true(do_unlink(root, "beta.txt") == VSF_ERR_NONE, "deferred unlink while open");
    require_true(vk_file_get_ref(f) == 1, "ref decremented by deferred unlink");
    require_true(do_close(f) == VSF_ERR_NONE, "close frees deferred unlinked file");
    require_true(vk_file_get_ref(root) == root_ref0, "root ref restored");

    vk_file_t *missing = NULL;
    require_true(do_open(root, "beta.txt", &missing) == VSF_ERR_NOT_AVAILABLE && missing == NULL, "open missing fails");
    require_true(vk_file_get_ref(root) == root_ref0, "root ref restored after missing open");

    require_true(do_close(root) == VSF_ERR_NONE, "close root");
    require_true(fs_diff_heap_live() == base_heap, "vfs zero heap leak");
    require_true(fs_diff_frame_pool_in_use() == 0, "vfs zero frame leak");
}

static void test_memfs_mount_and_paths(void)
{
    int base_heap = fs_diff_heap_live();
    static uint8_t mem_file_buf[17] = "MEMFS_DATA_01234";
    static vk_memfs_file_t mem_children[1];
    static vk_memfs_info_t memfs;
    memset(mem_children, 0, sizeof(mem_children));
    memset(&memfs, 0, sizeof(memfs));

    mem_children[0].name = "doc.bin";
    mem_children[0].attr = VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE;
    mem_children[0].size = 16;
    mem_children[0].f.buff = mem_file_buf;

    memfs.root.name = "memroot";
    memfs.root.attr = VSF_FILE_ATTR_DIRECTORY;
    memfs.root.d.child = mem_children;
    memfs.root.d.child_num = 1;
    memfs.root.d.child_size = sizeof(vk_memfs_file_t);

    vk_file_t *root = NULL;
    require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "open root for memfs");
    require_true(do_create(root, "mnt", VSF_FILE_ATTR_DIRECTORY) == VSF_ERR_NONE, "create mnt");
    vk_file_t *mnt = NULL;
    require_true(do_open(root, "mnt", &mnt) == VSF_ERR_NONE, "open mnt");
    require_true(do_mount(mnt, &vk_memfs_op, &memfs) == VSF_ERR_NONE, "mount memfs");

    vk_file_t *doc = NULL;
    require_true(do_open(NULL, "/mnt/doc.bin", &doc) == VSF_ERR_NONE && doc != NULL, "open /mnt/doc.bin");
    uint8_t rbuf[16];
    memset(rbuf, 0, sizeof(rbuf));
    require_true(do_read(doc, rbuf, 16) == 16 && memcmp(rbuf, "MEMFS_DATA_01234", 16) == 0, "read memfs");
    require_true(do_seek(doc, 0, VSF_FILE_SEEK_SET) == VSF_ERR_NONE, "seek memfs 0");
    uint8_t patch[5] = "VSF!";
    require_true(do_write(doc, patch, 4) == 4 && memcmp(mem_file_buf, "VSF!S_DATA_01234", 16) == 0, "write memfs");

    vk_file_t *bad_sub = NULL;
    require_true(do_open(NULL, "/mnt/doc.bin/sub", &bad_sub) == VSF_ERR_INVALID_PARAMETER, "non-dir prefix rejected");

    require_true(do_close(doc) == VSF_ERR_NONE, "close doc");
    require_true(do_unmount(mnt) == VSF_ERR_NONE, "unmount memfs");
    require_true(do_close(mnt) == VSF_ERR_NONE, "close mnt");
    require_true(do_unlink(root, "mnt") == VSF_ERR_NONE, "unlink mnt after unmount");
    require_true(do_close(root) == VSF_ERR_NONE, "close root");
    require_true(fs_diff_heap_live() == base_heap, "memfs zero heap leak");
    require_true(fs_diff_frame_pool_in_use() == 0, "memfs zero frame leak");
}

static void test_malfs_cache_rw(void)
{
    typedef struct {
        __vk_malfs_info_t info;
        __implement_malfs_cache(32, 2)
    } test_malfs_t;

    static uint8_t backing[128];
    for (int i = 0; i < 128; i++) {
        backing[i] = (uint8_t)(i ^ 0x5A);
    }

    vk_mem_mal_t mem_mal;
    memset(&mem_mal, 0, sizeof(mem_mal));
    mem_mal.drv = &vk_mem_mal_drv;
    mem_mal.size = sizeof(backing);
    mem_mal.mem.buffer = backing;
    mem_mal.mem.size = sizeof(backing);
    mem_mal.blksz = 32;

    fs_runner_t r;
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_MAL_INIT;
    r.mal = &mem_mal.use_as__vk_mal_t;
    require_true(run_fs(&r) && r.ret_val == VSF_ERR_NONE, "malfs mem_mal init");

    test_malfs_t mf;
    memset(&mf, 0, sizeof(mf));
    mf.info.mal = &mem_mal.use_as__vk_mal_t;
    mf.info.block_size = 32;
    mf.info.cache.number = 2;
    mf.info.cache.nodes = mf.__cache_nodes;
    __vk_malfs_init(&mf.info);

    memset(&r, 0, sizeof(r));
    r.op = FS_OP_MALFS_READ;
    r.malfs_info = &mf.info;
    r.block_addr = 1;
    r.block_num = 1;
    r.buff = NULL;
    require_true(run_fs(&r) && r.ret_val != 0, "malfs cached read blk1");
    uint8_t *cached = (uint8_t *)r.ret_val;
    require_true(memcmp(cached, &backing[32], 32) == 0, "malfs cached blk1 data");

    uint8_t wblk[32];
    memset(wblk, 0xCC, sizeof(wblk));
    memset(&r, 0, sizeof(r));
    r.op = FS_OP_MALFS_WRITE;
    r.malfs_info = &mf.info;
    r.block_addr = 2;
    r.block_num = 1;
    r.buff = wblk;
    require_true(run_fs(&r) && r.ret_val == 32, "malfs write blk2");
    require_true(memcmp(&backing[64], wblk, 32) == 0, "malfs write blk2 persisted");
    require_true(fs_diff_frame_pool_in_use() == 0, "malfs zero frame leak");
}

static void test_concurrent_open_lock(void)
{
    int base_heap = fs_diff_heap_live();
    vk_file_t *root = NULL;
    require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "conc open root");
    require_true(do_create(root, "shared.txt", VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE) == VSF_ERR_NONE, "conc create");

    vk_file_t *f1 = NULL;
    vk_file_t *f2 = NULL;
    fs_runner_t r1, r2;
    memset(&r1, 0, sizeof(r1));
    memset(&r2, 0, sizeof(r2));
    r1.op = FS_OP_OPEN;
    r1.dir = root;
    r1.name = "shared.txt";
    r1.out_file = &f1;
    r1.eda.fn.evthandler = fs_runner_evthandler;

    r2.op = FS_OP_OPEN;
    r2.dir = root;
    r2.name = "shared.txt";
    r2.out_file = &f2;
    r2.eda.fn.evthandler = fs_runner_evthandler;

    require_true(vsf_eda_init(&r1.eda, vsf_prio_0) == VSF_ERR_NONE, "conc r1 init");
    require_true(vsf_eda_init(&r2.eda, vsf_prio_0) == VSF_ERR_NONE, "conc r2 init");
    diff_pump_all();

    require_true(r1.done && r1.ret_val == VSF_ERR_NONE && f1 != NULL, "conc r1 ok");
    require_true(r2.done && r2.ret_val == VSF_ERR_NONE && f2 != NULL, "conc r2 ok");
    require_true(f1 == f2 && vk_file_get_ref(f1) == 3, "conc refcount == 3");

    require_true(do_close(f1) == VSF_ERR_NONE, "conc close 1");
    require_true(do_close(f2) == VSF_ERR_NONE, "conc close 2");
    require_true(do_unlink(root, "shared.txt") == VSF_ERR_NONE, "conc unlink");
    require_true(do_close(root) == VSF_ERR_NONE, "conc close root");
    require_true(fs_diff_heap_live() == base_heap, "conc zero heap leak");
    require_true(fs_diff_frame_pool_in_use() == 0, "conc zero frame leak");
}

static void test_reproduce_defects(void)
{
    {
        int base_heap = fs_diff_heap_live();
        vk_file_t *root = NULL;
        require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "FS-1 open root");
        require_true(do_create(root, "uaf.txt", VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE) == VSF_ERR_NONE, "FS-1 create");
        vk_file_t *f = NULL;
        require_true(do_open(root, "uaf.txt", &f) == VSF_ERR_NONE && f != NULL, "FS-1 open");
        require_true(do_unlink(root, "uaf.txt") == VSF_ERR_NONE, "FS-1 first unlink");
        require_true(do_unlink(root, "uaf.txt") == VSF_ERR_NOT_AVAILABLE, "FS-1 second unlink returns NOT_AVAILABLE");
        require_true(do_close(f) == VSF_ERR_NONE, "FS-1 close f");
        require_true(do_close(root) == VSF_ERR_NONE, "FS-1 close root");
        require_true(fs_diff_heap_live() == base_heap, "FS-1 heap clean");
        defects_reproduced++;
    }

    {
        int base_heap = fs_diff_heap_live();
        vk_file_t *root = NULL;
        require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "FS-2 open root");
        require_true(do_create(root, "mcorrupt", VSF_FILE_ATTR_DIRECTORY) == VSF_ERR_NONE, "FS-2 create");
        vk_file_t *mnt = NULL;
        require_true(do_open(root, "mcorrupt", &mnt) == VSF_ERR_NONE, "FS-2 open mnt");
        dummy_subfs_t sub;
        memset(&sub, 0, sizeof(sub));
        fs_diff_frame_set_fail_after(0);
        vsf_err_t err = do_mount(mnt, &fail_unmount_fsop, &sub);
        fs_diff_frame_set_fail_after(-1);
        vk_vfs_file_t *vmnt = (vk_vfs_file_t *)mnt;
        require_true((err != VSF_ERR_NONE) &&
                     !(mnt->attr & VSF_VFS_FILE_ATTR_MOUNTED) &&
                     (vmnt->subfs.op == NULL) &&
                     (vmnt->subfs.data == NULL) &&
                     (vmnt->subfs.root == NULL) &&
                     (vmnt->d.child_list.head == NULL),
                     "FS-2 failed mount clears subfs union");
        require_true(do_close(mnt) == VSF_ERR_NONE, "FS-2 close mnt");
        require_true(do_unlink(root, "mcorrupt") == VSF_ERR_NONE, "FS-2 unlink mnt");
        require_true(do_close(root) == VSF_ERR_NONE, "FS-2 close root");
        require_true(fs_diff_heap_live() == base_heap, "FS-2 heap clean");
        defects_reproduced++;
    }

    {
        vk_file_t *root = NULL;
        require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "FS-3 open root");
        uint32_t before = vk_file_get_ref(root);
        vk_file_t *out = NULL;
        fs_diff_frame_set_fail_after(0);
        vsf_err_t err = do_open(root, "x", &out);
        fs_diff_frame_set_fail_after(-1);
        uint32_t after = vk_file_get_ref(root);
        require_true((err != VSF_ERR_NONE) && (after == before) && (out == NULL),
                     "FS-3 open frame exhaustion rolls back dir->ref");
        require_true(do_close(root) == VSF_ERR_NONE, "FS-3 close root");
        defects_reproduced++;
    }

    {
        int base_heap = fs_diff_heap_live();
        vk_file_t *root = NULL;
        require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "FS-4 open root");
        require_true(do_create(root, "oom.bin", VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE) == VSF_ERR_NONE, "FS-4 create");
        vk_file_t *f = NULL;
        require_true(do_open(root, "oom.bin", &f) == VSF_ERR_NONE, "FS-4 open");
        uint8_t buf[16];
        memset(buf, 0xAB, sizeof(buf));
        require_true(do_write(f, buf, 16) == 16, "FS-4 initial write");
        void *orig_param = ((vk_vfs_file_t *)f)->f.param;
        int live_before = fs_diff_heap_live();
        fs_diff_heap_set_realloc_fail_next(true);
        intptr_t wret = do_write(f, buf, 16);
        int live_after = fs_diff_heap_live();
        require_true((wret == VSF_ERR_NOT_ENOUGH_RESOURCES) &&
                     (f->size == 16) &&
                     (((vk_vfs_file_t *)f)->f.param == orig_param) &&
                     (live_after == live_before),
                     "FS-4 write realloc OOM preserves buffer and size");
        require_true(do_close(f) == VSF_ERR_NONE, "FS-4 close f");
        require_true(do_unlink(root, "oom.bin") == VSF_ERR_NONE, "FS-4 unlink");
        require_true(do_close(root) == VSF_ERR_NONE, "FS-4 close root");
        require_true(fs_diff_heap_live() == base_heap, "FS-4 heap clean");
        defects_reproduced++;
    }

    {
        int base_heap = fs_diff_heap_live();
        vk_file_t *root = NULL;
        require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "FS-5 open root");
        require_true(do_create(root, "mfail", VSF_FILE_ATTR_DIRECTORY) == VSF_ERR_NONE, "FS-5 create mfail");
        vk_file_t *mnt = NULL;
        require_true(do_open(root, "mfail", &mnt) == VSF_ERR_NONE, "FS-5 open mfail");
        dummy_subfs_t sub;
        memset(&sub, 0, sizeof(sub));
        require_true(do_mount(mnt, &fail_unmount_fsop, &sub) == VSF_ERR_NONE, "FS-5 mount");
        vsf_err_t uerr = do_unmount(mnt);
        require_true(uerr == VSF_ERR_FAIL,
                     "FS-5 __vk_vfs_unmount propagates subfs VSF_ERR_FAIL");
        require_true(do_close(mnt) == VSF_ERR_NONE, "FS-5 close mnt");
        require_true(do_unlink(root, "mfail") == VSF_ERR_NONE, "FS-5 unlink mfail");
        require_true(do_close(root) == VSF_ERR_NONE, "FS-5 close root");
        require_true(fs_diff_heap_live() == base_heap, "FS-5 heap clean");
        defects_reproduced++;
    }

    {
        int base_heap = fs_diff_heap_live();
        vk_file_t *root = NULL;
        require_true(do_open(NULL, "/", &root) == VSF_ERR_NONE, "FS-6 open root");
        require_true(do_create(root, "slash.txt", VSF_FILE_ATTR_READ) == VSF_ERR_NONE, "FS-6 create");
        vk_file_t *f_ok = NULL;
        vk_file_t *f_dup = NULL;
        require_true(do_open(NULL, "/slash.txt", &f_ok) == VSF_ERR_NONE && f_ok != NULL, "FS-6 single slash ok");
        vsf_err_t dup_err = do_open(NULL, "//slash.txt", &f_dup);
        require_true(dup_err == VSF_ERR_NONE && f_dup == f_ok,
                     "FS-6 consecutive slash '//slash.txt' resolves");
        require_true(do_close(f_dup) == VSF_ERR_NONE, "FS-6 close dup");
        require_true(do_close(f_ok) == VSF_ERR_NONE, "FS-6 close");
        require_true(do_unlink(root, "slash.txt") == VSF_ERR_NONE, "FS-6 unlink");
        require_true(do_close(root) == VSF_ERR_NONE, "FS-6 close root");
        require_true(fs_diff_heap_live() == base_heap, "FS-6 heap clean");
        defects_reproduced++;
    }

    {
        uint8_t *buf = malloc(8);
        memset(buf, 0x11, 8);
        vk_memfs_file_t mf;
        memset(&mf, 0, sizeof(mf));
        mf.attr = VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE;
        mf.size = 8;
        mf.f.buff = buf;
        vk_memfs_setpos(&mf, 16);
        uint8_t out[8];
        require_true(vk_memfs_read(&mf, out, 4) == 0, "FS-7 memfs_read pos>size returns 0");
        require_true(vk_memfs_write(&mf, out, 4) == 0, "FS-7 memfs_write pos>size returns 0");
        free(buf);
        defects_reproduced++;
    }
}

int main(void)
{
    diff_os_init();
    test_vfs_lifecycle_and_io();
    test_memfs_mount_and_paths();
    test_malfs_cache_rw();
    test_concurrent_open_lock();
    test_reproduce_defects();
    printf("PASS: fs_diff checks=%d defects_reproduced=%d\n", checks_passed, defects_reproduced);
    return 0;
}
