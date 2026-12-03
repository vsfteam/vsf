#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/pbuf/vsf_pbuf.h"

#define TEST_CAP        8u
#define SENTINEL_LEN    16u
#define SENTINEL_PRE    0xA5u
#define SENTINEL_POST   0x5Au
#define DST_FILL        0xCCu

typedef struct guarded_buf_t {
    uint8_t pre[SENTINEL_LEN];
    uint8_t data[TEST_CAP];
    uint8_t post[SENTINEL_LEN];
} guarded_buf_t;

typedef struct adapter_state_t {
    guarded_buf_t *backing;
    uint32_t cap;
    uint32_t read_calls;
    uint32_t write_calls;
    int_fast32_t last_size;
    uint_fast32_t last_offset;
    bool oob_observed;
} adapter_state_t;

typedef struct ref_pbuf_t {
    uint32_t cap;
    uint32_t size;
    bool indirect;
    bool no_read;
    bool no_write;
    uint8_t data[TEST_CAP];
} ref_pbuf_t;

static adapter_state_t g_adapter_state;

static int_fast32_t mock_adapter_read(void *ptarget,
                                      void *pbuf_addr_ptr,
                                      void *pbuffer,
                                      int_fast32_t size,
                                      uint_fast32_t offset)
{
    adapter_state_t *st = (adapter_state_t *)ptarget;
    (void)pbuf_addr_ptr;
    st->read_calls++;
    st->last_size = size;
    st->last_offset = offset;
    if (size <= 0 || offset >= st->cap || (uint_fast32_t)size > (st->cap - offset)) {
        st->oob_observed = true;
        return -1;
    }
    memcpy(pbuffer, st->backing->data + offset, (size_t)size);
    return size;
}

static int_fast32_t mock_adapter_write(void *ptarget,
                                       void *pbuf_addr_ptr,
                                       const void *pbuffer,
                                       int_fast32_t size,
                                       uint_fast32_t offset)
{
    adapter_state_t *st = (adapter_state_t *)ptarget;
    (void)pbuf_addr_ptr;
    st->write_calls++;
    st->last_size = size;
    st->last_offset = offset;
    if (size <= 0 || offset >= st->cap || (uint_fast32_t)size > (st->cap - offset)) {
        st->oob_observed = true;
        return -1;
    }
    memcpy(st->backing->data + offset, pbuffer, (size_t)size);
    return size;
}

static const i_pbuf_methods_t g_mock_methods = {
    .Free = NULL,
    .Read = mock_adapter_read,
    .Write = mock_adapter_write,
};

static const vsf_pbuf_adapter_t g_adapters[] = {
    {
        .target_ptr = &g_adapter_state,
        .ID = 0,
        .methods_ptr = &g_mock_methods,
    },
};

static void fail_msg(const char *ctx, const char *detail)
{
    fprintf(stderr, "FAIL [%s]: %s\n", ctx, detail);
    exit(1);
}

static void init_guarded(guarded_buf_t *gb, uint8_t init_data)
{
    memset(gb->pre, SENTINEL_PRE, SENTINEL_LEN);
    memset(gb->data, init_data, TEST_CAP);
    memset(gb->post, SENTINEL_POST, SENTINEL_LEN);
}

static void check_sentinels(const guarded_buf_t *gb, const char *ctx)
{
    for (size_t i = 0; i < SENTINEL_LEN; i++) {
        if (gb->pre[i] != SENTINEL_PRE) {
            fail_msg(ctx, "pre-sentinel corrupted");
        }
        if (gb->post[i] != SENTINEL_POST) {
            fail_msg(ctx, "post-sentinel corrupted");
        }
    }
}

static int_fast32_t ref_write(ref_pbuf_t *ref,
                              const uint8_t *src,
                              int_fast32_t req_size,
                              uint_fast32_t offset,
                              bool *adapter_called)
{
    *adapter_called = false;
    if (req_size <= 0 || ref->no_write || offset >= ref->cap) {
        return -1;
    }
    uint_fast32_t rem = ref->cap - offset;
    uint_fast32_t n = ((uint_fast32_t)req_size < rem) ? (uint_fast32_t)req_size : rem;
    memcpy(ref->data + offset, src, (size_t)n);
    ref->size = (uint32_t)(offset + n);
    *adapter_called = ref->indirect;
    return (int_fast32_t)n;
}

