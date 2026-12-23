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

/*============================ INCLUDES ======================================*/

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ TYPES =========================================*/

typedef struct recorded_urb_reply_t {
    uint32_t command;
    uint32_t seqnum;
    uint32_t ep;
    uint32_t status;
    uint32_t actual_length;
    uint8_t data[64];
    bool is_unlinked;
} recorded_urb_reply_t;

typedef struct mock_usbip_env_t {
    vk_usbip_server_t *server;
    uint8_t *rx_buf;
    uint_fast32_t rx_size;
    uint32_t backend_close_cnt;
    void *msg_queue[16];
    uint32_t msg_head;
    uint32_t msg_tail;
    void *cur_msg;
    vk_usbip_urb_t *tx_queue[16];
    uint32_t tx_head;
    uint32_t tx_tail;
    uint32_t live_allocs;

    recorded_urb_reply_t replies[16];
    uint32_t reply_cnt;

    uint32_t on_setup_cnt;
    uint32_t on_status_cnt;
    uint32_t on_in_cnt;
    uint32_t on_out_cnt;
    uint8_t last_in_ep;
    uint8_t last_out_ep;
} mock_usbip_env_t;

/*============================ PROTOTYPES ====================================*/

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);

/*============================ LOCAL VARIABLES ===============================*/

static mock_usbip_env_t __g_env;

/*============================ IMPLEMENTATION ================================*/

void vsf_usbip_dcd_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

/* Kernel & Arch stubs */
vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }

uint_fast16_t bswap_16(uint_fast16_t value16)
{
    uint16_t v = (uint16_t)value16;
    return (uint_fast16_t)(((v & 0x00FFu) << 8) | ((v & 0xFF00u) >> 8));
}

uint_fast32_t bswap_32(uint_fast32_t value32)
{
    uint32_t v = (uint32_t)value32;
    return (uint_fast32_t)(((v & 0x000000FFu) << 24) |
                           ((v & 0x0000FF00u) << 8)  |
                           ((v & 0x00FF0000u) >> 8)  |
                           ((v & 0xFF000000u) >> 24));
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    void *p = malloc((size_t)size);
    if (p != NULL) {
        __g_env.live_allocs++;
    }
    return p;
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        VSF_TEST_ASSERT(__g_env.live_allocs > 0u);
        __g_env.live_allocs--;
        free(buffer);
    }
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    this_ptr->fn.evthandler(this_ptr, VSF_EVT_INIT);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    VSF_TEST_ASSERT((__g_env.msg_tail - __g_env.msg_head) < 16u);
    __g_env.msg_queue[__g_env.msg_tail % 16u] = msg;
    __g_env.msg_tail++;
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return __g_env.cur_msg;
}

/* USB/IP backend stubs */
void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    __g_env.server = server;
    server->err = VSF_ERR_NONE;
    server->teda.fn.evthandler(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
    server->teda.fn.evthandler(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
}

void __vk_usbip_server_backend_close(void)
{
    __g_env.backend_close_cnt++;
}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    __g_env.rx_buf = buff;
    __g_env.rx_size = size;
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    (void)buff;
    (void)size;
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    VSF_TEST_ASSERT(__g_env.reply_cnt < 16u);
    recorded_urb_reply_t *r = &__g_env.replies[__g_env.reply_cnt++];
    memset(r, 0, sizeof(*r));
    r->is_unlinked = urb->is_unlinked;

    if (urb->is_unlinked) {
        r->command = be32_to_cpu(urb->unlink.command);
        r->seqnum = be32_to_cpu(urb->unlink.seqnum);
        r->status = be32_to_cpu(urb->unlink.status);
    } else {
        r->command = be32_to_cpu(urb->rep.command);
        r->seqnum = be32_to_cpu(urb->rep.seqnum);
        r->ep = be32_to_cpu(urb->rep.ep);
        r->status = be32_to_cpu(urb->rep.status);
        r->actual_length = be32_to_cpu(urb->rep.actual_length);
        if (urb->req.direction && (r->actual_length > 0u) && (urb->dynmem.buffer != NULL)) {
            uint32_t copy_len = r->actual_length < sizeof(r->data) ? r->actual_length : sizeof(r->data);
            memcpy(r->data, urb->dynmem.buffer, copy_len);
        }
    }

    VSF_TEST_ASSERT((__g_env.tx_tail - __g_env.tx_head) < 16u);
    __g_env.tx_queue[__g_env.tx_tail % 16u] = urb;
    __g_env.tx_tail++;
}

