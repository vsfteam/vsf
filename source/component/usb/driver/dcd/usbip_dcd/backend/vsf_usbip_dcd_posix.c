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

#define __VSF_USBIP_DCD_CLASS_IMPLEMENT_BACKEND__
#include "../vsf_usbip_dcd.h"

#if     VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_USBIP == ENABLED      \
    &&  VSF_USBIP_DCD_CFG_BACKEND == VSF_USBIP_DCD_CFG_BACKEND_POSIX

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>

/*============================ MACROS ========================================*/

#ifndef MSG_NOSIGNAL
#   define MSG_NOSIGNAL                     0
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vk_usbip_server_backend_irq_thread_t {
    implement(vsf_arch_irq_thread_t);
    vsf_arch_irq_request_t irq_request;
} vk_usbip_server_backend_irq_thread_t;

typedef struct vk_usbip_server_backend_t {
    vk_usbip_server_t *server;

    pthread_mutex_t sock_lock;
    int listener_socket;
    int socket;

    pthread_mutex_t rx_lock;
    bool rx_has_req;
    uint8_t *rx_buf;
    uint_fast32_t rx_size;

    pthread_mutex_t tx_lock;
    pthread_cond_t tx_idle_cond;
    bool tx_busy;
    bool tx_has_buf;
    bool tx_has_urb;
    uint8_t *tx_buf;
    uint_fast32_t tx_size;

    vk_usbip_server_backend_irq_thread_t rx;
    vk_usbip_server_backend_irq_thread_t tx;
    vsf_dlist_t urb_done_list;
} vk_usbip_server_backend_t;

/*============================ PROTOTYPES ====================================*/

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

static vk_usbip_server_backend_t __vk_usbip_server_backend;

/*============================ IMPLEMENTATION ================================*/

static int __vk_usbip_server_backend_get_sock(vk_usbip_server_backend_t *backend)
{
    pthread_mutex_lock(&backend->sock_lock);
    int sock = backend->socket;
    pthread_mutex_unlock(&backend->sock_lock);
    return sock;
}

static void __vk_usbip_server_backend_shutdown_sock(vk_usbip_server_backend_t *backend)
{
    pthread_mutex_lock(&backend->sock_lock);
    int sock = backend->socket;
    pthread_mutex_unlock(&backend->sock_lock);
    if (sock >= 0) {
        shutdown(sock, SHUT_RDWR);
    }
}

static int __vk_usbip_server_backend_detach_sock(vk_usbip_server_backend_t *backend)
{
    pthread_mutex_lock(&backend->sock_lock);
    int sock = backend->socket;
    backend->socket = -1;
    pthread_mutex_unlock(&backend->sock_lock);
    if (sock >= 0) {
        shutdown(sock, SHUT_RDWR);
    }
    return sock;
}

static void __vk_usbip_server_backend_wait_tx_idle(vk_usbip_server_backend_t *backend)
{
    pthread_mutex_lock(&backend->tx_lock);
    while (backend->tx_busy && (VSF_ERR_NONE == backend->server->err)) {
        pthread_cond_wait(&backend->tx_idle_cond, &backend->tx_lock);
    }
    pthread_mutex_unlock(&backend->tx_lock);
}

static int __vk_usbip_server_backend_send_all(int sock, const void *buffer, uint_fast32_t size)
{
    const uint8_t *p = (const uint8_t *)buffer;
    while (size > 0) {
        ssize_t ret = send(sock, p, (size_t)size, MSG_NOSIGNAL);
        if (ret < 0) {
            if (EINTR == errno) {
                continue;
            }
            return -1;
        }
        if (0 == ret) {
            return -1;
        }
        p += ret;
        size -= (uint_fast32_t)ret;
    }
    return 0;
}

static int __vk_usbip_server_backend_recv_all(int sock, void *buffer, uint_fast32_t size)
{
    uint8_t *p = (uint8_t *)buffer;
    while (size > 0) {
        ssize_t ret = recv(sock, p, (size_t)size, 0);
        if (ret < 0) {
            if (EINTR == errno) {
                continue;
            }
            return -1;
        }
        if (0 == ret) {
            return -1;
        }
        p += ret;
        size -= (uint_fast32_t)ret;
    }
    return 0;
}

