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

#if !defined(_WIN32) && (defined(__linux__) || defined(__unix__) || defined(__APPLE__))
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif

#include "./vsf_test.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_PORT_STDIO == ENABLED)

#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static uint64_t __vsf_test_stdio_now_us(void);
static int __vsf_test_stdio_write(void *target, const void *buf, uint32_t len);
static int __vsf_test_stdio_read_byte(void *target, uint8_t *ch_out);
static uint64_t __vsf_test_stdio_uptime_us(void *target);
static void __vsf_test_stdio_delay_ms(void *target, uint32_t ms);
static vsf_test_reset_reason_t __vsf_test_stdio_reset_reason(void *target);
static bool __vsf_test_stdio_persist_load(void *target, vsf_test_persist_record_t *out);
static bool __vsf_test_stdio_persist_save(void *target, const vsf_test_persist_record_t *rec);
static void __vsf_test_stdio_persist_clear(void *target);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_port_t vsf_test_port_stdio = {
    .target = NULL,
    .write = __vsf_test_stdio_write,
    .read_byte = __vsf_test_stdio_read_byte,
    .uptime_us = __vsf_test_stdio_uptime_us,
    .delay_ms = __vsf_test_stdio_delay_ms,
    .wdt_init = NULL,
    .wdt_feed = NULL,
    .reset_reason = __vsf_test_stdio_reset_reason,
    .reboot = NULL,
    .persist_load = __vsf_test_stdio_persist_load,
    .persist_save = __vsf_test_stdio_persist_save,
    .persist_clear = __vsf_test_stdio_persist_clear,
    .hw_config = NULL,
    .board_profile = "board=host-stdio flash_kb=0 sram_kb=0 ram_boot=1",
};

/*============================ IMPLEMENTATION ================================*/

static uint64_t __vsf_test_stdio_now_us(void)
{
#if defined(_WIN32)
    LARGE_INTEGER freq;
    LARGE_INTEGER cnt;
    if (!QueryPerformanceFrequency(&freq) || (freq.QuadPart <= 0) || !QueryPerformanceCounter(&cnt)) {
        return 0u;
    }
    uint64_t ticks = (uint64_t)cnt.QuadPart;
    uint64_t hz = (uint64_t)freq.QuadPart;
    return ((ticks / hz) * 1000000ULL) + (((ticks % hz) * 1000000ULL) / hz);
#elif defined(CLOCK_MONOTONIC)
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return ((uint64_t)ts.tv_sec * 1000000ULL) + ((uint64_t)ts.tv_nsec / 1000ULL);
#else
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) != TIME_UTC) {
        return 0u;
    }
    return ((uint64_t)ts.tv_sec * 1000000ULL) + ((uint64_t)ts.tv_nsec / 1000ULL);
#endif
}

static int __vsf_test_stdio_write(void *target, const void *buf, uint32_t len)
{
    VSF_UNUSED_PARAM(target);
    if ((buf == NULL) || (len == 0u)) {
        return 0;
    }
    size_t written = fwrite(buf, 1u, (size_t)len, stdout);
    fflush(stdout);
    if (written == 0u) {
        return -1;
    }
    return (int)written;
}

static int __vsf_test_stdio_read_byte(void *target, uint8_t *ch_out)
{
    VSF_UNUSED_PARAM(target);
    if (ch_out == NULL) {
        return -1;
    }
    int ch = fgetc(stdin);
    if (ch == EOF) {
        return -1;
    }
    *ch_out = (uint8_t)ch;
    return 1;
}

static uint64_t __vsf_test_stdio_uptime_us(void *target)
{
    uint64_t now = __vsf_test_stdio_now_us();
    vsf_test_port_stdio_t *ctx = (vsf_test_port_stdio_t *)target;
    if (ctx == NULL) {
        return now;
    }
    if (!ctx->t0_set) {
        ctx->t0_us = now;
        ctx->t0_set = true;
    }
    return (now >= ctx->t0_us) ? (now - ctx->t0_us) : 0u;
}

static void __vsf_test_stdio_delay_ms(void *target, uint32_t ms)
{
    VSF_UNUSED_PARAM(target);
    if (ms == 0u) {
        return;
    }
#if defined(_WIN32)
    Sleep((DWORD)ms);
#elif defined(CLOCK_MONOTONIC)
    struct timespec req;
    req.tv_sec = (time_t)(ms / 1000u);
    req.tv_nsec = (long)((ms % 1000u) * 1000000UL);
    nanosleep(&req, NULL);
#else
    uint64_t start = __vsf_test_stdio_now_us();
    uint64_t wait = (uint64_t)ms * 1000ULL;
    while ((__vsf_test_stdio_now_us() - start) < wait) {
        /* fallback portable C11 delay */
    }
#endif
}

static vsf_test_reset_reason_t __vsf_test_stdio_reset_reason(void *target)
{
    const vsf_test_port_stdio_t *ctx = (const vsf_test_port_stdio_t *)target;
    if (ctx == NULL) {
        return VSF_TEST_RESET_COLD;
    }
    return ctx->reset_reason;
}

static bool __vsf_test_stdio_persist_load(void *target, vsf_test_persist_record_t *out)
{
    const vsf_test_port_stdio_t *ctx = (const vsf_test_port_stdio_t *)target;
    if ((ctx == NULL) || (out == NULL) || (ctx->persist_ptr == NULL)) {
        return false;
    }
    *out = *ctx->persist_ptr;
    return true;
}

static bool __vsf_test_stdio_persist_save(void *target, const vsf_test_persist_record_t *rec)
{
    vsf_test_port_stdio_t *ctx = (vsf_test_port_stdio_t *)target;
    if ((ctx == NULL) || (rec == NULL) || (ctx->persist_ptr == NULL)) {
        return false;
    }
    *ctx->persist_ptr = *rec;
    return true;
}

static void __vsf_test_stdio_persist_clear(void *target)
{
    vsf_test_port_stdio_t *ctx = (vsf_test_port_stdio_t *)target;
    if ((ctx != NULL) && (ctx->persist_ptr != NULL)) {
        memset(ctx->persist_ptr, 0, sizeof(*ctx->persist_ptr));
    }
}

void vsf_test_port_stdio_init(vsf_test_port_stdio_t *stdio_port)
{
    VSF_ASSERT(stdio_port != NULL);
    memset(stdio_port, 0, sizeof(*stdio_port));
    stdio_port->port = vsf_test_port_stdio;
    stdio_port->port.target = stdio_port;
    stdio_port->persist_ptr = &stdio_port->persist_default;
    stdio_port->reset_reason = VSF_TEST_RESET_COLD;
    stdio_port->t0_us = __vsf_test_stdio_now_us();
    stdio_port->t0_set = true;
}

void vsf_test_port_stdio_set_persist_buf(vsf_test_port_stdio_t *stdio_port, vsf_test_persist_record_t *buf)
{
    VSF_ASSERT(stdio_port != NULL);
    stdio_port->persist_ptr = (buf != NULL) ? buf : &stdio_port->persist_default;
}

void vsf_test_port_stdio_set_reset_reason(vsf_test_port_stdio_t *stdio_port, vsf_test_reset_reason_t reason)
{
    VSF_ASSERT(stdio_port != NULL);
    stdio_port->reset_reason = reason;
}

#endif
