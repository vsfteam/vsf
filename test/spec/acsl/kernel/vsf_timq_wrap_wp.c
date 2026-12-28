/* @acsl-json {"unit": "kernel_timq_wrap", "description": "Kernel timq & callback_timq wrap-around comparison WP/RTE + mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_timq_wrap.acsl", "-wp-rte", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["vsf_acsl_timq_insert_1", "vsf_acsl_callback_timq_insert_1"], "provers": "qed,alt-ergo,z3", "timeout": 8, "mutants": [{"name": "timq_teda_raw_cmp", "file": "source/kernel/vsf_timq_dlist.h", "old": "                vsf_teda_t, timer_node,                                         \\\n                (__queue),                                                      \\\n                (__teda),                                                       \\\n                ((vsf_systimer_tick_t)(_->due - (__teda)->due)                  \\\n                    <= ((vsf_systimer_tick_t)~(vsf_systimer_tick_t)0 >> 1)))", "new": "                vsf_teda_t, timer_node,                                         \\\n                (__queue),                                                      \\\n                (__teda),                                                       \\\n                _->due >= (__teda)->due)"}, {"name": "timq_callback_raw_cmp", "file": "source/kernel/vsf_timq_dlist.h", "old": "                vsf_callback_timer_t, timer_node,                               \\\n                (__queue),                                                      \\\n                (__timer),                                                      \\\n                ((vsf_systimer_tick_t)(_->due - (__timer)->due)                 \\\n                    <= ((vsf_systimer_tick_t)~(vsf_systimer_tick_t)0 >> 1)))", "new": "                vsf_callback_timer_t, timer_node,                               \\\n                (__queue),                                                      \\\n                (__timer),                                                      \\\n                _->due >= (__timer)->due)"}]} */
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR      ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE               VSF_KERNEL_CFG_TIMER_MODE_TICK
#include "kernel_wp_common.h"
#include "kernel/vsf_timq.h"

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    requires this_ptr->tail == \null ||
             (\valid(this_ptr->tail) && \separated(this_ptr->tail, this_ptr, node));
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next, this_ptr->tail->next;
    ensures node->next == \null;
    ensures this_ptr->tail == node;
    ensures \old(this_ptr->head) == \null ==> (this_ptr->head == node && node->prev == \null);
    ensures \old(this_ptr->head) != \null ==>
            (this_ptr->head == \old(this_ptr->head) &&
             node->prev == \old(this_ptr->tail) &&
             \old(this_ptr->tail)->next == node);
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr) && \valid((vsf_dlist_node_t *)this_ptr);
    requires \valid(node_nxt) && \valid(node);
    requires \separated(this_ptr, node_nxt, node);
    requires \separated((vsf_dlist_node_t *)this_ptr, node_nxt, node);
    assigns ((vsf_dlist_node_t *)this_ptr)->next, this_ptr->head,
            node_nxt->prev, node->prev, node->next;
    ensures node->next == node_nxt;
    ensures node_nxt->prev == node;
    ensures \old(((vsf_dlist_node_t *)this_ptr)->next) == node_nxt ==>
            (((vsf_dlist_node_t *)this_ptr)->next == node &&
             this_ptr->head == node &&
             node->prev == \null &&
             ((vsf_dlist_node_t *)this_ptr)->next != \null);
*/
extern void __vsf_dlist_insert_before_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node_nxt, vsf_dlist_node_t *node);

/*@ ghost static vsf_teda_t *vsf_acsl_existing_teda; */
/*@ ghost static vsf_callback_timer_t *vsf_acsl_existing_cb; */

/*@ requires \valid_read(vsf_acsl_existing_teda);
    requires node == &vsf_acsl_existing_teda->timer_node;
    assigns \nothing;
    ensures \result == vsf_acsl_existing_teda;
*/
extern vsf_teda_t *vsf_acsl_teda_of(vsf_dlist_node_t *node);

/*@ requires \valid_read(vsf_acsl_existing_cb);
    requires node == &vsf_acsl_existing_cb->timer_node;
    assigns \nothing;
    ensures \result == vsf_acsl_existing_cb;
*/
extern vsf_callback_timer_t *vsf_acsl_cb_of(vsf_dlist_node_t *node);

#undef __vsf_dlist_get_host
#define __vsf_dlist_get_host(__host_type, __member, __node_ptr)                 \
    _Generic(((__host_type *)0),                                                \
        vsf_teda_t *: vsf_acsl_teda_of(__node_ptr),                             \
        vsf_callback_timer_t *: vsf_acsl_cb_of(__node_ptr))

void vsf_acsl_timq_insert_1(vsf_timer_queue_t *queue, vsf_teda_t *existing, vsf_teda_t *item)
{
    /*@ ghost vsf_acsl_existing_teda = existing; */
    vsf_timq_insert(queue, item);
}

void vsf_acsl_callback_timq_insert_1(vsf_timer_queue_t *queue, vsf_callback_timer_t *existing, vsf_callback_timer_t *item)
{
    /*@ ghost vsf_acsl_existing_cb = existing; */
    vsf_callback_timq_insert(queue, item);
}
