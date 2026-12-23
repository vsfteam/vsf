/* Direct-link CBMC proof for real VSF service/simple_stream/mem_stream/vsf_mem_stream.c,
 * service/simple_stream/block_stream/vsf_block_stream.c, and service/fifo/vsf_fifo.c:
 * verifies mem_stream and block_stream read/write/wrap bounds, alignment behavior,
 * get_wbuf/get_rbuf slice safety, and byte-for-byte FIFO data preservation. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "service/vsf_service_cfg.h"
#include "utilities/vsf_utilities.h"

/* CBMC's C11 parser does not flatten -fms-extensions anonymous typedef inheritance
 * inside PLOOC __IMPLEMENT_EX(T, use_as__T). Provide exact C11 anonymous-struct
 * mirrors for the three inherited base types used by real vsf_mem_stream.c,
 * vsf_block_stream.c, and vsf_fifo.c while keeping identical layout. */
#undef __IMPLEMENT_EX
#define __VSF_CBMC_IMPL_vsf_stream_t    vsf_stream_t use_as__vsf_stream_t;
#define __VSF_CBMC_IMPL_vsf_byte_fifo_t vsf_byte_fifo_t use_as__vsf_byte_fifo_t;
#define __VSF_CBMC_IMPL_vsf_mem_t    \
    union {                          \
        vsf_mem_t use_as__vsf_mem_t; \
        struct {                     \
            uint8_t *buffer;         \
            intptr_t size;           \
        };                           \
    };
#define __VSF_CBMC_IMPL_vsf_fifo_base_t          \
    union {                                      \
        vsf_fifo_base_t use_as__vsf_fifo_base_t; \
        struct {                                 \
            uint8_t head;                        \
            uint8_t tail;                        \
            uint8_t number;                      \
            uint8_t depth;                       \
        };                                       \
    };
#define __VSF_CBMC_IMPL___vsf_block_stream_base_t                    \
    union {                                                          \
        __vsf_block_stream_base_t use_as____vsf_block_stream_base_t; \
        struct {                                                     \
            vsf_stream_t __cbmc_bs_stream;                           \
            uint16_t block_size;                                     \
            uint8_t block_num;                                       \
            uint16_t data_size;                                      \
        };                                                           \
    };
#define __VSF_CBMC_IMPL___vsf_block_stream_t    __vsf_block_stream_t use_as____vsf_block_stream_t;
#define __VSF_CBMC_IMPL_vsf_block_stream_item_t vsf_block_stream_item_t use_as__vsf_block_stream_item_t;
#define __IMPLEMENT_EX(__TYPE, __NAME)          __VSF_CBMC_IMPL_##__TYPE

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_MEM_STREAM_CLASS_INHERIT__
#define __VSF_BLOCK_STREAM_CLASS_INHERIT__
#include "service/simple_stream/vsf_simple_stream.h"

#include "service/fifo/vsf_fifo.c"
#include "service/simple_stream/mem_stream/vsf_mem_stream.c"
#include "service/simple_stream/block_stream/vsf_block_stream.c"

enum {
    VSF_CBMC_MEM_SIZE = 8,
    VSF_CBMC_BLK_NUM = 3,
    VSF_CBMC_BLK_SIZE = 4,
};

typedef struct vsf_cbmc_mem_shadow_t {
    uint8_t ring[VSF_CBMC_MEM_SIZE];
    uint32_t r;
    uint32_t w;
    uint32_t len;
    bool hit_wrap_write;
    bool hit_wrap_read;
    bool hit_full;
} vsf_cbmc_mem_shadow_t;

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __vsf_cbmc_mem_write(vsf_mem_stream_t *ms, vsf_cbmc_mem_shadow_t *sh, uint8_t req, uint8_t seed)
{
    uint8_t src[VSF_CBMC_MEM_SIZE];
    for (uint32_t i = 0u; i < VSF_CBMC_MEM_SIZE; i++) {
        src[i] = (uint8_t)(seed + i);
    }

    uint32_t avail = VSF_CBMC_MEM_SIZE - sh->len;
    uint32_t expect = (req < avail) ? req : avail;
    uint32_t prev_wpos = ms->wpos;

    uint_fast32_t w = vsf_mem_stream_op.write(&ms->use_as__vsf_stream_t, src, req);
    __CPROVER_assert(w == expect, "mem_stream write returns min(req, avail)");
    if (req > avail) {
        sh->hit_full = true;
    }
    if (w > 0u && prev_wpos + w > VSF_CBMC_MEM_SIZE) {
        sh->hit_wrap_write = true;
    }

    for (uint32_t i = 0u; i < w; i++) {
        sh->ring[sh->w] = src[i];
        sh->w = (sh->w + 1u) % VSF_CBMC_MEM_SIZE;
    }
    sh->len += w;

    __CPROVER_assert(vsf_mem_stream_op.get_data_length(&ms->use_as__vsf_stream_t) == sh->len,
                     "mem_stream data_length matches shadow after write");
    __CPROVER_assert(vsf_mem_stream_op.get_avail_length(&ms->use_as__vsf_stream_t) == VSF_CBMC_MEM_SIZE - sh->len,
                     "mem_stream avail_length matches shadow after write");
    __CPROVER_assert(ms->wpos < VSF_CBMC_MEM_SIZE && ms->rpos < VSF_CBMC_MEM_SIZE,
                     "mem_stream positions stay in bounds");
}

