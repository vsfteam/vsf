#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "kernel/task/vsf_task.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_err_t vsf_kernel_start(void);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);

extern void diff_set_allow_oor_assert(bool allow);
extern int diff_get_oor_assert_hits(void);
extern void diff_frame_pool_reset(int cap);
extern void diff_frame_pool_set_cap(int cap);
extern void diff_frame_pool_set_auto_release(int after_fails, int new_cap);
extern int diff_frame_pool_in_use(void);
extern int diff_frame_pool_alloc_fail_cnt(void);
extern void *diff_frame_pool_last_freed(void);

#define DIFF_QUEUE_NUM      2
#define DIFF_NODE_POOL_SIZE 32

static vsf_evtq_t diff_evtqs[DIFF_QUEUE_NUM];
static vsf_evt_node_t diff_node_pool[DIFF_NODE_POOL_SIZE];
static vsf_evt_node_t *diff_node_free;
static bool diff_swi_pending[DIFF_QUEUE_NUM];

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < DIFF_QUEUE_NUM)) {
        return &diff_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - diff_evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *this_ptr, vsf_prio_t priority)
{
    (void)this_ptr;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *this_ptr)
{
    int idx = (int)(this_ptr - diff_evtqs);
    if ((idx >= 0) && (idx < DIFF_QUEUE_NUM)) {
        diff_swi_pending[idx] = true;
    }
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = diff_node_free;
    if (node != NULL) {
        diff_node_free = (vsf_evt_node_t *)node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = (vsf_slist_node_t *)diff_node_free;
    diff_node_free = node;
}

static void diff_os_reset(int frame_cap)
{
    memset(diff_evtqs, 0, sizeof(diff_evtqs));
    memset(diff_node_pool, 0, sizeof(diff_node_pool));
    diff_node_free = NULL;
    for (int i = 0; i < DIFF_NODE_POOL_SIZE; i++) {
        __vsf_os_free_evt_node(&diff_node_pool[i]);
    }
    memset(diff_swi_pending, 0, sizeof(diff_swi_pending));
    for (int i = 0; i < DIFF_QUEUE_NUM; i++) {
        vsf_evtq_init(&diff_evtqs[i]);
    }
    vsf_kernel_cfg_t cfg = {
        .highest_prio = vsf_prio_1,
        .systimer_arch_prio = vsf_arch_prio_0,
    };
    vsf_kernel_init(&cfg);
    vsf_kernel_start();
    diff_frame_pool_reset(frame_cap);
    diff_set_allow_oor_assert(false);
}

static int diff_pump_n(int max_rounds)
{
    int rounds = 0;
    while (diff_swi_pending[0] && (rounds < max_rounds)) {
        diff_swi_pending[0] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&diff_evtqs[0]);
        vsf_evtq_poll(&diff_evtqs[0]);
        __vsf_set_cur_evtq(old);
        rounds++;
    }
    return rounds;
}

static int diff_pump_all(void)
{
    return diff_pump_n(256);
}

#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
#   define PT_EDA(p)    (&(p).use_as__vsf_pt_t.use_as__vsf_eda_t)
#   define TASK_EDA(t)  (&(t).use_as__vsf_task_t.use_as__vsf_eda_t)
#else
#   define PT_EDA(p)    (&(p).use_as__vsf_pt_t)
#   define TASK_EDA(t)  (&(t).use_as__vsf_task_t)
#endif

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); \
        return 0; \
    } \
} while (0)

/* ============ Directed Test 1: PT state save/restore ============ */

declare_vsf_pt(pt_basic_t)
def_vsf_pt(pt_basic_t,
    int stage;
    int cond_ready;
)
end_def_vsf_pt(pt_basic_t)

implement_vsf_pt(pt_basic_t)
{
    vsf_pt_begin();
    vsf_this.stage = 1;
    vsf_pt_wfe(VSF_EVT_USER + 1);
    vsf_this.stage = 2;
    vsf_pt_wait_until(if (vsf_this.cond_ready));
    vsf_this.stage = 3;
    vsf_pt_end();
}

static int t1_term_cnt = 0;
static void t1_on_term(vsf_eda_t *eda)
{
    (void)eda;
    t1_term_cnt++;
}

