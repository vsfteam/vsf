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

#include "vsf_test_mixed_load_common.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#if VSF_HAL_USE_DMA == ENABLED
static void __vsf_test_mixed_load_dma_isr(void *target, vsf_dma_t *dma_ptr, int8_t channel, vsf_dma_irq_mask_t mask)
{
    VSF_UNUSED_PARAM(dma_ptr);
    VSF_UNUSED_PARAM(channel);
    vsf_test_mixed_load_state_t *state = (vsf_test_mixed_load_state_t *)target;
    if ((state != NULL) && ((mask & VSF_DMA_IRQ_MASK_CPL) != 0u)) {
        (void)vsf_eda_post_evt(&state->periph_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_DMA_CPL);
    }
}
#endif

#if __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK
static void __vsf_test_mixed_load_usart_isr(void *target, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t mask)
{
    VSF_UNUSED_PARAM(usart_ptr);
    vsf_test_mixed_load_state_t *state = (vsf_test_mixed_load_state_t *)target;
    if (state == NULL) {
        return;
    }
    if ((mask & VSF_USART_IRQ_MASK_TX_CPL) != 0u) {
        (void)vsf_eda_post_evt(&state->periph_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_USART_TX);
    }
    if ((mask & VSF_USART_IRQ_MASK_RX_CPL) != 0u) {
        (void)vsf_eda_post_evt(&state->periph_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_USART_RX);
    }
}
#endif

#if VSF_HAL_USE_SPI == ENABLED
static void __vsf_test_mixed_load_spi_isr(void *target, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    VSF_UNUSED_PARAM(spi_ptr);
    vsf_test_mixed_load_state_t *state = (vsf_test_mixed_load_state_t *)target;
    if ((state != NULL) && ((mask & VSF_SPI_IRQ_MASK_CPL) != 0u)) {
        (void)vsf_eda_post_evt(&state->periph_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_SPI_CPL);
    }
}
#endif

