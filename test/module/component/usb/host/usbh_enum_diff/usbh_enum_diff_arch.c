#define __VSF_EDA_CLASS_IMPLEMENT
#include "kernel/vsf_kernel.h"
#include "hal/arch/vsf_arch.h"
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

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} sched_evt_t;

#define SCHED_QUEUE_CAP 256
static sched_evt_t s_evt_q[SCHED_QUEUE_CAP];
static int s_evt_head = 0;
static int s_evt_tail = 0;
static int s_evt_count = 0;
static vsf_eda_t *s_cur_eda = NULL;
static vsf_eda_t *s_timer_eda = NULL;
static bool s_timer_armed = false;
static uint32_t s_timer_ms = 0;
static int s_timer_set_count = 0;
static int s_timer_cancel_count = 0;

static int s_crit_balance = 0;
static int s_crit_init_count = 0;

static int s_alloc_live = 0;
static int s_alloc_total = 0;
static int s_free_total = 0;
static int s_fail_next_alloc = -1;

void vsf_test_sched_reset(void)
{
    s_evt_head = 0;
    s_evt_tail = 0;
    s_evt_count = 0;
    s_cur_eda = NULL;
    s_timer_eda = NULL;
    s_timer_armed = false;
    s_timer_ms = 0;
    s_timer_set_count = 0;
    s_timer_cancel_count = 0;
    s_crit_balance = 0;
    s_crit_init_count = 0;
}

void vsf_test_alloc_reset(void)
{
    s_alloc_live = 0;
    s_alloc_total = 0;
    s_free_total = 0;
    s_fail_next_alloc = -1;
}

int vsf_test_alloc_live_count(void) { return s_alloc_live; }
int vsf_test_alloc_total_count(void) { return s_alloc_total; }
int vsf_test_free_total_count(void) { return s_free_total; }
void vsf_test_alloc_fail_after(int n) { s_fail_next_alloc = n; }
int vsf_test_crit_balance(void) { return s_crit_balance; }
int vsf_test_crit_init_count(void) { return s_crit_init_count; }
bool vsf_test_timer_is_armed(void) { return s_timer_armed; }
uint32_t vsf_test_timer_ms(void) { return s_timer_ms; }
int vsf_test_evt_pending_count(void) { return s_evt_count; }

void *vsf_test_usbh_malloc(uint_fast32_t size)
{
    if (s_fail_next_alloc == 0) {
        s_fail_next_alloc = -1;
        return NULL;
    }
    if (s_fail_next_alloc > 0) {
        s_fail_next_alloc--;
    }
    void *p = malloc(size);
    if (p != NULL) {
        s_alloc_live++;
        s_alloc_total++;
    }
    return p;
}

void *vsf_test_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return vsf_test_usbh_malloc(size);
}

void vsf_test_usbh_free(void *buffer)
{
    if (buffer != NULL) {
        s_alloc_live--;
        s_free_total++;
        free(buffer);
    }
}

static void sched_push(vsf_eda_t *eda, vsf_evt_t evt, void *msg)
{
    if (s_evt_count >= SCHED_QUEUE_CAP) {
        fprintf(stderr, "sched_push overflow\n");
        abort();
    }
    s_evt_q[s_evt_tail].eda = eda;
    s_evt_q[s_evt_tail].evt = evt;
    s_evt_q[s_evt_tail].msg = msg;
    s_evt_tail = (s_evt_tail + 1) % SCHED_QUEUE_CAP;
    s_evt_count++;
}

bool vsf_test_sched_step(void)
{
    if (s_evt_count == 0) {
        return false;
    }
    sched_evt_t item = s_evt_q[s_evt_head];
    s_evt_head = (s_evt_head + 1) % SCHED_QUEUE_CAP;
    s_evt_count--;
    s_cur_eda = item.eda;
    if (item.eda != NULL && item.eda->fn.evthandler != NULL) {
        item.eda->fn.evthandler(item.eda, item.evt);
    }
    s_cur_eda = NULL;
    return true;
}

bool vsf_test_sched_fire_timer(void)
{
    if (!s_timer_armed) {
        return false;
    }
    vsf_eda_t *eda = s_timer_eda;
    s_timer_armed = false;
    s_timer_eda = NULL;
    s_timer_ms = 0;
    sched_push(eda, VSF_EVT_TIMER, NULL);
    return true;
}

int vsf_test_sched_drain(int max_steps)
{
    int steps = 0;
    while (steps < max_steps && vsf_test_sched_step()) {
        steps++;
    }
    return steps;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    sched_push(pthis, VSF_EVT_INIT, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    sched_push(this_ptr, evt, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    sched_push(this_ptr, VSF_EVT_MESSAGE, msg);
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return s_cur_eda;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    s_timer_eda = s_cur_eda;
    s_timer_armed = true;
    s_timer_ms = (uint32_t)tick;
    s_timer_set_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    s_timer_armed = false;
    s_timer_eda = NULL;
    s_timer_ms = 0;
    s_timer_cancel_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)cur_value;
    (void)max_value;
    if (this_ptr != NULL) {
        memset(this_ptr, 0, sizeof(*this_ptr));
    }
    s_crit_init_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)this_ptr;
    (void)timeout;
    (void)eda;
    s_crit_balance++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    return vsf_eda_sync_decrease_ex(this_ptr, timeout, NULL);
}

vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *this_ptr, vsf_eda_t *eda)
{
    (void)this_ptr;
    (void)eda;
    s_crit_balance--;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    return vsf_eda_sync_increase_ex(this_ptr, NULL);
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
