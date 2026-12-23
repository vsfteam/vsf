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

#include "./usbh_usbip_wire.h"

#include <string.h>

#if !defined(__WIN__) && !defined(MSG_NOSIGNAL)
#define MSG_NOSIGNAL 0
#endif

void usbh_usbip_wire_close(usbip_sock_t s)
{
    if (s == USBIP_INVALID_SOCK) {
        return;
    }
#ifdef __WIN__
    shutdown(s, SD_BOTH);
    closesocket(s);
#else
    shutdown(s, SHUT_RDWR);
    close(s);
#endif
}

bool usbh_usbip_wire_send_all(usbip_sock_t sock, const uint8_t *buf, size_t len)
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

bool usbh_usbip_wire_recv_all(usbip_sock_t sock, uint8_t *buf, size_t len)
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

bool usbh_usbip_wire_drain(usbip_sock_t sock, uint32_t len)
{
    uint8_t trash[256];
    while (len > 0u) {
        uint32_t chunk = (len > sizeof(trash)) ? (uint32_t)sizeof(trash) : len;
        if (!usbh_usbip_wire_recv_all(sock, trash, chunk)) {
            return false;
        }
        len -= chunk;
    }
    return true;
}

enum usb_device_speed_t usbh_usbip_map_speed(uint32_t spd)
{
    switch (spd) {
    case 1u:  return USB_SPEED_LOW;
    case 2u:  return USB_SPEED_FULL;
    case 3u:  return USB_SPEED_HIGH;
    case 5u:  return USB_SPEED_SUPER;
    default:  return USB_SPEED_FULL;
    }
}

bool usbh_usbip_wire_handshake(const char *host, uint16_t port,
                               usbip_sock_t *out_sock,
                               uint32_t *out_base_devid,
                               enum usb_device_speed_t *out_speed)
{
    usbip_sock_t sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == USBIP_INVALID_SOCK) {
        return false;
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host ? host : "127.0.0.1", &addr.sin_addr) != 1) {
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    }
    if (connect(sock, (const struct sockaddr *)&addr, sizeof(addr)) != 0) {
        usbh_usbip_wire_close(sock);
        return false;
    }
    int nodelay = 1;
    (void)setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));

    uint8_t req_devlist[8] = {0};
    usbh_usbip_put_be16(&req_devlist[0], USBH_USBIP_VERSION);
    usbh_usbip_put_be16(&req_devlist[2], USBH_USBIP_OP_REQ_DEVLIST);
    if (!usbh_usbip_wire_send_all(sock, req_devlist, sizeof(req_devlist))) {
        usbh_usbip_wire_close(sock);
        return false;
    }

    uint8_t rep_hdr[12] = {0};
    if (!usbh_usbip_wire_recv_all(sock, rep_hdr, sizeof(rep_hdr)) ||
        (usbh_usbip_get_be16(&rep_hdr[2]) != USBH_USBIP_OP_REP_DEVLIST) ||
        (usbh_usbip_get_be32(&rep_hdr[4]) != 0u)) {
        usbh_usbip_wire_close(sock);
        return false;
    }
    uint32_t ndev = usbh_usbip_get_be32(&rep_hdr[8]);
    char first_busid[32] = {0};
    for (uint32_t i = 0u; i < ndev; i++) {
        uint8_t dev_info[312] = {0};
        if (!usbh_usbip_wire_recv_all(sock, dev_info, sizeof(dev_info))) {
            usbh_usbip_wire_close(sock);
            return false;
        }
        if (i == 0u) {
            memcpy(first_busid, &dev_info[256], 32u);
            first_busid[31] = '\0';
        }
        uint8_t nifs = dev_info[311];
        if ((nifs > 0u) && !usbh_usbip_wire_drain(sock, (uint32_t)nifs * 4u)) {
            usbh_usbip_wire_close(sock);
            return false;
        }
    }
    if (ndev == 0u) {
        usbh_usbip_wire_close(sock);
        return false;
    }

    uint8_t req_import[40] = {0};
    usbh_usbip_put_be16(&req_import[0], USBH_USBIP_VERSION);
    usbh_usbip_put_be16(&req_import[2], USBH_USBIP_OP_REQ_IMPORT);
    memcpy(&req_import[8], first_busid, 32u);
    if (!usbh_usbip_wire_send_all(sock, req_import, sizeof(req_import))) {
        usbh_usbip_wire_close(sock);
        return false;
    }

    uint8_t imp_hdr[8] = {0};
    uint8_t imp_dev[312] = {0};
    if (!usbh_usbip_wire_recv_all(sock, imp_hdr, sizeof(imp_hdr)) ||
        (usbh_usbip_get_be16(&imp_hdr[2]) != USBH_USBIP_OP_REP_IMPORT) ||
        (usbh_usbip_get_be32(&imp_hdr[4]) != 0u) ||
        !usbh_usbip_wire_recv_all(sock, imp_dev, sizeof(imp_dev))) {
        usbh_usbip_wire_close(sock);
        return false;
    }

    uint32_t busnum = usbh_usbip_get_be32(&imp_dev[288]);
    uint32_t devnum = usbh_usbip_get_be32(&imp_dev[292]);
    *out_base_devid = (busnum << 16) | (devnum & 0xFFFFu);
    *out_speed = usbh_usbip_map_speed(usbh_usbip_get_be32(&imp_dev[296]));
    *out_sock = sock;
    return true;
}
