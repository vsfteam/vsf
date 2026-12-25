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

#ifndef __MOCK_LWIP_IP_H__
#define __MOCK_LWIP_IP_H__

#include "lwip/opt.h"

typedef struct ip4_addr {
    u32_t addr;
} ip4_addr_t;

typedef ip4_addr_t ip_addr_t;

#define ip4_addr_get_u32(src_ipaddr)       ((src_ipaddr)->addr)
#define ip4_addr_set_u32(dest_ipaddr, val) ((dest_ipaddr)->addr = (val))
#define ip4_addr_copy(dest, src)           ((dest).addr = (src).addr)
#define ip4_addr_cmp(addr1, addr2)         ((addr1)->addr == (addr2)->addr)
#define ip_2_ip4(ipaddr)                   (ipaddr)
#define ip_addr_set_any(is_ipv6, ipaddr)   ((void)(is_ipv6), (ipaddr)->addr = 0)
#define ip_addr_set(dest, src)             (*(dest) = *(src))
#define ip_addr_copy_from_ip4(dest, src)   ((dest) = (src))

#define lwip_htons(x)                      ((u16_t)((((x) & 0x00ffU) << 8) | (((x) & 0xff00U) >> 8)))
#define lwip_ntohs(x)                      lwip_htons(x)

#define SOF_REUSEADDR                      0x04U
#define SOF_KEEPALIVE                      0x08U
#define SOF_BROADCAST                      0x20U

struct ip_pcb {
    ip_addr_t local_ip;
    ip_addr_t remote_ip;
    u8_t      so_options;
    u8_t      tos;
    u8_t      ttl;
};

#define ip_set_option(pcb, opt)   ((pcb)->so_options = (u8_t)((pcb)->so_options | (opt)))
#define ip_reset_option(pcb, opt) ((pcb)->so_options = (u8_t)((pcb)->so_options & ~(opt)))
#define ip_get_option(pcb, opt)   (((pcb)->so_options & (opt)) != 0)

#define NETIF_FLAG_UP        0x01U
#define NETIF_FLAG_BROADCAST 0x02U
#define NETIF_MAX_HWADDR_LEN 6U

struct netif {
    struct netif *next;
    ip_addr_t     ip_addr;
    ip_addr_t     netmask;
    ip_addr_t     gw;
    u16_t         mtu;
    u8_t          hwaddr[NETIF_MAX_HWADDR_LEN];
    u8_t          flags;
    char          name[2];
    u8_t          num;
};

extern struct netif *netif_list;
#define netif_is_up(netif)   (((netif)->flags & NETIF_FLAG_UP) != 0)
#define netif_set_up(netif)  ((netif)->flags |= NETIF_FLAG_UP)
#define netif_set_down(netif)((netif)->flags &= ~NETIF_FLAG_UP)
#define ipaddr_ntoa_r(a,b,l) ip4addr_ntoa_r((a), (b), (l))

int          ip4addr_aton(const char *cp, ip4_addr_t *addr);
char *       ip4addr_ntoa_r(const ip4_addr_t *addr, char *buf, int buflen);
struct netif *netif_find(const char *name);

#endif
