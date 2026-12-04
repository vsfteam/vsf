/* VSF stream 机制 suite: 用 VSF simple_stream 的 mem_stream / block_stream 真件, 逐条钉住
 * 上行流化所依赖的读写与通知语义(通知边沿、同步回调、部分写入、门限、握手、队列原语)。
 * 保护级别取 none: 主机侧单线程, 不链接 arch 的中断原语。
 * 构建入口 project/cmake_host_tests/; 链路级模型见 tests/models/audio/。 */

/* 白盒判据: 断言所属模块内部状态, 属实现视角, 与 tests/host/dfu_firmware_host_main.c 同一模式。 */
#define __VSF_SIMPLE_STREAM_CLASS_IMPLEMENT
#include "vsf_test_stream_mech.unit.h"

#include "component/test/vsf_test/vsf_test.h"
#include "vsf.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define FRAME_BYTES         960u                /* 10ms mono int16 @48kHz */
#define DMA_HALF_BYTES      480u                /* 采集驱动一次写入(5ms) */
#define CAP_FRAMES          8u
#define OPUS_BYTES          71u
#define OPUS_BLOCKS         8u                  /* 模型块流声明深度; 用例按 ring_blocks 模拟更小容量 */

#define CHECK(__cond, __fmt, ...)                                               \
    do {                                                                        \
        if (!(__cond)) {                                                        \
            printf("    check failed: %s:%d  " __fmt "\n",                      \
                   __FILE__, __LINE__, ##__VA_ARGS__);                          \
            __case_fail++;                                                      \
        }                                                                       \
    } while (0)

#define __CASE_END()    VSF_TEST_ASSERT(__case_fail == 0)

/*============================ TYPES =========================================*/

typedef struct evt_count_t {
    uint32_t in;
    uint32_t out;
    uint32_t connect;
    uint32_t disconnect;
    uint32_t in_data_at_notify;                 /* 最近一次 ON_IN 时的 data_size */
    bool     in_callback;                       /* 回调期间为真: 证同步 */
    uint32_t consume_in_cb;                     /* 非零: 回调里读走这么多字节 */
} evt_count_t;

/*============================ LOCAL VARIABLES ===============================*/

static unsigned __case_fail;

describe_mem_stream(__cap_stream, CAP_FRAMES * FRAME_BYTES)
declare_block_stream(opus_bs)
define_block_stream(opus_bs, OPUS_BLOCKS, OPUS_BYTES)
static vsf_block_stream_type(opus_bs) __opus_bs;

static evt_count_t __rx_cnt;
static evt_count_t __tx_cnt;

/*============================ IMPLEMENTATION ================================*/

static vsf_stream_t *__cap(void)   { return &__cap_stream.use_as__vsf_stream_t; }
static vsf_stream_t *__opus(void)  { return (vsf_stream_t *)&__opus_bs; }

static void __count_evt(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    evt_count_t *c = (evt_count_t *)param;
    switch (evt) {
    case VSF_STREAM_ON_CONNECT:     c->connect++;    break;
    case VSF_STREAM_ON_DISCONNECT:  c->disconnect++; break;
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
    case VSF_STREAM_ON_OUT:         c->out++;        break;
    default: break;
    }
}

static void __reset_streams(void)
{
    memset(&__rx_cnt, 0, sizeof(__rx_cnt));
    memset(&__tx_cnt, 0, sizeof(__tx_cnt));
    vsf_stream_t *s = __cap();
    s->rx.evthandler = NULL; s->tx.evthandler = NULL;
    vsf_stream_init(s);
    /* 块流实例的运行期回填(与 VSF_BLOCK_STREAM_INIT 同式, 块长向上取 4 字节对齐)。 */
    s = __opus();
    s->rx.evthandler = NULL; s->tx.evthandler = NULL;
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
    for (uint32_t i = 0; i < bytes; i++) {
        buf[i] = (uint8_t)(seed + i);
    }
    return vsf_stream_write(s, buf, bytes);
}

/* ON_IN 是"门限 + 只沿一次": 到门限才通知, 通知过一次后直到消费端调过 read 才会再通知。 */
static void __case_mem_notify_edge(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_tx(s, &__tx_cnt);
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, FRAME_BYTES);

    __write_pattern(s, DMA_HALF_BYTES, 0);
    CHECK(__rx_cnt.in == 0, "480B < threshold must not notify (in=%u)", __rx_cnt.in);
    __write_pattern(s, DMA_HALF_BYTES, 1);
    CHECK(__rx_cnt.in == 1, "reaching 960B notifies once (in=%u)", __rx_cnt.in);
    CHECK(__rx_cnt.in_data_at_notify == FRAME_BYTES, "data at notify=%u", __rx_cnt.in_data_at_notify);
    __write_pattern(s, DMA_HALF_BYTES, 2);
    __write_pattern(s, DMA_HALF_BYTES, 3);
    CHECK(__rx_cnt.in == 1, "no read since notify -> no further ON_IN (in=%u)", __rx_cnt.in);

    /* 零字节读只复位通知标志通知, 不动数据 */
    uint_fast32_t before = vsf_stream_get_data_size(s);
    vsf_stream_read(s, NULL, 0);
    CHECK(vsf_stream_get_data_size(s) == before, "read(NULL,0) keeps data");
    __write_pattern(s, DMA_HALF_BYTES, 4);
    CHECK(__rx_cnt.in == 2, "re-armed by read(NULL,0), next write notifies (in=%u)", __rx_cnt.in);
    CHECK(__rx_cnt.in_data_at_notify == 5u * DMA_HALF_BYTES, "notify sees all queued data (%u)", __rx_cnt.in_data_at_notify);
    __CASE_END();
}

