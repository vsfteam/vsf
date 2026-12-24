#ifndef VSF_ACSL_LIBUSB_H
#define VSF_ACSL_LIBUSB_H

#include <stdint.h>

#define LIBUSB_API_VERSION 0x01000100
#define LIBUSB_CALL

enum libusb_error {
    LIBUSB_SUCCESS = 0,
    LIBUSB_ERROR_IO = -1,
    LIBUSB_ERROR_INVALID_PARAM = -2,
    LIBUSB_ERROR_NO_DEVICE = -4,
    LIBUSB_ERROR_NOT_SUPPORTED = -12,
};

enum libusb_capability {
    LIBUSB_CAP_HAS_HOTPLUG = 0x0001,
};

enum libusb_speed {
    LIBUSB_SPEED_UNKNOWN = 0,
    LIBUSB_SPEED_LOW,
    LIBUSB_SPEED_FULL,
    LIBUSB_SPEED_HIGH,
    LIBUSB_SPEED_SUPER,
    LIBUSB_SPEED_SUPER_PLUS,
};

typedef enum {
    LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED = 0x01U,
    LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT = 0x02U,
} libusb_hotplug_event;

#define LIBUSB_HOTPLUG_ENUMERATE 1
#define LIBUSB_HOTPLUG_MATCH_ANY (-1)

typedef struct libusb_context libusb_context;
typedef struct libusb_device libusb_device;
typedef struct libusb_device_handle libusb_device_handle;
typedef int libusb_hotplug_callback_handle;
typedef int (LIBUSB_CALL *libusb_hotplug_callback_fn)(
    libusb_context *ctx, libusb_device *device, libusb_hotplug_event event, void *user_data);

struct libusb_device_descriptor {
    uint16_t idVendor;
    uint16_t idProduct;
};

struct libusb_config_descriptor {
    uint8_t bNumInterfaces;
};

static inline int libusb_init(libusb_context **ctx)
{
    if (ctx != NULL) {
        *ctx = (libusb_context *)0x1;
    }
    return LIBUSB_SUCCESS;
}
static inline int libusb_has_capability(uint32_t cap) { (void)cap; return 1; }
static inline int libusb_hotplug_register_callback(
    libusb_context *ctx, int events, int flags, int vid, int pid, int cls,
    libusb_hotplug_callback_fn cb, void *ud, libusb_hotplug_callback_handle *h)
{
    (void)ctx; (void)events; (void)flags; (void)vid; (void)pid; (void)cls;
    (void)cb; (void)ud; (void)h;
    return LIBUSB_SUCCESS;
}
static inline int libusb_get_device_descriptor(libusb_device *d, struct libusb_device_descriptor *desc)
{
    (void)d; (void)desc;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}
static inline int libusb_open(libusb_device *d, libusb_device_handle **h)
{
    (void)d; (void)h;
    return LIBUSB_ERROR_NO_DEVICE;
}
static inline libusb_device_handle *libusb_open_device_with_vid_pid(
    libusb_context *ctx, uint16_t vid, uint16_t pid)
{
    (void)ctx; (void)vid; (void)pid;
    return NULL;
}
static inline void libusb_close(libusb_device_handle *h) { (void)h; }
static inline int libusb_reset_device(libusb_device_handle *h) { (void)h; return LIBUSB_SUCCESS; }
static inline libusb_device *libusb_get_device(libusb_device_handle *h) { (void)h; return NULL; }
static inline int libusb_get_device_speed(libusb_device *d) { (void)d; return LIBUSB_SPEED_UNKNOWN; }
static inline int libusb_get_config_descriptor_by_value(
    libusb_device *d, uint8_t val, struct libusb_config_descriptor **cfg)
{
    (void)d; (void)val; (void)cfg;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}
static inline void libusb_free_config_descriptor(struct libusb_config_descriptor *cfg) { (void)cfg; }
static inline int libusb_kernel_driver_active(libusb_device_handle *h, int iface)
{
    (void)h; (void)iface;
    return 0;
}
static inline int libusb_detach_kernel_driver(libusb_device_handle *h, int iface)
{
    (void)h; (void)iface;
    return LIBUSB_SUCCESS;
}
static inline int libusb_claim_interface(libusb_device_handle *h, int iface)
{
    (void)h; (void)iface;
    return LIBUSB_SUCCESS;
}
static inline int libusb_set_configuration(libusb_device_handle *h, int cfg)
{
    (void)h; (void)cfg;
    return LIBUSB_SUCCESS;
}
static inline int libusb_set_interface_alt_setting(libusb_device_handle *h, int iface, int alt)
{
    (void)h; (void)iface; (void)alt;
    return LIBUSB_SUCCESS;
}
static inline int libusb_control_transfer(
    libusb_device_handle *h, uint8_t rt, uint8_t req, uint16_t val, uint16_t idx,
    unsigned char *data, uint16_t len, unsigned int to)
{
    (void)h; (void)rt; (void)req; (void)val; (void)idx; (void)data; (void)len; (void)to;
    return LIBUSB_ERROR_IO;
}
static inline int libusb_bulk_transfer(
    libusb_device_handle *h, unsigned char ep, unsigned char *data, int len,
    int *actual, unsigned int to)
{
    (void)h; (void)ep; (void)data; (void)len; (void)actual; (void)to;
    return LIBUSB_ERROR_IO;
}
static inline int libusb_interrupt_transfer(
    libusb_device_handle *h, unsigned char ep, unsigned char *data, int len,
    int *actual, unsigned int to)
{
    (void)h; (void)ep; (void)data; (void)len; (void)actual; (void)to;
    return LIBUSB_ERROR_IO;
}

#endif