static void __vk_usbip_server_backend_thread_rx(void *arg)
{
    vk_usbip_server_backend_irq_thread_t *irq_thread = (vk_usbip_server_backend_irq_thread_t *)arg;
    vsf_arch_irq_request_t *irq_request = &irq_thread->irq_request;

    vk_usbip_server_backend_t *backend = vsf_container_of(irq_thread, vk_usbip_server_backend_t, rx);
    vk_usbip_server_t *server = backend->server;

    __vsf_arch_irq_set_background(&irq_thread->use_as__vsf_arch_irq_thread_t);

    server->err = VSF_ERR_NONE;
    backend->listener_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (backend->listener_socket < 0) {
        server->err = VSF_ERR_FAIL;
    } else {
        int reuse = 1;
        (void)setsockopt(backend->listener_socket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        struct sockaddr_in sin = {
            .sin_family      = AF_INET,
            .sin_port        = htons(server->port),
            .sin_addr.s_addr = htonl(INADDR_ANY),
        };
        if ((bind(backend->listener_socket, (struct sockaddr *)&sin, sizeof(sin)) < 0) ||
            (listen(backend->listener_socket, 1) < 0)) {
            close(backend->listener_socket);
            backend->listener_socket = -1;
            server->err = VSF_ERR_FAIL;
        }
    }

    __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
        vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE);
    __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);

    while (VSF_ERR_NONE == server->err) {
        struct sockaddr_in remote;
        socklen_t len = sizeof(remote);
        int client;
        do {
            client = accept(backend->listener_socket, (struct sockaddr *)&remote, &len);
        } while ((client < 0) && (EINTR == errno));
        if (client < 0) {
            server->err = VSF_ERR_FAIL;
            break;
        }

        int no_delay = 1;
        (void)setsockopt(client, IPPROTO_TCP, TCP_NODELAY, &no_delay, sizeof(no_delay));
#ifdef SO_NOSIGPIPE
        int no_sigpipe = 1;
        (void)setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof(no_sigpipe));
#endif
        pthread_mutex_lock(&backend->rx_lock);
        backend->rx_has_req = false;
        backend->rx_buf = NULL;
        backend->rx_size = 0;
        pthread_mutex_unlock(&backend->rx_lock);

        pthread_mutex_lock(&backend->sock_lock);
        backend->socket = client;
        pthread_mutex_unlock(&backend->sock_lock);

        __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
            vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED);
        __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);

        while (VSF_ERR_NONE == server->err) {
            __vsf_arch_irq_request_pend(irq_request);

            pthread_mutex_lock(&backend->rx_lock);
            bool has_req = backend->rx_has_req;
            uint8_t *buf = backend->rx_buf;
            uint_fast32_t size = backend->rx_size;
            backend->rx_has_req = false;
            pthread_mutex_unlock(&backend->rx_lock);

            if (!has_req) {
                continue;
            }
            if (NULL == buf) {
                break;
            }
            if (0 != __vk_usbip_server_backend_recv_all(client, buf, size)) {
                break;
            }

            __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                if (size > 0) {
                    __vk_usbip_server_trace_rx(buf, size);
                }
                vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
            __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
        }

        int old_sock = __vk_usbip_server_backend_detach_sock(backend);
        __vk_usbip_server_backend_wait_tx_idle(backend);
        if (old_sock >= 0) {
            close(old_sock);
        }

        __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
            vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED);
        __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
    }
}

