#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdlib.h>
#include <string.h>

static int s_live_allocs = 0;
static int s_fail_after_allocs = -1;

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    if (s_fail_after_allocs >= 0) {
        if (s_fail_after_allocs == 0) {
            return NULL;
        }
        s_fail_after_allocs--;
    }
    void *p = calloc(1, (size_t)size);
    if (p != NULL) {
        s_live_allocs++;
    }
    return p;
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        s_live_allocs--;
        free(buffer);
    }
}

static void __reset_alloc_mock(void)
{
    s_live_allocs = 0;
    s_fail_after_allocs = -1;
}

static void __test_dynarr_oom_rollback(vsf_test_ctx_t *ctx)
{
    __reset_alloc_mock();

    vsf_dynarr_t arr;
    memset(&arr, 0, sizeof(arr));
    arr.item_size = sizeof(uint32_t);
    arr.item_num_per_buf_bitlen = 1u;  /* 2 items per buf */
    arr.buf_num_per_table_bitlen = 1u; /* 2 bufs per table = 4 items per table */

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_init(&arr));

    /* OOM from empty (table alloc fail and buffer alloc fail) */
    s_fail_after_allocs = 0;
    VSF_TEST_EXPECT_ASSERT_CTX(ctx, { (void)vsf_dynarr_set_size(&arr, 4u); });
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 0u);

    s_fail_after_allocs = 1;
    VSF_TEST_EXPECT_ASSERT_CTX(ctx, { (void)vsf_dynarr_set_size(&arr, 4u); });
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 0u);

    /* Establish valid initial size=2 (1 table + 1 buf => 2 live allocs) */
    s_fail_after_allocs = -1;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_set_size(&arr, 2u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 2);
    *(uint32_t *)vsf_dynarr_get(&arr, 0u) = 0x11110001u;
    *(uint32_t *)vsf_dynarr_get(&arr, 1u) = 0x11110002u;

    /* Grow 2 -> 8 requires: buf[1] in table0 (alloc 0), table1 (alloc 1), buf[0] in table1 (alloc 2), buf[1] in table1 (alloc 3) */
    for (int fail_at = 0; fail_at <= 3; fail_at++) {
        s_fail_after_allocs = fail_at;
        VSF_TEST_EXPECT_ASSERT_CTX(ctx, { (void)vsf_dynarr_set_size(&arr, 8u); });
        VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 2);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 2u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, *(uint32_t *)vsf_dynarr_get(&arr, 0u), 0x11110001u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, *(uint32_t *)vsf_dynarr_get(&arr, 1u), 0x11110002u);
        VSF_TEST_ASSERT_CTX(ctx, vsf_dynarr_get(&arr, 2u) == NULL);
    }

    s_fail_after_allocs = -1;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_set_size(&arr, 8u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 8u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *(uint32_t *)vsf_dynarr_get(&arr, 0u), 0x11110001u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *(uint32_t *)vsf_dynarr_get(&arr, 1u), 0x11110002u);

    vsf_dynarr_fini(&arr);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 0);
}

static void __test_dynarr_multitable_grow_shrink(vsf_test_ctx_t *ctx)
{
    __reset_alloc_mock();

    vsf_dynarr_t arr;
    memset(&arr, 0, sizeof(arr));
    arr.item_size = sizeof(uint32_t);
    arr.item_num_per_buf_bitlen = 1u;
    arr.buf_num_per_table_bitlen = 1u;

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_init(&arr));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_set_size(&arr, 14u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 14u);

    for (uint32_t i = 0; i < 14u; i++) {
        uint32_t *slot = (uint32_t *)vsf_dynarr_get(&arr, i);
        VSF_TEST_ASSERT_CTX(ctx, slot != NULL);
        *slot = 0xA5000000u + i;
    }

    /* Shrink across multiple tables: 14 -> 6 */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_set_size(&arr, 6u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 6u);
    for (uint32_t i = 0; i < 6u; i++) {
        uint32_t *slot = (uint32_t *)vsf_dynarr_get(&arr, i);
        VSF_TEST_ASSERT_CTX(ctx, slot != NULL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, *slot, 0xA5000000u + i);
    }
    VSF_TEST_ASSERT_CTX(ctx, vsf_dynarr_get(&arr, 6u) == NULL);

    /* Shrink to 0 (exercises buf_num == 0 => buf_idx < 0 path) */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynarr_set_size(&arr, 0u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_dynarr_get_size(&arr), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 0);

    vsf_dynarr_fini(&arr);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 0);
}