static int test_pt_state_save_restore(void)
{
    diff_os_reset(4);
    t1_term_cnt = 0;
    static pt_basic_t pt;
    memset(&pt, 0, sizeof(pt));
    init_vsf_pt(pt_basic_t, &pt, vsf_prio_0, .on_terminate = t1_on_term);
    CHECK(diff_frame_pool_in_use() == 1, "t1 start alloc 1 frame");

    diff_pump_all();
    CHECK(pt.param.stage == 1, "t1 waiting at wfe");
    CHECK(pt.param.fsm_state != 0, "t1 fsm_state saved");

    vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 2);
    diff_pump_all();
    CHECK(pt.param.stage == 1, "t1 spurious event ignored");

    vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 1);
    diff_pump_all();
    CHECK(pt.param.stage == 2, "t1 resumed at stage 2, blocked on wait_until");

    vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 3);
    diff_pump_all();
    CHECK(pt.param.stage == 2, "t1 wait_until still false");

    pt.param.cond_ready = 1;
    vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 3);
    diff_pump_all();
    CHECK(pt.param.stage == 3, "t1 completed stage 3");
    CHECK(t1_term_cnt == 1, "t1 on_terminate once");
    CHECK(diff_frame_pool_in_use() == 0, "t1 frame freed");
    return 1;
}

/* ============ Directed Test 2: FSM return codes ============ */

declare_vsf_fsm(fsm_child_t)
def_simple_fsm(fsm_child_t,
    fsm_rt_t target_ret;
    int do_ongoing;
    int do_wait;
    int steps;
)
end_def_simple_fsm(fsm_child_t)

implement_vsf_fsm(fsm_child_t)
{
    def_states(
        S_ONGOING,
        S_WAIT,
        S_DONE,
    )
    vsf_fsm_body(
        vsf_state(S_ONGOING,
            vsf_this.steps++;
            if (vsf_this.do_ongoing) {
                vsf_this.do_ongoing = 0;
                transfer_to(S_WAIT);
            }
            update_state_to(S_WAIT);
        )
        vsf_state(S_WAIT,
            vsf_this.steps++;
            if (vsf_this.do_wait) {
                vsf_this.do_wait = 0;
                vsf_fsm_wait_for_obj();
            }
            update_state_to(S_DONE);
        )
        vsf_state(S_DONE,
            vsf_this.steps++;
            vsf_fsm_report(vsf_this.target_ret);
        )
    )
}

declare_vsf_fsm(fsm_parent_t)
def_simple_fsm(fsm_parent_t,
    vsf_fsm(fsm_child_t) child;
    fsm_rt_t seq[4];
    fsm_rt_t got[4];
    int idx;
    int child_waited;
)
end_def_simple_fsm(fsm_parent_t)

implement_vsf_fsm(fsm_parent_t)
{
    def_states(
        S_CALL,
    )
    vsf_fsm_body(
        vsf_state(S_CALL,
            if (vsf_this.idx >= 4) {
                vsf_fsm_cpl();
            }
            fsm_rt_t r = call_vsf_fsm(fsm_child_t, &vsf_this.child);
            if (fsm_rt_on_going == r) {
                vsf_fsm_on_going();
            }
            vsf_this.got[vsf_this.idx] = r;
            vsf_this.idx++;
            if (vsf_this.idx < 4) {
                vsf_this.child.fsm_state = 0;
                vsf_this.child.target_ret = vsf_this.seq[vsf_this.idx];
                vsf_this.child.do_ongoing = 1;
                vsf_this.child.do_wait = 1;
                vsf_fsm_on_going();
            }
            vsf_fsm_cpl();
        )
    )
}

static int t2_term_cnt = 0;
static void t2_on_term(vsf_eda_t *eda)
{
    (void)eda;
    t2_term_cnt++;
}

