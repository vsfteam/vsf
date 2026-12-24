/* @cbmc cfg=core unwind=8 sources=source/utilities/template/vsf_queue.c,source/service/simple_stream/fifo_stream/vsf_fifo_stream.c */
/* Direct-link CBMC proof for real VSF utilities/template/vsf_queue.c (vsf_rng_buf)
 * and service/simple_stream/fifo_stream/vsf_fifo_stream.c (vsf_byte_fifo). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_QUEUE_CLASS_INHERIT__
#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"
#include "utilities/template/vsf_queue.h"
#include "service/simple_stream/vsf_simple_stream.h"

enum {
    VSF_CBMC_RING_CAP = 4,
    VSF_CBMC_BFIFO_SIZE = 5,
    VSF_CBMC_BFIFO_USABLE = VSF_CBMC_BFIFO_SIZE - 1,
    VSF_CBMC_STEPS = 6,
};

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_rng_buf(void)
{
    vsf_rng_buf_t rb;
    uint8_t storage[VSF_CBMC_RING_CAP] = { 0 };
    uint8_t shadow[VSF_CBMC_RING_CAP] = { 0 };
    uint8_t sh_head = 0u;
    uint8_t sh_tail = 0u;
    uint8_t sh_len = 0u;
    bool hit_full = false;
    bool hit_empty = false;
    bool hit_wrap = false;

    __vsf_rng_buf_init_ex(&rb, VSF_CBMC_RING_CAP, false);
    __CPROVER_assert(__vsf_rng_buf_item_count(&rb) == 0u, "rng_buf starts empty");

    for (unsigned step = 0u; step < VSF_CBMC_STEPS; step++) {
        uint8_t op = __nondet_u8();
        __CPROVER_assume(op < 5u);

        if (op == 0u) {
            uint8_t val = __nondet_u8();
            int32_t idx = __vsf_rng_buf_send_one(&rb);
            if (sh_len == VSF_CBMC_RING_CAP) {
                __CPROVER_assert(idx == -1, "send_one rejects when full");
                hit_full = true;
            } else {
                __CPROVER_assert(idx >= 0 && idx < VSF_CBMC_RING_CAP, "send_one index in bounds");
                storage[idx] = val;
                shadow[sh_tail] = val;
                sh_tail = (uint8_t)((sh_tail + 1u) % VSF_CBMC_RING_CAP);
                sh_len++;
                if (sh_tail == 0u) {
                    hit_wrap = true;
                }
            }
        } else if (op == 1u) {
            int32_t idx = __vsf_rng_buf_get_one(&rb);
            if (sh_len == 0u) {
                __CPROVER_assert(idx == -1, "get_one rejects when empty");
                hit_empty = true;
            } else {
                __CPROVER_assert(idx >= 0 && idx < VSF_CBMC_RING_CAP, "get_one index in bounds");
                __CPROVER_assert(storage[idx] == shadow[sh_head], "get_one preserves FIFO order");
                sh_head = (uint8_t)((sh_head + 1u) % VSF_CBMC_RING_CAP);
                sh_len--;
            }
        } else if (op == 2u) {
            uint16_t req = __nondet_u8();
            __CPROVER_assume(req >= 1u && req <= VSF_CBMC_RING_CAP);
            int32_t idx = __vsf_rng_buf_send_multiple(&rb, &req);
            if (sh_len == VSF_CBMC_RING_CAP) {
                __CPROVER_assert(idx == -1, "send_multiple rejects when full");
            } else {
                __CPROVER_assert(idx >= 0 && idx < VSF_CBMC_RING_CAP, "send_multiple start index in bounds");
                __CPROVER_assert(req >= 1u && (uint32_t)idx + req <= VSF_CBMC_RING_CAP,
                                 "send_multiple slice stays within buffer end");
                __CPROVER_assert(sh_len + req <= VSF_CBMC_RING_CAP, "send_multiple does not exceed capacity");
                for (uint16_t k = 0u; k < req; k++) {
                    uint8_t v = (uint8_t)(step * 16u + k);
                    storage[(uint32_t)idx + k] = v;
                    shadow[sh_tail] = v;
                    sh_tail = (uint8_t)((sh_tail + 1u) % VSF_CBMC_RING_CAP);
                    sh_len++;
                }
            }
        } else if (op == 3u) {
            uint16_t req = __nondet_u8();
            __CPROVER_assume(req >= 1u && req <= VSF_CBMC_RING_CAP);
            int32_t idx = __vsf_rng_buf_get_multiple(&rb, &req);
            if (sh_len == 0u) {
                __CPROVER_assert(idx == -1, "get_multiple rejects when empty");
            } else {
                __CPROVER_assert(idx >= 0 && idx < VSF_CBMC_RING_CAP, "get_multiple start index in bounds");
                __CPROVER_assert(req >= 1u && (uint32_t)idx + req <= VSF_CBMC_RING_CAP,
                                 "get_multiple slice stays within buffer end");
                __CPROVER_assert(req <= sh_len, "get_multiple does not exceed item count");
                for (uint16_t k = 0u; k < req; k++) {
                    __CPROVER_assert(storage[(uint32_t)idx + k] == shadow[sh_head],
                                     "get_multiple preserves FIFO order");
                    sh_head = (uint8_t)((sh_head + 1u) % VSF_CBMC_RING_CAP);
                    sh_len--;
                }
            }
        } else {
            if (sh_len > 0u) {
                __vsf_rng_buf_reset_peek(&rb);
                __CPROVER_assert(__vsf_rng_buf_item_count_peekable(&rb) == sh_len,
                                 "peekable count matches length after reset_peek");
                int32_t pidx = __vsf_rng_buf_peek_one(&rb);
                __CPROVER_assert(pidx >= 0 && pidx < VSF_CBMC_RING_CAP, "peek_one index in bounds");
                __CPROVER_assert(storage[pidx] == shadow[sh_head], "peek_one sees head item");
                __CPROVER_assert(__vsf_rng_buf_item_count_peekable(&rb) == (uint_fast16_t)(sh_len - 1u),
                                 "peekable count decrements by 1");
                if ((step & 1u) != 0u) {
                    __vsf_rng_buf_get_all_peeked(&rb);
                    sh_head = (uint8_t)((sh_head + 1u) % VSF_CBMC_RING_CAP);
                    sh_len--;
                } else {
                    __vsf_rng_buf_reset_peek(&rb);
                }
            }
        }

        __CPROVER_assert(__vsf_rng_buf_item_count(&rb) == sh_len, "rng_buf count matches shadow length");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_full);
    __CPROVER_cover(hit_empty);
    __CPROVER_cover(hit_wrap);
#endif
}

static void __verify_byte_fifo(void)
{
    uint8_t buf[VSF_CBMC_BFIFO_SIZE] = { 0 };
    vsf_byte_fifo_t bfifo = {
        .buffer = buf,
        .size = VSF_CBMC_BFIFO_SIZE,
    };
    uint8_t shadow[VSF_CBMC_BFIFO_USABLE] = { 0 };
    uint32_t sh_r = 0u;
    uint32_t sh_w = 0u;
    uint32_t sh_len = 0u;
    bool hit_bfifo_full = false;
    bool hit_bfifo_peek = false;
    bool hit_bfifo_wrap = false;

    __CPROVER_assert(vsf_byte_fifo_init(&bfifo) == VSF_ERR_NONE, "byte_fifo init succeeds");
    __CPROVER_assert(vsf_byte_fifo_get_data_length(&bfifo) == 0u, "byte_fifo starts empty");
    __CPROVER_assert(vsf_byte_fifo_get_avail_length(&bfifo) == VSF_CBMC_BFIFO_USABLE, "byte_fifo starts usable");

    for (unsigned step = 0u; step < VSF_CBMC_STEPS; step++) {
        uint8_t op = __nondet_u8();
        __CPROVER_assume(op < 3u);

        if (op == 0u) {
            uint8_t req = __nondet_u8();
            __CPROVER_assume(req >= 1u && req <= VSF_CBMC_BFIFO_USABLE);
            uint8_t src[VSF_CBMC_BFIFO_USABLE];
            for (uint32_t i = 0u; i < req; i++) {
                src[i] = (uint8_t)(step * 19u + i + 7u);
            }
            uint32_t expect = VSF_CBMC_BFIFO_USABLE - sh_len;
            if (req < expect) {
                expect = req;
            }
            uint32_t prev_head = bfifo.head;
            uint_fast32_t w = vsf_byte_fifo_write(&bfifo, src, req);
            __CPROVER_assert(w == expect, "byte_fifo write clamps to usable space");
            if (sh_len == VSF_CBMC_BFIFO_USABLE) {
                hit_bfifo_full = true;
            }
            if (w > 0u && prev_head + w > VSF_CBMC_BFIFO_SIZE) {
                hit_bfifo_wrap = true;
            }
            for (uint32_t i = 0u; i < w; i++) {
                shadow[sh_w] = src[i];
                sh_w = (sh_w + 1u) % VSF_CBMC_BFIFO_USABLE;
            }
            sh_len += w;
        } else if (op == 1u) {
            uint8_t req = __nondet_u8();
            __CPROVER_assume(req >= 1u && req <= VSF_CBMC_BFIFO_USABLE);
            uint8_t dst[VSF_CBMC_BFIFO_USABLE] = { 0 };
            uint32_t expect = (req < sh_len) ? req : sh_len;
            uint_fast32_t r = vsf_byte_fifo_read(&bfifo, dst, req);
            __CPROVER_assert(r == expect, "byte_fifo read clamps to data_length");
            for (uint32_t i = 0u; i < r; i++) {
                __CPROVER_assert(dst[i] == shadow[sh_r], "byte_fifo read preserves FIFO order");
                sh_r = (sh_r + 1u) % VSF_CBMC_BFIFO_USABLE;
            }
            sh_len -= r;
        } else {
            uint8_t dst[VSF_CBMC_BFIFO_USABLE] = { 0 };
            uint_fast32_t p = vsf_byte_fifo_peek(&bfifo, dst, sh_len);
            __CPROVER_assert(p == sh_len, "byte_fifo peek sees exact data_length without consuming");
            for (uint32_t i = 0u; i < p; i++) {
                __CPROVER_assert(dst[i] == shadow[(sh_r + i) % VSF_CBMC_BFIFO_USABLE],
                                 "byte_fifo peek matches shadow bytes");
            }
            if (p > 0u) {
                hit_bfifo_peek = true;
            }
        }

        __CPROVER_assert(vsf_byte_fifo_get_data_length(&bfifo) == sh_len, "byte_fifo data_length matches shadow");
        __CPROVER_assert(vsf_byte_fifo_get_avail_length(&bfifo) == VSF_CBMC_BFIFO_USABLE - sh_len,
                         "byte_fifo avail_length matches shadow");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_bfifo_full);
    __CPROVER_cover(hit_bfifo_peek);
    __CPROVER_cover(hit_bfifo_wrap);
#endif
}

int main(void)
{
    __verify_rng_buf();
    __verify_byte_fifo();
    return 0;
}
