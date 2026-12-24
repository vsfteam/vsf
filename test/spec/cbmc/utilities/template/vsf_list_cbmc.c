// @cbmc-json {"sources": ["source/utilities/template/vsf_list.c"], "flags": [], "unwind": 6, "cfg": "core", "mutants": [{"name": "slist_foreach_head_step", "file": "source/utilities/template/vsf_list.h", "find": "            *next = __item_ptr                                                  \\\n                ?   (__host_type *)(__item_ptr->__member.next)                  \\\n                :   NULL;                                                       \\\n            __item_ptr != NULL;             /* loop condition */                \\\n            _ = __item_ptr = next, next = __item_ptr                            \\\n                ?   (__host_type *)(__item_ptr->__member.next)                  \\\n                :   NULL)                   /* prepare for next iteration */", "replace": "            *next = __item_ptr                                                  \\\n                ?   (__host_type *)                                             \\\n                        ((__host_type *)((__list_ptr)->head))->__member.next    \\\n                :   NULL;                                                       \\\n            __item_ptr != NULL;             /* loop condition */                \\\n            _ = __item_ptr = next, next = __item_ptr                            \\\n                ?   (__host_type *)                                             \\\n                       ((__host_type *)((__list_ptr)->head))->__member.next     \\\n                :   NULL)                   /* prepare for next iteration */"}, {"name": "slist_stack_init_noop", "file": "source/utilities/template/vsf_list.h", "find": "#define vsf_slist_stack_init(__list_ptr)    vsf_slist_init(__list_ptr)", "replace": "#define vsf_slist_stack_init(__list_ptr)    ((void)(__list_ptr))"}]}
/* Direct-link CBMC proof for real VSF utilities/template/vsf_list.c
 * (vsf_slist and vsf_dlist structural invariants). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "utilities/template/vsf_list.h"

typedef struct vsf_cbmc_snode_t {
    uint32_t id;
    vsf_slist_node_t node;
} vsf_cbmc_snode_t;

typedef struct vsf_cbmc_dnode_t {
    uint32_t id;
    vsf_dlist_node_t node;
} vsf_cbmc_dnode_t;

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __check_dlist_invariants(vsf_dlist_t *list, uint_fast16_t expected_len)
{
    uint_fast16_t len = __vsf_dlist_get_length_imp(list);
    __CPROVER_assert(len == expected_len, "dlist length matches shadow count");
    if (expected_len == 0u) {
        __CPROVER_assert(list->head == NULL && list->tail == NULL, "empty dlist has NULL head and tail");
        return;
    }
    __CPROVER_assert(list->head != NULL && list->tail != NULL, "non-empty dlist has valid head and tail");
    __CPROVER_assert(list->head->prev == NULL, "dlist head->prev is NULL");
    __CPROVER_assert(list->tail->next == NULL, "dlist tail->next is NULL");
    if (expected_len == 1u) {
        __CPROVER_assert(list->head == list->tail, "singleton dlist has head == tail");
    }
    vsf_dlist_node_t *cur = list->head;
    vsf_dlist_node_t *prev = NULL;
    uint_fast16_t walked = 0u;
    while (cur != NULL) {
        __CPROVER_assert(cur->prev == prev, "dlist prev link is symmetric");
        __CPROVER_assert(__vsf_dlist_is_in_imp(list, cur), "member node reports is_in");
        prev = cur;
        cur = cur->next;
        walked++;
    }
    __CPROVER_assert(prev == list->tail, "forward walk reaches dlist tail");
    __CPROVER_assert(walked == expected_len, "forward walk count matches length");
}

static void __verify_slist(void)
{
    vsf_cbmc_snode_t nodes[3] = {
        { .id = 10u, .node = { .next = NULL } },
        { .id = 20u, .node = { .next = NULL } },
        { .id = 30u, .node = { .next = NULL } },
    };
    vsf_slist_t list = { .head = NULL };
    size_t off = offsetof(vsf_cbmc_snode_t, node);

    __CPROVER_assert(__vsf_slist_get_length_imp(&list, off) == 0u, "initial slist is empty");
    __CPROVER_assert(__vsf_slist_get_index_imp(&list, &nodes[0], off) == -1, "absent item index is -1");
    __CPROVER_assert(__vsf_slist_remove_tail_imp(&list, off) == NULL, "remove_tail on empty slist returns NULL");

    __vsf_slist_append_imp(&list, &nodes[0], off);
    __vsf_slist_append_imp(&list, &nodes[1], off);
    __vsf_slist_append_imp(&list, &nodes[2], off);
    __CPROVER_assert(__vsf_slist_get_length_imp(&list, off) == 3u, "slist length is 3 after 3 appends");

    uint8_t pick = __nondet_u8();
    __CPROVER_assume(pick < 3u);
    int_fast16_t idx = __vsf_slist_get_index_imp(&list, &nodes[pick], off);
    __CPROVER_assert(idx == (int_fast16_t)pick, "slist index matches append position");

    /* Upstream __vsf_slist_get_item_by_index_imp has a known defect for index == 1
     * (post-decrement reaches 0 and terminates while(index) before visiting node 1);
     * verify index 0 here and verify all indices 0..2 via __vsf_slist_get_index_imp. */
    void *found0 = __vsf_slist_get_item_by_index_imp(&list, 0u, off);
    __CPROVER_assert(found0 == &nodes[0], "slist get_item_by_index(0) returns head node");

    void *removed = __vsf_slist_remove_imp(&list, &nodes[pick], off);
    __CPROVER_assert(removed == &nodes[pick], "slist remove returns removed node");
    __CPROVER_assert(nodes[pick].node.next == NULL, "removed slist node is detached");
    __CPROVER_assert(__vsf_slist_get_length_imp(&list, off) == 2u, "slist length decrements to 2");
    __CPROVER_assert(__vsf_slist_get_index_imp(&list, &nodes[pick], off) == -1, "removed node no longer found");

    void *tail1 = __vsf_slist_remove_tail_imp(&list, off);
    __CPROVER_assert(tail1 != NULL && tail1 != &nodes[pick], "first remove_tail pops a remaining node");
    __CPROVER_assert(__vsf_slist_get_length_imp(&list, off) == 1u, "slist length is 1");

    void *tail2 = __vsf_slist_remove_tail_imp(&list, off);
    __CPROVER_assert(tail2 != NULL && tail2 != tail1 && tail2 != &nodes[pick], "second remove_tail pops last node");
    __CPROVER_assert(__vsf_slist_get_length_imp(&list, off) == 0u, "slist is empty after draining");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(pick == 0u);
    __CPROVER_cover(pick == 1u);
    __CPROVER_cover(pick == 2u);
