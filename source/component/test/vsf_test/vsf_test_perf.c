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

#include "./vsf_test_internal.h"
#include "./vsf_test_perf.h"

#if VSF_USE_TEST == ENABLED

#include <stdio.h>
#include <string.h>

#if defined(__ARM_ARCH_7M__) || defined(__ARM_ARCH_7EM__) || defined(__ARM_ARCH_8M_MAIN__) ||                          \
    defined(__ARM_ARCH_8_1M_MAIN__)
#define __VSF_TEST_PERF_ARCH_CORTEX_M 1
#elif defined(__XTENSA__)
#define __VSF_TEST_PERF_ARCH_XTENSA 1
#elif defined(__riscv)
#define __VSF_TEST_PERF_ARCH_RISCV 1
#if defined(__has_include)
#if __has_include("esp_cpu.h")
#define __VSF_TEST_PERF_RISCV_ESP_IDF 1
#include "esp_cpu.h"
#endif
#endif
#elif defined(_WIN32) || defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86) ||             \
    defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#define __VSF_TEST_PERF_ARCH_HOST 1
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <time.h>
#endif
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#define __VSF_TEST_PERF_HOST_X86 1
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#endif
#endif

/*============================ MACROS ========================================*/

#if defined(__VSF_TEST_PERF_ARCH_CORTEX_M)
#define __VSF_TEST_PERF_DEMCR_REG      (*(volatile uint32_t *)0xE000EDFCu)
#define __VSF_TEST_PERF_DEMCR_TRCENA   (1UL << 24)
#define __VSF_TEST_PERF_DWT_CTRL_REG   (*(volatile uint32_t *)0xE0001000u)
#define __VSF_TEST_PERF_DWT_CYCCNT_REG (*(volatile uint32_t *)0xE0001004u)
#define __VSF_TEST_PERF_DWT_LAR_REG    (*(volatile uint32_t *)0xE0001FB0u)
#define __VSF_TEST_PERF_DWT_LAR_KEY    0xC5ACCE55UL
#define __VSF_TEST_PERF_DWT_CYCCNTENA  (1UL << 0)
#define __VSF_TEST_PERF_DWT_NOCYCCNT   (1UL << 25)
#endif

#define __VSF_TEST_PERF_SAMPLE_CAP 64u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

#if defined(__VSF_TEST_PERF_ARCH_CORTEX_M) || defined(__VSF_TEST_PERF_ARCH_XTENSA) ||                                  \
    (defined(__VSF_TEST_PERF_ARCH_RISCV) &&                                                                            \
     (defined(__VSF_TEST_PERF_RISCV_ESP_IDF) || !defined(__riscv_xlen) || (__riscv_xlen != 64)))
#define __VSF_TEST_PERF_NEED_EXTEND_U32 1
static uint64_t __vsf_test_perf_extend_u32(vsf_test_perf_t *perf, uint32_t now);
#endif
static uint64_t __vsf_test_perf_mul_div_u64(uint64_t a, uint64_t b, uint64_t d);
static uint32_t __vsf_test_perf_calc_p95(const vsf_test_perf_stats_t *st, uint64_t fallback_val);
static void __vsf_test_perf_emit_u64(vsf_test_ctx_t *tc, const char *prefix, const char *suffix, uint64_t val);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#if defined(__VSF_TEST_PERF_NEED_EXTEND_U32)
static uint64_t __vsf_test_perf_extend_u32(vsf_test_perf_t *perf, uint32_t now)
{
    VSF_ASSERT(perf != NULL);
    if (now < perf->last_raw32) {
        perf->high_word += (1ULL << 32);
    }
    perf->last_raw32 = now;
    return perf->high_word | (uint64_t)now;
}
#endif

static uint64_t __vsf_test_perf_mul_div_u64(uint64_t a, uint64_t b, uint64_t d)
{
    if ((d == 0u) || (a == 0u) || (b == 0u)) {
        return 0u;
    }
    while ((a > (UINT64_MAX / b)) && (d > 1u)) {
        a >>= 1u;
        d >>= 1u;
    }
    if (a > (UINT64_MAX / b)) {
        return UINT64_MAX;
    }
    return (a * b) / d;
}

