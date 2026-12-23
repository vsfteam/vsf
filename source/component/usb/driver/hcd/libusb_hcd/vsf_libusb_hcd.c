/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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
#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_HOST == ENABLED && VSF_USBH_USE_HCD_LIBUSB == ENABLED

#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_EDA_CLASS_INHERIT__

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "./vsf_libusb_hcd.h"
#include "utilities/ooc_class.h"

#ifndef VSF_LIBUSB_CFG_INCLUDE
#   include "libusb.h"
#else
#   include VSF_LIBUSB_CFG_INCLUDE
#endif

#if defined(__WIN__) && VSF_LIBUSB_CFG_INSTALL_DRIVER == ENABLED
#   include "libwdi.h"
#endif

/*=================== replacement for libusb 1.0 APIs ========================*/

#ifndef LIBUSB_API_VERSION
// seems libusb 0.1
// implement libusb 1.0 API wrapper

enum libusb_error {
    LIBUSB_SUCCESS                      = 0,
    LIBUSB_ERROR_IO                     = -1,
    LIBUSB_ERROR_INVALID_PARAM          = -2,
    LIBUSB_ERROR_ACCESS                 = -3,
    LIBUSB_ERROR_NO_DEVICE              = -4,
    LIBUSB_ERROR_NOT_FOUND              = -5,
    LIBUSB_ERROR_BUSY                   = -6,
    LIBUSB_ERROR_TIMEOUT                = -7,
    LIBUSB_ERROR_OVERFLOW               = -8,
    LIBUSB_ERROR_PIPE                   = -9,
    LIBUSB_ERROR_INTERRUPTED            = -10,
    LIBUSB_ERROR_NO_MEM                 = -11,
    LIBUSB_ERROR_NOT_SUPPORTED          = -12,
    LIBUSB_ERROR_OTHER                  = -99,
};

#define LIBUSB_CALL
#define libusb_hotplug_register_callback(...)   (LIBUSB_ERROR_NOT_SUPPORTED)
#define libusb_has_capability(...)              (false)

// Data structure wrappers to simulate libusb 1.0 types
typedef struct libusb_device_handle_s   libusb_device_handle;
typedef struct libusb_device_s {
    struct usb_device *real;
    libusb_device_handle *owner;
} libusb_device;
struct libusb_device_handle_s {
    usb_dev_handle *real;
    libusb_device dev;
};
typedef void *                          libusb_context;
typedef enum {
    LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED = 0x01U,
    LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT    = 0x02U,
} libusb_hotplug_event;

struct libusb_device_descriptor {
    struct usb_device_descriptor;
};
struct libusb_config_descriptor {
    struct usb_config_descriptor;
};

enum libusb_speed {
    LIBUSB_SPEED_UNKNOWN,
    LIBUSB_SPEED_LOW,
    LIBUSB_SPEED_FULL,
    LIBUSB_SPEED_HIGH,
    LIBUSB_SPEED_SUPER,
    LIBUSB_SPEED_SUPER_PLUS,
};

// Provide kernel-driver related helpers on Linux when building against
// libusb-0.1. On other platforms (including Windows) fall back to no-op
// stubs since libusb-0.1 does not expose these APIs.
#if defined(__LINUX__)
#   include <fcntl.h>
#   include <unistd.h>
#   include <sys/ioctl.h>
#   include <errno.h>
#   include <linux/usbdevice_fs.h>

int LIBUSB_CALL libusb_kernel_driver_active(libusb_device_handle *dev, int interface)
{
    struct usb_device *udev = usb_device(dev->real);
    if ((udev == NULL) || (udev->filename[0] == '\0')) {
        return LIBUSB_ERROR_NOT_SUPPORTED;
    }

    int fd = open(udev->filename, O_RDONLY);
    if (fd < 0) {
        if (errno == EACCES) {
            return LIBUSB_ERROR_ACCESS;
        }
        return LIBUSB_ERROR_OTHER;
    }

    struct usbdevfs_getdriver gd;
    memset(&gd, 0, sizeof(gd));
    gd.interface = interface;
    int ret = ioctl(fd, USBDEVFS_GETDRIVER, &gd);
    int saved_errno = errno;
    close(fd);

    if (ret == 0) {
        // a driver is bound to this interface
        return 1;
    }

    // If ioctl failed with known 'no driver' errors, return 0 (not active)
    if ((ret < 0) && (saved_errno == ENODATA || saved_errno == ENXIO || saved_errno == ENODEV)) {
        return 0;
    }
    return LIBUSB_ERROR_OTHER;
}

int LIBUSB_CALL libusb_detach_kernel_driver(libusb_device_handle *dev, int interface)
{
    struct usb_device *udev = usb_device(dev->real);
    if ((udev == NULL) || (udev->filename[0] == '\0')) {
        return LIBUSB_ERROR_NOT_SUPPORTED;
    }

    int fd = open(udev->filename, O_RDONLY);
    if (fd < 0) {
        if (errno == EACCES) {
            return LIBUSB_ERROR_ACCESS;
        }
        return LIBUSB_ERROR_OTHER;
    }

    int ret = ioctl(fd, USBDEVFS_DISCONNECT, &interface);
    int saved_errno = errno;
    close(fd);
    if (ret == 0) {
        return LIBUSB_SUCCESS;
    }

    // If no driver was bound, indicate not found
    if ((ret < 0) && (saved_errno == ENODATA || saved_errno == ENXIO || saved_errno == ENODEV)) {
        return LIBUSB_ERROR_NOT_FOUND;
    }
    return LIBUSB_ERROR_OTHER;
}
#else
int LIBUSB_CALL libusb_kernel_driver_active(libusb_device_handle *dev, int interface)
{
    (void)dev; (void)interface;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}

int LIBUSB_CALL libusb_detach_kernel_driver(libusb_device_handle *dev, int interface)
{
    (void)dev; (void)interface;
    return LIBUSB_ERROR_NOT_SUPPORTED;
}
#endif



int LIBUSB_CALL libusb_get_device_speed(libusb_device *dev)
{
    if (dev == NULL) {
        return LIBUSB_SPEED_UNKNOWN;
    }

    /*
     * libusb-0.1 does not expose explicit speed information. Heuristics:
     * - if bMaxPacketSize0 == 8 -> low speed
     * - if bcdUSB >= 0x0300 -> super speed
     * - if bcdUSB >= 0x0200 -> high speed
     * - if bcdUSB >= 0x0110 -> full speed
     */
    uint16_t bcd = dev->real->descriptor.bcdUSB;
    if (dev->real->descriptor.bMaxPacketSize0 == 8) {
        return LIBUSB_SPEED_LOW;
    }
    if (bcd >= 0x0300) {
        return LIBUSB_SPEED_SUPER;
    }
    if (bcd >= 0x0200) {
        return LIBUSB_SPEED_HIGH;
    }
    if (bcd >= 0x0110) {
        return LIBUSB_SPEED_FULL;
    }
    return LIBUSB_SPEED_UNKNOWN;
}

int LIBUSB_CALL libusb_init(libusb_context **ctx)
{
    usb_init();
    usb_find_busses();
    return LIBUSB_SUCCESS;
}

libusb_device_handle * LIBUSB_CALL libusb_open_device_with_vid_pid(
    libusb_context *ctx, uint16_t vendor_id, uint16_t product_id)
{
    struct usb_bus *bus;
    struct usb_device *dev;

    usb_find_devices();
    for (bus = usb_get_busses(); bus; bus = bus->next) {
        for (dev = bus->devices; dev; dev = dev->next) {
            if (    (dev->descriptor.idVendor == vendor_id)
                &&  (dev->descriptor.idProduct == product_id)) {

                usb_dev_handle *real = usb_open(dev);
                if (real == NULL) { return NULL; }

                libusb_device_handle *h = (libusb_device_handle *)vsf_usbh_malloc(sizeof(*h));
                if (h == NULL) { usb_close(real); return NULL; }
                h->real = real;
                h->dev.real = dev;
                h->dev.owner = h;
                return h;
            }
        }
    }
    return NULL;
}

