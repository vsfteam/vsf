/* @cbmc-json {"flags": ["-DVSF_CBMC_USE_PREEMPT=1"], "unwind": 10, "cfg": "core", "mutants": [{"name": "protect_sched", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "find": "#   define VSF_MEM_STREAM_CFG_PROTECT_LEVEL     interrupt", "replace": "#   define VSF_MEM_STREAM_CFG_PROTECT_LEVEL     scheduler"}, {"name": "protect_none", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "find": "#   define VSF_MEM_STREAM_CFG_PROTECT_LEVEL     interrupt", "replace": "#   define VSF_MEM_STREAM_CFG_PROTECT_LEVEL     none"}, {"name": "drop_is_writing_guard", "file": "source/service/simple_stream/mem_stream/vsf_mem_stream.c", "find": "if ((mem_stream->data_size > 0) || mem_stream->is_writing) {", "replace": "if (mem_stream->data_size > 0) {"}]} */
/* Direct-link CBMC proof for real VSF service/simple_stream/mem_stream/vsf_mem_stream.c,
 * service/simple_stream/block_stream/vsf_block_stream.c, and service/fifo/vsf_fifo.c:
 * verifies mem_stream and block_stream read/write/wrap bounds, alignment behavior,
 * get_wbuf/get_rbuf slice safety, byte-for-byte FIFO data preservation, and
 * preemption-window concurrency races in __vsf_mem_stream_read and __vsf_mem_stream_get_wbuf. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_CBMC_PRIO_PREEMPT_IMPL
#include "vsf_cbmc_prio_preempt.h"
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

enum {
    VSF_CBMC_MEM_SIZE = 8,
    VSF_CBMC_BLK_NUM = 3,
    VSF_CBMC_BLK_SIZE = 4,
};

static vsf_mem_stream_t *__g_preempt_ms = NULL;
static bool __g_preempt_mode2 = false;
static bool __g_preempt_copy = false;
static bool __g_preempt_copy_write = false;
static bool __g_preempt_crit = false;
static bool __g_preempt_unprotect = false;
static bool __g_preempt_fired = false;
static uint8_t __g_preempt_rx[VSF_CBMC_MEM_SIZE] = { 0 };
static uint32_t __g_preempt_rx_len = 0u;

static void __vsf_cbmc_isr_read_cb(void *arg)
{
    vsf_mem_stream_t *ms = (vsf_mem_stream_t *)arg;
    bool prev_copy = __g_preempt_copy;
    bool prev_crit = __g_preempt_crit;
    __g_preempt_copy = false;
    __g_preempt_crit = false;
    if (__g_preempt_rx_len <= (uint32_t)(VSF_CBMC_MEM_SIZE - 3u)) {
        uint_fast32_t r = vsf_mem_stream_op.read(&ms->use_as__vsf_stream_t,
                                                 &__g_preempt_rx[__g_preempt_rx_len],
                                                 3u);
        __g_preempt_rx_len += (uint32_t)r;
    }
    __g_preempt_copy = prev_copy;
    __g_preempt_crit = prev_crit;
}

static void __vsf_cbmc_isr_write_cb(void *arg)
{
    vsf_mem_stream_t *ms = (vsf_mem_stream_t *)arg;
    __g_preempt_fired = true;
    __g_preempt_copy_write = false;
    uint8_t extra = 0x5Au;
    __CPROVER_assert(vsf_mem_stream_op.write(&ms->use_as__vsf_stream_t, &extra, 1u) == 1u,
                     "preempting writer commits 1 byte");
}

static void __vsf_cbmc_isr_drain_cb(void *arg)
{
    vsf_mem_stream_t *ms = (vsf_mem_stream_t *)arg;
    __g_preempt_fired = true;
    __g_preempt_unprotect = false;
    vsf_mem_stream_op.read(&ms->use_as__vsf_stream_t, NULL, VSF_CBMC_MEM_SIZE);
}

static inline void __vsf_cbmc_maybe_isr_preempt(bool enabled)
{
    if (enabled && (__g_preempt_ms != NULL)) {
        VSF_CBMC_MAYBE_PREEMPT(VSF_CBMC_PRIO_INT, __vsf_cbmc_isr_read_cb, __g_preempt_ms);
    }
}

static inline void __vsf_cbmc_maybe_unprotect_drain(void)
{
    if (__g_preempt_unprotect && (__g_preempt_ms != NULL) && !__g_preempt_fired) {
        VSF_CBMC_MAYBE_PREEMPT(VSF_CBMC_PRIO_INT, __vsf_cbmc_isr_drain_cb, __g_preempt_ms);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)vsf_cbmc_protect_raise(VSF_CBMC_PRIO_INT);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    vsf_cbmc_protect_restore((vsf_cbmc_prio_t)state);
    return state;
}

static inline vsf_gint_state_t __vsf_cbmc_protect_int_hook(void)
{
    vsf_gint_state_t orig = (vsf_gint_state_t)vsf_cbmc_protect_raise(VSF_CBMC_PRIO_INT);
    __vsf_cbmc_maybe_isr_preempt(__g_preempt_crit);
    return orig;
}

static inline void __vsf_cbmc_unprotect_int_hook(vsf_gint_state_t state)
{
    vsf_cbmc_protect_restore((vsf_cbmc_prio_t)state);
    __vsf_cbmc_maybe_unprotect_drain();
}

static inline vsf_cbmc_prio_t __vsf_cbmc_protect_sched_hook(void)
{
    vsf_cbmc_prio_t orig = vsf_cbmc_protect_raise(VSF_CBMC_PRIO_SCHED);
    __vsf_cbmc_maybe_isr_preempt(__g_preempt_crit);
    return orig;
}

static inline void __vsf_cbmc_unprotect_sched_hook(vsf_cbmc_prio_t state)
{
    vsf_cbmc_protect_restore(state);
    __vsf_cbmc_maybe_unprotect_drain();
}

static inline vsf_cbmc_prio_t __vsf_cbmc_protect_none_hook(void)
{
    __vsf_cbmc_maybe_isr_preempt(__g_preempt_crit);
    return vsf_cbmc_prio_cur();
}

static inline void __vsf_cbmc_unprotect_none_hook(vsf_cbmc_prio_t state)
{
    (void)state;
    __vsf_cbmc_maybe_unprotect_drain();
}

static void *__vsf_cbmc_memcpy_preempt(void *dst, const void *src, size_t n)
{
    __vsf_cbmc_maybe_isr_preempt(__g_preempt_copy);
    if (__g_preempt_copy_write && (__g_preempt_ms != NULL) && !__g_preempt_fired) {
        VSF_CBMC_MAYBE_PREEMPT(VSF_CBMC_PRIO_INT, __vsf_cbmc_isr_write_cb, __g_preempt_ms);
    }
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0u; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

#include "service/fifo/vsf_fifo.c"

#undef vsf_protect_interrupt
#undef vsf_unprotect_interrupt
#define vsf_protect_interrupt()          __vsf_cbmc_protect_int_hook()
#define vsf_unprotect_interrupt(__state) __vsf_cbmc_unprotect_int_hook(__state)
#define vsf_protect_scheduler()          __vsf_cbmc_protect_sched_hook()
#define vsf_unprotect_scheduler(__state) __vsf_cbmc_unprotect_sched_hook(__state)
#undef vsf_protect_none
#undef vsf_unprotect_none
#define vsf_protect_none()               __vsf_cbmc_protect_none_hook()
#define vsf_unprotect_none(__state)      __vsf_cbmc_unprotect_none_hook(__state)
#define memcpy(__dst, __src, __n)                                              \
    (__g_preempt_mode2 ? __vsf_cbmc_memcpy_preempt((__dst), (__src), (__n))    \
                       : memcpy((__dst), (__src), (__n)))
#include "service/simple_stream/mem_stream/vsf_mem_stream.c"
#undef memcpy
#undef vsf_protect_none
#undef vsf_unprotect_none
#define vsf_protect_none()               (0)
#define vsf_unprotect_none(__state)      VSF_UNUSED_PARAM(__state)
#undef vsf_protect_scheduler
#undef vsf_unprotect_scheduler
#undef vsf_protect_interrupt
#undef vsf_unprotect_interrupt
#define vsf_protect_interrupt()          vsf_disable_interrupt()
#define vsf_unprotect_interrupt(__state) vsf_set_interrupt(__state)

#include "service/simple_stream/block_stream/vsf_block_stream.c"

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

static void __vsf_cbmc_verify_mem_stream_preempt(void)
{
    vsf_cbmc_prio_init(VSF_CBMC_PRIO_IDLE);
    uint8_t storage[VSF_CBMC_MEM_SIZE] = { 0 };
    vsf_mem_stream_t ms = { 0 };
    ms.use_as__vsf_stream_t.op = &vsf_mem_stream_op;
    ms.use_as__vsf_mem_t.buffer = storage;
    ms.use_as__vsf_mem_t.size = VSF_CBMC_MEM_SIZE;
    ms.align = 1u;
    __g_preempt_mode2 = true;
    __g_preempt_ms = &ms;
    __g_preempt_copy_write = false;
    __g_preempt_unprotect = false;
    __g_preempt_fired = false;
    __g_preempt_rx_len = 0u;

    vsf_mem_stream_op.init(&ms.use_as__vsf_stream_t);

    uint8_t init_seq[2] = { 0x10u, 0x11u };
    uint8_t wr_seq[3] = { 0x20u, 0x21u, 0x22u };

    __CPROVER_assert(vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, init_seq, 2u) == 2u,
                     "pre-fill write succeeds");

    /* Producer write() preemptible by ISR read() during memcpy; read() must respect
     * is_writing and protect(interrupt) must block ISR inside critical sections. */
    __g_preempt_copy = true;
    __g_preempt_crit = false;
    uint_fast32_t w = vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, wr_seq, 3u);
    __CPROVER_assert(w == 3u, "preempted write writes requested bytes");

    __g_preempt_copy = false;
    __g_preempt_crit = true;
    uint8_t low_dst[2] = { 0 };
    uint_fast32_t r_low = vsf_mem_stream_op.read(&ms.use_as__vsf_stream_t, low_dst, 2u);
    __g_preempt_crit = false;
    __g_preempt_ms = NULL;

    vsf_cbmc_prio_assert_idle();
    __CPROVER_assert(ms.data_size <= VSF_CBMC_MEM_SIZE, "data_size never underflows or overflows");
    if (ms.data_size > VSF_CBMC_MEM_SIZE) {
        return;
    }
    __CPROVER_assert(((ms.rpos + ms.data_size) % VSF_CBMC_MEM_SIZE) == ms.wpos,
                     "ring invariant (rpos + data_size) % size == wpos preserved");

    if (__g_preempt_rx_len == 2u) {
        __CPROVER_assert(__g_preempt_rx[0] == 0x10u && __g_preempt_rx[1] == 0x11u,
                         "isr read preserves init FIFO bytes");
        __CPROVER_assert(r_low == 2u && low_dst[0] == 0x20u && low_dst[1] == 0x21u,
                         "low read preserves wr FIFO bytes after isr drain");
        __CPROVER_assert(ms.data_size == 1u, "1 byte remains after isr + low read");
    } else {
        __CPROVER_assert(__g_preempt_rx_len == 0u, "isr either drained 2 init bytes or 0");
        __CPROVER_assert(r_low == 2u && low_dst[0] == 0x10u && low_dst[1] == 0x11u,
                         "low read preserves init FIFO bytes");
        __CPROVER_assert(ms.data_size == 3u, "3 wr bytes remain after low read");
    }

    /* Verify arbitrary numeric EDA priority & monotonic lattice discipline. */
    vsf_cbmc_prio_snapshot_t entry = vsf_cbmc_prio_snapshot();
    vsf_cbmc_prio_t eda_saved = vsf_cbmc_eda_enter((vsf_cbmc_prio_t)4u);
    VSF_CBMC_MAYBE_PREEMPT((vsf_cbmc_prio_t)3u, __vsf_cbmc_isr_read_cb, &ms);
    vsf_cbmc_eda_leave(eda_saved);
    vsf_cbmc_prio_assert_balanced(entry);
    __g_preempt_mode2 = false;
}

