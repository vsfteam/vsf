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

#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "sim_clock_kernel_stub.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define __SIM_KERNEL_PRIOS      2u
#define __SIM_EVTQ_TASK         0u
#define __SIM_EVTQ_KERN         1u
#define __SIM_EVT_NODES         64u

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);
extern void vsf_systimer_on_tick(void);

static vsf_evtq_t __evtqs[__SIM_KERNEL_PRIOS];
static vsf_evt_node_t __evt_nodes[__SIM_EVT_NODES];
static vsf_evt_node_t *__free_evt_node = NULL;
static bool __runnable[__SIM_KERNEL_PRIOS];
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
static sim_clock_t *__g_sim_clk = NULL;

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

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1u << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8u); i++) {
        if ((a & ((uintalu_t)1u << i)) != 0u) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (__g_sim_clk != NULL) ? (vsf_systimer_tick_t)sim_clock_now(__g_sim_clk) : 0u;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    uint64_t now = (__g_sim_clk != NULL) ? sim_clock_now(__g_sim_clk) : 0u;
    return (int64_t)(now - (uint64_t)due) >= 0;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms * 1000u;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    assert((uint32_t)priority < __SIM_KERNEL_PRIOS);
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

static void __pump_prio(uint32_t prio)
{
    uint32_t budget = 128u;
    while (__runnable[prio]) {
        assert(budget-- > 0u);
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
        assert((__irq_depth == 0u) && (__sched_depth == 0u));
    }
}

void sim_clock_kernel_pump(void)
{
    for (uint32_t pass = 0u; pass < 16u; pass++) {
        if (!__runnable[__SIM_EVTQ_KERN] && !__runnable[__SIM_EVTQ_TASK]) {
            break;
        }
        __pump_prio(__SIM_EVTQ_KERN);
        __pump_prio(__SIM_EVTQ_TASK);
    }
}

void sim_clock_kernel_tick(void)
{
    vsf_systimer_on_tick();
    sim_clock_kernel_pump();
}

void sim_clock_kernel_boot(sim_clock_t *clk)
{
    __g_sim_clk = clk;
    __irq_depth = 0u;
    __sched_depth = 0u;
    __free_evt_node = NULL;
    for (uint32_t i = 0u; i < __SIM_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__evt_nodes[i]);
    }
    for (uint32_t p = 0u; p < __SIM_KERNEL_PRIOS; p++) {
        __runnable[p] = false;
        vsf_evtq_init(&__evtqs[p]);
    }
    const vsf_kernel_cfg_t cfg = { __SIM_KERNEL_PRIOS, __SIM_KERNEL_PRIOS };
    vsf_kernel_init(&cfg);
    assert(vsf_kernel_start() == VSF_ERR_NONE);
    sim_clock_kernel_pump();
}
