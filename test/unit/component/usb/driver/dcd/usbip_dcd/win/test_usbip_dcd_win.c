#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT

#include <winsock2.h>
#include <Windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"
#include "component/usb/device/vsf_usbd.h"
#include "usb_unit_os.h"

/*============================ TYPES =========================================*/

typedef struct eda_item_t {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} eda_item_t;

typedef struct win_test_env_t {
    usb_unit_mutex_t *q_mtx;
    usb_unit_event_t *q_evt;
    eda_item_t q[128];
    int head;
    int tail;
    void *cur_msg;

    volatile LONG alloc_cnt;
    volatile LONG free_cnt;

    volatile bool reset_on_next_reset;
    vk_usbip_dcd_t *cur_usbd;
    vk_usbip_server_t *server;
    usb_dc_cfg_t cur_cfg;

    usb_evt_t usb_evts[64];
    int usb_evt_cnt;
    usb_unit_event_t *usb_evt_sig;
} win_test_env_t;

static win_test_env_t __g_win;

/*============================ ASSERT / CHECK ================================*/

void usb_unit_assert_fail(const char *expr, const char *file, int line)
{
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

/*============================ KERNEL / HEAP STUBS ===========================*/

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    InterlockedIncrement(&__g_win.alloc_cnt);
    return malloc(size ? size : 1);
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        InterlockedIncrement(&__g_win.free_cnt);
        free(buffer);
    }
}