static void __vsf_cbmc_verify_race_read_vs_write(void)
{
    vsf_cbmc_prio_init(VSF_CBMC_PRIO_IDLE);
    uint8_t storage[VSF_CBMC_MEM_SIZE] = { 0 };
    vsf_mem_stream_t ms = { 0 };
    ms.use_as__vsf_stream_t.op = &vsf_mem_stream_op;
    ms.use_as__vsf_mem_t.buffer = storage;
    ms.use_as__vsf_mem_t.size = VSF_CBMC_MEM_SIZE;
    ms.align = 1u;
    vsf_mem_stream_op.init(&ms.use_as__vsf_stream_t);

    __g_preempt_mode2 = true;
    __g_preempt_ms = &ms;
    __g_preempt_copy = false;
    __g_preempt_copy_write = false;
    __g_preempt_crit = false;
    __g_preempt_unprotect = false;
    __g_preempt_fired = false;

    const uint8_t init_len = 2u;
    uint8_t init_buf[2] = { 0x11u, 0x22u };
    __CPROVER_assert(vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, init_buf, init_len) == init_len,
                     "race1 init write");

    __g_preempt_copy_write = true;

    uint8_t out[4] = { 0 };
    uint_fast32_t r = vsf_mem_stream_op.read(&ms.use_as__vsf_stream_t, out, 4u);
    __g_preempt_copy_write = false;
    __g_preempt_ms = NULL;
    __g_preempt_mode2 = false;

    vsf_cbmc_prio_assert_idle();
    __CPROVER_assert(r == init_len, "race1 read returns initial data_len");
    for (uint8_t i = 0u; i < init_len; i++) {
        __CPROVER_assert(out[i] == init_buf[i], "race1 initial bytes intact");
    }
    if (__g_preempt_fired) {
        __CPROVER_assert(vsf_mem_stream_op.get_data_length(&ms.use_as__vsf_stream_t) == 1u,
                         "race1 concurrently written byte remains");
        __CPROVER_assert(ms.rpos == init_len && ms.wpos == (uint32_t)(init_len + 1u),
                         "race1 rpos and wpos preserved");
        uint8_t tail = 0u;
        __CPROVER_assert(vsf_mem_stream_op.read(&ms.use_as__vsf_stream_t, &tail, 1u) == 1u,
                         "race1 tail byte readable");
        __CPROVER_assert(tail == 0x5Au, "race1 concurrently written byte value intact");
        __CPROVER_assert(ms.rpos == 0u && ms.wpos == 0u, "race1 empty after draining tail");
    } else {
        __CPROVER_assert(vsf_mem_stream_op.get_data_length(&ms.use_as__vsf_stream_t) == 0u,
                         "race1 empty when not preempted");
        __CPROVER_assert(ms.rpos == 0u && ms.wpos == 0u, "race1 empty reset when not preempted");
    }
