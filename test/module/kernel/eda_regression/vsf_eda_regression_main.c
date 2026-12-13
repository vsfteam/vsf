/* VSF kernel EDA host regression harness, see test/quint/README.md */
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);

/* ============ os glue: replaced vsf_os.c pieces ============ */

#define REG_QUEUE_NUM 2
#define REG_Q_WAITER 0
#define REG_Q_KERNEL 1

static vsf_evtq_t reg_evtqs[REG_QUEUE_NUM];
static vsf_evt_node_t reg_node_pool[16];
static vsf_evt_node_t *reg_node_free;
static bool reg_swi_pending[REG_QUEUE_NUM];

extern void reg_tick_set(uint64_t tick);

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < REG_QUEUE_NUM)) {
        return &reg_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - reg_evtqs);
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
    int idx = (int)(this_ptr - reg_evtqs);
    if ((idx >= 0) && (idx < REG_QUEUE_NUM)) {
        reg_swi_pending[idx] = true;
    }
    return VSF_ERR_NONE;
}

#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    return NULL;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    (void)node;
}
#else
vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = reg_node_free;
    if (node != NULL) {
        reg_node_free = node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = reg_node_free;
    reg_node_free = node;
}
#endif

/* ============ drive helpers ============ */

static void reg_pump(int prio)
{
    int guard = 64;
    while (reg_swi_pending[prio] && (guard-- > 0)) {
        reg_swi_pending[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&reg_evtqs[prio]);
        vsf_evtq_poll(&reg_evtqs[prio]);
        __vsf_set_cur_evtq(old);
    }
}

static void reg_kernel_tick(void)
{
    extern void vsf_systimer_on_tick(void);
    vsf_systimer_on_tick();
    reg_pump(REG_Q_KERNEL);
}

/* ============ test 1: callback timer isr-add/remove race ============ */

static vsf_callback_timer_t reg_timer_a;
static vsf_callback_timer_t reg_timer_b;
static int reg_fire_a;
static int reg_fire_b;

static void reg_on_timer_a(vsf_callback_timer_t *timer)
{
    (void)timer;
    reg_fire_a++;
}

static void reg_on_timer_b(vsf_callback_timer_t *timer)
{
    (void)timer;
    reg_fire_b++;
}

static int test_callback_timer_remove_race(void)
{
    reg_fire_a = 0;
    reg_fire_b = 0;
    vsf_callback_timer_init(&reg_timer_a);
    reg_timer_a.on_timer = reg_on_timer_a;
    vsf_callback_timer_init(&reg_timer_b);
    reg_timer_b.on_timer = reg_on_timer_b;

    reg_tick_set(1000);

    /* queue b through the task path: occupies callback_timq */
    if (VSF_ERR_NONE != vsf_callback_timer_add_due(&reg_timer_b, 1100)) {
        printf("FAIL cbt: task add_due rejected\n");
        return 0;
    }
    /* isr-add a: due set, ADD message queued to kernel task, not in timq */
    if (VSF_ERR_NONE != vsf_callback_timer_add_due_isr(&reg_timer_a, 1200)) {
        printf("FAIL cbt: isr add rejected\n");
        return 0;
    }
    /* remove a before the kernel task processes CALLBACK_TIMER_ADD */
    if (VSF_ERR_NONE != vsf_callback_timer_remove(&reg_timer_a)) {
        printf("FAIL cbt: remove rejected\n");
        return 0;
    }

    /* expire both dues; first tick processes the ADD message */
    reg_tick_set(1300);
    reg_kernel_tick();
    reg_kernel_tick();
    reg_pump(REG_Q_KERNEL);

    if (reg_fire_a != 0) {
        printf("FAIL cbt: removed timer fired, fire_a=%d\n", reg_fire_a);
        return 0;
    }
    if (reg_fire_b != 1) {
        printf("FAIL cbt: queued timer lost by non-member remove, fire_b=%d\n",
            reg_fire_b);
        return 0;
    }
    printf("PASS cbt: removed timer silent, queued timer fired once\n");
    return 1;
}

