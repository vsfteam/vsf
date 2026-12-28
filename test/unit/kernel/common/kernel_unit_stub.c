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

#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define __KERNEL_UNIT_PRIORITIES    VSF_OS_CFG_PRIORITY_NUM
#define __KERNEL_UNIT_EVTQ_TASK     0u
#define __KERNEL_UNIT_EVTQ_KERN     1u
#define __KERNEL_UNIT_EVT_NODES     64u

/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
extern void vsf_systimer_on_tick(void);
#endif

void vsf_kernel_unit_pump(void);
void vsf_kernel_unit_host_pump(void);
void vsf_kernel_unit_host_boot(void);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_evtq_t __evtqs[__KERNEL_UNIT_PRIORITIES];
#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
static vsf_evt_node_t __evtq_array_nodes[__KERNEL_UNIT_PRIORITIES][16];
#else
static vsf_evt_node_t __evt_nodes[__KERNEL_UNIT_EVT_NODES];
static vsf_evt_node_t *__free_evt_node;
#endif
static bool __runnable[__KERNEL_UNIT_PRIORITIES];
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
static vsf_systimer_tick_t __clock_tick = 1u;
#endif

/*============================ IMPLEMENTATION ================================*/

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)__irq_depth++;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    assert(__irq_depth == ((uint32_t)level + 1u));
    __irq_depth = (uint32_t)level;
    return (vsf_gint_state_t)__irq_depth;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)__sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    assert(__sched_depth == ((uint32_t)level + 1u));
    __sched_depth = (uint32_t)level;
}

uint32_t vsf_kernel_unit_irq_depth(void)
{
    return __irq_depth;
}

uint32_t vsf_kernel_unit_sched_depth(void)
{
    return __sched_depth;
}

vsf_evtq_t *vsf_kernel_unit_get_evtq(uint32_t prio)
{
    assert(prio < __KERNEL_UNIT_PRIORITIES);
    return &__evtqs[prio];
}

#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
vsf_systimer_tick_t vsf_systimer_get(void)
{
    return __clock_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return (vsf_systimer_tick_t)(__clock_tick - due) <=
           ((vsf_systimer_tick_t)~(vsf_systimer_tick_t)0 >> 1);
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)((time_us + 999u) / 1000u);
}

void vsf_kernel_unit_tick_set(vsf_systimer_tick_t tick)
{
    __clock_tick = tick;
}

void vsf_kernel_unit_on_tick(void)
{
    vsf_systimer_on_tick();
}

void vsf_kernel_unit_tick_advance(vsf_systimer_tick_t delta)
{
    __clock_tick += delta;
    vsf_kernel_unit_on_tick();
    vsf_kernel_unit_pump();
}
#endif

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    assert((uint32_t)priority < __KERNEL_UNIT_PRIORITIES);
    return &__evtqs[priority];
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *evtq)
{
    return (vsf_prio_t)(evtq - __evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *evtq, vsf_prio_t priority)
{
    (void)evtq;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *evtq)
{
    (void)evtq;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *evtq)
{
    vsf_prio_t prio = __vsf_os_evtq_get_priority(evtq);
    assert((uint32_t)prio < __KERNEL_UNIT_PRIORITIES);
    __runnable[prio] = true;
    return VSF_ERR_NONE;
}

#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    return NULL;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    (void)node;
}
#else
vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = __free_evt_node;
    if (node != NULL) {
        __free_evt_node = (vsf_evt_node_t *)node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next =
        (vsf_slist_node_t *)__free_evt_node;
    __free_evt_node = node;
}
#endif

#if VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL == ENABLED
__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    return (__vsf_eda_frame_t *)calloc(1, sizeof(__vsf_eda_frame_t) + local_size);
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    free(frame);
}
#endif

void vsf_kernel_unit_pump_prio(uint32_t prio)
{
    uint32_t guard = 64u;
    assert(prio < __KERNEL_UNIT_PRIORITIES);
    while (__runnable[prio] && (guard-- > 0u)) {
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
    }
    assert(__irq_depth == 0u);
    assert(__sched_depth == 0u);
}

void vsf_kernel_unit_pump(void)
{
    bool progress = true;
    uint32_t guard = 128u;
    while (progress && (guard-- > 0u)) {
        progress = false;
        for (int32_t prio = (int32_t)__KERNEL_UNIT_PRIORITIES - 1; prio >= 0; prio--) {
            if (__runnable[prio]) {
                __runnable[prio] = false;
                vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
                vsf_evtq_poll(&__evtqs[prio]);
                __vsf_set_cur_evtq(old);
                progress = true;
                break;
            }
        }
    }
    assert(__irq_depth == 0u);
    assert(__sched_depth == 0u);
}

void vsf_kernel_unit_host_pump(void)
{
    for (uint32_t pass = 0u; pass < 8u; pass++) {
        bool any = __runnable[__KERNEL_UNIT_EVTQ_KERN] || __runnable[__KERNEL_UNIT_EVTQ_TASK];
        if (!any) {
            break;
        }
        vsf_kernel_unit_pump_prio(__KERNEL_UNIT_EVTQ_KERN);
        vsf_kernel_unit_pump_prio(__KERNEL_UNIT_EVTQ_TASK);
    }
}

void vsf_kernel_unit_boot(void)
{
    memset(__evtqs, 0, sizeof(__evtqs));
    memset(__runnable, 0, sizeof(__runnable));
    __irq_depth = 0u;
    __sched_depth = 0u;
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
    __clock_tick = 1u;
#endif

#if !defined(__VSF_OS_CFG_EVTQ_ARRAY)
    vsf_evt_node_t **indirect = &__free_evt_node;
    memset(__evt_nodes, 0, sizeof(__evt_nodes));
    for (uint32_t i = 0u; i < __KERNEL_UNIT_EVT_NODES; i++) {
        *indirect = &__evt_nodes[i];
        indirect = (vsf_evt_node_t **)&__evt_nodes[i].use_as__vsf_slist_node_t.next;
    }
    *indirect = NULL;
#else
    memset(__evtq_array_nodes, 0, sizeof(__evtq_array_nodes));
#endif

    for (uint32_t i = 0u; i < __KERNEL_UNIT_PRIORITIES; i++) {
#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
        __evtqs[i].node = __evtq_array_nodes[i];
        __evtqs[i].bitsize = 4u;
#endif
        vsf_evtq_init(&__evtqs[i]);
    }
    __vsf_set_cur_evtq(NULL);

    vsf_kernel_cfg_t cfg = {
        .highest_prio = (vsf_prio_t)(__KERNEL_UNIT_PRIORITIES - 1u),
        .systimer_arch_prio = (vsf_arch_prio_t)0,
    };
    vsf_kernel_init(&cfg);
    vsf_err_t err = vsf_kernel_start();
    assert(err == VSF_ERR_NONE);
    vsf_kernel_unit_pump();
}

void vsf_kernel_unit_host_boot(void)
{
    vsf_kernel_unit_boot();
}
