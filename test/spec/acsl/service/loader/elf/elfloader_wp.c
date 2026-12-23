/* @acsl-json {"unit": "service_elfloader", "description": "Service ELF loader cleanup and init/fini array guard WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_USE_LOADER=ENABLED", "-DVSF_LOADER_USE_ELF=ENABLED", "-DVSF_ELFLOADER_CFG_DYNAMIC_CAN_XIP=DISABLED"], "wp_args": ["-acsl-import", "test/spec/acsl/service/loader/elf/elfloader_contracts.acsl,test/spec/acsl/service/loader/elf/elfloader_calls.acsl,test/spec/acsl/service/loader/elf/elfloader_loops.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_elfloader_is_vaddr_loaded", "vsf_elfloader_cleanup", "vsf_elfloader_call_init_array", "vsf_elfloader_call_fini_array"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "elfloader_cleanup_omit_initarr", "file": "source/service/loader/elf/vsf_elfloader.c", "old": "    elfloader->target = NULL;\n    elfloader->initarr = NULL;\n    elfloader->finiarr = NULL;\n    elfloader->initarr_sz = 0;\n    elfloader->finiarr_sz = 0;\n    elfloader->initarr_done = false;\n    elfloader->finiarr_done = false;", "new": "    elfloader->target = NULL;"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_ELFLOADER_CLASS_IMPLEMENT
#define __VSF_LOADER_CLASS_INHERIT__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "service/loader/vsf_loader.h"
#include "service/loader/elf/vsf_elfloader.h"

/* Eliminate PLOOC strict-mode dummy for-loop wrapper (`for (...; NULL != _; _ = NULL)`)
 * so WP does not havoc local state at every `class_internal(...)` header. */
#undef __with_class
#define __with_class(__type, __src, ...)                                        \
    {                                                                           \
        class(__type) *_ = (class(__type) *)(__src);                            \
        PLOOC_UNUSED_PARAM(_);                                                  \
        __VA_ARGS__;                                                            \
    }

void acsl_elf_free(vsf_loader_t *loader, vsf_loader_mem_attr_t attr, void *buffer)
{
    (void)loader;
    (void)attr;
    (void)buffer;
}

void acsl_elf_free_vplt(void *vplt)
{
    (void)vplt;
}

void acsl_init_fn(void)
{
}

static void (*acsl_init_slot)(void) = acsl_init_fn;

#include "service/loader/elf/vsf_elfloader.c"
