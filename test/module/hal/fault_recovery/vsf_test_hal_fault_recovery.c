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

#include "hal/vsf_hal.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#if (VSF_USE_TEST == ENABLED) && (VSF_HAL_USE_I2C == ENABLED) && (VSF_HAL_USE_GPIO == ENABLED) &&                     \
    (VSF_HAL_USE_SPI == ENABLED) && (VSF_HAL_USE_USART == ENABLED)

/*============================ MACROS ========================================*/

#define MOCK_I2C_SCL_PIN_IDX     0u
#define MOCK_I2C_SDA_PIN_IDX     1u
#define MOCK_I2C_SCL_PIN_MASK    (1u << MOCK_I2C_SCL_PIN_IDX)
#define MOCK_I2C_SDA_PIN_MASK    (1u << MOCK_I2C_SDA_PIN_IDX)
#define MOCK_I2C_SLAVE_ADDR      0x50u
#define MOCK_I2C_MEM_SIZE        32u
#define MOCK_DMA_BUF_SIZE        64u

/*============================ TYPES =========================================*/

/* --- Shared open-drain I2C physical wire model --- */

typedef struct mock_i2c_wire_t {
    bool     scl_master_low;
    bool     sda_master_low;
    bool     sda_slave_hold;
    uint32_t slave_hold_clocks_left;
    uint32_t scl_rising_edges;
    bool     prev_scl_high;
    bool     prev_sda_high;
    bool     stop_detected;
    bool     start_detected;
    bool     bus_busy;
    bool     inject_addr_nack;
    uint32_t inject_arlo_after_bytes;
    uint8_t  slave_mem[MOCK_I2C_MEM_SIZE];
    uint16_t slave_mem_len;
} mock_i2c_wire_t;

/* --- Mock GPIO driving SCL/SDA pins on the shared wire --- */

typedef struct mock_i2c_gpio_t {
    vsf_gpio_t          use_as__vsf_gpio_t;
    mock_i2c_wire_t    *wire;
    vsf_gpio_pin_mask_t dir_out_mask;
    vsf_gpio_pin_mask_t out_reg;
    vsf_gpio_cfg_t      pin_cfgs[2];
} mock_i2c_gpio_t;

/* --- Mock I2C controller with fault injection & handle tracking --- */

typedef struct mock_i2c_ctrl_t {
    vsf_i2c_t         use_as__vsf_i2c_t;
    mock_i2c_wire_t  *wire;
    vsf_i2c_cfg_t     cfg;
    bool              initialized;
    bool              enabled;
    bool              busy;
    uint32_t          open_handles;
    uint32_t          bus_owner_id;
    uint32_t          next_owner_seq;
    vsf_i2c_irq_mask_t irq_en;
    vsf_i2c_irq_mask_t irq_pending;
    uint16_t          xfer_addr;
    vsf_i2c_cmd_t     xfer_cmd;
    uint16_t          xfer_count;
    uint16_t          xfer_done;
    uint8_t          *xfer_buf;
    bool              xfer_active;
} mock_i2c_ctrl_t;

/* --- Mock SPI DMA controller with incremental progress & cancel --- */

typedef struct mock_spi_dma_t {
    vsf_spi_t          use_as__vsf_spi_t;
    vsf_spi_cfg_t      cfg;
    bool               initialized;
    bool               enabled;
    bool               cs_active;
    bool               xfer_active;
    bool               cancel_pending;
    vsf_spi_irq_mask_t irq_en;
    vsf_spi_irq_mask_t irq_pending;
    const uint8_t     *tx_buf;
    uint8_t           *rx_buf;
    uint32_t           total_count;
    uint32_t           transferred;
    uint8_t            xor_loopback_seed;
} mock_spi_dma_t;

/* --- Mock USART DMA controller with incremental progress & cancel --- */

typedef struct mock_usart_dma_t {
    vsf_usart_t          use_as__vsf_usart_t;
    vsf_usart_cfg_t      cfg;
    bool                 initialized;
    bool                 enabled;
    vsf_usart_irq_mask_t irq_en;
    vsf_usart_irq_mask_t irq_pending;
    bool                 tx_active;
    const uint8_t       *tx_buf;
    uint32_t             tx_total;
    uint32_t             tx_done;
    bool                 rx_active;
    uint8_t             *rx_buf;
    uint32_t             rx_total;
    uint32_t             rx_done;
    uint8_t              wire_fifo[MOCK_DMA_BUF_SIZE * 2u];
    uint32_t             wire_head;
    uint32_t             wire_count;
} mock_usart_dma_t;

typedef struct fault_i2c_cb_log_t {
    uint32_t           irq_count;
    vsf_i2c_irq_mask_t accum_mask;
    vsf_i2c_irq_mask_t last_mask;
} fault_i2c_cb_log_t;

typedef struct fault_spi_cb_log_t {
    uint32_t           cpl_count;
    uint32_t           tx_cpl_count;
    uint32_t           err_count;
    vsf_spi_irq_mask_t accum_mask;
    bool               saw_busy_during_cb;
} fault_spi_cb_log_t;

typedef struct fault_usart_cb_log_t {
    uint32_t             tx_cpl_count;
    uint32_t             rx_cpl_count;
    vsf_usart_irq_mask_t accum_mask;
    bool                 saw_tx_busy_in_cb;
    bool                 saw_rx_busy_in_cb;
} fault_usart_cb_log_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_fault_recovery_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst,
                                              const char *kv);

/*============================ IMPLEMENTATION: MOCK GPIO =====================*/

static void __mock_wire_sample_lines(mock_i2c_wire_t *w)
{
    bool scl_high = !w->scl_master_low;
    bool sda_high = !w->sda_master_low && !w->sda_slave_hold;

    if (!w->prev_scl_high && scl_high) {
        w->scl_rising_edges++;
        if (w->sda_slave_hold && (w->slave_hold_clocks_left > 0u)) {
            w->slave_hold_clocks_left--;
            if (w->slave_hold_clocks_left == 0u) {
                w->sda_slave_hold = false;
                sda_high = !w->sda_master_low;
            }
        }
    }

    if (w->prev_scl_high && scl_high) {
        if (w->prev_sda_high && !sda_high) {
            w->start_detected = true;
            w->bus_busy = true;
        } else if (!w->prev_sda_high && sda_high) {
            w->stop_detected = true;
            if (!w->sda_slave_hold) {
                w->bus_busy = false;
            }
        }
    }

    w->prev_scl_high = scl_high;
    w->prev_sda_high = sda_high;
}

static vsf_gpio_capability_t __mgpio_cap(vsf_gpio_t *gpio_ptr)
{
    VSF_UNUSED_PARAM(gpio_ptr);
    vsf_gpio_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.can_read_in_gpio_output_mode = 1u;
    cap.can_read_in_alternate_mode = 1u;
    cap.pin_count = 2u;
    cap.pin_mask = MOCK_I2C_SCL_PIN_MASK | MOCK_I2C_SDA_PIN_MASK;
    return cap;
}

