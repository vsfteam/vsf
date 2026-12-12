/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#define __VSF_SIMPLE_STREAM_CLASS_IMPLEMENT
#include "vsf.h"

#if (VSF_USE_SIMPLE_STREAM == ENABLED) && (VSF_USE_TEST == ENABLED)

#include "./vsf_test_stream_mech.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define FRAME_BYTES    960u
#define DMA_HALF_BYTES 480u
#define CAP_FRAMES     8u
#define OPUS_BYTES     71u
#define OPUS_BLOCKS    8u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct evt_count_t {
    uint32_t in;
    uint32_t out;
    uint32_t connect;
    uint32_t disconnect;
    uint32_t in_data_at_notify;
    bool in_callback;
    uint32_t consume_in_cb;
} evt_count_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_stream_mech_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

/* clang-format off */
describe_mem_stream(__cap_stream, CAP_FRAMES * FRAME_BYTES)
declare_block_stream(opus_bs)
define_block_stream(opus_bs, OPUS_BLOCKS, OPUS_BYTES)
    /* clang-format on */
    static vsf_block_stream_type(opus_bs) __opus_bs;

static evt_count_t __rx_cnt;
static evt_count_t __tx_cnt;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_service_stream_mech = {
    .name = "service.stream.mech",
    .tags = "service,stream,unit,fast",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_STREAM_MECH_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms = 0u,
    .params_table = NULL,
    .setup = NULL,
    .run_fn = __vsf_test_stream_mech_run,
    .teardown = NULL,
    .needs_ready = 0u,
};

VSF_TEST_SUITE_REGISTER(vsf_test_service_stream_mech);

/*============================ IMPLEMENTATION ================================*/

static vsf_stream_t *__cap(void)
{
    return &__cap_stream.use_as__vsf_stream_t;
}

static vsf_stream_t *__opus(void)
{
    return (vsf_stream_t *)&__opus_bs;
}

static void __count_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    evt_count_t *c = (evt_count_t *)param;
    switch (evt) {
    case VSF_STREAM_ON_CONNECT:
        c->connect++;
        break;
    case VSF_STREAM_ON_DISCONNECT:
        c->disconnect++;
        break;
    case VSF_STREAM_ON_IN:
        c->in++;
        c->in_data_at_notify = (uint32_t)vsf_stream_get_data_size(stream);
        c->in_callback = true;
        if (c->consume_in_cb != 0u) {
            uint8_t sink[FRAME_BYTES];
            while (vsf_stream_get_data_size(stream) >= c->consume_in_cb) {
                vsf_stream_read(stream, sink, c->consume_in_cb);
            }
        }
        c->in_callback = false;
        break;
    case VSF_STREAM_ON_OUT:
        c->out++;
        break;
    default:
        break;
    }
}

static void __reset_streams(void)
{
    memset(&__rx_cnt, 0, sizeof(__rx_cnt));
    memset(&__tx_cnt, 0, sizeof(__tx_cnt));
    vsf_stream_t *s = __cap();
    s->rx.evthandler = NULL;
    s->tx.evthandler = NULL;
    vsf_stream_init(s);

    s = __opus();
    s->rx.evthandler = NULL;
    s->tx.evthandler = NULL;
    __vsf_block_stream_t *bs = (__vsf_block_stream_t *)s;
    bs->op = &vsf_block_stream_op;
    bs->block_size = (vsf_fifo_item_size_t)((OPUS_BYTES + 3u) & ~3u);
    bs->block_num = (vsf_fifo_index_t)OPUS_BLOCKS;
    vsf_stream_init(s);
}

static void __connect_rx(vsf_stream_t *s, evt_count_t *c)
{
    s->rx.param = c;
    s->rx.evthandler = __count_evt;
    vsf_stream_connect_rx(s);
}

static void __connect_tx(vsf_stream_t *s, evt_count_t *c)
{
    s->tx.param = c;
    s->tx.evthandler = __count_evt;
    vsf_stream_connect_tx(s);
}

static uint_fast32_t __write_pattern(vsf_stream_t *s, uint32_t bytes, uint8_t seed)
{
    uint8_t buf[FRAME_BYTES];
    for (uint32_t i = 0u; i < bytes; i++) {
        buf[i] = (uint8_t)(seed + i);
    }
    return vsf_stream_write(s, buf, bytes);
}

