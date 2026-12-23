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
