#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT_BACKEND__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"
#include "lwip/tcpip.h"
#include "lwip/tcp.h"
#include "usb_unit_os.h"

/*============================ PROTOTYPES ====================================*/

extern void __vk_usbip_server_backend_init(vk_usbip_server_t *server);
extern void __vk_usbip_server_backend_fini(void);
extern void __vk_usbip_server_backend_close(void);
extern void __vk_usbip_server_backend_device_ready(bool ready);
extern void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size);
extern void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size);
extern void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb);

/*============================ TYPES =========================================*/

typedef struct mock_evt_item_t {
    vsf_evt_t evt;
    void *msg;
} mock_evt_item_t;

typedef struct mock_lwip_thread_t {
    vsf_eda_t eda;
    usb_unit_thread_t *os_thread;
    usb_unit_mutex_t *mtx;
    usb_unit_event_t *evt_sig;
    mock_evt_item_t q[32];
    int head;
    int tail;
    void *cur_msg;
    void (*fn)(void *);
    void *arg;
} mock_lwip_thread_t;

typedef struct mock_lwip_env_t {
    usb_unit_mutex_t *tcpip_mtx;
    usb_unit_mutex_t *state_mtx;

    mock_lwip_thread_t *lwip_thread;

    struct tcp_pcb listener;
    struct tcp_pcb client_pcb;
    struct tcp_pcb extra_pcb;

    int tcp_abort_cnt;
    int tcp_close_cnt;
    int tcp_write_cnt;
    int tcp_output_cnt;
    int fail_payload_remaining;
    bool block_on_err_mem;
    uint8_t tx_buf[16384];
    size_t tx_len;

    usb_unit_event_t *pending_tx_entered;

    vsf_evt_t server_evts[32];
    int server_evt_cnt;
    usb_unit_event_t *server_evt_sig;

    int done_urb_cnt;
    int free_urb_cnt;
    int pbuf_free_cnt;
    int alloc_cnt;
    int free_cnt;
} mock_lwip_env_t;

static mock_lwip_env_t __g_lwip;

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

/*============================ HEAP / EDA / DCD STUBS ========================*/

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    usb_unit_mutex_lock(__g_lwip.state_mtx);
    __g_lwip.alloc_cnt++;
    usb_unit_mutex_unlock(__g_lwip.state_mtx);
    return malloc(size ? size : 1);
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        usb_unit_mutex_lock(__g_lwip.state_mtx);
        __g_lwip.free_cnt++;
        usb_unit_mutex_unlock(__g_lwip.state_mtx);
        free(buffer);
    }
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    if (__g_lwip.lwip_thread != NULL && this_ptr == &__g_lwip.lwip_thread->eda) {
        mock_lwip_thread_t *t = __g_lwip.lwip_thread;
        usb_unit_mutex_lock(t->mtx);
        int idx = t->tail++ % 32;
        t->q[idx].evt = evt;
        t->q[idx].msg = NULL;
        usb_unit_mutex_unlock(t->mtx);
        usb_unit_event_set(t->evt_sig);
    } else {
        usb_unit_mutex_lock(__g_lwip.state_mtx);
        if (__g_lwip.server_evt_cnt < 32) {
            __g_lwip.server_evts[__g_lwip.server_evt_cnt++] = evt;
        }
        usb_unit_mutex_unlock(__g_lwip.state_mtx);
        usb_unit_event_set(__g_lwip.server_evt_sig);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    CHECK(__g_lwip.lwip_thread != NULL && this_ptr == &__g_lwip.lwip_thread->eda);
    mock_lwip_thread_t *t = __g_lwip.lwip_thread;
    usb_unit_mutex_lock(t->mtx);
    int idx = t->tail++ % 32;
    t->q[idx].evt = VSF_EVT_MESSAGE;
    t->q[idx].msg = msg;
    usb_unit_mutex_unlock(t->mtx);
    usb_unit_event_set(t->evt_sig);
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    CHECK(__g_lwip.lwip_thread != NULL);
    return __g_lwip.lwip_thread->cur_msg;
}

