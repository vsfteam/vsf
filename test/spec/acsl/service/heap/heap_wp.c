/* @acsl-json {"unit": "service_heap_bounds", "description": "Service heap freelist shift/clamp, calloc overflow, and strdup OOM trace WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1", "-DVSF_USE_HEAP=ENABLED", "-DVSF_USE_ARCH_HEAP=ENABLED", "-DVSF_ARCH_PROVIDE_HEAP=ENABLED", "-DVSF_HEAP_SIZE=0", "-DVSF_HEAP_CFG_PROTECT_LEVEL=none", "-DVSF_HEAP_CFG_STATISTICS=DISABLED", "-DVSF_HEAP_CFG_MCB_MAGIC_EN=ENABLED", "-DVSF_HEAP_CFG_MCB_ALIGN_BIT=4", "-DVSF_HEAP_CFG_FREELIST_NUM=1", "-DVSF_HEAP_CFG_TRACE_LEAKAGE=ENABLED"], "wp_args": ["-acsl-import", "test/spec/acsl/service/heap/heap_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_msb32", "vsf_heap_get_freelist", "vsf_heap_calloc", "vsf_heap_strdup"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "heap_freelist_unclamped_msb", "file": "source/service/heap/vsf_heap.c", "old": "    int_fast8_t msb = vsf_msb32(size);\n    if (is_alloc && (msb >= 0)) {\n        uint_fast32_t freelist_size = (uint_fast32_t)1 << msb;\n        if (size > freelist_size) {\n            msb++;\n        }\n    }", "new": "    if (is_alloc) {\n        int_fast8_t msb = vsf_msb32(size);\n        uint_fast32_t freelist_size = (uint_fast32_t)1 << msb;\n        if (size > freelist_size) {\n            size = freelist_size << 1;\n        }\n    }\n    int_fast8_t msb = vsf_msb32(size);"}, {"name": "heap_calloc_no_overflow_check", "file": "source/service/heap/vsf_heap.c", "old": "    if ((n != 0) && (size > (UINT_FAST32_MAX / n))) {\n        return NULL;\n    }", "new": ""}, {"name": "heap_strdup_oom_deref_mcb", "file": "source/service/heap/vsf_heap.c", "old": "        if (new_str != NULL) {\n            memcpy(new_str, str, str_len);\n            new_str[str_len] = '\\0';\n#if VSF_HEAP_CFG_TRACE_LEAKAGE == ENABLED\n            vsf_heap_mcb_t *mcb = __vsf_heap_get_mcb((uint8_t *)new_str);\n            mcb->caller = caller;\n#endif\n        }", "new": "        if (new_str != NULL) {\n            memcpy(new_str, str, str_len);\n            new_str[str_len] = '\\0';\n        }\n#if VSF_HEAP_CFG_TRACE_LEAKAGE == ENABLED\n        vsf_heap_mcb_t *mcb = __vsf_heap_get_mcb((uint8_t *)new_str);\n        mcb->caller = caller;\n#endif"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_HEAP_CLASS_IMPLEMENT

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define vsf_arch_get_lr()          ((uintptr_t)0xCAFEBABEu)

#include "service/heap/vsf_heap.h"

int_fast8_t vsf_msb32(uint_fast32_t a)
{
    uint32_t v = (uint32_t)a;
    if (0u == v) {
        return -1;
    }
    int_fast8_t r = 0;
    if (v >= 0x10000u) {
        v /= 0x10000u;
        r += 16;
    }
    if (v >= 0x100u) {
        v /= 0x100u;
        r += 8;
    }
    if (v >= 0x10u) {
        v /= 0x10u;
        r += 4;
    }
    if (v >= 0x4u) {
        v /= 0x4u;
        r += 2;
    }
    if (v >= 0x2u) {
        r += 1;
    }
    return r;
}

static uint32_t acsl_alloc_calls = 0u;

void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)size;
    (void)alignment;
    acsl_alloc_calls++;
    return NULL;
}

void vsf_arch_heap_free(void *buffer)
{
    (void)buffer;
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    (void)buffer;
    (void)size;
    return NULL;
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    (void)buffer;
    return 0u;
}

#include "service/heap/vsf_heap.c"
