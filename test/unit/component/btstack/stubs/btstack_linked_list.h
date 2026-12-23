#ifndef __BTSTACK_LINKED_LIST_H__
#define __BTSTACK_LINKED_LIST_H__

#include <stdbool.h>

typedef struct btstack_linked_item {
    struct btstack_linked_item *next;
} btstack_linked_item_t;

typedef btstack_linked_item_t * btstack_linked_list_t;

extern btstack_linked_item_t * btstack_linked_list_get_first_item(btstack_linked_list_t *list);
extern bool btstack_linked_list_remove(btstack_linked_list_t *list, btstack_linked_item_t *item);

#endif
