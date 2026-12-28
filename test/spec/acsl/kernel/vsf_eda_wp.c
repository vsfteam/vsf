/* @acsl-json {"unit": "kernel_eda_core", "description": "Kernel EDA, sync (sem/crit/mutex), and callback timer WP/RTE + nested priority-lattice mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_eda.acsl,test/spec/acsl/kernel/__eda/vsf_eda_sync.acsl,test/spec/acsl/kernel/__eda/vsf_eda_timer.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_irq_enter", "vsf_irq_leave", "__vsf_eda_get_valid_eda", "vsf_eda_get_cur", "vsf_eda_polling_state_get", "vsf_eda_polling_state_set", "vsf_eda_post_evt", "__vsf_eda_post_evt_ex", "vsf_eda_post_msg", "vsf_eda_sync_init", "vsf_eda_sync_force_reset", "__vsf_eda_sync_decrease_ex", "vsf_systimer_get_duration", "vsf_systimer_get_elapsed", "vsf_callback_timer_init", "vsf_callback_timer_add_due", "vsf_callback_timer_remove", "vsf_teda_set_due_ex", "__vsf_teda_cancel_timer", "vsf_eda_post_evt_msg", "vsf_callback_timer_add_due_isr"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "callback_timer_leak_sched_lock", "file": "source/kernel/__eda/vsf_eda_timer.c", "old": "    if (is_to_update) {\n        __vsf_teda_cancel_timer((vsf_teda_t *)&__vsf_eda.task);\n        __vsf_teda_set_timer_imp((vsf_teda_t *)&__vsf_eda.task, timer->due);\n    }\n    vsf_unprotect_sched(origlevel);", "new": "    if (is_to_update) {\n        __vsf_teda_cancel_timer((vsf_teda_t *)&__vsf_eda.task);\n        __vsf_teda_set_timer_imp((vsf_teda_t *)&__vsf_eda.task, timer->due);\n    }"}, {"name": "sync_force_reset_skip_zero", "file": "source/kernel/__eda/vsf_eda_sync.c", "old": "    vsf_protect_t origlevel = vsf_protect_sched();\n        pthis->cur_union.bits.cur = 0;\n    vsf_unprotect_sched(origlevel);", "new": "    vsf_protect_t origlevel = vsf_protect_sched();\n    vsf_unprotect_sched(origlevel);"}, {"name": "callback_timer_remove_unguarded", "file": "source/kernel/__eda/vsf_eda_timer.c", "old": "            if (    (NULL != timer->timer_node.prev)\n                ||  (NULL != timer->timer_node.next)\n                ||  (&timer->timer_node == __vsf_eda.timer.callback_timq.head)) {\n                vsf_callback_timq_remove(&__vsf_eda.timer.callback_timq, timer);\n            }", "new": "            vsf_callback_timq_remove(&__vsf_eda.timer.callback_timq, timer);"}, {"name": "callback_timer_add_due_isr_skip_init_node", "file": "source/kernel/__eda/vsf_eda_timer.c", "old": "    timer->due = due;\n    vsf_dlist_init_node(vsf_callback_timer_t, timer_node, timer);", "new": "    timer->due = due;"}]} */
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR      ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE               VSF_KERNEL_CFG_TIMER_MODE_TICK
#include "kernel_wp_common.h"

/*@ assigns \nothing;
    ensures \result == vsf_os_evtq_lookup((integer)priority);
*/
extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis);

/*@ requires \valid_read(pthis);
    assigns \nothing;
*/
extern vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis);

/*@ requires \valid(eda);
    assigns \nothing;
*/
extern void vsf_evtq_on_eda_init(vsf_eda_t *eda);

/*@ requires \valid(eda);
    assigns \nothing;
*/
extern void vsf_evtq_on_eda_fini(vsf_eda_t *eda);

/*@ requires \valid(eda);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_evtq_post_evt_ex(vsf_eda_t *eda, vsf_evt_t evt, bool force);

/*@ requires \valid(eda);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_evtq_post_evt(vsf_eda_t *eda, vsf_evt_t evt);

/*@ requires \valid(eda);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_evtq_post_msg(vsf_eda_t *eda, void *msg);

/*@ requires \valid(eda);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_evtq_post_evt_msg(vsf_eda_t *eda, vsf_evt_t evt, void *msg);

/*@ assigns \nothing; */
extern void vsf_evtq_clean_evt(vsf_evt_t evt);

/*@ assigns \nothing; */
extern bool vsf_systimer_is_due(vsf_systimer_tick_t due);

/*@ assigns \nothing; */
extern vsf_systimer_tick_t vsf_systimer_get(void);

/*@ assigns \nothing; */
extern void vsf_kernel_err_report(enum vsf_kernel_error_t err);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->next == \null;
    ensures this_ptr->tail == node;
    ensures \old(this_ptr->head) == \null ==> (this_ptr->head == node && node->prev == \null);
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node_nxt);
    requires \valid(node);
    requires \separated(this_ptr, node_nxt, node);
    assigns this_ptr->head, node_nxt->prev, node->prev, node->next;
    ensures node->next == node_nxt;
    ensures node_nxt->prev == node;
*/
extern void __vsf_dlist_insert_before_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node_nxt, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->prev == \null && node->next == \null;
    ensures (\old(this_ptr->head) == \null && \old(this_ptr->tail) == \null)
        ==> (this_ptr->head == \null && this_ptr->tail == \null);
    ensures (\old(this_ptr->head) == node && \old(this_ptr->tail) == node)
        ==> (this_ptr->head == \null && this_ptr->tail == \null);
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    assigns this_ptr->head, this_ptr->tail;
    ensures \result == \null || \valid(\result);
*/
extern vsf_dlist_node_t *__vsf_dlist_remove_head_imp(vsf_dlist_t *this_ptr);

/* Stub macro-based vsf_callback_timq_insert so vsf_callback_timer_add_due proves unmodified source/kernel/ */
#include "kernel/vsf_timq.h"
#ifdef vsf_callback_timq_insert
#   undef vsf_callback_timq_insert
#endif
/*@ requires \valid(queue);
    requires \valid(timer);
    requires \separated(queue, timer);
    requires queue->head == \null && queue->tail == \null;
    assigns *queue, timer->timer_node;
    ensures queue->head == &timer->timer_node && queue->tail == &timer->timer_node;
    ensures timer->timer_node.prev == \null && timer->timer_node.next == \null;
*/
extern void __vsf_acsl_callback_timq_insert_stub(vsf_timer_queue_t *queue, vsf_callback_timer_t *timer);
#define vsf_callback_timq_insert(__queue, __timer) \
    __vsf_acsl_callback_timq_insert_stub((__queue), (__timer))

#include "kernel/vsf_eda.c"
