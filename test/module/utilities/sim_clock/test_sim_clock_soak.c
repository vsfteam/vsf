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

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_MEM_STREAM_CLASS_IMPLEMENT
#define __VSF_USART_STREAM_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "hal/vsf_hal.h"
#include "hal/utilities/stream/usart/vsf_usart_stream.h"
#include "service/simple_stream/vsf_simple_stream.h"
#include "test_sim_clock_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

typedef struct sim_mock_usart_t {
    vsf_usart_t      use_as__vsf_usart_t;
    vsf_usart_cfg_t  cfg;
    vsf_usart_irq_mask_t irq_mask;
    uint8_t          rx_fifo[4096];
    uint16_t         rx_head;
    uint16_t         rx_tail;
    uint16_t         rx_cnt;
    uint8_t          wire_fifo[4096];
    uint16_t         wire_head;
    uint16_t         wire_tail;
    uint16_t         wire_cnt;
    uint64_t         tx_bytes;
    uint64_t         rx_overruns;
    bool             enabled;
} sim_mock_usart_t;

static vsf_err_t __mock_usart_init(vsf_usart_t *u, vsf_usart_cfg_t *cfg)
{
    sim_mock_usart_t *mu = (sim_mock_usart_t *)u;
    mu->cfg = *cfg;
    mu->rx_head = 0u;
    mu->rx_tail = 0u;
    mu->rx_cnt = 0u;
    mu->wire_head = 0u;
    mu->wire_tail = 0u;
    mu->wire_cnt = 0u;
    mu->tx_bytes = 0u;
    mu->rx_overruns = 0u;
    mu->enabled = false;
    return VSF_ERR_NONE;
}

static void __mock_usart_fini(vsf_usart_t *u) { ((sim_mock_usart_t *)u)->enabled = false; }
static vsf_err_t __mock_usart_get_cfg(vsf_usart_t *u, vsf_usart_cfg_t *c) { *c = ((sim_mock_usart_t *)u)->cfg; return VSF_ERR_NONE; }
static fsm_rt_t __mock_usart_enable(vsf_usart_t *u) { ((sim_mock_usart_t *)u)->enabled = true; return fsm_rt_cpl; }
static fsm_rt_t __mock_usart_disable(vsf_usart_t *u) { ((sim_mock_usart_t *)u)->enabled = false; return fsm_rt_cpl; }
static vsf_usart_capability_t __mock_usart_cap(vsf_usart_t *u) { (void)u; return (vsf_usart_capability_t){ 0 }; }
static void __mock_usart_irq_en(vsf_usart_t *u, vsf_usart_irq_mask_t m) { ((sim_mock_usart_t *)u)->irq_mask |= m; }
static void __mock_usart_irq_dis(vsf_usart_t *u, vsf_usart_irq_mask_t m) { ((sim_mock_usart_t *)u)->irq_mask &= ~m; }
static vsf_usart_irq_mask_t __mock_usart_irq_clr(vsf_usart_t *u, vsf_usart_irq_mask_t m) { (void)u; return m; }
static vsf_usart_status_t __mock_usart_status(vsf_usart_t *u) { (void)u; return (vsf_usart_status_t){ 0 }; }
static uint_fast32_t __mock_usart_rx_cnt(vsf_usart_t *u) { return ((sim_mock_usart_t *)u)->rx_cnt; }
static uint_fast32_t __mock_usart_tx_free(vsf_usart_t *u) { (void)u; return 64u; }
static uint_fast32_t __mock_usart_tx_write(vsf_usart_t *u, void *b, uint_fast32_t c) { (void)u; (void)b; return c; }
static vsf_err_t __mock_usart_req_rx(vsf_usart_t *u, void *b, uint_fast32_t c) { (void)u; (void)b; (void)c; return VSF_ERR_NONE; }
static vsf_err_t __mock_usart_cancel_rx(vsf_usart_t *u) { (void)u; return VSF_ERR_NONE; }
static vsf_err_t __mock_usart_cancel_tx(vsf_usart_t *u) { (void)u; return VSF_ERR_NONE; }
static int_fast32_t __mock_usart_get_rx(vsf_usart_t *u) { (void)u; return 0; }
static int_fast32_t __mock_usart_get_tx(vsf_usart_t *u) { (void)u; return 0; }
static vsf_err_t __mock_usart_ctrl(vsf_usart_t *u, vsf_usart_ctrl_t ctrl, void *p) { (void)u; (void)ctrl; (void)p; return VSF_ERR_NONE; }