vsf_evt_t vsf_thread_wait(void)
{
    mock_lwip_thread_t *t = __g_lwip.lwip_thread;
    while (1) {
        usb_unit_mutex_lock(t->mtx);
        if (t->head < t->tail) {
            int idx = t->head++ % 32;
            vsf_evt_t evt = t->q[idx].evt;
            t->cur_msg = t->q[idx].msg;
            usb_unit_mutex_unlock(t->mtx);
            return evt;
        }
        usb_unit_mutex_unlock(t->mtx);
        usb_unit_event_wait(t->evt_sig, 0xFFFFFFFFu);
    }
}

void __vk_usbip_server_free_urb(vk_usbip_urb_t *urb)
{
    usb_unit_mutex_lock(__g_lwip.state_mtx);
    __g_lwip.free_urb_cnt++;
    usb_unit_mutex_unlock(__g_lwip.state_mtx);
    if (urb != NULL) {
        if (urb->dynmem.buffer != NULL) {
            vsf_heap_free(urb->dynmem.buffer);
        }
        if (urb->iso != NULL) {
            vsf_heap_free(urb->iso);
        }
        vsf_heap_free(urb);
    }
}

vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb)
{
    CHECK(server != NULL);
    if (server->is_closing) {
        __vk_usbip_server_free_urb(urb);
        return VSF_ERR_NONE;
    }
    usb_unit_mutex_lock(__g_lwip.state_mtx);
    __g_lwip.done_urb_cnt++;
    usb_unit_mutex_unlock(__g_lwip.state_mtx);
    __vk_usbip_server_free_urb(urb);
    return VSF_ERR_NONE;
}

/*============================ MOCK LWIP API =================================*/

void LOCK_TCPIP_CORE(void)
{
    usb_unit_mutex_lock(__g_lwip.tcpip_mtx);
}

void UNLOCK_TCPIP_CORE(void)
{
    usb_unit_mutex_unlock(__g_lwip.tcpip_mtx);
}

static void __lwip_thread_entry(void *arg)
{
    mock_lwip_thread_t *t = (mock_lwip_thread_t *)arg;
    t->fn(t->arg);
}

sys_thread_t sys_thread_new(const char *name, void (*thread)(void *arg), void *arg, int stacksize, int prio)
{
    (void)name;
    (void)stacksize;
    (void)prio;
    mock_lwip_thread_t *t = (mock_lwip_thread_t *)calloc(1, sizeof(*t));
    CHECK(t != NULL);
    t->mtx = usb_unit_mutex_create();
    t->evt_sig = usb_unit_event_create(false, false);
    t->fn = thread;
    t->arg = arg;
    __g_lwip.lwip_thread = t;
    t->os_thread = usb_unit_thread_create(__lwip_thread_entry, t);
    CHECK(t->os_thread != NULL);
    return t;
}

void pbuf_cat(struct pbuf *head, struct pbuf *tail)
{
    struct pbuf *cur = head;
    while (cur->next != NULL) {
        cur->tot_len = (u16_t)(cur->tot_len + tail->tot_len);
        cur = cur->next;
    }
    cur->tot_len = (u16_t)(cur->tot_len + tail->tot_len);
    cur->next = tail;
}

u16_t pbuf_copy_partial(const struct pbuf *p, void *dataptr, u16_t len, u16_t offset)
{
    u16_t copied = 0;
    uint8_t *dst = (uint8_t *)dataptr;
    while ((p != NULL) && (len > 0)) {
        if (offset < p->len) {
            u16_t avail = (u16_t)(p->len - offset);
            u16_t n = (avail < len) ? avail : len;
            memcpy(dst + copied, (const uint8_t *)p->payload + offset, n);
            copied = (u16_t)(copied + n);
            len = (u16_t)(len - n);
            offset = 0;
        } else {
            offset = (u16_t)(offset - p->len);
        }
        p = p->next;
    }
    return copied;
}

struct pbuf *pbuf_free_header(struct pbuf *q, u16_t size)
{
    while ((q != NULL) && (size > 0)) {
        if (size >= q->len) {
            struct pbuf *next = q->next;
            size = (u16_t)(size - q->len);
            free(q->payload);
            free(q);
            __g_lwip.pbuf_free_cnt++;
            q = next;
        } else {
            memmove(q->payload, (uint8_t *)q->payload + size, q->len - size);
            q->len = (u16_t)(q->len - size);
            q->tot_len = (u16_t)(q->tot_len - size);
            size = 0;
        }
    }
    return q;
}

