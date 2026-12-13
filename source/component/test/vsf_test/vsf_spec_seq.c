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

#include "./vsf_spec_seq.h"
#include "./vsf_test_internal.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED) && (VSF_TEST_CFG_SPEC_SEQ == ENABLED)

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#ifndef VSF_SPEC_SEQ_DEFAULT_TIMEOUT_MS
#define VSF_SPEC_SEQ_DEFAULT_TIMEOUT_MS 5000u
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_spec_seq_reset_session(vsf_spec_seq_t *seq);
static void __vsf_spec_seq_lock_session(vsf_spec_seq_t *seq);
static void __vsf_spec_seq_emit_val_err(vsf_test_t *engine, const char *val_err);
static bool __vsf_spec_seq_parse_signed(const char *str, long long min_v, long long max_v, int32_t *out);
static bool __vsf_spec_seq_parse_u32(const char *str, uint32_t *out);
static bool __vsf_spec_seq_parse_u32_unsigned(const char *str, uint32_t *out);
static bool __vsf_spec_seq_parse_arg0_tok(const char *str, uint16_t *arg0_out, uint8_t *flags_io);
static bool __vsf_spec_seq_parse_arg1_tok(const char *str, uint32_t *arg1_out, uint8_t *flags_io);
static bool __vsf_spec_seq_parse_crc16(const char *str, uint16_t *out);
static bool __vsf_spec_seq_parse_step(char *tok, vsf_spec_step_t *step_out);
static bool __vsf_spec_seq_inst_matches_domain(const vsf_test_inst_t *inst, const char *domain);
static const vsf_test_inst_t *__vsf_spec_seq_find_inst(vsf_test_t *engine, const char *domain, const char *inst_name);
static void __vsf_spec_seq_suite_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst_arg, const char *kv);
static void __vsf_spec_seq_cmd_caps(vsf_test_t *engine);
static void __vsf_spec_seq_cmd_begin(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor);
static void __vsf_spec_seq_cmd_pool(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor);
static void __vsf_spec_seq_cmd_add(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor);
static void __vsf_spec_seq_cmd_run(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor);
static void __vsf_spec_seq_cmd_abort(vsf_spec_seq_t *seq, vsf_test_t *engine);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

_Static_assert(VSF_SPEC_OP_CUSTOM == 19, "vsf_spec_op_t wire encoding must stay fixed");
_Static_assert(VSF_SPEC_SEQ_MAX_STEPS == 128u, "vsf_spec_seq static step buffer must hold 128 steps");
_Static_assert(VSF_SPEC_SEQ_MAX_POOL == 32u, "vsf_spec_seq static pool buffer must hold 32 words");

/*============================ IMPLEMENTATION ================================*/

static void __vsf_spec_seq_reset_session(vsf_spec_seq_t *seq)
{
    VSF_ASSERT(seq != NULL);
    vsf_test_t *eng = seq->engine;
    vsf_spec_runner_t *runner = seq->runner;
    memset(seq, 0, sizeof(*seq));
    seq->engine = eng;
    seq->runner = runner;
    seq->state = VSF_SPEC_SEQ_STATE_IDLE;
    seq->computed_crc16 = VSF_SPEC_SEQ_CRC_INIT;
}

static void __vsf_spec_seq_lock_session(vsf_spec_seq_t *seq)
{
    VSF_ASSERT(seq != NULL);
    seq->state = VSF_SPEC_SEQ_STATE_LOCKED_ERR;
}

static void __vsf_spec_seq_emit_val_err(vsf_test_t *engine, const char *val_err)
{
    if ((val_err != NULL) && (strcmp(val_err, "flash_erase_budget") == 0)) {
        vsf_test_write_str(engine, "ERROR: seq flash erase budget exceeded" VSF_TEST_CFG_LINEEND);
    } else if ((val_err != NULL) && (strcmp(val_err, "wait_budget") == 0)) {
        vsf_test_write_str(engine, "ERROR: seq wait budget exceeded" VSF_TEST_CFG_LINEEND);
    } else if (val_err != NULL) {
        char err_msg[96];
        snprintf(err_msg, sizeof(err_msg), "ERROR: seq validation failed (%s)" VSF_TEST_CFG_LINEEND, val_err);
        vsf_test_write_str(engine, err_msg);
    } else {
        vsf_test_write_str(engine, "ERROR: seq validation failed" VSF_TEST_CFG_LINEEND);
    }
}

static bool __vsf_spec_seq_parse_signed(const char *str, long long min_v, long long max_v, int32_t *out)
{
    if ((str == NULL) || (str[0] != '-') || !isdigit((unsigned char)str[1]) || (out == NULL)) {
        return false;
    }
    char *endp = NULL;
    long long signed_val = strtoll(str, &endp, 0);
    if ((endp == str) || (*endp != '\0') || (signed_val < min_v) || (signed_val > max_v)) {
        return false;
    }
    *out = (int32_t)signed_val;
    return true;
}

