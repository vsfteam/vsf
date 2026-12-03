#include <stddef.h>
#include <stdio.h>
#include "utilities/template/vsf_list.h"

typedef struct stack_item_t {
    int id;
    vsf_slist_node_t node;
} stack_item_t;

int main(void)
{
    vsf_slist_t stack;
    stack_item_t a = { .id = 1 };
    stack_item_t b = { .id = 2 };
    stack_item_t *popped = NULL;

    stack.head = &a;
    vsf_slist_stack_init(&stack);
    if (!vsf_slist_is_empty(&stack)) {
        printf("FAIL slist_stack_init did not clear head\n");
        return 1;
    }

    vsf_slist_stack_push(stack_item_t, node, &stack, &a);
    vsf_slist_stack_push(stack_item_t, node, &stack, &b);

    vsf_slist_stack_pop(stack_item_t, node, &stack, popped);
    if (popped != &b) {
        printf("FAIL slist_stack_pop first=%p expected=%p\n", (void *)popped, (void *)&b);
        return 1;
    }

    vsf_slist_stack_pop(stack_item_t, node, &stack, popped);
    if (popped != &a) {
        printf("FAIL slist_stack_pop second=%p expected=%p\n", (void *)popped, (void *)&a);
        return 1;
    }

    if (!vsf_slist_is_empty(&stack)) {
        printf("FAIL slist_stack not empty after popping all items\n");
        return 1;
    }

    printf("PASS slist_stack_init push/pop LIFO\n");
    return 0;
}
