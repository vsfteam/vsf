#define __VSF_ELFLOADER_CLASS_INHERIT__
#define __VSF_LOADER_CLASS_INHERIT__
#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdlib.h>
#include <string.h>

typedef struct mem_elf_target_t {
    vsf_loader_target_t target;
    const uint8_t *buf;
    uint32_t size;
    bool fail_on_offset;
    uint32_t fail_offset;
} mem_elf_target_t;

static int s_live_ram = 0;
static int s_live_vplt = 0;

static void *__test_heap_malloc(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, uint32_t size, uint32_t alignment)
{
    (void)loader;
    (void)attr;
    (void)alignment;
    void *p = calloc(1, (size_t)size);
    if (p != NULL) {
        s_live_ram++;
    }
    return p;
}

static void __test_heap_free(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, void *buffer)
{
    (void)loader;
    (void)attr;
    if (buffer != NULL) {
        s_live_ram--;
        free(buffer);
    }
}

static const vsf_loader_heap_op_t s_test_heap_op = {
    .fn_malloc = __test_heap_malloc,
    .fn_free   = __test_heap_free,
};

static void *__test_alloc_vplt(int size)
{
    void *p = calloc(1, (size_t)size);
    if (p != NULL) {
        s_live_vplt++;
    }
    return p;
}

static void __test_free_vplt(void *vplt)
{
    if (vplt != NULL) {
        s_live_vplt--;
        free(vplt);
    }
}

static uint32_t __mem_target_read(vsf_loader_target_t *t, uint32_t offset, void *buffer, uint32_t size)
{
    mem_elf_target_t *mt = (mem_elf_target_t *)t;
    if (mt->fail_on_offset && (offset == mt->fail_offset)) {
        return 0u;
    }
    if ((offset > mt->size) || (size > mt->size - offset)) {
        return 0u;
    }
    memcpy(buffer, mt->buf + offset, size);
    return size;
}

static int s_init1_calls = 0;
static int s_fini1_calls = 0;
static int s_init2_calls = 0;
static int s_fini2_calls = 0;

static void __init_fn_1(void) { s_init1_calls++; }
static void __fini_fn_1(void) { s_fini1_calls++; }
static void __init_fn_2(void) { s_init2_calls++; }
static void __fini_fn_2(void) { s_fini2_calls++; }

static void __init_elf_hdr(Elf_Hdr *ehdr)
{
    memset(ehdr, 0, sizeof(*ehdr));
    ehdr->e_ident[EI_MAG0] = ELFMAG0;
    ehdr->e_ident[EI_MAG1] = ELFMAG1;
    ehdr->e_ident[EI_MAG2] = ELFMAG2;
    ehdr->e_ident[EI_MAG3] = ELFMAG3;
    ehdr->e_ident[EI_CLASS] = (sizeof(Elf_Addr) == 8) ? ELFCLASS64 : ELFCLASS32;
    ehdr->e_ident[EI_DATA] = ELFDATA2LSB;
    ehdr->e_ident[EI_VERSION] = EV_CURRENT;
    ehdr->e_type = ET_DYN;
    ehdr->e_version = EV_CURRENT;
    ehdr->e_ehsize = sizeof(Elf_Hdr);
    ehdr->e_phentsize = sizeof(Elf_Phdr);
    ehdr->e_shentsize = sizeof(Elf_Shdr);
}

typedef struct synthetic_initfini_elf_t {
    Elf_Hdr ehdr;
    Elf_Phdr phdrs[2];
    void (*init_arr[1])(void);
    void (*fini_arr[1])(void);
    Elf_Dyn dyn[7];
} synthetic_initfini_elf_t;

