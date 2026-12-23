/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#define __VSF_USBIP_DCD_CLASS_IMPLEMENT_BACKEND__
#include "../vsf_usbip_dcd.h"

#if     VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_USBIP == ENABLED      \
    &&  VSF_USBIP_DCD_CFG_BACKEND == VSF_USBIP_DCD_CFG_BACKEND_WIN

#include <Windows.h>
#include <stdlib.h>

/*============================ MACROS ========================================*/

#define VSF_USBIP_WIN_DISCONNECT_GRACE_MS 100u

/*============================ MACROFIED FUNCTIONS ===========================*/


/*============================ TYPES =========================================*/

typedef struct vk_usbip_server_backend_irq_thread_t {
    implement(vsf_arch_irq_thread_t);
    vsf_arch_irq_request_t irq_request;
    vsf_mem_t mem;
} vk_usbip_server_backend_irq_thread_t;

typedef struct vk_usbip_server_backend_t {
    vk_usbip_server_t *server;
    uint16_t port;

    CRITICAL_SECTION sock_lock;
    CRITICAL_SECTION rx_io_lock;
    CRITICAL_SECTION tx_io_lock;
    SOCKET listener_socket;
    SOCKET socket;
    SOCKET wakeup_rd;
    SOCKET wakeup_wr;
    bool wsa_started;

    vk_usbip_server_backend_irq_thread_t rx;
    vk_usbip_server_backend_irq_thread_t tx;
    vsf_arch_irq_request_t tx_stopped;
    vsf_arch_irq_request_t session_closed;
    HANDLE stop_event;
    bool tx_stop_requested;
    bool close_requested;
    volatile LONG device_up;
    volatile LONG stop_requested;
    volatile LONG refcnt;
    vsf_dlist_t urb_done_list;
} vk_usbip_server_backend_t;

/*============================ PROTOTYPES ====================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

static vk_usbip_server_backend_t *__vk_usbip_server_backend;
/*============================ IMPLEMENTATION ================================*/

#pragma comment(lib,"WS2_32.lib")

static bool __vk_usbip_server_backend_stopping(vk_usbip_server_backend_t *backend)
{
    return 0 != InterlockedCompareExchange(&backend->stop_requested, 0, 0);
}

static void __vk_usbip_server_backend_close_raw_sock(SOCKET sock, bool abortive)
{
    if (INVALID_SOCKET == sock) {
        return;
    }
    if (abortive) {
        struct linger linger_opt = {
            .l_onoff = 1,
            .l_linger = 0,
        };
        setsockopt(sock, SOL_SOCKET, SO_LINGER, (const char *)&linger_opt, sizeof(linger_opt));
    }
    closesocket(sock);
}

static bool __vk_usbip_server_backend_wakeup_rx(vk_usbip_server_backend_t *backend)
{
    EnterCriticalSection(&backend->sock_lock);
    SOCKET wakeup_wr = backend->wakeup_wr;
    LeaveCriticalSection(&backend->sock_lock);
    return (INVALID_SOCKET != wakeup_wr) && (1 == send(wakeup_wr, "", 1, 0));
}

static void __vk_usbip_server_backend_drain_wakeup(vk_usbip_server_backend_t *backend)
{
    EnterCriticalSection(&backend->sock_lock);
    SOCKET wakeup_rd = backend->wakeup_rd;
    LeaveCriticalSection(&backend->sock_lock);
    if (INVALID_SOCKET != wakeup_rd) {
        char ignored;
        while (recvfrom(wakeup_rd, &ignored, 1, 0, NULL, NULL) > 0) {
        }
    }
}

static void __vk_usbip_server_backend_shutdown_sock(vk_usbip_server_backend_t *backend)
{
    EnterCriticalSection(&backend->sock_lock);
    SOCKET sock = backend->socket;
    if (INVALID_SOCKET != sock) {
        shutdown(sock, 2);
    }
    LeaveCriticalSection(&backend->sock_lock);
}

static void __vk_usbip_server_backend_close_sock(vk_usbip_server_backend_t *backend)
{
    EnterCriticalSection(&backend->sock_lock);
    SOCKET sock = backend->socket;
    backend->socket = INVALID_SOCKET;
    LeaveCriticalSection(&backend->sock_lock);
    __vk_usbip_server_backend_close_raw_sock(sock, __vk_usbip_server_backend_stopping(backend));
}

