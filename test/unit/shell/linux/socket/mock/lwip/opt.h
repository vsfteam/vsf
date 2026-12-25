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

#ifndef __MOCK_LWIP_OPT_H__
#define __MOCK_LWIP_OPT_H__

#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <string.h>

#ifndef SSIZE_MAX
#   define SSIZE_MAX INT_MAX
#endif
#ifndef TCPIP_ETH_ADDRLEN
#   define TCPIP_ETH_ADDRLEN 6
#endif

typedef uint8_t  u8_t;
typedef int8_t   s8_t;
typedef uint16_t u16_t;
typedef int16_t  s16_t;
typedef uint32_t u32_t;
typedef int32_t  s32_t;
typedef s8_t     err_t;

#define ERR_OK          0
#define ERR_MEM         -1
#define ERR_BUF         -2
#define ERR_TIMEOUT     -3
#define ERR_RTE         -4
#define ERR_INPROGRESS  -5
#define ERR_VAL         -6
#define ERR_WOULDBLOCK  -7
#define ERR_USE         -8
#define ERR_ALREADY     -9
#define ERR_ISCONN      -10
#define ERR_CONN        -11
#define ERR_IF          -12
#define ERR_ABRT        -13
#define ERR_RST         -14
#define ERR_CLSD        -15
#define ERR_ARG         -16

#define LWIP_IPV4                       1
#define LWIP_IPV6                       0
#define LWIP_TCP                        1
#define LWIP_UDP                        1
#define LWIP_RAW                        0
#define LWIP_IGMP                       1
#define LWIP_SO_RCVBUF                  1
#define LWIP_SO_RCVTIMEO                0
#define LWIP_SO_SNDTIMEO                0
#define LWIP_SO_LINGER                  0
#define LWIP_NETBUF_RECVINFO            0
#define LWIP_MULTICAST_TX_OPTIONS       0
#define LWIP_NETIF_EXT_STATUS_CALLBACK  0
#define MEM_LIBC_MALLOC                 0
#define MEMP_NUM_NETCONN                16
#define TCP_SND_BUF                     4096

#define LWIP_MIN(x, y)                  (((x) < (y)) ? (x) : (y))
#define LWIP_ASSERT(message, assertion) ((void)(message), (void)(assertion))
#define err_to_errno(err)               (-(int)(err))

#endif
