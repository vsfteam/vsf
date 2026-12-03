#include <stdio.h>
#include <stddef.h>
#include "utilities/template/vsf_list.h"

typedef struct dlist_item_t {
    int key;
    vsf_dlist_node_t node;
} dlist_item_t;

typedef struct slist_item_t {
    int key;
    vsf_slist_node_t node;
} slist_item_t;

#if defined(__GNUC__) || defined(__clang__)
#   define NOINLINE __attribute__((noinline))
#else
#   define NOINLINE
#endif

static NOINLINE int case_dlist_insert_order(vsf_dlist_t *list, dlist_item_t *a, dlist_item_t *b)
{
    vsf_dlist_init(list);
    vsf_dlist_init_node(dlist_item_t, node, a);
    list->head = &a->node;
    list->tail = &a->node;
    vsf_dlist_insert(dlist_item_t, node, list, b, _->key > b->key);
    if (list->head != &b->node || list->tail != &a->node) {
        return -1;
    }
    if (b->node.next != &a->node || a->node.prev != &b->node) {
        return -2;
    }
    return 0;
}

static NOINLINE int case_slist_c_ops(vsf_slist_t *list, slist_item_t *a, slist_item_t *b)
{
    vsf_slist_init(list);
    vsf_slist_append(slist_item_t, node, list, a);
    vsf_slist_append(slist_item_t, node, list, b);
    if (vsf_slist_get_length(slist_item_t, node, list) != 2) {
        return -1;
    }
    if (!vsf_slist_is_in(slist_item_t, node, list, b)) {
        return -2;
    }
    vsf_slist_remove(slist_item_t, node, list, a);
    if (list->head != b || vsf_slist_get_length(slist_item_t, node, list) != 1) {
        return -3;
    }
    return 0;
}

int main(void)
{
    int failures = 0;
    vsf_dlist_t dlist;
    dlist_item_t da = { .key = 20 };
    dlist_item_t db = { .key = 10 };
    vsf_slist_t slist;
    slist_item_t sa = { .key = 1 };
    slist_item_t sb = { .key = 2 };

    int rc = case_dlist_insert_order(&dlist, &da, &db);
    if (rc != 0) {
        printf("FAIL case_dlist_insert_order: rc=%d\n", rc);
        failures++;
    } else {
        printf("PASS case_dlist_insert_order\n");
    }

    rc = case_slist_c_ops(&slist, &sa, &sb);
    if (rc != 0) {
        printf("FAIL case_slist_c_ops: rc=%d\n", rc);
        failures++;
    } else {
        printf("PASS case_slist_c_ops\n");
    }

    printf("summary: failures=%d\n", failures);
    return failures == 0 ? 0 : 1;
}
