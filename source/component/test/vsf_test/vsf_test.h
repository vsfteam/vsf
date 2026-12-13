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

#ifndef __VSF_TEST_H__
#define __VSF_TEST_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_test_cfg.h"

#if VSF_USE_TEST == ENABLED

#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "./vsf_test_port.h"
#include "./vsf_test_shell.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/

#if VSF_TEST_CFG_NO_SECTION_SCAN == ENABLED
#define VSF_TEST_SUITE_REGISTER(_sym) typedef int __vt_reg_unused_##_sym
#else
#define VSF_TEST_SUITE_REGISTER(_sym) \
    VSF_CAL_LINK_SECTION_ITEM(vsf_test_suite, const vsf_test_suite_t *, __vt_reg_##_sym, &(_sym))
#endif

#define VSF_TEST_REGISTER_SUITE(_eng, _sym) vsf_test_register_suite((_eng), &(_sym))

#define __VSF_TEST_IS_UNSIGNED(_x) \
    _Generic((_x),                 \
        unsigned char: 1,          \
        unsigned short: 1,         \
        unsigned int: 1,           \
        unsigned long: 1,          \
        unsigned long long: 1,     \
        _Bool: 1,                  \
        default: 0)

#define VSF_TEST_ASSERT_CTX(_ctx, _cond)                                                                       \
    do {                                                                                                       \
        if (!(_cond)) {                                                                                        \
            vsf_test_assert_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_cond, "true", "false"); \
        }                                                                                                      \
    } while (0)

#define VSF_TEST_ASSERT_EQ_CTX(_ctx, _actual, _expect)                                                            \
    do {                                                                                                          \
        int64_t _vt_a = (int64_t)(_actual);                                                                       \
        int64_t _vt_b = (int64_t)(_expect);                                                                       \
        bool _vt_u = (__VSF_TEST_IS_UNSIGNED(_actual) != 0) || (__VSF_TEST_IS_UNSIGNED(_expect) != 0);            \
        if (_vt_a != _vt_b) {                                                                                     \
            vsf_test_assert_eq_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_actual " == " #_expect, \
                                        _vt_a, _vt_b, _vt_u);                                                     \
        }                                                                                                         \
    } while (0)

#define VSF_TEST_ASSERT_NE_CTX(_ctx, _actual, _unexpect)                                                            \
    do {                                                                                                            \
        int64_t _vt_a = (int64_t)(_actual);                                                                         \
        int64_t _vt_b = (int64_t)(_unexpect);                                                                       \
        bool _vt_u = (__VSF_TEST_IS_UNSIGNED(_actual) != 0) || (__VSF_TEST_IS_UNSIGNED(_unexpect) != 0);            \
        if (_vt_a == _vt_b) {                                                                                       \
            vsf_test_assert_ne_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_actual " != " #_unexpect, \
                                        _vt_a, _vt_b, _vt_u);                                                       \
        }                                                                                                           \
    } while (0)

#define VSF_TEST_ASSERT_HEX_EQ_CTX(_ctx, _actual, _expect)                                                         \
    do {                                                                                                           \
        uint64_t _vt_a = (uint64_t)(_actual);                                                                      \
        uint64_t _vt_b = (uint64_t)(_expect);                                                                      \
        if (_vt_a != _vt_b) {                                                                                      \
            vsf_test_assert_hex_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_actual " == " #_expect, \
                                         _vt_a, _vt_b);                                                            \
        }                                                                                                          \
    } while (0)

#define VSF_TEST_ASSERT_RANGE_CTX(_ctx, _val, _lo, _hi)                                              \
    do {                                                                                             \
        int64_t _vt_v = (int64_t)(_val);                                                             \
        int64_t _vt_lo = (int64_t)(_lo);                                                             \
        int64_t _vt_hi = (int64_t)(_hi);                                                             \
        if ((_vt_v < _vt_lo) || (_vt_v > _vt_hi)) {                                                  \
            vsf_test_assert_range_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__,           \
                                           #_val " in [" #_lo ".." #_hi "]", _vt_v, _vt_lo, _vt_hi); \
        }                                                                                            \
    } while (0)