#if defined(__VSF_TEST_PERF_ARCH_CORTEX_M) || defined(__VSF_TEST_PERF_ARCH_XTENSA) ||                                  \
    defined(__VSF_TEST_PERF_ARCH_RISCV)
static void __vsf_test_perf_nops(void)
{
    __asm__ __volatile__("nop\n\tnop\n\tnop\n\tnop\n\t"
                         "nop\n\tnop\n\tnop\n\tnop\n\t"
                         "nop\n\tnop\n\tnop\n\tnop\n\t"
                         "nop\n\tnop\n\tnop\n\tnop"
                         :
                         :
                         : "memory");
}
#endif

#if defined(__VSF_TEST_PERF_ARCH_XTENSA)
static uint32_t __vsf_test_perf_read_xtensa_ccount(void)
{
    uint32_t c;
    __asm__ __volatile__("rsr %0, ccount" : "=a"(c));
    return c;
}
#endif

#if defined(__VSF_TEST_PERF_ARCH_RISCV)
static uint64_t __vsf_test_perf_read_riscv_raw(void)
{
#if defined(__VSF_TEST_PERF_RISCV_ESP_IDF)
    return (uint64_t)(uint32_t)esp_cpu_get_cycle_count();
#elif defined(__riscv_xlen) && (__riscv_xlen == 64)
    uint64_t c;
    __asm__ __volatile__("rdcycle %0" : "=r"(c));
    return c;
#else
    uint32_t c;
    __asm__ __volatile__("rdcycle %0" : "=r"(c));
    return (uint64_t)c;
#endif
}
#endif

#if defined(__VSF_TEST_PERF_ARCH_HOST)
static bool __vsf_test_perf_host_now_ns(uint64_t *out_ns)
{
#if defined(_WIN32)
    LARGE_INTEGER freq;
    LARGE_INTEGER cnt;
    if (!QueryPerformanceFrequency(&freq) || (freq.QuadPart <= 0) || !QueryPerformanceCounter(&cnt)) {
        return false;
    }
    uint64_t ticks = (uint64_t)cnt.QuadPart;
    uint64_t hz = (uint64_t)freq.QuadPart;
    *out_ns = ((ticks / hz) * 1000000000ULL) + __vsf_test_perf_mul_div_u64(ticks % hz, 1000000000ULL, hz);
    return true;
#elif defined(CLOCK_MONOTONIC)
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return false;
    }
    *out_ns = ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
    return true;
#else
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) != TIME_UTC) {
        return false;
    }
    *out_ns = ((uint64_t)ts.tv_sec * 1000000000ULL) + (uint64_t)ts.tv_nsec;
    return true;
#endif
}

static uint64_t __vsf_test_perf_host_now_us(void)
{
    uint64_t ns = 0u;
    if (!__vsf_test_perf_host_now_ns(&ns)) {
        return 0u;
    }
    return ns / 1000ULL;
}

#if defined(__VSF_TEST_PERF_HOST_X86)
static uint64_t __vsf_test_perf_rdtsc(void)
{
#if defined(_MSC_VER)
    return (uint64_t)__rdtsc();
#else
    uint32_t lo;
    uint32_t hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
#endif
}

static uint32_t __vsf_test_perf_calibrate_tsc_hz(void)
{
    uint64_t t0_us = __vsf_test_perf_host_now_us();
    uint64_t tsc0 = __vsf_test_perf_rdtsc();
    uint64_t t1_us = t0_us;
    for (uint32_t spins = 0u; spins < 10000000u; spins++) {
        t1_us = __vsf_test_perf_host_now_us();
        if ((t1_us > t0_us) && ((t1_us - t0_us) >= 5000ULL)) {
            break;
        }
    }
    uint64_t tsc1 = __vsf_test_perf_rdtsc();
    if ((t1_us <= t0_us) || (tsc1 <= tsc0)) {
        return 0u;
    }
    uint64_t dt_us = t1_us - t0_us;
    uint64_t hz = __vsf_test_perf_mul_div_u64(tsc1 - tsc0, 1000000ULL, dt_us);
    if (hz > (uint64_t)UINT32_MAX) {
        return UINT32_MAX;
    }
    return (uint32_t)hz;
}
#endif
#endif