static void __test_dynstack_pop_ext_guards(vsf_test_ctx_t *ctx)
{
    __reset_alloc_mock();

    vsf_dynstack_t stack;
    memset(&stack, 0, sizeof(stack));
    stack.item_size = sizeof(uint32_t);
    stack.item_num_per_buf_bitlen = 2u;
    stack.buf_num_per_table_bitlen = 1u;

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_init(&stack));

    uint32_t in_word = 0xDEADBEEFu;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_push(&stack, &in_word, 1u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 1u);

    /* Short pop_ext requesting 8 bytes (2 items) when sp == 1 must fail without mutating sp or out */
    uint32_t out_words[4] = { 0x55555555u, 0x66666666u, 0x77777777u, 0x88888888u };
    VSF_TEST_ASSERT_NE_CTX(ctx, vsf_dynstack_pop_ext(&stack, out_words, 8u), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out_words[0], 0x55555555u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out_words[1], 0x66666666u);

    /* Original item is still intact and pops cleanly */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_pop_ext(&stack, out_words, 4u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out_words[0], 0xDEADBEEFu);

    /* Zero-length pop_ext succeeds without changing sp */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_pop_ext(&stack, out_words, 0u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 0u);

    vsf_dynstack_fini(&stack);

    /* Multi-word push_ext / pop_ext round-trip */
    memset(&stack, 0, sizeof(stack));
    stack.item_size = 8u;
    stack.item_num_per_buf_bitlen = 1u;
    stack.buf_num_per_table_bitlen = 1u;
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_init(&stack));

    uint32_t payload[4] = { 0x10203040u, 0x50607080u, 0x90A0B0C0u, 0u };
    uint32_t recv[4] = { 0u, 0u, 0u, 0xCAFEBABEu };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_push_ext(&stack, payload, 10u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 2u);
    VSF_TEST_ASSERT_NE_CTX(ctx, vsf_dynstack_pop_ext(&stack, recv, 20u), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 2u);
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_dynstack_pop_ext(&stack, recv, 10u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, stack.sp, 0u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, recv, payload, 3u * sizeof(uint32_t));
    VSF_TEST_ASSERT_EQ_CTX(ctx, recv[3], 0xCAFEBABEu);
    vsf_dynstack_fini(&stack);
    VSF_TEST_ASSERT_EQ_CTX(ctx, s_live_allocs, 0);

    /* item_size < 4 guard (no divide-by-zero) */
    vsf_dynstack_t bad_stack;
    memset(&bad_stack, 0, sizeof(bad_stack));
    bad_stack.item_size = 2u;
    bad_stack.sp = 1u;
    VSF_TEST_ASSERT_NE_CTX(ctx, vsf_dynstack_pop_ext(&bad_stack, out_words, 4u), VSF_ERR_NONE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, bad_stack.sp, 1u);
}

static void __test_dynstack_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0:
        __test_dynarr_oom_rollback(ctx);
        break;
    case 1:
        __test_dynarr_multitable_grow_shrink(ctx);
        break;
    case 2:
        __test_dynstack_pop_ext_guards(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_dynstack = {
    .name          = "service.unit.dynstack",
    .tags          = "unit,service,dynarr,dynstack",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_dynstack_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_dynstack);