static int test_fsm_return_codes(void)
{
    diff_os_reset(4);
    t2_term_cnt = 0;
    static fsm_parent_t parent;
    memset(&parent, 0, sizeof(parent));
    parent.param.seq[0] = fsm_rt_cpl;
    parent.param.seq[1] = fsm_rt_err;
    parent.param.seq[2] = fsm_rt_asyn;
    parent.param.seq[3] = fsm_rt_user;
    parent.param.child.target_ret = parent.param.seq[0];
    parent.param.child.do_ongoing = 1;
    parent.param.child.do_wait = 1;

    start_vsf_fsm(fsm_parent_t, &parent, vsf_prio_0, .on_terminate = t2_on_term);
    for (int i = 0; i < 4; i++) {
        diff_pump_all();
        CHECK(diff_frame_pool_in_use() == 2, "t2 child waiting with 2 frames");
        vsf_eda_post_evt(TASK_EDA(parent), VSF_EVT_USER);
    }
    diff_pump_all();
    CHECK(t2_term_cnt == 1, "t2 parent terminated");
    CHECK(diff_frame_pool_in_use() == 0, "t2 all frames freed");
    CHECK(parent.param.idx == 4, "t2 all 4 subcalls completed");
    for (int i = 0; i < 4; i++) {
        CHECK(parent.param.got[i] == parent.param.seq[i], "t2 return code exact match");
    }
    return 1;
}

/* ============ Directed Test 3: Nested subcalls (PT->PT->PT & PT->FSM) ============ */

declare_vsf_pt(pt_leaf_t)
def_vsf_pt(pt_leaf_t,
    int max_depth_seen;
    int ran;
)
end_def_vsf_pt(pt_leaf_t)

implement_vsf_pt(pt_leaf_t)
{
    vsf_pt_begin();
    vsf_this.max_depth_seen = diff_frame_pool_in_use();
    vsf_pt_wfe(VSF_EVT_USER);
    vsf_this.ran = 1;
    vsf_pt_end();
}

declare_vsf_pt(pt_mid_t)
def_vsf_pt(pt_mid_t,
    vsf_pt(pt_leaf_t) leaf;
    vsf_fsm(fsm_child_t) fsm;
    fsm_rt_t fsm_ret;
    int ran;
)
end_def_vsf_pt(pt_mid_t)

implement_vsf_pt(pt_mid_t)
{
    vsf_pt_begin();
    vsf_pt_call_pt(pt_leaf_t, &vsf_this.leaf);
    vsf_this.fsm.fsm_state = 0;
    vsf_this.fsm.target_ret = fsm_rt_asyn;
    vsf_this.fsm.do_ongoing = 1;
    vsf_this.fsm.do_wait = 0;
    vsf_pt_call_task(fsm_child_t, &vsf_this.fsm, &vsf_this.fsm_ret);
    vsf_this.ran = 1;
    vsf_pt_end();
}

declare_vsf_pt(pt_top_t)
def_vsf_pt(pt_top_t,
    vsf_pt(pt_mid_t) mid;
    int ran;
)
end_def_vsf_pt(pt_top_t)

implement_vsf_pt(pt_top_t)
{
    vsf_pt_begin();
    vsf_pt_call_pt(pt_mid_t, &vsf_this.mid);
    vsf_this.ran = 1;
    vsf_pt_end();
}

static int t3_term_cnt = 0;
static void t3_on_term(vsf_eda_t *eda)
{
    (void)eda;
    t3_term_cnt++;
}

static int test_nested_subcalls(void)
{
    diff_os_reset(4);
    t3_term_cnt = 0;
    static pt_top_t top;
    memset(&top, 0, sizeof(top));
    init_vsf_pt(pt_top_t, &top, vsf_prio_0, .on_terminate = t3_on_term);
    diff_pump_all();
    CHECK(diff_frame_pool_in_use() == 3, "t3 depth-3 active");
    CHECK(top.param.mid.leaf.max_depth_seen == 3, "t3 leaf observed depth 3");

    vsf_eda_post_evt(PT_EDA(top), VSF_EVT_USER);
    diff_pump_all();
    CHECK(top.param.mid.leaf.ran == 1, "t3 leaf completed");
    CHECK(top.param.mid.fsm_ret == fsm_rt_asyn, "t3 pt_call_task received fsm_rt_asyn");
    CHECK(top.param.mid.ran == 1, "t3 mid completed");
    CHECK(top.param.ran == 1, "t3 top completed");
    CHECK(t3_term_cnt == 1, "t3 terminated once");
    CHECK(diff_frame_pool_in_use() == 0, "t3 all frames freed");
    return 1;
}

