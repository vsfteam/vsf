/* @acsl-json {"unit": "kernel_thread_signal", "description": "Thread signal deferral, setjmp pos refresh, and interrupt-protected pending mask WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_thread_signal.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_thread_check_signal", "__vsf_thread_wait", "vsf_thread_signal", "vsf_thread_signal_ctrl"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "thread_wait_drop_sig_pending_protect", "file": "source/kernel/task/vsf_thread.c", "old": "            if (!pthis->sig_enable) {\n                vsf_protect_t orig = vsf_protect_int();\n                    pthis->sig_pending |= (VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1\n                        << (int)(uintptr_t)vsf_eda_get_cur_msg();\n                vsf_unprotect_int(orig);", "new": "            if (!pthis->sig_enable) {\n                pthis->sig_pending |= (VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1\n                    << (int)(uintptr_t)vsf_eda_get_cur_msg();"}, {"name": "thread_wait_stale_cb_pos", "file": "source/kernel/task/vsf_thread.c", "old": "#       if VSF_KERNEL_CFG_THREAD_SIGNAL == ENABLED\n    while (true) {\n        if (pthis->sig_enable) {\n            __vsf_thread_check_signal(pthis);\n        }\n#       endif\n        cb->pos = &pos;", "new": "    cb->pos = &pos;\n#       if VSF_KERNEL_CFG_THREAD_SIGNAL == ENABLED\n    while (true) {\n        if (pthis->sig_enable) {\n            __vsf_thread_check_signal(pthis);\n        }\n#       endif"}, {"name": "thread_wait_ignore_enabled_signal", "file": "source/kernel/task/vsf_thread.c", "old": "        else if (VSF_EVT_SIGNAL == curevt) {\n            if (!pthis->sig_enable) {\n                vsf_protect_t orig = vsf_protect_int();\n                    pthis->sig_pending |= (VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1\n                        << (int)(uintptr_t)vsf_eda_get_cur_msg();\n                vsf_unprotect_int(orig);\n            } else if (pthis->sighandler != NULL) {\n                pthis->sighandler(pthis, (int)(uintptr_t)vsf_eda_get_cur_msg());\n            }\n            continue;\n        } else {\n            break;\n        }", "new": "        else if (!pthis->sig_enable && (VSF_EVT_SIGNAL == curevt)) {\n            pthis->sig_pending |= (VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1\n                << (int)(uintptr_t)vsf_eda_get_cur_msg();\n            continue;\n        } else {\n            break;\n        }"}, {"name": "thread_signal_inverted_evt_list_check", "file": "source/kernel/task/vsf_thread.c", "old": "        ||  !vsf_slist_queue_is_empty(&thread->evt_list)", "new": "        ||  vsf_slist_queue_is_empty(&thread->evt_list)"}]} */
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL                ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T         uint64_t
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            DISABLED
#define VSF_KERNEL_CFG_THREAD_STACK_CHECK           DISABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       DISABLED

#define __VSF_THREAD_CLASS_IMPLEMENT
#include "kernel_wp_common.h"
#define __VSF_THREAD_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/task/vsf_thread.h"

/*@ ghost extern vsf_thread_cb_t *vsf_acsl_wait_cb; */
/*@ ghost extern int vsf_acsl_wait_step; */
/*@ ghost extern int vsf_acsl_cur_sig; */
/*@ ghost extern unsigned char vsf_acsl_wait_sig_enable; */
/*@ ghost extern unsigned char vsf_acsl_require_int_mask; */

/*@ ghost extern unsigned char vsf_acsl_post_called; */
/*@ ghost extern vsf_eda_t *vsf_acsl_post_eda; */
/*@ ghost extern vsf_evt_t vsf_acsl_post_evt; */
/*@ ghost extern void *vsf_acsl_post_msg; */

/*@ requires \valid((char *)env);
    requires vsf_acsl_wait_cb != \null ==>
             (vsf_acsl_wait_cb->pos != \null && \valid(vsf_acsl_wait_cb->pos));
    requires 0 <= vsf_acsl_wait_step <= 2;
    requires vsf_acsl_wait_sig_enable == 0 || vsf_acsl_wait_sig_enable == 1;
    assigns vsf_acsl_wait_cb->pos, vsf_acsl_wait_step, vsf_acsl_require_int_mask;
    ensures vsf_acsl_wait_cb != \null ==> vsf_acsl_wait_cb->pos == \null;
    ensures vsf_acsl_wait_step == \old(vsf_acsl_wait_step) + 1;
    behavior step_suspend:
        assumes vsf_acsl_wait_step == 0;
        ensures \result == 0;
        ensures vsf_acsl_require_int_mask == 0;
    behavior step_signal:
        assumes vsf_acsl_wait_step == 1;
        ensures \result == VSF_EVT_SIGNAL;
        ensures vsf_acsl_require_int_mask == (vsf_acsl_wait_sig_enable == 0 ? 1 : 0);
    behavior step_wakeup:
        assumes vsf_acsl_wait_step == 2;
        ensures \result == VSF_EVT_USER;
        ensures vsf_acsl_require_int_mask == 0;
    complete behaviors;
    disjoint behaviors;
*/
extern int __vsf_acsl_setjmp(void *env);

/*@ requires \valid((char *)env);
    assigns \nothing;
*/
extern void __vsf_acsl_longjmp(void *env, int val);

#define VSF_ARCH_SETJMP(__env)      __vsf_acsl_setjmp((void *)(__env))
#define VSF_ARCH_LONGJMP(__env, v)  __vsf_acsl_longjmp((void *)(__env), (v))

/*@ assigns \nothing;
    ensures \result == vsf_os_evtq_lookup((integer)priority);
*/
extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);

/*@ assigns \nothing;
    ensures \result == vsf_cur_eda_ref;
*/
extern vsf_eda_t *vsf_eda_get_cur(void);

/*@ requires vsf_acsl_require_int_mask == 0 ||
             vsf_acsl_mask_prio == VSF_ACSL_PRIO_INT_MASK;
    requires 0 <= vsf_acsl_cur_sig < 8;
    assigns vsf_acsl_require_int_mask;
    ensures vsf_acsl_require_int_mask == 0;
    ensures (int)(uintptr_t)\result == vsf_acsl_cur_sig;
*/
extern void *vsf_eda_get_cur_msg(void);

/*@ requires \valid(this_ptr);
    assigns vsf_acsl_post_called, vsf_acsl_post_eda, vsf_acsl_post_evt, vsf_acsl_post_msg;
    ensures vsf_acsl_post_called == 1;
    ensures vsf_acsl_post_eda == this_ptr;
    ensures vsf_acsl_post_evt == evt;
    ensures vsf_acsl_post_msg == msg;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_evt_msg(vsf_eda_t *this_ptr, vsf_evt_t evt, void *msg);

#include "kernel/task/vsf_thread.c"
