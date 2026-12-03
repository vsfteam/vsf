#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include "component/usb/vsf_usb_cfg.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/HUB/vsf_usbh_HUB.h"

#define MAX_CTRL_LOG 64

typedef struct {
    vk_usbh_dev_t *dev;
    struct usb_ctrlrequest_t req;
} ctrl_rec_t;

typedef struct {
    bool trap_assert;
    jmp_buf assert_jmp;
    int assert_hits;

    vk_usbh_t usbh;
    vk_usbh_dev_t hub_dev;
    vk_usbh_ifs_t hub_ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    vk_usbh_ifs_alt_parser_t parser_alt;
    struct usb_interface_desc_t desc_ifs;
    struct usb_endpoint_desc_t desc_ep;
    vk_usbh_hcd_urb_t ep0_urb;

    vsf_teda_t *active_teda;
    vsf_eda_evthandler_t evthandler;
    void (*on_terminate)(vsf_eda_t *);

    bool ep0_crit_held;
    bool timer_armed;
    uint32_t last_timer_ms;
    int timer_cancel_count;
    int post_user_evt_count;
    int remove_ifs_count;
    int new_dev_count;
    int disconnect_dev_count;
    vk_usbh_dev_t *last_disconnected_dev;
    enum usb_device_speed_t last_new_speed;
    uint8_t last_new_port_idx;

    bool fail_next_ctrl;
    int ctrl_count;
    ctrl_rec_t ctrl_log[MAX_CTRL_LOG];

    vk_usbh_dev_t *child_pool[4];
    int child_alloc_count;
    int child_free_count;
    int hub_alloc_count;
    int hub_free_count;
} mock_env_t;

static mock_env_t g_env;

void usbh_hub_diff_assert_fail(const char *expr, const char *file, int line)
{
    g_env.assert_hits++;
    if (g_env.trap_assert) {
        longjmp(g_env.assert_jmp, 1);
    }
    fprintf(stderr, "ASSERT FAIL: %s at %s:%d\n", expr, file, line);
    abort();
}

void * usbh_hub_diff_malloc(uint_fast32_t size)
{
    g_env.hub_alloc_count++;
    return malloc(size);
}

void usbh_hub_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_env.hub_free_count++;
    }
    free(buffer);
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return 0;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel)
{
    (void)origlevel;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)pthis;
    (void)timeout;
    g_env.ep0_crit_held = true;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    (void)pthis;
    g_env.ep0_crit_held = false;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_env.active_teda = (vsf_teda_t *)pthis;
    g_env.evthandler = pthis->fn.evthandler;
    g_env.on_terminate = pthis->on_terminate;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    g_env.timer_armed = false;
    if (pthis != NULL && pthis->on_terminate != NULL) {
        pthis->on_terminate(pthis);
    }
    g_env.active_teda = NULL;
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    g_env.timer_armed = true;
    g_env.last_timer_ms = (uint32_t)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    g_env.timer_armed = false;
    g_env.timer_cancel_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    if (evt == VSF_EVT_USER) {
        g_env.post_user_evt_count++;
    }
    return VSF_ERR_NONE;
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    urb->urb_hcd->buffer = buffer;
    urb->urb_hcd->transfer_length = size;
}

void vk_usbh_urb_free_buffer(vk_usbh_urb_t *urb)
{
    urb->urb_hcd->buffer = NULL;
    urb->urb_hcd->transfer_length = 0;
}

int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd->status;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh;
    if (g_env.ctrl_count < MAX_CTRL_LOG) {
        g_env.ctrl_log[g_env.ctrl_count].dev = dev;
        g_env.ctrl_log[g_env.ctrl_count].req = *req;
    }
    g_env.ctrl_count++;
    if (g_env.fail_next_ctrl) {
        g_env.fail_next_ctrl = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    (void)usbh;
    (void)dev;
    (void)ifs;
    g_env.remove_ifs_count++;
}

vk_usbh_dev_t * vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
        vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh;
    vk_usbh_dev_t *child = (vk_usbh_dev_t *)calloc(1, sizeof(vk_usbh_dev_t));
    if (child == NULL) {
        return NULL;
    }
    child->dev_parent = dev_parent;
    child->index = (uint8_t)idx;
    child->speed = (uint8_t)speed;
    vsf_slist_add_to_head(vk_usbh_dev_t, child_node, &dev_parent->children_list, child);
    if (g_env.child_alloc_count < 4) {
        g_env.child_pool[g_env.child_alloc_count] = child;
    }
    g_env.child_alloc_count++;
    g_env.new_dev_count++;
    g_env.last_new_speed = speed;
    g_env.last_new_port_idx = (uint8_t)idx;
    return child;
}

