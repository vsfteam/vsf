/* @acsl-json {"unit": "kernel_evtq_list", "description": "Kernel dynamic-priority list event queue WP/RTE + priority-lattice mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_evtq_list.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_eda_update_priotiry", "__vsf_eda_get_cur_priority", "__vsf_eda_set_priority_ex", "__vsf_eda_set_priority", "__vsf_eda_set_base_priority", "vsf_evtq_on_eda_init", "vsf_evtq_init", "__vsf_evtq_post", "vsf_evtq_post_evt_ex", "vsf_evtq_post_evt", "vsf_evtq_post_msg", "vsf_evtq_post_evt_msg", "vsf_evtq_is_empty"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "evtq_list_leak_int_mask", "file": "source/kernel/vsf_evtq_list.c", "old": "    if (eda->flag.state.is_limitted && eda->is_ready && !force) {\n        vsf_unprotect_int(orig);\n        __vsf_os_free_evt_node(node);\n        return VSF_ERR_FAIL;\n    }", "new": "    if (eda->flag.state.is_limitted && eda->is_ready && !force) {\n        __vsf_os_free_evt_node(node);\n        return VSF_ERR_FAIL;\n    }"}, {"name": "evtq_list_drop_is_ready", "file": "source/kernel/vsf_evtq_list.c", "old": "    if (!eda->is_ready) {\n        eda->is_ready = true;\n        vsf_dlist_queue_enqueue(vsf_eda_t, rdy_node,\n                    &evtq->rdy_list,\n                    eda);", "new": "    if (!eda->is_ready) {\n        vsf_dlist_queue_enqueue(vsf_eda_t, rdy_node,\n                    &evtq->rdy_list,\n                    eda);"}]} */
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER          ENABLED
#include "kernel_wp_common.h"

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_teda_set_due_ex(vsf_teda_t *pthis, vsf_systimer_tick_t due);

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

/*@ assigns \nothing;
    ensures \result == vsf_evt_node_alloc_ref;
*/
extern vsf_evt_node_t *__vsf_os_alloc_evt_node(void);

/*@ requires node == \null || \valid(node);
    assigns \nothing;
*/
extern void __vsf_os_free_evt_node(vsf_evt_node_t *node);

/*@ requires \valid(pthis);
    assigns \nothing;
*/
extern void __vsf_eda_on_terminate(vsf_eda_t *pthis);

/*@ requires \valid(pthis);
    assigns \nothing;
*/
extern void __vsf_dispatch_evt(vsf_eda_t *pthis, vsf_evt_t evt);

/*@ assigns \nothing;
    ensures \result == vsf_cur_eda_ref;
*/
extern vsf_eda_t *vsf_eda_get_cur(void);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->next == \null;
    ensures this_ptr->tail == node;
    ensures \old(this_ptr->head) == \null ==> this_ptr->head == node;
    ensures \old(this_ptr->head) != \null ==> this_ptr->head == \old(this_ptr->head);
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->prev == \null && node->next == \null;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

#include "kernel/vsf_evtq_list.c"