bool __vsf_test_mixed_load_periph_setup(vsf_test_mixed_load_state_t *state)
{
#if VSF_HAL_USE_DMA == ENABLED
    const vsf_test_inst_t *dma_inst = __vsf_test_mixed_load_find_inst(state->runner, "hal.dma");
    if (dma_inst != NULL) {
        vsf_dma_t *dma = (vsf_dma_t *)dma_inst->handle;
        __vsf_test_mixed_load_hw_cfg(state->runner, dma_inst, true);
        vsf_dma_cfg_t cfg = {
            .prio = vsf_arch_prio_0,
        };
        if (vsf_dma_init(dma, &cfg) == VSF_ERR_NONE) {
            vsf_dma_channel_hint_t hint = {
                .channel = -1,
                .prio = vsf_arch_prio_0,
            };
            if (vsf_dma_channel_acquire(dma, &hint) == VSF_ERR_NONE) {
                vsf_dma_channel_cfg_t ch_cfg = {
                    .mode = VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT |
                            VSF_DMA_SRC_WIDTH_BYTE_1 | VSF_DMA_DST_WIDTH_BYTE_1,
                    .isr = {
                        .handler_fn = __vsf_test_mixed_load_dma_isr,
                        .target_ptr = state,
                    },
                    .irq_mask = VSF_DMA_IRQ_MASK_CPL,
                    .prio = vsf_arch_prio_0,
                };
                if (vsf_dma_channel_config(dma, (uint8_t)hint.channel, &ch_cfg) == VSF_ERR_NONE) {
                    state->periph_inst = dma_inst;
                    state->periph_kind = VSF_TEST_MIXED_LOAD_PERIPH_DMA;
                    state->dma_ch = (uint8_t)hint.channel;
                    state->dma_acquired = true;
                    state->periph_inited = true;
                    return true;
                }
                vsf_dma_channel_release(dma, (uint8_t)hint.channel);
            }
            vsf_dma_fini(dma);
        }
        __vsf_test_mixed_load_hw_cfg(state->runner, dma_inst, false);
    }
#endif

#if __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK
    const vsf_test_inst_t *usart_inst = __vsf_test_mixed_load_find_inst(state->runner, "hal.usart");
    if (usart_inst != NULL) {
        vsf_usart_t *usart = (vsf_usart_t *)usart_inst->handle;
        __vsf_test_mixed_load_hw_cfg(state->runner, usart_inst, true);
        vsf_usart_cfg_t ucfg = {
            .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT | VSF_USART_NO_HWCONTROL |
                    VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
            .baudrate = VSF_TEST_MIXED_LOAD_USART_BAUD,
            .rx_timeout = 2u,
            .isr = {
                .handler_fn = __vsf_test_mixed_load_usart_isr,
                .target_ptr = state,
                .prio = vsf_arch_prio_0,
            },
        };
        if (vsf_usart_init(usart, &ucfg) == VSF_ERR_NONE) {
            while (vsf_usart_enable(usart) != fsm_rt_cpl) {
            }
            bool lb_en = true;
            if (vsf_usart_ctrl(usart, VSF_HW_USART_CTRL_SET_LOOPBACK, &lb_en) == VSF_ERR_NONE) {
                vsf_usart_irq_enable(usart, VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);
                state->periph_inst = usart_inst;
                state->periph_kind = VSF_TEST_MIXED_LOAD_PERIPH_USART;
                state->periph_inited = true;
                return true;
            }
            while (vsf_usart_disable(usart) != fsm_rt_cpl) {
            }
            vsf_usart_fini(usart);
        }
        __vsf_test_mixed_load_hw_cfg(state->runner, usart_inst, false);
    }
#endif

#if VSF_HAL_USE_SPI == ENABLED
    const vsf_test_inst_t *spi_inst = __vsf_test_mixed_load_find_inst(state->runner, "hal.spi");
    if (spi_inst != NULL) {
        vsf_spi_t *spi = (vsf_spi_t *)spi_inst->handle;
        __vsf_test_mixed_load_hw_cfg(state->runner, spi_inst, true);
        vsf_spi_cfg_t scfg = {
            .mode = VSF_SPI_MASTER | VSF_SPI_MSB_FIRST | VSF_SPI_MODE_0 | VSF_SPI_CS_SOFTWARE_MODE | VSF_SPI_DATASIZE_8,
            .clock_hz = VSF_TEST_MIXED_LOAD_SPI_HZ,
            .isr = {
                .handler_fn = __vsf_test_mixed_load_spi_isr,
                .target_ptr = state,
                .prio = vsf_arch_prio_0,
            },
        };
        if (vsf_spi_init(spi, &scfg) == VSF_ERR_NONE) {
            while (vsf_spi_enable(spi) != fsm_rt_cpl) {
            }
            vsf_spi_irq_enable(spi, VSF_SPI_IRQ_MASK_CPL);
            state->periph_inst = spi_inst;
            state->periph_kind = VSF_TEST_MIXED_LOAD_PERIPH_SPI;
            state->periph_inited = true;
            return true;
        }
        __vsf_test_mixed_load_hw_cfg(state->runner, spi_inst, false);
    }
#endif

    return false;
}