static uint_fast32_t __mock_usart_rx_read(vsf_usart_t *u, void *buf, uint_fast32_t count)
{
    sim_mock_usart_t *mu = (sim_mock_usart_t *)u;
    uint8_t *dst = (uint8_t *)buf;
    uint_fast32_t n = (count < mu->rx_cnt) ? count : mu->rx_cnt;
    for (uint_fast32_t i = 0u; i < n; i++) {
        dst[i] = mu->rx_fifo[mu->rx_head];
        mu->rx_head = (uint16_t)((mu->rx_head + 1u) & 0xFFFu);
    }
    mu->rx_cnt = (uint16_t)(mu->rx_cnt - n);
    return n;
}

static vsf_err_t __mock_usart_req_tx(vsf_usart_t *u, void *buf, uint_fast32_t count)
{
    sim_mock_usart_t *mu = (sim_mock_usart_t *)u;
    const uint8_t *src = (const uint8_t *)buf;
    for (uint_fast32_t i = 0u; i < count; i++) {
        if (mu->wire_cnt < sizeof(mu->wire_fifo)) {
            mu->wire_fifo[mu->wire_tail] = src[i];
            mu->wire_tail = (uint16_t)((mu->wire_tail + 1u) & 0xFFFu);
            mu->wire_cnt++;
        } else {
            mu->rx_overruns++;
        }
    }
    mu->tx_bytes += count;
    return VSF_ERR_NONE;
}

static const vsf_usart_op_t __g_mock_usart_op = {
    .init                  = __mock_usart_init,
    .fini                  = __mock_usart_fini,
    .get_configuration     = __mock_usart_get_cfg,
    .enable                = __mock_usart_enable,
    .disable               = __mock_usart_disable,
    .capability            = __mock_usart_cap,
    .irq_enable            = __mock_usart_irq_en,
    .irq_disable           = __mock_usart_irq_dis,
    .irq_clear             = __mock_usart_irq_clr,
    .status                = __mock_usart_status,
    .rxfifo_get_data_count = __mock_usart_rx_cnt,
    .rxfifo_read           = __mock_usart_rx_read,
    .txfifo_get_free_count = __mock_usart_tx_free,
    .txfifo_write          = __mock_usart_tx_write,
    .request_rx            = __mock_usart_req_rx,
    .request_tx            = __mock_usart_req_tx,
    .cancel_rx             = __mock_usart_cancel_rx,
    .cancel_tx             = __mock_usart_cancel_tx,
    .get_rx_count          = __mock_usart_get_rx,
    .get_tx_count          = __mock_usart_get_tx,
    .ctrl                  = __mock_usart_ctrl,
};

typedef struct sim_drift_metrics_t {
    uint32_t audio_min_wm;
    uint32_t audio_max_wm;
    uint32_t audio_final_wm;
    uint32_t uart_min_wm;
    uint32_t uart_max_wm;
    uint64_t overruns;
    uint64_t underruns;
    uint64_t uart_bytes_ok;
} sim_drift_metrics_t;

static void __run_audio_ppm_sim(uint64_t duration_ms, uint64_t step_ms,
                                sim_drift_metrics_t *out)
{
    sim_skew_clock_t prod_clk;
    sim_skew_clock_t cons_clk;
    sim_skew_clock_init(&prod_clk, 1000000ULL, 48000ULL, 500);
    sim_skew_clock_init(&cons_clk, 1000000ULL, 48000ULL, -500);

    int32_t fifo_fill = 128;
    const int32_t cap = 256;
    out->audio_min_wm = (uint32_t)fifo_fill;
    out->audio_max_wm = (uint32_t)fifo_fill;

    uint64_t steps = duration_ms / step_ms;
    uint64_t ref_dt = step_ms * 1000ULL;
    for (uint64_t s = 0u; s < steps; s++) {
        uint64_t produced = sim_skew_clock_advance(&prod_clk, ref_dt);
        int32_t err = fifo_fill - 128;
        int32_t trim_ppm = err * 80;
        if (trim_ppm > 3000) {
            trim_ppm = 3000;
        } else if (trim_ppm < -3000) {
            trim_ppm = -3000;
        }
        sim_skew_clock_set_ppm(&cons_clk, -500 + trim_ppm);
        uint64_t consumed = sim_skew_clock_advance(&cons_clk, ref_dt);

        fifo_fill += (int32_t)produced - (int32_t)consumed;
        if (fifo_fill > cap) {
            out->overruns++;
            fifo_fill = cap;
        } else if (fifo_fill < 0) {
            out->underruns++;
            fifo_fill = 0;
        }
        if ((uint32_t)fifo_fill < out->audio_min_wm) {
            out->audio_min_wm = (uint32_t)fifo_fill;
        }
        if ((uint32_t)fifo_fill > out->audio_max_wm) {
            out->audio_max_wm = (uint32_t)fifo_fill;
        }
    }
    out->audio_final_wm = (uint32_t)fifo_fill;
}

