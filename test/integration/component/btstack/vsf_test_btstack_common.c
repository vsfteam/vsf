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

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED)

#include <string.h>

#include "btstack.h"
#include "btstack_run_loop_vsf.h"
#include "vsf_test_btstack_common.h"

/*============================ PROTOTYPES ====================================*/

#ifdef VSF_TEST_BTSTACK_HAVE_CHIPSET_HOOK
extern void vsf_test_btstack_post_hci_init(const void *inst);
#endif

/*============================ LOCAL VARIABLES ===============================*/

static bool __vsf_test_btstack_run_loop_inited;

/*============================ IMPLEMENTATION ================================*/

static uint32_t __vsf_test_btstack_iat_bucket_idx(uint32_t delta_us)
{
    if (delta_us < VSF_TEST_BTSTACK_IAT_B0_END_US) {
        return delta_us / VSF_TEST_BTSTACK_IAT_B0_STEP_US;
    }
    if (delta_us < VSF_TEST_BTSTACK_IAT_B1_END_US) {
        return VSF_TEST_BTSTACK_IAT_B0_CNT +
               ((delta_us - VSF_TEST_BTSTACK_IAT_B0_END_US) / VSF_TEST_BTSTACK_IAT_B1_STEP_US);
    }
    if (delta_us < VSF_TEST_BTSTACK_IAT_B2_END_US) {
        return VSF_TEST_BTSTACK_IAT_B0_CNT + VSF_TEST_BTSTACK_IAT_B1_CNT +
               ((delta_us - VSF_TEST_BTSTACK_IAT_B1_END_US) / VSF_TEST_BTSTACK_IAT_B2_STEP_US);
    }
    if (delta_us < VSF_TEST_BTSTACK_IAT_B3_END_US) {
        return VSF_TEST_BTSTACK_IAT_B0_CNT + VSF_TEST_BTSTACK_IAT_B1_CNT + VSF_TEST_BTSTACK_IAT_B2_CNT +
               ((delta_us - VSF_TEST_BTSTACK_IAT_B2_END_US) / VSF_TEST_BTSTACK_IAT_B3_STEP_US);
    }
    return VSF_TEST_BTSTACK_IAT_NUM_BUCKETS - 1u;
}

static uint32_t __vsf_test_btstack_iat_bucket_mid_us(uint32_t idx)
{
    if (idx < VSF_TEST_BTSTACK_IAT_B0_CNT) {
        return idx * VSF_TEST_BTSTACK_IAT_B0_STEP_US + (VSF_TEST_BTSTACK_IAT_B0_STEP_US / 2u);
    }
    idx -= VSF_TEST_BTSTACK_IAT_B0_CNT;
    if (idx < VSF_TEST_BTSTACK_IAT_B1_CNT) {
        return VSF_TEST_BTSTACK_IAT_B0_END_US + idx * VSF_TEST_BTSTACK_IAT_B1_STEP_US +
               (VSF_TEST_BTSTACK_IAT_B1_STEP_US / 2u);
    }
    idx -= VSF_TEST_BTSTACK_IAT_B1_CNT;
    if (idx < VSF_TEST_BTSTACK_IAT_B2_CNT) {
        return VSF_TEST_BTSTACK_IAT_B1_END_US + idx * VSF_TEST_BTSTACK_IAT_B2_STEP_US +
               (VSF_TEST_BTSTACK_IAT_B2_STEP_US / 2u);
    }
    idx -= VSF_TEST_BTSTACK_IAT_B2_CNT;
    if (idx < VSF_TEST_BTSTACK_IAT_B3_CNT) {
        return VSF_TEST_BTSTACK_IAT_B2_END_US + idx * VSF_TEST_BTSTACK_IAT_B3_STEP_US +
               (VSF_TEST_BTSTACK_IAT_B3_STEP_US / 2u);
    }
    return VSF_TEST_BTSTACK_IAT_B3_END_US;
}