#define VSF_TEST_ASSERT_MEM_EQ_CTX(_ctx, _actual, _expect, _len)                                                    \
    vsf_test_assert_mem_eq_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_actual " == " #_expect, (_actual), \
                               (_expect), (size_t)(_len))

#define VSF_TEST_ASSERT_ERR_CTX(_ctx, _err, _expect)                                                           \
    do {                                                                                                       \
        int32_t _vt_e = (int32_t)(_err);                                                                       \
        int32_t _vt_exp = (int32_t)(_expect);                                                                  \
        if (_vt_e != _vt_exp) {                                                                                \
            vsf_test_assert_eq_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_err " == " #_expect, \
                                        (int64_t)_vt_e, (int64_t)_vt_exp, false);                              \
        }                                                                                                      \
    } while (0)

#define VSF_TEST_ASSERT_ERR_NONE_CTX(_ctx, _err) VSF_TEST_ASSERT_ERR_CTX((_ctx), (_err), VSF_ERR_NONE)

#define VSF_TEST_WAIT_UNTIL_CTX(_ctx, _cond, _timeout_ms)                                                           \
    do {                                                                                                            \
        vsf_test_ctx_t *_vt_ctx = (_ctx);                                                                           \
        vsf_test_t *_vt_eng = (_vt_ctx != NULL) ? _vt_ctx->engine : vsf_test_active();                              \
        uint64_t _vt_start_us = vsf_test_uptime_us_ctx(_vt_eng);                                                    \
        uint64_t _vt_limit_us = (uint64_t)(_timeout_ms) * 1000ULL;                                                  \
        uint32_t _vt_polls = 0u;                                                                                    \
        bool _vt_ok = false;                                                                                        \
        while (1) {                                                                                                 \
            if (_cond) {                                                                                            \
                _vt_ok = true;                                                                                      \
                break;                                                                                              \
            }                                                                                                       \
            if (vsf_test_has_uptime_ctx(_vt_eng)) {                                                                 \
                if ((vsf_test_uptime_us_ctx(_vt_eng) - _vt_start_us) >= _vt_limit_us) {                             \
                    break;                                                                                          \
                }                                                                                                   \
            } else if (_vt_polls >= (uint32_t)(_timeout_ms)) {                                                      \
                break;                                                                                              \
            }                                                                                                       \
            vsf_test_delay_ms_ctx(_vt_eng, 1u);                                                                     \
            _vt_polls++;                                                                                            \
        }                                                                                                           \
        if (!_vt_ok) {                                                                                              \
            vsf_test_assert_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, #_cond, "true before timeout", \
                                     "timeout");                                                                    \
        }                                                                                                           \
    } while (0)

#ifndef VSF_TEST_CFG_ASSERT_TRAP
#define VSF_TEST_CFG_ASSERT_TRAP DISABLED
#endif

#if VSF_TEST_CFG_LONGJMP == ENABLED
#define VSF_TEST_EXPECT_ASSERT_CTX(_ctx, _stmt)                                                        \
    do {                                                                                               \
        vsf_test_ctx_t *_vt_ctx = (_ctx);                                                              \
        vsf_test_t *_vt_eng = (_vt_ctx != NULL) ? _vt_ctx->engine : vsf_test_active();                 \
        jmp_buf _vt_trap_env;                                                                          \
        bool _vt_trapped = false;                                                                      \
        vsf_test_assert_trap_arm(_vt_eng, &_vt_trap_env);                                              \
        if (setjmp(_vt_trap_env) == 0) {                                                               \
            _stmt;                                                                                     \
        } else {                                                                                       \
            _vt_trapped = true;                                                                        \
        }                                                                                              \
        vsf_test_assert_trap_disarm(_vt_eng);                                                          \
        if (!_vt_trapped) {                                                                            \
            vsf_test_assert_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__,                   \
                                     "EXPECT_ASSERT(" #_stmt ")", "assert_fired", "no_assert");        \
        }                                                                                              \
    } while (0)
#define VSF_TEST_EXPECT_ASSERT(_stmt) VSF_TEST_EXPECT_ASSERT_CTX(NULL, _stmt)