/* 门限 960 本身就是组帧器: 480B 一次的写入, 每两次恰好一次 ON_IN, 回调里读走 960 即复位通知标志。 */
static void __case_mem_threshold_framing(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __rx_cnt.consume_in_cb = FRAME_BYTES;
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, FRAME_BYTES);
    for (uint32_t i = 0; i < 200; i++) {
        __write_pattern(s, DMA_HALF_BYTES, (uint8_t)i);
        CHECK(vsf_stream_get_data_size(s) < FRAME_BYTES, "consumer keeps stream below one frame (i=%u size=%u)",
              i, (unsigned)vsf_stream_get_data_size(s));
    }
    CHECK(__rx_cnt.in == 100, "200 half writes -> 100 frames -> 100 ON_IN (in=%u)", __rx_cnt.in);
    __CASE_END();
}

/* 回调在 write 的调用上下文里同步执行: write 返回前回调已经跑完。 */
static void __case_mem_callback_sync(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, 1);
    CHECK(!__rx_cnt.in_callback, "not in callback before write");
    __write_pattern(s, 16, 0);
    CHECK(__rx_cnt.in == 1 && !__rx_cnt.in_callback, "callback ran and returned inside write (in=%u)", __rx_cnt.in);
    __CASE_END();
}

/* 满流: 部分写入, 返回值 = 实际写进去的字节数; 采集驱动据此丢尾并计数。 */
static void __case_mem_partial_write(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    uint_fast32_t cap = vsf_stream_get_buff_size(s);
    uint_fast32_t w = 0;
    while (vsf_stream_get_free_size(s) >= DMA_HALF_BYTES) {
        w += __write_pattern(s, DMA_HALF_BYTES, 0);
    }
    CHECK(w == cap, "filled to capacity %u (%u)", (unsigned)cap, (unsigned)w);
    CHECK(__write_pattern(s, DMA_HALF_BYTES, 0) == 0, "write into full stream returns 0");
    uint8_t sink[100];
    vsf_stream_read(s, sink, 100);
    CHECK(__write_pattern(s, DMA_HALF_BYTES, 0) == 100, "partial write returns what fitted");
    __CASE_END();
}