static uint32_t __vsf_test_btstack_iat_percentile(const vsf_test_btstack_iat_hist_t *hist, uint32_t pct)
{
    if ((hist == NULL) || (hist->count == 0ULL)) {
        return 0u;
    }
    uint64_t target = ((hist->count * (uint64_t)pct) + 99ULL) / 100ULL;
    if (target == 0ULL) {
        target = 1ULL;
    }
    uint64_t cum = 0ULL;
    for (uint32_t i = 0u; i < VSF_TEST_BTSTACK_IAT_NUM_BUCKETS; i++) {
        cum += (uint64_t)hist->buckets[i];
        if (cum >= target) {
            uint32_t val = (i == (VSF_TEST_BTSTACK_IAT_NUM_BUCKETS - 1u)) ? hist->max_us
                                                                          : __vsf_test_btstack_iat_bucket_mid_us(i);
            if (val < hist->min_us) {
                val = hist->min_us;
            }
            if (val > hist->max_us) {
                val = hist->max_us;
            }
            return val;
        }
    }
    return hist->max_us;
}

void vsf_test_btstack_ensure_run_loop(void)
{
    if (!__vsf_test_btstack_run_loop_inited) {
        __vsf_test_btstack_run_loop_inited = true;
        btstack_run_loop_init(btstack_run_loop_vsf_get_instance());
    }
}

void vsf_test_btstack_iat_reset(vsf_test_btstack_iat_hist_t *hist)
{
    if (hist != NULL) {
        memset(hist, 0, sizeof(*hist));
        hist->min_us = UINT32_MAX;
    }
}

void vsf_test_btstack_iat_record(vsf_test_btstack_iat_hist_t *hist, uint64_t delta_us)
{
    if (hist == NULL) {
        return;
    }
    uint32_t clamped = (delta_us > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)delta_us;
    if (clamped < hist->min_us) {
        hist->min_us = clamped;
    }
    if (clamped > hist->max_us) {
        hist->max_us = clamped;
    }
    hist->buckets[__vsf_test_btstack_iat_bucket_idx(clamped)]++;
    hist->count++;
}

void vsf_test_btstack_iat_merge(vsf_test_btstack_iat_hist_t *dst, const vsf_test_btstack_iat_hist_t *src)
{
    if ((dst == NULL) || (src == NULL) || (src->count == 0ULL)) {
        return;
    }
    if ((dst->count == 0ULL) || (src->min_us < dst->min_us)) {
        dst->min_us = src->min_us;
    }
    if (src->max_us > dst->max_us) {
        dst->max_us = src->max_us;
    }
    for (uint32_t i = 0u; i < VSF_TEST_BTSTACK_IAT_NUM_BUCKETS; i++) {
        dst->buckets[i] += src->buckets[i];
    }
    dst->count += src->count;
}

void vsf_test_btstack_iat_summarize(const vsf_test_btstack_iat_hist_t *hist, vsf_test_btstack_iat_summary_t *out)
{
    if (out == NULL) {
        return;
    }
    if ((hist == NULL) || (hist->count == 0ULL)) {
        memset(out, 0, sizeof(*out));
        return;
    }
    out->p50_us = __vsf_test_btstack_iat_percentile(hist, 50u);
    out->p95_us = __vsf_test_btstack_iat_percentile(hist, 95u);
    out->p99_us = __vsf_test_btstack_iat_percentile(hist, 99u);
    out->max_us = hist->max_us;
}

uint64_t vsf_test_btstack_calc_kbps_x10(uint64_t bytes, uint64_t dt_us)
{
    return ((bytes == 0ULL) || (dt_us == 0ULL)) ? 0ULL : ((bytes * 80000ULL) / dt_us);
}

uint64_t vsf_test_btstack_calc_hz_x10(uint64_t pkts, uint64_t dt_us)
{
    return ((pkts == 0ULL) || (dt_us == 0ULL)) ? 0ULL : ((pkts * 10000000ULL) / dt_us);
}