static void __case_mem_notify_edge(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_tx(s, &__tx_cnt);
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, FRAME_BYTES);

    __write_pattern(s, DMA_HALF_BYTES, 0u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 0u);
    __write_pattern(s, DMA_HALF_BYTES, 1u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 1u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in_data_at_notify, FRAME_BYTES);
    __write_pattern(s, DMA_HALF_BYTES, 2u);
    __write_pattern(s, DMA_HALF_BYTES, 3u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 1u);

    uint_fast32_t before = vsf_stream_get_data_size(s);
    vsf_stream_read(s, NULL, 0u);
    VSF_TEST_ASSERT_EQ(vsf_stream_get_data_size(s), before);
    __write_pattern(s, DMA_HALF_BYTES, 4u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 2u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in_data_at_notify, 5u * DMA_HALF_BYTES);
}

static void __case_mem_threshold_framing(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __rx_cnt.consume_in_cb = FRAME_BYTES;
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, FRAME_BYTES);
    for (uint32_t i = 0u; i < 200u; i++) {
        __write_pattern(s, DMA_HALF_BYTES, (uint8_t)i);
        VSF_TEST_ASSERT(vsf_stream_get_data_size(s) < FRAME_BYTES);
    }
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 100u);
}

static void __case_mem_callback_sync(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, 1u);
    VSF_TEST_ASSERT(!__rx_cnt.in_callback);
    __write_pattern(s, 16u, 0u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 1u);
    VSF_TEST_ASSERT(!__rx_cnt.in_callback);
}

static void __case_mem_partial_write(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    uint_fast32_t cap = vsf_stream_get_buff_size(s);
    uint_fast32_t w = 0u;
    while (vsf_stream_get_free_size(s) >= DMA_HALF_BYTES) {
        w += __write_pattern(s, DMA_HALF_BYTES, 0u);
    }
    VSF_TEST_ASSERT_EQ(w, cap);
    VSF_TEST_ASSERT_EQ(__write_pattern(s, DMA_HALF_BYTES, 0u), 0u);
    uint8_t sink[100];
    vsf_stream_read(s, sink, 100u);
    VSF_TEST_ASSERT_EQ(__write_pattern(s, DMA_HALF_BYTES, 0u), 100u);
}

static void __case_mem_rbuf_contiguous(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    uint8_t *p = NULL;
    for (uint32_t i = 0u; i < 300u; i++) {
        __write_pattern(s, DMA_HALF_BYTES, (uint8_t)i);
        if (vsf_stream_get_data_size(s) >= FRAME_BYTES) {
            uint_fast32_t n = vsf_stream_get_rbuf(s, &p);
            VSF_TEST_ASSERT(n >= FRAME_BYTES);
            VSF_TEST_ASSERT_EQ(p[0], (uint8_t)(i - 1u));
            vsf_stream_read(s, NULL, FRAME_BYTES);
        }
    }
    VSF_TEST_ASSERT_EQ(vsf_stream_get_data_size(s), 0u);
    __write_pattern(s, DMA_HALF_BYTES, 7u);
    vsf_stream_get_rbuf(s, &p);
    VSF_TEST_ASSERT(p == __cap_stream.use_as__vsf_mem_t.buffer);
}

static void __case_mem_out_edge(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_tx(s, &__tx_cnt);
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_tx_threshold(s, FRAME_BYTES);
    while (vsf_stream_get_free_size(s) >= DMA_HALF_BYTES) {
        __write_pattern(s, DMA_HALF_BYTES, 0u);
    }
    uint32_t out0 = __tx_cnt.out;
    vsf_stream_read(s, NULL, FRAME_BYTES);
    VSF_TEST_ASSERT_EQ(__tx_cnt.out, out0 + 1u);
    vsf_stream_read(s, NULL, FRAME_BYTES);
    VSF_TEST_ASSERT_EQ(__tx_cnt.out, out0 + 1u);
    __write_pattern(s, DMA_HALF_BYTES, 0u);
    vsf_stream_read(s, NULL, FRAME_BYTES);
    VSF_TEST_ASSERT_EQ(__tx_cnt.out, out0 + 2u);
}

static void __case_connect_handshake(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_tx(s, &__tx_cnt);
    VSF_TEST_ASSERT_EQ(__tx_cnt.connect, 0u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.connect, 0u);
    __connect_rx(s, &__rx_cnt);
    VSF_TEST_ASSERT_EQ(__tx_cnt.connect, 1u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.connect, 1u);
    vsf_stream_disconnect_rx(s);
    VSF_TEST_ASSERT_EQ(__tx_cnt.disconnect, 1u);
}

