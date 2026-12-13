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

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include "component/test/vsf_test/vsf_test_perf.h"
#include "lfs.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_STORAGE_READ_SIZE      256u
#define VSF_TEST_STORAGE_PROG_SIZE      256u
#define VSF_TEST_STORAGE_BLOCK_SIZE     4096u
#ifndef VSF_TEST_STORAGE_BLOCK_COUNT
#   define VSF_TEST_STORAGE_BLOCK_COUNT 64u
#endif
#define VSF_TEST_STORAGE_FLASH_BYTES    (VSF_TEST_STORAGE_BLOCK_SIZE * VSF_TEST_STORAGE_BLOCK_COUNT)
#define VSF_TEST_STORAGE_CACHE_SIZE     256u
#define VSF_TEST_STORAGE_LOOKAHEAD_SIZE 8u
#define VSF_TEST_STORAGE_BLOCK_CYCLES   500

#ifndef VSF_TEST_STORAGE_SEQ_FILE_KB
#   define VSF_TEST_STORAGE_SEQ_FILE_KB ((VSF_TEST_STORAGE_BLOCK_COUNT >= 32u) ? 64u : ((VSF_TEST_STORAGE_BLOCK_COUNT / 4u) * 4u))
#endif
#define VSF_TEST_STORAGE_SEQ_FILE_BYTES (VSF_TEST_STORAGE_SEQ_FILE_KB * 1024u)
#define VSF_TEST_STORAGE_IO_CHUNK_BYTES 1024u

#define VSF_TEST_STORAGE_KV_ITERS       100u
#define VSF_TEST_STORAGE_KV_REC_BYTES   128u

#define VSF_TEST_STORAGE_DIR_FILES      16u
#define VSF_TEST_STORAGE_DIR_FILE_BYTES 256u

#define VSF_TEST_STORAGE_PAYLOAD_MAGIC  0x56534631u
#define VSF_TEST_STORAGE_PAYLOAD_DATA   2028u
#define VSF_TEST_STORAGE_MAX_CUT_SWEEP  256u
#define VSF_TEST_STORAGE_MULTI_COMMITS  5u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __storage_nor_flash_t {
    uint8_t  mem[VSF_TEST_STORAGE_FLASH_BYTES];
    uint32_t block_size;
    uint32_t block_count;
    uint64_t read_ops;
    uint64_t prog_ops;
    uint64_t erase_ops;
    uint64_t sync_ops;
    uint32_t mut_ops;
    uint32_t cut_at_op;
    bool     cut_armed;
    bool     cut_triggered;
} __storage_nor_flash_t;

typedef struct __storage_lfs_ctx_t {
    __storage_nor_flash_t flash;
    struct lfs_config     cfg;
    lfs_t                 lfs;
    uint8_t               read_buf[VSF_TEST_STORAGE_CACHE_SIZE];
    uint8_t               prog_buf[VSF_TEST_STORAGE_CACHE_SIZE];
    uint32_t              lookahead_buf[VSF_TEST_STORAGE_LOOKAHEAD_SIZE / sizeof(uint32_t)];
    uint8_t               file_buf[VSF_TEST_STORAGE_CACHE_SIZE];
} __storage_lfs_ctx_t;

typedef struct __storage_state_payload_t {
    uint32_t magic;
    uint32_t version;
    uint32_t seq;
    uint32_t data_len;
    uint8_t  data[VSF_TEST_STORAGE_PAYLOAD_DATA];
    uint32_t crc32;
} __storage_state_payload_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_storage_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_storage_powerloss_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static __storage_lfs_ctx_t __s_storage_ctx;
static uint8_t             __s_flash_snapshot[VSF_TEST_STORAGE_FLASH_BYTES];
static uint8_t             __s_io_buf[VSF_TEST_STORAGE_IO_CHUNK_BYTES];
static uint8_t             __s_verify_buf[VSF_TEST_STORAGE_IO_CHUNK_BYTES];

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_storage_perf_littlefs = {
    .name          = "storage.perf.littlefs",
    .tags          = "storage,perf,littlefs,nor",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_storage_perf_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_storage_perf_littlefs);

const vsf_test_suite_t vsf_test_storage_powerloss_littlefs = {
    .name          = "storage.powerloss.littlefs",
    .tags          = "storage,powerloss,littlefs,fault",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_storage_powerloss_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_storage_powerloss_littlefs);

/*============================ IMPLEMENTATION ================================*/

static void __storage_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    size_t pos = sizeof(buf) - 1u;
    buf[pos] = '\0';
    if (val == 0ULL) {
        buf[--pos] = '0';
    } else {
        while ((val > 0ULL) && (pos > 0u)) {
            buf[--pos] = (char)('0' + (val % 10ULL));
            val /= 10ULL;
        }
    }
    VSF_TEST_METRIC_CTX(ctx, key, "%s", &buf[pos]);
}