static bool __vsf_spec_seq_parse_u32_unsigned(const char *str, uint32_t *out)
{
    if ((str == NULL) || !isdigit((unsigned char)str[0]) || (out == NULL)) {
        return false;
    }
    char *endp = NULL;
    unsigned long long uval = strtoull(str, &endp, 0);
    if ((endp == str) || (*endp != '\0') || (uval > 0xFFFFFFFFULL)) {
        return false;
    }
    *out = (uint32_t)uval;
    return true;
}

static bool __vsf_spec_seq_parse_u32(const char *str, uint32_t *out)
{
    if ((str == NULL) || (str[0] == '\0') || (out == NULL)) {
        return false;
    }
    if (str[0] == '-') {
        int32_t signed_val = 0;
        if (!__vsf_spec_seq_parse_signed(str, (long long)INT32_MIN, (long long)INT32_MAX, &signed_val)) {
            return false;
        }
        *out = (uint32_t)signed_val;
        return true;
    }
    return __vsf_spec_seq_parse_u32_unsigned(str, out);
}

static bool __vsf_spec_seq_parse_arg0_tok(const char *str, uint16_t *arg0_out, uint8_t *flags_io)
{
    if ((str == NULL) || (str[0] == '\0') || (arg0_out == NULL) || (flags_io == NULL)) {
        return false;
    }
    if ((str[0] == '@') && (str[1] == 'p')) {
        uint32_t idx = 0u;
        if (!__vsf_spec_seq_parse_u32_unsigned(str + 2, &idx) || (idx > 0xFFFFu)) {
            return false;
        }
        *flags_io |= (uint8_t)VSF_SPEC_FLAG_ARG0_POOL;
        *arg0_out = (uint16_t)idx;
        return true;
    }
    if ((str[0] == '@') && (str[1] == 'r')) {
        if ((str[2] < '0') || (str[2] > '3') || (str[3] != '\0')) {
            return false;
        }
        *flags_io |= (uint8_t)VSF_SPEC_FLAG_ARG0_REG;
        *arg0_out = (uint16_t)(str[2] - '0');
        return true;
    }
    if (str[0] == '$') {
        if (strcmp(str, "$LEN_1") == 0) {
            *arg0_out = (uint16_t)VSF_SPEC_LEN_1;
        } else if (strcmp(str, "$LEN_FIFO") == 0) {
            *arg0_out = (uint16_t)VSF_SPEC_LEN_FIFO;
        } else if (strcmp(str, "$LEN_FIFO_PLUS1") == 0) {
            *arg0_out = (uint16_t)VSF_SPEC_LEN_FIFO_PLUS1;
        } else if (strcmp(str, "$LEN_MAX") == 0) {
            *arg0_out = (uint16_t)VSF_SPEC_LEN_MAX;
        } else {
            return false;
        }
        *flags_io |= (uint8_t)VSF_SPEC_FLAG_ARG0_SYM_LEN;
        return true;
    }
    if ((str[0] == '@') || (str[0] == '$')) {
        return false;
    }
    if (str[0] == '-') {
        int32_t signed_val = 0;
        if (!__vsf_spec_seq_parse_signed(str, (long long)INT16_MIN, (long long)INT16_MAX, &signed_val)) {
            return false;
        }
        *arg0_out = (uint16_t)(int16_t)signed_val;
        return true;
    }
    uint32_t val = 0u;
    if (!__vsf_spec_seq_parse_u32_unsigned(str, &val) || (val > 0xFFFFu)) {
        return false;
    }
    *arg0_out = (uint16_t)val;
    return true;
}

static bool __vsf_spec_seq_parse_arg1_tok(const char *str, uint32_t *arg1_out, uint8_t *flags_io)
{
    if ((str == NULL) || (str[0] == '\0') || (arg1_out == NULL) || (flags_io == NULL)) {
        return false;
    }
    if ((str[0] == '@') && (str[1] == 'p')) {
        uint32_t idx = 0u;
        if (!__vsf_spec_seq_parse_u32_unsigned(str + 2, &idx)) {
            return false;
        }
        *flags_io |= (uint8_t)VSF_SPEC_FLAG_ARG1_POOL;
        *arg1_out = idx;
        return true;
    }
    if ((str[0] == '@') && (str[1] == 'r')) {
        if ((str[2] < '0') || (str[2] > '3') || (str[3] != '\0')) {
            return false;
        }
        *flags_io |= (uint8_t)VSF_SPEC_FLAG_ARG1_REG;
        *arg1_out = (uint32_t)(str[2] - '0');
        return true;
    }
    if ((str[0] == '@') || (str[0] == '$')) {
        return false;
    }
    return __vsf_spec_seq_parse_u32(str, arg1_out);
}

