/* @acsl-json {"unit": "kernel_eda_queue_sync", "description": "Kernel EDA queue rollback, ISR notification/post ordering, sched lock balance, and cross-EDA !is_ready sync timeout WP/RTE + mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/__eda/vsf_eda_queue_calls.acsl,test/spec/acsl/kernel/__eda/vsf_eda_queue.acsl", "-acsl-import-keep-unused-symbols", "-inline-calls", "__vsf_eda_queue_notify", "-wp-no-volatile", "-wp-rte", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["__vsf_eda_sync_set_timeout", "__vsf_eda_queue_dequeue", "____vsf_eda_queue_enqueue", "vsf_eda_queue_send_get_reason", "__vsf_eda_queue_notify_for_isr", "vsf_eda_queue_send_isr", "vsf_eda_queue_recv_isr"], "mutants": [{"name": "sync_cross_timeout_always_defer", "file": "source/kernel/__eda/vsf_eda_sync.c", "old": "        if (eda->is_ready) {\n            eda->flag.state.is_to_set_due = true;\n            ((vsf_teda_t *)eda)->due = vsf_systimer_get_tick() + timeout;\n        } else {\n            vsf_teda_set_timer_ex((vsf_teda_t *)eda, timeout);\n        }", "new": "        eda->flag.state.is_to_set_due = true;\n        ((vsf_teda_t *)eda)->due = vsf_systimer_get_tick() + timeout;"}, {"name": "queue_send_get_reason_leak_sched", "file": "source/kernel/__eda/vsf_eda_queue.c", "old": "            } else {\n                pthis->tx_processing = false;\n                vsf_unprotect_sched(origlevel);\n            }", "new": "            } else {\n                pthis->tx_processing = false;\n            }"}, {"name": "queue_send_isr_dec_missing_post_first", "file": "source/kernel/__eda/vsf_eda_queue.c", "old": "            if (pthis->op.enqueue(pthis, node)) {\n#if VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN == ENABLED\n                pthis->cur_union.bits.cur++;\n#else\n                pthis->cur_union.cur_value++;\n#endif\n            } else {\n                err = VSF_ERR_NOT_READY;\n            }", "new": "            if (pthis->op.enqueue(pthis, node)) {\n#if VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN == ENABLED\n                pthis->cur_union.bits.cur++;\n#else\n                pthis->cur_union.cur_value++;\n#endif\n            } else {\n                pthis->cur_union.bits.cur++;\n                err = VSF_ERR_NOT_READY;\n            }"}, {"name": "queue_recv_isr_corrupt_cnt_on_fail", "file": "source/kernel/__eda/vsf_eda_queue.c", "old": "                err = VSF_ERR_NOT_READY;\n            }\n        }\n    }\n    __vsf_eda_queue_unprotect(origlevel);\n    return err;\n}\n#endif\n\n#endif      // VSF_KERNEL_CFG_SUPPORT_SYNC", "new": "                pthis->readable_cnt--;\n                err = VSF_ERR_NOT_READY;\n            }\n        }\n    }\n    __vsf_eda_queue_unprotect(origlevel);\n    return err;\n}\n#endif\n\n#endif      // VSF_KERNEL_CFG_SUPPORT_SYNC"}]} */
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY  ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER    ENABLED
#define VSF_EDA_QUEUE_CFG_SUPPORT_ISR            ENABLED
#define VSF_KERNEL_CFG_QUEUE_MULTI_TX_EN         ENABLED
#define VSF_KERNEL_CFG_QUEUE_HAS_RX_NOTIFIED     ENABLED
#define VSF_EDA_QUEUE_CFG_REGION                 DISABLED
#define VSF_KERNEL_CFG_TIMER_MODE                VSF_KERNEL_CFG_TIMER_MODE_TICK
#include "../kernel_wp_common.h"

typedef struct vsf_local_t {
    vsf_teda_t        task;
    vsf_prio_t        highest_prio;
} vsf_local_t;

static vsf_local_t __vsf_eda;

/*@ ghost unsigned int vsf_acsl_teda_timer_armed = 0; */
/*@ ghost unsigned int vsf_acsl_notify_called = 0; */
/*@ ghost unsigned int vsf_acsl_post_evt_msg_calls = 0; */
/*@ ghost unsigned int vsf_acsl_op_enqueue_calls = 0; */
/*@ ghost unsigned int vsf_acsl_op_dequeue_calls = 0; */
/*@ ghost vsf_systimer_tick_t vsf_acsl_tick_now = 100; */
/*@ ghost vsf_err_t vsf_acsl_post_evt_msg_ret = VSF_ERR_NONE; */
/*@ ghost bool vsf_acsl_op_enqueue_ok = true; */
/*@ ghost bool vsf_acsl_op_dequeue_ok = true; */
/*@ ghost vsf_eda_t *vsf_acsl_cur_eda_ptr = 0; */
/*@ ghost vsf_eda_t *vsf_acsl_tx_eda = 0; */