static uint32_t __storage_crc32(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc ^= (uint32_t)p[i];
        for (uint32_t b = 0u; b < 8u; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static int __nor_bd_read(const struct lfs_config *c, lfs_block_t block,
                         lfs_off_t off, void *buffer, lfs_size_t size)
{
    __storage_nor_flash_t *flash = (__storage_nor_flash_t *)c->context;
    if ((flash == NULL) || (block >= flash->block_count) ||
        (off > flash->block_size) || (size > (flash->block_size - off))) {
        return LFS_ERR_IO;
    }

    size_t byte_off = ((size_t)block * (size_t)flash->block_size) + (size_t)off;
    memcpy(buffer, &flash->mem[byte_off], (size_t)size);
    flash->read_ops++;
    return LFS_ERR_OK;
}

static int __nor_bd_prog(const struct lfs_config *c, lfs_block_t block,
                         lfs_off_t off, const void *buffer, lfs_size_t size)
{
    __storage_nor_flash_t *flash = (__storage_nor_flash_t *)c->context;
    if ((flash == NULL) || (block >= flash->block_count) ||
        (off > flash->block_size) || (size > (flash->block_size - off))) {
        return LFS_ERR_IO;
    }

    size_t byte_off = ((size_t)block * (size_t)flash->block_size) + (size_t)off;
    const uint8_t *src = (const uint8_t *)buffer;

    if (flash->cut_armed) {
        if (flash->cut_triggered) {
            return LFS_ERR_IO;
        }
        flash->mut_ops++;
        if (flash->mut_ops == flash->cut_at_op) {
            /* Brownout simulation: partial page program with corrupted trailing byte and 0xFF remainder */
            uint32_t partial = (uint32_t)size / 2u;
            for (uint32_t i = 0u; i < partial; i++) {
                flash->mem[byte_off + i] &= src[i];
            }
            if (partial < (uint32_t)size) {
                flash->mem[byte_off + partial] &= (uint8_t)(src[partial] | 0x5Au);
            }
            flash->cut_triggered = true;
            return LFS_ERR_IO;
        }
    }

    for (lfs_size_t i = 0u; i < size; i++) {
        flash->mem[byte_off + (size_t)i] &= src[i];
    }
    flash->prog_ops++;
    return LFS_ERR_OK;
}

static int __nor_bd_erase(const struct lfs_config *c, lfs_block_t block)
{
    __storage_nor_flash_t *flash = (__storage_nor_flash_t *)c->context;
    if ((flash == NULL) || (block >= flash->block_count)) {
        return LFS_ERR_IO;
    }

    size_t byte_off = (size_t)block * (size_t)flash->block_size;

    if (flash->cut_armed) {
        if (flash->cut_triggered) {
            return LFS_ERR_IO;
        }
        flash->mut_ops++;
        if (flash->mut_ops == flash->cut_at_op) {
            /* Brownout simulation: partially erased block before reset */
            uint32_t half = flash->block_size / 2u;
            memset(&flash->mem[byte_off], 0xFF, (size_t)half);
            for (uint32_t i = half; i < flash->block_size; i += 2u) {
                flash->mem[byte_off + i] |= 0x55u;
            }
            flash->cut_triggered = true;
            return LFS_ERR_IO;
        }
    }

    memset(&flash->mem[byte_off], 0xFF, (size_t)flash->block_size);
    flash->erase_ops++;
    return LFS_ERR_OK;
}

static int __nor_bd_sync(const struct lfs_config *c)
{
    __storage_nor_flash_t *flash = (__storage_nor_flash_t *)c->context;
    if (flash == NULL) {
        return LFS_ERR_IO;
    }
    if (flash->cut_armed && flash->cut_triggered) {
        return LFS_ERR_IO;
    }
    flash->sync_ops++;
    return LFS_ERR_OK;
}

static void __storage_ctx_init(__storage_lfs_ctx_t *sc, bool reset_flash_mem)
{
    if (reset_flash_mem) {
        memset(&sc->flash, 0, sizeof(sc->flash));
        memset(sc->flash.mem, 0xFF, sizeof(sc->flash.mem));
    } else {
        sc->flash.read_ops      = 0u;
        sc->flash.prog_ops      = 0u;
        sc->flash.erase_ops     = 0u;
        sc->flash.sync_ops      = 0u;
        sc->flash.mut_ops       = 0u;
        sc->flash.cut_at_op     = 0u;
        sc->flash.cut_armed     = false;
        sc->flash.cut_triggered = false;
    }

    sc->flash.block_size  = VSF_TEST_STORAGE_BLOCK_SIZE;
    sc->flash.block_count = VSF_TEST_STORAGE_BLOCK_COUNT;

    memset(&sc->lfs, 0, sizeof(sc->lfs));
    memset(&sc->cfg, 0, sizeof(sc->cfg));
    memset(sc->read_buf, 0, sizeof(sc->read_buf));
    memset(sc->prog_buf, 0, sizeof(sc->prog_buf));
    memset(sc->lookahead_buf, 0, sizeof(sc->lookahead_buf));
    memset(sc->file_buf, 0, sizeof(sc->file_buf));

    sc->cfg.context          = &sc->flash;
    sc->cfg.read             = __nor_bd_read;
    sc->cfg.prog             = __nor_bd_prog;
    sc->cfg.erase            = __nor_bd_erase;
    sc->cfg.sync             = __nor_bd_sync;
    sc->cfg.read_size        = VSF_TEST_STORAGE_READ_SIZE;
    sc->cfg.prog_size        = VSF_TEST_STORAGE_PROG_SIZE;
    sc->cfg.block_size       = VSF_TEST_STORAGE_BLOCK_SIZE;
    sc->cfg.block_count      = VSF_TEST_STORAGE_BLOCK_COUNT;
    sc->cfg.block_cycles     = VSF_TEST_STORAGE_BLOCK_CYCLES;
    sc->cfg.cache_size       = VSF_TEST_STORAGE_CACHE_SIZE;
    sc->cfg.lookahead_size   = VSF_TEST_STORAGE_LOOKAHEAD_SIZE;
    sc->cfg.read_buffer      = sc->read_buf;
    sc->cfg.prog_buffer      = sc->prog_buf;
    sc->cfg.lookahead_buffer = sc->lookahead_buf;
}

static void __storage_reset_counters(__storage_lfs_ctx_t *sc)
{
    sc->flash.read_ops  = 0u;
    sc->flash.prog_ops  = 0u;
    sc->flash.erase_ops = 0u;
    sc->flash.sync_ops  = 0u;
    sc->flash.mut_ops   = 0u;
}

static void __storage_init_perf(vsf_test_ctx_t *ctx, vsf_test_perf_t *perf, uint32_t *cpu_hz_out)
{
    long cpu_mhz = vsf_test_param_get_int_ctx(ctx, "cpu_mhz", 0L);
    if (cpu_mhz < 0L) {
        cpu_mhz = 0L;
    } else if (cpu_mhz > 8000L) {
        cpu_mhz = 8000L;
    }

    uint32_t req_hz = (uint32_t)cpu_mhz * 1000000u;
    (void)vsf_test_perf_init(perf, req_hz);
    uint32_t eff_hz = vsf_test_perf_cpu_hz(perf);
    *cpu_hz_out = (eff_hz > 0u) ? eff_hz : req_hz;
}

static uint64_t __storage_calc_kb_s(uint64_t kb, uint64_t cycles, uint64_t fallback_us, uint32_t cpu_hz)
{
    if ((cpu_hz > 0u) && (cycles > 0ULL)) {
        return (kb * (uint64_t)cpu_hz) / cycles;
    }
    uint64_t us = (fallback_us > 0ULL) ? fallback_us : 1ULL;
    return (kb * 1000000ULL) / us;
}

static void __storage_fill_pattern(uint8_t *buf, size_t len, uint32_t seed)
{
    uint32_t state = seed ^ 0xA5A55A5Au;
    for (size_t i = 0u; i < len; i++) {
        state = (state * 1664525u) + 1013904223u;
        buf[i] = (uint8_t)(state >> 24u);
    }
}

static void __storage_run_seq_write_read_64k(vsf_test_ctx_t *ctx)
{
    vsf_test_perf_t perf;
    uint32_t cpu_hz = 0u;
    __storage_init_perf(ctx, &perf, &cpu_hz);

    __storage_lfs_ctx_t *sc = &__s_storage_ctx;
    __storage_ctx_init(sc, true);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_format(&sc->lfs, &sc->cfg), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

    __storage_reset_counters(sc);

    struct lfs_file_config file_cfg = { .buffer = sc->file_buf };
    lfs_file_t file;

    uint64_t u_w0 = vsf_test_uptime_us_ctx(ctx->engine);
    uint64_t c_w0 = vsf_test_perf_cycles(&perf);

    VSF_TEST_ASSERT_EQ_CTX(ctx,
                           lfs_file_opencfg(&sc->lfs, &file, "seq64k.bin",
                                            LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &file_cfg),
                           LFS_ERR_OK);

    uint32_t chunks = VSF_TEST_STORAGE_SEQ_FILE_BYTES / VSF_TEST_STORAGE_IO_CHUNK_BYTES;
    for (uint32_t i = 0u; i < chunks; i++) {
        __storage_fill_pattern(__s_io_buf, sizeof(__s_io_buf), i + 1u);
        lfs_ssize_t written = lfs_file_write(&sc->lfs, &file, __s_io_buf, (lfs_size_t)sizeof(__s_io_buf));
        VSF_TEST_ASSERT_EQ_CTX(ctx, written, (lfs_ssize_t)sizeof(__s_io_buf));
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);

    uint64_t c_w1 = vsf_test_perf_cycles(&perf);
    uint64_t u_w1 = vsf_test_uptime_us_ctx(ctx->engine);

    uint64_t u_r0 = vsf_test_uptime_us_ctx(ctx->engine);
    uint64_t c_r0 = vsf_test_perf_cycles(&perf);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_opencfg(&sc->lfs, &file, "seq64k.bin", LFS_O_RDONLY, &file_cfg),
                           LFS_ERR_OK);
    for (uint32_t i = 0u; i < chunks; i++) {
        __storage_fill_pattern(__s_verify_buf, sizeof(__s_verify_buf), i + 1u);
        lfs_ssize_t rd = lfs_file_read(&sc->lfs, &file, __s_io_buf, (lfs_size_t)sizeof(__s_io_buf));
        VSF_TEST_ASSERT_EQ_CTX(ctx, rd, (lfs_ssize_t)sizeof(__s_io_buf));
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_io_buf, __s_verify_buf, sizeof(__s_io_buf));
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);

    uint64_t c_r1 = vsf_test_perf_cycles(&perf);
    uint64_t u_r1 = vsf_test_uptime_us_ctx(ctx->engine);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_remove(&sc->lfs, "seq64k.bin"), LFS_ERR_OK);
    struct lfs_info info;
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_stat(&sc->lfs, "seq64k.bin", &info), LFS_ERR_NOENT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);

    uint64_t write_cycles = vsf_test_perf_elapsed_cycles(c_w0, c_w1);
    uint64_t read_cycles  = vsf_test_perf_elapsed_cycles(c_r0, c_r1);
    uint64_t write_kb_s   = __storage_calc_kb_s(VSF_TEST_STORAGE_SEQ_FILE_KB, write_cycles, u_w1 - u_w0, cpu_hz);
    uint64_t read_kb_s    = __storage_calc_kb_s(VSF_TEST_STORAGE_SEQ_FILE_KB, read_cycles, u_r1 - u_r0, cpu_hz);
    uint64_t cycles_per_kb = (write_cycles + read_cycles) / VSF_TEST_STORAGE_SEQ_FILE_KB;

    __storage_emit_u64(ctx, "write_kb_s", write_kb_s);
    __storage_emit_u64(ctx, "read_kb_s", read_kb_s);
    __storage_emit_u64(ctx, "cycles_per_kb", cycles_per_kb);
    __storage_emit_u64(ctx, "prog_ops", sc->flash.prog_ops);
    __storage_emit_u64(ctx, "erase_ops", sc->flash.erase_ops);
}

