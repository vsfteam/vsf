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

#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static bool __vsf_test_append_suite(vsf_test_t *test, const vsf_test_suite_t *suite);
static void __vsf_test_collect_suites(vsf_test_t *test);
static void __vsf_test_count_result(vsf_test_run_summary_t *summary, vsf_test_result_t result);
static void __vsf_test_emit_range_status(vsf_test_t *test, const vsf_test_suite_t *suite, int32_t only_case,
                                         vsf_test_result_t result, const char *reason, vsf_test_run_summary_t *summary);
static vsf_test_result_t __vsf_test_exec_case(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                                              const vsf_test_inst_t *inst, const char *kv);
static void __vsf_test_run_suite_with_inst(vsf_test_t *test, const vsf_test_suite_t *suite, const vsf_test_inst_t *inst,
                                           const char *kv, int32_t only_case, vsf_test_run_summary_t *summary);
static void __vsf_test_run_suite_range(vsf_test_t *test, const vsf_test_suite_t *suite, const char *kv,
                                       int32_t only_case, vsf_test_run_summary_t *summary);

/*============================ LOCAL VARIABLES ==============================*/

/* Single pointer retained only for legacy 0-arg VSF_TEST_ASSERT / vsf_test_param_get compatibility. */
static vsf_test_t *__vsf_test_active = NULL;

#if VSF_TEST_CFG_NO_SECTION_SCAN != ENABLED
VSF_CAL_LINK_SECTION_DECLARE(vsf_test_suite, const vsf_test_suite_t *);
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

vsf_test_t *vsf_test_resolve_engine(vsf_test_t *test)
{
    return (test != NULL) ? test : __vsf_test_active;
}

