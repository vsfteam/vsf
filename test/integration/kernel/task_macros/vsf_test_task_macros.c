/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

extern void task_macros_integ_boot(void);
extern void task_macros_integ_pump(void);
extern void task_macros_integ_pump_step(void);
extern uint32_t task_macros_integ_frame_allocs(void);
extern uint32_t task_macros_integ_frame_frees(void);

#define INTEG_EVT_SYNC_KICK (VSF_EVT_USER + 1)

/* --- Scenario 0: Multi-step vsf_pt_yield + cooperative interleaving + sem sync --- */
static char __coop_log[8];
static uint32_t __coop_len;

static void __coop_push(char ch)
{
    if (__coop_len + 1u < sizeof(__coop_log)) {
        __coop_log[__coop_len++] = ch;
        __coop_log[__coop_len] = '\0';
    }
}

static void __coop_peer_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __coop_push('E');
        vsf_eda_return();
    }
}

dcl_vsf_pt(integ_pt_t)
def_vsf_pt(integ_pt_t,
    def_params(
        vsf_sem_t *sem;
        uint32_t step_trace;
        vsf_evt_t yield_evt_1;
        vsf_evt_t yield_evt_2;
        bool done;
    )
)

implement_vsf_pt(integ_pt_t)
{
    vsf_pt_begin();

    __coop_push('P');
    vsf_this.step_trace |= 0x01u;
    vsf_pt_yield();

    __coop_push('1');
    vsf_this.yield_evt_1 = vsf_eda_get_cur_evt();
    vsf_this.step_trace |= 0x02u;
    vsf_pt_yield();

    __coop_push('2');
    vsf_this.yield_evt_2 = vsf_eda_get_cur_evt();
    vsf_this.step_trace |= 0x04u;
    vsf_pt_wait_for_evt(INTEG_EVT_SYNC_KICK);

    vsf_this.step_trace |= 0x08u;
    vsf_eda_sem_post(vsf_this.sem);
    vsf_this.done = true;

    vsf_pt_end();
}

/* --- Scenario 1: vsf_fsm_begin/vsf_fsm_end, privilege_body, vsf_task_call_sub --- */
def_simple_fsm(integ_fsm_be_t,
    def_params(
        vsf_sem_t *sem;
        uint32_t trace;
        bool done;
    )
)

implement_vsf_fsm(integ_fsm_be_t)
    def_states(INTEG_FSM_INIT, INTEG_FSM_WAIT, INTEG_FSM_DONE)
    vsf_fsm_begin()
        vsf_state(INTEG_FSM_INIT,
            vsf_this.trace |= 0x01u;
            if (vsf_eda_sem_pend(vsf_this.sem, -1) == VSF_ERR_NONE) {
                transfer_to(INTEG_FSM_DONE);
            }
            update_state_to(INTEG_FSM_WAIT);
            return fsm_rt_wait_for_evt;
        )
        vsf_state(INTEG_FSM_WAIT,
            if (vsf_eda_get_cur_evt() == VSF_EVT_SYNC) {
                vsf_this.trace |= 0x02u;
                transfer_to(INTEG_FSM_DONE);
            }
            return fsm_rt_wait_for_evt;
        )
        vsf_state(INTEG_FSM_DONE,
            vsf_this.trace |= 0x04u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    vsf_fsm_end()

def_simple_fsm(integ_fsm_priv_t,
    def_params(
        uint32_t trace;
        bool done;
    )
)

implement_vsf_fsm(integ_fsm_priv_t)
    def_states(INTEG_PRIV_0, INTEG_PRIV_1)
    vsf_task_begin();
    if (NULL == vsf_pthis) {
        return fsm_rt_err;
    }
    privilege_body(
        vsf_state(INTEG_PRIV_0,
            vsf_this.trace |= 0x10u;
            transfer_to(INTEG_PRIV_1);
        )
        vsf_state(INTEG_PRIV_1,
            vsf_this.trace |= 0x20u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    )

dcl_vsf_task(integ_sub_task_t)
def_vsf_task(integ_sub_task_t,
    def_params(
        uint32_t runs;
    )
)

implement_vsf_task(integ_sub_task_t)
{
    vsf_task_begin();
    vsf_this.runs++;
    vsf_eda_return(0x5A5Au);
    vsf_task_end();
}

dcl_vsf_task(integ_parent_task_t)
def_vsf_task(integ_parent_task_t,
    def_params(
        vsf_task(integ_sub_task_t) sub;
        uint8_t step;
        uintptr_t ret_val;
        bool done;
    )
)

implement_vsf_task(integ_parent_task_t)
{
    vsf_task_begin();
    switch (vsf_this.step) {
    case 0:
        vsf_this.step = 1;
        vsf_task_call_sub(vsf_task_func(integ_sub_task_t), &vsf_this.sub);
        break;
    case 1:
        vsf_this.ret_val = vsf_eda_get_return_value();
        vsf_this.done = true;
        vsf_eda_return();
        break;
    }
    vsf_task_end();
}

/* --- Scenario 2: Root-frame __vsf_eda_return evthandler restore (UAF test) --- */
static bool __root_returned;
static uintptr_t __root_ret_val;
static uint32_t __root_user_evts;
static uint32_t __root_target_slot;
static uint32_t __sub_l1_entered;
static uint32_t __sub_l2_entered;

static void __sub_l2_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __sub_l2_entered++;
        vsf_eda_return(0xCAFEu);
    }
}

