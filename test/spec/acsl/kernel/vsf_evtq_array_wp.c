/* @acsl-json {"unit": "kernel_evtq_array", "description": "Kernel ring-buffer event queue WP/RTE + priority-lattice mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_evtq_array.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_evtq_on_eda_init", "__vsf_eda_terminate", "vsf_evtq_on_eda_fini", "vsf_evtq_init", "__vsf_evtq_post", "vsf_evtq_post_evt_ex", "vsf_evtq_post_evt", "vsf_evtq_post_msg", "vsf_evtq_post_evt_msg", "vsf_evtq_is_empty"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "evtq_array_leak_int_mask", "file": "source/kernel/vsf_evtq_array.c", "old": "    if (eda->evt_cnt && eda->flag.state.is_limitted && !force) {\n        vsf_unprotect_int(orig);\n        return VSF_ERR_FAIL;\n    }", "new": "    if (eda->evt_cnt && eda->flag.state.is_limitted && !force) {\n        return VSF_ERR_FAIL;\n    }"}, {"name": "evtq_array_corrupt_tail", "file": "source/kernel/vsf_evtq_array.c", "old": "    evtq->tail = tail_next;", "new": "    evtq->tail = tail;"}]} */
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
