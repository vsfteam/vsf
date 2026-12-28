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

#include "service/vsf_service_cfg.h"

#if VSF_USE_LOADER == ENABLED && VSF_LOADER_USE_ELF == ENABLED

#define __VSF_ELFLOADER_CLASS_IMPLEMENT
#define __VSF_LOADER_CLASS_INHERIT__
#include "../vsf_loader.h"

// for vsf_trace
#include "service/vsf_service.h"

/*============================ MACROS ========================================*/

#ifndef VSF_ELFLOADER_CFG_MAX_SYM_LEN
#   define VSF_ELFLOADER_CFG_MAX_SYM_LEN            (32 + 1)
#endif

#ifndef VSF_ELFLOADER_CFG_DYNAMIC_CAN_XIP
#   if defined(__CPU_ARM__) || defined(__CPU_RV__) || defined(__CPU_RISCV__)
#       define VSF_ELFLOADER_CFG_DYNAMIC_CAN_XIP    ENABLED
#   endif
#endif

#ifndef VSF_ELFLOADER_CFG_STRICT_LINK
#   define VSF_ELFLOADER_CFG_STRICT_LINK            DISABLED
#endif

// log2 of the alignment requested for the base of the loaded segment
// (ram_base). Every load address of the image is computed from that base
// (ram_base + vaddr - ram_base_vaddr), so with 0 the low bits of every
// location follow whatever the heap hands out at exec time, while with N the
// low N bits of every location are decided by the link layout alone.
//
// Use this for a platform-specific base alignment requirement, or when an
// image needs a reproducible address phase. For the latter, N must cover the
// phase bits used by the link layout; smaller N leaves the higher phase bits
// to the heap.
//
// Alignment alone does not guarantee better performance. The useful value,
// if any, is specific to the image and execution mode. Keep 0 unless a target
// or an image has a demonstrated placement requirement; 0 preserves the
// historical behaviour. A link-time phase pin and a change to ram_base
// alignment are separate variables from the image's internal section layout.
//
// Constraints and cost: 2**N must be a power of two (vsf_heap_malloc_aligned
// asserts it), and the allocation asks for up to 2**N - 1 extra bytes. Any
// change to the writable segment layout (code, rodata, imports) changes the
// phase, so it has to be re-taken on the final binary.
#ifndef VSF_ELFLOADER_CFG_RAM_BASE_ALIGN_BIT
#   define VSF_ELFLOADER_CFG_RAM_BASE_ALIGN_BIT     (0)
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#if VSF_ELFLOADER_CFG_DEBUG == ENABLED
#   define vsf_elfloader_debug(...)             vsf_trace_debug(__VA_ARGS__)
#   define vsf_elfloader_debug_buffer(...)      vsf_trace_buffer(VSF_TRACE_DEBUG, __VA_ARGS__)
#else
#   define vsf_elfloader_debug(...)
#   define vsf_elfloader_debug_buffer(...)
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_elfloader_info_t {
    Elf_Hdr elf_hdr;
    Elf_Word memstart;
    Elf_Word memsz;
    Elf_Word memstart_xip;
    Elf_Word memsz_xip;
    Elf_Word memstart_w;

    // for .dynamic
    struct {
        Elf_Addr pltrelsz;
        Elf_Addr strtbl;
        Elf_Addr symtbl;
        Elf_Addr rela;
        Elf_Addr relasz;
        Elf_Addr strsz;
        Elf_Addr rel;
        Elf_Addr relsz;
        Elf_Addr pltrel;
        Elf_Addr jmprel;
        Elf_Addr init_array;
        Elf_Addr init_arraysz;
        Elf_Addr fini_array;
        Elf_Addr fini_arraysz;

        uint32_t external_fn_num;
    } dynamic;

    struct {
        uint32_t num;
        uint32_t str_len;
        char *str;
        vsf_vplt_entry_t *vplt_entry;
    } export;

    uintptr_t entry_offset_in_file;
    bool has_dynamic;
    bool has_single_init_fini;
    bool link_fail;
} vsf_elfloader_info_t;

/*============================ PROTOTYPES ====================================*/

static Elf_Off __vsf_elfloader_vaddr2off(vsf_elfloader_t *elfloader, vsf_loader_target_t *target, Elf_Addr vaddr);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const struct vsf_loader_op_t vsf_elfloader_op = {
    .fn_load                = (int (*)(vsf_loader_t *, vsf_loader_target_t *))vsf_elfloader_load,
    .fn_cleanup             = (void (*)(vsf_loader_t *))vsf_elfloader_cleanup,
    .fn_call_init_array     = (int (*)(vsf_loader_t *))vsf_elfloader_call_init_array,
    .fn_call_fini_array     = (void (*)(vsf_loader_t *))vsf_elfloader_call_fini_array,
    .fn_remap               = (void * (*)(vsf_loader_t *, void *))vsf_elfloader_remap,
};

/*============================ IMPLEMENTATION ================================*/

// vsf_elfloader_arch_relocate_sym will be over-written by the same function in
//  the source code for specified arch.
VSF_CAL_WEAK(vsf_elfloader_arch_relocate_sym)
int vsf_elfloader_arch_relocate_sym(vsf_elfloader_t *elfloader, Elf_Addr tgtaddr, int type, Elf_Addr tgtvalue)
{
    return -1;
}

