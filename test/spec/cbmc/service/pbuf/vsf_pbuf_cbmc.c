/* @cbmc cfg=core_ext unwind=5 lower_plooc=true extra_args=-DVSF_CBMC_USE_PBUF=1 sources=source/service/pbuf/vsf_pbuf.c,source/service/pbuf/vsf_pbuf_pool.c,source/service/pool/vsf_pool.c */
/* Direct-link CBMC proof for real VSF service/pbuf/vsf_pbuf.c,
 * service/pbuf/vsf_pbuf_pool.c, and service/pool/vsf_pool.c:
 * verifies pbuf pool init/add_buffer/alloc/free/count/target/region,
 * inline vs external pbuf init, direct & indirect adapter read/write,
 * size set/reset/clamping, readonly/no-read flags, and adapter-routed free. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "service/pbuf/vsf_pbuf.h"
#include "service/pbuf/vsf_pbuf_pool.h"

enum {
    VSF_CBMC_PBUF_PAYLOAD = 4u,
    VSF_CBMC_PBUF_COUNT = 2u,
};

typedef struct vsf_cbmc_pbuf_slot_t {
    vsf_pbuf_t hdr;
    uint8_t payload[VSF_CBMC_PBUF_PAYLOAD];
} vsf_cbmc_pbuf_slot_t;

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __indirect_writes = 0u;
static uint32_t __indirect_reads = 0u;
static uint8_t __indirect_mem[VSF_CBMC_PBUF_PAYLOAD];

static vsf_pbuf_t *__indirect_free(void *target, vsf_pbuf_t *pbuf)
{
    (void)target;
    (void)pbuf;
    return NULL;
}

static int_fast32_t __indirect_write(void *target, void *pbuf_addr, const void *src, int_fast32_t size,
                                     uint_fast32_t offset)
{
    (void)target;
    (void)pbuf_addr;
    if (size <= 0 || offset + (uint_fast32_t)size > VSF_CBMC_PBUF_PAYLOAD) {
        return -1;
    }
    memcpy(__indirect_mem + offset, src, (size_t)size);
    __indirect_writes++;
    return size;
}

static int_fast32_t __indirect_read(void *target, void *pbuf_addr, void *dst, int_fast32_t size, uint_fast32_t offset)
{
    (void)target;
    (void)pbuf_addr;
    if (size <= 0 || offset + (uint_fast32_t)size > VSF_CBMC_PBUF_PAYLOAD) {
        return -1;
    }
    memcpy(dst, __indirect_mem + offset, (size_t)size);
    __indirect_reads++;
    return size;
}

static const i_pbuf_methods_t __indirect_methods = {
    .Free = __indirect_free,
    .Read = __indirect_read,
    .Write = __indirect_write,
};

static void __verify_pbuf_pool(vsf_pbuf_pool_t *pool, vsf_cbmc_pbuf_slot_t *slots,
                               const vsf_pbuf_adapter_t *adapters)
{
    vsf_pool_cfg_t pcfg = {
        .target_ptr = (uintptr_t)&adapters[0],
        .region_ptr = NULL,
        .pool_name_str = (const uint8_t *)"cbmc_pbuf",
        .item_init_fn = vsf_pbuf_pool_item_init_event_handler,
    };
    vsf_pbuf_pool_init(pool, sizeof(vsf_cbmc_pbuf_slot_t), _Alignof(vsf_cbmc_pbuf_slot_t), &pcfg);
    __CPROVER_assert(vsf_pbuf_pool_get_target(pool) == (uintptr_t)&adapters[0], "pool target matches adapter 0");
    __CPROVER_assert(vsf_pbuf_pool_get_region(pool) == NULL, "pool region matches config");

    /* Invalid add_buffer arguments must return false. */
    __CPROVER_assert(!vsf_pbuf_pool_add_buffer(pool, NULL, sizeof(vsf_cbmc_pbuf_slot_t) * VSF_CBMC_PBUF_COUNT,
                                               sizeof(vsf_cbmc_pbuf_slot_t)),
                     "NULL buffer rejected");
    __CPROVER_assert(!vsf_pbuf_pool_add_buffer(pool, slots, 0u, sizeof(vsf_cbmc_pbuf_slot_t)), "zero size rejected");
    __CPROVER_assert(!vsf_pbuf_pool_add_buffer(pool, slots, sizeof(vsf_cbmc_pbuf_slot_t) * VSF_CBMC_PBUF_COUNT,
                                               sizeof(vsf_pbuf_t) - 1u),
                     "undersized item rejected");

    __CPROVER_assert(vsf_pbuf_pool_add_buffer(pool, slots, sizeof(vsf_cbmc_pbuf_slot_t) * VSF_CBMC_PBUF_COUNT,
                                              sizeof(vsf_cbmc_pbuf_slot_t)),
                     "valid add_buffer succeeds");
    __CPROVER_assert(vsf_pbuf_get_pool_item_count(pool) == VSF_CBMC_PBUF_COUNT, "pool starts with 2 items");

    vsf_pbuf_t *p1 = vsf_pbuf_pool_alloc(pool);
    vsf_pbuf_t *p2 = vsf_pbuf_pool_alloc(pool);
    vsf_pbuf_t *p3 = vsf_pbuf_pool_alloc(pool);
    __CPROVER_assert(p1 != NULL && p2 != NULL && p1 != p2, "two distinct pbufs allocated");
    __CPROVER_assert(p3 == NULL, "third alloc fails when pool exhausted");
    __CPROVER_assert(vsf_pbuf_get_pool_item_count(pool) == 0u, "pool count is 0 when exhausted");

    int_fast32_t cap = vsf_pbuf_capacity_get(p1);
    __CPROVER_assert(cap == (int_fast32_t)(sizeof(vsf_cbmc_pbuf_slot_t) - sizeof(vsf_pbuf_t)),
                     "inline pbuf capacity is slot minus header");
    __CPROVER_assert(vsf_pbuf_size_get(p1) == cap, "allocated pbuf size reset to capacity");

    /* Size set clamping & reset on pool-allocated pbuf. */
    vsf_pbuf_size_set(p1, cap + 10);
    __CPROVER_assert(vsf_pbuf_size_get(p1) == cap, "size_set clamps to capacity");
    vsf_pbuf_size_set(p1, 2);
    __CPROVER_assert(vsf_pbuf_size_get(p1) == 2, "size_set stores smaller value");
    vsf_pbuf_size_reset(p1);
    __CPROVER_assert(vsf_pbuf_size_get(p1) == cap, "size_reset restores capacity");

    /* Free via adapter returns pbufs to pool. */
    __CPROVER_assert(vsf_pbuf_free(NULL) == NULL, "free(NULL) returns NULL");
    __CPROVER_assert(vsf_pbuf_free(p1) == NULL, "adapter free returns NULL");
    __CPROVER_assert(vsf_pbuf_get_pool_item_count(pool) == 1u, "pool count restored to 1");
    __CPROVER_assert(vsf_pbuf_free(p2) == NULL, "second adapter free returns NULL");
    __CPROVER_assert(vsf_pbuf_get_pool_item_count(pool) == VSF_CBMC_PBUF_COUNT, "pool count restored to 2");
}

