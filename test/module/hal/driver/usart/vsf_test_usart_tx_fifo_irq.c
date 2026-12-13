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

#include "vsf_test_usart_tx_fifo_irq.h"

/*============================ EMBEDDED SUITE ==============================*/

#if VSF_TEST_USART_TX_FIFO_IRQ_ENABLE == ENABLED

static const vsf_test_usart_tx_fifo_irq_params_t __vsf_test_usart_tx_fifo_irq_params[VSF_TEST_USART_TX_FIFO_IRQ_CASE_COUNT] = {
    VSF_TEST_USART_TX_FIFO_IRQ_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_usart_tx_fifo_irq = {
    .name          = "usart_tx_fifo_irq",
    .tags          = "hal,usart,irq,l1",
    .cap_req       = "hal.usart",
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = VSF_TEST_USART_TX_FIFO_IRQ_CASE_COUNT,
    .params_stride = sizeof(vsf_test_usart_tx_fifo_irq_params_t),
    .timeout_ms    = VSF_TEST_USART_TX_FIFO_IRQ_SUITE_TIMEOUT_MS,
    .params_table  = __vsf_test_usart_tx_fifo_irq_params,
    .run_fn        = vsf_test_usart_tx_fifo_irq_run,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usart_tx_fifo_irq);

#endif

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_TEST_USART_TX_FIFO_IRQ_ENABLE == ENABLED

static vsf_test_usart_tx_fifo_irq_data_t __vsf_test_usart_tx_fifo_irq_data;

/*============================ IMPLEMENTATION ================================*/

static void __tx_fifo_isr(void *target, vsf_usart_t *usart, vsf_usart_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target);
    __vsf_test_usart_tx_fifo_irq_data.isr_count++;
    if (irq_mask & VSF_USART_IRQ_MASK_TX) {
        while (__vsf_test_usart_tx_fifo_irq_data.remaining > 0) {
            uint_fast16_t want = (__vsf_test_usart_tx_fifo_irq_data.remaining > 64) ? 64 : (uint_fast16_t)__vsf_test_usart_tx_fifo_irq_data.remaining;
            uint_fast16_t wrote = vsf_usart_txfifo_write(usart, (void *)__vsf_test_usart_tx_fifo_irq_data.src, want);
            __vsf_test_usart_tx_fifo_irq_data.src       += wrote;
            __vsf_test_usart_tx_fifo_irq_data.remaining -= wrote;
            if (wrote < want) {
                break;
            }
        }
    }
    if ((__vsf_test_usart_tx_fifo_irq_data.remaining == 0)
        || (irq_mask & VSF_USART_IRQ_MASK_TX_CPL)) {
        vsf_usart_irq_disable(usart, VSF_USART_IRQ_MASK_TX);
        __vsf_test_usart_tx_fifo_irq_data.done = true;
    }
}