// Simulate libusb 1.0 libusb_reset_device semantics:
// reset the device and keep the wrapper valid by closing and reopening the real handle.
int LIBUSB_CALL libusb_reset_device(libusb_device_handle *dev_handle)
{
    uint16_t vid = dev_handle->dev.real->descriptor.idVendor;
    uint16_t pid = dev_handle->dev.real->descriptor.idProduct;

    usb_reset(dev_handle->real);
    usb_close(dev_handle->real);
    dev_handle->real = NULL;

    for (int retry = 0; retry < 10; retry++) {
        __vsf_arch_irq_sleep(200);
        libusb_device_handle *new_handle = libusb_open_device_with_vid_pid(NULL, vid, pid);
        if (new_handle != NULL) {
            dev_handle->real = new_handle->real;
            dev_handle->dev.real = new_handle->dev.real;
            vsf_usbh_free(new_handle);
            return LIBUSB_SUCCESS;
        }
    }
    return LIBUSB_ERROR_NOT_FOUND;
}

void LIBUSB_CALL libusb_close(libusb_device_handle *dev_handle)
{
    if (dev_handle != NULL) {
        usb_close(dev_handle->real);
        vsf_usbh_free(dev_handle);
    }
}

libusb_device * LIBUSB_CALL libusb_get_device(libusb_device_handle *dev_handle)
{
    return &dev_handle->dev;
}

int LIBUSB_CALL libusb_claim_interface(libusb_device_handle *dev_handle, int interface)
{
    return usb_claim_interface(dev_handle->real, interface);
}

int LIBUSB_CALL libusb_control_transfer(libusb_device_handle *dev_handle,
    uint8_t bmRequestType, uint8_t bRequest, uint16_t wValue,
    uint16_t wIndex, unsigned char *data, uint16_t wLength, unsigned int timeout)
{
    return usb_control_msg(dev_handle->real, bmRequestType, bRequest,
            wValue, wIndex, (char *)data, wLength, timeout);
}

int LIBUSB_CALL libusb_set_configuration(libusb_device_handle *dev_handle, int configuration)
{
    return usb_set_configuration(dev_handle->real, configuration);
}

int LIBUSB_CALL libusb_open(libusb_device *dev, libusb_device_handle **dev_handle)
{
    VSF_USB_ASSERT(dev_handle != NULL);
    usb_dev_handle *real = usb_open(dev->real);
    if (real == NULL) {
        *dev_handle = NULL;
        return LIBUSB_ERROR_NO_DEVICE;
    }
    libusb_device_handle *h = (libusb_device_handle *)vsf_usbh_malloc(sizeof(*h));
    if (h == NULL) {
        usb_close(real);
        *dev_handle = NULL;
        return LIBUSB_ERROR_NO_MEM;
    }
    h->real = real;
    h->dev.real = dev->real;
    h->dev.owner = h;
    *dev_handle = h;
    return LIBUSB_SUCCESS;
}

int LIBUSB_CALL libusb_get_device_descriptor(libusb_device *dev, struct libusb_device_descriptor *desc)
{
    *desc = *(struct libusb_device_descriptor *)&dev->real->descriptor;
    return 0;
}

// Helper function to parse config descriptor from raw binary data (GET_DESCRIPTOR response)
// This enables multi-configuration device support by directly querying USB descriptors
// instead of relying on libusb 0.1's dev->config pointer (which only provides first config)
static int __libusb_parse_config_descriptor(unsigned char *raw_data, int raw_len,
    struct usb_config_descriptor **out_config)
{
    if ((raw_data == NULL) || (raw_len < 9)) {
        return LIBUSB_ERROR_INVALID_PARAM;
    }

    struct usb_config_descriptor *dst = (struct usb_config_descriptor *)vsf_usbh_malloc(sizeof(*dst));
    if (dst == NULL) { return LIBUSB_ERROR_NO_MEM; }
    memset(dst, 0, sizeof(*dst));

    // Parse config descriptor header (9 bytes)
    struct usb_config_descriptor *cfg_hdr = (struct usb_config_descriptor *)raw_data;
    dst->bLength = cfg_hdr->bLength;
    dst->bDescriptorType = cfg_hdr->bDescriptorType;
    dst->wTotalLength = cfg_hdr->wTotalLength;
    dst->bNumInterfaces = cfg_hdr->bNumInterfaces;
    dst->bConfigurationValue = cfg_hdr->bConfigurationValue;
    dst->iConfiguration = cfg_hdr->iConfiguration;
    dst->bmAttributes = cfg_hdr->bmAttributes;
    dst->MaxPower = cfg_hdr->MaxPower;

    if (dst->bNumInterfaces > 0) {
        dst->interface = (struct usb_interface *)vsf_usbh_malloc(sizeof(struct usb_interface) * dst->bNumInterfaces);
        if (dst->interface == NULL) { vsf_usbh_free(dst); return LIBUSB_ERROR_NO_MEM; }
        memset(dst->interface, 0, sizeof(struct usb_interface) * dst->bNumInterfaces);

        // Simple parsing: allocate single altsetting per interface from raw data
        // This is a simplified parser - a full implementation would parse all altsettings
        for (int i = 0; i < dst->bNumInterfaces; i++) {
            dst->interface[i].num_altsetting = 1;
            dst->interface[i].altsetting = (struct usb_interface_descriptor *)vsf_usbh_malloc(
                sizeof(struct usb_interface_descriptor));
            if (dst->interface[i].altsetting == NULL) {
                // Free previously allocated
                for (int j = 0; j < i; j++) {
                    if (dst->interface[j].altsetting) {
                        for (int k = 0; k < dst->interface[j].num_altsetting; k++) {
                            if (dst->interface[j].altsetting[k].endpoint) {
                                vsf_usbh_free(dst->interface[j].altsetting[k].endpoint);
                            }
                        }
                        vsf_usbh_free(dst->interface[j].altsetting);
                    }
                }
                vsf_usbh_free(dst->interface);
                vsf_usbh_free(dst);
                return LIBUSB_ERROR_NO_MEM;
            }
            memset(dst->interface[i].altsetting, 0, sizeof(struct usb_interface_descriptor));
        }
    }

    *out_config = dst;
    return LIBUSB_SUCCESS;
}

int LIBUSB_CALL libusb_get_config_descriptor_by_value(libusb_device *dev,
    uint8_t bConfigurationValue, struct libusb_config_descriptor **config)
{
    if ((dev == NULL) || (config == NULL)) {
        return LIBUSB_ERROR_INVALID_PARAM;
    }

    usb_dev_handle *handle = dev->owner->real;
    struct usb_device *udev = dev->real;
    if ((handle == NULL) || (udev == NULL)) {
        return LIBUSB_ERROR_NO_DEVICE;
    }
    uint8_t num_configs = udev->descriptor.bNumConfigurations;

    // USB GET_DESCRIPTOR uses 0-based index, not bConfigurationValue.
    // Iterate all configs by index and match bConfigurationValue (at offset 5).
    for (uint8_t idx = 0; idx < num_configs; idx++) {
        // Step 1: Read config descriptor header (9 bytes)
        unsigned char desc_header[9];
        int ret = usb_control_msg(handle,
                USB_ENDPOINT_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
                USB_REQ_GET_DESCRIPTOR,
                (USB_DT_CONFIG << 8) | idx,
                0, (char *)desc_header, 9, 1000);

        if (ret < 9) {
            continue;
        }

        // Check bConfigurationValue at offset 5
        if (desc_header[5] != bConfigurationValue) {
            continue;
        }

        // Extract wTotalLength (bytes 2-3, little-endian)
        uint16_t wTotalLength = desc_header[2] | (desc_header[3] << 8);
        if (wTotalLength < 9) {
            return LIBUSB_ERROR_INVALID_PARAM;
        }

        // Step 2: Allocate buffer for complete descriptor
        unsigned char *desc_buffer = (unsigned char *)vsf_usbh_malloc(wTotalLength);
        if (desc_buffer == NULL) {
            return LIBUSB_ERROR_NO_MEM;
        }

        // Step 3: Read complete descriptor with actual length
        ret = usb_control_msg(handle,
                USB_ENDPOINT_IN | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
                USB_REQ_GET_DESCRIPTOR,
                (USB_DT_CONFIG << 8) | idx,
                0,
                (char *)desc_buffer, wTotalLength, 1000);

        if (ret < 9) {
            vsf_usbh_free(desc_buffer);
            return LIBUSB_ERROR_IO;
        }

        // Parse descriptor and create config structure
        int parse_ret = __libusb_parse_config_descriptor(desc_buffer, ret, (struct usb_config_descriptor **)config);
        vsf_usbh_free(desc_buffer);
        return parse_ret;
    }

    return LIBUSB_ERROR_NOT_FOUND;
}

