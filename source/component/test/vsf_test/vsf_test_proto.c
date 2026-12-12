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
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_fmt_i64(char *buf, size_t size, int64_t val);
static void __vsf_test_fmt_hex64(char *buf, size_t size, uint64_t val);
static void __vsf_test_write_raw(vsf_test_t *test, const char *buf, size_t len);
static bool __vsf_test_needs_quotes(const char *val);
static void __vsf_test_emit_file(vsf_test_t *test, const char *file);
static const char *__vsf_test_kv_find(const char *kv, const char *key, size_t *val_len_out);
static bool __vsf_test_has_tag(const char *tags, const char *target);
static bool __vsf_test_glob_match(const char *pattern, const char *text);
static bool __vsf_test_suite_matches_one(const vsf_test_suite_t *suite, const char *filter);
static vsf_test_ctx_t *__vsf_test_resolve_ctx(vsf_test_ctx_t *ctx, vsf_test_t **eng_out);
static void __vsf_test_vprintf_raw(vsf_test_t *eng, const char *fmt, va_list ap);
static void __vsf_test_vstep(vsf_test_ctx_t *ctx, const char *name, const char *kv_fmt, va_list ap);
static void __vsf_test_vmetric(vsf_test_ctx_t *ctx, const char *key, const char *val_fmt, va_list ap);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

char *vsf_test_skip_ws(char *p)
{
    VSF_ASSERT(p != NULL);
    while ((*p == ' ') || (*p == '\t')) {
        p++;
    }
    return p;
}

char *vsf_test_next_tok(char **cursor)
{
    if ((cursor == NULL) || (*cursor == NULL)) {
        return NULL;
    }
    char *p = vsf_test_skip_ws(*cursor);
    if (*p == '\0') {
        *cursor = p;
        return NULL;
    }
    char *tok = p;
    while ((*p != '\0') && (*p != ' ') && (*p != '\t')) {
        p++;
    }
    if (*p != '\0') {
        *p = '\0';
        p++;
    }
    *cursor = p;
    return tok;
}

bool vsf_test_kv_append(char *dst, size_t dst_size, const char *kv, bool require_eq)
{
    if ((dst == NULL) || (dst_size == 0u) || (kv == NULL) || (kv[0] == '\0')) {
        return !require_eq;
    }
    if (require_eq) {
        const char *eq = strchr(kv, '=');
        if ((eq == NULL) || (eq == kv)) {
            return false;
        }
    }
    if (!vsf_test_kv_validate(kv)) {
        return false;
    }
    size_t cur_len = strlen(dst);
    size_t kv_len = strlen(kv);
    if (cur_len > 0u) {
        if ((cur_len + 1u + kv_len) >= dst_size) {
            return false;
        }
        dst[cur_len] = ',';
        memcpy(dst + cur_len + 1u, kv, kv_len + 1u);
    } else {
        if (kv_len >= dst_size) {
            return false;
        }
        memcpy(dst, kv, kv_len + 1u);
    }
    return true;
}

void vsf_test_fmt_u64(char *buf, size_t size, uint64_t val)
{
    VSF_ASSERT(buf != NULL);
    VSF_ASSERT(size > 0u);
    char tmp[24];
    size_t len = 0u;
    do {
        tmp[len++] = (char)('0' + (val % 10ULL));
        val /= 10ULL;
    } while ((val > 0ULL) && (len < sizeof(tmp)));

    size_t out = 0u;
    while ((len > 0u) && (out + 1u < size)) {
        buf[out++] = tmp[--len];
    }
    buf[out] = '\0';
}

static void __vsf_test_fmt_i64(char *buf, size_t size, int64_t val)
{
    VSF_ASSERT(buf != NULL);
    VSF_ASSERT(size > 0u);
    if (val < 0) {
        if (size < 2u) {
            buf[0] = '\0';
            return;
        }
        buf[0] = '-';
        uint64_t mag = (uint64_t)(-(val + 1)) + 1ULL;
        vsf_test_fmt_u64(buf + 1, size - 1u, mag);
        return;
    }
    vsf_test_fmt_u64(buf, size, (uint64_t)val);
}