#define VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(_ctx, _expr)                                                 \
    do {                                                                                               \
        vsf_test_ctx_t *_vt_ctx = (_ctx);                                                              \
        vsf_test_t *_vt_eng = (_vt_ctx != NULL) ? _vt_ctx->engine : vsf_test_active();                 \
        jmp_buf _vt_trap_env;                                                                          \
        bool _vt_trapped = false;                                                                      \
        vsf_err_t _vt_err = VSF_ERR_NONE;                                                              \
        vsf_test_assert_trap_arm(_vt_eng, &_vt_trap_env);                                              \
        if (setjmp(_vt_trap_env) == 0) {                                                               \
            _vt_err = (_expr);                                                                         \
        } else {                                                                                       \
            _vt_trapped = true;                                                                        \
        }                                                                                              \
        vsf_test_assert_trap_disarm(_vt_eng);                                                          \
        if (!_vt_trapped && (_vt_err == VSF_ERR_NONE)) {                                               \
            vsf_test_assert_fail_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__,                   \
                                     "EXPECT_ASSERT_OR_ERR(" #_expr ")", "assert_or_err",              \
                                     "VSF_ERR_NONE");                                                  \
        }                                                                                              \
    } while (0)
#define VSF_TEST_EXPECT_ASSERT_OR_ERR(_expr) VSF_TEST_EXPECT_ASSERT_OR_ERR_CTX(NULL, _expr)
#endif

#define VSF_TEST_SKIP_CTX(_ctx, _reason) vsf_test_skip_ctx((_ctx), __FILE__, (uint32_t)__LINE__, __func__, (_reason))

#define VSF_TEST_STEP_CTX(_ctx, _name, _kv_fmt, ...)   vsf_test_step_ctx((_ctx), (_name), (_kv_fmt), ##__VA_ARGS__)

#define VSF_TEST_METRIC_CTX(_ctx, _key, _val_fmt, ...) vsf_test_metric_ctx((_ctx), (_key), (_val_fmt), ##__VA_ARGS__)

#define VSF_TEST_ASSERT(_cond)                             VSF_TEST_ASSERT_CTX(NULL, _cond)

#define VSF_TEST_ASSERT_EQ(_actual, _expect)               VSF_TEST_ASSERT_EQ_CTX(NULL, _actual, _expect)

#define VSF_TEST_ASSERT_NE(_actual, _unexpect)             VSF_TEST_ASSERT_NE_CTX(NULL, _actual, _unexpect)

#define VSF_TEST_ASSERT_HEX_EQ(_actual, _expect)           VSF_TEST_ASSERT_HEX_EQ_CTX(NULL, _actual, _expect)

#define VSF_TEST_ASSERT_RANGE(_val, _lo, _hi)              VSF_TEST_ASSERT_RANGE_CTX(NULL, _val, _lo, _hi)

#define VSF_TEST_ASSERT_MEM_EQ(_actual, _expect, _len)     VSF_TEST_ASSERT_MEM_EQ_CTX(NULL, _actual, _expect, _len)

#define VSF_TEST_ASSERT_ERR(_err, _expect)                 VSF_TEST_ASSERT_ERR_CTX(NULL, _err, _expect)

#define VSF_TEST_ASSERT_ERR_NONE(_err)                     VSF_TEST_ASSERT_ERR((_err), VSF_ERR_NONE)

#define VSF_TEST_WAIT_UNTIL(_cond, _timeout_ms)            VSF_TEST_WAIT_UNTIL_CTX(NULL, _cond, _timeout_ms)

#define VSF_TEST_SKIP(_reason)                             VSF_TEST_SKIP_CTX(NULL, _reason)

#define VSF_TEST_STEP(_name, _kv_fmt, ...)                 VSF_TEST_STEP_CTX(NULL, _name, _kv_fmt, ##__VA_ARGS__)

#define VSF_TEST_METRIC(_key, _val_fmt, ...)               VSF_TEST_METRIC_CTX(NULL, _key, _val_fmt, ##__VA_ARGS__)

#define VSF_TEST_TRACE_ERROR(...)            vsf_test_trace(VSF_TEST_TRACE_LVL_ERROR, __VA_ARGS__)
#define VSF_TEST_TRACE_WARN(...)             vsf_test_trace(VSF_TEST_TRACE_LVL_WARN, __VA_ARGS__)
#define VSF_TEST_TRACE_INFO(...)             vsf_test_trace(VSF_TEST_TRACE_LVL_INFO, __VA_ARGS__)
#define VSF_TEST_TRACE_DEBUG(...)            vsf_test_trace(VSF_TEST_TRACE_LVL_DEBUG, __VA_ARGS__)