static vsf_err_t __mgpio_port_config_pins(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_cfg_t *cfg_ptr)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    for (uint32_t i = 0u; i < 2u; i++) {
        if ((pin_mask & (1u << i)) != 0u) {
            g->pin_cfgs[i] = *cfg_ptr;
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __mgpio_get_pin_cfg(vsf_gpio_t *gpio_ptr, uint16_t pin_index, vsf_gpio_cfg_t *cfg_ptr)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    if (pin_index >= 2u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    *cfg_ptr = g->pin_cfgs[pin_index];
    return VSF_ERR_NONE;
}

static void __mgpio_sync_wire(mock_i2c_gpio_t *g)
{
    bool scl_out = (g->dir_out_mask & MOCK_I2C_SCL_PIN_MASK) != 0u;
    bool sda_out = (g->dir_out_mask & MOCK_I2C_SDA_PIN_MASK) != 0u;
    g->wire->scl_master_low = scl_out && ((g->out_reg & MOCK_I2C_SCL_PIN_MASK) == 0u);
    g->wire->sda_master_low = sda_out && ((g->out_reg & MOCK_I2C_SDA_PIN_MASK) == 0u);
    __mock_wire_sample_lines(g->wire);
}

static void __mgpio_set_dir(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t dir_mask)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    g->dir_out_mask = (g->dir_out_mask & ~pin_mask) | (dir_mask & pin_mask);
    __mgpio_sync_wire(g);
}

static vsf_gpio_pin_mask_t __mgpio_get_dir(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    return ((mock_i2c_gpio_t *)gpio_ptr)->dir_out_mask & pin_mask;
}

static void __mgpio_set_input(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    __mgpio_set_dir(gpio_ptr, pin_mask, 0u);
}

static void __mgpio_set_output(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    __mgpio_set_dir(gpio_ptr, pin_mask, pin_mask);
}

static void __mgpio_switch_dir(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    g->dir_out_mask ^= pin_mask;
    __mgpio_sync_wire(g);
}

static vsf_gpio_pin_mask_t __mgpio_read(vsf_gpio_t *gpio_ptr)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    vsf_gpio_pin_mask_t val = 0u;
    if (!g->wire->scl_master_low) {
        val |= MOCK_I2C_SCL_PIN_MASK;
    }
    if (!g->wire->sda_master_low && !g->wire->sda_slave_hold) {
        val |= MOCK_I2C_SDA_PIN_MASK;
    }
    return val;
}

static vsf_gpio_pin_mask_t __mgpio_read_out_reg(vsf_gpio_t *gpio_ptr)
{
    return ((mock_i2c_gpio_t *)gpio_ptr)->out_reg;
}

static void __mgpio_write(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    g->out_reg = (g->out_reg & ~pin_mask) | (value & pin_mask);
    __mgpio_sync_wire(g);
}

static void __mgpio_set(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    __mgpio_write(gpio_ptr, pin_mask, pin_mask);
}

static void __mgpio_clear(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    __mgpio_write(gpio_ptr, pin_mask, 0u);
}

static void __mgpio_toggle(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    g->out_reg ^= pin_mask;
    __mgpio_sync_wire(g);
}

static void __mgpio_out_and_set(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    g->out_reg |= pin_mask;
    g->dir_out_mask |= pin_mask;
    __mgpio_sync_wire(g);
}

static void __mgpio_out_and_clear(vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    mock_i2c_gpio_t *g = (mock_i2c_gpio_t *)gpio_ptr;
    g->out_reg &= ~pin_mask;
    g->dir_out_mask |= pin_mask;
    __mgpio_sync_wire(g);
}

