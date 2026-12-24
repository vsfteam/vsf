#define __VSF_FIFO_CLASS_IMPLEMENT

#include "service/fifo/vsf_fifo.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdalign.h>
#include <string.h>

typedef struct test_fifo_item8_t {
    uint64_t tag;
    uint32_t seq;
    uint32_t pad;
} test_fifo_item8_t;

dcl_vsf_fifo(u64_fifo)
def_vsf_fifo(u64_fifo, test_fifo_item8_t, 4)

static void __test_fifo_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    vsf_fifo(u64_fifo) fifo;
    memset(&fifo, 0, sizeof(fifo));
    VSF_FIFO_INIT(&fifo);

    switch (case_idx) {
    case 0: {
        uintptr_t head = VSF_FIFO_GET_HEAD(&fifo);
        VSF_TEST_ASSERT_NE_CTX(ctx, head, (uintptr_t)NULL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, head % alignof(test_fifo_item8_t), 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_TAIL(&fifo), (uintptr_t)NULL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_NUMBER(&fifo), 0u);

        for (uint32_t i = 0; i < 4u; i++) {
            test_fifo_item8_t in = {
                .tag = 0x1122334455667700ULL + i,
                .seq = i + 1u,
                .pad = 0xA5A50000u ^ i,
            };
            VSF_TEST_ASSERT_CTX(ctx, VSF_FIFO_PUSH(&fifo, &in));
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_NUMBER(&fifo), 4u);

        test_fifo_item8_t extra = { .tag = 99u, .seq = 99u, .pad = 99u };
        VSF_TEST_ASSERT_CTX(ctx, !VSF_FIFO_PUSH(&fifo, &extra));

        test_fifo_item8_t out = { 0 };
        for (uint32_t i = 0; i < 2u; i++) {
            VSF_TEST_ASSERT_CTX(ctx, VSF_FIFO_POP(&fifo, &out));
            VSF_TEST_ASSERT_EQ_CTX(ctx, out.tag, 0x1122334455667700ULL + i);
            VSF_TEST_ASSERT_EQ_CTX(ctx, out.seq, i + 1u);
            VSF_TEST_ASSERT_EQ_CTX(ctx, out.pad, 0xA5A50000u ^ i);
        }

        for (uint32_t i = 4; i < 6u; i++) {
            test_fifo_item8_t in = {
                .tag = 0x1122334455667700ULL + i,
                .seq = i + 1u,
                .pad = 0xA5A50000u ^ i,
            };
            VSF_TEST_ASSERT_CTX(ctx, VSF_FIFO_PUSH(&fifo, &in));
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_NUMBER(&fifo), 4u);

        for (uint32_t i = 2; i < 6u; i++) {
            VSF_TEST_ASSERT_CTX(ctx, VSF_FIFO_POP(&fifo, &out));
            VSF_TEST_ASSERT_EQ_CTX(ctx, out.tag, 0x1122334455667700ULL + i);
            VSF_TEST_ASSERT_EQ_CTX(ctx, out.seq, i + 1u);
            VSF_TEST_ASSERT_EQ_CTX(ctx, out.pad, 0xA5A50000u ^ i);
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_NUMBER(&fifo), 0u);
        VSF_TEST_ASSERT_CTX(ctx, !VSF_FIFO_POP(&fifo, &out));
        break;
    }
    case 1: {
        test_fifo_item8_t *hslot = (test_fifo_item8_t *)VSF_FIFO_GET_HEAD(&fifo);
        VSF_TEST_ASSERT_CTX(ctx, hslot != NULL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ((uintptr_t)hslot) % alignof(test_fifo_item8_t), 0u);
        hslot->tag = 0xCAFEBABE12345678ULL;
        hslot->seq = 7u;
        hslot->pad = 0x77u;
        VSF_TEST_ASSERT_CTX(ctx, VSF_FIFO_PUSH(&fifo, NULL));
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_NUMBER(&fifo), 1u);

        test_fifo_item8_t *tslot = (test_fifo_item8_t *)VSF_FIFO_GET_TAIL(&fifo);
        VSF_TEST_ASSERT_EQ_CTX(ctx, (uintptr_t)tslot, (uintptr_t)hslot);
        VSF_TEST_ASSERT_EQ_CTX(ctx, tslot->tag, 0xCAFEBABE12345678ULL);
        VSF_TEST_ASSERT_CTX(ctx, VSF_FIFO_POP(&fifo, NULL));
        VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_FIFO_GET_NUMBER(&fifo), 0u);

        VSF_TEST_EXPECT_ASSERT_CTX(ctx, vsf_fifo_init((vsf_fifo_t *)&fifo, 0u));
        VSF_TEST_EXPECT_ASSERT_CTX(ctx, vsf_fifo_init((vsf_fifo_t *)&fifo, 256u));
        break;
    }
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_fifo = {
    .name          = "service.unit.fifo",
    .tags          = "unit,service,fifo",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_fifo_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_fifo);
