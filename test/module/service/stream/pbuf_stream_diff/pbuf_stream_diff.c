#include "service/stream/vsf_stream.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

#define TEST_POOL_COUNT     32
#define TEST_BLOCK_SIZE     8
#define QUEUE_CAP_12BIT     4095u
#define QUEUE_TEST_BLOCKS   4096u

typedef struct test_pbuf_slot_t {
    vsf_pbuf_t pbuf;
    uint8_t    storage[TEST_BLOCK_SIZE];
    bool       in_use;
} test_pbuf_slot_t;

typedef struct test_pool_t {
    test_pbuf_slot_t slots[TEST_POOL_COUNT];
    int              alloc_cnt;
    int              free_cnt;
    int              in_use_cnt;
} test_pool_t;

static test_pool_t g_pool;

static vsf_pbuf_t *test_pbuf_free_cb(void *target_ptr, vsf_pbuf_t *pbuf)
{
    test_pool_t *pool = (test_pool_t *)target_ptr;
    for (int i = 0; i < TEST_POOL_COUNT; i++) {
        if (&pool->slots[i].pbuf == pbuf) {
            if (!pool->slots[i].in_use) {
                fprintf(stderr, "FAIL: double free of pbuf slot %d\n", i);
                exit(1);
            }
            pool->slots[i].in_use = false;
            pool->free_cnt++;
            pool->in_use_cnt--;
            return NULL;
        }
    }
    fprintf(stderr, "FAIL: unknown pbuf freed\n");
    exit(1);
}

static const i_pbuf_methods_t g_pbuf_methods = {
    .Free = test_pbuf_free_cb,
};

static const vsf_pbuf_adapter_t g_adapters[1] = {
    {
        .target_ptr = &g_pool,
        .ID = 0,
        .methods_ptr = &g_pbuf_methods,
    },
};

static void test_pool_reset(void)
{
    memset(&g_pool, 0, sizeof(g_pool));
}

static vsf_pbuf_t *test_pool_alloc_cb(void *target_ptr,
                                      int_fast32_t no_less_than,
                                      int_fast32_t best_size,
                                      uint_fast16_t reserve)
{
    test_pool_t *pool = (test_pool_t *)target_ptr;
    (void)no_less_than;
    (void)best_size;
    (void)reserve;
    for (int i = 0; i < TEST_POOL_COUNT; i++) {
        if (!pool->slots[i].in_use) {
            memset(&pool->slots[i], 0, sizeof(pool->slots[i]));
            vsf_pbuf_cfg_t cfg = {
                .buffer_ptr = pool->slots[i].storage,
                .u24_block_size = TEST_BLOCK_SIZE,
                .adapter_id = 0,
            };
            vsf_pbuf_init(&pool->slots[i].pbuf, &cfg);
            pool->slots[i].in_use = true;
            pool->alloc_cnt++;
            pool->in_use_cnt++;
            return &pool->slots[i].pbuf;
        }
    }
    return NULL;
}

static int test_67_reader_init_and_first_read(void)
{
    test_pool_reset();

    vsf_stream_fifo_t fifo;
    vsf_stream_fifo_cfg_t fcfg = { 0 };
    if (vsf_stream_fifo_init(&fifo, &fcfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[67]: fifo_init failed\n");
        return 1;
    }

    vsf_stream_reader_t reader;
    vsf_stream_reader_cfg_t rcfg = { .ptRX = &fifo.RX };
    vsf_err_t init_err = VSF_STREAM_READER.Init(&reader, &rcfg);
    if (init_err != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[67]: reader init returned %d, expected VSF_ERR_NONE\n",
                (int)init_err);
        return 1;
    }

    VSF_STREAM_READER.Open(&reader);

    vsf_pbuf_t *blk = test_pool_alloc_cb(&g_pool, -1, -1, 0);
    if (blk == NULL) {
        fprintf(stderr, "FAIL[67]: alloc failed\n");
        return 1;
    }
    const uint8_t payload[5] = { 'H', 'E', 'L', 'L', 'O' };
    vsf_pbuf_buffer_write(blk, payload, sizeof(payload), 0);
    if (vsf_pbuf_queue_enqueue(&fifo, blk) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[67]: enqueue failed\n");
        return 1;
    }

    uint8_t out[16];
    memset(out, 0xCC, sizeof(out));
    int_fast32_t r1 = VSF_STREAM_READER.Read(&reader, out, 3);
    if (r1 != 3 || memcmp(out, "HEL", 3) != 0 || g_pool.free_cnt != 0) {
        fprintf(stderr, "FAIL[67]: partial first read r1=%ld free_cnt=%d\n",
                (long)r1, g_pool.free_cnt);
        return 1;
    }

    int_fast32_t r2 = VSF_STREAM_READER.Read(&reader, out + 3, 10);
    if (r2 != 2 || memcmp(out, "HELLO", 5) != 0 || g_pool.free_cnt != 1 || g_pool.in_use_cnt != 0) {
        fprintf(stderr, "FAIL[67]: remaining read r2=%ld free_cnt=%d in_use=%d\n",
                (long)r2, g_pool.free_cnt, g_pool.in_use_cnt);
        return 1;
    }

    uint8_t sentinel = 0xA5;
    bool rb_empty = VSF_STREAM_READER.ReadByte(&reader, &sentinel);
    if (rb_empty || sentinel != 0xA5) {
        fprintf(stderr, "FAIL[67]: empty ReadByte ret=%d sentinel=0x%02x\n",
                (int)rb_empty, (unsigned)sentinel);
        return 1;
    }

    vsf_pbuf_t *blk2 = test_pool_alloc_cb(&g_pool, -1, -1, 0);
    uint8_t single = 0x5A;
    vsf_pbuf_buffer_write(blk2, &single, 1, 0);
    vsf_pbuf_queue_enqueue(&fifo, blk2);
    uint8_t got = 0x00;
    if (!VSF_STREAM_READER.ReadByte(&reader, &got) || got != 0x5A || g_pool.in_use_cnt != 0) {
        fprintf(stderr, "FAIL[67]: single ReadByte failed got=0x%02x in_use=%d\n",
                (unsigned)got, g_pool.in_use_cnt);
        return 1;
    }

    sentinel = 0x3C;
    if (VSF_STREAM_READER.ReadByte(&reader, &sentinel) || sentinel != 0x3C) {
        fprintf(stderr, "FAIL[67]: post-drain ReadByte ret=true or modified byte\n");
        return 1;
    }

    return 0;
}