void LIBUSB_CALL libusb_free_config_descriptor(
    struct libusb_config_descriptor *config)
{
    if (config == NULL) { return; }
    struct usb_config_descriptor *cfg = (struct usb_config_descriptor *)config;
    if (cfg->interface) {
        for (int i = 0; i < cfg->bNumInterfaces; i++) {
            struct usb_interface *iface = &cfg->interface[i];
            if (iface->altsetting) {
                for (int j = 0; j < iface->num_altsetting; j++) {
                    struct usb_interface_descriptor *alt = &iface->altsetting[j];
                    if (alt->endpoint) {
                        for (int k = 0; k < alt->bNumEndpoints; k++) {
                            if (alt->endpoint[k].extra) {
                                vsf_usbh_free(alt->endpoint[k].extra);
                            }
                        }
                        vsf_usbh_free(alt->endpoint);
                    }
                    if (alt->extra) {
                        vsf_usbh_free(alt->extra);
                    }
                }
                vsf_usbh_free(iface->altsetting);
            }
        }
        vsf_usbh_free(cfg->interface);
    }
    if (cfg->extra) {
        vsf_usbh_free(cfg->extra);
    }
    vsf_usbh_free(cfg);
}

int LIBUSB_CALL libusb_set_interface_alt_setting(libusb_device_handle *dev, int interface, int altsetting)
{
    int ret = usb_control_msg(dev->real, USB_RECIP_INTERFACE | USB_DIR_OUT,
            USB_REQ_SET_INTERFACE, altsetting, interface, NULL, 0, 1000);
    return (ret >= 0) ? LIBUSB_SUCCESS : LIBUSB_ERROR_OTHER;
}

int LIBUSB_CALL libusb_bulk_transfer(libusb_device_handle *dev_handle,
    unsigned char endpoint, unsigned char *data, int length,
    int *actual_length, unsigned int timeout)
{
    int result;
    if (endpoint & 0x80) {
        result = usb_bulk_read(dev_handle->real, endpoint, (char *)data, length, timeout);
    } else {
        result = usb_bulk_write(dev_handle->real, endpoint, (char *)data, length, timeout);
    }
    if (actual_length != NULL) {
        *actual_length = result;
    }
    return result;
}

int LIBUSB_CALL libusb_interrupt_transfer(libusb_device_handle *dev_handle,
    unsigned char endpoint, unsigned char *data, int length,
    int *actual_length, unsigned int timeout)
{
    int result;
    if (endpoint & 0x80) {
        result = usb_interrupt_read(dev_handle->real, endpoint, (char *)data, length, timeout);
    } else {
        result = usb_interrupt_write(dev_handle->real, endpoint, (char *)data, length, timeout);
    }
    if (actual_length != NULL) {
        *actual_length = result;
    }
    return result;
}

void __libusb_irq_start(vsf_arch_irq_thread_t *irq_thread)
{
    __vsf_arch_irq_start(irq_thread);
}

void __libusb_irq_end(vsf_arch_irq_thread_t *irq_thread)
{
    __vsf_arch_irq_end(irq_thread, false);
}

#if defined(__WIN__) && VSF_LIBUSB_CFG_INSTALL_DRIVER == ENABLED
#   define VSF_LIBUSB_DRIVER_TYPE       WDI_LIBUSB0
#   define VSF_LIBUSB_DRIVER_NAME       "libusb0"
#endif

#else       // LIBUSB_API_VERSION defined, libusb 1.0

void __libusb_irq_start(vsf_arch_irq_thread_t *irq_thread)
{
}

void __libusb_irq_end(vsf_arch_irq_thread_t *irq_thread)
{
}

#if defined(__WIN__) && VSF_LIBUSB_CFG_INSTALL_DRIVER == ENABLED
#   define VSF_LIBUSB_DRIVER_TYPE       WDI_WINUSB
#   define VSF_LIBUSB_DRIVER_NAME       "WinUSB"
#endif

// Ensure LIBUSB_SPEED_SUPER_PLUS is available for older libusb 1.0 versions
#ifndef LIBUSB_SPEED_SUPER_PLUS
#   define LIBUSB_SPEED_SUPER_PLUS      (LIBUSB_SPEED_SUPER + 1)
#endif

#endif

/*============================ MACROS ========================================*/

// TODO: remove to user configuration
//#define VSF_LIBUSB_HCD_CFG_TRACE_URB_EN             ENABLED
//#define VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN             ENABLED

#define VSF_EVT_LIBUSB_HCD_BASE                     ((VSF_EVT_USER + 0x100) & ~0xFF)

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_LIBUSB_HCD_DEF_DEV(__N, __BIT)                                      \
            {                                                                   \
                .vid = VSF_LIBUSB_HCD_DEV##__N##_VID,                           \
                .pid = VSF_LIBUSB_HCD_DEV##__N##_PID,                           \
                .addr = -1,                                                     \
            },

/*============================ TYPES =========================================*/

typedef struct vk_libusb_hcd_dev_t {
    uint16_t vid, pid;
    struct {
        libusb_device_handle *handle;
        libusb_device *dev;
    } libusb;
    vk_usbh_dev_t *dev;

    enum usb_device_speed_t speed;
    enum {
        VSF_LIBUSB_HCD_DEV_STATE_DETACHED,
        VSF_LIBUSB_HCD_DEV_STATE_DETACHING,
        VSF_LIBUSB_HCD_DEV_STATE_ATTACHED,
    } state;

    int8_t addr;
    union {
        uint8_t value;
        struct {
            uint8_t is_resetting    : 1;
            uint8_t is_attaching    : 1;
            uint8_t is_detaching    : 1;
            uint8_t is_detached     : 1;
        };
    } evt_mask;

    vsf_arch_irq_thread_t irq_thread;
    vsf_arch_irq_request_t irq_request;
    vsf_dlist_t urb_pending_list;
} vk_libusb_hcd_dev_t;

typedef struct vk_libusb_hcd_t {
    libusb_context *ctx;

    vk_libusb_hcd_dev_t devs[VSF_LIBUSB_HCD_CFG_DEV_NUM];
    vk_usbh_hcd_t *hcd;
    uint32_t new_mask;
    uint8_t cur_dev_idx;
    bool is_hotplug_supported;

    vsf_eda_t *init_eda;
    vsf_arch_irq_thread_t init_thread;
    vsf_teda_t teda;
    vsf_sem_t sem;
    vsf_dlist_t urb_list;
} vk_libusb_hcd_t;

