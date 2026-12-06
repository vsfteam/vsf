/* SPDX-License-Identifier: Apache-2.0 */

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "vsf.h"
#include "hal/arch/__vsf_arch_interface.h"
#include <stdio.h>
#include <Windows.h>

#define AUDIO_ENDPOINT          1
#define AUDIO_CHANNELS          4
#define AUDIO_PACKET_SIZE       (48 * AUDIO_CHANNELS * sizeof(int16_t))
#define CONFIGURATION_SIZE      100

typedef struct usbip_audio_test_t {
    vk_usbip_dcd_param_t dcd_param;
    vk_usbip_dcd_t dcd;
    vk_usbd_cfg_t config[1];
    vk_usbd_ifs_t interfaces[2];
    vk_usbd_uac_ac_t control;
    vk_usbd_uac_as_t playback;
    vk_usbd_dev_t device;
    vsf_teda_t main_loop;
    volatile LONG packets;
    HANDLE heap_locked;
    HANDLE heap_allocating;
    HANDLE heap_unlocked;
    LONG probe_started;
} usbip_audio_test_t;

static usbip_audio_test_t __test = {
    .dcd.param = &__test.dcd_param,
};
describe_mem_stream(__playback_stream, AUDIO_PACKET_SIZE)

static const uint8_t __device_desc[] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, USB_DESC_WORD(0x0200),
    0, 0, 0, 64, USB_DESC_WORD(0xCAFE), USB_DESC_WORD(0x0001),
    USB_DESC_WORD(0x0100), 0, 0, 0, 1,
};

static const uint8_t __config_desc[] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG, USB_DESC_WORD(CONFIGURATION_SIZE),
    2, 1, 0, 0x80, 50,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 0, 0, 0, 1, 1, 0, 0,
    9, 0x24, 1, USB_DESC_WORD(0x0100), USB_DESC_WORD(30), 1, 1,
    12, 0x24, 2, 1, USB_DESC_WORD(USB_UAC_UTT_STREAMING),
    0, AUDIO_CHANNELS, USB_DESC_WORD(0x0033), 0, 0,
    9, 0x24, 3, 2, USB_DESC_WORD(USB_UAC_OTT_SPEAKER), 0, 1, 0,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1, 0, 0, 1, 2, 0, 0,
    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE, 1, 1, 1, 1, 2, 0, 0,
    7, 0x24, 1, 1, 1, USB_DESC_WORD(USB_UAC_FORMAT_PCM),
    11, 0x24, 2, 1, AUDIO_CHANNELS, 2, 16, 1, 0x80, 0xBB, 0,
    USB_DT_ENDPOINT_AUDIO_SIZE, USB_DT_ENDPOINT, AUDIO_ENDPOINT,
    0x01, USB_DESC_WORD(AUDIO_PACKET_SIZE), 1, 0, 0,
    7, 0x25, 1, 0, 0, 0, 0,
};
_Static_assert(sizeof(__config_desc) == CONFIGURATION_SIZE, "UAC configuration size");

static const vk_usbd_desc_t __descriptors[] = {
    VSF_USBD_DESC_DEVICE(__device_desc, sizeof(__device_desc)),
    VSF_USBD_DESC_CONFIG(0, __config_desc, sizeof(__config_desc)),
};

vsf_usb_dc_from_usbip_ip(0, __test.dcd, VSF_USB_DC0)

void vsf_usbip_audio_irq_init(vsf_arch_irq_thread_t *irq, char *name,
    vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority)
{
    if (__test.heap_locked != NULL && strcmp(name, "usbip_server_tx") == 0) {
        priority = vsf_arch_prio_0;
    }
    __vsf_arch_irq_init(irq, name, entry, priority);
}

void *vsf_usbip_audio_urb_alloc(uint_fast32_t size)
{
    usbip_audio_test_t *test = &__test;
    if (test->heap_allocating != NULL && InterlockedCompareExchange(&test->probe_started, 0, 0) != 0) {
        SetEvent(test->heap_allocating);
    }
    return vsf_heap_malloc(size);
}