/*============================ TYPES =========================================*/

typedef enum vsf_test_result_t {
    VSF_TEST_RESULT_PASS = 0,
    VSF_TEST_RESULT_SKIP,
    VSF_TEST_RESULT_FAIL,
    VSF_TEST_RESULT_FAULT,
} vsf_test_result_t;

typedef enum vsf_test_exec_mode_t {
    VSF_TEST_EXEC_SYNC = 0,
    VSF_TEST_EXEC_EDA,
} vsf_test_exec_mode_t;

typedef struct vsf_test_inst_t {
    const char *cap_tag;
    const char *name;
    void *handle;
} vsf_test_inst_t;

typedef struct vsf_test_suite_t vsf_test_suite_t;

typedef struct vsf_test_ctx_t {
    vsf_test_t *engine;
    const vsf_test_suite_t *suite;
    const vsf_test_inst_t *inst;
    const void *params;
    const char *kv_params;
    uint16_t case_idx;
    vsf_test_result_t result;
    bool finished;
    void *user_data;
} vsf_test_ctx_t;

struct vsf_test_suite_t {
    const char *name;
    const char *tags;
    const char *cap_req;
    vsf_test_exec_mode_t exec_mode;
    uint16_t case_count;
    uint16_t params_stride;
    uint32_t timeout_ms;
    const void *params_table;
    bool (*setup)(vsf_test_ctx_t *runner, const void *inst);
    void (*run_fn)(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv);
    void (*teardown)(vsf_test_ctx_t *runner, const void *inst);
    uint8_t needs_ready;
};

typedef struct vsf_test_fault_entry_t {
    char suite_name[48];
    uint16_t case_idx;
} vsf_test_fault_entry_t;

typedef struct vsf_test_suite_cfg_t {
    char suite_name[48];
    char kv[128];
} vsf_test_suite_cfg_t;

typedef struct vsf_test_run_summary_t {
    uint32_t total;
    uint32_t pass;
    uint32_t fail;
    uint32_t skip;
    uint32_t fault;
    uint64_t dur_ms;
} vsf_test_run_summary_t;

