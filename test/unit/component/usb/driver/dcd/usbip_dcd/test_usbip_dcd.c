#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT_BACKEND__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"
#include "component/usb/device/vsf_usbd.h"

/*============================ TYPES =========================================*/

typedef struct mock_msg_t {
    vsf_eda_t *eda;
    void *msg;
} mock_msg_t;

typedef struct mock_backend_t {
    int init_cnt;
    int fini_cnt;
    int close_cnt;
    int device_ready_cnt;
    bool last_device_ready;
    int session_closed_cnt;

    uint8_t *recv_buf;
    uint_fast32_t recv_size;
    int recv_cnt;

    uint8_t last_send_buf[1024];
    uint_fast32_t last_send_size;
    int send_cnt;

    vk_usbip_urb_t *sent_urbs[32];
    int sent_urb_cnt;

    int alloc_cnt;
    int free_cnt;

    mock_msg_t msg_queue[32];
    int msg_head;
    int msg_tail;
    void *cur_msg;

    usb_evt_t events[32];
    uint8_t event_vals[32];
    int event_cnt;
    vk_usbip_server_t *server;
} mock_backend_t;

/*============================ LOCAL VARIABLES ===============================*/

static mock_backend_t __g_mock;
static bool __g_catch_assert = false;
static bool __g_assert_hit = false;
static jmp_buf __g_assert_jmp;

/*============================ ASSERT / CHECK ================================*/

