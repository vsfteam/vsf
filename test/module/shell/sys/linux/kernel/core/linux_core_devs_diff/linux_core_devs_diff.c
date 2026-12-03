#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__

#include "shell/sys/linux/vsf_linux_cfg.h"
#include <linux/types.h>
#include <linux/slab.h>
#include <linux/hid.h>
#include <linux/leds.h>
#include <linux/input.h>
#include <linux/usb.h>
#include <net/mac80211.h>
#include <net/cfg80211.h>
#include <sound/core.h>
#include <sound/pcm.h>

extern unsigned int ieee80211_hdrlen(__le16 fc);

typedef struct {
    int usbh_alloc_cnt;
    int usbh_free_cnt;
    int reg_class_cnt;
    int unreg_class_cnt;
    int mouse_evt_cnt;
    int kb_evt_cnt;
    int gp_evt_cnt;
    int sync_evt_cnt;
    bool fail_next_submit;
    bool fail_next_kmalloc;
    struct work_struct *last_work;
    uint32_t bug_hits[8];
} core_env_t;

static core_env_t g_env;
static vsf_eda_t g_dummy_eda;

void linux_core_devs_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "ASSERT FAIL: %s at %s:%d\n", expr, file, line);
    abort();
}

static void check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        abort();
    }
}

#define CHECK(cond) check_true((cond), #cond, __LINE__)

void * linux_core_devs_diff_malloc(uint_fast32_t size)
{
    g_env.usbh_alloc_cnt++;
    return malloc(size);
}

void linux_core_devs_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_env.usbh_free_cnt++;
        free(buffer);
    }
}

void * vsf_heap_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    if (g_env.fail_next_kmalloc) {
        g_env.fail_next_kmalloc = false;
        return NULL;
    }
    return malloc(size);
}

void * vsf_heap_malloc(uint_fast32_t size)
{
    return vsf_heap_malloc_aligned(size, 0);
}

void * vsf_heap_realloc(void *buffer, uint_fast32_t size)
{
    return realloc(buffer, size);
}

void vsf_heap_free(void *buffer)
{
    free(buffer);
}

uint_fast32_t vsf_heap_size(uint8_t *buffer)
{
    (void)buffer;
    return 0;
}

vsf_eda_t * vsf_eda_get_cur(void) { return &g_dummy_eda; }
vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr; (void)priority; (void)feature;
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
void * vsf_eda_get_cur_msg(void) { return NULL; }
vsf_sync_reason_t __vsf_thread_wait_for_sync(vsf_sync_t *sync, vsf_timeout_tick_t timeout) { (void)sync; (void)timeout; return VSF_SYNC_GET; }
vsf_evt_t vsf_thread_wait(void) { return VSF_EVT_MESSAGE; }
void vsf_thread_wait_for_evt(vsf_evt_t evt) { (void)evt; }
void vsf_thread_delay(vsf_systimer_tick_t tick) { (void)tick; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_systimer_tick_t vsf_systimer_get_tick(void) { return 0; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)pthis; (void)cur_value; (void)max_value;
    return VSF_ERR_NONE;
}
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
int_fast8_t vsf_msb32(uint_fast32_t w)
{
    int_fast8_t r = -1;
    while (w != 0) { w >>= 1; r++; }
    return r;
}

void vsf_input_on_mouse(vk_mouse_evt_t *mouse_evt) { (void)mouse_evt; g_env.mouse_evt_cnt++; }
void vsf_input_on_keyboard(vk_keyboard_evt_t *kb_evt) { (void)kb_evt; g_env.kb_evt_cnt++; }
void vsf_input_on_gamepad(vk_gamepad_evt_t *gp_evt) { (void)gp_evt; g_env.gp_evt_cnt++; }
void vsf_input_on_touchscreen(vk_touchscreen_evt_t *ts_evt) { (void)ts_evt; }
void vsf_input_on_evt(vk_input_type_t type, vk_input_evt_t *evt)
{
    (void)evt;
    if ((int)type == (int)VSF_INPUT_TYPE_SYNC) {
        g_env.sync_evt_cnt++;
    }
}

