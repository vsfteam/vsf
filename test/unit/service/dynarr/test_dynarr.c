#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUARD_BYTES 16u
#define GUARD_FILL  0xA5u

typedef struct guarded_hdr_t {
    uint32_t req_size;
    uint32_t magic;
    uint8_t  head_guard[GUARD_BYTES];
} guarded_hdr_t;

typedef struct dynarr_test_cfg_t {
    uint8_t  item_bitlen;
    uint8_t  buf_bitlen;
    uint32_t count;
} dynarr_test_cfg_t;

static int g_live_allocs = 0;
static int g_canary_failures = 0;

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    size_t total = sizeof(guarded_hdr_t) + (size_t)size + GUARD_BYTES;
    uint8_t *raw = (uint8_t *)malloc(total);
    if (NULL == raw) {
        return NULL;
    }
    guarded_hdr_t *hdr = (guarded_hdr_t *)raw;
    hdr->req_size = (uint32_t)size;
    hdr->magic = 0xD1A44001u;
    memset(hdr->head_guard, GUARD_FILL, GUARD_BYTES);
    uint8_t *payload = raw + sizeof(guarded_hdr_t);
    memset(payload, 0, (size_t)size);
    memset(payload + size, GUARD_FILL, GUARD_BYTES);
    g_live_allocs++;
    return payload;
}

void vsf_heap_free_imp(void *buffer)
{
    if (NULL == buffer) {
        return;
    }
    uint8_t *payload = (uint8_t *)buffer;
    guarded_hdr_t *hdr = (guarded_hdr_t *)(payload - sizeof(guarded_hdr_t));
    if (hdr->magic != 0xD1A44001u) {
        fprintf(stderr, "FAIL: corrupted allocation header magic\n");
        g_canary_failures++;
        return;
    }
    for (size_t i = 0; i < GUARD_BYTES; i++) {
        if (hdr->head_guard[i] != GUARD_FILL) {
            fprintf(stderr, "FAIL: head guard corrupted at offset %zu\n", i);
            g_canary_failures++;
            break;
        }
        if (payload[hdr->req_size + i] != GUARD_FILL) {
            fprintf(stderr, "FAIL: tail guard corrupted (buffer under-allocation! req_size=%u)\n",
                    hdr->req_size);
            g_canary_failures++;
            break;
        }
    }
    hdr->magic = 0;
    g_live_allocs--;
    free(hdr);
}

/* Cover item_bitlen < buf_bitlen, ==, and > (regression for buffer_size unit mismatch) */
static const dynarr_test_cfg_t __s_dynarr_cfgs[] = {
    { 1u, 3u, 48u },
    { 2u, 2u, 48u },
    { 3u, 1u, 48u },
    { 4u, 1u, 48u },
    { 4u, 2u, 48u },
};

static void __vsf_test_dynarr_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    const dynarr_test_cfg_t *cfg = (const dynarr_test_cfg_t *)runner->params;
    VSF_TEST_ASSERT_CTX(runner, cfg != NULL);

    g_live_allocs = 0;
    g_canary_failures = 0;

    vsf_dynarr_t arr;
    memset(&arr, 0, sizeof(arr));
    arr.item_size = sizeof(uint32_t);
    arr.item_num_per_buf_bitlen = cfg->item_bitlen;
    arr.buf_num_per_table_bitlen = cfg->buf_bitlen;

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_dynarr_init(&arr));
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_dynarr_set_size(&arr, cfg->count));

    for (uint32_t i = 0; i < cfg->count; i++) {
        uint32_t *slot = (uint32_t *)vsf_dynarr_get(&arr, i);
        VSF_TEST_ASSERT_CTX(runner, slot != NULL);
        *slot = 0x5A000000u ^ (i * 2654435761u);
    }
    for (uint32_t i = 0; i < cfg->count; i++) {
        uint32_t *slot = (uint32_t *)vsf_dynarr_get(&arr, i);
        uint32_t expect = 0x5A000000u ^ (i * 2654435761u);
        VSF_TEST_ASSERT_CTX(runner, slot != NULL);
        VSF_TEST_ASSERT_EQ_CTX(runner, *slot, expect);
    }

    vsf_dynarr_fini(&arr);

    VSF_TEST_ASSERT_EQ_CTX(runner, g_live_allocs, 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_canary_failures, 0);
}

const vsf_test_suite_t vsf_test_dynarr_unit = {
    .name          = "dynarr_unit",
    .tags          = "unit,service,dynarr",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = (uint16_t)dimof(__s_dynarr_cfgs),
    .params_stride = sizeof(__s_dynarr_cfgs[0]),
    .params_table  = __s_dynarr_cfgs,
    .run_fn        = __vsf_test_dynarr_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_dynarr_unit);
