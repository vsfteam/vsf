#include "utilities/template/vsf_list.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct test_sitem_t {
    uint32_t         key;
    vsf_slist_node_t node;
} test_sitem_t;

typedef struct test_sitem_head_node_t {
    vsf_slist_node_t node;
    uint32_t         key;
} test_sitem_head_node_t;

typedef struct test_ditem_t {
    uint32_t         key;
    vsf_dlist_node_t node;
} test_ditem_t;

static bool g_allow_expected_assert = false;
static uint32_t g_assert_fail_count = 0u;

void vsf_list_unit_assert_fail(const char *expr, const char *file, int line)
{
    if (g_allow_expected_assert) {
        g_assert_fail_count++;
        return;
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

static void __test_case_slist_foreach_and_stack(vsf_test_ctx_t *runner)
{
    vsf_slist_t stack;
    /* Fill stack with non-zero garbage before stack_init to prove init clears it */
    stack.head = (void *)(uintptr_t)0xDEADBEEFu;
    vsf_slist_stack_init(&stack);
    VSF_TEST_ASSERT_CTX(runner, vsf_slist_is_empty(&stack));

    test_sitem_head_node_t a = { .key = 10u };
    test_sitem_head_node_t b = { .key = 20u };
    test_sitem_head_node_t c = { .key = 30u };
    test_sitem_head_node_t d = { .key = 40u };

    vsf_slist_stack_push(test_sitem_head_node_t, node, &stack, &a);
    vsf_slist_stack_push(test_sitem_head_node_t, node, &stack, &b);
    vsf_slist_stack_push(test_sitem_head_node_t, node, &stack, &c);
    vsf_slist_stack_push(test_sitem_head_node_t, node, &stack, &d);

    uint32_t seen[4] = { 0 };
    size_t count = 0u;
    vsf_slist_foreach(test_sitem_head_node_t, node, &stack, item) {
        VSF_TEST_ASSERT_CTX(runner, count < 4u);
        seen[count++] = item->key;
        if (item->key == 30u) {
            vsf_slist_remove(test_sitem_head_node_t, node, &stack, item);
        }
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, count, 4u);
    VSF_TEST_ASSERT_EQ_CTX(runner, seen[0], 40u);
    VSF_TEST_ASSERT_EQ_CTX(runner, seen[1], 30u);
    VSF_TEST_ASSERT_EQ_CTX(runner, seen[2], 20u);
    VSF_TEST_ASSERT_EQ_CTX(runner, seen[3], 10u);

    test_sitem_head_node_t *popped = NULL;
    vsf_slist_stack_pop(test_sitem_head_node_t, node, &stack, popped);
    VSF_TEST_ASSERT_CTX(runner, popped == &d);
    vsf_slist_stack_pop(test_sitem_head_node_t, node, &stack, popped);
    VSF_TEST_ASSERT_CTX(runner, popped == &b);
    vsf_slist_stack_pop(test_sitem_head_node_t, node, &stack, popped);
    VSF_TEST_ASSERT_CTX(runner, popped == &a);
    vsf_slist_stack_pop(test_sitem_head_node_t, node, &stack, popped);
    VSF_TEST_ASSERT_CTX(runner, popped == NULL);
    VSF_TEST_ASSERT_CTX(runner, vsf_slist_is_empty(&stack));
}

static void __test_case_slist_null_guards_and_queue(vsf_test_ctx_t *runner)
{
    vsf_slist_t list;
    vsf_slist_init(&list);
    test_sitem_t item = { .key = 1u };
    vsf_slist_init_node(test_sitem_t, node, &item);
    size_t off = vsf_offset_of(test_sitem_t, node);

    g_assert_fail_count = 0u;
    g_allow_expected_assert = true;
    VSF_TEST_ASSERT_EQ_CTX(runner, __vsf_slist_get_index_imp(NULL, &item, off), -1);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_slist_get_index(test_sitem_t, node, &list, NULL), -1);
    VSF_TEST_ASSERT_CTX(runner, __vsf_slist_remove_imp(NULL, &item, off) == NULL);
    VSF_TEST_ASSERT_CTX(runner, vsf_slist_remove(test_sitem_t, node, &list, NULL) == NULL);
    VSF_TEST_ASSERT_CTX(runner, __vsf_slist_append_imp(NULL, &item, off) == NULL);
    VSF_TEST_ASSERT_CTX(runner, vsf_slist_append(test_sitem_t, node, &list, NULL) == NULL);
    g_allow_expected_assert = false;
    VSF_TEST_ASSERT_EQ_CTX(runner, g_assert_fail_count, 6u);

    vsf_slist_queue_t q;
    vsf_slist_queue_init(&q);
    test_sitem_head_node_t q0 = { .key = 1u };
    test_sitem_head_node_t q1 = { .key = 2u };
    vsf_slist_init_node(test_sitem_head_node_t, node, &q0);
    vsf_slist_init_node(test_sitem_head_node_t, node, &q1);

    vsf_slist_queue_enqueue(test_sitem_head_node_t, node, &q, &q0);
    vsf_slist_queue_enqueue(test_sitem_head_node_t, node, &q, &q1);

    test_sitem_head_node_t *peeked = NULL;
    vsf_slist_queue_peek(test_sitem_head_node_t, node, &q, peeked);
    VSF_TEST_ASSERT_CTX(runner, peeked == &q0);

    test_sitem_head_node_t *deq = NULL;
    vsf_slist_queue_dequeue(test_sitem_head_node_t, node, &q, deq);
    VSF_TEST_ASSERT_CTX(runner, deq == &q0);
    vsf_slist_queue_dequeue(test_sitem_head_node_t, node, &q, deq);
    VSF_TEST_ASSERT_CTX(runner, deq == &q1);
    vsf_slist_queue_dequeue(test_sitem_head_node_t, node, &q, deq);
    VSF_TEST_ASSERT_CTX(runner, deq == NULL);
}

static void __test_case_dlist_remove_after_before(vsf_test_ctx_t *runner)
{
    vsf_dlist_t list;
    vsf_dlist_init(&list);
    test_ditem_t items[4] = {
        { .key = 1u }, { .key = 2u }, { .key = 3u }, { .key = 4u }
    };
    for (size_t i = 0u; i < 4u; i++) {
        vsf_dlist_init_node(test_ditem_t, node, &items[i]);
        vsf_dlist_add_to_tail(test_ditem_t, node, &list, &items[i]);
    }

    test_ditem_t *removed = NULL;
    vsf_dlist_remove_after(test_ditem_t, node, &list, &items[1].node, removed);
    VSF_TEST_ASSERT_CTX(runner, removed == &items[2]);
    VSF_TEST_ASSERT_CTX(runner, items[2].node.next == NULL && items[2].node.prev == NULL);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_dlist_get_length(&list), 3u);

    vsf_dlist_remove_after(test_ditem_t, node, &list, &items[3].node, removed);
    VSF_TEST_ASSERT_CTX(runner, removed == NULL);

    vsf_dlist_remove_before(test_ditem_t, node, &list, &items[1].node, removed);
    VSF_TEST_ASSERT_CTX(runner, removed == &items[0]);
    VSF_TEST_ASSERT_CTX(runner, items[0].node.next == NULL && items[0].node.prev == NULL);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_dlist_get_length(&list), 2u);

    vsf_dlist_remove_before(test_ditem_t, node, &list, &items[1].node, removed);
    VSF_TEST_ASSERT_CTX(runner, removed == NULL);

    test_ditem_t *head = NULL;
    vsf_dlist_peek_head(test_ditem_t, node, &list, head);
    VSF_TEST_ASSERT_CTX(runner, head == &items[1]);
    test_ditem_t *nxt = NULL;
    vsf_dlist_peek_next(test_ditem_t, node, head, nxt);
    VSF_TEST_ASSERT_CTX(runner, nxt == &items[3]);

    vsf_dlist_remove_tail(test_ditem_t, node, &list, removed);
    VSF_TEST_ASSERT_CTX(runner, removed == &items[3]);
    vsf_dlist_remove_head(test_ditem_t, node, &list, removed);
    VSF_TEST_ASSERT_CTX(runner, removed == &items[1]);
    VSF_TEST_ASSERT_CTX(runner, vsf_dlist_is_empty(&list));
}

