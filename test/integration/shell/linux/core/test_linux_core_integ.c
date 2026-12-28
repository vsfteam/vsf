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

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_vk_usbh_hcd_t
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#include "shell/sys/linux/vsf_linux.h"
#include <unistd.h>
#include <semaphore.h>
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

/*============================ PROTOTYPES ====================================*/

extern size_t linux_core_integ_heap_used(void);
extern int linux_core_integ_run_vsf_test(void);

extern int vsf_linux_crypto_init(void);
extern struct crypto_alg *crypto_find_alg(const char *alg_name, const struct crypto_type *frontend, u32 type, u32 mask);
extern void vsf_linux_usb_init(vk_usbh_t *usbh);

static void __vsf_test_linux_core_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static sem_t __s_wq_sem;
static int __s_wq_order[4];
static int __s_wq_idx = 0;

typedef struct __wq_item_t {
    struct delayed_work dwork;
    int id;
} __wq_item_t;

static uint32_t __s_mouse_cnt = 0;
static vk_mouse_evt_t __s_last_mouse;
static uint32_t __s_ts_cnt = 0;
static vk_touchscreen_evt_t __s_last_ts;

static vk_usbh_hcd_urb_t * __fake_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    vk_usbh_hcd_urb_t *urb = vsf_usbh_malloc(sizeof(vk_usbh_hcd_urb_t));
    if (urb != NULL) {
        memset(urb, 0, sizeof(*urb));
    }
    return urb;
}

static void __fake_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    vsf_usbh_free(urb);
}

static vsf_err_t __fake_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    (void)urb;
    return VSF_ERR_FAIL;
}

static const vk_usbh_hcd_drv_t __s_fake_hcd_drv = {
    .alloc_urb  = __fake_hcd_alloc_urb,
    .free_urb   = __fake_hcd_free_urb,
    .submit_urb = __fake_hcd_submit_urb,
};

static vk_usbh_t __s_usbh = {
    .drv = &__s_fake_hcd_drv,
};

static bool __s_usb_inited = false;
static bool __s_crypto_inited = false;

static int __usb_probe_cb(struct usb_interface *intf, const struct usb_device_id *id)
{
    (void)intf;
    (void)id;
    return 0;
}

static void __usb_disc_cb(struct usb_interface *intf)
{
    (void)intf;
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_core_integ = {
    .name          = "shell.linux.core.integ",
    .tags          = "integration,shell,linux,core",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 7u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_core_integ_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_core_integ);

/*============================ HELPER FUNCTIONS ==============================*/

static void __wq_record_fn(struct work_struct *work)
{
    struct delayed_work *dw = vsf_container_of(work, struct delayed_work, work);
    __wq_item_t *item = vsf_container_of(dw, __wq_item_t, dwork);
    if (__s_wq_idx < 4) {
        __s_wq_order[__s_wq_idx++] = item->id;
    }
    sem_post(&__s_wq_sem);
}

static void __input_on_evt(vk_input_notifier_t *notifier, vk_input_type_t type, vk_input_evt_t *evt)
{
    (void)notifier;
    if (type == VSF_INPUT_TYPE_MOUSE) {
        __s_last_mouse = *(vk_mouse_evt_t *)evt;
        __s_mouse_cnt++;
    } else if (type == VSF_INPUT_TYPE_TOUCHSCREEN) {
        __s_last_ts = *(vk_touchscreen_evt_t *)evt;
        __s_ts_cnt++;
    }
}

/*============================ TEST CASES ====================================*/

static void __test_integ_workqueue_real_kernel(vsf_test_ctx_t *ctx)
{
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_init(&__s_wq_sem, 0, 0), 0);
    __s_wq_idx = 0;
    memset(__s_wq_order, 0, sizeof(__s_wq_order));

    struct workqueue_struct *wq = alloc_workqueue("integ_wq", 0, 1);
    VSF_TEST_ASSERT_CTX(ctx, wq != NULL);

    __wq_item_t slow = { .id = 1 };
    __wq_item_t fast = { .id = 2 };
    __wq_item_t modded = { .id = 3 };
    INIT_DELAYED_WORK(&slow.dwork, __wq_record_fn);
    INIT_DELAYED_WORK(&fast.dwork, __wq_record_fn);
    INIT_DELAYED_WORK(&modded.dwork, __wq_record_fn);

    /* Deliberately poison start_tick before queueing: slow (80ms) then fast (15ms) */
    slow.dwork.start_tick = 1;
    fast.dwork.start_tick = (vsf_systimer_tick_t)-1;
    VSF_TEST_ASSERT_CTX(ctx, queue_delayed_work(wq, &slow.dwork, (unsigned long)vsf_systimer_ms_to_tick(80)));
    VSF_TEST_ASSERT_CTX(ctx, queue_delayed_work(wq, &fast.dwork, (unsigned long)vsf_systimer_ms_to_tick(15)));

    /* mod_delayed_work on unqueued work must balance vsf_unprotect_int and run cleanly */
    VSF_TEST_ASSERT_CTX(ctx, !mod_delayed_work(wq, &modded.dwork, (unsigned long)vsf_systimer_ms_to_tick(45)));

    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_wait(&__s_wq_sem), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_wait(&__s_wq_sem), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_wait(&__s_wq_sem), 0);

    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_wq_idx, 3);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_wq_order[0], 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_wq_order[1], 3);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_wq_order[2], 1);

    destroy_workqueue(wq);
    sem_destroy(&__s_wq_sem);
}

