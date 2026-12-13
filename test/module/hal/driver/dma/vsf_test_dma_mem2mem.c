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

#include "vsf_test_dma_mem2mem.h"

/*============================ EMBEDDED SUITE ==============================*/

#if VSF_TEST_DMA_MEM2MEM_ENABLE == ENABLED

static const vsf_test_dma_mem2mem_params_t __vsf_test_dma_mem2mem_params[VSF_TEST_DMA_MEM2MEM_CASE_COUNT] = {
    VSF_TEST_DMA_MEM2MEM_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_dma_mem2mem = {
    .name          = "dma_mem2mem",
    .tags          = "hal,dma,l1",
    .cap_req       = "hal.dma",
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = VSF_TEST_DMA_MEM2MEM_CASE_COUNT,
    .params_stride = sizeof(vsf_test_dma_mem2mem_params_t),
    .timeout_ms    = VSF_TEST_DMA_MEM2MEM_SUITE_TIMEOUT_MS,
    .params_table  = __vsf_test_dma_mem2mem_params,
    .run_fn        = vsf_test_dma_mem2mem_run,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_dma_mem2mem);

#endif

/*============================ IMPLEMENTATION ================================*/

#if VSF_TEST_DMA_MEM2MEM_ENABLE == ENABLED

void vsf_test_dma_mem2mem_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_dma_mem2mem_params_t *p = (const vsf_test_dma_mem2mem_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_dma_t *dma = (vsf_dma_t *)test_inst->handle;
    (void)p;

    VSF_TEST_TRACE_INFO("dma_mem2mem:start (case=%u)" VSF_TRACE_CFG_LINEEND,
                        (unsigned)case_idx);

    static VSF_TEST_DMA_MEM2MEM_BUF_ATTR uint8_t src_buf[VSF_TEST_DMA_MEM2MEM_BUF_SIZE];
    static VSF_TEST_DMA_MEM2MEM_BUF_ATTR uint8_t dst_buf[VSF_TEST_DMA_MEM2MEM_BUF_SIZE];

    for (int i = 0; i < VSF_TEST_DMA_MEM2MEM_BUF_SIZE; i++) {
        src_buf[i] = (uint8_t)(VSF_TEST_DMA_MEM2MEM_PATTERN_BYTE + i);
        dst_buf[i] = 0u;
    }
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:buffer prepared (%u bytes)"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned)VSF_TEST_DMA_MEM2MEM_BUF_SIZE);

    /* ---- capability & init ---- */
    vsf_dma_capability_t cap = vsf_dma_capability(dma);
    VSF_TEST_ASSERT(cap.channel_count > 0u);

    VSF_TEST_TRACE_DEBUG("dma_mem2mem:vsf_dma_init" VSF_TRACE_CFG_LINEEND);
    vsf_err_t err = vsf_dma_init(dma, &(vsf_dma_cfg_t){ 0 });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem:vsf_dma_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* ---- boundary contract: out-of-range channel hint must either fail or fall back to a valid channel ---- */
    if (cap.channel_count < 0x7Fu) {
        vsf_dma_channel_hint_t bad_hint = {
            .channel = (int8_t)cap.channel_count,
        };
        vsf_err_t hint_err = vsf_dma_channel_acquire(dma, &bad_hint);
        if (hint_err == VSF_ERR_NONE) {
            VSF_TEST_ASSERT((bad_hint.channel >= 0) && ((uint8_t)bad_hint.channel < cap.channel_count));
            vsf_dma_channel_release(dma, (uint8_t)bad_hint.channel);
        }
    }

    /* ---- acquire channel ---- */
    vsf_dma_channel_hint_t hint = {
        .channel = -1,
    };
    err = vsf_dma_channel_acquire(dma, &hint);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem:vsf_dma_channel_acquire failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    uint8_t ch = (uint8_t)hint.channel;
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:vsf_dma_channel_acquire (ch=%u)"
                         VSF_TRACE_CFG_LINEEND, (unsigned)ch);

    /* ---- config channel ---- */
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:vsf_dma_channel_config"
                         VSF_TRACE_CFG_LINEEND);
    err = vsf_dma_channel_config(dma, ch, &(vsf_dma_channel_cfg_t){
        .mode = VSF_TEST_DMA_MEM2MEM_MODE,
        .isr  = { NULL, NULL },
        .prio = VSF_TEST_DMA_MEM2MEM_PRIO,
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem:vsf_dma_channel_config failed (err=%d) (mode=0x%x ch=%u)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned)VSF_TEST_DMA_MEM2MEM_MODE, (unsigned)ch);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* ---- start transfer ---- */
    uint32_t item_count = VSF_TEST_DMA_MEM2MEM_BUF_SIZE / 4;
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:vsf_dma_channel_start (%u items / %u bytes)"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned)item_count, (unsigned)VSF_TEST_DMA_MEM2MEM_BUF_SIZE);
    err = vsf_dma_channel_start(dma, ch,
                                (vsf_dma_addr_t)src_buf,
                                (vsf_dma_addr_t)dst_buf,
                                item_count);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem:vsf_dma_channel_start failed (err=%d) (ch=%u items=%u)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned)ch, (unsigned)item_count);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* ---- poll until transfer completes ---- */
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:polling for completion" VSF_TRACE_CFG_LINEEND);
    for (uint32_t spin = 0u; vsf_dma_channel_status(dma, ch).is_busy && (spin < VSF_TEST_DMA_MEM2MEM_SPIN_COUNT); spin++) {
    }
    if (vsf_dma_channel_status(dma, ch).is_busy) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem:transfer timeout after %u spins"
                             VSF_TRACE_CFG_LINEEND,
                             (unsigned)VSF_TEST_DMA_MEM2MEM_SPIN_COUNT);
    }
    VSF_TEST_ASSERT(!vsf_dma_channel_status(dma, ch).is_busy);

    /* ---- verify transfer count ---- */
    uint32_t transferred = vsf_dma_channel_get_transferred_count(dma, ch);
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:transferred=%u" VSF_TRACE_CFG_LINEEND,
                         (unsigned)transferred);
    if (transferred != item_count) {
        VSF_TEST_TRACE_ERROR("dma_mem2mem:transfer count mismatch (expected=%u items actual=%u)"
                             VSF_TRACE_CFG_LINEEND,
                             (unsigned)item_count, (unsigned)transferred);
    }
    VSF_TEST_ASSERT(transferred == item_count);

    /* ---- verify data ---- */
    bool match = true;
    for (int i = 0; i < VSF_TEST_DMA_MEM2MEM_BUF_SIZE; i++) {
        if (dst_buf[i] != src_buf[i]) {
            VSF_TEST_TRACE_ERROR("dma_mem2mem:data mismatch at offset=%d (expected=0x%02x actual=0x%02x)"
                                 VSF_TRACE_CFG_LINEEND,
                                 i, src_buf[i], dst_buf[i]);
            match = false;
            break;
        }
    }
    VSF_TEST_ASSERT(match);

    vsf_dma_channel_release(dma, ch);
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:vsf_dma_channel_release" VSF_TRACE_CFG_LINEEND);
    vsf_dma_fini(dma);
    VSF_TEST_TRACE_DEBUG("dma_mem2mem:vsf_dma_fini" VSF_TRACE_CFG_LINEEND);

    /* ---- warm re-init check with inverted pattern ---- */
    for (int i = 0; i < VSF_TEST_DMA_MEM2MEM_BUF_SIZE; i++) {
        src_buf[i] = (uint8_t)(~src_buf[i]);
        dst_buf[i] = 0u;
    }
    err = vsf_dma_init(dma, &(vsf_dma_cfg_t){ 0 });
    VSF_TEST_ASSERT_ERR_NONE(err);
    hint.channel = -1;
    err = vsf_dma_channel_acquire(dma, &hint);
    VSF_TEST_ASSERT_ERR_NONE(err);
    ch = (uint8_t)hint.channel;
    err = vsf_dma_channel_config(dma, ch, &(vsf_dma_channel_cfg_t){
        .mode = VSF_TEST_DMA_MEM2MEM_MODE,
        .isr  = { NULL, NULL },
        .prio = VSF_TEST_DMA_MEM2MEM_PRIO,
    });
    VSF_TEST_ASSERT_ERR_NONE(err);
    err = vsf_dma_channel_start(dma, ch, (vsf_dma_addr_t)src_buf, (vsf_dma_addr_t)dst_buf, item_count);
    VSF_TEST_ASSERT_ERR_NONE(err);
    for (uint32_t spin = 0u; vsf_dma_channel_status(dma, ch).is_busy && (spin < VSF_TEST_DMA_MEM2MEM_SPIN_COUNT); spin++) {
    }
    VSF_TEST_ASSERT(!vsf_dma_channel_status(dma, ch).is_busy);
    VSF_TEST_ASSERT(vsf_dma_channel_get_transferred_count(dma, ch) == item_count);
    for (int i = 0; i < VSF_TEST_DMA_MEM2MEM_BUF_SIZE; i++) {
        VSF_TEST_ASSERT(dst_buf[i] == src_buf[i]);
    }
    vsf_dma_channel_release(dma, ch);
    vsf_dma_fini(dma);

    VSF_TEST_TRACE_INFO("dma_mem2mem:pass (transferred=%u bytes)"
                        VSF_TRACE_CFG_LINEEND, (unsigned)transferred);
}

#endif /* VSF_TEST_DMA_MEM2MEM_ENABLE == ENABLED */
/* EOF */