static void __vsf_test_fmt_hex64(char *buf, size_t size, uint64_t val)
{
    static const char hex_digits[] = "0123456789abcdef";
    VSF_ASSERT(buf != NULL);
    VSF_ASSERT(size >= 4u);
    buf[0] = '0';
    buf[1] = 'x';
    char tmp[16];
    size_t len = 0u;
    do {
        tmp[len++] = hex_digits[val & 0xFULL];
        val >>= 4u;
    } while ((val > 0ULL) && (len < sizeof(tmp)));

    size_t out = 2u;
    while ((len > 0u) && (out + 1u < size)) {
        buf[out++] = tmp[--len];
    }
    buf[out] = '\0';
}

static void __vsf_test_write_raw(vsf_test_t *test, const char *buf, size_t len)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    VSF_ASSERT(buf != NULL);
    if ((eng->port == NULL) || (eng->port->write == NULL) || (len == 0u)) {
        return;
    }
    eng->port->write(eng->port->target, buf, (uint32_t)len);
}

static bool __vsf_test_needs_quotes(const char *val)
{
    if ((val == NULL) || (val[0] == '\0')) {
        return true;
    }
    for (size_t i = 0u; val[i] != '\0'; i++) {
        char c = val[i];
        if ((c == ' ') || (c == '\t') || (c == '"') || (c == '\\') || (c == '\n') || (c == '\r') || (c == '=')) {
            return true;
        }
    }
    return false;
}

static void __vsf_test_emit_file(vsf_test_t *test, const char *file)
{
    if (file == NULL) {
        vsf_test_emit_kv_str(test, "file", "unknown");
        return;
    }
    char norm[128];
    size_t n = 0u;
    for (size_t i = 0u; (file[i] != '\0') && (n + 1u < sizeof(norm)); i++) {
        norm[n++] = (file[i] == '\\') ? '/' : file[i];
    }
    norm[n] = '\0';
    vsf_test_emit_kv_str(test, "file", norm);
}

const char *vsf_test_reset_reason_str(vsf_test_reset_reason_t reason)
{
    switch (reason) {
    case VSF_TEST_RESET_COLD:
        return "cold";
    case VSF_TEST_RESET_WDT:
        return "wdt";
    case VSF_TEST_RESET_FAULT:
        return "fault";
    case VSF_TEST_RESET_EXTERNAL:
        return "external";
    default:
        return "unknown";
    }
}

void vsf_test_emit_ready(vsf_test_t *test)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    vsf_test_reset_reason_t reason = VSF_TEST_RESET_COLD;
    if ((eng->port != NULL) && (eng->port->reset_reason != NULL)) {
        reason = eng->port->reset_reason(eng->port->target);
    }

    char count_buf[16];
    vsf_test_fmt_u64(count_buf, sizeof(count_buf), (uint64_t)eng->suite_count);

    vsf_test_write_str(eng, "@VT READY abi=1");
    vsf_test_emit_kv_str(eng, "suites", count_buf);
    vsf_test_emit_kv_str(eng, "reset", vsf_test_reset_reason_str(reason));
    vsf_test_write_str(eng, VSF_TEST_CFG_LINEEND);
}

void vsf_test_emit_case_start(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                              const vsf_test_inst_t *inst, uint64_t ts_us)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(suite != NULL);
    VSF_ASSERT(suite->name != NULL);

    char idx_buf[16];
    char ts_buf[24];
    vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)case_idx);
    vsf_test_fmt_u64(ts_buf, sizeof(ts_buf), ts_us);

    vsf_test_write_str(test, "@VT START");
    vsf_test_emit_kv_str(test, "suite", suite->name);
    vsf_test_emit_kv_str(test, "case", idx_buf);
    vsf_test_emit_kv_str(test, "inst", (inst != NULL && inst->name != NULL) ? inst->name : "none");
    vsf_test_emit_kv_str(test, "ts_us", ts_buf);
    vsf_test_write_str(test, VSF_TEST_CFG_LINEEND);

    if (suite->needs_ready != 0u) {
        vsf_test_write_str(test, "@VT READY_IO");
        vsf_test_emit_kv_str(test, "suite", suite->name);
        vsf_test_emit_kv_str(test, "case", idx_buf);
        vsf_test_write_str(test, VSF_TEST_CFG_LINEEND);
    }
}