void usb_unit_assert_fail(const char *expr, const char *file, int line)
{
    if (__g_catch_assert) {
        __g_assert_hit = true;
        longjmp(__g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    abort();
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        abort();
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

/*============================ KERNEL / HEAP / BACKEND STUBS =================*/

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    __g_mock.alloc_cnt++;
    return malloc(size ? size : 1);
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        __g_mock.free_cnt++;
        free(buffer);
    }
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    if (this_ptr->fn.evthandler != NULL) {
        this_ptr->fn.evthandler(this_ptr, VSF_EVT_INIT);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    if ((this_ptr != NULL) && (this_ptr->fn.evthandler != NULL)) {
        this_ptr->fn.evthandler(this_ptr, evt);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    CHECK((__g_mock.msg_tail - __g_mock.msg_head) < 32);
    int idx = __g_mock.msg_tail++ % 32;
    __g_mock.msg_queue[idx].eda = this_ptr;
    __g_mock.msg_queue[idx].msg = msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_mock.cur_msg;
}

void vsf_evtq_clean_evt(vsf_evt_t evt)
{
    if (evt == VSF_EVT_MESSAGE) {
        __g_mock.msg_head = __g_mock.msg_tail = 0;
    }
}

static void __pump_messages(void)
{
    while (__g_mock.msg_head < __g_mock.msg_tail) {
        int idx = __g_mock.msg_head++ % 32;
        vsf_eda_t *eda = __g_mock.msg_queue[idx].eda;
        __g_mock.cur_msg = __g_mock.msg_queue[idx].msg;
        eda->fn.evthandler(eda, VSF_EVT_MESSAGE);
        __g_mock.cur_msg = NULL;
    }
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    __g_mock.init_cnt++;
    __g_mock.server = server;
    server->err = VSF_ERR_NONE;
    vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
}

void __vk_usbip_server_backend_fini(void)
{
    __g_mock.fini_cnt++;
}

void __vk_usbip_server_backend_close(void)
{
    __g_mock.close_cnt++;
    vsf_eda_post_evt(&__g_mock.server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED);
}

void __vk_usbip_server_backend_device_ready(bool ready)
{
    __g_mock.device_ready_cnt++;
    __g_mock.last_device_ready = ready;
}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    __g_mock.recv_buf = buff;
    __g_mock.recv_size = size;
    __g_mock.recv_cnt++;
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    CHECK(size <= sizeof(__g_mock.last_send_buf));
    memcpy(__g_mock.last_send_buf, buff, size);
    __g_mock.last_send_size = size;
    __g_mock.send_cnt++;
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    CHECK(__g_mock.sent_urb_cnt < 32);
    __g_mock.sent_urbs[__g_mock.sent_urb_cnt++] = urb;
}

void __vk_usbip_server_backend_session_closed(void)
{
    __g_mock.session_closed_cnt++;
}

/*============================ TEST HELPERS ==================================*/

static void __usbd_evt_handler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    if (__g_mock.event_cnt < 32) {
        __g_mock.events[__g_mock.event_cnt] = evt;
        __g_mock.event_vals[__g_mock.event_cnt] = (uint8_t)value;
        __g_mock.event_cnt++;
    }
}

static void __reset_env(vk_usbip_dcd_t *usbd, vk_usbip_dcd_param_t *param)
{
    memset(&__g_mock, 0, sizeof(__g_mock));
    memset(usbd, 0, sizeof(*usbd));
    param->port = 3240;
    *(const vk_usbip_dcd_param_t **)&usbd->param = param;
}

static void __deliver_recv(vk_usbip_dcd_t *usbd, const void *data, uint_fast32_t size)
{
    (void)usbd;
    CHECK(__g_mock.recv_buf != NULL);
    CHECK(__g_mock.recv_size == size);
    memcpy(__g_mock.recv_buf, data, size);
    __g_mock.recv_buf = NULL;
    __g_mock.recv_size = 0;
    vsf_eda_post_evt(&__g_mock.server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
}

static void __deliver_send_done(vk_usbip_dcd_t *usbd)
{
    (void)usbd;
    vsf_eda_post_evt(&__g_mock.server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
}

static void __connect_session(vk_usbip_dcd_t *usbd, vk_usbip_dcd_param_t *param)
{
    __reset_env(usbd, param);
    usb_dc_cfg_t cfg = {
        .evthandler = __usbd_evt_handler,
        .param = usbd,
    };
    CHECK(vk_usbip_usbd_init(usbd, &cfg) == VSF_ERR_NONE);
    CHECK(__g_mock.init_cnt == 1);
    CHECK(!__g_mock.server->is_device_ready);

    vk_usbip_usbd_connect(usbd);
    CHECK(usbd->is_connected);
    CHECK(__g_mock.server->is_device_ready);
    CHECK(__g_mock.last_device_ready);

    vsf_eda_post_evt(&__g_mock.server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
    CHECK(__g_mock.server->is_starting);
    vk_usbip_usbd_reset(usbd, &cfg);
    CHECK(__g_mock.server->is_connected);
    CHECK(!__g_mock.server->is_starting);
    CHECK(__g_mock.recv_size == 4);
    __g_mock.event_cnt = 0;
}

static void __send_cmd_submit(vk_usbip_dcd_t *usbd, uint32_t seq, uint32_t dir, uint32_t ep,
                              uint32_t len, int32_t num_iso, const uint8_t *setup,
                              const void *out_data, const vk_usbip_iso_packet_desc_t *iso_descs)
{
    vk_usbip_req_submit_t req;
    memset(&req, 0, sizeof(req));
    req.command = cpu_to_be32(USBIP_CMD_SUBMIT);
    req.seqnum = cpu_to_be32(seq);
    req.direction = cpu_to_be32(dir);
    req.ep = cpu_to_be32(ep);
    req.transfer_length = cpu_to_be32(len);
    req.number_of_packets = cpu_to_be32((uint32_t)num_iso);
    if (setup != NULL) {
        memcpy(&req.setup, setup, 8);
    }

    __deliver_recv(usbd, &req.command, 4);
    __deliver_recv(usbd, (const uint8_t *)&req + 4, 44);
    if ((dir == 0) && (len > 0)) {
        __deliver_recv(usbd, out_data, len);
    }
    if ((num_iso != VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO) && (num_iso > 0)) {
        __deliver_recv(usbd, iso_descs, (uint_fast32_t)num_iso * sizeof(vk_usbip_iso_packet_desc_t));
    }
}

static void __flush_sent_urbs(vk_usbip_dcd_t *usbd)
{
    (void)usbd;
    for (int i = 0; i < __g_mock.sent_urb_cnt; i++) {
        (void)__vk_usbip_server_done_urb(__g_mock.server, __g_mock.sent_urbs[i]);
    }
    __g_mock.sent_urb_cnt = 0;
}

/*============================ TESTS =========================================*/

static void __test_ep_lookup_ep0_direction_and_zero_size(void)
{
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;
    __connect_session(&usbd, &param);

    /* EP0 OUT and EP0 IN share ep_in[0]; adding 0x80 overwrites ep_in[0].ep = 0x80.
     * Both directions must still deliver their explicit USB_ON_OUT / USB_ON_IN event. */
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    /* Zero-sized EP must not divide-by-zero in __vk_usbip_usbd_is_short(). */
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x82, USB_EP_TYPE_BULK, 0) == VSF_ERR_NONE);

    /* EP0 OUT control write: SETUP -> OUT data -> IN status */
    uint8_t setup_out[8] = { 0x00, 0x09, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00 };
    uint8_t out_payload[4] = { 0x11, 0x22, 0x33, 0x44 };
    __send_cmd_submit(&usbd, 1, 0, 0, 4, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, setup_out, out_payload, NULL);
    CHECK(__g_mock.event_cnt == 1);
    CHECK(__g_mock.events[0] == USB_ON_SETUP);

    uint8_t rx_buf[4] = { 0 };
    __g_mock.event_cnt = 0;
    CHECK(vk_usbip_usbd_ep_transfer_recv(&usbd, 0x00, rx_buf, 4) == VSF_ERR_NONE);
    CHECK(memcmp(rx_buf, out_payload, 4) == 0);
    CHECK(__g_mock.event_cnt == 1);
    CHECK((__g_mock.events[0] == USB_ON_OUT) && (__g_mock.event_vals[0] == 0));

    __g_mock.event_cnt = 0;
    vk_usbip_usbd_status_stage(&usbd, true);
    CHECK(__g_mock.event_cnt == 1);
    CHECK(__g_mock.events[0] == USB_ON_STATUS);
    __pump_messages();
    CHECK(__g_mock.sent_urb_cnt == 1);
    __flush_sent_urbs(&usbd);

    /* EP0 IN control read: SETUP -> IN data -> OUT status */
    uint8_t setup_in[8] = { 0x80, 0x06, 0x00, 0x01, 0x00, 0x00, 0x04, 0x00 };
    __g_mock.event_cnt = 0;
    __send_cmd_submit(&usbd, 2, 1, 0, 4, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, setup_in, NULL, NULL);
    CHECK(__g_mock.event_cnt == 1);
    CHECK(__g_mock.events[0] == USB_ON_SETUP);

    uint8_t in_payload[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
    __g_mock.event_cnt = 0;
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, in_payload, 4, false) == VSF_ERR_NONE);
    CHECK(__g_mock.event_cnt == 1);
    CHECK((__g_mock.events[0] == USB_ON_IN) && (__g_mock.event_vals[0] == 0));

    __g_mock.event_cnt = 0;
    vk_usbip_usbd_status_stage(&usbd, false);
    CHECK(__g_mock.event_cnt == 1);
    CHECK(__g_mock.events[0] == USB_ON_STATUS);
    __pump_messages();
    CHECK(__g_mock.sent_urb_cnt == 1);
    CHECK(memcmp(__g_mock.sent_urbs[0]->dynmem.buffer, in_payload, 4) == 0);
    __flush_sent_urbs(&usbd);

    /* EP1 OUT vs EP1 IN distinct direction lookup + zero-size EP2 IN */
    uint8_t ep1_out_buf[8] = { 0 };
    uint8_t ep1_out_wire[5] = { 1, 2, 3, 4, 5 };
    __g_mock.event_cnt = 0;
    CHECK(vk_usbip_usbd_ep_transfer_recv(&usbd, 0x01, ep1_out_buf, 8) == VSF_ERR_NONE);
    __send_cmd_submit(&usbd, 3, 0, 1, 5, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, ep1_out_wire, NULL);
    __pump_messages();
    CHECK(__g_mock.event_cnt == 1);
    CHECK((__g_mock.events[0] == USB_ON_OUT) && (__g_mock.event_vals[0] == 1));
    CHECK(memcmp(ep1_out_buf, ep1_out_wire, 5) == 0);
    CHECK(__g_mock.sent_urb_cnt == 1);
    __flush_sent_urbs(&usbd);

    uint8_t ep2_in_data[4] = { 9, 8, 7, 6 };
    __g_mock.event_cnt = 0;
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x82, ep2_in_data, 4, false) == VSF_ERR_NONE);
    __send_cmd_submit(&usbd, 4, 1, 2, 4, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    __pump_messages();
    CHECK(__g_mock.event_cnt == 1);
    CHECK((__g_mock.events[0] == USB_ON_IN) && (__g_mock.event_vals[0] == 2));
    CHECK(__g_mock.sent_urb_cnt == 1);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->rep.actual_length) == 4);
    __flush_sent_urbs(&usbd);

    vk_usbip_usbd_fini(&usbd);
    CHECK(__g_mock.alloc_cnt == __g_mock.free_cnt);
    printf("[PASS] usbip_dcd_ep_lookup_ep0_dir_zero_size\n");
}

