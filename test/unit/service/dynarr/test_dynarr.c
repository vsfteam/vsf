#include "service/vsf_service.h"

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

static int test_config(uint8_t item_bitlen, uint8_t buf_bitlen, uint32_t count)
{
    vsf_dynarr_t arr;
    memset(&arr, 0, sizeof(arr));
    arr.item_size = sizeof(uint32_t);
    arr.item_num_per_buf_bitlen = item_bitlen;
    arr.buf_num_per_table_bitlen = buf_bitlen;

    if (vsf_dynarr_init(&arr) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_dynarr_init(%u, %u)\n", item_bitlen, buf_bitlen);
        return 1;
    }
    if (vsf_dynarr_set_size(&arr, count) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_dynarr_set_size(%u, %u, %u)\n", item_bitlen, buf_bitlen, count);
        return 1;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t *slot = (uint32_t *)vsf_dynarr_get(&arr, i);
        if (NULL == slot) {
            fprintf(stderr, "FAIL: vsf_dynarr_get(%u) returned NULL\n", i);
            return 1;
        }
        *slot = 0x5A000000u ^ (i * 2654435761u);
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t *slot = (uint32_t *)vsf_dynarr_get(&arr, i);
        uint32_t expect = 0x5A000000u ^ (i * 2654435761u);
        if ((NULL == slot) || (*slot != expect)) {
            fprintf(stderr, "FAIL: data mismatch at idx=%u\n", i);
            return 1;
        }
    }
    vsf_dynarr_fini(&arr);

    if (g_live_allocs != 0) {
        fprintf(stderr, "FAIL: memory leak (%d live allocs) for (%u, %u)\n",
                g_live_allocs, item_bitlen, buf_bitlen);
        return 1;
    }
    if (g_canary_failures != 0) {
        fprintf(stderr, "FAIL: canary failure (%d) for (%u, %u)\n",
                g_canary_failures, item_bitlen, buf_bitlen);
        return 1;
    }
    return 0;
}

int main(void)
{
    /* Cover item_bitlen < buf_bitlen, ==, and > (regression for buffer_size unit mismatch) */
    const uint8_t cfgs[][2] = {
        { 1, 3 },
        { 2, 2 },
        { 3, 1 },
        { 4, 1 },
        { 4, 2 },
    };
    for (size_t i = 0; i < sizeof(cfgs) / sizeof(cfgs[0]); i++) {
        if (test_config(cfgs[i][0], cfgs[i][1], 48u) != 0) {
            return 1;
        }
    }
    printf("PASS: vsf_dynarr unit tests (symmetric + asymmetric bitlen configs)\n");
    return 0;
}