static void __vk_usbip_server_backend_close_listener(vk_usbip_server_backend_t *backend)
{
    EnterCriticalSection(&backend->sock_lock);
    SOCKET listener = backend->listener_socket;
    backend->listener_socket = INVALID_SOCKET;
    LeaveCriticalSection(&backend->sock_lock);
    if (INVALID_SOCKET != listener) {
        closesocket(listener);
    }
}

static void __vk_usbip_server_backend_release(vk_usbip_server_backend_t *backend)
{
    if (0 == InterlockedDecrement(&backend->refcnt)) {
        __vk_usbip_server_backend_close_sock(backend);
        __vk_usbip_server_backend_close_listener(backend);
        if (INVALID_SOCKET != backend->wakeup_rd) {
            closesocket(backend->wakeup_rd);
        }
        if (INVALID_SOCKET != backend->wakeup_wr) {
            closesocket(backend->wakeup_wr);
        }
        if (backend->wsa_started) {
            WSACleanup();
        }
        if (backend->stop_event != NULL) {
            CloseHandle(backend->stop_event);
        }
        __vsf_arch_irq_request_fini(&backend->tx_stopped);
        __vsf_arch_irq_request_fini(&backend->session_closed);
        __vsf_arch_irq_request_fini(&backend->rx.irq_request);
        __vsf_arch_irq_request_fini(&backend->tx.irq_request);
        DeleteCriticalSection(&backend->tx_io_lock);
        DeleteCriticalSection(&backend->rx_io_lock);
        DeleteCriticalSection(&backend->sock_lock);
        free(backend);
    }
}

// 会话期内到达的多余导入连接一律当场拒掉, 见 docs/host-runtime/usbip-transport.md §10.3.1
static void __vk_usbip_server_backend_reject_extra(vk_usbip_server_backend_t *backend)
{
    EnterCriticalSection(&backend->sock_lock);
    SOCKET listener = backend->listener_socket;
    LeaveCriticalSection(&backend->sock_lock);
    if (INVALID_SOCKET == listener) {
        return;
    }

    SOCKADDR_IN remote;
    int len = sizeof(remote);
    SOCKET extra = accept(listener, (SOCKADDR *)&remote, &len);
    if (INVALID_SOCKET != extra) {
        __vk_usbip_server_backend_close_raw_sock(extra, true);
    }
}

static int __vk_usbip_server_backend_session_recv(vk_usbip_server_backend_t *backend, char *buffer, int want_size)
{
    while (true) {
        if (__vk_usbip_server_backend_stopping(backend)) {
            return -2;
        }
        EnterCriticalSection(&backend->sock_lock);
        SOCKET sock = backend->socket;
        SOCKET listener = backend->listener_socket;
        SOCKET wakeup_rd = backend->wakeup_rd;
        LeaveCriticalSection(&backend->sock_lock);
        if (INVALID_SOCKET == sock) {
            return -1;
        }

        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);
        if (INVALID_SOCKET != listener) {
            FD_SET(listener, &readfds);
        }
        if (INVALID_SOCKET != wakeup_rd) {
            FD_SET(wakeup_rd, &readfds);
        }

        if (SOCKET_ERROR == select(0, &readfds, NULL, NULL, NULL)) {
            return -1;
        }
        if (__vk_usbip_server_backend_stopping(backend)) {
            return -2;
        }
        if ((INVALID_SOCKET != wakeup_rd) && FD_ISSET(wakeup_rd, &readfds)) {
            char ignored;
            while (recvfrom(wakeup_rd, &ignored, 1, 0, NULL, NULL) > 0) {
            }
            return -2;
        }
        if ((INVALID_SOCKET != listener) && FD_ISSET(listener, &readfds)) {
            __vk_usbip_server_backend_reject_extra(backend);
        }
        if (FD_ISSET(sock, &readfds)) {
            return recv(sock, buffer, want_size, 0);
        }
    }
}

