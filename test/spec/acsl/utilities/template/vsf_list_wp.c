// @acsl-json {"units": [{"unit": "utilities_list", "description": "Slist NULL guards, slist_foreach, dlist_remove_after/before, and dlist_insert WP/RTE", "mode": "wp", "cpp_args": ["-Isource/utilities/template"], "wp_args": ["-acsl-import", "test/spec/acsl/utilities/template/vsf_dlist_proof.acsl", "-acsl-import", "test/spec/acsl/utilities/template/vsf_list_proof.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_slist_get_index_imp", "__vsf_slist_remove_imp", "__vsf_slist_append_imp", "wp_slist_foreach_two", "wp_dlist_remove_after_two", "wp_dlist_remove_before_two", "wp_dlist_insert_empty", "wp_dlist_insert_head_nonempty"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "slist_get_index_no_null_guard", "file": "source/utilities/template/vsf_list.c", "old": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n    if ((NULL == this_ptr) || (NULL == item)) {\n        return -1;\n    }", "new": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));"}, {"name": "slist_remove_no_null_guard", "file": "source/utilities/template/vsf_list.c", "old": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n    if ((NULL == this_ptr) || (NULL == item)) {\n        return NULL;\n    }\n\n    while (NULL != this_ptr->head) {\n        if ((void *)(this_ptr->head) == item) {", "new": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n\n    while (NULL != this_ptr->head) {\n        if ((void *)(this_ptr->head) == item) {"}, {"name": "slist_append_no_null_guard", "file": "source/utilities/template/vsf_list.c", "old": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n    if ((NULL == this_ptr) || (NULL == item)) {\n        return NULL;\n    }\n\n    while (NULL != this_ptr->head) {\n        this_ptr = __vsf_get_slist_address(this_ptr->head, list_offset);", "new": "    VSF_ASSERT((NULL != this_ptr) && (NULL != item));\n\n    while (NULL != this_ptr->head) {\n        this_ptr = __vsf_get_slist_address(this_ptr->head, list_offset);"}, {"name": "slist_foreach_head_step", "file": "source/utilities/template/vsf_list.h", "old": "            *next = __item_ptr                                                  \\\n                ?   (__host_type *)(__item_ptr->__member.next)                  \\\n                :   NULL;                                                       \\\n            __item_ptr != NULL;             /* loop condition */                \\\n            _ = __item_ptr = next, next = __item_ptr                            \\\n                ?   (__host_type *)(__item_ptr->__member.next)                  \\\n                :   NULL)                   /* prepare for next iteration */", "new": "            *next = __item_ptr                                                  \\\n                ?   (__host_type *)                                             \\\n                        ((__host_type *)((__list_ptr)->head))->__member.next    \\\n                :   NULL;                                                       \\\n            __item_ptr != NULL;             /* loop condition */                \\\n            _ = __item_ptr = next, next = __item_ptr                            \\\n                ?   (__host_type *)                                             \\\n                       ((__host_type *)((__list_ptr)->head))->__member.next     \\\n                :   NULL)                   /* prepare for next iteration */"}]}, {"unit": "utilities_list_stack", "description": "Slist stack_init union head/next aliasing under Bytes WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Isource/utilities/template"], "wp_args": ["-acsl-import", "test/spec/acsl/utilities/template/vsf_dlist_proof.acsl", "-acsl-import", "test/spec/acsl/utilities/template/vsf_list_proof.acsl", "-wp-rte", "-wp-model", "Bytes"], "functions": ["wp_slist_stack_init_check"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "slist_stack_init_noop", "file": "source/utilities/template/vsf_list.h", "old": "#define vsf_slist_stack_init(__list_ptr)    vsf_slist_init(__list_ptr)", "new": "#define vsf_slist_stack_init(__list_ptr)    ((void)(__list_ptr))"}]}]}
#define VSF_ACSL_COUNT_ASSERTS 1

#include "utilities/template/vsf_list.c"

typedef struct wp_sitem_t {
    vsf_slist_node_t node;
    uint32_t key;
} wp_sitem_t;

typedef struct wp_ditem_t {
    vsf_dlist_node_t node;
    uint32_t key;
} wp_ditem_t;

int wp_slist_stack_init_check(vsf_slist_t *stack)
{
    vsf_slist_stack_init(stack);
    return vsf_slist_is_empty(stack) ? 1 : 0;
}

uint32_t wp_slist_foreach_two(wp_sitem_t *a, wp_sitem_t *b)
{
    vsf_slist_t list;
    list.head = a;
    a->node.next = b;
    b->node.next = NULL;

    uint32_t count = 0u;
    uint32_t sum = 0u;
    vsf_slist_foreach(wp_sitem_t, node, &list, cur) {
        count++;
        sum += cur->key;
    }
    return (count == 2u) ? sum : 0u;
}

int wp_dlist_remove_after_two(vsf_dlist_t *list, wp_ditem_t *a, wp_ditem_t *b)
{
    vsf_dlist_init(list);
    vsf_dlist_init_node(wp_ditem_t, node, a);
    vsf_dlist_init_node(wp_ditem_t, node, b);
    vsf_dlist_add_to_tail(wp_ditem_t, node, list, a);
    vsf_dlist_add_to_tail(wp_ditem_t, node, list, b);

    wp_ditem_t *rem_after = NULL;
    vsf_dlist_remove_after(wp_ditem_t, node, list, &a->node, rem_after);
    (void)rem_after;
    return (list->head == &a->node && list->tail == &a->node &&
            b->node.next == NULL && b->node.prev == NULL) ? 1 : 0;
}

int wp_dlist_remove_before_two(vsf_dlist_t *list, wp_ditem_t *a, wp_ditem_t *b)
{
    vsf_dlist_init(list);
    vsf_dlist_init_node(wp_ditem_t, node, a);
    vsf_dlist_init_node(wp_ditem_t, node, b);
    vsf_dlist_add_to_tail(wp_ditem_t, node, list, a);
    vsf_dlist_add_to_tail(wp_ditem_t, node, list, b);

    wp_ditem_t *rem_before = NULL;
    vsf_dlist_remove_before(wp_ditem_t, node, list, &b->node, rem_before);
    (void)rem_before;
    return (list->head == &b->node && list->tail == &b->node &&
            a->node.next == NULL && a->node.prev == NULL) ? 1 : 0;
}

int wp_dlist_insert_empty(vsf_dlist_t *list, wp_ditem_t *a)
{
    vsf_dlist_init(list);
    vsf_dlist_insert(wp_ditem_t, node, list, a, _->key >= a->key);
    return (list->head == &a->node && list->tail == &a->node) ? 1 : 0;
}

int wp_dlist_insert_head_nonempty(vsf_dlist_t *list, wp_ditem_t *a, wp_ditem_t *b)
{
    vsf_dlist_init(list);
    vsf_dlist_init_node(wp_ditem_t, node, a);
    vsf_dlist_add_to_tail(wp_ditem_t, node, list, a);
    vsf_dlist_insert(wp_ditem_t, node, list, b, 1);
    return (list->head == &b->node && list->tail == &a->node && b->node.next == &a->node) ? 1 : 0;
}
