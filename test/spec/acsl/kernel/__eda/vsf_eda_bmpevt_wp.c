/* @acsl-json {"unit": "kernel_eda_bmpevt", "description": "Kernel bitmap event group WP/RTE + bitmask/sched-lock mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/__eda/vsf_eda_bmpevt.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["__vsf_eda_bmpevt_remove_pender", "__vsf_eda_bmpevt_poll", "__vsf_eda_bmpevt_post_evt", "__vsf_eda_bmpevt_cancel_start", "__vsf_eda_bmpevt_poll_start", "vsf_eda_bmpevt_init", "vsf_eda_bmpevt_reset", "vsf_eda_bmpevt_cancel", "vsf_eda_bmpevt_set", "vsf_eda_bmpevt_pend"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "bmpevt_drop_pending_bits", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "old": "    vsf_protect_t lock_status = vsf_protect_sched();\n        this_ptr->value |= mask;\n    vsf_unprotect_sched(lock_status);", "new": "    vsf_protect_t lock_status = vsf_protect_sched();\n        this_ptr->value = mask;\n    vsf_unprotect_sched(lock_status);"}, {"name": "bmpevt_pend_leak_sched_lock", "file": "source/kernel/__eda/vsf_eda_bmpevt.c", "old": "    if (pender->mask & this_ptr->cancelled_value) {\n        vsf_unprotect_sched(orig);\n        return VSF_ERR_FAIL;\n    }", "new": "    if (pender->mask & this_ptr->cancelled_value) {\n        return VSF_ERR_FAIL;\n    }"}]} */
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
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ lemma vsf_acsl_lsl1_step:
      \forall integer k; 0 <= k ==> (1 << (k + 1)) == 2 * (1 << k);
*/

#include "kernel/__eda/vsf_eda_bmpevt.c"