static void __dcd_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    if (evt == USB_ON_SETUP) {
        __g_env.on_setup_cnt++;
    } else if (evt == USB_ON_STATUS) {
        __g_env.on_status_cnt++;
    } else if (evt == USB_ON_IN) {
        __g_env.on_in_cnt++;
        __g_env.last_in_ep = (uint8_t)value;
    } else if (evt == USB_ON_OUT) {
        __g_env.on_out_cnt++;
        __g_env.last_out_ep = (uint8_t)value;
    }
}

static void __feed_recv(const void *data, uint_fast32_t size)
{
    VSF_TEST_ASSERT(__g_env.rx_buf != NULL);
    VSF_TEST_ASSERT(__g_env.rx_size == size);
    memcpy(__g_env.rx_buf, data, size);
    __g_env.rx_buf = NULL;
    __g_env.rx_size = 0;
    __g_env.server->err = VSF_ERR_NONE;
    __g_env.server->teda.fn.evthandler(&__g_env.server->teda.use_as__vsf_eda_t,
                                       VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
}

static void __send_submit_cmd(uint32_t seqnum, uint32_t dir_in, uint32_t ep,
                              uint32_t transfer_length, const void *out_data)
{
    vk_usbip_req_submit_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.command = cpu_to_be32(USBIP_CMD_SUBMIT);
    cmd.seqnum = cpu_to_be32(seqnum);
    cmd.direction = dir_in;
    cmd.ep = cpu_to_be32(ep);
    cmd.transfer_length = cpu_to_be32(transfer_length);

    __feed_recv(&cmd.command, 4u);
    __feed_recv((const uint8_t *)&cmd + 4u, 44u);
    if (!dir_in && (transfer_length > 0u)) {
        __feed_recv(out_data, transfer_length);
    }
}

static void __send_unlink_cmd(uint32_t seqnum, uint32_t seqnum_to_unlink)
{
    union {
        vk_usbip_req_unlink_t unlink;
        uint8_t raw[48];
    } cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.unlink.command = cpu_to_be32(USBIP_CMD_UNLINK);
    cmd.unlink.seqnum = cpu_to_be32(seqnum);
    cmd.unlink.seqnum_to_unlink = cpu_to_be32(seqnum_to_unlink);

    __feed_recv(&cmd.unlink.command, 4u);
    __feed_recv(cmd.raw + 4u, 44u);
}

static void __pump_msgs(void)
{
    while ((__g_env.msg_head < __g_env.msg_tail) || (__g_env.tx_head < __g_env.tx_tail)) {
        while (__g_env.msg_head < __g_env.msg_tail) {
            __g_env.cur_msg = __g_env.msg_queue[__g_env.msg_head % 16u];
            __g_env.msg_head++;
            __g_env.server->teda.fn.evthandler(&__g_env.server->teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
            __g_env.cur_msg = NULL;
        }
        while (__g_env.tx_head < __g_env.tx_tail) {
            vk_usbip_urb_t *urb = __g_env.tx_queue[__g_env.tx_head % 16u];
            __g_env.tx_head++;
            __vk_usbip_server_done_urb(__g_env.server, urb);
        }
    }
}

static void __reset_fixture(vk_usbip_dcd_t *usbd)
{
    static vk_usbip_dcd_param_t param = { .port = 3240 };

    if (__g_env.server != NULL) {
        __g_env.server->usbd = NULL;
        vsf_dlist_init(&__g_env.server->urb_list);
        __g_env.server->cur_urb = NULL;
        __g_env.server->is_connected = false;
        __g_env.server->rep_state = VSF_USBIP_SERVER_REP_DONE;
        __g_env.server->reply = USBIP_CMD_INVALID;
    }
    uint32_t saved_allocs = __g_env.live_allocs;
    memset(&__g_env, 0, sizeof(__g_env));
    __g_env.live_allocs = saved_allocs;

    memset(usbd, 0, sizeof(*usbd));
    vk_usbip_dcd_t init_usbd = { .param = &param };
    memcpy(usbd, &init_usbd, sizeof(init_usbd));

    usb_dc_cfg_t cfg = {
        .evthandler = __dcd_evthandler,
        .param = NULL,
    };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_init(usbd, &cfg));
    vk_usbip_usbd_reset(usbd, &cfg);
    vk_usbip_usbd_connect(usbd);
}

static void __test_ep_mapping_in_and_out(void)
{
    vk_usbip_dcd_t usbd;
    __reset_fixture(&usbd);

    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x82u, USB_EP_TYPE_BULK, 64u));
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x03u, USB_EP_TYPE_BULK, 64u));

    /* IN URB on EP2 */
    __send_submit_cmd(1u, 1u, 2u, 6u, NULL);
    uint8_t tx_data[6] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x60 };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82u, tx_data, 6u, false));
    __pump_msgs();

    VSF_TEST_ASSERT_EQ(__g_env.on_in_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.last_in_ep, 2u);
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 1u);
    VSF_TEST_ASSERT(!__g_env.replies[0].is_unlinked);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].command, USBIP_RET_SUBMIT);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].seqnum, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].ep, 2u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].actual_length, 6u);
    VSF_TEST_ASSERT_MEM_EQ(__g_env.replies[0].data, tx_data, 6u);

    /* OUT URB on EP3 */
    uint8_t out_payload[5] = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE };
    uint8_t rx_buf[5] = { 0 };
    __send_submit_cmd(2u, 0u, 3u, 5u, out_payload);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_recv(&usbd, 0x03u, rx_buf, 5u));
    __pump_msgs();

    VSF_TEST_ASSERT_EQ(__g_env.on_out_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.last_out_ep, 3u);
    VSF_TEST_ASSERT_MEM_EQ(rx_buf, out_payload, 5u);
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 2u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[1].seqnum, 2u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[1].ep, 3u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[1].actual_length, 5u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_multi_chunk_bounds_and_zero_mps(void)
{
    vk_usbip_dcd_t usbd;
    __reset_fixture(&usbd);

    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x82u, USB_EP_TYPE_BULK, 4u));
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x02u, USB_EP_TYPE_BULK, 4u));

    /* 10-byte IN URB fed by 4-byte then 8-byte sends -> must clamp to remaining 6 bytes */
    __send_submit_cmd(3u, 1u, 2u, 10u, NULL);
    uint8_t tx1[4] = { 1, 2, 3, 4 };
    uint8_t tx2[8] = { 5, 6, 7, 8, 9, 10, 0xEE, 0xFF };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82u, tx1, 4u, false));
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82u, tx2, 8u, false));
    __pump_msgs();

    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].actual_length, 10u);
    const uint8_t expect_in[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    VSF_TEST_ASSERT_MEM_EQ(__g_env.replies[0].data, expect_in, 10u);

    /* 10-byte OUT URB drained by 4-byte then 8-byte recvs -> must clamp to remaining 6 bytes */
    const uint8_t out10[10] = { 11, 12, 13, 14, 15, 16, 17, 18, 19, 20 };
    uint8_t rx1[4] = { 0 };
    uint8_t rx2[8] = { 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5 };
    __send_submit_cmd(4u, 0u, 2u, 10u, out10);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_recv(&usbd, 0x02u, rx1, 4u));
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_recv(&usbd, 0x02u, rx2, 8u));
    __pump_msgs();

    VSF_TEST_ASSERT_MEM_EQ(rx1, out10, 4u);
    VSF_TEST_ASSERT_MEM_EQ(rx2, out10 + 4u, 6u);
    VSF_TEST_ASSERT_EQ(rx2[6], 0xA5u);
    VSF_TEST_ASSERT_EQ(rx2[7], 0xA5u);
    VSF_TEST_ASSERT_EQ(vk_usbip_usbd_ep_get_data_size(&usbd, 0x02u), 6u);

    /* Unconfigured EP4 (size == 0) must not divide by zero in __vk_usbip_usbd_is_short */
    __send_submit_cmd(5u, 1u, 4u, 4u, NULL);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x84u, tx1, 4u, false));
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 3u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[2].ep, 4u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_submit_ep_oob_rejected(void)
{
    vk_usbip_dcd_t usbd;
    __reset_fixture(&usbd);

    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x82u, USB_EP_TYPE_BULK, 64u));

    /* ep >= 16 IN with 0-length transfer must be dropped cleanly */
    __send_submit_cmd(6u, 1u, 16u, 0u, NULL);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);

    /* ep >= 16 OUT with payload must drain payload, free buffers, and stay ready */
    const uint8_t bogus_out[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
    __send_submit_cmd(7u, 0u, 31u, 4u, bogus_out);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);

    /* Subsequent valid EP2 IN URB still works */
    uint8_t tx[2] = { 0x55, 0x66 };
    __send_submit_cmd(8u, 1u, 2u, 2u, NULL);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82u, tx, 2u, false));
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].seqnum, 8u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_unlink_unknown_seqnum_safe(void)
{
    vk_usbip_dcd_t usbd;
    __reset_fixture(&usbd);

    __send_unlink_cmd(50u, 999u);
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 1u);
    VSF_TEST_ASSERT(__g_env.replies[0].is_unlinked);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].command, USBIP_RET_UNLINK);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].seqnum, 50u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].status, 0u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_unlink_committed_and_queued_promotes_next(void)
{
    vk_usbip_dcd_t usbd;
    __reset_fixture(&usbd);

    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x82u, USB_EP_TYPE_BULK, 64u));

    /* Queue seq=10 (committed) and seq=11 (queued) on EP2 IN */
    uint8_t dummy_buf[4] = { 0 };
    __send_submit_cmd(10u, 1u, 2u, 4u, NULL);
    __send_submit_cmd(11u, 1u, 2u, 4u, NULL);
    usbd.ep_in[2].transfer.pending = true;
    usbd.ep_in[2].transfer.mem.buffer = dummy_buf;
    usbd.ep_in[2].transfer.mem.size = 4u;

    /* Unlink seq=10 while committed -> -ECONNRESET (-104), clears pending, commits seq=11 */
    __send_unlink_cmd(100u, 10u);
    VSF_TEST_ASSERT(!usbd.ep_in[2].transfer.pending);
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 1u);
    VSF_TEST_ASSERT(__g_env.replies[0].is_unlinked);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].seqnum, 100u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].status, (uint32_t)-104);

    /* Duplicate unlink for seq=10 must see it gone from server->urb_list (no UAF) */
    __send_unlink_cmd(101u, 10u);
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 2u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[1].status, 0u);

    /* seq=11 is now head and completes normally */
    uint8_t tx[4] = { 0x12, 0x34, 0x56, 0x78 };
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82u, tx, 4u, false));
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 3u);
    VSF_TEST_ASSERT(!__g_env.replies[2].is_unlinked);
    VSF_TEST_ASSERT_EQ(__g_env.replies[2].seqnum, 11u);
    VSF_TEST_ASSERT_MEM_EQ(__g_env.replies[2].data, tx, 4u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_finish_urb_blocks_late_unlink_and_status_stage_safe(void)
{
    vk_usbip_dcd_t usbd;
    __reset_fixture(&usbd);

    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_add(&usbd, 0x82u, USB_EP_TYPE_BULK, 64u));

    /* Finish seq=20 via transfer_send, leaving completion message pending before EDA processes it */
    uint8_t tx[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
    __send_submit_cmd(20u, 1u, 2u, 4u, NULL);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82u, tx, 4u, false));

    /* Late UNLINK before VSF_EVT_MESSAGE runs must NOT dequeue/double-complete DONE URB */
    __send_unlink_cmd(200u, 20u);
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 0u);

    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[0].seqnum, 20u);
    VSF_TEST_ASSERT_MEM_EQ(__g_env.replies[0].data, tx, 4u);

    /* status_stage with empty EP0 must not crash/assert */
    vk_usbip_usbd_status_stage(&usbd, true);
    VSF_TEST_ASSERT_EQ(__g_env.on_status_cnt, 0u);

    /* status_stage with active EP0 URB completes normally */
    __send_submit_cmd(21u, 1u, 0u, 0u, NULL);
    VSF_TEST_ASSERT_EQ(__g_env.on_setup_cnt, 1u);
    vk_usbip_usbd_status_stage(&usbd, false);
    VSF_TEST_ASSERT_EQ(__g_env.on_status_cnt, 1u);
    __pump_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.reply_cnt, 2u);
    VSF_TEST_ASSERT_EQ(__g_env.replies[1].seqnum, 21u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __vsf_test_usbip_dcd_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_ep_mapping_in_and_out();
    } else if (case_idx == 1u) {
        __test_multi_chunk_bounds_and_zero_mps();
    } else if (case_idx == 2u) {
        __test_submit_ep_oob_rejected();
    } else if (case_idx == 3u) {
        __test_unlink_unknown_seqnum_safe();
    } else if (case_idx == 4u) {
        __test_unlink_committed_and_queued_promotes_next();
    } else if (case_idx == 5u) {
        __test_finish_urb_blocks_late_unlink_and_status_stage_safe();
    }
}

const vsf_test_suite_t vsf_test_usbip_dcd_unit = {
    .name       = "usbip_dcd_unit",
    .tags       = "unit,usb,usbip_dcd",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 6u,
    .run_fn     = __vsf_test_usbip_dcd_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbip_dcd_unit);