void vsf_test_copy_str(char *dst, size_t dst_size, const char *src)
{
    VSF_ASSERT(dst != NULL);
    VSF_ASSERT(dst_size > 0u);
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0u;
    while ((i + 1u < dst_size) && (src[i] != '\0')) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void vsf_test_abort_case(vsf_test_t *eng, vsf_test_result_t result)
{
    VSF_ASSERT(eng != NULL);
    if (eng->current_ctx != NULL) {
        eng->current_ctx->result = result;
        eng->current_ctx->finished = true;
    }
#if VSF_TEST_CFG_LONGJMP == ENABLED
    if (eng->active_jmp != NULL) {
        longjmp(*eng->active_jmp, 1);
    }
#endif
}

static bool __vsf_test_append_suite(vsf_test_t *test, const vsf_test_suite_t *suite)
{
    VSF_ASSERT(test != NULL);
    if ((suite == NULL) || (suite->name == NULL)) {
        return false;
    }
    for (uint16_t i = 0u; i < test->suite_count; i++) {
        if (test->suites[i] == suite) {
            return true;
        }
        if ((test->suites[i]->name != NULL) && (strcmp(test->suites[i]->name, suite->name) == 0)) {
            return true;
        }
    }
    if (test->suite_count >= VSF_TEST_CFG_MAX_SUITES) {
        return false;
    }
    test->suites[test->suite_count++] = suite;
    return true;
}

static void __vsf_test_collect_suites(vsf_test_t *test)
{
    VSF_ASSERT(test != NULL);
#if VSF_TEST_CFG_NO_SECTION_SCAN != ENABLED
    uintptr_t start = (uintptr_t)VSF_CAL_LINK_SECTION_BEGIN(vsf_test_suite, const vsf_test_suite_t *);
    uintptr_t stop = (uintptr_t)VSF_CAL_LINK_SECTION_END(vsf_test_suite, const vsf_test_suite_t *);
    if ((start != 0u) && (stop > start)) {
        for (uintptr_t addr = start; (addr + sizeof(const vsf_test_suite_t *)) <= stop;
             addr += sizeof(const vsf_test_suite_t *)) {
            const vsf_test_suite_t *suite = NULL;
            memcpy(&suite, (const void *)addr, sizeof(suite));
            if (suite != NULL) {
                __vsf_test_append_suite(test, suite);
            }
        }
    }
#else
    VSF_UNUSED_PARAM(test);
#endif
}

static void __vsf_test_count_result(vsf_test_run_summary_t *summary, vsf_test_result_t result)
{
    VSF_ASSERT(summary != NULL);
    summary->total++;
    switch (result) {
    case VSF_TEST_RESULT_PASS:
        summary->pass++;
        break;
    case VSF_TEST_RESULT_FAIL:
        summary->fail++;
        break;
    case VSF_TEST_RESULT_SKIP:
        summary->skip++;
        break;
    case VSF_TEST_RESULT_FAULT:
        summary->fault++;
        break;
    }
}

static void __vsf_test_emit_range_status(vsf_test_t *test, const vsf_test_suite_t *suite, int32_t only_case,
                                         vsf_test_result_t result, const char *reason, vsf_test_run_summary_t *summary)
{
    uint16_t begin = (only_case >= 0) ? (uint16_t)only_case : 0u;
    uint16_t end = (only_case >= 0) ? (uint16_t)(only_case + 1) : suite->case_count;
    for (uint16_t ci = begin; ci < end; ci++) {
        vsf_test_emit_case_result(test, suite, ci, result, 0u, reason);
        if (summary != NULL) {
            __vsf_test_count_result(summary, result);
        }
    }
}

static vsf_test_result_t __vsf_test_exec_case(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                                              const vsf_test_inst_t *inst, const char *kv)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(suite != NULL);
    VSF_ASSERT(suite->run_fn != NULL);

    if (vsf_test_is_faulted(test, suite->name, case_idx)) {
        vsf_test_emit_case_result(test, suite, case_idx, VSF_TEST_RESULT_FAULT, 0u, "prior_fault");
        return VSF_TEST_RESULT_FAULT;
    }

    const void *case_params = NULL;
    void *case_user_data = NULL;
    if (suite->params_table != NULL) {
        case_params = (const uint8_t *)suite->params_table + ((size_t)case_idx * suite->params_stride);
        if (suite->params_stride == 0u) {
            case_user_data = (void *)(uintptr_t)suite->params_table;
        }
    } else if (suite->params_stride > 0u) {
        case_params = (const uint8_t *)(suite + 1) + ((size_t)case_idx * suite->params_stride);
    }

    char merged_kv[256];
    const char *effective_kv = NULL;
    if (!vsf_test_kv_merge(test, suite->name, kv, merged_kv, sizeof(merged_kv), &effective_kv)) {
        vsf_test_write_str(test, "ERROR: merged kv overflow" VSF_TEST_CFG_LINEEND);
        vsf_test_emit_case_result(test, suite, case_idx, VSF_TEST_RESULT_FAIL, 0u, "kv_overflow");
        return VSF_TEST_RESULT_FAIL;
    }

    vsf_test_ctx_t case_env;
    memset(&case_env, 0, sizeof(case_env));
    case_env.engine = test;
    case_env.suite = suite;
    case_env.inst = inst;
    case_env.params = case_params;
    case_env.kv_params = effective_kv;
    case_env.case_idx = case_idx;
    case_env.result = VSF_TEST_RESULT_PASS;
    case_env.finished = false;
    case_env.user_data = case_user_data;

    vsf_test_persist_mark_start(test, suite, case_idx);
    vsf_test_wdt_feed(test);

    uint64_t start_us = vsf_test_uptime_us_ctx(test);
    vsf_test_emit_case_start(test, suite, case_idx, inst, start_us);

#if VSF_TEST_CFG_EMIT_MARKERS == ENABLED
    vsf_test_delay_ms_ctx(test, VSF_TEST_MARKER_DELAY_MS);
#endif

    vsf_test_t *prev_active = __vsf_test_active;
    vsf_test_ctx_t *prev_ctx = test->current_ctx;
    __vsf_test_active = test;
    test->current_ctx = &case_env;
    test->skip_reason[0] = '\0';

    bool eda_timed_out = false;

    if (suite->exec_mode == VSF_TEST_EXEC_EDA) {
#if VSF_TEST_CFG_USE_EDA == ENABLED
        suite->run_fn(&case_env, case_idx, inst, effective_kv);
        uint32_t timeout_ms = (suite->timeout_ms > 0u) ? suite->timeout_ms : VSF_TEST_CFG_INTERNAL_TIMEOUT_MS;
        uint64_t wait_start = vsf_test_uptime_us_ctx(test);
        uint64_t limit_us = (uint64_t)timeout_ms * 1000ULL;
        uint32_t polls = 0u;
        while (!case_env.finished) {
            if (vsf_test_has_uptime_ctx(test)) {
                if ((vsf_test_uptime_us_ctx(test) - wait_start) >= limit_us) {
                    case_env.result = VSF_TEST_RESULT_FAIL;
                    eda_timed_out = true;
                    break;
                }
            } else if (polls >= timeout_ms) {
                case_env.result = VSF_TEST_RESULT_FAIL;
                eda_timed_out = true;
                break;
            }
            vsf_test_delay_ms_ctx(test, 1u);
            vsf_test_wdt_feed(test);
            polls++;
        }
#else
        case_env.result = VSF_TEST_RESULT_SKIP;
        vsf_test_copy_str(test->skip_reason, sizeof(test->skip_reason), "no_kernel");
#endif
    } else {
#if VSF_TEST_CFG_LONGJMP == ENABLED
        jmp_buf *prev_jmp = test->active_jmp;
        jmp_buf jmp;
        test->active_jmp = &jmp;
        if (setjmp(jmp) == 0) {
            suite->run_fn(&case_env, case_idx, inst, effective_kv);
        }
        test->active_jmp = prev_jmp;
#else
        suite->run_fn(&case_env, case_idx, inst, effective_kv);
#endif
    }

    uint64_t dur_us = vsf_test_uptime_us_ctx(test) - start_us;
    test->current_ctx = prev_ctx;
    __vsf_test_active = prev_active;

    vsf_test_persist_mark_done(test, suite, case_idx);
    vsf_test_wdt_feed(test);

    const char *reason = NULL;
    if (case_env.result == VSF_TEST_RESULT_FAIL) {
        reason = eda_timed_out ? "eda_timeout" : "assert_fail";
    } else if (case_env.result == VSF_TEST_RESULT_SKIP) {
        reason = (test->skip_reason[0] != '\0') ? test->skip_reason : "skipped";
    } else if (case_env.result == VSF_TEST_RESULT_FAULT) {
        reason = (test->skip_reason[0] != '\0') ? test->skip_reason : "fault";
    }
    vsf_test_emit_case_result(test, suite, case_idx, case_env.result, dur_us, reason);

#if VSF_TEST_CFG_EMIT_MARKERS == ENABLED
    vsf_test_delay_ms_ctx(test, VSF_TEST_MARKER_DELAY_MS);
#endif

    return case_env.result;
}

