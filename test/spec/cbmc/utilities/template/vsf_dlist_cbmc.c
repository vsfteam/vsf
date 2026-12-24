/* @cbmc-json {"sources": ["source/utilities/template/vsf_list.c"], "flags": [], "unwind": 6, "cfg": "core", "mutants": [{"name": "dlist_remove_after_skip_unlink", "file": "source/utilities/template/vsf_list.h", "find": "        if (__vsf_list_tmp_name(node_nxt) != NULL) {                            \\\n            __vsf_dlist_remove_imp((__list_ptr),                                \\\n                    __vsf_list_tmp_name(node_nxt));                             \\\n            __vsf_dlist_ref(__host_type, __member,                              \\\n                    __vsf_list_tmp_name(node_nxt), (__item_ref_ptr));", "replace": "        if (__vsf_list_tmp_name(node_nxt) != NULL) {                            \\\n            __vsf_dlist_ref(__host_type, __member,                              \\\n                    __vsf_list_tmp_name(node_nxt), (__item_ref_ptr));"}, {"name": "dlist_remove_before_skip_unlink", "file": "source/utilities/template/vsf_list.h", "find": "        if (__vsf_list_tmp_name(node_prv) != NULL) {                            \\\n            __vsf_dlist_remove_imp((__list_ptr),                                \\\n                    __vsf_list_tmp_name(node_prv));                             \\\n            __vsf_dlist_ref(__host_type, __member,                              \\\n                    __vsf_list_tmp_name(node_prv), (__item_ref_ptr));", "replace": "        if (__vsf_list_tmp_name(node_prv) != NULL) {                            \\\n            __vsf_dlist_ref(__host_type, __member,                              \\\n                    __vsf_list_tmp_name(node_prv), (__item_ref_ptr));"}]} */
/* Direct-link CBMC proof for real VSF utilities/template/vsf_list.c
 * doubly-linked list (vsf_dlist_t) insert/remove/head/tail/order invariants
 * against a full shadow sequence model plus sorted vsf_dlist_insert. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "utilities/template/vsf_list.h"

enum {
    VSF_CBMC_DLIST_CAP = 4,
};

typedef struct vsf_cbmc_ditem_t {
    uint8_t id;
    uint8_t key;
    vsf_dlist_node_t node;
} vsf_cbmc_ditem_t;

typedef struct vsf_cbmc_dlist_shadow_t {
    uint8_t order[VSF_CBMC_DLIST_CAP];
    uint8_t len;
} vsf_cbmc_dlist_shadow_t;

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __vsf_cbmc_shadow_insert_at(vsf_cbmc_dlist_shadow_t *sh, uint8_t pos, uint8_t id)
{
    for (uint8_t i = sh->len; i > pos; i--) {
        sh->order[i] = sh->order[i - 1u];
    }
    sh->order[pos] = id;
    sh->len++;
}

static void __vsf_cbmc_shadow_remove_at(vsf_cbmc_dlist_shadow_t *sh, uint8_t pos)
{
    for (uint8_t i = pos; i + 1u < sh->len; i++) {
        sh->order[i] = sh->order[i + 1u];
    }
    sh->len--;
}

static void __vsf_cbmc_check_dlist(vsf_dlist_t *list, vsf_cbmc_ditem_t items[VSF_CBMC_DLIST_CAP],
                                   const vsf_cbmc_dlist_shadow_t *sh)
{
    uint_fast16_t len = __vsf_dlist_get_length_imp(list);
    __CPROVER_assert(len == sh->len, "dlist length equals shadow length");

    if (sh->len == 0u) {
        __CPROVER_assert(list->head == NULL && list->tail == NULL, "empty dlist has NULL head and tail");
    } else {
        __CPROVER_assert(list->head == &items[sh->order[0]].node, "dlist head matches shadow[0]");
        __CPROVER_assert(list->tail == &items[sh->order[sh->len - 1u]].node, "dlist tail matches shadow[len-1]");
        __CPROVER_assert(list->head->prev == NULL, "dlist head->prev is NULL");
        __CPROVER_assert(list->tail->next == NULL, "dlist tail->next is NULL");

        /* Forward walk matches exact shadow order. */
        vsf_dlist_node_t *cur = list->head;
        for (uint8_t i = 0u; i < sh->len; i++) {
            __CPROVER_assert(cur == &items[sh->order[i]].node, "forward walk matches shadow order");
            cur = cur->next;
        }
        __CPROVER_assert(cur == NULL, "forward walk terminates at NULL");

        /* Backward walk from tail matches exact reverse shadow order. */
        cur = list->tail;
        for (uint8_t i = sh->len; i > 0u; i--) {
            __CPROVER_assert(cur == &items[sh->order[i - 1u]].node, "backward walk matches reverse shadow order");
            cur = cur->prev;
        }
        __CPROVER_assert(cur == NULL, "backward walk terminates at NULL");
    }

    for (uint8_t id = 0u; id < VSF_CBMC_DLIST_CAP; id++) {
        bool expected_in = false;
        for (uint8_t i = 0u; i < sh->len; i++) {
            if (sh->order[i] == id) {
                expected_in = true;
            }
        }
        bool actual_in = __vsf_dlist_is_in_imp(list, &items[id].node);
        __CPROVER_assert(actual_in == expected_in, "dlist is_in matches shadow membership");
        if (!expected_in) {
            __CPROVER_assert(items[id].node.next == NULL && items[id].node.prev == NULL,
                             "detached node has NULL next and prev");
        }
    }
}

static void __vsf_cbmc_verify_dlist_ops(void)
{
    vsf_cbmc_ditem_t items[VSF_CBMC_DLIST_CAP] = {
        { .id = 0u, .key = 0u, .node = { .next = NULL, .prev = NULL } },
        { .id = 1u, .key = 0u, .node = { .next = NULL, .prev = NULL } },
        { .id = 2u, .key = 0u, .node = { .next = NULL, .prev = NULL } },
        { .id = 3u, .key = 0u, .node = { .next = NULL, .prev = NULL } },
    };
    vsf_dlist_t list = { .head = NULL, .tail = NULL };
    vsf_cbmc_dlist_shadow_t sh = { 0 };

    __vsf_cbmc_check_dlist(&list, items, &sh);
    __CPROVER_assert(__vsf_dlist_remove_head_imp(&list) == NULL, "remove_head on empty returns NULL");
    __CPROVER_assert(__vsf_dlist_remove_tail_imp(&list) == NULL, "remove_tail on empty returns NULL");

    /* Step 1: seed 2 elements via head/tail. */
    bool first_to_head = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
    if (first_to_head) {
        __vsf_dlist_add_to_head_imp(&list, &items[0].node);
        __vsf_cbmc_shadow_insert_at(&sh, 0u, 0u);
        __vsf_dlist_add_to_tail_imp(&list, &items[1].node);
        __vsf_cbmc_shadow_insert_at(&sh, 1u, 1u);
    } else {
        __vsf_dlist_add_to_tail_imp(&list, &items[1].node);
        __vsf_cbmc_shadow_insert_at(&sh, 0u, 1u);
        __vsf_dlist_add_to_head_imp(&list, &items[0].node);
        __vsf_cbmc_shadow_insert_at(&sh, 0u, 0u);
    }
    __vsf_cbmc_check_dlist(&list, items, &sh);

    /* Step 2: insert_before at symbolic anchor (head or tail). */
    uint8_t before_pos = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(before_pos < sh.len);
    uint8_t before_anchor = sh.order[before_pos];
    __vsf_dlist_insert_before_imp(&list, &items[before_anchor].node, &items[2].node);
    __vsf_cbmc_shadow_insert_at(&sh, before_pos, 2u);
    __vsf_cbmc_check_dlist(&list, items, &sh);

    /* Step 3: insert_after at symbolic anchor (head, middle, or tail). */
    uint8_t after_pos = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(after_pos < sh.len);
    uint8_t after_anchor = sh.order[after_pos];
    __vsf_dlist_insert_after_imp(&list, &items[after_anchor].node, &items[3].node);
    __vsf_cbmc_shadow_insert_at(&sh, (uint8_t)(after_pos + 1u), 3u);
    __vsf_cbmc_check_dlist(&list, items, &sh);

    /* Step 4: remove arbitrary position (head, middle, or tail). */
    uint8_t rem_pos = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(rem_pos < sh.len);
    uint8_t rem_id = sh.order[rem_pos];
    __vsf_dlist_remove_imp(&list, &items[rem_id].node);
    __vsf_cbmc_shadow_remove_at(&sh, rem_pos);
    __vsf_cbmc_check_dlist(&list, items, &sh);

    /* Step 5: drain remaining 3 elements via remove_head / remove_tail. */
    bool pop_head_first = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
    if (pop_head_first) {
        vsf_dlist_node_t *n = __vsf_dlist_remove_head_imp(&list);
        __CPROVER_assert(n == &items[sh.order[0]].node, "remove_head returns shadow head");
        __vsf_cbmc_shadow_remove_at(&sh, 0u);
    } else {
        vsf_dlist_node_t *n = __vsf_dlist_remove_tail_imp(&list);
        __CPROVER_assert(n == &items[sh.order[sh.len - 1u]].node, "remove_tail returns shadow tail");
        __vsf_cbmc_shadow_remove_at(&sh, (uint8_t)(sh.len - 1u));
    }
    __vsf_cbmc_check_dlist(&list, items, &sh);

    vsf_dlist_node_t *n1 = __vsf_dlist_remove_head_imp(&list);
    __CPROVER_assert(n1 == &items[sh.order[0]].node, "second drain pops head");
    __vsf_cbmc_shadow_remove_at(&sh, 0u);
    __vsf_cbmc_check_dlist(&list, items, &sh);

    vsf_dlist_node_t *n2 = __vsf_dlist_remove_tail_imp(&list);
    __CPROVER_assert(n2 == &items[sh.order[0]].node, "final drain pops last node");
    __vsf_cbmc_shadow_remove_at(&sh, 0u);
    __vsf_cbmc_check_dlist(&list, items, &sh);

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(before_pos == 0u && after_pos == 2u);
    __CPROVER_cover(before_pos == 1u && after_pos == 1u);
    __CPROVER_cover(rem_pos == 0u && pop_head_first);
    __CPROVER_cover(rem_pos == 2u && !pop_head_first);
    __CPROVER_cover(rem_pos == 3u && first_to_head);
#endif
}