// vsf_elfloader_arch_init_plt is used to allocate necessary resources before linking
VSF_CAL_WEAK(vsf_elfloader_arch_init_plt)
int vsf_elfloader_arch_init_plt(vsf_elfloader_t *elfloader, int num)
{
    return 0;
}

// vsf_elfloader_arch_fini_plt is used to free necessary resources after linking
VSF_CAL_WEAK(vsf_elfloader_arch_fini_plt)
void vsf_elfloader_arch_fini_plt(vsf_elfloader_t *elfloader) { }

// vsf_elfloader_link should be over-written by user to do symbol linking
VSF_CAL_WEAK(vsf_elfloader_link)
int vsf_elfloader_link(vsf_elfloader_t *elfloader, char *symname, Elf_Addr *target)
{
#if (VSF_USE_APPLET == ENABLED || (VSF_USE_LINUX == ENABLED && VSF_LINUX_USE_APPLET == ENABLED)) && VSF_APPLET_CFG_LINKABLE == ENABLED
    if (NULL == elfloader->vplt) {
        return -1;
    }

    void *fn = vsf_vplt_link(elfloader->vplt, symname);
    *target = (Elf_Addr)fn;
    return NULL == fn ? -1 : 0;
#else
    vsf_trace_error("relocating is not supported yet" VSF_TRACE_CFG_LINEEND);
    return -1;
#endif
}

VSF_CAL_WEAK(vsf_elfloader_arch_link)
int vsf_elfloader_arch_link(vsf_elfloader_t *elfloader, char *symname, Elf_Addr *target)
{
    return vsf_elfloader_link(elfloader, symname, target);
}

void vsf_elfloader_cleanup(vsf_elfloader_t *elfloader)
{
#if VSF_ARCH_CFG_CALLSTACK_TRACE == ENABLED
    vsf_arch_remove_text_region(&elfloader->arch_text_region);
#endif

    elfloader->target = NULL;
    elfloader->initarr = NULL;
    elfloader->finiarr = NULL;
    elfloader->initarr_sz = 0;
    elfloader->finiarr_sz = 0;
    elfloader->initarr_done = false;
    elfloader->finiarr_done = false;
    vsf_elfloader_arch_fini_plt(elfloader);
    if (elfloader->ram_base != NULL) {
        vsf_loader_free(elfloader, elfloader->is_xip ? VSF_LOADER_MEM_RW : VSF_LOADER_MEM_RWX, elfloader->ram_base);
        elfloader->ram_base = NULL;
    }
    if ((elfloader->vplt_out != NULL) && (elfloader->free_vplt != NULL)) {
        elfloader->free_vplt(elfloader->vplt_out);
        elfloader->vplt_out = NULL;
    }
}

static int __vsf_elfloader_load_elfhdr(vsf_loader_target_t *target, Elf_Hdr *header)
{
    if (vsf_loader_read(target, 0, header, sizeof(*header)) != sizeof(*header)) {
        vsf_trace_error("fail to read elf header" VSF_TRACE_CFG_LINEEND);
        return -1;
    }

    const char Elf_Magic[4] = {ELFMAG0, ELFMAG1, ELFMAG2, ELFMAG3};
    if (    memcmp(&header->e_ident, Elf_Magic, sizeof(Elf_Magic))
        ||  (header->e_version != EV_CURRENT)
        ||  (header->e_shentsize != sizeof(Elf_Shdr))) {
        vsf_trace_error("invalid elf header" VSF_TRACE_CFG_LINEEND);
        return -1;
    }
    return 0;
}

int vsf_elfloader_foreach_section(vsf_elfloader_t *elfloader, vsf_loader_target_t *target, void *param,
        int (*callback)(vsf_elfloader_t *, vsf_loader_target_t *, Elf_Shdr *header, char *name, int index, void *param))
{
    VSF_SERVICE_ASSERT(callback != NULL);
    VSF_SERVICE_ASSERT(elfloader != NULL);
    if (NULL == target) {
        target = elfloader->target;
    }
    VSF_SERVICE_ASSERT(target != NULL);

    Elf_Hdr elf_hdr;
    if (VSF_ERR_NONE != __vsf_elfloader_load_elfhdr(target, &elf_hdr)) {
        return -1;
    }

    Elf_Shdr elf_shdr;
    if (vsf_loader_read(target, elf_hdr.e_shoff + elf_hdr.e_shstrndx * elf_hdr.e_shentsize,
            &elf_shdr, sizeof(elf_shdr)) != sizeof(elf_shdr)) {
        vsf_trace_error("fail to read string section" VSF_TRACE_CFG_LINEEND);
        return -1;
    }
    Elf_Word shstrtbl_off = elf_shdr.sh_offset;

    char section_name[VSF_ELFLOADER_CFG_MAX_SYM_LEN];
    int result;
    for (Elf_Half i = 1; i < elf_hdr.e_shnum; i++) {
        if (vsf_loader_read(target, elf_hdr.e_shoff + i * elf_hdr.e_shentsize,
                &elf_shdr, sizeof(elf_shdr)) != sizeof(elf_shdr)) {
            return -1;
        }
        if (!vsf_loader_read(target, shstrtbl_off + elf_shdr.sh_name,
                section_name, sizeof(section_name))) {
            return -1;
        }

        result = callback(elfloader, target, &elf_shdr, section_name, i, param);
        if (result < 0) { return result; } else if (result > 0) { break; }
    }
    return 0;
}

