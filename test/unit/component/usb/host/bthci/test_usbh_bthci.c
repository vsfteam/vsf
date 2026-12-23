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
#define __VSF_USBH_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/usb/host/class/BTHCI/vsf_usbh_BTHCI.h"

/*============================ MACROS ========================================*/

#define TEST_BTHCI_PKT_CMD                  1u
#define TEST_BTHCI_PKT_ACL                  2u
#define TEST_BTHCI_PKT_SCO                  3u
#define TEST_BTHCI_PKT_EVENT                4u
#define TEST_BTHCI_DIR_IN                   0x00u
#define TEST_BTHCI_DIR_OUT                  0x80u

#define MAX_SUBMITTED_URBS                  32u

/*============================ TYPES =========================================*/

typedef struct {
    vsf_eda_t *cur_eda;
    vsf_eda_t *bthci_eda;
    void *cur_msg;

    uint32_t alloc_cnt;
    uint32_t free_cnt;

    uint32_t hcd_alloc_urb_cnt;
    uint32_t hcd_free_urb_cnt;
    uint32_t hcd_submit_urb_cnt;
    uint32_t hcd_relink_urb_cnt;

    vk_usbh_hcd_urb_t *submitted_urbs[MAX_SUBMITTED_URBS];
    uint32_t submitted_count;
    uint32_t ep_submit_cnt[16][2]; /* [ep][dir_in1out0] */
    bool fail_next_submit;
    bool hold_next_free_urb;
    vk_usbh_hcd_urb_t *held_free_urb;

    uint32_t on_new_cnt;
    uint32_t on_del_cnt;
    uint32_t on_packet_cnt;
    uint8_t last_packet_type;
    uint16_t last_packet_size;
    uint8_t last_packet_data[64];
} bthci_unit_env_t;

/*============================ LOCAL VARIABLES ===============================*/

static bthci_unit_env_t __g_env;

/*============================ IMPLEMENTATION ================================*/

void vsf_bthci_unit_assert_fail(const char *expr, const char *file, int line)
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

void *vsf_bthci_unit_malloc(uint_fast32_t size)
{
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void *vsf_bthci_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void vsf_bthci_unit_free(void *buffer)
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

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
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
    __g_env.bthci_eda = pthis;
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
    (void)pthis;
    (void)evt;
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

/* Override weak BTHCI callbacks to observe behavior */
void vsf_usbh_bthci_on_new(void *dev, vk_usbh_dev_id_t *id)
{
    (void)dev;
    (void)id;
    __g_env.on_new_cnt++;
}

void vsf_usbh_bthci_on_del(void *dev)
{
    (void)dev;
    __g_env.on_del_cnt++;
}

void vsf_usbh_bthci_on_packet(void *dev, uint8_t type, uint8_t *packet, uint16_t size)
{
    (void)dev;
    __g_env.on_packet_cnt++;
    __g_env.last_packet_type = type;
    __g_env.last_packet_size = size;
    if ((packet != NULL) && (size > 0u)) {
        uint16_t copy_len = size < sizeof(__g_env.last_packet_data)
            ? size : (uint16_t)sizeof(__g_env.last_packet_data);
        memcpy(__g_env.last_packet_data, packet, copy_len);
    }
}

/*============================ MOCK HCD ======================================*/

static vsf_err_t __mock_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda;
    (void)evt;
    (void)hcd;
    return VSF_ERR_NONE;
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
        if (__g_env.hold_next_free_urb && (NULL == __g_env.held_free_urb)) {
            __g_env.hold_next_free_urb = false;
            __g_env.held_free_urb = urb;
            return;
        }
        free(urb);
    }
}

static vsf_err_t __mock_hcd_record_submit(vk_usbh_hcd_urb_t *urb)
{
    if (__g_env.fail_next_submit) {
        __g_env.fail_next_submit = false;
        return VSF_ERR_FAIL;
    }
    __g_env.ep_submit_cnt[urb->pipe.endpoint & 0x0Fu][urb->pipe.dir_in1out0 & 1u]++;
    if (__g_env.submitted_count < MAX_SUBMITTED_URBS) {
        __g_env.submitted_urbs[__g_env.submitted_count++] = urb;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    __g_env.hcd_submit_urb_cnt++;
    return __mock_hcd_record_submit(urb);
}

static vsf_err_t __mock_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    __g_env.hcd_relink_urb_cnt++;
    return __mock_hcd_record_submit(urb);
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .init_evthandler = __mock_hcd_init_evthandler,
    .alloc_urb       = __mock_hcd_alloc_urb,
    .free_urb        = __mock_hcd_free_urb,
    .submit_urb      = __mock_hcd_submit_urb,
    .relink_urb      = __mock_hcd_relink_urb,
};

