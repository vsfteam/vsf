/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "component/vsf_component_cfg.h"

#if VSF_USE_BTSTACK == ENABLED

#include "service/vsf_service.h"
#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

#include "btstack_linked_list.h"
#include "btstack_debug.h"

#include "btstack_run_loop_vsf.h"

/*============================ MACROS ========================================*/

#ifndef VSF_BTSTACK_CFG_PRIORITY
#   define VSF_BTSTACK_CFG_PRIORITY         vsf_prio_inherit
#endif

#ifndef VSF_BTSTACK_CFG_THREAD_REG
#   define VSF_BTSTACK_CFG_THREAD_REG       VSF_ARCH_USE_THREAD_REG
#endif
#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED && VSF_ARCH_USE_THREAD_REG != ENABLED
#   warning VSF_BTSTACK_CFG_THREAD_REG is enabled, but arch does not support thread reg
#   undef VSF_BTSTACK_CFG_THREAD_REG
#endif

#ifndef VSF_BTSTACK_CFG_EXECUTE_ON_MAIN_THREAD
#   define VSF_BTSTACK_CFG_EXECUTE_ON_MAIN_THREAD DISABLED
#endif

#ifndef VSF_BTSTACK_CFG_TIMER_PROTECT
/*
 * Protect timer list operations against scheduler preemption when BTstack APIs
 * and the run-loop EDA may run at different priorities.
 * Override to DISABLED in vsf_usr_cfg.h for zero locking overhead if BTstack
 * runs strictly within a single-priority / non-preemptive context.
 */
#   define VSF_BTSTACK_CFG_TIMER_PROTECT        ENABLED
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#if VSF_BTSTACK_CFG_TIMER_PROTECT == ENABLED
#   define __vsf_btstack_timer_protect()        vsf_protect_sched()
#   define __vsf_btstack_timer_unprotect(__o)   vsf_unprotect_sched(__o)
#else
#   define __vsf_btstack_timer_protect()        vsf_protect_none()
#   define __vsf_btstack_timer_unprotect(__o)   vsf_unprotect_none(__o)
#endif
/*============================ TYPES =========================================*/

typedef struct btstack_vsf_t {
    btstack_linked_list_t timers;
    vsf_teda_t task;
#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
    uintptr_t thread_reg;
#endif
    vsf_eda_t *eda_pending;
#if VSF_BTSTACK_CFG_EXECUTE_ON_MAIN_THREAD == ENABLED
    btstack_linked_list_t callbacks;
    bool callback_event_posted;
#endif
} btstack_vsf_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

static uint32_t __btstack_run_loop_vsf_get_time_ms(void);
static void __btstack_run_loop_vsf_set_timer(btstack_timer_source_t *ts, uint32_t timeout_in_ms);
static void __btstack_run_loop_vsf_add_timer(btstack_timer_source_t *ts);
static bool __btstack_run_loop_vsf_remove_timer(btstack_timer_source_t *ts);
static void __btstack_run_loop_vsf_dump_timer(void);
static void __btstack_run_loop_vsf_init(void);
static void __btstack_run_loop_vsf_execute(void);
static void __btstack_run_loop_vsf_trigger_exit(void);

/*============================ LOCAL VARIABLES ===============================*/

static btstack_vsf_t __btstack_vsf;

#if VSF_BTSTACK_CFG_EXECUTE_ON_MAIN_THREAD == ENABLED
static void __btstack_run_loop_vsf_execute_on_main_thread(btstack_context_callback_registration_t *registration)
{
    vsf_interrupt_safe() {
        btstack_linked_list_add_tail(&__btstack_vsf.callbacks, (btstack_linked_item_t *)registration);
        if (!__btstack_vsf.callback_event_posted) {
            __btstack_vsf.callback_event_posted = VSF_ERR_NONE == vsf_eda_post_evt(
                    &__btstack_vsf.task.use_as__vsf_eda_t, VSF_EVT_USER);
        }
    }
}
#endif

