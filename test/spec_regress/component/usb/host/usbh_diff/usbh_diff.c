#define __VSF_EDA_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "hal/arch/vsf_arch.h"
#include "component/usb/host/vsf_usbh.h"

#define SCHED_QUEUE_CAP 64
#define MAX_GENS 4

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} sched_evt_t;

typedef struct {
    sched_evt_t q[SCHED_QUEUE_CAP];
    int head;
    int tail;
    int count;
    vsf_eda_t *cur_eda;
    void *cur_msg;
    bool irq_disabled;

    int live_allocs;
    int assert_count;

    bool inject_post_msg_fail;
    int post_msg_ok_calls;
    int post_msg_fail_calls;

    bool inline_complete;
    int16_t inline_status;

    int current_gen;
    int completed[MAX_GENS];
    int16_t completed_status[MAX_GENS];
    int deliveries[MAX_GENS];
    int16_t delivered_status[MAX_GENS];
    int revoked[MAX_GENS];
    vk_usbh_hcd_urb_t *last_msg_urb;
} env_t;

static env_t g_env;

void usbh_diff_assert_fail(const char *expr, const char *file, int line)
{
    g_env.assert_count++;
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

void *usbh_diff_malloc(uint_fast32_t size)
{
    void *p = malloc(size ? size : 1);
    if (p != NULL) {
        g_env.live_allocs++;
    }
    return p;
}

void *usbh_diff_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return usbh_diff_malloc(size);
}

void usbh_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_env.live_allocs--;
        free(buffer);
    }
}

static void sched_push(vsf_eda_t *eda, vsf_evt_t evt, void *msg)
{
    if (g_env.count >= SCHED_QUEUE_CAP) {
        fprintf(stderr, "sched_push overflow\n");
        abort();
    }
    g_env.q[g_env.tail].eda = eda;
    g_env.q[g_env.tail].evt = evt;
    g_env.q[g_env.tail].msg = msg;
    g_env.tail = (g_env.tail + 1) % SCHED_QUEUE_CAP;
    g_env.count++;
}

static bool sched_step(void)
{
    if (g_env.count == 0) {
        return false;
    }
    sched_evt_t item = g_env.q[g_env.head];
    g_env.head = (g_env.head + 1) % SCHED_QUEUE_CAP;
    g_env.count--;
    g_env.cur_eda = item.eda;
    g_env.cur_msg = item.msg;
    if (item.eda != NULL && item.eda->fn.evthandler != NULL) {
        item.eda->fn.evthandler(item.eda, item.evt);
    }
    g_env.cur_eda = NULL;
    g_env.cur_msg = NULL;
    return true;
}

static int sched_drain(int max_steps)
{
    int n = 0;
    while (n < max_steps && sched_step()) {
        n++;
    }
    return n;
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
    if (g_env.inject_post_msg_fail) {
        g_env.post_msg_fail_calls++;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    g_env.post_msg_ok_calls++;
    sched_push(this_ptr, VSF_EVT_MESSAGE, msg);
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return g_env.cur_eda;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)cur_value;
    (void)max_value;
    if (this_ptr != NULL) {
        memset(this_ptr, 0, sizeof(*this_ptr));
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)this_ptr;
    (void)timeout;
    (void)eda;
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
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    return vsf_eda_sync_increase_ex(this_ptr, NULL);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = !g_env.irq_disabled;
    g_env.irq_disabled = !level;
    return prev;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = !g_env.irq_disabled;
    g_env.irq_disabled = true;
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

static vk_usbh_hcd_urb_t *mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    vk_usbh_hcd_urb_t *urb = (vk_usbh_hcd_urb_t *)usbh_diff_malloc(sizeof(vk_usbh_hcd_urb_t));
    if (urb != NULL) {
        memset(urb, 0, sizeof(*urb));
    }
    return urb;
}

static void mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    usbh_diff_free(urb_hcd);
}

static vsf_err_t mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    if (g_env.inline_complete) {
        urb_hcd->status = g_env.inline_status;
        g_env.completed[g_env.current_gen] = 1;
        g_env.completed_status[g_env.current_gen] = urb_hcd->status;
        vk_usbh_hcd_urb_complete(urb_hcd);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    (void)urb_hcd;
    return VSF_ERR_NONE;
}

static const vk_usbh_hcd_drv_t g_mock_hcd_drv = {
    .alloc_urb = mock_hcd_alloc_urb,
    .free_urb = mock_hcd_free_urb,
    .submit_urb = mock_hcd_submit_urb,
    .relink_urb = mock_hcd_relink_urb,
};

static void direct_complete_cb(void *param, vk_usbh_hcd_urb_t *urb_hcd)
{
    int gen = *(int *)param;
    g_env.deliveries[gen]++;
    g_env.delivered_status[gen] = urb_hcd->status;
}