typedef struct {
    vk_usbh_t usbh;
    vk_usbh_dev_t dev;
    vk_usbh_ifs_t ifs;
    vk_usbh_dev_parser_t parser;
    struct usb_device_desc_t desc_device;
    struct usb_interface_desc_t desc_ifs;
    uint8_t desc_eps_raw[5 * USB_DT_ENDPOINT_SIZE];
    vk_usbh_ifs_alt_parser_t alt_parser;
    vk_usbh_ifs_parser_t ifs_parser;
    void *bthci;
} test_bthci_fixture_t;

static void __write_ep_desc(uint8_t *dst, uint8_t ep_addr, uint8_t attr, uint16_t max_pkt, uint8_t interval)
{
    dst[0] = USB_DT_ENDPOINT_SIZE;
    dst[1] = USB_DT_ENDPOINT;
    dst[2] = ep_addr;
    dst[3] = attr;
    dst[4] = (uint8_t)(max_pkt & 0xFFu);
    dst[5] = (uint8_t)(max_pkt >> 8);
    dst[6] = interval;
}

static void __setup_bthci_fixture(test_bthci_fixture_t *f)
{
    memset(f, 0, sizeof(*f));
    f->usbh.drv = &__mock_hcd_drv;
    f->usbh.parser = &f->parser;
    f->desc_device.idVendor = 0x0A5Cu;
    f->desc_device.idProduct = 0x21E8u;
    f->parser.desc_device = &f->desc_device;

    f->dev.speed = USB_SPEED_FULL;
    f->dev.devnum = 2;
    f->dev.is_ep0_rdy = false;
    __vsf_eda_crit_npb_init(&f->dev.ep0.crit);

    f->desc_ifs.bLength = USB_DT_INTERFACE_SIZE;
    f->desc_ifs.bDescriptorType = USB_DT_INTERFACE;
    f->desc_ifs.bInterfaceNumber = 0;
    f->desc_ifs.bNumEndpoints = 5;

    /* EP1 IN: Interrupt (HCI Event) */
    __write_ep_desc(&f->desc_eps_raw[0 * USB_DT_ENDPOINT_SIZE], USB_DIR_IN | 1u, USB_ENDPOINT_XFER_INT, 16, 1);
    /* EP2 IN: Bulk (ACL IN) */
    __write_ep_desc(&f->desc_eps_raw[1 * USB_DT_ENDPOINT_SIZE], USB_DIR_IN | 2u, USB_ENDPOINT_XFER_BULK, 64, 0);
    /* EP2 OUT: Bulk (ACL OUT) */
    __write_ep_desc(&f->desc_eps_raw[2 * USB_DT_ENDPOINT_SIZE], USB_DIR_OUT | 2u, USB_ENDPOINT_XFER_BULK, 64, 0);
    /* EP3 IN: Isochronous (SCO IN) */
    __write_ep_desc(&f->desc_eps_raw[3 * USB_DT_ENDPOINT_SIZE], USB_DIR_IN | 3u, USB_ENDPOINT_XFER_ISOC, 64, 1);
    /* EP3 OUT: Isochronous (SCO OUT) */
    __write_ep_desc(&f->desc_eps_raw[4 * USB_DT_ENDPOINT_SIZE], USB_DIR_OUT | 3u, USB_ENDPOINT_XFER_ISOC, 64, 1);

    f->ifs.drv = &vk_usbh_bthci_drv;
    f->ifs.cur_alt = 0;
    f->alt_parser.desc_ifs = &f->desc_ifs;
    f->alt_parser.desc_ep = (struct usb_endpoint_desc_t *)f->desc_eps_raw;
    f->alt_parser.num_of_ep = 5;
    f->ifs_parser.ifs = &f->ifs;
    f->ifs_parser.parser_alt = &f->alt_parser;

    f->bthci = vk_usbh_bthci_drv.probe(&f->usbh, &f->dev, &f->ifs_parser);
    CHECK(f->bthci != NULL);
    f->ifs.param = f->bthci;
    CHECK(__g_env.bthci_eda != NULL);
}

static void __dispatch_bthci(test_bthci_fixture_t *f, vsf_evt_t evt, void *msg)
{
    vsf_eda_t *prev_eda = __g_env.cur_eda;
    void *prev_msg = __g_env.cur_msg;
    __g_env.cur_eda = __g_env.bthci_eda;
    __g_env.cur_msg = msg;
    __g_env.bthci_eda->fn.evthandler(__g_env.bthci_eda, evt);
    __g_env.cur_eda = prev_eda;
    __g_env.cur_msg = prev_msg;
}

