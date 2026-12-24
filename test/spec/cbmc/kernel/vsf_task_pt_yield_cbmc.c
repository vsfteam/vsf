/* @cbmc-json {"name": "vsf_task_macros_pt_yield", "group": "kernel", "sources": ["source/kernel/vsf_eda.c", "source/kernel/vsf_evtq_array.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_KERNEL=1", "-DVSF_CBMC_USE_TASK_MACROS=1", "-DVSF_CBMC_TASK_CASE=0", "-std=gnu11"], "unwind": 5, "cfg": "core", "lower_plooc": true, "mutants": [{"name": "revert_pt_yield_return", "file": "source/kernel/task/vsf_pt.h", "find": "#define vsf_pt_yield()              vsf_pt_entry(__vsf_eda_yield(); return ;)", "replace": "#define vsf_pt_yield()              vsf_pt_entry(__vsf_eda_yield();)"}]} */
/* Direct-link CBMC proof for real vsf_pt_yield() suspension and VSF_EVT_YIELD resumption. */

#include "vsf_task_macros_cbmc_common.h"

static char __cbmc_coop_log[4];
static uint8_t __cbmc_coop_idx;

static void __cbmc_coop_push(char ch)
{
    if (__cbmc_coop_idx < sizeof(__cbmc_coop_log)) {
        __cbmc_coop_log[__cbmc_coop_idx++] = ch;
    }
}

static void __cbmc_peer_fn(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __cbmc_coop_push('E');
        vsf_eda_return();
    }
}

dcl_vsf_pt(cbmc_pt_t)
def_vsf_pt(cbmc_pt_t,
    def_params(
        uint8_t step_trace;
        vsf_evt_t after_evt;
        bool done;
    )
)

implement_vsf_pt(cbmc_pt_t)
{
    vsf_pt_begin();
    __cbmc_coop_push('P');
    vsf_this.step_trace |= 0x01u;
    vsf_pt_yield();
    __cbmc_coop_push('1');
    vsf_this.after_evt = vsf_eda_get_cur_evt();
    vsf_this.step_trace |= 0x02u;
    vsf_this.done = true;
    vsf_pt_end();
}

int main(void)
{
    static cbmc_pt_t pt;
    static vsf_eda_t peer_eda;
    vsf_eda_cfg_t peer_cfg = {
        .fn.evthandler = __cbmc_peer_fn,
        .priority = vsf_prio_0,
    };

    __cbmc_init_evtq();
    memset(&pt, 0, sizeof(pt));
    memset(&peer_eda, 0, sizeof(peer_eda));
    memset(__cbmc_coop_log, 0, sizeof(__cbmc_coop_log));
    __cbmc_coop_idx = 0u;

    init_vsf_pt(cbmc_pt_t, &pt, vsf_prio_0);
    __CPROVER_assert(vsf_eda_start(&peer_eda, &peer_cfg) == VSF_ERR_NONE, "start peer eda");

    __CPROVER_assert(__poll_evtq() == VSF_ERR_NONE, "poll pt + peer evtq");
    __CPROVER_assert(__cbmc_coop_idx == 3u, "exact 3 cooperative steps");
    __CPROVER_assert(__cbmc_coop_log[0] == 'P' && __cbmc_coop_log[1] == 'E' && __cbmc_coop_log[2] == '1',
                     "vsf_pt_yield suspends before peer and resumes on VSF_EVT_YIELD");
    __CPROVER_assert(pt.param.done, "pt finishes on VSF_EVT_YIELD");
    __CPROVER_assert(pt.param.step_trace == 0x03u, "pt ran pre and post yield steps");
    __CPROVER_assert(pt.param.after_evt == VSF_EVT_YIELD, "pt resumed with VSF_EVT_YIELD");
    __CPROVER_assert(__frame_allocs == 0u && __frame_frees == 0u, "no subcall frames needed");
    return 0;
}
