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

static const char *__vsf_test_shell_arch_name(void);
static const char *__vsf_test_shell_kernel_name(void);
static void __vsf_test_shell_cmd_run(vsf_test_t *eng, char *cursor);
static void __vsf_test_shell_cmd_config(vsf_test_t *eng, char *cursor);
static void __vsf_test_shell_cmd_fault_clear(vsf_test_t *eng);
static void __vsf_test_shell_cmd_help(vsf_test_t *eng);
static void __vsf_test_shell_notify_overflow(vsf_test_shell_t *shell);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static const char *__vsf_test_shell_arch_name(void)
{
#if defined(__x86_64__) || defined(_M_X64)
    return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "aarch64";
#elif defined(__ARM_ARCH_7EM__)
    return "cortex-m4";
#elif defined(__ARM_ARCH_6M__)
    return "cortex-m0";
#elif defined(__ARM_ARCH) || defined(__arm__)
    return "arm";
#elif defined(__riscv)
    return "riscv";
#elif defined(__xtensa__)
    return "xtensa-lx6";
#else
    return "unknown";
#endif
}

static const char *__vsf_test_shell_kernel_name(void)
{
#if VSF_TEST_CFG_USE_EDA == ENABLED
    return "eda";
#else
    return "none";
#endif
}

void vsf_test_shell_cmd_info(vsf_test_t *eng)
{
    VSF_ASSERT(eng != NULL);
    const vsf_test_port_t *port = eng->port;
    bool has_wdt = (port != NULL) && (port->wdt_init != NULL);
    bool has_persist = (port != NULL) && (port->persist_load != NULL) && (port->persist_save != NULL);

    vsf_test_write_str(eng, "@VT INFO");
    vsf_test_emit_kv_str(eng, "arch", __vsf_test_shell_arch_name());
    vsf_test_emit_kv_str(eng, "kernel", __vsf_test_shell_kernel_name());
    vsf_test_emit_kv_str(eng, "wdt", has_wdt ? "1" : "0");
    vsf_test_emit_kv_str(eng, "persist", has_persist ? "1" : "0");

    char suites_buf[16];
    vsf_test_fmt_u64(suites_buf, sizeof(suites_buf), (uint64_t)eng->suite_count);
    vsf_test_emit_kv_str(eng, "suites", suites_buf);

    if ((port != NULL) && (port->board_profile != NULL) && (port->board_profile[0] != '\0')) {
        char prof[192];
        size_t n = 0u;
        const char *s = port->board_profile;
        while ((s[n] != '\0') && (n + 1u < sizeof(prof))) {
            prof[n] = (s[n] == ',') ? ' ' : s[n];
            n++;
        }
        prof[n] = '\0';
        vsf_test_write_str(eng, " ");
        vsf_test_write_str(eng, prof);
    }
    vsf_test_write_str(eng, VSF_TEST_SHELL_CFG_LINEEND);
}

void vsf_test_shell_cmd_list(vsf_test_t *eng, const char *filter)
{
    VSF_ASSERT(eng != NULL);
    if ((filter != NULL) && (strlen(filter) >= 256u)) {
        vsf_test_write_str(eng, "ERROR: filter too long" VSF_TEST_SHELL_CFG_LINEEND);
        return;
    }
    for (uint16_t i = 0u; i < eng->suite_count; i++) {
        const vsf_test_suite_t *s = eng->suites[i];
        if (!vsf_test_suite_matches(s, filter)) {
            continue;
        }
        char idx_buf[16];
        char cnt_buf[16];
        vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)i);
        vsf_test_fmt_u64(cnt_buf, sizeof(cnt_buf), (uint64_t)s->case_count);

        vsf_test_write_str(eng, "@VT SUITE");
        vsf_test_emit_kv_str(eng, "idx", idx_buf);
        vsf_test_emit_kv_str(eng, "name", s->name);
        vsf_test_emit_kv_str(eng, "cases", cnt_buf);
        vsf_test_emit_kv_str(eng, "tags", (s->tags != NULL && s->tags[0] != '\0') ? s->tags : "-");
        vsf_test_emit_kv_str(eng, "cap", (s->cap_req != NULL && s->cap_req[0] != '\0') ? s->cap_req : "none");
        vsf_test_write_str(eng, VSF_TEST_SHELL_CFG_LINEEND);
    }
}