bool vsf_test_perf_init(vsf_test_perf_t *perf, uint32_t cpu_hz)
{
    VSF_ASSERT(perf != NULL);
    memset(perf, 0, sizeof(*perf));
    perf->cpu_hz = cpu_hz;
    perf->initialized = true;

#if defined(__VSF_TEST_PERF_ARCH_CORTEX_M)
    perf->has_cycles = false;
    __VSF_TEST_PERF_DEMCR_REG |= __VSF_TEST_PERF_DEMCR_TRCENA;
    __VSF_TEST_PERF_DWT_LAR_REG = __VSF_TEST_PERF_DWT_LAR_KEY;
    if ((__VSF_TEST_PERF_DWT_CTRL_REG & __VSF_TEST_PERF_DWT_NOCYCCNT) == 0UL) {
        __VSF_TEST_PERF_DWT_CTRL_REG |= __VSF_TEST_PERF_DWT_CYCCNTENA;
        __asm__ __volatile__("dsb\n\tisb" ::: "memory");
        uint32_t c0 = __VSF_TEST_PERF_DWT_CYCCNT_REG;
        __vsf_test_perf_nops();
        uint32_t c1 = __VSF_TEST_PERF_DWT_CYCCNT_REG;
        if (c1 != c0) {
            perf->last_raw32 = c1;
            perf->high_word = 0u;
            perf->has_cycles = true;
        }
    }
#elif defined(__VSF_TEST_PERF_ARCH_XTENSA)
    uint32_t c0 = __vsf_test_perf_read_xtensa_ccount();
    __vsf_test_perf_nops();
    uint32_t c1 = __vsf_test_perf_read_xtensa_ccount();
    if (c1 != c0) {
        perf->last_raw32 = c1;
        perf->high_word = 0u;
        perf->has_cycles = true;
    }
#elif defined(__VSF_TEST_PERF_ARCH_RISCV)
    uint64_t c0 = __vsf_test_perf_read_riscv_raw();
    __vsf_test_perf_nops();
    uint64_t c1 = __vsf_test_perf_read_riscv_raw();
    if (c1 != c0) {
#if !defined(__VSF_TEST_PERF_RISCV_ESP_IDF) && defined(__riscv_xlen) && (__riscv_xlen == 64)
        perf->last_tsc = c1;
#else
        perf->last_raw32 = (uint32_t)c1;
        perf->high_word = 0u;
#endif
        perf->has_cycles = true;
    }
#elif defined(__VSF_TEST_PERF_ARCH_HOST) && defined(__VSF_TEST_PERF_HOST_X86)
    perf->last_tsc = __vsf_test_perf_rdtsc();
    perf->has_cycles = true;
    if (perf->cpu_hz == 0u) {
        perf->cpu_hz = __vsf_test_perf_calibrate_tsc_hz();
    }
#elif defined(__VSF_TEST_PERF_ARCH_HOST)
    uint64_t now_ns = 0u;
    if (__vsf_test_perf_host_now_ns(&now_ns)) {
        perf->last_tsc = now_ns;
        perf->has_cycles = true;
        if (perf->cpu_hz == 0u) {
            perf->cpu_hz = 1000000000u;
        }
    }
#else
    perf->has_cycles = false;
#endif

    return perf->has_cycles;
}

bool vsf_test_perf_has_cycles(const vsf_test_perf_t *perf)
{
    VSF_ASSERT(perf != NULL);
    return perf->has_cycles;
}

uint32_t vsf_test_perf_cpu_hz(const vsf_test_perf_t *perf)
{
    VSF_ASSERT(perf != NULL);
    return perf->cpu_hz;
}

