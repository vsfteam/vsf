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

#include "vsf_test_spi_master_slave.h"

#if (VSF_TEST_SPI_MASTER_SLAVE_ENABLE == ENABLED) && (VSF_HAL_USE_SPI == ENABLED)

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __spi_master_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);
static void __spi_slave_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_test_spi_master_slave_params_t
    __vsf_test_spi_master_slave_params[VSF_TEST_SPI_MASTER_SLAVE_CASE_COUNT] = {
        VSF_TEST_SPI_MASTER_SLAVE_PARAMS_INIT,
    };

static vsf_test_spi_master_slave_data_t __vsf_test_spi_master_slave_data;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_spi_master_slave = {
    .name = "spi_master_slave",
    .tags = "hal,spi,pair,l1",
    .cap_req = "hal.spi_pair",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_SPI_MASTER_SLAVE_CASE_COUNT,
    .params_stride = sizeof(vsf_test_spi_master_slave_params_t),
    .timeout_ms = VSF_TEST_SPI_MASTER_SLAVE_SUITE_TIMEOUT_MS,
    .params_table = __vsf_test_spi_master_slave_params,
    .run_fn = vsf_test_spi_master_slave_run,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_spi_master_slave);

/*============================ IMPLEMENTATION ================================*/

static void __spi_master_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    vsf_test_spi_master_slave_data_t *data = (vsf_test_spi_master_slave_data_t *)target_ptr;
    if ((data != NULL) && ((irq_mask & VSF_SPI_IRQ_MASK_RX_CPL) != 0u)) {
        data->master_rx_cpl = true;
    }
}

static void __spi_slave_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    vsf_test_spi_master_slave_data_t *data = (vsf_test_spi_master_slave_data_t *)target_ptr;
    if ((data != NULL) && ((irq_mask & VSF_SPI_IRQ_MASK_RX_CPL) != 0u)) {
        data->slave_rx_cpl = true;
    }
}