void vsf_test_shell_cmd_cases(vsf_test_t *eng, const char *filter)
{
    VSF_ASSERT(eng != NULL);
    if ((filter != NULL) && (strlen(filter) >= 256u)) {
        vsf_test_write_str(eng, "ERROR: filter too long" VSF_TEST_SHELL_CFG_LINEEND);
        return;
    }
    for (uint16_t i = 0u; i < eng->suite_count; i++) {
        const vsf_test_suite_t *s = eng->suites[i];
        if (!vsf_test_suite_matches(s, filter)) {
            continue;
        }
        uint32_t tmo = (s->timeout_ms > 0u) ? s->timeout_ms : VSF_TEST_CFG_INTERNAL_TIMEOUT_MS;
        char tmo_buf[20];
        vsf_test_fmt_u64(tmo_buf, sizeof(tmo_buf), (uint64_t)tmo);
        for (uint16_t ci = 0u; ci < s->case_count; ci++) {
            char ci_buf[16];
            vsf_test_fmt_u64(ci_buf, sizeof(ci_buf), (uint64_t)ci);
            vsf_test_write_str(eng, "@VT CASE");
            vsf_test_emit_kv_str(eng, "suite", s->name);
            vsf_test_emit_kv_str(eng, "case", ci_buf);
            vsf_test_emit_kv_str(eng, "timeout_ms", tmo_buf);
            vsf_test_write_str(eng, VSF_TEST_SHELL_CFG_LINEEND);
        }
    }
}

static void __vsf_test_shell_cmd_run(vsf_test_t *eng, char *cursor)
{
    const char *first = vsf_test_next_tok(&cursor);
    const char *filter = "*";
    char kv_buf[256];
    kv_buf[0] = '\0';

    if (first != NULL) {
        if (strchr(first, '=') != NULL) {
            if (!vsf_test_kv_append(kv_buf, sizeof(kv_buf), first, false)) {
                vsf_test_write_str(eng, "ERROR: run kv exceeds capacity" VSF_TEST_SHELL_CFG_LINEEND);
                return;
            }
        } else {
            if (strlen(first) >= 256u) {
                vsf_test_write_str(eng, "ERROR: run filter exceeds capacity" VSF_TEST_SHELL_CFG_LINEEND);
                return;
            }
            filter = first;
        }
    }

    char *tok = NULL;
    while ((tok = vsf_test_next_tok(&cursor)) != NULL) {
        if (!vsf_test_kv_append(kv_buf, sizeof(kv_buf), tok, false)) {
            vsf_test_write_str(eng, "ERROR: run kv exceeds capacity" VSF_TEST_SHELL_CFG_LINEEND);
            return;
        }
    }

    vsf_test_run_filter(eng, filter, (kv_buf[0] != '\0') ? kv_buf : NULL, NULL);
}

static void __vsf_test_shell_cmd_config(vsf_test_t *eng, char *cursor)
{
    const char *suite_name = vsf_test_next_tok(&cursor);
    const char *kv = vsf_test_skip_ws(cursor);
    if ((suite_name == NULL) || (kv[0] == '\0')) {
        vsf_test_write_str(eng, "Usage: vt config <suite> <k=v,...>" VSF_TEST_SHELL_CFG_LINEEND);
        return;
    }
    vsf_test_config_suite(eng, suite_name, kv);
}

void vsf_test_shell_cmd_fault_check(vsf_test_t *eng)
{
    VSF_ASSERT(eng != NULL);
    if (vsf_test_fault_check(eng)) {
        return;
    }
    if (eng->has_last_fault) {
        char idx_buf[16];
        vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)eng->last_fault.case_idx);
        vsf_test_write_str(eng, "@VT FAULT");
        vsf_test_emit_kv_str(eng, "suite", eng->last_fault.suite_name);
        vsf_test_emit_kv_str(eng, "case", idx_buf);
        vsf_test_emit_kv_str(eng, "reason", "recorded");
        vsf_test_emit_kv_str(eng, "detail", (eng->last_fault.detail[0] != '\0') ? eng->last_fault.detail : "hang");
        vsf_test_write_str(eng, VSF_TEST_SHELL_CFG_LINEEND);
        return;
    }
    vsf_test_write_str(eng, "@VT INFO fault=none" VSF_TEST_SHELL_CFG_LINEEND);
}