typedef struct vk_libusb_hcd_urb_t {
    vsf_dlist_node_t urb_node;
    vsf_dlist_node_t urb_pending_node;

    enum {
        VSF_LIBUSB_HCD_URB_STATE_IDLE,
        VSF_LIBUSB_HCD_URB_STATE_QUEUED,
        VSF_LIBUSB_HCD_URB_STATE_SUBMITTING,
        VSF_LIBUSB_HCD_URB_STATE_WAIT_TO_FREE,
        VSF_LIBUSB_HCD_URB_STATE_TO_FREE,
    } state;

    bool is_irq_enabled;
    bool is_msg_processed;

    vsf_arch_irq_thread_t irq_thread;
    vsf_arch_irq_request_t irq_request;
} vk_libusb_hcd_urb_t;

typedef enum vk_libusb_hcd_evt_t {
    VSF_EVT_LIBUSB_HCD_ATTACH           = VSF_EVT_LIBUSB_HCD_BASE + 0x100,
    VSF_EVT_LIBUSB_HCD_DETACH           = VSF_EVT_LIBUSB_HCD_BASE + 0x200,
    VSF_EVT_LIBUSB_HCD_READY            = VSF_EVT_LIBUSB_HCD_BASE + 0x300,
} vk_libusb_hcd_evt_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __vk_libusb_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_libusb_hcd_fini(vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_libusb_hcd_suspend(vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_libusb_hcd_resume(vk_usbh_hcd_t *hcd);
static uint_fast16_t __vk_libusb_hcd_get_frame_number(vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_libusb_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);
static void __vk_libusb_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);
static vk_usbh_hcd_urb_t * __vk_libusb_hcd_alloc_urb(vk_usbh_hcd_t *hcd);
static void __vk_libusb_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb);
static vsf_err_t __vk_libusb_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb);
static vsf_err_t __vk_libusb_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb);
static vsf_err_t __vk_libusb_hcd_reset_dev(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);
static bool __vk_libusb_hcd_is_dev_reset(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);

static void __vk_libusb_hcd_dev_thread(void *arg);

/*============================ GLOBAL VARIABLES ==============================*/

const vk_usbh_hcd_drv_t vk_libusb_hcd_drv = {
    .init_evthandler    = __vk_libusb_hcd_init_evthandler,
    .fini               = __vk_libusb_hcd_fini,
    .suspend            = __vk_libusb_hcd_suspend,
    .resume             = __vk_libusb_hcd_resume,
    .get_frame_number   = __vk_libusb_hcd_get_frame_number,
    .alloc_device       = __vk_libusb_hcd_alloc_device,
    .free_device        = __vk_libusb_hcd_free_device,
    .alloc_urb          = __vk_libusb_hcd_alloc_urb,
    .free_urb           = __vk_libusb_hcd_free_urb,
    .submit_urb         = __vk_libusb_hcd_submit_urb,
    .relink_urb         = __vk_libusb_hcd_relink_urb,
    .reset_dev          = __vk_libusb_hcd_reset_dev,
    .is_dev_reset       = __vk_libusb_hcd_is_dev_reset,
};

/*============================ LOCAL VARIABLES ===============================*/

static vk_libusb_hcd_t __vk_libusb_hcd = {
    .devs = {
        VSF_MREPEAT(VSF_LIBUSB_HCD_CFG_DEV_NUM, VSF_LIBUSB_HCD_DEF_DEV, NULL)
    },
};

/*============================ IMPLEMENTATION ================================*/

#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
static void __vk_libusb_hcd_trace_urb(vk_usbh_hcd_urb_t *urb, char *msg)
{
    vk_usbh_pipe_t pipe = urb->pipe;
    vsf_trace_info("libusb_urb EP%d_%s(%08X): %s\r\n", pipe.endpoint,
        pipe.dir_in1out0 ? "IN" : "OUT", urb, msg);
}
#endif

#if VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN == ENABLED
static void __vk_libusb_hcd_trace_dev_irq(vk_libusb_hcd_dev_t *libusb_dev, char *msg)
{
    vsf_trace_info("libusb_dev_irq(%08X): %s\r\n", &libusb_dev->irq_thread, msg);
}

static void __vk_libusb_hcd_trace_hcd_irq(char *msg)
{
    vsf_trace_info("libusb_hcd_irq(%08X): %s\r\n", &__vk_libusb_hcd.init_thread, msg);
}

static void __vk_libusb_hcd_trace_urb_irq(vk_usbh_hcd_urb_t *urb, char *msg)
{
    vk_usbh_pipe_t pipe = urb->pipe;
    vsf_trace_info("libusb_urb EP%d_%s(%08X): irq %s\r\n", pipe.endpoint,
        pipe.dir_in1out0 ? "IN" : "OUT", urb, msg);
}
#endif

#if defined(__WIN__) && VSF_LIBUSB_CFG_INSTALL_DRIVER == ENABLED
static bool __vk_libusb_ensure_driver(uint_fast16_t vid, uint_fast16_t pid, bool force)
{
    struct wdi_options_create_list cl_options = {
        .list_all           = TRUE,
        .list_hubs          = TRUE,
        .trim_whitespaces   = TRUE,
    };
    struct wdi_options_prepare_driver pd_options = {
        .driver_type        = VSF_LIBUSB_DRIVER_TYPE,
    };
    struct wdi_device_info *device, *list;
    int r = WDI_ERROR_OTHER;

    wdi_set_log_level(3);
    r = wdi_create_list(&list, &cl_options);
    if (r != WDI_SUCCESS) {
        return false;
    }

    for (device = list; device != NULL; device = device->next) {
        if (    (device->vid == vid) && (device->pid == pid) && !device->is_composite
            &&  (   force ||
                    strcmp(device->driver, VSF_LIBUSB_DRIVER_NAME)
                )) {
#if VSF_LIBUSB_CFG_INSTALL_EMBEDDED_DRIVER != ENABLED
            if (wdi_prepare_driver(device, "usb_driver", "libusb_device.inf", &pd_options) == WDI_SUCCESS)
#endif
            {
                wdi_install_driver(device, "usb_driver", "libusb_device.inf", NULL);
            }
            break;
        }
    }
    wdi_destroy_list(list);
    return true;
}
#endif

static void __vk_libusb_hcd_on_left(vk_libusb_hcd_dev_t *libusb_dev)
{
    libusb_dev->evt_mask.is_detaching = true;
    __vsf_arch_irq_request_send(&libusb_dev->irq_request);
}

static void __vk_libusb_hcd_on_arrived(vk_libusb_hcd_dev_t *libusb_dev)
{
    libusb_dev->evt_mask.is_attaching = true;
    __vsf_arch_irq_request_send(&libusb_dev->irq_request);
}

static int LIBUSB_CALL __vk_libusb_hcd_hotplug_cb(libusb_context *ctx, libusb_device *device,
    libusb_hotplug_event event, void *user_data)
{
    struct libusb_device_descriptor desc_device;
    vk_libusb_hcd_dev_t *libusb_dev = NULL;

    if (LIBUSB_SUCCESS == libusb_get_device_descriptor(device, &desc_device)) {
        for (int i = 0; i < dimof(__vk_libusb_hcd.devs); i++) {
            if (    (__vk_libusb_hcd.devs[i].vid == desc_device.idVendor)
                &&  (__vk_libusb_hcd.devs[i].pid == desc_device.idProduct)) {
                libusb_dev = &__vk_libusb_hcd.devs[i];
                break;
            }
        }

        if (libusb_dev != NULL) {
            switch (event) {
            case LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED:
                if (NULL == libusb_dev->libusb.handle) {
                    libusb_dev->libusb.dev = device;
                    __vk_libusb_hcd_on_arrived(libusb_dev);
                }
                break;
            case LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT:
                if (libusb_dev->libusb.handle != NULL) {
                    __vk_libusb_hcd_on_left(libusb_dev);
                }
                break;
            }
        }
    }
    return 0;
}