int vsf_elfloader_foreach_program_header(vsf_elfloader_t *elfloader, vsf_loader_target_t *target, void *param,
        int (*callback)(vsf_elfloader_t *, vsf_loader_target_t *, Elf_Phdr *pheader, int index, void *param))
{
    VSF_SERVICE_ASSERT(callback != NULL);
    VSF_SERVICE_ASSERT(elfloader != NULL);
    if (NULL == target) {
        target = elfloader->target;
    }
    VSF_SERVICE_ASSERT(target != NULL);

    Elf_Hdr elf_hdr;
    if (VSF_ERR_NONE != __vsf_elfloader_load_elfhdr(target, &elf_hdr)) {
        return -1;
    }

    Elf_Phdr phdr;
    int result;
    for (Elf_Half i = 0; i < elf_hdr.e_phnum; i++) {
        if (vsf_loader_read(target, elf_hdr.e_phoff + i * elf_hdr.e_phentsize, &phdr, sizeof(phdr)) != sizeof(phdr)) {
            return -1;
        }

        result = callback(elfloader, target, &phdr, i, param);
        if (result < 0) { return result; } else if (result > 0) { break; }
    }
    return 0;
}

int vsf_elfloader_call_init_array(vsf_elfloader_t *elfloader)
{
    // array entries were relocated to actual runtime addresses together with
    // the rest of the writable segment; the array itself lives in ram_base,
    // so it is never freed here(cleanup frees ram_base)
    if ((elfloader->initarr != NULL) && !elfloader->initarr_done) {
        void (**array)(void) = (void (**)(void))elfloader->initarr;
        uint32_t num = elfloader->initarr_sz / sizeof(void (*)(void));

        elfloader->initarr_done = true;
        for (uint32_t i = 0; i < num; i++) {
            array[i]();
        }
    }
    return 0;
}

void vsf_elfloader_call_fini_array(vsf_elfloader_t *elfloader)
{
    // fini runs only after init ran(objects never constructed must not be
    // destructed), in reverse registration order per the ELF ABI, at most
    // once(the _start fini path and dlclose both land here - the second
    // caller must observe a no-op)
    if ((elfloader->finiarr != NULL) && elfloader->initarr_done && !elfloader->finiarr_done) {
        void (**array)(void) = (void (**)(void))elfloader->finiarr;
        uint32_t num = elfloader->finiarr_sz / sizeof(void (*)(void));

        elfloader->finiarr_done = true;
        while (num > 0) {
            num--;
            array[num]();
        }
    }
}

static bool __vsf_elfloader_is_vaddr_loaded(vsf_elfloader_t *elfloader, Elf_Addr vaddr)
{
    return (vaddr >= elfloader->ram_base_vaddr) && (vaddr < elfloader->ram_base_vaddr + elfloader->ram_base_size);
}

void * vsf_elfloader_remap(vsf_elfloader_t *elfloader, void *vaddr)
{
    void * realptr = NULL;
    if (__vsf_elfloader_is_vaddr_loaded(elfloader, (Elf_Addr)vaddr)) {
        realptr = (void *)((uintptr_t)elfloader->ram_base + (uintptr_t)vaddr - elfloader->ram_base_vaddr);
    } else if (elfloader->is_xip) {
        realptr = (void *)(elfloader->target->object + __vsf_elfloader_vaddr2off(elfloader, elfloader->target, (Elf_Addr)vaddr));
    }
    return realptr;
}

