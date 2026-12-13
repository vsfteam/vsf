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

#if !defined(VSF_TEST_CFG_STANDALONE) || !VSF_TEST_CFG_STANDALONE
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"
#include "vsf_test_rt_obs.h"

#if VSF_USE_TEST == ENABLED

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define __DMA_COH_CASE_COUNT                4u
#define __DMA_COH_TRACE_CAP                 256u

#define __DMA_COH_CACHE_LINE_SIZE           32u
#define __DMA_COH_SRAM_LINES                64u
#define __DMA_COH_SRAM_SIZE                 (__DMA_COH_CACHE_LINE_SIZE * __DMA_COH_SRAM_LINES)
#define __DMA_COH_BLOCK_SIZE                64u
#define __DMA_COH_PAYLOAD_LEN               44u
#define __DMA_COH_BLOCK_MAGIC               0x444D4142u
#define __DMA_COH_NEIGHBOR_INIT             0xDEAD0000u
#define __DMA_COH_XFER_PERIOD_US            125u

#define __DMA_COH_TX_BASE_ADDR              0x0080u
#define __DMA_COH_NEIGHBOR_PRE_ADDR         0x01E0u
#define __DMA_COH_RX_BASE_ADDR              0x0200u
#define __DMA_COH_NEIGHBOR_POST_ADDR        0x0280u
#define __DMA_COH_UNALIGNED_NEIGHBOR_ADDR   0x0400u
#define __DMA_COH_UNALIGNED_RX_BASE_ADDR    0x0408u

#define __DMA_COH_CASE0_HANDOFFS            64u
#define __DMA_COH_CASE1_PRE_STOP_HANDOFFS   17u
#define __DMA_COH_CASE1_POST_RESTART_HANDOFFS 32u
#define __DMA_COH_CASE2_HANDOFFS            32u
#define __DMA_COH_CASE3_SUBPHASE_HANDOFFS   4u

#define __DMA_COH_EVT_START                 1u
#define __DMA_COH_EVT_HALF_DONE             2u
#define __DMA_COH_EVT_STOP_DRAIN            3u
#define __DMA_COH_EVT_RESTART               4u
#define __DMA_COH_EVT_END                   5u

#define __DMA_COH_CTX_MAIN                  0u
#define __DMA_COH_CTX_ISR                   1u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __dma_cache_line_t {
    bool valid;
    bool dirty;
    uint8_t data[__DMA_COH_CACHE_LINE_SIZE];
} __dma_cache_line_t;

typedef struct __dma_mem_sys_t {
    uint8_t sram[__DMA_COH_SRAM_SIZE];
    __dma_cache_line_t dcache[__DMA_COH_SRAM_LINES];
    uint64_t clean_ops;
    uint64_t invalidate_ops;
    uint64_t cache_lines_cleaned;
    uint64_t cache_lines_invalidated;
} __dma_mem_sys_t;

typedef enum __dma_state_t {
    __DMA_STATE_IDLE = 0,
    __DMA_STATE_RUNNING,
    __DMA_STATE_STOPPING,
} __dma_state_t;

typedef void (*__dma_half_cb_t)(void *ctx, uint32_t half_id, uint32_t generation, uint64_t timestamp_us);

typedef struct __dma_cyclic_engine_t {
    __dma_mem_sys_t *mem;
    __dma_state_t state;
    uint32_t tx_base_addr;
    uint32_t rx_base_addr;
    uint32_t half_size;
    uint32_t generation;
    uint32_t active_half;
    uint64_t clock_us;
    uint32_t xfer_period_us;
    bool irq_pending;
    uint32_t irq_half;
    uint32_t irq_gen;
    __dma_half_cb_t cb;
    void *cb_ctx;
    uint32_t post_stop_callback;
} __dma_cyclic_engine_t;

typedef struct __dma_block_t {
    uint32_t magic;
    uint32_t generation;
    uint32_t seq;
    uint32_t half_id;
    uint8_t payload[__DMA_COH_PAYLOAD_LEN];
    uint32_t crc32;
} __dma_block_t;

typedef struct __dma_coh_metrics_t {
    uint32_t blocks_verified;
    uint32_t stale_blocks;
    uint32_t torn_blocks;
    uint32_t duplicate_blocks;
    uint32_t lost_blocks;
    uint32_t neighbor_corruption;
    uint32_t post_stop_callback;
} __dma_coh_metrics_t;

typedef struct __dma_coh_oracle_t {
    uint32_t expected_gen;
    uint32_t expected_seq;
    bool has_last_verified;
    uint32_t last_verified_gen;
    uint32_t last_verified_seq;
    __dma_coh_metrics_t metrics;
} __dma_coh_oracle_t;

typedef struct __dma_coh_obs_t {
    vsf_test_perf_t perf;
    vsf_test_rt_event_t trace_buf[__DMA_COH_TRACE_CAP];
    vsf_test_rt_trace_t trace;
    vsf_test_rt_liveness_t liveness;
} __dma_coh_obs_t;

typedef struct __dma_rx_cb_ctx_t {
    __dma_mem_sys_t *mem;
    __dma_cyclic_engine_t *dma;
    __dma_coh_oracle_t *oracle;
    __dma_coh_obs_t *obs;
    uint32_t rx_base_addr;
    bool do_rx_invalidate;
    bool stopped_fence;
    uint32_t last_irq_seq_seen;
    bool has_irq_seq;
} __dma_rx_cb_ctx_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_dma_cyclic_coherency_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_dma_cyclic_coherency = {
    .name          = "hal.integ.dma_cyclic_coherency",
    .tags          = "integration,hal,dma,cache,coherency",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = __DMA_COH_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_dma_cyclic_coherency_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_dma_cyclic_coherency);

/*============================ IMPLEMENTATION ================================*/

