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

#include "hal/driver/driver.h"
#include "component/test/vsf_test/vsf_test.h"

#if VSF_HAL_USE_DMA == ENABLED

#include <string.h>

/*============================ MACROS ========================================*/

#define __VSF_DMA_SEG_MAX_COUNT        65537u
#define __VSF_DMA_SEG_GUARD_LEN        64u
#define __VSF_DMA_SEG_REUSE_LEN        4096u
#define __VSF_DMA_SEG_WORD_LEN         4096u
#define __VSF_DMA_SEG_MID_LEN          81919u
#define __VSF_DMA_SEG_DST_FILL         0x3Cu
#define __VSF_DMA_SEG_REUSE_FILL       0x7Eu

#define __VSF_DMA_SEG_ROUND_UP_32(__N) ((((__N) + 31u) / 32u) * 32u)

#if defined(VSF_BOARD_AT32_SRAM_KB) && (VSF_BOARD_AT32_SRAM_KB < 256u)
#define __VSF_DMA_SEG_HAS_SRAM_BUDGET 0
#else
#define __VSF_DMA_SEG_HAS_SRAM_BUDGET 1
#endif

#if defined(VSF_BOARD_AT32_SRAM_KB) && (VSF_BOARD_AT32_SRAM_KB < 384u)
#define __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET 0
#define __VSF_DMA_SEG_BUF_BYTES           __VSF_DMA_SEG_MAX_COUNT
#else
#define __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET 1
#define __VSF_DMA_SEG_BUF_BYTES           (__VSF_DMA_SEG_MAX_COUNT * 2u)
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_dma_seg_state_t {
    volatile uint32_t cpl_count;
    volatile uint32_t err_count;
    volatile vsf_dma_irq_mask_t last_irq_mask;
} vsf_dma_seg_state_t;

#if __VSF_DMA_SEG_HAS_SRAM_BUDGET
typedef union vsf_dma_seg_arena_t {
    struct {
        VSF_CAL_ALIGN(32) uint8_t src[__VSF_DMA_SEG_ROUND_UP_32(__VSF_DMA_SEG_BUF_BYTES)];
        VSF_CAL_ALIGN(32)
        uint8_t dst_region[__VSF_DMA_SEG_ROUND_UP_32(__VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_BUF_BYTES +
                                                     __VSF_DMA_SEG_GUARD_LEN)];
    } split;
#if __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
    VSF_CAL_ALIGN(32)
    uint8_t wide32_region[__VSF_DMA_SEG_ROUND_UP_32(__VSF_DMA_SEG_GUARD_LEN + (__VSF_DMA_SEG_MAX_COUNT * 4u) +
                                                    __VSF_DMA_SEG_GUARD_LEN)];
#endif
} vsf_dma_seg_arena_t;
#endif

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_dma_seg_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

#if __VSF_DMA_SEG_HAS_SRAM_BUDGET
static vsf_dma_seg_arena_t __vsf_dma_seg_arena;
static VSF_CAL_ALIGN(32) uint8_t __vsf_dma_seg_reuse_src[__VSF_DMA_SEG_ROUND_UP_32(__VSF_DMA_SEG_REUSE_LEN)];
static VSF_CAL_ALIGN(32) uint8_t __vsf_dma_seg_reuse_dst_region[__VSF_DMA_SEG_ROUND_UP_32(
    __VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_REUSE_LEN + __VSF_DMA_SEG_GUARD_LEN)];
static VSF_CAL_ALIGN(32) uint8_t
    __vsf_dma_seg_fixed_region[__VSF_DMA_SEG_ROUND_UP_32(__VSF_DMA_SEG_GUARD_LEN + 4u + __VSF_DMA_SEG_GUARD_LEN)];
#endif

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_dma_segmented = {
    .name = "hal_dma_segmented",
    .tags = "module,hal,driver,dma",
    .cap_req = "hal.dma",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 4u,
    .timeout_ms = 10000u,
    .run_fn = __vsf_test_dma_seg_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_dma_segmented);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_dma_seg_isr(void *target_ptr, vsf_dma_t *dma_ptr, int8_t channel, vsf_dma_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dma_ptr);
    VSF_UNUSED_PARAM(channel);
    vsf_dma_seg_state_t *state = (vsf_dma_seg_state_t *)target_ptr;
    state->last_irq_mask = irq_mask;
    if ((irq_mask & VSF_DMA_IRQ_MASK_ERROR) != 0u) {
        state->err_count++;
    }
    if ((irq_mask & VSF_DMA_IRQ_MASK_CPL) != 0u) {
        state->cpl_count++;
    }
}

#if __VSF_DMA_SEG_HAS_SRAM_BUDGET