static int __vsf_elfloader_load_cb(vsf_elfloader_t *elfloader, vsf_loader_target_t *target,
        Elf_Phdr *header, int index, void *param)
{
    vsf_elfloader_info_t *linfo = param;
    if (header->p_type == PT_LOAD) {
        if (header->p_memsz < header->p_filesz) {
            return VSF_ELFLOADER_CB_FAIL;
        }

        if (    (linfo->elf_hdr.e_entry >= header->p_vaddr)
            &&  (linfo->elf_hdr.e_entry < (header->p_vaddr + header->p_memsz))) {
            linfo->entry_offset_in_file = header->p_offset + linfo->elf_hdr.e_entry;
        }

        if (elfloader->ram_base != NULL) {
            if ((0 == header->p_filesz) || (elfloader->is_xip && (0 == (header->p_flags & PF_W)))) {
                return VSF_ELFLOADER_CB_GOON;
            }

            Elf_Word memstart = elfloader->is_xip ? linfo->memstart_xip : linfo->memstart;
            if (vsf_loader_read(target, header->p_offset, (uint8_t *)elfloader->ram_base + header->p_vaddr - memstart, header->p_filesz) != header->p_filesz) {
                return VSF_ELFLOADER_CB_FAIL;
            }
        } else {
            Elf_Word mem_max = header->p_vaddr + header->p_memsz;
            if (linfo->memsz < mem_max) {
                linfo->memsz = mem_max;
            }
            if (linfo->memstart > header->p_vaddr) {
                linfo->memstart = header->p_vaddr;
            }
            if ((header->p_flags & PF_W) != 0) {
                if (linfo->memstart_w > header->p_vaddr) {
                    linfo->memstart_w = header->p_vaddr;
                }
            }
            if (target->support_xip && ((header->p_flags & PF_W) != 0)) {
                if (linfo->memstart_xip != (Elf_Word)-1) {
                    uintptr_t offset = header->p_vaddr - (linfo->memstart_xip + linfo->memsz_xip);
                    if (offset > 32) {
                        vsf_trace_error("load memory not consequent in space" VSF_TRACE_CFG_LINEEND);
                        return VSF_ELFLOADER_CB_FAIL;
                    }
                    linfo->memsz_xip += offset;
                }
                linfo->memsz_xip += header->p_memsz;
                if (linfo->memstart_xip > header->p_vaddr) {
                    linfo->memstart_xip = header->p_vaddr;
                }
            }
        }
    } else if (header->p_type == PT_DYNAMIC) {
        Elf_Dyn dyn;
        int i = 0;
        do {
            if (vsf_loader_read(target, header->p_offset + i * sizeof(dyn), &dyn, sizeof(dyn)) != sizeof(dyn)) {
                return VSF_ELFLOADER_CB_FAIL;
            }
            switch (dyn.d_tag) {
            case DT_PLTRELSZ:   linfo->dynamic.pltrelsz = dyn.d_un.d_ptr;   break;
            case DT_STRTAB:     linfo->dynamic.strtbl = dyn.d_un.d_ptr;     break;
            case DT_SYMTAB:     linfo->dynamic.symtbl = dyn.d_un.d_ptr;     break;
            case DT_RELA:       linfo->dynamic.rela = dyn.d_un.d_ptr;       break;
            case DT_RELASZ:     linfo->dynamic.relasz = dyn.d_un.d_ptr;     break;
            case DT_STRSZ:      linfo->dynamic.strsz = dyn.d_un.d_ptr;      break;
            case DT_REL:        linfo->dynamic.rel = dyn.d_un.d_ptr;        break;
            case DT_RELSZ:      linfo->dynamic.relsz = dyn.d_un.d_ptr;      break;
            case DT_PLTREL:     linfo->dynamic.pltrel = dyn.d_un.d_ptr;     break;
            case DT_JMPREL:     linfo->dynamic.jmprel = dyn.d_un.d_ptr;     break;
            case DT_INIT_ARRAY:     linfo->dynamic.init_array = dyn.d_un.d_ptr;         break;
            case DT_INIT_ARRAYSZ:   linfo->dynamic.init_arraysz = dyn.d_un.d_ptr;       break;
            case DT_FINI_ARRAY:     linfo->dynamic.fini_array = dyn.d_un.d_ptr;         break;
            case DT_FINI_ARRAYSZ:   linfo->dynamic.fini_arraysz = dyn.d_un.d_ptr;       break;
            // single-function init/fini(crt0-style DT_INIT/DT_FINI) is not
            // executed by this loader; images carrying them would silently
            // lose their ctors, so fail the load instead
            case DT_INIT:
            case DT_FINI:       linfo->has_single_init_fini = true;         break;
            }
            i++;
        } while (dyn.d_tag != DT_NULL);
        linfo->has_dynamic = true;
    }
    return VSF_ELFLOADER_CB_GOON;
}

