/* Shared minimal kernel/OS stubs for direct-link VSF task-macro CBMC harnesses. */

#ifndef __VSF_TASK_MACROS_CBMC_COMMON_H__
#define __VSF_TASK_MACROS_CBMC_COMMON_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_BITS = 3,
    VSF_CBMC_EVTQ_SIZE = 1u << VSF_CBMC_EVTQ_BITS,
};

static vsf_evt_node_t __evtq_nodes[VSF_CBMC_EVTQ_SIZE];
static vsf_evtq_t __evtq;
#if VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL == ENABLED
static __vsf_eda_frame_t __frame_slot_0;
static __vsf_eda_frame_t __frame_slot_1;
static bool __frame_used_0 = false;
static bool __frame_used_1 = false;
#endif
static uint32_t __frame_allocs = 0u;
static uint32_t __frame_frees = 0u;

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

#if VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL == ENABLED
VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_new_frame")
__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    __CPROVER_assert(local_size == 0u, "bounded 0-local frame in cbmc slot");
    if (!__frame_used_0) {
        __frame_used_0 = true;
        __frame_slot_0 = (__vsf_eda_frame_t){ 0 };
        __frame_allocs++;
        return &__frame_slot_0;
    }
    if (!__frame_used_1) {
        __frame_used_1 = true;
        __frame_slot_1 = (__vsf_eda_frame_t){ 0 };
        __frame_allocs++;
        return &__frame_slot_1;
    }
    return NULL;
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_free_frame")
void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    if (frame == &__frame_slot_0) {
        __CPROVER_assert(__frame_used_0, "no double-free of frame 0");
        __frame_used_0 = false;
        __frame_slot_0.fn.evthandler = NULL;
        __frame_frees++;
    } else if (frame == &__frame_slot_1) {
        __CPROVER_assert(__frame_used_1, "no double-free of frame 1");
        __frame_used_1 = false;
        __frame_slot_1.fn.evthandler = NULL;
        __frame_frees++;
    } else {
        __CPROVER_assert(false, "free only valid pool frame");
    }
}
#endif

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *evtq);

static void __cbmc_init_evtq(void)
{
    vsf_kernel_cfg_t kcfg = { 0 };
    vsf_kernel_init(&kcfg);

    __evtq.bitsize = VSF_CBMC_EVTQ_BITS;
    __evtq.node = __evtq_nodes;
    __CPROVER_assert(vsf_evtq_init(&__evtq) == VSF_ERR_NONE, "evtq_init succeeds");
}

static vsf_err_t __poll_evtq(void)
{
    vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtq);
    vsf_err_t err = vsf_evtq_poll(&__evtq);
    __vsf_set_cur_evtq(old);
    return err;
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

#endif
