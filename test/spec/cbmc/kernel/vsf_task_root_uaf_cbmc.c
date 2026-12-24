/* @cbmc-json {"name": "vsf_task_macros_root_uaf", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TASK_MACROS=1", "-DVSF_CBMC_TASK_CASE=2", "-std=gnu11"], "unwind": 5, "cfg": "core", "lower_plooc": true, "mutants": [{"name": "revert_root_frame_evthandler_restore", "file": "source/kernel/vsf_eda.c", "find": "                pthis->flag.feature = frame->state.feature;\n                pthis->fn.evthandler = frame->fn.evthandler;\n                vsf_eda_free_frame(frame);", "replace": "                pthis->flag.feature = frame->state.feature;\n                vsf_eda_free_frame(frame);"}]} */
/* Direct-link CBMC proof for real __vsf_eda_return() root-frame evthandler restoration without UAF. */

#include "vsf_task_macros_cbmc_common.h"

static uint32_t __root_target;
static bool __root_returned;
static uintptr_t __root_ret_val;
static uintptr_t __root_expected_ret;

static void __sub_eda_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_eda_return(__root_expected_ret);
    }
}

static void __root_eda_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_RETURN) {
        __root_returned = true;
        __root_ret_val = vsf_eda_get_return_value();
    }
}

int main(void)
{
    static vsf_eda_t root_eda;

    __cbmc_init_evtq();
    memset(&root_eda, 0, sizeof(root_eda));
    __root_returned = false;
    __root_ret_val = 0u;
    __root_expected_ret = (uintptr_t)__nondet_u16();

    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = vsf_prio_0;
    cfg.fn.evthandler = __root_eda_fn;
    __CPROVER_assert(vsf_eda_start(&root_eda, &cfg) == VSF_ERR_NONE, "start root eda");

    __vsf_set_cur_evtq(&__evtq);
    __evtq.cur.eda = &root_eda;
    __evtq.cur.evt = VSF_EVT_INIT;
    __CPROVER_assert(vsf_eda_target_set((uintptr_t)&__root_target) == VSF_ERR_NONE,
                     "ensure root frame succeeds");
    __CPROVER_assert(__vsf_eda_call_eda((uintptr_t)__sub_eda_fn, (uintptr_t)NULL, 0) == VSF_ERR_NONE,
                     "sub eda call succeeds");
    __CPROVER_assert(root_eda.flag.feature.is_use_frame, "root eda now uses frame");

    __evtq.cur.evt = VSF_EVT_INIT;
    __sub_eda_fn(&root_eda, VSF_EVT_INIT);
    __CPROVER_assert(!root_eda.flag.feature.is_use_frame, "root frame auto-freed on return");
    __CPROVER_assert(root_eda.fn.evthandler == __root_eda_fn,
                     "root evthandler restored before freeing root frame");
    __CPROVER_assert(__frame_allocs == 2u && __frame_frees == 2u, "root + sub frames both allocated and freed");

    __evtq.cur.evt = VSF_EVT_RETURN;
    __vsf_dispatch_evt(&root_eda, VSF_EVT_RETURN);
    __vsf_set_cur_evtq(NULL);
    __CPROVER_assert(__root_returned && __root_ret_val == __root_expected_ret,
                     "root eda received VSF_EVT_RETURN and return value");
    return 0;
}
