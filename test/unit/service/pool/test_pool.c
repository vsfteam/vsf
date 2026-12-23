#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdlib.h>

static vsf_protect_t __dummy_enter(void) { return 0; }
static void __dummy_leave(vsf_protect_t orig) { (void)orig; }

const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __dummy_enter,
    .leave = __dummy_leave,
};

void *vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return calloc(1, (size_t)size);
}

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    return calloc(1, (size_t)size);
}

void vsf_heap_free_imp(void *buffer)
{
    free(buffer);
}

static void __vsf_test_pool_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* Regression: vsf_pool_init with cfg_ptr == NULL under STATISTIC_MODE + FEED_ON_HEAP */
        static vsf_pool_t pool_null;
        static uint8_t backing[4 * 32];

        vsf_pool_init(&pool_null, 32, 8, NULL);
        VSF_TEST_ASSERT_CTX(runner, vsf_pool_get_region(&pool_null) == &vsf_protect_region_int);
        VSF_TEST_ASSERT_CTX(runner, vsf_pool_add_buffer(&pool_null, (uintptr_t)backing, sizeof(backing), 32));
        uintptr_t item = vsf_pool_alloc(&pool_null);
        VSF_TEST_ASSERT_NE_CTX(runner, item, 0);
        vsf_pool_free(&pool_null, item);
    } else if (case_idx == 1u) {
        /* Normal cfg_ptr path with NULL region_ptr */
        static vsf_pool_t pool_named;
        vsf_pool_cfg_t cfg = {
            .pool_name_str = (const uint8_t *)"unit_pool",
            .target_ptr = (uintptr_t)0x1234u,
            .region_ptr = NULL,
            .item_init_fn = NULL,
        };
        vsf_pool_init(&pool_named, 32, 8, &cfg);
        VSF_TEST_ASSERT_CTX(runner, vsf_pool_get_region(&pool_named) == &vsf_protect_region_int);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_pool_unit = {
    .name       = "pool_unit",
    .tags       = "unit,service,pool",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_pool_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_pool_unit);