describe_mem_stream(__g_uart_tx_stream, 2048)
describe_mem_stream(__g_uart_rx_stream, 2048)

static void __run_uart_ppm_sim(uint64_t duration_ms, uint64_t step_ms, uint32_t seed,
                               sim_drift_metrics_t *out)
{
    sim_mock_usart_t mock_usart;
    memset(&mock_usart, 0, sizeof(mock_usart));
    mock_usart.use_as__vsf_usart_t.op = &__g_mock_usart_op;

    __g_uart_tx_stream.align = 1u;
    __g_uart_rx_stream.align = 1u;
    VSF_STREAM_INIT(&__g_uart_tx_stream);
    VSF_STREAM_INIT(&__g_uart_rx_stream);

    vsf_usart_stream_t ustream = {
        .usart     = &mock_usart.use_as__vsf_usart_t,
        .stream_rx = &__g_uart_rx_stream.use_as__vsf_stream_t,
        .stream_tx = &__g_uart_tx_stream.use_as__vsf_stream_t,
    };
    vsf_usart_cfg_t ucfg = {
        .mode     = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY,
        .baudrate = 115200u,
    };
    vsf_usart_stream_init(&ustream, &ucfg);
    VSF_STREAM_CONNECT_TX(&__g_uart_tx_stream);
    VSF_STREAM_CONNECT_RX(&__g_uart_rx_stream);

    sim_skew_clock_t tx_clk;
    sim_skew_clock_t rx_clk;
    sim_skew_clock_init(&tx_clk, 1000000ULL, 11520ULL, 500);
    sim_skew_clock_init(&rx_clk, 1000000ULL, 11520ULL, -500);

    out->uart_min_wm = 2048u;
    out->uart_max_wm = 0u;
    uint32_t prng = seed ? seed : 0x5EED2026u;
    uint8_t tx_seq = 1u;
    uint8_t rx_seq = 1u;
    bool rts_paused = false;

    uint64_t steps = duration_ms / step_ms;
    uint64_t ref_dt = step_ms * 1000ULL;
    for (uint64_t s = 0u; s < steps; s++) {
        uint64_t n_tx = sim_skew_clock_advance(&tx_clk, ref_dt);
        uint8_t tmp[2048];
        if (!rts_paused && (n_tx > 0u)) {
            uint_fast32_t tx_free = VSF_STREAM_GET_FREE_SIZE(&__g_uart_tx_stream);
            uint32_t wr_n = (uint32_t)((n_tx < tx_free) ? n_tx : tx_free);
            if (wr_n > sizeof(tmp)) {
                wr_n = sizeof(tmp);
            }
            for (uint32_t i = 0u; i < wr_n; i++) {
                tmp[i] = tx_seq++;
            }
            if (wr_n > 0u) {
                VSF_STREAM_WRITE(&__g_uart_tx_stream, tmp, wr_n);
            }
        }

        while (mock_usart.wire_cnt > 0u) {
            uint16_t len = mock_usart.wire_cnt;
            uint16_t c1 = (uint16_t)(sizeof(mock_usart.wire_fifo) - mock_usart.wire_head);
            if (c1 > len) {
                c1 = len;
            }
            for (uint16_t pass = 0u; pass < 2u; pass++) {
                uint16_t chunk = (pass == 0u) ? c1 : (uint16_t)(len - c1);
                if (chunk == 0u) {
                    continue;
                }
                uint16_t tail_space = (uint16_t)(sizeof(mock_usart.rx_fifo) - mock_usart.rx_tail);
                uint16_t first = (chunk <= tail_space) ? chunk : tail_space;
                if (mock_usart.rx_cnt + chunk > sizeof(mock_usart.rx_fifo)) {
                    out->overruns++;
                    break;
                }
                memcpy(&mock_usart.rx_fifo[mock_usart.rx_tail], &mock_usart.wire_fifo[mock_usart.wire_head], first);
                if (chunk > first) {
                    memcpy(&mock_usart.rx_fifo[0], &mock_usart.wire_fifo[mock_usart.wire_head + first], chunk - first);
                }
                mock_usart.rx_tail = (uint16_t)((mock_usart.rx_tail + chunk) & 0xFFFu);
                mock_usart.rx_cnt = (uint16_t)(mock_usart.rx_cnt + chunk);
                mock_usart.wire_head = (uint16_t)((mock_usart.wire_head + chunk) & 0xFFFu);
                mock_usart.wire_cnt = (uint16_t)(mock_usart.wire_cnt - chunk);
            }
            mock_usart.cfg.isr.handler_fn(mock_usart.cfg.isr.target_ptr,
                                          &mock_usart.use_as__vsf_usart_t,
                                          VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX_CPL);
        }

        uint32_t wm = (uint32_t)VSF_STREAM_GET_DATA_SIZE(&__g_uart_rx_stream);
        if (wm < out->uart_min_wm) {
            out->uart_min_wm = wm;
        }
        if (wm > out->uart_max_wm) {
            out->uart_max_wm = wm;
        }
        if (wm >= 1536u) {
            rts_paused = true;
        } else if (wm <= 512u) {
            rts_paused = false;
        }

        uint64_t n_rx = sim_skew_clock_advance(&rx_clk, ref_dt);
        prng ^= prng << 13;
        prng ^= prng >> 17;
        prng ^= prng << 5;
        uint32_t drain_budget = (uint32_t)(n_rx + ((prng & 3u) == 0u ? 16u : 0u));
        if (drain_budget > sizeof(tmp)) {
            drain_budget = sizeof(tmp);
        }
        uint_fast32_t got = VSF_STREAM_READ(&__g_uart_rx_stream, tmp, drain_budget);
        for (uint_fast32_t i = 0u; i < got; i++) {
            if (tmp[i] != rx_seq++) {
                out->overruns++;
            } else {
                out->uart_bytes_ok++;
            }
        }
    }
    out->overruns += mock_usart.rx_overruns;
}

