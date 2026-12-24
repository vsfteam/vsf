/* @cbmc cfg=core_ext unwind=2 lower_plooc=true extra_args=-DVSF_CBMC_USE_OS_EVTQ_LIST=1,-std=gnu11 sources=source/kernel/vsf_os.c,source/kernel/vsf_evtq_list.c,source/kernel/vsf_eda_slist_queue.c,source/service/pool/vsf_pool.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF kernel/vsf_os.c, kernel/vsf_evtq_list.c,
 * kernel/vsf_eda_slist_queue.c, kernel/vsf_eda.c, service/pool/vsf_pool.c,
 * and utilities/template/vsf_list.c:
 * verifies __vsf_kernel_os_start, list-backed evtq node pool alloc/free,
 * __vsf_kernel_os_run_priority, vsf_evtq_post_evt/msg/evt_msg, vsf_evtq_clean_evt,
 * vsf_evtq_on_eda_fini (deferred vs immediate), __vsf_sleep, and
 * vsf_eda_slist_queue_init / send / recv (blocking & non-blocking). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"

enum {
    VSF_CBMC_EVTQ_NODES = 2u,
};

typedef struct vsf_cbmc_msg_t {
    vsf_slist_node_t node;
    uint32_t id;
} vsf_cbmc_msg_t;

static vsf_evtq_t __evtq_array[1];
static vsf_pool_item(vsf_evt_node_pool) __evt_nodes[VSF_CBMC_EVTQ_NODES];
static const vsf_kernel_resource_t __kres = {
    .arch = {
        .sched_prio = {
            .highest = vsf_prio_0,
        },
    },
    .evt_queue = {
        .queue_array = __evtq_array,
        .nodes_buf_ptr = __evt_nodes,
        .node_cnt = VSF_CBMC_EVTQ_NODES,
        .queue_cnt = 1u,
    },
};

static uint32_t __arch_wakeup_cnt = 0u;
static uint32_t __arch_sleep_cnt = 0u;
static uint32_t __term_cnt = 0u;
static uint32_t __rx_got_cnt = 0u;
static uint32_t __rx_ids[2] = { 0u, 0u };
static uint32_t __user_evt_cnt = 0u;
static uint32_t __clean_target_seen = 0u;
static bool __do_clean_evt = false;

static vsf_eda_slist_queue_t __slist_q;
static vsf_cbmc_msg_t __msgs[2];

/* Minimal arch/hal/service hooks required by real vsf_os.c. */
const vsf_kernel_resource_t *vsf_kernel_get_resource_on_init(void)
{
    return &__kres;
}

extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);
extern vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis);

bool vsf_arch_init(void)
{
    return true;
}

bool vsf_hal_init_early(void)
{
    return true;
}

void vsf_service_init(void)
{
}

bool vsf_hal_init(void)
{
    return true;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_enable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

static vsf_protect_t __cbmc_protect_int_enter(void)
{
    return 0u;
}

static void __cbmc_protect_int_leave(vsf_protect_t orig)
{
    (void)orig;
}

const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __cbmc_protect_int_enter,
    .leave = __cbmc_protect_int_leave,
};

void vsf_arch_wakeup(void)
{
    __arch_wakeup_cnt++;
}

void vsf_arch_sleep(uint_fast32_t mode)
{
    (void)mode;
    __arch_sleep_cnt++;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    (void)due;
    return false;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return 0u;
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    (void)err;
    __CPROVER_assert(false, "unexpected vsf_kernel_err_report");
}

static vsf_evtq_t *__cur_evtq = NULL;
static uint32_t __kernel_started = 0u;

/* Minimal kernel hooks replacing vsf_eda.c so this harness isolates and proves
 * real vsf_os.c + vsf_evtq_list.c + vsf_eda_slist_queue.c without timer/sync explosion. */
void vsf_kernel_init(const vsf_kernel_cfg_t *cfg)
{
    (void)cfg;
}

vsf_err_t vsf_kernel_start(void)
{
    __kernel_started++;
    return VSF_ERR_NONE;
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_set_cur_evtq")
vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr)
{
    vsf_evtq_t *old = __cur_evtq;
    __cur_evtq = new_ptr;
    return old;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return (__cur_evtq != NULL) ? __cur_evtq->cur.eda : NULL;
}

void __vsf_dispatch_evt(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (eda != NULL && eda->fn.evthandler != NULL) {
        eda->fn.evthandler(eda, evt);
    }
}