static int __vsf_elfloader_rel_rela(vsf_elfloader_t *elfloader, vsf_loader_target_t *target,
        vsf_elfloader_info_t *linfo, int type, Elf_Addr rel_rela, Elf_Addr size, bool parse_only)
{
    Elf_Word relsym, reltype;
    Elf_Sym sym;
    Elf_Addr tgtvalue;
    char *symname;
    union {
        Elf_Rel *rel;
        Elf_Rela *rela;
        uint8_t *ptr;
    } u;
    int ent = (type == DT_REL) ? sizeof(Elf_Rel) : sizeof(Elf_Rela);

    if (elfloader->is_xip) {
        u.ptr = (uint8_t *)target->object + __vsf_elfloader_vaddr2off(elfloader, target, rel_rela);
    } else if (__vsf_elfloader_is_vaddr_loaded(elfloader, rel_rela)) {
        u.ptr = (uint8_t *)elfloader->ram_base + rel_rela - elfloader->ram_base_vaddr;
    } else {
        vsf_trace_error("rel/rela not in ram" VSF_TRACE_CFG_LINEEND);
        return -1;
    }

    for (Elf_Addr i = 0; i < size; i += ent, u.ptr += ent) {
        relsym = ELF_R_SYM(u.rel->r_info);
        reltype = ELF_R_TYPE(u.rel->r_info);
        sym = ((Elf_Sym *)linfo->dynamic.symtbl)[relsym];
        symname = (char *)(linfo->dynamic.strtbl + sym.st_name);

        if (0 == sym.st_value) {
            if (symname[0] != '\0') {
                // load from symbol
                if (STT_FUNC == ELF_ST_TYPE(sym.st_info)) {
                    linfo->dynamic.external_fn_num++;
                }
                if (parse_only) { continue; }

                if (vsf_elfloader_arch_link(elfloader, symname, &tgtvalue) < 0) {
                    vsf_trace_warning("fail to locate %s, application will hang if this API is called" VSF_TRACE_CFG_LINEEND, symname);
#if VSF_ELFLOADER_CFG_STRICT_LINK == ENABLED
                    linfo->link_fail = true;
#endif
                    continue;
                }
#ifdef VSF_ELFLOADER_TRACE_LINK
                // TEMP stage-1 wedge diagnosis (evidence 1.5): print every
                // resolved import so a garbage target stands out; remove
                // with the diagnostic.
                printf("ldbg: %s -> %p\r\n", symname, (void *)(uintptr_t)tgtvalue);
#endif
            } else if (__vsf_elfloader_is_vaddr_loaded(elfloader, u.rel->r_offset)) {
                tgtvalue = (Elf_Addr)0;
                if (parse_only) { continue; }
            } else {
                goto no_tgtvalue;
            }
        } else if (__vsf_elfloader_is_vaddr_loaded(elfloader, sym.st_value)) {
            tgtvalue = (Elf_Addr)elfloader->ram_base + sym.st_value - elfloader->ram_base_vaddr;
            if (parse_only) { continue; }
        } else if (elfloader->is_xip) {
            tgtvalue = target->object + (Elf_Addr)__vsf_elfloader_vaddr2off(elfloader, target, sym.st_value);
            if (parse_only) { continue; }
        } else {
        no_tgtvalue:
            if (relsym != 0) {
                vsf_trace_error("unable to calculate target value for %s" VSF_TRACE_CFG_LINEEND, symname);
            } else {
                vsf_trace_error("unable to calculate target value at 0x%X" VSF_TRACE_CFG_LINEEND, u.rel->r_offset);
            }
            return -1;
        }

        if (type == DT_RELA) {
            tgtvalue += u.rela->r_addend;
        }

        if (!__vsf_elfloader_is_vaddr_loaded(elfloader, u.rel->r_offset)) {
            vsf_trace_error("rel/rela offset not loaded" VSF_TRACE_CFG_LINEEND);
            return -1;
        }

        if (relsym != 0) {
            vsf_elfloader_debug("relocate %s to 0x%X" VSF_TRACE_CFG_LINEEND, symname, tgtvalue);
        } else {
            vsf_elfloader_debug("relocate value at 0x%X to 0x%X" VSF_TRACE_CFG_LINEEND, u.rel->r_offset, tgtvalue);
        }

        if (vsf_elfloader_arch_relocate_sym(elfloader, (Elf_Addr)elfloader->ram_base + u.rel->r_offset - elfloader->ram_base_vaddr, reltype, tgtvalue) < 0) {
            if (relsym != 0) {
                vsf_trace_error("fail to relocate %s" VSF_TRACE_CFG_LINEEND, symname);
            } else {
                vsf_trace_error("fail to relocate at 0x%X" VSF_TRACE_CFG_LINEEND, u.rel->r_offset);
            }
            return -1;
        }
    }
    return 0;
}