// return 0 on success, < 0 otherwise
static int __vk_libusb_hcd_init(void)
{
    vk_libusb_hcd_param_t *param = __vk_libusb_hcd.hcd->param;
    vk_libusb_hcd_dev_t *libusb_dev;
    int err;

    err = libusb_init(&__vk_libusb_hcd.ctx);
    if (err < 0) {
        vsf_trace_error("fail to init libusb, errcode is %d\r\n", err);
        return err;
    }

    __vk_libusb_hcd.is_hotplug_supported = libusb_has_capability(LIBUSB_CAP_HAS_HOTPLUG);

    for (int i = 0; i < dimof(__vk_libusb_hcd.devs); i++) {
        libusb_dev = &__vk_libusb_hcd.devs[i];
        libusb_dev->state = VSF_LIBUSB_HCD_DEV_STATE_DETACHED;
        libusb_dev->evt_mask.value = 0;
        libusb_dev->libusb.handle = NULL;
        libusb_dev->addr = -1;

        __vsf_arch_irq_request_init(&libusb_dev->irq_request);
#if VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN == ENABLED
        __vk_libusb_hcd_trace_dev_irq(libusb_dev, "init");
#endif
        __vsf_arch_irq_init(&libusb_dev->irq_thread, "libusb_hcd_dev", __vk_libusb_hcd_dev_thread, param->priority);

        if (__vk_libusb_hcd.is_hotplug_supported) {
            libusb_hotplug_register_callback(__vk_libusb_hcd.ctx,
                LIBUSB_HOTPLUG_EVENT_DEVICE_ARRIVED | LIBUSB_HOTPLUG_EVENT_DEVICE_LEFT,
                LIBUSB_HOTPLUG_ENUMERATE, libusb_dev->vid, libusb_dev->pid, LIBUSB_HOTPLUG_MATCH_ANY,
                __vk_libusb_hcd_hotplug_cb, NULL, NULL);
        }
    }
    return 0;
}

// TODO: call libusb_claim_interface for non-control transfer
static int __vk_libusb_hcd_submit_urb_do(vk_usbh_hcd_urb_t *urb)
{
    vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
    vk_libusb_hcd_dev_t *libusb_dev = dev->dev_priv;
    vk_usbh_pipe_t pipe = urb->pipe;

    if (NULL == libusb_dev->libusb.handle) {
        return LIBUSB_ERROR_NO_DEVICE;
    }

    switch (pipe.type) {
    case USB_ENDPOINT_XFER_CONTROL:
        if (pipe.endpoint != 0) {
            return LIBUSB_ERROR_INVALID_PARAM;
        } else {
            struct usb_ctrlrequest_t *setup = &urb->setup_packet;

            if (    ((USB_RECIP_DEVICE | USB_DIR_OUT) == setup->bRequestType)
                &&  (USB_REQ_SET_CONFIGURATION == setup->bRequest)) {
                return libusb_set_configuration(libusb_dev->libusb.handle, setup->wValue);
            } else if ( ((USB_RECIP_INTERFACE | USB_DIR_OUT) == setup->bRequestType)
                    &&  (USB_REQ_SET_INTERFACE == setup->bRequest)) {
                return libusb_set_interface_alt_setting(libusb_dev->libusb.handle, setup->wIndex, setup->wValue);
            } else {
                return libusb_control_transfer(libusb_dev->libusb.handle, setup->bRequestType,
                        setup->bRequest, setup->wValue, setup->wIndex, urb->buffer,
                        setup->wLength, urb->timeout);
            }
        }
    case USB_ENDPOINT_XFER_ISOC:
        // TODO: add support to iso transfer
        return LIBUSB_ERROR_NOT_SUPPORTED;
    case USB_ENDPOINT_XFER_BULK: {
            int actual_length;
            int err = libusb_bulk_transfer(libusb_dev->libusb.handle,
                        (pipe.dir_in1out0 ? 0x80 : 0x00) | pipe.endpoint,
                        urb->buffer, urb->transfer_length, &actual_length, urb->timeout);
            if (err < 0) {
                return err;
            } else {
                return actual_length;
            }
        }
    case USB_ENDPOINT_XFER_INT: {
            int actual_length;
            int err = libusb_interrupt_transfer(libusb_dev->libusb.handle,
                        (pipe.dir_in1out0 ? 0x80 : 0x00) | pipe.endpoint,
                        urb->buffer, urb->transfer_length, &actual_length, urb->timeout);
            if (err < 0) {
                return err;
            } else {
                return actual_length;
            }
        }
        break;
    }
    return LIBUSB_ERROR_INVALID_PARAM;
}

static void __vk_libusb_hcd_dev_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    vk_libusb_hcd_dev_t *libusb_dev = vsf_container_of(irq_thread, vk_libusb_hcd_dev_t, irq_thread);
    vsf_arch_irq_request_t *irq_request = &libusb_dev->irq_request;
    int idx = libusb_dev - &__vk_libusb_hcd.devs[0];

    __vsf_arch_irq_set_background(irq_thread);
    while (1) {
        __vsf_arch_irq_request_pend(irq_request);

        if (libusb_dev->evt_mask.is_attaching) {
            libusb_dev->evt_mask.is_attaching = false;

            __libusb_irq_start(irq_thread);
            if (LIBUSB_SUCCESS != libusb_open(libusb_dev->libusb.dev, &libusb_dev->libusb.handle)) {
                // failed to open, ignore device
                __libusb_irq_end(irq_thread);
                continue;
            }
            libusb_device *device = libusb_get_device(libusb_dev->libusb.handle);
            switch (libusb_get_device_speed(device)) {
            case LIBUSB_SPEED_UNKNOWN:
                libusb_dev->speed = USB_SPEED_UNKNOWN;
                break;
            case LIBUSB_SPEED_LOW:
                libusb_dev->speed = USB_SPEED_LOW;
                break;
            case LIBUSB_SPEED_FULL:
                libusb_dev->speed = USB_SPEED_FULL;
                break;
            case LIBUSB_SPEED_HIGH:
                libusb_dev->speed = USB_SPEED_HIGH;
                break;
            case LIBUSB_SPEED_SUPER_PLUS:
            case LIBUSB_SPEED_SUPER:
                libusb_dev->speed = USB_SPEED_SUPER;
                break;
            }
            __libusb_irq_end(irq_thread);

            __vsf_arch_irq_start(irq_thread);
                vsf_eda_post_evt(&__vk_libusb_hcd.teda.use_as__vsf_eda_t, VSF_EVT_LIBUSB_HCD_ATTACH | idx);
            __vsf_arch_irq_end(irq_thread, false);
        }
        if (libusb_dev->evt_mask.is_detaching) {
            __vsf_arch_irq_start(irq_thread);
                vsf_eda_post_evt(&__vk_libusb_hcd.teda.use_as__vsf_eda_t, VSF_EVT_LIBUSB_HCD_DETACH | idx);
            __vsf_arch_irq_end(irq_thread, false);
        }
        if (libusb_dev->evt_mask.is_detached) {
            if (libusb_dev->libusb.handle != NULL) {
                __libusb_irq_start(irq_thread);
                libusb_close(libusb_dev->libusb.handle);
                __libusb_irq_end(irq_thread);
                libusb_dev->libusb.handle = NULL;
            }
            libusb_dev->evt_mask.is_detached = false;
        }
        if (libusb_dev->evt_mask.is_resetting) {
            __libusb_irq_start(irq_thread);
            libusb_reset_device(libusb_dev->libusb.handle);
            __libusb_irq_end(irq_thread);
            libusb_dev->evt_mask.is_resetting = false;
        }
    }
}

