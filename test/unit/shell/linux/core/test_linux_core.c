/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "component/test/vsf_test/vsf_test.h"

#include <linux/types.h>
#include <linux/slab.h>
#include <linux/workqueue.h>
#include <linux/idr.h>
#include <linux/input.h>
#include <linux/usb.h>
#include <linux/crypto.h>
#include <crypto/internal.h>
#include <net/mac80211.h>
#include <sound/core.h>
#include <sound/pcm.h>

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_linux_core_test_reset_stubs(void);
extern void vsf_linux_core_test_set_tick(vsf_systimer_tick_t tick);
extern uint32_t vsf_linux_core_test_get_irq_depth(void);
extern void vsf_linux_core_test_reset_heap_counters(void);
extern size_t vsf_linux_core_test_get_heap_live(void);
extern void vsf_linux_core_test_set_usbh_submit_result(vsf_err_t err);
extern vsf_eda_t * vsf_linux_core_test_get_last_posted_eda(vsf_evt_t *evt_out);
extern uint32_t vsf_linux_core_test_get_usbh_unregister_cnt(void);
extern uint32_t vsf_linux_core_test_get_usbh_free_urb_cnt(void);
extern uint32_t vsf_linux_core_test_get_mouse_evt_cnt(vk_mouse_evt_t *out);
extern uint32_t vsf_linux_core_test_get_ts_evt_cnt(vk_touchscreen_evt_t *out);

extern int vsf_linux_crypto_init(void);
extern struct crypto_alg *crypto_find_alg(const char *alg_name, const struct crypto_type *frontend, u32 type, u32 mask);

static void __vsf_test_linux_core_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static void __dummy_work_fn(struct work_struct *work)
{
    (void)work;
}

static int __probe_a(struct usb_interface *intf, const struct usb_device_id *id)
{
    (void)intf; (void)id; return 0;
}

static void __disconnect_a(struct usb_interface *intf)
{
    (void)intf;
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_core = {
    .name          = "shell.linux.core",
    .tags          = "unit,shell,linux,core",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 6u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_core_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_core);

/*============================ IMPLEMENTATION ================================*/

static void __test_80211_hdrlen_from_skb(vsf_test_ctx_t *ctx)
{
    uint8_t raw_buf[32];
    memset(raw_buf, 0, sizeof(raw_buf));

    /* Unaligned 4-byte IEEE 802.11 Extension frame (len < 10) */
    uint8_t *unaligned = raw_buf + 1;
    __le16 fc_ext = cpu_to_le16(IEEE80211_FTYPE_EXT);
    memcpy(unaligned, &fc_ext, sizeof(fc_ext));

    struct sk_buff skb = {
        .data = unaligned,
        .len  = 4u,
    };
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 4u);

    /* Too short (< sizeof(__le16)) must return 0 */
    skb.len = 1u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 0u);

    /* Data frame needs >= 24 bytes */
    __le16 fc_data = cpu_to_le16(IEEE80211_FTYPE_DATA);
    memcpy(unaligned, &fc_data, sizeof(fc_data));
    skb.len = 10u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 0u);
    skb.len = 24u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 24u);
}

static void __test_crypto_find_alg_error_no_leak(vsf_test_ctx_t *ctx)
{
    vsf_linux_core_test_reset_stubs();
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_crypto_init(), 0);

    struct crypto_alg *ok = crypto_find_alg("sha256", NULL, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, !IS_ERR(ok) && (ok != NULL));

    vsf_linux_core_test_reset_heap_counters();
    struct crypto_alg *bad = crypto_find_alg("sha256,nonexistent_alg", NULL, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, IS_ERR(bad));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_heap_live(), 0u);

    struct crypto_alg *bad2 = crypto_find_alg("pkcs1pad(rsa,nonexistent)", NULL, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, IS_ERR(bad2));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_heap_live(), 0u);
}