static void __test_integ_ida_real_kernel(vsf_test_ctx_t *ctx)
{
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

static void __test_integ_80211_real_linux(vsf_test_ctx_t *ctx)
{
    uint8_t raw[32] = { 0 };
    uint8_t *unaligned = raw + 1;
    __le16 fc_ext = cpu_to_le16(IEEE80211_FTYPE_EXT);
    memcpy(unaligned, &fc_ext, sizeof(fc_ext));

    struct sk_buff skb = { .data = unaligned, .len = 4u };
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 4u);
    skb.len = 1u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 0u);

    __le16 fc_data = cpu_to_le16(IEEE80211_FTYPE_DATA);
    memcpy(unaligned, &fc_data, sizeof(fc_data));
    skb.len = 10u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 0u);
    skb.len = 24u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ieee80211_get_hdrlen_from_skb(&skb), 24u);
}

static void __test_integ_sound_real_heap(vsf_test_ctx_t *ctx)
{
    size_t used_before = linux_core_integ_heap_used();

    struct snd_card *card = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_card_new(NULL, 0, "integcard", NULL, 16, &card), 0);
    VSF_TEST_ASSERT_CTX(ctx, card != NULL);
    snd_card_free_when_closed(card);
    VSF_TEST_ASSERT_EQ_CTX(ctx, linux_core_integ_heap_used(), used_before);

    struct snd_pcm_runtime runtime = { 0 };
    struct snd_pcm_substream substream = { .runtime = &runtime };

    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_alloc_vmalloc_buffer(&substream, 256), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 256u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_free_vmalloc_buffer(&substream), 0);
    VSF_TEST_ASSERT_CTX(ctx, runtime.dma_area == NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 0u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_alloc_vmalloc_buffer(&substream, 128), 1);
    VSF_TEST_ASSERT_CTX(ctx, runtime.dma_area != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 128u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_alloc_vmalloc_buffer(&substream, 512), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, runtime.dma_bytes, 512u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, snd_pcm_lib_free_vmalloc_buffer(&substream), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, linux_core_integ_heap_used(), used_before);
}

static void __test_integ_input_real_vsf_input(vsf_test_ctx_t *ctx)
{
    __s_mouse_cnt = 0;
    __s_ts_cnt = 0;
    vk_input_notifier_t notifier = {
        .on_evt = __input_on_evt,
        .mask   = (1u << VSF_INPUT_TYPE_MOUSE) | (1u << VSF_INPUT_TYPE_TOUCHSCREEN),
    };
    vk_input_notifier_register(&notifier);

    struct input_dev *dev = input_allocate_device();
    VSF_TEST_ASSERT_CTX(ctx, dev != NULL);

    input_event(dev, EV_KEY, BTN_LEFT, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_mouse_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_mouse_evt_button_is_down(&__s_last_mouse), 1);
    input_event(dev, EV_KEY, BTN_LEFT, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_mouse_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_mouse_evt_button_is_down(&__s_last_mouse), 0);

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
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ts_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&__s_last_ts), 1);

    input_event(dev, EV_ABS, ABS_X, 120);
    input_event(dev, EV_ABS, ABS_Y, 240);
    input_event(dev, EV_ABS, ABS_MT_PRESSURE, 0);
    input_event(dev, EV_SYN, SYN_REPORT, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_ts_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_input_touchscreen_is_down(&__s_last_ts), 0);

    input_free_device(dev);
    vk_input_notifier_unregister(&notifier);
}