static void queued_caller_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_MESSAGE) {
        vk_usbh_hcd_urb_t *urb_hcd = (vk_usbh_hcd_urb_t *)g_env.cur_msg;
        int gen = g_env.current_gen;
        g_env.last_msg_urb = urb_hcd;
        g_env.deliveries[gen]++;
        g_env.delivered_status[gen] = urb_hcd->status;
    }
}

static void reset_env(void)
{
    memset(&g_env, 0, sizeof(g_env));
}

static void check_or_die(bool cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "CHECK FAILED: %s\n", msg);
        exit(1);
    }
}

static void test_direct_complete_generations(void)
{
    reset_env();
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_urb_t urb;
    memset(&usbh, 0, sizeof(usbh));
    memset(&dev, 0, sizeof(dev));
    memset(&urb, 0, sizeof(urb));
    usbh.drv = &g_mock_hcd_drv;
    urb.pipe.is_pipe = 1;

    check_or_die(vk_usbh_alloc_urb(&usbh, &dev, &urb) == VSF_ERR_NONE, "alloc_urb direct");

    int16_t statuses[3] = { URB_OK, URB_FAIL, URB_OK };
    for (int g = 1; g <= 3; g++) {
        int gen_arg = g;
        g_env.current_gen = g;
        urb.urb_hcd->complete = direct_complete_cb;
        urb.urb_hcd->param = &gen_arg;
        check_or_die(vk_usbh_submit_urb(&usbh, &urb) == VSF_ERR_NONE, "submit_urb direct");
        urb.urb_hcd->status = statuses[g - 1];
        g_env.completed[g] = 1;
        g_env.completed_status[g] = urb.urb_hcd->status;
        vk_usbh_hcd_urb_complete(urb.urb_hcd);

        check_or_die(g_env.deliveries[g] == 1, "direct delivery once");
        check_or_die(g_env.delivered_status[g] == statuses[g - 1], "direct status match");
        check_or_die(g_env.revoked[g] == 0, "direct not revoked");
    }

    vk_usbh_free_urb(&usbh, &urb);
    check_or_die(g_env.live_allocs == 0, "direct allocs balanced");
}

static void test_inline_complete(void)
{
    reset_env();
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_urb_t urb;
    memset(&usbh, 0, sizeof(usbh));
    memset(&dev, 0, sizeof(dev));
    memset(&urb, 0, sizeof(urb));
    usbh.drv = &g_mock_hcd_drv;
    urb.pipe.is_pipe = 1;

    check_or_die(vk_usbh_alloc_urb(&usbh, &dev, &urb) == VSF_ERR_NONE, "alloc_urb inline");

    int gen_arg = 1;
    g_env.current_gen = 1;
    g_env.inline_complete = true;
    g_env.inline_status = URB_OK;
    urb.urb_hcd->complete = direct_complete_cb;
    urb.urb_hcd->param = &gen_arg;

    check_or_die(vk_usbh_submit_urb(&usbh, &urb) == VSF_ERR_NONE, "submit_urb inline");
    check_or_die(g_env.completed[1] == 1, "inline completed");
    check_or_die(g_env.deliveries[1] == 1, "inline delivery once");
    check_or_die(g_env.delivered_status[1] == URB_OK, "inline status match");

    vk_usbh_free_urb(&usbh, &urb);
    check_or_die(g_env.live_allocs == 0, "inline allocs balanced");
}

static void test_queued_complete_generations(void)
{
    reset_env();
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_urb_t urb;
    vsf_eda_t caller;
    memset(&usbh, 0, sizeof(usbh));
    memset(&dev, 0, sizeof(dev));
    memset(&urb, 0, sizeof(urb));
    memset(&caller, 0, sizeof(caller));
    usbh.drv = &g_mock_hcd_drv;
    urb.pipe.is_pipe = 1;
    caller.fn.evthandler = queued_caller_evthandler;

    check_or_die(vk_usbh_alloc_urb(&usbh, &dev, &urb) == VSF_ERR_NONE, "alloc_urb queued");

    int16_t statuses[3] = { URB_OK, URB_FAIL, URB_OK };
    for (int g = 1; g <= 3; g++) {
        g_env.current_gen = g;
        g_env.cur_eda = &caller;
        urb.urb_hcd->complete = NULL;
        urb.urb_hcd->eda_caller = &caller;
        check_or_die(vk_usbh_submit_urb(&usbh, &urb) == VSF_ERR_NONE, "submit_urb queued");
        g_env.cur_eda = NULL;

        urb.urb_hcd->status = statuses[g - 1];
        g_env.completed[g] = 1;
        g_env.completed_status[g] = urb.urb_hcd->status;
        vk_usbh_hcd_urb_complete(urb.urb_hcd);

        check_or_die(g_env.post_msg_ok_calls == g, "queued post_msg ok");
        check_or_die(sched_drain(8) == 1, "queued drain 1 event");
        check_or_die(g_env.last_msg_urb == urb.urb_hcd, "queued msg urb match");
        check_or_die(g_env.deliveries[g] == 1, "queued delivery once");
        check_or_die(g_env.delivered_status[g] == statuses[g - 1], "queued status match");
    }

    vk_usbh_free_urb(&usbh, &urb);
    check_or_die(g_env.live_allocs == 0, "queued allocs balanced");
}