static uint32_t __vsf_dma_seg_xorshift32(uint32_t x)
{
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

static void __vsf_dma_seg_fill_prng(uint8_t *buf, uint32_t len, uint32_t seed)
{
    uint32_t s = (seed == 0u) ? 0x9E3779B9u : seed;
    for (uint32_t i = 0u; i < len; i++) {
        s = __vsf_dma_seg_xorshift32(s);
        buf[i] = (uint8_t)(s ^ (s >> 16));
    }
}

static uint8_t __vsf_dma_seg_guard_byte(uint32_t idx)
{
    return (uint8_t)(0x5Au ^ (uint8_t)idx);
}

static void __vsf_dma_seg_arm_guards(uint8_t *region, uint32_t payload_len, uint8_t fill_byte)
{
    for (uint32_t i = 0u; i < __VSF_DMA_SEG_GUARD_LEN; i++) {
        uint8_t g = __vsf_dma_seg_guard_byte(i);
        region[i] = g;
        region[__VSF_DMA_SEG_GUARD_LEN + payload_len + i] = g;
    }
    memset(&region[__VSF_DMA_SEG_GUARD_LEN], fill_byte, payload_len);
}

static void __vsf_dma_seg_verify_guards(const uint8_t *region, uint32_t payload_len)
{
    for (uint32_t i = 0u; i < __VSF_DMA_SEG_GUARD_LEN; i++) {
        uint8_t expected = __vsf_dma_seg_guard_byte(i);
        VSF_TEST_ASSERT_EQ(region[i], expected);
        VSF_TEST_ASSERT_EQ(region[__VSF_DMA_SEG_GUARD_LEN + payload_len + i], expected);
    }
}

static void __vsf_dma_seg_verify_payload(const uint8_t *src, const uint8_t *dst, uint32_t count)
{
    for (uint32_t i = 0u; i < count; i++) {
        if (dst[i] != src[i]) {
            VSF_TEST_TRACE_ERROR("dma_seg mismatch idx=%lu got=0x%02x expect=0x%02x" VSF_TRACE_CFG_LINEEND,
                                 (unsigned long)i, (unsigned)dst[i], (unsigned)src[i]);
            VSF_TEST_ASSERT_EQ(dst[i], src[i]);
        }
    }
}

static uint16_t __vsf_dma_seg_read_u16(const uint8_t *buf, uint32_t elem_idx)
{
    uint16_t val = 0u;
    memcpy(&val, &buf[elem_idx * 2u], sizeof(val));
    return val;
}

static void __vsf_dma_seg_write_u16(uint8_t *buf, uint32_t elem_idx, uint16_t val)
{
    memcpy(&buf[elem_idx * 2u], &val, sizeof(val));
}

static uint32_t __vsf_dma_seg_read_u32(const uint8_t *buf, uint32_t elem_idx)
{
    uint32_t val = 0u;
    memcpy(&val, &buf[elem_idx * 4u], sizeof(val));
    return val;
}

static void __vsf_dma_seg_write_u32(uint8_t *buf, uint32_t elem_idx, uint32_t val)
{
    memcpy(&buf[elem_idx * 4u], &val, sizeof(val));
}

static void __vsf_dma_seg_verify_u16(const uint8_t *src, const uint8_t *dst, uint32_t elem_count)
{
    for (uint32_t i = 0u; i < elem_count; i++) {
        uint16_t got = __vsf_dma_seg_read_u16(dst, i);
        uint16_t exp = __vsf_dma_seg_read_u16(src, i);
        if (got != exp) {
            VSF_TEST_TRACE_ERROR("dma_seg u16 mismatch idx=%lu got=0x%04x expect=0x%04x" VSF_TRACE_CFG_LINEEND,
                                 (unsigned long)i, (unsigned)got, (unsigned)exp);
            VSF_TEST_ASSERT_EQ(got, exp);
        }
    }
}

static void __vsf_dma_seg_verify_u32(const uint8_t *src, const uint8_t *dst, uint32_t elem_count)
{
    for (uint32_t i = 0u; i < elem_count; i++) {
        uint32_t got = __vsf_dma_seg_read_u32(dst, i);
        uint32_t exp = __vsf_dma_seg_read_u32(src, i);
        if (got != exp) {
            VSF_TEST_TRACE_ERROR("dma_seg u32 mismatch idx=%lu got=0x%08lx expect=0x%08lx" VSF_TRACE_CFG_LINEEND,
                                 (unsigned long)i, (unsigned long)got, (unsigned long)exp);
            VSF_TEST_ASSERT_EQ(got, exp);
        }
    }
}

static void __vsf_dma_seg_dcache_prepare(const void *src, uint32_t src_bytes, void *dst_region,
                                         uint32_t dst_region_bytes)
{
    if ((src != NULL) && (src_bytes > 0u)) {
        vsf_arch_dcache_clean((uintptr_t)src, src_bytes);
    }
    if ((dst_region != NULL) && (dst_region_bytes > 0u)) {
        vsf_arch_dcache_clean_and_invalidate((uintptr_t)dst_region, dst_region_bytes);
    }
}

static void __vsf_dma_seg_dcache_complete(void *dst_region, uint32_t dst_region_bytes)
{
    if ((dst_region != NULL) && (dst_region_bytes > 0u)) {
        vsf_arch_dcache_invalidate((uintptr_t)dst_region, dst_region_bytes);
    }
}

static void __vsf_dma_seg_feed_wdt(vsf_test_ctx_t *runner)
{
    if ((runner != NULL) && (runner->engine != NULL) && (runner->engine->port != NULL) &&
        (runner->engine->port->wdt_feed != NULL)) {
        runner->engine->port->wdt_feed(runner->engine->port->target);
    }
}

static void __vsf_dma_seg_exec_xfer(vsf_test_ctx_t *runner, vsf_dma_t *dev, uint8_t ch, vsf_dma_seg_state_t *state,
                                    vsf_dma_channel_mode_t mode, const void *src_addr, uint32_t src_bytes,
                                    void *dst_addr, void *dst_region, uint32_t dst_region_bytes, uint32_t count)
{
    __vsf_dma_seg_feed_wdt(runner);

    vsf_dma_channel_cfg_t ch_cfg = {
        .mode = mode,
        .isr = { __vsf_dma_seg_isr, state },
        .irq_mask = VSF_DMA_IRQ_MASK_CPL | VSF_DMA_IRQ_MASK_ERROR,
        .prio = vsf_arch_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_config(dev, ch, &ch_cfg));

    __vsf_dma_seg_dcache_prepare(src_addr, src_bytes, dst_region, dst_region_bytes);

    uint32_t cpl_before = state->cpl_count;
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_start(dev, ch, (vsf_dma_addr_t)src_addr, (vsf_dma_addr_t)dst_addr, count));

    VSF_TEST_WAIT_UNTIL((state->cpl_count > cpl_before) || (state->err_count > 0u), 2000u);
    vsf_test_delay_ms(2u);
    __vsf_dma_seg_dcache_complete(dst_region, dst_region_bytes);

    VSF_TEST_ASSERT_EQ(state->err_count, 0u);
    VSF_TEST_ASSERT_EQ(state->cpl_count, cpl_before + 1u);
    VSF_TEST_ASSERT(!vsf_dma_channel_status(dev, ch).is_busy);
    VSF_TEST_ASSERT_EQ(vsf_dma_channel_get_transferred_count(dev, ch), count);
}

