#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel_common.h"
#include "kernel/vsf_eda.h"
#include "kernel/vsf_evtq.h"
#include "kernel/vsf_os.h"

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

enum {
    MAX_RING_CAP = 16,
    NUM_EDAS = 3,
    MAX_DISPATCH_LOG = 64,
};

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    uintptr_t msg;
} dispatch_rec_t;

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    uintptr_t msg;
    bool live;
} oracle_slot_t;

static vsf_evtq_t g_evtq;
static vsf_evt_node_t g_nodes[MAX_RING_CAP];
static vsf_eda_t g_edas[NUM_EDAS];
static vsf_eda_t *g_cur_eda = NULL;

static int g_irq_depth = 0;
static int g_irq_max_depth = 0;
static unsigned g_activate_cnt = 0;
static unsigned g_init_cnt = 0;
static unsigned g_expected_asserts = 0;
static unsigned g_assert_hits = 0;

static bool g_terminated[NUM_EDAS];
static dispatch_rec_t g_dispatched[MAX_DISPATCH_LOG];
static unsigned g_dispatched_cnt = 0;

static uint8_t g_msg_pool[64] __attribute__((aligned(4)));

void evtq_array_diff_kernel_assert(int expr, const char *file, int line)
{
    if (expr) {
        return;
    }
    if (g_expected_asserts > 0) {
        g_expected_asserts--;
        g_assert_hits++;
        return;
    }
    fprintf(stderr, "UNEXPECTED VSF_KERNEL_ASSERT at %s:%d\n", file, line);
    exit(1);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    int prev = g_irq_depth++;
    if (g_irq_depth > g_irq_max_depth) {
        g_irq_max_depth = g_irq_depth;
    }
    return (vsf_gint_state_t)prev;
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

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis)
{
    CHECK(pthis == &g_evtq);
    g_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis)
{
    CHECK(pthis == &g_evtq);
    g_activate_cnt++;
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return g_cur_eda;
}

void __vsf_eda_on_terminate(vsf_eda_t *pthis)
{
    for (int i = 0; i < NUM_EDAS; i++) {
        if (pthis == &g_edas[i]) {
            CHECK(!g_terminated[i]);
            g_terminated[i] = true;
            return;
        }
    }
    CHECK(false);
}

void __vsf_dispatch_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    CHECK(g_irq_depth == 0);
    CHECK(g_evtq.cur.eda == pthis);
    CHECK(g_evtq.cur.evt == evt);
    CHECK(g_dispatched_cnt < MAX_DISPATCH_LOG);
    g_dispatched[g_dispatched_cnt].eda = pthis;
    g_dispatched[g_dispatched_cnt].evt = evt;
    g_dispatched[g_dispatched_cnt].msg = g_evtq.cur.msg;
    g_dispatched_cnt++;
}

static void reset_harness(uint8_t bitsize)
{
    memset(&g_evtq, 0, sizeof(g_evtq));
    memset(g_nodes, 0, sizeof(g_nodes));
    memset(g_edas, 0, sizeof(g_edas));
    memset(g_terminated, 0, sizeof(g_terminated));
    g_cur_eda = NULL;
    g_irq_depth = 0;
    g_irq_max_depth = 0;
    g_activate_cnt = 0;
    g_init_cnt = 0;
    g_expected_asserts = 0;
    g_assert_hits = 0;
    g_dispatched_cnt = 0;

    g_evtq.node = g_nodes;
    g_evtq.bitsize = bitsize;
    CHECK(vsf_evtq_init(&g_evtq) == VSF_ERR_NONE);
    CHECK(g_init_cnt == 1);
    CHECK(vsf_evtq_is_empty(&g_evtq));

    for (int i = 0; i < NUM_EDAS; i++) {
        g_edas[i].priority = vsf_prio_0;
        vsf_evtq_on_eda_init(&g_edas[i]);
        CHECK(g_edas[i].evt_cnt == 0);
    }
}