static void __verify_pbuf_short_init_and_ref(void)
{
    /* Short inline pbuf init (buffer_ptr == NULL && block_size < sizeof(vsf_pbuf_t)) returns NULL. */
    vsf_pbuf_t short_pbuf = { 0 };
    vsf_pbuf_cfg_t short_cfg = {
        .buffer_ptr = NULL,
        .u24_block_size = sizeof(vsf_pbuf_t) - 1u,
        .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
    };
    __CPROVER_assert(vsf_pbuf_init(&short_pbuf, &short_cfg) == NULL, "short inline pbuf init returns NULL");

    /* Reference counting: symbolic r0 in [0..30] increments up to max 31 and decrements on free. */
    uint8_t r0 = __nondet_u8();
    __CPROVER_assume(r0 < 31u);
    uint8_t ref_mem[VSF_CBMC_PBUF_PAYLOAD] = { 0 };
    vsf_pbuf_t ref_pb = { 0 };
    vsf_pbuf_cfg_t ref_cfg = {
        .buffer_ptr = ref_mem,
        .u24_block_size = VSF_CBMC_PBUF_PAYLOAD,
        .u5REFCount = r0,
        .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
    };
    vsf_pbuf_t *rp = vsf_pbuf_init(&ref_pb, &ref_cfg);
    __CPROVER_assert(rp != NULL, "init pbuf for refcount check");
    vsf_pbuf_ref_increase(rp);
    __CPROVER_assert(vsf_pbuf_capability_get(rp).u5REFCount == (uint32_t)(r0 + 1u), "refcount increments up to 31");
    __CPROVER_assert(vsf_pbuf_free(rp) == rp, "free while refcount > 0 decrements and returns pbuf");
    __CPROVER_assert(vsf_pbuf_capability_get(rp).u5REFCount == r0, "refcount decremented back to r0");
#ifdef VSF_CBMC_COVER
    __CPROVER_cover(r0 == 0u);
    __CPROVER_cover(r0 == 30u);
#endif
}