static void __vsf_dma_seg_run_counts(vsf_test_ctx_t *runner, vsf_dma_t *dev)
{
    static const uint32_t counts[] = { 1u, 2u, 65535u, 65536u, 65537u };
    uint8_t *src = __vsf_dma_seg_arena.split.src;
    uint8_t *dst_region = __vsf_dma_seg_arena.split.dst_region;
    uint8_t *dst = &dst_region[__VSF_DMA_SEG_GUARD_LEN];
    uint32_t region_bytes = __VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_MAX_COUNT + __VSF_DMA_SEG_GUARD_LEN;

    for (size_t idx = 0u; idx < dimof(counts); idx++) {
        uint32_t cnt = counts[idx];
        __vsf_dma_seg_feed_wdt(runner);

        __vsf_dma_seg_fill_prng(src, cnt, 0xA5A50001u + cnt);
        for (uint32_t i = cnt; i < __VSF_DMA_SEG_MAX_COUNT; i++) {
            src[i] = (uint8_t)(0xA5u ^ (uint8_t)i);
        }
        __vsf_dma_seg_arm_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT, __VSF_DMA_SEG_DST_FILL);

        vsf_dma_seg_state_t state = { 0 };
        vsf_dma_cfg_t dma_cfg = { .prio = vsf_arch_prio_0 };
        VSF_TEST_ASSERT_ERR_NONE(vsf_dma_init(dev, &dma_cfg));

        vsf_dma_channel_hint_t hint = { .channel = -1, .prio = vsf_arch_prio_0 };
        VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_acquire(dev, &hint));
        VSF_TEST_ASSERT(hint.channel >= 0);
        uint8_t ch = (uint8_t)hint.channel;

        __vsf_dma_seg_exec_xfer(runner, dev, ch, &state,
                                VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT |
                                    VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1,
                                src, cnt, dst, dst_region, region_bytes, cnt);

        __vsf_dma_seg_verify_payload(src, dst, cnt);
        for (uint32_t i = cnt; i < __VSF_DMA_SEG_MAX_COUNT; i++) {
            VSF_TEST_ASSERT_EQ(dst[i], __VSF_DMA_SEG_DST_FILL);
        }
        __vsf_dma_seg_verify_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT);

        vsf_dma_channel_release(dev, ch);
        vsf_dma_fini(dev);
    }
}

