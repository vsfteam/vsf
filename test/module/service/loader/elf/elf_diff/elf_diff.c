#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_ELFLOADER_CLASS_INHERIT__
#include "service/loader/vsf_loader.h"

#define MAX_CB_NUM      3
#define MAX_LOG_LEN     32

typedef void (*cb_fn_t)(void);

typedef struct test_elf_image_t {
    Elf_Hdr ehdr;
    Elf_Phdr phdrs[2];
    Elf_Dyn dyns[8];
    Elf_Shdr shdrs[2];
    char shstrtab[16];
    uint8_t load_seg[256];
} test_elf_image_t;

typedef struct mem_target_ctx_t {
    const uint8_t *data;
    uint32_t size;
} mem_target_ctx_t;

static int g_init_log[MAX_LOG_LEN];
static int g_init_log_len = 0;
static int g_fini_log[MAX_LOG_LEN];
static int g_fini_log_len = 0;
static int g_live_allocs = 0;

static void reset_cb_logs(void)
{
    g_init_log_len = 0;
    g_fini_log_len = 0;
}

static void record_init(int id)
{
    if (g_init_log_len < MAX_LOG_LEN) {
        g_init_log[g_init_log_len++] = id;
    }
}

static void record_fini(int id)
{
    if (g_fini_log_len < MAX_LOG_LEN) {
        g_fini_log[g_fini_log_len++] = id;
    }
}

static void init_cb_0(void) { record_init(0); }
static void init_cb_1(void) { record_init(1); }
static void init_cb_2(void) { record_init(2); }
static void fini_cb_0(void) { record_fini(0); }
static void fini_cb_1(void) { record_fini(1); }
static void fini_cb_2(void) { record_fini(2); }

static const cb_fn_t g_init_cbs[MAX_CB_NUM] = { init_cb_0, init_cb_1, init_cb_2 };
static const cb_fn_t g_fini_cbs[MAX_CB_NUM] = { fini_cb_0, fini_cb_1, fini_cb_2 };

static void * test_heap_malloc(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, uint32_t size, uint32_t alignment)
{
    (void)loader;
    (void)attr;
    (void)alignment;
    void *p = calloc(1, size ? (size_t)size : 1u);
    if (p != NULL) {
        g_live_allocs++;
    }
    return p;
}

static void test_heap_free(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, void *buffer)
{
    (void)loader;
    (void)attr;
    if (buffer != NULL) {
        g_live_allocs--;
        free(buffer);
    }
}

static const vsf_loader_heap_op_t g_test_heap_op = {
    .fn_malloc = test_heap_malloc,
    .fn_free = test_heap_free,
};

void * vsf_arch_alloc_exe(uint_fast32_t size)
{
    return calloc(1, size ? (size_t)size : 1u);
}

void vsf_arch_free_exe(void *ptr)
{
    free(ptr);
}

static uint32_t mem_target_read(vsf_loader_target_t *target, uint32_t offset, void *buffer, uint32_t size)
{
    mem_target_ctx_t *ctx = (mem_target_ctx_t *)target->object;
    if (offset >= ctx->size) {
        return 0;
    }
    uint32_t avail = ctx->size - offset;
    uint32_t n = (size < avail) ? size : avail;
    memcpy(buffer, ctx->data + offset, n);
    return n;
}