static void __verify_pbuf_direct_rw(void)
{
    uint8_t direct_buf[VSF_CBMC_PBUF_PAYLOAD] = { 0 };
    vsf_pbuf_t direct_pbuf = { 0 };
    vsf_pbuf_cfg_t dcfg = {
        .buffer_ptr = direct_buf,
        .u24_block_size = VSF_CBMC_PBUF_PAYLOAD,
        .is_no_write = false,
        .is_no_read = false,
        .is_no_direct_access = false,
        .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
    };
    vsf_pbuf_t *dp = vsf_pbuf_init(&direct_pbuf, &dcfg);
    __CPROVER_assert(vsf_pbuf_buffer_get(dp) == direct_buf, "external buffer_get points to direct_buf");

    uint8_t off = __nondet_u8();
    uint8_t wlen = __nondet_u8();
    __CPROVER_assume(off <= 1u);
    __CPROVER_assume(wlen <= VSF_CBMC_PBUF_PAYLOAD);

    uint8_t src[VSF_CBMC_PBUF_PAYLOAD] = { 0x10u, 0x21u, 0x32u, 0x43u };
    uint8_t dst[VSF_CBMC_PBUF_PAYLOAD] = { 0 };
    int_fast32_t written = vsf_pbuf_buffer_write(dp, src, (int_fast32_t)wlen, off);
    if (wlen == 0u) {
        __CPROVER_assert(written == -1, "zero-length write returns -1");
    } else {
        int_fast32_t expect = (int_fast32_t)(VSF_CBMC_PBUF_PAYLOAD - (int_fast32_t)off);
        if ((int_fast32_t)wlen < expect) {
            expect = (int_fast32_t)wlen;
        }
        __CPROVER_assert(written == expect, "direct write clamps to capacity - offset");
        __CPROVER_assert(vsf_pbuf_size_get(dp) == written + (int_fast32_t)off, "pbuf size updated after write");
        int_fast32_t rd = vsf_pbuf_buffer_read(dp, dst, written, off);
        __CPROVER_assert(rd == written, "direct read returns written bytes");
        for (int_fast32_t i = 0; i < rd; i++) {
            __CPROVER_assert(dst[i] == src[i], "direct read matches written payload");
        }
    }

    /* Symbolic out-of-range offset (>= u24_block_size) and non-positive length (s32_size <= 0) rejection. */
    uint8_t bad_off = __nondet_u8();
    int8_t bad_len = (int8_t)__nondet_u8();
    __CPROVER_assume(((bad_off >= VSF_CBMC_PBUF_PAYLOAD) && (bad_off <= VSF_CBMC_PBUF_PAYLOAD + 4u) &&
                      (bad_len >= 1) && (bad_len <= (int8_t)VSF_CBMC_PBUF_PAYLOAD)) ||
                     ((bad_off <= VSF_CBMC_PBUF_PAYLOAD + 4u) && (bad_len <= 0) && (bad_len >= -4)));
    __CPROVER_assert(vsf_pbuf_buffer_write(dp, src, (int_fast32_t)bad_len, bad_off) == -1,
                     "write rejects off >= u24_block_size or s32_size <= 0");
    __CPROVER_assert(vsf_pbuf_buffer_read(dp, dst, (int_fast32_t)bad_len, bad_off) == -1,
                     "read rejects off >= u24_block_size or s32_size <= 0");
#ifdef VSF_CBMC_COVER
    __CPROVER_cover(wlen == 0u);
    __CPROVER_cover(bad_off >= VSF_CBMC_PBUF_PAYLOAD);
    __CPROVER_cover(bad_len <= 0);
    __CPROVER_cover(wlen > 0u && off + wlen > VSF_CBMC_PBUF_PAYLOAD);
    __CPROVER_cover(wlen > 0u && off + wlen <= VSF_CBMC_PBUF_PAYLOAD);
#endif
}