static bool __vsf_spec_seq_parse_crc16(const char *str, uint16_t *out)
{
    if ((str == NULL) || (str[0] == '\0') || (out == NULL)) {
        return false;
    }
    const char *hex = str;
    if ((hex[0] == '0') && ((hex[1] == 'x') || (hex[1] == 'X'))) {
        hex += 2;
    }
    size_t len = strlen(hex);
    if ((len == 0u) || (len > 4u)) {
        return false;
    }
    uint32_t val = 0u;
    for (size_t i = 0u; i < len; i++) {
        char c = hex[i];
        if (!isxdigit((unsigned char)c)) {
            return false;
        }
        uint32_t nibble = 0u;
        if ((c >= '0') && (c <= '9')) {
            nibble = (uint32_t)(c - '0');
        } else if ((c >= 'a') && (c <= 'f')) {
            nibble = (uint32_t)(c - 'a' + 10);
        } else {
            nibble = (uint32_t)(c - 'A' + 10);
        }
        val = (val << 4u) | nibble;
    }
    *out = (uint16_t)val;
    return true;
}

static bool __vsf_spec_seq_parse_step(char *tok, vsf_spec_step_t *step_out)
{
    if ((tok == NULL) || (step_out == NULL)) {
        return false;
    }
    char *c1 = strchr(tok, ':');
    if (c1 == NULL) {
        return false;
    }
    char *c2 = strchr(c1 + 1, ':');
    if ((c2 == NULL) || (strchr(c2 + 1, ':') != NULL)) {
        return false;
    }
    *c1 = '\0';
    *c2 = '\0';

    vsf_spec_op_t op = VSF_SPEC_OP_INIT;
    uint8_t flags = 0u;
    uint16_t arg0 = 0u;
    uint32_t arg1 = 0u;
    if (!vsf_spec_parse_op(tok, &op) || !__vsf_spec_seq_parse_arg0_tok(c1 + 1, &arg0, &flags) ||
        !__vsf_spec_seq_parse_arg1_tok(c2 + 1, &arg1, &flags)) {
        return false;
    }

    step_out->op = (uint8_t)op;
    step_out->flags = flags;
    step_out->arg0 = arg0;
    step_out->arg1 = arg1;
    return true;
}

static bool __vsf_spec_seq_inst_matches_domain(const vsf_test_inst_t *inst, const char *domain)
{
    if ((inst == NULL) || (inst->cap_tag == NULL) || (domain == NULL) || (domain[0] == '\0')) {
        return false;
    }
    if (strcmp(inst->cap_tag, domain) == 0) {
        return true;
    }
    if (strncmp(inst->cap_tag, "hal.", 4u) == 0) {
        const char *rest = inst->cap_tag + 4u;
        size_t dlen = strlen(domain);
        if ((strncmp(rest, domain, dlen) == 0) && ((rest[dlen] == '\0') || (rest[dlen] == '.'))) {
            return true;
        }
    }
    return false;
}

static const vsf_test_inst_t *__vsf_spec_seq_find_inst(vsf_test_t *engine, const char *domain, const char *inst_name)
{
    if ((engine == NULL) || (domain == NULL) || (inst_name == NULL)) {
        return NULL;
    }
    for (uint16_t i = 0u; i < engine->instance_count; i++) {
        const vsf_test_inst_t *inst = engine->instances[i];
        if ((inst != NULL) && (inst->name != NULL) && (strcmp(inst->name, inst_name) == 0) &&
            __vsf_spec_seq_inst_matches_domain(inst, domain)) {
            return inst;
        }
    }
    return NULL;
}

static void __vsf_spec_seq_suite_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);

    vsf_spec_seq_t *seq = (vsf_spec_seq_t *)((ctx->user_data != NULL) ? ctx->user_data : ctx->params);
    VSF_TEST_ASSERT_CTX(ctx, seq != NULL);
    VSF_TEST_ASSERT_CTX(ctx, seq->runner != NULL);
    VSF_TEST_ASSERT_CTX(ctx, seq->ops != NULL);
    if (ctx->finished) {
        return;
    }

    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *inst_ptr = (vt_inst != NULL) ? vt_inst->handle : NULL;
    const vsf_spec_case_t seq_case = {
        .name = "seq",
        .steps = seq->steps,
        .step_count = seq->total_steps,
        .pool_count = seq->loaded_pool,
        .pool = (seq->loaded_pool > 0u) ? seq->pool : NULL,
    };
    vsf_spec_run_case(seq->runner, ctx, seq->ops, inst_ptr, &seq_case);
}

static void __vsf_spec_seq_cmd_caps(vsf_test_t *engine)
{
    unsigned assert_trap = 0u;
#ifdef VSF_TEST_CFG_ASSERT_TRAP
    assert_trap = (VSF_TEST_CFG_ASSERT_TRAP == ENABLED) ? 1u : 0u;
#endif
    char msg[96];
    snprintf(msg, sizeof(msg), "@VT SEQ_CAPS buf_size=%u max_steps=%u assert_trap=%u" VSF_TEST_CFG_LINEEND,
             (unsigned)VSF_SPEC_BUF_SIZE, (unsigned)VSF_SPEC_SEQ_MAX_STEPS, assert_trap);
    vsf_test_write_str(engine, msg);
}