static void build_elf_image(test_elf_image_t *img, uint32_t num_init, uint32_t num_fini)
{
    memset(img, 0, sizeof(*img));

    img->ehdr.e_ident[EI_MAG0] = ELFMAG0;
    img->ehdr.e_ident[EI_MAG1] = ELFMAG1;
    img->ehdr.e_ident[EI_MAG2] = ELFMAG2;
    img->ehdr.e_ident[EI_MAG3] = ELFMAG3;
#ifdef __VSF64__
    img->ehdr.e_ident[EI_CLASS] = ELFCLASS64;
#else
    img->ehdr.e_ident[EI_CLASS] = ELFCLASS32;
#endif
    img->ehdr.e_ident[EI_DATA] = ELFDATA2LSB;
    img->ehdr.e_ident[EI_VERSION] = EV_CURRENT;
    img->ehdr.e_type = ET_DYN;
    img->ehdr.e_version = EV_CURRENT;
    img->ehdr.e_ehsize = sizeof(Elf_Hdr);
    img->ehdr.e_phoff = (Elf_Off)offsetof(test_elf_image_t, phdrs);
    img->ehdr.e_phentsize = sizeof(Elf_Phdr);
    img->ehdr.e_phnum = 2;
    img->ehdr.e_shoff = (Elf_Off)offsetof(test_elf_image_t, shdrs);
    img->ehdr.e_shentsize = sizeof(Elf_Shdr);
    img->ehdr.e_shnum = 2;
    img->ehdr.e_shstrndx = 1;

    uint32_t init_off = 32;
    uint32_t fini_off = 96;
    for (uint32_t i = 0; i < num_init; i++) {
        cb_fn_t fn = g_init_cbs[i];
        memcpy(img->load_seg + init_off + i * sizeof(cb_fn_t), &fn, sizeof(cb_fn_t));
    }
    for (uint32_t i = 0; i < num_fini; i++) {
        cb_fn_t fn = g_fini_cbs[i];
        memcpy(img->load_seg + fini_off + i * sizeof(cb_fn_t), &fn, sizeof(cb_fn_t));
    }

    img->phdrs[0].p_type = PT_LOAD;
    img->phdrs[0].p_flags = PF_R | PF_W;
    img->phdrs[0].p_offset = (Elf_Off)offsetof(test_elf_image_t, load_seg);
    img->phdrs[0].p_vaddr = 0;
    img->phdrs[0].p_filesz = sizeof(img->load_seg);
    img->phdrs[0].p_memsz = sizeof(img->load_seg);

    int d = 0;
    img->dyns[d].d_tag = DT_SYMTAB;
    img->dyns[d++].d_un.d_ptr = 0;
    img->dyns[d].d_tag = DT_STRTAB;
    img->dyns[d++].d_un.d_ptr = 0;
    if (num_init > 0) {
        img->dyns[d].d_tag = DT_INIT_ARRAY;
        img->dyns[d++].d_un.d_ptr = init_off;
        img->dyns[d].d_tag = DT_INIT_ARRAYSZ;
        img->dyns[d++].d_un.d_val = num_init * sizeof(cb_fn_t);
    }
    if (num_fini > 0) {
        img->dyns[d].d_tag = DT_FINI_ARRAY;
        img->dyns[d++].d_un.d_ptr = fini_off;
        img->dyns[d].d_tag = DT_FINI_ARRAYSZ;
        img->dyns[d++].d_un.d_val = num_fini * sizeof(cb_fn_t);
    }
    img->dyns[d].d_tag = DT_NULL;
    img->dyns[d++].d_un.d_val = 0;

    img->phdrs[1].p_type = PT_DYNAMIC;
    img->phdrs[1].p_offset = (Elf_Off)offsetof(test_elf_image_t, dyns);
    img->phdrs[1].p_filesz = (Elf_Word)(d * (int)sizeof(Elf_Dyn));
    img->phdrs[1].p_memsz = img->phdrs[1].p_filesz;

    memcpy(img->shstrtab, "\0.shstrtab", 11);
    img->shdrs[1].sh_name = 1;
    img->shdrs[1].sh_type = SHT_STRTAB;
    img->shdrs[1].sh_offset = (Elf_Off)offsetof(test_elf_image_t, shstrtab);
    img->shdrs[1].sh_size = sizeof(img->shstrtab);
}

static int check_seq(const char *label, const int *actual, int actual_len, const int *expect, int expect_len)
{
    if (actual_len != expect_len) {
        fprintf(stderr, "FAIL [%s]: len expect=%d actual=%d\n", label, expect_len, actual_len);
        return 1;
    }
    for (int i = 0; i < expect_len; i++) {
        if (actual[i] != expect[i]) {
            fprintf(stderr, "FAIL [%s]: idx %d expect=%d actual=%d\n", label, i, expect[i], actual[i]);
            return 1;
        }
    }
    return 0;
}