typedef struct soak_teda_ctx_t {
    vsf_teda_t teda;
    uint64_t   expected_due;
    uint64_t   max_err;
    uint32_t   fired;
} soak_teda_ctx_t;

static sim_clock_t *__g_soak_clk = NULL;

static void __soak_teda_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    soak_teda_ctx_t *p = (soak_teda_ctx_t *)eda;
    if (evt == VSF_EVT_TIMER) {
        uint64_t now = sim_clock_now(__g_soak_clk);
        uint64_t err = (now >= p->expected_due) ? (now - p->expected_due) : (p->expected_due - now);
        if (err > p->max_err) {
            p->max_err = err;
        }
        p->fired++;
    }
}

static uint64_t __soak_timq_20_wraps(vsf_test_ctx_t *ctx, uint32_t seed)
{
    sim_clock_t clk;
    sim_clock_init(&clk, 1000000ULL, 0u);
    __g_soak_clk = &clk;
    sim_clock_kernel_boot(&clk);

    uint64_t max_err = 0u;
    for (uint64_t k = 1u; k <= 20u; k++) {
        uint64_t wrap_base = (k << 32) - 16ULL;
        clk.now_tick = wrap_base;
        soak_teda_ctx_t probes[4];
        memset(probes, 0, sizeof(probes));
        uint64_t d_off[4] = { 24u, 8u, 16u, 16u };
        for (uint32_t i = 0u; i < 4u; i++) {
            uint64_t due = wrap_base + d_off[(i + (seed & 3u)) & 3u];
            probes[i].expected_due = due;
            vsf_eda_cfg_t cfg = {
                .fn.evthandler = __soak_teda_handler,
                .priority      = vsf_prio_0,
            };
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_teda_start(&probes[i].teda, &cfg), VSF_ERR_NONE);
        }
        sim_clock_kernel_pump();
        for (uint32_t i = 0u; i < 4u; i++) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_teda_set_due_ex(&probes[i].teda, probes[i].expected_due), VSF_ERR_NONE);
        }
        __vsf_teda_cancel_timer(&probes[3].teda);
        for (uint64_t step = 0u; step <= 32u; step++) {
            clk.now_tick = wrap_base + step;
            sim_clock_kernel_tick();
        }
        for (uint32_t i = 0u; i < 3u; i++) {
            VSF_TEST_ASSERT_EQ_CTX(ctx, probes[i].fired, 1u);
            if (probes[i].max_err > max_err) {
                max_err = probes[i].max_err;
            }
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, probes[3].fired, 0u);
    }
    return max_err;
}

