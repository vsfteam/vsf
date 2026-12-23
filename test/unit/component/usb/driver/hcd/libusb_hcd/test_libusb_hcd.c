#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.h"
#include "mock_libusb.h"
#include "usb_unit_os.h"

/*============================ TYPES =========================================*/

typedef struct eda_item_t {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} eda_item_t;

typedef struct mock_libusb_env_t {
    usb_unit_mutex_t *q_mtx;
    usb_unit_event_t *q_evt;
    eda_item_t q[64];
    int head;
    int tail;
    void *cur_msg;
    vsf_eda_t *cur_eda;
    vsf_eda_t *sync_waiter;

    libusb_context fake_ctx;
    libusb_device fake_dev;
    libusb_device_handle fake_handle;
    libusb_hotplug_callback_fn hotplug_cb;
    void *hotplug_user_data;
    volatile int hotplug_loop_cnt;
    volatile bool trigger_arrive_once;
    volatile bool stop_hotplug_loop;
    volatile int next_bulk_result;

    volatile int open_cnt;
    volatile int close_cnt;
    volatile int new_dev_cnt;
    volatile int disconn_dev_cnt;
    volatile int urb_complete_cnt;
    vk_usbh_hcd_urb_t *last_completed_urb;

    vk_usbh_dev_t usbh_dev;
    vk_usbh_hcd_dev_t hcd_dev;
    vk_usbh_t usbh_stub;
    vsf_eda_t init_eda;
    vsf_eda_t *hcd_teda;
    volatile bool hcd_ready;

    volatile long alloc_cnt;
    volatile long free_cnt;
} mock_libusb_env_t;

static mock_libusb_env_t __g_lu;

/*============================ ASSERT / CHECK ================================*/

void usb_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    abort();
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        abort();
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

/*============================ KERNEL / HEAP / USBH STUBS ====================*/

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    usb_unit_mutex_lock(__g_lu.q_mtx);
    __g_lu.alloc_cnt++;
    usb_unit_mutex_unlock(__g_lu.q_mtx);
    return malloc(size ? size : 1);
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        usb_unit_mutex_lock(__g_lu.q_mtx);
        __g_lu.free_cnt++;
        usb_unit_mutex_unlock(__g_lu.q_mtx);
        free(buffer);
    }
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

static void __push_eda_item(vsf_eda_t *eda, vsf_evt_t evt, void *msg)
{
    usb_unit_mutex_lock(__g_lu.q_mtx);
    CHECK((__g_lu.tail - __g_lu.head) < 64);
    int idx = __g_lu.tail++ % 64;
    __g_lu.q[idx].eda = eda;
    __g_lu.q[idx].evt = evt;
    __g_lu.q[idx].msg = msg;
    usb_unit_mutex_unlock(__g_lu.q_mtx);
    usb_unit_event_set(__g_lu.q_evt);
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __g_lu.hcd_teda = this_ptr;
    __push_eda_item(this_ptr, VSF_EVT_INIT, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    __push_eda_item(this_ptr, evt, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    __push_eda_item(this_ptr, VSF_EVT_MESSAGE, msg);
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_lu.cur_msg;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    memset(pthis, 0, sizeof(*pthis));
    pthis->cur_union.cur_value = cur_value;
    pthis->max_union.max_value = max_value;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    usb_unit_mutex_lock(__g_lu.q_mtx);
    if (pthis->cur_union.cur_value > 0) {
        pthis->cur_union.cur_value--;
        usb_unit_mutex_unlock(__g_lu.q_mtx);
        return VSF_ERR_NONE;
    }
    __g_lu.sync_waiter = __g_lu.cur_eda;
    usb_unit_mutex_unlock(__g_lu.q_mtx);
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    vsf_eda_t *waiter = NULL;
    usb_unit_mutex_lock(__g_lu.q_mtx);
    if (__g_lu.sync_waiter != NULL) {
        waiter = __g_lu.sync_waiter;
        __g_lu.sync_waiter = NULL;
    } else {
        pthis->cur_union.cur_value++;
    }
    usb_unit_mutex_unlock(__g_lu.q_mtx);
    if (waiter != NULL) {
        __push_eda_item(waiter, VSF_EVT_SYNC, NULL);
    }
    return VSF_ERR_NONE;
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)urb_hcd;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *hcd_urb)
{
    usb_unit_mutex_lock(__g_lu.q_mtx);
    __g_lu.last_completed_urb = hcd_urb;
    __g_lu.urb_complete_cnt++;
    usb_unit_mutex_unlock(__g_lu.q_mtx);
}

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
        vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh;
    (void)speed;
    (void)dev_parent;
    (void)idx;
    vk_libusb_hcd_drv.alloc_device(&__g_lu.usbh_stub.use_as__vk_usbh_hcd_t, &__g_lu.hcd_dev);
    __g_lu.new_dev_cnt++;
    return &__g_lu.usbh_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    (void)dev;
    vk_libusb_hcd_drv.free_device(&__g_lu.usbh_stub.use_as__vk_usbh_hcd_t, &__g_lu.hcd_dev);
    __g_lu.disconn_dev_cnt++;
}