static int_fast32_t ref_read(const ref_pbuf_t *ref,
                             uint8_t *dst,
                             int_fast32_t req_size,
                             uint_fast32_t offset,
                             bool *adapter_called)
{
    *adapter_called = false;
    if (req_size <= 0 || ref->no_read || offset >= ref->cap) {
        return -1;
    }
    uint_fast32_t rem = ref->cap - offset;
    uint_fast32_t n = ((uint_fast32_t)req_size < rem) ? (uint_fast32_t)req_size : rem;
    memcpy(dst, ref->data + offset, (size_t)n);
    *adapter_called = ref->indirect;
    return (int_fast32_t)n;
}

static void run_step(vsf_pbuf_t *pbuf,
                     guarded_buf_t *gb,
                     ref_pbuf_t *ref,
                     bool is_write,
                     const uint8_t *src,
                     int_fast32_t req_size,
                     uint_fast32_t offset,
                     const char *ctx)
{
    uint32_t prev_r = g_adapter_state.read_calls;
    uint32_t prev_w = g_adapter_state.write_calls;
    bool exp_adapter = false;

    if (is_write) {
        int_fast32_t exp_ret = ref_write(ref, src, req_size, offset, &exp_adapter);
        int_fast32_t got_ret = VSF_PBUF.Buffer.Write(pbuf, src, req_size, offset);
        check_sentinels(gb, ctx);
        if (got_ret != exp_ret) {
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "write(size=%" PRIdFAST32 ", off=%" PRIuFAST32 ") got %" PRIdFAST32 " expect %" PRIdFAST32,
                     req_size, offset, got_ret, exp_ret);
            fail_msg(ctx, msg);
        }
        if ((uint32_t)VSF_PBUF.Size.Get(pbuf) != ref->size) {
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "size mismatch after write: got %" PRIdFAST32 " expect %" PRIu32,
                     VSF_PBUF.Size.Get(pbuf), ref->size);
            fail_msg(ctx, msg);
        }
        if (memcmp(gb->data, ref->data, ref->cap) != 0) {
            fail_msg(ctx, "backing buffer mismatch after write");
        }
        uint32_t delta_w = g_adapter_state.write_calls - prev_w;
        uint32_t delta_r = g_adapter_state.read_calls - prev_r;
        if (delta_w != (exp_adapter ? 1u : 0u) || delta_r != 0u || g_adapter_state.oob_observed) {
            fail_msg(ctx, "unexpected adapter write call or OOB args");
        }
    } else {
        guarded_buf_t dst_got;
        guarded_buf_t dst_exp;
        init_guarded(&dst_got, DST_FILL);
        init_guarded(&dst_exp, DST_FILL);

        int_fast32_t exp_ret = ref_read(ref, dst_exp.data, req_size, offset, &exp_adapter);
        int_fast32_t got_ret = VSF_PBUF.Buffer.Read(pbuf, dst_got.data, req_size, offset);
        check_sentinels(gb, ctx);
        check_sentinels(&dst_got, ctx);
        if (got_ret != exp_ret) {
            char msg[160];
            snprintf(msg, sizeof(msg),
                     "read(size=%" PRIdFAST32 ", off=%" PRIuFAST32 ") got %" PRIdFAST32 " expect %" PRIdFAST32,
                     req_size, offset, got_ret, exp_ret);
            fail_msg(ctx, msg);
        }
        if ((uint32_t)VSF_PBUF.Size.Get(pbuf) != ref->size) {
            fail_msg(ctx, "size changed during read");
        }
        if (memcmp(dst_got.data, dst_exp.data, TEST_CAP) != 0) {
            fail_msg(ctx, "read output mismatch");
        }
        uint32_t delta_r = g_adapter_state.read_calls - prev_r;
        uint32_t delta_w = g_adapter_state.write_calls - prev_w;
        if (delta_r != (exp_adapter ? 1u : 0u) || delta_w != 0u || g_adapter_state.oob_observed) {
            fail_msg(ctx, "unexpected adapter read call or OOB args");
        }
    }
}