void sim_clock_run_case_dual_drift(vsf_test_ctx_t *ctx, uint32_t seed)
{
    double t0 = sim_clock_wall_ms();
    sim_drift_metrics_t metrics;
    memset(&metrics, 0, sizeof(metrics));

    __run_audio_ppm_sim(60000ULL, 5u, &metrics);
    __run_uart_ppm_sim(60000ULL, 10u, seed, &metrics);
    double elapsed_ms = sim_clock_wall_ms() - t0;

    printf("[sim_clock.dual_drift] seed=0x%08X wall_ms=%.2f audio_wm=[%u,%u]->%u "
           "uart_wm=[%u,%u] bytes=%" PRIu64 " overruns=%" PRIu64 " underruns=%" PRIu64 "\n",
           seed, elapsed_ms, metrics.audio_min_wm, metrics.audio_max_wm, metrics.audio_final_wm,
           metrics.uart_min_wm, metrics.uart_max_wm, metrics.uart_bytes_ok,
           metrics.overruns, metrics.underruns);

    if ((metrics.overruns != 0u) || (metrics.underruns != 0u) || (metrics.uart_bytes_ok <= 500000ULL)) {
        sim_wave_edge_t w_edges[8];
        sim_wave_t w;
        sim_wave_init(&w, w_edges, 8u, false);
        sim_wave_define_signal(&w, 0u, "uart_stall", 0u);
        sim_wave_record(&w, 0u, 0u, 1u);
        sim_wave_record(&w, 60000000ULL, 0u, 0u);
        sim_wave_dump_vcd(&w, "sim_clock_drift_fail.vcd", 1000u);
        printf("FAIL dual_drift seed=0x%08X vcd=sim_clock_drift_fail.vcd\n", seed);
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, metrics.overruns, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, metrics.underruns, 0u);
    VSF_TEST_ASSERT_CTX(ctx, (metrics.audio_min_wm >= 64u) && (metrics.audio_max_wm <= 192u));
    VSF_TEST_ASSERT_CTX(ctx, (metrics.audio_final_wm >= 110u) && (metrics.audio_final_wm <= 156u));
    VSF_TEST_ASSERT_CTX(ctx, metrics.uart_bytes_ok > 500000ULL);
    VSF_TEST_ASSERT_CTX(ctx, metrics.uart_max_wm <= 2048u);
    VSF_TEST_ASSERT_CTX(ctx, elapsed_ms < 100.0);
}

static void __run_uart_24h_watermark(sim_drift_metrics_t *drift)
{
    sim_skew_clock_t uart_tx_24h, uart_rx_24h;
    sim_skew_clock_init(&uart_tx_24h, 1000000ULL, 11520ULL, 500);
    sim_skew_clock_init(&uart_rx_24h, 1000000ULL, 11520ULL, -500);
    int32_t u_fill = 0;
    bool u_paused = false;
    drift->uart_min_wm = 2048u;
    drift->uart_max_wm = 0u;
    for (uint32_t s = 0u; s < 864000u; s++) {
        uint64_t tx_n = sim_skew_clock_advance(&uart_tx_24h, 100000ULL);
        uint64_t rx_n = sim_skew_clock_advance(&uart_rx_24h, 100000ULL);
        if (!u_paused) {
            u_fill += (int32_t)tx_n;
        }
        u_fill -= (int32_t)rx_n;
        if (u_fill < 0) {
            u_fill = 0;
        }
        if (u_fill > 2048) {
            drift->overruns++;
            u_fill = 2048;
        }
        if ((uint32_t)u_fill < drift->uart_min_wm) {
            drift->uart_min_wm = (uint32_t)u_fill;
        }
        if ((uint32_t)u_fill > drift->uart_max_wm) {
            drift->uart_max_wm = (uint32_t)u_fill;
        }
        if (u_fill >= 1536) {
            u_paused = true;
        } else if (u_fill <= 512) {
            u_paused = false;
        }
    }
}

