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

#include "vsf_test_adc_oneshot.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define CHECK_TRUE(_cond)                                                      \
    do {                                                                       \
        if (!(_cond)) {                                                        \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #_cond);   \
            return 1;                                                          \
        }                                                                      \
    } while (0)

/*============================ TYPES =========================================*/

typedef struct async_mock_adc_t {
    vsf_adc_t use_as__vsf_adc_t;
    vsf_adc_cfg_t cfg;
    uint32_t irq_mask;
    bool inited;
    bool enabled;
    bool busy;
    bool never_complete;
    uint32_t delay_ticks;
    uint32_t spurious_irq_tick;
    uint32_t pending_ticks;
    uint16_t *pending_buf;
    uint16_t sample_values[4];
    uint32_t sample_idx;
    uint32_t init_count;
    uint32_t fini_count;
    uint32_t irq_enable_count;
    uint32_t irq_disable_count;
    uint32_t request_once_count;
    uint32_t isr_fired_count;
    uint32_t spurious_fired_count;
    uint64_t sim_time_us;
    uint64_t us_per_ms_step;
} async_mock_adc_t;

/*============================ MOCK ADC DRIVER ===============================*/

static vsf_err_t __mock_adc_init(vsf_adc_t *adc_ptr, vsf_adc_cfg_t *cfg_ptr)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    m->cfg = *cfg_ptr;
    m->inited = true;
    m->enabled = false;
    m->busy = false;
    m->irq_mask = 0u;
    m->pending_buf = NULL;
    m->pending_ticks = 0u;
    m->init_count++;
    return VSF_ERR_NONE;
}

static void __mock_adc_fini(vsf_adc_t *adc_ptr)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    m->inited = false;
    m->enabled = false;
    m->busy = false;
    m->pending_buf = NULL;
    m->fini_count++;
}

static fsm_rt_t __mock_adc_enable(vsf_adc_t *adc_ptr)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    if (!m->inited) {
        return fsm_rt_err;
    }
    m->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t __mock_adc_disable(vsf_adc_t *adc_ptr)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    m->enabled = false;
    m->busy = false;
    m->pending_buf = NULL;
    return fsm_rt_cpl;
}

static void __mock_adc_irq_enable(vsf_adc_t *adc_ptr, vsf_adc_irq_mask_t irq_mask)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    m->irq_mask |= (uint32_t)irq_mask;
    m->irq_enable_count++;
}

static void __mock_adc_irq_disable(vsf_adc_t *adc_ptr, vsf_adc_irq_mask_t irq_mask)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    m->irq_mask &= ~(uint32_t)irq_mask;
    m->irq_disable_count++;
}

static vsf_adc_status_t __mock_adc_status(vsf_adc_t *adc_ptr)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    vsf_adc_status_t st = { .is_busy = m->busy ? 1u : 0u };
    return st;
}

static vsf_adc_capability_t __mock_adc_capability(vsf_adc_t *adc_ptr)
{
    VSF_UNUSED_PARAM(adc_ptr);
    vsf_adc_capability_t cap = {
        .irq_mask = VSF_ADC_IRQ_MASK_CPL,
        .max_data_bits = 12u,
        .channel_count = 5u,
    };
    return cap;
}

static vsf_err_t __mock_adc_channel_request_once(vsf_adc_t *adc_ptr,
                                                 vsf_adc_channel_cfg_t *channel_cfg_ptr,
                                                 void *buffer_ptr)
{
    async_mock_adc_t *m = (async_mock_adc_t *)adc_ptr;
    VSF_UNUSED_PARAM(channel_cfg_ptr);
    if (!m->enabled || m->busy || (buffer_ptr == NULL)) {
        return VSF_ERR_FAIL;
    }

    /* Leave out-of-range sentinel in buffer until async completion fires. */
    *(uint16_t *)buffer_ptr = 0xFFFFu;
    m->pending_buf = (uint16_t *)buffer_ptr;
    m->pending_ticks = m->delay_ticks;
    m->busy = true;
    m->request_once_count++;
    return VSF_ERR_NONE;
}

static const vsf_adc_op_t __mock_adc_op = {
    .init = __mock_adc_init,
    .fini = __mock_adc_fini,
    .enable = __mock_adc_enable,
    .disable = __mock_adc_disable,
    .irq_enable = __mock_adc_irq_enable,
    .irq_disable = __mock_adc_irq_disable,
    .status = __mock_adc_status,
    .capability = __mock_adc_capability,
    .channel_request_once = __mock_adc_channel_request_once,
};

/*============================ SIMULATED PORT ================================*/

static int __port_write(void *target, const void *buf, uint32_t len)
{
    VSF_UNUSED_PARAM(target);
    VSF_UNUSED_PARAM(buf);
    return (int)len;
}

static uint64_t __port_uptime_us(void *target)
{
    async_mock_adc_t *m = (async_mock_adc_t *)target;
    return m->sim_time_us;
}