static void __vsf_test_run_suite_with_inst(vsf_test_t *test, const vsf_test_suite_t *suite, const vsf_test_inst_t *inst,
                                           const char *kv, int32_t only_case, vsf_test_run_summary_t *summary)
{
    if ((inst != NULL) && (test->port != NULL) && (test->port->hw_config != NULL)) {
        test->port->hw_config(test->port->target, suite->cap_req, inst, true);
    }

    vsf_test_ctx_t setup_env;
    memset(&setup_env, 0, sizeof(setup_env));
    setup_env.engine = test;
    setup_env.suite = suite;
    setup_env.inst = inst;
    setup_env.kv_params = kv;

    bool setup_ok = true;
    vsf_test_t *prev_active = __vsf_test_active;
    __vsf_test_active = test;
    if (suite->setup != NULL) {
        test->current_ctx = &setup_env;
        setup_ok = suite->setup(&setup_env, inst);
        test->current_ctx = NULL;
    }

    uint16_t begin = (only_case >= 0) ? (uint16_t)only_case : 0u;
    uint16_t end = (only_case >= 0) ? (uint16_t)(only_case + 1) : suite->case_count;

    if (!setup_ok) {
        __vsf_test_emit_range_status(test, suite, only_case, VSF_TEST_RESULT_SKIP, "setup_failed", summary);
    } else {
        for (uint16_t ci = begin; ci < end; ci++) {
            vsf_test_result_t r = __vsf_test_exec_case(test, suite, ci, inst, kv);
            if (summary != NULL) {
                __vsf_test_count_result(summary, r);
            }
        }
        if (suite->teardown != NULL) {
            test->current_ctx = &setup_env;
            suite->teardown(&setup_env, inst);
            test->current_ctx = NULL;
        }
    }
    __vsf_test_active = prev_active;

    if ((inst != NULL) && (test->port != NULL) && (test->port->hw_config != NULL)) {
        test->port->hw_config(test->port->target, suite->cap_req, inst, false);
    }
}