void sim_clock_run_case_soak_24h(vsf_test_ctx_t *ctx, uint32_t seed)
{
    double t0 = sim_clock_wall_ms();
    uint64_t timq_max_err = __soak_timq_20_wraps(ctx, seed);

    sim_clock_t clk;
    sim_wave_edge_t edges[1024];
    sim_wave_t wave;
    sim_pwm_drv_t pwm;
    sim_clock_init(&clk, 1000000ULL, 0u);
    sim_clock_set_jitter_pattern(&clk, 0u, 2u, seed, 7u);
    sim_wave_init(&wave, edges, 1024u, true);
    sim_wave_define_signal(&wave, SIM_PWM_SIG_ID, "soak_pwm", 0u);
    sim_pwm_drv_init(&pwm, &clk, &wave, SIM_PWM_SIG_ID);

    sim_pwm_drv_set(&pwm, 100u, 50u);
    sim_pwm_drv_enable(&pwm);
    for (uint32_t burst = 0u; burst < 1000u; burst++) {
        sim_pwm_drv_set(&pwm, 100u, 20u + (burst % 60u));
        sim_clock_run_until(&clk, (uint64_t)(burst + 1u) * 500ULL);
    }
    sim_wave_pulse_stats_t active_st;
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_get_signal_stats(&wave, SIM_PWM_SIG_ID, &active_st));
    uint64_t pwm_max_err = (active_st.max_period_ticks > 100u) ? (active_st.max_period_ticks - 100u) : 0u;

    for (uint32_t burst = 1000u; burst < 2000u; burst++) {
        uint32_t duty = (burst % 10u == 0u) ? 0u : ((burst % 10u == 9u) ? 100u : (20u + (burst % 60u)));
        sim_pwm_drv_set(&pwm, 100u, duty);
        sim_clock_run_until(&clk, (uint64_t)(burst + 1u) * 500ULL);
    }
    sim_pwm_drv_disable(&pwm);

    sim_wave_pulse_stats_t pwm_st;
    VSF_TEST_ASSERT_CTX(ctx, sim_wave_get_signal_stats(&wave, SIM_PWM_SIG_ID, &pwm_st));

    sim_drift_metrics_t drift;
    memset(&drift, 0, sizeof(drift));
    __run_audio_ppm_sim(86400000ULL, 100ULL, &drift);
    __run_uart_24h_watermark(&drift);
    __run_uart_ppm_sim(60000ULL, 10ULL, seed ^ 0xA5A5u, &drift);
    double elapsed_ms = sim_clock_wall_ms() - t0;

    printf("[sim_clock.soak_24h] seed=0x%08X virtual_h=24.00 wall_ms=%.2f wraps=20 "
           "timq_max_err=%" PRIu64 " pwm_min_space=%" PRIu64 " pwm_max_err=%" PRIu64
           " pwm_glitches=%" PRIu64 " audio_wm=[%u,%u] uart_wm=[%u,%u] "
           "overruns=%" PRIu64 " underruns=%" PRIu64 "\n",
           seed, elapsed_ms, timq_max_err, pwm_st.min_edge_spacing_ticks, pwm_max_err,
           pwm_st.glitch_count, drift.audio_min_wm, drift.audio_max_wm,
           drift.uart_min_wm, drift.uart_max_wm, drift.overruns, drift.underruns);

    if ((pwm_st.glitch_count > 0u) || (pwm_st.edge_count <= 10000u) ||
        (drift.overruns > 0u) || (drift.underruns > 0u) || (drift.uart_bytes_ok <= 500000ULL)) {
        sim_wave_dump_vcd(&wave, "sim_clock_soak_fail.vcd", 1000u);
        printf("FAIL soak_24h seed=0x%08X vcd=sim_clock_soak_fail.vcd\n", seed);
    }

    VSF_TEST_ASSERT_EQ_CTX(ctx, timq_max_err, 0u);
    VSF_TEST_ASSERT_CTX(ctx, pwm_st.edge_count > 10000u);
    VSF_TEST_ASSERT_CTX(ctx, pwm_st.min_edge_spacing_ticks >= 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pwm_st.glitch_count, 0u);
    VSF_TEST_ASSERT_CTX(ctx, pwm_max_err <= 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, drift.overruns, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, drift.underruns, 0u);
    VSF_TEST_ASSERT_CTX(ctx, drift.uart_bytes_ok > 500000ULL);
    VSF_TEST_ASSERT_CTX(ctx, (drift.audio_min_wm >= 64u) && (drift.audio_max_wm <= 192u));
    VSF_TEST_ASSERT_CTX(ctx, elapsed_ms < 1000.0);
}
