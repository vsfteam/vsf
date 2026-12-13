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

#include "vsf_test_spi_loopback.h"

/*============================ EMBEDDED SUITE ==============================*/

#if (VSF_TEST_SPI_LOOPBACK_ENABLE == ENABLED) && (VSF_HAL_USE_SPI == ENABLED)

static const vsf_test_spi_loopback_params_t __vsf_test_spi_loopback_params[VSF_TEST_SPI_LOOPBACK_CASE_COUNT] = {
    VSF_TEST_SPI_LOOPBACK_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_spi_loopback = {
    .name = "spi_loopback",
    .tags = "hal,spi,l1",
    .cap_req = "hal.spi",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_SPI_LOOPBACK_CASE_COUNT,
    .params_stride = sizeof(vsf_test_spi_loopback_params_t),
    .timeout_ms = VSF_TEST_SPI_LOOPBACK_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_spi_loopback_params,
    .run_fn = vsf_test_spi_loopback_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_spi_loopback);

/*============================ IMPLEMENTATION ================================*/

void vsf_test_spi_loopback_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_spi_loopback_params_t *p = (const vsf_test_spi_loopback_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_spi_t *spi = (vsf_spi_t *)test_inst->handle;

    VSF_TEST_TRACE_INFO("spi_loopback:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    uint16_t data_len = p->data_len;
    if ((data_len == 0u) || (data_len > VSF_TEST_SPI_LOOPBACK_MAX_DATA_LEN)) {
        data_len = VSF_TEST_SPI_LOOPBACK_MAX_DATA_LEN;
    }

    vsf_spi_capability_t cap = vsf_spi_capability(spi);
    VSF_TEST_ASSERT(cap.max_clock_hz > 0u);
    VSF_TEST_ASSERT(cap.max_clock_hz >= cap.min_clock_hz);

    vsf_err_t err = vsf_spi_init(spi, &(vsf_spi_cfg_t){
                                          .mode = VSF_SPI_MASTER | p->mode | VSF_SPI_DATASIZE_8,
                                          .clock_hz = p->clock_hz,
                                          .isr = { NULL, NULL, VSF_TEST_SPI_LOOPBACK_PRIO },
                                      });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("spi_loopback:vsf_spi_init failed (err=%d) (mode=0x%x clock_hz=%lu)" VSF_TRACE_CFG_LINEEND,
                             (int)err, (unsigned)(VSF_SPI_MASTER | p->mode | VSF_SPI_DATASIZE_8),
                             (unsigned long)p->clock_hz);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_spi_enable(spi)) {
    }

    uint8_t tx_buf[VSF_TEST_SPI_LOOPBACK_MAX_DATA_LEN];
    uint8_t rx_buf[VSF_TEST_SPI_LOOPBACK_MAX_DATA_LEN] = { 0 };

    for (uint16_t i = 0; i < data_len; i++) {
        tx_buf[i] = (uint8_t)(VSF_TEST_SPI_LOOPBACK_PATTERN_BYTE + i);
    }

    vsf_spi_cs_active(spi, 0);

    uint_fast32_t tx_offset = 0, rx_offset = 0;
    vsf_spi_fifo_transfer(spi, tx_buf, &tx_offset, rx_buf, &rx_offset, data_len);

    vsf_spi_cs_inactive(spi, 0);

    bool match = true;
    for (uint16_t i = 0; i < data_len; i++) {
        if (rx_buf[i] != tx_buf[i]) {
            VSF_TEST_TRACE_ERROR(
                "spi_loopback:data mismatch at offset=%u (expected=0x%02x actual=0x%02x)" VSF_TRACE_CFG_LINEEND,
                (unsigned)i, tx_buf[i], rx_buf[i]);
            match = false;
            break;
        }
    }

    while (fsm_rt_cpl != vsf_spi_disable(spi)) {
    }
    vsf_spi_fini(spi);
    VSF_TEST_ASSERT(match);

    /* Warm re-init check: inverted pattern must loop back cleanly with no stale FIFO residue. */
    for (uint16_t i = 0; i < data_len; i++) {
        tx_buf[i] = (uint8_t)(~tx_buf[i]);
        rx_buf[i] = 0u;
    }
    err = vsf_spi_init(spi, &(vsf_spi_cfg_t){
                                .mode = VSF_SPI_MASTER | p->mode | VSF_SPI_DATASIZE_8,
                                .clock_hz = p->clock_hz,
                                .isr = { NULL, NULL, VSF_TEST_SPI_LOOPBACK_PRIO },
                            });
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_spi_enable(spi)) {
    }
    vsf_spi_cs_active(spi, 0);
    tx_offset = 0;
    rx_offset = 0;
    vsf_spi_fifo_transfer(spi, tx_buf, &tx_offset, rx_buf, &rx_offset, data_len);
    vsf_spi_cs_inactive(spi, 0);
    for (uint16_t i = 0; i < data_len; i++) {
        if (rx_buf[i] != tx_buf[i]) {
            VSF_TEST_TRACE_ERROR(
                "spi_loopback:warm re-init mismatch at offset=%u (expected=0x%02x actual=0x%02x)" VSF_TRACE_CFG_LINEEND,
                (unsigned)i, tx_buf[i], rx_buf[i]);
            match = false;
            break;
        }
    }
    while (fsm_rt_cpl != vsf_spi_disable(spi)) {
    }
    vsf_spi_fini(spi);

    VSF_TEST_ASSERT(match);
    VSF_TEST_TRACE_INFO("spi_loopback:pass" VSF_TRACE_CFG_LINEEND);
}

#endif /* (VSF_TEST_SPI_LOOPBACK_ENABLE == ENABLED) && (VSF_HAL_USE_SPI == ENABLED) */
/* EOF */