static vsf_err_t __mgpio_exti_cfg(vsf_gpio_t *g, vsf_gpio_exti_irq_cfg_t *c)
{
    VSF_UNUSED_PARAM(g);
    VSF_UNUSED_PARAM(c);
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_err_t __mgpio_exti_get_cfg(vsf_gpio_t *g, vsf_gpio_exti_irq_cfg_t *c)
{
    VSF_UNUSED_PARAM(g);
    VSF_UNUSED_PARAM(c);
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_err_t __mgpio_exti_en(vsf_gpio_t *g, vsf_gpio_pin_mask_t m)
{
    VSF_UNUSED_PARAM(g);
    VSF_UNUSED_PARAM(m);
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_err_t __mgpio_exti_dis(vsf_gpio_t *g, vsf_gpio_pin_mask_t m)
{
    VSF_UNUSED_PARAM(g);
    VSF_UNUSED_PARAM(m);
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_gpio_pin_mask_t __mgpio_exti_clr(vsf_gpio_t *g, vsf_gpio_pin_mask_t m)
{
    VSF_UNUSED_PARAM(g);
    VSF_UNUSED_PARAM(m);
    return 0u;
}

static vsf_err_t __mgpio_ctrl(vsf_gpio_t *g, vsf_gpio_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(g);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static const vsf_gpio_op_t __c_mock_gpio_op = {
    .capability            = __mgpio_cap,
    .port_config_pins      = __mgpio_port_config_pins,
    .get_pin_configuration = __mgpio_get_pin_cfg,
    .set_direction         = __mgpio_set_dir,
    .get_direction         = __mgpio_get_dir,
    .set_input             = __mgpio_set_input,
    .set_output            = __mgpio_set_output,
    .switch_direction      = __mgpio_switch_dir,
    .read                  = __mgpio_read,
    .read_output_register  = __mgpio_read_out_reg,
    .write                 = __mgpio_write,
    .set                   = __mgpio_set,
    .clear                 = __mgpio_clear,
    .toggle                = __mgpio_toggle,
    .output_and_set        = __mgpio_out_and_set,
    .output_and_clear      = __mgpio_out_and_clear,
    .exti_irq_config       = __mgpio_exti_cfg,
    .exti_irq_get_configuration = __mgpio_exti_get_cfg,
    .exti_irq_enable       = __mgpio_exti_en,
    .exti_irq_disable      = __mgpio_exti_dis,
    .exti_irq_clear        = __mgpio_exti_clr,
    .ctrl                  = __mgpio_ctrl,
};

/*============================ IMPLEMENTATION: MOCK I2C ======================*/

static void __mi2c_deliver_irq(mock_i2c_ctrl_t *m)
{
    vsf_i2c_irq_mask_t active = m->irq_pending & m->irq_en;
    if ((active != 0) && (m->cfg.isr.handler_fn != NULL)) {
        m->irq_pending &= ~active;
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_i2c_t, active);
    }
}

static vsf_err_t __mi2c_init(vsf_i2c_t *i2c_ptr, vsf_i2c_cfg_t *cfg_ptr)
{
    mock_i2c_ctrl_t *m = (mock_i2c_ctrl_t *)i2c_ptr;
    m->cfg = *cfg_ptr;
    m->initialized = true;
    m->enabled = false;
    m->busy = false;
    m->xfer_active = false;
    m->irq_en = 0;
    m->irq_pending = 0;
    m->bus_owner_id = 0u;
    m->open_handles++;
    return VSF_ERR_NONE;
}

static void __mi2c_fini(vsf_i2c_t *i2c_ptr)
{
    mock_i2c_ctrl_t *m = (mock_i2c_ctrl_t *)i2c_ptr;
    if (m->initialized && (m->open_handles > 0u)) {
        m->open_handles--;
    }
    m->initialized = false;
    m->enabled = false;
    m->busy = false;
    m->xfer_active = false;
    m->bus_owner_id = 0u;
    m->irq_en = 0;
    m->irq_pending = 0;
}

static vsf_err_t __mi2c_get_cfg(vsf_i2c_t *i2c_ptr, vsf_i2c_cfg_t *cfg_ptr)
{
    *cfg_ptr = ((mock_i2c_ctrl_t *)i2c_ptr)->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __mi2c_enable(vsf_i2c_t *i2c_ptr)
{
    ((mock_i2c_ctrl_t *)i2c_ptr)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t __mi2c_disable(vsf_i2c_t *i2c_ptr)
{
    mock_i2c_ctrl_t *m = (mock_i2c_ctrl_t *)i2c_ptr;
    if (m->xfer_active) {
        return fsm_rt_on_going;
    }
    m->enabled = false;
    return fsm_rt_cpl;
}

static void __mi2c_irq_enable(vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    ((mock_i2c_ctrl_t *)i2c_ptr)->irq_en |= mask;
}

static void __mi2c_irq_disable(vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    ((mock_i2c_ctrl_t *)i2c_ptr)->irq_en &= ~mask;
}

static vsf_i2c_irq_mask_t __mi2c_irq_clear(vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    mock_i2c_ctrl_t *m = (mock_i2c_ctrl_t *)i2c_ptr;
    vsf_i2c_irq_mask_t prev = m->irq_pending & mask;
    m->irq_pending &= ~mask;
    return prev;
}

static vsf_i2c_status_t __mi2c_status(vsf_i2c_t *i2c_ptr)
{
    mock_i2c_ctrl_t *m = (mock_i2c_ctrl_t *)i2c_ptr;
    vsf_i2c_status_t st;
    memset(&st, 0, sizeof(st));
    st.is_busy = (m->busy || m->xfer_active || m->wire->bus_busy || m->wire->sda_slave_hold) ? 1u : 0u;
    return st;
}

static vsf_i2c_capability_t __mi2c_capability(vsf_i2c_t *i2c_ptr)
{
    VSF_UNUSED_PARAM(i2c_ptr);
    vsf_i2c_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.irq_mask = VSF_I2C_IRQ_ALL_BITS_MASK;
    cap.support_no_start = 1u;
    cap.support_no_stop = 1u;
    cap.support_restart = 1u;
    cap.max_transfer_size = MOCK_I2C_MEM_SIZE;
    cap.min_transfer_size = 0u;
    return cap;
}

static fsm_rt_t __mi2c_master_fifo_transfer(vsf_i2c_t *i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd,
                                            uint_fast16_t count, uint8_t *buffer_ptr, vsf_i2c_cmd_t *cur_cmd_ptr,
                                            uint_fast16_t *offset_ptr)
{
    VSF_UNUSED_PARAM(i2c_ptr);
    VSF_UNUSED_PARAM(address);
    VSF_UNUSED_PARAM(cmd);
    VSF_UNUSED_PARAM(count);
    VSF_UNUSED_PARAM(buffer_ptr);
    VSF_UNUSED_PARAM(cur_cmd_ptr);
    VSF_UNUSED_PARAM(offset_ptr);
    return fsm_rt_err;
}

static vsf_err_t __mi2c_master_request(vsf_i2c_t *i2c_ptr, uint16_t address, vsf_i2c_cmd_t cmd,
                                       uint_fast16_t count, uint8_t *buffer_ptr)
{
    mock_i2c_ctrl_t *m = (mock_i2c_ctrl_t *)i2c_ptr;
    if (!m->enabled) {
        return VSF_ERR_NOT_READY;
    }
    if ((count > 0u) && (buffer_ptr == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (count > MOCK_I2C_MEM_SIZE) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (m->xfer_active || m->wire->sda_slave_hold || m->wire->bus_busy) {
        return VSF_ERR_BUSY;
    }

    m->xfer_addr = address;
    m->xfer_cmd = cmd;
    m->xfer_count = (uint16_t)count;
    m->xfer_done = 0u;
    m->xfer_buf = buffer_ptr;
    m->xfer_active = true;
    m->busy = true;
    m->next_owner_seq++;
    m->bus_owner_id = m->next_owner_seq;
    m->wire->bus_busy = true;
    return VSF_ERR_NONE;
}

static uint_fast16_t __mi2c_master_get_cnt(vsf_i2c_t *i2c_ptr)
{
    return ((mock_i2c_ctrl_t *)i2c_ptr)->xfer_done;
}

static uint_fast16_t __mi2c_slave_fifo_xfer(vsf_i2c_t *p, bool tx, uint_fast16_t cnt, uint8_t *buf)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(tx);
    VSF_UNUSED_PARAM(cnt);
    VSF_UNUSED_PARAM(buf);
    return 0u;
}

static vsf_err_t __mi2c_slave_req(vsf_i2c_t *p, bool tx, uint_fast16_t cnt, uint8_t *buf)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(tx);
    VSF_UNUSED_PARAM(cnt);
    VSF_UNUSED_PARAM(buf);
    return VSF_ERR_NOT_SUPPORT;
}

static uint_fast16_t __mi2c_slave_get_cnt(vsf_i2c_t *p)
{
    VSF_UNUSED_PARAM(p);
    return 0u;
}

static vsf_err_t __mi2c_ctrl(vsf_i2c_t *p, vsf_i2c_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static void __mi2c_poll_bus(mock_i2c_ctrl_t *m)
{
    mock_i2c_wire_t *w = m->wire;
    if (!m->xfer_active) {
        return;
    }

    if (w->inject_addr_nack || (m->xfer_addr != MOCK_I2C_SLAVE_ADDR)) {
        m->xfer_done = 0u;
        m->xfer_active = false;
        m->busy = false;
        m->bus_owner_id = 0u;
        w->bus_busy = false;
        m->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
        __mi2c_deliver_irq(m);
        return;
    }

    if ((w->inject_arlo_after_bytes > 0u) && (w->inject_arlo_after_bytes <= m->xfer_count)) {
        m->xfer_done = (uint16_t)(w->inject_arlo_after_bytes - 1u);
        m->xfer_active = false;
        m->busy = false;
        m->bus_owner_id = 0u;
        w->bus_busy = false;
        w->inject_arlo_after_bytes = 0u;
        m->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST;
        __mi2c_deliver_irq(m);
        return;
    }

    bool is_read = ((m->xfer_cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
    if (is_read) {
        uint16_t avail = (m->xfer_count <= w->slave_mem_len) ? m->xfer_count : w->slave_mem_len;
        if (avail > 0u) {
            memcpy(m->xfer_buf, w->slave_mem, avail);
        }
        m->xfer_done = avail;
    } else {
        if (m->xfer_count > 0u) {
            memcpy(w->slave_mem, m->xfer_buf, m->xfer_count);
            w->slave_mem_len = m->xfer_count;
        }
        m->xfer_done = m->xfer_count;
    }

    m->xfer_active = false;
    m->busy = false;
    if ((m->xfer_cmd & VSF_I2C_CMD_STOP) != 0) {
        m->bus_owner_id = 0u;
        w->bus_busy = false;
        m->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT;
    }
    m->irq_pending |= VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
    __mi2c_deliver_irq(m);
}

static const vsf_i2c_op_t __c_mock_i2c_op = {
    .init                        = __mi2c_init,
    .fini                        = __mi2c_fini,
    .get_configuration           = __mi2c_get_cfg,
    .enable                      = __mi2c_enable,
    .disable                     = __mi2c_disable,
    .irq_enable                  = __mi2c_irq_enable,
    .irq_disable                 = __mi2c_irq_disable,
    .status                      = __mi2c_status,
    .capability                  = __mi2c_capability,
    .master_fifo_transfer        = __mi2c_master_fifo_transfer,
    .master_request              = __mi2c_master_request,
    .master_get_transferred_count = __mi2c_master_get_cnt,
    .slave_fifo_transfer         = __mi2c_slave_fifo_xfer,
    .slave_request               = __mi2c_slave_req,
    .slave_get_transferred_count = __mi2c_slave_get_cnt,
    .ctrl                        = __mi2c_ctrl,
    .irq_clear                   = __mi2c_irq_clear,
};

/*============================ IMPLEMENTATION: MOCK SPI DMA ==================*/

static void __mspi_deliver_irq(mock_spi_dma_t *m)
{
    vsf_spi_irq_mask_t active = m->irq_pending & m->irq_en;
    if ((active != 0) && (m->cfg.isr.handler_fn != NULL)) {
        m->irq_pending &= ~active;
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_spi_t, active);
    }
}

static vsf_err_t __mspi_init(vsf_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    m->cfg = *cfg_ptr;
    m->initialized = true;
    m->enabled = false;
    m->xfer_active = false;
    m->cancel_pending = false;
    m->transferred = 0u;
    m->total_count = 0u;
    m->irq_en = 0;
    m->irq_pending = 0;
    return VSF_ERR_NONE;
}

static void __mspi_fini(vsf_spi_t *spi_ptr)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    m->initialized = false;
    m->enabled = false;
    m->xfer_active = false;
    m->tx_buf = NULL;
    m->rx_buf = NULL;
}

static vsf_err_t __mspi_get_cfg(vsf_spi_t *spi_ptr, vsf_spi_cfg_t *cfg_ptr)
{
    *cfg_ptr = ((mock_spi_dma_t *)spi_ptr)->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __mspi_enable(vsf_spi_t *spi_ptr)
{
    ((mock_spi_dma_t *)spi_ptr)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t __mspi_disable(vsf_spi_t *spi_ptr)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    if (m->xfer_active) {
        return fsm_rt_on_going;
    }
    m->enabled = false;
    return fsm_rt_cpl;
}

static void __mspi_irq_enable(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    ((mock_spi_dma_t *)spi_ptr)->irq_en |= mask;
}

static void __mspi_irq_disable(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    ((mock_spi_dma_t *)spi_ptr)->irq_en &= ~mask;
}

static vsf_spi_irq_mask_t __mspi_irq_clear(vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    vsf_spi_irq_mask_t prev = m->irq_pending & mask;
    m->irq_pending &= ~mask;
    return prev;
}

static vsf_spi_status_t __mspi_status(vsf_spi_t *spi_ptr)
{
    vsf_spi_status_t st;
    memset(&st, 0, sizeof(st));
    st.is_busy = ((mock_spi_dma_t *)spi_ptr)->xfer_active ? 1u : 0u;
    return st;
}

static vsf_spi_capability_t __mspi_capability(vsf_spi_t *spi_ptr)
{
    VSF_UNUSED_PARAM(spi_ptr);
    vsf_spi_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.irq_mask = VSF_SPI_IRQ_ALL_BITS_MASK;
    cap.support_software_cs = 1u;
    cap.support_hardware_cs = 1u;
    cap.cs_count = 1u;
    cap.max_clock_hz = 24000000u;
    cap.min_clock_hz = 100000u;
    return cap;
}

static vsf_err_t __mspi_cs_active(vsf_spi_t *spi_ptr, uint_fast8_t index)
{
    VSF_UNUSED_PARAM(index);
    ((mock_spi_dma_t *)spi_ptr)->cs_active = true;
    return VSF_ERR_NONE;
}

static vsf_err_t __mspi_cs_inactive(vsf_spi_t *spi_ptr, uint_fast8_t index)
{
    VSF_UNUSED_PARAM(index);
    ((mock_spi_dma_t *)spi_ptr)->cs_active = false;
    return VSF_ERR_NONE;
}

static void __mspi_fifo_xfer(vsf_spi_t *p, void *out_buf, uint_fast32_t *out_off, void *in_buf,
                             uint_fast32_t *in_off, uint_fast32_t cnt)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(out_buf);
    VSF_UNUSED_PARAM(out_off);
    VSF_UNUSED_PARAM(in_buf);
    VSF_UNUSED_PARAM(in_off);
    VSF_UNUSED_PARAM(cnt);
}

static vsf_err_t __mspi_request_transfer(vsf_spi_t *spi_ptr, void *out_buffer_ptr, void *in_buffer_ptr,
                                         uint_fast32_t count)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    if (!m->enabled) {
        return VSF_ERR_NOT_READY;
    }
    if (m->xfer_active) {
        return VSF_ERR_BUSY;
    }
    if ((count == 0u) || ((out_buffer_ptr == NULL) && (in_buffer_ptr == NULL))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    m->tx_buf = (const uint8_t *)out_buffer_ptr;
    m->rx_buf = (uint8_t *)in_buffer_ptr;
    m->total_count = (uint32_t)count;
    m->transferred = 0u;
    m->cancel_pending = false;
    m->irq_pending = 0;
    m->xfer_active = true;
    return VSF_ERR_NONE;
}

static vsf_err_t __mspi_cancel_transfer(vsf_spi_t *spi_ptr)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    m->xfer_active = false;
    m->cancel_pending = false;
    m->tx_buf = NULL;
    m->rx_buf = NULL;
    m->irq_pending &= ~(VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL);
    return VSF_ERR_NONE;
}

static void __mspi_get_transferred_count(vsf_spi_t *spi_ptr, uint_fast32_t *sent_count, uint_fast32_t *received_count)
{
    mock_spi_dma_t *m = (mock_spi_dma_t *)spi_ptr;
    if (sent_count != NULL) {
        *sent_count = m->transferred;
    }
    if (received_count != NULL) {
        *received_count = m->transferred;
    }
}

static vsf_err_t __mspi_ctrl(vsf_spi_t *p, vsf_spi_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static void __mspi_dma_step(mock_spi_dma_t *m, uint32_t max_bytes)
{
    if (!m->xfer_active) {
        return;
    }
    uint32_t rem = m->total_count - m->transferred;
    uint32_t n = (rem < max_bytes) ? rem : max_bytes;
    for (uint32_t i = 0u; i < n; i++) {
        uint8_t b = (m->tx_buf != NULL) ? m->tx_buf[m->transferred] : 0xFFu;
        if (m->rx_buf != NULL) {
            m->rx_buf[m->transferred] = (uint8_t)(b ^ m->xor_loopback_seed);
        }
        m->transferred++;
    }
    if (m->transferred >= m->total_count) {
        m->xfer_active = false;
        m->irq_pending |= VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL;
        __mspi_deliver_irq(m);
    }
}

static const vsf_spi_op_t __c_mock_spi_op = {
    .init                  = __mspi_init,
    .fini                  = __mspi_fini,
    .get_configuration     = __mspi_get_cfg,
    .enable                = __mspi_enable,
    .disable               = __mspi_disable,
    .irq_enable            = __mspi_irq_enable,
    .irq_disable           = __mspi_irq_disable,
    .irq_clear             = __mspi_irq_clear,
    .status                = __mspi_status,
    .capability            = __mspi_capability,
    .cs_active             = __mspi_cs_active,
    .cs_inactive           = __mspi_cs_inactive,
    .fifo_transfer         = __mspi_fifo_xfer,
    .request_transfer      = __mspi_request_transfer,
    .cancel_transfer       = __mspi_cancel_transfer,
    .get_transferred_count = __mspi_get_transferred_count,
    .ctrl                  = __mspi_ctrl,
};

/*============================ IMPLEMENTATION: MOCK USART DMA ================*/

static void __musart_deliver_irq(mock_usart_dma_t *m)
{
    vsf_usart_irq_mask_t active = m->irq_pending & m->irq_en;
    if ((active != 0) && (m->cfg.isr.handler_fn != NULL)) {
        m->irq_pending &= ~active;
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_usart_t, active);
    }
}

static vsf_err_t __musart_init(vsf_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    m->cfg = *cfg_ptr;
    m->initialized = true;
    m->enabled = false;
    m->tx_active = false;
    m->rx_active = false;
    m->tx_done = 0u;
    m->rx_done = 0u;
    m->wire_head = 0u;
    m->wire_count = 0u;
    m->irq_en = 0;
    m->irq_pending = 0;
    return VSF_ERR_NONE;
}

static void __musart_fini(vsf_usart_t *usart_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    m->initialized = false;
    m->enabled = false;
    m->tx_active = false;
    m->rx_active = false;
    m->wire_head = 0u;
    m->wire_count = 0u;
}

static vsf_err_t __musart_get_cfg(vsf_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    *cfg_ptr = ((mock_usart_dma_t *)usart_ptr)->cfg;
    return VSF_ERR_NONE;
}

static fsm_rt_t __musart_enable(vsf_usart_t *usart_ptr)
{
    ((mock_usart_dma_t *)usart_ptr)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t __musart_disable(vsf_usart_t *usart_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    if (m->tx_active || m->rx_active) {
        return fsm_rt_on_going;
    }
    m->enabled = false;
    return fsm_rt_cpl;
}

static vsf_usart_capability_t __musart_cap(vsf_usart_t *usart_ptr)
{
    VSF_UNUSED_PARAM(usart_ptr);
    vsf_usart_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.irq_mask = VSF_USART_IRQ_ALL_BITS_MASK;
    cap.max_baudrate = 4000000u;
    cap.min_baudrate = 1200u;
    cap.txfifo_depth = 16u;
    cap.rxfifo_depth = 16u;
    cap.max_data_bits = 9u;
    cap.min_data_bits = 5u;
    return cap;
}

static void __musart_irq_enable(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t mask)
{
    ((mock_usart_dma_t *)usart_ptr)->irq_en |= mask;
}

static void __musart_irq_disable(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t mask)
{
    ((mock_usart_dma_t *)usart_ptr)->irq_en &= ~mask;
}

static vsf_usart_irq_mask_t __musart_irq_clear(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t mask)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    vsf_usart_irq_mask_t prev = m->irq_pending & mask;
    m->irq_pending &= ~mask;
    return prev;
}

static vsf_usart_status_t __musart_status(vsf_usart_t *usart_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    vsf_usart_status_t st;
    memset(&st, 0, sizeof(st));
    st.is_tx_busy = m->tx_active ? 1u : 0u;
    st.is_rx_busy = m->rx_active ? 1u : 0u;
    st.is_busy = (m->tx_active || m->rx_active) ? 1u : 0u;
    st.rx_fifo_level = (m->wire_count > 255u) ? 255u : m->wire_count;
    return st;
}

static uint_fast32_t __musart_rxfifo_cnt(vsf_usart_t *usart_ptr)
{
    return ((mock_usart_dma_t *)usart_ptr)->wire_count;
}

static uint_fast32_t __musart_rxfifo_read(vsf_usart_t *usart_ptr, void *buf, uint_fast32_t cnt)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    uint32_t take = (cnt < m->wire_count) ? (uint32_t)cnt : m->wire_count;
    uint8_t *out = (uint8_t *)buf;
    for (uint32_t i = 0u; i < take; i++) {
        out[i] = m->wire_fifo[m->wire_head];
        m->wire_head = (m->wire_head + 1u) % (uint32_t)sizeof(m->wire_fifo);
        m->wire_count--;
    }
    return take;
}

static uint_fast32_t __musart_txfifo_free(vsf_usart_t *usart_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    return (uint32_t)sizeof(m->wire_fifo) - m->wire_count;
}

static uint_fast32_t __musart_txfifo_write(vsf_usart_t *usart_ptr, void *buf, uint_fast32_t cnt)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    uint32_t free_n = (uint32_t)sizeof(m->wire_fifo) - m->wire_count;
    uint32_t push = (cnt < free_n) ? (uint32_t)cnt : free_n;
    const uint8_t *in = (const uint8_t *)buf;
    for (uint32_t i = 0u; i < push; i++) {
        uint32_t tail = (m->wire_head + m->wire_count) % (uint32_t)sizeof(m->wire_fifo);
        m->wire_fifo[tail] = in[i];
        m->wire_count++;
    }
    return push;
}

static vsf_err_t __musart_request_rx(vsf_usart_t *usart_ptr, void *buf, uint_fast32_t count)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    if (!m->enabled) {
        return VSF_ERR_NOT_READY;
    }
    if (m->rx_active) {
        return VSF_ERR_BUSY;
    }
    if ((count == 0u) || (buf == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    m->rx_buf = (uint8_t *)buf;
    m->rx_total = (uint32_t)count;
    m->rx_done = 0u;
    m->rx_active = true;
    return VSF_ERR_NONE;
}

static vsf_err_t __musart_request_tx(vsf_usart_t *usart_ptr, void *buf, uint_fast32_t count)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    if (!m->enabled) {
        return VSF_ERR_NOT_READY;
    }
    if (m->tx_active) {
        return VSF_ERR_BUSY;
    }
    if ((count == 0u) || (buf == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    m->tx_buf = (const uint8_t *)buf;
    m->tx_total = (uint32_t)count;
    m->tx_done = 0u;
    m->tx_active = true;
    return VSF_ERR_NONE;
}

static vsf_err_t __musart_cancel_rx(vsf_usart_t *usart_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    m->rx_active = false;
    m->rx_buf = NULL;
    m->wire_head = 0u;
    m->wire_count = 0u;
    m->irq_pending &= ~VSF_USART_IRQ_MASK_RX_CPL;
    return VSF_ERR_NONE;
}

static vsf_err_t __musart_cancel_tx(vsf_usart_t *usart_ptr)
{
    mock_usart_dma_t *m = (mock_usart_dma_t *)usart_ptr;
    m->tx_active = false;
    m->tx_buf = NULL;
    m->irq_pending &= ~VSF_USART_IRQ_MASK_TX_CPL;
    return VSF_ERR_NONE;
}

static int_fast32_t __musart_get_rx_count(vsf_usart_t *usart_ptr)
{
    return (int_fast32_t)((mock_usart_dma_t *)usart_ptr)->rx_done;
}

static int_fast32_t __musart_get_tx_count(vsf_usart_t *usart_ptr)
{
    return (int_fast32_t)((mock_usart_dma_t *)usart_ptr)->tx_done;
}

static vsf_err_t __musart_ctrl(vsf_usart_t *p, vsf_usart_ctrl_t ctrl, void *param)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ctrl);
    VSF_UNUSED_PARAM(param);
    return VSF_ERR_NOT_SUPPORT;
}

static void __musart_dma_step(mock_usart_dma_t *m, uint32_t max_bytes)
{
    if (m->tx_active) {
        uint32_t rem = m->tx_total - m->tx_done;
        uint32_t n = (rem < max_bytes) ? rem : max_bytes;
        uint32_t pushed = (uint32_t)__musart_txfifo_write(&m->use_as__vsf_usart_t,
                                                          (void *)(m->tx_buf + m->tx_done), n);
        m->tx_done += pushed;
        if (m->tx_done >= m->tx_total) {
            m->tx_active = false;
            m->irq_pending |= VSF_USART_IRQ_MASK_TX_CPL;
        }
    }

    if (m->rx_active && (m->wire_count > 0u)) {
        uint32_t rem = m->rx_total - m->rx_done;
        uint32_t n = (rem < max_bytes) ? rem : max_bytes;
        uint32_t taken = (uint32_t)__musart_rxfifo_read(&m->use_as__vsf_usart_t,
                                                        m->rx_buf + m->rx_done, n);
        m->rx_done += taken;
        if (m->rx_done >= m->rx_total) {
            m->rx_active = false;
            m->irq_pending |= VSF_USART_IRQ_MASK_RX_CPL;
        }
    }

    __musart_deliver_irq(m);
}

static const vsf_usart_op_t __c_mock_usart_op = {
    .init                  = __musart_init,
    .fini                  = __musart_fini,
    .get_configuration     = __musart_get_cfg,
    .enable                = __musart_enable,
    .disable               = __musart_disable,
    .capability            = __musart_cap,
    .irq_enable            = __musart_irq_enable,
    .irq_disable           = __musart_irq_disable,
    .irq_clear             = __musart_irq_clear,
    .status                = __musart_status,
    .rxfifo_get_data_count = __musart_rxfifo_cnt,
    .rxfifo_read           = __musart_rxfifo_read,
    .txfifo_get_free_count = __musart_txfifo_free,
    .txfifo_write          = __musart_txfifo_write,
    .request_rx            = __musart_request_rx,
    .request_tx            = __musart_request_tx,
    .cancel_rx             = __musart_cancel_rx,
    .cancel_tx             = __musart_cancel_tx,
    .get_rx_count          = __musart_get_rx_count,
    .get_tx_count          = __musart_get_tx_count,
    .ctrl                  = __musart_ctrl,
};

/*============================ CALLBACKS & HELPERS ===========================*/

static void __fault_i2c_isr(void *target_ptr, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(i2c_ptr);
    fault_i2c_cb_log_t *log = (fault_i2c_cb_log_t *)target_ptr;
    log->irq_count++;
    log->last_mask = irq_mask;
    log->accum_mask |= irq_mask;
}

static void __fault_spi_isr(void *target_ptr, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t irq_mask)
{
    fault_spi_cb_log_t *log = (fault_spi_cb_log_t *)target_ptr;
    log->accum_mask |= irq_mask;
    if (vsf_spi_status(spi_ptr).is_busy) {
        log->saw_busy_during_cb = true;
    }
    if ((irq_mask & VSF_SPI_IRQ_MASK_TX_CPL) != 0) {
        log->tx_cpl_count++;
    }
    if ((irq_mask & VSF_SPI_IRQ_MASK_CPL) != 0) {
        log->cpl_count++;
    }
    if ((irq_mask & VSF_SPI_IRQ_MASK_ERR) != 0) {
        log->err_count++;
    }
}

static void __fault_usart_isr(void *target_ptr, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    fault_usart_cb_log_t *log = (fault_usart_cb_log_t *)target_ptr;
    vsf_usart_status_t st = vsf_usart_status(usart_ptr);
    log->accum_mask |= irq_mask;
    if ((irq_mask & VSF_USART_IRQ_MASK_TX_CPL) != 0) {
        log->tx_cpl_count++;
        if (st.is_tx_busy) {
            log->saw_tx_busy_in_cb = true;
        }
    }
    if ((irq_mask & VSF_USART_IRQ_MASK_RX_CPL) != 0) {
        log->rx_cpl_count++;
        if (st.is_rx_busy) {
            log->saw_rx_busy_in_cb = true;
        }
    }
}

static uint32_t __i2c_recover_9clk_stop(vsf_gpio_t *gpio)
{
    vsf_gpio_cfg_t od_cfg = {
        .mode = VSF_GPIO_OUTPUT_OPEN_DRAIN | VSF_GPIO_PULL_UP,
    };
    vsf_gpio_cfg_t in_cfg = {
        .mode = VSF_GPIO_INPUT | VSF_GPIO_PULL_UP,
    };

    vsf_gpio_port_config_pins(gpio, MOCK_I2C_SCL_PIN_MASK, &od_cfg);
    vsf_gpio_port_config_pins(gpio, MOCK_I2C_SDA_PIN_MASK, &in_cfg);
    vsf_gpio_output_and_set(gpio, MOCK_I2C_SCL_PIN_MASK);
    vsf_gpio_set_input(gpio, MOCK_I2C_SDA_PIN_MASK);

    uint32_t clocks_used = 0u;
    for (uint32_t clk = 0u; clk < 9u; clk++) {
        vsf_gpio_clear(gpio, MOCK_I2C_SCL_PIN_MASK);
        vsf_gpio_set(gpio, MOCK_I2C_SCL_PIN_MASK);
        clocks_used++;
        if ((vsf_gpio_read(gpio) & MOCK_I2C_SDA_PIN_MASK) != 0u) {
            break;
        }
    }

    /* Generate clean STOP condition: SCL low -> SDA low -> SCL high -> SDA high */
    vsf_gpio_clear(gpio, MOCK_I2C_SCL_PIN_MASK);
    vsf_gpio_port_config_pins(gpio, MOCK_I2C_SDA_PIN_MASK, &od_cfg);
    vsf_gpio_output_and_clear(gpio, MOCK_I2C_SDA_PIN_MASK);
    vsf_gpio_set(gpio, MOCK_I2C_SCL_PIN_MASK);
    vsf_gpio_set(gpio, MOCK_I2C_SDA_PIN_MASK);

    return clocks_used;
}

/*============================ TEST CASES ====================================*/

static void __case_i2c_sda_stuck_9clk_recovery(vsf_test_ctx_t *ctx)
{
    VSF_TEST_STEP_CTX(ctx, "i2c_sda_stuck_9clk_recovery", "hold_clks=5");

    mock_i2c_wire_t wire;
    memset(&wire, 0, sizeof(wire));
    wire.prev_scl_high = true;
    wire.prev_sda_high = true;

    mock_i2c_gpio_t gpio;
    memset(&gpio, 0, sizeof(gpio));
    gpio.use_as__vsf_gpio_t.op = &__c_mock_gpio_op;
    gpio.wire = &wire;

    mock_i2c_ctrl_t i2c;
    memset(&i2c, 0, sizeof(i2c));
    i2c.use_as__vsf_i2c_t.op = &__c_mock_i2c_op;
    i2c.wire = &wire;

    fault_i2c_cb_log_t cb_log;
    memset(&cb_log, 0, sizeof(cb_log));

    vsf_i2c_cfg_t cfg = {
        .mode = VSF_I2C_MODE_MASTER | VSF_I2C_ADDR_7_BITS | VSF_I2C_SPEED_FAST_MODE,
        .clock_hz = 400000u,
        .isr = { .handler_fn = __fault_i2c_isr, .target_ptr = &cb_log },
    };

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_i2c_init(&i2c.use_as__vsf_i2c_t, &cfg));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_enable(&i2c.use_as__vsf_i2c_t), fsm_rt_cpl);
    vsf_i2c_irq_enable(&i2c.use_as__vsf_i2c_t, VSF_I2C_IRQ_ALL_BITS_MASK);

    /* Inject fault: slave holds SDA low mid-byte after a partial transaction */
    wire.sda_slave_hold = true;
    wire.slave_hold_clocks_left = 5u;
    wire.bus_busy = true;
    wire.prev_sda_high = false;

    uint8_t probe_tx[4] = { 0xA5u, 0x5Au, 0x3Cu, 0xC3u };
    VSF_TEST_ASSERT_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy != 0u);
    VSF_TEST_ASSERT_ERR_CTX(ctx,
        vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                               VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                               sizeof(probe_tx), probe_tx),
        VSF_ERR_BUSY);

    /* Confirm SDA is physically stuck low while SCL is high */
    vsf_gpio_pin_mask_t lines = vsf_gpio_read(&gpio.use_as__vsf_gpio_t);
    VSF_TEST_ASSERT_NE_CTX(ctx, lines & MOCK_I2C_SCL_PIN_MASK, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lines & MOCK_I2C_SDA_PIN_MASK, 0u);

    /* Execute 9-clock SCL toggle + STOP recovery sequence */
    uint32_t clks = __i2c_recover_9clk_stop(&gpio.use_as__vsf_gpio_t);
    VSF_TEST_ASSERT_RANGE_CTX(ctx, clks, 1, 9);
    VSF_TEST_ASSERT_EQ_CTX(ctx, clks, 5u);
    VSF_TEST_ASSERT_CTX(ctx, !wire.sda_slave_hold);
    VSF_TEST_ASSERT_CTX(ctx, wire.stop_detected);
    VSF_TEST_ASSERT_CTX(ctx, !wire.bus_busy);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy, 0u);

    lines = vsf_gpio_read(&gpio.use_as__vsf_gpio_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lines & (MOCK_I2C_SCL_PIN_MASK | MOCK_I2C_SDA_PIN_MASK),
                           MOCK_I2C_SCL_PIN_MASK | MOCK_I2C_SDA_PIN_MASK);

    /* Subsequent write + read transfer must succeed with exact payload */
    uint8_t tx_payload[8] = { 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u };
    uint8_t rx_payload[8];
    memset(rx_payload, 0, sizeof(rx_payload));

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                               VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                               sizeof(tx_payload), tx_payload));
    __mi2c_poll_bus(&i2c);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), sizeof(tx_payload));
    VSF_TEST_ASSERT_NE_CTX(ctx, cb_log.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, 0u);

    memset(&cb_log, 0, sizeof(cb_log));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                               VSF_I2C_CMD_READ | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                               sizeof(rx_payload), rx_payload));
    __mi2c_poll_bus(&i2c);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), sizeof(rx_payload));
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rx_payload, tx_payload, sizeof(tx_payload));

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_disable(&i2c.use_as__vsf_i2c_t), fsm_rt_cpl);
    vsf_i2c_fini(&i2c.use_as__vsf_i2c_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, i2c.open_handles, 0u);
}

