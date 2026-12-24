/* @cbmc-json {"name": "vsf_task_macros_subcall", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/task/vsf_task.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TASK_MACROS=1", "-DVSF_CBMC_TASK_CASE=3", "-std=gnu11"], "unwind": 5, "cfg": "core", "lower_plooc": true} */
/* Direct-link CBMC proof for real vsf_task_call_sub() return-value handoff and frame lifecycle. */

#include "vsf_task_macros_cbmc_common.h"

static uintptr_t __sub_task_ret_seed;
static uint8_t __sub_calls;

static void __cbmc_sub_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __sub_calls++;
        vsf_eda_return(__sub_task_ret_seed);
    }
}

dcl_vsf_task(cbmc_parent_task_t)
def_vsf_task(cbmc_parent_task_t,
    def_params(
        uint8_t step;
        uintptr_t ret_val;
        bool done;
    )
)

implement_vsf_task(cbmc_parent_task_t)
{
    vsf_task_begin();
    switch (vsf_this.step) {
    case 0:
        vsf_this.step = 1;
        vsf_task_call_sub(__cbmc_sub_fn, NULL);
        break;
    case 1:
        vsf_this.ret_val = vsf_eda_get_return_value();
        vsf_this.done = true;
        vsf_eda_return();
        break;
    }
    vsf_task_end();
}

VSF_CAL_SECTION(".text.vsf.kernel.eda_task")
extern void __vsf_eda_task_evthandler_process_return_value(vsf_eda_t *pthis, vsf_evt_t evt);

int main(void)
{
    static cbmc_parent_task_t parent_task;

    __cbmc_init_evtq();
    __sub_task_ret_seed = (uintptr_t)__nondet_u16();
    __sub_calls = 0u;
    memset(&parent_task, 0, sizeof(parent_task));

    init_vsf_task(cbmc_parent_task_t, &parent_task, vsf_prio_0);
    __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = (vsf_eda_t *)&parent_task;
    __evtq.cur.evt = VSF_EVT_INIT;
    vsf_task_func(cbmc_parent_task_t)((uintptr_t)(parent_task.use_as__vsf_task_t.fn.frame + 1), VSF_EVT_INIT);
    __cbmc_sub_fn((vsf_eda_t *)&parent_task, VSF_EVT_INIT);
    __evtq.cur.evt = VSF_EVT_RETURN;
    __vsf_eda_task_evthandler_process_return_value((vsf_eda_t *)&parent_task, VSF_EVT_RETURN);
    __vsf_set_cur_evtq(NULL);
    __CPROVER_assert(parent_task.param.done && __sub_calls == 1u,
                     "parent task completed subcall");
    __CPROVER_assert(parent_task.param.ret_val == __sub_task_ret_seed,
                     "subcall return value preserved");
    __CPROVER_assert(__frame_allocs == 2u && __frame_frees == 2u, "all task frames allocated and freed");
    return 0;
}