static void __complete_init_sequence(test_bthci_fixture_t *f)
{
    /* VSF_EVT_INIT sends set_interface(1, 0) on EP0 (allocates ep0.urb lazily!) */
    __dispatch_bthci(f, VSF_EVT_INIT, NULL);
    CHECK(f->dev.is_ep0_rdy);
    CHECK(f->dev.ep0.urb.urb_hcd != NULL);
    CHECK(__g_env.ep_submit_cnt[0][0] == 1u);

    /* Complete the EP0 set_interface transfer */
    f->dev.ep0.urb.urb_hcd->status = URB_OK;
    __dispatch_bthci(f, VSF_EVT_MESSAGE, f->dev.ep0.urb.urb_hcd);
    CHECK(__g_env.on_new_cnt == 1u);
}

/*============================ UNIT TESTS ====================================*/

static void __test_acl_urb_count_macro_sizing(void)
{
    __env_reset();
    test_bthci_fixture_t f;
    __setup_bthci_fixture(&f);
    __complete_init_sequence(&f);

    /* Verify exact IN URB counts per endpoint type */
    CHECK(__g_env.ep_submit_cnt[1][1] == VSF_USBH_BTHCI_CFG_EVENT_IN_NUM);
    CHECK(__g_env.ep_submit_cnt[3][1] == VSF_USBH_BTHCI_CFG_SCO_IN_NUM);
    CHECK(__g_env.ep_submit_cnt[2][1] == VSF_USBH_BTHCI_CFG_ACL_IN_NUM);

    /* Verify all VSF_USBH_BTHCI_CFG_ACL_OUT_NUM (3 > SCO_OUT_NUM=1) slots are usable */
    uint8_t acl_pkt[8] = { 0x01, 0x02, 0x03, 0x04 };
    for (uint32_t i = 0; i < VSF_USBH_BTHCI_CFG_ACL_OUT_NUM; i++) {
        CHECK(vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_ACL));
        CHECK(vk_usbh_bthci_send(f.bthci, TEST_BTHCI_PKT_ACL, acl_pkt, sizeof(acl_pkt)) == VSF_ERR_NONE);
    }
    CHECK(__g_env.ep_submit_cnt[2][0] == VSF_USBH_BTHCI_CFG_ACL_OUT_NUM);
    CHECK(!vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_ACL));
    CHECK(vk_usbh_bthci_send(f.bthci, TEST_BTHCI_PKT_ACL, acl_pkt, sizeof(acl_pkt)) == VSF_ERR_NOT_AVAILABLE);

    /* Complete one ACL OUT URB and verify slot is recycled */
    vk_usbh_hcd_urb_t *last_acl_out = __g_env.submitted_urbs[__g_env.submitted_count - 1u];
    last_acl_out->status = URB_OK;
    last_acl_out->actual_length = sizeof(acl_pkt);
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, last_acl_out);
    CHECK(vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_ACL));
    CHECK(__g_env.last_packet_type == (TEST_BTHCI_PKT_ACL | TEST_BTHCI_DIR_OUT));

    /* Clean disconnect frees non-ep0 URBs and bthci struct */
    vk_usbh_bthci_drv.disconnect(&f.usbh, &f.dev, f.bthci);
    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    CHECK(__g_env.on_del_cnt == 1u);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] bthci_acl_urb_count_macro_sizing\n");
}

