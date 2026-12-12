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

#include "vsf_test_dma_mem2mem_irq.h"

/*============================ EMBEDDED SUITE ==============================*/

#if VSF_TEST_DMA_MEM2MEM_IRQ_ENABLE == ENABLED

static const vsf_test_dma_mem2mem_irq_params_t __vsf_test_dma_mem2mem_irq_params[VSF_TEST_DMA_MEM2MEM_IRQ_CASE_COUNT] = {
    VSF_TEST_DMA_MEM2MEM_IRQ_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_dma_mem2mem_irq = {
    .name          = "dma_mem2mem_irq",
    .tags          = "hal,dma,irq,l1",
    .cap_req       = "hal.dma",
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = VSF_TEST_DMA_MEM2MEM_IRQ_CASE_COUNT,
    .params_stride = sizeof(vsf_test_dma_mem2mem_irq_params_t),
    .timeout_ms    = VSF_TEST_DMA_MEM2MEM_IRQ_SUITE_TIMEOUT_MS,
    .params_table  = __vsf_test_dma_mem2mem_irq_params,
    .run_fn        = vsf_test_dma_mem2mem_irq_run,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_dma_mem2mem_irq);

#endif

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_TEST_DMA_MEM2MEM_IRQ_ENABLE == ENABLED

static vsf_test_dma_mem2mem_irq_data_t __vsf_test_dma_mem2mem_irq_data;

/*============================ IMPLEMENTATION ================================*/

static void __dma_mem2mem_irq_handler(void *target_ptr, vsf_dma_t *dma_ptr,
                                      int8_t channel, vsf_dma_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(dma_ptr);
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(irq_mask);
    __vsf_test_dma_mem2mem_irq_data.irq_fired = true;
}

void vsf_test_dma_mem2mem_irq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_dma_mem2mem_irq_params_t *p = (const vsf_test_dma_mem2mem_irq_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_dma_t *dma = (vsf_dma_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("dma_mem2mem_irq:start (case=%u)" VSF_TRACE_CFG_LINEEND,
                        (unsigned)case_idx);

    uint8_t src_buf[VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE];
    uint8_t dst_buf[VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE] = { 0 };

    for (int i = 0; i < VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE; i++) {
        src_buf[i] = (uint8_t)(VSF_TEST_DMA_MEM2MEM_IRQ_PATTERN_BYTE + i);
    }
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:buffer prepared (%u bytes)"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned)VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE);

    __vsf_test_dma_mem2mem_irq_data.irq_fired = false;

    /* ---- init ---- */
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:vsf_dma_init" VSF_TRACE_CFG_LINEEND);
    vsf_err_t err = vsf_dma_init(dma, &(vsf_dma_cfg_t){ 0 });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:vsf_dma_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* ---- acquire channel ---- */
    vsf_dma_channel_hint_t hint = { .channel = -1 };
    err = vsf_dma_channel_acquire(dma, &hint);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:vsf_dma_channel_acquire failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    uint8_t ch = (uint8_t)hint.channel;
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:vsf_dma_channel_acquire (ch=%u)"
                         VSF_TRACE_CFG_LINEEND, (unsigned)ch);

    /* ---- config channel ---- */
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:vsf_dma_channel_config"
                         VSF_TRACE_CFG_LINEEND);
    err = vsf_dma_channel_config(dma, ch, &(vsf_dma_channel_cfg_t){
        .mode = VSF_TEST_DMA_MEM2MEM_IRQ_MODE,
        .isr  = {
            .handler_fn = __dma_mem2mem_irq_handler,
            .target_ptr = NULL,
        },
        .irq_mask = VSF_DMA_IRQ_MASK_CPL,
        .prio     = VSF_TEST_DMA_MEM2MEM_IRQ_PRIO,
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:vsf_dma_channel_config failed (err=%d) (mode=0x%x ch=%u)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned)VSF_TEST_DMA_MEM2MEM_IRQ_MODE, (unsigned)ch);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* ---- start transfer ---- */
    uint32_t item_count = VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE / 4;
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:vsf_dma_channel_start (%u items / %u bytes)"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned)item_count, (unsigned)VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE);
    err = vsf_dma_channel_start(dma, ch,
                                (vsf_dma_addr_t)src_buf,
                                (vsf_dma_addr_t)dst_buf,
                                item_count);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:vsf_dma_channel_start failed (err=%d) (ch=%u items=%u)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned)ch, (unsigned)item_count);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* ---- wait for IRQ ---- */
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:waiting for irq" VSF_TRACE_CFG_LINEEND);
    for (uint32_t spin = 0u; !__vsf_test_dma_mem2mem_irq_data.irq_fired && (spin < VSF_TEST_DMA_MEM2MEM_IRQ_SPIN_COUNT); spin++) {
    }
    if (!__vsf_test_dma_mem2mem_irq_data.irq_fired) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:irq timeout after %u spins"
                             VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_DMA_MEM2MEM_IRQ_SPIN_COUNT);
    }
    VSF_TEST_ASSERT(__vsf_test_dma_mem2mem_irq_data.irq_fired);

    /* ---- verify transfer count ---- */
    uint32_t transferred = vsf_dma_channel_get_transferred_count(dma, ch);
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:transferred=%u" VSF_TRACE_CFG_LINEEND,
                         (unsigned)transferred);
    if (transferred != item_count) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:transfer count mismatch (expected=%u items actual=%u)"
                             VSF_TRACE_CFG_LINEEND,
                             (unsigned)item_count, (unsigned)transferred);
    }
    VSF_TEST_ASSERT(transferred == item_count);

    /* ---- verify data ---- */
    bool match = true;
    for (int i = 0; i < VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE; i++) {
        if (dst_buf[i] != src_buf[i]) {
            VSF_TEST_TRACE_ERROR("dma_mem2mem_irq:data mismatch at offset=%d (expected=0x%02x actual=0x%02x)"
                                 VSF_TRACE_CFG_LINEEND,
                                 i, src_buf[i], dst_buf[i]);
            match = false;
            break;
        }
    }
    VSF_TEST_ASSERT(match);

    vsf_dma_channel_release(dma, ch);
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:vsf_dma_channel_release" VSF_TRACE_CFG_LINEEND);
    vsf_dma_fini(dma);
    VSF_TEST_TRACE_DEBUG("dma_mem2mem_irq:vsf_dma_fini" VSF_TRACE_CFG_LINEEND);

    VSF_TEST_TRACE_INFO("dma_mem2mem_irq:pass (transferred=%u bytes)"
                        VSF_TRACE_CFG_LINEEND, (unsigned)transferred);
}

#endif /* VSF_TEST_DMA_MEM2MEM_IRQ_ENABLE == ENABLED */

/* EOF */


