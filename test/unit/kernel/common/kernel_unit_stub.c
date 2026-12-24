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

#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

/*============================ MACROS ========================================*/

#define __KERNEL_UNIT_PRIORITIES    2u
#define __KERNEL_UNIT_EVTQ_TASK     0u
#define __KERNEL_UNIT_EVTQ_KERN     1u
#define __KERNEL_UNIT_EVT_NODES     32u

/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
extern void vsf_systimer_on_tick(void);
#endif

void vsf_kernel_unit_host_pump(void);
void vsf_kernel_unit_host_boot(void);
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
void vsf_kernel_unit_host_advance_ms(uint32_t ms);
#endif

/*============================ LOCAL VARIABLES ===============================*/

static vsf_evtq_t __evtqs[__KERNEL_UNIT_PRIORITIES];
static vsf_evt_node_t __evt_nodes[__KERNEL_UNIT_EVT_NODES];
static vsf_evt_node_t *__free_evt_node;
static bool __runnable[__KERNEL_UNIT_PRIORITIES];
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
static uint64_t __clock_tick = 1u;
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

#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (vsf_systimer_tick_t)__clock_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return __clock_tick >= (uint64_t)due;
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
    VSF_UNUSED_PARAM(evtq);
    VSF_UNUSED_PARAM(priority);
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *evtq)
{
    VSF_UNUSED_PARAM(evtq);
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *evtq)
{
    __runnable[evtq - __evtqs] = true;
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = __free_evt_node;
    assert(node != NULL);
    __free_evt_node = node->use_as__vsf_slist_node_t.next;
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = __free_evt_node;
    __free_evt_node = node;
}

static void __vsf_kernel_unit_pump_prio(uint32_t prio)
{
    uint32_t budget = 64u;
    while (__runnable[prio]) {
        assert(budget-- > 0u);
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
        assert((__irq_depth == 0u) && (__sched_depth == 0u));
    }
}

void vsf_kernel_unit_host_pump(void)
{
    for (uint32_t pass = 0u; pass < 8u; pass++) {
        bool any = __runnable[__KERNEL_UNIT_EVTQ_KERN] || __runnable[__KERNEL_UNIT_EVTQ_TASK];
        if (!any) {
            break;
        }
        __vsf_kernel_unit_pump_prio(__KERNEL_UNIT_EVTQ_KERN);
        __vsf_kernel_unit_pump_prio(__KERNEL_UNIT_EVTQ_TASK);
    }
}

#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
void vsf_kernel_unit_host_advance_ms(uint32_t ms)
{
    for (uint32_t i = 0u; i < ms; i++) {
        __clock_tick++;
        vsf_systimer_on_tick();
        vsf_kernel_unit_host_pump();
    }
}
#endif

void vsf_kernel_unit_host_boot(void)
{
    __irq_depth = 0u;
    __sched_depth = 0u;
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
    __clock_tick = 1u;
#endif
    __free_evt_node = NULL;
    for (uint32_t i = 0u; i < __KERNEL_UNIT_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__evt_nodes[i]);
    }
    for (uint32_t p = 0u; p < __KERNEL_UNIT_PRIORITIES; p++) {
        __runnable[p] = false;
        vsf_evtq_init(&__evtqs[p]);
    }
    const vsf_kernel_cfg_t cfg = { __KERNEL_UNIT_PRIORITIES, __KERNEL_UNIT_PRIORITIES };
    vsf_kernel_init(&cfg);
    assert(vsf_kernel_start() == VSF_ERR_NONE);
    vsf_kernel_unit_host_pump();
}