static void __vsf_test_shell_cmd_fault_clear(vsf_test_t *eng)
{
    vsf_test_fault_clear(eng);
    vsf_test_write_str(eng, "@VT INFO fault=cleared" VSF_TEST_SHELL_CFG_LINEEND);
}

void vsf_test_shell_cmd_trace(vsf_test_shell_t *shell, const char *arg)
{
    static const char *const level_names[] = { "none", "error", "warn", "info", "debug" };
    VSF_ASSERT(shell != NULL);
    VSF_ASSERT(shell->engine != NULL);
    if ((arg == NULL) || (arg[0] == '\0')) {
        uint8_t lvl = (shell->trace_level < 5u) ? shell->trace_level : 3u;
        vsf_test_write_str(shell->engine, "trace=");
        vsf_test_write_str(shell->engine, level_names[lvl]);
        vsf_test_write_str(shell->engine, VSF_TEST_SHELL_CFG_LINEEND);
        return;
    }
    for (uint8_t i = 0u; i < 5u; i++) {
        if (strcmp(arg, level_names[i]) == 0) {
            shell->trace_level = i;
            return;
        }
    }
    vsf_test_write_str(shell->engine, "Usage: vt trace <none|error|warn|info|debug>" VSF_TEST_SHELL_CFG_LINEEND);
}

static void __vsf_test_shell_cmd_help(vsf_test_t *eng)
{
    vsf_test_write_str(eng, "Commands:" VSF_TEST_SHELL_CFG_LINEEND "  vt info" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt list [filter|tag:<t>]" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt cases [filter]" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt run [filter|suite#idx] [k=v ...]" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt config <suite> <k=v,...>" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt fault-check" VSF_TEST_SHELL_CFG_LINEEND "  vt fault-clear" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt trace <none|error|warn|info|debug>" VSF_TEST_SHELL_CFG_LINEEND
                            "  vt help" VSF_TEST_SHELL_CFG_LINEEND);
}

void vsf_test_shell_init(vsf_test_shell_t *shell, vsf_test_t *engine)
{
    VSF_ASSERT(shell != NULL);
    VSF_ASSERT(engine != NULL);
    shell->engine = engine;
    shell->trace_level = VSF_TEST_TRACE_LVL_INFO;
    shell->stop_requested = false;
    shell->ext_cmd_fn = NULL;
    shell->ext_overflow_fn = NULL;
    shell->ext_user_ptr = NULL;
}

void vsf_test_shell_set_ext_handler(vsf_test_t *test, vsf_test_shell_ext_cmd_fn_t cmd_fn,
                                    vsf_test_shell_ext_overflow_fn_t overflow_fn, void *user_ptr)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    eng->shell.ext_cmd_fn = cmd_fn;
    eng->shell.ext_overflow_fn = overflow_fn;
    eng->shell.ext_user_ptr = user_ptr;
}

static void __vsf_test_shell_notify_overflow(vsf_test_shell_t *shell)
{
    vsf_test_write_str(shell->engine, "ERROR: line overflow" VSF_TEST_SHELL_CFG_LINEEND);
    if (shell->ext_overflow_fn != NULL) {
        shell->ext_overflow_fn(shell->engine, shell->ext_user_ptr);
    }
}