uint64_t vsf_test_perf_cycles(vsf_test_perf_t *perf)
{
    VSF_ASSERT(perf != NULL);
#if defined(__VSF_TEST_PERF_ARCH_CORTEX_M)
    if (perf->has_cycles) {
        return __vsf_test_perf_extend_u32(perf, __VSF_TEST_PERF_DWT_CYCCNT_REG);
    }
#elif defined(__VSF_TEST_PERF_ARCH_XTENSA)
    if (perf->has_cycles) {
        return __vsf_test_perf_extend_u32(perf, __vsf_test_perf_read_xtensa_ccount());
    }
#elif defined(__VSF_TEST_PERF_ARCH_RISCV)
    if (perf->has_cycles) {
#if !defined(__VSF_TEST_PERF_RISCV_ESP_IDF) && defined(__riscv_xlen) && (__riscv_xlen == 64)
        uint64_t now = __vsf_test_perf_read_riscv_raw();
        if (now < perf->last_tsc) {
            now = perf->last_tsc;
        } else {
            perf->last_tsc = now;
        }
        return now;
#else
        return __vsf_test_perf_extend_u32(perf, (uint32_t)__vsf_test_perf_read_riscv_raw());
#endif
    }
#elif defined(__VSF_TEST_PERF_ARCH_HOST) && defined(__VSF_TEST_PERF_HOST_X86)
    if (perf->has_cycles) {
        uint64_t now = __vsf_test_perf_rdtsc();
        if (now < perf->last_tsc) {
            now = perf->last_tsc;
        } else {
            perf->last_tsc = now;
        }
        return now;
    }
#elif defined(__VSF_TEST_PERF_ARCH_HOST)
    if (perf->has_cycles) {
        uint64_t now = 0u;
        if (!__vsf_test_perf_host_now_ns(&now) || (now < perf->last_tsc)) {
            now = perf->last_tsc;
        } else {
            perf->last_tsc = now;
        }
        return now;
    }
#endif

    if (vsf_test_has_uptime() && (perf->cpu_hz > 0u)) {
        uint64_t us = vsf_test_uptime_us();
        uint64_t sec = us / 1000000ULL;
        uint64_t rem = us % 1000000ULL;
        return (sec * (uint64_t)perf->cpu_hz) + (((rem * (uint64_t)perf->cpu_hz)) / 1000000ULL);
    }
#if defined(__VSF_TEST_PERF_ARCH_HOST)
    if (perf->cpu_hz > 0u) {
        uint64_t us = __vsf_test_perf_host_now_us();
        uint64_t sec = us / 1000000ULL;
        uint64_t rem = us % 1000000ULL;
        return (sec * (uint64_t)perf->cpu_hz) + (((rem * (uint64_t)perf->cpu_hz)) / 1000000ULL);
    }
#endif
    return 0u;
}

uint64_t vsf_test_perf_elapsed_cycles(uint64_t start, uint64_t end)
{
    if (end >= start) {
        return end - start;
    }
    if ((start <= 0xFFFFFFFFULL) && (end <= 0xFFFFFFFFULL)) {
        return (uint64_t)((uint32_t)end - (uint32_t)start);
    }
    return end - start;
}

uint64_t vsf_test_perf_cycles_to_us(uint64_t cycles, uint32_t cpu_hz)
{
    if (cpu_hz == 0u) {
        return 0u;
    }
    uint64_t hz = (uint64_t)cpu_hz;
    return ((cycles / hz) * 1000000ULL) + (((cycles % hz) * 1000000ULL) / hz);
}

void vsf_test_perf_stats_reset(vsf_test_perf_stats_t *st)
{
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
}

void vsf_test_perf_stats_record(vsf_test_perf_stats_t *st, uint64_t cycles)
{
    if (st == NULL) {
        return;
    }
    if (st->count == 0u) {
        st->min_cycles = cycles;
        st->max_cycles = cycles;
    } else {
        if (cycles < st->min_cycles) {
            st->min_cycles = cycles;
        }
        if (cycles > st->max_cycles) {
            st->max_cycles = cycles;
        }
    }
    st->count++;
    st->sum_cycles += cycles;

    uint32_t s32 = (cycles > 0xFFFFFFFFULL) ? 0xFFFFFFFFu : (uint32_t)cycles;
    if (st->sample_count < __VSF_TEST_PERF_SAMPLE_CAP) {
        st->samples[st->sample_count++] = s32;
    } else {
        st->samples[(size_t)((st->count - 1u) % __VSF_TEST_PERF_SAMPLE_CAP)] = s32;
    }
}

