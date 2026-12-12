/*============================ INCLUDES ======================================*/

#include "vsf_test_arch_preempt.h"
#if (VSF_HAL_USE_TIMER == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)
#include "component/test/vsf_test/vsf_spec_runner.h"
#endif

/*============================ EMBEDDED SUITE ==============================*/

/* This suite exercises VSF EDA priority preemption and requires the kernel.
 * Build with -DVSF_TEST_KERNEL_PROFILE_EDA when targeting bare-metal. */
#if VSF_TEST_ARCH_PREEMPT_ENABLE == ENABLED
#if VSF_USE_KERNEL != ENABLED
#error \
    "arch_preempt requires VSF_USE_KERNEL == ENABLED. " \
              "Build with -DVSF_TEST_KERNEL_PROFILE_EDA"
#endif

static const vsf_test_arch_preempt_params_t __vsf_test_arch_preempt_params[VSF_TEST_ARCH_PREEMPT_CASE_COUNT] = {
    VSF_TEST_ARCH_PREEMPT_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_arch_preempt = {
    .name = "arch_preempt",
    .tags = "hal,arch,eda,kernel",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_ARCH_PREEMPT_CASE_COUNT,
    .params_stride = sizeof(vsf_test_arch_preempt_params_t),
    .timeout_ms = VSF_TEST_ARCH_PREEMPT_TIMEOUT_MS,
    .params_table = __vsf_test_arch_preempt_params,
    .run_fn = vsf_test_arch_preempt_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_arch_preempt);

#endif

/*============================ IMPLEMENTATION ================================*/

#if VSF_TEST_ARCH_PREEMPT_ENABLE == ENABLED

/* Busy-wait: each step adds __WORKER_BUSY_STEP_MS. Highest-priority worker
 * spins the shortest time, lowest the longest, so completion order is
 * unambiguously determined by priority, not coincidence. */
#ifndef VSF_TEST_ARCH_PREEMPT_BUSY_BASE_MS
#define VSF_TEST_ARCH_PREEMPT_BUSY_BASE_MS 10
#endif
#ifndef VSF_TEST_ARCH_PREEMPT_BUSY_STEP_MS
#define VSF_TEST_ARCH_PREEMPT_BUSY_STEP_MS 40
#endif

static vsf_test_arch_preempt_data_t __vsf_test_arch_preempt_data;

static uint32_t __worker_busy_ms(uint8_t id)
{
    uint8_t idx = VSF_TEST_ARCH_PREEMPT_WORKER_COUNT - 1 - id;
    return VSF_TEST_ARCH_PREEMPT_BUSY_BASE_MS + idx * VSF_TEST_ARCH_PREEMPT_BUSY_STEP_MS;
}

/* Work-item priorities, indexed by worker id (0 = highest priority).
 * Uses relative offsets from vsf_prio_highest so we adapt to whatever
 * VSF_OS_CFG_PRIORITY_NUM the board configures. */
static const vsf_prio_t __worker_prio[VSF_TEST_ARCH_PREEMPT_WORKER_COUNT] = {
    vsf_prio_highest - 0,
    vsf_prio_highest - 1,
};

/* Compile-time guard: need at least WORKER_COUNT priority levels */
_Static_assert(vsf_prio_highest >= VSF_TEST_ARCH_PREEMPT_WORKER_COUNT - 1,
               "arch_preempt: increase VSF_OS_CFG_PRIORITY_NUM to at least WORKER_COUNT");

/* Worker EDA struct — one instance per priority level */
typedef struct arch_preempt_worker_t {
    implement(vsf_eda_t) uint8_t id;
} arch_preempt_worker_t;

static arch_preempt_worker_t __workers[VSF_TEST_ARCH_PREEMPT_WORKER_COUNT];

#if (VSF_HAL_USE_TIMER == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)
typedef struct hw_irq_preempt_state_t {
    vsf_eda_t low_eda;
    vsf_eda_t high_eda;
    vsf_timer_t *timer_dev;
    volatile bool low_started;
    volatile bool low_finished;
    volatile bool isr_fired;
    volatile bool isr_saw_low_running;
    volatile bool high_saw_low_unfinished;
    volatile bool high_preempted;
    volatile bool high_done;
} hw_irq_preempt_state_t;

static hw_irq_preempt_state_t __hw_irq_preempt;

static void __hw_irq_preempt_timer_isr(void *target_ptr, vsf_timer_t *dev_ptr, vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(irq_mask);
    hw_irq_preempt_state_t *st = (hw_irq_preempt_state_t *)target_ptr;

    vsf_timer_irq_disable(dev_ptr, VSF_TIMER_IRQ_MASK_OVERFLOW);
    (void)vsf_timer_irq_clear(dev_ptr, VSF_TIMER_IRQ_MASK_OVERFLOW);

    st->isr_saw_low_running = st->low_started && !st->low_finished;
    st->isr_fired = true;
    (void)vsf_eda_post_evt(&st->high_eda, VSF_EVT_USER);
}

static void __hw_irq_preempt_low_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    hw_irq_preempt_state_t *st = &__hw_irq_preempt;

    switch (evt) {
    case VSF_EVT_INIT:
        break;
    case VSF_EVT_USER: {
        st->low_started = true;
        vsf_timer_irq_enable(st->timer_dev, VSF_TIMER_IRQ_MASK_OVERFLOW);

        uint64_t t0_us = vsf_test_uptime_us();
        uint32_t spin = 0u;
        while (!st->high_preempted && (spin < 5000000u)) {
            if (vsf_test_has_uptime() && ((vsf_test_uptime_us() - t0_us) >= 200000ULL)) {
                break;
            }
            spin++;
        }
        st->low_finished = true;
        vsf_eda_return();
        break;
    }
    }
}