struct vsf_test_t {
    const vsf_test_port_t *port;
    const vsf_test_suite_t *suites[VSF_TEST_CFG_MAX_SUITES];
    uint16_t suite_count;
    const vsf_test_inst_t *instances[VSF_TEST_CFG_MAX_INSTANCES];
    uint16_t instance_count;
    vsf_test_fault_entry_t faults[VSF_TEST_CFG_MAX_FAULTS];
    uint16_t fault_count;
    vsf_test_persist_record_t last_fault;
    bool has_last_fault;
    vsf_test_suite_cfg_t suite_configs[VSF_TEST_CFG_MAX_SUITE_CONFIGS];
    uint16_t suite_config_count;
    vsf_test_ctx_t *current_ctx;
#if VSF_TEST_CFG_LONGJMP == ENABLED
    jmp_buf *active_jmp;
    jmp_buf *assert_trap_jmp;
    const char *assert_trap_expr;
    const char *assert_trap_file;
    uint32_t assert_trap_line;
#endif
    uint32_t persist_seq;
    char skip_reason[64];
    char param_scratch[4][VSF_TEST_CFG_PARAM_BUF_SIZE];
    uint8_t param_scratch_idx;
    vsf_test_shell_t shell;
    void *user_data;
    bool initialized;
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_test_init(vsf_test_t *test, const vsf_test_port_t *port);
extern void vsf_test_start(vsf_test_t *test);
extern void vsf_test_run(const vsf_test_port_t *port);
extern vsf_test_t *vsf_test_active(void);

extern bool vsf_test_register_suite(vsf_test_t *test, const vsf_test_suite_t *suite);
extern bool vsf_test_register_inst(vsf_test_t *test, const vsf_test_inst_t *inst);

extern bool vsf_test_fault_check(vsf_test_t *test);
extern void vsf_test_fault_clear(vsf_test_t *test);
extern bool vsf_test_is_faulted(const vsf_test_t *test, const char *suite_name, uint16_t case_idx);

extern bool vsf_test_config_suite(vsf_test_t *test, const char *name, const char *kv);
extern const char *vsf_test_get_suite_config(const vsf_test_t *test, const char *name);

extern vsf_test_result_t vsf_test_run_suite_case(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                                                 const vsf_test_inst_t *inst, const char *kv);
extern void vsf_test_run_suite(vsf_test_t *test, const vsf_test_suite_t *suite, const char *kv,
                               vsf_test_run_summary_t *summary);
extern void vsf_test_run_filter(vsf_test_t *test, const char *filter, const char *kv, vsf_test_run_summary_t *summary);
extern void vsf_test_finish(vsf_test_ctx_t *runner, vsf_test_result_t result);
extern void vsf_test_fault(vsf_test_ctx_t *runner, const char *reason);

extern const char *vsf_test_param_get_ctx(vsf_test_ctx_t *ctx, const char *key, const char *default_val);
extern long vsf_test_param_get_int_ctx(vsf_test_ctx_t *ctx, const char *key, long default_val);
extern const char *vsf_test_param_get(const char *key, const char *default_val);
extern long vsf_test_param_get_int(const char *key, long default_val);

extern bool vsf_test_has_uptime_ctx(const vsf_test_t *test);
extern uint64_t vsf_test_uptime_us_ctx(const vsf_test_t *test);
extern void vsf_test_delay_ms_ctx(const vsf_test_t *test, uint32_t ms);
extern bool vsf_test_has_uptime(void);
extern uint64_t vsf_test_uptime_us(void);
#if VSF_TEST_CFG_LONGJMP == ENABLED
extern void vsf_test_assert_trap_arm(vsf_test_t *test, jmp_buf *env);
extern void vsf_test_assert_trap_disarm(vsf_test_t *test);
extern bool vsf_test_on_assert_fail(const char *file, uint32_t line, const char *expr);
#endif
extern void vsf_test_delay_ms(uint32_t ms);

extern void vsf_test_write_str(vsf_test_t *test, const char *str);
extern void vsf_test_printf_ctx(vsf_test_t *test, const char *fmt, ...);
extern void vsf_test_printf(const char *fmt, ...);
extern void vsf_test_trace(uint8_t level, const char *fmt, ...);
extern void vsf_test_emit_kv_str(vsf_test_t *test, const char *key, const char *val);

extern void vsf_test_assert_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                     const char *expr, const char *expect, const char *actual);
extern void vsf_test_assert_eq_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                        const char *expr, int64_t actual, int64_t expect, bool is_unsigned);
extern void vsf_test_assert_ne_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                        const char *expr, int64_t actual, int64_t unexpect, bool is_unsigned);
extern void vsf_test_assert_hex_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                         const char *expr, uint64_t actual, uint64_t expect);
extern void vsf_test_assert_range_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                           const char *expr, int64_t val, int64_t lo, int64_t hi);
extern void vsf_test_assert_mem_eq_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                       const char *expr, const void *actual, const void *expect, size_t len);
extern void vsf_test_skip_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                              const char *reason);
extern void vsf_test_step_ctx(vsf_test_ctx_t *ctx, const char *name, const char *kv_fmt, ...);
extern void vsf_test_metric_ctx(vsf_test_ctx_t *ctx, const char *key, const char *val_fmt, ...);
extern void vsf_test_reboot_ctx(vsf_test_ctx_t *ctx, uint8_t fault_code, const char *file, uint32_t line,
                                const char *func, const char *detail);

extern void vsf_test_assert_fail(const char *file, uint32_t line, const char *func, const char *expr,
                                 const char *expect, const char *actual);
extern void vsf_test_skip(const char *file, uint32_t line, const char *func, const char *reason);
extern void vsf_test_step(const char *name, const char *kv_fmt, ...);
extern void vsf_test_metric(const char *key, const char *val_fmt, ...);
extern void vsf_test_reboot(uint8_t fault_code, const char *file, uint32_t line, const char *func, const char *detail);

#ifdef __cplusplus
}
#endif

#include "./vsf_test_perf.h"

#endif /* VSF_USE_TEST == ENABLED */
#endif /* __VSF_TEST_H__ */
