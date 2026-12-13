#define __VSF_THREAD_CLASS_IMPLEMENT
#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel_common.h"
#include "kernel/vsf_eda.h"
#include "kernel/vsf_evtq.h"
#include "kernel/vsf_os.h"
#include "kernel/task/vsf_thread.h"

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

typedef struct {
    vsf_evt_t evt;
    void *msg;
} wait_feed_t;

static vsf_evtq_t g_evtq;
static vsf_eda_t *g_cur_eda = NULL;
static void *g_cur_msg = NULL;
static int g_irq_depth = 0;

static bool g_catch_assert = false;
static jmp_buf g_assert_jmp;
static unsigned g_assert_hits = 0;

static unsigned g_posted_sig_cnt = 0;
static int g_posted_sigs[64];

static unsigned g_handled_sig_cnt = 0;
static int g_handled_sigs[64];

static wait_feed_t g_wait_feed[16];
static unsigned g_wait_feed_head = 0;
static unsigned g_wait_feed_tail = 0;
static vsf_thread_cb_t *g_active_cb = NULL;

void thread_signal_diff_kernel_assert(int expr, const char *file, int line)
{
    if (expr) {
        return;
    }
    if (g_catch_assert) {
        g_assert_hits++;
        g_catch_assert = false;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_KERNEL_ASSERT at %s:%d\n", file, line);
    exit(1);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)(g_irq_depth++);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    CHECK(g_irq_depth == (int)level + 1);
    g_irq_depth = (int)level;
    return level;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    (void)priority;
    return &g_evtq;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return g_cur_eda;
}

void *vsf_eda_get_cur_msg(void)
{
    return g_cur_msg;
}

vsf_err_t vsf_eda_start(vsf_eda_t *pthis, vsf_eda_cfg_t *cfg)
{
    CHECK(pthis != NULL && cfg != NULL);
    pthis->priority = cfg->priority;
    pthis->cur_priority = cfg->priority;
    return VSF_ERR_NONE;
}

bool __vsf_eda_return(uintptr_t param) { (void)param; return false; }
void __vsf_eda_yield(void) {}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt_msg(vsf_eda_t *pthis, vsf_evt_t evt, void *msg)
{
    (void)pthis;
    if (evt == VSF_EVT_SIGNAL) {
        CHECK(g_posted_sig_cnt < 64);
        g_posted_sigs[g_posted_sig_cnt++] = (int)(uintptr_t)msg;
    }
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_call_eda_ex(uintptr_t evthandler, uintptr_t param, __vsf_eda_frame_state_t state, bool is_subcall)
{
    (void)evthandler; (void)param; (void)state; (void)is_subcall;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_call_eda_ex_prepare(uintptr_t evthandler, uintptr_t param, __vsf_eda_frame_state_t state, bool is_subcall)
{
    (void)evthandler; (void)param; (void)state; (void)is_subcall;
    return VSF_ERR_NONE;
}

uintptr_t __vsf_eda_get_local(vsf_eda_t *pthis) { (void)pthis; return 0; }
vsf_prio_t __vsf_eda_get_cur_priority(vsf_eda_t *pthis) { return pthis->cur_priority; }
vsf_err_t __vsf_eda_set_priority(vsf_eda_t *pthis, vsf_prio_t prio) { pthis->cur_priority = prio; return VSF_ERR_NONE; }

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *req) { (void)req; }
void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *req) { (void)req; }
void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *req) { (void)req; }

void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *req)
{
    (void)req;
    CHECK(g_active_cb != NULL);
    CHECK(g_wait_feed_head < g_wait_feed_tail);
    wait_feed_t item = g_wait_feed[g_wait_feed_head++];
    g_active_cb->evt = item.evt;
    g_cur_msg = item.msg;
}

void __vsf_arch_irq_init(vsf_arch_irq_thread_t *t, char *name,
    vsf_arch_irq_entry_t entry, vsf_arch_prio_t prio)
{
    (void)t; (void)name; (void)entry; (void)prio;
}
vsf_err_t __vsf_arch_irq_restart(vsf_arch_irq_thread_t *t, vsf_arch_irq_request_t *req)
{
    (void)t; (void)req;
    return VSF_ERR_NONE;
}
void __vsf_arch_irq_exit(vsf_arch_irq_thread_t *t) { (void)t; }

static void dummy_entry(vsf_thread_cb_t *cb) { (void)cb; }