void vsf_test_emit_case_result(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx,
                               vsf_test_result_t result, uint64_t dur_us, const char *reason)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(suite != NULL);
    VSF_ASSERT(suite->name != NULL);

    char dur_buf[24];
    char idx_buf[16];
    vsf_test_fmt_u64(dur_buf, sizeof(dur_buf), dur_us);
    vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)case_idx);

    const char *tag = "@VT PASS";
    if (result == VSF_TEST_RESULT_FAIL) {
        tag = "@VT FAIL";
    } else if ((result == VSF_TEST_RESULT_SKIP) || (result == VSF_TEST_RESULT_FAULT)) {
        tag = "@VT SKIP";
    }

    vsf_test_write_str(test, tag);
    vsf_test_emit_kv_str(test, "suite", suite->name);
    vsf_test_emit_kv_str(test, "case", idx_buf);
    vsf_test_emit_kv_str(test, "dur_us", dur_buf);
    if ((result != VSF_TEST_RESULT_PASS) && (reason != NULL) && (reason[0] != '\0')) {
        vsf_test_emit_kv_str(test, "reason", reason);
    }
    vsf_test_write_str(test, VSF_TEST_CFG_LINEEND);
}

void vsf_test_emit_done(vsf_test_t *test, const vsf_test_run_summary_t *summary)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(summary != NULL);

    char buf_total[16];
    char buf_pass[16];
    char buf_fail[16];
    char buf_skip[16];
    char buf_fault[16];
    char buf_dur[24];
    vsf_test_fmt_u64(buf_total, sizeof(buf_total), summary->total);
    vsf_test_fmt_u64(buf_pass, sizeof(buf_pass), summary->pass);
    vsf_test_fmt_u64(buf_fail, sizeof(buf_fail), summary->fail);
    vsf_test_fmt_u64(buf_skip, sizeof(buf_skip), summary->skip);
    vsf_test_fmt_u64(buf_fault, sizeof(buf_fault), summary->fault);
    vsf_test_fmt_u64(buf_dur, sizeof(buf_dur), summary->dur_ms);

    vsf_test_write_str(test, "@VT DONE");
    vsf_test_emit_kv_str(test, "total", buf_total);
    vsf_test_emit_kv_str(test, "pass", buf_pass);
    vsf_test_emit_kv_str(test, "fail", buf_fail);
    vsf_test_emit_kv_str(test, "skip", buf_skip);
    vsf_test_emit_kv_str(test, "fault", buf_fault);
    vsf_test_emit_kv_str(test, "dur_ms", buf_dur);
    vsf_test_write_str(test, VSF_TEST_CFG_LINEEND);
}