static uint32_t __vsf_test_perf_calc_p95(const vsf_test_perf_stats_t *st, uint64_t fallback_val)
{
    uint32_t n = st->sample_count;
    if (n == 0u) {
        return (fallback_val > 0xFFFFFFFFULL) ? 0xFFFFFFFFu : (uint32_t)fallback_val;
    }
    if (n > __VSF_TEST_PERF_SAMPLE_CAP) {
        n = __VSF_TEST_PERF_SAMPLE_CAP;
    }

    uint32_t sorted[__VSF_TEST_PERF_SAMPLE_CAP];
    for (uint32_t i = 0u; i < n; i++) {
        uint32_t v = st->samples[i];
        uint32_t j = i;
        while ((j > 0u) && (sorted[j - 1u] > v)) {
            sorted[j] = sorted[j - 1u];
            j--;
        }
        sorted[j] = v;
    }

    uint32_t rank = ((n * 95u) + 99u) / 100u;
    uint32_t idx = (rank > 0u) ? (rank - 1u) : 0u;
    if (idx >= n) {
        idx = n - 1u;
    }
    return sorted[idx];
}

static void __vsf_test_perf_emit_u64(vsf_test_ctx_t *tc, const char *prefix, const char *suffix, uint64_t val)
{
    char key[96];
    char val_buf[24];
    snprintf(key, sizeof(key), "%s_%s", prefix, suffix);
    vsf_test_fmt_u64(val_buf, sizeof(val_buf), val);
    VSF_TEST_METRIC_CTX(tc, key, "%s", val_buf);
}

void vsf_test_perf_stats_emit(vsf_test_ctx_t *tc, const char *prefix, const vsf_test_perf_stats_t *st,
                              uint32_t cpu_hz, uint32_t frame_duration_us)
{
    if ((st == NULL) || (st->count == 0u)) {
        return;
    }

    const char *pfx = ((prefix != NULL) && (prefix[0] != '\0')) ? prefix : "perf";
    uint64_t avg_cycles = st->sum_cycles / st->count;
    uint64_t p95_cycles = (uint64_t)__vsf_test_perf_calc_p95(st, avg_cycles);
    uint64_t us_avg = vsf_test_perf_cycles_to_us(avg_cycles, cpu_hz);

    __vsf_test_perf_emit_u64(tc, pfx, "cycles_avg", avg_cycles);
    __vsf_test_perf_emit_u64(tc, pfx, "cycles_p95", p95_cycles);
    __vsf_test_perf_emit_u64(tc, pfx, "cycles_max", st->max_cycles);
    __vsf_test_perf_emit_u64(tc, pfx, "us_avg", us_avg);

    if ((cpu_hz > 0u) && (frame_duration_us > 0u)) {
        uint64_t denom = (uint64_t)cpu_hz * (uint64_t)frame_duration_us;
        uint64_t mcps_x100 = __vsf_test_perf_mul_div_u64(avg_cycles, 100ULL, (uint64_t)frame_duration_us);
        uint64_t cpu_pct_x10 = __vsf_test_perf_mul_div_u64(avg_cycles, 1000000000ULL, denom);
        uint64_t rtf_x100 = __vsf_test_perf_mul_div_u64(avg_cycles, 100000000ULL, denom);

        __vsf_test_perf_emit_u64(tc, pfx, "mcps_x100", mcps_x100);
        __vsf_test_perf_emit_u64(tc, pfx, "cpu_pct_x10", cpu_pct_x10);
        __vsf_test_perf_emit_u64(tc, pfx, "rtf_x100", rtf_x100);
    }
}

#endif /* VSF_USE_TEST == ENABLED */