static void __dma_fmt_u64(char *buf, size_t size, uint64_t val)
{
    char tmp[24];
    size_t len = 0u;
    size_t pos = 0u;

    if ((buf == NULL) || (size == 0u)) {
        return;
    }
    do {
        tmp[len++] = (char)('0' + (char)(val % 10ULL));
        val /= 10ULL;
    } while ((val > 0ULL) && (len < sizeof(tmp)));

    while ((len > 0u) && ((pos + 1u) < size)) {
        buf[pos++] = tmp[--len];
    }
    buf[pos] = '\0';
}

static void __dma_emit_u64(vsf_test_ctx_t *ctx, const char *key, uint64_t val)
{
    char buf[24];
    __dma_fmt_u64(buf, sizeof(buf), val);
    VSF_TEST_METRIC_CTX(ctx, key, "%s", buf);
}

static void __dma_emit_metrics(vsf_test_ctx_t *ctx, const __dma_coh_metrics_t *m, const __dma_coh_obs_t *obs,
                               uint64_t host_cycles)
{
    __dma_emit_u64(ctx, "stale_blocks", (uint64_t)m->stale_blocks);
    __dma_emit_u64(ctx, "torn_blocks", (uint64_t)m->torn_blocks);
    __dma_emit_u64(ctx, "duplicate_blocks", (uint64_t)m->duplicate_blocks);
    __dma_emit_u64(ctx, "lost_blocks", (uint64_t)m->lost_blocks);
    __dma_emit_u64(ctx, "neighbor_corruption", (uint64_t)m->neighbor_corruption);
    __dma_emit_u64(ctx, "post_stop_callback", (uint64_t)m->post_stop_callback);
    __dma_emit_u64(ctx, "trace_events", (uint64_t)obs->trace.count);
    __dma_emit_u64(ctx, "trace_valid", vsf_test_rt_trace_valid(&obs->trace) ? 1ULL : 0ULL);
    __dma_emit_u64(ctx, "host_cycles", host_cycles);
}

static uint32_t __dma_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (uint32_t b = 0u; b < 8u; b++) {
            uint32_t mask = (crc & 1u) ? 0xEDB88320u : 0u;
            crc = (crc >> 1u) ^ mask;
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void __dma_put_le32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val & 0xFFu);
    dst[1] = (uint8_t)((val >> 8u) & 0xFFu);
    dst[2] = (uint8_t)((val >> 16u) & 0xFFu);
    dst[3] = (uint8_t)((val >> 24u) & 0xFFu);
}

static uint32_t __dma_get_le32(const uint8_t *src)
{
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8u) |
           ((uint32_t)src[2] << 16u) |
           ((uint32_t)src[3] << 24u);
}

static uint8_t __dma_expected_payload_byte(uint32_t generation, uint32_t seq, uint32_t half_id, size_t idx)
{
    return (uint8_t)(((generation * 31u) + (seq * 17u) + (half_id * 7u) + (uint32_t)idx) ^ 0xA5u);
}

static void __dma_encode_block(uint8_t raw[__DMA_COH_BLOCK_SIZE], uint32_t generation, uint32_t seq, uint32_t half_id)
{
    __dma_put_le32(&raw[0], __DMA_COH_BLOCK_MAGIC);
    __dma_put_le32(&raw[4], generation);
    __dma_put_le32(&raw[8], seq);
    __dma_put_le32(&raw[12], half_id);
    for (size_t i = 0u; i < __DMA_COH_PAYLOAD_LEN; i++) {
        raw[16u + i] = __dma_expected_payload_byte(generation, seq, half_id, i);
    }
    uint32_t crc = __dma_crc32(raw, 16u + __DMA_COH_PAYLOAD_LEN);
    __dma_put_le32(&raw[60], crc);
}

static void __dma_decode_block(const uint8_t raw[__DMA_COH_BLOCK_SIZE], __dma_block_t *blk)
{
    blk->magic = __dma_get_le32(&raw[0]);
    blk->generation = __dma_get_le32(&raw[4]);
    blk->seq = __dma_get_le32(&raw[8]);
    blk->half_id = __dma_get_le32(&raw[12]);
    memcpy(blk->payload, &raw[16], __DMA_COH_PAYLOAD_LEN);
    blk->crc32 = __dma_get_le32(&raw[60]);
}

static bool __dma_block_integrity_ok(const uint8_t raw[__DMA_COH_BLOCK_SIZE], const __dma_block_t *blk)
{
    if (blk->magic != __DMA_COH_BLOCK_MAGIC) {
        return false;
    }
    uint32_t calc_crc = __dma_crc32(raw, 16u + __DMA_COH_PAYLOAD_LEN);
    if (calc_crc != blk->crc32) {
        return false;
    }
    for (size_t i = 0u; i < __DMA_COH_PAYLOAD_LEN; i++) {
        if (blk->payload[i] != __dma_expected_payload_byte(blk->generation, blk->seq, blk->half_id, i)) {
            return false;
        }
    }
    return true;
}

static void __mem_sys_init(__dma_mem_sys_t *sys)
{
    memset(sys, 0, sizeof(*sys));
}

static void __mem_line_fill(__dma_mem_sys_t *sys, uint32_t line_idx)
{
    if ((line_idx < __DMA_COH_SRAM_LINES) && !sys->dcache[line_idx].valid) {
        memcpy(sys->dcache[line_idx].data, &sys->sram[line_idx * __DMA_COH_CACHE_LINE_SIZE],
               __DMA_COH_CACHE_LINE_SIZE);
        sys->dcache[line_idx].valid = true;
        sys->dcache[line_idx].dirty = false;
    }
}

