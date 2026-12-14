#include "service/vsf_service.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

int main(void)
{
    /* Regression: vsf_pool_init with cfg_ptr == NULL under STATISTIC_MODE + FEED_ON_HEAP */
    vsf_pool_t pool_null;
    static uint8_t backing[4 * 32];

    vsf_pool_init(&pool_null, 32, 8, NULL);
    if (vsf_pool_get_region(&pool_null) != &vsf_protect_region_int) {
        fprintf(stderr, "FAIL: NULL cfg_ptr did not default to vsf_protect_region_int\n");
        return 1;
    }
    if (!vsf_pool_add_buffer(&pool_null, (uintptr_t)backing, sizeof(backing), 32)) {
        fprintf(stderr, "FAIL: vsf_pool_add_buffer failed\n");
        return 1;
    }
    uintptr_t item = vsf_pool_alloc(&pool_null);
    if (0 == item) {
        fprintf(stderr, "FAIL: vsf_pool_alloc returned 0\n");
        return 1;
    }
    vsf_pool_free(&pool_null, item);

    /* Normal cfg_ptr path */
    vsf_pool_t pool_named;
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"unit_pool",
        .target_ptr = (uintptr_t)0x1234u,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    vsf_pool_init(&pool_named, 32, 8, &cfg);
    if (vsf_pool_get_region(&pool_named) != &vsf_protect_region_int) {
        fprintf(stderr, "FAIL: named cfg_ptr with NULL region_ptr did not default\n");
        return 1;
    }

    printf("PASS: vsf_pool unit tests (NULL cfg_ptr + default region)\n");
    return 0;
}