/* ============ Directed Test 4: Pool exhaustion rollback ============ */

static int test_pool_exhaustion_rollback(void)
{
    diff_os_reset(0);
    diff_set_allow_oor_assert(true);

    static pt_top_t top;
    memset(&top, 0, sizeof(top));
    vsf_eda_cfg_t cfg = {
        .fn.evthandler = (vsf_pt_entry_t)vsf_pt_func(pt_top_t),
        .priority = vsf_prio_0,
        .target = (uintptr_t)&top.param,
    };
    vsf_err_t err = vsf_pt_start(&top.use_as__vsf_pt_t, &cfg);
    CHECK(err == VSF_ERR_NOT_ENOUGH_RESOURCES, "t4 start fails on empty pool");
    CHECK(diff_frame_pool_in_use() == 0, "t4 no frame leaked on start OOR");

    diff_frame_pool_set_cap(1);
    t3_term_cnt = 0;
    memset(&top, 0, sizeof(top));
    init_vsf_pt(pt_top_t, &top, vsf_prio_0, .on_terminate = t3_on_term);
    diff_pump_all();
    CHECK(diff_frame_pool_in_use() == 1, "t4 subcall OOR keeps root frame intact");
    CHECK(diff_frame_pool_alloc_fail_cnt() >= 2, "t4 subcall OOR recorded");

    diff_frame_pool_set_cap(3);
    vsf_eda_post_evt(PT_EDA(top), VSF_EVT_USER);
    diff_pump_all();
    CHECK(diff_frame_pool_in_use() == 3, "t4 retry after pool grows reaches depth 3");
    vsf_eda_post_evt(PT_EDA(top), VSF_EVT_USER);
    diff_pump_all();
    CHECK(top.param.ran == 1, "t4 completed after OOR recovery");
    CHECK(diff_frame_pool_in_use() == 0, "t4 all frames freed after recovery");

    diff_set_allow_oor_assert(false);
    return 1;
}

/* ============ Directed Test 5: Nested vsf_eda_fini cleanup & restart ============ */

static int test_nested_fini_cleanup(void)
{
    diff_os_reset(4);
    t3_term_cnt = 0;
    static pt_top_t top;
    memset(&top, 0, sizeof(top));
    init_vsf_pt(pt_top_t, &top, vsf_prio_0, .on_terminate = t3_on_term);
    diff_pump_all();
    CHECK(diff_frame_pool_in_use() == 3, "t5 depth 3 before fini");

    vsf_eda_fini(PT_EDA(top));
    CHECK(diff_frame_pool_in_use() == 0, "t5 fini freed all 3 nested frames");
    CHECK(t3_term_cnt == 1, "t5 on_terminate called on fini");

    memset(&top, 0, sizeof(top));
    init_vsf_pt(pt_top_t, &top, vsf_prio_0, .on_terminate = t3_on_term);
    diff_pump_all();
    CHECK(diff_frame_pool_in_use() == 3, "t5 restart reaches depth 3");
    vsf_eda_post_evt(PT_EDA(top), VSF_EVT_USER);
    diff_pump_all();
    CHECK(top.param.ran == 1, "t5 restarted PT completed");
    CHECK(t3_term_cnt == 2, "t5 terminated second time");
    CHECK(diff_frame_pool_in_use() == 0, "t5 all frames freed after restart");
    return 1;
}

/* ============ Directed Test 6: vsf_pt_yield() single execution ============ */

declare_vsf_pt(pt_yield_bug_t)
def_vsf_pt(pt_yield_bug_t,
    int post_yield_cnt;
    vsf_evt_t resumed_evt;
)
end_def_vsf_pt(pt_yield_bug_t)

implement_vsf_pt(pt_yield_bug_t)
{
    vsf_pt_begin();
    vsf_pt_yield();
    vsf_this.post_yield_cnt++;
    vsf_this.resumed_evt = evt;
    if (evt != VSF_EVT_YIELD) {
        return;
    }
    vsf_pt_end();
}

