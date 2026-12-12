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

static uint32_t __vsf_test_crc32(const void *data, size_t len);
static uint32_t __vsf_test_persist_crc(const vsf_test_persist_record_t *rec);
static void __vsf_test_record_fault(vsf_test_t *test, const char *suite_name, uint16_t case_idx);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

_Static_assert(offsetof(vsf_test_persist_record_t, crc32) == 128u, "vsf_test_persist_record_t crc32 offset drifted");
_Static_assert(sizeof(vsf_test_persist_record_t) == 132u, "vsf_test_persist_record_t size drifted");

/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_test_crc32(const void *data, size_t len)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc ^= bytes[i];
        for (uint8_t b = 0u; b < 8u; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t __vsf_test_persist_crc(const vsf_test_persist_record_t *rec)
{
    return __vsf_test_crc32(rec, offsetof(vsf_test_persist_record_t, crc32));
}

static void __vsf_test_record_fault(vsf_test_t *test, const char *suite_name, uint16_t case_idx)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(suite_name != NULL);
    for (uint16_t i = 0u; i < test->fault_count; i++) {
        if ((test->faults[i].case_idx == case_idx) && (strcmp(test->faults[i].suite_name, suite_name) == 0)) {
            return;
        }
    }
    if (test->fault_count >= VSF_TEST_CFG_MAX_FAULTS) {
        return;
    }
    vsf_test_copy_str(test->faults[test->fault_count].suite_name, sizeof(test->faults[test->fault_count].suite_name),
                      suite_name);
    test->faults[test->fault_count].case_idx = case_idx;
    test->fault_count++;
}

void vsf_test_persist_mark_start(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx)
{
    VSF_ASSERT(test != NULL);
    VSF_ASSERT(suite != NULL);
    if ((test->port == NULL) || (test->port->persist_save == NULL)) {
        return;
    }
    vsf_test_persist_record_t rec;
    memset(&rec, 0, sizeof(rec));
    rec.magic = VSF_TEST_PERSIST_MAGIC;
    rec.version = VSF_TEST_PERSIST_VERSION;
    rec.case_idx = case_idx;
    rec.seq = ++test->persist_seq;
    rec.in_progress = 1u;
    vsf_test_copy_str(rec.suite_name, sizeof(rec.suite_name), suite->name);
    rec.crc32 = __vsf_test_persist_crc(&rec);
    test->port->persist_save(test->port->target, &rec);
}

void vsf_test_persist_mark_done(vsf_test_t *test, const vsf_test_suite_t *suite, uint16_t case_idx)
{
    VSF_ASSERT(test != NULL);
    if (test->port == NULL) {
        return;
    }
    if (test->port->persist_save != NULL) {
        vsf_test_persist_record_t rec;
        memset(&rec, 0, sizeof(rec));
        rec.magic = VSF_TEST_PERSIST_MAGIC;
        rec.version = VSF_TEST_PERSIST_VERSION;
        rec.case_idx = case_idx;
        rec.seq = test->persist_seq;
        rec.in_progress = 0u;
        if (suite != NULL) {
            vsf_test_copy_str(rec.suite_name, sizeof(rec.suite_name), suite->name);
        }
        rec.crc32 = __vsf_test_persist_crc(&rec);
        test->port->persist_save(test->port->target, &rec);
    } else if (test->port->persist_clear != NULL) {
        test->port->persist_clear(test->port->target);
    }
}

void vsf_test_wdt_feed(vsf_test_t *test)
{
    VSF_ASSERT(test != NULL);
    if ((test->port != NULL) && (test->port->wdt_feed != NULL)) {
        test->port->wdt_feed(test->port->target);
    }
}

bool vsf_test_fault_check(vsf_test_t *test)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    if ((eng->port == NULL) || (eng->port->persist_load == NULL)) {
        return false;
    }

    vsf_test_persist_record_t rec;
    memset(&rec, 0, sizeof(rec));
    if (!eng->port->persist_load(eng->port->target, &rec)) {
        return false;
    }
    if ((rec.magic != VSF_TEST_PERSIST_MAGIC) || (rec.version != VSF_TEST_PERSIST_VERSION) ||
        (rec.crc32 != __vsf_test_persist_crc(&rec))) {
        return false;
    }
    if (rec.in_progress == 0u) {
        if (rec.seq > eng->persist_seq) {
            eng->persist_seq = rec.seq;
        }
        return false;
    }

    rec.suite_name[sizeof(rec.suite_name) - 1u] = '\0';
    rec.detail[sizeof(rec.detail) - 1u] = '\0';
    eng->persist_seq = rec.seq;

    vsf_test_reset_reason_t reason = VSF_TEST_RESET_WDT;
    if (eng->port->reset_reason != NULL) {
        reason = eng->port->reset_reason(eng->port->target);
        if (reason == VSF_TEST_RESET_COLD) {
            reason = VSF_TEST_RESET_WDT;
        }
    }

    char idx_buf[16];
    vsf_test_fmt_u64(idx_buf, sizeof(idx_buf), (uint64_t)rec.case_idx);

    vsf_test_write_str(eng, "@VT FAULT");
    vsf_test_emit_kv_str(eng, "suite", rec.suite_name);
    vsf_test_emit_kv_str(eng, "case", idx_buf);
    vsf_test_emit_kv_str(eng, "reason", vsf_test_reset_reason_str(reason));
    vsf_test_emit_kv_str(eng, "detail", (rec.detail[0] != '\0') ? rec.detail : "hang");
    vsf_test_write_str(eng, VSF_TEST_CFG_LINEEND);

    __vsf_test_record_fault(eng, rec.suite_name, rec.case_idx);
    eng->last_fault = rec;
    eng->has_last_fault = true;

    rec.in_progress = 0u;
    rec.crc32 = __vsf_test_persist_crc(&rec);
    if (eng->port->persist_save != NULL) {
        eng->port->persist_save(eng->port->target, &rec);
    } else if (eng->port->persist_clear != NULL) {
        eng->port->persist_clear(eng->port->target);
    }
    return true;
}