static int test_68_writer_flush_reject_preserves_data(void)
{
    test_pool_reset();

    vsf_stream_fifo_t fifo;
    vsf_stream_fifo_cfg_t fcfg = { 0 };
    vsf_stream_fifo_init(&fifo, &fcfg);

    vsf_stream_reader_t reader;
    vsf_stream_reader_cfg_t rcfg = { .ptRX = &fifo.RX };
    if (VSF_STREAM_READER.Init(&reader, &rcfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[68]: reader init failed\n");
        return 1;
    }

    vsf_stream_writer_t writer;
    vsf_stream_src_cfg_t wcfg = {
        .ptTX = &fifo.TX,
        .tRequestPBUFEvent = {
            .handler_fn = test_pool_alloc_cb,
            .target_ptr = &g_pool,
        },
    };
    if (VSF_STREAM_WRITER.Init(&writer, &wcfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[68]: writer init failed\n");
        return 1;
    }

    VSF_STREAM_READER.Open(&reader);

    uint8_t prefix[3] = { 'A', 'B', 'C' };
    if (VSF_STREAM_WRITER.Write(&writer, prefix, 3) != 3) {
        fprintf(stderr, "FAIL[68]: partial write failed\n");
        return 1;
    }
    if (g_pool.in_use_cnt != 1) {
        fprintf(stderr, "FAIL[68]: expected in_use=1, got %d\n", g_pool.in_use_cnt);
        return 1;
    }

    VSF_STREAM_READER.Close(&reader);

    fsm_rt_t fr1 = VSF_STREAM_WRITER.Flush(&writer);
    if (fr1 == fsm_rt_cpl) {
        fprintf(stderr, "FAIL[68]: Flush returned fsm_rt_cpl while RX closed\n");
        return 1;
    }

    vsf_pbuf_t *suffix_blk = test_pool_alloc_cb(&g_pool, -1, -1, 0);
    uint8_t suffix[3] = { 'X', 'Y', 'Z' };
    vsf_pbuf_buffer_write(suffix_blk, suffix, 3, 0);
    if (VSF_STREAM_WRITER.Block.Send(&writer, suffix_blk) == VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[68]: Block.Send succeeded while RX closed\n");
        return 1;
    }

    VSF_STREAM_READER.Open(&reader);

    fsm_rt_t fr2 = VSF_STREAM_WRITER.Flush(&writer);
    if (fr2 != fsm_rt_on_going) {
        fprintf(stderr, "FAIL[68]: retry Flush returned %d, expected fsm_rt_on_going\n", (int)fr2);
        return 1;
    }
    if (VSF_STREAM_WRITER.Block.Send(&writer, suffix_blk) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL[68]: retry Block.Send failed\n");
        return 1;
    }

    uint8_t rx_buf[6];
    int got = 0;
    while (got < 6) {
        int_fast32_t n = VSF_STREAM_READER.Read(&reader, rx_buf + got, (uint_fast16_t)(6 - got));
        if (n <= 0) {
            break;
        }
        got += (int)n;
    }
    if (got != 6 || memcmp(rx_buf, "ABCXYZ", 6) != 0) {
        fprintf(stderr, "FAIL[68]: received %d bytes, expected ABCXYZ\n", got);
        return 1;
    }

    fsm_rt_t fr3 = VSF_STREAM_WRITER.Flush(&writer);
    if (fr3 != fsm_rt_cpl || g_pool.in_use_cnt != 0) {
        fprintf(stderr, "FAIL[68]: final Flush=%d in_use=%d\n", (int)fr3, g_pool.in_use_cnt);
        return 1;
    }

    return 0;
}

static int test_69_pbuf_queue_count_cap(void)
{
    vsf_stream_fifo_t fifo;
    vsf_stream_fifo_cfg_t fcfg = { 0 };
    vsf_stream_fifo_init(&fifo, &fcfg);
    fifo.RX.piMethod->Open(&fifo.RX);

    vsf_pbuf_t *blocks = (vsf_pbuf_t *)calloc(QUEUE_TEST_BLOCKS, sizeof(vsf_pbuf_t));
    uint8_t *payloads = (uint8_t *)calloc(QUEUE_TEST_BLOCKS, 4);
    if (blocks == NULL || payloads == NULL) {
        free(blocks);
        free(payloads);
        fprintf(stderr, "FAIL[69]: calloc failed\n");
        return 1;
    }

    for (uint32_t i = 0; i < QUEUE_TEST_BLOCKS; i++) {
        vsf_pbuf_cfg_t cfg = {
            .buffer_ptr = &payloads[i * 4],
            .u24_block_size = 4,
            .adapter_id = VSF_PBUF_NO_FREE,
        };
        vsf_pbuf_init(&blocks[i], &cfg);
    }

    for (uint32_t i = 0; i < QUEUE_CAP_12BIT; i++) {
        vsf_err_t err = vsf_pbuf_queue_enqueue(&fifo, &blocks[i]);
        if (err != VSF_ERR_NONE) {
            fprintf(stderr, "FAIL[69]: enqueue %u failed (%d)\n", i, (int)err);
            free(blocks);
            free(payloads);
            return 1;
        }
    }

    vsf_stream_status_t st_full = fifo.TX.piMethod->GetStatus(&fifo.TX);
    if (st_full.u14Count != QUEUE_CAP_12BIT || !st_full.IsDataFull || st_full.IsDataDrain) {
        fprintf(stderr, "FAIL[69]: at 4095 count=%u full=%u drain=%u\n",
                (unsigned)st_full.u14Count, (unsigned)st_full.IsDataFull,
                (unsigned)st_full.IsDataDrain);
        free(blocks);
        free(payloads);
        return 1;
    }

    vsf_err_t err_overflow = vsf_pbuf_queue_enqueue(&fifo, &blocks[QUEUE_CAP_12BIT]);
    vsf_stream_status_t st_after = fifo.TX.piMethod->GetStatus(&fifo.TX);
    if (err_overflow == VSF_ERR_NONE || st_after.u14Count != QUEUE_CAP_12BIT ||
        !st_after.IsDataFull || st_after.IsDataDrain) {
        fprintf(stderr, "FAIL[69]: 4096th enqueue err=%d count=%u full=%u drain=%u\n",
                (int)err_overflow, (unsigned)st_after.u14Count,
                (unsigned)st_after.IsDataFull, (unsigned)st_after.IsDataDrain);
        free(blocks);
        free(payloads);
        return 1;
    }

    for (uint32_t i = 0; i < QUEUE_CAP_12BIT; i++) {
        vsf_pbuf_t *got = vsf_pbuf_queue_dequeue(&fifo);
        if (got != &blocks[i]) {
            fprintf(stderr, "FAIL[69]: dequeue mismatch at %u\n", i);
            free(blocks);
            free(payloads);
            return 1;
        }
    }

    if (vsf_pbuf_queue_dequeue(&fifo) != NULL) {
        fprintf(stderr, "FAIL[69]: extra node remained after 4095 dequeues\n");
        free(blocks);
        free(payloads);
        return 1;
    }

    vsf_stream_status_t st_empty = fifo.TX.piMethod->GetStatus(&fifo.TX);
    if (st_empty.u14Count != 0 || st_empty.IsDataFull || !st_empty.IsDataDrain) {
        fprintf(stderr, "FAIL[69]: empty status count=%u full=%u drain=%u\n",
                (unsigned)st_empty.u14Count, (unsigned)st_empty.IsDataFull,
                (unsigned)st_empty.IsDataDrain);
        free(blocks);
        free(payloads);
        return 1;
    }

    free(blocks);
    free(payloads);
    return 0;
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

static int test_randomized_differential(void)
{
    test_pool_reset();

    vsf_stream_fifo_t fifo;
    vsf_stream_fifo_cfg_t fcfg = { 0 };
    vsf_stream_fifo_init(&fifo, &fcfg);

    vsf_stream_reader_t reader;
    vsf_stream_reader_cfg_t rcfg = { .ptRX = &fifo.RX };
    if (VSF_STREAM_READER.Init(&reader, &rcfg) != VSF_ERR_NONE) {
        return 1;
    }

    vsf_stream_writer_t writer;
    vsf_stream_src_cfg_t wcfg = {
        .ptTX = &fifo.TX,
        .tRequestPBUFEvent = {
            .handler_fn = test_pool_alloc_cb,
            .target_ptr = &g_pool,
        },
    };
    if (VSF_STREAM_WRITER.Init(&writer, &wcfg) != VSF_ERR_NONE) {
        return 1;
    }

    uint8_t expected[16384];
    size_t exp_head = 0;
    size_t exp_tail = 0;
    uint32_t rng = 0x17616769u;
    bool is_open = false;

    for (int step = 0; step < 4000; step++) {
        uint32_t op = xorshift32(&rng) % 7;
        if (op == 0) {
            VSF_STREAM_READER.Open(&reader);
            is_open = true;
        } else if (op == 1) {
            VSF_STREAM_READER.Close(&reader);
            is_open = false;
        } else if (op == 2 && exp_tail + 4 < sizeof(expected)) {
            uint_fast16_t len = (uint_fast16_t)((xorshift32(&rng) % 4) + 1);
            uint8_t tmp[4];
            for (uint_fast16_t i = 0; i < len; i++) {
                tmp[i] = (uint8_t)((exp_tail + i) & 0xFFu);
            }
            int_fast32_t w = VSF_STREAM_WRITER.Write(&writer, tmp, len);
            if (w > 0) {
                for (int_fast32_t i = 0; i < w; i++) {
                    expected[exp_tail++] = tmp[i];
                }
            }
        } else if (op == 3 && exp_tail + 1 < sizeof(expected)) {
            uint8_t b = (uint8_t)(exp_tail & 0xFFu);
            if (VSF_STREAM_WRITER.WriteByte(&writer, b)) {
                expected[exp_tail++] = b;
            }
        } else if (op == 4) {
            (void)VSF_STREAM_WRITER.Flush(&writer);
        } else if (op == 5) {
            uint8_t tmp[4];
            uint_fast16_t req = (uint_fast16_t)((xorshift32(&rng) % 4) + 1);
            int_fast32_t r = VSF_STREAM_READER.Read(&reader, tmp, req);
            if (r > 0) {
                if (exp_head + (size_t)r > exp_tail ||
                    memcmp(tmp, &expected[exp_head], (size_t)r) != 0) {
                    fprintf(stderr, "FAIL[diff]: byte mismatch at step %d\n", step);
                    return 1;
                }
                exp_head += (size_t)r;
            }
        } else if (op == 6) {
            uint8_t sentinel = 0xEE;
            bool ok = VSF_STREAM_READER.ReadByte(&reader, &sentinel);
            if (ok) {
                if (exp_head >= exp_tail || sentinel != expected[exp_head]) {
                    fprintf(stderr, "FAIL[diff]: ReadByte mismatch at step %d\n", step);
                    return 1;
                }
                exp_head++;
            } else if (sentinel != 0xEE) {
                fprintf(stderr, "FAIL[diff]: failed ReadByte modified output at step %d\n", step);
                return 1;
            }
        }

        vsf_stream_status_t st = fifo.TX.piMethod->GetStatus(&fifo.TX);
        if ((bool)st.IsOpen != is_open) {
            fprintf(stderr, "FAIL[diff]: IsOpen mismatch at step %d\n", step);
            return 1;
        }
    }

    VSF_STREAM_READER.Open(&reader);
    (void)VSF_STREAM_WRITER.Flush(&writer);
    while (exp_head < exp_tail) {
        uint8_t b = 0;
        if (!VSF_STREAM_READER.ReadByte(&reader, &b) || b != expected[exp_head]) {
            fprintf(stderr, "FAIL[diff]: final drain mismatch at %zu/%zu\n", exp_head, exp_tail);
            return 1;
        }
        exp_head++;
    }

    if (g_pool.in_use_cnt != 0) {
        fprintf(stderr, "FAIL[diff]: pbuf leak detected, in_use=%d\n", g_pool.in_use_cnt);
        return 1;
    }

    return 0;
}

int main(void)
{
    vsf_adapter_register(g_adapters, 1);

    if (test_67_reader_init_and_first_read() != 0) {
        return 1;
    }
    if (test_68_writer_flush_reject_preserves_data() != 0) {
        return 1;
    }
    if (test_69_pbuf_queue_count_cap() != 0) {
        return 1;
    }
    if (test_randomized_differential() != 0) {
        return 1;
    }

    printf("PASS: pbuf_stream_diff (67/68/69 + 4000-step randomized differential)\n");
    return 0;
}