static void __storage_sort_u64(uint64_t *arr, uint32_t count)
{
    for (uint32_t i = 1u; i < count; i++) {
        uint64_t key = arr[i];
        uint32_t j = i;
        while ((j > 0u) && (arr[j - 1u] > key)) {
            arr[j] = arr[j - 1u];
            j--;
        }
        arr[j] = key;
    }
}

static void __storage_run_kv_small_update(vsf_test_ctx_t *ctx)
{
    vsf_test_perf_t perf;
    uint32_t cpu_hz = 0u;
    __storage_init_perf(ctx, &perf, &cpu_hz);

    __storage_lfs_ctx_t *sc = &__s_storage_ctx;
    __storage_ctx_init(sc, true);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_format(&sc->lfs, &sc->cfg), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

    __storage_reset_counters(sc);

    struct lfs_file_config file_cfg = { .buffer = sc->file_buf };
    lfs_file_t file;
    uint8_t rec[VSF_TEST_STORAGE_KV_REC_BYTES];
    uint8_t rb[VSF_TEST_STORAGE_KV_REC_BYTES];
    uint64_t iter_cycles[VSF_TEST_STORAGE_KV_ITERS];
    vsf_test_perf_stats_t stats;
    vsf_test_perf_stats_reset(&stats);

    uint64_t u0 = vsf_test_uptime_us_ctx(ctx->engine);
    for (uint32_t i = 0u; i < VSF_TEST_STORAGE_KV_ITERS; i++) {
        __storage_fill_pattern(rec, sizeof(rec), 0x1000u + i);
        rec[0] = (uint8_t)(i & 0xFFu);
        rec[1] = (uint8_t)((i >> 8u) & 0xFFu);

        uint64_t c0 = vsf_test_perf_cycles(&perf);

        VSF_TEST_ASSERT_EQ_CTX(ctx,
                               lfs_file_opencfg(&sc->lfs, &file, "kv.tmp",
                                                LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &file_cfg),
                               LFS_ERR_OK);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_write(&sc->lfs, &file, rec, (lfs_size_t)sizeof(rec)),
                               (lfs_ssize_t)sizeof(rec));
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_rename(&sc->lfs, "kv.tmp", "kv.bin"), LFS_ERR_OK);

        uint64_t c1 = vsf_test_perf_cycles(&perf);
        uint64_t dt = vsf_test_perf_elapsed_cycles(c0, c1);
        iter_cycles[i] = dt;
        vsf_test_perf_stats_record(&stats, dt);
    }
    uint64_t u1 = vsf_test_uptime_us_ctx(ctx->engine);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_opencfg(&sc->lfs, &file, "kv.bin", LFS_O_RDONLY, &file_cfg), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_read(&sc->lfs, &file, rb, (lfs_size_t)sizeof(rb)), (lfs_ssize_t)sizeof(rb));
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);

    __storage_fill_pattern(rec, sizeof(rec), 0x1000u + (VSF_TEST_STORAGE_KV_ITERS - 1u));
    rec[0] = (uint8_t)((VSF_TEST_STORAGE_KV_ITERS - 1u) & 0xFFu);
    rec[1] = (uint8_t)(((VSF_TEST_STORAGE_KV_ITERS - 1u) >> 8u) & 0xFFu);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rb, rec, sizeof(rec));
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);

    uint64_t cycles_avg = stats.sum_cycles / stats.count;
    uint64_t us_avg = (cpu_hz > 0u) ? vsf_test_perf_cycles_to_us(cycles_avg, cpu_hz)
                                    : ((u1 - u0) / VSF_TEST_STORAGE_KV_ITERS);
    __storage_sort_u64(iter_cycles, VSF_TEST_STORAGE_KV_ITERS);
    uint32_t p95_rank = ((VSF_TEST_STORAGE_KV_ITERS * 95u) + 99u) / 100u;
    uint32_t p95_idx = (p95_rank > 0u) ? (p95_rank - 1u) : 0u;
    uint64_t cycles_p95 = iter_cycles[p95_idx];

    __storage_emit_u64(ctx, "us_avg", us_avg);
    __storage_emit_u64(ctx, "cycles_avg", cycles_avg);
    __storage_emit_u64(ctx, "cycles_p95", cycles_p95);
    __storage_emit_u64(ctx, "erase_ops", sc->flash.erase_ops);
}