static void __test_in_snapshot_protects_against_producer_overwrite(void)
{
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;
    __connect_session(&usbd, &param);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    uint8_t tx_buf[16];
    for (int i = 0; i < 8; i++) {
        tx_buf[i] = (uint8_t)(0x30 + i);
    }
    /* Submit IN transfer before host URB arrives, then mutate caller buffer. */
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x81, tx_buf, 8, false) == VSF_ERR_NONE);
    memset(tx_buf, 0xAA, sizeof(tx_buf));

    __send_cmd_submit(&usbd, 10, 1, 1, 8, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    __pump_messages();
    CHECK(__g_mock.sent_urb_cnt == 1);
    for (int i = 0; i < 8; i++) {
        CHECK(__g_mock.sent_urbs[0]->dynmem.buffer[i] == (uint8_t)(0x30 + i));
    }
    __flush_sent_urbs(&usbd);

    /* Grow snapshot buffer (8 -> 16 bytes) and verify ZLP (size 0). */
    for (int i = 0; i < 16; i++) {
        tx_buf[i] = (uint8_t)(0x50 + i);
    }
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x81, tx_buf, 16, false) == VSF_ERR_NONE);
    memset(tx_buf, 0x55, sizeof(tx_buf));
    __send_cmd_submit(&usbd, 11, 1, 1, 16, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    __pump_messages();
    CHECK(__g_mock.sent_urb_cnt == 1);
    for (int i = 0; i < 16; i++) {
        CHECK(__g_mock.sent_urbs[0]->dynmem.buffer[i] == (uint8_t)(0x50 + i));
    }
    __flush_sent_urbs(&usbd);

    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x81, NULL, 0, true) == VSF_ERR_NONE);
    __send_cmd_submit(&usbd, 12, 1, 1, 64, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    __pump_messages();
    CHECK(__g_mock.sent_urb_cnt == 1);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->rep.actual_length) == 0);
    __flush_sent_urbs(&usbd);

    vk_usbip_usbd_fini(&usbd);
    CHECK(__g_mock.alloc_cnt == __g_mock.free_cnt);
    printf("[PASS] usbip_dcd_in_snapshot\n");
}