static void setup_case(vsf_pbuf_t *pbuf,
                       guarded_buf_t *gb,
                       ref_pbuf_t *ref,
                       uint32_t cap,
                       bool indirect,
                       bool no_read,
                       bool no_write)
{
    init_guarded(gb, 0x11u);
    g_adapter_state.backing = gb;
    g_adapter_state.cap = cap;
    g_adapter_state.read_calls = 0;
    g_adapter_state.write_calls = 0;
    g_adapter_state.last_size = 0;
    g_adapter_state.last_offset = 0;
    g_adapter_state.oob_observed = false;

    vsf_pbuf_cfg_t cfg = {
        .buffer_ptr = gb->data,
        .u24_block_size = cap,
        .is_no_write = no_write,
        .is_no_read = no_read,
        .is_no_direct_access = indirect,
        .adapter_id = indirect ? 0 : VSF_PBUF_NO_FREE,
    };
    memset(pbuf, 0, sizeof(*pbuf));
    VSF_PBUF.Init(pbuf, &cfg);

    memset(ref, 0, sizeof(*ref));
    ref->cap = cap;
    ref->size = cap;
    ref->indirect = indirect;
    ref->no_read = no_read;
    ref->no_write = no_write;
    memset(ref->data, 0x11u, TEST_CAP);
}

static void test_boundary_matrix(bool indirect)
{
    const char *tag = indirect ? "indirect" : "direct";
    vsf_pbuf_t pbuf;
    guarded_buf_t gb;
    ref_pbuf_t ref;
    uint8_t src[TEST_CAP] = { 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38 };

    setup_case(&pbuf, &gb, &ref, TEST_CAP, indirect, false, false);

    VSF_PBUF.Size.Set(&pbuf, 3);
    ref.size = 3;

    const uint_fast32_t offsets[] = { 0u, 1u, TEST_CAP - 1u, TEST_CAP, TEST_CAP + 1u, TEST_CAP + 4u, 0xFFFFFFFFu };
    const int_fast32_t sizes[] = { INT32_MIN, -4, -1, 0, 1, 3, (int_fast32_t)TEST_CAP, (int_fast32_t)TEST_CAP + 4 };

    for (size_t oi = 0; oi < sizeof(offsets) / sizeof(offsets[0]); oi++) {
        for (size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]); si++) {
            run_step(&pbuf, &gb, &ref, true, src, sizes[si], offsets[oi], tag);
            run_step(&pbuf, &gb, &ref, false, src, sizes[si], offsets[oi], tag);
        }
    }

    setup_case(&pbuf, &gb, &ref, 0u, indirect, false, false);
    run_step(&pbuf, &gb, &ref, true, src, 1, 0u, "zero-cap");
    run_step(&pbuf, &gb, &ref, false, src, 1, 0u, "zero-cap");
    run_step(&pbuf, &gb, &ref, true, src, -1, 0u, "zero-cap");
    run_step(&pbuf, &gb, &ref, false, src, -1, 0u, "zero-cap");

    setup_case(&pbuf, &gb, &ref, TEST_CAP, indirect, true, true);
    run_step(&pbuf, &gb, &ref, true, src, 2, 0u, "no-rw");
    run_step(&pbuf, &gb, &ref, false, src, 2, 0u, "no-rw");
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_fuzz_diff(bool indirect)
{
    const char *tag = indirect ? "fuzz-indirect" : "fuzz-direct";
    vsf_pbuf_t pbuf;
    guarded_buf_t gb;
    ref_pbuf_t ref;
    setup_case(&pbuf, &gb, &ref, TEST_CAP, indirect, false, false);

    uint32_t rng = indirect ? 0x17617002u : 0x17617001u;
    const uint_fast32_t off_pool[] = { 0u, 1u, 3u, 7u, 8u, 9u, 12u, 0xFFFFFFFEu, 0xFFFFFFFFu };
    const int_fast32_t sz_pool[] = { INT32_MIN, -8, -1, 0, 1, 2, 4, 8, 12 };

    for (uint32_t step = 0; step < 5000u; step++) {
        uint32_t r = xorshift32(&rng);
        uint32_t op = r % 10u;
        if (op == 0u) {
            int_fast32_t ns = (int_fast32_t)(xorshift32(&rng) % (TEST_CAP + 1u));
            VSF_PBUF.Size.Set(&pbuf, ns);
            ref.size = (uint32_t)ns;
        } else if (op == 1u) {
            VSF_PBUF.Size.Reset(&pbuf);
            ref.size = ref.cap;
        } else {
            uint8_t src[TEST_CAP];
            for (size_t i = 0; i < TEST_CAP; i++) {
                src[i] = (uint8_t)(xorshift32(&rng) & 0xFFu);
            }
            uint_fast32_t off = off_pool[xorshift32(&rng) % (sizeof(off_pool) / sizeof(off_pool[0]))];
            int_fast32_t sz = sz_pool[xorshift32(&rng) % (sizeof(sz_pool) / sizeof(sz_pool[0]))];
            run_step(&pbuf, &gb, &ref, (op % 2u) == 0u, src, sz, off, tag);
        }
    }
}

