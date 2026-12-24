/* @acsl-json {"unit": "component_cached_mal", "description": "Cached MAL fini leak, read/write error propagation, and erase coherence WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_CACHED_MAL", "-Itest/spec/acsl/component/mal"], "wp_args": ["-acsl-import", "test/spec/acsl/component/mal/cached_mal_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["vsf_peda_func___vk_cached_mal_init", "vsf_peda_func___vk_cached_mal_fini", "vsf_peda_func___vk_cached_mal_read", "vsf_peda_func___vk_cached_mal_write", "vsf_peda_func___vk_cached_mal_erase"], "provers": "qed,alt-ergo,z3", "timeout": 5, "mutants": [{"name": "revert_clean_fini_free", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "old": "        } else {\n            if (pthis->cache != NULL) {\n                vsf_heap_free(pthis->cache);\n                pthis->cache = NULL;\n            }\n            pthis->cache_valid = false;\n            vsf_eda_return(VSF_ERR_NONE);\n        }", "new": "        } else {\n            vsf_eda_return(VSF_ERR_NONE);\n        }"}, {"name": "revert_read_mask_backend", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "old": "            int32_t result = (int32_t)vsf_eda_get_return_value();\n            if (result < 0) {\n                vsf_eda_return(result);\n                break;\n            }\n            uint32_t done = vsf_min((uint32_t)result, vsf_local.req_size);\n            vsf_local.rsize += done;\n            if ((done < vsf_local.req_size) || !pthis->cache_valid || (0 == cur_size)) {\n                vsf_eda_return(vsf_local.rsize);\n                break;\n            }", "new": "            if (!pthis->cache_valid || (0 == cur_size)) {\n                vsf_eda_return(vsf_local.size);\n                break;\n            }"}, {"name": "revert_write_load_valid_early", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "old": "            uint64_t aligned_addr = cur_addr & ~((uint64_t)pthis->cache_size - 1);\n            pthis->cache_pos = cur_addr - aligned_addr;\n            pthis->cache_addr = aligned_addr;\n            vsf_local.is_loading = true;", "new": "            uint64_t aligned_addr = cur_addr & ~((uint64_t)pthis->cache_size - 1);\n            pthis->cache_valid = true;\n            pthis->cache_pos = cur_addr - aligned_addr;\n            pthis->cache_addr = aligned_addr;\n            vsf_local.is_loading = true;"}, {"name": "revert_erase_early_invalidate", "file": "source/component/mal/driver/cached_mal/vsf_cached_mal.c", "old": "    case VSF_EVT_INIT: {\n            vsf_err_t err = vk_mal_erase(pthis->host_mal, vsf_local.addr, vsf_local.size);\n            if (err < 0) {\n                vsf_eda_return(err);\n            }\n        }\n        break;\n    case VSF_EVT_RETURN: {\n            vsf_err_t err = (vsf_err_t)vsf_eda_get_return_value();\n            if ((VSF_ERR_NONE == err) && pthis->cache_valid && (pthis->cache != NULL)) {\n                if (    (vsf_local.addr < pthis->cache_addr + pthis->cache_size)\n                    &&  (   (0 == vsf_local.size)\n                        ||  (vsf_local.addr >= pthis->cache_addr)\n                        ||  (pthis->cache_addr - vsf_local.addr < vsf_local.size))) {\n                    pthis->cache_valid = false;\n                }\n            }\n            vsf_eda_return(err);\n        }", "new": "    case VSF_EVT_INIT:\n        if (pthis->cache_valid && (vsf_local.addr == pthis->cache_addr) && (pthis->cache != NULL)) {\n            pthis->cache_valid = false;\n        }\n        vk_mal_erase(pthis->host_mal, vsf_local.addr, vsf_local.size);\n        break;\n    case VSF_EVT_RETURN:\n        vsf_eda_return(vsf_eda_get_return_value());"}]} */
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_MAL_CLASS_INHERIT__
#define __VSF_CACHED_MAL_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "component/mal/vsf_mal.h"
#include "component/mal/driver/cached_mal/vsf_cached_mal.h"

static vk_cached_mal_t *vsf_acsl_cached_mal_pthis;