/* 8x960 的环里按 480 写、960 读, get_rbuf 每次都给出整帧连续区; 读空后游标归零。 */
static void __case_mem_rbuf_contiguous(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    uint8_t *p = NULL;
    for (uint32_t i = 0; i < 300; i++) {
        __write_pattern(s, DMA_HALF_BYTES, (uint8_t)i);
        if (vsf_stream_get_data_size(s) >= FRAME_BYTES) {
            uint_fast32_t n = vsf_stream_get_rbuf(s, &p);
            CHECK(n >= FRAME_BYTES, "frame %u: rbuf contiguous %u", i, (unsigned)n);
            CHECK(p[0] == (uint8_t)(i - 1u), "frame %u: oldest half first (got %u)", i, p[0]);
            vsf_stream_read(s, NULL, FRAME_BYTES);
        }
    }
    CHECK(vsf_stream_get_data_size(s) == 0, "drained");
    __write_pattern(s, DMA_HALF_BYTES, 7);
    vsf_stream_get_rbuf(s, &p);
    CHECK(p == __cap_stream.use_as__vsf_mem_t.buffer, "drained stream restarts at buffer start");
    __CASE_END();
}

/* ON_OUT 对称: 读后空闲达门限通知一次, 直到生产端再写之前不重复。 */
static void __case_mem_out_edge(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_tx(s, &__tx_cnt);
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_tx_threshold(s, FRAME_BYTES);
    while (vsf_stream_get_free_size(s) >= DMA_HALF_BYTES) {
        __write_pattern(s, DMA_HALF_BYTES, 0);
    }
    uint32_t out0 = __tx_cnt.out;
    vsf_stream_read(s, NULL, FRAME_BYTES);
    CHECK(__tx_cnt.out == out0 + 1, "read freeing one frame notifies ON_OUT once (%u)", __tx_cnt.out - out0);
    vsf_stream_read(s, NULL, FRAME_BYTES);
    CHECK(__tx_cnt.out == out0 + 1, "second read without a write: no new ON_OUT (%u)", __tx_cnt.out - out0);
    __write_pattern(s, DMA_HALF_BYTES, 0);
    vsf_stream_read(s, NULL, FRAME_BYTES);
    CHECK(__tx_cnt.out == out0 + 2, "write re-arms ON_OUT (%u)", __tx_cnt.out - out0);
    __CASE_END();
}

/* 连接握手: 第二个终端连上时两端各收一次 ON_CONNECT; 采集驱动靠它启动 ADC。 */
static void __case_connect_handshake(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_tx(s, &__tx_cnt);
    CHECK(__tx_cnt.connect == 0 && __rx_cnt.connect == 0, "first terminal alone: no connect");
    __connect_rx(s, &__rx_cnt);
    CHECK(__tx_cnt.connect == 1 && __rx_cnt.connect == 1, "both notified once (tx=%u rx=%u)",
          __tx_cnt.connect, __rx_cnt.connect);
    vsf_stream_disconnect_rx(s);
    CHECK(__tx_cnt.disconnect == 1, "tx sees rx disconnect");
    __CASE_END();
}

/* 门限设置时若数据已经够了, 立即通知(切到蓝牙模式时采集流里可能已有积压)。 */
static void __case_threshold_set_fires(void)
{
    __reset_streams();
    vsf_stream_t *s = __cap();
    __connect_rx(s, &__rx_cnt);
    vsf_stream_set_rx_threshold(s, 4u * FRAME_BYTES);
    __write_pattern(s, DMA_HALF_BYTES, 0);
    __write_pattern(s, DMA_HALF_BYTES, 0);
    CHECK(__rx_cnt.in == 0, "below the high threshold");
    vsf_stream_set_rx_threshold(s, FRAME_BYTES);
    CHECK(__rx_cnt.in == 1, "lowering threshold onto existing data fires ON_IN now (%u)", __rx_cnt.in);
    __CASE_END();
}