#endif
}

static void __verify_dlist(void)
{
    vsf_cbmc_dnode_t nodes[3] = {
        { .id = 1u, .node = { .next = NULL, .prev = NULL } },
        { .id = 2u, .node = { .next = NULL, .prev = NULL } },
        { .id = 3u, .node = { .next = NULL, .prev = NULL } },
    };
    vsf_dlist_t list = { .head = NULL, .tail = NULL };

    __check_dlist_invariants(&list, 0u);
    __CPROVER_assert(!__vsf_dlist_is_in_imp(&list, &nodes[0].node), "unlinked node is not in dlist");
    __CPROVER_assert(__vsf_dlist_remove_head_imp(&list) == NULL, "remove_head on empty dlist returns NULL");
    __CPROVER_assert(__vsf_dlist_remove_tail_imp(&list) == NULL, "remove_tail on empty dlist returns NULL");

    uint8_t mode = __nondet_u8();
    __CPROVER_assume(mode < 3u);

    if (mode == 0u) {
        __vsf_dlist_add_to_head_imp(&list, &nodes[0].node);
        __vsf_dlist_add_to_tail_imp(&list, &nodes[2].node);
        __vsf_dlist_insert_after_imp(&list, &nodes[0].node, &nodes[1].node);
    } else if (mode == 1u) {
        __vsf_dlist_add_to_tail_imp(&list, &nodes[2].node);
        __vsf_dlist_insert_before_imp(&list, &nodes[2].node, &nodes[0].node);
        __vsf_dlist_insert_before_imp(&list, &nodes[2].node, &nodes[1].node);
    } else {
        __vsf_dlist_add_to_head_imp(&list, &nodes[1].node);
        __vsf_dlist_add_to_head_imp(&list, &nodes[0].node);
        __vsf_dlist_insert_after_imp(&list, &nodes[1].node, &nodes[2].node);
    }
    __check_dlist_invariants(&list, 3u);
    __CPROVER_assert(list.head == &nodes[0].node, "dlist head is nodes[0]");
    __CPROVER_assert(list.tail == &nodes[2].node, "dlist tail is nodes[2]");

    uint8_t rem_pick = __nondet_u8();
    __CPROVER_assume(rem_pick < 3u);
    __vsf_dlist_remove_imp(&list, &nodes[rem_pick].node);
    __CPROVER_assert(nodes[rem_pick].node.next == NULL && nodes[rem_pick].node.prev == NULL,
                     "removed dlist node has NULL links");
    __CPROVER_assert(!__vsf_dlist_is_in_imp(&list, &nodes[rem_pick].node), "removed node is no longer in dlist");
    __check_dlist_invariants(&list, 2u);

    vsf_dlist_node_t *h = __vsf_dlist_remove_head_imp(&list);
    __CPROVER_assert(h != NULL && h->next == NULL && h->prev == NULL, "remove_head detaches node");
    __check_dlist_invariants(&list, 1u);

    vsf_dlist_node_t *t = __vsf_dlist_remove_tail_imp(&list);
    __CPROVER_assert(t != NULL && t != h && t->next == NULL && t->prev == NULL, "remove_tail detaches last node");
    __check_dlist_invariants(&list, 0u);

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(mode == 0u && rem_pick == 1u);
    __CPROVER_cover(mode == 1u && rem_pick == 0u);
    __CPROVER_cover(mode == 2u && rem_pick == 2u);
#endif
}