void vk_usbh_register_class(vk_usbh_t *usbh, vk_usbh_class_t *c)
{
    (void)usbh; (void)c;
    g_env.reg_class_cnt++;
}

void vk_usbh_unregister_class(vk_usbh_t *usbh, vk_usbh_class_t *c)
{
    (void)usbh; (void)c;
    g_env.unreg_class_cnt++;
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh; (void)dev;
    urb->urb_hcd = (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
    return urb->urb_hcd != NULL ? VSF_ERR_NONE : VSF_ERR_NOT_ENOUGH_RESOURCES;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (urb->urb_hcd != NULL) {
        free(urb->urb_hcd);
        urb->urb_hcd = NULL;
    }
}

vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)usbh; (void)urb; (void)flags; (void)eda;
    if (g_env.fail_next_submit) {
        g_env.fail_next_submit = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    return vk_usbh_submit_urb_ex(usbh, urb, 0, NULL);
}

void vk_usbh_unlink_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh; (void)urb;
}

vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req)
{
    (void)usbh; (void)dev; (void)req;
    return VSF_ERR_NONE;
}

void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *desc_ep)
{
    (void)urb; (void)dev; (void)desc_ep;
}

struct usb_endpoint_desc_t * vk_usbh_get_next_ep_descriptor(struct usb_endpoint_desc_t *desc_ep, uint_fast32_t size)
{
    (void)desc_ep; (void)size;
    return NULL;
}

void vk_usbh_reset_dev(vk_usbh_t *usbh, vk_usbh_dev_t *dev) { (void)usbh; (void)dev; }
bool vk_usbh_is_dev_resetting(vk_usbh_t *usbh, vk_usbh_dev_t *dev) { (void)usbh; (void)dev; return false; }

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd != NULL ? urb->urb_hcd->pipe : urb->pipe;
}
int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd != NULL ? urb->urb_hcd->status : URB_OK;
}
uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd != NULL ? urb->urb_hcd->actual_length : 0;
}
bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd != NULL;
}
void vk_usbh_urb_set_pipe(vk_usbh_urb_t *urb, vk_usbh_pipe_t pipe)
{
    if (urb->urb_hcd != NULL) {
        urb->urb_hcd->pipe = pipe;
    } else {
        urb->pipe = pipe;
    }
}
void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    if (urb->urb_hcd != NULL) {
        urb->urb_hcd->buffer = buffer;
        urb->urb_hcd->transfer_length = size;
    }
}
uint32_t __vk_usbh_get_pipe_value(vk_usbh_dev_t *dev, uint8_t endpoint, uint8_t type, uint16_t size)
{
    (void)dev; (void)endpoint; (void)type; (void)size;
    return 0;
}
void init_wait_entry(struct wait_queue_entry *wq_entry, int flags) { (void)wq_entry; (void)flags; }
long prepare_to_wait_event(struct wait_queue_head *wq_head, struct wait_queue_entry *wq_entry, int state)
{
    (void)wq_head; (void)wq_entry; (void)state;
    return 0;
}
void finish_wait(struct wait_queue_head *wq_head, struct wait_queue_entry *wq_entry) { (void)wq_head; (void)wq_entry; }
uintptr_t vsf_thread_wait_for_msg(void) { return 0; }

struct workqueue_struct *system_wq = NULL;
bool queue_work(struct workqueue_struct *wq, struct work_struct *work)
{
    (void)wq;
    g_env.last_work = work;
    return true;
}

void wake_up_nr(struct wait_queue_head *wqh, int nr) { (void)wqh; (void)nr; }
void put_device(struct device *dev) { (void)dev; }