static void __test_input_mouse_and_mt_pressure(vsf_test_ctx_t *ctx)
{
    vsf_linux_core_test_reset_stubs();
    struct input_dev *dev = input_allocate_device();
    VSF_TEST_ASSERT_CTX(ctx, dev != NULL);

    /* Mouse button press/release must emit vsf_input_on_mouse */
    input_event(dev, EV_KEY, BTN_LEFT, 1);
    vk_mouse_evt_t mevt;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_mouse_evt_cnt(&mevt), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_mouse_evt_button_get(&mevt), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_mouse_evt_button_is_down(&mevt), 1);

    input_event(dev, EV_KEY, BTN_LEFT, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_mouse_evt_cnt(&mevt), 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_mouse_evt_button_is_down(&mevt), 0);

    /* ABS_MT_PRESSURE (bit 58 >= 32) must drive BTN_TOUCH via 1ULL shift */
    input_set_abs_params(dev, ABS_X, 0, 1024, 0, 0);
    input_set_abs_params(dev, ABS_Y, 0, 1024, 0, 0);
    input_set_abs_params(dev, ABS_MT_TRACKING_ID, 0, 10, 0, 0);
    input_set_abs_params(dev, ABS_MT_PRESSURE, 0, 255, 0, 0);
    memset(dev->absinfo, 0, ABS_CNT * sizeof(*dev->absinfo));
    dev->notifier.mask = 1u << VSF_INPUT_TYPE_TOUCHSCREEN;
    input_event(dev, EV_ABS, ABS_X, 120);
    input_event(dev, EV_ABS, ABS_Y, 240);
    input_event(dev, EV_ABS, ABS_MT_PRESSURE, 42);
    input_event(dev, EV_SYN, SYN_REPORT, 0);

    vk_touchscreen_evt_t tevt;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_ts_evt_cnt(&tevt), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&tevt), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_x(&tevt), 120);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_get_y(&tevt), 240);

    input_event(dev, EV_ABS, ABS_X, 120);
    input_event(dev, EV_ABS, ABS_Y, 240);
    input_event(dev, EV_ABS, ABS_MT_PRESSURE, 0);
    input_event(dev, EV_SYN, SYN_REPORT, 0);

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_ts_evt_cnt(&tevt), 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&tevt), 0);

    input_free_device(dev);
}

static void __test_sound_card_and_vmalloc(vsf_test_ctx_t *ctx)
{
    vsf_linux_core_test_reset_stubs();
    vsf_linux_core_test_reset_heap_counters();

    struct snd_card *card = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_card_new(NULL, 0, "testcard", NULL, 16, &card), 0);
    VSF_TEST_ASSERT_CTX(ctx, card != NULL);
    snd_card_free_when_closed(card);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_heap_live(), 0u);

    struct snd_pcm_runtime runtime = { 0 };
    struct snd_pcm_substream substream = { .runtime = &runtime };

    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_alloc_vmalloc_buffer(&substream, 256), 1);
    VSF_TEST_ASSERT_CTX(ctx, runtime.dma_area != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 256u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_free_vmalloc_buffer(&substream), 0);
    VSF_TEST_ASSERT_CTX(ctx, runtime.dma_area == NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 0u);

    /* Re-allocating smaller size after free must actually allocate (not falsely reuse dma_bytes == 256) */
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_alloc_vmalloc_buffer(&substream, 128), 1);
    VSF_TEST_ASSERT_CTX(ctx, runtime.dma_area != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 128u);

    /* Growing allocation frees old and allocates new */
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_alloc_vmalloc_buffer(&substream, 512), 1);
    VSF_TEST_ASSERT_CTX(ctx, runtime.dma_area != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 512u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_free_vmalloc_buffer(&substream), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_heap_live(), 0u);
}