static void __test_unlink_unknown_cmd_and_null_status_stage(void)
{
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;
    __connect_session(&usbd, &param);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    /* Case A: status_stage() with empty EP0 queue must safely no-op. */
    __g_mock.event_cnt = 0;
    vk_usbip_usbd_status_stage(&usbd, true);
    CHECK(__g_mock.event_cnt == 0);

    /* Case B: Unknown command re-arms 4-byte command receive. */
    uint32_t bad_cmd = cpu_to_be32(0xDEADBEEFu);
    __deliver_recv(&usbd, &bad_cmd, 4);
    CHECK(__g_mock.server->command == USBIP_CMD_INVALID);
    CHECK(__g_mock.recv_size == 4);

    /* Case C: CMD_UNLINK for already-completed/missing seqnum must NOT crash on NULL urb. */
    uint8_t unlink_miss_buf[48];
    memset(unlink_miss_buf, 0, sizeof(unlink_miss_buf));
    vk_usbip_req_unlink_t *unlink_miss = (vk_usbip_req_unlink_t *)unlink_miss_buf;
    unlink_miss->command = cpu_to_be32(USBIP_CMD_UNLINK);
    unlink_miss->seqnum = cpu_to_be32(77);
    unlink_miss->seqnum_to_unlink = cpu_to_be32(999);
    __deliver_recv(&usbd, unlink_miss_buf, 4);
    __deliver_recv(&usbd, unlink_miss_buf + 4, 44);
    CHECK(__g_mock.recv_size == 4);
    CHECK(__g_mock.sent_urb_cnt == 1);
    CHECK(__g_mock.sent_urbs[0]->is_unlinked);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->unlink.command) == USBIP_RET_UNLINK);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->unlink.seqnum) == 77);
    CHECK(__g_mock.sent_urbs[0]->unlink.status == 0);
    __flush_sent_urbs(&usbd);

    /* Case D: CMD_UNLINK for active committed URB removes it from both lists & commits next. */
    __send_cmd_submit(&usbd, 20, 1, 1, 64, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    __send_cmd_submit(&usbd, 21, 1, 1, 64, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    CHECK(vsf_dlist_get_length(&__g_mock.server->urb_list) == 2);
    CHECK(vsf_dlist_get_length(&usbd.ep_in[1].urb_list) == 2);

    uint8_t unlink_hit_buf[48];
    memset(unlink_hit_buf, 0, sizeof(unlink_hit_buf));
    vk_usbip_req_unlink_t *unlink_hit = (vk_usbip_req_unlink_t *)unlink_hit_buf;
    unlink_hit->command = cpu_to_be32(USBIP_CMD_UNLINK);
    unlink_hit->seqnum = cpu_to_be32(78);
    unlink_hit->seqnum_to_unlink = cpu_to_be32(20);
    __deliver_recv(&usbd, unlink_hit_buf, 4);
    __deliver_recv(&usbd, unlink_hit_buf + 4, 44);
    CHECK(vsf_dlist_get_length(&__g_mock.server->urb_list) == 1);
    CHECK(vsf_dlist_get_length(&usbd.ep_in[1].urb_list) == 1);
    CHECK(__g_mock.sent_urb_cnt == 1);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->unlink.command) == USBIP_RET_UNLINK);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->unlink.seqnum) == 78);
    CHECK(be32_to_cpu(__g_mock.sent_urbs[0]->unlink.status) == (uint32_t)-104);
    __flush_sent_urbs(&usbd);

    vk_usbip_usbd_fini(&usbd);
    CHECK(__g_mock.alloc_cnt == __g_mock.free_cnt);
    printf("[PASS] usbip_dcd_unlink_unknown_cmd_status\n");
}

