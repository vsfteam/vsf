/* @cbmc-json {"sources": ["source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_COUNT_ASSERTS=1"], "unwind": 4, "cfg": "core", "mutants": [{"name": "slist_get_index_no_null_guard", "file": "source/utilities/template/vsf_list.c", "find": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n    if ((NULL == this_ptr) || (NULL == item)) {\n        return -1;\n    }", "replace": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));"}, {"name": "slist_remove_no_null_guard", "file": "source/utilities/template/vsf_list.c", "find": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n    if ((NULL == this_ptr) || (NULL == item)) {\n        return NULL;\n    }\n\n    while (NULL != this_ptr->head) {\n        if ((void *)(this_ptr->head) == item) {", "replace": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n\n    while (NULL != this_ptr->head) {\n        if ((void *)(this_ptr->head) == item) {"}, {"name": "slist_append_no_null_guard", "file": "source/utilities/template/vsf_list.c", "find": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n    if ((NULL == this_ptr) || (NULL == item)) {\n        return NULL;\n    }\n\n    while (NULL != this_ptr->head) {\n        this_ptr = __vsf_get_slist_address(this_ptr->head, list_offset);", "replace": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n\n    while (NULL != this_ptr->head) {\n        this_ptr = __vsf_get_slist_address(this_ptr->head, list_offset);"}]} */
/* Direct-link CBMC proof for NULL-pointer defensive guards in
 * __vsf_slist_get_index_imp, __vsf_slist_remove_imp, and __vsf_slist_append_imp. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "utilities/template/vsf_list.h"

unsigned int vsf_cbmc_assert_fail_count = 0u;

typedef struct vsf_cbmc_null_sitem_t {
    uint32_t id;
    vsf_slist_node_t node;
} vsf_cbmc_null_sitem_t;

int main(void)
{
    vsf_slist_t list;
    vsf_slist_init(&list);
    vsf_cbmc_null_sitem_t item = { .id = 1u, .node = { .next = NULL } };
    size_t off = offsetof(vsf_cbmc_null_sitem_t, node);

    vsf_cbmc_assert_fail_count = 0u;

    __CPROVER_assert(__vsf_slist_get_index_imp(NULL, &item, off) == -1,
                     "get_index(NULL, item) returns -1");
    __CPROVER_assert(__vsf_slist_get_index_imp(&list, NULL, off) == -1,
                     "get_index(list, NULL) returns -1");

    __CPROVER_assert(__vsf_slist_remove_imp(NULL, &item, off) == NULL,
                     "remove(NULL, item) returns NULL");
    __CPROVER_assert(__vsf_slist_remove_imp(&list, NULL, off) == NULL,
                     "remove(list, NULL) returns NULL");

    __CPROVER_assert(__vsf_slist_append_imp(NULL, &item, off) == NULL,
                     "append(NULL, item) returns NULL");
    __CPROVER_assert(__vsf_slist_append_imp(&list, NULL, off) == NULL,
                     "append(list, NULL) returns NULL");

    __CPROVER_assert(vsf_cbmc_assert_fail_count == 6u,
                     "all 6 NULL calls trigger VSF_ASSERT before returning safely");

    return 0;
}