void vsf_test_usart_tx_fifo_irq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_usart_tx_fifo_irq_params_t *p = (const vsf_test_usart_tx_fifo_irq_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_usart_t *usart = (vsf_usart_t *)test_inst->handle;

    VSF_TEST_TRACE_INFO("usart_tx_fifo_irq:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_usart_capability_t cap = vsf_usart_capability(usart);
    if (cap.txfifo_depth == 0) {
        VSF_TEST_TRACE_ERROR("usart_tx_fifo_irq:txfifo_depth is 0 (value=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)cap.txfifo_depth);
    }
    VSF_TEST_ASSERT(cap.txfifo_depth > 0);
    VSF_TEST_ASSERT(cap.max_baudrate >= cap.min_baudrate);
    VSF_TEST_ASSERT(cap.max_data_bits >= 8u);
    uint32_t total = (uint32_t)cap.txfifo_depth * p->refill_target;
    static uint8_t buf[VSF_TEST_USART_TX_FIFO_IRQ_BUF_SIZE];
    if (total > sizeof(buf)) {
        total = sizeof(buf);
    }
    static const uint8_t MARKER[] = { 0xAA, 0x55, 0xA5, 0x5A };
    for (uint32_t i = 0; i < total; i++) {
        buf[i] = (i < sizeof(MARKER)) ? MARKER[i] : (uint8_t)(i & 0xFF);
    }

    /* Per-case state in suite: must be re-initialised before each run. */
    __vsf_test_usart_tx_fifo_irq_data.src       = buf;
    __vsf_test_usart_tx_fifo_irq_data.remaining = total;
    __vsf_test_usart_tx_fifo_irq_data.isr_count = 0;
    __vsf_test_usart_tx_fifo_irq_data.done      = false;

    uint32_t baudrate = (uint32_t)vsf_test_param_get_int("baudrate",
                                                          VSF_TEST_USART_TX_FIFO_IRQ_DEFAULT_BAUDRATE);
    uint32_t custom_mode = (uint32_t)vsf_test_param_get_int("custom_mode", 0);
    VSF_TEST_TRACE_DEBUG("usart_tx_fifo_irq:vsf_usart_init (mode=0x%x baudrate=%lu custom=0x%lx)" VSF_TRACE_CFG_LINEEND,
                         (unsigned)(VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT
                                   | VSF_USART_NO_PARITY    | VSF_USART_TX_ENABLE
                                   | VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY),
                         (unsigned long)baudrate, (unsigned long)custom_mode);
    vsf_err_t err = vsf_usart_init(usart, &(vsf_usart_cfg_t){
        .mode     = (VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT
                  | VSF_USART_NO_PARITY    | VSF_USART_TX_ENABLE
                  | VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY) | custom_mode,
        .baudrate = baudrate,
        .isr      = { .handler_fn = __tx_fifo_isr, .target_ptr = NULL,
                      .prio       = VSF_TEST_USART_TX_FIFO_IRQ_PRIO },
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("usart_tx_fifo_irq:vsf_usart_init failed (err=%d) (mode=0x%x baudrate=%lu)" VSF_TRACE_CFG_LINEEND,
                             (int)err,
                             (unsigned)(VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY | VSF_USART_TX_ENABLE | VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY),
                             (unsigned long)baudrate);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_TRACE_DEBUG("usart_tx_fifo_irq:vsf_usart_enable" VSF_TRACE_CFG_LINEEND);
    while (fsm_rt_cpl != vsf_usart_enable(usart)) {
    }

    uint_fast16_t prefill_request = cap.txfifo_depth;
    if (prefill_request > __vsf_test_usart_tx_fifo_irq_data.remaining) {
        prefill_request = (uint_fast16_t)__vsf_test_usart_tx_fifo_irq_data.remaining;
    }
    VSF_TEST_TRACE_DEBUG("usart_tx_fifo_irq:vsf_usart_txfifo_write (prefill %u bytes)" VSF_TRACE_CFG_LINEEND, (unsigned)prefill_request);
    uint_fast16_t wrote = vsf_usart_txfifo_write(usart, (void *)__vsf_test_usart_tx_fifo_irq_data.src, prefill_request);
    __vsf_test_usart_tx_fifo_irq_data.src       += wrote;
    __vsf_test_usart_tx_fifo_irq_data.remaining -= wrote;

    VSF_TEST_TRACE_DEBUG("usart_tx_fifo_irq:vsf_usart_irq_enable mask=0x%x" VSF_TRACE_CFG_LINEEND, (unsigned)VSF_USART_IRQ_MASK_TX);
    vsf_usart_irq_enable(usart, VSF_USART_IRQ_MASK_TX);

    for (uint32_t iter = 0; (iter < VSF_TEST_USART_TX_FIFO_IRQ_POLL_MAX_ITER) && !__vsf_test_usart_tx_fifo_irq_data.done; iter++) {
        vsf_test_delay_ms(1u);
    }

    if (!__vsf_test_usart_tx_fifo_irq_data.done) {
        VSF_TEST_TRACE_ERROR("usart_tx_fifo_irq:done not set (remaining=%lu)" VSF_TRACE_CFG_LINEEND,
                             (unsigned long)__vsf_test_usart_tx_fifo_irq_data.remaining);
    }
    VSF_TEST_ASSERT(__vsf_test_usart_tx_fifo_irq_data.done);

    if (__vsf_test_usart_tx_fifo_irq_data.isr_count == 0) {
        VSF_TEST_TRACE_ERROR("usart_tx_fifo_irq:isr_count is 0 (value=%lu)" VSF_TRACE_CFG_LINEEND,
                             (unsigned long)__vsf_test_usart_tx_fifo_irq_data.isr_count);
    }
    VSF_TEST_ASSERT(__vsf_test_usart_tx_fifo_irq_data.isr_count > 0);

    VSF_TEST_TRACE_DEBUG("usart_tx_fifo_irq:vsf_usart_disable" VSF_TRACE_CFG_LINEEND);
    while (fsm_rt_cpl != vsf_usart_disable(usart)) {
    }
    VSF_TEST_TRACE_DEBUG("usart_tx_fifo_irq:vsf_usart_fini" VSF_TRACE_CFG_LINEEND);
    vsf_usart_fini(usart);

    /* Warm re-init check: verify second init/enable/TX-FIFO-IRQ cycle completes cleanly. */
    uint32_t reinit_total = (total > cap.txfifo_depth) ? (uint32_t)cap.txfifo_depth * 2u : total;
    if (reinit_total > total) {
        reinit_total = total;
    }
    __vsf_test_usart_tx_fifo_irq_data.src       = buf;
    __vsf_test_usart_tx_fifo_irq_data.remaining = reinit_total;
    __vsf_test_usart_tx_fifo_irq_data.isr_count = 0;
    __vsf_test_usart_tx_fifo_irq_data.done      = false;

    err = vsf_usart_init(usart, &(vsf_usart_cfg_t){
        .mode     = (VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT
                  | VSF_USART_NO_PARITY    | VSF_USART_TX_ENABLE
                  | VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY) | custom_mode,
        .baudrate = baudrate,
        .isr      = { .handler_fn = __tx_fifo_isr, .target_ptr = NULL,
                      .prio       = VSF_TEST_USART_TX_FIFO_IRQ_PRIO },
    });
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_usart_enable(usart)) {
    }
    prefill_request = cap.txfifo_depth;
    if (prefill_request > __vsf_test_usart_tx_fifo_irq_data.remaining) {
        prefill_request = (uint_fast16_t)__vsf_test_usart_tx_fifo_irq_data.remaining;
    }
    wrote = vsf_usart_txfifo_write(usart, (void *)__vsf_test_usart_tx_fifo_irq_data.src, prefill_request);
    __vsf_test_usart_tx_fifo_irq_data.src       += wrote;
    __vsf_test_usart_tx_fifo_irq_data.remaining -= wrote;
    vsf_usart_irq_enable(usart, VSF_USART_IRQ_MASK_TX);
    for (uint32_t iter = 0; (iter < VSF_TEST_USART_TX_FIFO_IRQ_POLL_MAX_ITER) && !__vsf_test_usart_tx_fifo_irq_data.done; iter++) {
        vsf_test_delay_ms(1u);
    }
    VSF_TEST_ASSERT(__vsf_test_usart_tx_fifo_irq_data.done);
    VSF_TEST_ASSERT(__vsf_test_usart_tx_fifo_irq_data.isr_count > 0);
    while (fsm_rt_cpl != vsf_usart_disable(usart)) {
    }
    vsf_usart_fini(usart);

    VSF_TEST_TRACE_INFO("usart_tx_fifo_irq:pass (refill_target=%u isr=%lu total=%lu)" VSF_TRACE_CFG_LINEEND,
                        (unsigned)p->refill_target,
                        (unsigned long)__vsf_test_usart_tx_fifo_irq_data.isr_count,
                        (unsigned long)total);
}

#endif /* VSF_TEST_USART_TX_FIFO_IRQ_ENABLE == ENABLED */

/* EOF */