static void test_inline_init(void)
{
    typedef struct inline_storage_t {
        uint8_t pre[SENTINEL_LEN];
        vsf_pbuf_t pbuf;
        uint8_t tail[TEST_CAP];
        uint8_t post[SENTINEL_LEN];
    } inline_storage_t;

    inline_storage_t st;
    memset(st.pre, SENTINEL_PRE, SENTINEL_LEN);
    memset(st.tail, 0x22u, TEST_CAP);
    memset(st.post, SENTINEL_POST, SENTINEL_LEN);

    guarded_buf_t ext_gb;
    init_guarded(&ext_gb, 0x44u);

    vsf_pbuf_cfg_t init_cfg = {
        .buffer_ptr = ext_gb.data,
        .u24_block_size = TEST_CAP,
        .is_no_write = true,
        .is_no_read = false,
        .is_no_direct_access = false,
        .adapter_id = VSF_PBUF_NO_FREE,
    };
    memset(&st.pbuf, 0, sizeof(st.pbuf));
    if (VSF_PBUF.Init(&st.pbuf, &init_cfg) != &st.pbuf) {
        fail_msg("inline-init", "baseline external init returned NULL");
    }

    vsf_pbuf_t snap;
    memcpy(&snap, &st.pbuf, sizeof(snap));
    void *prev_buf = VSF_PBUF.Buffer.Get(&st.pbuf);
    int_fast32_t prev_cap = VSF_PBUF.Size.Capacity(&st.pbuf);
    int_fast32_t prev_sz = VSF_PBUF.Size.Get(&st.pbuf);
    uint32_t prev_feat = VSF_PBUF.Capability.Get(&st.pbuf).Capability;

    const uint32_t short_sizes[] = { 0u, (uint32_t)(sizeof(vsf_pbuf_t) - 1u) };
    for (size_t i = 0; i < sizeof(short_sizes) / sizeof(short_sizes[0]); i++) {
        vsf_pbuf_cfg_t short_cfg = {
            .buffer_ptr = NULL,
            .u24_block_size = short_sizes[i],
            .is_no_write = false,
            .is_no_read = false,
            .is_no_direct_access = false,
            .adapter_id = 0,
        };
        vsf_pbuf_t *ret = VSF_PBUF.Init(&st.pbuf, &short_cfg);
        if (ret != NULL) {
            fail_msg("inline-init-short", "Init returned non-NULL for inline block shorter than header");
        }
        if (memcmp(&st.pbuf, &snap, sizeof(snap)) != 0 ||
            VSF_PBUF.Buffer.Get(&st.pbuf) != prev_buf ||
            VSF_PBUF.Size.Capacity(&st.pbuf) != prev_cap ||
            VSF_PBUF.Size.Get(&st.pbuf) != prev_sz ||
            VSF_PBUF.Capability.Get(&st.pbuf).Capability != prev_feat) {
            fail_msg("inline-init-short", "existing pbuf state modified on rejected init");
        }
    }

    uint8_t *expected_inline_buf = ((uint8_t *)&st.pbuf) + sizeof(vsf_pbuf_t);

    vsf_pbuf_cfg_t eq_cfg = {
        .buffer_ptr = NULL,
        .u24_block_size = (uint32_t)sizeof(vsf_pbuf_t),
        .is_no_write = false,
        .is_no_read = false,
        .is_no_direct_access = false,
        .adapter_id = VSF_PBUF_NO_FREE,
    };
    if (VSF_PBUF.Init(&st.pbuf, &eq_cfg) != &st.pbuf) {
        fail_msg("inline-init-eq", "Init returned NULL for block size == sizeof(vsf_pbuf_t)");
    }
    if (VSF_PBUF.Buffer.Get(&st.pbuf) != expected_inline_buf ||
        VSF_PBUF.Size.Capacity(&st.pbuf) != 0 ||
        VSF_PBUF.Size.Get(&st.pbuf) != 0) {
        fail_msg("inline-init-eq", "unexpected buffer/cap/size for block size == sizeof(vsf_pbuf_t)");
    }
    uint8_t wsrc[2] = { 0xABu, 0xCDu };
    uint8_t rdst[2] = { DST_FILL, DST_FILL };
    if (VSF_PBUF.Buffer.Write(&st.pbuf, wsrc, 1, 0) != -1 ||
        VSF_PBUF.Buffer.Read(&st.pbuf, rdst, 1, 0) != -1) {
        fail_msg("inline-init-eq", "read/write should fail on zero-capacity inline pbuf");
    }

    vsf_pbuf_cfg_t plus1_cfg = {
        .buffer_ptr = NULL,
        .u24_block_size = (uint32_t)(sizeof(vsf_pbuf_t) + 1u),
        .is_no_write = false,
        .is_no_read = false,
        .is_no_direct_access = false,
        .adapter_id = VSF_PBUF_NO_FREE,
    };
    if (VSF_PBUF.Init(&st.pbuf, &plus1_cfg) != &st.pbuf) {
        fail_msg("inline-init-plus1", "Init returned NULL for block size == sizeof(vsf_pbuf_t) + 1");
    }
    if (VSF_PBUF.Buffer.Get(&st.pbuf) != expected_inline_buf ||
        VSF_PBUF.Size.Capacity(&st.pbuf) != 1 ||
        VSF_PBUF.Size.Get(&st.pbuf) != 1) {
        fail_msg("inline-init-plus1", "unexpected buffer/cap/size for block size == sizeof(vsf_pbuf_t) + 1");
    }
    if (VSF_PBUF.Buffer.Write(&st.pbuf, wsrc, 2, 0) != 1 ||
        VSF_PBUF.Size.Get(&st.pbuf) != 1 ||
        VSF_PBUF.Buffer.Write(&st.pbuf, wsrc, 1, 1) != -1) {
        fail_msg("inline-init-plus1", "write boundary mismatch on 1-byte inline pbuf");
    }
    if (VSF_PBUF.Buffer.Read(&st.pbuf, rdst, 2, 0) != 1 ||
        rdst[0] != 0xABu || rdst[1] != DST_FILL ||
        expected_inline_buf[0] != 0xABu) {
        fail_msg("inline-init-plus1", "readback mismatch on 1-byte inline pbuf");
    }
    for (size_t i = 0; i < SENTINEL_LEN; i++) {
        if (st.pre[i] != SENTINEL_PRE || st.post[i] != SENTINEL_POST) {
            fail_msg("inline-init", "sentinel corrupted");
        }
    }
}

int main(void)
{
    VSF_PBUF.Adapter.Register(g_adapters, 1);
    test_inline_init();
    test_boundary_matrix(false);
    test_boundary_matrix(true);
    test_fuzz_diff(false);
    test_fuzz_diff(true);
    printf("PASS: vsf_pbuf_diff (inline init + direct + indirect boundary matrix + 10000 fuzz steps)\n");
    return 0;
}