void vsf_test_btstack_emit_iat_metrics(const vsf_test_btstack_iat_hist_t *hist)
{
    vsf_test_btstack_iat_summary_t iat_sum;
    vsf_test_btstack_iat_summarize(hist, &iat_sum);
    vsf_test_metric("iat_p50_us", "%lu unit=us", (unsigned long)iat_sum.p50_us);
    vsf_test_metric("iat_p95_us", "%lu unit=us", (unsigned long)iat_sum.p95_us);
    vsf_test_metric("iat_p99_us", "%lu unit=us", (unsigned long)iat_sum.p99_us);
    vsf_test_metric("iat_max_us", "%lu unit=us", (unsigned long)iat_sum.max_us);
}

void vsf_test_btstack_arm_timer(btstack_timer_source_t *timer, void (*handler)(btstack_timer_source_t *),
                                void *context, uint32_t delay_ms)
{
    btstack_run_loop_remove_timer(timer);
    btstack_run_loop_set_timer_handler(timer, handler);
    btstack_run_loop_set_timer_context(timer, context);
    btstack_run_loop_set_timer(timer, delay_ms);
    btstack_run_loop_add_timer(timer);
}

void vsf_test_btstack_perf_stats_reset(vsf_test_btstack_perf_stats_t *stats)
{
    if (stats != NULL) {
        memset(stats, 0, sizeof(*stats));
        vsf_test_btstack_iat_reset(&stats->rx_iat);
    }
}

void vsf_test_btstack_perf_fill_pkt(uint8_t *buf, uint16_t len, uint32_t seq)
{
    little_endian_store_32(buf, 0, seq);
    uint8_t seed = (uint8_t)(0x5Au ^ (uint8_t)(seq & 0xFFu) ^ (uint8_t)((seq >> 8) & 0xFFu));
    for (uint16_t i = 4u; i < len; i++) {
        buf[i] = (uint8_t)(seed + (uint8_t)i);
    }
}

void vsf_test_btstack_perf_validate_frame(vsf_test_btstack_perf_stats_t *stats, const uint8_t *buf, uint16_t len)
{
    if ((stats == NULL) || (buf == NULL) || (len < 4u)) {
        return;
    }
    uint64_t now_us = vsf_test_uptime_us();
    if (stats->rx_pkts == 0ULL) {
        stats->rx_first_us = now_us;
    } else {
        vsf_test_btstack_iat_record(&stats->rx_iat,
                                    (now_us >= stats->rx_last_us) ? (now_us - stats->rx_last_us) : 0ULL);
    }
    stats->rx_last_us = now_us;

    uint32_t seq = little_endian_read_32(buf, 0);
    if (seq != stats->rx_expected_seq) {
        stats->seq_err++;
    } else {
        uint8_t seed = (uint8_t)(0x5Au ^ (uint8_t)(seq & 0xFFu) ^ (uint8_t)((seq >> 8) & 0xFFu));
        for (uint16_t i = 4u; i < len; i++) {
            if (buf[i] != (uint8_t)(seed + (uint8_t)i)) {
                stats->payload_err++;
                break;
            }
        }
    }
    stats->rx_expected_seq = seq + 1u;
    stats->rx_pkts++;
    stats->rx_bytes += (uint64_t)len;
}

void vsf_test_btstack_perf_on_tx_sent(vsf_test_btstack_perf_stats_t *stats, uint16_t len)
{
    stats->tx_seq++;
    stats->tx_pkts++;
    stats->tx_bytes += (uint64_t)len;
}

void vsf_test_btstack_perf_calc_rates(const vsf_test_btstack_perf_stats_t *stats, uint32_t dur_ms,
                                      vsf_test_btstack_perf_rates_t *out)
{
    uint64_t fallback_us = (uint64_t)dur_ms * 1000ULL;
    uint64_t tx_dt_us = (stats->tx_end_us > stats->tx_start_us) ? (stats->tx_end_us - stats->tx_start_us)
                                                                 : fallback_us;
    uint64_t rx_dt_us = (stats->rx_last_us > stats->rx_first_us) ? (stats->rx_last_us - stats->rx_first_us)
                                                                 : fallback_us;
    if (rx_dt_us < 10000ULL) {
        rx_dt_us = fallback_us;
    }
    out->tx_kbps_x10 = vsf_test_btstack_calc_kbps_x10(stats->tx_bytes, tx_dt_us);
    out->rx_kbps_x10 = vsf_test_btstack_calc_kbps_x10(stats->rx_bytes, rx_dt_us);
    out->tx_hz_x10 = vsf_test_btstack_calc_hz_x10(stats->tx_pkts, tx_dt_us);
    out->rx_hz_x10 = vsf_test_btstack_calc_hz_x10(stats->rx_pkts, rx_dt_us);
}