static void slist_remove_child(vsf_slist_t *list, vk_usbh_dev_t *target)
{
    vk_usbh_dev_t *prev = NULL;
    vk_usbh_dev_t *cur = (vk_usbh_dev_t *)list->head;
    while (cur != NULL) {
        vk_usbh_dev_t *next = (vk_usbh_dev_t *)cur->child_node.next;
        if (cur == target) {
            if (prev == NULL) {
                list->head = next;
            } else {
                prev->child_node.next = (vsf_slist_node_t *)next;
            }
            return;
        }
        prev = cur;
        cur = next;
    }
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    g_env.disconnect_dev_count++;
    g_env.last_disconnected_dev = dev;
    if (dev != NULL && dev->dev_parent != NULL) {
        slist_remove_child(&dev->dev_parent->children_list, dev);
    }
    free(dev);
    g_env.child_free_count++;
}

static void cleanup_remaining_children(void)
{
    while (g_env.hub_dev.children_list.head != NULL) {
        vk_usbh_dev_t *c = (vk_usbh_dev_t *)g_env.hub_dev.children_list.head;
        g_env.hub_dev.children_list.head = c->child_node.next;
        free(c);
        g_env.child_free_count++;
    }
}

static void reset_env(void)
{
    cleanup_remaining_children();
    memset(&g_env, 0, sizeof(g_env));

    g_env.hub_dev.ep0.urb.urb_hcd = &g_env.ep0_urb;
    g_env.hub_dev.num_of_ifs = 1;
    g_env.hub_dev.ifs = &g_env.hub_ifs;

    g_env.hub_ifs.drv = &vk_usbh_hub_drv;
    g_env.hub_ifs.cur_alt = 0;

    g_env.desc_ifs.bLength = USB_DT_INTERFACE_SIZE;
    g_env.desc_ifs.bDescriptorType = USB_DT_INTERFACE;
    g_env.desc_ifs.bNumEndpoints = 1;
    g_env.desc_ifs.bInterfaceClass = USB_CLASS_HUB;
    g_env.desc_ifs.bInterfaceSubClass = 0;

    g_env.desc_ep.bLength = USB_DT_ENDPOINT_SIZE;
    g_env.desc_ep.bDescriptorType = USB_DT_ENDPOINT;
    g_env.desc_ep.bEndpointAddress = USB_DIR_IN | 1;
    g_env.desc_ep.bmAttributes = USB_ENDPOINT_XFER_INT;
    g_env.desc_ep.wMaxPacketSize = 1;

    g_env.parser_alt.desc_ifs = &g_env.desc_ifs;
    g_env.parser_alt.desc_ep = &g_env.desc_ep;
    g_env.parser_ifs.ifs = &g_env.hub_ifs;
    g_env.parser_ifs.parser_alt = &g_env.parser_alt;
}

static void fire_evt(vsf_evt_t evt)
{
    g_env.evthandler(&g_env.active_teda->use_as__vsf_eda_t, evt);
}

static void complete_ep0(int16_t status)
{
    g_env.ep0_urb.status = status;
    fire_evt(VSF_EVT_MESSAGE);
}

static void fire_timer(void)
{
    if (!g_env.timer_armed) {
        fprintf(stderr, "FAIL: timer not armed\n");
        exit(1);
    }
    g_env.timer_armed = false;
    fire_evt(VSF_EVT_TIMER);
}