int vsf_elfloader_load(vsf_elfloader_t *elfloader, vsf_loader_target_t *target)
{
    VSF_SERVICE_ASSERT((elfloader != NULL) && (target != NULL));
    VSF_SERVICE_ASSERT(NULL == elfloader->target);
    VSF_SERVICE_ASSERT(target->fn_read != NULL);

    uintptr_t base;
    vsf_elfloader_info_t linfo;
    if (VSF_ERR_NONE != __vsf_elfloader_load_elfhdr(target, &linfo.elf_hdr)) {
        return -1;
    }

    linfo.memsz = 0;
    linfo.memsz_xip = 0;
    linfo.memstart_xip = (Elf_Word)-1;
    linfo.memstart_w = (Elf_Word)-1;
    linfo.memstart = (Elf_Word)-1;
    memset(&linfo.dynamic, 0, sizeof(linfo.dynamic));
    memset(&linfo.export, 0, sizeof(linfo.export));
    linfo.has_dynamic = false;
    linfo.has_single_init_fini = false;
    elfloader->target = target;
    elfloader->initarr = NULL;
    elfloader->finiarr = NULL;
    elfloader->initarr_sz = 0;
    elfloader->finiarr_sz = 0;
    elfloader->initarr_done = false;
    elfloader->finiarr_done = false;

second_round_for_ram_base:
    if (vsf_elfloader_foreach_program_header(elfloader, NULL, &linfo, __vsf_elfloader_load_cb) < 0) {
        goto cleanup_and_fail;
    }
    if (linfo.memstart != 0) {
        vsf_trace_warning("is the image position independent? assume good" VSF_TRACE_CFG_LINEEND);
    }

#if VSF_ELFLOADER_CFG_DYNAMIC_CAN_XIP == ENABLED
    elfloader->is_xip = target->support_xip;
#else
    elfloader->is_xip = target->support_xip && !linfo.has_dynamic;
#endif

    if (elfloader->is_xip) {
        elfloader->ram_base_size = linfo.memsz_xip;
        elfloader->ram_base_vaddr = linfo.memstart_xip;
    } else {
        elfloader->ram_base_size = linfo.memsz;
        elfloader->ram_base_vaddr = linfo.memstart;
    }

    if ((elfloader->ram_base_size > 0) && (NULL == elfloader->ram_base)) {
        elfloader->ram_base = vsf_loader_malloc(elfloader, elfloader->is_xip ? VSF_LOADER_MEM_RW : VSF_LOADER_MEM_RWX, elfloader->ram_base_size, VSF_ELFLOADER_CFG_RAM_BASE_ALIGN_BIT);
        if (NULL == elfloader->ram_base) {
            vsf_trace_error("fail to allocate ram_base" VSF_TRACE_CFG_LINEEND);
            goto cleanup_and_fail;
        }
        memset(elfloader->ram_base, 0, elfloader->ram_base_size);
        goto second_round_for_ram_base;
    }

    // relocating
    if (linfo.has_dynamic) {
        if (__vsf_elfloader_is_vaddr_loaded(elfloader, linfo.dynamic.symtbl)) {
            linfo.dynamic.symtbl += (Elf_Addr)elfloader->ram_base - elfloader->ram_base_vaddr;
        } else if (elfloader->is_xip) {
            linfo.dynamic.symtbl = (Elf_Addr)target->object + __vsf_elfloader_vaddr2off(elfloader, target, linfo.dynamic.symtbl);
        } else {
            vsf_trace_error("symtbl not accessible" VSF_TRACE_CFG_LINEEND);
            goto cleanup_and_fail;
        }
        if (__vsf_elfloader_is_vaddr_loaded(elfloader, linfo.dynamic.strtbl)) {
            linfo.dynamic.strtbl += (Elf_Addr)elfloader->ram_base - elfloader->ram_base_vaddr;
        } else if (elfloader->is_xip) {
            linfo.dynamic.strtbl = (Elf_Addr)target->object + __vsf_elfloader_vaddr2off(elfloader, target, linfo.dynamic.strtbl);
        } else {
            vsf_trace_error("strtbl not accessible" VSF_TRACE_CFG_LINEEND);
            goto cleanup_and_fail;
        }

        linfo.link_fail = false;
        if (    (   (linfo.dynamic.pltrelsz > 0)
                &&  (__vsf_elfloader_rel_rela(elfloader, target, &linfo, linfo.dynamic.pltrel, linfo.dynamic.jmprel, linfo.dynamic.pltrelsz, true) < 0))
            ||  (   (linfo.dynamic.relasz > 0)
                &&  (__vsf_elfloader_rel_rela(elfloader, target, &linfo, DT_RELA, linfo.dynamic.rela, linfo.dynamic.relasz, true) < 0))
            ||  (   (linfo.dynamic.relsz > 0)
                &&  (__vsf_elfloader_rel_rela(elfloader, target, &linfo, DT_REL, linfo.dynamic.rel, linfo.dynamic.relsz, true) < 0))) {
            goto cleanup_and_fail;
        }

        if (vsf_elfloader_arch_init_plt(elfloader, linfo.dynamic.external_fn_num) < 0) {
            goto cleanup_and_fail;
        }
        linfo.dynamic.external_fn_num = 0;

        if (    (   (linfo.dynamic.pltrelsz > 0)
                &&  (__vsf_elfloader_rel_rela(elfloader, target, &linfo, linfo.dynamic.pltrel, linfo.dynamic.jmprel, linfo.dynamic.pltrelsz, false) < 0))
            ||  (   (linfo.dynamic.relasz > 0)
                &&  (__vsf_elfloader_rel_rela(elfloader, target, &linfo, DT_RELA, linfo.dynamic.rela, linfo.dynamic.relasz, false) < 0))
            ||  (   (linfo.dynamic.relsz > 0)
                &&  (__vsf_elfloader_rel_rela(elfloader, target, &linfo, DT_REL, linfo.dynamic.rel, linfo.dynamic.relsz, false) < 0))) {
            goto cleanup_and_fail;
        }
        if (linfo.link_fail) {
            goto cleanup_and_fail;
        }

        // init/fini arrays: the tags point into the writable segment, whose
        // entries the relocation pass above already turned into actual
        // runtime addresses(R_RISCV_RELATIVE goes through remap in the arch
        // relocate). only the array locations need mapping here; they live
        // inside ram_base, so they are freed with it and never separately
        if (linfo.has_single_init_fini) {
            vsf_trace_error("DT_INIT/DT_FINI not supported, use .init_array/.fini_array" VSF_TRACE_CFG_LINEEND);
            goto cleanup_and_fail;
        }
        if (linfo.dynamic.init_arraysz > 0) {
            elfloader->initarr = vsf_elfloader_remap(elfloader, (void *)(uintptr_t)linfo.dynamic.init_array);
            if (NULL == elfloader->initarr) {
                vsf_trace_error("fail to locate init_array" VSF_TRACE_CFG_LINEEND);
                goto cleanup_and_fail;
            }
            elfloader->initarr_sz = (uint32_t)linfo.dynamic.init_arraysz;
        }
        if (linfo.dynamic.fini_arraysz > 0) {
            elfloader->finiarr = vsf_elfloader_remap(elfloader, (void *)(uintptr_t)linfo.dynamic.fini_array);
            if (NULL == elfloader->finiarr) {
                vsf_trace_error("fail to locate fini_array" VSF_TRACE_CFG_LINEEND);
                goto cleanup_and_fail;
            }
            elfloader->finiarr_sz = (uint32_t)linfo.dynamic.fini_arraysz;
        }
    }

    base = elfloader->is_xip ? (uintptr_t)target->object : (uintptr_t)elfloader->ram_base;
    if (elfloader->alloc_vplt != NULL) {
        Elf_Shdr header;
        uint32_t dynstr_offset = 0, dynsym_offset = 0;
        uint32_t dynstr_size = vsf_elfloader_get_section(elfloader, target, ".dynstr", &header);
        if (dynstr_size > 0) {
            dynstr_offset = header.sh_offset;
        }
        uint32_t dynsym_size = vsf_elfloader_get_section(elfloader, target, ".dynsym", &header);
        if (dynsym_size > 0) {
            dynsym_offset = header.sh_offset;
        }

        if ((dynsym_size > 0) && (dynstr_size > 0)) {
            char symbol_name[VSF_ELFLOADER_CFG_MAX_SYM_LEN];
            Elf_Sym sym;
            uint32_t pos;

        parse_dynsym_again:
            for (pos = sizeof(Elf_Sym); pos < dynsym_size; pos += sizeof(Elf_Sym)) {
                if (vsf_loader_read(target, dynsym_offset + pos, &sym, sizeof(sym)) != sizeof(sym)) {
                    vsf_trace_error("fail to read symbol" VSF_TRACE_CFG_LINEEND);
                    goto cleanup_and_fail;
                }
                if (!vsf_loader_read(target, dynstr_offset + sym.st_name, symbol_name, sizeof(symbol_name))) {
                    goto cleanup_and_fail;
                }
                // a symbol name at least as long as the buffer has no room
                // for the NUL terminator: the strlen below would read past
                // the stack buffer, and registering a truncated name would
                // silently never match a lookup. fail the load instead;
                // increase VSF_ELFLOADER_CFG_MAX_SYM_LEN to cover the
                // longest exported symbol name of the image
                if (NULL == memchr(symbol_name, '\0', sizeof(symbol_name))) {
                    vsf_trace_error("export symbol name \"%.*s...\" too long, increase VSF_ELFLOADER_CFG_MAX_SYM_LEN" VSF_TRACE_CFG_LINEEND,
                        (int)sizeof(symbol_name) - 1, symbol_name);
                    goto cleanup_and_fail;
                }

                size_t symbol_len = strlen(symbol_name) + 1;
                if ((STB_GLOBAL == ELF_ST_BIND(sym.st_info)) && (sym.st_size > 0)) {
                    if (NULL == elfloader->vplt_out) {
                        linfo.export.num++;
                        linfo.export.str_len += symbol_len;
                    } else {
                        linfo.export.vplt_entry->name = linfo.export.str;
                        /* vsf_elfloader_remap handles the vaddr->real mapping
                         *  for both XIP(object + vaddr2off, RX p_offset!=0) and
                         *  RAM-loaded(ram_base + vaddr - ram_base_vaddr); the
                         *  plain "st_value + base" was wrong whenever the RX
                         *  segment's file offset differed from its vaddr */
                        linfo.export.vplt_entry->ptr = vsf_elfloader_remap(elfloader, (void *)(uintptr_t)sym.st_value);
                        strcpy(linfo.export.str, symbol_name);
                        linfo.export.str += symbol_len;
                        linfo.export.vplt_entry++;
                    }
                }
            }

            if (NULL == elfloader->vplt_out) {
                const char *module_name = (target->name != NULL) ? target->name : "module";
                const char *module_base = module_name;
                for (const char *p = module_name; *p != '\0'; p++) {
                    if ((*p == '/') || (*p == '\\')) {
                        module_base = p + 1;
                    }
                }
                const char *module_ext = strrchr(module_base, '.');
                size_t module_name_len = (module_ext != NULL) ?
                    (size_t)(module_ext - module_base) : strlen(module_base);
                if (0 == module_name_len) {
                    module_base = "module";
                    module_name_len = sizeof("module") - 1;
                }

                int total_byte_size = sizeof(vsf_vplt_info_t)
                    + (linfo.export.num + 1) * sizeof(vsf_vplt_entry_t)
                    + linfo.export.str_len + module_name_len + 1;
                elfloader->vplt_out = elfloader->alloc_vplt(total_byte_size);
                if (NULL == elfloader->vplt_out) {
                    goto cleanup_and_fail;
                }

                vsf_vplt_info_t *vplt_info = elfloader->vplt_out;
                vplt_info->entry_num = linfo.export.num + 1;
                vplt_info->final = true;
                vplt_info->major = 0;
                vplt_info->minor = 0;
                vsf_vplt_entry_t *vplt_entry = (vsf_vplt_entry_t *)&vplt_info[1];
                char *export_str = (char *)vplt_entry
                    + (linfo.export.num + 1) * sizeof(vsf_vplt_entry_t);
                vplt_entry->name = export_str + linfo.export.str_len;
                vplt_entry->ptr = vplt_info;
                memcpy((char *)vplt_entry->name, module_base, module_name_len);
                ((char *)vplt_entry->name)[module_name_len] = '\0';
                linfo.export.vplt_entry = &vplt_entry[1];
                linfo.export.str = export_str;

                linfo.export.num = 0;
                linfo.export.str_len = 0;
                goto parse_dynsym_again;
            }
        }
    }

    elfloader->static_base = elfloader->ram_base;
    elfloader->is_got = false;
    Elf_Shdr header;
    if (vsf_elfloader_get_section(elfloader, target, ".got", &header) > 0) {
        elfloader->static_base = (uint8_t *)elfloader->static_base + header.sh_addr - elfloader->ram_base_vaddr;
        elfloader->is_got = true;
    } else if (!elfloader->is_xip && (linfo.memstart_w != (Elf_Word)-1)) {
        /* no .got section: images built with a dedicated static-base register
         * convention anchor static data at the first writable segment.
         * ram-loaded images copy the whole image from its min p_vaddr
         * (including read-only segments), so re-anchor static_base there;
         * xip images need no fixup, their ram_base_vaddr already is the
         * writable-segment start. */
        elfloader->static_base = (uint8_t *)elfloader->static_base + linfo.memstart_w - elfloader->ram_base_vaddr;
        elfloader->is_got = true;
    }

#if VSF_ARCH_CFG_CALLSTACK_TRACE == ENABLED
    if (vsf_elfloader_get_section(elfloader, target, ".text", &header) > 0) {
        elfloader->arch_text_region.start = (uintptr_t)vsf_elfloader_remap(elfloader, (void *)header.sh_addr);
        elfloader->arch_text_region.size = header.sh_size;
        vsf_arch_add_text_region(&elfloader->arch_text_region);
    }
#endif

    elfloader->entry = elfloader->is_xip ?
                        (void *)(target->object + linfo.entry_offset_in_file)
                    :   (void *)((uintptr_t)elfloader->ram_base + linfo.elf_hdr.e_entry - elfloader->ram_base_vaddr);
#ifdef ESP32S31_LOADER_ALIGN_DIAG
    if (!elfloader->is_xip && (elfloader->ram_base != NULL)) {
        vsf_arch_code_sync((uintptr_t)elfloader->ram_base, elfloader->ram_base_size);
    }
#endif
    return 0;

cleanup_and_fail:
    vsf_elfloader_cleanup(elfloader);
    return -1;
}

