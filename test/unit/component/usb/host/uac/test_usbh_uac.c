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

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_UAC_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/vsf_hal.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/UAC/vsf_usbh_uac.h"

/*============================ MACROS ========================================*/

#define MAX_EVT_QUEUE                       32u
#define MAX_SET_IF_LOG                      16u

/*============================ TYPES =========================================*/

typedef struct {
    uint16_t ifs;
    uint16_t alt;
} set_if_rec_t;

typedef struct {
    vsf_eda_t *cur_eda;
    vsf_eda_t *uac_eda;
    void *cur_msg;

    vsf_evt_t evt_queue[MAX_EVT_QUEUE];
    uint32_t evt_head;
    uint32_t evt_tail;

    uint32_t sched_lock_depth;
    uint32_t sched_lock_ops;

    uint32_t alloc_cnt;
    uint32_t free_cnt;

    uint32_t hcd_alloc_urb_cnt;
    uint32_t hcd_free_urb_cnt;
    uint32_t hcd_submit_cnt;
    uint32_t hcd_iso_submit_cnt;
    uint16_t frame_number;

    vk_usbh_hcd_urb_t *last_ep0_urb;
    vk_usbh_hcd_urb_t *last_iso_urb;

    set_if_rec_t set_if_log[MAX_SET_IF_LOG];
    uint32_t set_if_cnt;

    uint32_t on_new_cnt;
    uint32_t on_del_cnt;
    void *last_on_del_uac;
    uint32_t on_if_ready_cnt;
} uac_unit_env_t;

/*============================ LOCAL VARIABLES ===============================*/

static uac_unit_env_t __g_env;

/*============================ IMPLEMENTATION ================================*/

void vsf_uac_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        _Exit(1);
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

static void __env_reset(void)
{
    memset(&__g_env, 0, sizeof(__g_env));
}