static void __vsf_dma_seg_run_cancel_and_reuse(vsf_test_ctx_t *runner, vsf_dma_t *dev)
{
    uint8_t *src = __vsf_dma_seg_arena.split.src;
    uint8_t *dst_region = __vsf_dma_seg_arena.split.dst_region;
    uint8_t *dst = &dst_region[__VSF_DMA_SEG_GUARD_LEN];
    uint8_t *reuse_dst = &__vsf_dma_seg_reuse_dst_region[__VSF_DMA_SEG_GUARD_LEN];
    uint32_t main_region_bytes = __VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_MAX_COUNT + __VSF_DMA_SEG_GUARD_LEN;
    uint32_t reuse_region_bytes = __VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_REUSE_LEN + __VSF_DMA_SEG_GUARD_LEN;

    __vsf_dma_seg_fill_prng(src, __VSF_DMA_SEG_MAX_COUNT, 0x13579BDFu);
    __vsf_dma_seg_arm_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT, __VSF_DMA_SEG_DST_FILL);
    __vsf_dma_seg_fill_prng(__vsf_dma_seg_reuse_src, __VSF_DMA_SEG_REUSE_LEN, 0x2468ACE0u);
    __vsf_dma_seg_arm_guards(__vsf_dma_seg_reuse_dst_region, __VSF_DMA_SEG_REUSE_LEN, __VSF_DMA_SEG_REUSE_FILL);

    vsf_dma_seg_state_t state = { 0 };
    vsf_dma_cfg_t dma_cfg = { .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_init(dev, &dma_cfg));

    vsf_dma_channel_hint_t hint = { .channel = -1, .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_acquire(dev, &hint));
    VSF_TEST_ASSERT(hint.channel >= 0);
    uint8_t ch = (uint8_t)hint.channel;

    vsf_dma_channel_cfg_t ch_cfg = {
        .mode = VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT |
                VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1,
        .isr = { __vsf_dma_seg_isr, &state },
        .irq_mask = VSF_DMA_IRQ_MASK_CPL | VSF_DMA_IRQ_MASK_ERROR,
        .prio = vsf_arch_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_config(dev, ch, &ch_cfg));

    __vsf_dma_seg_dcache_prepare(src, __VSF_DMA_SEG_MAX_COUNT, dst_region, main_region_bytes);
    VSF_TEST_ASSERT_ERR_NONE(
        vsf_dma_channel_start(dev, ch, (vsf_dma_addr_t)src, (vsf_dma_addr_t)dst, __VSF_DMA_SEG_MAX_COUNT));
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_cancel(dev, ch));
    VSF_TEST_ASSERT(!vsf_dma_channel_status(dev, ch).is_busy);
    __vsf_dma_seg_dcache_complete(dst_region, main_region_bytes);

    uint8_t tail_snap = dst[__VSF_DMA_SEG_MAX_COUNT - 1u];

    __vsf_dma_seg_exec_xfer(runner, dev, ch, &state, ch_cfg.mode, __vsf_dma_seg_reuse_src, __VSF_DMA_SEG_REUSE_LEN,
                            reuse_dst, __vsf_dma_seg_reuse_dst_region, reuse_region_bytes, __VSF_DMA_SEG_REUSE_LEN);
    vsf_test_delay_ms(3u);

    __vsf_dma_seg_verify_payload(__vsf_dma_seg_reuse_src, reuse_dst, __VSF_DMA_SEG_REUSE_LEN);
    __vsf_dma_seg_verify_guards(__vsf_dma_seg_reuse_dst_region, __VSF_DMA_SEG_REUSE_LEN);
    __vsf_dma_seg_verify_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT);
    VSF_TEST_ASSERT_EQ(dst[__VSF_DMA_SEG_MAX_COUNT - 1u], tail_snap);

    __vsf_dma_seg_fill_prng(src, __VSF_DMA_SEG_MAX_COUNT, 0xCAFE1234u);
    __vsf_dma_seg_arm_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT, __VSF_DMA_SEG_REUSE_FILL);

    __vsf_dma_seg_exec_xfer(runner, dev, ch, &state, ch_cfg.mode, src, __VSF_DMA_SEG_MAX_COUNT, dst, dst_region,
                            main_region_bytes, __VSF_DMA_SEG_MAX_COUNT);

    __vsf_dma_seg_verify_payload(src, dst, __VSF_DMA_SEG_MAX_COUNT);
    __vsf_dma_seg_verify_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT);

    vsf_dma_channel_release(dev, ch);
    vsf_dma_fini(dev);
}