static void __hw_irq_preempt_high_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    hw_irq_preempt_state_t *st = &__hw_irq_preempt;

    switch (evt) {
    case VSF_EVT_INIT:
        break;
    case VSF_EVT_USER:
        st->high_saw_low_unfinished = st->low_started && !st->low_finished && st->isr_fired;
        st->high_preempted = true;
        st->high_done = true;
        vsf_eda_return();
        break;
    }
}
#endif

/* Worker event handler: busy-waits then logs completion.
 *
 * When all workers are pending simultaneously the scheduler must dispatch
 * the highest-priority one first, regardless of posting order.  Completion
 * markers must appear in id order (0 -> 1 -> 2 -> 3, highest priority first). */
static void __worker_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    arch_preempt_worker_t *self = (arch_preempt_worker_t *)eda;
    switch (evt) {
    case VSF_EVT_INIT:
        break;
    case VSF_EVT_USER:
        vsf_test_delay_ms(__worker_busy_ms(self->id));
        VSF_TEST_TRACE_INFO("arch_preempt:done id=%u" VSF_TRACE_CFG_LINEEND, (unsigned)self->id);
        __vsf_test_arch_preempt_data.done[self->id] = true;
        break;
    }
}

static void __arch_preempt_run_eda_prio(void)
{
    VSF_TEST_TRACE_INFO("arch_preempt:start" VSF_TRACE_CFG_LINEEND);

    /* Initialise worker state */
    for (int i = 0; i < VSF_TEST_ARCH_PREEMPT_WORKER_COUNT; i++) {
        __workers[i].id = (uint8_t)i;
        __vsf_test_arch_preempt_data.done[i] = false;
    }

    /* Start workers and post VSF_EVT_USER atomically.
     * Events are posted in reverse priority order (lowest first) so that a
     * simple FIFO dispatch would produce the wrong completion sequence. */
    vsf_interrupt_safe()
    {
        for (int i = 0; i < VSF_TEST_ARCH_PREEMPT_WORKER_COUNT; i++) {
            vsf_eda_start(&__workers[i].use_as__vsf_eda_t, &(vsf_eda_cfg_t){
                                                               .fn.evthandler = __worker_evthandler,
                                                               .priority = __worker_prio[i],
                                                           });
        }
        for (int i = VSF_TEST_ARCH_PREEMPT_WORKER_COUNT - 1; i >= 0; i--) {
            vsf_eda_post_evt(&__workers[i].use_as__vsf_eda_t, VSF_EVT_USER);
        }
    }
    /* Protect region exits -> scheduler dispatches highest-priority task first. */

    /* Wait for all workers to complete */
    for (int i = 0; i < VSF_TEST_ARCH_PREEMPT_WORKER_COUNT; i++) {
        VSF_TEST_WAIT_UNTIL(__vsf_test_arch_preempt_data.done[i], VSF_TEST_ARCH_PREEMPT_TIMEOUT_MS);
        if (!__vsf_test_arch_preempt_data.done[i]) {
            VSF_TEST_TRACE_ERROR("arch_preempt:worker %u timed out" VSF_TRACE_CFG_LINEEND, (unsigned)i);
        }
        VSF_TEST_ASSERT(__vsf_test_arch_preempt_data.done[i]);
    }

    VSF_TEST_TRACE_INFO("arch_preempt:pass" VSF_TRACE_CFG_LINEEND);
}