void vsf_test_fault_clear(vsf_test_t *test)
{
    vsf_test_t *eng = vsf_test_resolve_engine(test);
    VSF_ASSERT(eng != NULL);
    eng->fault_count = 0u;
    memset(eng->faults, 0, sizeof(eng->faults));
    memset(&eng->last_fault, 0, sizeof(eng->last_fault));
    eng->has_last_fault = false;

    if (eng->port != NULL) {
        if (eng->port->persist_clear != NULL) {
            eng->port->persist_clear(eng->port->target);
        } else if (eng->port->persist_save != NULL) {
            vsf_test_persist_record_t rec;
            memset(&rec, 0, sizeof(rec));
            rec.magic = VSF_TEST_PERSIST_MAGIC;
            rec.version = VSF_TEST_PERSIST_VERSION;
            rec.seq = eng->persist_seq;
            rec.in_progress = 0u;
            rec.crc32 = __vsf_test_persist_crc(&rec);
            eng->port->persist_save(eng->port->target, &rec);
        }
    }
}

bool vsf_test_is_faulted(const vsf_test_t *test, const char *suite_name, uint16_t case_idx)
{
    const vsf_test_t *eng = (test != NULL) ? test : vsf_test_active();
    VSF_ASSERT(eng != NULL);
    if (suite_name == NULL) {
        return false;
    }
    for (uint16_t i = 0u; i < eng->fault_count; i++) {
        if ((eng->faults[i].case_idx == case_idx) && (strcmp(eng->faults[i].suite_name, suite_name) == 0)) {
            return true;
        }
    }
    return false;
}

void vsf_test_reboot_ctx(vsf_test_ctx_t *ctx, uint8_t fault_code, const char *file, uint32_t line, const char *func,
                         const char *detail)
{
    vsf_test_t *eng = (ctx != NULL && ctx->engine != NULL) ? ctx->engine : vsf_test_active();
    VSF_ASSERT(eng != NULL);
    vsf_test_ctx_t *eff = (ctx != NULL) ? ctx : eng->current_ctx;

    const char *suite_name = "unknown";
    uint16_t case_idx = 0u;
    if ((eff != NULL) && (eff->suite != NULL)) {
        suite_name = eff->suite->name;
        case_idx = eff->case_idx;
    }

    if ((eng->port != NULL) && (eng->port->persist_save != NULL)) {
        vsf_test_persist_record_t rec;
        memset(&rec, 0, sizeof(rec));
        rec.magic = VSF_TEST_PERSIST_MAGIC;
        rec.version = VSF_TEST_PERSIST_VERSION;
        rec.case_idx = case_idx;
        rec.seq = ++eng->persist_seq;
        rec.in_progress = 1u;
        rec.fault_code = fault_code;
        vsf_test_copy_str(rec.suite_name, sizeof(rec.suite_name), suite_name);
        if (detail != NULL) {
            vsf_test_copy_str(rec.detail, sizeof(rec.detail), detail);
        } else if (file != NULL) {
            snprintf(rec.detail, sizeof(rec.detail), "%s:%u %s", file, (unsigned)line, (func != NULL) ? func : "");
        }
        rec.crc32 = __vsf_test_persist_crc(&rec);
        eng->port->persist_save(eng->port->target, &rec);
    }

    if ((eng->port != NULL) && (eng->port->reboot != NULL)) {
        eng->port->reboot(eng->port->target);
    }

    while (1) {
        /* wait for watchdog or external reset */
    }
}

void vsf_test_reboot(uint8_t fault_code, const char *file, uint32_t line, const char *func, const char *detail)
{
    vsf_test_reboot_ctx(NULL, fault_code, file, line, func, detail);
}

#endif /* VSF_USE_TEST == ENABLED */