#undef __implement_vsf_peda1
#define __implement_vsf_peda1(__name)                                           \
    void vsf_peda_func(__name)(struct vsf_peda_local(__name) *vsf_plocal,       \
                               vsf_evt_t evt)                                   \
    {                                                                           \
        vk_cached_mal_t *vsf_pthis = vsf_acsl_cached_mal_pthis;                 \
        VSF_UNUSED_PARAM(vsf_pthis);                                            \
        VSF_KERNEL_ASSERT(NULL != vsf_pthis || NULL != vsf_plocal);

/*@ ghost extern unsigned int vsf_acsl_heap_live; */
/*@ ghost extern uint_fast32_t vsf_acsl_blksz; */
/*@ ghost extern unsigned char vsf_acsl_returned; */
/*@ ghost extern uintptr_t vsf_acsl_ret_val; */
/*@ ghost extern uintptr_t vsf_acsl_child_ret; */
/*@ ghost extern unsigned char vsf_acsl_read_called; */
/*@ ghost extern unsigned char vsf_acsl_write_called; */
/*@ ghost extern unsigned char vsf_acsl_erase_called; */
/*@ ghost extern vsf_err_t vsf_acsl_read_call_err; */
/*@ ghost extern vsf_err_t vsf_acsl_write_call_err; */
/*@ ghost extern vsf_err_t vsf_acsl_erase_call_err; */

/*@
  requires vsf_acsl_heap_live < 0xFFFFFFFFu;
  assigns vsf_acsl_heap_live;
  ensures \result != \null ==> vsf_acsl_heap_live == \old(vsf_acsl_heap_live) + 1u;
  ensures \result == \null ==> vsf_acsl_heap_live == \old(vsf_acsl_heap_live);
*/
extern void *vsf_heap_malloc(uint_fast32_t size);

/*@
  requires ptr != \null;
  requires vsf_acsl_heap_live > 0u;
  assigns vsf_acsl_heap_live;
  ensures vsf_acsl_heap_live == \old(vsf_acsl_heap_live) - 1u;
*/
extern void vsf_heap_free(void *ptr);

/*@
  assigns vsf_acsl_returned, vsf_acsl_ret_val;
  ensures vsf_acsl_returned == 1;
  ensures vsf_acsl_ret_val == return_value;
  ensures \result == \true;
*/
extern bool __vsf_eda_return(uintptr_t return_value);

/*@
  assigns \nothing;
  ensures \result == vsf_acsl_child_ret;
*/
extern uintptr_t vsf_eda_get_return_value(void);

/*@
  assigns \nothing;
  ensures \result == vsf_acsl_blksz;
*/
extern uint_fast32_t vk_mal_blksz(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op);

/*@
  requires \valid(mem);
  assigns mem->buffer, mem->size;
  ensures mem->buffer == \null && mem->size == 0u;
  ensures \result == \false;
*/
extern bool vk_mal_prepare_buffer(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, vsf_mal_op_t op, vsf_mem_t *mem);

/*@
  requires vsf_acsl_read_called < 255;
  assigns vsf_acsl_read_called;
  ensures vsf_acsl_read_called == \old(vsf_acsl_read_called) + 1;
  ensures \result == vsf_acsl_read_call_err;
*/
extern vsf_err_t vk_mal_read(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, uint8_t *buff);

/*@
  requires vsf_acsl_write_called < 255;
  assigns vsf_acsl_write_called;
  ensures vsf_acsl_write_called == \old(vsf_acsl_write_called) + 1;
  ensures \result == vsf_acsl_write_call_err;
*/
extern vsf_err_t vk_mal_write(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size, uint8_t *buff);

/*@
  requires vsf_acsl_erase_called < 255;
  assigns vsf_acsl_erase_called;
  ensures vsf_acsl_erase_called == \old(vsf_acsl_erase_called) + 1;
  ensures \result == vsf_acsl_erase_call_err;
*/
extern vsf_err_t vk_mal_erase(vk_mal_t *pthis, uint_fast64_t addr, uint_fast32_t size);

#include "component/mal/driver/cached_mal/vsf_cached_mal.c"