static int test_witnesses(void)
{
    test_elf_image_t img;
    mem_target_ctx_t ctx = { (const uint8_t *)&img, (uint32_t)sizeof(img) };
    vsf_loader_target_t target = {
        .object = (uintptr_t)&ctx,
        .name = "sample.elf",
        .support_xip = false,
        .fn_read = mem_target_read,
    };
    vsf_elfloader_t loader;
    memset(&loader, 0, sizeof(loader));
    loader.heap_op = &g_test_heap_op;
    loader.op = &vsf_elfloader_op;

    const int exp_init_2[2] = { 0, 1 };
    const int exp_fini_2[2] = { 1, 0 };

    build_elf_image(&img, 2, 2);
    reset_cb_logs();
    if (vsf_elfloader_load(&loader, &target) != 0) {
        fprintf(stderr, "FAIL: cycle 1 load\n");
        return 1;
    }
    vsf_elfloader_call_fini_array(&loader);
    if (check_seq("c1_fini_before_init", g_fini_log, g_fini_log_len, NULL, 0)) {
        return 1;
    }
    vsf_elfloader_call_init_array(&loader);
    vsf_elfloader_call_init_array(&loader);
    if (check_seq("c1_init_once", g_init_log, g_init_log_len, exp_init_2, 2)) {
        return 1;
    }
    vsf_elfloader_call_fini_array(&loader);
    vsf_elfloader_call_fini_array(&loader);
    if (check_seq("c1_fini_once_rev", g_fini_log, g_fini_log_len, exp_fini_2, 2)) {
        return 1;
    }
    vsf_elfloader_cleanup(&loader);
    if (g_live_allocs != 0) {
        fprintf(stderr, "FAIL: c1 live_allocs=%d\n", g_live_allocs);
        return 1;
    }

    reset_cb_logs();
    if (vsf_elfloader_load(&loader, &target) != 0) {
        fprintf(stderr, "FAIL: cycle 2 load\n");
        return 1;
    }
    vsf_elfloader_call_fini_array(&loader);
    if (check_seq("c2_fini_before_init", g_fini_log, g_fini_log_len, NULL, 0)) {
        return 1;
    }
    vsf_elfloader_call_init_array(&loader);
    vsf_elfloader_call_init_array(&loader);
    if (check_seq("c2_init_once", g_init_log, g_init_log_len, exp_init_2, 2)) {
        vsf_elfloader_cleanup(&loader);
        return 1;
    }
    vsf_elfloader_call_fini_array(&loader);
    vsf_elfloader_call_fini_array(&loader);
    if (check_seq("c2_fini_once_rev", g_fini_log, g_fini_log_len, exp_fini_2, 2)) {
        vsf_elfloader_cleanup(&loader);
        return 1;
    }
    vsf_elfloader_cleanup(&loader);
    if (g_live_allocs != 0) {
        fprintf(stderr, "FAIL: c2 live_allocs=%d\n", g_live_allocs);
        return 1;
    }

    build_elf_image(&img, 0, 0);
    reset_cb_logs();
    if (vsf_elfloader_load(&loader, &target) != 0) {
        fprintf(stderr, "FAIL: cycle 3 load\n");
        return 1;
    }
    vsf_elfloader_call_init_array(&loader);
    vsf_elfloader_call_fini_array(&loader);
    if (check_seq("c3_empty_init", g_init_log, g_init_log_len, NULL, 0) ||
        check_seq("c3_empty_fini", g_fini_log, g_fini_log_len, NULL, 0)) {
        vsf_elfloader_cleanup(&loader);
        return 1;
    }
    vsf_elfloader_cleanup(&loader);
    if (g_live_allocs != 0) {
        fprintf(stderr, "FAIL: c3 live_allocs=%d\n", g_live_allocs);
        return 1;
    }

    return 0;
}