static void __storage_run_dir_multi_file(vsf_test_ctx_t *ctx)
{
    vsf_test_perf_t perf;
    uint32_t cpu_hz = 0u;
    __storage_init_perf(ctx, &perf, &cpu_hz);

    __storage_lfs_ctx_t *sc = &__s_storage_ctx;
    __storage_ctx_init(sc, true);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_format(&sc->lfs, &sc->cfg), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

    __storage_reset_counters(sc);

    struct lfs_file_config file_cfg = { .buffer = sc->file_buf };
    lfs_file_t file;
    lfs_dir_t dir;
    struct lfs_info info;
    char path[32];
    uint8_t wr[VSF_TEST_STORAGE_DIR_FILE_BYTES];
    uint8_t rd[VSF_TEST_STORAGE_DIR_FILE_BYTES];

    uint64_t u0 = vsf_test_uptime_us_ctx(ctx->engine);
    uint64_t c0 = vsf_test_perf_cycles(&perf);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mkdir(&sc->lfs, "/batch"), LFS_ERR_OK);

    for (uint32_t i = 0u; i < VSF_TEST_STORAGE_DIR_FILES; i++) {
        snprintf(path, sizeof(path), "/batch/f%02lu.dat", (unsigned long)i);
        __storage_fill_pattern(wr, sizeof(wr), 0x2000u + i);
        VSF_TEST_ASSERT_EQ_CTX(ctx,
                               lfs_file_opencfg(&sc->lfs, &file, path,
                                                LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &file_cfg),
                               LFS_ERR_OK);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_write(&sc->lfs, &file, wr, (lfs_size_t)sizeof(wr)),
                               (lfs_ssize_t)sizeof(wr));
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);
    }

    uint32_t seen_mask = 0u;
    uint32_t seen_count = 0u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_dir_open(&sc->lfs, &dir, "/batch"), LFS_ERR_OK);
    while (1) {
        int res = lfs_dir_read(&sc->lfs, &dir, &info);
        VSF_TEST_ASSERT_CTX(ctx, res >= 0);
        if (res == 0) {
            break;
        }
        if ((strcmp(info.name, ".") == 0) || (strcmp(info.name, "..") == 0)) {
            continue;
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, info.type, LFS_TYPE_REG);
        VSF_TEST_ASSERT_EQ_CTX(ctx, info.size, (lfs_size_t)sizeof(wr));
        if ((info.name[0] == 'f') && (info.name[1] >= '0') && (info.name[1] <= '9') &&
            (info.name[2] >= '0') && (info.name[2] <= '9')) {
            uint32_t idx = (uint32_t)((info.name[1] - '0') * 10 + (info.name[2] - '0'));
            if (idx < VSF_TEST_STORAGE_DIR_FILES) {
                seen_mask |= (1u << idx);
            }
        }
        seen_count++;
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_dir_close(&sc->lfs, &dir), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, seen_count, VSF_TEST_STORAGE_DIR_FILES);
    VSF_TEST_ASSERT_EQ_CTX(ctx, seen_mask, (1u << VSF_TEST_STORAGE_DIR_FILES) - 1u);

    for (uint32_t i = 0u; i < VSF_TEST_STORAGE_DIR_FILES; i++) {
        snprintf(path, sizeof(path), "/batch/f%02lu.dat", (unsigned long)i);
        __storage_fill_pattern(wr, sizeof(wr), 0x2000u + i);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_opencfg(&sc->lfs, &file, path, LFS_O_RDONLY, &file_cfg), LFS_ERR_OK);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_read(&sc->lfs, &file, rd, (lfs_size_t)sizeof(rd)),
                               (lfs_ssize_t)sizeof(rd));
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rd, wr, sizeof(wr));
    }

    for (uint32_t i = 0u; i < VSF_TEST_STORAGE_DIR_FILES; i++) {
        snprintf(path, sizeof(path), "/batch/f%02lu.dat", (unsigned long)i);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_remove(&sc->lfs, path), LFS_ERR_OK);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_remove(&sc->lfs, "/batch"), LFS_ERR_OK);

    uint64_t c1 = vsf_test_perf_cycles(&perf);
    uint64_t u1 = vsf_test_uptime_us_ctx(ctx->engine);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_stat(&sc->lfs, "/batch", &info), LFS_ERR_NOENT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);

    uint64_t cycles_total = vsf_test_perf_elapsed_cycles(c0, c1);
    uint64_t us_total = (cpu_hz > 0u) ? vsf_test_perf_cycles_to_us(cycles_total, cpu_hz) : (u1 - u0);

    __storage_emit_u64(ctx, "us_total", us_total);
    __storage_emit_u64(ctx, "cycles_total", cycles_total);
}