static void __vsf_cbmc_mem_read(vsf_mem_stream_t *ms, vsf_cbmc_mem_shadow_t *sh, uint8_t req)
{
    uint8_t dst[VSF_CBMC_MEM_SIZE] = { 0 };
    uint32_t expect = (req < sh->len) ? req : sh->len;
    uint32_t prev_rpos = ms->rpos;

    uint_fast32_t r = vsf_mem_stream_op.read(&ms->use_as__vsf_stream_t, dst, req);
    __CPROVER_assert(r == expect, "mem_stream read returns min(req, data_len)");
    if (r > 0u && prev_rpos + r > VSF_CBMC_MEM_SIZE) {
        sh->hit_wrap_read = true;
    }

    for (uint32_t i = 0u; i < r; i++) {
        __CPROVER_assert(dst[i] == sh->ring[sh->r], "mem_stream read preserves FIFO bytes");
        sh->r = (sh->r + 1u) % VSF_CBMC_MEM_SIZE;
    }
    sh->len -= r;

    __CPROVER_assert(vsf_mem_stream_op.get_data_length(&ms->use_as__vsf_stream_t) == sh->len,
                     "mem_stream data_length matches shadow after read");
    __CPROVER_assert(vsf_mem_stream_op.get_avail_length(&ms->use_as__vsf_stream_t) == VSF_CBMC_MEM_SIZE - sh->len,
                     "mem_stream avail_length matches shadow after read");
    if ((sh->len == 0u) && !ms->is_writing) {
        __CPROVER_assert(ms->rpos == 0u && ms->wpos == 0u, "empty mem_stream resets rpos and wpos to 0");
    } else if (sh->len == 0u) {
        __CPROVER_assert(ms->rpos == (prev_rpos + r) % VSF_CBMC_MEM_SIZE,
                         "empty mem_stream preserves rpos and wpos while is_writing is true");
    }
}

