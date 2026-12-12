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

#include "vsf_test_usart_request_tx_irq.h"

/*============================ EMBEDDED SUITE ==============================*/

#if VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE == ENABLED

static const vsf_test_usart_request_tx_irq_params_t __vsf_test_usart_request_tx_irq_params[VSF_TEST_USART_REQUEST_TX_IRQ_CASE_COUNT] = {
    VSF_TEST_USART_REQUEST_TX_IRQ_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_usart_request_tx_irq = {
    .name          = "usart_request_tx_irq",
    .tags          = "hal,usart,irq,l1",
    .cap_req       = "hal.usart",
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = VSF_TEST_USART_REQUEST_TX_IRQ_CASE_COUNT,
    .params_stride = sizeof(vsf_test_usart_request_tx_irq_params_t),
    .timeout_ms    = VSF_TEST_USART_REQUEST_TX_IRQ_SUITE_TIMEOUT_MS,
    .params_table  = __vsf_test_usart_request_tx_irq_params,
    .run_fn        = vsf_test_usart_request_tx_irq_run,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usart_request_tx_irq);

#endif

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE == ENABLED

static vsf_test_usart_request_tx_irq_data_t __vsf_test_usart_request_tx_irq_data;

/*============================ IMPLEMENTATION ================================*/

static void __req_tx_isr(void *target, vsf_usart_t *usart, vsf_usart_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target);
    VSF_UNUSED_PARAM(usart);
    __vsf_test_usart_request_tx_irq_data.req_tx_irq_count++;
    if (irq_mask & VSF_USART_IRQ_MASK_TX_CPL) {
        __vsf_test_usart_request_tx_irq_data.req_tx_cpl = true;
    }
}

void vsf_test_usart_request_tx_irq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_usart_request_tx_irq_params_t *p = (const vsf_test_usart_request_tx_irq_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_usart_t *usart = (vsf_usart_t *)test_inst->handle;

    VSF_TEST_TRACE_INFO("usart_request_tx_irq:start (case=%u)" VSF_TRACE_CFG_LINEEND,
                        (unsigned)case_idx);

    vsf_usart_capability_t cap = vsf_usart_capability(usart);
    uint32_t total = (uint32_t)cap.txfifo_depth * p->refill_target;
    if (total < 32) {
        total = 32;
    }
    static uint8_t buf[VSF_TEST_USART_REQUEST_TX_IRQ_BUF_SIZE];
    if (total > sizeof(buf)) {
        total = sizeof(buf);
    }
    static const uint8_t MARKER[] = { 0xAA, 0x55, 0xA5, 0x5A };
    for (uint32_t i = 0; i < total; i++) {
        buf[i] = (i < sizeof(MARKER)) ? MARKER[i] : (uint8_t)(i & 0xFF);
    }

    /* Per-case state in suite: must be re-initialised before each run. */
    __vsf_test_usart_request_tx_irq_data.req_tx_cpl       = false;
    __vsf_test_usart_request_tx_irq_data.req_tx_irq_count = 0;

    uint32_t baudrate = (uint32_t)vsf_test_param_get_int("baudrate",
                                                          VSF_TEST_USART_REQUEST_TX_IRQ_DEFAULT_BAUDRATE);
    uint32_t timeout_ms = (total * 10000 / baudrate) + 500;
    uint32_t custom_mode = (uint32_t)vsf_test_param_get_int("custom_mode", 0);
    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:init (%lu baud, custom=0x%lx)" VSF_TRACE_CFG_LINEEND,
                         (unsigned long)baudrate, (unsigned long)custom_mode);
    vsf_err_t err = vsf_usart_init(usart, &(vsf_usart_cfg_t){
        .mode     = (VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT
                  | VSF_USART_NO_PARITY    | VSF_USART_TX_ENABLE
                  | VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY) | custom_mode,
        .baudrate = baudrate,
        .isr      = { .handler_fn = __req_tx_isr, .target_ptr = NULL,
                      .prio       = VSF_TEST_USART_REQUEST_TX_IRQ_PRIO },
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("usart_request_tx_irq:vsf_usart_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:enable" VSF_TRACE_CFG_LINEEND);
    while (fsm_rt_cpl != vsf_usart_enable(usart)) {
    }
    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:irq_enable" VSF_TRACE_CFG_LINEEND);
    vsf_usart_irq_enable(usart, VSF_USART_IRQ_MASK_TX_CPL);

    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:request_tx (total=%lu)" VSF_TRACE_CFG_LINEEND,
                         (unsigned long)total);
    err = vsf_usart_request_tx(usart, buf, total);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("usart_request_tx_irq:vsf_usart_request_tx failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:waiting for tx_cpl" VSF_TRACE_CFG_LINEEND);
    VSF_TEST_WAIT_UNTIL(__vsf_test_usart_request_tx_irq_data.req_tx_cpl, timeout_ms);
    VSF_TEST_ASSERT(__vsf_test_usart_request_tx_irq_data.req_tx_cpl);
    int_fast32_t cnt = vsf_usart_get_tx_count(usart);
    if (cnt != (int_fast32_t)total) {
        VSF_TEST_TRACE_ERROR("usart_request_tx_irq:tx_count mismatch (expected=%ld got=%ld)" VSF_TRACE_CFG_LINEEND,
                             (long)total, (long)cnt);
    }
    VSF_TEST_ASSERT(cnt == (int_fast32_t)total);
    VSF_TEST_TRACE_INFO("usart_request_tx_irq:irq=%lu count=%ld" VSF_TRACE_CFG_LINEEND,
                        (unsigned long)__vsf_test_usart_request_tx_irq_data.req_tx_irq_count, (long)cnt);

    /* TX_CPL means all data is in the TX FIFO, not that the wire is idle.
     * Poll status until TX FIFO empty and shift register idle before disable,
     * otherwise the last bytes may be truncated on the physical line. */
    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:waiting for tx idle" VSF_TRACE_CFG_LINEEND);
    vsf_usart_status_t status;
    do {
        status = vsf_usart_status(usart);
    } while (status.is_busy);

    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:disable" VSF_TRACE_CFG_LINEEND);
    while (fsm_rt_cpl != vsf_usart_disable(usart)) {
    }
    VSF_TEST_TRACE_DEBUG("usart_request_tx_irq:fini" VSF_TRACE_CFG_LINEEND);
    vsf_usart_fini(usart);

    VSF_TEST_TRACE_INFO("usart_request_tx_irq:pass" VSF_TRACE_CFG_LINEEND);
}

#endif /* VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE == ENABLED */

/* EOF */