static void __vsf_test_storage_perf_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __storage_run_seq_write_read_64k(ctx);
        break;
    case 1u:
        __storage_run_kv_small_update(ctx);
        break;
    case 2u:
        __storage_run_dir_multi_file(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

static void __storage_build_payload(__storage_state_payload_t *out, uint32_t version)
{
    memset(out, 0, sizeof(*out));
    out->magic    = VSF_TEST_STORAGE_PAYLOAD_MAGIC;
    out->version  = version;
    out->seq      = version * 100u + 7u;
    out->data_len = VSF_TEST_STORAGE_PAYLOAD_DATA;
    __storage_fill_pattern(out->data, sizeof(out->data), 0x5000u + version);
    out->crc32    = __storage_crc32(out, offsetof(__storage_state_payload_t, crc32));
}

static int __storage_write_state_file(__storage_lfs_ctx_t *sc, const char *path,
                                      const __storage_state_payload_t *payload)
{
    struct lfs_file_config file_cfg = { .buffer = sc->file_buf };
    lfs_file_t file;
    int err = lfs_file_opencfg(&sc->lfs, &file, path, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &file_cfg);
    if (err < 0) {
        return err;
    }
    lfs_ssize_t wr = lfs_file_write(&sc->lfs, &file, payload, (lfs_size_t)sizeof(*payload));
    if (wr < 0) {
        return (int)wr;
    }
    if ((size_t)wr != sizeof(*payload)) {
        return LFS_ERR_IO;
    }
    return lfs_file_close(&sc->lfs, &file);
}

static int __storage_atomic_update_state(__storage_lfs_ctx_t *sc, const __storage_state_payload_t *payload)
{
    int err = __storage_write_state_file(sc, "state.tmp", payload);
    if (err < 0) {
        return err;
    }
    return lfs_rename(&sc->lfs, "state.tmp", "state.bin");
}

static uint32_t __storage_measure_transition_ops(__storage_lfs_ctx_t *sc, const uint8_t *snapshot,
                                                 const __storage_state_payload_t *next_payload)
{
    memcpy(sc->flash.mem, snapshot, sizeof(sc->flash.mem));
    __storage_ctx_init(sc, false);
    if (lfs_mount(&sc->lfs, &sc->cfg) != LFS_ERR_OK) {
        return 0u;
    }
    sc->flash.mut_ops = 0u;
    uint32_t base_prog = (uint32_t)sc->flash.prog_ops;
    uint32_t base_erase = (uint32_t)sc->flash.erase_ops;
    if (__storage_atomic_update_state(sc, next_payload) != LFS_ERR_OK) {
        return 0u;
    }
    uint32_t total_mut = ((uint32_t)sc->flash.prog_ops - base_prog) +
                         ((uint32_t)sc->flash.erase_ops - base_erase);
    (void)lfs_unmount(&sc->lfs);
    return total_mut;
}

static uint32_t __storage_verify_recovered_state(vsf_test_ctx_t *ctx, __storage_lfs_ctx_t *sc,
                                                 const __storage_state_payload_t *prev_expected,
                                                 const __storage_state_payload_t *next_expected)
{
    struct lfs_info info;
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_stat(&sc->lfs, "state.bin", &info), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, info.type, LFS_TYPE_REG);
    VSF_TEST_ASSERT_EQ_CTX(ctx, info.size, (lfs_size_t)sizeof(__storage_state_payload_t));

    struct lfs_file_config file_cfg = { .buffer = sc->file_buf };
    lfs_file_t file;
    __storage_state_payload_t actual;
    memset(&actual, 0, sizeof(actual));

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_opencfg(&sc->lfs, &file, "state.bin", LFS_O_RDONLY, &file_cfg),
                           LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_read(&sc->lfs, &file, &actual, (lfs_size_t)sizeof(actual)),
                           (lfs_ssize_t)sizeof(actual));
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_file_close(&sc->lfs, &file), LFS_ERR_OK);

    uint32_t calc_crc = __storage_crc32(&actual, offsetof(__storage_state_payload_t, crc32));
    VSF_TEST_ASSERT_EQ_CTX(ctx, actual.magic, VSF_TEST_STORAGE_PAYLOAD_MAGIC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, actual.crc32, calc_crc);

    bool matches_prev = (memcmp(&actual, prev_expected, sizeof(actual)) == 0);
    bool matches_next = (memcmp(&actual, next_expected, sizeof(actual)) == 0);
    VSF_TEST_ASSERT_CTX(ctx, matches_prev || matches_next);

    return actual.version;
}