static void __vsf_cbmc_verify_sorted_insert(void)
{
    vsf_cbmc_ditem_t items[3] = {
        { .id = 0u, .key = __vsf_cbmc_nondet_u8(), .node = { .next = NULL, .prev = NULL } },
        { .id = 1u, .key = __vsf_cbmc_nondet_u8(), .node = { .next = NULL, .prev = NULL } },
        { .id = 2u, .key = __vsf_cbmc_nondet_u8(), .node = { .next = NULL, .prev = NULL } },
    };
    vsf_dlist_t list;
    vsf_dlist_init(&list);

    for (uint8_t i = 0u; i < 3u; i++) {
        vsf_dlist_insert(vsf_cbmc_ditem_t, node, &list, &items[i], _->key >= items[i].key);
    }

    __CPROVER_assert(__vsf_dlist_get_length_imp(&list) == 3u, "sorted dlist has 3 items");
    vsf_cbmc_ditem_t *first = vsf_container_of(list.head, vsf_cbmc_ditem_t, node);
    vsf_cbmc_ditem_t *second = vsf_container_of(list.head->next, vsf_cbmc_ditem_t, node);
    vsf_cbmc_ditem_t *third = vsf_container_of(list.tail, vsf_cbmc_ditem_t, node);
    __CPROVER_assert(second->node.next == &third->node && third->node.prev == &second->node,
                     "sorted dlist links are consistent");
    __CPROVER_assert(first->key <= second->key && second->key <= third->key,
                     "vsf_dlist_insert maintains ascending key order");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(items[0].key > items[1].key && items[1].key > items[2].key);
#endif
}

static void __vsf_cbmc_verify_dlist_macros(void)
{
    vsf_cbmc_ditem_t items[4] = {
        { .id = 0u, .key = 10u, .node = { .next = NULL, .prev = NULL } },
        { .id = 1u, .key = 20u, .node = { .next = NULL, .prev = NULL } },
        { .id = 2u, .key = 30u, .node = { .next = NULL, .prev = NULL } },
        { .id = 3u, .key = 40u, .node = { .next = NULL, .prev = NULL } },
    };
    vsf_dlist_t list;
    vsf_dlist_init(&list);
    for (uint8_t i = 0u; i < 4u; i++) {
        vsf_dlist_queue_enqueue(vsf_cbmc_ditem_t, node, &list, &items[i]);
    }

    vsf_cbmc_ditem_t *removed = NULL;
    vsf_dlist_remove_after(vsf_cbmc_ditem_t, node, &list, &items[1].node, removed);
    __CPROVER_assert(removed == &items[2], "dlist_remove_after removes items[2]");
    __CPROVER_assert(items[2].node.next == NULL && items[2].node.prev == NULL,
                     "dlist_remove_after detaches removed node");

    vsf_dlist_remove_after(vsf_cbmc_ditem_t, node, &list, &items[3].node, removed);
    __CPROVER_assert(removed == NULL, "dlist_remove_after at tail returns NULL");

    vsf_dlist_remove_before(vsf_cbmc_ditem_t, node, &list, &items[1].node, removed);
    __CPROVER_assert(removed == &items[0], "dlist_remove_before removes items[0]");
    __CPROVER_assert(items[0].node.next == NULL && items[0].node.prev == NULL,
                     "dlist_remove_before detaches removed node");

    vsf_dlist_remove_before(vsf_cbmc_ditem_t, node, &list, &items[1].node, removed);
    __CPROVER_assert(removed == NULL, "dlist_remove_before at head returns NULL");

    vsf_cbmc_ditem_t *peeked = NULL;
    vsf_dlist_queue_peek(vsf_cbmc_ditem_t, node, &list, peeked);
    __CPROVER_assert(peeked == &items[1], "dlist_queue_peek returns items[1]");
    vsf_dlist_peek_next(vsf_cbmc_ditem_t, node, peeked, peeked);
    __CPROVER_assert(peeked == &items[3], "dlist_peek_next returns items[3]");

    vsf_dlist_queue_dequeue(vsf_cbmc_ditem_t, node, &list, removed);
    __CPROVER_assert(removed == &items[1], "dlist_queue_dequeue 1 returns items[1]");
    vsf_dlist_remove_tail(vsf_cbmc_ditem_t, node, &list, removed);
    __CPROVER_assert(removed == &items[3], "dlist_remove_tail returns items[3]");
    __CPROVER_assert(vsf_dlist_is_empty(&list), "dlist is empty after draining");
}

int main(void)
{
    __vsf_cbmc_verify_dlist_ops();
    __vsf_cbmc_verify_sorted_insert();
    __vsf_cbmc_verify_dlist_macros();
    return 0;
}