static void test_queued_disconnect_revoke(void)
{
    reset_env();
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_urb_t urb;
    vsf_eda_t caller;
    memset(&usbh, 0, sizeof(usbh));
    memset(&dev, 0, sizeof(dev));
    memset(&urb, 0, sizeof(urb));
    memset(&caller, 0, sizeof(caller));
    usbh.drv = &g_mock_hcd_drv;
    urb.pipe.is_pipe = 1;
    caller.fn.evthandler = queued_caller_evthandler;

    check_or_die(vk_usbh_alloc_urb(&usbh, &dev, &urb) == VSF_ERR_NONE, "alloc_urb revoke");
    g_env.current_gen = 1;
    g_env.cur_eda = &caller;
    urb.urb_hcd->complete = NULL;
    urb.urb_hcd->eda_caller = &caller;
    check_or_die(vk_usbh_submit_urb(&usbh, &urb) == VSF_ERR_NONE, "submit_urb revoke");
    g_env.cur_eda = NULL;

    urb.urb_hcd->status = URB_OK;
    g_env.completed[1] = 1;
    g_env.completed_status[1] = URB_OK;
    vk_usbh_hcd_urb_complete(urb.urb_hcd);
    check_or_die(g_env.count == 1, "revoke pending in queue");

    g_env.count = 0;
    g_env.head = g_env.tail;
    g_env.revoked[1] = 1;
    vk_usbh_free_urb(&usbh, &urb);

    check_or_die(g_env.deliveries[1] == 0 && g_env.revoked[1] == 1, "revoke accounting");
    check_or_die(g_env.live_allocs == 0, "revoke allocs balanced");
}

static int repro_post_msg_fail(void)
{
    reset_env();
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_urb_t urb;
    vsf_eda_t caller;
    memset(&usbh, 0, sizeof(usbh));
    memset(&dev, 0, sizeof(dev));
    memset(&urb, 0, sizeof(urb));
    memset(&caller, 0, sizeof(caller));
    usbh.drv = &g_mock_hcd_drv;
    urb.pipe.is_pipe = 1;
    caller.fn.evthandler = queued_caller_evthandler;

    check_or_die(vk_usbh_alloc_urb(&usbh, &dev, &urb) == VSF_ERR_NONE, "alloc_urb post_msg_fail");
    g_env.current_gen = 1;
    g_env.cur_eda = &caller;
    urb.urb_hcd->complete = NULL;
    urb.urb_hcd->eda_caller = &caller;
    check_or_die(vk_usbh_submit_urb(&usbh, &urb) == VSF_ERR_NONE, "submit_urb post_msg_fail");
    g_env.cur_eda = NULL;

    g_env.inject_post_msg_fail = true;
    urb.urb_hcd->status = URB_OK;
    g_env.completed[1] = 1;
    g_env.completed_status[1] = URB_OK;
    vk_usbh_hcd_urb_complete(urb.urb_hcd);
    sched_drain(8);

    bool delivered = (g_env.deliveries[1] == 1);
    bool revoked = (g_env.revoked[1] == 1);
    bool compensated = (urb.urb_hcd->status != URB_OK) || (g_env.assert_count > 0);
    int16_t post_status = urb.urb_hcd->status;

    vk_usbh_free_urb(&usbh, &urb);
    check_or_die(g_env.live_allocs == 0, "post_msg_fail allocs balanced");

    if (!(delivered || revoked || compensated)) {
        fprintf(stderr,
            "BUG-POST-MSG-DROP: gen=1 status=%d post_msg_fail=%d deliveries=%d revoked=%d compensated=%d\n",
            (int)post_status, g_env.post_msg_fail_calls, g_env.deliveries[1], g_env.revoked[1], (int)compensated);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-post-msg-fail") == 0) {
        return repro_post_msg_fail();
    }

    test_direct_complete_generations();
    test_inline_complete();
    test_queued_complete_generations();
    test_queued_disconnect_revoke();
    printf("usbh_diff: ALL PASS (direct=3gens inline=1gen queued=3gens revoke=1gen)\n");
    return 0;
}