/*@ requires vsf_acsl_op_enqueue_calls < 0xFFFFFFFFU;
    assigns vsf_acsl_op_enqueue_calls;
    ensures vsf_acsl_op_enqueue_calls == \old(vsf_acsl_op_enqueue_calls) + 1;
    ensures \result == vsf_acsl_op_enqueue_ok;
*/
extern bool vsf_acsl_queue_enqueue_op(vsf_eda_queue_t *pthis, void *node);

/*@ requires vsf_acsl_op_dequeue_calls < 0xFFFFFFFFU;
    requires \valid(node);
    assigns vsf_acsl_op_dequeue_calls, *node;
    ensures vsf_acsl_op_dequeue_calls == \old(vsf_acsl_op_dequeue_calls) + 1;
    ensures \result == vsf_acsl_op_dequeue_ok;
*/
extern bool vsf_acsl_queue_dequeue_op(vsf_eda_queue_t *pthis, void **node);

/*@ requires \valid(pthis);
    requires vsf_acsl_teda_timer_armed < 0xFFFFFFFFU;
    assigns vsf_acsl_teda_timer_armed, pthis->due, pthis->use_as__vsf_eda_t.flag;
    ensures vsf_acsl_teda_timer_armed == \old(vsf_acsl_teda_timer_armed) + 1;
    ensures pthis->due == (vsf_systimer_tick_t)(vsf_acsl_tick_now + tick);
    ensures pthis->use_as__vsf_eda_t.flag.state.is_timed;
    ensures pthis->use_as__vsf_eda_t.flag.state.is_limitted ==
            \old(pthis->use_as__vsf_eda_t.flag.state.is_limitted);
    ensures pthis->use_as__vsf_eda_t.flag.state.is_to_set_due ==
            \old(pthis->use_as__vsf_eda_t.flag.state.is_to_set_due);
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick);

/*@ requires \valid(pthis);
    assigns pthis->use_as__vsf_eda_t.flag;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_tick_now;
*/
extern vsf_systimer_tick_t vsf_systimer_get_tick(void);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_cur_eda_ptr;
*/
extern vsf_eda_t *vsf_eda_get_cur(void);

/*@ requires pthis != \null || vsf_acsl_cur_eda_ptr != \null;
    assigns \nothing;
    ensures \result == (pthis != \null ? pthis : vsf_acsl_cur_eda_ptr);
*/
static vsf_eda_t *__vsf_eda_get_valid_eda(vsf_eda_t *pthis)
{
    return pthis != NULL ? pthis : vsf_eda_get_cur();
}

/*@ requires pthis != \null;
    requires vsf_acsl_post_evt_msg_calls < 0xFFFFFFFFU;
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns vsf_acsl_post_evt_msg_calls;
    ensures vsf_acsl_post_evt_msg_calls == \old(vsf_acsl_post_evt_msg_calls) + 1;
    ensures \result == vsf_acsl_post_evt_msg_ret;
    ensures vsf_acsl_mask_prio == \old(vsf_acsl_mask_prio);
*/
extern vsf_err_t vsf_eda_post_evt_msg(vsf_eda_t *pthis, vsf_evt_t evt, void *msg);

/*@ requires \valid(eda);
    requires vsf_acsl_mask_prio == VSF_ACSL_PRIO_IDLE ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_evtq_post_evt_ex(vsf_eda_t *eda, vsf_evt_t evt, bool force);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_post_evt_ex(vsf_eda_t *eda, vsf_evt_t evt, bool force);

/*@ requires \valid(eda);
    assigns eda->cur_priority;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_set_priority(vsf_eda_t *eda, vsf_prio_t priority);

/*@ requires \valid_read(eda);
    assigns \nothing;
*/
extern vsf_prio_t __vsf_eda_get_cur_priority(vsf_eda_t *eda);

/*@ assigns \nothing; */
extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);

/*@ requires \valid(pthis); assigns \nothing; */
extern vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority);

/*@ requires \false; assigns \nothing; */
extern void vsf_kernel_err_report(enum vsf_kernel_error_t err);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    assigns *this_ptr, *node;
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    assigns *this_ptr;
    ensures \result == \null || \valid(\result);
*/
extern vsf_dlist_node_t *__vsf_dlist_remove_head_imp(vsf_dlist_t *this_ptr);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    assigns *this_ptr, *node;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node_nxt);
    requires \valid(node);
    assigns *this_ptr, *node_nxt, *node;
*/
extern void __vsf_dlist_insert_before_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node_nxt, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    assigns \nothing;
*/
extern bool __vsf_dlist_is_in_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

#define __EDA_GADGET__
#include "kernel/__eda/vsf_eda_sync.c"
#include "kernel/__eda/vsf_eda_queue.c"
#undef __EDA_GADGET__