static void __verify_pbuf_indirect_and_flags(void)
{
    uint8_t src[VSF_CBMC_PBUF_PAYLOAD] = { 0x10u, 0x21u, 0x32u, 0x43u };
    uint8_t dst[VSF_CBMC_PBUF_PAYLOAD] = { 0 };
    uint8_t mode = __nondet_u8();
    __CPROVER_assume(mode < 3u);
    vsf_pbuf_t ext = { 0 };
    vsf_pbuf_cfg_t ecfg = {
        .buffer_ptr = __indirect_mem,
        .u24_block_size = VSF_CBMC_PBUF_PAYLOAD,
        .is_no_write = (mode == 1u),
        .is_no_read = (mode == 2u),
        .is_no_direct_access = (mode == 0u),
        .adapter_id = (mode == 0u) ? 1u : (uint_fast8_t)VSF_PBUF_NO_FREE,
    };
    vsf_pbuf_init(&ext, &ecfg);
    vsf_pbuf_capability_t got_cap = vsf_pbuf_capability_get(&ext);
    __CPROVER_assert(got_cap.u24_block_size == VSF_CBMC_PBUF_PAYLOAD, "capability preserves block_size");

    if (mode == 0u) {
        __CPROVER_assert(vsf_pbuf_buffer_get(&ext) == NULL, "indirect pbuf denies direct buffer_get");
        __CPROVER_assert(vsf_pbuf_buffer_write(&ext, src, 4, 0u) == 4, "indirect write delegates to adapter");
        __CPROVER_assert(vsf_pbuf_buffer_read(&ext, dst, 4, 0u) == 4, "indirect read delegates to adapter");
        __CPROVER_assert(__indirect_writes == 1u && __indirect_reads == 1u, "indirect counters incremented");
        __CPROVER_assert(dst[0] == src[0] && dst[3] == src[3], "indirect round-trip matches");
        __CPROVER_assert(vsf_pbuf_free(&ext) == NULL, "indirect adapter free succeeds");
    } else if (mode == 1u) {
        __CPROVER_assert(vsf_pbuf_buffer_write(&ext, src, 2, 0u) == -1, "no_write rejects write");
        vsf_pbuf_size_set(&ext, 1);
        __CPROVER_assert(vsf_pbuf_size_get(&ext) == (int_fast32_t)VSF_CBMC_PBUF_PAYLOAD, "no_write ignores size_set");
        __CPROVER_assert(vsf_pbuf_free(&ext) == NULL, "VSF_PBUF_NO_FREE returns NULL");
    } else {
        __CPROVER_assert(vsf_pbuf_buffer_read(&ext, dst, 2, 0u) == -1, "no_read rejects read");
        __CPROVER_assert(vsf_pbuf_free(&ext) == NULL, "VSF_PBUF_NO_FREE returns NULL");
    }
#ifdef VSF_CBMC_COVER
    __CPROVER_cover(mode == 0u);
    __CPROVER_cover(mode == 1u);
    __CPROVER_cover(mode == 2u);
#endif
}

int main(void)
{
    vsf_pbuf_pool_t pool = { 0 };
    vsf_cbmc_pbuf_slot_t slots[VSF_CBMC_PBUF_COUNT] = { 0 };

    const vsf_pbuf_adapter_t adapters[2] = {
        {
            .target_ptr = &pool,
            .ID = 0u,
            .methods_ptr = &VSF_PBUF_ADAPTER_METHODS_STREAM_SRC,
        },
        {
            .target_ptr = NULL,
            .ID = 1u,
            .methods_ptr = &__indirect_methods,
        },
    };
    vsf_adapter_register(adapters, 2u);
    __CPROVER_assert(vsf_pbuf_adapter_get(0u) == &adapters[0], "adapter 0 lookup succeeds");
    __CPROVER_assert(vsf_pbuf_adapter_get(2u) == NULL, "out-of-range adapter returns NULL");

    __verify_pbuf_pool(&pool, slots, adapters);
    __verify_pbuf_short_init_and_ref();
    __verify_pbuf_direct_rw();
    __verify_pbuf_indirect_and_flags();
    return 0;
}
