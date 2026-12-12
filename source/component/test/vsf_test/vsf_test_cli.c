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

#include "./vsf_test_internal.h"

#if VSF_USE_TEST == ENABLED

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_cli_print_usage(vsf_test_t *eng, const char *prog);
static void __vsf_test_cli_print_error(vsf_test_t *eng, const char *msg, const char *detail);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_cli_print_usage(vsf_test_t *eng, const char *prog)
{
    const char *name = (prog != NULL) ? prog : "vsf_test";
#if VSF_TEST_CFG_PORT_STDIO == ENABLED
    VSF_UNUSED_PARAM(eng);
    fprintf(stderr,
            "Usage: %s [--info] [--list [filter]] [--cases [filter]] "
            "[--run [filter] [k=v ...]] [--role <r>] [--trace <level>] [--fault-check] [--shell]\n",
            name);
#else
    vsf_test_write_str(eng, "Usage: ");
    vsf_test_write_str(eng, name);
    vsf_test_write_str(eng,
                       " [--info] [--list [filter]] [--cases [filter]] "
                       "[--run [filter] [k=v ...]] [--role <r>] [--trace <level>] [--fault-check] "
                       "[--shell]" VSF_TEST_SHELL_CFG_LINEEND);
#endif
}

static void __vsf_test_cli_print_error(vsf_test_t *eng, const char *msg, const char *detail)
{
#if VSF_TEST_CFG_PORT_STDIO == ENABLED
    VSF_UNUSED_PARAM(eng);
    if (detail != NULL) {
        fprintf(stderr, "ERROR: %s: %s\n", msg, detail);
    } else {
        fprintf(stderr, "ERROR: %s\n", msg);
    }
#else
    vsf_test_write_str(eng, "ERROR: ");
    vsf_test_write_str(eng, msg);
    if (detail != NULL) {
        vsf_test_write_str(eng, ": ");
        vsf_test_write_str(eng, detail);
    }
    vsf_test_write_str(eng, VSF_TEST_SHELL_CFG_LINEEND);
#endif
}