#ifdef VSF_CBMC_COVER
    __CPROVER_cover(__g_preempt_fired);
#endif
}

static void __vsf_cbmc_verify_race_get_wbuf_vs_drain(void)
{
    vsf_cbmc_prio_init(VSF_CBMC_PRIO_IDLE);
    uint8_t storage[VSF_CBMC_MEM_SIZE] = { 0 };
    vsf_mem_stream_t ms = { 0 };
    ms.use_as__vsf_stream_t.op = &vsf_mem_stream_op;
    ms.use_as__vsf_mem_t.buffer = storage;
    ms.use_as__vsf_mem_t.size = VSF_CBMC_MEM_SIZE;
    ms.align = 1u;
    vsf_mem_stream_op.init(&ms.use_as__vsf_stream_t);

    __g_preempt_mode2 = true;
    __g_preempt_ms = &ms;
    __g_preempt_copy = false;
    __g_preempt_copy_write = false;
    __g_preempt_crit = false;
    __g_preempt_unprotect = false;
    __g_preempt_fired = false;

    const uint8_t init_len = 2u;
    uint8_t init_buf[2] = { 0xA1u, 0xA2u };
    __CPROVER_assert(vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, init_buf, init_len) == init_len,
                     "race2 init write");

    __g_preempt_unprotect = true;

    uint8_t *wptr = NULL;
    uint_fast32_t wlen = vsf_mem_stream_op.get_wbuf(&ms.use_as__vsf_stream_t, &wptr);
    __g_preempt_unprotect = false;
    __g_preempt_ms = NULL;
    __g_preempt_mode2 = false;

    vsf_cbmc_prio_assert_idle();
    __CPROVER_assert(ms.is_writing, "race2 is_writing active");
    if (__g_preempt_fired) {
        __CPROVER_assert(ms.data_size == 0u, "race2 stream drained by preempting reader");
    }
    __CPROVER_assert(wptr == &storage[ms.wpos], "race2 wptr matches current wpos");
    __CPROVER_assert(wlen == (uint_fast32_t)(VSF_CBMC_MEM_SIZE - ms.wpos),
                     "race2 wlen matches contiguous space from wpos");

    *wptr = 0x7Au;
    __CPROVER_assert(vsf_mem_stream_op.write(&ms.use_as__vsf_stream_t, NULL, 1u) == 1u,
                     "race2 zero-copy commit");
    uint8_t ch = 0u;
    __CPROVER_assert(vsf_mem_stream_op.read(&ms.use_as__vsf_stream_t, &ch, 1u) == 1u,
                     "race2 read committed byte");
    if (__g_preempt_fired) {
        __CPROVER_assert(ch == 0x7Au, "race2 committed byte intact after drain");
    } else {
        __CPROVER_assert(ch == 0xA1u, "race2 initial byte intact when not drained");
    }
#ifdef VSF_CBMC_COVER
    __CPROVER_cover(__g_preempt_fired);
#endif
}

int main(void)
{
    vsf_cbmc_prio_init(VSF_CBMC_PRIO_IDLE);
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 5u);
    if (mode == 0u) {
        __vsf_cbmc_verify_mem_stream();
    } else if (mode == 1u) {
        __vsf_cbmc_verify_block_stream();
    } else if (mode == 2u) {
        __vsf_cbmc_verify_mem_stream_preempt();
    } else if (mode == 3u) {
        __vsf_cbmc_verify_race_read_vs_write();
    } else {
        __vsf_cbmc_verify_race_get_wbuf_vs_drain();
    }
    vsf_cbmc_prio_assert_idle();
    return 0;
}
