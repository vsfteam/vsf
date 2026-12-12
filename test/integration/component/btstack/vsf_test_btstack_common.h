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

#ifndef __VSF_TEST_BTSTACK_COMMON_H__
#define __VSF_TEST_BTSTACK_COMMON_H__

/*============================ INCLUDES ======================================*/

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_BTSTACK_IAT_B0_END_US  5000u
#define VSF_TEST_BTSTACK_IAT_B0_STEP_US 25u
#define VSF_TEST_BTSTACK_IAT_B0_CNT     200u

#define VSF_TEST_BTSTACK_IAT_B1_END_US  20000u
#define VSF_TEST_BTSTACK_IAT_B1_STEP_US 100u
#define VSF_TEST_BTSTACK_IAT_B1_CNT     150u

#define VSF_TEST_BTSTACK_IAT_B2_END_US  100000u
#define VSF_TEST_BTSTACK_IAT_B2_STEP_US 1000u
#define VSF_TEST_BTSTACK_IAT_B2_CNT     80u

#define VSF_TEST_BTSTACK_IAT_B3_END_US  500000u
#define VSF_TEST_BTSTACK_IAT_B3_STEP_US 10000u
#define VSF_TEST_BTSTACK_IAT_B3_CNT     40u

#define VSF_TEST_BTSTACK_IAT_NUM_BUCKETS                                                       \
    (VSF_TEST_BTSTACK_IAT_B0_CNT + VSF_TEST_BTSTACK_IAT_B1_CNT + VSF_TEST_BTSTACK_IAT_B2_CNT + \
     VSF_TEST_BTSTACK_IAT_B3_CNT + 1u)

#ifndef VSF_BTSTACK_CFG_PRIORITY
#define VSF_BTSTACK_CFG_PRIORITY vsf_prio_0
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_btstack_iat_hist_t {
    uint64_t count;
    uint32_t min_us;
    uint32_t max_us;
    uint32_t buckets[VSF_TEST_BTSTACK_IAT_NUM_BUCKETS];
} vsf_test_btstack_iat_hist_t;

typedef struct vsf_test_btstack_iat_summary_t {
    uint32_t p50_us;
    uint32_t p95_us;
    uint32_t p99_us;
    uint32_t max_us;
} vsf_test_btstack_iat_summary_t;

typedef enum vsf_test_btstack_perf_role_t {
    VSF_TEST_BTSTACK_PERF_ROLE_NONE = 0,
    VSF_TEST_BTSTACK_PERF_ROLE_SERVER,
    VSF_TEST_BTSTACK_PERF_ROLE_CLIENT,
} vsf_test_btstack_perf_role_t;

typedef enum vsf_test_btstack_perf_dir_t {
    VSF_TEST_BTSTACK_PERF_DIR_TX = 0,
    VSF_TEST_BTSTACK_PERF_DIR_RX,
    VSF_TEST_BTSTACK_PERF_DIR_DUPLEX,
} vsf_test_btstack_perf_dir_t;

typedef struct vsf_test_btstack_perf_stats_t {
    uint32_t tx_seq;
    uint32_t rx_expected_seq;
    uint64_t tx_pkts;
    uint64_t tx_bytes;
    uint64_t rx_pkts;
    uint64_t rx_bytes;
    uint64_t seq_err;
    uint64_t payload_err;
    uint64_t tx_start_us;
    uint64_t tx_end_us;
    uint64_t rx_first_us;
    uint64_t rx_last_us;
    vsf_test_btstack_iat_hist_t rx_iat;
} vsf_test_btstack_perf_stats_t;

typedef struct vsf_test_btstack_perf_rates_t {
    uint64_t tx_kbps_x10;
    uint64_t rx_kbps_x10;
    uint64_t tx_hz_x10;
    uint64_t rx_hz_x10;
} vsf_test_btstack_perf_rates_t;

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)
typedef struct vsf_test_btstack_perf_base_cfg_t {
    const vsf_test_inst_t *vt_inst;
    const hci_transport_t *transport;
    vsf_test_btstack_perf_role_t role;
    vsf_test_btstack_perf_dir_t dir;
    bd_addr_t peer_addr;
    uint32_t dur_ms;
    bool tx_enabled;
    bool rx_enabled;
} vsf_test_btstack_perf_base_cfg_t;

