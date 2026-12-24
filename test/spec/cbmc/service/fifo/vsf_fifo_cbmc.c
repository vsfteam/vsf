/* @cbmc cfg=core_ext unwind=8 lower_plooc=true sources=source/service/fifo/vsf_fifo.c */
/* Direct-link CBMC proof for real VSF service/fifo/vsf_fifo.c:
 * verifies vsf_fifo_init, vsf_fifo_push (copy & zero-copy NULL item),
 * vsf_fifo_pop (copy & zero-copy NULL item), vsf_fifo_get_head,
 * vsf_fifo_get_tail, vsf_fifo_get_number, full/empty boundaries,
 * and ring wrap-around against a shadow ring buffer. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_FIFO_CLASS_INHERIT__
#include "service/fifo/vsf_fifo.h"

enum {
    VSF_CBMC_FIFO_DEPTH = 3u,
    VSF_CBMC_FIFO_STEPS = 6u,
};

typedef struct vsf_cbmc_item_t {
    uint16_t seq;
    uint16_t tag;
} vsf_cbmc_item_t;

dcl_vsf_fifo(cbmc_item) def_vsf_fifo(cbmc_item, vsf_cbmc_item_t, VSF_CBMC_FIFO_DEPTH)

    static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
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

    bool hit_full = false;
    bool hit_empty_pop = false;
    bool hit_wrap_head = false;
    bool hit_wrap_tail = false;
    bool hit_zero_copy_push = false;
    bool hit_zero_copy_pop = false;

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
                    ok = VSF_FIFO_PUSH(&fifo, NULL);
                    hit_zero_copy_push = true;
                } else {
                    ok = VSF_FIFO_PUSH(&fifo, NULL);
                }
            }

            if (sh_cnt < VSF_CBMC_FIFO_DEPTH) {
                __CPROVER_assert(ok, "push succeeds when fifo not full");
                shadow[sh_head] = in;
                sh_head++;
                if (sh_head >= VSF_CBMC_FIFO_DEPTH) {
                    sh_head = 0u;
                    hit_wrap_head = true;
                }
                sh_cnt++;
            } else {
                __CPROVER_assert(!ok, "push fails when fifo full");
                __CPROVER_assert(VSF_FIFO_GET_HEAD(&fifo) == (uintptr_t)NULL, "full fifo get_head returns NULL");
                hit_full = true;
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
                    ok = VSF_FIFO_POP(&fifo, NULL);
                    hit_zero_copy_pop = true;
                } else {
                    ok = VSF_FIFO_POP(&fifo, NULL);
                }
            }

            if (sh_cnt > 0u) {
                __CPROVER_assert(ok, "pop succeeds when fifo non-empty");
                __CPROVER_assert(out.seq == shadow[sh_tail].seq && out.tag == shadow[sh_tail].tag,
                                 "pop returns items in strict FIFO order");
                sh_tail++;
                if (sh_tail >= VSF_CBMC_FIFO_DEPTH) {
                    sh_tail = 0u;
                    hit_wrap_tail = true;
                }
                sh_cnt--;
            } else {
                __CPROVER_assert(!ok, "pop fails when fifo empty");
                __CPROVER_assert(VSF_FIFO_GET_TAIL(&fifo) == (uintptr_t)NULL, "empty fifo get_tail returns NULL");
                hit_empty_pop = true;
            }
        }

        __CPROVER_assert(VSF_FIFO_GET_NUMBER(&fifo) == sh_cnt, "fifo number matches shadow count");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_full);
    __CPROVER_cover(hit_empty_pop);
    __CPROVER_cover(hit_wrap_head);
    __CPROVER_cover(hit_wrap_tail);
    __CPROVER_cover(hit_zero_copy_push);
    __CPROVER_cover(hit_zero_copy_pop);
#endif
    return 0;
}