static void test_empty_and_full_and_protect(void)
{
    reset_harness(2);
    CHECK(vsf_evtq_is_empty(&g_evtq));
    CHECK(vsf_evtq_poll(&g_evtq) == VSF_ERR_NONE);
    CHECK(g_dispatched_cnt == 0);
    CHECK(g_irq_depth == 0);

    for (int i = 0; i < 3; i++) {
        CHECK(vsf_evtq_post_evt(&g_edas[0], (vsf_evt_t)(VSF_EVT_USER + i)) == VSF_ERR_NONE);
        CHECK(g_irq_depth == 0);
    }
    CHECK(g_activate_cnt == 3);
    CHECK(!vsf_evtq_is_empty(&g_evtq));
    CHECK(g_edas[0].evt_cnt == 3);

    g_expected_asserts = 1;
    CHECK(vsf_evtq_post_evt(&g_edas[0], (vsf_evt_t)(VSF_EVT_USER + 9)) == VSF_ERR_NOT_ENOUGH_RESOURCES);
    CHECK(g_expected_asserts == 0);
    CHECK(g_assert_hits == 1);
    CHECK(g_irq_depth == 0);
    CHECK(g_edas[0].evt_cnt == 3);

    CHECK(vsf_evtq_poll(&g_evtq) == VSF_ERR_NONE);
    CHECK(vsf_evtq_is_empty(&g_evtq));
    CHECK(g_irq_depth == 0);
    CHECK(g_edas[0].evt_cnt == 0);
    CHECK(g_dispatched_cnt == 3);
    for (int i = 0; i < 3; i++) {
        CHECK(g_dispatched[i].eda == &g_edas[0]);
        CHECK(g_dispatched[i].evt == (vsf_evt_t)(VSF_EVT_USER + i));
    }
}