static void __port_delay_ms(void *target, uint32_t ms)
{
    async_mock_adc_t *m = (async_mock_adc_t *)target;
    m->sim_time_us += (uint64_t)ms * m->us_per_ms_step;

    if (!m->busy || m->never_complete) {
        return;
    }

    if ((m->spurious_irq_tick > 0u) && (m->pending_ticks == m->spurious_irq_tick)) {
        m->spurious_fired_count++;
        if (((m->irq_mask & VSF_ADC_IRQ_MASK_CPL) != 0u) && (m->cfg.isr.handler_fn != NULL)) {
            m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_adc_t, (vsf_adc_irq_mask_t)0);
        }
    }

    if (m->pending_ticks > 0u) {
        m->pending_ticks--;
    }
    if (m->pending_ticks == 0u) {
        if (m->pending_buf != NULL) {
            uint32_t idx = m->sample_idx % 4u;
            *m->pending_buf = m->sample_values[idx];
            m->sample_idx++;
            m->pending_buf = NULL;
        }
        m->busy = false;
        if (((m->irq_mask & VSF_ADC_IRQ_MASK_CPL) != 0u) && (m->cfg.isr.handler_fn != NULL)) {
            m->isr_fired_count++;
            m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, &m->use_as__vsf_adc_t, VSF_ADC_IRQ_MASK_CPL);
        }
    }
}

static void __init_mock_adc(async_mock_adc_t *m, uint32_t delay_ticks, bool never_complete,
                            uint32_t spurious_irq_tick, uint64_t us_per_ms_step)
{
    memset(m, 0, sizeof(*m));
    m->use_as__vsf_adc_t.op = &__mock_adc_op;
    m->delay_ticks = delay_ticks;
    m->never_complete = never_complete;
    m->spurious_irq_tick = spurious_irq_tick;
    m->us_per_ms_step = us_per_ms_step;
    m->sample_values[0] = 0x05A5u;
    m->sample_values[1] = 0x0A5Au;
    m->sample_values[2] = 0x0333u;
    m->sample_values[3] = 0x0CCCu;
}

static vsf_test_result_t __run_oneshot_suite(async_mock_adc_t *m)
{
    vsf_test_port_t port = {
        .target = m,
        .write = __port_write,
        .uptime_us = __port_uptime_us,
        .delay_ms = __port_delay_ms,
    };
    vsf_test_inst_t inst = {
        .cap_tag = "hal.adc",
        .name = "mock_adc0",
        .handle = &m->use_as__vsf_adc_t,
    };
    vsf_test_t engine;
    vsf_test_init(&engine, &port);
    vsf_test_register_inst(&engine, &inst);
    return vsf_test_run_suite_case(&engine, &vsf_test_adc_oneshot, 0u, &inst, NULL);
}

/*============================ TEST CASES ====================================*/

static int test_async_oneshot_completes_via_isr(void)
{
    async_mock_adc_t adc;
    __init_mock_adc(&adc, 3u, false, 0u, 1000ULL);

    vsf_test_result_t res = __run_oneshot_suite(&adc);
    CHECK_TRUE(res == VSF_TEST_RESULT_PASS);
    CHECK_TRUE(adc.cfg.isr.handler_fn != NULL);
    CHECK_TRUE(adc.init_count == 2u);
    CHECK_TRUE(adc.fini_count == 2u);
    CHECK_TRUE(adc.irq_enable_count == 2u);
    CHECK_TRUE(adc.irq_disable_count == 2u);
    CHECK_TRUE(adc.request_once_count == 2u);
    CHECK_TRUE(adc.isr_fired_count == 2u);
    return 0;
}

static int test_async_oneshot_ignores_non_cpl_irq(void)
{
    async_mock_adc_t adc;
    __init_mock_adc(&adc, 3u, false, 2u, 1000ULL);

    vsf_test_result_t res = __run_oneshot_suite(&adc);
    CHECK_TRUE(res == VSF_TEST_RESULT_PASS);
    CHECK_TRUE(adc.spurious_fired_count == 2u);
    CHECK_TRUE(adc.isr_fired_count == 2u);
    return 0;
}

static int test_async_oneshot_timeout_fails(void)
{
    async_mock_adc_t adc;
    __init_mock_adc(&adc, 3u, true, 0u, 100000ULL);

    vsf_test_result_t res = __run_oneshot_suite(&adc);
    CHECK_TRUE(res == VSF_TEST_RESULT_FAIL);
    CHECK_TRUE(adc.request_once_count == 1u);
    CHECK_TRUE(adc.isr_fired_count == 0u);
    return 0;
}

int main(void)
{
    if (test_async_oneshot_completes_via_isr() != 0) {
        return 1;
    }
    if (test_async_oneshot_ignores_non_cpl_irq() != 0) {
        return 1;
    }
    if (test_async_oneshot_timeout_fails() != 0) {
        return 1;
    }
    printf("hal_adc_oneshot_async: PASS (3/3)\n");
    return 0;
}