static void __push_eda_item(vsf_eda_t *eda, vsf_evt_t evt, void *msg)
{
    usb_unit_mutex_lock(__g_win.q_mtx);
    CHECK((__g_win.tail - __g_win.head) < 128);
    int idx = __g_win.tail++ % 128;
    __g_win.q[idx].eda = eda;
    __g_win.q[idx].evt = evt;
    __g_win.q[idx].msg = msg;
    usb_unit_mutex_unlock(__g_win.q_mtx);
    usb_unit_event_set(__g_win.q_evt);
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __g_win.server = vsf_container_of((vsf_teda_t *)this_ptr, vk_usbip_server_t, teda);
    __push_eda_item(this_ptr, VSF_EVT_INIT, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    __push_eda_item(this_ptr, evt, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    __push_eda_item(this_ptr, VSF_EVT_MESSAGE, msg);
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_win.cur_msg;
}

void vsf_evtq_clean_evt(vsf_evt_t evt)
{
    usb_unit_mutex_lock(__g_win.q_mtx);
    if (evt == VSF_EVT_MESSAGE) {
        int new_tail = __g_win.head;
        for (int i = __g_win.head; i < __g_win.tail; i++) {
            eda_item_t item = __g_win.q[i % 128];
            if (item.evt != VSF_EVT_MESSAGE) {
                __g_win.q[new_tail++ % 128] = item;
            }
        }
        __g_win.tail = new_tail;
    }
    usb_unit_mutex_unlock(__g_win.q_mtx);
}

/*============================ TEST HELPERS ==================================*/

static void __usbd_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    (void)value;
    if (__g_win.usb_evt_cnt < 64) {
        __g_win.usb_evts[__g_win.usb_evt_cnt++] = evt;
    }
    if ((evt == USB_ON_RESET) && __g_win.reset_on_next_reset && (__g_win.cur_usbd != NULL)) {
        vk_usbip_usbd_reset(__g_win.cur_usbd, &__g_win.cur_cfg);
    }
    usb_unit_event_set(__g_win.usb_evt_sig);
}

static void __pump_eda_ms(uint32_t ms)
{
    uint32_t elapsed = 0;
    while (elapsed <= ms) {
        bool dispatched = false;
        while (1) {
            eda_item_t item;
            bool has = false;
            usb_unit_mutex_lock(__g_win.q_mtx);
            if (__g_win.head < __g_win.tail) {
                item = __g_win.q[__g_win.head++ % 128];
                has = true;
            }
            usb_unit_mutex_unlock(__g_win.q_mtx);
            if (!has) {
                break;
            }
            dispatched = true;
            __g_win.cur_msg = item.msg;
            if ((item.eda != NULL) && (item.eda->fn.evthandler != NULL)) {
                item.eda->fn.evthandler(item.eda, item.evt);
            }
            __g_win.cur_msg = NULL;
        }
        if (elapsed >= ms) {
            break;
        }
        if (!dispatched) {
            usb_unit_event_wait(__g_win.q_evt, 10);
            elapsed += 10;
        }
    }
}

static uint16_t __pick_ephemeral_port(void)
{
    WSADATA wsa;
    CHECK(WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    CHECK(s != INVALID_SOCKET);
    SOCKADDR_IN addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.S_un.S_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    CHECK(bind(s, (SOCKADDR *)&addr, sizeof(addr)) == 0);
    int len = sizeof(addr);
    CHECK(getsockname(s, (SOCKADDR *)&addr, &len) == 0);
    uint16_t port = ntohs(addr.sin_port);
    closesocket(s);
    WSACleanup();
    return port;
}

static SOCKET __connect_loopback(uint16_t port)
{
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    CHECK(s != INVALID_SOCKET);
    SOCKADDR_IN addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.S_un.S_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    CHECK(connect(s, (SOCKADDR *)&addr, sizeof(addr)) == 0);
    return s;
}

static void __env_reset(vk_usbip_dcd_t *usbd, vk_usbip_dcd_param_t *param, uint16_t port)
{
    memset(&__g_win, 0, sizeof(__g_win));
    memset(usbd, 0, sizeof(*usbd));
    param->port = port;
    *(const vk_usbip_dcd_param_t **)&usbd->param = param;
    __g_win.q_mtx = usb_unit_mutex_create();
    __g_win.q_evt = usb_unit_event_create(false, false);
    __g_win.usb_evt_sig = usb_unit_event_create(false, false);
    __g_win.cur_usbd = usbd;
    __g_win.reset_on_next_reset = true;
}

static void __env_destroy(void)
{
    usb_unit_event_destroy(__g_win.usb_evt_sig);
    usb_unit_event_destroy(__g_win.q_evt);
    usb_unit_mutex_destroy(__g_win.q_mtx);
}

/*============================ TESTS =========================================*/

static bool __probe_connect_ip(ULONG host_ip, uint16_t port)
{
    WSADATA wsa;
    CHECK(WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    CHECK(s != INVALID_SOCKET);
    unsigned long nb = 1;
    CHECK(ioctlsocket(s, FIONBIO, &nb) == 0);
    SOCKADDR_IN addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.S_un.S_addr = htonl(host_ip);
    addr.sin_port = htons(port);
    int rc = connect(s, (SOCKADDR *)&addr, sizeof(addr));
    bool connected = false;
    if (rc == 0) {
        connected = true;
    } else if (WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(s, &wfds);
        struct timeval tv = { .tv_sec = 0, .tv_usec = 150000 };
        if (select(0, NULL, &wfds, NULL, &tv) > 0) {
            int so_err = 0;
            int optlen = sizeof(so_err);
            getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&so_err, &optlen);
            connected = (so_err == 0);
        }
    }
    closesocket(s);
    WSACleanup();
    return connected;
}

static void __test_loopback_default_and_bind_any(void)
{
    uint16_t port = __pick_ephemeral_port();
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;

    /* Default: VSF_USBIP_BIND_ANY unset -> must bind INADDR_LOOPBACK (127.0.0.1 only, not 127.0.0.2). */
    _putenv("VSF_USBIP_BIND_ANY=");
    __env_reset(&usbd, &param, port);
    __g_win.cur_cfg.evthandler = __usbd_evthandler;
    __g_win.cur_cfg.param = &usbd;
    CHECK(vk_usbip_usbd_init(&usbd, &__g_win.cur_cfg) == VSF_ERR_NONE);
    __pump_eda_ms(80);

    CHECK(!__probe_connect_ip(0x7F000002u, port));
    CHECK(__probe_connect_ip(INADDR_LOOPBACK, port));

    vk_usbip_usbd_fini(&usbd);
    __pump_eda_ms(80);
    __env_destroy();
    CHECK(__g_win.alloc_cnt == __g_win.free_cnt);

    /* Opt-in: VSF_USBIP_BIND_ANY=1 -> binds INADDR_ANY (accepts 127.0.0.2 as well). */
    port = __pick_ephemeral_port();
    _putenv("VSF_USBIP_BIND_ANY=1");
    __env_reset(&usbd, &param, port);
    __g_win.cur_cfg.evthandler = __usbd_evthandler;
    __g_win.cur_cfg.param = &usbd;
    CHECK(vk_usbip_usbd_init(&usbd, &__g_win.cur_cfg) == VSF_ERR_NONE);
    __pump_eda_ms(80);

    CHECK(__probe_connect_ip(0x7F000002u, port));

    vk_usbip_usbd_fini(&usbd);
    __pump_eda_ms(80);
    __env_destroy();
    _putenv("VSF_USBIP_BIND_ANY=");
    CHECK(__g_win.alloc_cnt == __g_win.free_cnt);
    printf("[PASS] usbip_dcd_win_loopback_and_bind_any\n");
}

static void __test_reject_extra_iso_tx_and_shutdown_close(void)
{
    uint16_t port = __pick_ephemeral_port();
    vk_usbip_dcd_t usbd;
    vk_usbip_dcd_param_t param;
    __env_reset(&usbd, &param, port);
    __g_win.cur_cfg.evthandler = __usbd_evthandler;
    __g_win.cur_cfg.param = &usbd;

    CHECK(vk_usbip_usbd_init(&usbd, &__g_win.cur_cfg) == VSF_ERR_NONE);
    __pump_eda_ms(50);
    vk_usbip_usbd_connect(&usbd);
    CHECK(vk_usbip_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_ISO, 64) == VSF_ERR_NONE);

    WSADATA wsa;
    CHECK(WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    SOCKET cli1 = __connect_loopback(port);
    for (int i = 0; i < 40 && !__g_win.server->is_connected; i++) {
        __pump_eda_ms(10);
    }
    CHECK(__g_win.server->is_connected);

    /* Send an ISO IN CMD_SUBMIT from cli1 and verify payload + ISO desc are received. */
    uint8_t iso_payload[8] = { 0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6, 0x07, 0x18 };
    CHECK(vk_usbip_usbd_ep_transfer_send(&usbd, 0x81, iso_payload, sizeof(iso_payload), false) == VSF_ERR_NONE);

    vk_usbip_req_submit_t req;
    memset(&req, 0, sizeof(req));
    req.command = cpu_to_be32(USBIP_CMD_SUBMIT);
    req.seqnum = cpu_to_be32(1);
    req.direction = cpu_to_be32(1);
    req.ep = cpu_to_be32(1);
    req.transfer_length = cpu_to_be32(8);
    req.number_of_packets = cpu_to_be32(1);
    vk_usbip_iso_packet_desc_t iso_req = {
        .offset = cpu_to_be32(0),
        .length = cpu_to_be32(8),
    };
    CHECK(send(cli1, (const char *)&req, sizeof(req), 0) == sizeof(req));
    CHECK(send(cli1, (const char *)&iso_req, sizeof(iso_req), 0) == sizeof(iso_req));

    /* Second connection during active session must be rejected immediately. */
    SOCKET cli2 = __connect_loopback(port);
    for (int i = 0; i < 30; i++) {
        __pump_eda_ms(10);
    }
    char probe = 0;
    int r2 = recv(cli2, &probe, 1, 0);
    CHECK(r2 <= 0);
    closesocket(cli2);

    /* Read RET_SUBMIT header (48) + payload (8) + iso_desc (16) = 72 bytes on cli1. */
    uint8_t rep_wire[72];
    int got = 0;
    while (got < (int)sizeof(rep_wire)) {
        __pump_eda_ms(10);
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(cli1, &rfds);
        struct timeval tv = { .tv_sec = 0, .tv_usec = 20000 };
        if (select(0, &rfds, NULL, NULL, &tv) > 0) {
            int n = recv(cli1, (char *)rep_wire + got, (int)sizeof(rep_wire) - got, 0);
            if (n <= 0) {
                break;
            }
            got += n;
        }
    }
    CHECK(got == (int)sizeof(rep_wire));
    CHECK(memcmp(rep_wire + 48, iso_payload, 8) == 0);
    vk_usbip_iso_packet_desc_t iso_rep;
    memcpy(&iso_rep, rep_wire + 56, sizeof(iso_rep));
    CHECK(be32_to_cpu(iso_rep.actual_length) == 8);

    /* Device disconnect triggers shutdown socket close + grace delay + session purge. */
    vk_usbip_usbd_disconnect(&usbd);
    for (int i = 0; i < 40 && (__g_win.server->is_connected || __g_win.server->is_closing); i++) {
        __pump_eda_ms(20);
    }
    CHECK(!__g_win.server->is_connected);
    CHECK(!__g_win.server->is_closing);
    closesocket(cli1);
    WSACleanup();

    vk_usbip_usbd_fini(&usbd);
    __pump_eda_ms(50);
    __env_destroy();
    CHECK(__g_win.alloc_cnt == __g_win.free_cnt);
    printf("[PASS] usbip_dcd_win_reject_extra_iso_and_close\n");
}

static void __test_abba_teardown_deadlock_stress(void)
{
    WSADATA wsa;
    CHECK(WSAStartup(MAKEWORD(2, 2), &wsa) == 0);

    for (int iter = 0; iter < 5; iter++) {
        uint16_t port = __pick_ephemeral_port();
        vk_usbip_dcd_t usbd;
        vk_usbip_dcd_param_t param;
        __env_reset(&usbd, &param, port);
        __g_win.cur_cfg.evthandler = __usbd_evthandler;
        __g_win.cur_cfg.param = &usbd;

        CHECK(vk_usbip_usbd_init(&usbd, &__g_win.cur_cfg) == VSF_ERR_NONE);
        __pump_eda_ms(30);
        vk_usbip_usbd_connect(&usbd);

        SOCKET cli = __connect_loopback(port);
        for (int i = 0; i < 30 && !__g_win.server->is_connected; i++) {
            __pump_eda_ms(5);
        }

        /* Tear down abruptly while RX thread is blocked in select/recv. */
        vk_usbip_usbd_fini(&usbd);
        __pump_eda_ms(30);
        closesocket(cli);
        __env_destroy();
        CHECK(__g_win.alloc_cnt == __g_win.free_cnt);
    }

    WSACleanup();
    printf("[PASS] usbip_dcd_win_abba_teardown_stress\n");
}

int main(void)
{
    __test_loopback_default_and_bind_any();
    __test_reject_extra_iso_tx_and_shutdown_close();
    __test_abba_teardown_deadlock_stress();
    printf("ALL VSF USBIP_DCD_WIN UNIT TESTS PASSED\n");
    return 0;
}