bool vsf_test_kv_validate(const char *kv)
{
    if ((kv == NULL) || (kv[0] == '\0')) {
        return true;
    }
    const char *p = kv;
    while (*p != '\0') {
        while ((*p == ',') || (*p == ' ') || (*p == '\t')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const char *tok_end = p;
        const char *eq = NULL;
        while ((*tok_end != '\0') && (*tok_end != ',') && (*tok_end != ' ') && (*tok_end != '\t')) {
            if ((*tok_end == '=') && (eq == NULL)) {
                eq = tok_end;
            }
            tok_end++;
        }
        if (eq != NULL) {
            size_t val_len = (size_t)(tok_end - (eq + 1));
            if (val_len >= VSF_TEST_CFG_PARAM_BUF_SIZE) {
                return false;
            }
        }
        p = tok_end;
    }
    return true;
}

bool vsf_test_kv_merge(const vsf_test_t *test, const char *suite_name, const char *kv, char *out_buf, size_t out_size,
                       const char **effective_out)
{
    VSF_ASSERT(out_buf != NULL);
    VSF_ASSERT(out_size > 0u);
    VSF_ASSERT(effective_out != NULL);

    const char *saved_kv = vsf_test_get_suite_config(test, suite_name);
    if ((kv != NULL) && (kv[0] != '\0') && !vsf_test_kv_validate(kv)) {
        return false;
    }
    if ((saved_kv != NULL) && (saved_kv[0] != '\0') && !vsf_test_kv_validate(saved_kv)) {
        return false;
    }

    if ((kv != NULL) && (kv[0] != '\0') && (saved_kv != NULL) && (saved_kv[0] != '\0')) {
        size_t kv_len = strlen(kv);
        size_t saved_len = strlen(saved_kv);
        if ((kv_len + 1u + saved_len) >= out_size) {
            return false;
        }
        memcpy(out_buf, kv, kv_len);
        out_buf[kv_len] = ',';
        memcpy(out_buf + kv_len + 1u, saved_kv, saved_len);
        out_buf[kv_len + 1u + saved_len] = '\0';
        *effective_out = out_buf;
        return true;
    }
    if ((kv != NULL) && (kv[0] != '\0')) {
        size_t kv_len = strlen(kv);
        if (kv_len >= out_size) {
            return false;
        }
        memcpy(out_buf, kv, kv_len + 1u);
        *effective_out = out_buf;
        return true;
    }
    if ((saved_kv != NULL) && (saved_kv[0] != '\0')) {
        size_t saved_len = strlen(saved_kv);
        if (saved_len >= out_size) {
            return false;
        }
        memcpy(out_buf, saved_kv, saved_len + 1u);
        *effective_out = out_buf;
        return true;
    }
    out_buf[0] = '\0';
    *effective_out = NULL;
    return true;
}

static const char *__vsf_test_kv_find(const char *kv, const char *key, size_t *val_len_out)
{
    if ((kv == NULL) || (kv[0] == '\0') || (key == NULL) || (key[0] == '\0')) {
        return NULL;
    }
    size_t key_len = strlen(key);
    const char *p = kv;
    while (*p != '\0') {
        while ((*p == ',') || (*p == ' ') || (*p == '\t')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if ((strncmp(p, key, key_len) == 0) && (p[key_len] == '=')) {
            const char *val_start = p + key_len + 1u;
            const char *val_end = val_start;
            while ((*val_end != '\0') && (*val_end != ',') && (*val_end != ' ') && (*val_end != '\t')) {
                val_end++;
            }
            *val_len_out = (size_t)(val_end - val_start);
            return val_start;
        }
        while ((*p != '\0') && (*p != ',') && (*p != ' ') && (*p != '\t')) {
            p++;
        }
    }
    return NULL;
}

bool vsf_test_kv_extract(const char *kv, const char *key, char *out_val, size_t out_size)
{
    VSF_ASSERT(out_val != NULL);
    VSF_ASSERT(out_size > 0u);
    out_val[0] = '\0';
    size_t copy_len = 0u;
    const char *val_start = __vsf_test_kv_find(kv, key, &copy_len);
    if (val_start == NULL) {
        return true;
    }
    if (copy_len >= out_size) {
        return false;
    }
    memcpy(out_val, val_start, copy_len);
    out_val[copy_len] = '\0';
    return true;
}

static bool __vsf_test_has_tag(const char *tags, const char *target)
{
    if ((tags == NULL) || (target == NULL) || (target[0] == '\0')) {
        return false;
    }
    size_t target_len = strlen(target);
    const char *p = tags;
    while (*p != '\0') {
        while ((*p == ',') || (*p == ' ')) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const char *end = p;
        while ((*end != '\0') && (*end != ',') && (*end != ' ')) {
            end++;
        }
        size_t tok_len = (size_t)(end - p);
        if ((tok_len == target_len) && (strncmp(p, target, tok_len) == 0)) {
            return true;
        }
        p = end;
    }
    return false;
}

static bool __vsf_test_glob_match(const char *pattern, const char *text)
{
    if ((pattern == NULL) || (text == NULL)) {
        return false;
    }
    const char *star_pat = NULL;
    const char *star_text = NULL;
    while (*text != '\0') {
        if (*pattern == '*') {
            star_pat = pattern++;
            star_text = text;
        } else if ((*pattern == '?') || (*pattern == *text)) {
            pattern++;
            text++;
        } else if (star_pat != NULL) {
            pattern = star_pat + 1;
            text = ++star_text;
        } else {
            return false;
        }
    }
    while (*pattern == '*') {
        pattern++;
    }
    return (*pattern == '\0');
}

static bool __vsf_test_suite_matches_one(const vsf_test_suite_t *suite, const char *filter)
{
    if ((filter == NULL) || (filter[0] == '\0') || (strcmp(filter, "*") == 0)) {
        return true;
    }
    if (strncmp(filter, "tag:", 4u) == 0) {
        return __vsf_test_has_tag(suite->tags, filter + 4);
    }
    if (strncmp(filter, "!tag:", 5u) == 0) {
        return !__vsf_test_has_tag(suite->tags, filter + 5);
    }
    return __vsf_test_glob_match(filter, suite->name);
}

bool vsf_test_suite_matches(const vsf_test_suite_t *suite, const char *filter)
{
    if (suite == NULL) {
        return false;
    }
    if ((filter == NULL) || (filter[0] == '\0') || (strcmp(filter, "*") == 0)) {
        return true;
    }
    if (strchr(filter, ',') == NULL) {
        return __vsf_test_suite_matches_one(suite, filter);
    }

    char buf[256];
    size_t len = strlen(filter);
    if (len >= sizeof(buf)) {
        return false;
    }
    memcpy(buf, filter, len);
    buf[len] = '\0';

    char *tok = buf;
    while ((tok != NULL) && (*tok != '\0')) {
        char *comma = strchr(tok, ',');
        if (comma != NULL) {
            *comma = '\0';
        }
        if ((tok[0] != '\0') && __vsf_test_suite_matches_one(suite, tok)) {
            return true;
        }
        tok = (comma != NULL) ? (comma + 1) : NULL;
    }
    return false;
}

const char *vsf_test_param_get_ctx(vsf_test_ctx_t *ctx, const char *key, const char *default_val)
{
    vsf_test_t *eng = NULL;
    vsf_test_ctx_t *eff = __vsf_test_resolve_ctx(ctx, &eng);
    if ((eng == NULL) || (eff == NULL) || (eff->kv_params == NULL) || (key == NULL) || (key[0] == '\0')) {
        return default_val;
    }

    size_t copy_len = 0u;
    const char *val_start = __vsf_test_kv_find(eff->kv_params, key, &copy_len);
    if ((val_start == NULL) || (copy_len >= VSF_TEST_CFG_PARAM_BUF_SIZE)) {
        return default_val;
    }
    char *dst = eng->param_scratch[eng->param_scratch_idx & 3u];
    eng->param_scratch_idx++;
    memcpy(dst, val_start, copy_len);
    dst[copy_len] = '\0';
    return dst;
}

long vsf_test_param_get_int_ctx(vsf_test_ctx_t *ctx, const char *key, long default_val)
{
    const char *val = vsf_test_param_get_ctx(ctx, key, NULL);
    if ((val == NULL) || (val[0] == '\0')) {
        return default_val;
    }
    char *end = NULL;
    long parsed = strtol(val, &end, 0);
    if (end == val) {
        return default_val;
    }
    return parsed;
}

const char *vsf_test_param_get(const char *key, const char *default_val)
{
    return vsf_test_param_get_ctx(NULL, key, default_val);
}

long vsf_test_param_get_int(const char *key, long default_val)
{
    return vsf_test_param_get_int_ctx(NULL, key, default_val);
}

static vsf_test_ctx_t *__vsf_test_resolve_ctx(vsf_test_ctx_t *ctx, vsf_test_t **eng_out)
{
    vsf_test_t *eng = (ctx != NULL && ctx->engine != NULL) ? ctx->engine : vsf_test_active();
    *eng_out = eng;
    if (ctx != NULL) {
        return ctx;
    }
    return (eng != NULL) ? eng->current_ctx : NULL;
}

void vsf_test_write_str(vsf_test_t *test, const char *str)
{
    VSF_ASSERT(str != NULL);
    __vsf_test_write_raw(test, str, strlen(str));
}

static void __vsf_test_vprintf_raw(vsf_test_t *test, const char *fmt, va_list ap)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    VSF_ASSERT(fmt != NULL);
    char buf[256];
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    if (n > 0) {
        size_t len = ((size_t)n >= sizeof(buf)) ? (sizeof(buf) - 1u) : (size_t)n;
        __vsf_test_write_raw(eng, buf, len);
    }
}

void vsf_test_printf_ctx(vsf_test_t *test, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    __vsf_test_vprintf_raw(test, fmt, ap);
    va_end(ap);
}

void vsf_test_printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    __vsf_test_vprintf_raw(NULL, fmt, ap);
    va_end(ap);
}

