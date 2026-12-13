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
#include "component/usb/host/class/libusb/vsf_usbh_libusb.h"
#include "component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.h"
#include "mock_libusb.h"

extern void __vk_usbh_libusb_block_dev(vk_usbh_dev_t *dev);

typedef struct {
    int malloc_cnt;
    int free_cnt;
    int arrived_cnt;
    int left_cnt;
    bool close_on_left;
    vk_usbh_libusb_dev_t *last_ldev;

    vsf_teda_t *hcd_teda;
    int irq_init_cnt;
    int irq_req_send_cnt;
    int sem_post_cnt;
    int sem_count;
    int urb_complete_cnt;
    int urb_free_buf_cnt;
    int disconnect_dev_cnt;
    vk_usbh_hcd_urb_t *last_completed_urb;
    vk_usbh_hcd_urb_t *posted_msg;

    uint32_t bug_hits[6];
} libusb_env_t;

static libusb_env_t g_env;

void usbh_libusb_diff_assert_fail(const char *expr, const char *file, int line)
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

void * usbh_libusb_diff_malloc(uint_fast32_t size)
{
    g_env.malloc_cnt++;
    return malloc(size);
}

void usbh_libusb_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_env.free_cnt++;
        free(buffer);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
int_fast8_t vsf_ffz32(uint_fast32_t w)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((w & (1u << i)) == 0) {
            return i;
        }
    }
    return -1;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_env.hcd_teda = (vsf_teda_t *)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max)
{
    (void)this_ptr;
    (void)max;
    g_env.sem_count = (int)cur;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    if (g_env.sem_count > 0) {
        g_env.sem_count--;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    g_env.sem_post_cnt++;
    g_env.sem_count++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    g_env.posted_msg = (vk_usbh_hcd_urb_t *)msg;
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return g_env.posted_msg;
}

void __vsf_arch_irq_init(vsf_arch_irq_thread_t *irq_thread, char *name,
        vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority)
{
    (void)irq_thread;
    (void)name;
    (void)entry;
    (void)priority;
    g_env.irq_init_cnt++;
}

void __vsf_arch_irq_fini(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_start(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_end(vsf_arch_irq_thread_t *irq_thread, bool is_terminate)
{
    (void)irq_thread;
    (void)is_terminate;
}

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *request)
{
    (void)request;
}

void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *request)
{
    (void)request;
}

void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *request)
{
    (void)request;
}

void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *request)
{
    (void)request;
    g_env.irq_req_send_cnt++;
}

void __vsf_arch_irq_sleep(uint32_t ms)
{
    (void)ms;
}

void __vsf_arch_irq_set_background(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb_hcd)
{
    g_env.urb_complete_cnt++;
    g_env.last_completed_urb = urb_hcd;
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)urb_hcd;
    g_env.urb_free_buf_cnt++;
}

vk_usbh_dev_t * vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
        vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh;
    (void)speed;
    (void)dev_parent;
    (void)idx;
    static vk_usbh_dev_t dummy_dev;
    memset(&dummy_dev, 0, sizeof(dummy_dev));
    vk_libusb_hcd_drv.alloc_device(&usbh->use_as__vk_usbh_hcd_t, &dummy_dev.use_as__vk_usbh_hcd_dev_t);
    return &dummy_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    (void)dev;
    g_env.disconnect_dev_cnt++;
}

int libusb_init(libusb_context **ctx) { *ctx = NULL; return LIBUSB_SUCCESS; }
int libusb_has_capability(uint32_t capability) { (void)capability; return 0; }
int libusb_hotplug_register_callback(libusb_context *ctx, int events, int flags,
    int vendor_id, int product_id, int dev_class,
    libusb_hotplug_callback_fn cb_fn, void *user_data, libusb_hotplug_callback_handle *cb_handle)
{
    (void)ctx; (void)events; (void)flags; (void)vendor_id; (void)product_id;
    (void)dev_class; (void)cb_fn; (void)user_data; (void)cb_handle;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}
