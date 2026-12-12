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

#ifndef __VSF_TEST_SHELL_H__
#define __VSF_TEST_SHELL_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_test_cfg.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_t vsf_test_t;

typedef bool (*vsf_test_shell_ext_cmd_fn_t)(vsf_test_t *engine, const char *cmd, char *cursor, void *user_ptr);
typedef void (*vsf_test_shell_ext_overflow_fn_t)(vsf_test_t *engine, void *user_ptr);

typedef enum vsf_test_trace_level_t {
    VSF_TEST_TRACE_LVL_NONE = 0,
    VSF_TEST_TRACE_LVL_ERROR,
    VSF_TEST_TRACE_LVL_WARN,
    VSF_TEST_TRACE_LVL_INFO,
    VSF_TEST_TRACE_LVL_DEBUG,
} vsf_test_trace_level_t;

typedef struct vsf_test_shell_t {
    vsf_test_t *engine;
    uint8_t trace_level;
    bool stop_requested;
    vsf_test_shell_ext_cmd_fn_t ext_cmd_fn;
    vsf_test_shell_ext_overflow_fn_t ext_overflow_fn;
    void *ext_user_ptr;
} vsf_test_shell_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_test_shell_init(vsf_test_shell_t *shell, vsf_test_t *engine);
extern void vsf_test_shell_set_ext_handler(vsf_test_t *test, vsf_test_shell_ext_cmd_fn_t cmd_fn,
                                           vsf_test_shell_ext_overflow_fn_t overflow_fn, void *user_ptr);
extern void vsf_test_shell_exec(vsf_test_shell_t *shell, char *line);
extern void vsf_test_shell_run(vsf_test_shell_t *shell);
extern int vsf_test_cli_run(vsf_test_t *engine, int argc, char **argv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_SHELL_H__ */
