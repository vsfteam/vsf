#include "kernel_wp_common.h"

/*@ assigns \nothing;
    ensures \result == vsf_os_evtq_lookup((integer)priority);
*/
extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);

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

#include "kernel/vsf_evtq_array.c"