static void __vsf_spec_seq_cmd_begin(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor)
{
    if (vsf_spec_is_pool_locked(seq->runner)) {
        vsf_test_write_str(engine, "ERROR: seq locked (cleanup pool locked)" VSF_TEST_CFG_LINEEND);
        return;
    }

    const char *domain = vsf_test_next_tok(&cursor);
    const char *inst_name = vsf_test_next_tok(&cursor);
    const char *steps_tok = vsf_test_next_tok(&cursor);
    const char *crc_tok = vsf_test_next_tok(&cursor);
    if ((domain == NULL) || (inst_name == NULL) || (steps_tok == NULL) || (crc_tok == NULL)) {
        __vsf_spec_seq_reset_session(seq);
        vsf_test_write_str(
            engine, "ERROR: usage: vt seq begin <domain> <inst> <total_steps> <crc16_hex>" VSF_TEST_CFG_LINEEND);
        return;
    }

    if ((strlen(domain) >= sizeof(seq->domain)) || (strlen(inst_name) >= sizeof(seq->inst_name))) {
        __vsf_spec_seq_reset_session(seq);
        vsf_test_write_str(engine, "ERROR: seq domain or inst exceeds capacity" VSF_TEST_CFG_LINEEND);
        return;
    }

    uint32_t total_steps = 0u;
    if (!__vsf_spec_seq_parse_u32(steps_tok, &total_steps) || (total_steps == 0u) ||
        (total_steps > VSF_SPEC_SEQ_MAX_STEPS)) {
        __vsf_spec_seq_reset_session(seq);
        vsf_test_write_str(engine, "ERROR: seq total_steps out of range (1..128)" VSF_TEST_CFG_LINEEND);
        return;
    }

    uint16_t expected_crc = 0u;
    if (!__vsf_spec_seq_parse_crc16(crc_tok, &expected_crc)) {
        __vsf_spec_seq_reset_session(seq);
        vsf_test_write_str(engine, "ERROR: seq invalid crc16" VSF_TEST_CFG_LINEEND);
        return;
    }

    const vsf_spec_ops_t *ops = vsf_spec_find_ops(seq->runner, domain);
    if (ops == NULL) {
        __vsf_spec_seq_reset_session(seq);
        vsf_test_write_str(engine, "ERROR: seq unknown domain" VSF_TEST_CFG_LINEEND);
        return;
    }

    const vsf_test_inst_t *inst = NULL;
    if (strcmp(domain, "arch") == 0) {
        if ((strcmp(inst_name, "none") != 0) && (strcmp(inst_name, "-") != 0) && (strcmp(inst_name, "arch") != 0)) {
            __vsf_spec_seq_reset_session(seq);
            vsf_test_write_str(engine, "ERROR: seq arch domain requires inst=none" VSF_TEST_CFG_LINEEND);
            return;
        }
    } else {
        inst = __vsf_spec_seq_find_inst(engine, domain, inst_name);
        if (inst == NULL) {
            __vsf_spec_seq_reset_session(seq);
            vsf_test_write_str(engine, "ERROR: seq unknown inst for domain" VSF_TEST_CFG_LINEEND);
            return;
        }
    }

    char kv_buf[VSF_SPEC_SEQ_KV_MAX];
    kv_buf[0] = '\0';
    char *kv_tok = NULL;
    while ((kv_tok = vsf_test_next_tok(&cursor)) != NULL) {
        if (!vsf_test_kv_append(kv_buf, sizeof(kv_buf), kv_tok, true)) {
            __vsf_spec_seq_reset_session(seq);
            vsf_test_write_str(engine, "ERROR: seq kv invalid or exceeds capacity" VSF_TEST_CFG_LINEEND);
            return;
        }
    }

    __vsf_spec_seq_reset_session(seq);
    seq->engine = engine;
    seq->state = VSF_SPEC_SEQ_STATE_LOADING;
    snprintf(seq->domain, sizeof(seq->domain), "%s", domain);
    snprintf(seq->inst_name, sizeof(seq->inst_name), "%s", inst_name);
    seq->inst = inst;
    seq->ops = ops;
    seq->total_steps = (uint16_t)total_steps;
    seq->loaded_steps = 0u;
    seq->expected_crc16 = expected_crc;
    seq->computed_crc16 = VSF_SPEC_SEQ_CRC_INIT;
    memcpy(seq->kv_buf, kv_buf, sizeof(seq->kv_buf));

    char steps_str[16];
    char crc_str[16];
    vsf_test_fmt_u64(steps_str, sizeof(steps_str), (uint64_t)seq->total_steps);
    snprintf(crc_str, sizeof(crc_str), "0x%04x", (unsigned)seq->expected_crc16);
    vsf_test_write_str(engine, "@VT SEQ_BEGIN");
    vsf_test_emit_kv_str(engine, "domain", seq->domain);
    vsf_test_emit_kv_str(engine, "inst", seq->inst_name);
    vsf_test_emit_kv_str(engine, "steps", steps_str);
    vsf_test_emit_kv_str(engine, "crc", crc_str);
    vsf_test_write_str(engine, VSF_TEST_CFG_LINEEND);
}

