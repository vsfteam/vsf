#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool g_vsf_test_catch_assert = false;
int g_vsf_test_assert_count = 0;
const char *g_vsf_test_last_assert_expr = NULL;
const char *g_vsf_test_last_assert_file = NULL;
int g_vsf_test_last_assert_line = 0;
jmp_buf g_vsf_test_assert_jmp;

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    g_vsf_test_assert_count++;
    g_vsf_test_last_assert_expr = expr;
    g_vsf_test_last_assert_file = file;
    g_vsf_test_last_assert_line = line;
    if (g_vsf_test_catch_assert) {
        longjmp(g_vsf_test_assert_jmp, 1);
    }
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

static bool s_irq_disabled = false;

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = !s_irq_disabled;
    s_irq_disabled = !level;
    return prev;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = !s_irq_disabled;
    s_irq_disabled = true;
    return prev;
}

#ifdef __WIN__
vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)vsf_disable_interrupt();
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel)
{
    vsf_set_interrupt((vsf_gint_state_t)origlevel);
}
#endif

int_fast8_t vsf_ffs32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) != 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) == 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8); i++) {
        if ((a & ((uintalu_t)1 << i)) != 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    return malloc(size);
}

void vsf_heap_free_imp(void *buffer)
{
    free(buffer);
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

typedef struct mock_eda_evt_t {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} mock_eda_evt_t;

#define MOCK_EVTQ_CAP 64

static mock_eda_evt_t s_evtq[MOCK_EVTQ_CAP];
static int s_evtq_head = 0;
static int s_evtq_tail = 0;
static int s_evtq_count = 0;
static void *s_cur_msg = NULL;

vsf_eda_t *g_mock_registered_teda = NULL;
bool g_mock_timer_armed = false;
uint32_t g_mock_timer_ms = 0;
int g_mock_timer_set_count = 0;
int g_mock_timer_cancel_count = 0;
int g_mock_post_msg_fail_count = 0;
int g_mock_post_msg_rejected_total = 0;

void mock_eda_reset(void)
{
    s_evtq_head = 0;
    s_evtq_tail = 0;
    s_evtq_count = 0;
    s_cur_msg = NULL;
    g_mock_registered_teda = NULL;
    g_mock_timer_armed = false;
    g_mock_timer_ms = 0;
    g_mock_timer_set_count = 0;
    g_mock_timer_cancel_count = 0;
    g_mock_post_msg_fail_count = 0;
    g_mock_post_msg_rejected_total = 0;
}

int mock_eda_pending_count(void)
{
    return s_evtq_count;
}

bool mock_eda_step_one(void)
{
    if (s_evtq_count == 0) {
        return false;
    }
    mock_eda_evt_t item = s_evtq[s_evtq_head];
    s_evtq_head = (s_evtq_head + 1) % MOCK_EVTQ_CAP;
    s_evtq_count--;

    void *prev_msg = s_cur_msg;
    s_cur_msg = item.msg;
    if (item.eda != NULL && item.eda->fn.evthandler != NULL) {
        item.eda->fn.evthandler(item.eda, item.evt);
    }
    s_cur_msg = prev_msg;
    return true;
}

int mock_eda_drain(int max_steps)
{
    int steps = 0;
    while (steps < max_steps && mock_eda_step_one()) {
        steps++;
    }
    return steps;
}

bool mock_eda_fire_timer(void)
{
    if (!g_mock_timer_armed || g_mock_registered_teda == NULL) {
        return false;
    }
    g_mock_timer_armed = false;
    g_mock_timer_ms = 0;
    if (g_mock_registered_teda->fn.evthandler != NULL) {
        g_mock_registered_teda->fn.evthandler(g_mock_registered_teda, VSF_EVT_TIMER);
    }
    return true;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_mock_registered_teda = pthis;
    if (pthis != NULL && pthis->fn.evthandler != NULL) {
        pthis->fn.evthandler(pthis, VSF_EVT_INIT);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    g_mock_timer_armed = true;
    g_mock_timer_ms = (uint32_t)tick;
    g_mock_timer_set_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick)
{
    (void)pthis;
    return vsf_teda_set_timer(tick);
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    g_mock_timer_armed = false;
    g_mock_timer_ms = 0;
    g_mock_timer_cancel_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    if (s_evtq_count >= MOCK_EVTQ_CAP) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    s_evtq[s_evtq_tail].eda = pthis;
    s_evtq[s_evtq_tail].evt = evt;
    s_evtq[s_evtq_tail].msg = NULL;
    s_evtq_tail = (s_evtq_tail + 1) % MOCK_EVTQ_CAP;
    s_evtq_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg)
{
    if (g_mock_post_msg_fail_count > 0) {
        g_mock_post_msg_fail_count--;
        g_mock_post_msg_rejected_total++;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    if (s_evtq_count >= MOCK_EVTQ_CAP) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    s_evtq[s_evtq_tail].eda = pthis;
    s_evtq[s_evtq_tail].evt = VSF_EVT_MESSAGE;
    s_evtq[s_evtq_tail].msg = msg;
    s_evtq_tail = (s_evtq_tail + 1) % MOCK_EVTQ_CAP;
    s_evtq_count++;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return s_cur_msg;
}
