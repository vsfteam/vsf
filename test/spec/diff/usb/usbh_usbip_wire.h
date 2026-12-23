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

#ifndef __USBH_USBIP_WIRE_H__
#define __USBH_USBIP_WIRE_H__

#include "./usbh_usbip_hcd.h"

#ifdef __WIN__
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET usbip_sock_t;
#define USBIP_INVALID_SOCK INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int usbip_sock_t;
#define USBIP_INVALID_SOCK (-1)
#endif

static inline void usbh_usbip_put_be16(uint8_t *dst, uint16_t v)
{
    dst[0] = (uint8_t)((v >> 8) & 0xFFu);
    dst[1] = (uint8_t)(v & 0xFFu);
}

static inline void usbh_usbip_put_be32(uint8_t *dst, uint32_t v)
{
    dst[0] = (uint8_t)((v >> 24) & 0xFFu);
    dst[1] = (uint8_t)((v >> 16) & 0xFFu);
    dst[2] = (uint8_t)((v >> 8) & 0xFFu);
    dst[3] = (uint8_t)(v & 0xFFu);
}

static inline uint16_t usbh_usbip_get_be16(const uint8_t *src)
{
    return (uint16_t)(((uint16_t)src[0] << 8) | (uint16_t)src[1]);
}

static inline uint32_t usbh_usbip_get_be32(const uint8_t *src)
{
    return ((uint32_t)src[0] << 24) | ((uint32_t)src[1] << 16) |
           ((uint32_t)src[2] << 8) | (uint32_t)src[3];
}

extern void usbh_usbip_wire_close(usbip_sock_t s);
extern bool usbh_usbip_wire_send_all(usbip_sock_t sock, const uint8_t *buf, size_t len);
extern bool usbh_usbip_wire_recv_all(usbip_sock_t sock, uint8_t *buf, size_t len);
extern bool usbh_usbip_wire_drain(usbip_sock_t sock, uint32_t len);
extern enum usb_device_speed_t usbh_usbip_map_speed(uint32_t spd);
extern bool usbh_usbip_wire_handshake(const char *host, uint16_t port,
                                      usbip_sock_t *out_sock,
                                      uint32_t *out_base_devid,
                                      enum usb_device_speed_t *out_speed);

#endif /* __USBH_USBIP_WIRE_H__ */
