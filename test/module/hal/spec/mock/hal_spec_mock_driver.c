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
#if VSF_HAL_USE_EXTI == ENABLED
#include "hal/driver/common/template/vsf_template_exti.h"
#endif
#include "component/test/vsf_test/vsf_spec_runner.h"
#include "hal_spec_mock_driver.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/

#define __MOCK_DEF_INIT_CFG(__p, __extra)                                          \
    static vsf_err_t __m_##__p##_init(vsf_##__p##_t *p, vsf_##__p##_cfg_t *c)      \
    {                                                                              \
        VSF_HAL_ASSERT((p != NULL) && (c != NULL));                                \
        mock_##__p##_t *m = (mock_##__p##_t *)p;                                   \
        m->cfg = *c;                                                               \
        m->inited = 1u;                                                            \
        __extra                                                                    \
        return VSF_ERR_NONE;                                                       \
    }

#define __MOCK_DEF_FINI_CFG(__p, __extra)                                          \
    static void __m_##__p##_fini(vsf_##__p##_t *p)                                 \
    {                                                                              \
        mock_##__p##_t *m = (mock_##__p##_t *)p;                                   \
        memset(&m->cfg, 0, sizeof(m->cfg));                                        \
        m->inited = 0u;                                                            \
        __extra                                                                    \
    }