static void __vsf_cbmc_verify_mem_stream(void)
{
    uint8_t storage[VSF_CBMC_MEM_SIZE] = { 0 };
    vsf_mem_stream_t ms = { 0 };
    ms.use_as__vsf_stream_t.op = &vsf_mem_stream_op;
    ms.use_as__vsf_mem_t.buffer = storage;
    ms.use_as__vsf_mem_t.size = VSF_CBMC_MEM_SIZE;
    ms.align = 1u;

    vsf_mem_stream_op.init(&ms.use_as__vsf_stream_t);
    __CPROVER_assert(vsf_mem_stream_op.get_buff_length(&ms.use_as__vsf_stream_t) == VSF_CBMC_MEM_SIZE,
                     "mem_stream buff_length equals storage size");
    __CPROVER_assert(vsf_mem_stream_op.get_data_length(&ms.use_as__vsf_stream_t) == 0u, "mem_stream starts empty");
    __CPROVER_assert(vsf_mem_stream_op.get_avail_length(&ms.use_as__vsf_stream_t) == VSF_CBMC_MEM_SIZE,
                     "mem_stream starts with full capacity");

    vsf_cbmc_mem_shadow_t sh = { 0 };
    uint8_t w1 = __vsf_cbmc_nondet_u8();
    uint8_t r1 = __vsf_cbmc_nondet_u8();
    uint8_t w2 = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(w1 >= 1u && w1 <= VSF_CBMC_MEM_SIZE);
    __CPROVER_assume(r1 >= 1u && r1 <= VSF_CBMC_MEM_SIZE);
    __CPROVER_assume(w2 >= 1u && w2 <= VSF_CBMC_MEM_SIZE);

    __vsf_cbmc_mem_write(&ms, &sh, w1, 0x10u);
    __vsf_cbmc_mem_read(&ms, &sh, r1);
    __vsf_cbmc_mem_write(&ms, &sh, w2, 0x50u);

    uint8_t *wptr = NULL;
    uint8_t *rptr = NULL;
    uint_fast32_t wlen = vsf_mem_stream_op.get_wbuf(&ms.use_as__vsf_stream_t, &wptr);
    uint_fast32_t rlen = vsf_mem_stream_op.get_rbuf(&ms.use_as__vsf_stream_t, &rptr);
    if (wlen > 0u) {
        __CPROVER_assert(wptr >= storage && wptr + wlen <= storage + VSF_CBMC_MEM_SIZE,
                         "mem_stream get_wbuf slice stays within storage");
    } else {
        __CPROVER_assert(wptr == NULL, "mem_stream get_wbuf returns NULL when full");
    }
    __CPROVER_assert(wlen <= VSF_CBMC_MEM_SIZE - sh.len, "mem_stream get_wbuf <= avail");
    if (rlen > 0u) {
        __CPROVER_assert(rptr >= storage && rptr + rlen <= storage + VSF_CBMC_MEM_SIZE,
                         "mem_stream get_rbuf slice stays within storage");
    } else {
        __CPROVER_assert(rptr == NULL, "mem_stream get_rbuf returns NULL when empty");
    }
    __CPROVER_assert(rlen <= sh.len, "mem_stream get_rbuf <= data_len");

    /* Drain while is_writing is active: rpos/wpos must NOT reset to 0 mid-write. */
    __vsf_cbmc_mem_read(&ms, &sh, VSF_CBMC_MEM_SIZE);

    /* Commit the zero-copy wbuf (or cancel with 0 if full), clearing is_writing. */
    if (wlen > 0u) {
        *wptr = 0x7Au;
        uint_fast32_t cw = vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, wptr, 1u);
        __CPROVER_assert(cw == 1u, "zero-copy wbuf commit succeeds after concurrent drain");
        sh.ring[sh.w] = 0x7Au;
        sh.w = (sh.w + 1u) % VSF_CBMC_MEM_SIZE;
        sh.len += 1u;
    } else {
        __CPROVER_assert(vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, NULL, 0u) == 0u,
                         "zero-length write clears is_writing");
    }
    __CPROVER_assert(!ms.is_writing, "write clears is_writing");
    __vsf_cbmc_mem_read(&ms, &sh, VSF_CBMC_MEM_SIZE);

    vsf_mem_stream_op.fini(&ms.use_as__vsf_stream_t);
    __CPROVER_assert(vsf_mem_stream_op.get_data_length(&ms.use_as__vsf_stream_t) == 0u,
                     "mem_stream fini resets data_length");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(sh.hit_wrap_write);
    __CPROVER_cover(sh.hit_wrap_read);
    __CPROVER_cover(sh.hit_full);
#endif
}