static void __test_case_dlist_sorted_insert_aliasing(vsf_test_ctx_t *runner)
{
    vsf_dlist_t list;
    vsf_dlist_init(&list);

    const uint32_t keys[6] = { 50u, 10u, 40u, 20u, 60u, 30u };
    test_ditem_t items[6];
    for (size_t i = 0u; i < 6u; i++) {
        items[i].key = keys[i];
        vsf_dlist_insert(test_ditem_t, node, &list, &items[i], _->key >= items[i].key);
    }

    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_dlist_get_length(&list), 6u);

    uint32_t expected = 10u;
    size_t walked = 0u;
    vsf_dlist_node_t *prev = NULL;
    for (vsf_dlist_node_t *cur = list.head; cur != NULL; cur = cur->next) {
        test_ditem_t *host = vsf_container_of(cur, test_ditem_t, node);
        VSF_TEST_ASSERT_EQ_CTX(runner, host->key, expected);
        VSF_TEST_ASSERT_CTX(runner, cur->prev == prev);
        prev = cur;
        expected += 10u;
        walked++;
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, walked, 6u);
    VSF_TEST_ASSERT_CTX(runner, prev == list.tail);
}

static void __vsf_test_utilities_list_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __test_case_slist_foreach_and_stack(runner);
        break;
    case 1u:
        __test_case_slist_null_guards_and_queue(runner);
        break;
    case 2u:
        __test_case_dlist_remove_after_before(runner);
        break;
    case 3u:
        __test_case_dlist_sorted_insert_aliasing(runner);
        break;
    default:
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
        break;
    }
}

const vsf_test_suite_t vsf_test_utilities_list_unit = {
    .name       = "utilities_list_unit",
    .tags       = "unit,utilities,list",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .run_fn     = __vsf_test_utilities_list_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_utilities_list_unit);