u8_t pbuf_free(struct pbuf *p)
{
    u8_t cnt = 0;
    while (p != NULL) {
        struct pbuf *next = p->next;
        free(p->payload);
        free(p);
        __g_lwip.pbuf_free_cnt++;
        cnt++;
        p = next;
    }
    return cnt;
}

struct tcp_pcb *tcp_new(void)
{
    memset(&__g_lwip.listener, 0, sizeof(__g_lwip.listener));
    return &__g_lwip.listener;
}

err_t tcp_bind(struct tcp_pcb *pcb, const void *ipaddr, u16_t port)
{
    (void)ipaddr;
    pcb->port = port;
    return ERR_OK;
}

struct tcp_pcb *tcp_listen_with_backlog(struct tcp_pcb *pcb, u8_t backlog)
{
    (void)backlog;
    return pcb;
}

void tcp_arg(struct tcp_pcb *pcb, void *arg) { pcb->callback_arg = arg; }
void tcp_accept(struct tcp_pcb *pcb, tcp_accept_fn accept) { pcb->accept = accept; }
void tcp_accepted(struct tcp_pcb *pcb) { pcb->accepted = true; }
void tcp_recv(struct tcp_pcb *pcb, tcp_recv_fn recv) { pcb->recv = recv; }
void tcp_sent(struct tcp_pcb *pcb, tcp_sent_fn sent) { pcb->sent = sent; }
void tcp_err(struct tcp_pcb *pcb, tcp_err_fn err) { pcb->err = err; }
void tcp_recved(struct tcp_pcb *pcb, u16_t len) { (void)pcb; (void)len; }

err_t tcp_write(struct tcp_pcb *pcb, const void *dataptr, u16_t len, u8_t apiflags)
{
    (void)pcb;
    (void)apiflags;
    __g_lwip.tcp_write_cnt++;
    if ((len != 48) && (__g_lwip.fail_payload_remaining > 0)) {
        __g_lwip.fail_payload_remaining--;
        if (__g_lwip.block_on_err_mem) {
            usb_unit_event_set(__g_lwip.pending_tx_entered);
        }
        return ERR_MEM;
    }
    if ((__g_lwip.tx_len + len) <= sizeof(__g_lwip.tx_buf)) {
        memcpy(__g_lwip.tx_buf + __g_lwip.tx_len, dataptr, len);
        __g_lwip.tx_len += len;
    }
    return ERR_OK;
}

err_t tcp_output(struct tcp_pcb *pcb)
{
    (void)pcb;
    __g_lwip.tcp_output_cnt++;
    return ERR_OK;
}

err_t tcp_close(struct tcp_pcb *pcb)
{
    pcb->closed = true;
    __g_lwip.tcp_close_cnt++;
    return ERR_OK;
}

void tcp_abort(struct tcp_pcb *pcb)
{
    pcb->aborted = true;
    __g_lwip.tcp_abort_cnt++;
}

/*============================ TEST HELPERS ==================================*/

static struct pbuf *__make_pbuf(const void *data, u16_t len)
{
    struct pbuf *p = (struct pbuf *)calloc(1, sizeof(*p));
    CHECK(p != NULL);
    p->payload = malloc(len ? len : 1);
    CHECK(p->payload != NULL);
    memcpy(p->payload, data, len);
    p->len = len;
    p->tot_len = len;
    return p;
}

static vk_usbip_urb_t *__make_urb(uint32_t seq, bool is_in, uint32_t actual_len, uint8_t fill)
{
    vk_usbip_urb_t *urb = (vk_usbip_urb_t *)vsf_heap_malloc(sizeof(*urb));
    CHECK(urb != NULL);
    memset(urb, 0, sizeof(*urb));
    urb->req.seqnum = seq;
    urb->req.direction = is_in ? 1u : 0u;
    urb->rep.actual_length = cpu_to_be32(actual_len);
    if (is_in && (actual_len > 0)) {
        urb->dynmem.size = actual_len;
        urb->dynmem.buffer = (uint8_t *)vsf_heap_malloc(actual_len);
        CHECK(urb->dynmem.buffer != NULL);
        memset(urb->dynmem.buffer, fill, actual_len);
    }
    return urb;
}

