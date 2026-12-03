#include <stdio.h>
#include <stddef.h>
#include "utilities/template/vsf_list.h"

typedef struct slist_item_t {
    int key;
    vsf_slist_node_t node;
} slist_item_t;

#if defined(__GNUC__) || defined(__clang__)
#   define NOINLINE __attribute__((noinline))
#else
#   define NOINLINE
#endif

static NOINLINE void * case_slist_insert_local(slist_item_t *a, slist_item_t *b)
{
    vsf_slist_t list = { NULL };
    vsf_slist_insert(slist_item_t, node, &list, a, _->key > a->key);
    if (vsf_slist_is_empty(&list)) {
        return NULL;
    }
    vsf_slist_insert(slist_item_t, node, &list, b, _->key > b->key);
    return list.head;
}

static NOINLINE void * case_slist_insert_ptr(vsf_slist_t *list, slist_item_t *a)
{
    list->head = NULL;
    vsf_slist_insert(slist_item_t, node, list, a, _->key > a->key);
    return list->head;
}

static NOINLINE void * case_slist_add_to_head_ptr(vsf_slist_t *list, slist_item_t *a)
{
    list->head = NULL;
    vsf_slist_add_to_head(slist_item_t, node, list, a);
    return list->head;
}

static NOINLINE void * case_slist_init_ptr(vsf_slist_t *list, slist_item_t *a)
{
    list->head = a;
    vsf_slist_init(list);
    return list->head;
}

static NOINLINE void * case_slist_discard_head_ptr(vsf_slist_t *list, slist_item_t *a)
{
    a->node.next = NULL;
    list->head = a;
    vsf_slist_discard_head(slist_item_t, node, list);
    return list->head;
}

static NOINLINE int case_slist_queue_empty_ptr(vsf_slist_queue_t *q, slist_item_t *a)
{
    q->head.next = NULL;
    q->tail.next = NULL;
    vsf_slist_queue_enqueue(slist_item_t, node, q, a);
    return vsf_slist_queue_is_empty(q) ? 1 : 0;
}

static NOINLINE slist_item_t * case_slist_peek_next_ptr(vsf_slist_t *list, slist_item_t **out_slot)
{
    *out_slot = NULL;
    vsf_slist_peek_next(slist_item_t, node, list, *out_slot);
    return *out_slot;
}

int main(void)
{
    int failures = 0;
    slist_item_t a = { .key = 20, .node = { NULL } };
    slist_item_t b = { .key = 10, .node = { NULL } };
    vsf_slist_t list;
    vsf_slist_queue_t queue;
    slist_item_t *slot = NULL;
    void *res;

    res = case_slist_insert_local(&a, &b);
    if (res != &b) {
        printf("FAIL case_slist_insert_local: got=%p expect=%p\n", res, (void *)&b);
        failures++;
    } else {
        printf("PASS case_slist_insert_local\n");
    }

    res = case_slist_insert_ptr(&list, &a);
    if (res != &a) {
        printf("FAIL case_slist_insert_ptr: got=%p expect=%p\n", res, (void *)&a);
        failures++;
    } else {
        printf("PASS case_slist_insert_ptr\n");
    }

    res = case_slist_add_to_head_ptr(&list, &a);
    if (res != &a) {
        printf("FAIL case_slist_add_to_head_ptr: got=%p expect=%p\n", res, (void *)&a);
        failures++;
    } else {
        printf("PASS case_slist_add_to_head_ptr\n");
    }

    res = case_slist_init_ptr(&list, &a);
    if (res != NULL) {
        printf("FAIL case_slist_init_ptr: got=%p expect=NULL\n", res);
        failures++;
    } else {
        printf("PASS case_slist_init_ptr\n");
    }

    res = case_slist_discard_head_ptr(&list, &a);
    if (res != NULL) {
        printf("FAIL case_slist_discard_head_ptr: got=%p expect=NULL\n", res);
        failures++;
    } else {
        printf("PASS case_slist_discard_head_ptr\n");
    }

    int empty = case_slist_queue_empty_ptr(&queue, &a);
    if (empty != 0) {
        printf("FAIL case_slist_queue_empty_ptr: got=%d expect=0\n", empty);
        failures++;
    } else {
        printf("PASS case_slist_queue_empty_ptr\n");
    }

    list.head = &a;
    slist_item_t *peeked = case_slist_peek_next_ptr(&list, &slot);
    if (peeked != &a) {
        printf("FAIL case_slist_peek_next_ptr: got=%p expect=%p\n", (void *)peeked, (void *)&a);
        failures++;
    } else {
        printf("PASS case_slist_peek_next_ptr\n");
    }

    printf("summary: failures=%d\n", failures);
    return failures == 0 ? 0 : 1;
}