static void __vk_usbip_server_backend_thread_tx(void *arg)
{
    vk_usbip_server_backend_irq_thread_t *irq_thread = (vk_usbip_server_backend_irq_thread_t *)arg;
    vsf_arch_irq_request_t *irq_request = &irq_thread->irq_request;

    vk_usbip_server_backend_t *backend = vsf_container_of(irq_thread, vk_usbip_server_backend_t, tx);
    vk_usbip_server_t *server = backend->server;

    __vsf_arch_irq_set_background(&irq_thread->use_as__vsf_arch_irq_thread_t);
    while (VSF_ERR_NONE == server->err) {
        __vsf_arch_irq_request_pend(irq_request);

        while (VSF_ERR_NONE == server->err) {
            pthread_mutex_lock(&backend->tx_lock);
            bool do_urb = backend->tx_has_urb;
            if (do_urb) {
                backend->tx_has_urb = false;
            }
            bool do_buf = backend->tx_has_buf;
            uint8_t *buf = backend->tx_buf;
            uint_fast32_t size = backend->tx_size;
            if (do_buf) {
                backend->tx_has_buf = false;
                backend->tx_buf = NULL;
                backend->tx_size = 0;
            }
            if (!do_urb && !do_buf) {
                backend->tx_busy = false;
                pthread_cond_broadcast(&backend->tx_idle_cond);
                pthread_mutex_unlock(&backend->tx_lock);
                break;
            }
            pthread_mutex_unlock(&backend->tx_lock);

            if (do_urb) {
                vk_usbip_urb_t *urb = NULL;
                uint_fast32_t actual_length;

                while (1) {
                    __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                        vsf_dlist_remove_head(vk_usbip_urb_t, urb_node_ep, &backend->urb_done_list, urb);
                    __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);

                    if (NULL == urb) {
                        break;
                    }

                    int sock = __vk_usbip_server_backend_get_sock(backend);
                    if (urb->is_unlinked || !urb->req.direction) {
                        actual_length = 0;
                    } else {
                        actual_length = be32_to_cpu(urb->rep.actual_length);
                    }
                    if (sock >= 0) {
                        if ((0 != __vk_usbip_server_backend_send_all(sock, &urb->rep, 48)) ||
                            ((actual_length > 0) &&
                             (0 != __vk_usbip_server_backend_send_all(sock, urb->dynmem.buffer, actual_length)))) {
                            __vk_usbip_server_backend_shutdown_sock(backend);
                        }
                    }

                    __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                        __vk_usbip_server_trace_tx(&urb->rep, 48);
                        if (actual_length > 0) {
                            __vk_usbip_server_trace_tx(urb->dynmem.buffer, actual_length);
                        }
                        __vk_usbip_server_done_urb(server, urb);
                    __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
                }
            }

            if (do_buf) {
                int sock = __vk_usbip_server_backend_get_sock(backend);
                if ((sock < 0) ||
                    (0 != __vk_usbip_server_backend_send_all(sock, buf, size))) {
                    __vk_usbip_server_backend_shutdown_sock(backend);
                }

                __vsf_arch_irq_start(&irq_thread->use_as__vsf_arch_irq_thread_t);
                    if ((VSF_ERR_NONE == server->err) && (size > 0)) {
                        __vk_usbip_server_trace_tx(buf, size);
                    }
                    vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
                __vsf_arch_irq_end(&irq_thread->use_as__vsf_arch_irq_thread_t, false);
            }
        }
    }

    pthread_mutex_lock(&backend->tx_lock);
    backend->tx_busy = false;
    pthread_cond_broadcast(&backend->tx_idle_cond);
    pthread_mutex_unlock(&backend->tx_lock);
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    memset(&__vk_usbip_server_backend, 0, sizeof(__vk_usbip_server_backend));
    __vk_usbip_server_backend.server = server;
    __vk_usbip_server_backend.listener_socket = -1;
    __vk_usbip_server_backend.socket = -1;
    pthread_mutex_init(&__vk_usbip_server_backend.sock_lock, NULL);
    pthread_mutex_init(&__vk_usbip_server_backend.rx_lock, NULL);
    pthread_mutex_init(&__vk_usbip_server_backend.tx_lock, NULL);
    pthread_cond_init(&__vk_usbip_server_backend.tx_idle_cond, NULL);

    __vsf_arch_irq_request_init(&__vk_usbip_server_backend.rx.irq_request);
    __vsf_arch_irq_init(&__vk_usbip_server_backend.rx.use_as__vsf_arch_irq_thread_t,
        "usbip_server_rx", __vk_usbip_server_backend_thread_rx, VSF_USBD_CFG_HW_PRIORITY);

    __vsf_arch_irq_request_init(&__vk_usbip_server_backend.tx.irq_request);
    __vsf_arch_irq_init(&__vk_usbip_server_backend.tx.use_as__vsf_arch_irq_thread_t,
        "usbip_server_tx", __vk_usbip_server_backend_thread_tx, VSF_USBD_CFG_HW_PRIORITY);
}

void __vk_usbip_server_backend_close(void)
{
    pthread_mutex_lock(&__vk_usbip_server_backend.rx_lock);
    __vk_usbip_server_backend.rx_buf = NULL;
    __vk_usbip_server_backend.rx_size = 0;
    __vk_usbip_server_backend.rx_has_req = true;
    pthread_mutex_unlock(&__vk_usbip_server_backend.rx_lock);
    __vsf_arch_irq_request_send(&__vk_usbip_server_backend.rx.irq_request);
}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    pthread_mutex_lock(&__vk_usbip_server_backend.rx_lock);
    __vk_usbip_server_backend.rx_buf = buff;
    __vk_usbip_server_backend.rx_size = size;
    __vk_usbip_server_backend.rx_has_req = true;
    pthread_mutex_unlock(&__vk_usbip_server_backend.rx_lock);
    __vsf_arch_irq_request_send(&__vk_usbip_server_backend.rx.irq_request);
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    pthread_mutex_lock(&__vk_usbip_server_backend.tx_lock);
    __vk_usbip_server_backend.tx_buf = buff;
    __vk_usbip_server_backend.tx_size = size;
    __vk_usbip_server_backend.tx_has_buf = true;
    __vk_usbip_server_backend.tx_busy = true;
    pthread_mutex_unlock(&__vk_usbip_server_backend.tx_lock);
    __vsf_arch_irq_request_send(&__vk_usbip_server_backend.tx.irq_request);
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    vk_usbip_server_backend_t *backend = &__vk_usbip_server_backend;
    vsf_protect_t orig = vsf_protect_int();
        vsf_dlist_add_to_tail(vk_usbip_urb_t, urb_node_ep, &backend->urb_done_list, urb);
    vsf_unprotect_int(orig);

    pthread_mutex_lock(&backend->tx_lock);
    backend->tx_has_urb = true;
    backend->tx_busy = true;
    pthread_mutex_unlock(&backend->tx_lock);
    __vsf_arch_irq_request_send(&backend->tx.irq_request);
}

#endif      // VSF_USE_USB_DEVICE && VSF_USBD_USE_DCD_USBIP && VSF_USBIP_DCD_CFG_BACKEND_POSIX