static void __build_initfini_elf(synthetic_initfini_elf_t *img, void (*init_fn)(void), void (*fini_fn)(void), bool with_arrays)
{
    memset(img, 0, sizeof(*img));
    __init_elf_hdr(&img->ehdr);
    img->ehdr.e_phoff = (Elf_Off)offsetof(synthetic_initfini_elf_t, phdrs);
    img->ehdr.e_phnum = 2u;

    uint32_t payload_off = (uint32_t)offsetof(synthetic_initfini_elf_t, init_arr);
    uint32_t payload_sz = (uint32_t)(sizeof(*img) - payload_off);

    img->phdrs[0].p_type = PT_LOAD;
    img->phdrs[0].p_offset = payload_off;
    img->phdrs[0].p_vaddr = 0u;
    img->phdrs[0].p_filesz = payload_sz;
    img->phdrs[0].p_memsz = payload_sz;
    img->phdrs[0].p_flags = PF_R | PF_W | PF_X;

    img->phdrs[1].p_type = PT_DYNAMIC;
    img->phdrs[1].p_offset = (Elf_Off)offsetof(synthetic_initfini_elf_t, dyn);
    img->phdrs[1].p_vaddr = (Elf_Addr)(offsetof(synthetic_initfini_elf_t, dyn) - payload_off);
    img->phdrs[1].p_filesz = sizeof(img->dyn);
    img->phdrs[1].p_memsz = sizeof(img->dyn);

    img->init_arr[0] = init_fn;
    img->fini_arr[0] = fini_fn;

    int idx = 0;
    img->dyn[idx].d_tag = DT_STRTAB;
    img->dyn[idx++].d_un.d_ptr = 0u;
    img->dyn[idx].d_tag = DT_SYMTAB;
    img->dyn[idx++].d_un.d_ptr = 0u;
    if (with_arrays) {
        img->dyn[idx].d_tag = DT_INIT_ARRAY;
        img->dyn[idx++].d_un.d_ptr = 0u;
        img->dyn[idx].d_tag = DT_INIT_ARRAYSZ;
        img->dyn[idx++].d_un.d_val = sizeof(img->init_arr);
        img->dyn[idx].d_tag = DT_FINI_ARRAY;
        img->dyn[idx++].d_un.d_ptr = (Elf_Addr)(offsetof(synthetic_initfini_elf_t, fini_arr) - payload_off);
        img->dyn[idx].d_tag = DT_FINI_ARRAYSZ;
        img->dyn[idx++].d_un.d_val = sizeof(img->fini_arr);
    }
    img->dyn[idx].d_tag = DT_NULL;
}

typedef struct synthetic_sym_elf_t {
    Elf_Hdr ehdr;
    Elf_Phdr phdr;
    Elf_Shdr shdrs[4];
    char shstrtab[32];
    char dynstr[16];
    Elf_Sym dynsym[2];
    uint8_t text_code[8];
} synthetic_sym_elf_t;

static void __build_sym_elf(synthetic_sym_elf_t *img, bool include_dyn_sections)
{
    memset(img, 0, sizeof(*img));
    __init_elf_hdr(&img->ehdr);
    img->ehdr.e_phoff = (Elf_Off)offsetof(synthetic_sym_elf_t, phdr);
    img->ehdr.e_phnum = 1u;
    img->ehdr.e_shoff = (Elf_Off)offsetof(synthetic_sym_elf_t, shdrs);
    img->ehdr.e_shstrndx = 1u;

    img->phdr.p_type = PT_LOAD;
    img->phdr.p_offset = (Elf_Off)offsetof(synthetic_sym_elf_t, text_code);
    img->phdr.p_vaddr = 0u;
    img->phdr.p_filesz = sizeof(img->text_code);
    img->phdr.p_memsz = sizeof(img->text_code);
    img->phdr.p_flags = PF_R | PF_W | PF_X;

    /* shstrtab layout: "\0.shstrtab\0.dynstr\0.dynsym\0" */
    memcpy(img->shstrtab, "\0.shstrtab\0.dynstr\0.dynsym\0", 27);
    img->shdrs[1].sh_name = 1u;
    img->shdrs[1].sh_type = SHT_STRTAB;
    img->shdrs[1].sh_offset = (Elf_Off)offsetof(synthetic_sym_elf_t, shstrtab);
    img->shdrs[1].sh_size = sizeof(img->shstrtab);

    if (include_dyn_sections) {
        img->ehdr.e_shnum = 4u;
        memcpy(img->dynstr, "\0foo\0", 5);
        img->shdrs[2].sh_name = 11u; /* ".dynstr" */
        img->shdrs[2].sh_type = SHT_STRTAB;
        img->shdrs[2].sh_offset = (Elf_Off)offsetof(synthetic_sym_elf_t, dynstr);
        img->shdrs[2].sh_size = sizeof(img->dynstr);

        img->shdrs[3].sh_name = 19u; /* ".dynsym" */
        img->shdrs[3].sh_type = SHT_DYNSYM;
        img->shdrs[3].sh_offset = (Elf_Off)offsetof(synthetic_sym_elf_t, dynsym);
        img->shdrs[3].sh_size = sizeof(img->dynsym);

        img->dynsym[1].st_name = 1u;
        img->dynsym[1].st_info = (unsigned char)((STB_GLOBAL << 4) | STT_FUNC);
        img->dynsym[1].st_value = 0u;
        img->dynsym[1].st_size = 4u;
    } else {
        img->ehdr.e_shnum = 2u;
    }
}

