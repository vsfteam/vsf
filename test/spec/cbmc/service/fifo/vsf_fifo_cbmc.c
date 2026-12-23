/* @cbmc cfg=core_ext unwind=5 lower_plooc=true extra_args=-DVSF_CBMC_USE_FIFO_ASSERT_HOOK=1 sources=source/service/fifo/vsf_fifo.c */
/* Direct-link CBMC proof for real VSF service/fifo/vsf_fifo.{c,h}:
 * verifies vsf_fifo_init (including depth==0 & index-width bounds),
 * vsf_fifo_push/pop (copy & zero-copy NULL item), get_head/get_tail/get_number,
 * >4B aligned items (alignof == 8 and alignof == 16) with properly aligned __mem,
 * zero trailing corruption, and ring wrap-around against shadow buffers. */

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_FIFO_CLASS_INHERIT__
#include "service/fifo/vsf_fifo.h"

enum {
    VSF_CBMC_FIFO_DEPTH = 2u,
    VSF_CBMC_FIFO_STEPS = 4u,
};

typedef struct vsf_cbmc_item_t {
    uint16_t seq;
    uint16_t tag;
} vsf_cbmc_item_t;

typedef struct vsf_cbmc_item8_t {
    uint64_t tag;
    uint32_t seq;
    uint32_t pad;
} vsf_cbmc_item8_t;

typedef struct vsf_cbmc_item16_t {
    _Alignas(16) uint64_t lo;
    uint64_t hi;
} vsf_cbmc_item16_t;

dcl_vsf_fifo(cbmc_item) def_vsf_fifo(cbmc_item, vsf_cbmc_item_t, VSF_CBMC_FIFO_DEPTH)
dcl_vsf_fifo(cbmc_item8) def_vsf_fifo(cbmc_item8, vsf_cbmc_item8_t, 2u)
dcl_vsf_fifo(cbmc_item16) def_vsf_fifo(cbmc_item16, vsf_cbmc_item16_t, 2u)

static bool g_expect_assert = false;
static uint32_t g_assert_failures = 0u;