static int test_defect_repro_pt_yield(void)
{
    diff_os_reset(4);
    static pt_yield_bug_t pt;
    memset(&pt, 0, sizeof(pt));
    init_vsf_pt(pt_yield_bug_t, &pt, vsf_prio_0);
    diff_pump_all();
    CHECK(pt.param.post_yield_cnt == 1, "pt_yield executes post-yield code exactly once");
    CHECK(pt.param.resumed_evt == VSF_EVT_YIELD, "pt_yield resumes on VSF_EVT_YIELD");
    CHECK(diff_frame_pool_in_use() == 0, "pt_yield cleanup");
    return 1;
}

/* ============ Directed Test 7: __vsf_eda_return root frame restore ============ */

static int repro2_sub_ran = 0;
static int repro2_parent_ret_cnt = 0;
static int repro2_parent_target_val = 42;

static void repro2_sub_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        repro2_sub_ran = 1;
        vsf_eda_return();
    }
}

static void repro2_pure_parent(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (evt == VSF_EVT_INIT) {
        vsf_eda_target_set((uintptr_t)&repro2_parent_target_val);
        __vsf_eda_call_eda((uintptr_t)repro2_sub_handler, 0, 0);
    } else if (evt == VSF_EVT_RETURN) {
        repro2_parent_ret_cnt++;
        vsf_eda_fini(eda);
    }
}

static int test_defect_repro_ensure_frame_uaf(void)
{
    diff_os_reset(4);
    repro2_sub_ran = 0;
    repro2_parent_ret_cnt = 0;
    static vsf_eda_t eda;
    memset(&eda, 0, sizeof(eda));
    eda.fn.evthandler = repro2_pure_parent;
    vsf_eda_init(&eda, vsf_prio_0);

    diff_pump_all();
    CHECK(repro2_sub_ran == 1, "root_frame_restore child ran");
    CHECK(repro2_parent_ret_cnt == 1, "root_frame_restore parent received VSF_EVT_RETURN");
    CHECK(!eda.flag.feature.is_use_frame, "root_frame_restore cleared is_use_frame");
    CHECK(eda.fn.evthandler == repro2_pure_parent, "root_frame_restore restored fn.evthandler");
    CHECK(diff_frame_pool_in_use() == 0, "root_frame_restore freed all frames");
    return 1;
}

/* ============ Directed Test 8: vsf_task_call_sub & FSM begin/end/privilege_body ============ */

#if !defined(DIFF_SKIP_MACRO_FIX_TESTS)
declare_vsf_pt(pt_called_by_task_t)
def_vsf_pt(pt_called_by_task_t,
    int ran;
)
end_def_vsf_pt(pt_called_by_task_t)

implement_vsf_pt(pt_called_by_task_t)
{
    vsf_pt_begin();
    vsf_this.ran++;
    vsf_pt_end();
}

declare_vsf_fsm(fsm_begin_end_nobraces_t)
def_simple_fsm(fsm_begin_end_nobraces_t,
    vsf_pt(pt_called_by_task_t) sub_pt;
    int steps;
)
end_def_simple_fsm(fsm_begin_end_nobraces_t)

implement_vsf_fsm(fsm_begin_end_nobraces_t)
    def_states(S_SUB, S_DONE)
    vsf_fsm_begin()
        vsf_state(S_SUB,
            if (vsf_this.steps == 0) {
                vsf_this.steps = 1;
                vsf_this.sub_pt.fsm_state = 0;
                vsf_task_call_sub(vsf_pt_func(pt_called_by_task_t), &vsf_this.sub_pt);
                return fsm_rt_wait_for_evt;
            }
            update_state_to(S_DONE);
        )
        vsf_state(S_DONE,
            vsf_this.steps = 2;
            vsf_fsm_cpl();
        )
    vsf_fsm_end()

declare_vsf_fsm(fsm_begin_end_braced_t)
def_simple_fsm(fsm_begin_end_braced_t,
    int steps;
)
end_def_simple_fsm(fsm_begin_end_braced_t)