static void * probe_and_enum_2ports(void)
{
    reset_env();
    void *hub = vk_usbh_hub_drv.probe(&g_env.usbh, &g_env.hub_dev, &g_env.parser_ifs);
    if (hub == NULL) {
        fprintf(stderr, "FAIL: probe returned NULL\n");
        exit(1);
    }
    g_env.hub_ifs.param = hub;

    fire_evt(VSF_EVT_INIT);
    if (!g_env.ep0_crit_held || g_env.ctrl_count != 1) {
        fprintf(stderr, "FAIL: enum start did not claim ep0 or send GET_DESCRIPTOR(4)\n");
        exit(1);
    }

    struct usb_hub_desc_t *desc = (struct usb_hub_desc_t *)g_env.ep0_urb.buffer;
    desc->bDescLength = 9;
    desc->bDescriptorType = USB_DT_HUB;
    desc->bNbrPorts = 2;
    desc->bPwrOn2PwrGood = 0;
    complete_ep0(URB_OK);

    if (g_env.ctrl_count != 2 || g_env.ctrl_log[1].req.wLength != 9) {
        fprintf(stderr, "FAIL: full hub descriptor request mismatch\n");
        exit(1);
    }
    desc = (struct usb_hub_desc_t *)g_env.ep0_urb.buffer;
    desc->bDescLength = 9;
    desc->bDescriptorType = USB_DT_HUB;
    desc->bNbrPorts = 2;
    desc->bPwrOn2PwrGood = 0;
    complete_ep0(URB_OK);

    if (g_env.ctrl_log[2].req.bRequest != USB_REQ_SET_FEATURE ||
        g_env.ctrl_log[2].req.wValue != USB_PORT_FEAT_POWER ||
        g_env.ctrl_log[2].req.wIndex != 1) {
        fprintf(stderr, "FAIL: port 1 power on mismatch\n");
        exit(1);
    }
    complete_ep0(URB_OK);
    if (!g_env.timer_armed || g_env.last_timer_ms != 2) {
        fprintf(stderr, "FAIL: bPwrOn2PwrGood=0 minimum delay should be 2ms\n");
        exit(1);
    }
    fire_timer();

    if (g_env.ctrl_log[3].req.bRequest != USB_REQ_SET_FEATURE ||
        g_env.ctrl_log[3].req.wValue != USB_PORT_FEAT_POWER ||
        g_env.ctrl_log[3].req.wIndex != 2) {
        fprintf(stderr, "FAIL: port 2 power on mismatch\n");
        exit(1);
    }
    complete_ep0(URB_OK);
    fire_timer();

    if (g_env.ctrl_log[4].req.bRequest != USB_REQ_GET_STATUS ||
        g_env.ctrl_log[4].req.wIndex != 1) {
        fprintf(stderr, "FAIL: scan start did not query port 1 status\n");
        exit(1);
    }
    return hub;
}

static void test_probe_rejects(void)
{
    reset_env();
    g_env.desc_ifs.bInterfaceSubClass = 2;
    if (vk_usbh_hub_drv.probe(&g_env.usbh, &g_env.hub_dev, &g_env.parser_ifs) != NULL) {
        fprintf(stderr, "FAIL: subclass 2 should be rejected\n");
        exit(1);
    }
    reset_env();
    g_env.desc_ifs.bNumEndpoints = 2;
    if (vk_usbh_hub_drv.probe(&g_env.usbh, &g_env.hub_dev, &g_env.parser_ifs) != NULL) {
        fprintf(stderr, "FAIL: bNumEndpoints!=1 should be rejected\n");
        exit(1);
    }
    reset_env();
    g_env.desc_ep.bmAttributes = USB_ENDPOINT_XFER_BULK;
    if (vk_usbh_hub_drv.probe(&g_env.usbh, &g_env.hub_dev, &g_env.parser_ifs) != NULL) {
        fprintf(stderr, "FAIL: non-INT endpoint should be rejected\n");
        exit(1);
    }
    printf("PASS: test_probe_rejects\n");
}