static void __mem_cpu_write(__dma_mem_sys_t *sys, uint32_t addr, const void *src, uint32_t len)
{
    if ((addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    const uint8_t *bytes = (const uint8_t *)src;
    for (uint32_t i = 0u; i < len; i++) {
        uint32_t pos = addr + i;
        uint32_t line_idx = pos / __DMA_COH_CACHE_LINE_SIZE;
        uint32_t off = pos % __DMA_COH_CACHE_LINE_SIZE;
        __mem_line_fill(sys, line_idx);
        sys->dcache[line_idx].data[off] = bytes[i];
        sys->dcache[line_idx].dirty = true;
    }
}

static void __mem_cpu_read(__dma_mem_sys_t *sys, uint32_t addr, void *dst, uint32_t len)
{
    if ((addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    uint8_t *bytes = (uint8_t *)dst;
    for (uint32_t i = 0u; i < len; i++) {
        uint32_t pos = addr + i;
        uint32_t line_idx = pos / __DMA_COH_CACHE_LINE_SIZE;
        uint32_t off = pos % __DMA_COH_CACHE_LINE_SIZE;
        __mem_line_fill(sys, line_idx);
        bytes[i] = sys->dcache[line_idx].data[off];
    }
}

static void __mem_cpu_write_u32(__dma_mem_sys_t *sys, uint32_t addr, uint32_t val)
{
    uint8_t buf[4];
    __dma_put_le32(buf, val);
    __mem_cpu_write(sys, addr, buf, 4u);
}

static uint32_t __mem_cpu_read_u32(__dma_mem_sys_t *sys, uint32_t addr)
{
    uint8_t buf[4] = {0u, 0u, 0u, 0u};
    __mem_cpu_read(sys, addr, buf, 4u);
    return __dma_get_le32(buf);
}

static void __mem_cpu_speculative_preread(__dma_mem_sys_t *sys, uint32_t addr, uint32_t len)
{
    if ((len == 0u) || (addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    uint32_t start_line = addr / __DMA_COH_CACHE_LINE_SIZE;
    uint32_t end_line = (addr + len - 1u) / __DMA_COH_CACHE_LINE_SIZE;
    for (uint32_t line = start_line; line <= end_line; line++) {
        __mem_line_fill(sys, line);
    }
}

static void __mem_dcache_clean(__dma_mem_sys_t *sys, uint32_t addr, uint32_t len)
{
    if ((len == 0u) || (addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    uint32_t start_line = addr / __DMA_COH_CACHE_LINE_SIZE;
    uint32_t end_line = (addr + len - 1u) / __DMA_COH_CACHE_LINE_SIZE;
    sys->clean_ops++;
    for (uint32_t line = start_line; line <= end_line; line++) {
        if (sys->dcache[line].valid && sys->dcache[line].dirty) {
            memcpy(&sys->sram[line * __DMA_COH_CACHE_LINE_SIZE], sys->dcache[line].data,
                   __DMA_COH_CACHE_LINE_SIZE);
            sys->dcache[line].dirty = false;
            sys->cache_lines_cleaned++;
        }
    }
}

static void __mem_dcache_invalidate(__dma_mem_sys_t *sys, uint32_t addr, uint32_t len)
{
    if ((len == 0u) || (addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    uint32_t start_line = addr / __DMA_COH_CACHE_LINE_SIZE;
    uint32_t end_line = (addr + len - 1u) / __DMA_COH_CACHE_LINE_SIZE;
    sys->invalidate_ops++;
    for (uint32_t line = start_line; line <= end_line; line++) {
        /* Cache invalidate drops dirty bits across the entire 32-byte line without write-back */
        sys->dcache[line].valid = false;
        sys->dcache[line].dirty = false;
        sys->cache_lines_invalidated++;
    }
}

static void __mem_dma_write_sram(__dma_mem_sys_t *sys, uint32_t addr, const void *src, uint32_t len)
{
    if ((addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    memcpy(&sys->sram[addr], src, len);
}

static void __mem_dma_read_sram(const __dma_mem_sys_t *sys, uint32_t addr, void *dst, uint32_t len)
{
    if ((addr >= __DMA_COH_SRAM_SIZE) || (len > (__DMA_COH_SRAM_SIZE - addr))) {
        return;
    }
    memcpy(dst, &sys->sram[addr], len);
}

static void __dma_engine_init(__dma_cyclic_engine_t *eng, __dma_mem_sys_t *mem)
{
    memset(eng, 0, sizeof(*eng));
    eng->mem = mem;
    eng->state = __DMA_STATE_IDLE;
    eng->xfer_period_us = __DMA_COH_XFER_PERIOD_US;
}

static void __dma_cyclic_start(__dma_cyclic_engine_t *eng, uint32_t tx_base, uint32_t rx_base, uint32_t half_size,
                               uint32_t generation, __dma_half_cb_t cb, void *cb_ctx)
{
    eng->tx_base_addr = tx_base;
    eng->rx_base_addr = rx_base;
    eng->half_size = half_size;
    eng->generation = generation;
    eng->active_half = 0u;
    eng->irq_pending = false;
    eng->irq_half = 0u;
    eng->irq_gen = generation;
    eng->cb = cb;
    eng->cb_ctx = cb_ctx;
    eng->state = __DMA_STATE_RUNNING;
}

static void __dma_cyclic_step_tx_to_rx(__dma_cyclic_engine_t *eng)
{
    if (eng->state != __DMA_STATE_RUNNING) {
        return;
    }
    uint8_t fifo[__DMA_COH_BLOCK_SIZE];
    uint32_t half = eng->active_half;
    uint32_t tx_addr = eng->tx_base_addr + (half * eng->half_size);
    uint32_t rx_addr = eng->rx_base_addr + (half * eng->half_size);

    /* Non-coherent DMA accesses backing SRAM directly, bypassing D-Cache */
    __mem_dma_read_sram(eng->mem, tx_addr, fifo, eng->half_size);
    __mem_dma_write_sram(eng->mem, rx_addr, fifo, eng->half_size);

    eng->clock_us += (uint64_t)eng->xfer_period_us;
    eng->irq_pending = true;
    eng->irq_half = half;
    eng->irq_gen = eng->generation;
    eng->active_half ^= 1u;
}

static void __dma_cyclic_step_rx_inject(__dma_cyclic_engine_t *eng, const uint8_t *block_bytes)
{
    if (eng->state != __DMA_STATE_RUNNING) {
        return;
    }
    uint32_t half = eng->active_half;
    uint32_t rx_addr = eng->rx_base_addr + (half * eng->half_size);

    __mem_dma_write_sram(eng->mem, rx_addr, block_bytes, eng->half_size);

    eng->clock_us += (uint64_t)eng->xfer_period_us;
    eng->irq_pending = true;
    eng->irq_half = half;
    eng->irq_gen = eng->generation;
    eng->active_half ^= 1u;
}

static void __dma_cyclic_dispatch_irq(__dma_cyclic_engine_t *eng)
{
    if (!eng->irq_pending) {
        return;
    }
    eng->irq_pending = false;
    if (eng->state == __DMA_STATE_IDLE) {
        eng->post_stop_callback++;
        return;
    }
    if (eng->cb != NULL) {
        eng->cb(eng->cb_ctx, eng->irq_half, eng->irq_gen, eng->clock_us);
    }
}

static void __dma_cyclic_stop(__dma_cyclic_engine_t *eng, vsf_test_rt_liveness_t *lv, vsf_test_rt_trace_t *tr)
{
    if (eng->state == __DMA_STATE_IDLE) {
        return;
    }
    eng->state = __DMA_STATE_STOPPING;
    if (eng->irq_pending) {
        __dma_cyclic_dispatch_irq(eng);
    }
    if (lv != NULL) {
        while (lv->inflight > 0u) {
            vsf_test_rt_liveness_cancel(lv, eng->clock_us);
        }
    }
    if (tr != NULL) {
        vsf_test_rt_trace_push(tr, eng->clock_us, eng->generation, __DMA_COH_EVT_STOP_DRAIN,
                               __DMA_COH_CTX_MAIN, 0u);
    }
    eng->irq_pending = false;
    eng->cb = NULL;
    eng->cb_ctx = NULL;
    eng->state = __DMA_STATE_IDLE;
}

static void __oracle_init(__dma_coh_oracle_t *oracle, uint32_t expected_gen)
{
    memset(oracle, 0, sizeof(*oracle));
    oracle->expected_gen = expected_gen;
    oracle->expected_seq = 0u;
}

static void __oracle_set_generation(__dma_coh_oracle_t *oracle, uint32_t new_gen)
{
    oracle->expected_gen = new_gen;
    oracle->expected_seq = 0u;
    oracle->has_last_verified = false;
    oracle->last_verified_gen = 0u;
    oracle->last_verified_seq = 0u;
}

static bool __oracle_verify_block(__dma_coh_oracle_t *oracle, uint32_t expected_half,
                                  const uint8_t raw[__DMA_COH_BLOCK_SIZE])
{
    __dma_block_t blk;
    __dma_decode_block(raw, &blk);

    if (!__dma_block_integrity_ok(raw, &blk)) {
        oracle->metrics.torn_blocks++;
        return false;
    }
    if (blk.generation != oracle->expected_gen) {
        oracle->metrics.stale_blocks++;
        return false;
    }
    if (oracle->has_last_verified &&
        (blk.generation == oracle->last_verified_gen) &&
        (blk.seq == oracle->last_verified_seq)) {
        oracle->metrics.duplicate_blocks++;
        return false;
    }
    if (blk.seq < oracle->expected_seq) {
        oracle->metrics.stale_blocks++;
        return false;
    }
    if (blk.seq > oracle->expected_seq) {
        oracle->metrics.lost_blocks += (blk.seq - oracle->expected_seq);
        return false;
    }
    if (blk.half_id != expected_half) {
        oracle->metrics.torn_blocks++;
        return false;
    }

    oracle->has_last_verified = true;
    oracle->last_verified_gen = blk.generation;
    oracle->last_verified_seq = blk.seq;
    oracle->expected_seq++;
    oracle->metrics.blocks_verified++;
    return true;
}

static void __dma_rx_half_callback(void *ctx, uint32_t half_id, uint32_t generation, uint64_t timestamp_us)
{
    __dma_rx_cb_ctx_t *cb = (__dma_rx_cb_ctx_t *)ctx;
    if (cb->stopped_fence) {
        cb->oracle->metrics.post_stop_callback++;
        return;
    }
    if (generation != cb->oracle->expected_gen) {
        cb->oracle->metrics.stale_blocks++;
    }

    uint32_t rx_addr = cb->rx_base_addr + (half_id * __DMA_COH_BLOCK_SIZE);
    if (cb->do_rx_invalidate) {
        __mem_dcache_invalidate(cb->mem, rx_addr, __DMA_COH_BLOCK_SIZE);
    }

    uint8_t rx_buf[__DMA_COH_BLOCK_SIZE];
    __mem_cpu_read(cb->mem, rx_addr, rx_buf, __DMA_COH_BLOCK_SIZE);
    (void)__oracle_verify_block(cb->oracle, half_id, rx_buf);

    vsf_test_rt_liveness_complete(&cb->obs->liveness, timestamp_us);
    if (((cb->oracle->expected_seq % 4u) == 0u) || (cb->oracle->expected_seq <= 2u)) {
        vsf_test_rt_trace_push(&cb->obs->trace, timestamp_us, cb->oracle->expected_seq, __DMA_COH_EVT_HALF_DONE,
                               __DMA_COH_CTX_ISR, (uint8_t)half_id);
    }
}

static void __preseed_half_buffers(__dma_mem_sys_t *mem, uint32_t base_addr, uint32_t seed_gen, uint32_t base_seq)
{
    uint8_t raw[__DMA_COH_BLOCK_SIZE];
    for (uint32_t h = 0u; h < 2u; h++) {
        __dma_encode_block(raw, seed_gen, base_seq + h, h);
        uint32_t addr = base_addr + (h * __DMA_COH_BLOCK_SIZE);
        __mem_cpu_write(mem, addr, raw, __DMA_COH_BLOCK_SIZE);
        __mem_dcache_clean(mem, addr, __DMA_COH_BLOCK_SIZE);
        __mem_dcache_invalidate(mem, addr, __DMA_COH_BLOCK_SIZE);
    }
}

static void __run_case_0_tx_rx_cache_clean(vsf_test_ctx_t *ctx, __dma_coh_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "cyclic_tx_rx_cache_clean", "handoffs=%u", (unsigned)__DMA_COH_CASE0_HANDOFFS);

    __dma_mem_sys_t mem;
    __dma_cyclic_engine_t dma;
    __dma_coh_oracle_t oracle;
    __dma_rx_cb_ctx_t cb_ctx;

    __mem_sys_init(&mem);
    __dma_engine_init(&dma, &mem);
    __oracle_init(&oracle, 1u);

    __preseed_half_buffers(&mem, __DMA_COH_TX_BASE_ADDR, 0u, 100u);
    __preseed_half_buffers(&mem, __DMA_COH_RX_BASE_ADDR, 0u, 100u);

    cb_ctx.mem = &mem;
    cb_ctx.dma = &dma;
    cb_ctx.oracle = &oracle;
    cb_ctx.obs = obs;
    cb_ctx.rx_base_addr = __DMA_COH_RX_BASE_ADDR;
    cb_ctx.do_rx_invalidate = true;
    cb_ctx.stopped_fence = false;
    cb_ctx.last_irq_seq_seen = 0u;
    cb_ctx.has_irq_seq = false;

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, dma.clock_us);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, 0u, __DMA_COH_EVT_START, __DMA_COH_CTX_MAIN, 0u);

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 1u,
                       __dma_rx_half_callback, &cb_ctx);

    for (uint32_t seq = 0u; seq < __DMA_COH_CASE0_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t tx_addr = __DMA_COH_TX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);
        uint32_t rx_addr = __DMA_COH_RX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);

        uint8_t tx_blk[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(tx_blk, 1u, seq, half);
        __mem_cpu_write(&mem, tx_addr, tx_blk, __DMA_COH_BLOCK_SIZE);
        __mem_dcache_clean(&mem, tx_addr, __DMA_COH_BLOCK_SIZE);

        /* Model speculative/prior CPU read populating RX cache line before DMA write */
        __mem_cpu_speculative_preread(&mem, rx_addr, __DMA_COH_BLOCK_SIZE);

        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_tx_to_rx(&dma);
        __dma_cyclic_dispatch_irq(&dma);
    }

    __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
    oracle.metrics.post_stop_callback += dma.post_stop_callback;

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, oracle.metrics.blocks_verified, __DMA_COH_EVT_END,
                           __DMA_COH_CTX_MAIN, 0u);

    __dma_emit_metrics(ctx, &oracle.metrics, obs, vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));
    __dma_emit_u64(ctx, "blocks_verified", (uint64_t)oracle.metrics.blocks_verified);
    __dma_emit_u64(ctx, "clean_ops", mem.clean_ops);
    __dma_emit_u64(ctx, "invalidate_ops", mem.invalidate_ops);

    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.stale_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.torn_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.duplicate_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.lost_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.neighbor_corruption, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.post_stop_callback, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.blocks_verified, __DMA_COH_CASE0_HANDOFFS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, obs->liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_1_stop_restart_ownership(vsf_test_ctx_t *ctx, __dma_coh_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "cyclic_stop_restart_ownership", "pre=%u", (unsigned)__DMA_COH_CASE1_PRE_STOP_HANDOFFS);

    __dma_mem_sys_t mem;
    __dma_cyclic_engine_t dma;
    __dma_coh_oracle_t oracle;
    __dma_rx_cb_ctx_t cb_ctx;

    __mem_sys_init(&mem);
    __dma_engine_init(&dma, &mem);
    __oracle_init(&oracle, 1u);

    __preseed_half_buffers(&mem, __DMA_COH_TX_BASE_ADDR, 0u, 200u);
    __preseed_half_buffers(&mem, __DMA_COH_RX_BASE_ADDR, 0u, 200u);

    cb_ctx.mem = &mem;
    cb_ctx.dma = &dma;
    cb_ctx.oracle = &oracle;
    cb_ctx.obs = obs;
    cb_ctx.rx_base_addr = __DMA_COH_RX_BASE_ADDR;
    cb_ctx.do_rx_invalidate = true;
    cb_ctx.stopped_fence = false;
    cb_ctx.last_irq_seq_seen = 0u;
    cb_ctx.has_irq_seq = false;

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, dma.clock_us);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, 0u, __DMA_COH_EVT_START, __DMA_COH_CTX_MAIN, 0u);

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 1u,
                       __dma_rx_half_callback, &cb_ctx);

    for (uint32_t seq = 0u; seq < __DMA_COH_CASE1_PRE_STOP_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t tx_addr = __DMA_COH_TX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);
        uint32_t rx_addr = __DMA_COH_RX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);

        uint8_t tx_blk[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(tx_blk, 1u, seq, half);
        __mem_cpu_write(&mem, tx_addr, tx_blk, __DMA_COH_BLOCK_SIZE);
        __mem_dcache_clean(&mem, tx_addr, __DMA_COH_BLOCK_SIZE);
        __mem_cpu_speculative_preread(&mem, rx_addr, __DMA_COH_BLOCK_SIZE);

        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_tx_to_rx(&dma);

        if (seq < (__DMA_COH_CASE1_PRE_STOP_HANDOFFS - 1u)) {
            __dma_cyclic_dispatch_irq(&dma);
        } else {
            /* Half A boundary reached with IRQ pending and next cyclic Half B slot armed:
             * stop must drain the in-flight IRQ before returning and fence post-stop callbacks. */
            vsf_test_rt_liveness_accept(&obs->liveness);
            __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
            cb_ctx.stopped_fence = true;
            __dma_cyclic_dispatch_irq(&dma);
        }
    }

    uint32_t pre_stop_verified = oracle.metrics.blocks_verified;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pre_stop_verified, __DMA_COH_CASE1_PRE_STOP_HANDOFFS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, obs->liveness.inflight, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dma.post_stop_callback, 0u);

    /* Immediately restart with a new generation seed (gen = 2) */
    __mem_dcache_invalidate(&mem, __DMA_COH_RX_BASE_ADDR, 2u * __DMA_COH_BLOCK_SIZE);
    __oracle_set_generation(&oracle, 2u);
    cb_ctx.stopped_fence = false;
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, 2u, __DMA_COH_EVT_RESTART, __DMA_COH_CTX_MAIN, 0u);

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 2u,
                       __dma_rx_half_callback, &cb_ctx);

    for (uint32_t seq = 0u; seq < __DMA_COH_CASE1_POST_RESTART_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t tx_addr = __DMA_COH_TX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);
        uint32_t rx_addr = __DMA_COH_RX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);

        uint8_t tx_blk[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(tx_blk, 2u, seq, half);
        __mem_cpu_write(&mem, tx_addr, tx_blk, __DMA_COH_BLOCK_SIZE);
        __mem_dcache_clean(&mem, tx_addr, __DMA_COH_BLOCK_SIZE);
        __mem_cpu_speculative_preread(&mem, rx_addr, __DMA_COH_BLOCK_SIZE);

        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_tx_to_rx(&dma);
        __dma_cyclic_dispatch_irq(&dma);
    }

    __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
    cb_ctx.stopped_fence = true;
    __dma_cyclic_dispatch_irq(&dma);
    oracle.metrics.post_stop_callback += dma.post_stop_callback;

    uint32_t post_restart_verified = oracle.metrics.blocks_verified - pre_stop_verified;
    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, oracle.metrics.blocks_verified, __DMA_COH_EVT_END,
                           __DMA_COH_CTX_MAIN, 0u);

    __dma_emit_metrics(ctx, &oracle.metrics, obs, vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));
    __dma_emit_u64(ctx, "pre_stop_verified", (uint64_t)pre_stop_verified);
    __dma_emit_u64(ctx, "post_restart_verified", (uint64_t)post_restart_verified);

    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.post_stop_callback, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.stale_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.duplicate_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.torn_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.lost_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.neighbor_corruption, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, post_restart_verified, __DMA_COH_CASE1_POST_RESTART_HANDOFFS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, obs->liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_2_neighbor_cacheline_isolation(vsf_test_ctx_t *ctx, __dma_coh_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "neighbor_cacheline_isolation", "handoffs=%u", (unsigned)__DMA_COH_CASE2_HANDOFFS);

    __dma_mem_sys_t mem;
    __dma_cyclic_engine_t dma;
    __dma_coh_oracle_t oracle;
    __dma_rx_cb_ctx_t cb_ctx;

    __mem_sys_init(&mem);
    __dma_engine_init(&dma, &mem);
    __oracle_init(&oracle, 1u);

    /* Pre-seed SRAM behind neighbor words with sentinel value; CPU dirty writes will live only in D-Cache */
    __dma_put_le32(&mem.sram[__DMA_COH_NEIGHBOR_PRE_ADDR], __DMA_COH_NEIGHBOR_INIT);
    __dma_put_le32(&mem.sram[__DMA_COH_NEIGHBOR_POST_ADDR], __DMA_COH_NEIGHBOR_INIT);
    __preseed_half_buffers(&mem, __DMA_COH_RX_BASE_ADDR, 0u, 300u);

    cb_ctx.mem = &mem;
    cb_ctx.dma = &dma;
    cb_ctx.oracle = &oracle;
    cb_ctx.obs = obs;
    cb_ctx.rx_base_addr = __DMA_COH_RX_BASE_ADDR;
    cb_ctx.do_rx_invalidate = true;
    cb_ctx.stopped_fence = false;
    cb_ctx.last_irq_seq_seen = 0u;
    cb_ctx.has_irq_seq = false;

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, dma.clock_us);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, 0u, __DMA_COH_EVT_START, __DMA_COH_CTX_MAIN, 0u);

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 1u,
                       __dma_rx_half_callback, &cb_ctx);

    for (uint32_t seq = 0u; seq < __DMA_COH_CASE2_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t rx_addr = __DMA_COH_RX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);
        uint32_t expect_pre = 0xCAFE1000u + seq;
        uint32_t expect_post = 0xBEEF2000u + seq;

        /* Keep both adjacent neighbor cache lines dirty in D-Cache (no clean before RX invalidate) */
        __mem_cpu_write_u32(&mem, __DMA_COH_NEIGHBOR_PRE_ADDR, expect_pre);
        __mem_cpu_write_u32(&mem, __DMA_COH_NEIGHBOR_POST_ADDR, expect_post);
        __mem_cpu_speculative_preread(&mem, rx_addr, __DMA_COH_BLOCK_SIZE);

        uint8_t rx_pkt[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(rx_pkt, 1u, seq, half);

        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_rx_inject(&dma, rx_pkt);
        __dma_cyclic_dispatch_irq(&dma);

        uint32_t got_pre = __mem_cpu_read_u32(&mem, __DMA_COH_NEIGHBOR_PRE_ADDR);
        uint32_t got_post = __mem_cpu_read_u32(&mem, __DMA_COH_NEIGHBOR_POST_ADDR);
        if ((got_pre != expect_pre) || (got_post != expect_post)) {
            oracle.metrics.neighbor_corruption++;
        }
    }

    __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
    oracle.metrics.post_stop_callback += dma.post_stop_callback;

    /* Flush dirty neighbor lines to SRAM and verify final backing SRAM contents as well */
    __mem_dcache_clean(&mem, __DMA_COH_NEIGHBOR_PRE_ADDR, 4u);
    __mem_dcache_clean(&mem, __DMA_COH_NEIGHBOR_POST_ADDR, 4u);
    if ((__dma_get_le32(&mem.sram[__DMA_COH_NEIGHBOR_PRE_ADDR]) != (0xCAFE1000u + __DMA_COH_CASE2_HANDOFFS - 1u)) ||
        (__dma_get_le32(&mem.sram[__DMA_COH_NEIGHBOR_POST_ADDR]) != (0xBEEF2000u + __DMA_COH_CASE2_HANDOFFS - 1u))) {
        oracle.metrics.neighbor_corruption++;
    }

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, oracle.metrics.blocks_verified, __DMA_COH_EVT_END,
                           __DMA_COH_CTX_MAIN, 0u);

    __dma_emit_metrics(ctx, &oracle.metrics, obs, vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));
    __dma_emit_u64(ctx, "blocks_verified", (uint64_t)oracle.metrics.blocks_verified);

    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.neighbor_corruption, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.stale_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.torn_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.duplicate_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.lost_blocks, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.post_stop_callback, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, oracle.metrics.blocks_verified, __DMA_COH_CASE2_HANDOFFS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, obs->liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __run_case_3_neg_control(vsf_test_ctx_t *ctx, __dma_coh_obs_t *obs)
{
    VSF_TEST_STEP_CTX(ctx, "neg_control_missing_cache_ops_and_unaligned_neighbor", "subphases=%u", 3u);

    __dma_mem_sys_t mem;
    __dma_cyclic_engine_t dma;
    __dma_coh_oracle_t oracle;
    __dma_rx_cb_ctx_t cb_ctx;
    __dma_coh_metrics_t total_metrics;
    memset(&total_metrics, 0, sizeof(total_metrics));

    uint64_t perf_t0 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_liveness_init(&obs->liveness, 0ULL);
    vsf_test_rt_trace_push(&obs->trace, 0ULL, 0u, __DMA_COH_EVT_START, __DMA_COH_CTX_MAIN, 0u);

    /* (a) Negative control: omit dcache_clean on TX -> DMA reads stale SRAM blocks */
    __mem_sys_init(&mem);
    __dma_engine_init(&dma, &mem);
    __oracle_init(&oracle, 2u);
    __preseed_half_buffers(&mem, __DMA_COH_TX_BASE_ADDR, 1u, 0u);
    __preseed_half_buffers(&mem, __DMA_COH_RX_BASE_ADDR, 1u, 0u);

    cb_ctx.mem = &mem;
    cb_ctx.dma = &dma;
    cb_ctx.oracle = &oracle;
    cb_ctx.obs = obs;
    cb_ctx.rx_base_addr = __DMA_COH_RX_BASE_ADDR;
    cb_ctx.do_rx_invalidate = true;
    cb_ctx.stopped_fence = false;
    cb_ctx.last_irq_seq_seen = 0u;
    cb_ctx.has_irq_seq = false;

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 2u,
                       __dma_rx_half_callback, &cb_ctx);
    for (uint32_t seq = 0u; seq < __DMA_COH_CASE3_SUBPHASE_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t tx_addr = __DMA_COH_TX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);
        uint8_t tx_blk[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(tx_blk, 2u, seq, half);
        __mem_cpu_write(&mem, tx_addr, tx_blk, __DMA_COH_BLOCK_SIZE);
        /* Fault injection: intentionally omit __mem_dcache_clean(&mem, tx_addr, __DMA_COH_BLOCK_SIZE) */
        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_tx_to_rx(&dma);
        __dma_cyclic_dispatch_irq(&dma);
    }
    __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
    uint32_t tx_missing_clean_stale = oracle.metrics.stale_blocks;
    total_metrics.stale_blocks += oracle.metrics.stale_blocks;
    total_metrics.torn_blocks += oracle.metrics.torn_blocks;
    total_metrics.duplicate_blocks += oracle.metrics.duplicate_blocks;
    total_metrics.lost_blocks += oracle.metrics.lost_blocks;
    total_metrics.post_stop_callback += dma.post_stop_callback;

    /* (b) Negative control: omit dcache_invalidate on RX after CPU pre-read -> CPU reads stale D-Cache */
    __mem_sys_init(&mem);
    __dma_engine_init(&dma, &mem);
    __oracle_init(&oracle, 2u);
    __preseed_half_buffers(&mem, __DMA_COH_RX_BASE_ADDR, 1u, 0u);

    cb_ctx.mem = &mem;
    cb_ctx.dma = &dma;
    cb_ctx.oracle = &oracle;
    cb_ctx.obs = obs;
    cb_ctx.rx_base_addr = __DMA_COH_RX_BASE_ADDR;
    cb_ctx.do_rx_invalidate = false; /* Fault injection: omit dcache_invalidate on RX */
    cb_ctx.stopped_fence = false;

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 2u,
                       __dma_rx_half_callback, &cb_ctx);
    for (uint32_t seq = 0u; seq < __DMA_COH_CASE3_SUBPHASE_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t rx_addr = __DMA_COH_RX_BASE_ADDR + (half * __DMA_COH_BLOCK_SIZE);
        __mem_cpu_speculative_preread(&mem, rx_addr, __DMA_COH_BLOCK_SIZE);

        uint8_t rx_pkt[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(rx_pkt, 2u, seq, half);
        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_rx_inject(&dma, rx_pkt);
        __dma_cyclic_dispatch_irq(&dma);
    }
    __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
    uint32_t rx_missing_inv_stale = oracle.metrics.stale_blocks;
    total_metrics.stale_blocks += oracle.metrics.stale_blocks;
    total_metrics.torn_blocks += oracle.metrics.torn_blocks;
    total_metrics.duplicate_blocks += oracle.metrics.duplicate_blocks;
    total_metrics.lost_blocks += oracle.metrics.lost_blocks;
    total_metrics.post_stop_callback += dma.post_stop_callback;

    /* (c) Negative control: place dirty neighbor inside the SAME 32-byte cache line as RX buffer */
    __mem_sys_init(&mem);
    __dma_engine_init(&dma, &mem);
    __oracle_init(&oracle, 1u);
    __dma_put_le32(&mem.sram[__DMA_COH_UNALIGNED_NEIGHBOR_ADDR], __DMA_COH_NEIGHBOR_INIT);

    cb_ctx.mem = &mem;
    cb_ctx.dma = &dma;
    cb_ctx.oracle = &oracle;
    cb_ctx.obs = obs;
    cb_ctx.rx_base_addr = __DMA_COH_UNALIGNED_RX_BASE_ADDR;
    cb_ctx.do_rx_invalidate = true;
    cb_ctx.stopped_fence = false;

    __dma_cyclic_start(&dma, __DMA_COH_TX_BASE_ADDR, __DMA_COH_UNALIGNED_RX_BASE_ADDR, __DMA_COH_BLOCK_SIZE, 1u,
                       __dma_rx_half_callback, &cb_ctx);
    for (uint32_t seq = 0u; seq < __DMA_COH_CASE3_SUBPHASE_HANDOFFS; seq++) {
        uint32_t half = seq & 1u;
        uint32_t expect_neighbor = 0xCAFE0001u + seq;
        /* Dirty neighbor shares cache line 32 [0x0400..0x041F] with unaligned RX Half A [0x0408..0x0447] */
        __mem_cpu_write_u32(&mem, __DMA_COH_UNALIGNED_NEIGHBOR_ADDR, expect_neighbor);

        uint8_t rx_pkt[__DMA_COH_BLOCK_SIZE];
        __dma_encode_block(rx_pkt, 1u, seq, half);
        vsf_test_rt_liveness_accept(&obs->liveness);
        __dma_cyclic_step_rx_inject(&dma, rx_pkt);
        __dma_cyclic_dispatch_irq(&dma);

        uint32_t got_neighbor = __mem_cpu_read_u32(&mem, __DMA_COH_UNALIGNED_NEIGHBOR_ADDR);
        if (got_neighbor != expect_neighbor) {
            oracle.metrics.neighbor_corruption++;
        }
    }
    __dma_cyclic_stop(&dma, &obs->liveness, &obs->trace);
    uint32_t unaligned_neighbor_corrupt = oracle.metrics.neighbor_corruption;
    total_metrics.neighbor_corruption += oracle.metrics.neighbor_corruption;
    total_metrics.post_stop_callback += dma.post_stop_callback;

    uint64_t perf_t1 = vsf_test_perf_cycles(&obs->perf);
    vsf_test_rt_trace_push(&obs->trace, dma.clock_us, total_metrics.stale_blocks, __DMA_COH_EVT_END,
                           __DMA_COH_CTX_MAIN, 0u);

    uint32_t neg_ctrl_stale = tx_missing_clean_stale + rx_missing_inv_stale;
    uint32_t neg_ctrl_caught =
        ((tx_missing_clean_stale > 0u) && (rx_missing_inv_stale > 0u) && (unaligned_neighbor_corrupt > 0u)) ? 1u : 0u;

    __dma_emit_metrics(ctx, &total_metrics, obs, vsf_test_perf_elapsed_cycles(perf_t0, perf_t1));
    __dma_emit_u64(ctx, "neg_ctrl_tx_stale", (uint64_t)tx_missing_clean_stale);
    __dma_emit_u64(ctx, "neg_ctrl_rx_stale", (uint64_t)rx_missing_inv_stale);
    __dma_emit_u64(ctx, "neg_ctrl_stale", (uint64_t)neg_ctrl_stale);
    __dma_emit_u64(ctx, "neg_ctrl_neighbor_corrupt", (uint64_t)unaligned_neighbor_corrupt);
    __dma_emit_u64(ctx, "neg_ctrl_caught", (uint64_t)neg_ctrl_caught);

    VSF_TEST_ASSERT_CTX(ctx, tx_missing_clean_stale > 0u);
    VSF_TEST_ASSERT_CTX(ctx, rx_missing_inv_stale > 0u);
    VSF_TEST_ASSERT_CTX(ctx, unaligned_neighbor_corrupt > 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, neg_ctrl_caught, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, obs->liveness.inflight, 0u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_rt_trace_valid(&obs->trace));
}

static void __vsf_test_dma_cyclic_coherency_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx >= __DMA_COH_CASE_COUNT) {
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    __dma_coh_obs_t obs;
    memset(&obs, 0, sizeof(obs));
    (void)vsf_test_perf_init(&obs.perf, 0u);
    vsf_test_rt_trace_init(&obs.trace, obs.trace_buf, __DMA_COH_TRACE_CAP);

    switch (case_idx) {
    case 0u:
        __run_case_0_tx_rx_cache_clean(ctx, &obs);
        break;
    case 1u:
        __run_case_1_stop_restart_ownership(ctx, &obs);
        break;
    case 2u:
        __run_case_2_neighbor_cacheline_isolation(ctx, &obs);
        break;
    case 3u:
        __run_case_3_neg_control(ctx, &obs);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        break;
    }
}

#else

typedef int __vsf_test_dma_cyclic_coherency_unused_t;

#endif /* VSF_USE_TEST == ENABLED */
