#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_timq.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

static void __vsf_test_timq_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        /* vsf_timq_insert ordering across systimer tick wrap-around with equal-due ties */
        vsf_timer_queue_t q;
        vsf_timq_init(&q);

        vsf_teda_t a, b, c, d, e;
        memset(&a, 0, sizeof(a));
        memset(&b, 0, sizeof(b));
        memset(&c, 0, sizeof(c));
        memset(&d, 0, sizeof(d));
        memset(&e, 0, sizeof(e));

        a.due = (vsf_systimer_tick_t)0x00000020u;
        b.due = (vsf_systimer_tick_t)0 - (vsf_systimer_tick_t)0x20u;
        c.due = (vsf_systimer_tick_t)0x00000004u;
        d.due = (vsf_systimer_tick_t)0 - (vsf_systimer_tick_t)0x08u;
        e.due = (vsf_systimer_tick_t)0x00000004u;

        vsf_timq_insert(&q, &a);
        vsf_timq_insert(&q, &b);
        vsf_timq_insert(&q, &c);
        vsf_timq_insert(&q, &d);
        vsf_timq_insert(&q, &e);

        vsf_teda_t *out = NULL;
        vsf_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &b);
        vsf_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &d);
        vsf_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, (out == &c) || (out == &e));
        vsf_teda_t *first_tie = out;
        vsf_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == ((first_tie == &c) ? &e : &c));
        vsf_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &a);
        vsf_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == NULL);
    } else if (case_idx == 1u) {
        /* vsf_callback_timq_insert ordering across systimer tick wrap-around */
        vsf_timer_queue_t q;
        vsf_callback_timq_init(&q);

        vsf_callback_timer_t a, b, c, d;
        memset(&a, 0, sizeof(a));
        memset(&b, 0, sizeof(b));
        memset(&c, 0, sizeof(c));
        memset(&d, 0, sizeof(d));

        a.due = (vsf_systimer_tick_t)0x00000010u;
        b.due = (vsf_systimer_tick_t)0 - (vsf_systimer_tick_t)0x10u;
        c.due = (vsf_systimer_tick_t)0x00000001u;
        d.due = (vsf_systimer_tick_t)0 - (vsf_systimer_tick_t)0x06u;

        vsf_callback_timq_insert(&q, &a);
        vsf_callback_timq_insert(&q, &b);
        vsf_callback_timq_insert(&q, &c);
        vsf_callback_timq_insert(&q, &d);

        vsf_callback_timer_t *out = NULL;
        vsf_callback_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &b);
        vsf_callback_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &d);
        vsf_callback_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &c);
        vsf_callback_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == &a);
        vsf_callback_timq_dequeue(&q, out);
        VSF_TEST_ASSERT_CTX(runner, out == NULL);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_kernel_timq_unit = {
    .name       = "kernel_timq_unit",
    .tags       = "unit,kernel,timq",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __vsf_test_timq_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_kernel_timq_unit);