static const btstack_run_loop_t __btstack_run_loop_vsf = {
    .init = __btstack_run_loop_vsf_init,
    .add_data_source = NULL,
    .remove_data_source = NULL,
    .enable_data_source_callbacks = NULL,
    .disable_data_source_callbacks = NULL,
    .set_timer = __btstack_run_loop_vsf_set_timer,
    .add_timer = __btstack_run_loop_vsf_add_timer,
    .remove_timer = __btstack_run_loop_vsf_remove_timer,
    .execute = __btstack_run_loop_vsf_execute,
    .dump_timer = __btstack_run_loop_vsf_dump_timer,
    .get_time_ms = __btstack_run_loop_vsf_get_time_ms,
#if VSF_BTSTACK_CFG_EXECUTE_ON_MAIN_THREAD == ENABLED
    .execute_on_main_thread = __btstack_run_loop_vsf_execute_on_main_thread,
#endif
    .trigger_exit = __btstack_run_loop_vsf_trigger_exit,
};

/*============================ IMPLEMENTATION ================================*/

#ifdef ENABLE_BTSTACK_ASSERT
VSF_CAL_WEAK(btstack_assert_failed)
void btstack_assert_failed(const char * file, uint16_t line_nr)
{
#if VSF_USE_TRACE == ENABLED
    vsf_trace_error("Assert: file %s, line %u\n", file, line_nr);
#endif
    VSF_ASSERT(false);
}
#endif

// weak functions to remove dependency on btstack source code
VSF_CAL_WEAK(btstack_linked_list_get_first_item)
btstack_linked_item_t * btstack_linked_list_get_first_item(btstack_linked_list_t *list)
{
    return *list;
}

VSF_CAL_WEAK(btstack_linked_list_remove)
bool btstack_linked_list_remove(btstack_linked_list_t *list, btstack_linked_item_t *item)
{
    if (!item) return false;
    btstack_linked_item_t *it;
    for (it = (btstack_linked_item_t *) list; it != NULL; it = it->next) {
        if (it->next == item) {
            it->next = item->next;
            return true;
        }
    }
    return false;
}

static uint32_t __btstack_run_loop_vsf_get_time_ms(void)
{
    return vsf_systimer_get_ms();
}

static void __btstack_run_loop_vsf_set_timer(btstack_timer_source_t *ts, uint32_t timeout_in_ms)
{
    ts->timeout = __btstack_run_loop_vsf_get_time_ms() + timeout_in_ms + 1;
}

static void __btstaci_run_loop_vsf_update_timer(btstack_timer_source_t *ts)
{
    vsf_protect_t orig = __vsf_btstack_timer_protect();
    if (NULL == ts) {
        ts = (btstack_timer_source_t *)btstack_linked_list_get_first_item(&__btstack_vsf.timers);
        if (NULL == ts) {
            __vsf_teda_cancel_timer(&__btstack_vsf.task);
            __vsf_btstack_timer_unprotect(orig);
            return;
        }
    }

    if (ts == (btstack_timer_source_t *)btstack_linked_list_get_first_item(&__btstack_vsf.timers)) {
        uint32_t now = __btstack_run_loop_vsf_get_time_ms();

        __vsf_teda_cancel_timer(&__btstack_vsf.task);
        if (ts->timeout > now) {
            uint32_t duration = ts->timeout - now;
            vsf_systimer_tick_t tick = vsf_systimer_ms_to_tick(duration);
            if (tick > 0) {
                vsf_teda_set_timer_ex(&__btstack_vsf.task, tick);
            } else {
                vsf_eda_post_evt(&__btstack_vsf.task.use_as__vsf_eda_t, VSF_EVT_TIMER);
            }
        } else {
            vsf_eda_post_evt(&__btstack_vsf.task.use_as__vsf_eda_t, VSF_EVT_TIMER);
        }
    }
    __vsf_btstack_timer_unprotect(orig);
}

static void __btstack_run_loop_vsf_add_timer(btstack_timer_source_t *ts)
{
    vsf_protect_t orig = __vsf_btstack_timer_protect();
    btstack_linked_item_t *it;
    for (it = (btstack_linked_item_t *)&__btstack_vsf.timers; it->next; it = it->next) {
        if ((btstack_timer_source_t *)it->next == ts) {
//            vsf_trace_error("btstack_run_loop_timer_add error: timer to add already in list!");
            __vsf_btstack_timer_unprotect(orig);
            return;
        }
        if (ts->timeout < ((btstack_timer_source_t *)it->next)->timeout) {
            break;
        }
    }
    ts->item.next = it->next;
    it->next = (btstack_linked_item_t *)ts;

    __btstaci_run_loop_vsf_update_timer(ts);
    __vsf_btstack_timer_unprotect(orig);
}

