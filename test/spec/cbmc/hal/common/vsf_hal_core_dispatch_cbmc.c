/* @cbmc cfg=hal unwind=2 lower_plooc=true extra_args=-std=gnu11 sources=source/hal/driver/common/usart/usart_common.c,source/hal/driver/common/flash/flash_common.c,source/hal/driver/common/dma/dma_common.c,source/hal/driver/common/adc/adc_common.c,source/hal/driver/common/timer/timer_common.c,source/hal/driver/common/pwm/pwm_common.c,source/hal/driver/common/wdt/wdt_common.c */
/* Direct-link CBMC proof for real VSF HAL multi-class forwarding layers:
 *   - hal/driver/common/flash/flash_common.c
 *   - hal/driver/common/dma/dma_common.c
 *   - hal/driver/common/adc/adc_common.c
 *   - hal/driver/common/timer/timer_common.c
 *   - hal/driver/common/pwm/pwm_common.c
 *   - hal/driver/common/wdt/wdt_common.c
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hal/vsf_hal.h"

typedef struct mock_flash_t {
    vsf_flash_t base;
    vsf_flash_size_t last_offset;
    vsf_flash_size_t last_size;
    uint32_t erase_calls;
    uint32_t write_calls;
    uint32_t read_calls;
} mock_flash_t;

typedef struct mock_dma_t {
    vsf_dma_t base;
    uint8_t last_ch;
    uint32_t last_count;
    uint32_t start_calls;
    uint32_t sg_calls;
    uint32_t cancel_calls;
} mock_dma_t;

typedef struct mock_adc_t {
    vsf_adc_t base;
    uint32_t cfg_cnt;
    uint_fast32_t req_cnt;
} mock_adc_t;

typedef struct mock_timer_t {
    vsf_timer_t base;
    uint32_t period;
    uint32_t counter;
    uint8_t last_ch;
} mock_timer_t;

typedef struct mock_pwm_t {
    vsf_pwm_t base;
    uint32_t freq_hz;
    uint8_t last_ch;
    uint32_t last_period;
    uint32_t last_pulse;
    uint32_t set_calls;
} mock_pwm_t;

typedef struct mock_wdt_t {
    vsf_wdt_t base;
    bool support_disable;
    uint32_t disable_calls;
    uint32_t feed_calls;
} mock_wdt_t;

typedef struct mock_core_usart_t {
    vsf_usart_t base;
    uint32_t tx_calls;
    uint32_t rx_calls;
} mock_core_usart_t;

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __nondet_bool(void)
{
    return (__nondet_u8() & 1u) != 0u;
}

/* ---- Flash mock ---- */
static vsf_err_t __mf_init(vsf_flash_t *f, vsf_flash_cfg_t *c)
{
    (void)f;
    (void)c;
    return VSF_ERR_NONE;
}
static void __mf_fini(vsf_flash_t *f)
{
    (void)f;
}
static fsm_rt_t __mf_enable(vsf_flash_t *f)
{
    (void)f;
    return fsm_rt_cpl;
}
static fsm_rt_t __mf_disable(vsf_flash_t *f)
{
    (void)f;
    return fsm_rt_cpl;
}
static vsf_err_t __mf_erase_one(vsf_flash_t *f, vsf_flash_size_t off)
{
    mock_flash_t *m = (mock_flash_t *)f;
    m->last_offset = off;
    m->erase_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __mf_erase_multi(vsf_flash_t *f, vsf_flash_size_t off, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)f;
    m->last_offset = off;
    m->last_size = sz;
    m->erase_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __mf_write_multi(vsf_flash_t *f, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)f;
    (void)buf;
    m->last_offset = off;
    m->last_size = sz;
    m->write_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __mf_read_multi(vsf_flash_t *f, vsf_flash_size_t off, uint8_t *buf, vsf_flash_size_t sz)
{
    mock_flash_t *m = (mock_flash_t *)f;
    (void)buf;
    m->last_offset = off;
    m->last_size = sz;
    m->read_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __mf_get_cfg(vsf_flash_t *f, vsf_flash_cfg_t *c)
{
    (void)f;
    (void)c;
    return VSF_ERR_NONE;
}
static vsf_err_t __mf_ctrl(vsf_flash_t *f, vsf_flash_ctrl_t ctrl, void *p)
{
    (void)f;
    (void)ctrl;
    (void)p;
    return VSF_ERR_NONE;
}
static const vsf_flash_op_t __mf_op = {
    .init = __mf_init,
    .fini = __mf_fini,
    .enable = __mf_enable,
    .disable = __mf_disable,
    .erase_one_sector = __mf_erase_one,
    .erase_multi_sector = __mf_erase_multi,
    .write_multi_sector = __mf_write_multi,
    .read_multi_sector = __mf_read_multi,
    .get_configuration = __mf_get_cfg,
    .ctrl = __mf_ctrl,
};

/* ---- DMA mock ---- */
static vsf_err_t __md_init(vsf_dma_t *d, vsf_dma_cfg_t *c)
{
    (void)d;
    (void)c;
    return VSF_ERR_NONE;
}
static void __md_fini(vsf_dma_t *d)
{
    (void)d;
}
static vsf_err_t __md_acquire(vsf_dma_t *d, vsf_dma_channel_hint_t *h)
{
    (void)d;
    h->channel = 1u;
    return VSF_ERR_NONE;
}
static void __md_release(vsf_dma_t *d, uint8_t ch)
{
    mock_dma_t *m = (mock_dma_t *)d;
    m->last_ch = ch;
}
static vsf_err_t __md_ch_cfg(vsf_dma_t *d, uint8_t ch, vsf_dma_channel_cfg_t *c)
{
    mock_dma_t *m = (mock_dma_t *)d;
    (void)c;
    m->last_ch = ch;
    return VSF_ERR_NONE;
}
static vsf_err_t __md_ch_start(vsf_dma_t *d, uint8_t ch, vsf_dma_addr_t src, vsf_dma_addr_t dst, uint32_t cnt)
{
    mock_dma_t *m = (mock_dma_t *)d;
    (void)src;
    (void)dst;
    m->last_ch = ch;
    m->last_count = cnt;
    m->start_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __md_ch_sg_cfg(vsf_dma_t *d, uint8_t ch, vsf_dma_isr_t isr, vsf_dma_channel_sg_desc_t *desc,
                                uint32_t sg_cnt)
{
    mock_dma_t *m = (mock_dma_t *)d;
    (void)isr;
    (void)desc;
    m->last_ch = ch;
    m->last_count = sg_cnt;
    m->sg_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __md_ch_sg_start(vsf_dma_t *d, uint8_t ch)
{
    mock_dma_t *m = (mock_dma_t *)d;
    m->last_ch = ch;
    m->sg_calls++;
    return VSF_ERR_NONE;
}
static vsf_err_t __md_ch_cancel(vsf_dma_t *d, uint8_t ch)
{
    mock_dma_t *m = (mock_dma_t *)d;
    m->last_ch = ch;
    m->cancel_calls++;
    return VSF_ERR_NONE;
}
static uint32_t __md_ch_cnt(vsf_dma_t *d, uint8_t ch)
{
    mock_dma_t *m = (mock_dma_t *)d;
    (void)ch;
    return m->last_count;
}
static const vsf_dma_op_t __md_op = {
    .init = __md_init,
    .fini = __md_fini,
    .channel_acquire = __md_acquire,
    .channel_release = __md_release,
    .channel_config = __md_ch_cfg,
    .channel_start = __md_ch_start,
    .channel_sg_config_desc = __md_ch_sg_cfg,
    .channel_sg_start = __md_ch_sg_start,
    .channel_cancel = __md_ch_cancel,
    .channel_get_transferred_count = __md_ch_cnt,
};

/* ---- ADC mock ---- */
static vsf_err_t __ma_init(vsf_adc_t *a, vsf_adc_cfg_t *c)
{
    (void)a;
    (void)c;
    return VSF_ERR_NONE;
}
static fsm_rt_t __ma_enable(vsf_adc_t *a)
{
    (void)a;
    return fsm_rt_cpl;
}
static vsf_err_t __ma_ch_cfg(vsf_adc_t *a, vsf_adc_channel_cfg_t *cfgs, uint32_t cnt)
{
    mock_adc_t *m = (mock_adc_t *)a;
    (void)cfgs;
    m->cfg_cnt = cnt;
    return VSF_ERR_NONE;
}
static vsf_err_t __ma_ch_req(vsf_adc_t *a, void *buf, uint_fast32_t cnt)
{
    mock_adc_t *m = (mock_adc_t *)a;
    (void)buf;
    m->req_cnt = cnt;
    return VSF_ERR_NONE;
}
static const vsf_adc_op_t __ma_op = {
    .init = __ma_init,
    .enable = __ma_enable,
    .channel_config = __ma_ch_cfg,
    .channel_request = __ma_ch_req,
};

/* ---- Timer mock ---- */
static vsf_err_t __mt_init(vsf_timer_t *t, vsf_timer_cfg_t *c)
{
    (void)t;
    (void)c;
    return VSF_ERR_NONE;
}
static vsf_err_t __mt_set_period(vsf_timer_t *t, uint32_t p)
{
    mock_timer_t *m = (mock_timer_t *)t;
    m->period = p;
    return VSF_ERR_NONE;
}
static uint32_t __mt_get_cnt(vsf_timer_t *t)
{
    mock_timer_t *m = (mock_timer_t *)t;
    return m->counter;
}
static vsf_err_t __mt_set_cnt(vsf_timer_t *t, uint32_t v, vsf_timer_set_counter_mode_t mode)
{
    mock_timer_t *m = (mock_timer_t *)t;
    (void)mode;
    m->counter = v;
    return VSF_ERR_NONE;
}
static vsf_err_t __mt_ch_start(vsf_timer_t *t, uint8_t ch)
{
    mock_timer_t *m = (mock_timer_t *)t;
    m->last_ch = ch;
    return VSF_ERR_NONE;
}
static const vsf_timer_op_t __mt_op = {
    .init = __mt_init,
    .set_period = __mt_set_period,
    .get_counter = __mt_get_cnt,
    .set_counter = __mt_set_cnt,
    .channel_start = __mt_ch_start,
};

/* ---- PWM mock ---- */
static uint32_t __mp_get_freq(vsf_pwm_t *p)
{
    mock_pwm_t *m = (mock_pwm_t *)p;
    return m->freq_hz;
}
static vsf_err_t __mp_set(vsf_pwm_t *p, uint8_t ch, uint32_t period, uint32_t pulse)
{
    mock_pwm_t *m = (mock_pwm_t *)p;
    m->last_ch = ch;
    m->last_period = period;
    m->last_pulse = pulse;
    m->set_calls++;
    return VSF_ERR_NONE;
}
static const vsf_pwm_op_t __mp_op = {
    .get_freq = __mp_get_freq,
    .set = __mp_set,
};

/* ---- WDT mock ---- */
static fsm_rt_t __mw_enable(vsf_wdt_t *w)
{
    (void)w;
    return fsm_rt_cpl;
}
static fsm_rt_t __mw_disable(vsf_wdt_t *w)
{
    mock_wdt_t *m = (mock_wdt_t *)w;
    m->disable_calls++;
    return fsm_rt_cpl;
}
static vsf_wdt_capability_t __mw_cap(vsf_wdt_t *w)
{
    mock_wdt_t *m = (mock_wdt_t *)w;
    vsf_wdt_capability_t cap = { 0 };
    cap.support_disable = m->support_disable ? 1u : 0u;
    return cap;
}
static void __mw_feed(vsf_wdt_t *w)
{
    mock_wdt_t *m = (mock_wdt_t *)w;
    m->feed_calls++;
}
static const vsf_wdt_op_t __mw_op = {
    .enable = __mw_enable,
    .disable = __mw_disable,
    .capability = __mw_cap,
    .feed = __mw_feed,
};

/* ---- USART mock ---- */
static vsf_err_t __mu_init(vsf_usart_t *u, vsf_usart_cfg_t *c)
{
    (void)u;
    (void)c;
    return VSF_ERR_NONE;
}
static vsf_err_t __mu_req_tx(vsf_usart_t *u, void *buf, uint_fast32_t cnt)
{
    mock_core_usart_t *m = (mock_core_usart_t *)u;
    (void)buf;
    m->tx_calls += cnt;
    return VSF_ERR_NONE;
}
static vsf_err_t __mu_req_rx(vsf_usart_t *u, void *buf, uint_fast32_t cnt)
{
    mock_core_usart_t *m = (mock_core_usart_t *)u;
    (void)buf;
    m->rx_calls += cnt;
    return VSF_ERR_NONE;
}
static const vsf_usart_op_t __mu_op = {
    .init = __mu_init,
    .request_tx = __mu_req_tx,
    .request_rx = __mu_req_rx,
};

int main(void)
{
    /* 1. PWM: freq==0 guard + ns/us/ms tick scaling */
    mock_pwm_t pwm = { .base = { .op = &__mp_op } };
    uint32_t freq = __nondet_bool() ? 0u : 1000000u;
    pwm.freq_hz = freq;
    uint8_t ch = __nondet_u8();
    uint32_t period_us = __nondet_u32();
    uint32_t pulse_us = __nondet_u32();
    __CPROVER_assume(period_us <= 10000u && pulse_us <= period_us);

    vsf_err_t perr = vsf_pwm_set_us(&pwm.base, ch, period_us, pulse_us);
    if (freq == 0u) {
        __CPROVER_assert(perr == VSF_ERR_FAIL, "pwm_set_us fails when freq == 0");
        __CPROVER_assert(pwm.set_calls == 0u, "op->set not called when freq == 0");
        __CPROVER_assert(vsf_pwm_set_ns(&pwm.base, ch, 1000u, 500u) == VSF_ERR_FAIL, "pwm_set_ns fails when freq == 0");
        __CPROVER_assert(vsf_pwm_set_ms(&pwm.base, ch, 10u, 5u) == VSF_ERR_FAIL, "pwm_set_ms fails when freq == 0");
    } else {
        __CPROVER_assert(perr == VSF_ERR_NONE, "pwm_set_us succeeds when freq > 0");
        __CPROVER_assert(pwm.last_ch == ch && pwm.last_period == period_us && pwm.last_pulse == pulse_us,
                         "1MHz pwm_set_us maps 1:1 to ticks");
        __CPROVER_assert(vsf_pwm_set_ms(&pwm.base, ch, 2u, 1u) == VSF_ERR_NONE, "pwm_set_ms succeeds");
        __CPROVER_assert(pwm.last_period == 2000u && pwm.last_pulse == 1000u, "1MHz pwm_set_ms scales by 1000");
        __CPROVER_assert(vsf_pwm_set_ns(&pwm.base, ch, 5000u, 2000u) == VSF_ERR_NONE, "pwm_set_ns succeeds");
        __CPROVER_assert(pwm.last_period == 5u && pwm.last_pulse == 2u, "1MHz pwm_set_ns divides by 1000");
    }

    /* 2. WDT: capability-gated disable */
    mock_wdt_t wdt = {
        .base = { .op = &__mw_op },
        .support_disable = __nondet_bool(),
    };
    __CPROVER_assert(vsf_wdt_enable(&wdt.base) == fsm_rt_cpl, "wdt_enable forwards");
    vsf_wdt_feed(&wdt.base);
    __CPROVER_assert(wdt.feed_calls == 1u, "wdt_feed forwards");
    fsm_rt_t drt = vsf_wdt_disable(&wdt.base);
    if (wdt.support_disable) {
        __CPROVER_assert(drt == fsm_rt_cpl && wdt.disable_calls == 1u, "wdt_disable calls op->disable when supported");
    } else {
        __CPROVER_assert(drt == fsm_rt_err && wdt.disable_calls == 0u,
                         "wdt_disable returns fsm_rt_err without calling op->disable when unsupported");
    }

    /* 3. Flash multi-class forwarding */
    mock_flash_t fl = { .base = { .op = &__mf_op } };
    vsf_flash_cfg_t fcfg = { 0 };
    uint8_t fbuf[4] = { 0 };
    __CPROVER_assert(vsf_flash_init(&fl.base, &fcfg) == VSF_ERR_NONE, "flash_init forwards");
    __CPROVER_assert(vsf_flash_enable(&fl.base) == fsm_rt_cpl, "flash_enable forwards");
    __CPROVER_assert(vsf_flash_erase_one_sector(&fl.base, 0x1000u) == VSF_ERR_NONE, "flash_erase_one forwards");
    __CPROVER_assert(vsf_flash_write_multi_sector(&fl.base, 0x1000u, fbuf, 4u) == VSF_ERR_NONE, "flash_write forwards");
    __CPROVER_assert(vsf_flash_read_multi_sector(&fl.base, 0x1000u, fbuf, 4u) == VSF_ERR_NONE, "flash_read forwards");
    __CPROVER_assert(fl.erase_calls == 1u && fl.write_calls == 1u && fl.read_calls == 1u,
                     "flash ops invoked exact counts");
    vsf_flash_fini(&fl.base);

    /* 4. DMA multi-class forwarding */
    mock_dma_t dma = { .base = { .op = &__md_op } };
    vsf_dma_cfg_t dcfg = { 0 };
    vsf_dma_channel_hint_t hint = { 0 };
    vsf_dma_channel_cfg_t dch_cfg = { 0 };
    vsf_dma_isr_t disr = { 0 };
    __CPROVER_assert(vsf_dma_init(&dma.base, &dcfg) == VSF_ERR_NONE, "dma_init forwards");
    __CPROVER_assert(vsf_dma_channel_acquire(&dma.base, &hint) == VSF_ERR_NONE && hint.channel == 1u,
                     "dma_channel_acquire forwards");
    __CPROVER_assert(vsf_dma_channel_config(&dma.base, hint.channel, &dch_cfg) == VSF_ERR_NONE,
                     "dma_channel_config forwards");
    __CPROVER_assert(vsf_dma_channel_start(&dma.base, hint.channel, 0x2000u, 0x3000u, 16u) == VSF_ERR_NONE,
                     "dma_channel_start forwards");
    __CPROVER_assert(vsf_dma_channel_get_transferred_count(&dma.base, hint.channel) == 16u,
                     "dma transferred count matches");
    __CPROVER_assert(vsf_dma_channel_sg_config_desc(&dma.base, hint.channel, disr, NULL, 2u) == VSF_ERR_NONE,
                     "dma sg_config forwards");
    __CPROVER_assert(vsf_dma_channel_sg_start(&dma.base, hint.channel) == VSF_ERR_NONE, "dma sg_start forwards");
    __CPROVER_assert(vsf_dma_channel_cancel(&dma.base, hint.channel) == VSF_ERR_NONE, "dma cancel forwards");
    vsf_dma_channel_release(&dma.base, hint.channel);
    vsf_dma_fini(&dma.base);

    /* 5. ADC & Timer multi-class forwarding */
    mock_adc_t adc = { .base = { .op = &__ma_op } };
    vsf_adc_cfg_t acfg = { 0 };
    vsf_adc_channel_cfg_t ach = { 0 };
    uint16_t abuf[2] = { 0 };
    __CPROVER_assert(vsf_adc_init(&adc.base, &acfg) == VSF_ERR_NONE, "adc_init forwards");
    __CPROVER_assert(vsf_adc_enable(&adc.base) == fsm_rt_cpl, "adc_enable forwards");
    __CPROVER_assert(vsf_adc_channel_config(&adc.base, &ach, 1u) == VSF_ERR_NONE && adc.cfg_cnt == 1u,
                     "adc_channel_config forwards");
    __CPROVER_assert(vsf_adc_channel_request(&adc.base, abuf, 2u) == VSF_ERR_NONE && adc.req_cnt == 2u,
                     "adc_channel_request forwards");

    mock_timer_t tim = { .base = { .op = &__mt_op } };
    vsf_timer_cfg_t tcfg = { 0 };
    __CPROVER_assert(vsf_timer_init(&tim.base, &tcfg) == VSF_ERR_NONE, "timer_init forwards");
    __CPROVER_assert(vsf_timer_set_period(&tim.base, 1000u) == VSF_ERR_NONE && tim.period == 1000u,
                     "timer_set_period forwards");
    __CPROVER_assert(vsf_timer_set_counter(&tim.base, 42u, (vsf_timer_set_counter_mode_t)0) == VSF_ERR_NONE,
                     "timer_set_counter forwards");
    __CPROVER_assert(vsf_timer_get_counter(&tim.base) == 42u, "timer_get_counter returns 42");
    __CPROVER_assert(vsf_timer_channel_start(&tim.base, 3u) == VSF_ERR_NONE && tim.last_ch == 3u,
                     "timer_channel_start forwards");

    /* 6. USART multi-class forwarding */
    mock_core_usart_t usart = { .base = { .op = &__mu_op } };
    vsf_usart_cfg_t ucfg = { 0 };
    uint8_t ubuf[2] = { 0 };
    __CPROVER_assert(vsf_usart_init(&usart.base, &ucfg) == VSF_ERR_NONE, "usart_init forwards");
    __CPROVER_assert(vsf_usart_request_tx(&usart.base, ubuf, 2u) == VSF_ERR_NONE && usart.tx_calls == 2u,
                     "usart_request_tx forwards");
    __CPROVER_assert(vsf_usart_request_rx(&usart.base, ubuf, 2u) == VSF_ERR_NONE && usart.rx_calls == 2u,
                     "usart_request_rx forwards");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(freq == 0u);
    __CPROVER_cover(freq != 0u && period_us == 0u);
    __CPROVER_cover(freq != 0u && period_us > 0u && pulse_us > 0u);
    __CPROVER_cover(wdt.support_disable);
    __CPROVER_cover(!wdt.support_disable);
    __CPROVER_cover(ch == 3u);
#endif
    return 0;
}
