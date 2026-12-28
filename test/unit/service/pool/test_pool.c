#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdlib.h>
#include <string.h>

static vsf_protect_t __dummy_enter(void) { return 0; }
static void __dummy_leave(vsf_protect_t orig) { (void)orig; }

const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __dummy_enter,
    .leave = __dummy_leave,
};

static const vsf_protect_region_t __custom_protect_region = {
    .enter = __dummy_enter,
    .leave = __dummy_leave,
};

static uint8_t *__test_heap_slab = NULL;
static size_t __test_heap_slab_size = 0u;
static size_t __test_heap_slab_off = 0u;

void *vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment)
{
    if (__test_heap_slab != NULL) {
        size_t mask = (alignment > 1u) ? ((size_t)alignment - 1u) : 0u;
        size_t aligned = (__test_heap_slab_off + mask) & ~mask;
        if (aligned + (size_t)size <= __test_heap_slab_size) {
            void *p = __test_heap_slab + aligned;
            __test_heap_slab_off = aligned + (size_t)size;
            return p;
        }
        return NULL;
    }
    (void)alignment;
    return calloc(1, (size_t)size);
}

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    return calloc(1, (size_t)size);
}

void vsf_heap_free_imp(void *buffer)
{
    if ((__test_heap_slab != NULL)
        && ((uint8_t *)buffer >= __test_heap_slab)
        && ((uint8_t *)buffer < (__test_heap_slab + __test_heap_slab_size))) {
        return;
    }
    free(buffer);
}

static uintptr_t __cb_expected_tag = 0u;
static uint32_t __cb_expected_size = 0u;
static uint32_t __cb_init_count = 0u;
static bool __cb_tag_ok = true;
static bool __cb_size_ok = true;

static void __test_item_init_fill(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    if (target_ptr != __cb_expected_tag) {
        __cb_tag_ok = false;
    }
    if (item_size != __cb_expected_size) {
        __cb_size_ok = false;
    }
    memset((void *)item_ptr, 0xA5, (size_t)item_size);
    __cb_init_count++;
}

static void __case_null_cfg(vsf_test_ctx_t *runner)
{
    static vsf_pool_t pool_null;
    static uint8_t backing[4 * 32];

    vsf_pool_init(&pool_null, 32, 8, NULL);
    VSF_TEST_ASSERT_CTX(runner, vsf_pool_get_region(&pool_null) == &vsf_protect_region_int);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_tag(&pool_null), 0u);
    VSF_TEST_ASSERT_CTX(runner, vsf_pool_add_buffer(&pool_null, (uintptr_t)backing, sizeof(backing), 32));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_null), 4u);
    uintptr_t item = vsf_pool_alloc(&pool_null);
    VSF_TEST_ASSERT_NE_CTX(runner, item, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_null), 3u);
    vsf_pool_free(&pool_null, item);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_null), 4u);
}

static void __case_cfg_preserves_target_and_region(vsf_test_ctx_t *runner)
{
    static vsf_pool_t pool_named;
    static vsf_pool_t pool_custom;
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"unit_pool",
        .target_ptr = (uintptr_t)0x1234u,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    vsf_pool_init(&pool_named, 32, 8, &cfg);
    VSF_TEST_ASSERT_CTX(runner, vsf_pool_get_region(&pool_named) == &vsf_protect_region_int);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_tag(&pool_named), (uintptr_t)0x1234u);

    cfg.target_ptr = (uintptr_t)0x5678u;
    cfg.region_ptr = (vsf_protect_region_t *)&__custom_protect_region;
    vsf_pool_init(&pool_custom, 32, 0, &cfg);
    VSF_TEST_ASSERT_CTX(runner, vsf_pool_get_region(&pool_custom) == &__custom_protect_region);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_tag(&pool_custom), (uintptr_t)0x5678u);
}

