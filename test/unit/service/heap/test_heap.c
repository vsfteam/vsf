#define __VSF_HEAP_CLASS_INHERIT__
#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <limits.h>
#include <string.h>

extern vsf_dlist_t * vsf_heap_get_freelist(vsf_heap_t *heap, uint_fast32_t size, bool is_alloc);

static vsf_protect_t __heap_protect_enter(void)
{
    return 0;
}

static void __heap_protect_leave(vsf_protect_t orig)
{
    (void)orig;
}

const vsf_protect_region_t vsf_protect_region_none = {
    .enter = __heap_protect_enter,
    .leave = __heap_protect_leave,
};

#ifndef VSF_MSB32
int_fast8_t vsf_msb32(uint_fast32_t a)
{
    uint32_t v = (uint32_t)a;
    int_fast8_t msb = -1;
    while (v != 0u) {
        v >>= 1u;
        msb++;
    }
    return msb;
}
#endif

static uint8_t s_heap_backing[4096] __attribute__((aligned(16)));
static bool s_heap_ready = false;

static void __ensure_heap_ready(void)
{
    if (!s_heap_ready) {
        vsf_heap_init();
        vsf_heap_add_buffer(s_heap_backing, sizeof(s_heap_backing));
        s_heap_ready = true;
    }
}

static void __test_heap_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0: {
        enum { kListNum = 8 };
        vsf_dlist_t freelists[kListNum];
        memset(freelists, 0, sizeof(freelists));
        vsf_heap_t heap = {
            .freelist     = freelists,
            .freelist_num = kListNum,
        };

        /* size == 0 under is_alloc=true must not shift by negative msb */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 0u, true), &freelists[0]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 0u, false), &freelists[0]);

        /* > 0x80000000u must clamp to top freelist instead of wrapping to 0 -> freelists[0] */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 0x80000000u, true), &freelists[kListNum - 1]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 0x80000001u, true), &freelists[kListNum - 1]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 0xFFFFFFFFu, true), &freelists[kListNum - 1]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 0xFFFFFFFFu, false), &freelists[kListNum - 1]);

#if UINT_FAST32_MAX > UINT32_MAX
        VSF_TEST_ASSERT_EQ_CTX(ctx,
                               vsf_heap_get_freelist(&heap, (uint_fast32_t)UINT32_MAX + 1u, true),
                               &freelists[kListNum - 1]);
        VSF_TEST_ASSERT_EQ_CTX(ctx,
                               vsf_heap_get_freelist(&heap, (uint_fast32_t)UINT32_MAX + 1024u, false),
                               &freelists[kListNum - 1]);
#endif

        /* Regular buckets */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 32u, true), &freelists[1]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 33u, true), &freelists[2]);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_heap_get_freelist(&heap, 33u, false), &freelists[1]);
        break;
    }
    case 1: {
        __ensure_heap_ready();

        /* Overflowing n * size must return NULL without wrapping to a small allocation */
        VSF_TEST_ASSERT_CTX(ctx, vsf_heap_calloc(2u, (UINT_FAST32_MAX / 2u) + 1u) == NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_heap_calloc(UINT_FAST32_MAX, 2u) == NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_heap_calloc(65536u, (UINT_FAST32_MAX / 65536u) + 1u) == NULL);

        uint8_t *buf = (uint8_t *)vsf_heap_calloc(4u, 16u);
        VSF_TEST_ASSERT_CTX(ctx, buf != NULL);
        for (size_t i = 0; i < 64u; i++) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, buf[i], 0u);
        }
        vsf_heap_free(buf);
        break;
    }
    case 2: {
        __ensure_heap_ready();

        char *ok = vsf_heap_strdup("vsf_heap_strdup_ok");
        VSF_TEST_ASSERT_CTX(ctx, ok != NULL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, strcmp(ok, "vsf_heap_strdup_ok"), 0);
        vsf_heap_free(ok);

        /* With VSF_HEAP_CFG_TRACE_LEAKAGE == ENABLED, OOM strdup must return NULL without dereferencing NULL mcb */
        static char oversize_str[6144];
        memset(oversize_str, 'x', sizeof(oversize_str) - 1u);
        oversize_str[sizeof(oversize_str) - 1u] = '\0';

        char *oom = vsf_heap_strdup(oversize_str);
        VSF_TEST_ASSERT_CTX(ctx, oom == NULL);
        break;
    }
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_heap = {
    .name          = "service.unit.heap",
    .tags          = "unit,service,heap",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_heap_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_heap);