static void __arch_preempt_run_hw_irq(vsf_test_ctx_t *ctx)
{
#if (VSF_HAL_USE_TIMER == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)
    vsf_timer_t *dev = (vsf_timer_t *)vsf_spec_find_inst(ctx, "hal.timer", 0u);
    if (dev == NULL) {
        VSF_TEST_SKIP("hw_timer_required");
        return;
    }

    VSF_TEST_TRACE_INFO("arch_preempt:hw_irq_preempt_eda start" VSF_TRACE_CFG_LINEEND);

    __hw_irq_preempt = (hw_irq_preempt_state_t){
        .timer_dev = dev,
    };

    vsf_timer_cfg_t cfg = {
        .period = 2000u,
        .freq   = 1000000u,
        .isr    = {
            .handler_fn = __hw_irq_preempt_timer_isr,
            .target_ptr = &__hw_irq_preempt,
            .prio       = vsf_arch_prio_highest,
        },
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_timer_init(dev, &cfg));
    while (fsm_rt_cpl != vsf_timer_enable(dev)) {
    }

    vsf_interrupt_safe()
    {
        VSF_TEST_ASSERT_ERR_NONE(
            vsf_eda_start(&__hw_irq_preempt.high_eda, &(vsf_eda_cfg_t){
                                                          .fn.evthandler = __hw_irq_preempt_high_handler,
                                                          .priority = vsf_prio_highest,
                                                      }));
        VSF_TEST_ASSERT_ERR_NONE(
            vsf_eda_start(&__hw_irq_preempt.low_eda, &(vsf_eda_cfg_t){
                                                         .fn.evthandler = __hw_irq_preempt_low_handler,
                                                         .priority = vsf_prio_0,
                                                     }));
        VSF_TEST_ASSERT_ERR_NONE(vsf_eda_post_evt(&__hw_irq_preempt.low_eda, VSF_EVT_USER));
    }

    VSF_TEST_WAIT_UNTIL(__hw_irq_preempt.low_finished && __hw_irq_preempt.high_done, VSF_TEST_ARCH_PREEMPT_TIMEOUT_MS);

    vsf_timer_irq_disable(dev, VSF_TIMER_IRQ_MASK_OVERFLOW);
    while (fsm_rt_cpl != vsf_timer_disable(dev)) {
    }
    vsf_timer_fini(dev);

    VSF_TEST_ASSERT(__hw_irq_preempt.low_started);
    VSF_TEST_ASSERT(__hw_irq_preempt.isr_fired);
    VSF_TEST_ASSERT(__hw_irq_preempt.isr_saw_low_running);
    VSF_TEST_ASSERT(__hw_irq_preempt.high_saw_low_unfinished);
    VSF_TEST_ASSERT(__hw_irq_preempt.high_preempted);
    VSF_TEST_ASSERT(__hw_irq_preempt.low_finished);

    VSF_TEST_TRACE_INFO("arch_preempt:hw_irq_preempt_eda pass" VSF_TRACE_CFG_LINEEND);
#else
    VSF_UNUSED_PARAM(ctx);
    VSF_TEST_SKIP("hw_timer_required");
#endif
}

void vsf_test_arch_preempt_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __arch_preempt_run_eda_prio();
    } else if (case_idx == 1u) {
        __arch_preempt_run_hw_irq(ctx);
    } else {
        VSF_TEST_ASSERT(case_idx < 2u);
    }
}

#endif /* VSF_TEST_ARCH_PREEMPT_ENABLE == ENABLED */

/* EOF */