static void __vsf_test_run_suite_range(vsf_test_t *test, const vsf_test_suite_t *suite, const char *kv,
                                       int32_t only_case, vsf_test_run_summary_t *summary)
{
    if ((suite == NULL) || (suite->run_fn == NULL) || (suite->case_count == 0u)) {
        return;
    }
    if ((only_case >= 0) && ((uint16_t)only_case >= suite->case_count)) {
        return;
    }

    char merged_kv[256];
    const char *effective_kv = NULL;
    char inst_name[VSF_TEST_CFG_PARAM_BUF_SIZE];
    inst_name[0] = '\0';

    if (!vsf_test_kv_merge(test, suite->name, kv, merged_kv, sizeof(merged_kv), &effective_kv) ||
        !vsf_test_kv_extract(effective_kv, "inst", inst_name, sizeof(inst_name))) {
        vsf_test_write_str(test, "ERROR: kv overflow" VSF_TEST_CFG_LINEEND);
        __vsf_test_emit_range_status(test, suite, only_case, VSF_TEST_RESULT_FAIL, "kv_overflow", summary);
        return;
    }

    if ((suite->cap_req == NULL) || (suite->cap_req[0] == '\0')) {
        if (inst_name[0] != '\0') {
            uint16_t matched_named = 0u;
            for (uint16_t i = 0u; i < test->instance_count; i++) {
                const vsf_test_inst_t *inst = test->instances[i];
                if ((inst != NULL) && (inst->name != NULL) && (strcmp(inst->name, inst_name) == 0)) {
                    __vsf_test_run_suite_with_inst(test, suite, inst, kv, only_case, summary);
                    matched_named++;
                }
            }
            if (matched_named == 0u) {
                __vsf_test_emit_range_status(test, suite, only_case, VSF_TEST_RESULT_SKIP, "no_inst", summary);
            }
            return;
        }
        __vsf_test_run_suite_with_inst(test, suite, NULL, kv, only_case, summary);
        return;
    }

    uint16_t matched_insts = 0u;
    for (uint16_t i = 0u; i < test->instance_count; i++) {
        const vsf_test_inst_t *inst = test->instances[i];
        if ((inst != NULL) && (inst->cap_tag != NULL) && (strcmp(inst->cap_tag, suite->cap_req) == 0)) {
            if ((inst_name[0] != '\0') && ((inst->name == NULL) || (strcmp(inst->name, inst_name) != 0))) {
                continue;
            }
            __vsf_test_run_suite_with_inst(test, suite, inst, kv, only_case, summary);
            matched_insts++;
        }
    }

    if (matched_insts == 0u) {
        __vsf_test_emit_range_status(test, suite, only_case, VSF_TEST_RESULT_SKIP, "no_inst", summary);
    }
}

void vsf_test_init(vsf_test_t *test, const vsf_test_port_t *port)
{
    VSF_ASSERT(test != NULL);
    memset(test, 0, sizeof(*test));

#if VSF_TEST_CFG_PORT_STDIO == ENABLED
    test->port = (port != NULL) ? port : &vsf_test_port_stdio;
#else
    test->port = port;
#endif

    __vsf_test_active = test;
    __vsf_test_collect_suites(test);

    if ((test->port != NULL) && (test->port->wdt_init != NULL)) {
        test->port->wdt_init(test->port->target, VSF_TEST_CFG_INTERNAL_TIMEOUT_MS);
    }

    vsf_test_shell_init(&test->shell, test);
    test->initialized = true;
}

void vsf_test_start(vsf_test_t *test)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    if (!eng->initialized) {
        vsf_test_init(eng, eng->port);
    }

    vsf_test_t *prev_active = __vsf_test_active;
    __vsf_test_active = eng;
    vsf_test_fault_check(eng);
    vsf_test_emit_ready(eng);
    vsf_test_shell_run(&eng->shell);
    __vsf_test_active = prev_active;
}

void vsf_test_run(const vsf_test_port_t *port)
{
    vsf_test_t local_test;
    vsf_test_t *prev_active = __vsf_test_active;
    vsf_test_init(&local_test, port);
    vsf_test_start(&local_test);
    __vsf_test_active = prev_active;
}

vsf_test_t *vsf_test_active(void)
{
    return __vsf_test_active;
}

bool vsf_test_register_suite(vsf_test_t *test, const vsf_test_suite_t *suite)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    return __vsf_test_append_suite(eng, suite);
}