void vsf_test_btstack_perf_emit_fixed10(const char *key, uint64_t val_x10, const char *unit)
{
    vsf_test_metric(key, "%llu.%llu unit=%s", (unsigned long long)(val_x10 / 10ULL),
                    (unsigned long long)(val_x10 % 10ULL), unit);
}

void vsf_test_btstack_perf_emit_metrics(const vsf_test_btstack_perf_rates_t *rates,
                                        const vsf_test_btstack_iat_hist_t *iat, uint64_t tx_pkts, uint64_t rx_pkts,
                                        uint64_t seq_err, uint64_t payload_err)
{
    vsf_test_btstack_perf_emit_fixed10("tx_hz", rates->tx_hz_x10, "Hz");
    vsf_test_btstack_perf_emit_fixed10("rx_hz", rates->rx_hz_x10, "Hz");
    vsf_test_btstack_perf_emit_fixed10("total_hz", rates->tx_hz_x10 + rates->rx_hz_x10, "Hz");
    vsf_test_btstack_perf_emit_fixed10("tx_kbps", rates->tx_kbps_x10, "kbps");
    vsf_test_btstack_perf_emit_fixed10("rx_kbps", rates->rx_kbps_x10, "kbps");
    vsf_test_btstack_perf_emit_fixed10("total_kbps", rates->tx_kbps_x10 + rates->rx_kbps_x10, "kbps");
    vsf_test_btstack_emit_iat_metrics(iat);
    vsf_test_metric("tx_pkts", "%llu", (unsigned long long)tx_pkts);
    vsf_test_metric("rx_pkts", "%llu", (unsigned long long)rx_pkts);
    vsf_test_metric("seq_err", "%llu", (unsigned long long)(seq_err + payload_err));
}

long vsf_test_btstack_param_clamp(const char *key, long def_val, long min_val, long max_val)
{
    long v = vsf_test_param_get_int(key, def_val);
    return (v < min_val) ? min_val : ((v > max_val) ? max_val : v);
}

int vsf_test_btstack_param_enum(const char *key, const char *def_val, const char *const *names, size_t count,
                                const char *expect_str)
{
    const char *val = vsf_test_param_get(key, def_val);
    for (size_t i = 0u; i < count; i++) {
        if (strcmp(val, names[i]) == 0) {
            return (int)i;
        }
    }
    vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, key, expect_str, val);
    return -1;
}

void vsf_test_btstack_perf_dir_flags(vsf_test_btstack_perf_role_t role, vsf_test_btstack_perf_dir_t dir,
                                     bool *tx_enabled, bool *rx_enabled)
{
    bool is_tx = (dir == VSF_TEST_BTSTACK_PERF_DIR_TX) || (dir == VSF_TEST_BTSTACK_PERF_DIR_DUPLEX);
    bool is_rx = (dir == VSF_TEST_BTSTACK_PERF_DIR_RX) || (dir == VSF_TEST_BTSTACK_PERF_DIR_DUPLEX);
    *tx_enabled = (role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) ? is_tx : is_rx;
    *rx_enabled = (role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) ? is_rx : is_tx;
}