#define __MOCK_DEF_GET_CFG(__p)                                                    \
    static vsf_err_t __m_##__p##_get_cfg(vsf_##__p##_t *p, vsf_##__p##_cfg_t *c)   \
    {                                                                              \
        *c = ((mock_##__p##_t *)p)->cfg;                                           \
        return VSF_ERR_NONE;                                                       \
    }

#define __MOCK_DEF_EN(__p)                                                         \
    static fsm_rt_t __m_##__p##_en(vsf_##__p##_t *p)                               \
    {                                                                              \
        ((mock_##__p##_t *)p)->enabled = 1u;                                       \
        return fsm_rt_cpl;                                                         \
    }

#define __MOCK_DEF_DIS(__p, __extra)                                               \
    static fsm_rt_t __m_##__p##_dis(vsf_##__p##_t *p)                              \
    {                                                                              \
        mock_##__p##_t *m = (mock_##__p##_t *)p;                                   \
        m->enabled = 0u;                                                           \
        __extra                                                                    \
        return fsm_rt_cpl;                                                         \
    }

#define __MOCK_DEF_STATUS_DIRECT(__p)                                              \
    static vsf_##__p##_status_t __m_##__p##_st(vsf_##__p##_t *p)                   \
    {                                                                              \
        vsf_##__p##_status_t s = { .is_busy = ((mock_##__p##_t *)p)->busy };       \
        return s;                                                                  \
    }

#define __MOCK_DEF_STATUS_BASE(__p, __field)                                       \
    static vsf_##__p##_status_t __m_##__p##_st(vsf_##__p##_t *p)                   \
    {                                                                              \
        vsf_##__p##_status_t s = { 0 };                                            \
        s.use_as__vsf_peripheral_status_t.is_busy = ((mock_##__p##_t *)p)->__field;\
        return s;                                                                  \
    }

#define __MOCK_DEF_IRQ_OPS(__p)                                                                \
    static void __m_##__p##_irq_en(vsf_##__p##_t *p, vsf_##__p##_irq_mask_t mask)              \
    {                                                                                          \
        ((mock_##__p##_t *)p)->irq_mask |= mask;                                               \
    }                                                                                          \
    static void __m_##__p##_irq_dis(vsf_##__p##_t *p, vsf_##__p##_irq_mask_t mask)             \
    {                                                                                          \
        ((mock_##__p##_t *)p)->irq_mask &= ~mask;                                              \
    }                                                                                          \
    static vsf_##__p##_irq_mask_t __m_##__p##_irq_clr(vsf_##__p##_t *p, vsf_##__p##_irq_mask_t mask) \
    {                                                                                          \
        mock_##__p##_t *m = (mock_##__p##_t *)p;                                               \
        uint32_t prev = m->irq_mask;                                                           \
        m->irq_mask &= ~mask;                                                                  \
        return (vsf_##__p##_irq_mask_t)prev;                                                   \
    }

#define __MOCK_DEF_CTRL(__p, __ret)                                                \
    static vsf_err_t __m_##__p##_ctrl(vsf_##__p##_t *p, vsf_##__p##_ctrl_t c, void *arg) \
    {                                                                              \
        VSF_UNUSED_PARAM(p);                                                       \
        VSF_UNUSED_PARAM(c);                                                       \
        VSF_UNUSED_PARAM(arg);                                                     \
        return (__ret);                                                            \
    }

#define __MOCK_DEF_STD_CFG_EN_IRQ_CTRL(__p, __st_macro, __st_arg)                  \
    __MOCK_DEF_INIT_CFG(__p, m->busy = 0u;)                                        \
    __MOCK_DEF_FINI_CFG(__p, m->enabled = 0u; m->busy = 0u; m->irq_mask = 0u;)     \
    __MOCK_DEF_GET_CFG(__p)                                                        \
    __MOCK_DEF_EN(__p)                                                             \
    __MOCK_DEF_DIS(__p, m->busy = 0u;)                                             \
    __st_macro(__p, __st_arg)                                                      \
    __MOCK_DEF_IRQ_OPS(__p)                                                        \
    __MOCK_DEF_CTRL(__p, VSF_ERR_NONE)

#define __MOCK_OP_CFG(__p) \
    .init = __m_##__p##_init, .fini = __m_##__p##_fini, .get_configuration = __m_##__p##_get_cfg

#define __MOCK_OP_EN(__p) \
    .enable = __m_##__p##_en, .disable = __m_##__p##_dis

#define __MOCK_OP_IRQ(__p) \
    .irq_enable = __m_##__p##_irq_en, .irq_disable = __m_##__p##_irq_dis, .irq_clear = __m_##__p##_irq_clr

/*============================ TYPES =========================================*/

typedef enum hal_spec_mock_mutant_t {
    HAL_SPEC_MUTANT_NONE = 0,
    HAL_SPEC_MUTANT_I2C_SPURIOUS_STOP = 1,
    HAL_SPEC_MUTANT_I2C_ENABLE_UNINIT = 2,
    HAL_SPEC_MUTANT_I2C_REQ_DISABLED = 3,
    HAL_SPEC_MUTANT_SPI_REQ_DISABLED = 4,
    HAL_SPEC_MUTANT_USART_REQ_DISABLED = 5,
    HAL_SPEC_MUTANT_FLASH_WRITE_NO_ERASE = 6,
    HAL_SPEC_MUTANT_TIMER_LIVENESS = 7,
} hal_spec_mock_mutant_t;

static hal_spec_mock_mutant_t __hal_spec_mock_mutant = HAL_SPEC_MUTANT_NONE;

typedef struct mock_adc_t {
    vsf_adc_t use_as__vsf_adc_t;
    vsf_adc_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
    void *rx_buf;
    uint32_t len;
} mock_adc_t;

typedef struct mock_dac_t {
    vsf_dac_t use_as__vsf_dac_t;
    vsf_dac_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
} mock_dac_t;

typedef struct mock_dma_t {
    vsf_dma_t use_as__vsf_dma_t;
    vsf_dma_cfg_t cfg;
    vsf_dma_channel_cfg_t ch_cfg;
    uint8_t inited;
    uint8_t acquired;
    uint8_t busy;
    void *src;
    void *dst;
    uint32_t count;
} mock_dma_t;

typedef struct mock_eth_t {
    vsf_eth_t use_as__vsf_eth_t;
    vsf_eth_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
} mock_eth_t;

typedef struct mock_exti_t {
    vsf_exti_t use_as__vsf_exti_t;
    vsf_exti_channel_cfg_t ch_cfg;
    uint32_t irq_mask;
    uint32_t pending;
    uint8_t inited;
} mock_exti_t;

typedef struct mock_flash_t {
    vsf_flash_t use_as__vsf_flash_t;
    vsf_flash_cfg_t cfg;
    uint32_t irq_mask;
    uint32_t pending_evt;
    uint32_t write_sector_size;
    uint32_t erase_sector_size;
    uint32_t erase_calls;
    uint32_t write_one_calls;
    uint32_t write_multi_calls;
    uint32_t read_one_calls;
    uint32_t read_multi_calls;
    uint8_t none_sector_aligned_write;
    uint8_t none_sector_aligned_read;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
    uint8_t mem[8192];
} mock_flash_t;

typedef struct mock_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_pin_mask_t dir;
    vsf_gpio_pin_mask_t out;
    vsf_gpio_exti_irq_cfg_t exti_cfg;
} mock_gpio_t;

typedef struct mock_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_i2c_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
    uint32_t last_cnt;
    uint16_t addr;
    uint8_t *tx_buf;
    uint32_t tx_len;
    uint8_t *rx_buf;
    uint32_t rx_len;
} mock_i2c_t;

typedef struct mock_i2s_t {
    vsf_i2s_t use_as__vsf_i2s_t;
    vsf_i2s_cfg_t cfg;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
} mock_i2s_t;

typedef struct mock_pm_t {
    uint32_t domain_mask;
} mock_pm_t;

typedef struct mock_pwm_t {
    vsf_pwm_t use_as__vsf_pwm_t;
    vsf_pwm_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
} mock_pwm_t;

typedef struct mock_rng_t {
    vsf_rng_t use_as__vsf_rng_t;
    uint8_t inited;
    uint8_t busy;
    uint32_t *buf;
    uint32_t num;
    void *param;
    vsf_rng_on_ready_callback_t *cb;
} mock_rng_t;

typedef struct mock_rtc_t {
    vsf_rtc_t use_as__vsf_rtc_t;
    vsf_rtc_cfg_t cfg;
    uint8_t inited;
    uint8_t enabled;
    vsf_rtc_time_t sec;
    vsf_rtc_time_t ms;
} mock_rtc_t;

typedef struct mock_sdio_t {
    vsf_sdio_t use_as__vsf_sdio_t;
    vsf_sdio_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t busy;
} mock_sdio_t;

typedef struct mock_spi_t {
    vsf_spi_t use_as__vsf_spi_t;
    vsf_spi_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
    const void *tx_buf;
    void *rx_buf;
    uint32_t len;
} mock_spi_t;

typedef struct mock_timer_t {
    vsf_timer_t use_as__vsf_timer_t;
    vsf_timer_cfg_t cfg;
    uint32_t irq_mask;
    uint32_t counter;
    uint8_t inited;
    uint8_t enabled;
} mock_timer_t;

typedef struct mock_usart_t {
    vsf_usart_t use_as__vsf_usart_t;
    vsf_usart_cfg_t cfg;
    uint32_t irq_mask;
    uint8_t inited;
    uint8_t enabled;
    uint8_t busy;
    uint32_t tx_cnt;
    uint32_t rx_cnt;
    const uint8_t *tx_buf;
    uint8_t *rx_buf;
    uint8_t rx_active;
    uint8_t tx_active;
} mock_usart_t;

typedef struct mock_wdt_t {
    vsf_wdt_t use_as__vsf_wdt_t;
    vsf_wdt_cfg_t cfg;
    uint8_t inited;
    uint8_t enabled;
    uint32_t feed_cnt;
} mock_wdt_t;

/*============================ PROTOTYPES ====================================*/

static void __hal_spec_mock_sim_hw_event(const char *periph_name, void *inst_ptr, uint32_t event_type);

/*============================ IMPLEMENTATION ================================*/

#define __MOCK_ST_DIR_WRAP(__p, __unused) __MOCK_DEF_STATUS_DIRECT(__p)

/* ADC */
__MOCK_DEF_STD_CFG_EN_IRQ_CTRL(adc, __MOCK_ST_DIR_WRAP, 0)
static vsf_adc_capability_t __m_adc_cap(vsf_adc_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_adc_capability_t){ .irq_mask = VSF_ADC_IRQ_MASK_CPL, .max_data_bits = 12u, .channel_count = 4u };
}
static vsf_err_t __m_adc_req1(vsf_adc_t *p, vsf_adc_channel_cfg_t *cc, void *b)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(cc);
    VSF_UNUSED_PARAM(b);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_adc_chcfg(vsf_adc_t *p, vsf_adc_channel_cfg_t *cc, uint32_t n)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(cc);
    VSF_UNUSED_PARAM(n);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_adc_req(vsf_adc_t *p, void *b, uint_fast32_t n)
{
    mock_adc_t *m = (mock_adc_t *)p;
    m->rx_buf = b;
    m->len = (uint32_t)n;
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static const vsf_adc_op_t __m_adc_op = {
    __MOCK_OP_CFG(adc), __MOCK_OP_EN(adc), __MOCK_OP_IRQ(adc),
    .status = __m_adc_st, .capability = __m_adc_cap,
    .channel_request_once = __m_adc_req1, .channel_config = __m_adc_chcfg,
    .channel_request = __m_adc_req, .ctrl = __m_adc_ctrl,
};

/* DAC */
__MOCK_DEF_STD_CFG_EN_IRQ_CTRL(dac, __MOCK_ST_DIR_WRAP, 0)
static vsf_dac_capability_t __m_dac_cap(vsf_dac_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_dac_capability_t){ .irq_mask = VSF_DAC_IRQ_ALL_BITS_MASK,
                                   .max_resolution_bits = 12u,
                                   .min_resolution_bits = 8u,
                                   .channel_count = 4u };
}
static vsf_err_t __m_dac_req1(vsf_dac_t *p, vsf_dac_channel_cfg_t *cc, uint_fast16_t v)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(cc);
    VSF_UNUSED_PARAM(v);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dac_chcfg(vsf_dac_t *p, vsf_dac_channel_cfg_t *cc, uint_fast8_t n)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(cc);
    VSF_UNUSED_PARAM(n);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dac_req(vsf_dac_t *p, void *b, uint_fast32_t n)
{
    VSF_UNUSED_PARAM(b);
    VSF_UNUSED_PARAM(n);
    ((mock_dac_t *)p)->busy = 1u;
    return VSF_ERR_NONE;
}
static const vsf_dac_op_t __m_dac_op = {
    __MOCK_OP_CFG(dac), __MOCK_OP_EN(dac), __MOCK_OP_IRQ(dac),
    .status = __m_dac_st, .capability = __m_dac_cap,
    .channel_request_once = __m_dac_req1, .channel_config = __m_dac_chcfg,
    .channel_request = __m_dac_req, .ctrl = __m_dac_ctrl,
};

/* DMA */
__MOCK_DEF_INIT_CFG(dma, m->busy = 0u;)
__MOCK_DEF_GET_CFG(dma)
__MOCK_DEF_CTRL(dma, VSF_ERR_NONE)
static void __m_dma_fini(vsf_dma_t *p)
{
    mock_dma_t *m = (mock_dma_t *)p;
    m->inited = 0u;
    m->acquired = 0u;
    m->busy = 0u;
}
static vsf_dma_capability_t __m_dma_cap(vsf_dma_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_dma_capability_t){
        .irq_mask = VSF_DMA_IRQ_ALL_BITS_MASK, .channel_count = 8u, .irq_count = 8u, .addr_alignment = 1u
    };
}
static vsf_err_t __m_dma_acq(vsf_dma_t *p, vsf_dma_channel_hint_t *h)
{
    VSF_HAL_ASSERT((p != NULL) && (h != NULL));
    mock_dma_t *m = (mock_dma_t *)p;
    if (h->channel < 0) {
        h->channel = 0;
    }
    m->acquired = 1u;
    return VSF_ERR_NONE;
}
static void __m_dma_rel(vsf_dma_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(ch);
    mock_dma_t *m = (mock_dma_t *)p;
    m->acquired = 0u;
    m->busy = 0u;
}
static vsf_err_t __m_dma_ch_cfg(vsf_dma_t *p, uint8_t ch, vsf_dma_channel_cfg_t *c)
{
    VSF_HAL_ASSERT((p != NULL) && (c != NULL));
    VSF_UNUSED_PARAM(ch);
    ((mock_dma_t *)p)->ch_cfg = *c;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dma_ch_get_cfg(vsf_dma_t *p, uint8_t ch, vsf_dma_channel_cfg_t *c)
{
    VSF_UNUSED_PARAM(ch);
    *c = ((mock_dma_t *)p)->ch_cfg;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dma_ch_start(vsf_dma_t *p, uint8_t ch, vsf_dma_addr_t src, vsf_dma_addr_t dst, uint32_t cnt)
{
    VSF_HAL_ASSERT(p != NULL);
    if ((ch >= __m_dma_cap(p).channel_count) || (cnt == 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    mock_dma_t *m = (mock_dma_t *)p;
    m->src = (void *)src;
    m->dst = (void *)dst;
    m->count = cnt;
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dma_ch_cancel(vsf_dma_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(ch);
    ((mock_dma_t *)p)->busy = 0u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dma_sg_cfg(vsf_dma_t *p, uint8_t ch, vsf_dma_isr_t isr, vsf_dma_channel_sg_desc_t *d, uint32_t n)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    VSF_UNUSED_PARAM(isr);
    VSF_UNUSED_PARAM(d);
    VSF_UNUSED_PARAM(n);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_dma_sg_start(vsf_dma_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    return VSF_ERR_NONE;
}
static uint32_t __m_dma_get_cnt(vsf_dma_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(ch);
    return ((mock_dma_t *)p)->count;
}
static vsf_dma_channel_status_t __m_dma_ch_st(vsf_dma_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(ch);
    vsf_dma_channel_status_t s = { .is_busy = ((mock_dma_t *)p)->busy };
    return s;
}
static const vsf_dma_op_t __m_dma_op = {
    __MOCK_OP_CFG(dma), .capability = __m_dma_cap,
    .channel_acquire = __m_dma_acq, .channel_release = __m_dma_rel,
    .channel_config = __m_dma_ch_cfg, .channel_get_configuration = __m_dma_ch_get_cfg,
    .channel_start = __m_dma_ch_start, .channel_cancel = __m_dma_ch_cancel,
    .channel_sg_config_desc = __m_dma_sg_cfg, .channel_sg_start = __m_dma_sg_start,
    .channel_get_transferred_count = __m_dma_get_cnt, .channel_status = __m_dma_ch_st,
    .ctrl = __m_dma_ctrl,
};

/* ETH */
__MOCK_DEF_INIT_CFG(eth, m->busy = 0u;)
__MOCK_DEF_FINI_CFG(eth, m->enabled = 0u; m->busy = 0u; m->irq_mask = 0u;)
__MOCK_DEF_GET_CFG(eth)
__MOCK_DEF_EN(eth)
__MOCK_DEF_DIS(eth, )
__MOCK_DEF_IRQ_OPS(eth)
__MOCK_DEF_STATUS_BASE(eth, busy)
__MOCK_DEF_CTRL(eth, VSF_ERR_NONE)
static vsf_err_t __m_eth_send(vsf_eth_t *p, vsf_eth_send_buf_desc_t *b)
{
    VSF_UNUSED_PARAM(b);
    ((mock_eth_t *)p)->busy = 1u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_eth_recv(vsf_eth_t *p, vsf_eth_recv_buf_desc_t *b)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(b);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_eth_sg_send(vsf_eth_t *p, vsf_eth_send_sg_buf_desc_t *b, uint32_t n)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(b);
    VSF_UNUSED_PARAM(n);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_eth_sg_recv(vsf_eth_t *p, vsf_eth_recv_sg_buf_desc_t *b, uint32_t n)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(b);
    VSF_UNUSED_PARAM(n);
    return VSF_ERR_NONE;
}
static vsf_eth_capability_t __m_eth_cap(vsf_eth_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_eth_capability_t){ 0 };
}
static vsf_err_t __m_eth_phy_mode(vsf_eth_t *p, vsf_eth_phy_mode_t m)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(m);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_eth_phy_link(vsf_eth_t *p, vsf_eth_phy_mode_t *m)
{
    VSF_UNUSED_PARAM(p);
    *m = 0;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_eth_phy_rd(vsf_eth_t *p, uint16_t a, uint32_t *v)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(a);
    *v = 0u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_eth_phy_wr(vsf_eth_t *p, uint16_t a, uint32_t v)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(a);
    VSF_UNUSED_PARAM(v);
    return VSF_ERR_NONE;
}
static const vsf_eth_op_t __m_eth_op = {
    __MOCK_OP_CFG(eth), __MOCK_OP_EN(eth), __MOCK_OP_IRQ(eth),
    .send_request = __m_eth_send, .recv_request = __m_eth_recv,
    .send_sg_request = __m_eth_sg_send, .recv_sg_request = __m_eth_sg_recv,
    .ctrl = __m_eth_ctrl, .status = __m_eth_st, .capability = __m_eth_cap,
    .phy_set_mode = __m_eth_phy_mode, .phy_get_link_status = __m_eth_phy_link,
    .phy_read_reg = __m_eth_phy_rd, .phy_write_reg = __m_eth_phy_wr,
};

/* EXTI */
__MOCK_DEF_CTRL(exti, VSF_ERR_NONE)
static vsf_err_t __m_exti_init(vsf_exti_t *p)
{
    mock_exti_t *m = (mock_exti_t *)p;
    m->inited = 1u;
    m->irq_mask = 0u;
    m->pending = 0u;
    return VSF_ERR_NONE;
}
static void __m_exti_fini(vsf_exti_t *p)
{
    mock_exti_t *m = (mock_exti_t *)p;
    m->inited = 0u;
    m->irq_mask = 0u;
    m->pending = 0u;
    memset(&m->ch_cfg, 0, sizeof(m->ch_cfg));
}
static vsf_exti_status_t __m_exti_st(vsf_exti_t *p)
{
    mock_exti_t *m = (mock_exti_t *)p;
    return (vsf_exti_status_t){ .enable_mask = m->irq_mask, .status_mask = m->pending };
}
static vsf_exti_capability_t __m_exti_cap(vsf_exti_t *p)
{
    VSF_UNUSED_PARAM(p);
    vsf_exti_capability_t c = { 0 };
    c.support_edge_trigger = 1u;
    c.support_sw_trigger = 1u;
    c.channel_mask = 0xFFFFu;
    return c;
}
static vsf_err_t __m_exti_trig(vsf_exti_t *p, vsf_exti_channel_mask_t mask)
{
    ((mock_exti_t *)p)->pending |= mask;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_exti_cfg(vsf_exti_t *p, vsf_exti_channel_mask_t mask, vsf_exti_channel_cfg_t *c)
{
    VSF_UNUSED_PARAM(mask);
    ((mock_exti_t *)p)->ch_cfg = *c;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_exti_irq_en(vsf_exti_t *p, vsf_exti_channel_mask_t mask)
{
    ((mock_exti_t *)p)->irq_mask |= mask;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_exti_irq_dis(vsf_exti_t *p, vsf_exti_channel_mask_t mask)
{
    ((mock_exti_t *)p)->irq_mask &= ~mask;
    return VSF_ERR_NONE;
}
static vsf_exti_channel_mask_t __m_exti_irq_clr(vsf_exti_t *p, vsf_exti_channel_mask_t mask)
{
    mock_exti_t *m = (mock_exti_t *)p;
    uint32_t prev = m->pending;
    m->pending &= ~mask;
    return (vsf_exti_channel_mask_t)prev;
}
static const vsf_exti_op_t __m_exti_op = {
    .init = __m_exti_init, .fini = __m_exti_fini, .status = __m_exti_st, .capability = __m_exti_cap,
    .trigger = __m_exti_trig, .config_channels = __m_exti_cfg,
    .irq_enable = __m_exti_irq_en, .irq_disable = __m_exti_irq_dis, .irq_clear = __m_exti_irq_clr,
    .ctrl = __m_exti_ctrl,
};

/* FLASH */
static void __mock_flash_reset_state(mock_flash_t *m)
{
    m->busy = 0u;
    m->pending_evt = 0u;
    m->erase_calls = 0u;
    m->write_one_calls = 0u;
    m->write_multi_calls = 0u;
    m->read_one_calls = 0u;
    m->read_multi_calls = 0u;
    memset(m->mem, 0xFF, sizeof(m->mem));
}
static vsf_err_t __m_flash_init(vsf_flash_t *p, vsf_flash_cfg_t *c)
{
    mock_flash_t *m = (mock_flash_t *)p;
    m->cfg = *c;
    m->inited = 1u;
    __mock_flash_reset_state(m);
    return VSF_ERR_NONE;
}
static void __m_flash_fini(vsf_flash_t *p)
{
    mock_flash_t *m = (mock_flash_t *)p;
    m->inited = 0u;
    m->enabled = 0u;
    m->busy = 0u;
    m->pending_evt = 0u;
    m->irq_mask = 0u;
}
__MOCK_DEF_GET_CFG(flash)
__MOCK_DEF_EN(flash)
__MOCK_DEF_DIS(flash, )
__MOCK_DEF_STATUS_DIRECT(flash)
__MOCK_DEF_IRQ_OPS(flash)
__MOCK_DEF_CTRL(flash, VSF_ERR_NONE)
static vsf_flash_capability_t __m_flash_cap(vsf_flash_t *p)
{
    mock_flash_t *m = (mock_flash_t *)p;
    return (vsf_flash_capability_t){
        .irq_mask = VSF_FLASH_IRQ_ALL_BITS_MASK,
        .max_size = 4096u,
        .erase_sector_size = (m->erase_sector_size > 0u) ? m->erase_sector_size : 4096u,
        .write_sector_size = (m->write_sector_size > 0u) ? m->write_sector_size : 512u,
        .none_sector_aligned_write = m->none_sector_aligned_write,
        .none_sector_aligned_read = m->none_sector_aligned_read,
    };
}
static vsf_err_t __m_flash_erase1(vsf_flash_t *p, vsf_flash_size_t off)
{
    mock_flash_t *m = (mock_flash_t *)p;
    uint32_t esz = (m->erase_sector_size > 0u) ? m->erase_sector_size : 4096u;
    if ((off > sizeof(m->mem)) || (esz > (sizeof(m->mem) - off))) {
        return VSF_ERR_INVALID_RANGE;
    }
    memset(m->mem + off, 0xFF, esz);
    m->erase_calls++;
    m->busy = 1u;
    m->pending_evt = VSF_FLASH_IRQ_ERASE_MASK;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_flash_erase_n(vsf_flash_t *p, vsf_flash_size_t off, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)p;
    if ((sz == 0u) || (off > sizeof(m->mem)) || (sz > (sizeof(m->mem) - off))) {
        return VSF_ERR_INVALID_RANGE;
    }
    memset(m->mem + off, 0xFF, sz);
    m->erase_calls++;
    m->busy = 1u;
    m->pending_evt = VSF_FLASH_IRQ_ERASE_MASK;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_flash_erase_all(vsf_flash_t *p)
{
    return __m_flash_erase_n(p, 0u, sizeof(((mock_flash_t *)p)->mem));
}
static vsf_err_t __m_flash_rw_common(mock_flash_t *m, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz,
                                     bool is_write)
{
    uint32_t wsz = (m->write_sector_size > 0u) ? m->write_sector_size : 512u;
    uint8_t unaligned_ok = is_write ? m->none_sector_aligned_write : m->none_sector_aligned_read;
    if ((buf == NULL) || (sz == 0u) || (off > sizeof(m->mem)) || (sz > (sizeof(m->mem) - off))) {
        return VSF_ERR_INVALID_RANGE;
    }
    if ((unaligned_ok == 0u) && (((off % wsz) != 0u) || ((sz % wsz) != 0u))) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (is_write) {
        for (uint32_t i = 0u; i < sz; i++) {
            if ((m->mem[off + i] & buf[i]) != buf[i]) {
                return VSF_ERR_FAIL;
            }
        }
        for (uint32_t i = 0u; i < sz; i++) {
            m->mem[off + i] &= buf[i];
        }
        m->pending_evt = VSF_FLASH_IRQ_WRITE_MASK;
    } else {
        memcpy(buf, m->mem + off, sz);
        m->pending_evt = VSF_FLASH_IRQ_READ_MASK;
    }
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_flash_write1(vsf_flash_t *p, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)p;
    uint32_t wsz = (m->write_sector_size > 0u) ? m->write_sector_size : 512u;
    if (sz > wsz) {
        return VSF_ERR_INVALID_RANGE;
    }
    vsf_err_t err = __m_flash_rw_common(m, off, buf, sz, true);
    if (err == VSF_ERR_NONE) {
        m->write_one_calls++;
    }
    return err;
}
static vsf_err_t __m_flash_write_n(vsf_flash_t *p, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)p;
    vsf_err_t err = __m_flash_rw_common(m, off, buf, sz, true);
    if (err == VSF_ERR_NONE) {
        m->write_multi_calls++;
    }
    return err;
}
static vsf_err_t __m_flash_read1(vsf_flash_t *p, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)p;
    uint32_t wsz = (m->write_sector_size > 0u) ? m->write_sector_size : 512u;
    if (sz > wsz) {
        return VSF_ERR_INVALID_RANGE;
    }
    vsf_err_t err = __m_flash_rw_common(m, off, buf, sz, false);
    if (err == VSF_ERR_NONE) {
        m->read_one_calls++;
    }
    return err;
}
static vsf_err_t __m_flash_read_n(vsf_flash_t *p, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)p;
    vsf_err_t err = __m_flash_rw_common(m, off, buf, sz, false);
    if (err == VSF_ERR_NONE) {
        m->read_multi_calls++;
    }
    return err;
}
static const vsf_flash_op_t __m_flash_op = {
    __MOCK_OP_CFG(flash), __MOCK_OP_EN(flash), __MOCK_OP_IRQ(flash),
    .status = __m_flash_st, .capability = __m_flash_cap,
    .erase_one_sector = __m_flash_erase1, .erase_multi_sector = __m_flash_erase_n, .erase_all = __m_flash_erase_all,
    .write_one_sector = __m_flash_write1, .write_multi_sector = __m_flash_write_n,
    .read_one_sector = __m_flash_read1, .read_multi_sector = __m_flash_read_n,
    .ctrl = __m_flash_ctrl,
};

/* GPIO */
__MOCK_DEF_CTRL(gpio, VSF_ERR_NONE)
static vsf_gpio_capability_t __m_gpio_cap(vsf_gpio_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_gpio_capability_t){ .support_interrupt = 1u, .pin_count = 32u, .pin_mask = 0xFFFFFFFFu };
}
static vsf_err_t __m_gpio_cfg_pins(vsf_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_cfg_t *c)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(m);
    VSF_UNUSED_PARAM(c);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_gpio_get_pin_cfg(vsf_gpio_t *p, uint16_t idx, vsf_gpio_cfg_t *c)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(idx);
    memset(c, 0, sizeof(*c));
    return VSF_ERR_NONE;
}
static void __m_gpio_set_dir(vsf_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_pin_mask_t d)
{
    mock_gpio_t *g = (mock_gpio_t *)p;
    g->dir = (g->dir & ~m) | (d & m);
}
static vsf_gpio_pin_mask_t __m_gpio_get_dir(vsf_gpio_t *p, vsf_gpio_pin_mask_t m)
{
    return ((mock_gpio_t *)p)->dir & m;
}
static void __m_gpio_set_in(vsf_gpio_t *p, vsf_gpio_pin_mask_t m) { ((mock_gpio_t *)p)->dir &= ~m; }
static void __m_gpio_set_out(vsf_gpio_t *p, vsf_gpio_pin_mask_t m) { ((mock_gpio_t *)p)->dir |= m; }
static void __m_gpio_sw_dir(vsf_gpio_t *p, vsf_gpio_pin_mask_t m) { ((mock_gpio_t *)p)->dir ^= m; }
static vsf_gpio_pin_mask_t __m_gpio_read(vsf_gpio_t *p)
{
    mock_gpio_t *g = (mock_gpio_t *)p;
    return g->out & g->dir;
}
static vsf_gpio_pin_mask_t __m_gpio_read_out(vsf_gpio_t *p) { return ((mock_gpio_t *)p)->out; }
static void __m_gpio_write(vsf_gpio_t *p, vsf_gpio_pin_mask_t m, vsf_gpio_pin_mask_t v)
{
    mock_gpio_t *g = (mock_gpio_t *)p;
    g->out = (g->out & ~m) | (v & m);
}
static void __m_gpio_set(vsf_gpio_t *p, vsf_gpio_pin_mask_t m) { ((mock_gpio_t *)p)->out |= m; }
static void __m_gpio_clr(vsf_gpio_t *p, vsf_gpio_pin_mask_t m) { ((mock_gpio_t *)p)->out &= ~m; }
static void __m_gpio_tgl(vsf_gpio_t *p, vsf_gpio_pin_mask_t m) { ((mock_gpio_t *)p)->out ^= m; }
static void __m_gpio_oas(vsf_gpio_t *p, vsf_gpio_pin_mask_t m)
{
    __m_gpio_set_out(p, m);
    __m_gpio_set(p, m);
}
static void __m_gpio_oac(vsf_gpio_t *p, vsf_gpio_pin_mask_t m)
{
    __m_gpio_set_out(p, m);
    __m_gpio_clr(p, m);
}
static vsf_err_t __m_gpio_exti_cfg(vsf_gpio_t *p, vsf_gpio_exti_irq_cfg_t *c)
{
    ((mock_gpio_t *)p)->exti_cfg = *c;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_gpio_exti_get_cfg(vsf_gpio_t *p, vsf_gpio_exti_irq_cfg_t *c)
{
    *c = ((mock_gpio_t *)p)->exti_cfg;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_gpio_exti_en(vsf_gpio_t *p, vsf_gpio_pin_mask_t m)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(m);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_gpio_exti_dis(vsf_gpio_t *p, vsf_gpio_pin_mask_t m)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(m);
    return VSF_ERR_NONE;
}
static vsf_gpio_pin_mask_t __m_gpio_exti_clr(vsf_gpio_t *p, vsf_gpio_pin_mask_t m)
{
    VSF_UNUSED_PARAM(p);
    return m;
}
static const vsf_gpio_op_t __m_gpio_op = {
    .capability = __m_gpio_cap,
    .port_config_pins = __m_gpio_cfg_pins, .get_pin_configuration = __m_gpio_get_pin_cfg,
    .set_direction = __m_gpio_set_dir, .get_direction = __m_gpio_get_dir,
    .set_input = __m_gpio_set_in, .set_output = __m_gpio_set_out, .switch_direction = __m_gpio_sw_dir,
    .read = __m_gpio_read, .read_output_register = __m_gpio_read_out, .write = __m_gpio_write,
    .set = __m_gpio_set, .clear = __m_gpio_clr, .toggle = __m_gpio_tgl,
    .output_and_set = __m_gpio_oas, .output_and_clear = __m_gpio_oac,
    .exti_irq_config = __m_gpio_exti_cfg, .exti_irq_get_configuration = __m_gpio_exti_get_cfg,
    .exti_irq_enable = __m_gpio_exti_en, .exti_irq_disable = __m_gpio_exti_dis, .exti_irq_clear = __m_gpio_exti_clr,
    .ctrl = __m_gpio_ctrl,
};

/* I2C */
__MOCK_DEF_INIT_CFG(i2c, m->busy = 0u;)
__MOCK_DEF_FINI_CFG(i2c, m->enabled = 0u; m->busy = 0u; m->irq_mask = 0u; m->tx_buf = NULL; m->tx_len = 0u;
                    m->rx_buf = NULL; m->rx_len = 0u;)
__MOCK_DEF_GET_CFG(i2c)
__MOCK_DEF_DIS(i2c, m->busy = 0u;)
__MOCK_DEF_IRQ_OPS(i2c)
__MOCK_DEF_STATUS_DIRECT(i2c)
__MOCK_DEF_CTRL(i2c, VSF_ERR_NOT_SUPPORT)
static fsm_rt_t __m_i2c_en(vsf_i2c_t *p)
{
    mock_i2c_t *m = (mock_i2c_t *)p;
    if ((m->inited == 0u) && (__hal_spec_mock_mutant != HAL_SPEC_MUTANT_I2C_ENABLE_UNINIT)) {
        return fsm_rt_err;
    }
    m->enabled = 1u;
    return fsm_rt_cpl;
}
static vsf_i2c_capability_t __m_i2c_cap(vsf_i2c_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_i2c_capability_t){ .irq_mask = VSF_I2C_IRQ_ALL_BITS_MASK,
                                   .support_no_start = 1u,
                                   .support_no_stop = 1u,
                                   .support_restart = 1u,
                                   .max_transfer_size = 0xFFFFu };
}
static fsm_rt_t __m_i2c_mfifo(vsf_i2c_t *p, uint16_t a, vsf_i2c_cmd_t cmd, uint_fast16_t cnt, uint8_t *b,
                              vsf_i2c_cmd_t *cur, uint_fast16_t *nack)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(a);
    VSF_UNUSED_PARAM(cmd);
    VSF_UNUSED_PARAM(cnt);
    VSF_UNUSED_PARAM(b);
    VSF_UNUSED_PARAM(cur);
    VSF_UNUSED_PARAM(nack);
    return fsm_rt_cpl;
}
static vsf_err_t __m_i2c_mreq(vsf_i2c_t *p, uint16_t a, vsf_i2c_cmd_t cmd, uint_fast16_t cnt, uint8_t *b)
{
    VSF_HAL_ASSERT(p != NULL);
    if ((cnt > 0u) && (b == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    mock_i2c_t *m = (mock_i2c_t *)p;
    if (((m->inited == 0u) || (m->enabled == 0u)) && (__hal_spec_mock_mutant != HAL_SPEC_MUTANT_I2C_REQ_DISABLED)) {
        return VSF_ERR_FAIL;
    }
    m->addr = a;
    m->last_cnt = (uint32_t)cnt;
    if (((cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ) && (cnt > 0u) && (b != NULL)) {
        m->rx_buf = b;
        m->rx_len = (uint32_t)cnt;
    } else {
        if (((cmd & VSF_I2C_CMD_RW_MASK) != VSF_I2C_CMD_READ) && (cnt > 0u) && (b != NULL)) {
            m->tx_buf = b;
            m->tx_len = (uint32_t)cnt;
        }
        m->rx_buf = NULL;
        m->rx_len = 0u;
    }
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static uint_fast16_t __m_i2c_mcnt(vsf_i2c_t *p) { return (uint_fast16_t)((mock_i2c_t *)p)->last_cnt; }
static uint_fast16_t __m_i2c_sfifo(vsf_i2c_t *p, bool tx_rx, uint_fast16_t cnt, uint8_t *b)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(tx_rx);
    VSF_UNUSED_PARAM(b);
    return cnt;
}
static vsf_err_t __m_i2c_sreq(vsf_i2c_t *p, bool tx_rx, uint_fast16_t cnt, uint8_t *b)
{
    VSF_UNUSED_PARAM(tx_rx);
    VSF_UNUSED_PARAM(b);
    mock_i2c_t *m = (mock_i2c_t *)p;
    m->last_cnt = (uint32_t)cnt;
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static uint_fast16_t __m_i2c_scnt(vsf_i2c_t *p) { return (uint_fast16_t)((mock_i2c_t *)p)->last_cnt; }
static const vsf_i2c_op_t __m_i2c_op = {
    __MOCK_OP_CFG(i2c), __MOCK_OP_EN(i2c), __MOCK_OP_IRQ(i2c),
    .status = __m_i2c_st, .capability = __m_i2c_cap,
    .master_fifo_transfer = __m_i2c_mfifo, .master_request = __m_i2c_mreq, .master_get_transferred_count = __m_i2c_mcnt,
    .slave_fifo_transfer = __m_i2c_sfifo, .slave_request = __m_i2c_sreq, .slave_get_transferred_count = __m_i2c_scnt,
    .ctrl = __m_i2c_ctrl,
};

/* I2S */
__MOCK_DEF_INIT_CFG(i2s, m->busy = 0u;)
__MOCK_DEF_FINI_CFG(i2s, m->enabled = 0u; m->busy = 0u;)
__MOCK_DEF_GET_CFG(i2s)
__MOCK_DEF_EN(i2s)
__MOCK_DEF_DIS(i2s, m->busy = 0u;)
__MOCK_DEF_STATUS_BASE(i2s, busy)
__MOCK_DEF_CTRL(i2s, VSF_ERR_NONE)
static vsf_err_t __m_i2s_tx_init(vsf_i2s_t *p, vsf_i2s_cfg_t *c) { return __m_i2s_init(p, c); }
static void __m_i2s_tx_fini(vsf_i2s_t *p) { __m_i2s_fini(p); }
static vsf_err_t __m_i2s_tx_get_cfg(vsf_i2s_t *p, vsf_i2s_cfg_t *c) { return __m_i2s_get_cfg(p, c); }
static vsf_err_t __m_i2s_tx_start(vsf_i2s_t *p) { ((mock_i2s_t *)p)->busy = 1u; return VSF_ERR_NONE; }
static vsf_err_t __m_i2s_rx_init(vsf_i2s_t *p, vsf_i2s_cfg_t *c) { return __m_i2s_init(p, c); }
static void __m_i2s_rx_fini(vsf_i2s_t *p) { __m_i2s_fini(p); }
static vsf_err_t __m_i2s_rx_get_cfg(vsf_i2s_t *p, vsf_i2s_cfg_t *c) { return __m_i2s_get_cfg(p, c); }
static vsf_err_t __m_i2s_rx_start(vsf_i2s_t *p) { ((mock_i2s_t *)p)->busy = 1u; return VSF_ERR_NONE; }
static vsf_i2s_capability_t __m_i2s_cap(vsf_i2s_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_i2s_capability_t){ .i2s_capability = { .is_src_supported = true, .is_dbuffer_supported = true } };
}
static const vsf_i2s_op_t __m_i2s_op = {
    __MOCK_OP_CFG(i2s), __MOCK_OP_EN(i2s),
    .tx_init = __m_i2s_tx_init, .tx_fini = __m_i2s_tx_fini,
    .tx_get_configuration = __m_i2s_tx_get_cfg, .tx_start = __m_i2s_tx_start,
    .rx_init = __m_i2s_rx_init, .rx_fini = __m_i2s_rx_fini,
    .rx_get_configuration = __m_i2s_rx_get_cfg, .rx_start = __m_i2s_rx_start,
    .status = __m_i2s_st, .capability = __m_i2s_cap, .ctrl = __m_i2s_ctrl,
};

/* PWM */
__MOCK_DEF_INIT_CFG(pwm, )
__MOCK_DEF_FINI_CFG(pwm, m->enabled = 0u; m->irq_mask = 0u;)
__MOCK_DEF_GET_CFG(pwm)
__MOCK_DEF_EN(pwm)
__MOCK_DEF_DIS(pwm, )
__MOCK_DEF_IRQ_OPS(pwm)
__MOCK_DEF_CTRL(pwm, VSF_ERR_NONE)
static vsf_pwm_capability_t __m_pwm_cap(vsf_pwm_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_pwm_capability_t){ .max_freq = 10000000u, .min_freq = 1000u };
}
static vsf_err_t __m_pwm_set(vsf_pwm_t *p, uint8_t ch, uint32_t per, uint32_t pulse)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    VSF_UNUSED_PARAM(per);
    VSF_UNUSED_PARAM(pulse);
    return VSF_ERR_NONE;
}
static uint32_t __m_pwm_get_freq(vsf_pwm_t *p) { return ((mock_pwm_t *)p)->cfg.freq; }
static const vsf_pwm_op_t __m_pwm_op = {
    __MOCK_OP_CFG(pwm), __MOCK_OP_EN(pwm), __MOCK_OP_IRQ(pwm),
    .capability = __m_pwm_cap, .set = __m_pwm_set, .get_freq = __m_pwm_get_freq, .ctrl = __m_pwm_ctrl,
};

/* RNG */
__MOCK_DEF_CTRL(rng, VSF_ERR_NONE)
static vsf_err_t __m_rng_init(vsf_rng_t *p) { ((mock_rng_t *)p)->inited = 1u; return VSF_ERR_NONE; }
static void __m_rng_fini(vsf_rng_t *p)
{
    mock_rng_t *m = (mock_rng_t *)p;
    m->inited = 0u;
    m->busy = 0u;
    m->cb = NULL;
}
static vsf_rng_capability_t __m_rng_cap(vsf_rng_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_rng_capability_t){ 0 };
}
static vsf_err_t __m_rng_gen(vsf_rng_t *p, uint32_t *buf, uint32_t num, void *param, vsf_rng_on_ready_callback_t *cb)
{
    mock_rng_t *m = (mock_rng_t *)p;
    m->buf = buf;
    m->num = num;
    m->param = param;
    m->cb = cb;
    m->busy = 1u;
    for (uint32_t i = 0u; i < num; i++) {
        buf[i] = 0x5A5A0001u + i;
    }
    return VSF_ERR_NONE;
}
static const vsf_rng_op_t __m_rng_op = {
    .init = __m_rng_init, .fini = __m_rng_fini, .capability = __m_rng_cap,
    .generate_request = __m_rng_gen, .ctrl = __m_rng_ctrl,
};

/* RTC */
__MOCK_DEF_INIT_CFG(rtc, )
__MOCK_DEF_FINI_CFG(rtc, m->enabled = 0u;)
__MOCK_DEF_GET_CFG(rtc)
__MOCK_DEF_EN(rtc)
__MOCK_DEF_DIS(rtc, )
__MOCK_DEF_CTRL(rtc, VSF_ERR_NONE)
static vsf_rtc_capability_t __m_rtc_cap(vsf_rtc_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_rtc_capability_t){ .irq_mask = VSF_RTC_IRQ_MASK_ALARM };
}
static vsf_err_t __m_rtc_get(vsf_rtc_t *p, vsf_rtc_tm_t *tm)
{
    VSF_UNUSED_PARAM(p);
    memset(tm, 0, sizeof(*tm));
    return VSF_ERR_NONE;
}
static vsf_err_t __m_rtc_set(vsf_rtc_t *p, const vsf_rtc_tm_t *tm)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(tm);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_rtc_get_time(vsf_rtc_t *p, vsf_rtc_time_t *sec, vsf_rtc_time_t *ms)
{
    mock_rtc_t *m = (mock_rtc_t *)p;
    *sec = m->sec;
    *ms = m->ms;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_rtc_set_time(vsf_rtc_t *p, vsf_rtc_time_t sec, vsf_rtc_time_t ms)
{
    mock_rtc_t *m = (mock_rtc_t *)p;
    m->sec = sec;
    m->ms = ms;
    return VSF_ERR_NONE;
}
static const vsf_rtc_op_t __m_rtc_op = {
    __MOCK_OP_CFG(rtc), __MOCK_OP_EN(rtc), .capability = __m_rtc_cap,
    .get = __m_rtc_get, .set = __m_rtc_set, .get_time = __m_rtc_get_time, .set_time = __m_rtc_set_time,
    .ctrl = __m_rtc_ctrl,
};

/* SDIO */
__MOCK_DEF_INIT_CFG(sdio, m->busy = 0u;)
__MOCK_DEF_FINI_CFG(sdio, m->busy = 0u; m->irq_mask = 0u;)
__MOCK_DEF_GET_CFG(sdio)
__MOCK_DEF_IRQ_OPS(sdio)
__MOCK_DEF_STATUS_BASE(sdio, busy)
__MOCK_DEF_CTRL(sdio, VSF_ERR_NONE)
static vsf_sdio_capability_t __m_sdio_cap(vsf_sdio_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_sdio_capability_t){ .bus_width = SDIO_CAP_BUS_WIDTH_8, .max_freq_hz = 50000000u };
}
static vsf_err_t __m_sdio_set_clk(vsf_sdio_t *p, uint32_t hz, bool ddr)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(hz);
    VSF_UNUSED_PARAM(ddr);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_sdio_set_bw(vsf_sdio_t *p, uint8_t bw)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(bw);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_sdio_req(vsf_sdio_t *p, vsf_sdio_req_t *r)
{
    VSF_UNUSED_PARAM(r);
    ((mock_sdio_t *)p)->busy = 1u;
    return VSF_ERR_NONE;
}
static const vsf_sdio_op_t __m_sdio_op = {
    __MOCK_OP_CFG(sdio), __MOCK_OP_IRQ(sdio), .status = __m_sdio_st, .capability = __m_sdio_cap,
    .set_clock = __m_sdio_set_clk, .set_bus_width = __m_sdio_set_bw, .host_request = __m_sdio_req,
    .ctrl = __m_sdio_ctrl,
};

/* SPI */
__MOCK_DEF_INIT_CFG(spi, m->busy = 0u;)
__MOCK_DEF_FINI_CFG(spi, m->enabled = 0u; m->busy = 0u; m->irq_mask = 0u;)
__MOCK_DEF_GET_CFG(spi)
__MOCK_DEF_EN(spi)
__MOCK_DEF_IRQ_OPS(spi)
__MOCK_DEF_STATUS_DIRECT(spi)
__MOCK_DEF_CTRL(spi, VSF_ERR_NONE)
static fsm_rt_t __m_spi_dis(vsf_spi_t *p)
{
    mock_spi_t *m = (mock_spi_t *)p;
    if (m->busy != 0u) {
        return fsm_rt_err;
    }
    m->enabled = 0u;
    return fsm_rt_cpl;
}
static vsf_spi_capability_t __m_spi_cap(vsf_spi_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_spi_capability_t){
        .irq_mask = VSF_SPI_IRQ_ALL_BITS_MASK, .support_hardware_cs = 1u, .support_software_cs = 1u, .cs_count = 1u
    };
}
static vsf_err_t __m_spi_cs_act(vsf_spi_t *p, uint_fast8_t idx)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(idx);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_spi_cs_inact(vsf_spi_t *p, uint_fast8_t idx)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(idx);
    return VSF_ERR_NONE;
}
static void __m_spi_fifo(vsf_spi_t *p, void *out_b, uint_fast32_t *out_off, void *in_b, uint_fast32_t *in_off,
                         uint_fast32_t cnt)
{
    VSF_UNUSED_PARAM(p);
    if ((out_b != NULL) && (in_b != NULL)) {
        memcpy(in_b, out_b, cnt);
    }
    if (out_off != NULL) {
        *out_off = cnt;
    }
    if (in_off != NULL) {
        *in_off = cnt;
    }
}
static vsf_err_t __m_spi_req(vsf_spi_t *p, void *out_b, void *in_b, uint_fast32_t cnt)
{
    mock_spi_t *m = (mock_spi_t *)p;
    if (((m->inited == 0u) || (m->enabled == 0u)) && (__hal_spec_mock_mutant != HAL_SPEC_MUTANT_SPI_REQ_DISABLED)) {
        return VSF_ERR_FAIL;
    }
    if (((out_b == NULL) && (in_b == NULL)) || (cnt == 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    m->tx_buf = out_b;
    m->rx_buf = in_b;
    m->len = (uint32_t)cnt;
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_spi_cancel(vsf_spi_t *p)
{
    mock_spi_t *m = (mock_spi_t *)p;
    m->busy = 0u;
    m->tx_buf = NULL;
    m->rx_buf = NULL;
    m->len = 0u;
    return VSF_ERR_NONE;
}
static void __m_spi_get_cnt(vsf_spi_t *p, uint_fast32_t *sent, uint_fast32_t *recv)
{
    mock_spi_t *m = (mock_spi_t *)p;
    if (sent != NULL) {
        *sent = m->len;
    }
    if (recv != NULL) {
        *recv = m->len;
    }
}
static const vsf_spi_op_t __m_spi_op = {
    __MOCK_OP_CFG(spi), __MOCK_OP_EN(spi), __MOCK_OP_IRQ(spi),
    .status = __m_spi_st, .capability = __m_spi_cap,
    .cs_active = __m_spi_cs_act, .cs_inactive = __m_spi_cs_inact,
    .fifo_transfer = __m_spi_fifo, .request_transfer = __m_spi_req,
    .cancel_transfer = __m_spi_cancel, .get_transferred_count = __m_spi_get_cnt,
    .ctrl = __m_spi_ctrl,
};

/* TIMER */
__MOCK_DEF_INIT_CFG(timer, )
__MOCK_DEF_FINI_CFG(timer, m->enabled = 0u; m->irq_mask = 0u;)
__MOCK_DEF_GET_CFG(timer)
__MOCK_DEF_EN(timer)
__MOCK_DEF_DIS(timer, )
__MOCK_DEF_IRQ_OPS(timer)
__MOCK_DEF_STATUS_BASE(timer, enabled)
__MOCK_DEF_CTRL(timer, VSF_ERR_NONE)
static vsf_timer_capability_t __m_timer_cap(vsf_timer_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_timer_capability_t){ .irq_mask = VSF_TIMER_IRQ_MASK_OVERFLOW, .timer_bitlen = 32u };
}
static vsf_err_t __m_timer_set_per(vsf_timer_t *p, uint32_t per)
{
    ((mock_timer_t *)p)->cfg.period = per;
    return VSF_ERR_NONE;
}
static uint32_t __m_timer_get_cnt(vsf_timer_t *p) { return ((mock_timer_t *)p)->counter; }
static vsf_err_t __m_timer_set_cnt(vsf_timer_t *p, uint32_t val, vsf_timer_set_counter_mode_t mode)
{
    VSF_UNUSED_PARAM(mode);
    ((mock_timer_t *)p)->counter = val;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_timer_ch_cfg(vsf_timer_t *p, uint8_t ch, vsf_timer_channel_cfg_t *cc)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    VSF_UNUSED_PARAM(cc);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_timer_ch_start(vsf_timer_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_timer_ch_stop(vsf_timer_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_timer_ch_req_start(vsf_timer_t *p, uint8_t ch, vsf_timer_channel_request_t *r)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    VSF_UNUSED_PARAM(r);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_timer_ch_req_stop(vsf_timer_t *p, uint8_t ch)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    return VSF_ERR_NONE;
}
static vsf_err_t __m_timer_ch_ctrl(vsf_timer_t *p, uint8_t ch, vsf_timer_channel_ctrl_t c, void *arg)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(ch);
    VSF_UNUSED_PARAM(c);
    VSF_UNUSED_PARAM(arg);
    return VSF_ERR_NONE;
}
static const vsf_timer_op_t __m_timer_op = {
    __MOCK_OP_CFG(timer), __MOCK_OP_EN(timer), __MOCK_OP_IRQ(timer),
    .status = __m_timer_st, .capability = __m_timer_cap,
    .set_period = __m_timer_set_per, .get_counter = __m_timer_get_cnt, .set_counter = __m_timer_set_cnt,
    .ctrl = __m_timer_ctrl,
    .channel_config = __m_timer_ch_cfg, .channel_start = __m_timer_ch_start, .channel_stop = __m_timer_ch_stop,
    .channel_request_start = __m_timer_ch_req_start, .channel_request_stop = __m_timer_ch_req_stop,
    .channel_ctrl = __m_timer_ch_ctrl,
};

/* USART */
__MOCK_DEF_INIT_CFG(usart, m->busy = 0u; m->rx_active = 0u; m->tx_active = 0u; m->rx_cnt = 0u; m->tx_cnt = 0u;
                    m->rx_buf = NULL; m->tx_buf = NULL;)
__MOCK_DEF_FINI_CFG(usart, m->enabled = 0u; m->busy = 0u; m->irq_mask = 0u;)
__MOCK_DEF_GET_CFG(usart)
__MOCK_DEF_EN(usart)
__MOCK_DEF_DIS(usart, m->busy = 0u;)
__MOCK_DEF_IRQ_OPS(usart)
__MOCK_DEF_STATUS_DIRECT(usart)
__MOCK_DEF_CTRL(usart, VSF_ERR_NONE)
static vsf_usart_capability_t __m_usart_cap(vsf_usart_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_usart_capability_t){ .irq_mask = VSF_USART_IRQ_ALL_BITS_MASK,
                                     .max_baudrate = 921600u,
                                     .min_baudrate = 4800u,
                                     .txfifo_depth = 64u,
                                     .rxfifo_depth = 64u,
                                     .max_data_bits = 9u,
                                     .min_data_bits = 8u };
}
static uint_fast32_t __m_usart_rx_cnt(vsf_usart_t *p) { VSF_UNUSED_PARAM(p); return 0u; }
static uint_fast32_t __m_usart_rx_rd(vsf_usart_t *p, void *b, uint_fast32_t cnt)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(b);
    VSF_UNUSED_PARAM(cnt);
    return 0u;
}
static uint_fast32_t __m_usart_tx_free(vsf_usart_t *p) { VSF_UNUSED_PARAM(p); return 64u; }
static uint_fast32_t __m_usart_tx_wr(vsf_usart_t *p, void *b, uint_fast32_t cnt)
{
    VSF_UNUSED_PARAM(p);
    VSF_UNUSED_PARAM(b);
    return cnt;
}
static vsf_err_t __m_usart_req_rx(vsf_usart_t *p, void *b, uint_fast32_t cnt)
{
    mock_usart_t *m = (mock_usart_t *)p;
    if (((m->inited == 0u) || (m->enabled == 0u)) && (__hal_spec_mock_mutant != HAL_SPEC_MUTANT_USART_REQ_DISABLED)) {
        return VSF_ERR_FAIL;
    }
    if ((b == NULL) || (cnt == 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (m->rx_active != 0u) {
        return VSF_ERR_BUSY;
    }
    m->rx_buf = (uint8_t *)b;
    m->rx_cnt = (uint32_t)cnt;
    m->rx_active = 1u;
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_usart_req_tx(vsf_usart_t *p, void *b, uint_fast32_t cnt)
{
    mock_usart_t *m = (mock_usart_t *)p;
    if (((m->inited == 0u) || (m->enabled == 0u)) && (__hal_spec_mock_mutant != HAL_SPEC_MUTANT_USART_REQ_DISABLED)) {
        return VSF_ERR_FAIL;
    }
    if ((b == NULL) || (cnt == 0u)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (m->tx_active != 0u) {
        return VSF_ERR_BUSY;
    }
    m->tx_buf = (const uint8_t *)b;
    m->tx_cnt = (uint32_t)cnt;
    m->tx_active = 1u;
    m->busy = 1u;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_usart_cancel_rx(vsf_usart_t *p)
{
    mock_usart_t *m = (mock_usart_t *)p;
    m->rx_active = 0u;
    m->busy = m->tx_active;
    return VSF_ERR_NONE;
}
static vsf_err_t __m_usart_cancel_tx(vsf_usart_t *p)
{
    mock_usart_t *m = (mock_usart_t *)p;
    m->tx_active = 0u;
    m->busy = m->rx_active;
    return VSF_ERR_NONE;
}
static int_fast32_t __m_usart_get_rx(vsf_usart_t *p) { return (int_fast32_t)((mock_usart_t *)p)->rx_cnt; }
static int_fast32_t __m_usart_get_tx(vsf_usart_t *p) { return (int_fast32_t)((mock_usart_t *)p)->tx_cnt; }
static const vsf_usart_op_t __m_usart_op = {
    __MOCK_OP_CFG(usart), __MOCK_OP_EN(usart), __MOCK_OP_IRQ(usart),
    .capability = __m_usart_cap, .status = __m_usart_st,
    .rxfifo_get_data_count = __m_usart_rx_cnt, .rxfifo_read = __m_usart_rx_rd,
    .txfifo_get_free_count = __m_usart_tx_free, .txfifo_write = __m_usart_tx_wr,
    .request_rx = __m_usart_req_rx, .request_tx = __m_usart_req_tx,
    .cancel_rx = __m_usart_cancel_rx, .cancel_tx = __m_usart_cancel_tx,
    .get_rx_count = __m_usart_get_rx, .get_tx_count = __m_usart_get_tx,
    .ctrl = __m_usart_ctrl,
};

/* WDT */
__MOCK_DEF_INIT_CFG(wdt, )
__MOCK_DEF_FINI_CFG(wdt, m->enabled = 0u;)
__MOCK_DEF_GET_CFG(wdt)
__MOCK_DEF_EN(wdt)
__MOCK_DEF_DIS(wdt, )
__MOCK_DEF_CTRL(wdt, VSF_ERR_NONE)
static vsf_wdt_capability_t __m_wdt_cap(vsf_wdt_t *p)
{
    VSF_UNUSED_PARAM(p);
    return (vsf_wdt_capability_t){
        .support_early_wakeup = 1u, .support_reset_cpu = 1u, .support_disable = 1u, .max_timeout_ms = 1000000u
    };
}
static void __m_wdt_feed(vsf_wdt_t *p) { ((mock_wdt_t *)p)->feed_cnt++; }
static const vsf_wdt_op_t __m_wdt_op = {
    __MOCK_OP_CFG(wdt), __MOCK_OP_EN(wdt), .capability = __m_wdt_cap, .feed = __m_wdt_feed, .ctrl = __m_wdt_ctrl,
};

/*============================ LOCAL VARIABLES ===============================*/

static mock_adc_t __mock_adc0 = { .use_as__vsf_adc_t = { .op = &__m_adc_op } };
static mock_dac_t __mock_dac0 = { .use_as__vsf_dac_t = { .op = &__m_dac_op } };
static mock_dma_t __mock_dma0 = { .use_as__vsf_dma_t = { .op = &__m_dma_op } };
static mock_eth_t __mock_eth0 = { .use_as__vsf_eth_t = { .op = &__m_eth_op } };
static mock_exti_t __mock_exti0 = { .use_as__vsf_exti_t = { .op = &__m_exti_op } };
static mock_flash_t __mock_flash0 = {
    .use_as__vsf_flash_t = { .op = &__m_flash_op },
    .write_sector_size = 512u,
    .erase_sector_size = 4096u,
    .none_sector_aligned_write = 1u,
    .none_sector_aligned_read = 1u,
};
static mock_flash_t __mock_flash_esp32 = {
    .use_as__vsf_flash_t = { .op = &__m_flash_op },
    .write_sector_size = 4u,
    .erase_sector_size = 4096u,
    .none_sector_aligned_write = 1u,
    .none_sector_aligned_read = 1u,
};
static mock_flash_t __mock_flash_at32 = {
    .use_as__vsf_flash_t = { .op = &__m_flash_op },
    .write_sector_size = 256u,
    .erase_sector_size = 4096u,
    .none_sector_aligned_write = 0u,
    .none_sector_aligned_read = 1u,
};
static mock_gpio_t __mock_gpio0 = { .use_as__vsf_gpio_t = { .op = &__m_gpio_op } };
static mock_i2c_t __mock_i2c0 = { .use_as__vsf_i2c_t = { .op = &__m_i2c_op } };
static mock_i2c_t __mock_i2c1 = { .use_as__vsf_i2c_t = { .op = &__m_i2c_op } };
static mock_i2c_t __mock_i2c_link = { .use_as__vsf_i2c_t = { .op = &__m_i2c_op } };
static mock_i2s_t __mock_i2s0 = { .use_as__vsf_i2s_t = { .op = &__m_i2s_op } };
static mock_pm_t __mock_pm0 = { .domain_mask = 1u };
static mock_pwm_t __mock_pwm0 = { .use_as__vsf_pwm_t = { .op = &__m_pwm_op } };
static mock_rng_t __mock_rng0 = { .use_as__vsf_rng_t = { .op = &__m_rng_op } };
static mock_rtc_t __mock_rtc0 = { .use_as__vsf_rtc_t = { .op = &__m_rtc_op } };
static mock_sdio_t __mock_sdio0 = { .use_as__vsf_sdio_t = { .op = &__m_sdio_op } };
static mock_spi_t __mock_spi0 = { .use_as__vsf_spi_t = { .op = &__m_spi_op } };
static mock_spi_t __mock_spi1 = { .use_as__vsf_spi_t = { .op = &__m_spi_op } };
static mock_spi_t __mock_spi_link = { .use_as__vsf_spi_t = { .op = &__m_spi_op } };
static mock_timer_t __mock_timer0 = { .use_as__vsf_timer_t = { .op = &__m_timer_op } };
static mock_usart_t __mock_usart0 = { .use_as__vsf_usart_t = { .op = &__m_usart_op } };
static mock_usart_t __mock_usart1 = { .use_as__vsf_usart_t = { .op = &__m_usart_op } };
static mock_usart_t __mock_usart_link = { .use_as__vsf_usart_t = { .op = &__m_usart_op } };
static mock_wdt_t __mock_wdt0 = { .use_as__vsf_wdt_t = { .op = &__m_wdt_op } };

static const vsf_board_flash_test_region_t __mock_flash_region = {
    .offset = 0u,
    .size = 4096u,
};

static const vsf_test_inst_t __mock_instances[] = {
    { "hal.adc", "adc0", &__mock_adc0 },
    { "hal.dac", "dac0", &__mock_dac0 },
    { "hal.dma", "dma0", &__mock_dma0 },
    { "hal.eth", "eth0", &__mock_eth0 },
    { "hal.exti", "exti0", &__mock_exti0 },
    { "hal.flash", "flash0", &__mock_flash0 },
    { "hal.flash", "flash_esp32", &__mock_flash_esp32 },
    { "hal.flash", "flash_at32", &__mock_flash_at32 },
    { "hal.gpio", "gpio0", &__mock_gpio0 },
    { "hal.i2c", "i2c0", &__mock_i2c0 },
    { "hal.i2c", "i2c1", &__mock_i2c1 },
    { "hal.i2c.link", "i2c_link0", &__mock_i2c_link },
    { "hal.i2s", "i2s0", &__mock_i2s0 },
    { "hal.pm", "pm0", &__mock_pm0 },
    { "hal.pwm", "pwm0", &__mock_pwm0 },
    { "hal.rng", "rng0", &__mock_rng0 },
    { "hal.rtc", "rtc0", &__mock_rtc0 },
    { "hal.sdio", "sdio0", &__mock_sdio0 },
    { "hal.spi", "spi0", &__mock_spi0 },
    { "hal.spi", "spi1", &__mock_spi1 },
    { "hal.spi.link", "spi_link0", &__mock_spi_link },
    { "hal.timer", "timer0", &__mock_timer0 },
    { "hal.usart", "usart0", &__mock_usart0 },
    { "hal.usart", "usart1", &__mock_usart1 },
    { "hal.usart.link", "usart_link0", &__mock_usart_link },
    { "hal.wdt", "wdt0", &__mock_wdt0 },
};

/*============================ IMPLEMENTATION ================================*/

static void __hal_spec_mock_sim_hw_event(const char *periph_name, void *inst_ptr, uint32_t event_type)
{
    if ((periph_name == NULL) || (inst_ptr == NULL) || (event_type == VSF_SPEC_SIM_NONE)) {
        return;
    }
    if (strcmp(periph_name, "adc") == 0) {
        mock_adc_t *m = (mock_adc_t *)inst_ptr;
        if (m->busy && m->inited) {
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_adc_t, VSF_ADC_IRQ_MASK_CPL);
            }
        }
    } else if (strcmp(periph_name, "dac") == 0) {
        mock_dac_t *m = (mock_dac_t *)inst_ptr;
        if (m->busy && m->inited) {
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_dac_t, VSF_DAC_IRQ_MASK_CPL);
            }
        }
    } else if (strcmp(periph_name, "dma") == 0) {
        mock_dma_t *m = (mock_dma_t *)inst_ptr;
        if (m->busy && m->inited) {
            if ((event_type == VSF_SPEC_SIM_CPL) && (m->src != NULL) && (m->dst != NULL)) {
                memcpy(m->dst, m->src, m->count);
            }
            m->busy = 0u;
            if (m->ch_cfg.isr.handler_fn != NULL) {
                m->ch_cfg.isr.handler_fn(m->ch_cfg.isr.target_ptr, &m->use_as__vsf_dma_t, 0u, VSF_DMA_IRQ_MASK_CPL);
            }
        }
    } else if (strcmp(periph_name, "eth") == 0) {
        mock_eth_t *m = (mock_eth_t *)inst_ptr;
        if (m->busy && m->inited) {
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_eth_t, VSF_ETH_IRQ_MASK_TX_COMPLETE);
            }
        }
    } else if (strcmp(periph_name, "exti") == 0) {
        mock_exti_t *m = (mock_exti_t *)inst_ptr;
        uint32_t fired = m->pending & m->irq_mask;
        if (m->inited && (fired != 0u) && (m->ch_cfg.handler_fn != NULL)) {
            m->pending &= ~fired;
            m->ch_cfg.handler_fn(m->ch_cfg.target_ptr, &m->use_as__vsf_exti_t, (vsf_exti_channel_mask_t)fired);
        }
    } else if (strcmp(periph_name, "flash") == 0) {
        mock_flash_t *m = (mock_flash_t *)inst_ptr;
        if (m->busy && m->inited) {
            uint32_t evt = m->pending_evt;
            m->busy = 0u;
            m->pending_evt = 0u;
            if (event_type == VSF_SPEC_SIM_ERR) {
                if (evt == VSF_FLASH_IRQ_ERASE_MASK) {
                    evt = VSF_FLASH_IRQ_ERASE_ERROR_MASK;
                } else if (evt == VSF_FLASH_IRQ_WRITE_MASK) {
                    evt = VSF_FLASH_IRQ_WRITE_ERROR_MASK;
                } else if (evt == VSF_FLASH_IRQ_READ_MASK) {
                    evt = VSF_FLASH_IRQ_READ_ERROR_MASK;
                }
            }
            if (((m->irq_mask & evt) != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_flash_t, (vsf_flash_irq_mask_t)evt);
            }
        }
    } else if (strcmp(periph_name, "i2c") == 0) {
        mock_i2c_t *m = (mock_i2c_t *)inst_ptr;
        if (m->busy && m->inited) {
            if (__hal_spec_mock_mutant == HAL_SPEC_MUTANT_I2C_SPURIOUS_STOP) {
                return;
            }
            if ((event_type != VSF_SPEC_SIM_ERR) && (m->rx_buf != NULL) && (m->rx_len > 0u)) {
                for (uint_fast32_t i = 0u; i < m->rx_len; i++) {
                    m->rx_buf[i] = ((m->tx_buf != NULL) && (m->tx_len > 0u)) ? m->tx_buf[i % m->tx_len] : (uint8_t)i;
                }
            }
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                vsf_i2c_irq_mask_t ev = (event_type == VSF_SPEC_SIM_ERR) ? VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK
                                                                         : VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_i2c_t, ev);
            }
        }
    } else if (strcmp(periph_name, "i2s") == 0) {
        mock_i2s_t *m = (mock_i2s_t *)inst_ptr;
        if (m->busy && m->inited) {
            m->busy = 0u;
            if (m->cfg.isr.handler_fn != NULL) {
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_i2s_t, VSF_I2S_IRQ_MASK_TX_TGL_BUFFER);
            }
        }
    } else if (strcmp(periph_name, "pwm") == 0) {
        mock_pwm_t *m = (mock_pwm_t *)inst_ptr;
        if (m->inited && m->enabled && (m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
            m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_pwm_t, VSF_PWM_IRQ_MASK_WRAP);
        }
    } else if (strcmp(periph_name, "rng") == 0) {
        mock_rng_t *m = (mock_rng_t *)inst_ptr;
        if (m->busy && m->inited) {
            m->busy = 0u;
            if (m->cb != NULL) {
                m->cb(m->param, m->buf, m->num);
            }
        }
    } else if (strcmp(periph_name, "rtc") == 0) {
        mock_rtc_t *m = (mock_rtc_t *)inst_ptr;
        if (m->inited && m->enabled && (m->cfg.isr.handler_fn != NULL)) {
            m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_rtc_t, VSF_RTC_IRQ_MASK_ALARM);
        }
    } else if (strcmp(periph_name, "sdio") == 0) {
        mock_sdio_t *m = (mock_sdio_t *)inst_ptr;
        if (m->busy && m->inited) {
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                uint32_t resp[4] = { 0 };
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_sdio_t, (vsf_sdio_irq_mask_t)m->irq_mask,
                                      SDIO_REQSTS_DONE, resp);
            }
        }
    } else if (strcmp(periph_name, "spi") == 0) {
        mock_spi_t *m = (mock_spi_t *)inst_ptr;
        if (m->busy && m->inited) {
            if ((event_type == VSF_SPEC_SIM_CPL) && (m->tx_buf != NULL) && (m->rx_buf != NULL)) {
                memcpy(m->rx_buf, m->tx_buf, m->len);
            }
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL);
            }
        }
    } else if (strcmp(periph_name, "timer") == 0) {
        mock_timer_t *m = (mock_timer_t *)inst_ptr;
        if (__hal_spec_mock_mutant == HAL_SPEC_MUTANT_TIMER_LIVENESS) {
            return;
        }
        if (m->inited && m->enabled && (m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
            m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_timer_t, VSF_TIMER_IRQ_MASK_OVERFLOW);
        }
    } else if (strcmp(periph_name, "usart") == 0) {
        mock_usart_t *m = (mock_usart_t *)inst_ptr;
        if (m->busy && m->inited) {
            if (m->rx_active && (m->rx_buf != NULL) && (m->tx_buf != NULL)) {
                uint32_t cpy = (m->rx_cnt < m->tx_cnt) ? m->rx_cnt : m->tx_cnt;
                memcpy(m->rx_buf, m->tx_buf, cpy);
            }
            uint8_t was_rx = m->rx_active;
            uint8_t was_tx = m->tx_active;
            m->rx_active = 0u;
            m->tx_active = 0u;
            m->busy = 0u;
            if ((m->irq_mask != 0u) && (m->cfg.isr.handler_fn != NULL)) {
                if (was_tx || !was_rx) {
                    m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_TX_CPL);
                }
                if (was_rx) {
                    m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX_CPL);
                }
            }
        }
    } else if (strcmp(periph_name, "wdt") == 0) {
        mock_wdt_t *m = (mock_wdt_t *)inst_ptr;
        if (m->inited && m->enabled && (m->cfg.isr.handler_fn != NULL)) {
            m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_wdt_t);
        }
    }
}

