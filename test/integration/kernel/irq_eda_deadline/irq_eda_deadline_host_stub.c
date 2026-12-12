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
#include "./vsf_test_irq_eda_deadline.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

/*============================ MACROS ========================================*/

#define __IRQ_EDA_DEADLINE_PRIORITIES ((uint32_t)VSF_OS_CFG_PRIORITY_NUM)
#define __IRQ_EDA_DEADLINE_EVT_NODES  512u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);

static void __vsf_irq_eda_deadline_pump_prio(uint32_t prio);
static uint64_t __sim_earliest_due_us(void);
static void __sim_fire_due_irqs(void);
static void __sim_preempt_higher_prios(void);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_evtq_t __evtqs[__IRQ_EDA_DEADLINE_PRIORITIES];
static vsf_evt_node_t __evt_nodes[__IRQ_EDA_DEADLINE_EVT_NODES];
static vsf_evt_node_t *__free_evt_node;
static uint32_t __node_pool_free = 0u;
static uint32_t __node_pool_min_free = 0u;
static bool __runnable[__IRQ_EDA_DEADLINE_PRIORITIES];
static int32_t __cur_running_prio = -1;
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
static uint64_t __clock_tick = 0u;

/* Deterministic dual-clock and independent periodic schedule state */
static uint64_t __sim_now_us = 0u;
static uint64_t __ref_now_us = 0u;
static uint64_t __next_frame_us = 0u;
static uint32_t __frames_posted = 0u;
static uint32_t __total_frames = 0u;
static uint32_t __period_us = 1000u;
static uint32_t __isr_cost_us = 5u;
static vsf_irq_eda_deadline_irq_cb_t __irq_cb = NULL;
static void *__irq_ctx = NULL;

static bool __mid_enabled = false;
static uint64_t __mid_next_us = 0u;
static uint32_t __mid_period_us = 2000u;
static uint32_t __mid_posted = 0u;
static uint32_t __mid_total = 0u;
static vsf_irq_eda_deadline_mid_cb_t __mid_cb = NULL;
static void *__mid_ctx = NULL;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)(__irq_depth++ != 0u);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    assert(__irq_depth > 0u);
    __irq_depth--;
    assert((__irq_depth != 0u) == level);
    return level;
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
    return (vsf_systimer_tick_t)time_ms * 1000u;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick / 1000u;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    assert((uint32_t)priority < __IRQ_EDA_DEADLINE_PRIORITIES);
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
    assert(__node_pool_free > 0u);
    __node_pool_free--;
    if (__node_pool_free < __node_pool_min_free) {
        __node_pool_min_free = __node_pool_free;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = __free_evt_node;
    __free_evt_node = node;
    __node_pool_free++;
}

static void __vsf_irq_eda_deadline_pump_prio(uint32_t prio)
{
    uint32_t budget = 4096u;
    int32_t prev_prio = __cur_running_prio;
    __cur_running_prio = (int32_t)prio;

    while (__runnable[prio]) {
        assert(budget-- > 0u);
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
        assert((__irq_depth == 0u) && (__sched_depth == 0u));
    }

    __cur_running_prio = prev_prio;
}

void irq_eda_deadline_host_pump(void)
{
    for (uint32_t pass = 0u; pass < 64u; pass++) {
        bool pumped = false;
        for (int32_t prio = (int32_t)__IRQ_EDA_DEADLINE_PRIORITIES - 1; prio >= 0; prio--) {
            if (__runnable[prio]) {
                __vsf_irq_eda_deadline_pump_prio((uint32_t)prio);
                pumped = true;
                break;
            }
        }
        if (!pumped) {
            break;
        }
    }
}

void irq_eda_deadline_host_boot(void)
{
    __irq_depth = 0u;
    __sched_depth = 0u;
    __cur_running_prio = -1;
    __free_evt_node = NULL;
    __node_pool_free = 0u;
    for (uint32_t i = 0u; i < __IRQ_EDA_DEADLINE_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__evt_nodes[i]);
    }
    __node_pool_min_free = __node_pool_free;
    for (uint32_t p = 0u; p < __IRQ_EDA_DEADLINE_PRIORITIES; p++) {
        __runnable[p] = false;
        vsf_evtq_init(&__evtqs[p]);
    }
    const vsf_kernel_cfg_t cfg = { __IRQ_EDA_DEADLINE_PRIORITIES, __IRQ_EDA_DEADLINE_PRIORITIES };
    vsf_kernel_init(&cfg);
    assert(vsf_kernel_start() == VSF_ERR_NONE);
    irq_eda_deadline_host_pump();
}

static uint64_t __sim_earliest_due_us(void)
{
    uint64_t earliest = UINT64_MAX;
    if ((__frames_posted < __total_frames) && (__next_frame_us < earliest)) {
        earliest = __next_frame_us;
    }
    if (__mid_enabled && (__mid_posted < __mid_total) && (__mid_next_us < earliest)) {
        earliest = __mid_next_us;
    }
    return earliest;
}