static void __case_i2c_nack_arlost_recovery(vsf_test_ctx_t *ctx)
{
    VSF_TEST_STEP_CTX(ctx, "i2c_nack_arlost_recovery", "cycles=8");

    mock_i2c_wire_t wire;
    memset(&wire, 0, sizeof(wire));
    wire.prev_scl_high = true;
    wire.prev_sda_high = true;

    mock_i2c_ctrl_t i2c;
    memset(&i2c, 0, sizeof(i2c));
    i2c.use_as__vsf_i2c_t.op = &__c_mock_i2c_op;
    i2c.wire = &wire;

    fault_i2c_cb_log_t cb_log;
    memset(&cb_log, 0, sizeof(cb_log));

    vsf_i2c_cfg_t cfg = {
        .mode = VSF_I2C_MODE_MASTER | VSF_I2C_ADDR_7_BITS | VSF_I2C_SPEED_FAST_MODE,
        .clock_hz = 400000u,
        .isr = { .handler_fn = __fault_i2c_isr, .target_ptr = &cb_log },
    };

    for (uint32_t iter = 0u; iter < 8u; iter++) {
        uint8_t tx_buf[6] = {
            (uint8_t)(0x10u + iter), (uint8_t)(0x20u + iter), (uint8_t)(0x30u + iter),
            (uint8_t)(0x40u + iter), (uint8_t)(0x50u + iter), (uint8_t)(0x60u + iter),
        };
        uint8_t rx_buf[6];
        memset(rx_buf, 0, sizeof(rx_buf));

        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_i2c_init(&i2c.use_as__vsf_i2c_t, &cfg));
        VSF_TEST_ASSERT_EQ_CTX(ctx, i2c.open_handles, 1u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_enable(&i2c.use_as__vsf_i2c_t), fsm_rt_cpl);
        vsf_i2c_irq_enable(&i2c.use_as__vsf_i2c_t, VSF_I2C_IRQ_ALL_BITS_MASK);

        /* 1) Inject Address NACK */
        memset(&cb_log, 0, sizeof(cb_log));
        wire.inject_addr_nack = true;
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
            vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                                   VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                                   sizeof(tx_buf), tx_buf));
        __mi2c_poll_bus(&i2c);

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, i2c.bus_owner_id, 0u);
        VSF_TEST_ASSERT_CTX(ctx, !wire.bus_busy);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), 0u);
        VSF_TEST_ASSERT_NE_CTX(ctx, cb_log.accum_mask & VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, cb_log.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_irq_clear(&i2c.use_as__vsf_i2c_t, VSF_I2C_IRQ_ALL_BITS_MASK), 0u);

        /* Clear NACK fault and verify retry succeeds */
        wire.inject_addr_nack = false;
        memset(&cb_log, 0, sizeof(cb_log));
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
            vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                                   VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                                   sizeof(tx_buf), tx_buf));
        __mi2c_poll_bus(&i2c);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), sizeof(tx_buf));
        VSF_TEST_ASSERT_NE_CTX(ctx, cb_log.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, 0u);

        /* 2) Inject Arbitration Lost (ARLO) mid-transfer (byte 3 of 6) */
        memset(&cb_log, 0, sizeof(cb_log));
        wire.inject_arlo_after_bytes = 3u;
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
            vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                                   VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                                   sizeof(tx_buf), tx_buf));
        __mi2c_poll_bus(&i2c);

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_status(&i2c.use_as__vsf_i2c_t).is_busy, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, i2c.bus_owner_id, 0u);
        VSF_TEST_ASSERT_CTX(ctx, !wire.bus_busy);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), 2u);
        VSF_TEST_ASSERT_NE_CTX(ctx, cb_log.accum_mask & VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, cb_log.accum_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE, 0u);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_irq_clear(&i2c.use_as__vsf_i2c_t, VSF_I2C_IRQ_ALL_BITS_MASK), 0u);

        /* Retry write + read after ARLO and verify payload integrity */
        memset(&cb_log, 0, sizeof(cb_log));
        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
            vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                                   VSF_I2C_CMD_WRITE | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                                   sizeof(tx_buf), tx_buf));
        __mi2c_poll_bus(&i2c);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), sizeof(tx_buf));

        VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
            vsf_i2c_master_request(&i2c.use_as__vsf_i2c_t, MOCK_I2C_SLAVE_ADDR,
                                   VSF_I2C_CMD_READ | VSF_I2C_CMD_START | VSF_I2C_CMD_STOP,
                                   sizeof(rx_buf), rx_buf));
        __mi2c_poll_bus(&i2c);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_master_get_transferred_count(&i2c.use_as__vsf_i2c_t), sizeof(rx_buf));
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, rx_buf, tx_buf, sizeof(tx_buf));

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_i2c_disable(&i2c.use_as__vsf_i2c_t), fsm_rt_cpl);
        vsf_i2c_fini(&i2c.use_as__vsf_i2c_t);
        VSF_TEST_ASSERT_EQ_CTX(ctx, i2c.open_handles, 0u);
    }
}