/* ============ test 2: pend timeout vs foreign event window ============ */

static vsf_sync_t reg_sync;
static vsf_teda_t reg_waiter;
static vsf_sync_reason_t reg_reason;
static bool reg_reason_seen;

static void reg_waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_eda_sync_decrease(&reg_sync, 100);
    } else if (evt == VSF_EVT_TIMER) {
        reg_reason = vsf_eda_sync_get_reason(&reg_sync, evt);
        reg_reason_seen = true;
    }
}

static int test_pend_timeout_survives_foreign_event(void)
{
    reg_reason_seen = false;
    reg_reason = VSF_SYNC_FAIL;
    if (VSF_ERR_NONE != vsf_eda_sync_init(&reg_sync, 0, 1)) {
        printf("FAIL pend: sync init\n");
        return 0;
    }

    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = REG_Q_WAITER;
    cfg.fn.evthandler = reg_waiter_evthandler;
    if (VSF_ERR_NONE != vsf_teda_start(&reg_waiter, &cfg)) {
        printf("FAIL pend: waiter start\n");
        return 0;
    }
    reg_pump(REG_Q_WAITER);    /* INIT: handler pends with timeout, timer armed */

    /* foreign event lands in the not-ready window: queued, waiter becomes
     * limitted && ready */
    if (VSF_ERR_NONE != vsf_eda_post_evt(&reg_waiter.use_as__vsf_eda_t, 0x40)) {
        printf("FAIL pend: foreign post rejected before due\n");
        return 0;
    }

    /* expire: kernel task walk posts VSF_EVT_TIMER to the waiter -- broken
     * tree drops it here (is_limitted && is_ready rejection, no re-arm) */
    reg_tick_set(2200);
    reg_kernel_tick();
    reg_pump(REG_Q_WAITER);    /* foreign event delivered; fixed tree re-arms */
    reg_tick_set(2300);
    reg_kernel_tick();
    reg_pump(REG_Q_WAITER);    /* fixed tree delivers the timeout */

    if (!reg_reason_seen) {
        printf("FAIL pend: timeout event never delivered (waiter stuck)\n");
        return 0;
    }
    if (reg_reason != VSF_SYNC_TIMEOUT) {
        printf("FAIL pend: unexpected reason %d\n", (int)reg_reason);
        return 0;
    }
    printf("PASS pend: timeout delivered after foreign event window\n");
    return 1;
}

/* ============ main ============ */

int main(void)
{
    int ok = 1;
#if !defined(__VSF_OS_CFG_EVTQ_ARRAY)
    vsf_evt_node_t **indirect = &reg_node_free;
    for (int i = 0; i < 16; i++) {
        *indirect = &reg_node_pool[i];
        indirect = (vsf_evt_node_t **)&reg_node_pool[i].use_as__vsf_slist_node_t.next;
    }
    *indirect = NULL;
#endif

#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
    static vsf_evt_node_t reg_q_nodes[REG_QUEUE_NUM][4];
#endif
    for (int i = 0; i < REG_QUEUE_NUM; i++) {
#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
        memset(reg_q_nodes[i], 0, sizeof(reg_q_nodes[i]));
        reg_evtqs[i].node = reg_q_nodes[i];
        reg_evtqs[i].bitsize = 2;
#endif
        vsf_evtq_init(&reg_evtqs[i]);
    }
    __vsf_set_cur_evtq(NULL);

    vsf_kernel_cfg_t cfg = { 2, 2 };
    vsf_kernel_init(&cfg);
    if (VSF_ERR_NONE != vsf_kernel_start()) {
        printf("FAIL: kernel start\n");
        return 1;
    }
    reg_pump(REG_Q_KERNEL);

    ok &= test_callback_timer_remove_race();
    ok &= test_pend_timeout_survives_foreign_event();

    printf("%s\n", ok ? "REGRESSION PASS" : "REGRESSION FAIL");
    return ok ? 0 : 1;
}
