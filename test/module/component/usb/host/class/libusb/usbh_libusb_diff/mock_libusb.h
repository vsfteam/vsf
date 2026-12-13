#ifndef MOCK_LIBUSB_H
#define MOCK_LIBUSB_H

#include <stdint.h>
#include <stdbool.h>

#define LIBUSB_API_VERSION                      0x01000100
#define LIBUSB_CALL
#define LIBUSB_CAP_HAS_HOTPLUG                  0x0001
#define LIBUSB_HOTPLUG_ENUMERATE                0x01
#define LIBUSB_HOTPLUG_MATCH_ANY                -1
#define LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED     0x01
#define LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT        0x02

enum libusb_error {
    LIBUSB_SUCCESS              = 0,
    LIBUSB_ERROR_IO             = -1,
    LIBUSB_ERROR_INVALID_PARAM  = -2,
    LIBUSB_ERROR_ACCESS         = -3,
    LIBUSB_ERROR_NO_DEVICE      = -4,
    LIBUSB_ERROR_NOT_FOUND      = -5,
    LIBUSB_ERROR_BUSY           = -6,
    LIBUSB_ERROR_TIMEOUT        = -7,
    LIBUSB_ERROR_OVERFLOW       = -8,
    LIBUSB_ERROR_PIPE           = -9,
    LIBUSB_ERROR_INTERRUPTED    = -10,
    LIBUSB_ERROR_NO_MEM         = -11,
    LIBUSB_ERROR_NOT_SUPPORTED  = -12,
    LIBUSB_ERROR_OTHER          = -99,
};

enum libusb_speed {
    LIBUSB_SPEED_UNKNOWN = 0,
    LIBUSB_SPEED_LOW,
    LIBUSB_SPEED_FULL,
    LIBUSB_SPEED_HIGH,
    LIBUSB_SPEED_SUPER,
    LIBUSB_SPEED_SUPER_PLUS,
};

typedef struct libusb_context libusb_context;
typedef struct libusb_device libusb_device;
typedef struct libusb_device_handle libusb_device_handle;
typedef int libusb_hotplug_event;
typedef int libusb_hotplug_callback_handle;

typedef int (LIBUSB_CALL *libusb_hotplug_callback_fn)(
    libusb_context *ctx, libusb_device *device, libusb_hotplug_event event, void *user_data);

struct libusb_device_descriptor {
    uint16_t idVendor;
    uint16_t idProduct;
    uint16_t bcdUSB;
    uint8_t bMaxPacketSize0;
};

struct libusb_config_descriptor {
    uint8_t bNumInterfaces;
};

int libusb_init(libusb_context **ctx);
int libusb_has_capability(uint32_t capability);
int libusb_hotplug_register_callback(libusb_context *ctx, int events, int flags,
    int vendor_id, int product_id, int dev_class,
    libusb_hotplug_callback_fn cb_fn, void *user_data, libusb_hotplug_callback_handle *cb_handle);
int libusb_handle_events(libusb_context *ctx);
int libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc);
int libusb_open(libusb_device *dev, libusb_device_handle **handle);
void libusb_close(libusb_device_handle *handle);
libusb_device *libusb_get_device(libusb_device_handle *handle);
int libusb_get_device_speed(libusb_device *dev);
int libusb_reset_device(libusb_device_handle *handle);
libusb_device_handle *libusb_open_device_with_vid_pid(libusb_context *ctx, uint16_t vid, uint16_t pid);
int libusb_set_configuration(libusb_device_handle *handle, int configuration);
int libusb_set_interface_alt_setting(libusb_device_handle *handle, int interface_number, int alternate_setting);
int libusb_control_transfer(libusb_device_handle *handle, uint8_t bmRequestType, uint8_t bRequest,
    uint16_t wValue, uint16_t wIndex, unsigned char *data, uint16_t wLength, unsigned int timeout);
int libusb_bulk_transfer(libusb_device_handle *handle, unsigned char endpoint, unsigned char *data,
    int length, int *transferred, unsigned int timeout);
int libusb_interrupt_transfer(libusb_device_handle *handle, unsigned char endpoint, unsigned char *data,
    int length, int *transferred, unsigned int timeout);
int libusb_get_config_descriptor_by_value(libusb_device *dev, uint8_t bConfigurationValue,
    struct libusb_config_descriptor **config);
void libusb_free_config_descriptor(struct libusb_config_descriptor *config);
int libusb_kernel_driver_active(libusb_device_handle *handle, int interface_number);
int libusb_detach_kernel_driver(libusb_device_handle *handle, int interface_number);
int libusb_claim_interface(libusb_device_handle *handle, int interface_number);

#endif
