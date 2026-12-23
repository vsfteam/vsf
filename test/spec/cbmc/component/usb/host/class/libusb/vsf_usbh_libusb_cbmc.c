/* @cbmc-json {"name": "vsf_usbh_libusb", "group": "component", "sources": ["source/component/usb/host/class/libusb/vsf_usbh_libusb.c"], "flags": ["-DVSF_CBMC_USE_USBH=1", "-DVSF_USBH_USE_LIBUSB=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 2, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/host/class/libusb/vsf_usbh_libusb.c
 * (PR #406): proves disconnect while opened clears ldev->dev = NULL and defers free
 * until vk_usbh_libusb_close(), while unopened disconnect frees immediately and
 * blocked / non-zero interface probes return NULL without leaking. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/libusb/vsf_usbh_libusb.h"

extern void __vk_usbh_libusb_block_dev(vk_usbh_dev_t *dev);

static vk_usbh_libusb_dev_t __libusb_slot;
static bool                 __libusb_in_use = false;
static uint32_t             __arrived_cnt = 0u;
static uint32_t             __left_cnt = 0u;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size == sizeof(vk_usbh_libusb_dev_t), "libusb_malloc matches ldev size");
    __CPROVER_assert(!__libusb_in_use, "single libusb slot not double allocated");
    __libusb_in_use = true;
    return &__libusb_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    __CPROVER_assert(buffer == &__libusb_slot, "libusb_free only frees slot");
    __CPROVER_assert(__libusb_in_use, "no double free in libusb");
    __libusb_in_use = false;
}

static void __on_libusb_evt(void *param, vk_usbh_libusb_dev_t *dev, vk_usbh_libusb_evt_t evt)
{
    __CPROVER_assert(param == (void *)0x1234u, "callback param preserved");
    __CPROVER_assert(dev == &__libusb_slot, "callback dev matches probed ldev");
    if (evt == VSF_USBH_LIBUSB_EVT_ON_ARRIVED) {
        __arrived_cnt++;
    } else if (evt == VSF_USBH_LIBUSB_EVT_ON_LEFT) {
        __left_cnt++;
    }
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __case_disconnect_while_opened(void)
{
    __libusb_in_use = false;
    __arrived_cnt = 0u;
    __left_cnt = 0u;

    struct usb_device_desc_t dd = {
        .bLength = USB_DT_DEVICE_SIZE,
        .bDescriptorType = USB_DT_DEVICE,
        .idVendor = 0x1209u,
        .idProduct = 0x0001u,
        .bDeviceClass = 0xFFu,
        .bDeviceSubClass = 0x01u,
        .bDeviceProtocol = 0x02u,
        .bMaxPacketSize0 = 64u,
    };
    vk_usbh_dev_parser_t parser = { .desc_device = &dd };
    vk_usbh_t usbh = { .parser = &parser };
    vk_usbh_dev_t dev = { .devnum = 3u };
    vk_usbh_ifs_t ifs = { .no = 0u };
    vk_usbh_ifs_parser_t parser_ifs = { .ifs = &ifs };

    vk_usbh_libusb_set_evthandler((void *)0x1234u, __on_libusb_evt);
    vk_usbh_libusb_dev_t *ldev = vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs);
    __CPROVER_assert(ldev != NULL && __libusb_in_use, "probe allocates ldev");
    __CPROVER_assert(ldev->dev == &dev && ldev->usbh == &usbh, "ldev links dev and usbh");
    __CPROVER_assert((ldev->vid == 0x1209u) && (ldev->pid == 0x0001u), "vid/pid copied");
    __CPROVER_assert(parser.no_set_configuration && (__arrived_cnt == 1u), "arrived evt fired");

    bool opened = (__nondet_u8() & 1u) != 0u;
    if (opened) {
        __CPROVER_assert(vk_usbh_libusb_open(ldev) == VSF_ERR_NONE, "first open succeeds");
        __CPROVER_assert(vk_usbh_libusb_open(ldev) == VSF_ERR_FAIL, "reopen fails while opened");
    }

    vk_usbh_libusb_drv.disconnect(&usbh, &dev, ldev);
    __CPROVER_assert(__left_cnt == 1u, "left evt fired on disconnect");

    if (opened) {
        __CPROVER_assert(__libusb_in_use, "opened ldev stays allocated until close");
        __CPROVER_assert(ldev->is_to_remove, "is_to_remove marked on opened disconnect");
        __CPROVER_assert(ldev->dev == NULL, "ldev->dev cleared on disconnect while opened");
        vk_usbh_libusb_close(ldev);
        __CPROVER_assert(!ldev->is_opened && !__libusb_in_use, "close frees deferred ldev");
    } else {
        __CPROVER_assert(!__libusb_in_use, "unopened disconnect frees immediately");
    }
}

static void __case_probe_reject_paths(void)
{
    __libusb_in_use = false;
    struct usb_device_desc_t dd = { .idVendor = 0x1209u, .idProduct = 0x0001u };
    vk_usbh_dev_parser_t parser = { .desc_device = &dd };
    vk_usbh_t usbh = { .parser = &parser };
    vk_usbh_dev_t dev = { .devnum = 4u };
    vk_usbh_ifs_t ifs = { .no = 1u };
    vk_usbh_ifs_parser_t parser_ifs = { .ifs = &ifs };

    __CPROVER_assert(vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs) == NULL, "ifs != 0 rejected");
    ifs.no = 0u;
    __vk_usbh_libusb_block_dev(&dev);
    __CPROVER_assert(vk_usbh_libusb_drv.probe(&usbh, &dev, &parser_ifs) == NULL, "blocked dev rejected");
    __vk_usbh_libusb_block_dev(NULL);
    __CPROVER_assert(!__libusb_in_use, "no leak on rejected probes");
}

int main(void)
{
    __case_disconnect_while_opened();
    __case_probe_reject_paths();
    return 0;
}