/*============================ MOCK LIBUSB API ===============================*/

int libusb_init(libusb_context **ctx)
{
    *ctx = &__g_lu.fake_ctx;
    return LIBUSB_SUCCESS;
}

int libusb_has_capability(uint32_t capability)
{
    return (capability == LIBUSB_CAP_HAS_HOTPLUG) ? 1 : 0;
}

int libusb_hotplug_register_callback(libusb_context *ctx, int events, int flags,
    int vendor_id, int product_id, int dev_class,
    libusb_hotplug_callback_fn cb_fn, void *user_data,
    libusb_hotplug_callback_handle *callback_handle)
{
    (void)ctx;
    (void)events;
    (void)flags;
    (void)vendor_id;
    (void)product_id;
    (void)dev_class;
    (void)callback_handle;
    __g_lu.hotplug_cb = cb_fn;
    __g_lu.hotplug_user_data = user_data;
    return LIBUSB_SUCCESS;
}

int libusb_handle_events_timeout_completed(libusb_context *ctx, struct timeval *tv, int *completed)
{
    (void)ctx;
    (void)tv;
    (void)completed;
    __g_lu.hotplug_loop_cnt++;
    if (__g_lu.trigger_arrive_once && (__g_lu.hotplug_cb != NULL)) {
        __g_lu.trigger_arrive_once = false;
        __g_lu.hotplug_cb(&__g_lu.fake_ctx, &__g_lu.fake_dev,
                          LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED, __g_lu.hotplug_user_data);
        return LIBUSB_SUCCESS;
    }
    if (__g_lu.stop_hotplug_loop) {
        return LIBUSB_ERROR_OTHER;
    }
    usb_unit_sleep_ms(5);
    return (__g_lu.hotplug_loop_cnt == 2) ? LIBUSB_ERROR_INTERRUPTED : LIBUSB_SUCCESS;
}

int libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc)
{
    desc->idVendor = dev->vid;
    desc->idProduct = dev->pid;
    return LIBUSB_SUCCESS;
}

int libusb_open(libusb_device *dev, libusb_device_handle **dev_handle)
{
    __g_lu.fake_handle.dev = dev;
    *dev_handle = &__g_lu.fake_handle;
    __g_lu.open_cnt++;
    return LIBUSB_SUCCESS;
}

void libusb_close(libusb_device_handle *dev_handle)
{
    (void)dev_handle;
    __g_lu.close_cnt++;
}

libusb_device *libusb_get_device(libusb_device_handle *dev_handle)
{
    return dev_handle->dev;
}

int libusb_get_device_speed(libusb_device *dev)
{
    return dev->speed;
}

libusb_device_handle *libusb_open_device_with_vid_pid(libusb_context *ctx, uint16_t vid, uint16_t pid)
{
    (void)ctx;
    (void)vid;
    (void)pid;
    return NULL;
}

int libusb_reset_device(libusb_device_handle *dev_handle)
{
    (void)dev_handle;
    return LIBUSB_SUCCESS;
}

int libusb_get_config_descriptor_by_value(libusb_device *dev, uint8_t bConfigurationValue,
    struct libusb_config_descriptor **config)
{
    (void)dev;
    (void)bConfigurationValue;
    (void)config;
    return LIBUSB_ERROR_NOT_FOUND;
}