bool vsf_test_register_inst(vsf_test_t *test, const vsf_test_inst_t *inst)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    if ((inst == NULL) || (inst->cap_tag == NULL)) {
        return false;
    }
    for (uint16_t i = 0u; i < eng->instance_count; i++) {
        if (eng->instances[i] == inst) {
            return true;
        }
    }
    if (eng->instance_count >= VSF_TEST_CFG_MAX_INSTANCES) {
        return false;
    }
    eng->instances[eng->instance_count++] = inst;
    return true;
}

bool vsf_test_config_suite(vsf_test_t *test, const char *name, const char *kv)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    if ((name == NULL) || (kv == NULL) || (name[0] == '\0')) {
        return false;
    }
    size_t name_len = strlen(name);
    size_t kv_len = strlen(kv);
    if ((name_len >= sizeof(eng->suite_configs[0].suite_name)) || (kv_len >= sizeof(eng->suite_configs[0].kv)) ||
        !vsf_test_kv_validate(kv)) {
        vsf_test_write_str(eng, "ERROR: suite config exceeds capacity" VSF_TEST_CFG_LINEEND);
        return false;
    }
    for (uint16_t i = 0u; i < eng->suite_config_count; i++) {
        if (strcmp(eng->suite_configs[i].suite_name, name) == 0) {
            memcpy(eng->suite_configs[i].kv, kv, kv_len + 1u);
            return true;
        }
    }
    if (eng->suite_config_count >= VSF_TEST_CFG_MAX_SUITE_CONFIGS) {
        vsf_test_write_str(eng, "ERROR: suite config table full" VSF_TEST_CFG_LINEEND);
        return false;
    }
    vsf_test_suite_cfg_t *slot = &eng->suite_configs[eng->suite_config_count++];
    memcpy(slot->suite_name, name, name_len + 1u);
    memcpy(slot->kv, kv, kv_len + 1u);
    return true;
}

const char *vsf_test_get_suite_config(const vsf_test_t *test, const char *name)
{
    const vsf_test_t *eng = (test != NULL) ? test : __vsf_test_active;
    VSF_ASSERT(eng != NULL);
    if (name == NULL) {
        return "";
    }
    for (uint16_t i = 0u; i < eng->suite_config_count; i++) {
        if (strcmp(eng->suite_configs[i].suite_name, name) == 0) {
            return eng->suite_configs[i].kv;
        }
    }
    return "";
}

vsf_test_result_t vsf_test_run_suite_case(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                                          const vsf_test_inst_t *inst, const char *kv)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    if ((suite == NULL) || (suite->run_fn == NULL) || (case_idx >= suite->case_count)) {
        return VSF_TEST_RESULT_SKIP;
    }
    return __vsf_test_exec_case(eng, suite, case_idx, inst, kv);
}

void vsf_test_run_suite(vsf_test_t *test, const vsf_test_suite_t *suite, const char *kv,
                        vsf_test_run_summary_t *summary)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    __vsf_test_run_suite_range(eng, suite, kv, -1, summary);
}

void vsf_test_run_filter(vsf_test_t *test, const char *filter, const char *kv, vsf_test_run_summary_t *summary)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    vsf_test_run_summary_t local_sum;
    memset(&local_sum, 0, sizeof(local_sum));

    char suite_pat[256];
    int32_t only_case = -1;
    bool filter_ok = true;
    if (filter != NULL) {
        size_t flen = strlen(filter);
        if (flen >= sizeof(suite_pat)) {
            vsf_test_write_str(eng, "ERROR: filter exceeds capacity" VSF_TEST_CFG_LINEEND);
            filter_ok = false;
            local_sum.fail = 1u;
        } else {
            memcpy(suite_pat, filter, flen + 1u);
            char *hash = strchr(suite_pat, '#');
            if (hash != NULL) {
                *hash = '\0';
                char *endp = NULL;
                only_case = (int32_t)strtol(hash + 1, &endp, 10);
                if ((hash[1] == '\0') || (endp == (hash + 1)) || (*endp != '\0') || (only_case < 0)) {
                    vsf_test_write_str(eng, "ERROR: invalid case index" VSF_TEST_CFG_LINEEND);
                    filter_ok = false;
                    local_sum.fail = 1u;
                }
            }
        }
    } else {
        suite_pat[0] = '*';
        suite_pat[1] = '\0';
    }

    uint64_t t0_us = vsf_test_uptime_us_ctx(eng);
    if (filter_ok) {
        for (uint16_t i = 0u; i < eng->suite_count; i++) {
            const vsf_test_suite_t *suite = eng->suites[i];
            if (vsf_test_suite_matches(suite, suite_pat)) {
                __vsf_test_run_suite_range(eng, suite, kv, only_case, &local_sum);
            }
        }
    }
    uint64_t t1_us = vsf_test_uptime_us_ctx(eng);
    local_sum.dur_ms = (t1_us >= t0_us) ? ((t1_us - t0_us) / 1000ULL) : 0ULL;

    vsf_test_emit_done(eng, &local_sum);

    if (summary != NULL) {
        *summary = local_sum;
    }
}

