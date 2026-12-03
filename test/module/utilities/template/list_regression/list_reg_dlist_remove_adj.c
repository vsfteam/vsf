#include <stddef.h>
#include <stdio.h>
#include "utilities/template/vsf_list.h"

typedef struct dlist_item_t {
    int id;
    vsf_dlist_node_t node;
} dlist_item_t;

int main(void)
{
    vsf_dlist_t list;
    dlist_item_t a = { .id = 1 };
    dlist_item_t b = { .id = 2 };
    dlist_item_t c = { .id = 3 };
    dlist_item_t *removed = NULL;

    vsf_dlist_init(&list);
    vsf_dlist_add_to_tail(dlist_item_t, node, &list, &a);
    vsf_dlist_add_to_tail(dlist_item_t, node, &list, &b);
    vsf_dlist_add_to_tail(dlist_item_t, node, &list, &c);

    vsf_dlist_remove_after(dlist_item_t, node, &list, &a.node, removed);
    if (removed != &b
    ||  a.node.next != &c.node
    ||  c.node.prev != &a.node
    ||  b.node.next != NULL
    ||  b.node.prev != NULL
    ||  list.head != &a.node
    ||  list.tail != &c.node) {
        printf("FAIL dlist_remove_after middle\n");
        return 1;
    }

    vsf_dlist_remove_after(dlist_item_t, node, &list, &c.node, removed);
    if (removed != NULL || list.head != &a.node || list.tail != &c.node) {
        printf("FAIL dlist_remove_after tail\n");
        return 1;
    }

    vsf_dlist_remove_before(dlist_item_t, node, &list, &c.node, removed);
    if (removed != &a
    ||  list.head != &c.node
    ||  list.tail != &c.node
    ||  c.node.prev != NULL
    ||  c.node.next != NULL
    ||  a.node.next != NULL
    ||  a.node.prev != NULL) {
        printf("FAIL dlist_remove_before head\n");
        return 1;
    }

    vsf_dlist_remove_before(dlist_item_t, node, &list, &c.node, removed);
    if (removed != NULL || list.head != &c.node || list.tail != &c.node) {
        printf("FAIL dlist_remove_before empty prev\n");
        return 1;
    }

    printf("PASS dlist_remove_after and dlist_remove_before\n");
    return 0;
}