void *vsf_uac_unit_malloc(uint_fast32_t size)
{
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void *vsf_uac_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void vsf_uac_unit_free(void *buffer)
{
    if (buffer != NULL) {
        __g_env.free_cnt++;
        free(buffer);
    }
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    if (0 == a) {
        return -1;
    }
    int_fast8_t idx = 0;
    while ((a & 1u) == 0u) {
        a >>= 1;
        idx++;
    }
    return idx;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

int_fast8_t vsf_ffz32(uint_fast32_t a)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((a & (1u << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    vsf_sched_lock_status_t prev = (vsf_sched_lock_status_t)__g_env.sched_lock_depth;
    __g_env.sched_lock_depth++;
    __g_env.sched_lock_ops++;
    return prev;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    CHECK(__g_env.sched_lock_depth == ((uint32_t)level + 1u));
    __g_env.sched_lock_depth = (uint32_t)level;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return __g_env.cur_eda;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_env.cur_msg;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __g_env.uac_eda = pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    if ((pthis != NULL) && (pthis->on_terminate != NULL)) {
        pthis->on_terminate(pthis);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    if (pthis == __g_env.uac_eda) {
        CHECK(__g_env.evt_tail < MAX_EVT_QUEUE);
        __g_env.evt_queue[__g_env.evt_tail++] = evt;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg)
{
    (void)pthis;
    (void)msg;
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick)
{
    (void)pthis;
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    pthis->cur_union.cur_value = (uint16_t)(cur_value & 0x7FFFu);
    pthis->max_union.max_value = (uint16_t)(max_value & 0x7FFFu);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    if (pthis->cur_union.cur_value > 0u) {
        pthis->cur_union.cur_value--;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    if (pthis->cur_union.cur_value < pthis->max_union.max_value) {
        pthis->cur_union.cur_value++;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_OVERRUN;
}

/* Override weak UAC callbacks */
void vsf_usbh_uac_on_new(void *uac, usb_uac_ac_interface_header_desc_t *ac_header)
{
    (void)uac;
    (void)ac_header;
    __g_env.on_new_cnt++;
}

void vsf_usbh_uac_on_interface_ready(void *uac, uint_fast8_t interface_idx, uint_fast8_t alt_setting)
{
    (void)uac;
    (void)interface_idx;
    (void)alt_setting;
    __g_env.on_if_ready_cnt++;
}

void vsf_usbh_uac_on_del(void *uac)
{
    __g_env.on_del_cnt++;
    __g_env.last_on_del_uac = uac;
}

/*============================ MOCK HCD ======================================*/

static vsf_err_t __mock_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda;
    (void)evt;
    (void)hcd;
    return VSF_ERR_NONE;
}

static uint_fast16_t __mock_hcd_get_frame_number(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    return __g_env.frame_number++;
}

static vk_usbh_hcd_urb_t *__mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    __g_env.hcd_alloc_urb_cnt++;
    return (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
}

static void __mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    if (urb != NULL) {
        __g_env.hcd_free_urb_cnt++;
        vk_usbh_hcd_urb_free_buffer(urb);
        free(urb);
    }
}

static vsf_err_t __mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    __g_env.hcd_submit_cnt++;
    if (urb->pipe.type == USB_ENDPOINT_XFER_CONTROL) {
        __g_env.last_ep0_urb = urb;
        if ((urb->setup_packet.bRequestType == (USB_RECIP_INTERFACE | USB_DIR_OUT))
            && (urb->setup_packet.bRequest == USB_REQ_SET_INTERFACE)) {
            if (__g_env.set_if_cnt < MAX_SET_IF_LOG) {
                __g_env.set_if_log[__g_env.set_if_cnt].ifs = urb->setup_packet.wIndex;
                __g_env.set_if_log[__g_env.set_if_cnt].alt = urb->setup_packet.wValue;
                __g_env.set_if_cnt++;
            }
        }
    } else if (urb->pipe.type == USB_ENDPOINT_XFER_ISOC) {
        __g_env.hcd_iso_submit_cnt++;
        __g_env.last_iso_urb = urb;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    if (urb->pipe.type == USB_ENDPOINT_XFER_ISOC) {
        __g_env.hcd_iso_submit_cnt++;
        __g_env.last_iso_urb = urb;
    }
    return VSF_ERR_NONE;
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .init_evthandler  = __mock_hcd_init_evthandler,
    .get_frame_number = __mock_hcd_get_frame_number,
    .alloc_urb        = __mock_hcd_alloc_urb,
    .free_urb         = __mock_hcd_free_urb,
    .submit_urb       = __mock_hcd_submit_urb,
    .relink_urb       = __mock_hcd_relink_urb,
};

/*============================ FIXTURE =======================================*/

typedef struct {
    struct usb_interface_desc_t desc_ifs;
    usb_uac_as_interface_desc_t desc_as;
    usb_uac_as_format_i_desc_t desc_fmt;
    struct usb_endpoint_desc_t desc_ep;
} VSF_CAL_PACKED test_uac_as_alt1_blob_t;

typedef struct {
    struct usb_interface_desc_t desc_ac_ifs;
    uint8_t ac_header_buf[sizeof(usb_uac_ac_interface_header_desc_t) + 1];
} VSF_CAL_PACKED test_uac_ac_blob_t;

typedef struct {
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_dev_parser_t parser;
    vk_usbh_ifs_t ifs[3];
    vk_usbh_ifs_parser_t ifs_parsers[3];
    vk_usbh_ifs_alt_parser_t ac_alt;
    vk_usbh_ifs_alt_parser_t as_out_alts[2];
    vk_usbh_ifs_alt_parser_t as_in_alts[2];
    test_uac_ac_blob_t ac_blob;
    struct usb_interface_desc_t as_out_alt0;
    struct usb_interface_desc_t as_in_alt0;
    test_uac_as_alt1_blob_t as_out_alt1;
    test_uac_as_alt1_blob_t as_in_alt1;
    void *uac;
} test_uac_fixture_t;

static void __init_as_alt1(test_uac_as_alt1_blob_t *blob, uint8_t if_num, uint8_t ep_addr)
{
    memset(blob, 0, sizeof(*blob));
    blob->desc_ifs.bLength = USB_DT_INTERFACE_SIZE;
    blob->desc_ifs.bDescriptorType = USB_DT_INTERFACE;
    blob->desc_ifs.bInterfaceNumber = if_num;
    blob->desc_ifs.bAlternateSetting = 1;
    blob->desc_ifs.bNumEndpoints = 1;
    blob->desc_ifs.bInterfaceClass = USB_CLASS_AUDIO;
    blob->desc_ifs.bInterfaceSubClass = 0x02; /* AUDIOSTREAMING */

    blob->desc_as.bLength = sizeof(blob->desc_as);
    blob->desc_as.bDescriptorType = USB_DT_CS_INTERFACE;
    blob->desc_as.bDescriptorSubtype = 0x01;
    blob->desc_as.wFormatTag = USB_UAC_FORMAT_PCM;

    blob->desc_fmt.bLength = sizeof(blob->desc_fmt);
    blob->desc_fmt.bDescriptorType = USB_DT_CS_INTERFACE;
    blob->desc_fmt.bDescriptorSubtype = 0x02;
    blob->desc_fmt.bFormatType = 1;
    blob->desc_fmt.bNrChannels = 2;
    blob->desc_fmt.bSubframeSize = 2;
    blob->desc_fmt.bBitResolution = 16;
    blob->desc_fmt.bSamFreqType = 1;
    blob->desc_fmt.tSamFreq[0][0] = 0x80u; /* 48000 Hz = 0x00BB80 */
    blob->desc_fmt.tSamFreq[0][1] = 0xBBu;
    blob->desc_fmt.tSamFreq[0][2] = 0x00u;

    blob->desc_ep.bLength = USB_DT_ENDPOINT_SIZE;
    blob->desc_ep.bDescriptorType = USB_DT_ENDPOINT;
    blob->desc_ep.bEndpointAddress = ep_addr;
    blob->desc_ep.bmAttributes = USB_EP_TYPE_ISO;
    blob->desc_ep.wMaxPacketSize = 192;
    blob->desc_ep.bInterval = 1;
}

static void __setup_uac_fixture(test_uac_fixture_t *f)
{
    memset(f, 0, sizeof(*f));
    f->usbh.drv = &__mock_hcd_drv;
    f->usbh.parser = &f->parser;
    f->parser.num_of_ifs = 3;
    f->parser.parser_ifs = f->ifs_parsers;

    f->dev.speed = USB_SPEED_FULL;
    f->dev.devnum = 3;
    __vsf_eda_crit_npb_init(&f->dev.ep0.crit);

    /* Interface 0: AudioControl, baInterfaceNr[0] = 1 (OUT), baInterfaceNr[1] = 2 (IN) */
    f->ac_blob.desc_ac_ifs.bLength = USB_DT_INTERFACE_SIZE;
    f->ac_blob.desc_ac_ifs.bDescriptorType = USB_DT_INTERFACE;
    f->ac_blob.desc_ac_ifs.bInterfaceNumber = 0;
    f->ac_blob.desc_ac_ifs.bInterfaceClass = USB_CLASS_AUDIO;
    f->ac_blob.desc_ac_ifs.bInterfaceSubClass = 0x01; /* AUDIOCONTROL */

    usb_uac_ac_interface_header_desc_t *ac_hdr =
        (usb_uac_ac_interface_header_desc_t *)f->ac_blob.ac_header_buf;
    ac_hdr->bLength = sizeof(f->ac_blob.ac_header_buf);
    ac_hdr->bDescriptorType = USB_DT_CS_INTERFACE;
    ac_hdr->bDescriptorSubtype = 0x01;
    ac_hdr->bcdADC = 0x0100;
    ac_hdr->wTotalLength = sizeof(f->ac_blob.ac_header_buf);
    ac_hdr->bInCollection = 2;
    ac_hdr->baInterfaceNr[0] = 1; /* stream 0 = OUT */
    ac_hdr->baInterfaceNr[1] = 2; /* stream 1 = IN */

    f->ifs[0].drv = &vk_usbh_uac_drv;
    f->ifs[0].num_of_alt = 1;
    f->ac_alt.desc_ifs = &f->ac_blob.desc_ac_ifs;
    f->ifs_parsers[0].ifs = &f->ifs[0];
    f->ifs_parsers[0].parser_alt = &f->ac_alt;

    /* Interface 1: AudioStreaming OUT (stream_idx 0) */
    f->ifs[1].num_of_alt = 2;
    f->as_out_alt0.bLength = USB_DT_INTERFACE_SIZE;
    f->as_out_alt0.bDescriptorType = USB_DT_INTERFACE;
    f->as_out_alt0.bInterfaceNumber = 1;
    f->as_out_alt0.bAlternateSetting = 0;
    f->as_out_alt0.bNumEndpoints = 0;
    f->as_out_alt0.bInterfaceClass = USB_CLASS_AUDIO;
    f->as_out_alt0.bInterfaceSubClass = 0x02;
    __init_as_alt1(&f->as_out_alt1, 1, USB_DIR_OUT | 1u);
    f->as_out_alts[0].desc_ifs = &f->as_out_alt0;
    f->as_out_alts[1].desc_ifs = &f->as_out_alt1.desc_ifs;
    f->as_out_alts[1].desc_ep = &f->as_out_alt1.desc_ep;
    f->as_out_alts[1].num_of_ep = 1;
    f->ifs_parsers[1].ifs = &f->ifs[1];
    f->ifs_parsers[1].parser_alt = f->as_out_alts;

    /* Interface 2: AudioStreaming IN (stream_idx 1) */
    f->ifs[2].num_of_alt = 2;
    f->as_in_alt0.bLength = USB_DT_INTERFACE_SIZE;
    f->as_in_alt0.bDescriptorType = USB_DT_INTERFACE;
    f->as_in_alt0.bInterfaceNumber = 2;
    f->as_in_alt0.bAlternateSetting = 0;
    f->as_in_alt0.bNumEndpoints = 0;
    f->as_in_alt0.bInterfaceClass = USB_CLASS_AUDIO;
    f->as_in_alt0.bInterfaceSubClass = 0x02;
    __init_as_alt1(&f->as_in_alt1, 2, USB_DIR_IN | 1u);
    f->as_in_alts[0].desc_ifs = &f->as_in_alt0;
    f->as_in_alts[1].desc_ifs = &f->as_in_alt1.desc_ifs;
    f->as_in_alts[1].desc_ep = &f->as_in_alt1.desc_ep;
    f->as_in_alts[1].num_of_ep = 1;
    f->ifs_parsers[2].ifs = &f->ifs[2];
    f->ifs_parsers[2].parser_alt = f->as_in_alts;

    f->uac = vk_usbh_uac_drv.probe(&f->usbh, &f->dev, &f->ifs_parsers[0]);
    CHECK(f->uac != NULL);
    f->ifs[0].param = f->uac;
    CHECK(__g_env.uac_eda != NULL);

    /* Verify stream 0 is OUT and stream 1 is IN */
    CHECK(!vsf_usbh_uac_get_stream_info(f->uac, 0)->is_in);
    CHECK(vsf_usbh_uac_get_stream_info(f->uac, 1)->is_in);
}

static void __dispatch_uac_evt(vsf_evt_t evt, void *msg)
{
    vsf_eda_t *prev_eda = __g_env.cur_eda;
    void *prev_msg = __g_env.cur_msg;
    __g_env.cur_eda = __g_env.uac_eda;
    __g_env.cur_msg = msg;
    __g_env.uac_eda->fn.evthandler(__g_env.uac_eda, evt);
    __g_env.cur_eda = prev_eda;
    __g_env.cur_msg = prev_msg;
}

static void __pump_uac_events(void)
{
    while (__g_env.evt_head < __g_env.evt_tail) {
        vsf_evt_t evt = __g_env.evt_queue[__g_env.evt_head++];
        __dispatch_uac_evt(evt, NULL);
    }
}

static void __complete_ep0(test_uac_fixture_t *f, int_fast16_t status)
{
    (void)f;
    CHECK(__g_env.last_ep0_urb != NULL);
    vk_usbh_hcd_urb_t *urb = __g_env.last_ep0_urb;
    __g_env.last_ep0_urb = NULL;
    urb->status = (int16_t)status;
    __dispatch_uac_evt(VSF_EVT_MESSAGE, urb);
}

/*============================ UNIT TESTS ====================================*/

static uint32_t __g_rx_notify_cnt = 0u;

static void __rx_spy_evthandler(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt)
{
    (void)stream;
    (void)param;
    if (evt == VSF_STREAM_ON_RX) {
        __g_rx_notify_cnt++;
    }
}

static void __test_stream_reconnect_race_and_urb_mask_reset(void)
{
    __env_reset();
    test_uac_fixture_t f;
    __setup_uac_fixture(&f);
    __dispatch_uac_evt(VSF_EVT_INIT, NULL);
    CHECK(__g_env.on_new_cnt == 1u);

    uint8_t buf_a[512];
    uint8_t buf_b[512];
    vsf_mem_stream_t sa = { .op = &vsf_mem_stream_op, .buffer = buf_a, .size = sizeof(buf_a) };
    vsf_mem_stream_t sb = { .op = &vsf_mem_stream_op, .buffer = buf_b, .size = sizeof(buf_b) };
    vsf_stream_init(&sa.use_as__vsf_stream_t);
    vsf_stream_init(&sb.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&sa.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&sb.use_as__vsf_stream_t);

    /* Connect stream 1 (IN) with sa */
    CHECK(vsf_usbh_uac_connect_stream(f.uac, 1u, &sa.use_as__vsf_stream_t) == VSF_ERR_NONE);
    CHECK(__g_env.sched_lock_depth == 0u);
    /* Duplicate connect while not disconnecting must fail */
    CHECK(vsf_usbh_uac_connect_stream(f.uac, 1u, &sb.use_as__vsf_stream_t) == VSF_ERR_FAIL);

    __pump_uac_events();
    CHECK(__g_env.set_if_cnt == 1u);
    CHECK((__g_env.set_if_log[0].ifs == 2u) && (__g_env.set_if_log[0].alt == 1u));
    __complete_ep0(&f, URB_OK);
    __pump_uac_events();

    vk_usbh_uac_stream_t *in_info = vsf_usbh_uac_get_stream_info(f.uac, 1u);
    CHECK(in_info->is_connected);
    CHECK(in_info->urb_mask != 0u);
    CHECK(vsf_stream_is_tx_connected(&sa.use_as__vsf_stream_t));

    /* Initiate disconnect -> sets is_to_disconnect = true under sched lock */
    uint32_t locks_before = __g_env.sched_lock_ops;
    vsf_usbh_uac_disconnect_stream(f.uac, 1u);
    CHECK(__g_env.sched_lock_ops > locks_before);
    CHECK(__g_env.sched_lock_depth == 0u);
    CHECK(in_info->is_to_disconnect);

    /* Pump DISCONNECT event -> sends SET_INTERFACE(2, alt=0) */
    __pump_uac_events();
    CHECK(__g_env.set_if_cnt == 2u);
    CHECK((__g_env.set_if_log[1].ifs == 2u) && (__g_env.set_if_log[1].alt == 0u));

    /* Race: reconnect with sa BEFORE alt=0 SET_INTERFACE completes */
    CHECK(vsf_usbh_uac_connect_stream(f.uac, 1u, &sa.use_as__vsf_stream_t) == VSF_ERR_NONE);
    CHECK(in_info->is_to_reconnect);
    CHECK(in_info->stream == &sa.use_as__vsf_stream_t);

    /* Complete alt=0: disconnects sa, clears urb_mask, preserves sa, and automatically sends alt=1 */
    __complete_ep0(&f, URB_OK);
    CHECK(!in_info->is_to_reconnect);
    CHECK(!in_info->is_to_disconnect);
    CHECK(in_info->stream == &sa.use_as__vsf_stream_t);
    CHECK(in_info->urb_mask == 0u);
    CHECK(!vsf_stream_is_tx_connected(&sa.use_as__vsf_stream_t));
    CHECK(__g_env.set_if_cnt == 3u);
    CHECK((__g_env.set_if_log[2].ifs == 2u) && (__g_env.set_if_log[2].alt == 1u));

    /* Complete alt=1: sa is reconnected */
    __complete_ep0(&f, URB_OK);
    __pump_uac_events();
    CHECK(in_info->is_connected);
    CHECK(vsf_stream_is_tx_connected(&sa.use_as__vsf_stream_t));

    /* Plain disconnect without reconnect clears stream to NULL and urb_mask to 0 */
    vsf_usbh_uac_disconnect_stream(f.uac, 1u);
    __pump_uac_events();
    __complete_ep0(&f, URB_OK);
    CHECK(!in_info->is_connected);
    CHECK(in_info->stream == NULL);
    CHECK(in_info->urb_mask == 0u);
    CHECK(!vsf_stream_is_tx_connected(&sa.use_as__vsf_stream_t));

    vk_usbh_uac_drv.disconnect(&f.usbh, &f.dev, f.uac);
    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] uac_stream_reconnect_race_and_urb_mask_reset\n");
}

static void __test_zero_length_iso_in_guard(void)
{
    __env_reset();
    __g_rx_notify_cnt = 0u;

    test_uac_fixture_t f;
    __setup_uac_fixture(&f);
    __dispatch_uac_evt(VSF_EVT_INIT, NULL);

    uint8_t in_buf[1024];
    vsf_mem_stream_t in_stream = {
        .op = &vsf_mem_stream_op,
        .buffer = in_buf,
        .size = sizeof(in_buf),
        .rx = {
            .evthandler = __rx_spy_evthandler,
        },
    };
    vsf_stream_init(&in_stream.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&in_stream.use_as__vsf_stream_t);

    CHECK(vsf_usbh_uac_connect_stream(f.uac, 1u, &in_stream.use_as__vsf_stream_t) == VSF_ERR_NONE);
    __pump_uac_events();
    __complete_ep0(&f, URB_OK);
    __pump_uac_events();

    CHECK(__g_env.hcd_iso_submit_cnt >= 1u);
    vk_usbh_hcd_urb_t *iso_urb = __g_env.last_iso_urb;
    CHECK(iso_urb != NULL);
    CHECK(iso_urb->complete != NULL);

    /* Zero-length ISO IN completion must NOT write to stream or notify RX, and must resubmit */
    memset(iso_urb->buffer, 0xAA, 192);
    iso_urb->actual_length = 0u;
    uint32_t submits_before = __g_env.hcd_iso_submit_cnt;
    iso_urb->complete(iso_urb->param, iso_urb);

    CHECK(vsf_stream_get_data_size(&in_stream.use_as__vsf_stream_t) == 0u);
    CHECK(__g_rx_notify_cnt == 0u);
    CHECK(__g_env.hcd_iso_submit_cnt == submits_before + 1u);

    /* Non-zero ISO IN completion writes exact payload */
    memset(iso_urb->buffer, 0x5Au, 192);
    iso_urb->actual_length = 192u;
    iso_urb->complete(iso_urb->param, iso_urb);

    CHECK(vsf_stream_get_data_size(&in_stream.use_as__vsf_stream_t) == 192u);
    CHECK(__g_rx_notify_cnt == 1u);
    uint8_t verify_buf[192] = { 0 };
    CHECK(vsf_stream_read(&in_stream.use_as__vsf_stream_t, verify_buf, sizeof(verify_buf)) == 192u);
    for (size_t i = 0; i < sizeof(verify_buf); i++) {
        CHECK(verify_buf[i] == 0x5Au);
    }

    vk_usbh_uac_drv.disconnect(&f.usbh, &f.dev, f.uac);
    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] uac_zero_length_iso_in_guard\n");
}

static void __test_in_before_out_order_and_on_del(void)
{
    __env_reset();
    test_uac_fixture_t f;
    __setup_uac_fixture(&f);
    __dispatch_uac_evt(VSF_EVT_INIT, NULL);

    /* Hold ep0 busy with a control request so both OUT (idx 0) and IN (idx 1) queue before setup */
    struct usb_ctrlrequest_t req = {
        .bRequestType = USB_TYPE_CLASS | USB_RECIP_INTERFACE | USB_DIR_OUT,
        .bRequest     = 0x01,
        .wValue       = 0x0100,
        .wIndex       = 0,
        .wLength      = 0,
    };
    CHECK(__vsf_usbh_uac_submit_req(f.uac, NULL, &req, NULL, NULL) == VSF_ERR_NONE);
    __pump_uac_events();
    CHECK(__g_env.last_ep0_urb != NULL);

    uint8_t out_buf[512];
    uint8_t in_buf[512];
    vsf_mem_stream_t out_stream = { .op = &vsf_mem_stream_op, .buffer = out_buf, .size = sizeof(out_buf) };
    vsf_mem_stream_t in_stream = { .op = &vsf_mem_stream_op, .buffer = in_buf, .size = sizeof(in_buf) };
    vsf_stream_init(&out_stream.use_as__vsf_stream_t);
    vsf_stream_init(&in_stream.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&out_stream.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&in_stream.use_as__vsf_stream_t);

    /* Connect OUT (stream 0) BEFORE IN (stream 1) */
    CHECK(vsf_usbh_uac_connect_stream(f.uac, 0u, &out_stream.use_as__vsf_stream_t) == VSF_ERR_NONE);
    CHECK(vsf_usbh_uac_connect_stream(f.uac, 1u, &in_stream.use_as__vsf_stream_t) == VSF_ERR_NONE);
    __pump_uac_events();

    /* Complete dummy control request -> check_next_ctrl_transfer must open IN (if 2) BEFORE OUT (if 1) */
    __complete_ep0(&f, URB_OK);
    CHECK(__g_env.set_if_cnt == 1u);
    CHECK((__g_env.set_if_log[0].ifs == 2u) && (__g_env.set_if_log[0].alt == 1u));

    __complete_ep0(&f, URB_OK);
    CHECK(__g_env.set_if_cnt == 2u);
    CHECK((__g_env.set_if_log[1].ifs == 1u) && (__g_env.set_if_log[1].alt == 1u));

    __complete_ep0(&f, URB_OK);
    __pump_uac_events();
    CHECK(vsf_usbh_uac_get_stream_info(f.uac, 0u)->is_connected);
    CHECK(vsf_usbh_uac_get_stream_info(f.uac, 1u)->is_connected);

    /* Also verify IN-before-OUT close order when disconnecting both under busy ep0 */
    CHECK(__vsf_usbh_uac_submit_req(f.uac, NULL, &req, NULL, NULL) == VSF_ERR_NONE);
    __pump_uac_events();
    vsf_usbh_uac_disconnect_stream(f.uac, 0u);
    vsf_usbh_uac_disconnect_stream(f.uac, 1u);
    __pump_uac_events();

    __complete_ep0(&f, URB_OK);
    CHECK(__g_env.set_if_cnt == 3u);
    CHECK((__g_env.set_if_log[2].ifs == 2u) && (__g_env.set_if_log[2].alt == 0u));

    __complete_ep0(&f, URB_OK);
    CHECK(__g_env.set_if_cnt == 4u);
    CHECK((__g_env.set_if_log[3].ifs == 1u) && (__g_env.set_if_log[3].alt == 0u));

    __complete_ep0(&f, URB_OK);

    /* Reconnect OUT stream so disconnect tests on_del + connected stream teardown */
    CHECK(vsf_usbh_uac_connect_stream(f.uac, 0u, &out_stream.use_as__vsf_stream_t) == VSF_ERR_NONE);
    __pump_uac_events();
    __complete_ep0(&f, URB_OK);
    CHECK(vsf_stream_is_rx_connected(&out_stream.use_as__vsf_stream_t));

    void *expected_uac = f.uac;
    vk_usbh_uac_drv.disconnect(&f.usbh, &f.dev, f.uac);
    CHECK(__g_env.on_del_cnt == 1u);
    CHECK(__g_env.last_on_del_uac == expected_uac);
    CHECK(!vsf_stream_is_rx_connected(&out_stream.use_as__vsf_stream_t));

    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] uac_in_before_out_order_and_on_del\n");
}

int main(void)
{
    __test_stream_reconnect_race_and_urb_mask_reset();
    __test_zero_length_iso_in_guard();
    __test_in_before_out_order_and_on_del();
    printf("ALL VSF USBH UAC UNIT TESTS PASSED\n");
    return 0;
}
