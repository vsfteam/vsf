/* @cbmc cfg=edge unwind=6 lower_plooc=true extra_args=-DVSF_CBMC_USE_BMPEVT=1,-std=gnu11 sources=source/kernel/vsf_eda.c,source/kernel/vsf_evtq_array.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_bmpevt.c (via kernel/vsf_eda.c),
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c:
 * verifies bmpevt init + adapter binding, non-blocking AND/OR poll + auto_reset,
 * blocking pend/set wakeup, cancel delivery + post-cancel rejection, and manual reset. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_BITS = 3,
    VSF_CBMC_EVTQ_SIZE = 1u << VSF_CBMC_EVTQ_BITS,
};

static vsf_evt_node_t __evtq_nodes[VSF_CBMC_EVTQ_SIZE];
static vsf_evtq_t __evtq;
static vsf_bmpevt_t __bmpevt;
static vsf_bmpevt_pender_t __pender;

static uint8_t __adapter_init_cnt = 0u;
static uint8_t __adapter_reset_cnt = 0u;
static uint8_t __sync_get_cnt = 0u;
static uint8_t __sync_pending_cnt = 0u;
static uint8_t __sync_cancel_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    (void)priority;
    return &__evtq;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis)
{
    (void)pthis;
    return vsf_prio_0;
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority)
{
    (void)pthis;
    (void)priority;
    return VSF_ERR_NONE;
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    (void)err;
    __CPROVER_assert(false, "unexpected vsf_kernel_err_report");
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *evtq);

static vsf_err_t __vsf_cbmc_poll_evtq(void)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    vsf_err_t err = vsf_evtq_poll(&__evtq);
    __vsf_set_cur_evtq(old);
    return err;
}

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static vsf_err_t __vsf_cbmc_adapter_init(vsf_bmpevt_adapter_t *adapter)
{
    __CPROVER_assert(adapter != NULL && adapter->bmpevt_host == &__bmpevt, "adapter_init receives bound host");
    __adapter_init_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __vsf_cbmc_adapter_reset(vsf_bmpevt_adapter_t *adapter)
{
    __CPROVER_assert(adapter != NULL && adapter->bmpevt_host == &__bmpevt, "adapter_reset receives bound host");
    __adapter_reset_cnt++;
    return VSF_ERR_NONE;
}

static const vsf_bmpevt_adapter_op_t __adapter_op = {
    .init = __vsf_cbmc_adapter_init,
    .reset = __vsf_cbmc_adapter_reset,
};

static vsf_bmpevt_adapter_t __adapter0 = {
    .op = &__adapter_op,
    .mask = 0x01u,
};

static vsf_bmpevt_adapter_t *__adapters[1] = {
    &__adapter0,
};

static void __vsf_cbmc_waiter_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_bmpevt_pend(&__bmpevt, &__pender, -1);
        __CPROVER_assert(err == VSF_ERR_NOT_READY, "blocking bmpevt_pend returns NOT_READY");
    } else if (evt == VSF_EVT_SYNC_POLL || evt == VSF_EVT_SYNC_CANCEL) {
        vsf_sync_reason_t r = vsf_eda_bmpevt_poll(&__bmpevt, &__pender, evt);
        if (r == VSF_SYNC_GET) {
            __sync_get_cnt++;
        } else if (r == VSF_SYNC_PENDING) {
            __sync_pending_cnt++;
        } else if (r == VSF_SYNC_CANCEL) {
            __sync_cancel_cnt++;
        } else {
            __CPROVER_assert(false, "unexpected bmpevt_poll reason");
        }
    }
}

static void __vsf_cbmc_cancel_reject_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_bmpevt_pend(&__bmpevt, &__pender, -1);
        __CPROVER_assert(err == VSF_ERR_FAIL, "pend on cancelled mask returns VSF_ERR_FAIL");
    }
}

int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 4u);

    __evtq.node = __evtq_nodes;
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");

    __bmpevt.auto_reset = 0x01u;
    __bmpevt.adapters = __adapters;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 1u) == VSF_ERR_NONE, "bmpevt_init succeeds");
    __CPROVER_assert(__adapter_init_cnt == 1u, "adapter init called once");
    __CPROVER_assert(__bmpevt.value == 0u && __bmpevt.cancelled_value == 0u,
                     "bmpevt starts with zero value and cancelled_value");

    bool hit_nonblock_and_hit = false;
    bool hit_nonblock_or_miss = false;
    bool hit_auto_reset_adapter = false;
    bool hit_block_and_wake = false;
    bool hit_cancel_wake_reject = false;
    bool hit_manual_reset = false;

    if (mode == 0u) {
        /* Symbolic non-blocking AND/OR poll with auto_reset on bit 0. */
        uint8_t init_bits = __vsf_cbmc_nondet_u8() & 0x03u;
        uint8_t pend_mask = __vsf_cbmc_nondet_u8() & 0x03u;
        bool is_and = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
        __CPROVER_assume(pend_mask != 0u);

        if (init_bits != 0u) {
            __CPROVER_assert(vsf_eda_bmpevt_set(&__bmpevt, init_bits) == VSF_ERR_NONE, "bmpevt_set succeeds");
        }
        __pender.mask = pend_mask;
        __pender.op = is_and ? VSF_BMPEVT_AND : VSF_BMPEVT_OR;

        vsf_err_t err = vsf_eda_bmpevt_pend(&__bmpevt, &__pender, 0);
        uint8_t matched = init_bits & pend_mask;
        bool expect_ok = is_and ? (matched == pend_mask) : (matched != 0u);
        __CPROVER_assert((err == VSF_ERR_NONE) == expect_ok, "non-blocking pend matches exact AND/OR condition");

        if (expect_ok) {
            uint8_t expected_val = (uint8_t)(init_bits & ~(matched & 0x01u));
            __CPROVER_assert(__bmpevt.value == expected_val, "auto_reset clears only matched auto_reset bits");
            if ((matched & 0x01u) != 0u) {
                __CPROVER_assert(__adapter_reset_cnt == 1u, "adapter reset called when bit 0 auto-resets");
                hit_auto_reset_adapter = true;
            }
            if (is_and && pend_mask == 0x03u) {
                hit_nonblock_and_hit = true;
            }
        } else {
            __CPROVER_assert(__bmpevt.value == init_bits, "failed poll leaves value unchanged");
            if (!is_and) {
                hit_nonblock_or_miss = true;
            }
        }
    } else if (mode == 1u) {
        /* Blocking AND waiter: partial set keeps pending, completing set wakes with VSF_SYNC_GET. */
        __pender.mask = 0x03u;
        __pender.op = VSF_BMPEVT_AND;

        vsf_eda_t waiter = { .fn.evthandler = __vsf_cbmc_waiter_handler };
        __CPROVER_assert(vsf_eda_init(&waiter, vsf_prio_0) == VSF_ERR_NONE, "waiter eda_init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch INIT + initial poll");

        __CPROVER_assert(vsf_eda_bmpevt_set(&__bmpevt, 0x01u) == VSF_ERR_NONE, "partial set bit 0");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll partial set");
        __CPROVER_assert(__sync_get_cnt == 0u && __sync_pending_cnt >= 1u, "partial set leaves AND waiter pending");

        __CPROVER_assert(vsf_eda_bmpevt_set(&__bmpevt, 0x02u) == VSF_ERR_NONE, "complete set bit 1");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "poll complete set");
        __CPROVER_assert(__sync_get_cnt == 1u, "complete set wakes AND waiter once");
        __CPROVER_assert(__bmpevt.value == 0x02u, "bit 0 auto-reset, bit 1 preserved");
        __CPROVER_assert(__adapter_reset_cnt == 1u, "adapter 0 reset on wakeup");
        hit_block_and_wake = true;
    } else if (mode == 2u) {
        /* Cancel wakes pending waiter with VSF_SYNC_CANCEL and rejects subsequent pend. */
        __pender.mask = 0x01u;
        __pender.op = VSF_BMPEVT_OR;

        vsf_eda_t waiter = { .fn.evthandler = __vsf_cbmc_waiter_handler };
        __CPROVER_assert(vsf_eda_init(&waiter, vsf_prio_0) == VSF_ERR_NONE, "waiter eda_init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch INIT");

        __CPROVER_assert(vsf_eda_bmpevt_cancel(&__bmpevt, 0x01u) == VSF_ERR_NONE, "cancel bit 0");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch cancel");
        __CPROVER_assert(__sync_cancel_cnt == 1u, "waiter receives VSF_SYNC_CANCEL");

        vsf_eda_t reject_eda = { .fn.evthandler = __vsf_cbmc_cancel_reject_handler };
        __CPROVER_assert(vsf_eda_init(&reject_eda, vsf_prio_0) == VSF_ERR_NONE, "reject eda_init");
        __CPROVER_assert(__vsf_cbmc_poll_evtq() == VSF_ERR_NONE, "dispatch reject pend");
        hit_cancel_wake_reject = true;
    } else {
        /* Manual reset clears only requested set bits and resets adapter only if bit 0 was set. */
        uint8_t set_bits = __vsf_cbmc_nondet_u8() & 0x03u;
        uint8_t rst_bits = __vsf_cbmc_nondet_u8() & 0x03u;
        __CPROVER_assume(set_bits != 0u && rst_bits != 0u);

        __CPROVER_assert(vsf_eda_bmpevt_set(&__bmpevt, set_bits) == VSF_ERR_NONE, "set bits");
        __CPROVER_assert(vsf_eda_bmpevt_reset(&__bmpevt, rst_bits) == VSF_ERR_NONE, "reset bits");
        __CPROVER_assert(__bmpevt.value == (uint32_t)(set_bits & ~rst_bits), "reset clears exact requested bit subset");
        uint8_t expect_rst = ((set_bits & rst_bits & 0x01u) != 0u) ? 1u : 0u;
        __CPROVER_assert(__adapter_reset_cnt == expect_rst, "adapter reset invoked iff bit 0 transitioned 1->0");
        hit_manual_reset = true;
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_nonblock_and_hit);
    __CPROVER_cover(hit_nonblock_or_miss);
    __CPROVER_cover(hit_auto_reset_adapter);
    __CPROVER_cover(hit_block_and_wake);
    __CPROVER_cover(hit_cancel_wake_reject);
    __CPROVER_cover(hit_manual_reset);
#endif
    return 0;
}