static void __vk_libusb_hcd_urb_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    vk_libusb_hcd_urb_t *libusb_urb = vsf_container_of(irq_thread, vk_libusb_hcd_urb_t, irq_thread);
    vk_usbh_hcd_urb_t *urb = vsf_container_of(libusb_urb, vk_usbh_hcd_urb_t, priv);
    vsf_arch_irq_request_t *irq_request = &libusb_urb->irq_request;
    bool is_to_free;
    int actual_length;

    __vsf_arch_irq_set_background(irq_thread);
    while (1) {
        __vsf_arch_irq_request_pend(irq_request);

        while (!libusb_urb->is_msg_processed) {
            __vsf_arch_irq_sleep(1);
        }

        is_to_free = VSF_LIBUSB_HCD_URB_STATE_TO_FREE == libusb_urb->state;
        if (!is_to_free) {
            vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
            vk_libusb_hcd_dev_t *libusb_dev = dev->dev_priv;
            struct libusb_config_descriptor *config_desc = NULL;

            // To set configuration, first step is to detach kernel driver.
            // Then set configuration, and claim interfaces
            if (USB_ENDPOINT_XFER_CONTROL == urb->pipe.type) {
                struct usb_ctrlrequest_t *setup = &urb->setup_packet;

                if (    ((USB_RECIP_DEVICE | USB_DIR_OUT) == setup->bRequestType)
                    &&  (USB_REQ_SET_CONFIGURATION == setup->bRequest)) {
                    __libusb_irq_start(irq_thread);
                    if (LIBUSB_SUCCESS == libusb_get_config_descriptor_by_value(
                                libusb_get_device(libusb_dev->libusb.handle),
                                setup->wValue, &config_desc)) {
                        __libusb_irq_end(irq_thread);
                        for (uint8_t i = 0; i < config_desc->bNumInterfaces; i++) {
                            if (libusb_kernel_driver_active(libusb_dev->libusb.handle, i)) {
                                libusb_detach_kernel_driver(libusb_dev->libusb.handle, i);
                            }
                        }
                    } else {
                        __libusb_irq_end(irq_thread);
                        VSF_LINUX_ASSERT(false);
                    }
                }
            }

#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
            __vsf_arch_irq_start(irq_thread);
                __vk_libusb_hcd_trace_urb(urb, "submitting");
            __vsf_arch_irq_end(irq_thread, false);
#endif
            actual_length = __vk_libusb_hcd_submit_urb_do(urb);
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
            __vsf_arch_irq_start(irq_thread);
                __vk_libusb_hcd_trace_urb(urb, "done");
            __vsf_arch_irq_end(irq_thread, false);
#endif
            if (actual_length < 0) {
                urb->status = actual_length;
                if (config_desc != NULL) {
                    __libusb_irq_start(irq_thread);
                    libusb_free_config_descriptor(config_desc);
                    __libusb_irq_end(irq_thread);
                }
            } else {
                urb->status = URB_OK;
                urb->actual_length = actual_length;

                if (USB_ENDPOINT_XFER_CONTROL == urb->pipe.type) {
                    struct usb_ctrlrequest_t *setup = &urb->setup_packet;

                    // set configuration is handled here
                    if (    ((USB_RECIP_DEVICE | USB_DIR_OUT) == setup->bRequestType)
                        &&  (USB_REQ_SET_CONFIGURATION == setup->bRequest)) {

                        VSF_LINUX_ASSERT(config_desc != NULL);
                        for (uint8_t i = 0; i < config_desc->bNumInterfaces; i++) {
                            libusb_claim_interface(libusb_dev->libusb.handle, i);
                        }

                        __libusb_irq_start(irq_thread);
                        libusb_free_config_descriptor(config_desc);
                        __libusb_irq_end(irq_thread);
                    }
                }
            }

#if VSF_LIBUSB_HCD_CFG_REMOVE_ON_ERROR == ENABLED
#   ifdef LIBUSB_API_VERSION
            if ((urb->status == LIBUSB_ERROR_IO) || (urb->status == LIBUSB_ERROR_NO_DEVICE)) {
#   else
            /* libusb-win32 0.1 backend: the wrapper above returns raw 0.1
             * negative codes.  -116 (-ETIMEDOUT) just means an idle endpoint
             * on a HEALTHY device and must NOT detach; -1/-4/-5 mean the
             * device is actually gone. */
            if ((urb->status == -1) || (urb->status == -4) || (urb->status == -5)) {
#   endif
                // device removed
#   if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
                __vsf_arch_irq_start(irq_thread);
                    __vk_libusb_hcd_trace_urb(urb, "device removed, to free");
                __vsf_arch_irq_end(irq_thread, false);
#   endif
                if (libusb_urb->state != VSF_LIBUSB_HCD_URB_STATE_TO_FREE) {
                    libusb_urb->state = VSF_LIBUSB_HCD_URB_STATE_WAIT_TO_FREE;
                }
                __vk_libusb_hcd_on_left(libusb_dev);
            }
#endif
        }

        __vsf_arch_irq_start(irq_thread);
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
            __vk_libusb_hcd_trace_urb(urb, "post msg in irq");
#endif
            if (is_to_free) {
                libusb_urb->is_irq_enabled = false;
#if VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN == ENABLED
                __vk_libusb_hcd_trace_urb_irq(urb, "fini");
#endif
                __vsf_arch_irq_request_fini(irq_request);
                __vsf_arch_irq_fini(irq_thread);
            }
            libusb_urb->is_msg_processed = false;
            vsf_eda_post_msg(&__vk_libusb_hcd.teda.use_as__vsf_eda_t, urb);
        __vsf_arch_irq_end(irq_thread, is_to_free);

        if (is_to_free) {
            return;
        }
    }
}

static void __vk_libusb_hcd_init_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;

    __vsf_arch_irq_set_background(irq_thread);
        if (__vk_libusb_hcd_init() < 0) {
            VSF_USB_ASSERT(false);
        }
    __vsf_arch_irq_start(irq_thread);
        vsf_eda_post_evt(__vk_libusb_hcd.init_eda, VSF_EVT_LIBUSB_HCD_READY);
    __vsf_arch_irq_end(irq_thread, false);

    while (!__vk_libusb_hcd.is_hotplug_supported) {
        vk_libusb_hcd_dev_t *libusb_dev = &__vk_libusb_hcd.devs[0];
        for (int i = 0; i < dimof(__vk_libusb_hcd.devs); i++, libusb_dev++) {
            if ((NULL == libusb_dev->libusb.handle) && (0 == libusb_dev->evt_mask.value)) {
#if defined(__WIN__) && VSF_LIBUSB_CFG_INSTALL_DRIVER == ENABLED
                __vk_libusb_ensure_driver(libusb_dev->vid, libusb_dev->pid, false);
#endif
                __libusb_irq_start(irq_thread);
                libusb_dev->libusb.handle = libusb_open_device_with_vid_pid(
                    __vk_libusb_hcd.ctx, libusb_dev->vid, libusb_dev->pid);
                __libusb_irq_end(irq_thread);
                if (libusb_dev->libusb.handle != NULL) {
                    // Reset device to clear stale state (e.g. from a previous session),
                    // simulating the port reset a real HCD would perform on device detection.
                    __libusb_irq_start(irq_thread);
                    libusb_reset_device(libusb_dev->libusb.handle);
                    __libusb_irq_end(irq_thread);
                    libusb_dev->libusb.dev = libusb_get_device(libusb_dev->libusb.handle);
                    __vk_libusb_hcd_on_arrived(libusb_dev);
                }
            }
        }
        __vsf_arch_irq_sleep(100);
    }
#ifdef LIBUSB_API_VERSION
    while (__vk_libusb_hcd.is_hotplug_supported) {
        struct timeval tv = { .tv_sec = 0, .tv_usec = 100000 };
        int err = libusb_handle_events_timeout_completed(__vk_libusb_hcd.ctx, &tv, NULL);
        if ((err < 0) && (err != LIBUSB_ERROR_INTERRUPTED)) {
            __vsf_arch_irq_sleep(100);
        }
    }