int vsf_test_cli_run(vsf_test_t *engine, int argc, char **argv)
{
    vsf_test_t *eng = vsf_test_resolve_engine(engine);
    VSF_ASSERT(eng != NULL);
    if (!eng->initialized) {
        vsf_test_init(eng, NULL);
    }

    const char *prog = ((argc > 0) && (argv != NULL)) ? argv[0] : NULL;
    if ((argc <= 1) || (argv == NULL)) {
        vsf_test_emit_ready(eng);
        vsf_test_fault_check(eng);
        vsf_test_run_summary_t summary = { 0 };
        vsf_test_run_filter(eng, "*", NULL, &summary);
        if (summary.total == 0u) {
            __vsf_test_cli_print_error(eng, "no test cases registered", NULL);
            return 1;
        }
        return ((summary.fail == 0u) && (summary.fault == 0u)) ? 0 : 1;
    }

    bool do_help = false;
    bool do_info = false;
    bool do_list = false;
    bool do_cases = false;
    bool do_fault_check = false;
    bool do_shell = false;
    bool do_run = false;
    bool explicit_run_filter = false;
    bool has_error = false;
    const char *list_filter = NULL;
    const char *cases_filter = NULL;
    const char *run_filter = "*";
    const char *trace_lvl = NULL;
    char kv_buf[256] = { 0 };

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if ((arg == NULL) || (arg[0] == '\0')) {
            continue;
        }
        if ((strcmp(arg, "--help") == 0) || (strcmp(arg, "-h") == 0)) {
            do_help = true;
        } else if (strcmp(arg, "--info") == 0) {
            do_info = true;
        } else if (strcmp(arg, "--list") == 0) {
            do_list = true;
            if ((i + 1 < argc) && (argv[i + 1] != NULL) && (argv[i + 1][0] != '-') &&
                (strchr(argv[i + 1], '=') == NULL)) {
                list_filter = argv[++i];
                if (strlen(list_filter) >= 256u) {
                    has_error = true;
                    break;
                }
            }
        } else if (strcmp(arg, "--cases") == 0) {
            do_cases = true;
            if ((i + 1 < argc) && (argv[i + 1] != NULL) && (argv[i + 1][0] != '-') &&
                (strchr(argv[i + 1], '=') == NULL)) {
                cases_filter = argv[++i];
                if (strlen(cases_filter) >= 256u) {
                    has_error = true;
                    break;
                }
            }
        } else if (strcmp(arg, "--fault-check") == 0) {
            do_fault_check = true;
        } else if (strcmp(arg, "--shell") == 0) {
            do_shell = true;
        } else if (strcmp(arg, "--trace") == 0) {
            if ((i + 1 >= argc) || (argv[i + 1] == NULL) || (argv[i + 1][0] == '\0')) {
                has_error = true;
                break;
            }
            trace_lvl = argv[++i];
        } else if (strcmp(arg, "--role") == 0) {
            if ((i + 1 >= argc) || (argv[i + 1] == NULL) || (argv[i + 1][0] == '\0')) {
                has_error = true;
                break;
            }
            const char *role_val = argv[++i];
            if (strlen(role_val) >= VSF_TEST_CFG_PARAM_BUF_SIZE) {
                has_error = true;
                break;
            }
            char role_kv[80];
            snprintf(role_kv, sizeof(role_kv), "role=%s", role_val);
            if (!vsf_test_kv_append(kv_buf, sizeof(kv_buf), role_kv, false)) {
                has_error = true;
                break;
            }
        } else if (strcmp(arg, "--run") == 0) {
            do_run = true;
            if ((i + 1 < argc) && (argv[i + 1] != NULL) && (argv[i + 1][0] != '-') &&
                (strchr(argv[i + 1], '=') == NULL)) {
                if ((argv[i + 1][0] == '\0') || (strlen(argv[i + 1]) >= 256u)) {
                    has_error = true;
                    break;
                }
                run_filter = argv[++i];
                explicit_run_filter = true;
            }
        } else if (strchr(arg, '=') != NULL) {
            if (!vsf_test_kv_append(kv_buf, sizeof(kv_buf), arg, false)) {
                has_error = true;
                break;
            }
        } else {
            has_error = true;
            break;
        }
    }

    if (has_error) {
        __vsf_test_cli_print_usage(eng, prog);
        return 2;
    }
    if (do_help) {
        __vsf_test_cli_print_usage(eng, prog);
        return 0;
    }

    if (trace_lvl != NULL) {
        vsf_test_shell_cmd_trace(&eng->shell, trace_lvl);
    }

    if (do_shell && !do_fault_check && !do_info && !do_list && !do_cases && !do_run) {
        vsf_test_start(eng);
        return 0;
    }

    if (!do_fault_check && !do_info && !do_list && !do_cases && !do_run && !do_shell) {
        do_run = true;
    }

    vsf_test_emit_ready(eng);

    if (do_fault_check) {
        vsf_test_shell_cmd_fault_check(eng);
    }
    if (do_info) {
        vsf_test_shell_cmd_info(eng);
    }
    if (do_list) {
        vsf_test_shell_cmd_list(eng, list_filter);
        if (!do_cases && !do_run && !do_shell) {
            return (eng->suite_count > 0u) ? 0 : 1;
        }
    }
    if (do_cases) {
        vsf_test_shell_cmd_cases(eng, cases_filter);
        if (!do_run && !do_shell) {
            return (eng->suite_count > 0u) ? 0 : 1;
        }
    }

    int rc = 0;
    if (do_run) {
        if (!do_fault_check) {
            vsf_test_fault_check(eng);
        }
        vsf_test_run_summary_t summary = { 0 };
        const char *kv = (kv_buf[0] != '\0') ? kv_buf : NULL;
        vsf_test_run_filter(eng, run_filter, kv, &summary);
        if (summary.total == 0u) {
            if (explicit_run_filter) {
                __vsf_test_cli_print_error(eng, "no suites matched filter", run_filter);
            } else {
                __vsf_test_cli_print_error(eng, "no test cases registered", NULL);
            }
            rc = 1;
        } else {
            rc = ((summary.fail == 0u) && (summary.fault == 0u)) ? 0 : 1;
        }
    }

    if (do_shell) {
        vsf_test_shell_run(&eng->shell);
    }
    return rc;
}

#endif /* VSF_USE_TEST == ENABLED */
