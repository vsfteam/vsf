#ifndef __MOCK_LIBUSB_H__
#define __MOCK_LIBUSB_H__

#include <stdint.h>

#define LIBUSB_API_VERSION                      0x01000100
#define LIBUSB_CALL

enum libusb_error {
    LIBUSB_SUCCESS              = 0,
    LIBUSB_ERROR_IO             = -1,
    LIBUSB_ERROR_INVALID_PARAM  = -2,
    LIBUSB_ERROR_NO_DEVICE      = -4,
    LIBUSB_ERROR_NOT_SUPPORTED  = -12,
};

enum libusb_capability {
    LIBUSB_CAP_HAS_HOTPLUG      = 0x0001,
};

enum libusb_speed {
    LIBUSB_SPEED_UNKNOWN        = 0,
    LIBUSB_SPEED_LOW,
    LIBUSB_SPEED_FULL,
    LIBUSB_SPEED_HIGH,
    LIBUSB_SPEED_SUPER,
    LIBUSB_SPEED_SUPER_PLUS,
};

typedef enum {
    LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED = 0x01U,
    LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT    = 0x02U,
} libusb_hotplug_event;

#define LIBUSB_HOTPLUG_ENUMERATE                1
#define LIBUSB_HOTPLUG_MATCH_ANY                (-1)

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

static inline int libusb_has_capability(uint32_t capability)
{
    (void)capability;
    return 1;
}

static inline int libusb_hotplug_register_callback(
    libusb_context *ctx, int events, int flags,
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
    (void)cb_fn;
    (void)user_data;
    (void)callback_handle;
    return LIBUSB_SUCCESS;
}

static inline int libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc)
{
    (void)dev;
    (void)desc;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}

static inline int libusb_open(libusb_device *dev, libusb_device_handle **dev_handle)
{
    (void)dev;
    (void)dev_handle;
    return LIBUSB_ERROR_NO_DEVICE;
}

static inline libusb_device_handle * libusb_open_device_with_vid_pid(
    libusb_context *ctx, uint16_t vendor_id, uint16_t product_id)
{
    (void)ctx;
    (void)vendor_id;
    (void)product_id;
    return NULL;
}

static inline void libusb_close(libusb_device_handle *dev_handle)
{
    (void)dev_handle;
}

static inline int libusb_reset_device(libusb_device_handle *dev_handle)
{
    (void)dev_handle;
    return LIBUSB_SUCCESS;
}

static inline libusb_device * libusb_get_device(libusb_device_handle *dev_handle)
{
    (void)dev_handle;
    return NULL;
}

static inline int libusb_get_device_speed(libusb_device *dev)
{
    (void)dev;
    return LIBUSB_SPEED_UNKNOWN;
}

static inline int libusb_get_config_descriptor_by_value(
    libusb_device *dev, uint8_t bConfigurationValue, struct libusb_config_descriptor **config)
{
    (void)dev;
    (void)bConfigurationValue;
    (void)config;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}

static inline void libusb_free_config_descriptor(struct libusb_config_descriptor *config)
{
    (void)config;
}

static inline int libusb_kernel_driver_active(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle;
    (void)interface_number;
    return 0;
}

static inline int libusb_detach_kernel_driver(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle;
    (void)interface_number;
    return LIBUSB_SUCCESS;
}

static inline int libusb_claim_interface(libusb_device_handle *dev_handle, int interface_number)
{
    (void)dev_handle;
    (void)interface_number;
    return LIBUSB_SUCCESS;
}

static inline int libusb_set_configuration(libusb_device_handle *dev_handle, int configuration)
{
    (void)dev_handle;
    (void)configuration;
    return LIBUSB_SUCCESS;
}

static inline int libusb_set_interface_alt_setting(
    libusb_device_handle *dev_handle, int interface_number, int alternate_setting)
{
    (void)dev_handle;
    (void)interface_number;
    (void)alternate_setting;
    return LIBUSB_SUCCESS;
}

static inline int libusb_control_transfer(
    libusb_device_handle *dev_handle, uint8_t request_type, uint8_t bRequest,
    uint16_t wValue, uint16_t wIndex, unsigned char *data, uint16_t wLength, unsigned int timeout)
{
    (void)dev_handle;
    (void)request_type;
    (void)bRequest;
    (void)wValue;
    (void)wIndex;
    (void)data;
    (void)wLength;
    (void)timeout;
    return LIBUSB_ERROR_IO;
}

static inline int libusb_bulk_transfer(
    libusb_device_handle *dev_handle, unsigned char endpoint, unsigned char *data,
    int length, int *actual_length, unsigned int timeout)
{
    (void)dev_handle;
    (void)endpoint;
    (void)data;
    (void)length;
    (void)actual_length;
    (void)timeout;
    return LIBUSB_ERROR_IO;
}

static inline int libusb_interrupt_transfer(
    libusb_device_handle *dev_handle, unsigned char endpoint, unsigned char *data,
    int length, int *actual_length, unsigned int timeout)
{
    (void)dev_handle;
    (void)endpoint;
    (void)data;
    (void)length;
    (void)actual_length;
    (void)timeout;
    return LIBUSB_ERROR_IO;
}

#endif