void hal_spec_mock_set_mutant(const char *mutant_name)
{
    static const struct {
        const char *name;
        hal_spec_mock_mutant_t val;
    } k_mutants[] = {
        { "i2c_mut1_spurious_stop", HAL_SPEC_MUTANT_I2C_SPURIOUS_STOP },
        { "i2c_mut6_enable_uninit", HAL_SPEC_MUTANT_I2C_ENABLE_UNINIT },
        { "i2c_mut9_req_disabled", HAL_SPEC_MUTANT_I2C_REQ_DISABLED },
        { "spi_mut1_req_disabled", HAL_SPEC_MUTANT_SPI_REQ_DISABLED },
        { "usart_mut1_req_disabled", HAL_SPEC_MUTANT_USART_REQ_DISABLED },
        { "flash_mut2_write_without_erase", HAL_SPEC_MUTANT_FLASH_WRITE_NO_ERASE },
        { "timer_liveness_probe", HAL_SPEC_MUTANT_TIMER_LIVENESS },
    };

    __hal_spec_mock_mutant = HAL_SPEC_MUTANT_NONE;
    if (mutant_name == NULL) {
        return;
    }
    for (size_t i = 0u; i < dimof(k_mutants); i++) {
        if (strcmp(mutant_name, k_mutants[i].name) == 0) {
            __hal_spec_mock_mutant = k_mutants[i].val;
            return;
        }
    }
}