void libusb_free_config_descriptor(struct libusb_config_descriptor *config) { (void)config; }
int libusb_kernel_driver_active(libusb_device_handle *dev_handle, int interface_number) { (void)dev_handle; (void)interface_number; return 0; }
int libusb_detach_kernel_driver(libusb_device_handle *dev_handle, int interface_number) { (void)dev_handle; (void)interface_number; return 0; }
int libusb_claim_interface(libusb_device_handle *dev_handle, int interface_number) { (void)dev_handle; (void)interface_number; return 0; }
int libusb_set_configuration(libusb_device_handle *dev_handle, int configuration) { (void)dev_handle; (void)configuration; return 0; }
int libusb_set_interface_alt_setting(libusb_device_handle *dev_handle, int interface_number, int alternate_setting)
{
    (void)dev_handle; (void)interface_number; (void)alternate_setting;
    return 0;
}

int libusb_control_transfer(libusb_device_handle *dev_handle, uint8_t bmRequestType, uint8_t bRequest,
    uint16_t wValue, uint16_t wIndex, unsigned char *data, uint16_t wLength, unsigned int timeout)
{
    (void)dev_handle; (void)bmRequestType; (void)bRequest;
    (void)wValue; (void)wIndex; (void)data; (void)wLength; (void)timeout;
    return 0;
}

int libusb_bulk_transfer(libusb_device_handle *dev_handle, unsigned char endpoint,
    unsigned char *data, int length, int *actual_length, unsigned int timeout)
{
    (void)dev_handle; (void)endpoint; (void)data; (void)length; (void)timeout;
    int res = __g_lu.next_bulk_result;
    if (res < 0) {
        *actual_length = 0;
        return res;
    }
    *actual_length = res;
    return LIBUSB_SUCCESS;
}

int libusb_interrupt_transfer(libusb_device_handle *dev_handle, unsigned char endpoint,
    unsigned char *data, int length, int *actual_length, unsigned int timeout)
{
    (void)dev_handle; (void)endpoint; (void)data; (void)length; (void)timeout;
    *actual_length = 0;
    return LIBUSB_SUCCESS;
}

/*============================ TEST HELPERS ==================================*/

static void __init_eda_cb(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (vk_libusb_hcd_drv.init_evthandler(eda, evt, &__g_lu.usbh_stub.use_as__vk_usbh_hcd_t) == VSF_ERR_NONE) {
        __g_lu.hcd_ready = true;
    }
}

static void __pump_eda_once(vsf_eda_t *timer_eda)
{
    bool did_timer = false;
    while (1) {
        eda_item_t item;
        bool has = false;
        usb_unit_mutex_lock(__g_lu.q_mtx);
        if (__g_lu.head < __g_lu.tail) {
            item = __g_lu.q[__g_lu.head++ % 64];
            has = true;
        }
        usb_unit_mutex_unlock(__g_lu.q_mtx);
        if (!has) {
            if (!did_timer && (timer_eda != NULL)) {
                did_timer = true;
                __g_lu.cur_eda = timer_eda;
                timer_eda->fn.evthandler(timer_eda, VSF_EVT_TIMER);
                __g_lu.cur_eda = NULL;
                continue;
            }
            break;
        }
        __g_lu.cur_eda = item.eda;
        __g_lu.cur_msg = item.msg;
        if ((item.eda != NULL) && (item.eda->fn.evthandler != NULL)) {
            item.eda->fn.evthandler(item.eda, item.evt);
        }
        __g_lu.cur_msg = NULL;
        __g_lu.cur_eda = NULL;
    }
}

/*============================ TESTS =========================================*/

