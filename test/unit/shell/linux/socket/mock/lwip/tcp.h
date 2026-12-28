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

#ifndef __MOCK_LWIP_TCP_H__
#define __MOCK_LWIP_TCP_H__

#include "lwip/ip.h"

struct tcp_pcb {
    ip_addr_t local_ip;
    ip_addr_t remote_ip;
    u8_t      so_options;
    u8_t      tos;
    u8_t      ttl;
    u16_t     remote_port;
    u32_t     keep_idle;
    int       nagle_disabled;
};

#define tcp_nagle_disable(pcb)  ((pcb)->nagle_disabled = 1)
#define tcp_nagle_enable(pcb)   ((pcb)->nagle_disabled = 0)
#define tcp_nagle_disabled(pcb) ((pcb)->nagle_disabled)

#endif
