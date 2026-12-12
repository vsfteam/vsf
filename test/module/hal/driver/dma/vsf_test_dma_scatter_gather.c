/******************************************************************************
 *   Copyright(C)2009-2024 by VSF Team                                       *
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
 *****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "vsf_test_dma_scatter_gather.h"

#include <string.h>

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_DMA_SCATTER_GATHER_ENABLE == ENABLED) && (VSF_HAL_USE_DMA == ENABLED)

static const vsf_test_dma_scatter_gather_params_t
    __vsf_test_dma_scatter_gather_params[VSF_TEST_DMA_SCATTER_GATHER_CASE_COUNT] = {
        VSF_TEST_DMA_SCATTER_GATHER_PARAMS_INIT,
    };

const vsf_test_suite_t vsf_test_dma_scatter_gather = {
    .name = "dma_scatter_gather",
    .tags = "hal,dma,sg,l1",
    .cap_req = "hal.dma",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_DMA_SCATTER_GATHER_CASE_COUNT,
    .params_stride = sizeof(vsf_test_dma_scatter_gather_params_t),
    .timeout_ms = VSF_TEST_DMA_SCATTER_GATHER_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_dma_scatter_gather_params,
    .run_fn = vsf_test_dma_scatter_gather_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_dma_scatter_gather);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_dma_scatter_gather_data_t __vsf_test_dma_scatter_gather_data;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_dma_sg_handler(void *target_ptr, vsf_dma_t *dma_ptr, int8_t channel,
                                      vsf_dma_irq_mask_t irq_mask);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_dma_sg_handler(void *target_ptr, vsf_dma_t *dma_ptr, int8_t channel, vsf_dma_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(dma_ptr);
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(irq_mask);
    __vsf_test_dma_scatter_gather_data.sg_done = true;
}

static void __sg_prepare_buffers(void)
{
    for (uint16_t i = 0; i < sizeof(__vsf_test_dma_scatter_gather_data.sg_src_buf); i++) {
        __vsf_test_dma_scatter_gather_data.sg_src_buf[i] = (uint8_t)(VSF_TEST_DMA_SCATTER_GATHER_PATTERN_BYTE + i);
    }
    memset(__vsf_test_dma_scatter_gather_data.sg_dst_buf, 0, sizeof(__vsf_test_dma_scatter_gather_data.sg_dst_buf));
}

static bool __sg_verify_two_segment(void)
{
    for (uint16_t i = 0; i < VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE; i++) {
        if (__vsf_test_dma_scatter_gather_data.sg_dst_buf[i] != __vsf_test_dma_scatter_gather_data.sg_src_buf[i]) {
            VSF_TEST_TRACE_ERROR(
                "dma_scatter_gather:two_segment:data mismatch at offset=%u (expected=0x%02x "
                "actual=0x%02x)" VSF_TRACE_CFG_LINEEND,
                (unsigned)i, __vsf_test_dma_scatter_gather_data.sg_src_buf[i],
                __vsf_test_dma_scatter_gather_data.sg_dst_buf[i]);
            return false;
        }
    }
    for (uint16_t i = 0; i < VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE; i++) {
        if (__vsf_test_dma_scatter_gather_data.sg_dst_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i] !=
            __vsf_test_dma_scatter_gather_data.sg_src_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i]) {
            VSF_TEST_TRACE_ERROR(
                "dma_scatter_gather:two_segment:data mismatch at offset=%u (expected=0x%02x "
                "actual=0x%02x)" VSF_TRACE_CFG_LINEEND,
                (unsigned)(VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i),
                __vsf_test_dma_scatter_gather_data.sg_src_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i],
                __vsf_test_dma_scatter_gather_data.sg_dst_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i]);
            return false;
        }
    }
    return true;
}

static bool __sg_verify_scatter_read(void)
{
    for (uint16_t seg = 0; seg < VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT; seg++) {
        for (uint16_t i = 0; i < VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE; i++) {
            uint16_t src_idx = seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE * 2 + i;
            uint16_t dst_idx = seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i;
            if (__vsf_test_dma_scatter_gather_data.sg_dst_buf[dst_idx] !=
                __vsf_test_dma_scatter_gather_data.sg_src_buf[src_idx]) {
                VSF_TEST_TRACE_ERROR(
                    "dma_scatter_gather:scatter_read:data mismatch at seg=%u offset=%u (src_idx=%u expected=0x%02x "
                    "actual=0x%02x)" VSF_TRACE_CFG_LINEEND,
                    (unsigned)seg, (unsigned)i, (unsigned)src_idx,
                    __vsf_test_dma_scatter_gather_data.sg_src_buf[src_idx],
                    __vsf_test_dma_scatter_gather_data.sg_dst_buf[dst_idx]);
                return false;
            }
        }
    }
    return true;
}

static bool __sg_verify_gather_write(void)
{
    for (uint16_t seg = 0; seg < VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT; seg++) {
        for (uint16_t i = 0; i < VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE; i++) {
            uint16_t src_idx = seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE + i;
            uint16_t dst_idx = seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE * 2 + i;
            if (__vsf_test_dma_scatter_gather_data.sg_dst_buf[dst_idx] !=
                __vsf_test_dma_scatter_gather_data.sg_src_buf[src_idx]) {
                VSF_TEST_TRACE_ERROR(
                    "dma_scatter_gather:gather_write:data mismatch at seg=%u offset=%u (dst_idx=%u expected=0x%02x "
                    "actual=0x%02x)" VSF_TRACE_CFG_LINEEND,
                    (unsigned)seg, (unsigned)i, (unsigned)dst_idx,
                    __vsf_test_dma_scatter_gather_data.sg_src_buf[src_idx],
                    __vsf_test_dma_scatter_gather_data.sg_dst_buf[dst_idx]);
                return false;
            }
        }
    }
    return true;
}

void vsf_test_dma_scatter_gather_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_dma_scatter_gather_params_t *p = (const vsf_test_dma_scatter_gather_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_dma_t *dma = (vsf_dma_t *)test_inst->handle;

    VSF_TEST_TRACE_INFO("dma_scatter_gather:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    VSF_TEST_TRACE_DEBUG("dma_scatter_gather:vsf_dma_init" VSF_TRACE_CFG_LINEEND);
    vsf_err_t err = vsf_dma_init(dma, &(vsf_dma_cfg_t){ 0 });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_scatter_gather:vsf_dma_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    vsf_dma_channel_hint_t hint = { .channel = -1 };
    err = vsf_dma_channel_acquire(dma, &hint);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_scatter_gather:vsf_dma_channel_acquire failed (err=%d)" VSF_TRACE_CFG_LINEEND,
                             (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    uint8_t ch = (uint8_t)hint.channel;

    vsf_dma_channel_cfg_t ch_cfg = {
        .mode = VSF_TEST_DMA_SCATTER_GATHER_MODE | VSF_DMA_DST_WIDTH_BYTE_1,
        .irq_mask = VSF_DMA_IRQ_MASK_CPL,
    };
    err = vsf_dma_channel_config(dma, ch, &ch_cfg);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR(
            "dma_scatter_gather:vsf_dma_channel_config failed (err=%d) (mode=0x%x ch=%u)" VSF_TRACE_CFG_LINEEND,
            (int)err, (unsigned)ch_cfg.mode, (unsigned)ch);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    __sg_prepare_buffers();

    bool pass = true;
    switch (p->idx) {
    case 0: {
        vsf_dma_channel_sg_desc_t descs[2] = {
            {
                .mode = ch_cfg.mode,
                .src_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data.sg_src_buf[0],
                .dst_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data.sg_dst_buf[0],
                .count = VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE,
            },
            {
                .mode = ch_cfg.mode,
                .src_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data
                                   .sg_src_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE],
                .dst_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data
                                   .sg_dst_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE],
                .count = VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE,
            },
        };

        __vsf_test_dma_scatter_gather_data.sg_done = false;
        err = vsf_dma_channel_sg_config_desc(
            dma, ch, (vsf_dma_isr_t){ .handler_fn = __vsf_test_dma_sg_handler, .target_ptr = NULL }, descs,
            dimof(descs));
        VSF_TEST_ASSERT_ERR_NONE(err);

        err = vsf_dma_channel_sg_start(dma, ch);
        VSF_TEST_ASSERT_ERR_NONE(err);

        for (uint32_t spin = 0u;
             !__vsf_test_dma_scatter_gather_data.sg_done && (spin < VSF_TEST_DMA_SCATTER_GATHER_SPIN_COUNT); spin++) {
        }
        VSF_TEST_ASSERT(__vsf_test_dma_scatter_gather_data.sg_done);
        pass = __sg_verify_two_segment();
        break;
    }

    case 1: {
        vsf_dma_channel_sg_desc_t descs[4];
        for (uint8_t seg = 0; seg < VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT; seg++) {
            descs[seg].mode = ch_cfg.mode;
            descs[seg].src_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data
                                         .sg_src_buf[seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE * 2];
            descs[seg].dst_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data
                                         .sg_dst_buf[seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE];
            descs[seg].count = VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE;
        }

        __vsf_test_dma_scatter_gather_data.sg_done = false;
        err = vsf_dma_channel_sg_config_desc(
            dma, ch, (vsf_dma_isr_t){ .handler_fn = __vsf_test_dma_sg_handler, .target_ptr = NULL }, descs,
            dimof(descs));
        VSF_TEST_ASSERT_ERR_NONE(err);

        err = vsf_dma_channel_sg_start(dma, ch);
        VSF_TEST_ASSERT_ERR_NONE(err);

        for (uint32_t spin = 0u;
             !__vsf_test_dma_scatter_gather_data.sg_done && (spin < VSF_TEST_DMA_SCATTER_GATHER_SPIN_COUNT); spin++) {
        }
        VSF_TEST_ASSERT(__vsf_test_dma_scatter_gather_data.sg_done);
        pass = __sg_verify_scatter_read();
        break;
    }

    case 2: {
        vsf_dma_channel_sg_desc_t descs[4];
        for (uint8_t seg = 0; seg < VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT; seg++) {
            descs[seg].mode = ch_cfg.mode;
            descs[seg].src_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data
                                         .sg_src_buf[seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE];
            descs[seg].dst_address = (vsf_dma_addr_t)&__vsf_test_dma_scatter_gather_data
                                         .sg_dst_buf[seg * VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE * 2];
            descs[seg].count = VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE;
        }

        __vsf_test_dma_scatter_gather_data.sg_done = false;
        err = vsf_dma_channel_sg_config_desc(
            dma, ch, (vsf_dma_isr_t){ .handler_fn = __vsf_test_dma_sg_handler, .target_ptr = NULL }, descs,
            dimof(descs));
        VSF_TEST_ASSERT_ERR_NONE(err);

        err = vsf_dma_channel_sg_start(dma, ch);
        VSF_TEST_ASSERT_ERR_NONE(err);

        for (uint32_t spin = 0u;
             !__vsf_test_dma_scatter_gather_data.sg_done && (spin < VSF_TEST_DMA_SCATTER_GATHER_SPIN_COUNT); spin++) {
        }
        VSF_TEST_ASSERT(__vsf_test_dma_scatter_gather_data.sg_done);
        pass = __sg_verify_gather_write();
        break;
    }

    default:
        VSF_TEST_TRACE_ERROR("dma_scatter_gather:invalid case index=%u" VSF_TRACE_CFG_LINEEND, (unsigned)p->idx);
        VSF_TEST_ASSERT(0);
        break;
    }

    VSF_TEST_ASSERT(pass);

    vsf_dma_channel_release(dma, ch);
    vsf_dma_fini(dma);

    VSF_TEST_TRACE_INFO("dma_scatter_gather:pass (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);
}

#endif /* (VSF_TEST_DMA_SCATTER_GATHER_ENABLE == ENABLED) && (VSF_HAL_USE_DMA == ENABLED) */
/* EOF */
