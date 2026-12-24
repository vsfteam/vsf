/* @cbmc-json {"name": "vsf_task_macros_fsm", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TASK_MACROS=1", "-DVSF_CBMC_TASK_CASE=1", "-std=gnu11"], "unwind": 5, "cfg": "core", "lower_plooc": true} */
/* Direct-link CBMC proof for real vsf_fsm_begin()/vsf_fsm_end() and privilege_body() transitions. */

#include "vsf_task_macros_cbmc_common.h"

def_simple_fsm(cbmc_fsm_be_t,
    def_params(
        uint8_t trace;
        bool done;
    )
)

implement_vsf_fsm(cbmc_fsm_be_t)
    def_states(CBMC_FSM_A, CBMC_FSM_B)
    vsf_fsm_begin()
        vsf_state(CBMC_FSM_A,
            vsf_this.trace |= 0x01u;
            transfer_to(CBMC_FSM_B);
        )
        vsf_state(CBMC_FSM_B,
            vsf_this.trace |= 0x02u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    vsf_fsm_end()

def_simple_fsm(cbmc_fsm_priv_t,
    def_params(
        uint8_t trace;
        bool done;
    )
)

implement_vsf_fsm(cbmc_fsm_priv_t)
    def_states(CBMC_PRIV_0, CBMC_PRIV_1)
    vsf_task_begin();
    if (NULL == vsf_pthis) {
        return fsm_rt_err;
    }
    privilege_body(
        vsf_state(CBMC_PRIV_0,
            vsf_this.trace |= 0x10u;
            transfer_to(CBMC_PRIV_1);
        )
        vsf_state(CBMC_PRIV_1,
            vsf_this.trace |= 0x20u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    )

int main(void)
{
    static cbmc_fsm_be_t fsm_be;
    static cbmc_fsm_priv_t fsm_priv;
    struct {
        task_cb_cbmc_fsm_be_t *target;
        uintptr_t tail;
    } be_box;
    struct {
        task_cb_cbmc_fsm_priv_t *target;
        uintptr_t tail;
    } priv_box;

    __cbmc_init_evtq();
    memset(&fsm_be, 0, sizeof(fsm_be));
    memset(&fsm_priv, 0, sizeof(fsm_priv));
    be_box.target = &fsm_be.param;
    be_box.tail = 0u;
    priv_box.target = &fsm_priv.param;
    priv_box.tail = 0u;

    fsm_rt_t rt0 = vsf_task_func(cbmc_fsm_be_t)((uintptr_t)&be_box.tail, VSF_EVT_INIT);
    fsm_rt_t rt1 = vsf_task_func(cbmc_fsm_be_t)((uintptr_t)&be_box.tail, VSF_EVT_YIELD);
    fsm_rt_t rt2 = vsf_task_func(cbmc_fsm_be_t)((uintptr_t)&be_box.tail, VSF_EVT_YIELD);
    __CPROVER_assert(rt0 == fsm_rt_on_going && rt1 == fsm_rt_on_going && rt2 == fsm_rt_cpl,
                     "vsf_fsm_begin/end state transitions");
    __CPROVER_assert(fsm_be.param.done && fsm_be.param.trace == 0x03u,
                     "vsf_fsm_begin/end ran all states");

    fsm_rt_t priv_rt0 = vsf_task_func(cbmc_fsm_priv_t)((uintptr_t)&priv_box.tail, VSF_EVT_INIT);
    fsm_rt_t priv_rt1 = vsf_task_func(cbmc_fsm_priv_t)((uintptr_t)&priv_box.tail, VSF_EVT_YIELD);
    __CPROVER_assert(priv_rt0 == fsm_rt_on_going && priv_rt1 == fsm_rt_cpl,
                     "privilege_body state transitions");
    __CPROVER_assert(fsm_priv.param.done && fsm_priv.param.trace == 0x30u,
                     "privilege_body ran all states to completion");
    return 0;
}