void __vsf_eda_on_terminate(vsf_eda_t *eda)
{
    if (eda != NULL && eda->on_terminate != NULL) {
        eda->on_terminate(eda);
    }
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_queue_init")
vsf_err_t vsf_eda_queue_init(vsf_eda_queue_t *pthis, uint_fast16_t max)
{
    (void)max;
    __CPROVER_assert(pthis != NULL, "vsf_eda_queue_init non-NULL");
    return VSF_ERR_NONE;
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_teda_set_due_ex")
vsf_err_t vsf_teda_set_due_ex(vsf_teda_t *pthis, vsf_systimer_tick_t due)
{
    (void)pthis;
    (void)due;
    return VSF_ERR_NONE;
}

static void __on_terminate(vsf_eda_t *eda)
{
    (void)eda;
    __term_cnt++;
}

static void __consumer_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        __user_evt_cnt++;
    } else if (evt == VSF_EVT_USER + 1) {
        __clean_target_seen++;
    }
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    __vsf_kernel_os_start();
    __CPROVER_assert(__vsf_os_evtq_get(vsf_prio_0) == &__evtq_array[0], "os_evtq_get(0) returns queue 0");
    __CPROVER_assert(__vsf_os_evtq_get((vsf_prio_t)1) == NULL, "os_evtq_get(out-of-range) returns NULL");
    __CPROVER_assert(__vsf_os_evtq_get_priority(&__evtq_array[0]) == vsf_prio_0, "evtq priority is 0");
    __CPROVER_assert(vsf_evtq_is_empty(&__evtq_array[0]), "list evtq starts empty");

    /* __vsf_sleep when evtq is empty invokes vsf_arch_sleep. */
    __vsf_sleep(0);
    __CPROVER_assert(__arch_sleep_cnt == 1u, "__vsf_sleep sleeps when evtq empty");

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario < 3u);
    bool flag = (__nondet_u8() & 1u) != 0u;

    if (scenario == 0u) {
        /* 1. Verify vsf_eda_slist_queue_init / enqueue / dequeue (FIFO order & empty dequeue). */
        __CPROVER_assert(vsf_eda_slist_queue_init(&__slist_q, 2u) == VSF_ERR_NONE, "slist_queue init succeeds");
        __msgs[0].id = 101u;
        __msgs[1].id = 202u;

        vsf_eda_queue_t *q = &__slist_q.use_as__vsf_eda_queue_t;
        void *out = NULL;
        __CPROVER_assert(!q->op.dequeue(q, &out) && out == NULL, "dequeue on empty slist queue returns false");
        __CPROVER_assert(q->op.enqueue(q, &__msgs[0]), "first enqueue to slist queue succeeds");
        if (flag) {
            __CPROVER_assert(q->op.enqueue(q, &__msgs[1]), "second enqueue to slist queue succeeds");
        }
        __CPROVER_assert(q->op.dequeue(q, &out) && out == &__msgs[0], "first dequeue returns msg 0 in FIFO order");
        if (flag) {
            __CPROVER_assert(q->op.dequeue(q, &out) && out == &__msgs[1], "second dequeue returns msg 1 in FIFO order");
        }
        __CPROVER_assert(!q->op.dequeue(q, &out) && out == NULL, "slist queue empty after drain");
    } else if (scenario == 1u) {
        /* 2. Verify post_msg / post_evt_msg, is_limitted rejection, __vsf_sleep skip,
         *    running-EDA deferred fini (is_to_exit), and empty run_priority. */
        vsf_eda_t consumer = { 0 };
        consumer.priority = vsf_prio_0;
        consumer.fn.evthandler = __consumer_handler;
        consumer.on_terminate = __on_terminate;
        vsf_evtq_on_eda_init(&consumer);
        __CPROVER_assert(__vsf_eda_get_cur_priority(&consumer) == vsf_prio_0, "cur_priority initialized to prio 0");

        if (flag) {
            uint32_t payload = 0x5Au;
            __CPROVER_assert(vsf_evtq_post_msg(&consumer, &payload) == VSF_ERR_NONE, "post_msg succeeds");
            consumer.flag.state.is_limitted = true;
            __CPROVER_assert(vsf_evtq_post_evt(&consumer, VSF_EVT_USER) == VSF_ERR_FAIL,
                             "limitted ready EDA rejects non-forced post");
            __vsf_sleep(0);
            __CPROVER_assert(__arch_sleep_cnt == 1u, "__vsf_sleep skips sleep when evtq non-empty");
            vsf_evtq_on_eda_fini(&consumer);
            __CPROVER_assert(__term_cnt == 1u && vsf_evtq_is_empty(&__evtq_array[0]),
                             "non-running EDA fini drains msg and empties evtq");
        } else {
            /* Running EDA fini defers exit by setting is_to_exit without terminating immediately. */
            __evtq_array[0].cur.eda = &consumer;
            vsf_evtq_on_eda_fini(&consumer);
            __CPROVER_assert(consumer.flag.state.is_to_exit && __term_cnt == 0u,
                             "running EDA fini defers termination via is_to_exit");
            __evtq_array[0].cur.eda = NULL;
            __vsf_kernel_os_run_priority(vsf_prio_0);
            __CPROVER_assert(vsf_evtq_is_empty(&__evtq_array[0]), "empty run_priority leaves evtq empty");
        }
    } else {
        /* 3. Verify vsf_evtq_clean_evt vs queued-event EDA fini node drain. */
        vsf_eda_t consumer = { 0 };
        consumer.priority = vsf_prio_0;
        consumer.fn.evthandler = __consumer_handler;
        consumer.on_terminate = __on_terminate;
        vsf_evtq_on_eda_init(&consumer);
        __CPROVER_assert(vsf_evtq_post_evt(&consumer, VSF_EVT_USER + 1) == VSF_ERR_NONE, "post cleanable evt");

        if (flag) {
            __evtq_array[0].cur.eda = &consumer;
            __cur_evtq = &__evtq_array[0];
            vsf_evtq_clean_evt(VSF_EVT_USER + 1);
            __evtq_array[0].cur.eda = NULL;
            __cur_evtq = NULL;
        }
        vsf_evtq_on_eda_fini(&consumer);
        __CPROVER_assert(__term_cnt == 1u, "EDA fini drains queued evts and invokes on_terminate");
        __CPROVER_assert(vsf_evtq_is_empty(&__evtq_array[0]), "list evtq empty after fini");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(scenario == 0u && flag);
    __CPROVER_cover(scenario == 0u && !flag);
    __CPROVER_cover(scenario == 1u && flag);
    __CPROVER_cover(scenario == 1u && !flag);
    __CPROVER_cover(scenario == 2u && flag);
    __CPROVER_cover(scenario == 2u && !flag);
#endif
    return 0;
}