#endif
#if VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN == ENABLED
    __vsf_arch_irq_start(irq_thread);
        __vk_libusb_hcd_trace_hcd_irq("fini");
    __vsf_arch_irq_end(irq_thread, false);
#endif
    __vsf_arch_irq_fini(irq_thread);
}






#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wcast-align"
#elif   __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic push
#   pragma clang diagnostic ignored "-Wcast-align"
#endif

static bool __vk_libusb_hcd_free_urb_do(vk_usbh_hcd_urb_t *urb)
{
    // LLCM "-Wcast-align"
    vk_libusb_hcd_urb_t *libusb_urb = (vk_libusb_hcd_urb_t *)urb->priv;
    if (libusb_urb->is_irq_enabled) {
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
        __vk_libusb_hcd_trace_urb(urb, "irq running, try to exit first");
#endif
        VSF_USB_ASSERT(VSF_LIBUSB_HCD_URB_STATE_TO_FREE == libusb_urb->state);
        __vsf_arch_irq_request_send(&libusb_urb->irq_request);
        return false;
    } else {
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
        __vk_libusb_hcd_trace_urb(urb, "freed");
#endif
        if (urb->transfer_flags & __URB_NEED_FREE) {
            vk_usbh_hcd_urb_free_buffer(urb);
            vsf_usbh_free(urb);
        } else {
            urb->status = URB_CANCELED;
            vk_usbh_hcd_urb_complete(urb);
        }
        return true;
    }
}

static void __vk_libusb_hcd_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vk_libusb_hcd_t *libusb = vsf_container_of(eda, vk_libusb_hcd_t, teda);

    switch (evt) {
    case VSF_EVT_INIT:
        vsf_dlist_init(&__vk_libusb_hcd.urb_list);
        vsf_eda_sem_init(&__vk_libusb_hcd.sem, 0);
        vsf_teda_set_timer_ms(100);

    wait_next_urb:
        if (vsf_eda_sem_pend(&__vk_libusb_hcd.sem, -1)) {
            break;
        }
        // fall through
    case VSF_EVT_SYNC: {
            vk_libusb_hcd_urb_t *libusb_urb;
            vsf_protect_t orig = vsf_protect_sched();
                vsf_dlist_remove_head(vk_libusb_hcd_urb_t, urb_node,
                        &__vk_libusb_hcd.urb_list, libusb_urb);
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
                vk_usbh_hcd_urb_t *urb = vsf_container_of(libusb_urb, vk_usbh_hcd_urb_t, priv);
                __vk_libusb_hcd_trace_urb(urb, "dequeued-");
#endif
            vsf_unprotect_sched(orig);

            if (libusb_urb != NULL) {
                vk_usbh_hcd_urb_t *urb = vsf_container_of(libusb_urb, vk_usbh_hcd_urb_t, priv);

                if (VSF_LIBUSB_HCD_URB_STATE_TO_FREE == libusb_urb->state) {
                    __vk_libusb_hcd_free_urb_do(urb);
                } else {
                    vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
                    vk_libusb_hcd_dev_t *libusb_dev = dev->dev_priv;

                    if (USB_ENDPOINT_XFER_CONTROL == urb->pipe.type) {
                        struct usb_ctrlrequest_t *setup = &urb->setup_packet;

                        // set address is handled here
                        if (    ((USB_RECIP_DEVICE | USB_DIR_OUT) == setup->bRequestType)
                            &&  (USB_REQ_SET_ADDRESS == setup->bRequest)) {

                            VSF_USB_ASSERT(0 == libusb_dev->addr);
                            libusb_dev->addr = setup->wValue;
                            urb->status = URB_OK;
                            urb->actual_length = 0;

                            VSF_USB_ASSERT(vsf_dlist_is_empty(&libusb_dev->urb_pending_list));
                            vsf_dlist_add_to_tail(vk_libusb_hcd_urb_t, urb_pending_node, &libusb_dev->urb_pending_list, libusb_urb);
                            vsf_eda_post_msg(&__vk_libusb_hcd.teda.use_as__vsf_eda_t, urb);
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
                            __vk_libusb_hcd_trace_urb(urb, "done");
#endif
                            goto wait_next_urb;
                        }
                    }

                    if (!urb->pipe.dir_in1out0) {
                        vk_libusb_hcd_urb_t *libusb_urb_head;

                        // add to urb_pending_list for out transfer
                        vsf_dlist_add_to_tail(vk_libusb_hcd_urb_t, urb_pending_node, &libusb_dev->urb_pending_list, libusb_urb);

                        vsf_dlist_peek_head(vk_libusb_hcd_urb_t, urb_pending_node, &libusb_dev->urb_pending_list, libusb_urb_head);
                        if (libusb_urb_head != libusb_urb) {
                            goto wait_next_urb;
                        }
                    }

                    // irq_thread will process the urb
                    libusb_urb->state = VSF_LIBUSB_HCD_URB_STATE_SUBMITTING;
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
                    __vk_libusb_hcd_trace_urb(urb, "send submit request");
#endif
                    __vsf_arch_irq_request_send(&libusb_urb->irq_request);
                }
            }
            goto wait_next_urb;
        }
        break;
    case VSF_EVT_TIMER:
        if (__vk_libusb_hcd.new_mask != 0) {
            vk_usbh_t *usbh = (vk_usbh_t *)libusb->hcd;
            if (NULL == usbh->dev_new) {
                int idx = vsf_ffz32(~__vk_libusb_hcd.new_mask);
                VSF_USB_ASSERT(idx < dimof(__vk_libusb_hcd.devs));
                vk_libusb_hcd_dev_t *libusb_dev = &__vk_libusb_hcd.devs[idx];
                VSF_USB_ASSERT(vsf_dlist_is_empty(&libusb_dev->urb_pending_list));
                __vk_libusb_hcd.cur_dev_idx = idx;
                __vk_libusb_hcd.new_mask &= ~(1 << idx);
                libusb_dev->addr = 0;
                libusb_dev->dev = vk_usbh_new_device((vk_usbh_t *)libusb->hcd, libusb_dev->speed, NULL, 0);
                libusb_dev->state = VSF_LIBUSB_HCD_DEV_STATE_ATTACHED;
            }
        }
        vsf_teda_set_timer_ms(100);
        break;
    case VSF_EVT_MESSAGE: {
            vk_usbh_hcd_urb_t *urb = vsf_eda_get_cur_msg();
            VSF_USB_ASSERT((urb != NULL) && urb->pipe.is_pipe);
            // LLCM "-Wcast-align"
            vk_libusb_hcd_urb_t *libusb_urb = (vk_libusb_hcd_urb_t *)urb->priv;

#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
            __vk_libusb_hcd_trace_urb(urb, "get msg in hcd task");
#endif

            do {
                if (!urb->pipe.dir_in1out0) {
                    vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
                    if (NULL == dev) { break; }
                    vk_libusb_hcd_dev_t *libusb_dev = dev->dev_priv;
                    if (NULL == libusb_dev) { break; }
                    vk_libusb_hcd_urb_t *libusb_urb_head;

                    if (VSF_LIBUSB_HCD_DEV_STATE_ATTACHED == libusb_dev->state) {
                        vsf_dlist_remove_head(vk_libusb_hcd_urb_t, urb_pending_node, &libusb_dev->urb_pending_list, libusb_urb_head);
                        VSF_USB_ASSERT(libusb_urb_head == libusb_urb);
                        vsf_dlist_peek_head(vk_libusb_hcd_urb_t, urb_pending_node, &libusb_dev->urb_pending_list, libusb_urb_head);
                        if (libusb_urb_head != NULL) {
                            libusb_urb_head->state = VSF_LIBUSB_HCD_URB_STATE_SUBMITTING;
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
                            __vk_libusb_hcd_trace_urb(urb, "send submit request");
#endif
                            __vsf_arch_irq_request_send(&libusb_urb_head->irq_request);
                        }
                    }
                }
            } while (0);

            if (VSF_LIBUSB_HCD_URB_STATE_TO_FREE == libusb_urb->state) {
                if (!__vk_libusb_hcd_free_urb_do(urb)) {
                    libusb_urb->is_msg_processed = true;
                }
            } else {
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
                __vk_libusb_hcd_trace_urb(urb, "notify");
#endif

                vk_usbh_hcd_urb_complete(urb);
                libusb_urb->state = VSF_LIBUSB_HCD_URB_STATE_IDLE;
                libusb_urb->is_msg_processed = true;
            }
        }
        break;
    default: {
            int idx = evt & 0xFF;
            VSF_USB_ASSERT(idx < dimof(__vk_libusb_hcd.devs));
            vk_libusb_hcd_dev_t *libusb_dev = &__vk_libusb_hcd.devs[idx];

            switch (evt & ~0xFF) {
            case VSF_EVT_LIBUSB_HCD_ATTACH:
                if (libusb_dev->state != VSF_LIBUSB_HCD_DEV_STATE_ATTACHED) {
                    __vk_libusb_hcd.new_mask |= 1 << idx;
                }
                break;
            case VSF_EVT_LIBUSB_HCD_DETACH:
                if (libusb_dev->state != VSF_LIBUSB_HCD_DEV_STATE_DETACHED) {
                    libusb_dev->state = VSF_LIBUSB_HCD_DEV_STATE_DETACHED;
                    vk_usbh_disconnect_device((vk_usbh_t *)libusb->hcd, libusb_dev->dev);
                    vsf_dlist_init(&libusb_dev->urb_pending_list);
                    libusb_dev->evt_mask.is_detached = true;
                    libusb_dev->evt_mask.is_detaching = false;
                    __vsf_arch_irq_request_send(&libusb_dev->irq_request);
                } else {
                    libusb_dev->evt_mask.is_detaching = false;
                }
                break;
            }
        }
    }
}