static void __vsf_dma_seg_run_fixed_u16(vsf_test_ctx_t *runner, vsf_dma_t *dev, uint8_t ch, vsf_dma_seg_state_t *state)
{
    uint8_t *src = __vsf_dma_seg_arena.split.src;
    uint8_t *dst_region = __vsf_dma_seg_arena.split.dst_region;
    uint8_t *dst = &dst_region[__VSF_DMA_SEG_GUARD_LEN];
    uint8_t *fixed_payload = &__vsf_dma_seg_fixed_region[__VSF_DMA_SEG_GUARD_LEN];
    uint32_t cnt = __VSF_DMA_SEG_WORD_LEN;
    uint32_t xfer_bytes = cnt * 2u;
    uint32_t region_bytes = __VSF_DMA_SEG_GUARD_LEN + xfer_bytes + __VSF_DMA_SEG_GUARD_LEN;
    uint32_t fixed_bytes = __VSF_DMA_SEG_GUARD_LEN + 2u + __VSF_DMA_SEG_GUARD_LEN;
    uint16_t rx_reg_val = 0xA55Au;

    /* 16-bit fixed-source -> increment-dst (simulated peripheral RX register -> RAM) */
    __vsf_dma_seg_arm_guards(__vsf_dma_seg_fixed_region, 2u, 0x00u);
    __vsf_dma_seg_write_u16(fixed_payload, 0u, rx_reg_val);
    __vsf_dma_seg_arm_guards(dst_region, xfer_bytes, __VSF_DMA_SEG_DST_FILL);

    __vsf_dma_seg_exec_xfer(runner, dev, ch, state,
                            VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_INCREMENT |
                                VSF_DMA_SRC_WIDTH_BYTES_2 | VSF_DMA_DST_WIDTH_BYTES_2,
                            fixed_payload, fixed_bytes, dst, dst_region, region_bytes, cnt);

    for (uint32_t i = 0u; i < cnt; i++) {
        VSF_TEST_ASSERT_EQ(__vsf_dma_seg_read_u16(dst, i), rx_reg_val);
    }
    VSF_TEST_ASSERT_EQ(__vsf_dma_seg_read_u16(fixed_payload, 0u), rx_reg_val);
    __vsf_dma_seg_verify_guards(__vsf_dma_seg_fixed_region, 2u);
    __vsf_dma_seg_verify_guards(dst_region, xfer_bytes);

    /* 16-bit increment-source -> fixed-dst (simulated RAM -> peripheral TX register) */
    __vsf_dma_seg_fill_prng(src, xfer_bytes, 0xF16E0002u);
    __vsf_dma_seg_arm_guards(__vsf_dma_seg_fixed_region, 2u, __VSF_DMA_SEG_DST_FILL);

    __vsf_dma_seg_exec_xfer(runner, dev, ch, state,
                            VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_NO_CHANGE |
                                VSF_DMA_SRC_WIDTH_BYTES_2 | VSF_DMA_DST_WIDTH_BYTES_2,
                            src, xfer_bytes, fixed_payload, __vsf_dma_seg_fixed_region, fixed_bytes, cnt);

    VSF_TEST_ASSERT_EQ(__vsf_dma_seg_read_u16(fixed_payload, 0u), __vsf_dma_seg_read_u16(src, cnt - 1u));
    __vsf_dma_seg_verify_guards(__vsf_dma_seg_fixed_region, 2u);
}

static void __vsf_dma_seg_run_fixed_u32(vsf_test_ctx_t *runner, vsf_dma_t *dev, uint8_t ch, vsf_dma_seg_state_t *state)
{
    uint8_t *src = __vsf_dma_seg_arena.split.src;
    uint8_t *dst_region = __vsf_dma_seg_arena.split.dst_region;
    uint8_t *fixed_payload = &__vsf_dma_seg_fixed_region[__VSF_DMA_SEG_GUARD_LEN];
    uint32_t fixed_bytes = __VSF_DMA_SEG_GUARD_LEN + 4u + __VSF_DMA_SEG_GUARD_LEN;

    /* 32-bit fixed-source -> increment-dst (4096 words, plus >65535 segment boundary when SRAM permits) */
    for (size_t idx = 0u; idx < 2u; idx++) {
#if !__VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
        if (idx > 0u) {
            break;
        }
#endif
        uint32_t cnt = (idx == 0u) ? __VSF_DMA_SEG_WORD_LEN : __VSF_DMA_SEG_MAX_COUNT;
        uint8_t *cur_region = (idx == 0u) ? dst_region
#if __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
                                          : __vsf_dma_seg_arena.wide32_region;
#else
                                          : dst_region;
#endif
        uint8_t *cur_dst = &cur_region[__VSF_DMA_SEG_GUARD_LEN];
        uint32_t xfer_bytes = cnt * 4u;
        uint32_t region_bytes = __VSF_DMA_SEG_GUARD_LEN + xfer_bytes + __VSF_DMA_SEG_GUARD_LEN;
        uint32_t rx_reg_val = 0xDEADBEEFu ^ (uint32_t)idx;

        __vsf_dma_seg_arm_guards(__vsf_dma_seg_fixed_region, 4u, 0x00u);
        __vsf_dma_seg_write_u32(fixed_payload, 0u, rx_reg_val);
        __vsf_dma_seg_arm_guards(cur_region, xfer_bytes, __VSF_DMA_SEG_DST_FILL);

        __vsf_dma_seg_exec_xfer(runner, dev, ch, state,
                                VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_NO_CHANGE | VSF_DMA_DST_ADDR_INCREMENT |
                                    VSF_DMA_SRC_WIDTH_BYTES_4 | VSF_DMA_DST_WIDTH_BYTES_4,
                                fixed_payload, fixed_bytes, cur_dst, cur_region, region_bytes, cnt);

        for (uint32_t i = 0u; i < cnt; i++) {
            uint32_t got = __vsf_dma_seg_read_u32(cur_dst, i);
            if (got != rx_reg_val) {
                VSF_TEST_TRACE_ERROR(
                    "dma_seg fixed->u32 mismatch idx=%lu got=0x%08lx expect=0x%08lx" VSF_TRACE_CFG_LINEEND,
                    (unsigned long)i, (unsigned long)got, (unsigned long)rx_reg_val);
                VSF_TEST_ASSERT_EQ(got, rx_reg_val);
            }
        }
        VSF_TEST_ASSERT_EQ(__vsf_dma_seg_read_u32(fixed_payload, 0u), rx_reg_val);
        __vsf_dma_seg_verify_guards(__vsf_dma_seg_fixed_region, 4u);
        __vsf_dma_seg_verify_guards(cur_region, xfer_bytes);
    }

    /* 32-bit increment-source -> fixed-dst (4096 words, plus >65535 segment boundary when SRAM permits) */
    for (size_t idx = 0u; idx < 2u; idx++) {
#if !__VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
        if (idx > 0u) {
            break;
        }
#endif
        uint32_t cnt = (idx == 0u) ? __VSF_DMA_SEG_WORD_LEN : __VSF_DMA_SEG_MAX_COUNT;
        uint8_t *src_region = (idx == 0u) ? NULL
#if __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
                                          : __vsf_dma_seg_arena.wide32_region;
#else
                                          : NULL;
#endif
        uint8_t *cur_src = (src_region != NULL) ? &src_region[__VSF_DMA_SEG_GUARD_LEN] : src;
        uint32_t xfer_bytes = cnt * 4u;

        if (src_region != NULL) {
            __vsf_dma_seg_arm_guards(src_region, xfer_bytes, 0x00u);
        }
        __vsf_dma_seg_fill_prng(cur_src, xfer_bytes, 0xF32E0001u + cnt);
        uint32_t expect_last = __vsf_dma_seg_read_u32(cur_src, cnt - 1u);
        __vsf_dma_seg_arm_guards(__vsf_dma_seg_fixed_region, 4u, __VSF_DMA_SEG_DST_FILL);

        __vsf_dma_seg_exec_xfer(runner, dev, ch, state,
                                VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_NO_CHANGE |
                                    VSF_DMA_SRC_WIDTH_BYTES_4 | VSF_DMA_DST_WIDTH_BYTES_4,
                                cur_src, xfer_bytes, fixed_payload, __vsf_dma_seg_fixed_region, fixed_bytes, cnt);

        VSF_TEST_ASSERT_EQ(__vsf_dma_seg_read_u32(fixed_payload, 0u), expect_last);
        __vsf_dma_seg_verify_guards(__vsf_dma_seg_fixed_region, 4u);
        if (src_region != NULL) {
            __vsf_dma_seg_verify_guards(src_region, xfer_bytes);
        }
    }
}