void vsf_test_finish(vsf_test_ctx_t *runner, vsf_test_result_t result)
{
    VSF_ASSERT(runner != NULL);
    runner->result = result;
    runner->finished = true;
}

void vsf_test_fault(vsf_test_ctx_t *runner, const char *reason)
{
    VSF_ASSERT(runner != NULL);
    vsf_test_t *eng = (runner->engine != NULL) ? runner->engine : __vsf_test_active;
    VSF_ASSERT(eng != NULL);
    vsf_test_copy_str(eng->skip_reason, sizeof(eng->skip_reason), (reason != NULL) ? reason : "fault");
    runner->result = VSF_TEST_RESULT_FAULT;
    runner->finished = true;
}

bool vsf_test_has_uptime_ctx(const vsf_test_t *test)
{
    const vsf_test_t *eng = (test != NULL) ? test : __vsf_test_active;
    return (eng != NULL) && (eng->port != NULL) && (eng->port->uptime_us != NULL);
}

uint64_t vsf_test_uptime_us_ctx(const vsf_test_t *test)
{
    const vsf_test_t *eng = (test != NULL) ? test : __vsf_test_active;
    if ((eng != NULL) && (eng->port != NULL) && (eng->port->uptime_us != NULL)) {
        return eng->port->uptime_us(eng->port->target);
    }
    return 0u;
}

void vsf_test_delay_ms_ctx(const vsf_test_t *test, uint32_t ms)
{
    const vsf_test_t *eng = (test != NULL) ? test : __vsf_test_active;
    if ((eng != NULL) && (eng->port != NULL) && (eng->port->delay_ms != NULL)) {
        eng->port->delay_ms(eng->port->target, ms);
        return;
    }
    for (volatile uint32_t i = 0u; i < (ms * VSF_TEST_CFG_BUSY_WAIT_CYCLES_PER_MS); i++) {
        /* fallback L0 busy wait */
    }
}

bool vsf_test_has_uptime(void)
{
    return vsf_test_has_uptime_ctx(NULL);
}

uint64_t vsf_test_uptime_us(void)
{
    return vsf_test_uptime_us_ctx(NULL);
}

void vsf_test_delay_ms(uint32_t ms)
{
    vsf_test_delay_ms_ctx(NULL, ms);
}

#if VSF_TEST_CFG_LONGJMP == ENABLED
void vsf_test_assert_trap_arm(vsf_test_t *test, jmp_buf *env)
{
    vsf_test_t *eng = (test != NULL) ? test : __vsf_test_active;
    if (eng != NULL) {
        eng->assert_trap_jmp = env;
        eng->assert_trap_expr = NULL;
        eng->assert_trap_file = NULL;
        eng->assert_trap_line = 0u;
    }
}

void vsf_test_assert_trap_disarm(vsf_test_t *test)
{
    vsf_test_t *eng = (test != NULL) ? test : __vsf_test_active;
    if (eng != NULL) {
        eng->assert_trap_jmp = NULL;
    }
}

bool vsf_test_on_assert_fail(const char *file, uint32_t line, const char *expr)
{
    vsf_test_t *eng = __vsf_test_active;
    if ((eng != NULL) && (eng->assert_trap_jmp != NULL)) {
        jmp_buf *target = eng->assert_trap_jmp;
        eng->assert_trap_jmp = NULL;
        eng->assert_trap_file = file;
        eng->assert_trap_line = line;
        eng->assert_trap_expr = expr;
        longjmp(*target, 1);
    }
    return false;
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