#if VSF_TEST_CFG_USE_EDA == ENABLED
bool vsf_test_btstack_perf_parse_base(const void *inst, vsf_test_btstack_perf_base_cfg_t *cfg)
{
    static const char *const role_names[] = { "server", "client" };
    static const char *const dir_names[] = { "tx", "rx", "duplex" };

    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst;
    const hci_transport_t *transport = (vt_inst != NULL) ? (const hci_transport_t *)vt_inst->handle : NULL;
    if (transport == NULL) {
        vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "no_hci_transport");
        return false;
    }

    const char *role_str = vsf_test_param_get("role", NULL);
    if ((role_str == NULL) || (role_str[0] == '\0')) {
        vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "requires_role_param");
        return false;
    }
    int role_idx = vsf_test_btstack_param_enum("role", NULL, role_names, 2u, "server|client");
    if (role_idx < 0) {
        return false;
    }
    vsf_test_btstack_perf_role_t role =
        (role_idx == 0) ? VSF_TEST_BTSTACK_PERF_ROLE_SERVER : VSF_TEST_BTSTACK_PERF_ROLE_CLIENT;

    bd_addr_t peer_addr = { 0 };
    if (role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) {
        const char *peer_str = vsf_test_param_get("peer", NULL);
        if ((peer_str == NULL) || (peer_str[0] == '\0')) {
            peer_str = vsf_test_param_get("peer_addr", NULL);
        }
        if ((peer_str == NULL) || (sscanf_bd_addr(peer_str, peer_addr) != 1)) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "peer", "AA:BB:CC:DD:EE:FF",
                                 (peer_str != NULL) ? peer_str : "NULL");
            return false;
        }
    }

    int dir_idx = vsf_test_btstack_param_enum("dir", "tx", dir_names, 3u, "tx|rx|duplex");
    if (dir_idx < 0) {
        return false;
    }

    cfg->vt_inst = vt_inst;
    cfg->transport = transport;
    cfg->role = role;
    cfg->dir = (vsf_test_btstack_perf_dir_t)dir_idx;
    memcpy(cfg->peer_addr, peer_addr, sizeof(peer_addr));
    cfg->dur_ms = (uint32_t)vsf_test_btstack_param_clamp("dur_ms", 3000L, 400L, 60000L);
    vsf_test_btstack_perf_dir_flags(role, cfg->dir, &cfg->tx_enabled, &cfg->rx_enabled);
    return true;
}

void vsf_test_btstack_perf_halt(vsf_test_btstack_perf_ctx_t *ctx)
{
    if (!ctx->halting && !ctx->done) {
        ctx->halting = true;
        hci_power_control(HCI_POWER_OFF);
    }
}

void vsf_test_btstack_perf_finish(vsf_test_btstack_perf_ctx_t *ctx, vsf_test_result_t result)
{
    if (ctx->done) {
        return;
    }
    ctx->done = true;
    if (ctx->tc != NULL) {
        vsf_test_finish(ctx->tc, result);
    }
}

void vsf_test_btstack_perf_abort(vsf_test_btstack_perf_ctx_t *ctx, const char *file, uint32_t line, const char *func,
                                 const char *expr, const char *expect, const char *actual)
{
    vsf_test_assert_fail(file, line, func, expr, expect, actual);
    ctx->aborted = true;
    vsf_test_btstack_perf_halt(ctx);
    vsf_test_btstack_perf_finish(ctx, VSF_TEST_RESULT_FAIL);
}

void vsf_test_btstack_perf_hci_init(vsf_test_btstack_perf_ctx_t *ctx)
{
    btstack_memory_init();
    vsf_test_btstack_ensure_run_loop();
    hci_init(ctx->transport, NULL);
    ctx->hci_inited = true;

#ifdef VSF_TEST_BTSTACK_HAVE_CHIPSET_HOOK
    vsf_test_btstack_post_hci_init(ctx->vt_inst);
#endif
}

void vsf_test_btstack_perf_start_eda(vsf_test_btstack_perf_ctx_t *ctx, vsf_eda_evthandler_t evthandler)
{
    vsf_eda_cfg_t cfg = {
        .fn.evthandler = evthandler,
        .priority = VSF_BTSTACK_CFG_PRIORITY,
    };
    if (vsf_eda_start(&ctx->eda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start", "VSF_ERR_NONE", "err");
        vsf_test_btstack_perf_finish(ctx, VSF_TEST_RESULT_FAIL);
    }
}
#endif

#endif
