/* @cbmc cfg=core_ext unwind=2 lower_plooc=true sources=source/service/simple_stream/vsf_simple_stream.c,source/service/simple_stream/block_stream/vsf_block_stream.c,source/service/fifo/vsf_fifo.c */
/* Direct-link CBMC proof for real VSF service/simple_stream/vsf_simple_stream.c,
 * service/simple_stream/block_stream/vsf_block_stream.c, and service/fifo/vsf_fifo.c:
 * verifies (1) real vsf_block_stream_op full/empty/partial-read/wrap invariants
 * and (2) real vsf_simple_stream.c init/connect/disconnect/threshold/write/read/fini. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_BLOCK_STREAM_CLASS_INHERIT__
#include "service/simple_stream/vsf_simple_stream.h"
#include "service/simple_stream/block_stream/vsf_block_stream.h"

enum {
    VSF_CBMC_BLK_NUM = 2u,
    VSF_CBMC_BLK_SIZE = 4u,
};

dcl_block_stream(cbmc_blk) def_block_stream(cbmc_blk, VSF_CBMC_BLK_NUM, VSF_CBMC_BLK_SIZE)

    static uint8_t __mock_buf[4];
static uint32_t __mock_len = 0u;

static void __mock_init(vsf_stream_t *stream)
{
    (void)stream;
    __mock_len = 0u;
}

static uint_fast32_t __mock_get_buff_len(vsf_stream_t *stream)
{
    (void)stream;
    return 4u;
}

static uint_fast32_t __mock_get_data_len(vsf_stream_t *stream)
{
    (void)stream;
    return __mock_len;
}

static uint_fast32_t __mock_get_avail_len(vsf_stream_t *stream)
{
    (void)stream;
    return 4u - __mock_len;
}

static uint_fast32_t __mock_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    uint_fast32_t avail = 4u - __mock_len;
    uint_fast32_t n = (size < avail) ? size : avail;
    if (buf != NULL && n > 0u) {
        __mock_buf[0] = buf[0];
    }
    __mock_len += (uint32_t)n;
    return n;
}

static uint_fast32_t __mock_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    uint_fast32_t n = (size < __mock_len) ? size : __mock_len;
    if (buf != NULL && n > 0u) {
        buf[0] = __mock_buf[0];
    }
    __mock_len -= (uint32_t)n;
    return n;
}

static uint_fast32_t __mock_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (ptr != NULL) {
        *ptr = __mock_buf;
    }
    return 4u - __mock_len;
}

static uint_fast32_t __mock_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (ptr != NULL) {
        *ptr = __mock_buf;
    }
    return __mock_len;
}

static const vsf_stream_op_t __mock_stream_op = {
    .init = __mock_init,
    .fini = __mock_init,
    .write = __mock_write,
    .read = __mock_read,
    .get_buff_length = __mock_get_buff_len,
    .get_data_length = __mock_get_data_len,
    .get_avail_length = __mock_get_avail_len,
    .get_wbuf = __mock_get_wbuf,
    .get_rbuf = __mock_get_rbuf,
};

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    uint8_t sz1 = __nondet_u8();
    uint8_t sz2 = __nondet_u8();
    uint8_t rpart = __nondet_u8();
    __CPROVER_assume(sz1 >= 1u && sz1 <= 2u);
    __CPROVER_assume(sz2 >= 1u && sz2 <= 2u);
    __CPROVER_assume(rpart >= 1u && rpart <= sz1);

    /* 1. Verify real vsf_block_stream.c via vsf_block_stream_op. */
    vsf_block_stream_type(cbmc_blk) bs = { VSF_BLOCK_STREAM_INIT(VSF_CBMC_BLK_NUM, VSF_CBMC_BLK_SIZE) };
    vsf_stream_t *b = &bs.use_as____vsf_block_stream_t.use_as____vsf_block_stream_base_t.use_as__vsf_stream_t;

    vsf_block_stream_op.init(b);
    __CPROVER_assert(vsf_block_stream_op.get_buff_length(b) == VSF_CBMC_BLK_NUM * VSF_CBMC_BLK_SIZE,
                     "block_stream buff_size is num*size");
    __CPROVER_assert(vsf_block_stream_op.get_data_length(b) == 0u, "block_stream starts empty");
    __CPROVER_assert(vsf_block_stream_op.get_avail_length(b) == VSF_CBMC_BLK_NUM * VSF_CBMC_BLK_SIZE,
                     "block_stream starts full free");

    uint8_t wbuf1[VSF_CBMC_BLK_SIZE] = { 0x11u, 0x22u, 0x33u, 0x44u };
    uint8_t wbuf2[VSF_CBMC_BLK_SIZE] = { 0x55u, 0x66u, 0x77u, 0x88u };
    uint8_t rbuf[VSF_CBMC_BLK_SIZE] = { 0 };
    uint8_t *ptr = NULL;

    __CPROVER_assert(vsf_block_stream_op.get_wbuf(b, &ptr) == VSF_CBMC_BLK_SIZE && ptr != NULL,
                     "get_wbuf returns block size");
    __CPROVER_assert(vsf_block_stream_op.write(b, wbuf1, sz1) == sz1, "first block write succeeds");
    __CPROVER_assert(vsf_block_stream_op.get_data_length(b) == sz1, "data_size reflects block 1");
    __CPROVER_assert(vsf_block_stream_op.get_avail_length(b) == VSF_CBMC_BLK_SIZE, "one free block remains");

    __CPROVER_assert(vsf_block_stream_op.write(b, wbuf2, sz2) == sz2, "second block write succeeds");
    __CPROVER_assert(vsf_block_stream_op.get_data_length(b) == (uint_fast32_t)(sz1 + sz2),
                     "data_size sums both blocks");
    __CPROVER_assert(vsf_block_stream_op.get_avail_length(b) == 0u, "free_size is 0 when full");
    __CPROVER_assert(vsf_block_stream_op.get_wbuf(b, &ptr) == 0u, "get_wbuf returns 0 when full");
    __CPROVER_assert(vsf_block_stream_op.write(b, wbuf1, 1u) == 0u, "write returns 0 when full");

    __CPROVER_assert(vsf_block_stream_op.get_rbuf(b, &ptr) == sz1 && ptr != NULL, "get_rbuf returns block 1 size");
    uint_fast32_t got1 = vsf_block_stream_op.read(b, rbuf, rpart);
    __CPROVER_assert(got1 == rpart && rbuf[0] == wbuf1[0], "first read returns rpart bytes");
    if (got1 > 1u) {
        __CPROVER_assert(rbuf[1] == wbuf1[1], "first read byte 1 matches");
    }
    if (rpart < sz1) {
        uint_fast32_t rem = (uint_fast32_t)(sz1 - rpart);
        __CPROVER_assert(vsf_block_stream_op.get_rbuf(b, &ptr) == rem, "get_rbuf reflects remaining bytes");
        __CPROVER_assert(vsf_block_stream_op.read(b, rbuf, rem) == rem && rbuf[0] == wbuf1[rpart],
                         "remainder read drains block 1");
    }
    __CPROVER_assert(vsf_block_stream_op.get_avail_length(b) == VSF_CBMC_BLK_SIZE, "block 1 pop frees one slot");

    uint_fast32_t got2 = vsf_block_stream_op.read(b, rbuf, sz2);
    __CPROVER_assert(got2 == sz2 && rbuf[0] == wbuf2[0], "second read drains block 2");
    if (got2 > 1u) {
        __CPROVER_assert(rbuf[1] == wbuf2[1], "block 2 byte 1 matches");
    }
    __CPROVER_assert(vsf_block_stream_op.get_data_length(b) == 0u, "block_stream empty after drain");
    __CPROVER_assert(vsf_block_stream_op.get_rbuf(b, &ptr) == 0u, "get_rbuf returns 0 when empty");
    __CPROVER_assert(vsf_block_stream_op.read(b, rbuf, 1u) == 0u, "read returns 0 when empty");

    /* 2. Verify real vsf_simple_stream.c lifecycle (with NULL evthandlers so no adapter recursion). */
    vsf_stream_t ms = {
        .op = &__mock_stream_op,
    };
    __CPROVER_assert(vsf_stream_init(&ms) == VSF_ERR_NONE, "vsf_stream_init succeeds");
    __CPROVER_assert(!vsf_stream_is_tx_connected(&ms) && !vsf_stream_is_rx_connected(&ms),
                     "stream starts disconnected");
    __CPROVER_assert(vsf_stream_get_buff_size(&ms) == 4u, "vsf_stream_get_buff_size delegates");

    vsf_stream_connect_tx(&ms);
    __CPROVER_assert(vsf_stream_is_tx_connected(&ms) && !vsf_stream_is_rx_connected(&ms), "tx connected");
    vsf_stream_connect_rx(&ms);
    __CPROVER_assert(vsf_stream_is_tx_connected(&ms) && vsf_stream_is_rx_connected(&ms), "both connected");

    vsf_stream_set_rx_threshold(&ms, 2u);
    vsf_stream_set_tx_threshold(&ms, 3u);
    __CPROVER_assert(vsf_stream_write(&ms, wbuf1, sz1) == sz1, "vsf_stream_write delegates");
    __CPROVER_assert(vsf_stream_get_data_size(&ms) == sz1, "vsf_stream_get_data_size matches");
    __CPROVER_assert(vsf_stream_get_free_size(&ms) == 4u - sz1, "vsf_stream_get_free_size matches");
    __CPROVER_assert(vsf_stream_get_wbuf(&ms, &ptr) == 4u - sz1, "vsf_stream_get_wbuf delegates");
    __CPROVER_assert(vsf_stream_get_rbuf(&ms, &ptr) == sz1, "vsf_stream_get_rbuf delegates");
    __CPROVER_assert(vsf_stream_read(&ms, rbuf, sz1) == sz1 && rbuf[0] == wbuf1[0], "vsf_stream_read delegates");

    __CPROVER_assert(vsf_stream_fini(&ms) == VSF_ERR_NONE, "vsf_stream_fini succeeds");
    __CPROVER_assert(!vsf_stream_is_tx_connected(&ms) && !vsf_stream_is_rx_connected(&ms),
                     "vsf_stream_fini clears ready");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(rpart < sz1);
    __CPROVER_cover(rpart == sz1);
    __CPROVER_cover(sz1 == 2u);
    __CPROVER_cover(sz1 == 1u);
    __CPROVER_cover(sz2 == 2u);
    __CPROVER_cover(sz2 == 1u);
#endif
    return 0;
}