static void __sim_fire_due_irqs(void)
{
    bool fired;
    uint32_t guard = 0u;
    do {
        assert(guard++ < 1024u);
        fired = false;
        if ((__frames_posted < __total_frames) && (__sim_now_us >= __next_frame_us)) {
            uint64_t arrival_us = __next_frame_us;
            __next_frame_us += (uint64_t)__period_us;
            __sim_now_us += (uint64_t)__isr_cost_us;
            __ref_now_us += (uint64_t)__isr_cost_us;
            __clock_tick = __sim_now_us;
            uint64_t isr_post_us = __sim_now_us;
            uint32_t seq = __frames_posted++;
            if (__irq_cb != NULL) {
                __irq_cb(__irq_ctx, seq, arrival_us, isr_post_us);
            }
            fired = true;
        }
        if (__mid_enabled && (__mid_posted < __mid_total) && (__sim_now_us >= __mid_next_us)) {
            __mid_next_us += (uint64_t)__mid_period_us;
            __mid_posted++;
            if (__mid_cb != NULL) {
                __mid_cb(__mid_ctx);
            }
            fired = true;
        }
    } while (fired);
}

static void __sim_preempt_higher_prios(void)
{
    for (;;) {
        int32_t target_prio = -1;
        for (int32_t prio = (int32_t)__IRQ_EDA_DEADLINE_PRIORITIES - 1; prio > __cur_running_prio; prio--) {
            if (__runnable[prio]) {
                target_prio = prio;
                break;
            }
        }
        if (target_prio < 0) {
            break;
        }
        __vsf_irq_eda_deadline_pump_prio((uint32_t)target_prio);
    }
}

void irq_eda_deadline_sim_reset(uint32_t total_frames, uint32_t period_us, uint32_t isr_cost_us,
                                vsf_irq_eda_deadline_irq_cb_t irq_cb, void *irq_ctx)
{
    __sim_now_us = 0u;
    __ref_now_us = 0u;
    __clock_tick = 0u;
    __next_frame_us = 0u;
    __frames_posted = 0u;
    __total_frames = total_frames;
    __period_us = period_us;
    __isr_cost_us = isr_cost_us;
    __irq_cb = irq_cb;
    __irq_ctx = irq_ctx;
    __mid_enabled = false;
    __mid_next_us = 0u;
    __mid_period_us = 2000u;
    __mid_posted = 0u;
    __mid_total = 0u;
    __mid_cb = NULL;
    __mid_ctx = NULL;
    __node_pool_min_free = __node_pool_free;
}

void irq_eda_deadline_sim_config_mid(bool enabled, uint32_t first_arrival_us, uint32_t period_us,
                                     uint32_t total_jobs, vsf_irq_eda_deadline_mid_cb_t mid_cb, void *mid_ctx)
{
    __mid_enabled = enabled;
    __mid_next_us = (uint64_t)first_arrival_us;
    __mid_period_us = period_us;
    __mid_posted = 0u;
    __mid_total = total_jobs;
    __mid_cb = mid_cb;
    __mid_ctx = mid_ctx;
}

void irq_eda_deadline_sim_work_us(uint32_t work_us)
{
    uint32_t remaining = work_us;
    while (remaining > 0u) {
        uint64_t next_due = __sim_earliest_due_us();
        if ((next_due != UINT64_MAX) && ((__sim_now_us + (uint64_t)remaining) >= next_due)) {
            uint32_t step = (next_due > __sim_now_us) ? (uint32_t)(next_due - __sim_now_us) : 0u;
            __sim_now_us += (uint64_t)step;
            __ref_now_us += (uint64_t)step;
            __clock_tick = __sim_now_us;
            remaining -= step;
            __sim_fire_due_irqs();
            __sim_preempt_higher_prios();
        } else {
            __sim_now_us += (uint64_t)remaining;
            __ref_now_us += (uint64_t)remaining;
            __clock_tick = __sim_now_us;
            remaining = 0u;
        }
    }
}

void irq_eda_deadline_sim_run_until_done(bool (*is_done_fn)(void *ctx), void *ctx)
{
    uint32_t guard = 0u;
    while (!is_done_fn(ctx)) {
        assert(guard++ < 1000000u);
        irq_eda_deadline_host_pump();
        if (is_done_fn(ctx)) {
            break;
        }
        uint64_t next_due = __sim_earliest_due_us();
        if (next_due == UINT64_MAX) {
            irq_eda_deadline_host_pump();
            break;
        }
        if (next_due > __sim_now_us) {
            uint64_t idle_us = next_due - __sim_now_us;
            __sim_now_us += idle_us;
            __ref_now_us += idle_us;
            __clock_tick = __sim_now_us;
        }
        __sim_fire_due_irqs();
    }
    irq_eda_deadline_host_pump();
}

uint64_t irq_eda_deadline_sim_now_us(void)
{
    return __sim_now_us;
}

uint64_t irq_eda_deadline_ref_now_us(void)
{
    return __ref_now_us;
}

uint64_t irq_eda_deadline_dut_now_us(void)
{
    return (uint64_t)vsf_systimer_tick_to_us(vsf_systimer_get());
}

uint32_t irq_eda_deadline_pool_total(void)
{
    return __IRQ_EDA_DEADLINE_EVT_NODES;
}

uint32_t irq_eda_deadline_pool_free(void)
{
    return __node_pool_free;
}

uint32_t irq_eda_deadline_pool_min_free(void)
{
    return __node_pool_min_free;
}
