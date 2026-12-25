/* @acsl-json {"unit": "kernel_eda_callback_add", "description": "Cancelled callback timer due == 0 guard in VSF_KERNEL_EVT_CALLBACK_TIMER_ADD WP/RTE + revert mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_eda_callback_add.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vsf_get_cur_evtq", "__vsf_evtq_get_cur_ctx", "vsf_eda_get_cur_msg", "__vsf_kernel_evthandler"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "callback_timer_add_drop_due_zero_guard", "file": "source/kernel/vsf_eda.c", "old": "            if (0 == timer->due) {\n                break;\n            }", "new": ""}]} */
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR      ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE               VSF_KERNEL_CFG_TIMER_MODE_TICK
#include "vsf_eda_wp.c"