static void __case_threshold_set_fires(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, 4u * FRAME_BYTES);
    __write_pattern(s, DMA_HALF_BYTES, 0u);
    __write_pattern(s, DMA_HALF_BYTES, 0u);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 0u);
    vsf_stream_set_rx_threshold(s, FRAME_BYTES);
    VSF_TEST_ASSERT_EQ(__rx_cnt.in, 1u);
}

static void __case_block_basic(void)
{
    __reset_streams();
    vsf_stream_t *s = __opus();
    uint8_t *w = NULL;
    for (uint32_t i = 0u; i < OPUS_BLOCKS; i++) {
        uint_fast32_t n = vsf_stream_get_wbuf(s, &w);
        VSF_TEST_ASSERT((n >= OPUS_BYTES) && (w != NULL));
        memset(w, (int)(0x10u + i), OPUS_BYTES);
        VSF_TEST_ASSERT_EQ(vsf_stream_write(s, NULL, OPUS_BYTES), OPUS_BYTES);
    }
    VSF_TEST_ASSERT_EQ(vsf_stream_get_wbuf(s, &w), 0u);
    VSF_TEST_ASSERT_EQ(vsf_stream_write(s, NULL, OPUS_BYTES), 0u);
    uint8_t *r = NULL;
    VSF_TEST_ASSERT_EQ(vsf_stream_get_rbuf(s, &r), OPUS_BYTES);
    VSF_TEST_ASSERT_EQ(r[0], 0x10u);
    VSF_TEST_ASSERT_EQ(vsf_stream_read(s, NULL, OPUS_BYTES), OPUS_BYTES);
    VSF_TEST_ASSERT_EQ(vsf_stream_get_rbuf(s, &r), OPUS_BYTES);
    VSF_TEST_ASSERT_EQ(r[0], 0x11u);
    VSF_TEST_ASSERT(vsf_stream_get_wbuf(s, &w) >= OPUS_BYTES);
}

static void __case_block_drop_oldest(void)
{
    __reset_streams();
    vsf_stream_t *s = __opus();
    uint32_t evicted = 0u;
    for (uint32_t seq = 1u; seq <= OPUS_BLOCKS + 6u; seq++) {
        uint8_t *w = NULL;
        if (vsf_stream_get_wbuf(s, &w) == 0u) {
            uint8_t *r = NULL;
            uint_fast32_t n = vsf_stream_get_rbuf(s, &r);
            vsf_stream_read(s, NULL, n);
            evicted++;
            vsf_stream_get_wbuf(s, &w);
        }
        VSF_TEST_ASSERT(w != NULL);
        w[0] = (uint8_t)seq;
        vsf_stream_write(s, NULL, OPUS_BYTES);
    }
    VSF_TEST_ASSERT_EQ(evicted, 6u);
    for (uint32_t seq = 7u; seq <= OPUS_BLOCKS + 6u; seq++) {
        uint8_t *r = NULL;
        VSF_TEST_ASSERT_EQ(vsf_stream_get_rbuf(s, &r), OPUS_BYTES);
        VSF_TEST_ASSERT_EQ(r[0], (uint8_t)seq);
        vsf_stream_read(s, NULL, OPUS_BYTES);
    }
    VSF_TEST_ASSERT_EQ(vsf_stream_get_data_size(s), 0u);
}

static void __vsf_test_stream_mech_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(ctx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __case_mem_notify_edge();
        break;
    case 1u:
        __case_mem_threshold_framing();
        break;
    case 2u:
        __case_mem_callback_sync();
        break;
    case 3u:
        __case_mem_partial_write();
        break;
    case 4u:
        __case_mem_rbuf_contiguous();
        break;
    case 5u:
        __case_mem_out_edge();
        break;
    case 6u:
        __case_connect_handshake();
        break;
    case 7u:
        __case_threshold_set_fires();
        break;
    case 8u:
        __case_block_basic();
        break;
    case 9u:
        __case_block_drop_oldest();
        break;
    default:
        VSF_TEST_ASSERT(false);
        break;
    }
}

#endif /* VSF_USE_SIMPLE_STREAM == ENABLED && VSF_USE_TEST == ENABLED */
