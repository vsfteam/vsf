/* @acsl-json {"unit": "kernel_eda_slist_queue", "description": "Kernel EDA singly-linked message queue WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/kernel/vsf_eda_slist_queue.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_eda_slist_queue_enqueue", "__vsf_eda_slist_queue_dequeue", "vsf_eda_slist_queue_init"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "slist_queue_drop_dequeue_op", "file": "source/kernel/vsf_eda_slist_queue.c", "old": "    pthis->use_as__vsf_eda_queue_t.op.dequeue = __vsf_eda_slist_queue_dequeue;", "new": "    pthis->use_as__vsf_eda_queue_t.op.dequeue = NULL;"}, {"name": "slist_queue_corrupt_tail", "file": "source/kernel/vsf_eda_slist_queue.c", "old": "    vsf_slist_queue_enqueue(__vsf_eda_slist_node_wrapper, node,\n                            &((vsf_eda_slist_queue_t *)pthis)->queue,\n                            (__vsf_eda_slist_node_wrapper *)node);", "new": "    ((vsf_eda_slist_queue_t *)pthis)->queue.head.next = node;"}]} */
#include "kernel_wp_common.h"

/*@ requires \valid(pthis);
    requires max > 0;
    assigns pthis->use_as__vsf_sync_t.cur_union,
            pthis->use_as__vsf_sync_t.max_union,
            pthis->use_as__vsf_sync_t.pending_list,
            pthis->eda_rx;
    ensures \result == VSF_ERR_NONE;
    ensures pthis->use_as__vsf_sync_t.cur_union.cur_value == 0;
    ensures pthis->use_as__vsf_sync_t.max_union.max_value == (uint16_t)max;
    ensures pthis->use_as__vsf_sync_t.pending_list.head == \null;
    ensures pthis->use_as__vsf_sync_t.pending_list.tail == \null;
    ensures pthis->eda_rx == \null;
*/
extern vsf_err_t vsf_eda_queue_init(vsf_eda_queue_t *pthis, uint_fast16_t max);

#include "kernel/vsf_eda_slist_queue.c"