static void __sub_l1_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __sub_l1_entered++;
        __vsf_eda_call_eda((uintptr_t)__sub_l2_fn, (uintptr_t)NULL, 0);
    } else if (evt == VSF_EVT_RETURN) {
        vsf_eda_return(vsf_eda_get_return_value());
    }
}

static void __root_eda_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        /* Force allocation of root frame via __vsf_eda_ensure_frame_used()
         * with frame->state.feature.is_use_frame == 0 and saved evthandler. */
        VSF_ASSERT(VSF_ERR_NONE == vsf_eda_target_set((uintptr_t)&__root_target_slot));
        VSF_ASSERT(VSF_ERR_NONE == __vsf_eda_call_eda((uintptr_t)__sub_l1_fn, (uintptr_t)NULL, 0));
    } else if (evt == VSF_EVT_RETURN) {
        __root_returned = true;
        __root_ret_val = vsf_eda_get_return_value();
    } else if (evt == VSF_EVT_USER) {
        __root_user_evts++;
    }
}

static void __run_case_pt_yield(vsf_test_ctx_t *runner)
{
    static vsf_sem_t sem;
    static integ_pt_t pt;
    static vsf_eda_t peer_eda;
    vsf_eda_cfg_t peer_cfg = {
        .fn.evthandler = __coop_peer_fn,
        .priority = vsf_prio_0,
    };

    task_macros_integ_boot();
    vsf_eda_sem_init(&sem, 0u);
    memset(&pt, 0, sizeof(pt));
    memset(&peer_eda, 0, sizeof(peer_eda));
    memset(__coop_log, 0, sizeof(__coop_log));
    __coop_len = 0u;
    pt.param.sem = &sem;

    init_vsf_pt(integ_pt_t, &pt, vsf_prio_0);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_start(&peer_eda, &peer_cfg));

    /* Pump until pt yields twice and pauses at INTEG_EVT_SYNC_KICK */
    task_macros_integ_pump();
    VSF_TEST_ASSERT_CTX(runner, strcmp(__coop_log, "PE12") == 0);
    VSF_TEST_ASSERT_EQ_CTX(runner, pt.param.step_trace, 0x07u);
    VSF_TEST_ASSERT_EQ_CTX(runner, (int)pt.param.yield_evt_1, (int)VSF_EVT_YIELD);
    VSF_TEST_ASSERT_EQ_CTX(runner, (int)pt.param.yield_evt_2, (int)VSF_EVT_YIELD);
    VSF_TEST_ASSERT_CTX(runner, !pt.param.done);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&pt.use_as__vsf_eda_t, INTEG_EVT_SYNC_KICK));
    task_macros_integ_pump();
    VSF_TEST_ASSERT_CTX(runner, pt.param.done);
    VSF_TEST_ASSERT_EQ_CTX(runner, pt.param.step_trace, 0x0Fu);
    VSF_TEST_ASSERT_EQ_CTX(runner, task_macros_integ_frame_allocs(), task_macros_integ_frame_frees());
}