static void __test_integ_crypto_real_heap(vsf_test_ctx_t *ctx)
{
    if (!__s_crypto_inited) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_crypto_init(), 0);
        __s_crypto_inited = true;
    }

    struct crypto_alg *ok = crypto_find_alg("sha256", NULL, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, !IS_ERR(ok) && (ok != NULL));

    size_t used_before = linux_core_integ_heap_used();
    struct crypto_alg *bad = crypto_find_alg("sha256,nonexistent_alg", NULL, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, IS_ERR(bad));
    VSF_TEST_ASSERT_EQ_CTX(ctx, linux_core_integ_heap_used(), used_before);

    struct crypto_alg *bad2 = crypto_find_alg("pkcs1pad(rsa,nonexistent)", NULL, 0, 0);
    VSF_TEST_ASSERT_CTX(ctx, IS_ERR(bad2));
    VSF_TEST_ASSERT_EQ_CTX(ctx, linux_core_integ_heap_used(), used_before);
}

static void __test_integ_usb_real_usbh(vsf_test_ctx_t *ctx)
{
    if (!__s_usb_inited) {
        vsf_linux_usb_init(&__s_usbh);
        __s_usb_inited = true;
    }

    size_t used_before = linux_core_integ_heap_used();

    static const struct usb_device_id ids[] = { { USB_DEVICE(0x1234, 0x5678) }, {} };
    struct usb_driver drv1 = { .name = "drv1", .probe = __usb_probe_cb, .disconnect = __usb_disc_cb, .id_table = ids };
    struct usb_driver drv2 = { .name = "drv2", .probe = __usb_probe_cb, .disconnect = __usb_disc_cb, .id_table = ids };
    static vk_usbh_class_t sentinel_tail = { 0 };
    static vk_usbh_class_t sentinel_head = { 0 };

    vk_usbh_register_class(&__s_usbh, &sentinel_tail);
    usb_register_driver(&drv1, NULL, "drv1");
    usb_register_driver(&drv2, NULL, "drv2");
    vk_usbh_register_class(&__s_usbh, &sentinel_head);
    usb_deregister_driver(&drv1);
    usb_deregister_driver(&drv1);
    usb_deregister_driver(&drv2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, linux_core_integ_heap_used(), used_before);

    struct usb_device udev = { 0 };
    vk_usbh_dev_t vdev = { 0 };
    udev.__dev = &vdev;

    uint8_t xfer_buf[16] = { 0 };
    struct urb *urb = usb_alloc_urb(0, GFP_KERNEL);
    VSF_TEST_ASSERT_CTX(ctx, urb != NULL);
    urb->dev = &udev;
    urb->pipe = 1u;
    urb->transfer_buffer = xfer_buf;
    urb->transfer_buffer_length = sizeof(xfer_buf);
    VSF_TEST_ASSERT_EQ_CTX(ctx, usb_submit_urb(urb, GFP_KERNEL), -EIO);
    VSF_TEST_ASSERT_CTX(ctx, !urb->is_submitted);
    usb_free_urb(urb);
    VSF_TEST_ASSERT_EQ_CTX(ctx, linux_core_integ_heap_used(), used_before);

    struct usb_host_endpoint eps[2] = { 0 };
    eps[0].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[0].desc.bEndpointAddress = USB_DIR_IN | 1;
    eps[1].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
    eps[1].desc.bEndpointAddress = USB_DIR_OUT | 2;
    struct usb_host_interface alt = { .desc.bNumEndpoints = 2, .endpoint = eps };
    struct usb_endpoint_descriptor *bin = NULL, *bout = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, usb_find_common_endpoints_reverse(&alt, &bin, &bout, NULL, NULL), 0);
    VSF_TEST_ASSERT_CTX(ctx, bin == &eps[0].desc);
    VSF_TEST_ASSERT_CTX(ctx, bout == &eps[1].desc);
    alt.desc.bNumEndpoints = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, usb_find_common_endpoints_reverse(&alt, &bin, &bout, NULL, NULL), -ENXIO);
}

static void __vsf_test_linux_core_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_integ_workqueue_real_kernel(ctx); break;
    case 1: __test_integ_ida_real_kernel(ctx); break;
    case 2: __test_integ_80211_real_linux(ctx); break;
    case 3: __test_integ_sound_real_heap(ctx); break;
    case 4: __test_integ_input_real_vsf_input(ctx); break;
    case 5: __test_integ_crypto_real_heap(ctx); break;
    case 6: __test_integ_usb_real_usbh(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}

vsf_err_t linux_core_integ_start_linux(vsf_stream_t *in, vsf_stream_t *out)
{
    vsf_linux_stdio_stream_t stream = {
        .in  = in,
        .out = out,
        .err = out,
    };
    return vsf_linux_init(&stream);
}

static int __integ_init_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    return linux_core_integ_run_vsf_test();
}

int vsf_linux_create_fhs_user(void)
{
    if (mkdirs(VSF_LINUX_CFG_BIN_PATH, 0) < 0) {
        return -1;
    }
    return (vsf_linux_fs_bind_executable(VSF_LINUX_CFG_BIN_PATH "/init", __integ_init_main) < 0) ? -1 : 0;
}