void __vsf_test_mixed_load_periph_teardown(vsf_test_mixed_load_state_t *state)
{
    if (!state->periph_inited || (state->periph_inst == NULL)) {
        return;
    }

    switch (state->periph_kind) {
#if VSF_HAL_USE_DMA == ENABLED
    case VSF_TEST_MIXED_LOAD_PERIPH_DMA: {
        vsf_dma_t *dma = (vsf_dma_t *)state->periph_inst->handle;
        if (state->periph_inflight) {
            (void)vsf_dma_channel_cancel(dma, state->dma_ch);
            state->periph_inflight = false;
        }
        if (state->dma_acquired) {
            vsf_dma_channel_release(dma, state->dma_ch);
            state->dma_acquired = false;
        }
        vsf_dma_fini(dma);
        break;
    }
#endif
#if __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK
    case VSF_TEST_MIXED_LOAD_PERIPH_USART: {
        vsf_usart_t *usart = (vsf_usart_t *)state->periph_inst->handle;
        if (state->periph_inflight) {
            (void)vsf_usart_cancel_rx(usart);
            (void)vsf_usart_cancel_tx(usart);
            state->periph_inflight = false;
        }
        bool lb_en = false;
        (void)vsf_usart_ctrl(usart, VSF_HW_USART_CTRL_SET_LOOPBACK, &lb_en);
        vsf_usart_irq_disable(usart, VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);
        while (vsf_usart_disable(usart) != fsm_rt_cpl) {
        }
        vsf_usart_fini(usart);
        break;
    }
#endif
#if VSF_HAL_USE_SPI == ENABLED
    case VSF_TEST_MIXED_LOAD_PERIPH_SPI: {
        vsf_spi_t *spi = (vsf_spi_t *)state->periph_inst->handle;
        if (state->periph_inflight) {
            (void)vsf_spi_cancel_transfer(spi);
            (void)vsf_spi_cs_inactive(spi, 0u);
            state->periph_inflight = false;
        }
        vsf_spi_irq_disable(spi, VSF_SPI_IRQ_MASK_CPL);
        while (vsf_spi_disable(spi) != fsm_rt_cpl) {
        }
        vsf_spi_fini(spi);
        break;
    }
#endif
    default:
        break;
    }

    __vsf_test_mixed_load_hw_cfg(state->runner, state->periph_inst, false);
    state->periph_inited = false;
}

static bool __vsf_test_mixed_load_periph_kick(vsf_test_mixed_load_state_t *state)
{
    if (!state->periph_inited || state->periph_inflight || state->periph_stopping) {
        return false;
    }

    __vsf_test_mixed_load_fill_xfer(state, state->periph_xfers + 1u);

    switch (state->periph_kind) {
#if VSF_HAL_USE_DMA == ENABLED
    case VSF_TEST_MIXED_LOAD_PERIPH_DMA: {
        vsf_dma_t *dma = (vsf_dma_t *)state->periph_inst->handle;
        state->periph_inflight = true;
        if (vsf_dma_channel_start(dma, state->dma_ch, (vsf_dma_addr_t)state->periph_tx_buf,
                                  (vsf_dma_addr_t)state->periph_rx_buf, VSF_TEST_MIXED_LOAD_XFER_LEN) != VSF_ERR_NONE) {
            state->periph_inflight = false;
            state->periph_err++;
            return false;
        }
        return true;
    }
#endif
#if __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK
    case VSF_TEST_MIXED_LOAD_PERIPH_USART: {
        vsf_usart_t *usart = (vsf_usart_t *)state->periph_inst->handle;
        state->usart_tx_cpl = false;
        state->usart_rx_cpl = false;
        state->periph_inflight = true;
        if (vsf_usart_request_rx(usart, state->periph_rx_buf, VSF_TEST_MIXED_LOAD_XFER_LEN) != VSF_ERR_NONE) {
            state->periph_inflight = false;
            state->periph_err++;
            return false;
        }
        if (vsf_usart_request_tx(usart, state->periph_tx_buf, VSF_TEST_MIXED_LOAD_XFER_LEN) != VSF_ERR_NONE) {
            (void)vsf_usart_cancel_rx(usart);
            state->periph_inflight = false;
            state->periph_err++;
            return false;
        }
        return true;
    }
#endif
#if VSF_HAL_USE_SPI == ENABLED
    case VSF_TEST_MIXED_LOAD_PERIPH_SPI: {
        vsf_spi_t *spi = (vsf_spi_t *)state->periph_inst->handle;
        state->periph_inflight = true;
        if (vsf_spi_cs_active(spi, 0u) != VSF_ERR_NONE) {
            state->periph_inflight = false;
            state->periph_err++;
            return false;
        }
        if (vsf_spi_request_transfer(spi, state->periph_tx_buf, state->periph_rx_buf, VSF_TEST_MIXED_LOAD_XFER_LEN) !=
            VSF_ERR_NONE) {
            (void)vsf_spi_cs_inactive(spi, 0u);
            state->periph_inflight = false;
            state->periph_err++;
            return false;
        }
        return true;
    }
#endif
    default:
        return false;
    }
}