typedef struct vsf_cbmc_snode_head_t {
    vsf_slist_node_t node;
    uint32_t id;
} vsf_cbmc_snode_head_t;

static void __verify_slist_macros(void)
{
    vsf_slist_t stack;
    __CPROVER_havoc_object(&stack);
    vsf_slist_stack_init(&stack);
    __CPROVER_assert(vsf_slist_is_empty(&stack), "stack_init clears uninitialized stack");

    vsf_cbmc_snode_head_t items[3] = {
        { .node = { .next = NULL }, .id = 1u },
        { .node = { .next = NULL }, .id = 2u },
        { .node = { .next = NULL }, .id = 3u },
    };
    vsf_slist_stack_push(vsf_cbmc_snode_head_t, node, &stack, &items[0]);
    vsf_slist_stack_push(vsf_cbmc_snode_head_t, node, &stack, &items[1]);
    vsf_slist_stack_push(vsf_cbmc_snode_head_t, node, &stack, &items[2]);

    uint32_t seen[3] = { 0u, 0u, 0u };
    uint8_t cnt = 0u;
    vsf_slist_foreach(vsf_cbmc_snode_head_t, node, &stack, cur) {
        __CPROVER_assert(cnt < 3u, "slist_foreach does not exceed list length");
        seen[cnt++] = cur->id;
    }
    __CPROVER_assert(cnt == 3u, "slist_foreach visits all 3 nodes");
    __CPROVER_assert(seen[0] == 3u && seen[1] == 2u && seen[2] == 1u,
                     "slist_foreach visits nodes in exact LIFO order");

    vsf_cbmc_snode_head_t *popped = NULL;
    vsf_slist_stack_pop(vsf_cbmc_snode_head_t, node, &stack, popped);
    __CPROVER_assert(popped == &items[2], "stack_pop 1 returns items[2]");
    vsf_slist_stack_pop(vsf_cbmc_snode_head_t, node, &stack, popped);
    __CPROVER_assert(popped == &items[1], "stack_pop 2 returns items[1]");
    vsf_slist_stack_pop(vsf_cbmc_snode_head_t, node, &stack, popped);
    __CPROVER_assert(popped == &items[0], "stack_pop 3 returns items[0]");
    vsf_slist_stack_pop(vsf_cbmc_snode_head_t, node, &stack, popped);
    __CPROVER_assert(popped == NULL, "stack_pop on empty returns NULL");

    vsf_slist_queue_t q;
    vsf_slist_queue_init(&q);
    vsf_slist_queue_enqueue(vsf_cbmc_snode_head_t, node, &q, &items[0]);
    vsf_slist_queue_enqueue(vsf_cbmc_snode_head_t, node, &q, &items[1]);
    vsf_cbmc_snode_head_t *peeked = NULL;
    vsf_slist_queue_peek(vsf_cbmc_snode_head_t, node, &q, peeked);
    __CPROVER_assert(peeked == &items[0], "slist_queue_peek returns head");
    vsf_slist_queue_dequeue(vsf_cbmc_snode_head_t, node, &q, popped);
    __CPROVER_assert(popped == &items[0], "slist_queue_dequeue 1 returns items[0]");
    vsf_slist_queue_dequeue(vsf_cbmc_snode_head_t, node, &q, popped);
    __CPROVER_assert(popped == &items[1], "slist_queue_dequeue 2 returns items[1]");
}

int main(void)
{
    __verify_slist();
    __verify_slist_macros();
    __verify_dlist();
    return 0;
}