static void test_limitted_and_force_and_fini(void)
{
    reset_harness(3);
    g_edas[0].flag.state.is_limitted = true;

    CHECK(vsf_evtq_post_evt(&g_edas[0], VSF_EVT_USER + 1) == VSF_ERR_NONE);
    CHECK(g_irq_depth == 0);
    CHECK(vsf_evtq_post_evt(&g_edas[0], VSF_EVT_USER + 2) == VSF_ERR_FAIL);
    CHECK(g_irq_depth == 0);
    CHECK(g_edas[0].evt_cnt == 1);

    CHECK(vsf_evtq_post_evt_ex(&g_edas[0], VSF_EVT_USER + 3, true) == VSF_ERR_NONE);
    CHECK(g_irq_depth == 0);
    CHECK(g_edas[0].evt_cnt == 2);

    vsf_evtq_on_eda_fini(&g_edas[1]);
    CHECK(g_terminated[1]);

    vsf_evtq_on_eda_fini(&g_edas[0]);
    CHECK(!g_terminated[0]);
    CHECK(g_edas[0].flag.state.is_to_exit);

    CHECK(vsf_evtq_poll(&g_evtq) == VSF_ERR_NONE);
    CHECK(g_terminated[0]);
    CHECK(g_edas[0].evt_cnt == 0);
    CHECK(g_dispatched_cnt == 0);
    CHECK(g_irq_depth == 0);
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

static void test_differential_fuzz(uint8_t bitsize, uint32_t seed)
{
    reset_harness(bitsize);
    const unsigned cap = 1u << bitsize;
    const unsigned mask = cap - 1u;
    oracle_slot_t oracle[MAX_RING_CAP];
    memset(oracle, 0, sizeof(oracle));
    unsigned o_head = 0, o_tail = 0;
    unsigned o_cnt[NUM_EDAS] = {0, 0, 0};
    bool o_lim[NUM_EDAS] = {false, false, false};
    uint32_t rng = seed;

    for (unsigned step = 0; step < 3000; step++) {
        uint32_t r = xorshift32(&rng);
        unsigned op = r % 6;

        if (op < 3) {
            unsigned e = (r >> 3) % NUM_EDAS;
            bool force = ((r >> 6) & 1u) != 0;
            bool is_msg = ((r >> 7) & 1u) != 0;
            vsf_evt_t evt = (vsf_evt_t)(VSF_EVT_USER + 1 + ((r >> 8) % 8));
            void *msg = is_msg ? (void *)&g_msg_pool[((r >> 12) % 16) * 4] : NULL;

            bool eff_force = !is_msg && force;
            bool exp_lim_fail = (o_cnt[e] > 0) && o_lim[e] && !eff_force;
            unsigned o_tail_next = (o_tail + 1u) & mask;
            bool exp_full = !exp_lim_fail && (o_tail_next == o_head);

            if (exp_full) {
                g_expected_asserts = 1;
            }
            vsf_err_t err;
            if (is_msg) {
                err = vsf_evtq_post_msg(&g_edas[e], msg);
            } else {
                err = vsf_evtq_post_evt_ex(&g_edas[e], evt, force);
            }
            CHECK(g_irq_depth == 0);

            if (exp_lim_fail) {
                CHECK(err == VSF_ERR_FAIL);
            } else if (exp_full) {
                CHECK(err == VSF_ERR_NOT_ENOUGH_RESOURCES);
                CHECK(g_expected_asserts == 0);
            } else {
                CHECK(err == VSF_ERR_NONE);
                oracle[o_tail].eda = &g_edas[e];
                oracle[o_tail].evt = is_msg ? VSF_EVT_MESSAGE : evt;
                oracle[o_tail].msg = is_msg ? (uintptr_t)msg : 0;
                oracle[o_tail].live = true;
                o_tail = o_tail_next;
                o_cnt[e]++;
            }
        } else if (op == 3) {
            unsigned e = (r >> 3) % NUM_EDAS;
            o_lim[e] = !o_lim[e];
            g_edas[e].flag.state.is_limitted = o_lim[e];
        } else {
            g_dispatched_cnt = 0;
            CHECK(vsf_evtq_poll(&g_evtq) == VSF_ERR_NONE);
            CHECK(g_irq_depth == 0);

            unsigned exp_disp = 0;
            while (o_head != o_tail) {
                oracle_slot_t s = oracle[o_head];
                o_head = (o_head + 1u) & mask;
                if (s.live) {
                    CHECK(exp_disp < g_dispatched_cnt);
                    CHECK(g_dispatched[exp_disp].eda == s.eda);
                    CHECK(g_dispatched[exp_disp].evt == s.evt);
                    CHECK(g_dispatched[exp_disp].msg == s.msg);
                    exp_disp++;
                    o_cnt[s.eda - g_edas]--;
                }
            }
            CHECK(exp_disp == g_dispatched_cnt);
        }

        CHECK(g_evtq.head == o_head);
        CHECK(g_evtq.tail == o_tail);
        CHECK(vsf_evtq_is_empty(&g_evtq) == (o_head == o_tail));
        for (int i = 0; i < NUM_EDAS; i++) {
            CHECK(g_edas[i].evt_cnt == o_cnt[i]);
        }
    }
}

static void test_clean_evt_decrements_cnt(void)
{
    reset_harness(3);
    CHECK(vsf_evtq_post_evt(&g_edas[0], VSF_EVT_USER + 1) == VSF_ERR_NONE);
    CHECK(vsf_evtq_post_evt(&g_edas[0], VSF_EVT_USER + 2) == VSF_ERR_NONE);
    CHECK(g_edas[0].evt_cnt == 2);

    g_cur_eda = &g_edas[0];
    vsf_evtq_clean_evt(VSF_EVT_USER + 1);
    g_cur_eda = NULL;
    CHECK(g_edas[0].evt_cnt == 1);

    CHECK(vsf_evtq_poll(&g_evtq) == VSF_ERR_NONE);
    CHECK(vsf_evtq_is_empty(&g_evtq));
    CHECK(g_dispatched_cnt == 1);
    CHECK(g_dispatched[0].evt == VSF_EVT_USER + 2);
    CHECK(g_edas[0].evt_cnt == 0);

    g_edas[0].flag.state.is_limitted = true;
    CHECK(vsf_evtq_post_evt(&g_edas[0], VSF_EVT_USER + 3) == VSF_ERR_NONE);
    CHECK(vsf_evtq_poll(&g_evtq) == VSF_ERR_NONE);
    CHECK(g_edas[0].evt_cnt == 0);

    vsf_evtq_on_eda_fini(&g_edas[0]);
    CHECK(g_terminated[0]);
}

int main(void)
{
    test_empty_and_full_and_protect();
    test_limitted_and_force_and_fini();
    test_differential_fuzz(2, 0x12345678u);
    test_differential_fuzz(3, 0x9E3779B9u);
    test_differential_fuzz(4, 0xDEADBEEFu);
    test_clean_evt_decrements_cnt();
    printf("evtq_array_diff PASS (EVT_MESSAGE=%d)\n", VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE);
    return 0;
}