static void __vk_usbip_server_backend_thread_rx(void *arg)
{
    vk_usbip_server_backend_irq_thread_t *irq_thread = (vk_usbip_server_backend_irq_thread_t *)arg;
    vsf_arch_irq_request_t *irq_request = &irq_thread->irq_request;
    vk_usbip_server_backend_t *backend = vsf_container_of(irq_thread, vk_usbip_server_backend_t, rx);

    __vsf_arch_irq_set_background(&irq_thread->use_as__vsf_arch_irq_thread_t);

    while (!__vk_usbip_server_backend_stopping(backend)) {
        bool accepted = false;
        bool fatal = false;

        EnterCriticalSection(&backend->rx_io_lock);
        if (!__vk_usbip_server_backend_stopping(backend)) {
            EnterCriticalSection(&backend->sock_lock);
            SOCKET cur_listener = backend->listener_socket;
            SOCKET wakeup_rd = backend->wakeup_rd;
            LeaveCriticalSection(&backend->sock_lock);
            if (INVALID_SOCKET == cur_listener) {
                fatal = true;
            } else {
                fd_set readfds;
                FD_ZERO(&readfds);
                FD_SET(cur_listener, &readfds);
                if (INVALID_SOCKET != wakeup_rd) {
                    FD_SET(wakeup_rd, &readfds);
                }
                if (SOCKET_ERROR == select(0, &readfds, NULL, NULL, NULL)) {
                    fatal = true;
                } else {
                    if ((INVALID_SOCKET != wakeup_rd) && FD_ISSET(wakeup_rd, &readfds)) {
                        char ignored;
                        while (recvfrom(wakeup_rd, &ignored, 1, 0, NULL, NULL) > 0) {
                        }
                    }
                    if (!__vk_usbip_server_backend_stopping(backend) && FD_ISSET(cur_listener, &readfds)) {
                        SOCKADDR_IN remote;
                        int len = sizeof(remote);
                        SOCKET client = accept(cur_listener, (SOCKADDR *)&remote, &len);
                        if (INVALID_SOCKET != client) {
                            unsigned long blocking = 0;
                            int no_delay = 1;
                            if ((SOCKET_ERROR == ioctlsocket(client, FIONBIO, &blocking)) ||
                                (SOCKET_ERROR == setsockopt(client, IPPROTO_TCP, TCP_NODELAY,
                                                            (const char *)&no_delay, sizeof(no_delay)))) {
                                __vk_usbip_server_backend_close_raw_sock(client, true);
                                fatal = true;
                            } else {
                                EnterCriticalSection(&backend->sock_lock);
                                if (__vk_usbip_server_backend_stopping(backend)) {
                                    LeaveCriticalSection(&backend->sock_lock);
                                    __vk_usbip_server_backend_close_raw_sock(client, true);
                                } else {
                                    backend->socket = client;
                                    LeaveCriticalSection(&backend->sock_lock);
                                    accepted = true;
                                }
                            }
                        } else if (WSAEWOULDBLOCK != WSAGetLastError()) {
                            fatal = true;
                        }
                    }
                }
            }
        }
        LeaveCriticalSection(&backend->rx_io_lock);

        if (fatal || __vk_usbip_server_backend_stopping(backend)) {
            break;
        }
        if (!accepted) {
            continue;
        }

        while ((0 == InterlockedCompareExchange(&backend->device_up, 0, 0)) &&
               !__vk_usbip_server_backend_stopping(backend)) {
            if (backend->stop_event != NULL) {
                WaitForSingleObject(backend->stop_event, 5);
            } else {
                Sleep(5);
            }
        }
        if (__vk_usbip_server_backend_stopping(backend)) {
            break;
        }

        EnterCriticalSection(&backend->rx_io_lock);
        if (!__vk_usbip_server_backend_stopping(backend)) {
            __vk_usbip_server_backend_drain_wakeup(backend);
        }
        LeaveCriticalSection(&backend->rx_io_lock);
        if (__vk_usbip_server_backend_stopping(backend)) {
            break;
        }

        bool connected_posted = false;
        if (!__vk_usbip_server_backend_stopping(backend)) {
            __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                if ((backend->server != NULL) && !__vk_usbip_server_backend_stopping(backend)) {
                    backend->close_requested = false;
                    vsf_eda_post_evt(&backend->server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
                    connected_posted = true;
                }
            __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
        }
        if (!connected_posted) {
            if (!__vk_usbip_server_backend_stopping(backend)) {
                __vk_usbip_server_backend_close_sock(backend);
            }
            break;
        }

        while (!__vk_usbip_server_backend_stopping(backend)) {
            __vsf_arch_irq_request_pend(irq_request);
            if (__vk_usbip_server_backend_stopping(backend)) {
                break;
            }

            if (NULL == irq_thread->mem.buffer) {
                bool should_close = false;
                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    should_close = (NULL == backend->server) || backend->server->is_closing
                        || __vk_usbip_server_backend_stopping(backend);
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
                if (!should_close) {
                    continue;
                }
            close_session:
                if (__vk_usbip_server_backend_stopping(backend)) {
                    break;
                }
                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    if (!__vk_usbip_server_backend_stopping(backend)) {
                        if (backend->server != NULL) {
                            backend->server->is_connected = false;
                            backend->server->is_closing = true;
                        }
                        backend->tx_stop_requested = true;
                        irq_thread->mem.buffer = NULL;
                        irq_thread->mem.size = 0;
                        __vk_usbip_server_backend_shutdown_sock(backend);
                        __vk_usbip_server_backend_drain_wakeup(backend);
                        __vsf_arch_irq_request_send(&backend->tx.irq_request);
                    }
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
                if (!__vk_usbip_server_backend_stopping(backend)) {
                    __vsf_arch_irq_request_pend(&backend->tx_stopped);
                }
                if (!__vk_usbip_server_backend_stopping(backend)) {
                    __vk_usbip_server_backend_close_sock(backend);
                }
                break;
            } else {
                int want_size = 0;
                EnterCriticalSection(&backend->rx_io_lock);
                if (!__vk_usbip_server_backend_stopping(backend)) {
                    want_size = (int)irq_thread->mem.size;
                    char *buffer = (char *)irq_thread->mem.buffer;
                    while ((want_size > 0) && !__vk_usbip_server_backend_stopping(backend)) {
                        int ret = __vk_usbip_server_backend_session_recv(backend, buffer, want_size);
                        if (ret <= 0) {
                            break;
                        }
                        want_size -= ret;
                        buffer += ret;
                    }
                }
                LeaveCriticalSection(&backend->rx_io_lock);
                if (__vk_usbip_server_backend_stopping(backend)) {
                    break;
                }
                if (want_size > 0) {
                    goto close_session;
                }
            }

            if (__vk_usbip_server_backend_stopping(backend)) {
                break;
            }
            __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                if ((backend->server != NULL) && !__vk_usbip_server_backend_stopping(backend)) {
                    if (irq_thread->mem.size > 0) {
                        __vk_usbip_server_trace_rx(irq_thread->mem.buffer, irq_thread->mem.size);
                    }
                    irq_thread->mem.buffer = NULL;
                    irq_thread->mem.size = 0;
                    vsf_eda_post_evt(&backend->server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
                }
            __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
        }

        if (__vk_usbip_server_backend_stopping(backend)) {
            break;
        }
        __vk_usbip_server_backend_close_sock(backend);
        __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
            if ((backend->server != NULL) && !__vk_usbip_server_backend_stopping(backend)) {
                vsf_eda_post_evt(&backend->server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED);
            }
        __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
        if (!__vk_usbip_server_backend_stopping(backend)) {
            __vsf_arch_irq_request_pend(&backend->session_closed);
        }
    }

    if (!__vk_usbip_server_backend_stopping(backend)) {
        __vk_usbip_server_backend_close_sock(backend);
        __vk_usbip_server_backend_close_listener(backend);
    }
    __vsf_arch_irq_fini(&irq_thread->use_as__vsf_arch_irq_thread_t);
    __vk_usbip_server_backend_release(backend);
}

static void __vk_usbip_server_backend_thread_tx(void *arg)
{
    vk_usbip_server_backend_irq_thread_t *irq_thread = (vk_usbip_server_backend_irq_thread_t *)arg;
    vsf_arch_irq_request_t *irq_request = &irq_thread->irq_request;
    vk_usbip_server_backend_t *backend = vsf_container_of(irq_thread, vk_usbip_server_backend_t, tx);

    __vsf_arch_irq_set_background(&irq_thread->use_as__vsf_arch_irq_thread_t);
    while (!__vk_usbip_server_backend_stopping(backend)) {
        __vsf_arch_irq_request_pend(irq_request);
        if (__vk_usbip_server_backend_stopping(backend)) {
            break;
        }

        bool stopped_session = false;
        __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
            if (backend->tx_stop_requested || __vk_usbip_server_backend_stopping(backend) || (NULL == backend->server)) {
                vk_usbip_urb_t *urb;
                while (!vsf_dlist_is_empty(&backend->urb_done_list)) {
                    vsf_dlist_remove_head(vk_usbip_urb_t, urb_node_ep, &backend->urb_done_list, urb);
                    if ((backend->server != NULL) && !__vk_usbip_server_backend_stopping(backend)) {
                        __vk_usbip_server_done_urb(backend->server, urb);
                    } else {
                        __vk_usbip_server_free_urb(urb);
                    }
                }
                irq_thread->mem.buffer = NULL;
                irq_thread->mem.size = 0;
                backend->tx_stop_requested = false;
                __vsf_arch_irq_request_send(&backend->tx_stopped);
                stopped_session = true;
            }
        __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
        if (stopped_session) {
            continue;
        }

        if (NULL == irq_thread->mem.buffer) {
            vk_usbip_urb_t *urb = NULL;
            uint_fast32_t actual_length;

            while (!__vk_usbip_server_backend_stopping(backend)) {
                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    if (!__vk_usbip_server_backend_stopping(backend)) {
                        vsf_dlist_remove_head(vk_usbip_urb_t, urb_node_ep, &backend->urb_done_list, urb);
                    } else {
                        urb = NULL;
                    }
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);

                if (NULL == urb) {
                    break;
                }

                if (urb->is_unlinked) {
                    actual_length = 0;
                } else if (urb->req.direction) {
                    actual_length = be32_to_cpu(urb->rep.actual_length);
                } else {
                    actual_length = 0;
                }

                EnterCriticalSection(&backend->tx_io_lock);
                if (!__vk_usbip_server_backend_stopping(backend)) {
                    EnterCriticalSection(&backend->sock_lock);
                    SOCKET sock = backend->socket;
                    LeaveCriticalSection(&backend->sock_lock);
                    if (INVALID_SOCKET != sock) {
                        int sent = send(sock, (char *)&urb->rep, 48, 0);
                        if ((sent != SOCKET_ERROR) && (actual_length > 0) &&
                            !__vk_usbip_server_backend_stopping(backend)) {
                            sent = send(sock, (char *)urb->dynmem.buffer, actual_length, 0);
                        }
                        /* 等时包描述符数组紧跟载荷, 两端都靠它切包; 漏发即让对端把下一条回执的头
                         * 当成描述符读走。 */
                        if ((sent != SOCKET_ERROR) && !urb->is_unlinked && (urb->iso_num > 0) &&
                            !__vk_usbip_server_backend_stopping(backend)) {
                            send(sock, (char *)urb->iso,
                                    urb->iso_num * sizeof(vk_usbip_iso_packet_desc_t), 0);
                        }
                    }
                }
                LeaveCriticalSection(&backend->tx_io_lock);

                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    if ((backend->server != NULL) && !__vk_usbip_server_backend_stopping(backend)) {
                        __vk_usbip_server_trace_tx(&urb->rep, 48);
                        if (actual_length > 0) {
                            __vk_usbip_server_trace_tx(urb->dynmem.buffer, actual_length);
                        }
                        __vk_usbip_server_done_urb(backend->server, urb);
                    } else {
                        __vk_usbip_server_free_urb(urb);
                    }
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
            }

            irq_thread->mem.size = 0;

            bool do_close = false;
            if (!__vk_usbip_server_backend_stopping(backend)) {
                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    EnterCriticalSection(&backend->sock_lock);
                    SOCKET sock = backend->socket;
                    LeaveCriticalSection(&backend->sock_lock);
                    do_close = backend->close_requested;
                    backend->close_requested = false;
                    do_close = do_close && (backend->server != NULL) && !backend->server->is_closing
                        && !__vk_usbip_server_backend_stopping(backend) && (sock != INVALID_SOCKET);
                    if (do_close) {
                        backend->server->is_connected = false;
                        backend->server->is_closing = true;
                    }
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
            }
            if (do_close) {
                if (backend->stop_event != NULL) {
                    WaitForSingleObject(backend->stop_event, VSF_USBIP_WIN_DISCONNECT_GRACE_MS);
                } else {
                    Sleep(VSF_USBIP_WIN_DISCONNECT_GRACE_MS);
                }
                if (!__vk_usbip_server_backend_stopping(backend)) {
                    __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                        if (!__vk_usbip_server_backend_stopping(backend)) {
                            backend->rx.mem.buffer = NULL;
                            backend->rx.mem.size = 0;
                            if (!__vk_usbip_server_backend_wakeup_rx(backend)) {
                                __vk_usbip_server_backend_shutdown_sock(backend);
                            }
                            __vsf_arch_irq_request_send(&backend->rx.irq_request);
                        }
                    __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
                }
            }
        } else {
            bool send_failed = false;
            EnterCriticalSection(&backend->tx_io_lock);
            if (!__vk_usbip_server_backend_stopping(backend)) {
                EnterCriticalSection(&backend->sock_lock);
                SOCKET sock = backend->socket;
                LeaveCriticalSection(&backend->sock_lock);
                if ((INVALID_SOCKET == sock) ||
                    (irq_thread->mem.size != send(sock, (char *)irq_thread->mem.buffer, irq_thread->mem.size, 0))) {
                    send_failed = true;
                }
            }
            LeaveCriticalSection(&backend->tx_io_lock);

            if (send_failed && !__vk_usbip_server_backend_stopping(backend)) {
                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    if ((backend->server != NULL) && !backend->server->is_closing
                        && !__vk_usbip_server_backend_stopping(backend)) {
                        __vk_usbip_server_backend_shutdown_sock(backend);
                    }
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
            }
        }

        if (!__vk_usbip_server_backend_stopping(backend)) {
            __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                if ((irq_thread->mem.buffer != NULL) && (backend->server != NULL) && !backend->server->is_closing
                    && !__vk_usbip_server_backend_stopping(backend)) {
                    if ((VSF_ERR_NONE == backend->server->err) && (irq_thread->mem.size > 0)) {
                        __vk_usbip_server_trace_tx(irq_thread->mem.buffer, irq_thread->mem.size);
                    }
                    irq_thread->mem.buffer = NULL;
                    vsf_eda_post_evt(&backend->server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
                }
            __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
        }
    }

    __vsf_arch_irq_fini(&irq_thread->use_as__vsf_arch_irq_thread_t);
    __vk_usbip_server_backend_release(backend);
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    VSF_USB_ASSERT(server != NULL);
    vk_usbip_server_backend_t *backend = (vk_usbip_server_backend_t *)calloc(1, sizeof(*backend));
    if (NULL == backend) {
        server->err = VSF_ERR_NOT_ENOUGH_RESOURCES;
        vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
        return;
    }

    backend->server = server;
    backend->port = server->port;
    backend->listener_socket = INVALID_SOCKET;
    backend->socket = INVALID_SOCKET;
    backend->wakeup_rd = INVALID_SOCKET;
    backend->wakeup_wr = INVALID_SOCKET;
    backend->device_up = server->is_device_ready ? 1 : 0;
    backend->refcnt = 1;
    InitializeCriticalSection(&backend->sock_lock);
    InitializeCriticalSection(&backend->rx_io_lock);
    InitializeCriticalSection(&backend->tx_io_lock);
    backend->stop_event = CreateEvent(NULL, TRUE, FALSE, NULL);
    __vsf_arch_irq_request_init(&backend->tx_stopped);
    __vsf_arch_irq_request_init(&backend->session_closed);
    __vsf_arch_irq_request_init(&backend->rx.irq_request);
    __vsf_arch_irq_request_init(&backend->tx.irq_request);

    vsf_err_t init_err = VSF_ERR_NONE;
    WSADATA wsaData;
    WORD sockVersion = MAKEWORD(2, 2);
    if (0 == WSAStartup(sockVersion, &wsaData)) {
        backend->wsa_started = true;
    } else {
        init_err = VSF_ERR_FAIL;
    }

    if (VSF_ERR_NONE == init_err) {
        SOCKADDR_IN loopback = {
            .sin_family = AF_INET,
            .sin_addr.S_un.S_addr = htonl(INADDR_LOOPBACK),
        };
        SOCKADDR_IN wr_bind = loopback;
        int addr_len = sizeof(loopback);
        unsigned long non_blocking = 1;
        SOCKET wake_rd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        SOCKET wake_wr = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if ((INVALID_SOCKET != wake_rd) &&
            (SOCKET_ERROR == ioctlsocket(wake_rd, FIONBIO, &non_blocking))) {
            closesocket(wake_rd);
            wake_rd = INVALID_SOCKET;
        }
        if ((INVALID_SOCKET == wake_rd) || (INVALID_SOCKET == wake_wr) ||
            (SOCKET_ERROR == bind(wake_rd, (SOCKADDR *)&loopback, sizeof(loopback))) ||
            (SOCKET_ERROR == getsockname(wake_rd, (SOCKADDR *)&loopback, &addr_len)) ||
            (SOCKET_ERROR == bind(wake_wr, (SOCKADDR *)&wr_bind, sizeof(wr_bind))) ||
            (SOCKET_ERROR == connect(wake_wr, (SOCKADDR *)&loopback, sizeof(loopback)))) {
            if (INVALID_SOCKET != wake_rd) {
                closesocket(wake_rd);
                wake_rd = INVALID_SOCKET;
            }
            if (INVALID_SOCKET != wake_wr) {
                closesocket(wake_wr);
                wake_wr = INVALID_SOCKET;
            }
        }
        backend->wakeup_rd = wake_rd;
        backend->wakeup_wr = wake_wr;
    }

    SOCKET listener = INVALID_SOCKET;
    if (VSF_ERR_NONE == init_err) {
        listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (INVALID_SOCKET == listener) {
            init_err = VSF_ERR_FAIL;
        }
    }
    if (VSF_ERR_NONE == init_err) {
        ULONG bind_addr = htonl(INADDR_LOOPBACK);
#if VSF_USBIP_DCD_CFG_BIND_ANY == ENABLED
        bind_addr = INADDR_ANY;
#else
        const char *bind_any_env = getenv("VSF_USBIP_BIND_ANY");
        if ((NULL != bind_any_env) && ('1' == bind_any_env[0]) && ('\0' == bind_any_env[1])) {
            bind_addr = INADDR_ANY;
        }
#endif
        SOCKADDR_IN sin = {
            .sin_family             = AF_INET,
            .sin_port               = htons(backend->port),
            .sin_addr.S_un.S_addr   = bind_addr,
        };
        if (SOCKET_ERROR == bind(listener, (LPSOCKADDR)&sin, sizeof(sin))) {
            init_err = VSF_ERR_FAIL;
        }
    }
    if (VSF_ERR_NONE == init_err) {
        if (SOCKET_ERROR == listen(listener, 1)) {
            init_err = VSF_ERR_FAIL;
        }
    }
    if (VSF_ERR_NONE == init_err) {
        unsigned long non_blocking = 1;
        if (SOCKET_ERROR == ioctlsocket(listener, FIONBIO, &non_blocking)) {
            init_err = VSF_ERR_FAIL;
        }
    }
    if (VSF_ERR_NONE != init_err) {
        if (INVALID_SOCKET != listener) {
            closesocket(listener);
        }
        __vk_usbip_server_backend = NULL;
        backend->server = NULL;
        server->err = init_err;
        __vk_usbip_server_backend_release(backend);
        vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
        return;
    }

    backend->listener_socket = listener;
    __vk_usbip_server_backend = backend;
    backend->refcnt = 3;

    __vsf_arch_irq_init(&backend->rx.use_as__vsf_arch_irq_thread_t,
        "usbip_server_rx", __vk_usbip_server_backend_thread_rx, VSF_USBD_CFG_HW_PRIORITY);
    __vsf_arch_irq_init(&backend->tx.use_as__vsf_arch_irq_thread_t,
        "usbip_server_tx", __vk_usbip_server_backend_thread_tx, VSF_USBD_CFG_HW_PRIORITY);

    server->err = VSF_ERR_NONE;
    vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
}

void __vk_usbip_server_backend_fini(void)
{
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if (NULL == backend) {
        return;
    }

    vsf_protect_t orig = vsf_protect_int();
        vk_usbip_server_t *server = backend->server;
        __vk_usbip_server_backend = NULL;
        backend->server = NULL;
        InterlockedExchange(&backend->stop_requested, 1);
        backend->tx_stop_requested = true;
        backend->close_requested = false;
        vk_usbip_urb_t *urb;
        while (!vsf_dlist_is_empty(&backend->urb_done_list)) {
            vsf_dlist_remove_head(vk_usbip_urb_t, urb_node_ep, &backend->urb_done_list, urb);
            if (server != NULL) {
                __vk_usbip_server_done_urb(server, urb);
            } else {
                __vk_usbip_server_free_urb(urb);
            }
        }
    vsf_unprotect_int(orig);

    if (backend->stop_event != NULL) {
        SetEvent(backend->stop_event);
    }
    __vk_usbip_server_backend_shutdown_sock(backend);
    if (!__vk_usbip_server_backend_wakeup_rx(backend)) {
        __vk_usbip_server_backend_close_listener(backend);
    }

    EnterCriticalSection(&backend->rx_io_lock);
    LeaveCriticalSection(&backend->rx_io_lock);
    EnterCriticalSection(&backend->tx_io_lock);
    LeaveCriticalSection(&backend->tx_io_lock);

    __vk_usbip_server_backend_close_listener(backend);
    __vk_usbip_server_backend_close_sock(backend);

    __vsf_arch_irq_request_send(&backend->rx.irq_request);
    __vsf_arch_irq_request_send(&backend->tx.irq_request);
    __vsf_arch_irq_request_send(&backend->tx_stopped);
    __vsf_arch_irq_request_send(&backend->session_closed);
    __vk_usbip_server_backend_release(backend);
}

void __vk_usbip_server_backend_close(void)
{
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if ((NULL == backend) || (NULL == backend->server) || backend->server->is_closing) {
        return;
    }
    vsf_protect_t orig = vsf_protect_int();
    bool already = backend->close_requested;
    backend->close_requested = true;
    vsf_unprotect_int(orig);
    if (!already) {
        __vsf_arch_irq_request_send(&backend->tx.irq_request);
    }
}

void __vk_usbip_server_backend_device_ready(bool ready)
{
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if (backend != NULL) {
        InterlockedExchange(&backend->device_up, ready ? 1 : 0);
    }
}

void __vk_usbip_server_backend_session_closed(void)
{
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if (NULL == backend) {
        return;
    }
    backend->rx.mem.buffer = NULL;
    backend->rx.mem.size = 0;
    __vsf_arch_irq_request_send(&backend->session_closed);
}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    VSF_USB_ASSERT(buff != NULL);
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if ((NULL == backend) || (NULL == backend->server) || backend->server->is_closing) {
        return;
    }
    backend->rx.mem.buffer = buff;
    backend->rx.mem.size = size;
    __vsf_arch_irq_request_send(&backend->rx.irq_request);
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    VSF_USB_ASSERT(buff != NULL);
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if ((NULL == backend) || (NULL == backend->server) || backend->server->is_closing) {
        return;
    }
    backend->tx.mem.buffer = buff;
    backend->tx.mem.size = size;
    __vsf_arch_irq_request_send(&backend->tx.irq_request);
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    VSF_USB_ASSERT(urb != NULL);
    vk_usbip_server_backend_t *backend = __vk_usbip_server_backend;
    if ((NULL == backend) || (NULL == backend->server) || backend->server->is_closing) {
        if ((backend != NULL) && (backend->server != NULL)) {
            __vk_usbip_server_done_urb(backend->server, urb);
        } else {
            __vk_usbip_server_free_urb(urb);
        }
        return;
    }
    vsf_protect_t orig = vsf_protect_int();
        vsf_dlist_add_to_tail(vk_usbip_urb_t, urb_node_ep, &backend->urb_done_list, urb);
    vsf_unprotect_int(orig);

    backend->tx.mem.buffer = NULL;
    __vsf_arch_irq_request_send(&backend->tx.irq_request);
}

#endif      // VSF_USE_USB_DEVICE && VSF_USBD_USE_DCD_USBIP && VSF_USBIP_DCD_CFG_BACKEND_WIN