void vsf_test_trace(uint8_t level, const char *fmt, ...)
{
    vsf_test_t *eng = vsf_test_resolve_engine(NULL);
    VSF_ASSERT(eng != NULL);
    if (level > eng->shell.trace_level) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    __vsf_test_vprintf_raw(eng, fmt, ap);
    va_end(ap);
}

void vsf_test_emit_kv_str(vsf_test_t *test, const char *key, const char *val)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(key != NULL);
    vsf_test_write_str(test, " ");
    vsf_test_write_str(test, key);
    vsf_test_write_str(test, "=");
    if (!__vsf_test_needs_quotes(val)) {
        vsf_test_write_str(test, val);
        return;
    }

    vsf_test_write_str(test, "\"");
    if (val != NULL) {
        for (size_t i = 0u; val[i] != '\0'; i++) {
            char c = val[i];
            if (c == '"') {
                vsf_test_write_str(test, "\\\"");
            } else if (c == '\\') {
                vsf_test_write_str(test, "\\\\");
            } else if (c == '\n') {
                vsf_test_write_str(test, "\\n");
            } else if (c == '\r') {
                vsf_test_write_str(test, "\\r");
            } else {
                __vsf_test_write_raw(test, &c, 1u);
            }
        }
    }
    vsf_test_write_str(test, "\"");
}