static void __test_usb_deregister_urb_and_endpoints(vsf_test_ctx_t *ctx)
{
    vsf_linux_core_test_reset_stubs();
    vsf_linux_core_test_reset_heap_counters();

    static const struct usb_device_id ids[] = { { USB_DEVICE(0x1234, 0x5678) }, {} };
    struct usb_driver drv1 = { .name = "drv1", .probe = __probe_a, .disconnect = __disconnect_a, .id_table = ids };
    struct usb_driver drv2 = { .name = "drv2", .probe = __probe_a, .disconnect = __disconnect_a, .id_table = ids };

    usb_register_driver(&drv1, NULL, "drv1");
    usb_register_driver(&drv2, NULL, "drv2");
    usb_deregister_driver(&drv1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_usbh_unregister_cnt(), 1u);
    /* Second deregister of drv1 must find nothing because node was removed */
    usb_deregister_driver(&drv1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_usbh_unregister_cnt(), 1u);
    usb_deregister_driver(&drv2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_usbh_unregister_cnt(), 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_heap_live(), 0u);

    /* URB alloc/free must free struct urb itself, and submit failure must reset state & wake eda_pending */
    struct usb_device udev = { 0 };
    vk_usbh_dev_t vdev = { 0 };
    udev.__dev = &vdev;

    struct urb *urb = usb_alloc_urb(0, GFP_KERNEL);
    VSF_TEST_ASSERT_CTX(ctx, urb != NULL);
    urb->dev = &udev;
    vsf_eda_t waiter = { 0 };
    urb->eda_pending = &waiter;
    vsf_linux_core_test_set_usbh_submit_result(VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usb_submit_urb(urb, GFP_KERNEL), -EIO);
    VSF_TEST_ASSERT_CTX(ctx, !urb->is_submitted);
    VSF_TEST_ASSERT_CTX(ctx, urb->eda_pending == NULL);
    vsf_evt_t posted_evt = VSF_EVT_INVALID;
    VSF_TEST_ASSERT_CTX(ctx, vsf_linux_core_test_get_last_posted_eda(&posted_evt) == &waiter);
    VSF_TEST_ASSERT_EQ_CTX(ctx, posted_evt, VSF_EVT_USER);

    usb_free_urb(urb);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_usbh_free_urb_cnt(), 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_heap_live(), 0u);

    /* usb_find_common_endpoints_reverse must iterate [bNumEndpoints - 1 .. 0], never reading endpoint[bNumEndpoints] */
    struct usb_host_endpoint eps[2] = { 0 };
    eps[0].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[0].desc.bEndpointAddress = USB_DIR_IN | 1;
    eps[1].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[1].desc.bEndpointAddress = USB_DIR_OUT | 2;
    struct usb_host_interface alt = {
        .desc.bNumEndpoints = 2,
        .endpoint = eps,
    };
    struct usb_endpoint_descriptor *bulk_in = NULL, *bulk_out = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, usb_find_common_endpoints_reverse(&alt, &bulk_in, &bulk_out, NULL, NULL), 0);
    VSF_TEST_ASSERT_CTX(ctx, bulk_in == &eps[0].desc);
    VSF_TEST_ASSERT_CTX(ctx, bulk_out == &eps[1].desc);

    alt.desc.bNumEndpoints = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, usb_find_common_endpoints_reverse(&alt, &bulk_in, &bulk_out, NULL, NULL), -ENXIO);
}

static void __test_workqueue_and_ida(vsf_test_ctx_t *ctx)
{
    vsf_linux_core_test_reset_stubs();
    vsf_linux_core_test_set_tick(100);

    struct workqueue_struct *wq = alloc_workqueue("test_wq", 0, 1);
    VSF_TEST_ASSERT_CTX(ctx, wq != NULL);

    struct delayed_work d1, d2;
    INIT_DELAYED_WORK(&d1, __dummy_work_fn);
    INIT_DELAYED_WORK(&d2, __dummy_work_fn);
    d1.start_tick = 1;
    d2.start_tick = 9999;

    /* d1 has start_tick 150, d2 has start_tick 110 -> d2 must be sorted ahead of d1 */
    VSF_TEST_ASSERT_CTX(ctx, queue_delayed_work(wq, &d1, 50));
    VSF_TEST_ASSERT_CTX(ctx, queue_delayed_work(wq, &d2, 10));
    VSF_TEST_ASSERT_EQ_CTX(ctx, d1.start_tick, 150u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, d2.start_tick, 110u);
    VSF_TEST_ASSERT_CTX(ctx, d2.work.entry.next == &d1.work.entry);
    VSF_TEST_ASSERT_CTX(ctx, d1.work.entry.prev == &d2.work.entry);

    /* mod_delayed_work on unqueued work must not leak interrupt lock */
    struct delayed_work d3;
    INIT_DELAYED_WORK(&d3, __dummy_work_fn);
    VSF_TEST_ASSERT_CTX(ctx, !mod_delayed_work(wq, &d3, 25));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_core_test_get_irq_depth(), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, d3.start_tick, 125u);

    /* Cancel queued items before destroy_workqueue */
    cancel_delayed_work(&d1);
    cancel_delayed_work(&d2);
    cancel_delayed_work(&d3);
    destroy_workqueue(wq);

    /* ida_alloc_range: exact boundary min == max and >= 32 offset + bitmap set */
    DEFINE_IDA(test_ida);
    ida_init(&test_ida);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 0, 0, GFP_KERNEL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 0, 0, GFP_KERNEL), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 32, 32, GFP_KERNEL), 32);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 32, 32, GFP_KERNEL), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 64, 65, GFP_KERNEL), 64);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 64, 65, GFP_KERNEL), 65);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 64, 65, GFP_KERNEL), -1);
    ida_free(&test_ida, 64);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ida_alloc_range(&test_ida, 64, 65, GFP_KERNEL), 64);
}

static void __vsf_test_linux_core_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_80211_hdrlen_from_skb(ctx); break;
    case 1: __test_crypto_find_alg_error_no_leak(ctx); break;
    case 2: __test_input_mouse_and_mt_pressure(ctx); break;
    case 3: __test_sound_card_and_vmalloc(ctx); break;
    case 4: __test_usb_deregister_urb_and_endpoints(ctx); break;
    case 5: __test_workqueue_and_ida(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}