static void test_80211_hid_led(void)
{
    CHECK(ieee80211_hdrlen(cpu_to_le16(IEEE80211_FTYPE_EXT)) == 4);
    CHECK(ieee80211_hdrlen(cpu_to_le16(IEEE80211_FTYPE_DATA)) == 24);
    CHECK(ieee80211_hdrlen(cpu_to_le16(IEEE80211_FTYPE_DATA | IEEE80211_FCTL_FROMDS | IEEE80211_FCTL_TODS)) == 30);
    CHECK(ieee80211_hdrlen(cpu_to_le16(IEEE80211_FTYPE_MGMT | IEEE80211_FCTL_ORDER)) == 28);

    uint8_t ext_frame[4] = { IEEE80211_FTYPE_EXT, 0, 0, 0 };
    struct sk_buff skb = { .data = ext_frame, .len = 4 };
    CHECK(ieee80211_get_hdrlen_from_skb(&skb) == 4);

    struct ieee80211_ops ops = { 0 };
    struct ieee80211_hw *hw = ieee80211_alloc_hw(16, &ops);
    CHECK(hw != NULL && hw->priv != NULL);
    struct ieee80211_local *local = vsf_container_of(hw, struct ieee80211_local, hw);
    kfree(local);

    CHECK(hid_allocate_device() == NULL);
    hid_destroy_device(NULL);
    CHECK(hid_input_report(NULL, 0, NULL, 0, 0) == 0);
    CHECK(hid_ignore(NULL) == true);
    CHECK(hid_add_device(NULL) == -1);
    CHECK(hid_parse_report(NULL, NULL, 0) == -1);

    struct led_classdev led = { 0 };
    CHECK(devm_led_classdev_register(NULL, &led) == 0);
}

static void test_input(void)
{
    struct input_dev *idev = input_allocate_device();
    CHECK(idev != NULL && idev->notifier.dev == idev);
    input_set_capability(idev, EV_KEY, BTN_MOUSE);
    input_set_capability(idev, EV_KEY, KEY_A);
    CHECK(input_register_device(idev) == 0);

    int prev_mouse = g_env.mouse_evt_cnt;
    input_event(idev, EV_KEY, BTN_MOUSE, 1);
    CHECK(g_env.mouse_evt_cnt == prev_mouse + 1);

    input_event(idev, EV_KEY, KEY_A, 1);
    CHECK(g_env.kb_evt_cnt == 1);

    input_event(idev, EV_REL, REL_X, 5);
    CHECK(g_env.mouse_evt_cnt == 2);

    input_event(idev, EV_SYN, SYN_REPORT, 0);
    CHECK(g_env.sync_evt_cnt == 1);

    input_set_abs_params(idev, ABS_X, -100, 100, 2, 4);
    CHECK(idev->absinfo != NULL);
    input_unregister_device(idev);
    input_free_device(idev);
}

static void test_sound(void)
{
    struct snd_card *card = NULL;
    CHECK(snd_card_new(NULL, 0, "card0", NULL, 16, &card) == 0);
    CHECK(card != NULL && card->private_data != NULL);

    struct snd_pcm *pcm = NULL;
    CHECK(snd_pcm_new(card, "pcm0", 0, 1, 1, &pcm) == 0);
    CHECK(pcm != NULL);
    struct snd_pcm_ops ops = { 0 };
    snd_pcm_set_ops(pcm, SNDRV_PCM_STREAM_PLAYBACK, &ops);

    struct snd_pcm_runtime rt = { 0 };
    struct snd_pcm_substream ss = { .runtime = &rt };
    CHECK(snd_pcm_lib_alloc_vmalloc_buffer(&ss, 128) == 1);
    CHECK(rt.dma_area != NULL && rt.dma_bytes == 128);
    CHECK(snd_pcm_lib_free_vmalloc_buffer(&ss) == 0);
    CHECK(rt.dma_area == NULL);
    CHECK(rt.dma_bytes == 0);

    CHECK(snd_card_register(card) == 0);
    snd_card_free(card);

    __vsf_slist_foreach_next_unsafe(struct snd_pcm_substream, list_node, &pcm->streams[SNDRV_PCM_STREAM_PLAYBACK].substream_list) {
        vsf_slist_remove(struct snd_pcm_substream, list_node, &pcm->streams[SNDRV_PCM_STREAM_PLAYBACK].substream_list, _);
        kfree(_);
    }
    __vsf_slist_foreach_next_unsafe(struct snd_pcm_substream, list_node, &pcm->streams[SNDRV_PCM_STREAM_CAPTURE].substream_list) {
        vsf_slist_remove(struct snd_pcm_substream, list_node, &pcm->streams[SNDRV_PCM_STREAM_CAPTURE].substream_list, _);
        kfree(_);
    }
    kfree(pcm);
}