// vsf_elfloader_get_section
typedef struct __vsf_elfloader_get_section_t {
    const char *name;
    Elf_Shdr *header;
    uint32_t size;
} __vsf_elfloader_get_section_t;

static int __vsf_elfloader_get_section_cb(vsf_elfloader_t *elfloader, vsf_loader_target_t *target,
        Elf_Shdr *header, char *name, int index, void *param)
{
    __vsf_elfloader_get_section_t *p = (__vsf_elfloader_get_section_t *)param;
    if (!strcmp(p->name, name)) {
        if (p->header != NULL) {
            *(p->header) = *header;
        }
        p->size = header->sh_size;
        return VSF_ELFLOADER_CB_DONE;
    }
    return VSF_ELFLOADER_CB_GOON;
}

uint32_t vsf_elfloader_get_section(vsf_elfloader_t *elfloader, vsf_loader_target_t *target,
        const char *name, Elf_Shdr *header)
{
    __vsf_elfloader_get_section_t param = {
        .name = name,
        .header = header,
    };
    vsf_elfloader_foreach_section(elfloader, target, &param, __vsf_elfloader_get_section_cb);
    return param.size;
}

typedef struct __vsf_elfloader_vaddr2off_t {
    Elf_Addr vaddr;
    Elf_Off offset;
} __vsf_elfloader_vaddr2off_t;

static int __vsf_elfloader_vaddr2off_cb(vsf_elfloader_t *elfloader, vsf_loader_target_t *target,
        Elf_Shdr *header, char *name, int index, void *param)
{
    __vsf_elfloader_vaddr2off_t *p = (__vsf_elfloader_vaddr2off_t *)param;
    if ((p->vaddr >= header->sh_addr) && (p->vaddr < header->sh_addr + header->sh_size)) {
        p->offset = header->sh_offset + p->vaddr - header->sh_addr;
        return VSF_ELFLOADER_CB_DONE;
    }
    return VSF_ELFLOADER_CB_GOON;
}

static Elf_Off __vsf_elfloader_vaddr2off(vsf_elfloader_t *elfloader, vsf_loader_target_t *target, Elf_Addr vaddr)
{
    __vsf_elfloader_vaddr2off_t param = {
        .vaddr = vaddr,
        .offset = (Elf_Off)-1,
    };
    vsf_elfloader_foreach_section(elfloader, target, &param, __vsf_elfloader_vaddr2off_cb);
    return param.offset;
}

#endif      // VSF_USE_LOADER && VSF_LOADER_USE_ELF