static void __test_iso_descriptors_and_import_devlist(void)
{
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;
    __connect_session(&usbd, &param);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x83, USB_EP_TYPE_ISO, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x03, USB_EP_TYPE_ISO, 64) == VSF_ERR_NONE);

    /* ISO IN: 2 packets (8 + 4 = 12 max), device sends 10 bytes. */
    vk_usbip_iso_packet_desc_t iso_in[2] = {
        { .offset = cpu_to_be32(0), .length = cpu_to_be32(8) },
        { .offset = cpu_to_be32(8), .length = cpu_to_be32(4) },
    };
    uint8_t iso_tx[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x83, iso_tx, 10, false) == VSF_ERR_NONE);
    __send_cmd_submit(&usbd, 30, 1, 3, 12, 2, NULL, NULL, iso_in);
    __pump_messages();
    CHECK(__g_mock.sent_urb_cnt == 1);
    vk_usbip_urb_t *rep_in = __g_mock.sent_urbs[0];
    CHECK(rep_in->iso_num == 2);
    CHECK(be32_to_cpu(rep_in->rep.number_of_packets) == 2);
    CHECK(be32_to_cpu(rep_in->rep.actual_length) == 10);
    CHECK(be32_to_cpu(rep_in->iso[0].offset) == 0);
    CHECK(be32_to_cpu(rep_in->iso[0].actual_length) == 8);
    CHECK(be32_to_cpu(rep_in->iso[1].offset) == 8);
    CHECK(be32_to_cpu(rep_in->iso[1].actual_length) == 2);
    CHECK(rep_in->iso[0].status == 0 && rep_in->iso[1].status == 0);
    __flush_sent_urbs(&usbd);

    /* ISO OUT: 2 packets (6 + 6 = 12 bytes). */
    vk_usbip_iso_packet_desc_t iso_out[2] = {
        { .offset = cpu_to_be32(0), .length = cpu_to_be32(6) },
        { .offset = cpu_to_be32(6), .length = cpu_to_be32(6) },
    };
    uint8_t iso_rx_wire[12] = { 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
    uint8_t iso_rx_buf[12] = { 0 };
    CHECK(vk_usbip_usbd_ep_transfer_recv(&usbd, 0x03, iso_rx_buf, 12) == VSF_ERR_NONE);
    __send_cmd_submit(&usbd, 31, 0, 3, 12, 2, NULL, iso_rx_wire, iso_out);
    __pump_messages();
    CHECK(memcmp(iso_rx_buf, iso_rx_wire, 12) == 0);
    CHECK(__g_mock.sent_urb_cnt == 1);
    vk_usbip_urb_t *rep_out = __g_mock.sent_urbs[0];
    CHECK(be32_to_cpu(rep_out->iso[0].actual_length) == 6);
    CHECK(be32_to_cpu(rep_out->iso[1].actual_length) == 6);
    __flush_sent_urbs(&usbd);

    /* OP_REQ_IMPORT: wrong busid -> status=1, no descriptor query. */
    vk_usbip_req_import_t imp;
    memset(&imp, 0, sizeof(imp));
    imp.version_bcd = cpu_to_be16(0x0111);
    imp.code = cpu_to_be16(USBIP_REQ_IMPORT);
    strcpy(imp.busid, "nope");
    __g_mock.send_cnt = 0;
    __deliver_recv(&usbd, &imp, 4);
    __deliver_recv(&usbd, (const uint8_t *)&imp + 4, sizeof(imp) - 4);
    CHECK(__g_mock.send_cnt == 1);
    CHECK(__g_mock.last_send_size == sizeof(vk_usbip_op_common_t));
    CHECK(((vk_usbip_op_common_t *)__g_mock.last_send_buf)->status == 1);
    __deliver_send_done(&usbd);

    /* OP_REQ_IMPORT: matching busid "0" -> fetches descriptors -> omits dev.ifs! */
    static const uint8_t dev_desc[18] = {
        18, USB_DT_DEVICE, 0x00, 0x02, 0xEF, 0x02, 0x01, 64,
        0x34, 0x12, 0x78, 0x56, 0x00, 0x01, 1, 2, 3, 1
    };
    static const uint8_t cfg_desc[18] = {
        9, USB_DT_CONFIG, 18, 0, 1, 1, 0, 0x80, 50,
        9, USB_DT_INTERFACE, 0, 0, 0, 0x03, 0x00, 0x00, 0
    };
    memset(&imp, 0, sizeof(imp));
    imp.version_bcd = cpu_to_be16(0x0111);
    imp.code = cpu_to_be16(USBIP_REQ_IMPORT);
    strcpy(imp.busid, "0");
    __g_mock.send_cnt = 0;
    __deliver_recv(&usbd, &imp, 4);
    __deliver_recv(&usbd, (const uint8_t *)&imp + 4, sizeof(imp) - 4);
    CHECK(__g_mock.send_cnt == 1);
    __deliver_send_done(&usbd); /* -> path */
    CHECK(__g_mock.send_cnt == 2 && __g_mock.last_send_size == 256);
    __deliver_send_done(&usbd); /* -> busid */
    CHECK(__g_mock.send_cnt == 3 && __g_mock.last_send_size == 32);
    __deliver_send_done(&usbd); /* -> GET_DESCRIPTOR(DEVICE) */

    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, (uint8_t *)dev_desc, sizeof(dev_desc), false) == VSF_ERR_NONE);
    vk_usbip_usbd_status_stage(&usbd, false);
    __pump_messages(); /* -> GET_DESCRIPTOR(CONFIG, 9) */
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, (uint8_t *)cfg_desc, 9, false) == VSF_ERR_NONE);
    vk_usbip_usbd_status_stage(&usbd, false);
    __pump_messages(); /* -> GET_DESCRIPTOR(CONFIG, 18) */
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, (uint8_t *)cfg_desc, sizeof(cfg_desc), false) == VSF_ERR_NONE);
    vk_usbip_usbd_status_stage(&usbd, false);
    __pump_messages(); /* -> sends OP_REP_IMPORT dev without dev.ifs */

    CHECK(__g_mock.send_cnt == 4);
    CHECK(__g_mock.last_send_size == (sizeof(vk_usbip_rep_dev_t) - sizeof(__g_mock.server->dev.ifs)));
    CHECK(be32_to_cpu(__g_mock.server->dev.speed) == VSF_USBIP_DCD_CFG_SPEED);
    CHECK(be16_to_cpu(__g_mock.server->dev.idVendor) == 0x1234);
    CHECK(be16_to_cpu(__g_mock.server->dev.idProduct) == 0x5678);
    __deliver_send_done(&usbd);

    /* OP_REQ_DEVLIST -> includes 1 interface descriptor! */
    vk_usbip_req_devlist_t devlist;
    memset(&devlist, 0, sizeof(devlist));
    devlist.version_bcd = cpu_to_be16(0x0111);
    devlist.code = cpu_to_be16(USBIP_REQ_DEVLIST);
    __g_mock.send_cnt = 0;
    __deliver_recv(&usbd, &devlist, 4);
    __deliver_recv(&usbd, (const uint8_t *)&devlist + 4, sizeof(devlist) - 4);
    __deliver_send_done(&usbd); /* -> path */
    __deliver_send_done(&usbd); /* -> busid */
    __deliver_send_done(&usbd); /* -> dev desc */
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, (uint8_t *)dev_desc, sizeof(dev_desc), false) == VSF_ERR_NONE);
    vk_usbip_usbd_status_stage(&usbd, false);
    __pump_messages();
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, (uint8_t *)cfg_desc, 9, false) == VSF_ERR_NONE);
    vk_usbip_usbd_status_stage(&usbd, false);
    __pump_messages();
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x80, (uint8_t *)cfg_desc, sizeof(cfg_desc), false) == VSF_ERR_NONE);
    vk_usbip_usbd_status_stage(&usbd, false);
    __pump_messages();
    CHECK(__g_mock.last_send_size ==
          (sizeof(vk_usbip_rep_dev_t) - sizeof(__g_mock.server->dev.ifs) + sizeof(vk_usbip_rep_ifs_t)));
    __deliver_send_done(&usbd);

    vk_usbip_usbd_fini(&usbd);
    CHECK(__g_mock.alloc_cnt == __g_mock.free_cnt);
    printf("[PASS] usbip_dcd_iso_import_devlist\n");
}

