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

#ifndef __LINUX_FS_INTEG_PRIV_H__
#define __LINUX_FS_INTEG_PRIV_H__

#include <stdbool.h>
#include <stdint.h>

#define LINUX_FS_INTEG_CASE_COUNT   8u

typedef struct linux_fs_integ_result_t {
    bool passed;
    int fail_line;
    char fail_msg[160];
} linux_fs_integ_result_t;

extern void linux_fs_integ_boot_linux(void);
extern void linux_fs_integ_notify_init_ready(void);
extern void linux_fs_integ_notify_init_exited(void);
extern int linux_fs_integ_poll_cmd(uint16_t *case_idx_out);
extern void linux_fs_integ_complete_cmd(const linux_fs_integ_result_t *res);
extern void linux_fs_integ_shutdown(void);

#endif /* __LINUX_FS_INTEG_PRIV_H__ */
