#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump(void);

/* --- Case 0: vsf_pt_yield() --- */
dcl_vsf_pt(unit_pt_t)
def_vsf_pt(unit_pt_t,
    def_params(
        vsf_evt_t before_evt;
        vsf_evt_t after_evt;
        bool done;
    )
)

implement_vsf_pt(unit_pt_t)
{
    vsf_pt_begin();
    vsf_this.before_evt = vsf_eda_get_cur_evt();
    vsf_pt_yield();
    vsf_this.after_evt = vsf_eda_get_cur_evt();
    vsf_this.done = true;
    vsf_pt_end();
}

/* --- Case 1: vsf_fsm_begin/end and privilege_body --- */
def_simple_fsm(unit_fsm_be_t,
    def_params(
        uint32_t trace;
        bool done;
    )
)
implement_vsf_fsm(unit_fsm_be_t)
    def_states(FSM_BE_ST_A, FSM_BE_ST_B)
    vsf_fsm_begin()
        vsf_state(FSM_BE_ST_A,
            vsf_this.trace |= 0x01u;
            transfer_to(FSM_BE_ST_B);
        )
        vsf_state(FSM_BE_ST_B,
            vsf_this.trace |= 0x02u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    vsf_fsm_end()

def_simple_fsm(unit_fsm_priv_t,
    def_params(
        uint32_t trace;
        bool done;
    )
)
implement_vsf_fsm(unit_fsm_priv_t)
    def_states(FSM_PRIV_ST_0, FSM_PRIV_ST_1)
    vsf_task_begin();
    if (NULL == vsf_pthis) {
        return fsm_rt_err;
    }
    privilege_body(
        vsf_state(FSM_PRIV_ST_0,
            vsf_this.trace |= 0x10u;
            transfer_to(FSM_PRIV_ST_1);
        )
        vsf_state(FSM_PRIV_ST_1,
            vsf_this.trace |= 0x20u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    )

/* --- Case 2: vsf_task_call_sub & top-frame __vsf_eda_return restoration --- */
dcl_vsf_task(unit_sub_task_t)
def_vsf_task(unit_sub_task_t,
    def_params(
        uint32_t calls;
    )
)

implement_vsf_task(unit_sub_task_t)
{
    vsf_task_begin();
    vsf_this.calls++;
    vsf_eda_return(0x5A5Au);
    vsf_task_end();
}

dcl_vsf_task(unit_parent_task_t)
def_vsf_task(unit_parent_task_t,
    def_params(
        vsf_task(unit_sub_task_t) sub;
        uint8_t step;
        uintptr_t ret_val;
        bool done;
    )
)

implement_vsf_task(unit_parent_task_t)
{
    vsf_task_begin();
    switch (vsf_this.step) {
    case 0:
        vsf_this.step = 1;
        vsf_task_call_sub(vsf_task_func(unit_sub_task_t), &vsf_this.sub);
        break;
    case 1:
        vsf_this.ret_val = vsf_eda_get_return_value();
        vsf_this.done = true;
        vsf_eda_return();
        break;
    }
    vsf_task_end();
}

static bool __top_eda_returned;
static uintptr_t __top_eda_ret_val;
static uint32_t __top_eda_user_evts;

static void __sub_eda_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    (void)evt;
    vsf_eda_return(0xCAFEu);
}

static void __top_eda_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        VSF_ASSERT(VSF_ERR_NONE == vsf_eda_target_set((uintptr_t)&__top_eda_ret_val));
        VSF_ASSERT(VSF_ERR_NONE == __vsf_eda_call_eda((uintptr_t)__sub_eda_fn, (uintptr_t)NULL, 0));
    } else if (evt == VSF_EVT_RETURN) {
        __top_eda_returned = true;
        __top_eda_ret_val = vsf_eda_get_return_value();
    } else if (evt == VSF_EVT_USER) {
        __top_eda_user_evts++;
    }
}

static void __vsf_test_task_macros_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* vsf_pt_yield must return and resume on VSF_EVT_YIELD */
        vsf_kernel_unit_boot();
        static unit_pt_t pt;
        memset(&pt, 0, sizeof(pt));
        init_vsf_pt(unit_pt_t, &pt, 0);
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, pt.done);
        VSF_TEST_ASSERT_EQ_CTX(runner, (int)pt.before_evt, (int)VSF_EVT_INIT);
        VSF_TEST_ASSERT_EQ_CTX(runner, (int)pt.after_evt, (int)VSF_EVT_YIELD);
    } else if (case_idx == 1u) {
        /* vsf_fsm_begin/vsf_fsm_end and privilege_body macros */
        vsf_kernel_unit_boot();
        static unit_fsm_be_t fsm_be;
        static unit_fsm_priv_t fsm_priv;
        memset(&fsm_be, 0, sizeof(fsm_be));
        memset(&fsm_priv, 0, sizeof(fsm_priv));

        start_vsf_fsm(unit_fsm_be_t, &fsm_be, 0);
        start_vsf_fsm(unit_fsm_priv_t, &fsm_priv, 0);
        vsf_kernel_unit_pump();

        VSF_TEST_ASSERT_CTX(runner, fsm_be.done);
        VSF_TEST_ASSERT_EQ_CTX(runner, fsm_be.trace, 0x03u);
        VSF_TEST_ASSERT_CTX(runner, fsm_priv.done);
        VSF_TEST_ASSERT_EQ_CTX(runner, fsm_priv.trace, 0x30u);
    } else if (case_idx == 2u) {
        /* vsf_task_call_sub and top-frame __vsf_eda_return evthandler restoration */
        vsf_kernel_unit_boot();

        static unit_parent_task_t parent_task;
        memset(&parent_task, 0, sizeof(parent_task));
#if VSF_KERNEL_CFG_EDA_SUBCALL_HAS_RETURN_VALUE == ENABLED
        init_vsf_task(unit_parent_task_t, &parent_task, 0);
#else
        {
            vsf_eda_cfg_t tcfg = {
                .fn.evthandler = (vsf_eda_evthandler_t)vsf_task_func(unit_parent_task_t),
                .priority = 0,
                .target = (uintptr_t)&parent_task.param,
            };
            prepare_vsf_task(unit_parent_task_t, &parent_task.param);
            vsf_task_start(&parent_task.use_as__vsf_task_t, &tcfg);
        }
#endif
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, parent_task.done);
        VSF_TEST_ASSERT_EQ_CTX(runner, parent_task.sub.calls, 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, parent_task.ret_val, (uintptr_t)0x5A5Au);

        static vsf_eda_t top_eda;
        memset(&top_eda, 0, sizeof(top_eda));
        __top_eda_returned = false;
        __top_eda_ret_val = 0u;
        __top_eda_user_evts = 0u;

        vsf_eda_cfg_t cfg = { 0 };
        cfg.priority = 0;
        cfg.fn.evthandler = __top_eda_fn;
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_start(&top_eda, &cfg));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_CTX(runner, __top_eda_returned);
        VSF_TEST_ASSERT_EQ_CTX(runner, __top_eda_ret_val, (uintptr_t)0xCAFEu);
        VSF_TEST_ASSERT_CTX(runner, !top_eda.flag.feature.is_use_frame);
        VSF_TEST_ASSERT_CTX(runner, top_eda.fn.evthandler == __top_eda_fn);

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&top_eda, VSF_EVT_USER));
        vsf_kernel_unit_pump();
        VSF_TEST_ASSERT_EQ_CTX(runner, __top_eda_user_evts, 1u);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_task_macros_unit = {
    .name       = "kernel_task_macros_unit",
    .tags       = "unit,kernel,task",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_task_macros_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_task_macros_unit);