static void __storage_sweep_transition(vsf_test_ctx_t *ctx, __storage_lfs_ctx_t *sc, const uint8_t *snapshot,
                                       const __storage_state_payload_t *prev_payload,
                                       const __storage_state_payload_t *next_payload,
                                       uint32_t *cuts_tested_out, uint32_t *rec_prev_out, uint32_t *rec_next_out)
{
    uint32_t max_ops = __storage_measure_transition_ops(sc, snapshot, next_payload);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, max_ops, 1u, VSF_TEST_STORAGE_MAX_CUT_SWEEP);

    uint32_t cuts_tested = 0u;
    uint32_t rec_prev = 0u;
    uint32_t rec_next = 0u;

    for (uint32_t cut_op = 1u; cut_op <= max_ops; cut_op++) {
        memcpy(sc->flash.mem, snapshot, sizeof(sc->flash.mem));
        __storage_ctx_init(sc, false);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

        sc->flash.mut_ops       = 0u;
        sc->flash.cut_at_op     = cut_op;
        sc->flash.cut_triggered = false;
        sc->flash.cut_armed     = true;

        int op_err = __storage_atomic_update_state(sc, next_payload);
        sc->flash.cut_armed = false;

        VSF_TEST_ASSERT_CTX(ctx, sc->flash.cut_triggered);
        VSF_TEST_ASSERT_CTX(ctx, op_err < 0);

        /* Simulated power loss resets volatile RAM state without unmount/close */
        __storage_ctx_init(sc, false);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

        uint32_t ver = __storage_verify_recovered_state(ctx, sc, prev_payload, next_payload);
        VSF_TEST_ASSERT_CTX(ctx, (ver == prev_payload->version) || (ver == next_payload->version));
        if (ver == prev_payload->version) {
            rec_prev++;
        } else {
            rec_next++;
        }
        cuts_tested++;

        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);
    }

    *cuts_tested_out += cuts_tested;
    *rec_prev_out += rec_prev;
    *rec_next_out += rec_next;
}

