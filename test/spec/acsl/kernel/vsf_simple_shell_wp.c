/* @acsl-json {"unit": "kernel_simple_shell", "description": "Simple shell bmpevt_wait_for evt forwarding / polling_state reset and __vsf_yield evt check WP/RTE + mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_simple_shell.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_bmpevt_pend", "__vsf_bmpevt_wait_for", "__vsf_yield"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "simple_bmpevt_hardcode_poll_evt", "file": "source/kernel/shell/simple/vsf_simple_bmpevt.c", "old": "            result = vsf_eda_bmpevt_poll(   bmpevt_ptr,\n                                        (vsf_bmpevt_pender_t *)pender_ptr,\n                                        evt);", "new": "            result = vsf_eda_bmpevt_poll(   bmpevt_ptr,\n                                        (vsf_bmpevt_pender_t *)pender_ptr,\n                                        VSF_EVT_SYNC_POLL);"}, {"name": "simple_bmpevt_reset_only_on_get", "file": "source/kernel/shell/simple/vsf_simple_bmpevt.c", "old": "            if (VSF_SYNC_PENDING != result) {", "new": "            if (VSF_SYNC_GET == result) {"}, {"name": "simple_yield_ignore_evt_check", "file": "source/kernel/shell/simple/vsf_simple_task.c", "old": "            if (VSF_EVT_YIELD == vsf_eda_get_cur_evt()) {\n                vsf_eda_polling_state_set(eda, VSF_APP_STATE_YIELD);\n            } else {\n                result = VSF_EVT_NONE;\n            }", "new": "            vsf_eda_polling_state_set(eda, VSF_APP_STATE_YIELD);"}]} */
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   DISABLED
#include "kernel_wp_common.h"
#include "kernel/shell/simple/vsf_simple.h"

/*@ ghost extern vsf_eda_t *vsf_acsl_cur_eda; */
/*@ ghost extern vsf_evt_t vsf_acsl_cur_evt; */
/*@ ghost extern vsf_evt_t vsf_acsl_last_poll_evt; */
/*@ ghost extern int vsf_acsl_yield_posted; */

/*@ assigns \result \from vsf_acsl_cur_eda;
    ensures \result == vsf_acsl_cur_eda;
*/
extern vsf_eda_t *vsf_eda_get_cur(void);

/*@ assigns \nothing;
    ensures \result == vsf_acsl_cur_evt;
*/
extern vsf_evt_t vsf_eda_get_cur_evt(void);

/*@ requires \valid_read(pthis);
    assigns \nothing;
    ensures \result <==> (pthis->flag.feature.user_bits != 0);
*/
extern bool vsf_eda_polling_state_get(vsf_eda_t *pthis);

/*@ requires \valid(pthis);
    assigns pthis->flag.feature;
    ensures state ==> (pthis->flag.feature.user_bits == 1);
    ensures !state ==> (pthis->flag.feature.user_bits == 0);
*/
extern void vsf_eda_polling_state_set(vsf_eda_t *pthis, bool state);

/*@ requires \valid_read(pthis);
    assigns \nothing;
    ensures \result <==> (pthis->flag.feature.is_stack_owner != 0);
*/
extern bool vsf_eda_is_stack_owner(vsf_eda_t *pthis);

/*@ requires \valid(this_ptr);
    requires adapter_count <= 32;
    assigns *this_ptr;
*/
extern vsf_err_t vsf_eda_bmpevt_init(vsf_bmpevt_t *this_ptr, uint_fast8_t adapter_count);

/*@ requires \valid(this_ptr);
    requires \valid(pender);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_NOT_READY || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_eda_bmpevt_pend(vsf_bmpevt_t *this_ptr, vsf_bmpevt_pender_t *pender, vsf_timeout_tick_t time_out);

/*@ requires \valid(this_ptr);
    requires \valid(pender);
    assigns vsf_acsl_last_poll_evt;
    ensures vsf_acsl_last_poll_evt == evt;
    ensures evt == VSF_EVT_TIMER ==> \result == VSF_SYNC_TIMEOUT;
    ensures evt == VSF_EVT_SYNC_CANCEL ==> \result == VSF_SYNC_CANCEL;
    ensures \result == VSF_SYNC_PENDING || \result == VSF_SYNC_GET ||
            \result == VSF_SYNC_CANCEL || \result == VSF_SYNC_TIMEOUT;
*/
extern vsf_sync_reason_t vsf_eda_bmpevt_poll(vsf_bmpevt_t *this_ptr, vsf_bmpevt_pender_t *pender, vsf_evt_t evt);

/*@ assigns vsf_acsl_yield_posted;
    ensures vsf_acsl_yield_posted == 1;
*/
extern void __vsf_eda_yield(void);

#include "kernel/shell/simple/vsf_simple_bmpevt.c"
#include "kernel/shell/simple/vsf_simple_task.c"
