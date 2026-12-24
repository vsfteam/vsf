/* @cbmc-json {"sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_BMPEVT=1", "-std=gnu11"], "unwind": 34, "cfg": "edge", "lower_plooc": true, "mutants": [{"name": "revert_adapter_count_5bit", "file": "source/kernel/vsf_eda.h", "find": "                uint16_t        adapter_count   : 6;", "replace": "                uint16_t        adapter_count   : 5;"}, {"name": "revert_adapter_mask_1_lsl_i", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "find": "        if ((adapter != NULL) && (mask & adapter->mask)) {", "replace": "        if ((adapter != NULL) && (mask & (1u << i))) {"}]} */
/* Direct-link CBMC proof for real VSF kernel/__eda/vsf_eda_bmpevt.c (via kernel/vsf_eda.c,
 * kernel/vsf_evtq_array.c, and utilities/template/vsf_list.c):
 * proves 6-bit adapter_count (32 without 5-bit truncation) and mask & adapter->mask
 * dispatch (including bit 31 / non-1<<i mask) without signed shift UB. */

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
static uint8_t __adp0_init_cnt = 0u;
static uint8_t __adp0_reset_cnt = 0u;
static uint8_t __adp31_init_cnt = 0u;
static uint8_t __adp31_reset_cnt = 0u;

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

static vsf_err_t __adp0_init(vsf_bmpevt_adapter_t *a)
{
    (void)a;
    __adp0_init_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __adp0_reset(vsf_bmpevt_adapter_t *a)
{
    (void)a;
    __adp0_reset_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __adp31_init(vsf_bmpevt_adapter_t *a)
{
    (void)a;
    __adp31_init_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __adp31_reset(vsf_bmpevt_adapter_t *a)
{
    (void)a;
    __adp31_reset_cnt++;
    return VSF_ERR_NONE;
}

static const vsf_bmpevt_adapter_op_t __adp0_op = {
    .init = __adp0_init,
    .reset = __adp0_reset,
};

static const vsf_bmpevt_adapter_op_t __adp31_op = {
    .init = __adp31_init,
    .reset = __adp31_reset,
};

static vsf_bmpevt_adapter_t __adp0 = {
    .op = &__adp0_op,
    .mask = 0x04u,
};

static vsf_bmpevt_adapter_t __adp31 = {
    .op = &__adp31_op,
    .mask = 0x80000000u,
};

static vsf_bmpevt_adapter_t *__adapters32[32];

int main(void)
{
    __evtq.node = __evtq_nodes;
    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");

    __adapters32[0] = &__adp0;
    __adapters32[31] = &__adp31;
    __bmpevt.auto_reset = 0u;
    __bmpevt.adapters = __adapters32;
    __CPROVER_assert(vsf_eda_bmpevt_init(&__bmpevt, 32u) == VSF_ERR_NONE, "init 32 succeeds");
    __CPROVER_assert(__bmpevt.state.bits.adapter_count == 32u, "adapter_count not truncated");
    __CPROVER_assert(__adp0_init_cnt == 1u && __adp31_init_cnt == 1u, "adp0/31 initialized");
    __CPROVER_assert(vsf_eda_bmpevt_set(&__bmpevt, 0x80000004u) == VSF_ERR_NONE, "set bits");
    __CPROVER_assert(vsf_eda_bmpevt_reset(&__bmpevt, 0x80000004u) == VSF_ERR_NONE, "reset bits");
    __CPROVER_assert(__adp0_reset_cnt == 1u && __adp31_reset_cnt == 1u, "adp0/31 reset by mask");

    return 0;
}