implement_vsf_fsm(fsm_begin_end_braced_t)
{
    def_states(S_ONE)
    vsf_fsm_begin();
        vsf_state(S_ONE) {
            vsf_this.steps = 1;
            vsf_fsm_cpl();
        }
    vsf_fsm_end();
}

declare_vsf_fsm(fsm_priv_body_t)
def_simple_fsm(fsm_priv_body_t,
    int steps;
)
end_def_simple_fsm(fsm_priv_body_t)

implement_vsf_fsm(fsm_priv_body_t)
{
    def_states(S_P1, S_P2)
    privilege_body(
        privilege_state(S_P1,
            vsf_this.steps++;
            if (vsf_this.steps >= 3) {
                update_state_to(S_P2);
            }
        )
        vsf_state(S_P2,
            vsf_this.steps += 10;
            vsf_fsm_cpl();
        )
    )
}

static int test_task_call_sub_and_fsm_macros(void)
{
    diff_os_reset(4);
    static fsm_begin_end_nobraces_t f1;
    memset(&f1, 0, sizeof(f1));
    start_vsf_fsm(fsm_begin_end_nobraces_t, &f1, vsf_prio_0);
    diff_pump_all();
    CHECK(f1.param.sub_pt.ran == 1, "vsf_task_call_sub invoked sub PT");
    CHECK(f1.param.steps == 2, "vsf_fsm_begin/end (no outer braces) completed");
    CHECK(diff_frame_pool_in_use() == 0, "f1 frames freed");

    diff_os_reset(4);
    static fsm_begin_end_braced_t f2;
    memset(&f2, 0, sizeof(f2));
    start_vsf_fsm(fsm_begin_end_braced_t, &f2, vsf_prio_0);
    diff_pump_all();
    CHECK(f2.param.steps == 1, "vsf_fsm_begin/end (braced) completed");
    CHECK(diff_frame_pool_in_use() == 0, "f2 frames freed");

    diff_os_reset(4);
    static fsm_priv_body_t f3;
    memset(&f3, 0, sizeof(f3));
    start_vsf_fsm(fsm_priv_body_t, &f3, vsf_prio_0);
    diff_pump_all();
    CHECK(f3.param.steps == 13, "privilege_body executed privilege_state loop and completed");
    CHECK(diff_frame_pool_in_use() == 0, "f3 frames freed");
    return 1;
}
#endif

/* ============ Randomized Differential Test ============ */

typedef struct {
    uint32_t state;
} rng_t;

static uint32_t rng_next(rng_t *r)
{
    uint32_t x = r->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->state = x;
    return x;
}

typedef enum {
    ACT_FSM_ONGOING = 0,
    ACT_FSM_WAIT,
    ACT_FSM_RET_CPL,
    ACT_FSM_RET_ERR,
    ACT_FSM_RET_ASYN,
    ACT_FSM_SUB_FSM,
} fuzz_fsm_act_t;

declare_vsf_fsm(fuzz_sub_fsm_t)
def_simple_fsm(fuzz_sub_fsm_t,
    fsm_rt_t ret_val;
    int need_wait;
    int need_ongoing;
)
end_def_simple_fsm(fuzz_sub_fsm_t)

implement_vsf_fsm(fuzz_sub_fsm_t)
{
    def_states(S0, S1, S2)
    vsf_fsm_body(
        vsf_state(S0,
            if (vsf_this.need_ongoing) {
                vsf_this.need_ongoing = 0;
                transfer_to(S1);
            }
            update_state_to(S1);
        )
        vsf_state(S1,
            if (vsf_this.need_wait) {
                vsf_this.need_wait = 0;
                vsf_fsm_wait_for_obj();
            }
            update_state_to(S2);
        )
        vsf_state(S2,
            vsf_fsm_report(vsf_this.ret_val);
        )
    )
}

declare_vsf_fsm(fuzz_root_fsm_t)
def_simple_fsm(fuzz_root_fsm_t,
    vsf_fsm(fuzz_sub_fsm_t) sub;
    int do_sub;
    int do_wait;
    int waited;
    fsm_rt_t final_ret;
    fsm_rt_t got_sub_ret;
    int sub_done;
)
end_def_simple_fsm(fuzz_root_fsm_t)