static void test_sighandler(vsf_thread_t *thread, int sig)
{
    (void)thread;
    CHECK(g_handled_sig_cnt < 64);
    g_handled_sigs[g_handled_sig_cnt++] = sig;
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void setup_thread(vsf_thread_t *th, vsf_thread_cb_t *cb, __vsf_eda_frame_t *frame, uint64_t *stack, size_t stack_sz)
{
    memset(th, 0, sizeof(*th));
    memset(cb, 0, sizeof(*cb));
    memset(frame, 0, sizeof(*frame));
    memset(&g_evtq, 0, sizeof(g_evtq));
    g_irq_depth = 0;
    g_posted_sig_cnt = 0;
    g_handled_sig_cnt = 0;
    g_wait_feed_head = 0;
    g_wait_feed_tail = 0;

    cb->entry = dummy_entry;
    cb->stack = stack;
    cb->stack_size = (uint_fast32_t)stack_sz;
    th->sighandler = test_sighandler;

    CHECK(vsf_thread_start(th, cb, vsf_prio_0) == VSF_ERR_NONE);
    CHECK(th->sig_enable == true);
    CHECK(th->sig_pending == 0);

    frame->ptr.param = (uintptr_t)cb;
    frame->next = NULL;
    th->fn.frame = frame;
    th->flag.feature.is_stack_owner = true;
    vsf_slist_queue_init(&th->evt_list);
}

static void test_signal_ctrl_fuzz_and_nesting(void)
{
    vsf_thread_t th;
    vsf_thread_cb_t cb;
    __vsf_eda_frame_t frame;
    uint64_t stack[1024];
    setup_thread(&th, &cb, &frame, stack, sizeof(stack));

    g_evtq.cur.eda = &th.use_as__vsf_eda_t;

    bool oracle_en = true;
    VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T oracle_pend = 0;
    uint32_t rng = 0xCAFEBABEu;
    const int max_sig = (int)(sizeof(VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T) * 8);

    for (unsigned step = 0; step < 5000; step++) {
        uint32_t r = xorshift32(&rng);
        if ((r & 3u) != 0) {
            bool target = ((r >> 2) & 1u) != 0;
            bool prev = vsf_thread_signal_ctrl(&th, target);
            CHECK(g_irq_depth == 0);
            CHECK(prev == oracle_en);
            oracle_en = target;
            CHECK(th.sig_enable == oracle_en);
            CHECK(th.sig_pending == oracle_pend);
        } else {
            int sig = (int)((r >> 4) % (uint32_t)max_sig);
            vsf_thread_signal(&th, sig);
            CHECK(g_irq_depth == 0);
            oracle_pend |= ((VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1 << sig);
            CHECK(th.sig_pending == oracle_pend);
        }
    }

    bool saved0 = vsf_thread_signal_ctrl(&th, false);
    CHECK(th.sig_enable == false);
    bool saved1 = vsf_thread_signal_ctrl(&th, false);
    CHECK(saved1 == false);
    CHECK(vsf_thread_signal_ctrl(&th, saved1) == false);
    CHECK(th.sig_enable == false);
    CHECK(vsf_thread_signal_ctrl(&th, saved0) == false);
    CHECK(th.sig_enable == saved0);
    CHECK(g_irq_depth == 0);

    g_catch_assert = true;
    if (setjmp(g_assert_jmp) == 0) {
        (void)vsf_thread_signal_ctrl(NULL, false);
        CHECK(false);
    }
    CHECK(g_assert_hits == 1);
    CHECK(g_irq_depth == 0);
}

static void test_wait_with_signal_ctrl(void)
{
    vsf_thread_t th;
    vsf_thread_cb_t cb;
    __vsf_eda_frame_t frame;
    uint64_t stack[1024];
    setup_thread(&th, &cb, &frame, stack, sizeof(stack));

    g_cur_eda = &th.use_as__vsf_eda_t;
    g_active_cb = &cb;

    CHECK(vsf_thread_signal_ctrl(&th, false) == true);
    th.sig_pending = (VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1 << 2;

    g_wait_feed[0].evt = VSF_EVT_SIGNAL;
    g_wait_feed[0].msg = (void *)(uintptr_t)5;
    g_wait_feed[1].evt = VSF_EVT_USER + 7;
    g_wait_feed[1].msg = NULL;
    g_wait_feed_head = 0;
    g_wait_feed_tail = 2;

    vsf_evt_t got = vsf_thread_wait();
    CHECK(got == VSF_EVT_USER + 7);
    CHECK(g_handled_sig_cnt == 0);
    CHECK(th.sig_pending == (((VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1 << 2) |
                             ((VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1 << 5)));

    CHECK(vsf_thread_signal_ctrl(&th, true) == false);
    CHECK(th.sig_enable == true);

    g_wait_feed[0].evt = VSF_EVT_SIGNAL;
    g_wait_feed[0].msg = (void *)(uintptr_t)9;
    g_wait_feed[1].evt = VSF_EVT_USER + 8;
    g_wait_feed[1].msg = NULL;
    g_wait_feed_head = 0;
    g_wait_feed_tail = 2;

    got = vsf_thread_wait();
    CHECK(got == VSF_EVT_USER + 8);
    CHECK(th.sig_pending == 0);
    CHECK(g_handled_sig_cnt == 3);
    CHECK(g_handled_sigs[0] == 2);
    CHECK(g_handled_sigs[1] == 5);
    CHECK(g_handled_sigs[2] == 9);
    CHECK(g_irq_depth == 0);
}

static void test_signal_evt_list_empty_check(void)
{
    vsf_thread_t th;
    vsf_thread_cb_t cb;
    __vsf_eda_frame_t frame;
    uint64_t stack[1024];
    setup_thread(&th, &cb, &frame, stack, sizeof(stack));

    g_evtq.cur.eda = NULL;
    CHECK(vsf_slist_queue_is_empty(&th.evt_list));
    CHECK(th.sig_enable == true);
    CHECK(th.fn.frame->next == NULL);

    vsf_thread_signal(&th, 3);
    CHECK(g_posted_sig_cnt == 1);
    CHECK(g_posted_sigs[0] == 3);
    CHECK(th.sig_pending == 0);

    vsf_evt_node_t dummy_node;
    memset(&dummy_node, 0, sizeof(dummy_node));
    vsf_slist_queue_enqueue(vsf_evt_node_t, use_as__vsf_slist_node_t, &th.evt_list, &dummy_node);
    CHECK(!vsf_slist_queue_is_empty(&th.evt_list));

    vsf_thread_signal(&th, 4);
    CHECK(g_posted_sig_cnt == 1);
    CHECK(th.sig_pending == ((VSF_KERNEL_CFG_THREAD_SIGNAL_MASK_T)1 << 4));
}

int main(void)
{
    test_signal_ctrl_fuzz_and_nesting();
    test_wait_with_signal_ctrl();
    test_signal_evt_list_empty_check();
    printf("thread_signal_diff PASS\n");
    return 0;
}