typedef struct vsf_test_btstack_perf_ctx_t {
    vsf_eda_t eda;
    vsf_test_ctx_t *tc;
    const vsf_test_inst_t *vt_inst;
    const hci_transport_t *transport;
    btstack_packet_callback_registration_t hci_evt_reg;
    bool hci_inited;
    bool halting;
    bool done;
    bool aborted;
} vsf_test_btstack_perf_ctx_t;
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_btstack_ensure_run_loop(void);
extern void vsf_test_btstack_iat_reset(vsf_test_btstack_iat_hist_t *hist);
extern void vsf_test_btstack_iat_record(vsf_test_btstack_iat_hist_t *hist, uint64_t delta_us);
extern void vsf_test_btstack_iat_merge(vsf_test_btstack_iat_hist_t *dst, const vsf_test_btstack_iat_hist_t *src);
extern void vsf_test_btstack_iat_summarize(const vsf_test_btstack_iat_hist_t *hist,
                                           vsf_test_btstack_iat_summary_t *out);
extern uint64_t vsf_test_btstack_calc_kbps_x10(uint64_t bytes, uint64_t dt_us);
extern uint64_t vsf_test_btstack_calc_hz_x10(uint64_t pkts, uint64_t dt_us);
extern void vsf_test_btstack_emit_iat_metrics(const vsf_test_btstack_iat_hist_t *hist);

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED)
extern void vsf_test_btstack_arm_timer(btstack_timer_source_t *timer, void (*handler)(btstack_timer_source_t *),
                                       void *context, uint32_t delay_ms);
extern void vsf_test_btstack_perf_stats_reset(vsf_test_btstack_perf_stats_t *stats);
extern void vsf_test_btstack_perf_fill_pkt(uint8_t *buf, uint16_t len, uint32_t seq);
extern void vsf_test_btstack_perf_validate_frame(vsf_test_btstack_perf_stats_t *stats, const uint8_t *buf,
                                                 uint16_t len);
extern void vsf_test_btstack_perf_on_tx_sent(vsf_test_btstack_perf_stats_t *stats, uint16_t len);
extern void vsf_test_btstack_perf_calc_rates(const vsf_test_btstack_perf_stats_t *stats, uint32_t dur_ms,
                                             vsf_test_btstack_perf_rates_t *out);
extern void vsf_test_btstack_perf_emit_fixed10(const char *key, uint64_t val_x10, const char *unit);
extern void vsf_test_btstack_perf_emit_metrics(const vsf_test_btstack_perf_rates_t *rates,
                                               const vsf_test_btstack_iat_hist_t *iat, uint64_t tx_pkts,
                                               uint64_t rx_pkts, uint64_t seq_err, uint64_t payload_err);
extern long vsf_test_btstack_param_clamp(const char *key, long def_val, long min_val, long max_val);
extern int vsf_test_btstack_param_enum(const char *key, const char *def_val, const char *const *names, size_t count,
                                       const char *expect_str);
extern void vsf_test_btstack_perf_dir_flags(vsf_test_btstack_perf_role_t role, vsf_test_btstack_perf_dir_t dir,
                                            bool *tx_enabled, bool *rx_enabled);
#endif

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)
extern bool vsf_test_btstack_perf_parse_base(const void *inst, vsf_test_btstack_perf_base_cfg_t *cfg);
extern void vsf_test_btstack_perf_halt(vsf_test_btstack_perf_ctx_t *ctx);
extern void vsf_test_btstack_perf_finish(vsf_test_btstack_perf_ctx_t *ctx, vsf_test_result_t result);
extern void vsf_test_btstack_perf_abort(vsf_test_btstack_perf_ctx_t *ctx, const char *file, uint32_t line,
                                        const char *func, const char *expr, const char *expect, const char *actual);
extern void vsf_test_btstack_perf_hci_init(vsf_test_btstack_perf_ctx_t *ctx);
extern void vsf_test_btstack_perf_start_eda(vsf_test_btstack_perf_ctx_t *ctx, vsf_eda_evthandler_t evthandler);
#endif

#endif /* __VSF_TEST_BTSTACK_COMMON_H__ */
/* EOF */