void hal_spec_mock_register_all(vsf_test_t *engine, vsf_spec_runner_t *runner, vsf_spec_flash_ctx_t *flash_ctx)
{
    for (size_t i = 0u; i < dimof(__mock_instances); i++) {
        vsf_test_register_inst(engine, &__mock_instances[i]);
    }
    if (flash_ctx != NULL) {
        vsf_spec_flash_set_test_region(flash_ctx, &__mock_flash_region);
    }
    if (runner != NULL) {
        vsf_spec_register_sim_hook(runner, __hal_spec_mock_sim_hw_event);
    }
}

void *hal_spec_mock_flash_get_inst(hal_spec_mock_flash_profile_t profile)
{
    if (profile == HAL_SPEC_MOCK_FLASH_ESP32) {
        return &__mock_flash_esp32;
    }
    if (profile == HAL_SPEC_MOCK_FLASH_AT32) {
        return &__mock_flash_at32;
    }
    return &__mock_flash0;
}

void hal_spec_mock_flash_get_stats(void *flash_inst, hal_spec_mock_flash_stats_t *out)
{
    if ((flash_inst == NULL) || (out == NULL)) {
        return;
    }
    mock_flash_t *m = (mock_flash_t *)flash_inst;
    out->erase_calls = m->erase_calls;
    out->write_one_calls = m->write_one_calls;
    out->write_multi_calls = m->write_multi_calls;
    out->read_one_calls = m->read_one_calls;
    out->read_multi_calls = m->read_multi_calls;
}

void hal_spec_mock_flash_reset(void *flash_inst)
{
    if (flash_inst == NULL) {
        return;
    }
    mock_flash_t *m = (mock_flash_t *)flash_inst;
    __m_flash_fini(&m->use_as__vsf_flash_t);
    __mock_flash_reset_state(m);
}