static vsf_err_t __vk_libusb_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    vk_libusb_hcd_param_t *param = hcd->param;

    switch (evt) {
    case VSF_EVT_INIT:
        __vk_libusb_hcd.hcd = hcd;
        __vk_libusb_hcd.new_mask = 0;
        __vk_libusb_hcd.cur_dev_idx = 0;

        __vk_libusb_hcd.teda.fn.evthandler = __vk_libusb_hcd_evthandler;
        vsf_teda_init(&__vk_libusb_hcd.teda);

        __vk_libusb_hcd.init_eda = eda;
#if VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN == ENABLED
        __vk_libusb_hcd_trace_hcd_irq("init");
#endif
        __vsf_arch_irq_init(&__vk_libusb_hcd.init_thread, "libusb_hcd_init", __vk_libusb_hcd_init_thread, param->priority);
        break;
    case VSF_EVT_LIBUSB_HCD_READY:
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

static vsf_err_t __vk_libusb_hcd_fini(vk_usbh_hcd_t *hcd)
{
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_libusb_hcd_suspend(vk_usbh_hcd_t *hcd)
{
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_libusb_hcd_resume(vk_usbh_hcd_t *hcd)
{
    return VSF_ERR_NONE;
}

static uint_fast16_t __vk_libusb_hcd_get_frame_number(vk_usbh_hcd_t *hcd)
{
    return 0;
}

static vsf_err_t __vk_libusb_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    VSF_USB_ASSERT(__vk_libusb_hcd.cur_dev_idx < dimof(__vk_libusb_hcd.devs));
    dev->dev_priv = &__vk_libusb_hcd.devs[__vk_libusb_hcd.cur_dev_idx];
    return VSF_ERR_NONE;
}

static void __vk_libusb_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    dev->dev_priv = NULL;
}

static vk_usbh_hcd_urb_t * __vk_libusb_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    uint_fast32_t size = sizeof(vk_usbh_hcd_urb_t) + sizeof(vk_libusb_hcd_urb_t);
    vk_usbh_hcd_urb_t *urb = vsf_usbh_malloc(size);

    if (urb != NULL) {
        memset(urb, 0, size);

        // LLCM "-Wcast-align"
        vk_libusb_hcd_urb_t *libusb_urb = (vk_libusb_hcd_urb_t *)urb->priv;
        vk_libusb_hcd_param_t *param = __vk_libusb_hcd.hcd->param;
        __vsf_arch_irq_request_init(&libusb_urb->irq_request);
#if VSF_LIBUSB_HCD_CFG_TRACE_IRQ_EN == ENABLED
        __vk_libusb_hcd_trace_urb_irq(urb, "init");
#endif
        libusb_urb->is_msg_processed = true;
        libusb_urb->is_irq_enabled = true;
        __vsf_arch_irq_init(&libusb_urb->irq_thread, "libusb_hcd_urb", __vk_libusb_hcd_urb_thread, param->priority);
    }
    return urb;
}

static void __vk_libusb_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    // LLCM "-Wcast-align"
    vk_libusb_hcd_urb_t *libusb_urb = (vk_libusb_hcd_urb_t *)urb->priv;
    if (VSF_LIBUSB_HCD_URB_STATE_TO_FREE != libusb_urb->state) {
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
        __vk_libusb_hcd_trace_urb(urb, "to free");
#endif
        vsf_protect_t orig = vsf_protect_int();
            libusb_urb->state = VSF_LIBUSB_HCD_URB_STATE_TO_FREE;
        if (libusb_urb->is_irq_enabled) {
            vsf_unprotect_int(orig);
            __vsf_arch_irq_request_send(&libusb_urb->irq_request);
            return;
        }
        vsf_unprotect_int(orig);
    }
}

static vsf_err_t __vk_libusb_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    // LLCM "-Wcast-align"
    vk_libusb_hcd_urb_t *libusb_urb = (vk_libusb_hcd_urb_t *)urb->priv;
    vsf_dlist_init_node(vk_libusb_hcd_urb_t, urb_node, libusb_urb);
    vsf_dlist_init_node(vk_libusb_hcd_urb_t, urb_pending_node, libusb_urb);
    vsf_protect_t orig = vsf_protect_sched();
        vsf_dlist_add_to_tail(vk_libusb_hcd_urb_t, urb_node, &__vk_libusb_hcd.urb_list, libusb_urb);
        libusb_urb->state = VSF_LIBUSB_HCD_URB_STATE_QUEUED;
#if VSF_LIBUSB_HCD_CFG_TRACE_URB_EN == ENABLED
        __vk_libusb_hcd_trace_urb(urb, "enqueued+");
#endif
    vsf_unprotect_sched(orig);
    vsf_eda_sem_post(&__vk_libusb_hcd.sem);
    return VSF_ERR_NONE;
}

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic pop
#elif   __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic pop
#endif

static vsf_err_t __vk_libusb_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    return __vk_libusb_hcd_submit_urb(hcd, urb);
}

static vsf_err_t __vk_libusb_hcd_reset_dev(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    vk_libusb_hcd_dev_t *libusb_dev = (vk_libusb_hcd_dev_t *)dev->dev_priv;
    libusb_dev->evt_mask.is_resetting = true;
    __vsf_arch_irq_request_send(&libusb_dev->irq_request);
    return VSF_ERR_NONE;
}

static bool __vk_libusb_hcd_is_dev_reset(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    vk_libusb_hcd_dev_t *libusb_dev = (vk_libusb_hcd_dev_t *)dev->dev_priv;
    return libusb_dev->evt_mask.is_resetting;
}

#endif