BOOL WINAPI vsf_usbip_audio_heap_free(HANDLE heap, DWORD flags, LPVOID block)
{
    usbip_audio_test_t *test = &__test;
    if (test->heap_locked != NULL && InterlockedCompareExchange(&test->packets, 0, 0) == 1) {
        vsf_arch_irq_thread_t *irq = __vsf_arch_irq_get_cur();
        if (irq != NULL && strcmp(irq->name, "usbip_server_tx") == 0
            && InterlockedCompareExchange(&test->probe_started, 1, 0) == 0) {
            VSF_ASSERT(heap != NULL && HeapLock(heap));
            VSF_ASSERT(SetEvent(test->heap_locked));
            DWORD result = WaitForSingleObject(test->heap_allocating, 1500);
            VSF_ASSERT(result == WAIT_OBJECT_0 || result == WAIT_TIMEOUT);
            VSF_ASSERT(HeapUnlock(heap));
            VSF_ASSERT(SetEvent(test->heap_unlocked));
        }
    }
    return HeapFree(heap, flags, block);
}

static void __playback_on_stream(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    usbip_audio_test_t *test = param;
    if (evt == VSF_STREAM_ON_RX) {
        uint_fast32_t size = vsf_stream_read(stream, NULL, vsf_stream_get_data_size(stream));
        if (size == AUDIO_PACKET_SIZE) {
            InterlockedIncrement(&test->packets);
        }
    }
}

static void __main_loop(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    if (evt == VSF_EVT_INIT || evt == VSF_EVT_TIMER) {
        fprintf(stderr, "USB/IP audio main ms=%llu packets=%ld\n",
                (unsigned long long)GetTickCount64(),
                (long)InterlockedCompareExchange(&__test.packets, 0, 0));
        fflush(stderr);
        vsf_teda_set_timer_ms(100);
    }
}

int VSF_USER_ENTRY(void)
{
    const char *port = getenv("VSF_USBIP_TEST_PORT");
    if (port == NULL) {
        abort();
    }

    usbip_audio_test_t *test = &__test;
    const char *locked = getenv("VSF_USBIP_TEST_HEAP_LOCKED");
    if (locked != NULL) {
        const char *allocating = getenv("VSF_USBIP_TEST_HEAP_ALLOCATING");
        const char *unlocked = getenv("VSF_USBIP_TEST_HEAP_UNLOCKED");
        VSF_ASSERT(allocating != NULL && unlocked != NULL);
        test->heap_locked = OpenEventA(EVENT_MODIFY_STATE, FALSE, locked);
        test->heap_allocating = OpenEventA(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, allocating);
        test->heap_unlocked = OpenEventA(EVENT_MODIFY_STATE, FALSE, unlocked);
        VSF_ASSERT(test->heap_locked != NULL && test->heap_allocating != NULL && test->heap_unlocked != NULL);
    }
    test->dcd_param.port = (uint16_t)strtoul(port, NULL, 10);
    vsf_stream_t *stream = &__playback_stream.use_as__vsf_stream_t;
    vsf_stream_init(stream);
    stream->rx.param = test;
    stream->rx.evthandler = __playback_on_stream;
    vsf_stream_connect_rx(stream);

    test->control.stream_num = 1;
    test->playback.ep = AUDIO_ENDPOINT;
    test->playback.packet_size = AUDIO_PACKET_SIZE;
    test->playback.uac_ac = &test->control;
    test->playback.stream = stream;
    test->interfaces[0].class_op = &vk_usbd_uac_control_class;
    test->interfaces[0].class_param = &test->control;
    test->interfaces[1].class_op = &vk_usbd_uac_stream_class;
    test->interfaces[1].class_param = &test->playback;
    test->config[0].num_of_ifs = dimof(test->interfaces);
    test->config[0].ifs = test->interfaces;
    test->device.num_of_config = dimof(test->config);
    test->device.config = test->config;
    test->device.num_of_desc = dimof(__descriptors);
    test->device.desc = (vk_usbd_desc_t *)__descriptors;
    test->device.speed = USB_SPEED_FULL;
    test->device.drv = &VSF_USB_DC0;
    vk_usbd_init(&test->device);
    vk_usbd_connect(&test->device);

    vsf_eda_cfg_t main_cfg = {
        .fn.evthandler = __main_loop,
        .priority = vsf_prio_2,
    };
    VSF_ASSERT(vsf_teda_start(&test->main_loop, &main_cfg) == VSF_ERR_NONE);
    return 0;
}
