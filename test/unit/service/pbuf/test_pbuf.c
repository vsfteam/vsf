#include "service/pbuf/vsf_pbuf.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

static void __test_pbuf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0: {
        vsf_pbuf_t short_pbuf;
        memset(&short_pbuf, 0, sizeof(short_pbuf));
        vsf_pbuf_cfg_t short_cfg = {
            .buffer_ptr = NULL,
            .u24_block_size = (uint32_t)(sizeof(vsf_pbuf_t) - 1u),
            .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
        };
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_init(&short_pbuf, &short_cfg), NULL);

        uint8_t ext_mem[8] = { 0 };
        vsf_pbuf_t ext_pbuf;
        memset(&ext_pbuf, 0, sizeof(ext_pbuf));
        vsf_pbuf_cfg_t ext_cfg = {
            .buffer_ptr = ext_mem,
            .u24_block_size = sizeof(ext_mem),
            .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
        };
        vsf_pbuf_t *p = vsf_pbuf_init(&ext_pbuf, &ext_cfg);
        VSF_TEST_ASSERT_EQ_CTX(ctx, p, &ext_pbuf);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_capacity_get(p), 8);
        break;
    }
    case 1: {
        uint8_t mem[8] = { 0 };
        vsf_pbuf_t pb;
        memset(&pb, 0, sizeof(pb));
        vsf_pbuf_cfg_t cfg = {
            .buffer_ptr = mem,
            .u24_block_size = sizeof(mem),
            .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
        };
        vsf_pbuf_t *p = vsf_pbuf_init(&pb, &cfg);
        VSF_TEST_ASSERT_CTX(ctx, p != NULL);

        const uint8_t src[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
        uint8_t dst[10] = { 0 };

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_write(p, src, 0, 0u), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_write(p, src, -5, 0u), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_write(p, src, 4, 8u), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_write(p, src, 4, 100u), -1);

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_read(p, dst, 0, 0u), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_read(p, dst, -3, 0u), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_read(p, dst, 4, 8u), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_read(p, dst, 4, 100u), -1);

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_write(p, src, 10, 5u), 3);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_size_get(p), 8);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_buffer_read(p, dst, 10, 5u), 3);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, dst, src, 3u);
        break;
    }
    case 2: {
        uint8_t mem[8] = { 0 };
        vsf_pbuf_t pb;
        memset(&pb, 0, sizeof(pb));
        vsf_pbuf_cfg_t cfg = {
            .buffer_ptr = mem,
            .u24_block_size = sizeof(mem),
            .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
        };
        vsf_pbuf_t *p = vsf_pbuf_init(&pb, &cfg);
        VSF_TEST_ASSERT_CTX(ctx, p != NULL);

        for (uint32_t i = 0; i < 31u; i++) {
            vsf_pbuf_ref_increase(p);
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_capability_get(p).u5REFCount, 31u);
        VSF_TEST_EXPECT_ASSERT_CTX(ctx, vsf_pbuf_ref_increase(p));

        for (uint32_t i = 0; i < 31u; i++) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_free(p), p);
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_capability_get(p).u5REFCount, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_pbuf_free(p), NULL);
        break;
    }
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_pbuf = {
    .name          = "service.unit.pbuf",
    .tags          = "unit,service,pbuf",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_pbuf_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_pbuf);