void vsf_test_spi_master_slave_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_spi_master_slave_params_t *p = (const vsf_test_spi_master_slave_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);

    const vsf_test_spi_pair_t *pair = (const vsf_test_spi_pair_t *)test_inst->handle;
    VSF_TEST_ASSERT(pair->master != NULL);
    VSF_TEST_ASSERT(pair->slave != NULL);
    vsf_spi_t *master = pair->master;
    vsf_spi_t *slave = pair->slave;

    VSF_TEST_TRACE_INFO("spi_master_slave:start (case=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)case_idx);

    vsf_spi_capability_t master_cap = vsf_spi_capability(master);
    vsf_spi_capability_t slave_cap = vsf_spi_capability(slave);
    VSF_TEST_ASSERT((master_cap.irq_mask & VSF_SPI_IRQ_MASK_RX_CPL) != 0u);
    VSF_TEST_ASSERT((slave_cap.irq_mask & VSF_SPI_IRQ_MASK_RX_CPL) != 0u);

    uint32_t clock_hz = (uint32_t)vsf_test_param_get_int("clock_hz", (long)p->clock_hz);
    if ((master_cap.max_clock_hz > 0u) && (clock_hz > master_cap.max_clock_hz)) {
        clock_hz = master_cap.max_clock_hz;
    }
    if ((master_cap.min_clock_hz > 0u) && (clock_hz < master_cap.min_clock_hz)) {
        clock_hz = master_cap.min_clock_hz;
    }

    uint16_t data_len = p->data_len;
    if ((data_len == 0u) || (data_len > VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN)) {
        data_len = VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN;
    }

    uint32_t slave_cs_mode = slave_cap.support_hardware_cs ? VSF_SPI_CS_HARDWARE_MODE : VSF_SPI_CS_SOFTWARE_MODE;
    uint32_t master_cs_mode = master_cap.support_software_cs ? VSF_SPI_CS_SOFTWARE_MODE : VSF_SPI_CS_HARDWARE_MODE;

    vsf_err_t err = vsf_spi_init(slave, &(vsf_spi_cfg_t){
        .mode     = VSF_SPI_SLAVE | p->mode | VSF_SPI_MSB_FIRST | VSF_SPI_DATASIZE_8 | slave_cs_mode,
        .clock_hz = 0u,
        .isr      = {
            .handler_fn = __spi_slave_isr,
            .target_ptr = &__vsf_test_spi_master_slave_data,
            .prio       = VSF_TEST_SPI_MASTER_SLAVE_PRIO,
        },
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("spi_master_slave:slave init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    err = vsf_spi_init(master, &(vsf_spi_cfg_t){
        .mode     = VSF_SPI_MASTER | p->mode | VSF_SPI_MSB_FIRST | VSF_SPI_DATASIZE_8 | master_cs_mode,
        .clock_hz = clock_hz,
        .isr      = {
            .handler_fn = __spi_master_isr,
            .target_ptr = &__vsf_test_spi_master_slave_data,
            .prio       = VSF_TEST_SPI_MASTER_SLAVE_PRIO,
        },
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("spi_master_slave:master init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    while (fsm_rt_cpl != vsf_spi_enable(slave)) {
    }
    while (fsm_rt_cpl != vsf_spi_enable(master)) {
    }

    vsf_spi_irq_enable(slave, VSF_SPI_IRQ_MASK_RX_CPL);
    vsf_spi_irq_enable(master, VSF_SPI_IRQ_MASK_RX_CPL);

    uint32_t frames = (uint32_t)vsf_test_param_get_int("frames", VSF_TEST_SPI_MASTER_SLAVE_FRAMES);
    if (frames == 0u) {
        frames = 1u;
    }

    for (uint32_t f = 0u; f < frames; f++) {
        uint16_t frame_len = (uint16_t)(data_len - (uint16_t)((f * 3u) % (data_len > 8u ? (data_len - 4u) : 1u)));
        if (frame_len == 0u) {
            frame_len = 1u;
        }

        for (uint16_t i = 0u; i < frame_len; i++) {
            __vsf_test_spi_master_slave_data.master_tx[i] = (uint8_t)(0xA0u ^ ((f * 17u) + i));
            __vsf_test_spi_master_slave_data.slave_tx[i] = (uint8_t)(0x55u + (f * 13u) + i);
        }
        memset(__vsf_test_spi_master_slave_data.master_rx, 0, frame_len);
        memset(__vsf_test_spi_master_slave_data.slave_rx, 0, frame_len);

        __vsf_test_spi_master_slave_data.slave_rx_cpl = false;
        __vsf_test_spi_master_slave_data.master_rx_cpl = false;

        err = vsf_spi_request_transfer(slave, __vsf_test_spi_master_slave_data.slave_tx,
                                       __vsf_test_spi_master_slave_data.slave_rx, frame_len);
        VSF_TEST_ASSERT_ERR_NONE(err);

        if (master_cs_mode == VSF_SPI_CS_SOFTWARE_MODE) {
            err = vsf_spi_cs_active(master, 0u);
            VSF_TEST_ASSERT_ERR_NONE(err);
        }

        err = vsf_spi_request_transfer(master, __vsf_test_spi_master_slave_data.master_tx,
                                       __vsf_test_spi_master_slave_data.master_rx, frame_len);
        VSF_TEST_ASSERT_ERR_NONE(err);

        VSF_TEST_WAIT_UNTIL(
            __vsf_test_spi_master_slave_data.master_rx_cpl && __vsf_test_spi_master_slave_data.slave_rx_cpl,
            VSF_TEST_SPI_MASTER_SLAVE_TIMEOUT_MS);

        if (master_cs_mode == VSF_SPI_CS_SOFTWARE_MODE) {
            err = vsf_spi_cs_inactive(master, 0u);
            VSF_TEST_ASSERT_ERR_NONE(err);
        }

        uint_fast32_t m_sent = 0u;
        uint_fast32_t m_recv = 0u;
        uint_fast32_t s_sent = 0u;
        uint_fast32_t s_recv = 0u;
        vsf_spi_get_transferred_count(master, &m_sent, &m_recv);
        vsf_spi_get_transferred_count(slave, &s_sent, &s_recv);
        VSF_TEST_ASSERT_EQ(m_sent, (uint32_t)frame_len);
        VSF_TEST_ASSERT_EQ(m_recv, (uint32_t)frame_len);
        VSF_TEST_ASSERT_EQ(s_sent, (uint32_t)frame_len);
        VSF_TEST_ASSERT_EQ(s_recv, (uint32_t)frame_len);

        VSF_TEST_ASSERT_MEM_EQ(__vsf_test_spi_master_slave_data.slave_rx, __vsf_test_spi_master_slave_data.master_tx,
                               frame_len);
        VSF_TEST_ASSERT_MEM_EQ(__vsf_test_spi_master_slave_data.master_rx, __vsf_test_spi_master_slave_data.slave_tx,
                               frame_len);
    }

    vsf_spi_irq_disable(master, VSF_SPI_IRQ_MASK_RX_CPL);
    vsf_spi_irq_disable(slave, VSF_SPI_IRQ_MASK_RX_CPL);
    while (fsm_rt_cpl != vsf_spi_disable(master)) {
    }
    while (fsm_rt_cpl != vsf_spi_disable(slave)) {
    }
    vsf_spi_fini(master);
    vsf_spi_fini(slave);

    VSF_TEST_METRIC("spi_pair_frames", "%u", (unsigned)frames);
    VSF_TEST_TRACE_INFO("spi_master_slave:pass (frames=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)frames);
}

#endif /* (VSF_TEST_SPI_MASTER_SLAVE_ENABLE == ENABLED) && (VSF_HAL_USE_SPI == ENABLED) */
/* EOF */