void vsf_test_assert_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func, const char *expr,
                              const char *expect, const char *actual)
{
    vsf_test_t *eng = NULL;
    vsf_test_ctx_t *eff = __vsf_test_resolve_ctx(ctx, &eng);
    VSF_ASSERT(eng != NULL);

    const char *suite_name = "unknown";
    uint16_t case_idx = 0u;
    if ((eff != NULL) && (eff->suite != NULL)) {
        suite_name = eff->suite->name;
        case_idx = eff->case_idx;
    }

    char idx_buf[16];
    char line_buf[16];
    vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)case_idx);
    vsf_test_fmt_u64(line_buf, sizeof(line_buf), (uint64_t)line);

    vsf_test_write_str(eng, "@VT ASSERT_FAIL");
    vsf_test_emit_kv_str(eng, "suite", suite_name);
    vsf_test_emit_kv_str(eng, "case", idx_buf);
    __vsf_test_emit_file(eng, file);
    vsf_test_emit_kv_str(eng, "line", line_buf);
    vsf_test_emit_kv_str(eng, "func", (func != NULL) ? func : "unknown");
    vsf_test_emit_kv_str(eng, "expr", (expr != NULL) ? expr : "");
    vsf_test_emit_kv_str(eng, "expect", (expect != NULL) ? expect : "");
    vsf_test_emit_kv_str(eng, "actual", (actual != NULL) ? actual : "");
    vsf_test_write_str(eng, VSF_TEST_CFG_LINEEND);

    if (eff != NULL) {
        eff->result = VSF_TEST_RESULT_FAIL;
        eff->finished = true;
    }
    vsf_test_abort_case(eng, VSF_TEST_RESULT_FAIL);
}

void vsf_test_assert_eq_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                 const char *expr, int64_t actual, int64_t expect, bool is_unsigned)
{
    char exp_buf[32];
    char act_buf[32];
    if (is_unsigned) {
        vsf_test_fmt_u64(exp_buf, sizeof(exp_buf), (uint64_t)expect);
        vsf_test_fmt_u64(act_buf, sizeof(act_buf), (uint64_t)actual);
    } else {
        __vsf_test_fmt_i64(exp_buf, sizeof(exp_buf), expect);
        __vsf_test_fmt_i64(act_buf, sizeof(act_buf), actual);
    }
    vsf_test_assert_fail_ctx(ctx, file, line, func, expr, exp_buf, act_buf);
}

void vsf_test_assert_ne_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                 const char *expr, int64_t actual, int64_t unexpect, bool is_unsigned)
{
    char exp_buf[40];
    char act_buf[32];
    exp_buf[0] = '!';
    exp_buf[1] = '=';
    if (is_unsigned) {
        vsf_test_fmt_u64(exp_buf + 2, sizeof(exp_buf) - 2u, (uint64_t)unexpect);
        vsf_test_fmt_u64(act_buf, sizeof(act_buf), (uint64_t)actual);
    } else {
        __vsf_test_fmt_i64(exp_buf + 2, sizeof(exp_buf) - 2u, unexpect);
        __vsf_test_fmt_i64(act_buf, sizeof(act_buf), actual);
    }
    vsf_test_assert_fail_ctx(ctx, file, line, func, expr, exp_buf, act_buf);
}

void vsf_test_assert_hex_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                  const char *expr, uint64_t actual, uint64_t expect)
{
    char exp_buf[24];
    char act_buf[24];
    __vsf_test_fmt_hex64(exp_buf, sizeof(exp_buf), expect);
    __vsf_test_fmt_hex64(act_buf, sizeof(act_buf), actual);
    vsf_test_assert_fail_ctx(ctx, file, line, func, expr, exp_buf, act_buf);
}

void vsf_test_assert_range_fail_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                    const char *expr, int64_t val, int64_t lo, int64_t hi)
{
    char lo_buf[24];
    char hi_buf[24];
    char exp_buf[56];
    char act_buf[24];
    __vsf_test_fmt_i64(lo_buf, sizeof(lo_buf), lo);
    __vsf_test_fmt_i64(hi_buf, sizeof(hi_buf), hi);
    snprintf(exp_buf, sizeof(exp_buf), "[%s..%s]", lo_buf, hi_buf);
    __vsf_test_fmt_i64(act_buf, sizeof(act_buf), val);
    vsf_test_assert_fail_ctx(ctx, file, line, func, expr, exp_buf, act_buf);
}

void vsf_test_assert_mem_eq_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                const char *expr, const void *actual, const void *expect, size_t len)
{
    if (len == 0u) {
        return;
    }
    if ((actual == NULL) || (expect == NULL)) {
        vsf_test_assert_fail_ctx(ctx, file, line, func, expr, (expect != NULL) ? "non-null" : "NULL",
                                 (actual != NULL) ? "non-null" : "NULL");
        return;
    }
    const uint8_t *a = (const uint8_t *)actual;
    const uint8_t *e = (const uint8_t *)expect;
    for (size_t i = 0u; i < len; i++) {
        if (a[i] != e[i]) {
            char exp_buf[40];
            char act_buf[40];
            char off_buf[24];
            vsf_test_fmt_u64(off_buf, sizeof(off_buf), (uint64_t)i);
            snprintf(exp_buf, sizeof(exp_buf), "@%s:0x%02x", off_buf, (unsigned)e[i]);
            snprintf(act_buf, sizeof(act_buf), "@%s:0x%02x", off_buf, (unsigned)a[i]);
            vsf_test_assert_fail_ctx(ctx, file, line, func, expr, exp_buf, act_buf);
            return;
        }
    }
}

void vsf_test_skip_ctx(vsf_test_ctx_t *ctx, const char *file, uint32_t line, const char *func, const char *reason)
{
    VSF_UNUSED_PARAM(file);
    VSF_UNUSED_PARAM(line);
    VSF_UNUSED_PARAM(func);
    vsf_test_t *eng = NULL;
    vsf_test_ctx_t *eff = __vsf_test_resolve_ctx(ctx, &eng);
    VSF_ASSERT(eng != NULL);
    vsf_test_copy_str(eng->skip_reason, sizeof(eng->skip_reason), (reason != NULL) ? reason : "skipped");
    if (eff != NULL) {
        eff->result = VSF_TEST_RESULT_SKIP;
        eff->finished = true;
    }
    vsf_test_abort_case(eng, VSF_TEST_RESULT_SKIP);
}