static uint32_t g_rng = 0x51A7BEEFu;
static uint32_t rng_next(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

static int test_random_diff(void)
{
    test_elf_image_t img;
    mem_target_ctx_t ctx = { (const uint8_t *)&img, (uint32_t)sizeof(img) };
    vsf_loader_target_t target = {
        .object = (uintptr_t)&ctx,
        .name = "rand.elf",
        .support_xip = false,
        .fn_read = mem_target_read,
    };
    vsf_elfloader_t loader;
    memset(&loader, 0, sizeof(loader));
    loader.heap_op = &g_test_heap_op;
    loader.op = &vsf_elfloader_op;

    bool ref_loaded = false;
    uint32_t ref_num_init = 0;
    uint32_t ref_num_fini = 0;
    bool ref_init_done = false;
    bool ref_fini_done = false;
    int ref_init_log[MAX_CB_NUM];
    int ref_init_len = 0;
    int ref_fini_log[MAX_CB_NUM];
    int ref_fini_len = 0;
    int full_cycles = 0;
    int total_loads = 0;

    for (int step = 0; step < 5000; step++) {
        uint32_t r = rng_next();
        if (!ref_loaded) {
            uint32_t ni = r % (MAX_CB_NUM + 1);
            uint32_t nf = (r >> 8) % (MAX_CB_NUM + 1);
            build_elf_image(&img, ni, nf);
            reset_cb_logs();
            if (vsf_elfloader_load(&loader, &target) != 0) {
                fprintf(stderr, "FAIL: rand load step=%d\n", step);
                return 1;
            }
            ref_loaded = true;
            ref_num_init = ni;
            ref_num_fini = nf;
            ref_init_done = false;
            ref_fini_done = false;
            ref_init_len = 0;
            ref_fini_len = 0;
            total_loads++;
        } else {
            uint32_t op = r % 4;
            if (op == 0) {
                vsf_elfloader_call_init_array(&loader);
                if ((ref_num_init > 0) && !ref_init_done) {
                    ref_init_done = true;
                    for (uint32_t i = 0; i < ref_num_init; i++) {
                        ref_init_log[ref_init_len++] = (int)i;
                    }
                }
            } else if (op == 1) {
                vsf_elfloader_call_fini_array(&loader);
                if ((ref_num_fini > 0) && ref_init_done && !ref_fini_done) {
                    ref_fini_done = true;
                    for (uint32_t i = ref_num_fini; i > 0; i--) {
                        ref_fini_log[ref_fini_len++] = (int)(i - 1);
                    }
                }
            } else if (op == 2) {
                if (ref_init_done && ref_fini_done) {
                    full_cycles++;
                }
                vsf_elfloader_cleanup(&loader);
                reset_cb_logs();
                ref_loaded = false;
                ref_num_init = 0;
                ref_num_fini = 0;
                ref_init_done = false;
                ref_fini_done = false;
                ref_init_len = 0;
                ref_fini_len = 0;
            } else {
                vsf_elfloader_call_init_array(&loader);
                if ((ref_num_init > 0) && !ref_init_done) {
                    ref_init_done = true;
                    for (uint32_t i = 0; i < ref_num_init; i++) {
                        ref_init_log[ref_init_len++] = (int)i;
                    }
                }
                vsf_elfloader_call_fini_array(&loader);
                if ((ref_num_fini > 0) && ref_init_done && !ref_fini_done) {
                    ref_fini_done = true;
                    for (uint32_t i = ref_num_fini; i > 0; i--) {
                        ref_fini_log[ref_fini_len++] = (int)(i - 1);
                    }
                }
            }
        }

        if (check_seq("rand_init", g_init_log, g_init_log_len, ref_init_log, ref_init_len) ||
            check_seq("rand_fini", g_fini_log, g_fini_log_len, ref_fini_log, ref_fini_len)) {
            fprintf(stderr, "FAIL: mismatch at step=%d loads=%d full_cycles=%d\n", step, total_loads, full_cycles);
            if (ref_loaded) {
                vsf_elfloader_cleanup(&loader);
            }
            return 1;
        }
        if (g_live_allocs != (ref_loaded ? 1 : 0)) {
            fprintf(stderr, "FAIL: live_allocs=%d loaded=%d step=%d\n", g_live_allocs, (int)ref_loaded, step);
            return 1;
        }
    }

    if (ref_loaded) {
        vsf_elfloader_cleanup(&loader);
    }
    if (g_live_allocs != 0) {
        fprintf(stderr, "FAIL: leak live_allocs=%d\n", g_live_allocs);
        return 1;
    }
    if (full_cycles < 50) {
        fprintf(stderr, "FAIL: insufficient full_cycles=%d\n", full_cycles);
        return 1;
    }
    printf("PASS: elf_diff (witnesses + 5000 random steps, loads=%d, full_cycles=%d)\n", total_loads, full_cycles);
    return 0;
}

int main(void)
{
    if (test_witnesses() != 0) {
        return 1;
    }
    if (test_random_diff() != 0) {
        return 1;
    }
    return 0;
}