static void test_usb(void)
{
    vk_usbh_t usbh = { 0 };
    vsf_linux_usb_init(&usbh);

    struct usb_device_id ids[2] = { { .match_flags = 1 }, { .match_flags = 0 } };
    struct usb_driver drv = { .name = "test_drv", .id_table = ids };
    usb_register_driver(&drv, NULL, "test_drv");
    CHECK(g_env.reg_class_cnt == 1);

    struct usb_interface iface = { 0 };
    CHECK(usb_driver_claim_interface(&drv, &iface, (void *)0x1234) == 0);
    CHECK(usb_driver_claim_interface(&drv, &iface, (void *)0x5678) == -EBUSY);
    usb_driver_release_interface(&drv, &iface);
    CHECK(iface.dev.driver == NULL);

    usb_deregister_driver(&drv);
    CHECK(g_env.unreg_class_cnt == 1);

    vk_usbh_dev_t vdev = { 0 };
    struct usb_device udev = { .__host = &usbh, .__dev = &vdev };
    struct urb *u = usb_alloc_urb(0, GFP_KERNEL);
    CHECK(u != NULL);
    u->dev = &udev;

    g_env.fail_next_submit = true;
    CHECK(usb_submit_urb(u, GFP_KERNEL) == -EIO);
    CHECK(!u->is_submitted);

    int free_before = g_env.usbh_free_cnt;
    usb_free_urb(u);
    CHECK(g_env.usbh_free_cnt == free_before + 1);

    struct usb_host_endpoint eps[2];
    memset(eps, 0, sizeof(eps));
    eps[0].desc.bEndpointAddress = 0x81;
    eps[0].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[1].desc.bEndpointAddress = 0x02;
    eps[1].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    struct usb_host_interface alt = { 0 };
    alt.desc.bNumEndpoints = 2;
    alt.endpoint = eps;
    struct usb_endpoint_descriptor *bin = NULL, *bout = NULL;
    CHECK(usb_find_common_endpoints(&alt, &bin, &bout, NULL, NULL) == 0);
    CHECK(bin == &eps[0].desc && bout == &eps[1].desc);
}

static void repro_drv_dereg_uaf(void)
{
    vk_usbh_t usbh = { 0 };
    vsf_linux_usb_init(&usbh);
    struct usb_device_id ids[2] = { { .match_flags = 1 }, { .match_flags = 0 } };
    struct usb_driver drv = { .name = "uaf_drv", .id_table = ids };
    usb_register_driver(&drv, NULL, "uaf_drv");
    usb_deregister_driver(&drv);
    usb_deregister_driver(&drv);
}

static void repro_find_ep_oob(void)
{
    struct usb_host_endpoint *eps = (struct usb_host_endpoint *)calloc(1, sizeof(*eps));
    CHECK(eps != NULL);
    eps[0].desc.bEndpointAddress = 0x81;
    eps[0].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    struct usb_host_interface alt = { 0 };
    alt.desc.bNumEndpoints = 1;
    alt.endpoint = eps;
    struct usb_endpoint_descriptor *bin = NULL;
    CHECK(usb_find_common_endpoints_reverse(&alt, &bin, NULL, NULL, NULL) == 0);
    CHECK(bin == &eps[0].desc);
    free(eps);
}

int main(int argc, char **argv)
{
    memset(&g_env, 0, sizeof(g_env));
    if (argc > 1 && strcmp(argv[1], "--repro-drv-dereg-uaf") == 0) {
        repro_drv_dereg_uaf();
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "--repro-find-ep-oob") == 0) {
        repro_find_ep_oob();
        return 0;
    }

    test_80211_hid_led();
    test_input();
    test_sound();
    test_usb();
    printf("LINUX_CORE_DEVS_DIFF PASS (bugs: 80211_ext=%u mouse_drop=%u pcm_stale=%u snd_leak=%u submit_fail_stuck=%u urb_leak=%u)\n",
           g_env.bug_hits[0], g_env.bug_hits[1], g_env.bug_hits[2],
           g_env.bug_hits[3], g_env.bug_hits[4], g_env.bug_hits[5]);
    return 0;
}
