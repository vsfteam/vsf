/* @cbmc cfg=core unwind=6 sources=source/service/simple_stream/fifo_stream/vsf_fifo_stream.c */
/* Direct-link CBMC proof for real VSF service/simple_stream/fifo_stream/vsf_fifo_stream.c
 * exercising the full vsf_stream_op_t vtable (init, write, read, get_buff_length,
 * get_data_length, get_avail_length, get_wbuf, get_rbuf) plus vsf_byte_fifo_peek. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "service/simple_stream/vsf_simple_stream.h"

enum {
    VSF_CBMC_STREAM_SIZE = 5,
    VSF_CBMC_STREAM_USABLE = VSF_CBMC_STREAM_SIZE - 1,
};

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

typedef struct vsf_cbmc_shadow_t {
    uint8_t ring[VSF_CBMC_STREAM_USABLE];
    uint32_t r;
    uint32_t w;
    uint32_t len;
    bool hit_wrap_write;
    bool hit_wrap_read;
    bool hit_full;
    bool hit_empty_read;
} vsf_cbmc_shadow_t;

static void __do_write(vsf_fifo_stream_t *stream, vsf_cbmc_shadow_t *sh, uint8_t req, uint8_t seed)
{
    uint8_t src[VSF_CBMC_STREAM_USABLE];
    for (uint32_t i = 0u; i < VSF_CBMC_STREAM_USABLE; i++) {
        src[i] = (uint8_t)(seed + i);
    }
    uint32_t expect = VSF_CBMC_STREAM_USABLE - sh->len;
    if (req < expect) {
        expect = req;
    }
    uint32_t prev_head = stream->use_as__vsf_byte_fifo_t.head;
    uint_fast32_t w = vsf_fifo_stream_op.write(&stream->use_as__vsf_stream_t, src, req);
    __CPROVER_assert(w == expect, "stream op write returns min(req, free)");
    if (sh->len + w == VSF_CBMC_STREAM_USABLE && req > expect) {
        sh->hit_full = true;
    }
    if (w > 0u && prev_head + w > VSF_CBMC_STREAM_SIZE) {
        sh->hit_wrap_write = true;
    }
    for (uint32_t i = 0u; i < w; i++) {
        sh->ring[sh->w] = src[i];
        sh->w = (sh->w + 1u) % VSF_CBMC_STREAM_USABLE;
    }
    sh->len += w;
    __CPROVER_assert(vsf_fifo_stream_op.get_data_length(&stream->use_as__vsf_stream_t) == sh->len,
                     "data_length matches shadow after write");
    __CPROVER_assert(
        vsf_fifo_stream_op.get_avail_length(&stream->use_as__vsf_stream_t) == VSF_CBMC_STREAM_USABLE - sh->len,
        "avail_length matches shadow after write");
}

static void __do_read(vsf_fifo_stream_t *stream, vsf_cbmc_shadow_t *sh, uint8_t req)
{
    uint8_t dst[VSF_CBMC_STREAM_USABLE] = { 0 };
    uint32_t expect = (req < sh->len) ? req : sh->len;
    uint32_t prev_tail = stream->use_as__vsf_byte_fifo_t.tail;
    uint_fast32_t r = vsf_fifo_stream_op.read(&stream->use_as__vsf_stream_t, dst, req);
    __CPROVER_assert(r == expect, "stream op read returns min(req, data_len)");
    if (sh->len == 0u && req > 0u) {
        sh->hit_empty_read = true;
    }
    if (r > 0u && prev_tail + r > VSF_CBMC_STREAM_SIZE) {
        sh->hit_wrap_read = true;
    }
    for (uint32_t i = 0u; i < r; i++) {
        __CPROVER_assert(dst[i] == sh->ring[sh->r], "stream op read preserves FIFO order");
        sh->r = (sh->r + 1u) % VSF_CBMC_STREAM_USABLE;
    }
    sh->len -= r;
    __CPROVER_assert(vsf_fifo_stream_op.get_data_length(&stream->use_as__vsf_stream_t) == sh->len,
                     "data_length matches shadow after read");
    __CPROVER_assert(
        vsf_fifo_stream_op.get_avail_length(&stream->use_as__vsf_stream_t) == VSF_CBMC_STREAM_USABLE - sh->len,
        "avail_length matches shadow after read");
}

int main(void)
{
    uint8_t storage[VSF_CBMC_STREAM_SIZE] = { 0 };
    vsf_fifo_stream_t stream = { 0 };
    stream.use_as__vsf_stream_t.op = &vsf_fifo_stream_op;
    stream.use_as__vsf_byte_fifo_t.buffer = storage;
    stream.use_as__vsf_byte_fifo_t.size = VSF_CBMC_STREAM_SIZE;

    vsf_fifo_stream_op.init(&stream.use_as__vsf_stream_t);
    __CPROVER_assert(vsf_fifo_stream_op.get_buff_length(&stream.use_as__vsf_stream_t) == VSF_CBMC_STREAM_SIZE,
                     "get_buff_length returns storage size");
    __CPROVER_assert(vsf_fifo_stream_op.get_data_length(&stream.use_as__vsf_stream_t) == 0u, "stream starts empty");
    __CPROVER_assert(vsf_fifo_stream_op.get_avail_length(&stream.use_as__vsf_stream_t) == VSF_CBMC_STREAM_USABLE,
                     "stream starts with full usable capacity");

    vsf_cbmc_shadow_t sh = { 0 };
    uint8_t w1 = __nondet_u8();
    uint8_t r1 = __nondet_u8();
    uint8_t w2 = __nondet_u8();
    uint8_t r2 = __nondet_u8();
    __CPROVER_assume(w1 >= 1u && w1 <= VSF_CBMC_STREAM_USABLE);
    __CPROVER_assume(r1 >= 1u && r1 <= VSF_CBMC_STREAM_USABLE);
    __CPROVER_assume(w2 >= 1u && w2 <= VSF_CBMC_STREAM_USABLE);
    __CPROVER_assume(r2 >= 1u && r2 <= VSF_CBMC_STREAM_USABLE);

    __do_write(&stream, &sh, w1, 0x11u);
    __do_read(&stream, &sh, r1);
    __do_write(&stream, &sh, w2, 0x51u);

    uint8_t *wptr = NULL;
    uint8_t *rptr = NULL;
    uint_fast32_t wlen = vsf_fifo_stream_op.get_wbuf(&stream.use_as__vsf_stream_t, &wptr);
    uint_fast32_t rlen = vsf_fifo_stream_op.get_rbuf(&stream.use_as__vsf_stream_t, &rptr);
    __CPROVER_assert(wptr >= storage && wptr + wlen <= storage + VSF_CBMC_STREAM_SIZE,
                     "get_wbuf slice stays within storage");
    __CPROVER_assert(wlen <= VSF_CBMC_STREAM_USABLE - sh.len, "get_wbuf <= avail_length");
    __CPROVER_assert(rptr >= storage && rptr + rlen <= storage + VSF_CBMC_STREAM_SIZE,
                     "get_rbuf slice stays within storage");
    __CPROVER_assert(rlen <= sh.len, "get_rbuf <= data_length");

    uint8_t peek_buf[VSF_CBMC_STREAM_USABLE] = { 0 };
    uint_fast32_t plen = vsf_byte_fifo_peek(&stream.use_as__vsf_byte_fifo_t, peek_buf, sh.len);
    __CPROVER_assert(plen == sh.len, "peek returns exact buffered length without consuming");
    for (uint32_t i = 0u; i < plen; i++) {
        __CPROVER_assert(peek_buf[i] == sh.ring[(sh.r + i) % VSF_CBMC_STREAM_USABLE], "peek preserves FIFO bytes");
    }

    __do_read(&stream, &sh, r2);
    __do_read(&stream, &sh, 1u);

    vsf_fifo_stream_op.fini(&stream.use_as__vsf_stream_t);
    __CPROVER_assert(vsf_fifo_stream_op.get_data_length(&stream.use_as__vsf_stream_t) == 0u,
                     "fini resets stream to empty");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(sh.hit_wrap_write);
    __CPROVER_cover(sh.hit_wrap_read);
    __CPROVER_cover(sh.hit_full);
    __CPROVER_cover(sh.hit_empty_read);
    __CPROVER_cover(wlen > 0u && rlen > 0u);
    __CPROVER_cover(plen == VSF_CBMC_STREAM_USABLE);
#endif
    return 0;
}
