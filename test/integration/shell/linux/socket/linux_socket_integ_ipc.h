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

#ifndef __LINUX_SOCKET_INTEG_IPC_H__
#define __LINUX_SOCKET_INTEG_IPC_H__

#include <stdbool.h>
#include <stdint.h>

#define LINUX_SOCKET_INTEG_CASE_COUNT 6u

typedef struct linux_socket_integ_result_t {
    bool ok;
    int64_t val[12];
    char text[32];
} linux_socket_integ_result_t;

extern void linux_socket_integ_host_notify_ready(void);
extern int linux_socket_integ_host_poll_req(uint32_t *case_idx_out);
extern void linux_socket_integ_host_notify_done(const linux_socket_integ_result_t *res);
extern void linux_socket_integ_host_notify_init_exit(void);
extern bool linux_socket_integ_boot_linux(void);

#endif /* __LINUX_SOCKET_INTEG_IPC_H__ */