static void __vsf_spec_seq_cmd_pool(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor)
{
    if (seq->state == VSF_SPEC_SEQ_STATE_LOCKED_ERR) {
        vsf_test_write_str(engine,
                           "ERROR: seq locked (overflow/error), abort or begin required" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->state == VSF_SPEC_SEQ_STATE_IDLE) {
        vsf_test_write_str(engine, "ERROR: seq not active (call begin first)" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->state != VSF_SPEC_SEQ_STATE_LOADING) {
        vsf_test_write_str(engine, "ERROR: seq pool read-only in READY state" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->loaded_steps > 0u) {
        vsf_test_write_str(engine, "ERROR: seq pool must precede add" VSF_TEST_CFG_LINEEND);
        return;
    }

    uint32_t line_words[VSF_SPEC_SEQ_MAX_POOL];
    uint16_t line_count = 0u;
    char *tok = NULL;
    while ((tok = vsf_test_next_tok(&cursor)) != NULL) {
        if ((seq->loaded_pool + line_count) >= VSF_SPEC_SEQ_MAX_POOL) {
            __vsf_spec_seq_lock_session(seq);
            vsf_test_write_str(engine, "ERROR: seq pool exceeds capacity (32)" VSF_TEST_CFG_LINEEND);
            return;
        }
        if (!__vsf_spec_seq_parse_u32(tok, &line_words[line_count])) {
            vsf_test_write_str(engine, "ERROR: seq invalid pool word" VSF_TEST_CFG_LINEEND);
            return;
        }
        line_count++;
    }

    if (line_count == 0u) {
        vsf_test_write_str(engine, "ERROR: usage: vt seq pool <u32> ..." VSF_TEST_CFG_LINEEND);
        return;
    }

    for (uint16_t i = 0u; i < line_count; i++) {
        seq->pool[seq->loaded_pool++] = line_words[i];
    }

    char cnt_str[16];
    vsf_test_fmt_u64(cnt_str, sizeof(cnt_str), (uint64_t)seq->loaded_pool);
    vsf_test_write_str(engine, "@VT SEQ_POOL");
    vsf_test_emit_kv_str(engine, "count", cnt_str);
    vsf_test_write_str(engine, VSF_TEST_CFG_LINEEND);
}

static void __vsf_spec_seq_cmd_add(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor)
{
    if (seq->state == VSF_SPEC_SEQ_STATE_LOCKED_ERR) {
        vsf_test_write_str(engine,
                           "ERROR: seq locked (overflow/error), abort or begin required" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->state == VSF_SPEC_SEQ_STATE_IDLE) {
        vsf_test_write_str(engine, "ERROR: seq not active (call begin first)" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->state != VSF_SPEC_SEQ_STATE_LOADING) {
        __vsf_spec_seq_lock_session(seq);
        vsf_test_write_str(engine, "ERROR: seq step count exceeds total_steps" VSF_TEST_CFG_LINEEND);
        return;
    }

    vsf_spec_step_t line_steps[32];
    uint16_t line_count = 0u;
    char *tok = NULL;
    while ((tok = vsf_test_next_tok(&cursor)) != NULL) {
        if ((seq->loaded_steps + line_count) >= seq->total_steps) {
            __vsf_spec_seq_lock_session(seq);
            vsf_test_write_str(engine, "ERROR: seq step count exceeds total_steps" VSF_TEST_CFG_LINEEND);
            return;
        }
        if (line_count >= (uint16_t)dimof(line_steps)) {
            vsf_test_write_str(engine, "ERROR: seq add batch too large" VSF_TEST_CFG_LINEEND);
            return;
        }
        if (!__vsf_spec_seq_parse_step(tok, &line_steps[line_count])) {
            vsf_test_write_str(engine, "ERROR: seq invalid step token" VSF_TEST_CFG_LINEEND);
            return;
        }
        const char *val_err = NULL;
        if (!vsf_spec_validate_step(&line_steps[line_count], seq->pool, seq->loaded_pool, &val_err)) {
            vsf_test_write_str(engine, "ERROR: seq invalid step token" VSF_TEST_CFG_LINEEND);
            return;
        }
        line_count++;
    }

    if (line_count == 0u) {
        vsf_test_write_str(engine, "ERROR: usage: vt seq add <OP:a0:a1> ..." VSF_TEST_CFG_LINEEND);
        return;
    }

    if (seq->loaded_steps == 0u) {
        uint8_t hdr[VSF_SPEC_SEQ_HEADER_WIRE_BYTES];
        vsf_spec_seq_encode_header_le(seq->total_steps, seq->loaded_pool, hdr);
        seq->computed_crc16 = vsf_spec_seq_crc16_update(seq->computed_crc16, hdr, sizeof(hdr));
        for (uint16_t i = 0u; i < seq->loaded_pool; i++) {
            uint8_t w[4];
            vsf_spec_seq_encode_u32_le(seq->pool[i], w);
            seq->computed_crc16 = vsf_spec_seq_crc16_update(seq->computed_crc16, w, sizeof(w));
        }
    }

    for (uint16_t i = 0u; i < line_count; i++) {
        uint8_t wire[VSF_SPEC_SEQ_STEP_WIRE_BYTES];
        vsf_spec_seq_encode_step_le(&line_steps[i], wire);
        seq->steps[seq->loaded_steps++] = line_steps[i];
        seq->computed_crc16 = vsf_spec_seq_crc16_update(seq->computed_crc16, wire, sizeof(wire));
    }

    if (seq->loaded_steps == seq->total_steps) {
        const char *val_err = NULL;
        if (!vsf_spec_validate_steps(seq->runner, seq->steps, seq->total_steps, seq->pool, seq->loaded_pool,
                                     &val_err)) {
            __vsf_spec_seq_lock_session(seq);
            __vsf_spec_seq_emit_val_err(engine, val_err);
            return;
        }
        seq->state = VSF_SPEC_SEQ_STATE_READY;
    }

    char cnt_str[16];
    char tot_str[16];
    char crc_str[16];
    vsf_test_fmt_u64(cnt_str, sizeof(cnt_str), (uint64_t)seq->loaded_steps);
    vsf_test_fmt_u64(tot_str, sizeof(tot_str), (uint64_t)seq->total_steps);
    snprintf(crc_str, sizeof(crc_str), "0x%04x", (unsigned)seq->computed_crc16);
    vsf_test_write_str(engine, "@VT SEQ_ADD");
    vsf_test_emit_kv_str(engine, "count", cnt_str);
    vsf_test_emit_kv_str(engine, "total", tot_str);
    vsf_test_emit_kv_str(engine, "crc", crc_str);
    vsf_test_write_str(engine, VSF_TEST_CFG_LINEEND);
}

static void __vsf_spec_seq_cmd_run(vsf_spec_seq_t *seq, vsf_test_t *engine, char *cursor)
{
    if (vsf_spec_is_pool_locked(seq->runner)) {
        vsf_test_write_str(engine, "ERROR: seq locked (cleanup pool locked)" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->state == VSF_SPEC_SEQ_STATE_LOCKED_ERR) {
        vsf_test_write_str(engine,
                           "ERROR: seq locked (overflow/error), abort or begin required" VSF_TEST_CFG_LINEEND);
        return;
    }
    if ((seq->state == VSF_SPEC_SEQ_STATE_IDLE) || (seq->total_steps == 0u)) {
        vsf_test_write_str(engine, "ERROR: seq empty or not started" VSF_TEST_CFG_LINEEND);
        return;
    }
    if ((seq->loaded_steps != seq->total_steps) || (seq->state != VSF_SPEC_SEQ_STATE_READY)) {
        vsf_test_write_str(engine, "ERROR: seq step count mismatch" VSF_TEST_CFG_LINEEND);
        return;
    }
    if (seq->computed_crc16 != seq->expected_crc16) {
        vsf_test_write_str(engine, "ERROR: seq crc mismatch" VSF_TEST_CFG_LINEEND);
        return;
    }
    const char *val_err = NULL;
    if (!vsf_spec_validate_steps(seq->runner, seq->steps, seq->total_steps, seq->pool, seq->loaded_pool, &val_err)) {
        __vsf_spec_seq_emit_val_err(engine, val_err);
        return;
    }
    if (seq->ops == NULL) {
        vsf_test_write_str(engine, "ERROR: seq adapter missing" VSF_TEST_CFG_LINEEND);
        return;
    }

    char run_kv[VSF_SPEC_SEQ_KV_MAX];
    run_kv[0] = '\0';
    if (seq->inst != NULL) {
        char inst_kv[64];
        snprintf(inst_kv, sizeof(inst_kv), "inst=%s", seq->inst->name);
        if (!vsf_test_kv_append(run_kv, sizeof(run_kv), inst_kv, true)) {
            vsf_test_write_str(engine, "ERROR: seq kv overflow" VSF_TEST_CFG_LINEEND);
            return;
        }
    }
    if (seq->kv_buf[0] != '\0') {
        if (!vsf_test_kv_append(run_kv, sizeof(run_kv), seq->kv_buf, false)) {
            vsf_test_write_str(engine, "ERROR: seq kv overflow" VSF_TEST_CFG_LINEEND);
            return;
        }
    }

    char *kv_tok = NULL;
    while ((kv_tok = vsf_test_next_tok(&cursor)) != NULL) {
        if (!vsf_test_kv_append(run_kv, sizeof(run_kv), kv_tok, true)) {
            vsf_test_write_str(engine, "ERROR: seq kv invalid or exceeds capacity" VSF_TEST_CFG_LINEEND);
            return;
        }
    }

    char tmo_str[16];
    char steps_str[16];
    vsf_test_fmt_u64(tmo_str, sizeof(tmo_str), (uint64_t)VSF_SPEC_SEQ_DEFAULT_TIMEOUT_MS);
    vsf_test_fmt_u64(steps_str, sizeof(steps_str), (uint64_t)seq->total_steps);

    vsf_test_write_str(engine, "@VT CASE");
    vsf_test_emit_kv_str(engine, "suite", "seq");
    vsf_test_emit_kv_str(engine, "case", "0");
    vsf_test_emit_kv_str(engine, "timeout_ms", tmo_str);
    vsf_test_emit_kv_str(engine, "domain", seq->domain);
    vsf_test_emit_kv_str(engine, "inst", seq->inst_name);
    vsf_test_emit_kv_str(engine, "steps", steps_str);
    vsf_test_write_str(engine, VSF_TEST_CFG_LINEEND);

    const vsf_test_suite_t seq_suite = {
        .name = "seq",
        .tags = "seq,spec",
        .cap_req = (seq->inst != NULL) ? seq->inst->cap_tag : NULL,
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 1u,
        .params_stride = 0u,
        .params_table = seq,
        .timeout_ms = VSF_SPEC_SEQ_DEFAULT_TIMEOUT_MS,
        .run_fn = __vsf_spec_seq_suite_run,
    };

    vsf_test_run_summary_t summary;
    memset(&summary, 0, sizeof(summary));
    uint64_t t0_us = vsf_test_uptime_us_ctx(engine);
    seq->state = VSF_SPEC_SEQ_STATE_RUNNING;
    vsf_test_run_suite(engine, &seq_suite, (run_kv[0] != '\0') ? run_kv : NULL, &summary);
    uint64_t t1_us = vsf_test_uptime_us_ctx(engine);
    summary.dur_ms = (t1_us >= t0_us) ? ((t1_us - t0_us) / 1000ULL) : 0ULL;

    vsf_test_emit_done(engine, &summary);

    __vsf_spec_seq_reset_session(seq);
}

static void __vsf_spec_seq_cmd_abort(vsf_spec_seq_t *seq, vsf_test_t *engine)
{
    __vsf_spec_seq_reset_session(seq);
    vsf_test_write_str(engine, "@VT SEQ_ABORT" VSF_TEST_CFG_LINEEND);
}

void vsf_spec_seq_init(vsf_spec_seq_t *seq, vsf_test_t *test, vsf_spec_runner_t *runner)
{
    VSF_ASSERT(seq != NULL);
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(runner != NULL);
    seq->engine = test;
    seq->runner = runner;
    __vsf_spec_seq_reset_session(seq);
}

void vsf_spec_seq_mount(vsf_spec_seq_t *seq, vsf_test_t *test, vsf_spec_runner_t *runner)
{
    VSF_ASSERT(seq != NULL);
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(runner != NULL);
    vsf_spec_seq_init(seq, test, runner);
    vsf_spec_runner_attach(runner, test);
    vsf_test_shell_set_ext_handler(test, vsf_spec_seq_shell_cmd, vsf_spec_seq_on_overflow, seq);
}

uint16_t vsf_spec_seq_crc16_update(uint16_t crc, const uint8_t *data, size_t len)
{
    if ((data == NULL) || (len == 0u)) {
        return crc;
    }
    for (size_t i = 0u; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8u);
        for (uint8_t bit = 0u; bit < 8u; bit++) {
            if ((crc & 0x8000u) != 0u) {
                crc = (uint16_t)((crc << 1u) ^ VSF_SPEC_SEQ_CRC_POLY);
            } else {
                crc = (uint16_t)(crc << 1u);
            }
        }
    }
    return crc;
}

uint16_t vsf_spec_seq_crc16_calc(const uint8_t *data, size_t len)
{
    return vsf_spec_seq_crc16_update(VSF_SPEC_SEQ_CRC_INIT, data, len);
}

void vsf_spec_seq_encode_header_le(uint16_t step_count, uint16_t pool_count,
                                   uint8_t out_bytes[VSF_SPEC_SEQ_HEADER_WIRE_BYTES])
{
    VSF_ASSERT(out_bytes != NULL);
    out_bytes[0] = (uint8_t)VSF_SPEC_SEQ_WIRE_VERSION;
    out_bytes[1] = (uint8_t)(step_count & 0xFFu);
    out_bytes[2] = (uint8_t)((step_count >> 8u) & 0xFFu);
    out_bytes[3] = (uint8_t)(pool_count & 0xFFu);
    out_bytes[4] = (uint8_t)((pool_count >> 8u) & 0xFFu);
}

void vsf_spec_seq_encode_u32_le(uint32_t word, uint8_t out_bytes[4])
{
    VSF_ASSERT(out_bytes != NULL);
    out_bytes[0] = (uint8_t)(word & 0xFFu);
    out_bytes[1] = (uint8_t)((word >> 8u) & 0xFFu);
    out_bytes[2] = (uint8_t)((word >> 16u) & 0xFFu);
    out_bytes[3] = (uint8_t)((word >> 24u) & 0xFFu);
}

void vsf_spec_seq_encode_step_le(const vsf_spec_step_t *step, uint8_t out_bytes[VSF_SPEC_SEQ_STEP_WIRE_BYTES])
{
    VSF_ASSERT(step != NULL);
    VSF_ASSERT(out_bytes != NULL);
    out_bytes[0] = step->op;
    out_bytes[1] = step->flags;
    out_bytes[2] = (uint8_t)(step->arg0 & 0xFFu);
    out_bytes[3] = (uint8_t)((step->arg0 >> 8u) & 0xFFu);
    out_bytes[4] = (uint8_t)(step->arg1 & 0xFFu);
    out_bytes[5] = (uint8_t)((step->arg1 >> 8u) & 0xFFu);
    out_bytes[6] = (uint8_t)((step->arg1 >> 16u) & 0xFFu);
    out_bytes[7] = (uint8_t)((step->arg1 >> 24u) & 0xFFu);
}

uint16_t vsf_spec_seq_calc_payload_crc16(const vsf_spec_step_t *steps, uint16_t step_count, const uint32_t *pool,
                                         uint16_t pool_count)
{
    uint8_t hdr[VSF_SPEC_SEQ_HEADER_WIRE_BYTES];
    vsf_spec_seq_encode_header_le(step_count, pool_count, hdr);
    uint16_t crc = vsf_spec_seq_crc16_calc(hdr, sizeof(hdr));
    if (pool != NULL) {
        for (uint16_t i = 0u; i < pool_count; i++) {
            uint8_t w[4];
            vsf_spec_seq_encode_u32_le(pool[i], w);
            crc = vsf_spec_seq_crc16_update(crc, w, sizeof(w));
        }
    }
    if (steps != NULL) {
        for (uint16_t i = 0u; i < step_count; i++) {
            uint8_t wire[VSF_SPEC_SEQ_STEP_WIRE_BYTES];
            vsf_spec_seq_encode_step_le(&steps[i], wire);
            crc = vsf_spec_seq_crc16_update(crc, wire, sizeof(wire));
        }
    }
    return crc;
}

bool vsf_spec_seq_shell_cmd(vsf_test_t *engine, const char *cmd, char *cursor, void *user_ptr)
{
    if ((cmd == NULL) || (strcmp(cmd, "seq") != 0)) {
        return false;
    }

    vsf_spec_seq_t *seq = (vsf_spec_seq_t *)user_ptr;
    VSF_ASSERT(seq != NULL);
    vsf_test_t *eng = (engine != NULL) ? engine : seq->engine;
    VSF_ASSERT(eng != NULL);
    seq->engine = eng;

    const char *sub = vsf_test_next_tok(&cursor);
    if ((sub == NULL) || (strcmp(sub, "help") == 0)) {
        vsf_test_write_str(eng,
                           "Usage:" VSF_TEST_CFG_LINEEND
                           "  vt seq caps" VSF_TEST_CFG_LINEEND
                           "  vt seq begin <domain> <inst> <total_steps> <crc16_hex> [k=v ...]" VSF_TEST_CFG_LINEEND
                           "  vt seq pool <u32> ..." VSF_TEST_CFG_LINEEND
                           "  vt seq add <OP:a0:a1> ..." VSF_TEST_CFG_LINEEND
                           "  vt seq run [k=v ...]" VSF_TEST_CFG_LINEEND "  vt seq abort" VSF_TEST_CFG_LINEEND);
        return true;
    }
    if (strcmp(sub, "caps") == 0) {
        __vsf_spec_seq_cmd_caps(eng);
    } else if (strcmp(sub, "begin") == 0) {
        __vsf_spec_seq_cmd_begin(seq, eng, cursor);
    } else if (strcmp(sub, "pool") == 0) {
        __vsf_spec_seq_cmd_pool(seq, eng, cursor);
    } else if (strcmp(sub, "add") == 0) {
        __vsf_spec_seq_cmd_add(seq, eng, cursor);
    } else if (strcmp(sub, "run") == 0) {
        __vsf_spec_seq_cmd_run(seq, eng, cursor);
    } else if (strcmp(sub, "abort") == 0) {
        __vsf_spec_seq_cmd_abort(seq, eng);
    } else {
        vsf_test_write_str(eng, "ERROR: unknown seq subcommand" VSF_TEST_CFG_LINEEND);
    }
    return true;
}

void vsf_spec_seq_on_overflow(vsf_test_t *engine, void *user_ptr)
{
    VSF_UNUSED_PARAM(engine);
    vsf_spec_seq_t *seq = (vsf_spec_seq_t *)user_ptr;
    VSF_ASSERT(seq != NULL);
    if (seq->state != VSF_SPEC_SEQ_STATE_IDLE) {
        __vsf_spec_seq_lock_session(seq);
    }
}

vsf_spec_seq_state_t vsf_spec_seq_get_state(const vsf_spec_seq_t *seq)
{
    VSF_ASSERT(seq != NULL);
    return seq->state;
}

bool vsf_spec_seq_is_locked(const vsf_spec_seq_t *seq)
{
    VSF_ASSERT(seq != NULL);
    return seq->state == VSF_SPEC_SEQ_STATE_LOCKED_ERR;
}

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED && VSF_TEST_CFG_SPEC_SEQ == ENABLED */