void vsf_test_shell_exec(vsf_test_shell_t *shell, char *line)
{
    VSF_ASSERT(shell != NULL);
    VSF_ASSERT(shell->engine != NULL);
    if (line == NULL) {
        return;
    }
    if (strlen(line) >= VSF_TEST_SHELL_LINE_BUF_SIZE) {
        __vsf_test_shell_notify_overflow(shell);
        return;
    }
    char *cursor = vsf_test_skip_ws(line);
    if (*cursor == '\0') {
        return;
    }

    char *prefix = vsf_test_next_tok(&cursor);
    if ((prefix == NULL) || (strcmp(prefix, "vt") != 0)) {
        vsf_test_write_str(shell->engine, "Unknown command. Try 'vt help'" VSF_TEST_SHELL_CFG_LINEEND);
        return;
    }

    char *cmd = vsf_test_next_tok(&cursor);
    if ((cmd == NULL) || (strcmp(cmd, "help") == 0)) {
        __vsf_test_shell_cmd_help(shell->engine);
    } else if (strcmp(cmd, "info") == 0) {
        vsf_test_shell_cmd_info(shell->engine);
    } else if (strcmp(cmd, "list") == 0) {
        const char *filter = vsf_test_next_tok(&cursor);
        vsf_test_shell_cmd_list(shell->engine, filter);
    } else if (strcmp(cmd, "cases") == 0) {
        const char *filter = vsf_test_next_tok(&cursor);
        vsf_test_shell_cmd_cases(shell->engine, filter);
    } else if (strcmp(cmd, "run") == 0) {
        __vsf_test_shell_cmd_run(shell->engine, cursor);
    } else if (strcmp(cmd, "config") == 0) {
        __vsf_test_shell_cmd_config(shell->engine, cursor);
    } else if (strcmp(cmd, "fault-check") == 0) {
        vsf_test_shell_cmd_fault_check(shell->engine);
    } else if (strcmp(cmd, "fault-clear") == 0) {
        __vsf_test_shell_cmd_fault_clear(shell->engine);
    } else if (strcmp(cmd, "trace") == 0) {
        const char *arg = vsf_test_next_tok(&cursor);
        vsf_test_shell_cmd_trace(shell, arg);
    } else if ((shell->ext_cmd_fn != NULL) && shell->ext_cmd_fn(shell->engine, cmd, cursor, shell->ext_user_ptr)) {
        /* Handled by registered shell extension. */
    } else {
        vsf_test_write_str(shell->engine, "Unknown command. Try 'vt help'" VSF_TEST_SHELL_CFG_LINEEND);
    }
}

void vsf_test_shell_run(vsf_test_shell_t *shell)
{
    VSF_ASSERT(shell != NULL);
    VSF_ASSERT(shell->engine != NULL);
    if ((shell->engine->port == NULL) || (shell->engine->port->read_byte == NULL)) {
        return;
    }

    char line[VSF_TEST_SHELL_LINE_BUF_SIZE];
    size_t len = 0u;
    bool overflowed = false;
    vsf_test_write_str(shell->engine, "> ");

    while (!shell->stop_requested) {
        uint8_t ch = 0u;
        int rc = shell->engine->port->read_byte(shell->engine->port->target, &ch);
        if (rc < 0) {
            if (overflowed) {
                __vsf_test_shell_notify_overflow(shell);
            } else if (len > 0u) {
                line[len] = '\0';
                vsf_test_shell_exec(shell, line);
            }
            len = 0u;
            overflowed = false;
            break;
        }
        if (rc == 0) {
            vsf_test_delay_ms_ctx(shell->engine, 1u);
            continue;
        }
        if ((ch == '\n') || (ch == '\r')) {
            if (overflowed) {
                __vsf_test_shell_notify_overflow(shell);
                len = 0u;
                overflowed = false;
                vsf_test_write_str(shell->engine, "> ");
            } else if (len > 0u) {
                line[len] = '\0';
                vsf_test_shell_exec(shell, line);
                len = 0u;
                vsf_test_write_str(shell->engine, "> ");
            }
        } else if (overflowed) {
            continue;
        } else if ((ch == '\b') || (ch == 0x7Fu)) {
            if (len > 0u) {
                len--;
            }
        } else if ((len + 1u) < sizeof(line)) {
            line[len++] = (char)ch;
        } else {
            overflowed = true;
        }
    }
}

#endif /* VSF_USE_TEST == ENABLED */