int libusb_handle_events(libusb_context *ctx) { (void)ctx; return LIBUSB_SUCCESS; }
int libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc)
{
    (void)dev; memset(desc, 0, sizeof(*desc)); return LIBUSB_SUCCESS;
}
int libusb_open(libusb_device *dev, libusb_device_handle **handle)
{
    (void)dev; *handle = NULL; return LIBUSB_SUCCESS;
}
void libusb_close(libusb_device_handle *handle) { (void)handle; }
libusb_device *libusb_get_device(libusb_device_handle *handle) { (void)handle; return NULL; }
int libusb_get_device_speed(libusb_device *dev) { (void)dev; return LIBUSB_SPEED_FULL; }
int libusb_reset_device(libusb_device_handle *handle) { (void)handle; return LIBUSB_SUCCESS; }
libusb_device_handle *libusb_open_device_with_vid_pid(libusb_context *ctx, uint16_t vid, uint16_t pid)
{
    (void)ctx; (void)vid; (void)pid; return NULL;
}
int libusb_set_configuration(libusb_device_handle *handle, int configuration)
{
    (void)handle; (void)configuration; return LIBUSB_SUCCESS;
}
int libusb_set_interface_alt_setting(libusb_device_handle *handle, int interface_number, int alternate_setting)
{
    (void)handle; (void)interface_number; (void)alternate_setting; return LIBUSB_SUCCESS;
}
int libusb_control_transfer(libusb_device_handle *handle, uint8_t bmRequestType, uint8_t bRequest,
    uint16_t wValue, uint16_t wIndex, unsigned char *data, uint16_t wLength, unsigned int timeout)
{
    (void)handle; (void)bmRequestType; (void)bRequest; (void)wValue; (void)wIndex;
    (void)data; (void)wLength; (void)timeout; return 0;
}
int libusb_bulk_transfer(libusb_device_handle *handle, unsigned char endpoint, unsigned char *data,
    int length, int *transferred, unsigned int timeout)
{
    (void)handle; (void)endpoint; (void)data; (void)length; (void)timeout;
    if (transferred != NULL) { *transferred = length; }
    return LIBUSB_SUCCESS;
}
int libusb_interrupt_transfer(libusb_device_handle *handle, unsigned char endpoint, unsigned char *data,
    int length, int *transferred, unsigned int timeout)
{
    (void)handle; (void)endpoint; (void)data; (void)length; (void)timeout;
    if (transferred != NULL) { *transferred = length; }
    return LIBUSB_SUCCESS;
}
int libusb_get_config_descriptor_by_value(libusb_device *dev, uint8_t bConfigurationValue,
    struct libusb_config_descriptor **config)
{
    (void)dev; (void)bConfigurationValue; *config = NULL; return LIBUSB_ERROR_NOT_FOUND;
}
void libusb_free_config_descriptor(struct libusb_config_descriptor *config) { (void)config; }
int libusb_kernel_driver_active(libusb_device_handle *handle, int interface_number)
{
    (void)handle; (void)interface_number; return 0;
}
int libusb_detach_kernel_driver(libusb_device_handle *handle, int interface_number)
{
    (void)handle; (void)interface_number; return LIBUSB_SUCCESS;
}
int libusb_claim_interface(libusb_device_handle *handle, int interface_number)
{
    (void)handle; (void)interface_number; return LIBUSB_SUCCESS;
}

static void on_libusb_evt(void *param, vk_usbh_libusb_dev_t *dev, vk_usbh_libusb_evt_t evt)
{
    (void)param;
    g_env.last_ldev = dev;
    if (evt == VSF_USBH_LIBUSB_EVT_ON_ARRIVED) {
        g_env.arrived_cnt++;
    } else if (evt == VSF_USBH_LIBUSB_EVT_ON_LEFT) {
        g_env.left_cnt++;
        if (g_env.close_on_left && dev->is_opened) {
            vk_usbh_libusb_close(dev);
        }
    }
}

static void test_usbh_libusb_class(void)
{
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_ifs_parser_t parser_ifs;
    vk_usbh_dev_parser_t dev_parser;
    struct usb_device_desc_t desc_dev;

    memset(&usbh, 0, sizeof(usbh));
    memset(&dev, 0, sizeof(dev));
    memset(&ifs, 0, sizeof(ifs));
    memset(&parser_ifs, 0, sizeof(parser_ifs));
    memset(&dev_parser, 0, sizeof(dev_parser));
    memset(&desc_dev, 0, sizeof(desc_dev));

    desc_dev.idVendor = 0x1234;
    desc_dev.idProduct = 0x5678;
    desc_dev.bMaxPacketSize0 = 64;
    dev_parser.desc_device = &desc_dev;
    usbh.parser = &dev_parser;
    dev.devnum = 3;
    ifs.no = 0;
    parser_ifs.ifs = &ifs;

    vk_usbh_libusb_set_evthandler(NULL, on_libusb_evt);

    int m0 = g_env.malloc_cnt;
    int f0 = g_env.free_cnt;

    vk_usbh_libusb_dev_t *ldev = (vk_usbh_libusb_dev_t *)vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs);
    CHECK(ldev != NULL);
    CHECK(g_env.arrived_cnt == 1);
    CHECK(ldev->vid == 0x1234 && ldev->pid == 0x5678 && ldev->address == 3);
    CHECK(usbh.parser->no_set_configuration);

    CHECK(vk_usbh_libusb_open(ldev) == VSF_ERR_NONE);
    CHECK(vk_usbh_libusb_open(ldev) == VSF_ERR_FAIL);

    vk_usbh_libusb_drv.disconnect(&usbh, &dev, ldev);
    CHECK(g_env.left_cnt == 1);
    CHECK(ldev->is_to_remove);
    CHECK(ldev->dev == NULL);
    CHECK(g_env.free_cnt == f0);

    vk_usbh_libusb_close(ldev);
    CHECK(g_env.free_cnt == f0 + 1);
    CHECK(g_env.malloc_cnt - m0 == g_env.free_cnt - f0);

    g_env.close_on_left = true;
    ldev = (vk_usbh_libusb_dev_t *)vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs);
    CHECK(ldev != NULL);
    CHECK(vk_usbh_libusb_open(ldev) == VSF_ERR_NONE);
    vk_usbh_libusb_drv.disconnect(&usbh, &dev, ldev);
    CHECK(g_env.malloc_cnt - m0 == g_env.free_cnt - f0);
    g_env.close_on_left = false;

    __vk_usbh_libusb_block_dev(&dev);
    CHECK(vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs) == NULL);
    __vk_usbh_libusb_block_dev(NULL);
}

