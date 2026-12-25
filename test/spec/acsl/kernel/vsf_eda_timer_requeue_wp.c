/* @acsl-json {"unit": "kernel_eda_timer_requeue", "description": "Kernel timer dispatch requeue-on-post-fail WP/RTE + revert mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_eda_timer_requeue.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["__vsf_teda_timer_enqueue", "vsf_systimer_get_tick", "vsf_eda_post_evt", "__vsf_kernel_evthandler"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "eda_timer_drop_on_post_fail", "file": "source/kernel/vsf_eda.c", "old": "                if (VSF_ERR_NONE != vsf_eda_post_evt(&teda->use_as__vsf_eda_t, VSF_EVT_TIMER)) {\n                    origlevel = vsf_protect_sched();\n#   if defined(__VSF_OS_CFG_EVTQ_LIST) && (VSF_KERNEL_CFG_SUPPORT_SYNC == ENABLED)\n                    teda->use_as__vsf_eda_t.flag.state.is_to_set_due = true;\n#   else\n                    __vsf_teda_timer_enqueue(teda, vsf_systimer_get_tick() + 1);\n#   endif\n                    vsf_unprotect_sched(origlevel);\n                }", "new": "                vsf_eda_post_evt(&teda->use_as__vsf_eda_t, VSF_EVT_TIMER);"}]} */
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#define VSF_KERNEL_CFG_TIMER_MODE               VSF_KERNEL_CFG_TIMER_MODE_TICK
#include "kernel_wp_common.h"

/*@ ghost extern uint64_t vsf_acsl_tick_now; */
/*@ ghost extern vsf_err_t vsf_acsl_post_evt_res; */
/*@ ghost extern vsf_teda_t *vsf_acsl_timq_target; */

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
    assigns vsf_acsl_post_evt_res;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
    ensures vsf_acsl_post_evt_res == \result;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_evtq_post_evt_ex(vsf_eda_t *eda, vsf_evt_t evt, bool force);

/*@ requires \valid(eda);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns vsf_acsl_post_evt_res;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
    ensures vsf_acsl_post_evt_res == \result;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_evtq_post_evt(vsf_eda_t *eda, vsf_evt_t evt);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_evtq_post_msg(vsf_eda_t *eda, void *msg);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_evtq_post_evt_msg(vsf_eda_t *eda, vsf_evt_t evt, void *msg);

/*@ assigns \nothing; */
extern void vsf_evtq_clean_evt(vsf_evt_t evt);

/*@ assigns \nothing;
    ensures \result <==> (due <= (vsf_systimer_tick_t)vsf_acsl_tick_now);
*/
extern bool vsf_systimer_is_due(vsf_systimer_tick_t due);

/*@ assigns \nothing;
    ensures \result == (vsf_systimer_tick_t)vsf_acsl_tick_now;
*/
extern vsf_systimer_tick_t vsf_systimer_get(void);

/*@ assigns \nothing; */
extern void vsf_kernel_err_report(enum vsf_kernel_error_t err);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->prev == \null && node->next == \null;
    ensures this_ptr->head == node && this_ptr->tail == node;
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
    ensures this_ptr->head == \null && this_ptr->tail == \null;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    assigns this_ptr->head, this_ptr->tail;
    ensures \result == \null || \valid(\result);
*/
extern vsf_dlist_node_t *__vsf_dlist_remove_head_imp(vsf_dlist_t *this_ptr);

#include "kernel/vsf_timq.h"
#ifdef vsf_timq_peek
#   undef vsf_timq_peek
#endif
#ifdef vsf_timq_dequeue
#   undef vsf_timq_dequeue
#endif
#ifdef vsf_timq_insert
#   undef vsf_timq_insert
#endif

/*@ requires \valid_read(queue);
    requires queue->head == \null ||
             (vsf_acsl_timq_target != \null && queue->head == &vsf_acsl_timq_target->timer_node);
    assigns \result \from queue->head, vsf_acsl_timq_target;
    ensures queue->head == \null ==> \result == \null;
    ensures queue->head != \null ==> \result == vsf_acsl_timq_target;
*/
extern vsf_teda_t *__vsf_acsl_timq_peek(vsf_timer_queue_t *queue);

/*@ requires \valid(queue);
    requires vsf_acsl_timq_target != \null;
    requires queue->head == &vsf_acsl_timq_target->timer_node;
    requires queue->tail == &vsf_acsl_timq_target->timer_node;
    assigns queue->head \from \nothing;
    assigns queue->tail \from \nothing;
    assigns vsf_acsl_timq_target->timer_node \from \nothing;
    assigns \result \from vsf_acsl_timq_target;
    ensures queue->head == \null && queue->tail == \null;
    ensures vsf_acsl_timq_target->timer_node.prev == \null;
    ensures vsf_acsl_timq_target->timer_node.next == \null;
    ensures \result == vsf_acsl_timq_target;
*/
extern vsf_teda_t *__vsf_acsl_timq_dequeue(vsf_timer_queue_t *queue);

/*@ requires \valid(queue);
    requires \valid(teda);
    requires \separated(queue, teda);
    requires queue->head == \null && queue->tail == \null;
    assigns *queue, teda->timer_node;
    ensures queue->head == &teda->timer_node && queue->tail == &teda->timer_node;
    ensures teda->timer_node.prev == \null && teda->timer_node.next == \null;
*/
extern void __vsf_acsl_timq_insert(vsf_timer_queue_t *queue, vsf_teda_t *teda);

#define vsf_timq_peek(__queue, __teda) \
    ((__teda) = __vsf_acsl_timq_peek((__queue)))
#define vsf_timq_dequeue(__queue, __teda) \
    ((__teda) = __vsf_acsl_timq_dequeue((__queue)))
#define vsf_timq_insert(__queue, __teda) \
    __vsf_acsl_timq_insert((__queue), (__teda))

#include "kernel/vsf_eda.c"