static void __storage_run_powerloss_atomic_rename(vsf_test_ctx_t *ctx)
{
    vsf_test_perf_t perf;
    uint32_t cpu_hz = 0u;
    __storage_init_perf(ctx, &perf, &cpu_hz);
    VSF_UNUSED_PARAM(cpu_hz);

    __storage_lfs_ctx_t *sc = &__s_storage_ctx;
    __storage_ctx_init(sc, true);

    VSF_TEST_ASSERT_EQ_CTX(ctx, sizeof(__storage_state_payload_t), 2048u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_format(&sc->lfs, &sc->cfg), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

    __storage_state_payload_t v1_payload;
    __storage_state_payload_t v2_payload;
    __storage_build_payload(&v1_payload, 1u);
    __storage_build_payload(&v2_payload, 2u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, __storage_write_state_file(sc, "state.bin", &v1_payload), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);
    memcpy(__s_flash_snapshot, sc->flash.mem, sizeof(__s_flash_snapshot));

    uint32_t powercuts_tested = 0u;
    uint32_t recovered_v1 = 0u;
    uint32_t recovered_v2 = 0u;

    uint64_t c0 = vsf_test_perf_cycles(&perf);
    __storage_sweep_transition(ctx, sc, __s_flash_snapshot, &v1_payload, &v2_payload,
                               &powercuts_tested, &recovered_v1, &recovered_v2);
    uint64_t c1 = vsf_test_perf_cycles(&perf);
    VSF_UNUSED_PARAM(c0);
    VSF_UNUSED_PARAM(c1);

    VSF_TEST_ASSERT_CTX(ctx, powercuts_tested > 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, recovered_v1 + recovered_v2, powercuts_tested);

    __storage_emit_u64(ctx, "powercuts_tested", powercuts_tested);
    __storage_emit_u64(ctx, "recovered_v1", recovered_v1);
    __storage_emit_u64(ctx, "recovered_v2", recovered_v2);
}

static void __storage_run_powerloss_multi_commit(vsf_test_ctx_t *ctx)
{
    vsf_test_perf_t perf;
    uint32_t cpu_hz = 0u;
    __storage_init_perf(ctx, &perf, &cpu_hz);
    VSF_UNUSED_PARAM(cpu_hz);

    __storage_lfs_ctx_t *sc = &__s_storage_ctx;
    __storage_ctx_init(sc, true);

    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_format(&sc->lfs, &sc->cfg), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);

    __storage_state_payload_t prev_payload;
    __storage_build_payload(&prev_payload, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __storage_write_state_file(sc, "state.bin", &prev_payload), LFS_ERR_OK);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);
    memcpy(__s_flash_snapshot, sc->flash.mem, sizeof(__s_flash_snapshot));

    uint32_t total_cuts = 0u;
    uint32_t total_prev = 0u;
    uint32_t total_next = 0u;
    uint32_t high_water_ver = 0u;

    for (uint32_t t = 1u; t <= VSF_TEST_STORAGE_MULTI_COMMITS; t++) {
        __storage_state_payload_t next_payload;
        __storage_build_payload(&next_payload, t);

        uint32_t cuts = 0u;
        uint32_t rec_prev = 0u;
        uint32_t rec_next = 0u;
        __storage_sweep_transition(ctx, sc, __s_flash_snapshot, &prev_payload, &next_payload,
                                   &cuts, &rec_prev, &rec_next);
        VSF_TEST_ASSERT_CTX(ctx, cuts > 0u);
        total_cuts += cuts;
        total_prev += rec_prev;
        total_next += rec_next;

        /* Commit the clean transition before advancing to the next version */
        memcpy(sc->flash.mem, __s_flash_snapshot, sizeof(sc->flash.mem));
        __storage_ctx_init(sc, false);
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_mount(&sc->lfs, &sc->cfg), LFS_ERR_OK);
        VSF_TEST_ASSERT_EQ_CTX(ctx, __storage_atomic_update_state(sc, &next_payload), LFS_ERR_OK);
        uint32_t ver = __storage_verify_recovered_state(ctx, sc, &prev_payload, &next_payload);
        VSF_TEST_ASSERT_EQ_CTX(ctx, ver, t);
        VSF_TEST_ASSERT_CTX(ctx, ver > high_water_ver);
        high_water_ver = ver;
        VSF_TEST_ASSERT_EQ_CTX(ctx, lfs_unmount(&sc->lfs), LFS_ERR_OK);

        memcpy(__s_flash_snapshot, sc->flash.mem, sizeof(__s_flash_snapshot));
        prev_payload = next_payload;
    }

    uint64_t c_end = vsf_test_perf_cycles(&perf);
    VSF_UNUSED_PARAM(c_end);

    VSF_TEST_ASSERT_EQ_CTX(ctx, high_water_ver, VSF_TEST_STORAGE_MULTI_COMMITS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, total_prev + total_next, total_cuts);

    __storage_emit_u64(ctx, "powercuts_tested", total_cuts);
    __storage_emit_u64(ctx, "transitions", VSF_TEST_STORAGE_MULTI_COMMITS);
    __storage_emit_u64(ctx, "recovered_prev", total_prev);
    __storage_emit_u64(ctx, "recovered_next", total_next);
}

static void __vsf_test_storage_powerloss_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __storage_run_powerloss_atomic_rename(ctx);
        break;
    case 1u:
        __storage_run_powerloss_multi_commit(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED */
