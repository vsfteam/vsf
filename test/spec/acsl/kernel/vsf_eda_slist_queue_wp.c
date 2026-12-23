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
