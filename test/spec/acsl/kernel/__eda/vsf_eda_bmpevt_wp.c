#include "kernel_wp_common.h"

#define __EDA_GADGET__

/*@ assigns \nothing;
    ensures \result == vsf_cur_eda_ref;
*/
extern vsf_eda_t *vsf_eda_get_cur(void);

/*@ requires \valid(pthis);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns \nothing;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ requires \valid(pthis);
    assigns \nothing;
*/
extern vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout);

/*@ requires \valid(pthis);
    requires vsf_acsl_cur_prio <= VSF_ACSL_PRIO_SCHED_MAX;
    requires vsf_acsl_sched_prio <= VSF_ACSL_PRIO_INT_MASK;
    assigns vsf_acsl_sched_prio, pthis->cur_union;
    ensures pthis->cur_union.bits.cur == 0;
    ensures vsf_acsl_sched_prio == \old(vsf_acsl_sched_prio);
*/
extern void vsf_eda_sync_force_reset(vsf_sync_t *pthis);

/*@ requires eda == \null || \valid(eda);
    assigns \nothing;
    ensures \result == eda || \result == vsf_cur_eda_ref;
*/
extern vsf_eda_t *__vsf_eda_sync_set_timeout(vsf_eda_t *eda, vsf_timeout_tick_t timeout);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->next == \null;
    ensures this_ptr->tail == node;
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->prev == \null && node->next == \null;
    ensures (\old(this_ptr->head) == node && \old(this_ptr->tail) == node)
        ==> (this_ptr->head == \null && this_ptr->tail == \null);
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

#include "kernel/__eda/vsf_eda_bmpevt.c"