void __vsf_test_mixed_load_periph_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    vsf_test_mixed_load_state_t *state = &__vsf_test_mixed_load_state;

    if (evt == VSF_EVT_INIT) {
        __vsf_test_mixed_load_sample_stack(state);
        if (!__vsf_test_mixed_load_periph_kick(state)) {
            state->periph_stopped = true;
            (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
            vsf_eda_return();
        }
        return;
    }

    if (evt == VSF_TEST_MIXED_LOAD_EVT_STOP) {
        state->periph_stopping = true;
        if (!state->periph_inflight) {
            (void)__vsf_teda_cancel_timer(&state->periph_teda);
            state->periph_stopped = true;
            (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
            vsf_eda_return();
        }
        return;
    }

    if (evt == VSF_EVT_TIMER) {
        if (state->periph_stopping) {
            if (!state->periph_inflight) {
                state->periph_stopped = true;
                (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
                vsf_eda_return();
            }
            return;
        }
        (void)__vsf_test_mixed_load_periph_kick(state);
        return;
    }

    bool xfer_cpl = false;
    bool check_rx = true;

#if VSF_HAL_USE_DMA == ENABLED
    if (evt == VSF_TEST_MIXED_LOAD_EVT_DMA_CPL) {
        xfer_cpl = true;
        check_rx = true;
    }
#endif
#if __VSF_TEST_MIXED_LOAD_HAS_USART_LOOPBACK
    if (evt == VSF_TEST_MIXED_LOAD_EVT_USART_TX) {
        state->usart_tx_cpl = true;
        if (state->usart_rx_cpl) {
            xfer_cpl = true;
            check_rx = true;
        }
    } else if (evt == VSF_TEST_MIXED_LOAD_EVT_USART_RX) {
        state->usart_rx_cpl = true;
        if (state->usart_tx_cpl) {
            xfer_cpl = true;
            check_rx = true;
        }
    }
#endif
#if VSF_HAL_USE_SPI == ENABLED
    if (evt == VSF_TEST_MIXED_LOAD_EVT_SPI_CPL) {
        vsf_spi_t *spi = (vsf_spi_t *)state->periph_inst->handle;
        if (vsf_spi_cs_inactive(spi, 0u) != VSF_ERR_NONE) {
            state->periph_err++;
        }
        uint_fast32_t tx_cnt = 0u;
        uint_fast32_t rx_cnt = 0u;
        vsf_spi_get_transferred_count(spi, &tx_cnt, &rx_cnt);
        if ((tx_cnt != VSF_TEST_MIXED_LOAD_XFER_LEN) || (rx_cnt != VSF_TEST_MIXED_LOAD_XFER_LEN)) {
            state->periph_err++;
        }
        xfer_cpl = true;
        check_rx = false;
    }
#endif

    if (xfer_cpl) {
        __vsf_test_mixed_load_sample_stack(state);
        state->periph_inflight = false;
        if (!__vsf_test_mixed_load_verify_xfer(state, check_rx)) {
            state->periph_err++;
        }
        state->periph_xfers++;

        if (state->periph_stopping) {
            (void)__vsf_teda_cancel_timer(&state->periph_teda);
            state->periph_stopped = true;
            (void)vsf_eda_post_evt(&state->timer_teda.use_as__vsf_eda_t, VSF_TEST_MIXED_LOAD_EVT_WKR_DONE);
            vsf_eda_return();
            return;
        }

        if ((state->periph_kind == VSF_TEST_MIXED_LOAD_PERIPH_DMA) || ((state->periph_xfers & 0x3u) == 0u)) {
            (void)vsf_teda_set_timer_ex(&state->periph_teda,
                                        vsf_systimer_ms_to_tick(VSF_TEST_MIXED_LOAD_PERIPH_PACE_MS));
        } else {
            (void)__vsf_test_mixed_load_periph_kick(state);
        }
    }
}

#else

typedef int __vsf_test_mixed_load_periph_unused_t;

#endif /* (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == \
          ENABLED) */