static void __test_elfloader_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    s_live_ram = 0;
    s_live_vplt = 0;

    switch (case_idx) {
    case 0: {
        s_init1_calls = 0;
        s_fini1_calls = 0;
        s_init2_calls = 0;
        s_fini2_calls = 0;

        synthetic_initfini_elf_t img1, img2, img_noarr;
        __build_initfini_elf(&img1, __init_fn_1, __fini_fn_1, true);
        __build_initfini_elf(&img2, __init_fn_2, __fini_fn_2, true);
        __build_initfini_elf(&img_noarr, NULL, NULL, false);

        vsf_elfloader_t loader;
        memset(&loader, 0, sizeof(loader));
        loader.heap_op = &s_test_heap_op;
        loader.op = &vsf_elfloader_op;

        mem_elf_target_t mt = {
            .target = { .fn_read = __mem_target_read },
            .buf = (const uint8_t *)&img1,
            .size = (uint32_t)sizeof(img1),
        };
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_load(&loader, &mt.target), 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_call_init_array(&loader), 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_call_init_array(&loader), 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_init1_calls, 1);
        vsf_elfloader_call_fini_array(&loader);
        vsf_elfloader_call_fini_array(&loader);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_fini1_calls, 1);

        vsf_elfloader_cleanup(&loader);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_ram, 0);

        /* Reload image 2 on the same loader: cleared initarr_done/finiarr_done must let init2/fini2 execute */
        mt.buf = (const uint8_t *)&img2;
        mt.size = (uint32_t)sizeof(img2);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_load(&loader, &mt.target), 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_call_init_array(&loader), 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_init2_calls, 1);
        vsf_elfloader_call_fini_array(&loader);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_fini2_calls, 1);

        /* Reload image without init/fini arrays without zeroing loader: old pointers must be cleared */
        vsf_elfloader_cleanup(&loader);
        mt.buf = (const uint8_t *)&img_noarr;
        mt.size = (uint32_t)sizeof(img_noarr);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_load(&loader, &mt.target), 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_call_init_array(&loader), 0);
        vsf_elfloader_call_fini_array(&loader);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_init2_calls, 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_fini2_calls, 1);

        vsf_elfloader_cleanup(&loader);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_ram, 0);
        break;
    }
    case 1: {
        synthetic_sym_elf_t img;
        __build_sym_elf(&img, false);

        vsf_elfloader_t loader;
        memset(&loader, 0, sizeof(loader));
        loader.heap_op = &s_test_heap_op;
        loader.op = &vsf_elfloader_op;
        loader.alloc_vplt = __test_alloc_vplt;
        loader.free_vplt = __test_free_vplt;

        mem_elf_target_t mt = {
            .target = { .fn_read = __mem_target_read, .name = "nosym.so" },
            .buf = (const uint8_t *)&img,
            .size = (uint32_t)sizeof(img),
        };
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_load(&loader, &mt.target), 0);
        VSF_TEST_ASSERT_CTX(ctx, loader.vplt_out == NULL);
        vsf_elfloader_cleanup(&loader);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_ram, 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_vplt, 0);
        break;
    }
    case 2: {
        synthetic_sym_elf_t img;
        __build_sym_elf(&img, true);

        vsf_elfloader_t loader;
        memset(&loader, 0, sizeof(loader));
        loader.heap_op = &s_test_heap_op;
        loader.op = &vsf_elfloader_op;
        loader.alloc_vplt = __test_alloc_vplt;
        loader.free_vplt = __test_free_vplt;

        /* Fail on reading symbol name from .dynstr + sym.st_name */
        mem_elf_target_t mt = {
            .target = { .fn_read = __mem_target_read, .name = "symfail.so" },
            .buf = (const uint8_t *)&img,
            .size = (uint32_t)sizeof(img),
            .fail_on_offset = true,
            .fail_offset = (uint32_t)offsetof(synthetic_sym_elf_t, dynstr) + img.dynsym[1].st_name,
        };
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_elfloader_load(&loader, &mt.target), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_ram, 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_vplt, 0);
        VSF_TEST_ASSERT_CTX(ctx, loader.vplt_out == NULL);
        break;
    }
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_elfloader = {
    .name          = "service.unit.elfloader",
    .tags          = "unit,service,elfloader",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_elfloader_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_elfloader);
