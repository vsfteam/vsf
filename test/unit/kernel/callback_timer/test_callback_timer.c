#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdint.h>

extern void vsf_kernel_unit_boot(void);
extern void vsf_kernel_unit_pump(void);
extern void vsf_kernel_unit_tick_set(vsf_systimer_tick_t tick);
extern void vsf_kernel_unit_tick_advance(vsf_systimer_tick_t delta);

static uint32_t __cb_a_count;
static uint32_t __cb_b_count;

static void __on_timer_a(vsf_callback_timer_t *timer)
{
    (void)timer;
    __cb_a_count++;
}

static void __on_timer_b(vsf_callback_timer_t *timer)
{
    (void)timer;
    __cb_b_count++;
}

static void __vsf_test_callback_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* ISR add followed by remove before VSF_KERNEL_EVT_CALLBACK_TIMER_ADD runs */
        vsf_kernel_unit_boot();
        vsf_kernel_unit_tick_set(100u);
        __cb_b_count = 0u;

        vsf_callback_timer_t timer_b = {
            .on_timer = __on_timer_b,
        };
        vsf_callback_timer_init(&timer_b);
        /* Dirty node links simulate stale pointers before vsf_dlist_init_node */
        timer_b.timer_node.prev = (vsf_dlist_node_t *)(uintptr_t)0xDEAD0001u;
        timer_b.timer_node.next = (vsf_dlist_node_t *)(uintptr_t)0xDEAD0002u;

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_callback_timer_add_due_isr(&timer_b, 150u));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_callback_timer_remove(&timer_b));
        VSF_TEST_ASSERT_EQ_CTX(runner, timer_b.due, 0u);

        vsf_kernel_unit_pump();
        vsf_kernel_unit_tick_advance(100u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __cb_b_count, 0u);
    } else if (case_idx == 1u) {
        /* Active timer in callback_timq survives non-member ISR-add/remove race */
        vsf_kernel_unit_boot();
        vsf_kernel_unit_tick_set(100u);
        __cb_a_count = 0u;
        __cb_b_count = 0u;

        vsf_callback_timer_t timer_a = { .on_timer = __on_timer_a };
        vsf_callback_timer_t timer_b = { .on_timer = __on_timer_b };
        vsf_callback_timer_init(&timer_a);
        vsf_callback_timer_init(&timer_b);

        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_callback_timer_add(&timer_a, 200u));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_callback_timer_add_isr(&timer_b, 50u));
        VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_callback_timer_remove_isr(&timer_b));
        VSF_TEST_ASSERT_EQ_CTX(runner, timer_b.due, 0u);

        vsf_kernel_unit_pump();
        vsf_kernel_unit_tick_advance(100u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __cb_b_count, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __cb_a_count, 0u);

        vsf_kernel_unit_tick_advance(150u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __cb_b_count, 0u);
        VSF_TEST_ASSERT_EQ_CTX(runner, __cb_a_count, 1u);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_callback_timer_unit = {
    .name       = "kernel_callback_timer_unit",
    .tags       = "unit,kernel,timer",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_callback_timer_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_callback_timer_unit);