static void __test_session_lifecycle_and_fini(void)
{
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;
    __connect_session(&usbd, &param);

    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    uint8_t ep1_data[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x81, ep1_data, 8, false) == VSF_ERR_NONE);
    CHECK(usbd.ep_in[1].snap.buffer != NULL);

    /* Disconnect triggers SESSION_ABORT -> backend_close -> backend_disconnected -> session_closed. */
    usb_dc_cfg_t cfg = { .evthandler = __usbd_evt_handler, .param = &usbd };
    vk_usbip_usbd_disconnect(&usbd);
    CHECK(!usbd.is_connected);
    CHECK(!__g_mock.server->is_device_ready);
    CHECK(__g_mock.close_cnt == 1);
    CHECK(__g_mock.session_closed_cnt == 1);

    /* Re-queue a URB, then fini() must purge it cleanly and be idempotent. */
    vk_usbip_usbd_connect(&usbd);
    vsf_eda_post_evt(&__g_mock.server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
    vk_usbip_usbd_reset(&usbd, &cfg);
    __send_cmd_submit(&usbd, 50, 1, 1, 16, VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO, NULL, NULL, NULL);
    CHECK(vsf_dlist_get_length(&__g_mock.server->urb_list) == 1);

    vk_usbip_usbd_fini(&usbd);
    CHECK(__g_mock.fini_cnt == 1);
    CHECK(__g_mock.server->usbd == NULL);
    CHECK(vsf_dlist_is_empty(&__g_mock.server->urb_list));
    vk_usbip_usbd_fini(&usbd);
    CHECK(__g_mock.fini_cnt == 1);
    CHECK(__g_mock.alloc_cnt == __g_mock.free_cnt);
    printf("[PASS] usbip_dcd_session_lifecycle\n");
}

int main(void)
{
    __test_ep_lookup_ep0_direction_and_zero_size();
    __test_in_snapshot_protects_against_producer_overwrite();
    __test_unlink_unknown_cmd_and_null_status_stage();
    __test_iso_descriptors_and_import_devlist();
    __test_session_lifecycle_and_fini();
    printf("ALL VSF USBIP_DCD UNIT TESTS PASSED\n");
    return 0;
}
