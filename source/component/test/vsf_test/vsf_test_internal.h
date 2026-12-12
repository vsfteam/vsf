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

#ifndef __VSF_TEST_INTERNAL_H__
#define __VSF_TEST_INTERNAL_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_test.h"

#if VSF_USE_TEST == ENABLED

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_test_t *vsf_test_resolve_engine(vsf_test_t *test);
extern void vsf_test_copy_str(char *dst, size_t dst_size, const char *src);
extern void vsf_test_abort_case(vsf_test_t *eng, vsf_test_result_t result);

extern char *vsf_test_skip_ws(char *p);
extern char *vsf_test_next_tok(char **cursor);
extern bool vsf_test_kv_append(char *dst, size_t dst_size, const char *kv, bool require_eq);

extern void vsf_test_fmt_u64(char *buf, size_t size, uint64_t val);
extern const char *vsf_test_reset_reason_str(vsf_test_reset_reason_t reason);
extern void vsf_test_emit_ready(vsf_test_t *test);
extern void vsf_test_emit_case_start(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                                     const vsf_test_inst_t *inst, uint64_t ts_us);
extern void vsf_test_emit_case_result(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                                      vsf_test_result_t result, uint64_t dur_us, const char *reason);
extern void vsf_test_emit_done(vsf_test_t *test, const vsf_test_run_summary_t *summary);

extern bool vsf_test_kv_validate(const char *kv);
extern bool vsf_test_kv_merge(const vsf_test_t *test, const char *suite_name, const char *kv, char *out_buf,
                              size_t out_size, const char **effective_out);
extern bool vsf_test_kv_extract(const char *kv, const char *key, char *out_val, size_t out_size);
extern bool vsf_test_suite_matches(const vsf_test_suite_t *suite, const char *filter);

extern void vsf_test_persist_mark_start(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx);
extern void vsf_test_persist_mark_done(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx);
extern void vsf_test_wdt_feed(vsf_test_t *test);

extern void vsf_test_shell_cmd_info(vsf_test_t *eng);
extern void vsf_test_shell_cmd_list(vsf_test_t *eng, const char *filter);
extern void vsf_test_shell_cmd_cases(vsf_test_t *eng, const char *filter);
extern void vsf_test_shell_cmd_fault_check(vsf_test_t *eng);
extern void vsf_test_shell_cmd_trace(vsf_test_shell_t *shell, const char *arg);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_INTERNAL_H__ */