static void __case_item_init_before_push(vsf_test_ctx_t *runner)
{
    static vsf_pool_t pool_init_order;
    static uint8_t backing[4 * 32];
    uintptr_t items[4] = { 0 };
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"init_order",
        .target_ptr = (uintptr_t)0xCAFEu,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };

    __cb_expected_tag = (uintptr_t)0xCAFEu;
    __cb_expected_size = 32u;
    __cb_init_count = 0u;
    __cb_tag_ok = true;
    __cb_size_ok = true;

    vsf_pool_init(&pool_init_order, 32, 8, &cfg);
    VSF_TEST_ASSERT_CTX(runner, vsf_pool_add_buffer_ex(
        &pool_init_order, (uintptr_t)backing, sizeof(backing), 32u, __test_item_init_fill));
    VSF_TEST_ASSERT_EQ_CTX(runner, __cb_init_count, 4u);
    VSF_TEST_ASSERT_CTX(runner, __cb_tag_ok && __cb_size_ok);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_init_order), 4u);

    for (uint32_t i = 0u; i < 4u; i++) {
        items[i] = vsf_pool_alloc(&pool_init_order);
        VSF_TEST_ASSERT_NE_CTX(runner, items[i], 0u);
        VSF_TEST_ASSERT_CTX(runner,
            (items[i] >= (uintptr_t)backing) && (items[i] + 32u <= (uintptr_t)(backing + sizeof(backing))));
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_alloc(&pool_init_order), 0u);
    for (uint32_t i = 0u; i < 4u; i++) {
        vsf_pool_free(&pool_init_order, items[i]);
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_init_order), 4u);
}

static void __case_u16_bounds_and_heap_cap(vsf_test_ctx_t *runner)
{
    static vsf_pool_t pool_buf_cap;
    static vsf_pool_t pool_heap_cap;
    const uint32_t item_size = (uint32_t)(sizeof(void *) * 2u);
    uint8_t *big_buf = (uint8_t *)calloc((size_t)UINT16_MAX, item_size);
    uint8_t extra[32] = { 0 };
    VSF_TEST_ASSERT_CTX(runner, big_buf != NULL);

    vsf_pool_init(&pool_buf_cap, item_size, (uint_fast16_t)sizeof(void *), NULL);
    VSF_TEST_ASSERT_CTX(runner, !vsf_pool_add_buffer(
        &pool_buf_cap, (uintptr_t)extra, ((uint32_t)UINT16_MAX + 1u) * item_size, item_size));
    VSF_TEST_ASSERT_CTX(runner, vsf_pool_add_buffer(
        &pool_buf_cap, (uintptr_t)big_buf, (uint32_t)UINT16_MAX * item_size, item_size));
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_buf_cap), UINT16_MAX);
    VSF_TEST_ASSERT_CTX(runner, !vsf_pool_add_buffer(
        &pool_buf_cap, (uintptr_t)extra, item_size, item_size));

    for (uint32_t i = 0u; i < UINT16_MAX; i++) {
        VSF_TEST_ASSERT_NE_CTX(runner, vsf_pool_alloc(&pool_buf_cap), 0u);
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_get_count(&pool_buf_cap), 0u);
    VSF_TEST_ASSERT_CTX(runner, !vsf_pool_add_buffer(
        &pool_buf_cap, (uintptr_t)extra, item_size, item_size));
    free(big_buf);

    __test_heap_slab_size = (size_t)UINT16_MAX * item_size;
    __test_heap_slab_off = 0u;
    __test_heap_slab = (uint8_t *)calloc(1u, __test_heap_slab_size);
    VSF_TEST_ASSERT_CTX(runner, __test_heap_slab != NULL);

    vsf_pool_init(&pool_heap_cap, item_size, 1u, NULL);
    for (uint32_t i = 0u; i < UINT16_MAX; i++) {
        VSF_TEST_ASSERT_NE_CTX(runner, vsf_pool_alloc(&pool_heap_cap), 0u);
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pool_alloc(&pool_heap_cap), 0u);

    free(__test_heap_slab);
    __test_heap_slab = NULL;
    __test_heap_slab_size = 0u;
    __test_heap_slab_off = 0u;
}

static void __vsf_test_pool_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __case_null_cfg(runner);
    } else if (case_idx == 1u) {
        __case_cfg_preserves_target_and_region(runner);
    } else if (case_idx == 2u) {
        __case_item_init_before_push(runner);
    } else if (case_idx == 3u) {
        __case_u16_bounds_and_heap_cap(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_pool_unit = {
    .name       = "pool_unit",
    .tags       = "unit,service,pool",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .run_fn     = __vsf_test_pool_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_pool_unit);