/* 块流基本周期: get_wbuf 拿整块, write(NULL,n) 提交, get_rbuf 看队首, 读到块尾出队, 满则 0。 */
static void __case_block_basic(void)
{
    __reset_streams();
    vsf_stream_t *s = __opus();
    uint8_t *w = NULL;
    for (uint32_t i = 0; i < OPUS_BLOCKS; i++) {
        uint_fast32_t n = vsf_stream_get_wbuf(s, &w);
        CHECK(n >= OPUS_BYTES && w != NULL, "block %u: wbuf %u", i, (unsigned)n);
        memset(w, (int)(0x10u + i), OPUS_BYTES);
        CHECK(vsf_stream_write(s, NULL, OPUS_BYTES) == OPUS_BYTES, "block %u: commit", i);
    }
    CHECK(vsf_stream_get_wbuf(s, &w) == 0, "full: no wbuf");
    CHECK(vsf_stream_write(s, NULL, OPUS_BYTES) == 0, "full: write returns 0");
    uint8_t *r = NULL;
    CHECK(vsf_stream_get_rbuf(s, &r) == OPUS_BYTES && r[0] == 0x10u, "oldest block first");
    CHECK(vsf_stream_read(s, NULL, OPUS_BYTES) == OPUS_BYTES, "consume oldest");
    CHECK(vsf_stream_get_rbuf(s, &r) == OPUS_BYTES && r[0] == 0x11u, "next block");
    CHECK(vsf_stream_get_wbuf(s, &w) >= OPUS_BYTES, "space back after pop");
    __CASE_END();
}

/* 丢老留新: 写端在满时先弹掉队首再写; 读端拿到的是最新的 N 块。 */
static void __case_block_drop_oldest(void)
{
    __reset_streams();
    vsf_stream_t *s = __opus();
    uint32_t evicted = 0;
    for (uint32_t seq = 1; seq <= OPUS_BLOCKS + 6u; seq++) {
        uint8_t *w = NULL;
        if (vsf_stream_get_wbuf(s, &w) == 0) {
            uint8_t *r = NULL;
            uint_fast32_t n = vsf_stream_get_rbuf(s, &r);
            vsf_stream_read(s, NULL, n);
            evicted++;
            vsf_stream_get_wbuf(s, &w);
        }
        CHECK(w != NULL, "seq %u: wbuf after eviction", seq);
        w[0] = (uint8_t)seq;
        vsf_stream_write(s, NULL, OPUS_BYTES);
    }
    CHECK(evicted == 6, "ring+6 writes into ring blocks evict 6 (%u)", evicted);
    for (uint32_t seq = 7; seq <= OPUS_BLOCKS + 6u; seq++) {
        uint8_t *r = NULL;
        CHECK(vsf_stream_get_rbuf(s, &r) == OPUS_BYTES && r[0] == (uint8_t)seq, "newest kept: expect %u got %u",
              seq, r ? r[0] : 0u);
        vsf_stream_read(s, NULL, OPUS_BYTES);
    }
    CHECK(vsf_stream_get_data_size(s) == 0, "drained");
    __CASE_END();
}

/*============================ REGISTRATION ==================================*/

void vsf_test_stream_mech_register(void)
{
    vsf_test_add_simple_case(__case_mem_notify_edge, "mem_notify_edge");
    vsf_test_add_simple_case(__case_mem_threshold_framing, "mem_threshold_framing");
    vsf_test_add_simple_case(__case_mem_callback_sync, "mem_callback_sync");
    vsf_test_add_simple_case(__case_mem_partial_write, "mem_partial_write");
    vsf_test_add_simple_case(__case_mem_rbuf_contiguous, "mem_rbuf_contiguous");
    vsf_test_add_simple_case(__case_mem_out_edge, "mem_out_edge");
    vsf_test_add_simple_case(__case_connect_handshake, "connect_handshake");
    vsf_test_add_simple_case(__case_threshold_set_fires, "threshold_set_fires");
    vsf_test_add_simple_case(__case_block_basic, "block_basic");
    vsf_test_add_simple_case(__case_block_drop_oldest, "block_drop_oldest");
}