static void test_enum_and_connect_reset_disconnect(void)
{
    void *hub = probe_and_enum_2ports();

    struct usb_port_status_t *ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = USB_PORT_STAT_CONNECTION | USB_PORT_STAT_HIGH_SPEED;
    ps->wPortChange = USB_PORT_STAT_C_CONNECTION;
    complete_ep0(URB_OK);

    int idx_clear_cconn = g_env.ctrl_count - 1;
    if (g_env.ctrl_log[idx_clear_cconn].req.bRequest != USB_REQ_CLEAR_FEATURE ||
        g_env.ctrl_log[idx_clear_cconn].req.wValue != USB_PORT_FEAT_C_CONNECTION) {
        fprintf(stderr, "FAIL: expected CLEAR_FEATURE(C_CONNECTION)\n");
        exit(1);
    }
    complete_ep0(URB_OK);
    if (!g_env.timer_armed || g_env.last_timer_ms != 10) {
        fprintf(stderr, "FAIL: expected 10ms debounce for HS port\n");
        exit(1);
    }
    fire_timer();

    int idx_reset = g_env.ctrl_count - 1;
    if (g_env.ctrl_log[idx_reset].req.bRequest != USB_REQ_SET_FEATURE ||
        g_env.ctrl_log[idx_reset].req.wValue != USB_PORT_FEAT_RESET) {
        fprintf(stderr, "FAIL: expected SET_FEATURE(RESET)\n");
        exit(1);
    }
    complete_ep0(URB_OK);
    fire_timer();
    complete_ep0(URB_OK);
    fire_timer();

    ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = USB_PORT_STAT_CONNECTION | USB_PORT_STAT_ENABLE | USB_PORT_STAT_HIGH_SPEED;
    ps->wPortChange = 0;
    complete_ep0(URB_OK);
    if (!g_env.timer_armed || g_env.last_timer_ms != 200) {
        fprintf(stderr, "FAIL: expected 200ms post-reset stable delay\n");
        exit(1);
    }
    fire_timer();

    if (g_env.new_dev_count != 1 || g_env.last_new_speed != USB_SPEED_HIGH || g_env.last_new_port_idx != 0) {
        fprintf(stderr, "FAIL: vk_usbh_new_device mismatch\n");
        exit(1);
    }

    vk_usbh_dev_t *child0 = (vk_usbh_dev_t *)g_env.hub_dev.children_list.head;
    if (vk_usbh_hub_is_dev_resetting(child0)) {
        fprintf(stderr, "FAIL: child0 should not be resetting\n");
        exit(1);
    }
    vk_usbh_hub_reset_dev(child0);
    if (!vk_usbh_hub_is_dev_resetting(child0)) {
        fprintf(stderr, "FAIL: child0 should be marked resetting\n");
        exit(1);
    }

    ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = 0;
    ps->wPortChange = 0;
    complete_ep0(URB_OK);

    complete_ep0(URB_OK);
    fire_timer();
    complete_ep0(URB_OK);
    fire_timer();
    ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = USB_PORT_STAT_CONNECTION | USB_PORT_STAT_ENABLE;
    ps->wPortChange = 0;
    complete_ep0(URB_OK);
    if (vk_usbh_hub_is_dev_resetting(child0)) {
        fprintf(stderr, "FAIL: child0 reset_mask should be cleared after reset\n");
        exit(1);
    }

    ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = 0;
    ps->wPortChange = 0;
    complete_ep0(URB_OK);

    vk_usbh_hub_drv.disconnect(&g_env.usbh, &g_env.hub_dev, hub);
    if (g_env.hub_alloc_count != g_env.hub_free_count) {
        fprintf(stderr, "FAIL: hub leak alloc=%d free=%d\n", g_env.hub_alloc_count, g_env.hub_free_count);
        exit(1);
    }
    if (g_env.ep0_crit_held) {
        fprintf(stderr, "FAIL: ep0.crit still held after disconnect\n");
        exit(1);
    }
    printf("PASS: test_enum_and_connect_reset_disconnect\n");
}

static void test_bug_hub3_overcurrent_mask_loop(void)
{
    void *hub = probe_and_enum_2ports();
    struct usb_port_status_t *ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = 0;
    ps->wPortChange = USB_PORT_STAT_C_OVERCURRENT;

    int before = g_env.ctrl_count;
    complete_ep0(URB_OK);
    if ((ps->wPortChange & USB_PORT_STAT_C_OVERCURRENT) != 0 ||
        g_env.ctrl_count != before + 1 ||
        g_env.ctrl_log[before].req.bRequest != USB_REQ_CLEAR_FEATURE ||
        g_env.ctrl_log[before].req.wValue != USB_PORT_FEAT_C_OVER_CURRENT) {
        fprintf(stderr, "FAIL: C_OVERCURRENT was not cleared cleanly (wPortChange=0x%x)\n",
            (unsigned)ps->wPortChange);
        exit(1);
    }
    complete_ep0(URB_OK);
    if (g_env.ctrl_log[before + 1].req.bRequest != USB_REQ_GET_STATUS) {
        fprintf(stderr, "FAIL: expected scan to advance to GET_STATUS after clearing C_OVERCURRENT\n");
        exit(1);
    }
    vk_usbh_hub_drv.disconnect(&g_env.usbh, &g_env.hub_dev, hub);
    printf("PASS: test_bug_hub3_overcurrent_mask_loop\n");
}