static void __vsf_test_vstep(vsf_test_ctx_t *ctx, const char *name, const char *kv_fmt, va_list ap)
{
    vsf_test_t *eng = NULL;
    vsf_test_ctx_t *eff = __vsf_test_resolve_ctx(ctx, &eng);
    VSF_ASSERT(eng != NULL);

    const char *suite_name = "unknown";
    uint16_t case_idx = 0u;
    if ((eff != NULL) && (eff->suite != NULL)) {
        suite_name = eff->suite->name;
        case_idx = eff->case_idx;
    }

    char idx_buf[16];
    vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)case_idx);

    vsf_test_write_str(eng, "@VT STEP");
    vsf_test_emit_kv_str(eng, "suite", suite_name);
    vsf_test_emit_kv_str(eng, "case", idx_buf);
    vsf_test_emit_kv_str(eng, "name", (name != NULL) ? name : "step");

    if ((kv_fmt != NULL) && (kv_fmt[0] != '\0')) {
        char kv_buf[160];
        vsnprintf(kv_buf, sizeof(kv_buf), kv_fmt, ap);
        if (kv_buf[0] != '\0') {
            vsf_test_write_str(eng, " ");
            vsf_test_write_str(eng, kv_buf);
        }
    }
    vsf_test_write_str(eng, VSF_TEST_CFG_LINEEND);
}

static void __vsf_test_vmetric(vsf_test_ctx_t *ctx, const char *key, const char *val_fmt, va_list ap)
{
    vsf_test_t *eng = NULL;
    vsf_test_ctx_t *eff = __vsf_test_resolve_ctx(ctx, &eng);
    VSF_ASSERT(eng != NULL);

    const char *suite_name = "unknown";
    uint16_t case_idx = 0u;
    if ((eff != NULL) && (eff->suite != NULL)) {
        suite_name = eff->suite->name;
        case_idx = eff->case_idx;
    }

    char idx_buf[16];
    vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)case_idx);

    char val_buf[128];
    val_buf[0] = '\0';
    if (val_fmt != NULL) {
        vsnprintf(val_buf, sizeof(val_buf), val_fmt, ap);
    }

    vsf_test_write_str(eng, "@VT METRIC");
    vsf_test_emit_kv_str(eng, "suite", suite_name);
    vsf_test_emit_kv_str(eng, "case", idx_buf);
    vsf_test_emit_kv_str(eng, "key", (key != NULL) ? key : "metric");
    if (strchr(val_buf, '=') != NULL) {
        vsf_test_write_str(eng, " val=");
        vsf_test_write_str(eng, val_buf);
    } else {
        vsf_test_emit_kv_str(eng, "val", val_buf);
    }
    vsf_test_write_str(eng, VSF_TEST_CFG_LINEEND);
}

void vsf_test_step_ctx(vsf_test_ctx_t *ctx, const char *name, const char *kv_fmt, ...)
{
    va_list ap;
    va_start(ap, kv_fmt);
    __vsf_test_vstep(ctx, name, kv_fmt, ap);
    va_end(ap);
}

void vsf_test_metric_ctx(vsf_test_ctx_t *ctx, const char *key, const char *val_fmt, ...)
{
    va_list ap;
    va_start(ap, val_fmt);
    __vsf_test_vmetric(ctx, key, val_fmt, ap);
    va_end(ap);
}

void vsf_test_assert_fail(const char *file, uint32_t line, const char *func, const char *expr, const char *expect,
                          const char *actual)
{
    vsf_test_assert_fail_ctx(NULL, file, line, func, expr, expect, actual);
}

void vsf_test_skip(const char *file, uint32_t line, const char *func, const char *reason)
{
    vsf_test_skip_ctx(NULL, file, line, func, reason);
}

void vsf_test_step(const char *name, const char *kv_fmt, ...)
{
    va_list ap;
    va_start(ap, kv_fmt);
    __vsf_test_vstep(NULL, name, kv_fmt, ap);
    va_end(ap);
}

void vsf_test_metric(const char *key, const char *val_fmt, ...)
{
    va_list ap;
    va_start(ap, val_fmt);
    __vsf_test_vmetric(NULL, key, val_fmt, ap);
    va_end(ap);
}

#endif /* VSF_USE_TEST == ENABLED */