static void __vsf_dma_seg_run_width_16_32_and_fixed_addr(vsf_test_ctx_t *runner, vsf_dma_t *dev)
{
    vsf_dma_capability_t cap = vsf_dma_capability(dev);
    if (((cap.supported_modes & VSF_DMA_SRC_WIDTH_BYTES_2) != VSF_DMA_SRC_WIDTH_BYTES_2) ||
        ((cap.supported_modes & VSF_DMA_DST_WIDTH_BYTES_2) != VSF_DMA_DST_WIDTH_BYTES_2) ||
        ((cap.supported_modes & VSF_DMA_SRC_WIDTH_BYTES_4) != VSF_DMA_SRC_WIDTH_BYTES_4) ||
        ((cap.supported_modes & VSF_DMA_DST_WIDTH_BYTES_4) != VSF_DMA_DST_WIDTH_BYTES_4)) {
        VSF_TEST_SKIP("dma_width_unsupported");
        return;
    }

    static const uint32_t u16_counts[] = {
        __VSF_DMA_SEG_WORD_LEN,
#if __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
        __VSF_DMA_SEG_MAX_COUNT,
#endif
    };
    static const uint32_t u32_counts[] = {
        __VSF_DMA_SEG_WORD_LEN,
#if __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET
        16384u,
#endif
    };

    uint8_t *src = __vsf_dma_seg_arena.split.src;
    uint8_t *dst_region = __vsf_dma_seg_arena.split.dst_region;
    uint8_t *dst = &dst_region[__VSF_DMA_SEG_GUARD_LEN];

    vsf_dma_seg_state_t state = { 0 };
    vsf_dma_cfg_t dma_cfg = { .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_init(dev, &dma_cfg));

    vsf_dma_channel_hint_t hint = { .channel = -1, .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_acquire(dev, &hint));
    VSF_TEST_ASSERT(hint.channel >= 0);
    uint8_t ch = (uint8_t)hint.channel;

    /* 16-bit increment-src -> increment-dst (including >65535 segment boundary when SRAM permits) */
    for (size_t idx = 0u; idx < dimof(u16_counts); idx++) {
        uint32_t cnt = u16_counts[idx];
        uint32_t xfer_bytes = cnt * 2u;
        uint32_t region_bytes = __VSF_DMA_SEG_GUARD_LEN + xfer_bytes + __VSF_DMA_SEG_GUARD_LEN;

        __vsf_dma_seg_fill_prng(src, xfer_bytes, 0x16160001u + cnt);
        __vsf_dma_seg_arm_guards(dst_region, xfer_bytes, __VSF_DMA_SEG_DST_FILL);

        __vsf_dma_seg_exec_xfer(runner, dev, ch, &state,
                                VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT |
                                    VSF_DMA_SRC_WIDTH_BYTES_2 | VSF_DMA_DST_WIDTH_BYTES_2,
                                src, xfer_bytes, dst, dst_region, region_bytes, cnt);

        __vsf_dma_seg_verify_u16(src, dst, cnt);
        __vsf_dma_seg_verify_guards(dst_region, xfer_bytes);
    }

    /* 32-bit increment-src -> increment-dst */
    for (size_t idx = 0u; idx < dimof(u32_counts); idx++) {
        uint32_t cnt = u32_counts[idx];
        uint32_t xfer_bytes = cnt * 4u;
        uint32_t region_bytes = __VSF_DMA_SEG_GUARD_LEN + xfer_bytes + __VSF_DMA_SEG_GUARD_LEN;

        __vsf_dma_seg_fill_prng(src, xfer_bytes, 0x32320001u + cnt);
        __vsf_dma_seg_arm_guards(dst_region, xfer_bytes, __VSF_DMA_SEG_DST_FILL);

        __vsf_dma_seg_exec_xfer(runner, dev, ch, &state,
                                VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT |
                                    VSF_DMA_SRC_WIDTH_BYTES_4 | VSF_DMA_DST_WIDTH_BYTES_4,
                                src, xfer_bytes, dst, dst_region, region_bytes, cnt);

        __vsf_dma_seg_verify_u32(src, dst, cnt);
        __vsf_dma_seg_verify_guards(dst_region, xfer_bytes);
    }

    __vsf_dma_seg_run_fixed_u16(runner, dev, ch, &state);
    __vsf_dma_seg_run_fixed_u32(runner, dev, ch, &state);

    vsf_dma_channel_release(dev, ch);
    vsf_dma_fini(dev);
}