implement_vsf_fsm(fuzz_root_fsm_t)
{
    def_states(S_MAIN, S_WAIT, S_FIN)
    vsf_fsm_body(
        vsf_state(S_MAIN,
            if (vsf_this.do_sub) {
                fsm_rt_t r = call_vsf_fsm(fuzz_sub_fsm_t, &vsf_this.sub);
                if (fsm_rt_on_going == r) {
                    vsf_fsm_on_going();
                }
                vsf_this.got_sub_ret = r;
                vsf_this.sub_done = 1;
            }
            if (vsf_this.do_wait) {
                vsf_this.do_wait = 0;
                transfer_to(S_WAIT);
            }
            update_state_to(S_FIN);
        )
        vsf_state(S_WAIT,
            if (!vsf_this.waited) {
                vsf_this.waited = 1;
                vsf_fsm_wait_for_obj();
            }
            update_state_to(S_FIN);
        )
        vsf_state(S_FIN,
            vsf_fsm_report(vsf_this.final_ret);
        )
    )
}

declare_vsf_pt(fuzz_root_pt_t)
def_vsf_pt(fuzz_root_pt_t,
    vsf_fsm(fuzz_sub_fsm_t) sub;
    int do_sub;
    int do_wfe;
    fsm_rt_t got_sub_ret;
    int completed;
)
end_def_vsf_pt(fuzz_root_pt_t)

implement_vsf_pt(fuzz_root_pt_t)
{
    vsf_pt_begin();
    if (vsf_this.do_sub) {
        vsf_pt_call_task(fuzz_sub_fsm_t, &vsf_this.sub, &vsf_this.got_sub_ret);
    }
    if (vsf_this.do_wfe) {
        vsf_pt_wfe(VSF_EVT_USER + 7);
    }
    vsf_this.completed = 1;
    vsf_pt_end();
}

static int fuzz_term_cnt = 0;
static void fuzz_on_term(vsf_eda_t *eda)
{
    (void)eda;
    fuzz_term_cnt++;
}

static int test_random_differential(void)
{
    rng_t rng = { 0x5A17C0DEu };
    const fsm_rt_t term_rets[3] = { fsm_rt_cpl, fsm_rt_err, fsm_rt_asyn };

    int total_episodes = 3000;
    int total_steps = 0;
    int oor_hits = 0;
    int fini_cuts = 0;
    int pt_episodes = 0;
    int fsm_episodes = 0;

    for (int ep = 0; ep < total_episodes; ep++) {
        int cap = 1 + (int)(rng_next(&rng) % 3);
        diff_os_reset(cap);
        diff_set_allow_oor_assert(true);
        fuzz_term_cnt = 0;

        bool is_pt = (rng_next(&rng) & 1u) != 0;
        int do_sub = (int)(rng_next(&rng) & 1u);
        int sub_wait = (int)(rng_next(&rng) & 1u);
        int sub_ongoing = (int)(rng_next(&rng) & 1u);
        int root_wait = (int)(rng_next(&rng) & 1u);
        int cut_fini = (int)((rng_next(&rng) % 5u) == 0u);
        fsm_rt_t sub_ret = term_rets[rng_next(&rng) % 3u];
        fsm_rt_t root_ret = term_rets[rng_next(&rng) % 3u];

        if (is_pt) {
            pt_episodes++;
            static fuzz_root_pt_t pt;
            memset(&pt, 0, sizeof(pt));
            pt.param.do_sub = do_sub;
            pt.param.do_wfe = root_wait;
            pt.param.sub.ret_val = sub_ret;
            pt.param.sub.need_wait = sub_wait;
            pt.param.sub.need_ongoing = sub_ongoing;

            init_vsf_pt(fuzz_root_pt_t, &pt, vsf_prio_0, .on_terminate = fuzz_on_term);
            total_steps += diff_pump_n(4);

            if (cap == 1 && do_sub) {
                oor_hits++;
                CHECK(diff_frame_pool_in_use() == 1, "fuzz pt OOR keeps 1 frame");
                diff_frame_pool_set_cap(3);
                vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 1);
                total_steps += diff_pump_n(4);
            }

            if (cut_fini && fuzz_term_cnt == 0) {
                fini_cuts++;
                vsf_eda_fini(PT_EDA(pt));
                CHECK(diff_frame_pool_in_use() == 0, "fuzz pt fini frees all");
                CHECK(fuzz_term_cnt == 1, "fuzz pt fini term_cnt==1");
                continue;
            }

            if (do_sub && sub_wait && fuzz_term_cnt == 0) {
                vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 2);
                total_steps += diff_pump_all();
            }
            if (root_wait && fuzz_term_cnt == 0) {
                vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 9);
                total_steps += diff_pump_all();
                CHECK(pt.param.completed == 0, "fuzz pt ignores wrong evt");
                vsf_eda_post_evt(PT_EDA(pt), VSF_EVT_USER + 7);
                total_steps += diff_pump_all();
            }

            CHECK(fuzz_term_cnt == 1, "fuzz pt terminated");
            CHECK(pt.param.completed == 1, "fuzz pt completed");
            if (do_sub) {
                CHECK(pt.param.got_sub_ret == sub_ret, "fuzz pt subcall ret match");
            }
            CHECK(diff_frame_pool_in_use() == 0, "fuzz pt zero frame leak");
        } else {
            fsm_episodes++;
            static fuzz_root_fsm_t fsm;
            memset(&fsm, 0, sizeof(fsm));
            fsm.param.do_sub = do_sub;
            fsm.param.do_wait = root_wait;
            fsm.param.final_ret = root_ret;
            fsm.param.sub.ret_val = sub_ret;
            fsm.param.sub.need_wait = sub_wait;
            fsm.param.sub.need_ongoing = sub_ongoing;

            if (cap == 1 && do_sub) {
                diff_frame_pool_set_auto_release(2, 3);
            }
            start_vsf_fsm(fuzz_root_fsm_t, &fsm, vsf_prio_0, .on_terminate = fuzz_on_term);
            total_steps += diff_pump_n(4);

            if (cap == 1 && do_sub) {
                oor_hits++;
                CHECK(diff_frame_pool_alloc_fail_cnt() >= 2, "fuzz fsm OOR retried via yield");
            }

            if (cut_fini && fuzz_term_cnt == 0) {
                fini_cuts++;
                vsf_eda_fini(TASK_EDA(fsm));
                CHECK(diff_frame_pool_in_use() == 0, "fuzz fsm fini frees all");
                CHECK(fuzz_term_cnt == 1, "fuzz fsm fini term_cnt==1");
                continue;
            }

            for (int w = 0; w < 3 && fuzz_term_cnt == 0; w++) {
                vsf_eda_post_evt(TASK_EDA(fsm), VSF_EVT_USER);
                total_steps += diff_pump_all();
            }

            CHECK(fuzz_term_cnt == 1, "fuzz fsm terminated");
            if (do_sub) {
                CHECK(fsm.param.sub_done == 1, "fuzz fsm subcall done");
                CHECK(fsm.param.got_sub_ret == sub_ret, "fuzz fsm subcall ret match");
            }
            CHECK(diff_frame_pool_in_use() == 0, "fuzz fsm zero frame leak");
        }
    }

    printf("PASS random_diff: episodes=%d (pt=%d fsm=%d) pump_rounds=%d oor=%d fini_cuts=%d\n",
           total_episodes, pt_episodes, fsm_episodes, total_steps, oor_hits, fini_cuts);
    return 1;
}

int main(void)
{
    int ok = 1;
    ok &= test_pt_state_save_restore();
    ok &= test_fsm_return_codes();
    ok &= test_nested_subcalls();
    ok &= test_pool_exhaustion_rollback();
    ok &= test_nested_fini_cleanup();
    ok &= test_defect_repro_pt_yield();
    ok &= test_defect_repro_ensure_frame_uaf();
#if !defined(DIFF_SKIP_MACRO_FIX_TESTS)
    ok &= test_task_call_sub_and_fsm_macros();
#endif
    ok &= test_random_differential();
    if (!ok) {
        printf("TASK_FSM_PT_DIFF: FAIL\n");
        return 1;
    }
    printf("TASK_FSM_PT_DIFF: ALL PASS\n");
    return 0;
}