static void __test_hotplug_event_loop_and_no_device_disconnect(void)
{
    memset(&__g_lu, 0, sizeof(__g_lu));
    __g_lu.q_mtx = usb_unit_mutex_create();
    __g_lu.q_evt = usb_unit_event_create(false, false);
    __g_lu.fake_dev.vid = VSF_LIBUSB_HCD_DEV0_VID;
    __g_lu.fake_dev.pid = VSF_LIBUSB_HCD_DEV0_PID;
    __g_lu.fake_dev.speed = LIBUSB_SPEED_HIGH;
    __g_lu.trigger_arrive_once = true;

    static vk_libusb_hcd_param_t param = { .priority = vsf_arch_prio_0 };
    __g_lu.usbh_stub.use_as__vk_usbh_hcd_t.drv = &vk_libusb_hcd_drv;
    __g_lu.usbh_stub.use_as__vk_usbh_hcd_t.param = &param;
    __g_lu.init_eda.fn.evthandler = __init_eda_cb;

    CHECK(vk_libusb_hcd_drv.init_evthandler(&__g_lu.init_eda, VSF_EVT_INIT,
          &__g_lu.usbh_stub.use_as__vk_usbh_hcd_t) == VSF_ERR_NOT_READY);

    /* Wait for VSF_EVT_LIBUSB_HCD_READY from init_thread. */
    for (int i = 0; i < 100 && !__g_lu.hcd_ready; i++) {
        __pump_eda_once(NULL);
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lu.hcd_ready);

    /* Wait for hotplug event loop to pump >= 3 iterations and open the arrived device. */
    vsf_eda_t *hcd_teda = __g_lu.hcd_teda;
    CHECK(hcd_teda != NULL);
    for (int i = 0; i < 100 && (__g_lu.hotplug_loop_cnt < 3 || __g_lu.new_dev_cnt == 0); i++) {
        __pump_eda_once(hcd_teda);
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lu.hotplug_loop_cnt >= 3);
    CHECK(__g_lu.open_cnt == 1);
    CHECK(__g_lu.new_dev_cnt == 1);

    /* Allocate a Bulk IN URB and verify LIBUSB_ERROR_TIMEOUT does NOT disconnect. */
    vk_usbh_hcd_urb_t *urb = vk_libusb_hcd_drv.alloc_urb(&__g_lu.usbh_stub.use_as__vk_usbh_hcd_t);
    CHECK(urb != NULL);
    uint8_t buf[64];
    urb->dev_hcd = &__g_lu.hcd_dev;
    urb->pipe.is_pipe = 1;
    urb->pipe.endpoint = 1;
    urb->pipe.dir_in1out0 = 1;
    urb->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb->pipe.size = 64;
    urb->buffer = buf;
    urb->transfer_length = sizeof(buf);

    __g_lu.next_bulk_result = LIBUSB_ERROR_TIMEOUT;
    __g_lu.urb_complete_cnt = 0;
    CHECK(vk_libusb_hcd_drv.submit_urb(&__g_lu.usbh_stub.use_as__vk_usbh_hcd_t, urb) == VSF_ERR_NONE);
    for (int i = 0; i < 100 && __g_lu.urb_complete_cnt < 1; i++) {
        __pump_eda_once(hcd_teda);
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lu.urb_complete_cnt == 1);
    CHECK(urb->status == LIBUSB_ERROR_TIMEOUT);
    CHECK(__g_lu.disconn_dev_cnt == 0);

    /* Now return LIBUSB_ERROR_NO_DEVICE: must trigger disconnect & close device! */
    __g_lu.next_bulk_result = LIBUSB_ERROR_NO_DEVICE;
    __g_lu.urb_complete_cnt = 0;
    CHECK(vk_libusb_hcd_drv.submit_urb(&__g_lu.usbh_stub.use_as__vk_usbh_hcd_t, urb) == VSF_ERR_NONE);
    for (int i = 0; i < 100 && (__g_lu.urb_complete_cnt < 1 || __g_lu.disconn_dev_cnt < 1 || __g_lu.close_cnt < 1); i++) {
        __pump_eda_once(hcd_teda);
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lu.urb_complete_cnt == 1);
    CHECK(urb->status == LIBUSB_ERROR_NO_DEVICE);
    CHECK(__g_lu.disconn_dev_cnt == 1);
    CHECK(__g_lu.close_cnt == 1);

    /* Cleanly free URB (urb_thread exits naturally). */
    urb->transfer_flags |= __URB_NEED_FREE;
    __g_lu.urb_complete_cnt = 0;
    vk_libusb_hcd_drv.free_urb(&__g_lu.usbh_stub.use_as__vk_usbh_hcd_t, urb);
    for (int i = 0; i < 100 && __g_lu.alloc_cnt != __g_lu.free_cnt; i++) {
        __pump_eda_once(hcd_teda);
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lu.alloc_cnt == __g_lu.free_cnt);

    /* Stop hotplug loop & clean up all background threads before destroying mutex/events. */
    __g_lu.stop_hotplug_loop = true;
    usb_unit_arch_stop_all();
    usb_unit_event_destroy(__g_lu.q_evt);
    usb_unit_mutex_destroy(__g_lu.q_mtx);
    printf("[PASS] libusb_hcd_hotplug_loop_and_no_device_disconnect\n");
}

int main(void)
{
    __test_hotplug_event_loop_and_no_device_disconnect();
    printf("ALL VSF LIBUSB_HCD UNIT TESTS PASSED\n");
    return 0;
}
