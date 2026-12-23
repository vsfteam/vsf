#ifndef __MOCK_LIBUSB_H__
#define __MOCK_LIBUSB_H__

#include <stdint.h>

#ifdef _WIN32
struct timeval {
    long tv_sec;
    long tv_usec;
};
#else
#include <sys/time.h>
#endif

#define LIBUSB_API_VERSION 0x01000105
#define LIBUSB_CALL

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

enum libusb_capability {
    LIBUSB_CAP_HAS_CAPABILITY   = 0x0000U,
    LIBUSB_CAP_HAS_HOTPLUG      = 0x0001U,
};

typedef enum {
    LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED = 0x01U,
    LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT    = 0x02U,
} libusb_hotplug_event;

enum {
    LIBUSB_HOTPLUG_ENUMERATE = (1 << 0),
    LIBUSB_HOTPLUG_MATCH_ANY = -1,
};

enum libusb_speed {
    LIBUSB_SPEED_UNKNOWN    = 0,
    LIBUSB_SPEED_LOW        = 1,
    LIBUSB_SPEED_FULL       = 2,
    LIBUSB_SPEED_HIGH       = 3,
    LIBUSB_SPEED_SUPER      = 4,
    LIBUSB_SPEED_SUPER_PLUS = 5,
};

typedef struct libusb_context {
    int dummy;
} libusb_context;

typedef struct libusb_device {
    uint16_t vid;
    uint16_t pid;
    int speed;
} libusb_device;

typedef struct libusb_device_handle {
    libusb_device *dev;
} libusb_device_handle;

struct libusb_device_descriptor {
    uint16_t idVendor;
    uint16_t idProduct;
};

struct libusb_config_descriptor {
    uint8_t bNumInterfaces;
};

typedef int libusb_hotplug_callback_handle;
typedef int (*libusb_hotplug_callback_fn)(libusb_context *ctx, libusb_device *device,
    libusb_hotplug_event event, void *user_data);

extern int libusb_init(libusb_context **ctx);
extern int libusb_has_capability(uint32_t capability);
extern int libusb_hotplug_register_callback(libusb_context *ctx, int events, int flags,
    int vendor_id, int product_id, int dev_class,
    libusb_hotplug_callback_fn cb_fn, void *user_data,
    libusb_hotplug_callback_handle *callback_handle);
extern int libusb_handle_events_timeout_completed(libusb_context *ctx, struct timeval *tv, int *completed);
extern int libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc);
extern int libusb_open(libusb_device *dev, libusb_device_handle **dev_handle);
extern void libusb_close(libusb_device_handle *dev_handle);
extern libusb_device *libusb_get_device(libusb_device_handle *dev_handle);
extern int libusb_get_device_speed(libusb_device *dev);
extern libusb_device_handle *libusb_open_device_with_vid_pid(libusb_context *ctx, uint16_t vid, uint16_t pid);
extern int libusb_reset_device(libusb_device_handle *dev_handle);
extern int libusb_get_config_descriptor_by_value(libusb_device *dev, uint8_t bConfigurationValue,
    struct libusb_config_descriptor **config);
extern void libusb_free_config_descriptor(struct libusb_config_descriptor *config);
extern int libusb_kernel_driver_active(libusb_device_handle *dev_handle, int interface_number);
extern int libusb_detach_kernel_driver(libusb_device_handle *dev_handle, int interface_number);
extern int libusb_claim_interface(libusb_device_handle *dev_handle, int interface_number);
extern int libusb_set_configuration(libusb_device_handle *dev_handle, int configuration);
extern int libusb_set_interface_alt_setting(libusb_device_handle *dev_handle, int interface_number, int alternate_setting);
extern int libusb_control_transfer(libusb_device_handle *dev_handle, uint8_t bmRequestType, uint8_t bRequest,
    uint16_t wValue, uint16_t wIndex, unsigned char *data, uint16_t wLength, unsigned int timeout);
extern int libusb_bulk_transfer(libusb_device_handle *dev_handle, unsigned char endpoint,
    unsigned char *data, int length, int *actual_length, unsigned int timeout);
extern int libusb_interrupt_transfer(libusb_device_handle *dev_handle, unsigned char endpoint,
    unsigned char *data, int length, int *actual_length, unsigned int timeout);

#endif