static bool __btstack_run_loop_vsf_remove_timer(btstack_timer_source_t *ts)
{
    vsf_protect_t orig = __vsf_btstack_timer_protect();
    bool is_first = ts == (btstack_timer_source_t *)btstack_linked_list_get_first_item(&__btstack_vsf.timers);
    bool ret = btstack_linked_list_remove(&__btstack_vsf.timers, (btstack_linked_item_t *)ts);
    if (is_first) {
        __btstaci_run_loop_vsf_update_timer(NULL);
    }
    __vsf_btstack_timer_unprotect(orig);
    return ret;
}

static void __btstack_run_loop_vsf_dump_timer(void)
{
#if VSF_USE_TRACE == ENABLED
    btstack_linked_item_t *it;
    int index = 0;

    for (it = (btstack_linked_item_t *)__btstack_vsf.timers; it; it = it->next) {
        btstack_timer_source_t *ts = (btstack_timer_source_t *)it;
        vsf_trace_debug("timer %u, timeout %u\n", index++, (unsigned int)ts->timeout);
    }
#endif
}

static void __btstack_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    switch (evt) {
    case VSF_EVT_TIMER: {
            uint32_t now = __btstack_run_loop_vsf_get_time_ms();
#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
            uintptr_t orig;
#endif

            while (true) {
                btstack_timer_source_t *ts;
                vsf_protect_t orig_sched = __vsf_btstack_timer_protect();
                ts = (btstack_timer_source_t *)__btstack_vsf.timers;
                if ((NULL == ts) || (ts->timeout > now)) {
                    __vsf_btstack_timer_unprotect(orig_sched);
                    break;
                }
                __btstack_run_loop_vsf_remove_timer(ts);
                __vsf_btstack_timer_unprotect(orig_sched);

#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
                orig = vsf_arch_set_thread_reg(__btstack_vsf.thread_reg);
#endif
                ts->process(ts);
#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
                vsf_arch_set_thread_reg(orig);
#endif
            }

            __btstaci_run_loop_vsf_update_timer(NULL);
        }
#if VSF_BTSTACK_CFG_EXECUTE_ON_MAIN_THREAD == ENABLED
        /* fall through */
    case VSF_EVT_USER: {
            int count;
            vsf_interrupt_safe() {
                if (evt == VSF_EVT_USER) {
                    __btstack_vsf.callback_event_posted = false;
                }
                count = btstack_linked_list_count(&__btstack_vsf.callbacks);
            }
            while (count-- > 0) {
                btstack_context_callback_registration_t *registration;
                vsf_interrupt_safe() {
                    registration = (btstack_context_callback_registration_t *)
                            btstack_linked_list_pop(&__btstack_vsf.callbacks);
                }
#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
                uintptr_t orig = vsf_arch_set_thread_reg(__btstack_vsf.thread_reg);
#endif
                registration->callback(registration->context);
#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
                vsf_arch_set_thread_reg(orig);
#endif
            }
        }
#endif
        break;
    }
}

static void __btstack_run_loop_vsf_init(void)
{
    memset(&__btstack_vsf, 0, sizeof(__btstack_vsf));

#if VSF_BTSTACK_CFG_THREAD_REG == ENABLED
    __btstack_vsf.thread_reg = vsf_arch_get_thread_reg();
#endif
    __btstack_vsf.task.fn.evthandler = __btstack_evthandler;
    vsf_teda_init(&__btstack_vsf.task, VSF_BTSTACK_CFG_PRIORITY);
}

static void __btstack_run_loop_vsf_execute(void)
{
#if VSF_KERNEL_CFG_SUPPORT_THREAD == ENABLED
    __btstack_vsf.eda_pending = vsf_eda_get_cur();
    if ((__btstack_vsf.eda_pending != NULL) && vsf_eda_is_stack_owner(__btstack_vsf.eda_pending)) {
        vsf_thread_wfe(VSF_EVT_USER);
    }
    __btstack_vsf.eda_pending = NULL;
#endif
}

static void __btstack_run_loop_vsf_trigger_exit(void)
{
#if VSF_KERNEL_CFG_SUPPORT_THREAD == ENABLED
    if (__btstack_vsf.eda_pending != NULL) {
        vsf_eda_post_evt(__btstack_vsf.eda_pending, VSF_EVT_USER);
    }
#endif
}

const btstack_run_loop_t * btstack_run_loop_vsf_get_instance(void)
{
    return &__btstack_run_loop_vsf;
}

#endif      // VSF_USE_BTSTACK
