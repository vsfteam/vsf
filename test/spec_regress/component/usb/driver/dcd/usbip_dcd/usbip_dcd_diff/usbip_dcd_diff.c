#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/vsf_kernel.h"
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static bool g_expect_assert = false;
static jmp_buf g_assert_jmp;

void usbip_dcd_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_expect_assert) {
        g_expect_assert = false;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED ASSERT %s:%d: %s\n", file, line, expr);
    exit(2);
}

static int g_alloc_live = 0;

void * usbip_dcd_diff_malloc(uint_fast32_t size)
{
    void *p = malloc(size);
    if (p != NULL) {
        g_alloc_live++;
    }
    return p;
}

void usbip_dcd_diff_free(void *buffer)
{
    if (buffer != NULL) {
        g_alloc_live--;
        free(buffer);
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }

uint_fast16_t bswap_16(uint_fast16_t val)
{
    return (uint_fast16_t)__builtin_bswap16((uint16_t)val);
}

uint_fast32_t bswap_32(uint_fast32_t val)
{
    return (uint_fast32_t)__builtin_bswap32((uint32_t)val);
}

typedef struct {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} evt_item_t;

#define MAX_EVTS 64
static evt_item_t g_evtq[MAX_EVTS];
static int g_evt_head = 0;
static int g_evt_tail = 0;
static void *g_cur_msg = NULL;

static vk_usbip_server_t *g_server = NULL;
static uint8_t *g_recv_buf = NULL;
static uint32_t g_recv_size = 0;
static int g_send_urb_count = 0;
static vk_usbip_urb_t *g_sent_urbs[16];

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    CHECK(g_evt_tail < MAX_EVTS);
    g_evtq[g_evt_tail++] = (evt_item_t){ .eda = pthis, .evt = VSF_EVT_INIT, .msg = NULL };
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    CHECK(g_evt_tail < MAX_EVTS);
    g_evtq[g_evt_tail++] = (evt_item_t){ .eda = pthis, .evt = evt, .msg = NULL };
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg)
{
    CHECK(g_evt_tail < MAX_EVTS);
    g_evtq[g_evt_tail++] = (evt_item_t){ .eda = pthis, .evt = VSF_EVT_MESSAGE, .msg = msg };
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return g_cur_msg;
}

void vsf_evtq_clean_evt(vsf_evt_t evt)
{
    for (int i = g_evt_head; i < g_evt_tail; i++) {
        if (g_evtq[i].evt == evt) {
            g_evtq[i].eda = NULL;
        }
    }
}

static void drain_evts(void)
{
    while (g_evt_head < g_evt_tail) {
        evt_item_t item = g_evtq[g_evt_head++];
        if (item.eda == NULL) {
            continue;
        }
        g_cur_msg = item.msg;
        item.eda->fn.evthandler(item.eda, item.evt);
        g_cur_msg = NULL;
    }
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    g_server = server;
}

void __vk_usbip_server_backend_close(void) {}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    g_recv_buf = buff;
    g_recv_size = size;
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    (void)buff;
    (void)size;
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    if (g_send_urb_count < 16) {
        g_sent_urbs[g_send_urb_count] = urb;
    }
    g_send_urb_count++;
}

void __vk_usbip_server_backend_session_closed(void)
{
}

void __vk_usbip_server_backend_dump(void *fp) { (void)fp; }

static void mock_usbd_evt(void *param, usb_evt_t evt, uint_fast8_t value)
{
    vk_usbip_dcd_t *usbd = (vk_usbip_dcd_t *)param;
    (void)value;
    if (evt == USB_ON_RESET) {
        vk_usbip_usbd_reset(usbd, NULL);
    }
}

