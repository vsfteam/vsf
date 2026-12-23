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
#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT

#include "usbip_e2e_harness.h"

#ifndef __WIN__
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#if !defined(__WIN__) && !defined(MSG_NOSIGNAL)
#define MSG_NOSIGNAL 0
#endif

#define __USBIP_E2E_ERR(...)                   \
    do {                                       \
        fprintf(stderr, "USBIP-E2E FAIL: ");   \
        fprintf(stderr, __VA_ARGS__);          \
        fprintf(stderr, "\n");                 \
        fflush(stderr);                        \
    } while (0)

/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/

static vk_usbip_dcd_param_t __usbip_e2e_dcd_param = {
    .port = 3240u,
};

static vk_usbip_dcd_t __usbip_e2e_dcd = {
    .param = &__usbip_e2e_dcd_param,
};

static usbip_e2e_t *__usbip_e2e_active = NULL;

vsf_usb_dc_from_usbip_ip(0, __usbip_e2e_dcd, VSF_USB_DC0)

/*============================ GLOBAL VARIABLES ==============================*/

const uint8_t usbip_e2e_std_lanid[4] = { 4u, USB_DT_STRING, 0x09u, 0x04u };
const uint8_t usbip_e2e_std_vendor[8] = { 8u, USB_DT_STRING, 'V', 0u, 'S', 0u, 'F', 0u };
const uint8_t usbip_e2e_std_product[16] = {
    16u, USB_DT_STRING, 'E', 0u, '2', 0u, 'E', 0u, ' ', 0u, 'D', 0u, 'e', 0u, 'v', 0u,
};

/*============================ IMPLEMENTATION ================================*/

#ifndef USBIP_E2E_CUSTOM_VSF_HOOKS

void usbip_e2e_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

#if VSF_USE_HEAP == DISABLED
void *vsf_heap_malloc(unsigned int size)
{
    return calloc(1u, (size > 0u) ? size : 1u);
}

void vsf_heap_free(void *buffer)
{
    free(buffer);
}
#endif

bool vsf_driver_init(void)
{
    return true;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    VSF_UNUSED_PARAM(level);
    VSF_UNUSED_PARAM(format);
    return 0;
}

vsf_err_t vsf_usbd_notify_user(vk_usbd_dev_t *dev, usb_evt_t evt, void *param)
{
    usbip_e2e_t *e2e = __usbip_e2e_active;
    if ((e2e != NULL) && (dev == &e2e->dev)) {
        if (evt == USB_ON_SUSPEND) {
            e2e->suspended = true;
        } else if ((evt == USB_ON_RESUME) || (evt == USB_ON_RESET) || (evt == USB_ON_DETACH)) {
            e2e->suspended = false;
        }
        if (e2e->cfg.on_usbd_evt != NULL) {
            e2e->cfg.on_usbd_evt(e2e, evt, param, e2e->cfg.user_ctx);
        }
    } else {
        VSF_UNUSED_PARAM(param);
    }
    return VSF_ERR_NONE;
}

#endif /* !USBIP_E2E_CUSTOM_VSF_HOOKS */

static void __usbip_e2e_lock(usbip_e2e_t *e2e)
{
#ifdef __WIN__
    EnterCriticalSection(&e2e->lock);
#else
    pthread_mutex_lock(&e2e->lock);
#endif
}

static void __usbip_e2e_unlock(usbip_e2e_t *e2e)
{
#ifdef __WIN__
    LeaveCriticalSection(&e2e->lock);
#else
    pthread_mutex_unlock(&e2e->lock);
#endif
}

static bool __usbip_e2e_is_kernel_stopped(usbip_e2e_t *e2e)
{
    __usbip_e2e_lock(e2e);
    bool stopped = e2e->kernel_stopped;
    __usbip_e2e_unlock(e2e);
    return stopped;
}

void usbip_e2e_sleep_ms(uint32_t ms)
{
#ifdef __WIN__
    Sleep(ms);
#else
    usleep(ms * 1000u);
#endif
}

static void __usbip_e2e_close_sock(usbip_e2e_sock_t sock)
{
    if (sock == USBIP_E2E_INVALID_SOCK) {
        return;
    }
#ifdef __WIN__
    closesocket(sock);
#else
    close(sock);
#endif
}

uint16_t usbip_e2e_pick_free_port(void)
{
    usbip_e2e_sock_t probe = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    VSF_ASSERT(probe != USBIP_E2E_INVALID_SOCK);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0u;
    int rc = bind(probe, (const struct sockaddr *)&addr, sizeof(addr));
    VSF_ASSERT(0 == rc);

#ifdef __WIN__
    int addr_len = (int)sizeof(addr);
#else
    socklen_t addr_len = (socklen_t)sizeof(addr);
#endif
    rc = getsockname(probe, (struct sockaddr *)&addr, &addr_len);
    VSF_ASSERT(0 == rc);
    uint16_t port = ntohs(addr.sin_port);
    __usbip_e2e_close_sock(probe);
    return port;
}

static void __usbip_e2e_config_sock(usbip_e2e_sock_t sock, uint32_t timeout_ms)
{
    int nodelay = 1;
    (void)setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));
#ifdef __WIN__
    DWORD tv = timeout_ms;
    (void)setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
    (void)setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv));
#else
    struct timeval tv;
    tv.tv_sec = (long)(timeout_ms / 1000u);
    tv.tv_usec = (long)((timeout_ms % 1000u) * 1000u);
    (void)setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

bool usbip_e2e_connect(usbip_e2e_t *e2e)
{
    if (e2e == NULL) {
        return false;
    }
    usbip_e2e_disconnect(e2e);

    uint32_t timeout_ms = (e2e->cfg.sock_timeout_ms > 0u) ? e2e->cfg.sock_timeout_ms : USBIP_E2E_SOCK_TIMEOUT_MS;
    for (uint32_t attempt = 0u; attempt < 100u; attempt++) {
        usbip_e2e_sock_t sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == USBIP_E2E_INVALID_SOCK) {
            usbip_e2e_sleep_ms(20u);
            continue;
        }
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(e2e->tcp_port);

        int rc;
        do {
            rc = connect(sock, (const struct sockaddr *)&addr, sizeof(addr));
        } while ((rc != 0) &&
#ifndef __WIN__
                 (errno == EINTR)
#else
                 false
#endif
        );
        if (rc == 0) {
            __usbip_e2e_config_sock(sock, timeout_ms);
            e2e->sock = sock;
            return true;
        }
        __usbip_e2e_close_sock(sock);
        usbip_e2e_sleep_ms(20u);
    }
    __USBIP_E2E_ERR("TCP connect timed out on port %u", e2e->tcp_port);
    return false;
}

void usbip_e2e_disconnect(usbip_e2e_t *e2e)
{
    if ((e2e != NULL) && (e2e->sock != USBIP_E2E_INVALID_SOCK)) {
        __usbip_e2e_close_sock(e2e->sock);
        e2e->sock = USBIP_E2E_INVALID_SOCK;
    }
}

bool usbip_e2e_send_all(usbip_e2e_sock_t sock, const uint8_t *buf, size_t len)
{
    size_t sent = 0u;
    while (sent < len) {
#ifdef __WIN__
        int n = send(sock, (const char *)(buf + sent), (int)(len - sent), 0);
        if (n <= 0) {
            return false;
        }
#else
        ssize_t n = send(sock, buf + sent, len - sent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (n == 0) {
            return false;
        }
#endif
        sent += (size_t)n;
    }
    return true;
}

bool usbip_e2e_recv_all(usbip_e2e_sock_t sock, uint8_t *buf, size_t len)
{
    size_t got = 0u;
    while (got < len) {
#ifdef __WIN__
        int n = recv(sock, (char *)(buf + got), (int)(len - got), 0);
        if (n <= 0) {
            return false;
        }
#else
        ssize_t n = recv(sock, buf + got, len - got, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (n == 0) {
            return false;
        }
#endif
        got += (size_t)n;
    }
    return true;
}

void usbip_e2e_send_cmd_sync(usbip_e2e_t *e2e, uint32_t cmd)
{
    __usbip_e2e_lock(e2e);
    e2e->pending_cmd = cmd;
    uint32_t target = ++e2e->cmd_seq;
    __usbip_e2e_unlock(e2e);

    for (uint32_t i = 0u; i < 1000u; i++) {
        __usbip_e2e_lock(e2e);
        uint32_t ack = e2e->cmd_ack;
        __usbip_e2e_unlock(e2e);
        if (ack >= target) {
            return;
        }
        usbip_e2e_sleep_ms(2u);
    }
}

bool usbip_e2e_verify_suspend_resume(usbip_e2e_t *e2e)
{
    uint32_t before_sus = e2e->suspend_count;
    uint32_t before_res = e2e->resume_count;

    usbip_e2e_send_cmd_sync(e2e, USBIP_E2E_CMD_SUSPEND);
    for (uint32_t i = 0u; (i < 50u) && !e2e->last_suspended_state; i++) {
        usbip_e2e_sleep_ms(2u);
    }
    if ((e2e->suspend_count != (before_sus + 1u)) || !e2e->last_suspended_state) {
        __USBIP_E2E_ERR("suspend verification failed");
        return false;
    }

    usbip_e2e_send_cmd_sync(e2e, USBIP_E2E_CMD_RESUME);
    for (uint32_t i = 0u; (i < 50u) && e2e->last_suspended_state; i++) {
        usbip_e2e_sleep_ms(2u);
    }
    if ((e2e->resume_count != (before_res + 1u)) || e2e->last_suspended_state) {
        __USBIP_E2E_ERR("resume verification failed");
        return false;
    }
    return true;
}

bool usbip_e2e_verify_hotplug(usbip_e2e_t *e2e, usbip_e2e_desc_summary_t *sum)
{
    usbip_e2e_disconnect(e2e);
    usbip_e2e_sleep_ms(120u);
    bool ok = usbip_e2e_attach(e2e, sum);
    usbip_e2e_disconnect(e2e);
    return ok;
}

static void __usbip_e2e_handle_cmd(usbip_e2e_t *e2e, uint32_t cmd)
{
    switch (cmd) {
    case USBIP_E2E_CMD_SUSPEND:
        if (e2e->dcd->callback.evthandler != NULL) {
            e2e->dcd->callback.evthandler(e2e->dcd->callback.param, USB_ON_SUSPEND, 0);
        }
        e2e->suspend_count++;
        e2e->last_suspended_state = e2e->suspended;
        break;
    case USBIP_E2E_CMD_RESUME:
        if (e2e->dcd->callback.evthandler != NULL) {
            e2e->dcd->callback.evthandler(e2e->dcd->callback.param, USB_ON_RESUME, 0);
        }
        e2e->resume_count++;
        e2e->last_suspended_state = e2e->suspended;
        break;
    case USBIP_E2E_CMD_QUIT:
        e2e->quit_requested = true;
        break;
    case USBIP_E2E_CMD_NONE:
        break;
    default:
        if (e2e->cfg.on_cmd != NULL) {
            e2e->cfg.on_cmd(e2e, cmd, e2e->cfg.user_ctx);
        }
        break;
    }
}

static void __usbip_e2e_poll_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    usbip_e2e_t *e2e = vsf_container_of(eda, usbip_e2e_t, poll_teda.use_as__vsf_eda_t);

    switch (evt) {
    case VSF_EVT_INIT:
        __usbip_e2e_dcd_param.port = e2e->tcp_port;
        e2e->dcd = &__usbip_e2e_dcd;
        e2e->dev.drv = &VSF_USB_DC0;
        if (e2e->cfg.on_init != NULL) {
            e2e->cfg.on_init(e2e, &e2e->dev, e2e->cfg.user_ctx);
        }
        vk_usbd_init(&e2e->dev);
        vk_usbd_connect(&e2e->dev);
        vsf_teda_set_timer_ms(20u);
        break;
    case VSF_EVT_TIMER: {
        if (!e2e->ready) {
            e2e->ready = true;
        }
        uint32_t cmd = USBIP_E2E_CMD_NONE;
        uint32_t ack_seq = 0u;
        __usbip_e2e_lock(e2e);
        if (e2e->pending_cmd != USBIP_E2E_CMD_NONE) {
            cmd = e2e->pending_cmd;
            e2e->pending_cmd = USBIP_E2E_CMD_NONE;
            ack_seq = e2e->cmd_seq;
        }
        __usbip_e2e_unlock(e2e);

        __usbip_e2e_handle_cmd(e2e, cmd);

        if (ack_seq != 0u) {
            __usbip_e2e_lock(e2e);
            e2e->cmd_ack = ack_seq;
            __usbip_e2e_unlock(e2e);
        }

        if (e2e->quit_requested) {
            if (e2e->cfg.on_fini != NULL) {
                e2e->cfg.on_fini(e2e, e2e->cfg.user_ctx);
            }
            vk_usbd_disconnect(&e2e->dev);
            vk_usbd_fini(&e2e->dev);
            __usbip_e2e_lock(e2e);
            e2e->kernel_stopped = true;
            __usbip_e2e_unlock(e2e);
            return;
        }

        e2e->last_suspended_state = e2e->suspended;
        if (!e2e->suspended && (e2e->cfg.on_poll != NULL)) {
            e2e->cfg.on_poll(e2e, e2e->cfg.user_ctx);
        }
        uint32_t poll_ms = (e2e->cfg.poll_interval_ms > 0u) ? e2e->cfg.poll_interval_ms : USBIP_E2E_POLL_INTERVAL_MS;
        vsf_teda_set_timer_ms(poll_ms);
        break;
    }
    default:
        break;
    }
}

static void __usbip_e2e_run_kernel(usbip_e2e_t *e2e)
{
    __vsf_kernel_os_start();
    e2e->poll_teda.fn.evthandler = __usbip_e2e_poll_evthandler;
    vsf_err_t err = vsf_teda_init(&e2e->poll_teda, vsf_prio_0);
    VSF_ASSERT(VSF_ERR_NONE == err);

    while (!__usbip_e2e_is_kernel_stopped(e2e)) {
        __vsf_kernel_os_run_priority(vsf_prio_0);
        if (__usbip_e2e_is_kernel_stopped(e2e)) {
            break;
        }
        vsf_arch_sleep(0);
    }
}

#ifdef __WIN__
static DWORD WINAPI __usbip_e2e_kernel_thread(LPVOID param)
{
    __usbip_e2e_run_kernel((usbip_e2e_t *)param);
    return 0;
}
#else
static void *__usbip_e2e_kernel_thread(void *param)
{
    __usbip_e2e_run_kernel((usbip_e2e_t *)param);
    return NULL;
}
#endif

bool usbip_e2e_start(usbip_e2e_t *e2e, const usbip_e2e_cfg_t *cfg)
{
    if ((e2e == NULL) || (cfg == NULL)) {
        return false;
    }
    memset(e2e, 0, sizeof(*e2e));
    e2e->cfg = *cfg;
    e2e->sock = USBIP_E2E_INVALID_SOCK;
    __usbip_e2e_active = e2e;

#ifdef __WIN__
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return false;
    }
    InitializeCriticalSection(&e2e->lock);
#else
    pthread_mutex_init(&e2e->lock, NULL);
#endif

    e2e->tcp_port = usbip_e2e_pick_free_port();
    e2e->started = true;

#ifdef __WIN__
    e2e->kernel_thread = CreateThread(NULL, 0, __usbip_e2e_kernel_thread, e2e, 0, NULL);
    if (e2e->kernel_thread == NULL) {
        e2e->started = false;
        DeleteCriticalSection(&e2e->lock);
        return false;
    }
#else
    if (pthread_create(&e2e->kernel_thread, NULL, __usbip_e2e_kernel_thread, e2e) != 0) {
        e2e->started = false;
        pthread_mutex_destroy(&e2e->lock);
        return false;
    }
#endif

    for (uint32_t i = 0u; (i < 500u) && !e2e->ready; i++) {
        usbip_e2e_sleep_ms(5u);
    }
    if (!e2e->ready) {
        __USBIP_E2E_ERR("server never became ready");
        return false;
    }
    return true;
}

void usbip_e2e_stop(usbip_e2e_t *e2e)
{
    if ((e2e == NULL) || !e2e->started) {
        return;
    }
    usbip_e2e_disconnect(e2e);
    for (uint32_t i = 0u; (i < 200u) && !e2e->ready; i++) {
        usbip_e2e_sleep_ms(5u);
    }
    usbip_e2e_send_cmd_sync(e2e, USBIP_E2E_CMD_QUIT);
    for (uint32_t i = 0u; (i < 100u) && !__usbip_e2e_is_kernel_stopped(e2e); i++) {
        usbip_e2e_sleep_ms(2u);
    }

#ifdef __WIN__
    if (e2e->kernel_thread != NULL) {
        WaitForSingleObject(e2e->kernel_thread, 2000u);
        CloseHandle(e2e->kernel_thread);
        e2e->kernel_thread = NULL;
    }
    DeleteCriticalSection(&e2e->lock);
    WSACleanup();
#else
    pthread_join(e2e->kernel_thread, NULL);
    pthread_mutex_destroy(&e2e->lock);
#endif

    e2e->started = false;
    if (__usbip_e2e_active == e2e) {
        __usbip_e2e_active = NULL;
    }
}
