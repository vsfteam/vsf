/* @acsl-json {"unit": "component_btstack_run_loop", "description": "BTstack VSF run-loop timer cancel, 0-tick event post, and sched-lock WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_BTSTACK=1", "-Isource/component/3rd-party/btstack/port", "-Itest/unit/component/btstack/stubs", "-Itest/unit/component/btstack"], "wp_args": ["-acsl-import", "test/spec/acsl/component/btstack/vsf_btstack_run_loop_proof.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["btstack_linked_list_get_first_item", "__btstack_run_loop_vsf_get_time_ms", "__btstack_run_loop_vsf_set_timer", "__btstaci_run_loop_vsf_update_timer"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "btstack_drop_empty_cancel", "file": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c", "old": "        if (NULL == ts) {\n            __vsf_teda_cancel_timer(&__btstack_vsf.task);\n            __vsf_btstack_timer_unprotect(orig);\n            return;\n        }", "new": "        if (NULL == ts) {\n            __vsf_btstack_timer_unprotect(orig);\n            return;\n        }"}, {"name": "btstack_zero_tick_arms_timer", "file": "source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c", "old": "            vsf_systimer_tick_t tick = vsf_systimer_ms_to_tick(duration);\n            if (tick > 0) {\n                vsf_teda_set_timer_ex(&__btstack_vsf.task, tick);\n            } else {\n                vsf_eda_post_evt(&__btstack_vsf.task.use_as__vsf_eda_t, VSF_EVT_TIMER);\n            }", "new": "            vsf_systimer_tick_t tick = vsf_systimer_ms_to_tick(duration);\n            vsf_teda_set_timer_ex(&__btstack_vsf.task, tick);"}]} */
#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "kernel/vsf_kernel.h"
#include "component/3rd-party/btstack/port/btstack_run_loop_vsf.h"

/*@ ghost extern uint32_t vsf_acsl_now_ms; */
/*@ ghost extern uint32_t vsf_acsl_tick_div_ms; */
/*@ ghost extern bool vsf_acsl_timer_armed; */
/*@ ghost extern vsf_systimer_tick_t vsf_acsl_timer_tick; */
/*@ ghost extern bool vsf_acsl_evt_timer_posted; */
/*@ ghost extern uint32_t vsf_acsl_sched_depth; */
/*@ ghost extern uint32_t vsf_acsl_sched_ops; */

/*@ assigns vsf_acsl_sched_depth, vsf_acsl_sched_ops;
    ensures \result == (vsf_sched_lock_status_t)\old(vsf_acsl_sched_depth);
    ensures vsf_acsl_sched_depth == \old(vsf_acsl_sched_depth) + 1;
    ensures vsf_acsl_sched_ops == \old(vsf_acsl_sched_ops) + 1;
*/
extern vsf_sched_lock_status_t vsf_forced_sched_lock(void);

/*@ requires vsf_acsl_sched_depth == (uint32_t)level + 1;
    assigns vsf_acsl_sched_depth;
    ensures vsf_acsl_sched_depth == (uint32_t)level;
*/
extern void vsf_forced_sched_unlock(vsf_sched_lock_status_t level);

/*@ assigns \nothing;
    ensures \result == (vsf_systimer_tick_t)vsf_acsl_now_ms;
*/
extern vsf_systimer_tick_t vsf_systimer_get_tick(void);

/*@ assigns \nothing;
    ensures \result == tick;
*/
extern vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick);

/*@ requires vsf_acsl_tick_div_ms >= 1;
    assigns \nothing;
    ensures vsf_acsl_tick_div_ms > 1 ==> \result == (vsf_systimer_tick_t)(time_ms / vsf_acsl_tick_div_ms);
    ensures vsf_acsl_tick_div_ms == 1 ==> \result == (vsf_systimer_tick_t)time_ms;
*/
extern vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms);

/*@ requires \valid(pthis);
    assigns *pthis;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ requires \valid(pthis);
    requires tick > 0;
    assigns vsf_acsl_timer_armed, vsf_acsl_timer_tick;
    ensures vsf_acsl_timer_armed == \true;
    ensures vsf_acsl_timer_tick == tick;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick);

/*@ requires \valid(pthis);
    assigns vsf_acsl_timer_armed, vsf_acsl_timer_tick;
    ensures vsf_acsl_timer_armed == \false;
    ensures vsf_acsl_timer_tick == 0;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis);

/*@ requires \valid(pthis);
    assigns vsf_acsl_evt_timer_posted;
    ensures evt == VSF_EVT_TIMER ==> vsf_acsl_evt_timer_posted == \true;
    ensures evt != VSF_EVT_TIMER ==> vsf_acsl_evt_timer_posted == \old(vsf_acsl_evt_timer_posted);
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt);

/*@ assigns \nothing; */
extern vsf_eda_t *vsf_eda_get_cur(void);

#include "component/3rd-party/btstack/port/btstack_run_loop_vsf.c"