static void __test_stale_ep0_cmd_slot_cleanup(void)
{
    __env_reset();
    test_bthci_fixture_t f;
    __setup_bthci_fixture(&f);
    /* Probe captured NULL into cmd_ocb.urb.urb_hcd because dev.is_ep0_rdy was false */
    __complete_init_sequence(&f);

    /* Send HCI CMD: cmd_ocb still holds stale NULL urb_hcd while dev.ep0.urb.urb_hcd is valid */
    uint8_t cmd1[4] = { 0x03, 0x0C, 0x00, 0xAA };
    CHECK(vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_CMD));
    CHECK(vk_usbh_bthci_send(f.bthci, TEST_BTHCI_PKT_CMD, cmd1, sizeof(cmd1)) == VSF_ERR_NONE);
    CHECK(!vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_CMD));

    /* Complete CMD with dev.ep0.urb.urb_hcd: must claim and refresh cmd_ocb, freeing slot & ep0.crit */
    vk_usbh_hcd_urb_t *ep0_urb_1 = f.dev.ep0.urb.urb_hcd;
    ep0_urb_1->status = URB_OK;
    ep0_urb_1->actual_length = sizeof(cmd1);
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, ep0_urb_1);

    CHECK(__g_env.on_packet_cnt == 1u);
    CHECK(__g_env.last_packet_type == (TEST_BTHCI_PKT_CMD | TEST_BTHCI_DIR_OUT));
    CHECK(vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_CMD));

    /* Simulate EP0 being freed and reallocated via __vk_usbh_control_msg_common (urb_1 -> urb_2)
     * while cmd_ocb still holds stale urb_1 */
    __g_env.hold_next_free_urb = true;
    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    f.dev.is_ep0_rdy = false;
    __g_env.cur_eda = __g_env.bthci_eda;
    CHECK(vk_usbh_set_interface(&f.usbh, &f.dev, 1u, 0u) == VSF_ERR_NONE);
    __g_env.cur_eda = NULL;
    free(__g_env.held_free_urb);
    __g_env.held_free_urb = NULL;
    CHECK(f.dev.is_ep0_rdy);
    vk_usbh_hcd_urb_t *ep0_urb_2 = f.dev.ep0.urb.urb_hcd;
    CHECK(ep0_urb_2 != NULL);
    CHECK(ep0_urb_2 != ep0_urb_1);

    uint8_t cmd2[5] = { 0x01, 0x10, 0x00, 0x55, 0x66 };
    CHECK(vk_usbh_bthci_send(f.bthci, TEST_BTHCI_PKT_CMD, cmd2, sizeof(cmd2)) == VSF_ERR_NONE);

    ep0_urb_2->status = URB_OK;
    ep0_urb_2->actual_length = sizeof(cmd2);
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, ep0_urb_2);

    CHECK(__g_env.on_packet_cnt == 2u);
    CHECK(vk_usbh_bthci_can_send(f.bthci, TEST_BTHCI_PKT_CMD));

    vk_usbh_bthci_drv.disconnect(&f.usbh, &f.dev, f.bthci);
    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] bthci_stale_ep0_cmd_slot_cleanup\n");
}

static void __test_stray_urb_non_crash_and_in_resubmit(void)
{
    __env_reset();
    test_bthci_fixture_t f;
    __setup_bthci_fixture(&f);
    __complete_init_sequence(&f);

    /* Deliver stray completion belonging to neither ep0 nor any iocb slot */
    vk_usbh_hcd_urb_t stray_urb = { 0 };
    uint32_t pkts_before = __g_env.on_packet_cnt;
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, &stray_urb);

    /* Must drop safely without asserting, without emitting packet, and without disconnecting */
    CHECK(__g_env.on_packet_cnt == pkts_before);
    CHECK(__g_env.on_del_cnt == 0u);
    CHECK(f.ifs.drv == &vk_usbh_bthci_drv);

    /* Deliver a second distinct non-NULL stray urb completion */
    vk_usbh_hcd_urb_t stray_urb2 = { 0 };
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, &stray_urb2);
    CHECK(__g_env.on_packet_cnt == pkts_before);
    CHECK(__g_env.on_del_cnt == 0u);

    /* Valid Event IN completion after stray completions still delivers & resubmits */
    vk_usbh_hcd_urb_t *evt_urb = __g_env.submitted_urbs[1]; /* [0] was EP0 set_interface, [1] is event_icb[0] */
    uint8_t evt_payload[4] = { 0x0E, 0x04, 0x01, 0x03 };
    memcpy(evt_urb->buffer, evt_payload, sizeof(evt_payload));
    evt_urb->status = URB_OK;
    evt_urb->actual_length = sizeof(evt_payload);

    uint32_t relinks_before = __g_env.hcd_relink_urb_cnt;
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, evt_urb);
    CHECK(__g_env.on_packet_cnt == pkts_before + 1u);
    CHECK(__g_env.last_packet_type == (TEST_BTHCI_PKT_EVENT | TEST_BTHCI_DIR_IN));
    CHECK(__g_env.last_packet_size == sizeof(evt_payload));
    CHECK(memcmp(__g_env.last_packet_data, evt_payload, sizeof(evt_payload)) == 0);
    CHECK(__g_env.hcd_relink_urb_cnt == relinks_before + 1u);

    /* Non-OK IN URB status drops packet without crashing and attempts resubmit */
    evt_urb->status = URB_FAIL;
    evt_urb->actual_length = 2u;
    __g_env.fail_next_submit = true;
    __dispatch_bthci(&f, VSF_EVT_MESSAGE, evt_urb);
    CHECK(__g_env.on_packet_cnt == pkts_before + 1u);
    /* Since resubmit failed (< 0), __vk_usbh_bthci_evthandler removes interface cleanly */
    CHECK(__g_env.on_del_cnt == 1u);

    vk_usbh_free_urb(&f.usbh, &f.dev.ep0.urb);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] bthci_stray_urb_non_crash_and_in_resubmit\n");
}

int main(void)
{
    __test_acl_urb_count_macro_sizing();
    __test_stale_ep0_cmd_slot_cleanup();
    __test_stray_urb_non_crash_and_in_resubmit();
    printf("ALL VSF USBH BTHCI UNIT TESTS PASSED\n");
    return 0;
}