static void __env_init(vk_usbip_server_t *server)
{
    memset(&__g_lwip, 0, sizeof(__g_lwip));
    memset(server, 0, sizeof(*server));
    server->port = 3240;
    __g_lwip.tcpip_mtx = usb_unit_mutex_create();
    __g_lwip.state_mtx = usb_unit_mutex_create();
    __g_lwip.server_evt_sig = usb_unit_event_create(false, false);
    __g_lwip.pending_tx_entered = usb_unit_event_create(true, false);
}

static void __env_cleanup(void)
{
    if (__g_lwip.lwip_thread != NULL) {
        usb_unit_thread_join_and_destroy(__g_lwip.lwip_thread->os_thread);
        usb_unit_event_destroy(__g_lwip.lwip_thread->evt_sig);
        usb_unit_mutex_destroy(__g_lwip.lwip_thread->mtx);
        free(__g_lwip.lwip_thread);
        __g_lwip.lwip_thread = NULL;
    }
    usb_unit_event_destroy(__g_lwip.pending_tx_entered);
    usb_unit_event_destroy(__g_lwip.server_evt_sig);
    usb_unit_mutex_destroy(__g_lwip.state_mtx);
    usb_unit_mutex_destroy(__g_lwip.tcpip_mtx);
}

static bool __wait_for_server_evt(vsf_evt_t expected, uint32_t timeout_ms)
{
    uint32_t elapsed = 0;
    while (elapsed < timeout_ms) {
        usb_unit_mutex_lock(__g_lwip.state_mtx);
        for (int i = 0; i < __g_lwip.server_evt_cnt; i++) {
            if (__g_lwip.server_evts[i] == expected) {
                usb_unit_mutex_unlock(__g_lwip.state_mtx);
                return true;
            }
        }
        usb_unit_mutex_unlock(__g_lwip.state_mtx);
        usb_unit_event_wait(__g_lwip.server_evt_sig, 20);
        elapsed += 20;
    }
    return false;
}

/*============================ TESTS =========================================*/

static void __test_teardown_uaf_and_late_callbacks(void)
{
    vk_usbip_server_t server;
    __env_init(&server);

    __vk_usbip_server_backend_init(&server);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE, 1000));
    CHECK(server.err == VSF_ERR_NONE);
    CHECK(__g_lwip.listener.accept != NULL);

    /* Accept a client PCB. */
    memset(&__g_lwip.client_pcb, 0, sizeof(__g_lwip.client_pcb));
    CHECK(__g_lwip.listener.accept(__g_lwip.listener.callback_arg, &__g_lwip.client_pcb, ERR_OK) == ERR_OK);
    CHECK(__g_lwip.client_pcb.accepted);
    CHECK(__g_lwip.client_pcb.recv != NULL);
    CHECK(__g_lwip.client_pcb.sent != NULL);
    CHECK(__g_lwip.client_pcb.err != NULL);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED, 1000));

    /* Save detached callback pointers before fini() clears them (backend may be freed async). */
    tcp_recv_fn saved_recv = __g_lwip.client_pcb.recv;
    tcp_sent_fn saved_sent = __g_lwip.client_pcb.sent;
    tcp_err_fn saved_err = __g_lwip.client_pcb.err;
    tcp_accept_fn saved_accept = __g_lwip.listener.accept;

    /* Queue an IN URB so it sits in backend->urb_list waiting for ACK. */
    vk_usbip_urb_t *urb = __make_urb(1, true, 16, 0x7E);
    __vk_usbip_server_backend_send_urb(urb);
    /* Wait until tcp_write has written 48 + 16 bytes. */
    for (int i = 0; i < 100; i++) {
        LOCK_TCPIP_CORE();
        size_t len = __g_lwip.tx_len;
        UNLOCK_TCPIP_CORE();
        if (len >= 64) {
            break;
        }
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lwip.tx_len == 64);

    /* Fini tears down backend, detaches callbacks, aborts work_pcb, frees pending URB safely. */
    server.is_closing = true;
    __vk_usbip_server_backend_device_ready(false);
    __vk_usbip_server_backend_fini();
    __vk_usbip_server_backend_fini();
    CHECK(__g_lwip.client_pcb.recv == NULL);
    CHECK(__g_lwip.client_pcb.sent == NULL);
    CHECK(__g_lwip.client_pcb.err == NULL);
    CHECK(__g_lwip.client_pcb.callback_arg == NULL);
    CHECK(__g_lwip.client_pcb.aborted);
    CHECK(__g_lwip.listener.closed);
    CHECK(__g_lwip.listener.accept == NULL);
    /* Pending URB must be freed directly via free_urb, NOT done_urb (server may be freed). */
    CHECK(__g_lwip.free_urb_cnt == 1);
    CHECK(__g_lwip.done_urb_cnt == 0);

    /* Simulate late lwIP callbacks arriving after fini with detached arg=NULL (must NOT UAF!). */
    memset(&server, 0xDD, sizeof(server));
    void *detached_arg = __g_lwip.client_pcb.callback_arg;
    CHECK(saved_sent(detached_arg, &__g_lwip.client_pcb, 48) == ERR_OK);
    struct pbuf *late_p = __make_pbuf("late", 4);
    CHECK(saved_recv(detached_arg, &__g_lwip.client_pcb, late_p, ERR_OK) == ERR_OK);
    CHECK(__g_lwip.pbuf_free_cnt == 1);
    saved_err(detached_arg, ERR_ABRT);
    memset(&__g_lwip.extra_pcb, 0, sizeof(__g_lwip.extra_pcb));
    CHECK(saved_accept(detached_arg, &__g_lwip.extra_pcb, ERR_OK) == ERR_ABRT);
    CHECK(__g_lwip.extra_pcb.aborted);

    __env_cleanup();
    CHECK(__g_lwip.alloc_cnt == __g_lwip.free_cnt);
    printf("[PASS] usbip_dcd_lwip_teardown_uaf_and_late_callbacks\n");
}