static void __run_case_fsm_and_subcall(vsf_test_ctx_t *runner)
{
    static vsf_sem_t sem;
    static integ_fsm_be_t fsm_be;
    static integ_fsm_priv_t fsm_priv;
    static integ_parent_task_t parent_task;

    task_macros_integ_boot();
    vsf_eda_sem_init(&sem, 0u);
    memset(&fsm_be, 0, sizeof(fsm_be));
    memset(&fsm_priv, 0, sizeof(fsm_priv));
    memset(&parent_task, 0, sizeof(parent_task));
    fsm_be.param.sem = &sem;

    start_vsf_fsm(integ_fsm_be_t, &fsm_be, vsf_prio_0);
    start_vsf_fsm(integ_fsm_priv_t, &fsm_priv, vsf_prio_1);
    init_vsf_task(integ_parent_task_t, &parent_task, vsf_prio_0);
    task_macros_integ_pump();

    VSF_TEST_ASSERT_CTX(runner, fsm_priv.done);
    VSF_TEST_ASSERT_EQ_CTX(runner, fsm_priv.trace, 0x30u);
    VSF_TEST_ASSERT_CTX(runner, !fsm_be.done);
    VSF_TEST_ASSERT_EQ_CTX(runner, fsm_be.trace, 0x01u);
    VSF_TEST_ASSERT_CTX(runner, parent_task.done);
    VSF_TEST_ASSERT_EQ_CTX(runner, parent_task.sub.runs, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, parent_task.ret_val, (uintptr_t)0x5A5Au);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_sem_post(&sem));
    task_macros_integ_pump();
    VSF_TEST_ASSERT_CTX(runner, fsm_be.done);
    VSF_TEST_ASSERT_EQ_CTX(runner, fsm_be.trace, 0x07u);
    VSF_TEST_ASSERT_EQ_CTX(runner, task_macros_integ_frame_allocs(), task_macros_integ_frame_frees());
}

static void __run_case_root_frame_uaf(vsf_test_ctx_t *runner)
{
    static vsf_eda_t root_eda;
    task_macros_integ_boot();
    memset(&root_eda, 0, sizeof(root_eda));
    __root_returned = false;
    __root_ret_val = 0u;
    __root_user_evts = 0u;
    __root_target_slot = 0x1234u;
    __sub_l1_entered = 0u;
    __sub_l2_entered = 0u;

    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = vsf_prio_0;
    cfg.fn.evthandler = __root_eda_fn;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_start(&root_eda, &cfg));
    task_macros_integ_pump();

    VSF_TEST_ASSERT_EQ_CTX(runner, __sub_l1_entered, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, __sub_l2_entered, 1u);
    VSF_TEST_ASSERT_CTX(runner, __root_returned);
    VSF_TEST_ASSERT_EQ_CTX(runner, __root_ret_val, (uintptr_t)0xCAFEu);
    VSF_TEST_ASSERT_CTX(runner, !root_eda.flag.feature.is_use_frame);
    VSF_TEST_ASSERT_CTX(runner, root_eda.fn.evthandler == __root_eda_fn);
    VSF_TEST_ASSERT_EQ_CTX(runner, task_macros_integ_frame_allocs(), 3u);
    VSF_TEST_ASSERT_EQ_CTX(runner, task_macros_integ_frame_frees(), 3u);

    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_eda_post_evt(&root_eda, VSF_EVT_USER));
    task_macros_integ_pump();
    VSF_TEST_ASSERT_EQ_CTX(runner, __root_user_evts, 1u);
}

static void __vsf_test_task_macros_integ_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __run_case_pt_yield(runner);
    } else if (case_idx == 1u) {
        __run_case_fsm_and_subcall(runner);
    } else if (case_idx == 2u) {
        __run_case_root_frame_uaf(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_task_macros_integ = {
    .name       = "kernel_task_macros_integration",
    .tags       = "integration,kernel,task",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_task_macros_integ_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_task_macros_integ);