static void __vsf_dma_seg_run_mid_segment_cancel_and_dcache_guard(vsf_test_ctx_t *runner, vsf_dma_t *dev)
{
    uint32_t dcache_line = vsf_arch_dcache_line_size();
    VSF_TEST_ASSERT((dcache_line == 0u) || ((dcache_line & (dcache_line - 1u)) == 0u));

    uint32_t mid_len = __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET ? __VSF_DMA_SEG_MID_LEN : __VSF_DMA_SEG_MAX_COUNT;
    uint32_t cancel_threshold = __VSF_DMA_SEG_HAS_WIDE_SEG_BUDGET ? 65536u : 1024u;

    uint8_t *src = __vsf_dma_seg_arena.split.src;
    uint8_t *dst_region = __vsf_dma_seg_arena.split.dst_region;
    uint8_t *dst = &dst_region[__VSF_DMA_SEG_GUARD_LEN];
    uint8_t *reuse_dst = &__vsf_dma_seg_reuse_dst_region[__VSF_DMA_SEG_GUARD_LEN];
    uint32_t mid_region_bytes = __VSF_DMA_SEG_GUARD_LEN + mid_len + __VSF_DMA_SEG_GUARD_LEN;
    uint32_t reuse_region_bytes = __VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_REUSE_LEN + __VSF_DMA_SEG_GUARD_LEN;
    uint32_t seg_region_bytes = __VSF_DMA_SEG_GUARD_LEN + __VSF_DMA_SEG_MAX_COUNT + __VSF_DMA_SEG_GUARD_LEN;

    __vsf_dma_seg_feed_wdt(runner);
    __vsf_dma_seg_fill_prng(src, mid_len, 0x55AA33CCu);
    __vsf_dma_seg_arm_guards(dst_region, mid_len, __VSF_DMA_SEG_DST_FILL);

    vsf_dma_seg_state_t state = { 0 };
    vsf_dma_cfg_t dma_cfg = { .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_init(dev, &dma_cfg));

    vsf_dma_channel_hint_t hint = { .channel = -1, .prio = vsf_arch_prio_0 };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_acquire(dev, &hint));
    VSF_TEST_ASSERT(hint.channel >= 0);
    uint8_t ch = (uint8_t)hint.channel;

    vsf_dma_channel_cfg_t ch_cfg = {
        .mode = VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT |
                VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1,
        .isr = { __vsf_dma_seg_isr, &state },
        .irq_mask = VSF_DMA_IRQ_MASK_CPL | VSF_DMA_IRQ_MASK_ERROR,
        .prio = vsf_arch_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_config(dev, ch, &ch_cfg));

    __vsf_dma_seg_dcache_prepare(src, mid_len, dst_region, mid_region_bytes);
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_start(dev, ch, (vsf_dma_addr_t)src, (vsf_dma_addr_t)dst, mid_len));

    uint32_t spin = 0u;
    while (vsf_dma_channel_status(dev, ch).is_busy &&
           (vsf_dma_channel_get_transferred_count(dev, ch) < cancel_threshold) && (spin < 2000000u)) {
        spin++;
    }
    bool busy_before_cancel = vsf_dma_channel_status(dev, ch).is_busy;
    uint32_t xfer_before_cancel = vsf_dma_channel_get_transferred_count(dev, ch);
    VSF_TEST_ASSERT_ERR_NONE(vsf_dma_channel_cancel(dev, ch));
    VSF_TEST_ASSERT(!vsf_dma_channel_status(dev, ch).is_busy);
    VSF_TEST_ASSERT(busy_before_cancel);
    VSF_TEST_ASSERT(xfer_before_cancel >= cancel_threshold);
    VSF_TEST_ASSERT(xfer_before_cancel < mid_len);

    vsf_test_delay_ms(5u);
    __vsf_dma_seg_dcache_complete(dst_region, mid_region_bytes);

    VSF_TEST_ASSERT_EQ(state.err_count, 0u);
    VSF_TEST_ASSERT_EQ(state.cpl_count, 0u);
    VSF_TEST_ASSERT(!vsf_dma_channel_status(dev, ch).is_busy);
    VSF_TEST_ASSERT_EQ(dst[mid_len - 1u], __VSF_DMA_SEG_DST_FILL);
    __vsf_dma_seg_verify_guards(dst_region, mid_len);

    /* Immediately reuse the same channel with D-cache clean/invalidate maintenance */
    __vsf_dma_seg_fill_prng(__vsf_dma_seg_reuse_src, __VSF_DMA_SEG_REUSE_LEN, 0x778899AAu);
    __vsf_dma_seg_arm_guards(__vsf_dma_seg_reuse_dst_region, __VSF_DMA_SEG_REUSE_LEN, __VSF_DMA_SEG_REUSE_FILL);

    __vsf_dma_seg_exec_xfer(runner, dev, ch, &state, ch_cfg.mode, __vsf_dma_seg_reuse_src, __VSF_DMA_SEG_REUSE_LEN,
                            reuse_dst, __vsf_dma_seg_reuse_dst_region, reuse_region_bytes, __VSF_DMA_SEG_REUSE_LEN);
    __vsf_dma_seg_verify_payload(__vsf_dma_seg_reuse_src, reuse_dst, __VSF_DMA_SEG_REUSE_LEN);
    __vsf_dma_seg_verify_guards(__vsf_dma_seg_reuse_dst_region, __VSF_DMA_SEG_REUSE_LEN);

    /* Follow with a full >65535 segmented transfer under D-cache clean/invalidate guard */
    __vsf_dma_seg_fill_prng(src, __VSF_DMA_SEG_MAX_COUNT, 0x0D1E2F3Cu);
    __vsf_dma_seg_arm_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT, __VSF_DMA_SEG_DST_FILL);

    __vsf_dma_seg_exec_xfer(runner, dev, ch, &state, ch_cfg.mode, src, __VSF_DMA_SEG_MAX_COUNT, dst, dst_region,
                            seg_region_bytes, __VSF_DMA_SEG_MAX_COUNT);
    __vsf_dma_seg_verify_payload(src, dst, __VSF_DMA_SEG_MAX_COUNT);
    __vsf_dma_seg_verify_guards(dst_region, __VSF_DMA_SEG_MAX_COUNT);

    vsf_dma_channel_release(dev, ch);
    vsf_dma_fini(dev);
}

