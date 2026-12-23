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
extern void reg_tick_set(uint64_t tick);

#define REG_QUEUE_NUM 2
#define REG_Q_WAITER  0
#define REG_Q_KERNEL  1

static vsf_evtq_t __reg_evtqs[REG_QUEUE_NUM];
#if !defined(__VSF_OS_CFG_EVTQ_ARRAY)
static vsf_evt_node_t __reg_node_pool[16];
static vsf_evt_node_t *__reg_node_free;
#endif
static bool __reg_swi_pending[REG_QUEUE_NUM];

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < REG_QUEUE_NUM)) {
        return &__reg_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - __reg_evtqs);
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
    int idx = (int)(this_ptr - __reg_evtqs);
    if ((idx >= 0) && (idx < REG_QUEUE_NUM)) {
        __reg_swi_pending[idx] = true;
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
    vsf_evt_node_t *node = __reg_node_free;
    if (node != NULL) {
        __reg_node_free = (vsf_evt_node_t *)node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = &__reg_node_free->use_as__vsf_slist_node_t;
    __reg_node_free = node;
}
#endif

static void __reg_pump(int prio)
{
    int guard = 64;
    while (__reg_swi_pending[prio] && (guard-- > 0)) {
        __reg_swi_pending[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__reg_evtqs[prio]);
        vsf_evtq_poll(&__reg_evtqs[prio]);
        __vsf_set_cur_evtq(old);
    }
}

static void __reg_kernel_tick(void)
{
    extern void vsf_systimer_on_tick(void);
    vsf_systimer_on_tick();
    __reg_pump(REG_Q_KERNEL);
}

static vsf_sync_t __reg_sync;
static vsf_teda_t __reg_waiter;
static vsf_sync_reason_t __reg_reason;
static bool __reg_reason_seen;

static void __reg_waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_eda_sync_decrease(&__reg_sync, 100);
    } else if (evt == VSF_EVT_TIMER) {
        __reg_reason = vsf_eda_sync_get_reason(&__reg_sync, evt);
        __reg_reason_seen = true;
    }
}

static int __test_pend_timeout_survives_foreign_event(void)
{
    __reg_reason_seen = false;
    __reg_reason = VSF_SYNC_FAIL;
    if (VSF_ERR_NONE != vsf_eda_sync_init(&__reg_sync, 0, 1)) {
        printf("FAIL pend: sync init\n");
        return 0;
    }

    reg_tick_set(1000);
    vsf_eda_cfg_t cfg = { 0 };
    cfg.priority = REG_Q_WAITER;
    cfg.fn.evthandler = __reg_waiter_evthandler;
    if (VSF_ERR_NONE != vsf_teda_start(&__reg_waiter, &cfg)) {
        printf("FAIL pend: waiter start\n");
        return 0;
    }
    __reg_pump(REG_Q_WAITER);

    if (VSF_ERR_NONE != vsf_eda_post_evt(&__reg_waiter.use_as__vsf_eda_t, 0x40)) {
        printf("FAIL pend: foreign post rejected before due\n");
        return 0;
    }

    reg_tick_set(2200);
    __reg_kernel_tick();
    __reg_pump(REG_Q_WAITER);
    reg_tick_set(2300);
    __reg_kernel_tick();
    __reg_pump(REG_Q_WAITER);

    if (!__reg_reason_seen) {
        printf("FAIL pend: timeout event never delivered (waiter stuck)\n");
        return 0;
    }
    if (__reg_reason != VSF_SYNC_TIMEOUT) {
        printf("FAIL pend: unexpected reason %d\n", (int)__reg_reason);
        return 0;
    }
    printf("PASS pend: timeout delivered after foreign event window\n");
    return 1;
}

int main(void)
{
#if !defined(__VSF_OS_CFG_EVTQ_ARRAY)
    vsf_evt_node_t **indirect = &__reg_node_free;
    for (int i = 0; i < 16; i++) {
        *indirect = &__reg_node_pool[i];
        indirect = (vsf_evt_node_t **)&__reg_node_pool[i].use_as__vsf_slist_node_t.next;
    }
    *indirect = NULL;
#else
    static vsf_evt_node_t reg_q_nodes[REG_QUEUE_NUM][4];
#endif

    for (int i = 0; i < REG_QUEUE_NUM; i++) {
#if defined(__VSF_OS_CFG_EVTQ_ARRAY)
        memset(reg_q_nodes[i], 0, sizeof(reg_q_nodes[i]));
        __reg_evtqs[i].node = reg_q_nodes[i];
        __reg_evtqs[i].bitsize = 2;
#endif
        vsf_evtq_init(&__reg_evtqs[i]);
    }
    __vsf_set_cur_evtq(NULL);

    vsf_kernel_cfg_t cfg = { 2, 2 };
    vsf_kernel_init(&cfg);
    if (VSF_ERR_NONE != vsf_kernel_start()) {
        printf("FAIL: kernel start\n");
        return 1;
    }
    __reg_pump(REG_Q_KERNEL);

    int ok = __test_pend_timeout_survives_foreign_event();
    printf("%s\n", ok ? "REGRESSION PASS" : "REGRESSION FAIL");
    return ok ? 0 : 1;
}
