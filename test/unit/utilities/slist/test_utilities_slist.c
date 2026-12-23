#include <stddef.h>
#include <stdint.h>

#include "utilities/vsf_utilities.h"
#include "utilities/template/vsf_list.h"
#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

typedef struct slist_unit_item_t {
    uint32_t id;
    vsf_slist_node_t node;
} slist_unit_item_t;

static void __test_slist_get_by_index(vsf_test_ctx_t *ctx)
{
    vsf_slist_t list;
    vsf_slist_init(&list);

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_slist_get_item_by_index(slist_unit_item_t, node, &list, 0), NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_slist_get_item_by_index(slist_unit_item_t, node, &list, 1), NULL);

    slist_unit_item_t items[4] = {
        { .id = 100u },
        { .id = 101u },
        { .id = 102u },
        { .id = 103u },
    };

    for (size_t i = 0; i < 4; i++) {
        vsf_slist_append(slist_unit_item_t, node, &list, &items[i]);
    }

    for (uint_fast16_t i = 0; i < 4; i++) {
        slist_unit_item_t *found = vsf_slist_get_item_by_index(slist_unit_item_t, node, &list, i);
        VSF_TEST_ASSERT_CTX(ctx, found == &items[i]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, found->id, items[i].id);
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_slist_get_item_by_index(slist_unit_item_t, node, &list, 4), NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_slist_get_item_by_index(slist_unit_item_t, node, &list, 10), NULL);
}

static void __vsf_test_utilities_slist_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)case_idx;
    (void)inst;
    (void)kv;
    __test_slist_get_by_index(ctx);
}

const vsf_test_suite_t vsf_test_utilities_slist_suite = {
    .name          = "unit.utilities.slist",
    .tags          = "unit,utilities",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 1u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_utilities_slist_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_utilities_slist_suite);

#endif