static void __test_pending_tx_retry_and_close_wakeup(void)
{
    vk_usbip_server_t server;
    __env_init(&server);

    __vk_usbip_server_backend_init(&server);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE, 1000));

    memset(&__g_lwip.client_pcb, 0, sizeof(__g_lwip.client_pcb));
    CHECK(__g_lwip.listener.accept(__g_lwip.listener.callback_arg, &__g_lwip.client_pcb, ERR_OK) == ERR_OK);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED, 1000));

    /* Part A: Pending TX retry succeeds when on_sent posts PEND_TX. */
    LOCK_TCPIP_CORE();
    __g_lwip.fail_payload_remaining = 1;
    __g_lwip.block_on_err_mem = true;
    usb_unit_event_reset(__g_lwip.pending_tx_entered);
    UNLOCK_TCPIP_CORE();

    vk_usbip_urb_t *urb_retry = __make_urb(10, true, 16, 0xA5);
    __vk_usbip_server_backend_send_urb(urb_retry);
    CHECK(usb_unit_event_wait(__g_lwip.pending_tx_entered, 1000));
    /* Wait briefly for backend->is_pending_tx to be set after UNLOCK_TCPIP_CORE(). */
    usb_unit_sleep_ms(10);
    LOCK_TCPIP_CORE();
    CHECK(__g_lwip.client_pcb.sent(__g_lwip.client_pcb.callback_arg, &__g_lwip.client_pcb, 1) == ERR_OK);
    UNLOCK_TCPIP_CORE();
    for (int i = 0; i < 100; i++) {
        LOCK_TCPIP_CORE();
        size_t len = __g_lwip.tx_len;
        UNLOCK_TCPIP_CORE();
        if (len >= 64) {
            break;
        }
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lwip.tx_len == 64);
    LOCK_TCPIP_CORE();
    CHECK(__g_lwip.client_pcb.sent(__g_lwip.client_pcb.callback_arg, &__g_lwip.client_pcb, 63) == ERR_OK);
    UNLOCK_TCPIP_CORE();
    CHECK(__g_lwip.done_urb_cnt == 1);

    /* Part B: Pending TX wait loop exits cleanly on fini() when blocked on ERR_MEM. */
    LOCK_TCPIP_CORE();
    __g_lwip.tx_len = 0;
    __g_lwip.fail_payload_remaining = 100;
    __g_lwip.block_on_err_mem = true;
    usb_unit_event_reset(__g_lwip.pending_tx_entered);
    UNLOCK_TCPIP_CORE();

    vk_usbip_urb_t *urb_close = __make_urb(11, true, 16, 0x5A);
    __vk_usbip_server_backend_send_urb(urb_close);
    CHECK(usb_unit_event_wait(__g_lwip.pending_tx_entered, 1000));
    usb_unit_sleep_ms(10);

    /* Test backend_close() triggers tcp_abort(work_pcb), then fini() breaks pending TX loop. */
    __vk_usbip_server_backend_close();
    CHECK(__g_lwip.client_pcb.aborted);
    server.is_closing = true;
    __vk_usbip_server_backend_fini();
    __env_cleanup();
    CHECK(__g_lwip.free_urb_cnt == 2);
    CHECK(__g_lwip.alloc_cnt == __g_lwip.free_cnt);

    /* Part C: Normal RX, URB TX, and raw backend_send. */
    __env_init(&server);
    __vk_usbip_server_backend_init(&server);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE, 1000));
    memset(&__g_lwip.client_pcb, 0, sizeof(__g_lwip.client_pcb));
    CHECK(__g_lwip.listener.accept(__g_lwip.listener.callback_arg, &__g_lwip.client_pcb, ERR_OK) == ERR_OK);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED, 1000));

    /* Test normal RX via on_recv + backend_recv. */
    uint8_t rx_wire[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t rx_dst[8] = { 0 };
    struct pbuf *rx_p = __make_pbuf(rx_wire, 8);
    CHECK(__g_lwip.client_pcb.recv(__g_lwip.client_pcb.callback_arg, &__g_lwip.client_pcb, rx_p, ERR_OK) == ERR_OK);
    __vk_usbip_server_backend_recv(rx_dst, 8);
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE, 1000));
    CHECK(memcmp(rx_dst, rx_wire, 8) == 0);

    /* Send URB -> on_sent completes -> done_urb_cnt == 1. */
    vk_usbip_urb_t *urb = __make_urb(2, true, 12, 0x3C);
    __vk_usbip_server_backend_send_urb(urb);
    for (int i = 0; i < 100; i++) {
        LOCK_TCPIP_CORE();
        size_t len = __g_lwip.tx_len;
        UNLOCK_TCPIP_CORE();
        if (len >= 60) {
            break;
        }
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_lwip.tx_len == 60);
    LOCK_TCPIP_CORE();
    CHECK(__g_lwip.client_pcb.sent(__g_lwip.client_pcb.callback_arg, &__g_lwip.client_pcb, 60) == ERR_OK);
    UNLOCK_TCPIP_CORE();
    CHECK(__g_lwip.done_urb_cnt == 1);

    /* Raw backend_send -> on_sent -> SEND_DONE. */
    uint8_t raw_tx[10] = { 9, 8, 7, 6, 5, 4, 3, 2, 1, 0 };
    __g_lwip.tx_len = 0;
    __vk_usbip_server_backend_send(raw_tx, sizeof(raw_tx));
    for (int i = 0; i < 100; i++) {
        LOCK_TCPIP_CORE();
        size_t len = __g_lwip.tx_len;
        UNLOCK_TCPIP_CORE();
        if (len >= sizeof(raw_tx)) {
            break;
        }
        usb_unit_sleep_ms(5);
    }
    LOCK_TCPIP_CORE();
    CHECK(__g_lwip.client_pcb.sent(__g_lwip.client_pcb.callback_arg, &__g_lwip.client_pcb, sizeof(raw_tx)) == ERR_OK);
    UNLOCK_TCPIP_CORE();
    CHECK(__wait_for_server_evt(VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE, 1000));

    __vk_usbip_server_backend_fini();
    __env_cleanup();
    CHECK(__g_lwip.alloc_cnt == __g_lwip.free_cnt);
    printf("[PASS] usbip_dcd_lwip_tx_rx_and_close\n");
}

int main(void)
{
    __test_teardown_uaf_and_late_callbacks();
    __test_pending_tx_retry_and_close_wakeup();
    printf("ALL VSF USBIP_DCD_LWIP UNIT TESTS PASSED\n");
    return 0;
}
