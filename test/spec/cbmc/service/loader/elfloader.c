/* Direct-link CBMC proof for VSF service/loader/elf/vsf_elfloader.c:
 * Cases 0..1: Cleanup and reload reset all 6 initarr/finiarr fields.
 * Cases 2..4: Missing .dynstr and/or .dynsym never reads uninit stack offsets.
 * Cases 5..6: Symbol read failure in .dynstr (pass 1 / pass 2) cleans up.
 * Case  7:    Valid symbol table load + cleanup leaks 0 ram/vplt.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_ELFLOADER_CLASS_INHERIT__
#define __VSF_LOADER_CLASS_INHERIT__
#include "service/loader/vsf_loader.h"

#ifndef VSF_CBMC_ELF_CASE
#define VSF_CBMC_ELF_CASE 0
#endif

void *memchr(const void *s, int c, size_t n)
{
    const uint8_t *p = (const uint8_t *)s;
    uint8_t target = (uint8_t)c;
    for (size_t i = 0u; i < n; i++) {
        if (p[i] == target) {
            return (void *)(p + i);
        }
    }
    return NULL;
}

typedef struct synthetic_initfini_elf_t {
    Elf_Hdr ehdr;
    Elf_Phdr phdrs[2];
    void (*init_arr[1])(void);
    void (*fini_arr[1])(void);
    Elf_Dyn dyn[7];
} synthetic_initfini_elf_t;

typedef struct synthetic_sym_elf_t {
    Elf_Hdr ehdr;
    Elf_Phdr phdr;
    Elf_Shdr shdrs[4];
    char shstrtab[24];
    char dynstr[16];
    Elf_Sym dynsym[2];
    uint8_t text_code[8];
} synthetic_sym_elf_t;

typedef union cbmc_elf_buf_t {
    uint32_t align_word;
    uint8_t bytes[128];
} cbmc_elf_buf_t;

static cbmc_elf_buf_t s_ram_buf;
static cbmc_elf_buf_t s_vplt_buf;
static bool s_ram_used;
static bool s_vplt_used;
static uint32_t s_live_ram;
static uint32_t s_live_vplt;
static uint32_t s_init1_calls;
static uint32_t s_fini1_calls;
static uint32_t s_init2_calls;
static uint32_t s_fini2_calls;
static uint8_t s_fail_hits_seen;

static void *__test_heap_malloc(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, uint32_t size, uint32_t alignment)
{
    (void)loader;
    (void)attr;
    (void)alignment;
    __CPROVER_assert(!s_ram_used && size <= sizeof(s_ram_buf.bytes), "ram fits single slot");
    s_ram_used = true;
    s_live_ram++;
    return s_ram_buf.bytes;
}

static void __test_heap_free(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, void *buffer)
{
    (void)loader;
    (void)attr;
    if (buffer != NULL) {
        __CPROVER_assert(buffer == s_ram_buf.bytes && s_ram_used, "free valid ram slot");
        s_ram_used = false;
        s_live_ram--;
    }
}

static const vsf_loader_heap_op_t s_test_heap_op = {
    .fn_malloc = __test_heap_malloc,
    .fn_free   = __test_heap_free,
};

static void *__test_alloc_vplt(int size)
{
    __CPROVER_assert(!s_vplt_used && size > 0 && (uint32_t)size <= sizeof(s_vplt_buf.bytes),
                     "vplt fits single slot");
    s_vplt_used = true;
    s_live_vplt++;
    return s_vplt_buf.bytes;
}

static void __test_free_vplt(void *vplt)
{
    if (vplt != NULL) {
        __CPROVER_assert(vplt == s_vplt_buf.bytes && s_vplt_used, "free valid vplt slot");
        s_vplt_used = false;
        s_live_vplt--;
    }
}

static void __assert_initfini_reset(const vsf_elfloader_t *loader)
{
    __CPROVER_assert(loader->initarr == NULL, "initarr reset to NULL");
    __CPROVER_assert(loader->finiarr == NULL, "finiarr reset to NULL");
    __CPROVER_assert(loader->initarr_sz == 0u, "initarr_sz reset to 0");
    __CPROVER_assert(loader->finiarr_sz == 0u, "finiarr_sz reset to 0");
    __CPROVER_assert(!loader->initarr_done, "initarr_done reset to false");
    __CPROVER_assert(!loader->finiarr_done, "finiarr_done reset to false");
}

#define ELF_HDR_INIT(_phoff, _phnum, _shoff, _shnum, _shstrndx) { \
    .e_ident = { ELFMAG0, ELFMAG1, ELFMAG2, ELFMAG3, ELFCLASS32, ELFDATA2LSB, EV_CURRENT }, \
    .e_type = ET_DYN, \
    .e_version = EV_CURRENT, \
    .e_phoff = (_phoff), \
    .e_shoff = (_shoff), \
    .e_ehsize = sizeof(Elf_Hdr), \
    .e_phentsize = sizeof(Elf_Phdr), \
    .e_phnum = (_phnum), \
    .e_shentsize = sizeof(Elf_Shdr), \
    .e_shnum = (_shnum), \
    .e_shstrndx = (_shstrndx), \
}

#if VSF_CBMC_ELF_CASE <= 1

static void __init_fn_1(void) { s_init1_calls++; }
static void __fini_fn_1(void) { s_fini1_calls++; }
static void __init_fn_2(void) { s_init2_calls++; }
static void __fini_fn_2(void) { s_fini2_calls++; }

#define INITFINI_PAYLOAD_OFF offsetof(synthetic_initfini_elf_t, init_arr)
#define INITFINI_PAYLOAD_SZ  (sizeof(synthetic_initfini_elf_t) - INITFINI_PAYLOAD_OFF)

#if VSF_CBMC_ELF_CASE == 0
static const synthetic_initfini_elf_t k_img = {
    .ehdr = ELF_HDR_INIT(offsetof(synthetic_initfini_elf_t, phdrs), 2u, 0u, 0u, 0u),
    .phdrs = {
        { .p_type = PT_LOAD, .p_offset = INITFINI_PAYLOAD_OFF, .p_vaddr = 0u,
          .p_filesz = INITFINI_PAYLOAD_SZ, .p_memsz = INITFINI_PAYLOAD_SZ, .p_flags = PF_R | PF_W | PF_X },
        { .p_type = PT_DYNAMIC, .p_offset = offsetof(synthetic_initfini_elf_t, dyn),
          .p_vaddr = offsetof(synthetic_initfini_elf_t, dyn) - INITFINI_PAYLOAD_OFF,
          .p_filesz = sizeof(((synthetic_initfini_elf_t *)0)->dyn),
          .p_memsz = sizeof(((synthetic_initfini_elf_t *)0)->dyn) },
    },
    .init_arr = { __init_fn_1 },
    .fini_arr = { __fini_fn_1 },
    .dyn = {
        { .d_tag = DT_STRTAB, .d_un.d_ptr = 0u },
        { .d_tag = DT_SYMTAB, .d_un.d_ptr = 0u },
        { .d_tag = DT_INIT_ARRAY, .d_un.d_ptr = 0u },
        { .d_tag = DT_INIT_ARRAYSZ, .d_un.d_val = sizeof(((synthetic_initfini_elf_t *)0)->init_arr) },
        { .d_tag = DT_FINI_ARRAY, .d_un.d_ptr = offsetof(synthetic_initfini_elf_t, fini_arr) - INITFINI_PAYLOAD_OFF },
        { .d_tag = DT_FINI_ARRAYSZ, .d_un.d_val = sizeof(((synthetic_initfini_elf_t *)0)->fini_arr) },
        { .d_tag = DT_NULL },
    },
};
#else
static const synthetic_initfini_elf_t k_img = {
    .ehdr = ELF_HDR_INIT(offsetof(synthetic_initfini_elf_t, phdrs), 2u, 0u, 0u, 0u),
    .phdrs = {
        { .p_type = PT_LOAD, .p_offset = INITFINI_PAYLOAD_OFF, .p_vaddr = 0u,
          .p_filesz = INITFINI_PAYLOAD_SZ, .p_memsz = INITFINI_PAYLOAD_SZ, .p_flags = PF_R | PF_W | PF_X },
        { .p_type = PT_DYNAMIC, .p_offset = offsetof(synthetic_initfini_elf_t, dyn),
          .p_vaddr = offsetof(synthetic_initfini_elf_t, dyn) - INITFINI_PAYLOAD_OFF,
          .p_filesz = sizeof(((synthetic_initfini_elf_t *)0)->dyn),
          .p_memsz = sizeof(((synthetic_initfini_elf_t *)0)->dyn) },
    },
    .init_arr = { NULL },
    .fini_arr = { NULL },
    .dyn = {
        { .d_tag = DT_STRTAB, .d_un.d_ptr = 0u },
        { .d_tag = DT_SYMTAB, .d_un.d_ptr = 0u },
        { .d_tag = DT_NULL },
    },
};
#endif

static uint32_t __mem_target_read(vsf_loader_target_t *t, uint32_t offset, void *buffer, uint32_t size)
{
    (void)t;
    const synthetic_initfini_elf_t *e = &k_img;
    __CPROVER_assert(offset <= sizeof(k_img) && size <= sizeof(k_img) - offset, "read in bounds");
    if (offset == 0u && size == sizeof(Elf_Hdr)) { *(Elf_Hdr *)buffer = e->ehdr; return size; }
    if (offset >= offsetof(synthetic_initfini_elf_t, phdrs) &&
        offset < offsetof(synthetic_initfini_elf_t, init_arr) && size == sizeof(Elf_Phdr)) {
        uint32_t idx = (offset - (uint32_t)offsetof(synthetic_initfini_elf_t, phdrs)) / (uint32_t)sizeof(Elf_Phdr);
        *(Elf_Phdr *)buffer = e->phdrs[idx];
        return size;
    }
    if (offset >= offsetof(synthetic_initfini_elf_t, dyn) && size == sizeof(Elf_Dyn)) {
        uint32_t idx = (offset - (uint32_t)offsetof(synthetic_initfini_elf_t, dyn)) / (uint32_t)sizeof(Elf_Dyn);
        *(Elf_Dyn *)buffer = e->dyn[idx];
        return size;
    }
    memcpy(buffer, (const uint8_t *)e + offset, size);
    return size;
}

int main(void)
{
    vsf_elfloader_t loader = {
        .use_as__vsf_loader_t = { .heap_op = &s_test_heap_op, .op = &vsf_elfloader_op },
        .initarr = (void *)&__init_fn_2,
        .finiarr = (void *)&__fini_fn_2,
        .initarr_sz = 4u,
        .finiarr_sz = 4u,
        .initarr_done = true,
        .finiarr_done = true,
    };
    vsf_loader_target_t target = { .fn_read = __mem_target_read };
    __CPROVER_assert(vsf_elfloader_load(&loader, &target) == 0, "load resets dirty fields and succeeds");
    __CPROVER_assert(!loader.initarr_done && !loader.finiarr_done, "done flags reset on load");
    __CPROVER_assert(vsf_elfloader_call_init_array(&loader) == 0, "init_array ok");
    vsf_elfloader_call_fini_array(&loader);
#if VSF_CBMC_ELF_CASE == 0
    __CPROVER_assert(s_init1_calls == 1u && s_fini1_calls == 1u, "new init/fini run once");
#else
    __assert_initfini_reset(&loader);
    __CPROVER_assert(s_init2_calls == 0u && s_fini2_calls == 0u, "stale pointers never called");
#endif
    vsf_elfloader_cleanup(&loader);
    __assert_initfini_reset(&loader);
    __CPROVER_assert(s_live_ram == 0u, "cleanup frees ram_base");
    return 0;
}

#else

#define SYM_ELF_BASE_INIT(_shnum) \
    .ehdr = ELF_HDR_INIT(offsetof(synthetic_sym_elf_t, phdr), 1u, offsetof(synthetic_sym_elf_t, shdrs), (_shnum), 1u), \
    .phdr = { .p_type = PT_LOAD, .p_offset = offsetof(synthetic_sym_elf_t, text_code), .p_vaddr = 0u, \
              .p_filesz = sizeof(((synthetic_sym_elf_t *)0)->text_code), \
              .p_memsz = sizeof(((synthetic_sym_elf_t *)0)->text_code), .p_flags = PF_R | PF_W | PF_X }, \
    .shstrtab = "\0s\0.dynstr\0.dynsym\0", \
    .dynstr = "\0foo\0", \
    .dynsym = { { 0 }, { .st_name = 1u, .st_info = (unsigned char)((STB_GLOBAL << 4) | STT_FUNC), .st_value = 0u, .st_size = 4u } }

#define SHDR_SHSTRTAB { .sh_name = 1u, .sh_type = SHT_STRTAB, .sh_offset = offsetof(synthetic_sym_elf_t, shstrtab), .sh_size = 19u }
#define SHDR_DYNSTR   { .sh_name = 3u, .sh_type = SHT_STRTAB, .sh_offset = offsetof(synthetic_sym_elf_t, dynstr), .sh_size = 16u }
#define SHDR_DYNSYM   { .sh_name = 11u, .sh_type = SHT_DYNSYM, .sh_offset = offsetof(synthetic_sym_elf_t, dynsym), .sh_size = sizeof(((synthetic_sym_elf_t *)0)->dynsym) }

#if VSF_CBMC_ELF_CASE == 2
static const synthetic_sym_elf_t k_img = { SYM_ELF_BASE_INIT(2u), .shdrs = { { 0 }, SHDR_SHSTRTAB } };
#elif VSF_CBMC_ELF_CASE == 3
static const synthetic_sym_elf_t k_img = { SYM_ELF_BASE_INIT(3u), .shdrs = { { 0 }, SHDR_SHSTRTAB, SHDR_DYNSTR } };
#elif VSF_CBMC_ELF_CASE == 4
static const synthetic_sym_elf_t k_img = { SYM_ELF_BASE_INIT(3u), .shdrs = { { 0 }, SHDR_SHSTRTAB, SHDR_DYNSYM } };
#else
static const synthetic_sym_elf_t k_img = { SYM_ELF_BASE_INIT(4u), .shdrs = { { 0 }, SHDR_SHSTRTAB, SHDR_DYNSTR, SHDR_DYNSYM } };
#endif

static uint32_t __mem_target_read(vsf_loader_target_t *t, uint32_t offset, void *buffer, uint32_t size)
{
    (void)t;
    const synthetic_sym_elf_t *e = &k_img;
    __CPROVER_assert(offset <= sizeof(k_img) && size <= sizeof(k_img) - offset,
                     "target read stays inside ELF image (no uninit stack offset)");
#if VSF_CBMC_ELF_CASE == 5 || VSF_CBMC_ELF_CASE == 6
    if (offset == (uint32_t)offsetof(synthetic_sym_elf_t, dynstr) + 1u) {
        s_fail_hits_seen++;
        if (s_fail_hits_seen == ((VSF_CBMC_ELF_CASE == 6) ? 2u : 1u)) {
            return 0u;
        }
    }
#endif
    if (offset == 0u && size == sizeof(Elf_Hdr)) { *(Elf_Hdr *)buffer = e->ehdr; return size; }
    if (offset == offsetof(synthetic_sym_elf_t, phdr) && size == sizeof(Elf_Phdr)) { *(Elf_Phdr *)buffer = e->phdr; return size; }
    if (offset >= offsetof(synthetic_sym_elf_t, shdrs) &&
        offset < offsetof(synthetic_sym_elf_t, shstrtab) && size == sizeof(Elf_Shdr)) {
        uint32_t idx = (offset - (uint32_t)offsetof(synthetic_sym_elf_t, shdrs)) / (uint32_t)sizeof(Elf_Shdr);
        *(Elf_Shdr *)buffer = e->shdrs[idx];
        return size;
    }
    if (offset >= offsetof(synthetic_sym_elf_t, dynsym) &&
        offset < offsetof(synthetic_sym_elf_t, text_code) && size == sizeof(Elf_Sym)) {
        uint32_t idx = (offset - (uint32_t)offsetof(synthetic_sym_elf_t, dynsym)) / (uint32_t)sizeof(Elf_Sym);
        *(Elf_Sym *)buffer = e->dynsym[idx];
        return size;
    }
    memcpy(buffer, (const uint8_t *)e + offset, size);
    return size;
}

int main(void)
{
    vsf_elfloader_t loader = {
        .use_as__vsf_loader_t = {
            .heap_op = &s_test_heap_op, .op = &vsf_elfloader_op,
            .alloc_vplt = __test_alloc_vplt, .free_vplt = __test_free_vplt,
        },
    };
    vsf_loader_target_t target = { .fn_read = __mem_target_read, .name = "m.so" };
    int ret = vsf_elfloader_load(&loader, &target);
#if VSF_CBMC_ELF_CASE == 5 || VSF_CBMC_ELF_CASE == 6
    __CPROVER_assert(ret == -1, "dynstr read fail returns -1");
    __CPROVER_assert(s_live_ram == 0u && s_live_vplt == 0u, "dynstr fail frees ram and vplt");
    __CPROVER_assert(loader.vplt_out == NULL && loader.ram_base == NULL && loader.target == NULL,
                     "dynstr fail clears loader pointers");
    __assert_initfini_reset(&loader);
#elif VSF_CBMC_ELF_CASE == 7
    __CPROVER_assert(ret == 0 && loader.vplt_out != NULL && s_live_vplt == 1u, "sym load ok");
    vsf_elfloader_cleanup(&loader);
    __CPROVER_assert(s_live_ram == 0u && s_live_vplt == 0u, "cleanup 0 leak");
#else
    __CPROVER_assert(ret == 0 && loader.vplt_out == NULL && s_live_vplt == 0u,
                     "missing dynstr/dynsym load ok without vplt");
    vsf_elfloader_cleanup(&loader);
    __CPROVER_assert(s_live_ram == 0u && s_live_vplt == 0u, "cleanup 0 leak");
#endif
    return 0;
}

#endif