declare_block_stream(cbmc_blk) define_block_stream(cbmc_blk, VSF_CBMC_BLK_NUM, VSF_CBMC_BLK_SIZE)

    static void __vsf_cbmc_verify_block_stream(void)
{
    vsf_block_stream_type(cbmc_blk) bs = { 0 };
    bs.use_as____vsf_block_stream_t.use_as____vsf_block_stream_base_t.use_as__vsf_stream_t.op = &vsf_block_stream_op;
    bs.use_as____vsf_block_stream_t.use_as____vsf_block_stream_base_t.block_size = VSF_CBMC_BLK_SIZE;
    bs.use_as____vsf_block_stream_t.use_as____vsf_block_stream_base_t.block_num = VSF_CBMC_BLK_NUM;
    vsf_stream_t *s = &bs.use_as____vsf_block_stream_t.use_as____vsf_block_stream_base_t.use_as__vsf_stream_t;

    vsf_block_stream_op.init(s);
    __CPROVER_assert(vsf_block_stream_op.get_buff_length(s) == VSF_CBMC_BLK_NUM * VSF_CBMC_BLK_SIZE,
                     "block_stream buff_length equals block_num * block_size");
    __CPROVER_assert(vsf_block_stream_op.get_data_length(s) == 0u, "block_stream starts empty");
    __CPROVER_assert(vsf_block_stream_op.get_avail_length(s) == VSF_CBMC_BLK_NUM * VSF_CBMC_BLK_SIZE,
                     "block_stream starts with full block capacity");

    uint8_t b0[VSF_CBMC_BLK_SIZE] = { 0xA1u, 0xA2u, 0xA3u, 0xA4u };
    uint8_t b1[VSF_CBMC_BLK_SIZE] = { 0xB1u, 0xB2u, 0xB3u, 0xB4u };
    uint8_t b2[VSF_CBMC_BLK_SIZE] = { 0xC1u, 0xC2u, 0xC3u, 0xC4u };
    uint8_t b3[VSF_CBMC_BLK_SIZE] = { 0xD1u, 0xD2u, 0xD3u, 0xD4u };

    uint8_t len0 = __vsf_cbmc_nondet_u8();
    uint8_t len1 = __vsf_cbmc_nondet_u8();
    uint8_t split = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(len0 >= 1u && len0 <= VSF_CBMC_BLK_SIZE);
    __CPROVER_assume(len1 >= 1u && len1 <= VSF_CBMC_BLK_SIZE);
    __CPROVER_assume(split >= 1u && split <= len0);

    __CPROVER_assert(vsf_block_stream_op.write(s, b0, len0) == len0, "block write 0 succeeds");
    __CPROVER_assert(vsf_block_stream_op.write(s, b1, len1) == len1, "block write 1 succeeds");
    __CPROVER_assert(vsf_block_stream_op.write(s, b2, 2u) == 2u, "block write 2 fills 3rd slot");
    __CPROVER_assert(vsf_block_stream_op.write(s, b3, 2u) == 0u, "block write 3 fails when full");
    __CPROVER_assert(vsf_block_stream_op.get_avail_length(s) == 0u, "avail_length is 0 when all 3 blocks occupied");
    __CPROVER_assert(vsf_block_stream_op.get_data_length(s) == (uint_fast32_t)(len0 + len1 + 2u),
                     "block_stream data_length sums all written bytes");

    /* Partial read of block 0, then remainder of block 0. */
    uint8_t dst[VSF_CBMC_BLK_SIZE] = { 0 };
    uint8_t *rptr = NULL;
    uint_fast32_t rlen = vsf_block_stream_op.get_rbuf(s, &rptr);
    __CPROVER_assert(rlen == len0 && rptr != NULL, "get_rbuf exposes first block length");

    __CPROVER_assert(vsf_block_stream_op.read(s, dst, split) == split, "partial read of block 0 succeeds");
    for (uint8_t i = 0u; i < split; i++) {
        __CPROVER_assert(dst[i] == b0[i], "partial read bytes match block 0 prefix");
    }

    uint8_t rem0 = (uint8_t)(len0 - split);
    if (rem0 > 0u) {
        __CPROVER_assert(vsf_block_stream_op.read(s, dst, VSF_CBMC_BLK_SIZE) == rem0,
                         "second read drains remainder of block 0");
        for (uint8_t i = 0u; i < rem0; i++) {
            __CPROVER_assert(dst[i] == b0[split + i], "remainder bytes match block 0 suffix");
        }
    }

    /* Slot 0 is now freed; write b3 to test FIFO wrap-around across block slots. */
    uint8_t *wptr = NULL;
    uint_fast32_t wlen = vsf_block_stream_op.get_wbuf(s, &wptr);
    __CPROVER_assert(wlen == VSF_CBMC_BLK_SIZE && wptr != NULL, "get_wbuf exposes wrapped free block");
    __CPROVER_assert(vsf_block_stream_op.write(s, b3, 3u) == 3u, "wrapped block write succeeds");

    /* Drain remaining 3 blocks: b1, b2, b3. */
    __CPROVER_assert(vsf_block_stream_op.read(s, dst, VSF_CBMC_BLK_SIZE) == len1, "read block 1");
    for (uint8_t i = 0u; i < len1; i++) {
        __CPROVER_assert(dst[i] == b1[i], "block 1 bytes preserved");
    }
    __CPROVER_assert(vsf_block_stream_op.read(s, dst, VSF_CBMC_BLK_SIZE) == 2u, "read block 2");
    __CPROVER_assert(dst[0] == b2[0] && dst[1] == b2[1], "block 2 bytes preserved");
    __CPROVER_assert(vsf_block_stream_op.read(s, dst, VSF_CBMC_BLK_SIZE) == 3u, "read wrapped block 3");
    __CPROVER_assert(dst[0] == b3[0] && dst[1] == b3[1] && dst[2] == b3[2], "wrapped block 3 bytes preserved");
    __CPROVER_assert(vsf_block_stream_op.read(s, dst, 1u) == 0u, "read on empty block_stream returns 0");
    __CPROVER_assert(vsf_block_stream_op.get_data_length(s) == 0u, "block_stream empty after drain");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(split < len0);
    __CPROVER_cover(split == len0);
    __CPROVER_cover(len0 == VSF_CBMC_BLK_SIZE && len1 == 1u);
#endif
}

int main(void)
{
    __vsf_cbmc_verify_mem_stream();
    __vsf_cbmc_verify_block_stream();
    return 0;
}