static void test_libusb_hcd(void)
{
    vk_usbh_t usbh;
    vk_libusb_hcd_param_t param = { .priority = vsf_arch_prio_0 };
    vsf_eda_t init_eda;

    memset(&usbh, 0, sizeof(usbh));
    memset(&init_eda, 0, sizeof(init_eda));
    usbh.use_as__vk_usbh_hcd_t.param = &param;

    CHECK(vk_libusb_hcd_drv.init_evthandler(&init_eda, VSF_EVT_INIT, &usbh.use_as__vk_usbh_hcd_t) == VSF_ERR_NOT_READY);
    CHECK(g_env.hcd_teda != NULL);
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_INIT);

    vsf_evt_t attach_evt = (vsf_evt_t)(((VSF_EVT_USER + 0x100) & ~0xFF) + 0x100 + 0);
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, attach_evt);
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_TIMER);

    vk_usbh_hcd_urb_t *urb1 = vk_libusb_hcd_drv.alloc_urb(&usbh.use_as__vk_usbh_hcd_t);
    vk_usbh_hcd_urb_t *urb2 = vk_libusb_hcd_drv.alloc_urb(&usbh.use_as__vk_usbh_hcd_t);
    CHECK(urb1 != NULL && urb2 != NULL);

    vk_usbh_dev_t dev;
    memset(&dev, 0, sizeof(dev));
    vk_libusb_hcd_drv.alloc_device(&usbh.use_as__vk_usbh_hcd_t, &dev.use_as__vk_usbh_hcd_dev_t);

    urb1->dev_hcd = &dev.use_as__vk_usbh_hcd_dev_t;
    urb1->pipe.is_pipe = 1;
    urb1->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb1->pipe.dir_in1out0 = 0;

    urb2->dev_hcd = &dev.use_as__vk_usbh_hcd_dev_t;
    urb2->pipe.is_pipe = 1;
    urb2->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb2->pipe.dir_in1out0 = 0;

    int prev_send = g_env.irq_req_send_cnt;
    CHECK(vk_libusb_hcd_drv.submit_urb(&usbh.use_as__vk_usbh_hcd_t, urb1) == VSF_ERR_NONE);
    CHECK(vk_libusb_hcd_drv.submit_urb(&usbh.use_as__vk_usbh_hcd_t, urb2) == VSF_ERR_NONE);
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_SYNC);
    CHECK(g_env.irq_req_send_cnt == prev_send + 1);

    g_env.posted_msg = urb1;
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    CHECK(g_env.urb_complete_cnt == 1);
    CHECK(g_env.irq_req_send_cnt == prev_send + 2);

    g_env.posted_msg = urb2;
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    CHECK(g_env.urb_complete_cnt == 2);

    vk_libusb_hcd_drv.free_urb(&usbh.use_as__vk_usbh_hcd_t, urb1);
    CHECK(vk_libusb_hcd_drv.submit_urb(&usbh.use_as__vk_usbh_hcd_t, urb1) == VSF_ERR_FAIL);

    int f_before = g_env.free_cnt;
    urb2->transfer_flags |= __URB_NEED_FREE;
    vk_libusb_hcd_drv.free_urb(&usbh.use_as__vk_usbh_hcd_t, urb2);
    CHECK(g_env.free_cnt == f_before);

    vsf_evt_t detach_evt = (vsf_evt_t)(((VSF_EVT_USER + 0x100) & ~0xFF) + 0x200 + 0);
    g_env.hcd_teda->fn.evthandler(&g_env.hcd_teda->use_as__vsf_eda_t, detach_evt);
    CHECK(g_env.disconnect_dev_cnt == 1);

    usbh_libusb_diff_free(urb1);
    usbh_libusb_diff_free(urb2);
    CHECK(g_env.malloc_cnt == g_env.free_cnt);
}

int main(void)
{
    memset(&g_env, 0, sizeof(g_env));
    test_usbh_libusb_class();
    test_libusb_hcd();
    printf("USBH_LIBUSB_DIFF PASS (bugs: dangling_dev=%u resubmit_to_free=%u free_urb_deferred=%u allocs=%d frees=%d)\n",
           g_env.bug_hits[0], g_env.bug_hits[1], g_env.bug_hits[2], g_env.malloc_cnt, g_env.free_cnt);
    return 0;
}