static void test_bug_hub4_reset_retry_infinite_loop(void)
{
    void *hub = probe_and_enum_2ports();
    struct usb_port_status_t *ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = USB_PORT_STAT_CONNECTION;
    ps->wPortChange = USB_PORT_STAT_C_CONNECTION;
    complete_ep0(URB_OK);
    complete_ep0(URB_OK);
    fire_timer();

    for (int attempt = 0; attempt < 4; attempt++) {
        complete_ep0(URB_OK);
        fire_timer();
        complete_ep0(URB_OK);
        fire_timer();
        ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
        ps->wPortStatus = USB_PORT_STAT_CONNECTION;
        ps->wPortChange = 0;
        complete_ep0(URB_OK);
        if (attempt < 3) {
            if (!g_env.timer_armed || g_env.last_timer_ms != 200) {
                fprintf(stderr, "FAIL: expected 200ms retry timer on attempt %d\n", attempt);
                exit(1);
            }
            fire_timer();
        } else {
            if (g_env.timer_armed) {
                fprintf(stderr, "FAIL: retry timer should stop after retry > 3\n");
                exit(1);
            }
            if (g_env.ctrl_log[g_env.ctrl_count - 1].req.bRequest != USB_REQ_GET_STATUS ||
                g_env.ctrl_log[g_env.ctrl_count - 1].req.wIndex != 2) {
                fprintf(stderr, "FAIL: hub should advance to port 2 after reset retries exhausted\n");
                exit(1);
            }
        }
    }

    vk_usbh_hub_drv.disconnect(&g_env.usbh, &g_env.hub_dev, hub);
    printf("PASS: test_bug_hub4_reset_retry_infinite_loop\n");
}

static void test_bug_hub2_shadow_dev_clear_enable(void)
{
    void *hub = probe_and_enum_2ports();
    vk_usbh_dev_t *child0 = vk_usbh_new_device(&g_env.usbh, USB_SPEED_FULL, &g_env.hub_dev, 0);

    struct usb_port_status_t *ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = USB_PORT_STAT_ENABLE;
    ps->wPortChange = USB_PORT_STAT_C_CONNECTION;
    complete_ep0(URB_OK);

    int before = g_env.ctrl_count;
    complete_ep0(URB_OK);
    if (g_env.ctrl_count != before + 1) {
        fprintf(stderr, "FAIL: expected CLEAR_FEATURE(ENABLE) call\n");
        exit(1);
    }
    vk_usbh_dev_t *passed_dev = g_env.ctrl_log[before].dev;
    if (passed_dev != &g_env.hub_dev || passed_dev == child0) {
        fprintf(stderr, "FAIL: CLEAR_FEATURE(ENABLE) should target hub_dev=%p, got %p\n",
            (void *)&g_env.hub_dev, (void *)passed_dev);
        exit(1);
    }
    vk_usbh_hub_drv.disconnect(&g_env.usbh, &g_env.hub_dev, hub);
    printf("PASS: test_bug_hub2_shadow_dev_clear_enable\n");
}

static void repro_bug_hub1_getdev_null(void)
{
    void *hub = probe_and_enum_2ports();
    struct usb_port_status_t *ps = (struct usb_port_status_t *)g_env.ep0_urb.buffer;
    ps->wPortStatus = 0;
    ps->wPortChange = USB_PORT_STAT_C_CONNECTION;
    complete_ep0(URB_OK);
    complete_ep0(URB_OK);
    vk_usbh_hub_drv.disconnect(&g_env.usbh, &g_env.hub_dev, hub);
    printf("PASS: repro_bug_hub1_getdev_null\n");
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-getdev-null") == 0) {
        repro_bug_hub1_getdev_null();
        cleanup_remaining_children();
        return 0;
    }

    test_probe_rejects();
    test_enum_and_connect_reset_disconnect();
    test_bug_hub3_overcurrent_mask_loop();
    test_bug_hub4_reset_retry_infinite_loop();
    test_bug_hub2_shadow_dev_clear_enable();
    repro_bug_hub1_getdev_null();
    cleanup_remaining_children();
    printf("ALL HUB DIFF CHECKS PASSED\n");
    return 0;
}