static void feed_bytes(const void *data, uint32_t size)
{
    CHECK(g_recv_buf != NULL);
    CHECK(g_recv_size == size);
    memcpy(g_recv_buf, data, size);
    g_recv_buf = NULL;
    g_recv_size = 0;
    g_server->err = VSF_ERR_NONE;
    vsf_eda_post_evt(&g_server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
    drain_evts();
}

static void feed_cmd_submit(uint32_t seqnum, uint32_t dir_in, uint32_t ep, uint32_t xfer_len)
{
    vk_usbip_req_submit_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.command = cpu_to_be32(USBIP_CMD_SUBMIT);
    pkt.seqnum = cpu_to_be32(seqnum);
    pkt.direction = cpu_to_be32(dir_in);
    pkt.ep = cpu_to_be32(ep);
    pkt.transfer_length = cpu_to_be32(xfer_len);
    pkt.number_of_packets = cpu_to_be32(0xFFFFFFFFu);

    feed_bytes(&pkt.command, 4);
    feed_bytes(((const uint8_t *)&pkt) + 4, 44);
}

static void feed_cmd_unlink(uint32_t seqnum, uint32_t target_seqnum)
{
    uint8_t raw[48];
    memset(raw, 0, sizeof(raw));
    vk_usbip_req_unlink_t *u = (vk_usbip_req_unlink_t *)raw;
    u->command = cpu_to_be32(USBIP_CMD_UNLINK);
    u->seqnum = cpu_to_be32(seqnum);
    u->seqnum_to_unlink = cpu_to_be32(target_seqnum);

    feed_bytes(raw, 4);
    feed_bytes(raw + 4, 44);
}

static vk_usbip_dcd_param_t g_param = { .port = 3240 };
static vk_usbip_dcd_t g_usbd = { .param = &g_param };

static void setup_connected_session(void)
{
    usb_dc_cfg_t cfg = {
        .evthandler = mock_usbd_evt,
        .param = &g_usbd,
    };
    CHECK(vk_usbip_usbd_init(&g_usbd, &cfg) == VSF_ERR_NONE);
    drain_evts();
    CHECK(g_server != NULL);
    g_server->err = VSF_ERR_NONE;
    vsf_eda_post_evt(&g_server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
    drain_evts();
    vk_usbip_usbd_connect(&g_usbd);

    vsf_eda_post_evt(&g_server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
    drain_evts();
    CHECK(g_server->is_connected);
    CHECK(g_recv_size == 4);
}

static void test_normal_submit_unlink_and_reconnect(void)
{
    setup_connected_session();

    CHECK(vk_usbip_usbd_ep_add(&g_usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_add(&g_usbd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    g_send_urb_count = 0;
    feed_cmd_submit(10, 1, 1, 16);
    uint8_t tx[16] = { 1, 2, 3, 4 };
    CHECK(vk_usbip_usbd_ep_transfer_send(&g_usbd, 0x81, tx, 16, false) == VSF_ERR_NONE);
    drain_evts();
    CHECK(g_send_urb_count == 1);
    CHECK(be32_to_cpu(g_sent_urbs[0]->rep.actual_length) == 16);
    CHECK(__vk_usbip_server_done_urb(g_server, g_sent_urbs[0]) == VSF_ERR_FAIL);

    g_send_urb_count = 0;
    feed_cmd_unlink(11, 999);
    CHECK(g_send_urb_count == 1);
    CHECK(g_sent_urbs[0]->is_unlinked);
    CHECK(g_sent_urbs[0]->unlink.status == 0);
    CHECK(__vk_usbip_server_done_urb(g_server, g_sent_urbs[0]) == VSF_ERR_NONE);

    g_send_urb_count = 0;
    feed_cmd_submit(20, 1, 1, 128);
    feed_cmd_submit(21, 1, 1, 64);
    uint8_t partial_tx[64] = { 0x55 };
    CHECK(vk_usbip_usbd_ep_transfer_send(&g_usbd, 0x81, partial_tx, 64, false) == VSF_ERR_NONE);
    g_usbd.ep_in[1].transfer.pending = true;
    feed_cmd_unlink(22, 20);
    CHECK(g_send_urb_count == 1);
    CHECK(be32_to_cpu(g_sent_urbs[0]->unlink.status) == (uint32_t)-104);
    CHECK(!g_usbd.ep_in[1].transfer.pending);
    CHECK(__vk_usbip_server_done_urb(g_server, g_sent_urbs[0]) == VSF_ERR_NONE);

    g_send_urb_count = 0;
    CHECK(vk_usbip_usbd_ep_transfer_send(&g_usbd, 0x81, partial_tx, 64, false) == VSF_ERR_NONE);
    drain_evts();
    CHECK(g_send_urb_count == 1);
    CHECK(be32_to_cpu(g_sent_urbs[0]->rep.actual_length) == 64);
    CHECK(__vk_usbip_server_done_urb(g_server, g_sent_urbs[0]) == VSF_ERR_FAIL);
    CHECK(g_alloc_live == 0);

    vsf_eda_post_evt(&g_server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED);
    drain_evts();
    CHECK(!g_server->is_connected);

    vsf_eda_post_evt(&g_server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
    drain_evts();
    CHECK(g_server->is_connected);
}

static void repro_send_overflow(void)
{
    setup_connected_session();
    CHECK(vk_usbip_usbd_ep_add(&g_usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    g_send_urb_count = 0;
    feed_cmd_submit(100, 1, 1, 96);
    uint8_t tx[64];
    memset(tx, 0xAB, sizeof(tx));
    CHECK(vk_usbip_usbd_ep_transfer_send(&g_usbd, 0x81, tx, 64, false) == VSF_ERR_NONE);
    CHECK(vk_usbip_usbd_ep_transfer_send(&g_usbd, 0x81, tx, 64, false) == VSF_ERR_NONE);
    drain_evts();
    CHECK(g_send_urb_count == 1);
    CHECK(be32_to_cpu(g_sent_urbs[0]->rep.actual_length) == 96);
    CHECK(__vk_usbip_server_done_urb(g_server, g_sent_urbs[0]) == VSF_ERR_FAIL);
    CHECK(g_alloc_live == 0);
}

static void repro_ep_oob(void)
{
    setup_connected_session();
    feed_cmd_submit(101, 1, 20, 0);
    CHECK(g_recv_size == 4);
    CHECK(g_alloc_live == 0);

    feed_cmd_submit(102, 0, 20, 8);
    uint8_t out_payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    feed_bytes(out_payload, 8);
    CHECK(g_recv_size == 4);
    CHECK(g_alloc_live == 0);
}

static void repro_divzero(void)
{
    setup_connected_session();
    g_send_urb_count = 0;
    feed_cmd_submit(102, 1, 2, 16);
    uint8_t tx[8] = { 0 };
    CHECK(vk_usbip_usbd_ep_transfer_send(&g_usbd, 0x82, tx, 8, false) == VSF_ERR_NONE);
    drain_evts();
    CHECK(g_send_urb_count == 1);
    CHECK(__vk_usbip_server_done_urb(g_server, g_sent_urbs[0]) == VSF_ERR_FAIL);
    CHECK(g_alloc_live == 0);
}

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--repro-send-overflow") == 0)) {
        repro_send_overflow();
        return 0;
    }
    if ((argc > 1) && (strcmp(argv[1], "--repro-ep-oob") == 0)) {
        repro_ep_oob();
        return 0;
    }
    if ((argc > 1) && (strcmp(argv[1], "--repro-divzero") == 0)) {
        repro_divzero();
        return 0;
    }

    test_normal_submit_unlink_and_reconnect();
    printf("usbip_dcd_diff: PASS\n");
    return 0;
}