bool vsf_cbmc_fifo_allow_assert(void)
{
    if (g_expect_assert) {
        g_assert_failures++;
        return true;
    }
    return false;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void verify_small_fifo(void)
{
    vsf_fifo(cbmc_item) fifo = { 0 };
    VSF_FIFO_INIT(&fifo);

    __CPROVER_assert(VSF_FIFO_GET_NUMBER(&fifo) == 0u, "fifo starts empty");
    __CPROVER_assert(VSF_FIFO_GET_TAIL(&fifo) == (uintptr_t)NULL, "empty fifo get_tail returns NULL");
    __CPROVER_assert(VSF_FIFO_GET_HEAD(&fifo) != (uintptr_t)NULL, "empty fifo get_head returns slot");

    vsf_cbmc_item_t shadow[VSF_CBMC_FIFO_DEPTH] = { 0 };
    uint32_t sh_head = 0u;
    uint32_t sh_tail = 0u;
    uint32_t sh_cnt = 0u;

    for (uint32_t step = 0u; step < VSF_CBMC_FIFO_STEPS; step++) {
        uint8_t op = __nondet_u8();
        __CPROVER_assume(op < 4u);

        if (op == 0u || op == 1u) {
            vsf_cbmc_item_t in = {
                .seq = (uint16_t)(step + 1u),
                .tag = (uint16_t)(0xA0u + step),
            };
            bool ok = false;
            if (op == 0u) {
                ok = VSF_FIFO_PUSH(&fifo, &in);
            } else {
                vsf_cbmc_item_t *slot = (vsf_cbmc_item_t *)VSF_FIFO_GET_HEAD(&fifo);
                if (slot != NULL) {
                    *slot = in;
                }
                ok = VSF_FIFO_PUSH(&fifo, NULL);
            }

            if (sh_cnt < VSF_CBMC_FIFO_DEPTH) {
                __CPROVER_assert(ok, "push succeeds when fifo not full");
                shadow[sh_head] = in;
                sh_head = (sh_head + 1u >= VSF_CBMC_FIFO_DEPTH) ? 0u : (sh_head + 1u);
                sh_cnt++;
            } else {
                __CPROVER_assert(!ok, "push fails when fifo full");
                __CPROVER_assert(VSF_FIFO_GET_HEAD(&fifo) == (uintptr_t)NULL, "full fifo get_head returns NULL");
            }
        } else {
            vsf_cbmc_item_t out = { 0 };
            bool ok = false;
            if (op == 2u) {
                ok = VSF_FIFO_POP(&fifo, &out);
            } else {
                vsf_cbmc_item_t *slot = (vsf_cbmc_item_t *)VSF_FIFO_GET_TAIL(&fifo);
                if (slot != NULL) {
                    out = *slot;
                }
                ok = VSF_FIFO_POP(&fifo, NULL);
            }

            if (sh_cnt > 0u) {
                __CPROVER_assert(ok, "pop succeeds when fifo non-empty");
                __CPROVER_assert(out.seq == shadow[sh_tail].seq && out.tag == shadow[sh_tail].tag,
                                 "pop returns items in strict FIFO order");
                sh_tail = (sh_tail + 1u >= VSF_CBMC_FIFO_DEPTH) ? 0u : (sh_tail + 1u);
                sh_cnt--;
            } else {
                __CPROVER_assert(!ok, "pop fails when fifo empty");
                __CPROVER_assert(VSF_FIFO_GET_TAIL(&fifo) == (uintptr_t)NULL, "empty fifo get_tail returns NULL");
            }
        }

        __CPROVER_assert(VSF_FIFO_GET_NUMBER(&fifo) == sh_cnt, "fifo number matches shadow count");
    }
}

static void verify_aligned8_fifo(void)
{
    struct {
        vsf_fifo(cbmc_item8) fifo;
        uint64_t guard;
    } box = { .guard = 0xDEADBEEFCAFEBABEULL };

    VSF_FIFO_INIT(&box.fifo);

    uintptr_t mem_base = (uintptr_t)&box.fifo.__mem[0];
    __CPROVER_assert((mem_base % alignof(vsf_cbmc_item8_t)) == 0u,
                     "8B-aligned __mem base must be 8B-aligned");
    __CPROVER_assert(mem_base != ((uintptr_t)&box.fifo + sizeof(vsf_fifo_t)),
                     "8B-aligned __mem must have padding after vsf_fifo_t");

    uintptr_t h0 = VSF_FIFO_GET_HEAD(&box.fifo);
    __CPROVER_assert(h0 == (uintptr_t)&box.fifo.__mem[0], "get_head returns aligned __mem[0]");
    __CPROVER_assert((h0 % alignof(vsf_cbmc_item8_t)) == 0u, "get_head pointer 8B-aligned");

    vsf_cbmc_item8_t a = { .tag = 0x1122334455667700ULL, .seq = 1u, .pad = 0xA5A50000u };
    __CPROVER_assert(VSF_FIFO_PUSH(&box.fifo, &a), "push 8B item 0 succeeds");
    __CPROVER_assert(box.fifo.__mem[0].tag == a.tag && box.fifo.__mem[0].seq == a.seq,
                     "copy push writes into aligned __mem[0]");
    __CPROVER_assert(box.guard == 0xDEADBEEFCAFEBABEULL, "push does not corrupt trailing guard");

    vsf_cbmc_item8_t *h1 = (vsf_cbmc_item8_t *)VSF_FIFO_GET_HEAD(&box.fifo);
    __CPROVER_assert(h1 == &box.fifo.__mem[1], "get_head 1 returns aligned __mem[1]");
    h1->tag = 0xCAFEBABE12345678ULL;
    h1->seq = 7u;
    h1->pad = 0x77u;
    __CPROVER_assert(VSF_FIFO_PUSH(&box.fifo, NULL), "zero-copy push 1 succeeds");
    __CPROVER_assert(!VSF_FIFO_PUSH(&box.fifo, &a), "full 8B fifo rejects push");

    vsf_cbmc_item8_t out = { 0 };
    __CPROVER_assert(VSF_FIFO_POP(&box.fifo, &out), "pop 8B item 0 succeeds");
    __CPROVER_assert(out.tag == a.tag && out.seq == a.seq, "pop returns 8B item 0");

    vsf_cbmc_item8_t *tslot = (vsf_cbmc_item8_t *)VSF_FIFO_GET_TAIL(&box.fifo);
    __CPROVER_assert(tslot == &box.fifo.__mem[1], "get_tail returns aligned __mem[1]");
    __CPROVER_assert(tslot->tag == 0xCAFEBABE12345678ULL && tslot->seq == 7u,
                     "zero-copy item 1 intact");
    __CPROVER_assert(VSF_FIFO_POP(&box.fifo, NULL), "zero-copy pop 1 succeeds");
    __CPROVER_assert(box.guard == 0xDEADBEEFCAFEBABEULL, "guard intact after wrap operations");
}

static void verify_aligned16_fifo(void)
{
    struct {
        vsf_fifo(cbmc_item16) fifo;
        uint64_t guard;
    } box = { .guard = 0x0123456789ABCDEFULL };

    VSF_FIFO_INIT(&box.fifo);

    uintptr_t h0 = VSF_FIFO_GET_HEAD(&box.fifo);
    __CPROVER_assert(h0 == (uintptr_t)&box.fifo.__mem[0], "16B get_head returns __mem[0]");
    __CPROVER_assert((h0 % alignof(vsf_cbmc_item16_t)) == 0u, "16B get_head pointer 16B-aligned");

    vsf_cbmc_item16_t in0 = { .lo = 0xAAAA111122223333ULL, .hi = 0xBBBB444455556666ULL };
    __CPROVER_assert(VSF_FIFO_PUSH(&box.fifo, &in0), "16B push 0 succeeds");
    __CPROVER_assert(box.fifo.__mem[0].lo == in0.lo && box.fifo.__mem[0].hi == in0.hi,
                     "16B copy push populates aligned __mem[0]");

    vsf_cbmc_item16_t out = { 0 };
    __CPROVER_assert(VSF_FIFO_POP(&box.fifo, &out), "16B pop 0 succeeds");
    __CPROVER_assert(out.lo == in0.lo && out.hi == in0.hi, "16B pop 0 matches");
    __CPROVER_assert(box.guard == 0x0123456789ABCDEFULL, "16B pop leaves guard intact");
}

static void verify_depth_bounds(void)
{
    vsf_fifo(cbmc_item) raw = { 0 };

    __CPROVER_assert(sizeof(vsf_fifo_fast_index_t) >= sizeof(vsf_fifo_index_t),
                     "fast index type at least as wide as index type");

    g_expect_assert = true;

    g_assert_failures = 0u;
    vsf_fifo_init((vsf_fifo_t *)&raw, 0u);
    __CPROVER_assert(g_assert_failures > 0u, "vsf_fifo_init rejects depth == 0");

    g_assert_failures = 0u;
    vsf_fifo_init((vsf_fifo_t *)&raw, 256u);
    __CPROVER_assert(g_assert_failures > 0u, "vsf_fifo_init rejects depth > vsf_fifo_index_t max");

    g_expect_assert = false;

    vsf_fifo_init((vsf_fifo_t *)&raw, 1u);
    __CPROVER_assert(vsf_fifo_get_number((vsf_fifo_t *)&raw) == 0u, "depth 1 valid");

    vsf_fifo_init((vsf_fifo_t *)&raw, 255u);
    __CPROVER_assert(vsf_fifo_get_number((vsf_fifo_t *)&raw) == 0u, "depth 255 valid");
}

int main(void)
{
    uint8_t mode = __nondet_u8();
    __CPROVER_assume(mode < 4u);

    if (mode == 0u) {
        verify_small_fifo();
    } else if (mode == 1u) {
        verify_aligned8_fifo();
    } else if (mode == 2u) {
        verify_aligned16_fifo();
    } else {
        verify_depth_bounds();
    }
    return 0;
}