static void __case_spi_uart_mid_dma_cancel(vsf_test_ctx_t *ctx)
{
    VSF_TEST_STEP_CTX(ctx, "spi_uart_mid_dma_cancel", "xfer_bytes=64");

    /* --- Part A: SPI async DMA transfer cancel at 50% --- */
    mock_spi_dma_t spi;
    memset(&spi, 0, sizeof(spi));
    spi.use_as__vsf_spi_t.op = &__c_mock_spi_op;
    spi.xor_loopback_seed = 0x5Au;

    fault_spi_cb_log_t spi_log;
    memset(&spi_log, 0, sizeof(spi_log));

    vsf_spi_cfg_t spi_cfg = {
        .mode = VSF_SPI_MASTER | VSF_SPI_MODE_0 | VSF_SPI_MSB_FIRST | VSF_SPI_DATASIZE_8 | VSF_SPI_CS_SOFTWARE_MODE,
        .clock_hz = 4000000u,
        .isr = { .handler_fn = __fault_spi_isr, .target_ptr = &spi_log },
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_spi_init(&spi.use_as__vsf_spi_t, &spi_cfg));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_spi_enable(&spi.use_as__vsf_spi_t), fsm_rt_cpl);
    vsf_spi_irq_enable(&spi.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL);

    uint8_t spi_tx1[MOCK_DMA_BUF_SIZE];
    uint8_t spi_rx1[MOCK_DMA_BUF_SIZE];
    uint8_t spi_tx2[MOCK_DMA_BUF_SIZE];
    uint8_t spi_rx2[MOCK_DMA_BUF_SIZE];
    uint8_t spi_exp2[MOCK_DMA_BUF_SIZE];
    for (uint32_t i = 0u; i < MOCK_DMA_BUF_SIZE; i++) {
        spi_tx1[i] = (uint8_t)(0x10u + i);
        spi_tx2[i] = (uint8_t)(0xA0u + i);
        spi_exp2[i] = (uint8_t)(spi_tx2[i] ^ spi.xor_loopback_seed);
    }
    memset(spi_rx1, 0xCC, sizeof(spi_rx1));
    memset(spi_rx2, 0xCC, sizeof(spi_rx2));

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_spi_cs_active(&spi.use_as__vsf_spi_t, 0u));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_spi_request_transfer(&spi.use_as__vsf_spi_t, spi_tx1, spi_rx1, MOCK_DMA_BUF_SIZE));
    VSF_TEST_ASSERT_NE_CTX(ctx, vsf_spi_status(&spi.use_as__vsf_spi_t).is_busy, 0u);

    /* Advance SPI DMA to 50% (32 / 64 bytes) and inject cancel() */
    __mspi_dma_step(&spi, MOCK_DMA_BUF_SIZE / 2u);
    uint_fast32_t sent_cnt = 0u, recv_cnt = 0u;
    vsf_spi_get_transferred_count(&spi.use_as__vsf_spi_t, &sent_cnt, &recv_cnt);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sent_cnt, MOCK_DMA_BUF_SIZE / 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, recv_cnt, MOCK_DMA_BUF_SIZE / 2u);
    VSF_TEST_ASSERT_NE_CTX(ctx, vsf_spi_status(&spi.use_as__vsf_spi_t).is_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, spi_log.cpl_count, 0u);

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_spi_cancel_transfer(&spi.use_as__vsf_spi_t));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_spi_cs_inactive(&spi.use_as__vsf_spi_t, 0u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_spi_status(&spi.use_as__vsf_spi_t).is_busy, 0u);

    /* Extra DMA steps must not resurrect transfer or emit stale completion */
    __mspi_dma_step(&spi, MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, spi_log.cpl_count, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, spi_log.tx_cpl_count, 0u);
    for (uint32_t i = MOCK_DMA_BUF_SIZE / 2u; i < MOCK_DMA_BUF_SIZE; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, spi_rx1[i], 0xCCu);
    }

    /* Next full SPI DMA transfer must succeed cleanly with zero stale bytes */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_spi_cs_active(&spi.use_as__vsf_spi_t, 0u));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_spi_request_transfer(&spi.use_as__vsf_spi_t, spi_tx2, spi_rx2, MOCK_DMA_BUF_SIZE));
    __mspi_dma_step(&spi, MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_spi_cs_inactive(&spi.use_as__vsf_spi_t, 0u));

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_spi_status(&spi.use_as__vsf_spi_t).is_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, spi_log.cpl_count, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, spi_log.tx_cpl_count, 1u);
    VSF_TEST_ASSERT_CTX(ctx, !spi_log.saw_busy_during_cb);
    vsf_spi_get_transferred_count(&spi.use_as__vsf_spi_t, &sent_cnt, &recv_cnt);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sent_cnt, MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, recv_cnt, MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, spi_rx2, spi_exp2, MOCK_DMA_BUF_SIZE);

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_spi_disable(&spi.use_as__vsf_spi_t), fsm_rt_cpl);
    vsf_spi_fini(&spi.use_as__vsf_spi_t);

    /* --- Part B: USART async DMA TX & RX transfer cancel at 50% --- */
    mock_usart_dma_t usart;
    memset(&usart, 0, sizeof(usart));
    usart.use_as__vsf_usart_t.op = &__c_mock_usart_op;

    fault_usart_cb_log_t uart_log;
    memset(&uart_log, 0, sizeof(uart_log));

    vsf_usart_cfg_t uart_cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY |
                VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 115200u,
        .isr = { .handler_fn = __fault_usart_isr, .target_ptr = &uart_log },
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_usart_init(&usart.use_as__vsf_usart_t, &uart_cfg));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_usart_enable(&usart.use_as__vsf_usart_t), fsm_rt_cpl);
    vsf_usart_irq_enable(&usart.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX_CPL);

    uint8_t u_tx1[MOCK_DMA_BUF_SIZE];
    uint8_t u_rx1[MOCK_DMA_BUF_SIZE];
    uint8_t u_tx2[MOCK_DMA_BUF_SIZE];
    uint8_t u_rx2[MOCK_DMA_BUF_SIZE];
    for (uint32_t i = 0u; i < MOCK_DMA_BUF_SIZE; i++) {
        u_tx1[i] = (uint8_t)(0x20u + i);
        u_tx2[i] = (uint8_t)(0xE0u - i);
    }
    memset(u_rx1, 0x5A, sizeof(u_rx1));
    memset(u_rx2, 0x5A, sizeof(u_rx2));

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_usart_request_rx(&usart.use_as__vsf_usart_t, u_rx1, MOCK_DMA_BUF_SIZE));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_usart_request_tx(&usart.use_as__vsf_usart_t, u_tx1, MOCK_DMA_BUF_SIZE));

    /* Advance USART DMA to 50% (32 / 64 bytes) and inject cancel_tx + cancel_rx */
    __musart_dma_step(&usart, MOCK_DMA_BUF_SIZE / 2u);
    vsf_usart_status_t ust = vsf_usart_status(&usart.use_as__vsf_usart_t);
    VSF_TEST_ASSERT_NE_CTX(ctx, ust.is_tx_busy, 0u);
    VSF_TEST_ASSERT_NE_CTX(ctx, ust.is_rx_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_usart_get_tx_count(&usart.use_as__vsf_usart_t), (int_fast32_t)(MOCK_DMA_BUF_SIZE / 2u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_usart_get_rx_count(&usart.use_as__vsf_usart_t), (int_fast32_t)(MOCK_DMA_BUF_SIZE / 2u));

    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_usart_cancel_tx(&usart.use_as__vsf_usart_t));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_usart_cancel_rx(&usart.use_as__vsf_usart_t));
    ust = vsf_usart_status(&usart.use_as__vsf_usart_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ust.is_tx_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ust.is_rx_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ust.is_busy, 0u);

    __musart_dma_step(&usart, MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, uart_log.tx_cpl_count, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, uart_log.rx_cpl_count, 0u);
    for (uint32_t i = MOCK_DMA_BUF_SIZE / 2u; i < MOCK_DMA_BUF_SIZE; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, u_rx1[i], 0x5Au);
    }

    /* Next full USART DMA TX+RX transfer must succeed with zero stale bytes */
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_usart_request_rx(&usart.use_as__vsf_usart_t, u_rx2, MOCK_DMA_BUF_SIZE));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx,
        vsf_usart_request_tx(&usart.use_as__vsf_usart_t, u_tx2, MOCK_DMA_BUF_SIZE));
    __musart_dma_step(&usart, MOCK_DMA_BUF_SIZE);

    ust = vsf_usart_status(&usart.use_as__vsf_usart_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ust.is_tx_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ust.is_rx_busy, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, uart_log.tx_cpl_count, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, uart_log.rx_cpl_count, 1u);
    VSF_TEST_ASSERT_CTX(ctx, !uart_log.saw_tx_busy_in_cb);
    VSF_TEST_ASSERT_CTX(ctx, !uart_log.saw_rx_busy_in_cb);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_usart_get_tx_count(&usart.use_as__vsf_usart_t), (int_fast32_t)MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_usart_get_rx_count(&usart.use_as__vsf_usart_t), (int_fast32_t)MOCK_DMA_BUF_SIZE);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, u_rx2, u_tx2, MOCK_DMA_BUF_SIZE);

    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_usart_disable(&usart.use_as__vsf_usart_t), fsm_rt_cpl);
    vsf_usart_fini(&usart.use_as__vsf_usart_t);
}

static void __vsf_test_hal_fault_recovery_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    vsf_test_perf_t perf;
    vsf_test_perf_init(&perf, 0u);
    uint64_t c0 = vsf_test_perf_cycles(&perf);

    switch (case_idx) {
    case 0u:
        __case_i2c_sda_stuck_9clk_recovery(ctx);
        break;
    case 1u:
        __case_i2c_nack_arlost_recovery(ctx);
        break;
    case 2u:
        __case_spi_uart_mid_dma_cancel(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    uint64_t c1 = vsf_test_perf_cycles(&perf);
    uint64_t elapsed_cycles = vsf_test_perf_elapsed_cycles(c0, c1);
    VSF_TEST_METRIC_CTX(ctx, "fault_recovery_cycles", "%llu", (unsigned long long)elapsed_cycles);
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_fault_recovery = {
    .name          = "hal.fault.recovery",
    .tags          = "hal,fault,recovery,i2c,spi,usart",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_hal_fault_recovery_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_fault_recovery);

#endif /* VSF_USE_TEST == ENABLED && HAL enabled */