#endif /* __VSF_DMA_SEG_HAS_SRAM_BUDGET */

static void __vsf_test_dma_seg_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

#if !__VSF_DMA_SEG_HAS_SRAM_BUDGET
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_TEST_SKIP("insufficient_sram");
    return;
#else
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    vsf_dma_t *dev = (vsf_dma_t *)(((vt_inst != NULL) && (vt_inst->handle != NULL)) ? vt_inst->handle : NULL);
    if ((dev == NULL) && (runner != NULL) && (runner->engine != NULL)) {
        for (uint16_t i = 0u; i < runner->engine->instance_count; i++) {
            const vsf_test_inst_t *cand = runner->engine->instances[i];
            if ((cand != NULL) && (cand->cap_tag != NULL) && (strcmp(cand->cap_tag, "hal.dma") == 0) &&
                (cand->handle != NULL)) {
                dev = (vsf_dma_t *)cand->handle;
                break;
            }
        }
    }
    if (dev == NULL) {
        VSF_TEST_SKIP("no_inst");
        return;
    }

    vsf_dma_capability_t cap = vsf_dma_capability(dev);
    if (((cap.supported_modes & VSF_DMA_MEMORY_TO_MEMORY) == 0u) || ((cap.irq_mask & VSF_DMA_IRQ_MASK_CPL) == 0u)) {
        VSF_TEST_SKIP("dma_cap_unsupported");
        return;
    }

    if (case_idx == 0u) {
        __vsf_dma_seg_run_counts(runner, dev);
    } else if (case_idx == 1u) {
        __vsf_dma_seg_run_cancel_and_reuse(runner, dev);
    } else if (case_idx == 2u) {
        __vsf_dma_seg_run_width_16_32_and_fixed_addr(runner, dev);
    } else if (case_idx == 3u) {
        __vsf_dma_seg_run_mid_segment_cancel_and_dcache_guard(runner, dev);
    } else {
        VSF_TEST_ASSERT(case_idx < 4u);
    }
#endif
}

#endif /* VSF_HAL_USE_DMA == ENABLED */
