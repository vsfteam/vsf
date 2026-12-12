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

#include "vsf_test_btstack_ble_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)

#include <stdio.h>
#include <string.h>

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_ble_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_btstack_ble_teardown(vsf_test_ctx_t *tc, const void *inst);

#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)
static void __vsf_test_btstack_ble_eda(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_btstack_ble_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                  uint16_t size);
static void __vsf_test_btstack_ble_on_step_timer(btstack_timer_source_t *ts);
#endif

/*============================ LOCAL & GLOBAL VARIABLES ======================*/

#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)
static vsf_test_btstack_ble_state_t __vsf_test_btstack_ble;
#endif

const vsf_test_suite_t vsf_test_btstack_ble_perf_suite = {
    .name = "btstack_ble_perf",
    .tags = "bt,ble,perf,l2,hil_2board",
    .cap_req = "btstack.hci",
    .exec_mode = VSF_TEST_EXEC_EDA,
    .case_count = 1u,
    .timeout_ms = VSF_TEST_BTSTACK_BLE_TIMEOUT_MS,
    .run_fn = __vsf_test_btstack_ble_run,
    .teardown = __vsf_test_btstack_ble_teardown,
};

VSF_TEST_SUITE_REGISTER(vsf_test_btstack_ble_perf_suite);

/*============================ IMPLEMENTATION ================================*/

#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)

vsf_test_btstack_ble_state_t *vsf_test_btstack_ble_get_state(void)
{
    return &__vsf_test_btstack_ble;
}

void vsf_test_btstack_ble_arm_timer(uint32_t delay_ms)
{
    vsf_test_btstack_arm_timer(&__vsf_test_btstack_ble.step_timer, &__vsf_test_btstack_ble_on_step_timer,
                               &__vsf_test_btstack_ble, delay_ms);
}

void vsf_test_btstack_ble_abort(const char *file, uint32_t line, const char *func, const char *expr, const char *expect,
                                const char *actual)
{
    btstack_run_loop_remove_timer(&__vsf_test_btstack_ble.step_timer);
    vsf_test_btstack_perf_abort(&__vsf_test_btstack_ble.perf, file, line, func, expr, expect, actual);
}

uint16_t vsf_test_btstack_ble_calc_eff_pkt_len(const vsf_test_btstack_ble_state_t *s, uint16_t mtu)
{
    uint16_t max_att_payload = (mtu > 3u) ? (uint16_t)(mtu - 3u) : 20u;
    uint16_t eff = (s->req_pkt_len <= max_att_payload) ? s->req_pkt_len : max_att_payload;
    return (eff < VSF_TEST_BTSTACK_BLE_MIN_PKT_LEN) ? VSF_TEST_BTSTACK_BLE_MIN_PKT_LEN : eff;
}

static void __vsf_test_btstack_ble_emit_metrics_and_check(void)
{
    if (__vsf_test_btstack_ble.metrics_emitted) {
        return;
    }
    __vsf_test_btstack_ble.metrics_emitted = true;

    vsf_test_btstack_perf_rates_t rates;
    vsf_test_btstack_perf_calc_rates(&__vsf_test_btstack_ble.stats, __vsf_test_btstack_ble.dur_ms, &rates);

    vsf_test_metric("req_ci_us", "%lu unit=us", (unsigned long)__vsf_test_btstack_ble.req_ci_us);
    vsf_test_metric("neg_ci_us", "%lu unit=us", (unsigned long)__vsf_test_btstack_ble.neg_ci_us);
    vsf_test_metric("ci_status", "0x%02x", (unsigned)__vsf_test_btstack_ble.ci_status);
    vsf_test_metric("neg_phy", "%uM", (unsigned)__vsf_test_btstack_ble.neg_phy);
    vsf_test_metric("neg_mtu", "%u unit=bytes", (unsigned)__vsf_test_btstack_ble.neg_mtu);
    vsf_test_metric("neg_dle_tx", "%u unit=bytes", (unsigned)__vsf_test_btstack_ble.neg_dle_tx);
    vsf_test_metric("neg_dle_rx", "%u unit=bytes", (unsigned)__vsf_test_btstack_ble.neg_dle_rx);
    vsf_test_btstack_perf_emit_metrics(&rates, &__vsf_test_btstack_ble.stats.rx_iat,
                                       __vsf_test_btstack_ble.stats.tx_pkts, __vsf_test_btstack_ble.stats.rx_pkts,
                                       __vsf_test_btstack_ble.stats.seq_err, __vsf_test_btstack_ble.stats.payload_err);
    if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) {
        vsf_test_metric("rssi", "%d unit=dBm", (int)__vsf_test_btstack_ble.scan_rssi);
    }

    if ((__vsf_test_btstack_ble.stats.seq_err + __vsf_test_btstack_ble.stats.payload_err) != 0ULL) {
        vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "seq_err == 0", "0", "non_zero");
    } else if (__vsf_test_btstack_ble.tx_enabled && (__vsf_test_btstack_ble.stats.tx_pkts == 0ULL)) {
        vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "tx_pkts > 0", ">0", "0");
    } else if (__vsf_test_btstack_ble.rx_enabled && (__vsf_test_btstack_ble.stats.rx_pkts == 0ULL)) {
        vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "rx_pkts > 0", ">0", "0");
    }
}

static void __vsf_test_btstack_ble_on_step_timer(btstack_timer_source_t *ts)
{
    VSF_UNUSED_PARAM(ts);
    if (__vsf_test_btstack_ble.perf.done) {
        return;
    }
    if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
        vsf_test_btstack_ble_server_on_timer(&__vsf_test_btstack_ble);
    } else {
        vsf_test_btstack_ble_client_on_timer(&__vsf_test_btstack_ble);
    }
}

static void __vsf_test_btstack_ble_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(size);
    if ((packet_type != HCI_EVENT_PACKET) || (packet == NULL) || __vsf_test_btstack_ble.perf.done) {
        return;
    }

    uint8_t event = hci_event_packet_get_type(packet);
    switch (event) {
    case BTSTACK_EVENT_STATE: {
        uint8_t st = btstack_event_state_get_state(packet);
        if (st == HCI_STATE_WORKING) {
            gap_local_bd_addr(__vsf_test_btstack_ble.local_addr);
            if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
                vsf_test_btstack_ble_server_on_ready(&__vsf_test_btstack_ble);
            } else {
                vsf_test_btstack_ble_client_on_ready(&__vsf_test_btstack_ble);
            }
        } else if ((st == HCI_STATE_OFF) && __vsf_test_btstack_ble.perf.halting) {
            btstack_run_loop_remove_timer(&__vsf_test_btstack_ble.step_timer);
            vsf_test_btstack_perf_finish(&__vsf_test_btstack_ble.perf, __vsf_test_btstack_ble.perf.aborted
                                                                            ? VSF_TEST_RESULT_FAIL
                                                                            : VSF_TEST_RESULT_PASS);
        }
        break;
    }

    case HCI_EVENT_META_GAP:
        if ((hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE) &&
            (__vsf_test_btstack_ble.con_handle == HCI_CON_HANDLE_INVALID)) {
            uint8_t status = gap_subevent_le_connection_complete_get_status(packet);
            if (status != ERROR_CODE_SUCCESS) {
                char act[12];
                snprintf(act, sizeof(act), "0x%02x", (unsigned)status);
                vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "le_conn_status == 0", "0", act);
                return;
            }
            __vsf_test_btstack_ble.con_handle = gap_subevent_le_connection_complete_get_connection_handle(packet);
            __vsf_test_btstack_ble.neg_ci_units = gap_subevent_le_connection_complete_get_conn_interval(packet);
            __vsf_test_btstack_ble.neg_ci_us = (uint32_t)__vsf_test_btstack_ble.neg_ci_units * 1250u;
            __vsf_test_btstack_ble.neg_phy = 1u;
            __vsf_test_btstack_ble.neg_dle_tx = 27u;
            __vsf_test_btstack_ble.neg_dle_rx = 27u;
            __vsf_test_btstack_ble.neg_mtu = 23u;
            vsf_test_step("connected", "handle=0x%04x init_ci_us=%lu", (unsigned)__vsf_test_btstack_ble.con_handle,
                          (unsigned long)__vsf_test_btstack_ble.neg_ci_us);

            if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
                vsf_test_btstack_ble_server_on_connected(&__vsf_test_btstack_ble);
            } else {
                vsf_test_btstack_ble_client_on_connected(&__vsf_test_btstack_ble);
            }
        }
        break;

    case ATT_EVENT_MTU_EXCHANGE_COMPLETE: {
        uint16_t mtu = att_event_mtu_exchange_complete_get_MTU(packet);
        if (mtu > 0u) {
            __vsf_test_btstack_ble.neg_mtu = mtu;
        }
        break;
    }

    case HCI_EVENT_DISCONNECTION_COMPLETE:
        if (__vsf_test_btstack_ble.con_handle == HCI_CON_HANDLE_INVALID) {
            break;
        }
        __vsf_test_btstack_ble.con_handle = HCI_CON_HANDLE_INVALID;
        __vsf_test_btstack_ble.tx_stopped = true;
        if (__vsf_test_btstack_ble.stats.tx_end_us == 0ULL) {
            __vsf_test_btstack_ble.stats.tx_end_us = vsf_test_uptime_us();
        }
        btstack_run_loop_remove_timer(&__vsf_test_btstack_ble.step_timer);
        if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
            gap_advertisements_enable(0);
        } else {
            gatt_client_stop_listening_for_characteristic_value_updates(&__vsf_test_btstack_ble.notif_reg);
        }
        vsf_test_step("disconnected", "tx_pkts=%llu rx_pkts=%llu seq_err=%llu",
                      (unsigned long long)__vsf_test_btstack_ble.stats.tx_pkts,
                      (unsigned long long)__vsf_test_btstack_ble.stats.rx_pkts,
                      (unsigned long long)(__vsf_test_btstack_ble.stats.seq_err +
                                           __vsf_test_btstack_ble.stats.payload_err));
        __vsf_test_btstack_ble_emit_metrics_and_check();
        vsf_test_btstack_perf_halt(&__vsf_test_btstack_ble.perf);
        break;

    default:
        if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) {
            vsf_test_btstack_ble_client_handle_event(&__vsf_test_btstack_ble, event, packet);
        }
        break;
    }
}

static void __vsf_test_btstack_ble_eda(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    if (evt != VSF_EVT_INIT) {
        return;
    }
    vsf_test_btstack_perf_hci_init(&__vsf_test_btstack_ble.perf);
    l2cap_init();
    sm_init();

    le_connection_parameter_range_t range = {
        .le_conn_interval_min = 2u,
        .le_conn_interval_max = 3200u,
        .le_conn_latency_min = 0u,
        .le_conn_latency_max = 500u,
        .le_supervision_timeout_min = 10u,
        .le_supervision_timeout_max = 3200u,
    };
    gap_set_connection_parameter_range(&range);

    if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
        vsf_test_btstack_ble_server_init(&__vsf_test_btstack_ble, &__vsf_test_btstack_ble_packet_handler);
    } else {
        vsf_test_btstack_ble_client_init();
    }
    __vsf_test_btstack_ble.perf.hci_evt_reg.callback = &__vsf_test_btstack_ble_packet_handler;
    hci_add_event_handler(&__vsf_test_btstack_ble.perf.hci_evt_reg);
    hci_power_control(HCI_POWER_ON);
    vsf_eda_return();
}

#endif /* ENABLE_BLE && ENABLE_LE_PERIPHERAL && ENABLE_LE_CENTRAL */

static void __vsf_test_btstack_ble_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);

#if !defined(ENABLE_BLE) || !defined(ENABLE_LE_PERIPHERAL) || !defined(ENABLE_LE_CENTRAL)
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
    vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "ble_roles_disabled");
#else
    static const char *const phy_names[] = { "1m", "2m" };
    vsf_test_btstack_perf_base_cfg_t base;
    if (!vsf_test_btstack_perf_parse_base(inst, &base)) {
        return;
    }
    int phy_idx = vsf_test_btstack_param_enum("phy", "1m", phy_names, 2u, "1m|2m");
    if (phy_idx < 0) {
        return;
    }

    long ci_units = vsf_test_btstack_param_clamp("ci_units", (long)VSF_TEST_BTSTACK_BLE_DEFAULT_CI_UNITS, 2L, 3200L);
    long pkt_len = vsf_test_btstack_param_clamp("pkt_len", (long)VSF_TEST_BTSTACK_BLE_DEFAULT_PKT_LEN,
                                                (long)VSF_TEST_BTSTACK_BLE_MIN_PKT_LEN,
                                                (long)VSF_TEST_BTSTACK_BLE_MAX_PKT_LEN);
    const char *adv_name = vsf_test_param_get("name", "VSF-BLE-PERF");

    memset(&__vsf_test_btstack_ble, 0, sizeof(__vsf_test_btstack_ble));
    vsf_test_btstack_perf_stats_reset(&__vsf_test_btstack_ble.stats);
    __vsf_test_btstack_ble.perf.tc = tc;
    __vsf_test_btstack_ble.perf.vt_inst = base.vt_inst;
    __vsf_test_btstack_ble.perf.transport = base.transport;
    __vsf_test_btstack_ble.role = base.role;
    __vsf_test_btstack_ble.dir = base.dir;
    __vsf_test_btstack_ble.req_ci_units = (uint16_t)ci_units;
    __vsf_test_btstack_ble.req_ci_us = (uint32_t)ci_units * 1250u;
    __vsf_test_btstack_ble.req_phy = (uint8_t)(phy_idx + 1);
    __vsf_test_btstack_ble.req_dle =
        (uint16_t)vsf_test_btstack_param_clamp("dle", (long)VSF_TEST_BTSTACK_BLE_DEFAULT_DLE, 27L, 251L);
    __vsf_test_btstack_ble.req_pkt_len = (uint16_t)pkt_len;
    __vsf_test_btstack_ble.eff_pkt_len = (uint16_t)pkt_len;
    __vsf_test_btstack_ble.dur_ms = base.dur_ms;
    __vsf_test_btstack_ble.con_handle = HCI_CON_HANDLE_INVALID;
    __vsf_test_btstack_ble.ci_status = 0xFFu;
    __vsf_test_btstack_ble.neg_phy = 1u;
    __vsf_test_btstack_ble.neg_mtu = 23u;
    __vsf_test_btstack_ble.neg_dle_tx = 27u;
    __vsf_test_btstack_ble.neg_dle_rx = 27u;
    __vsf_test_btstack_ble.tx_enabled = base.tx_enabled;
    __vsf_test_btstack_ble.rx_enabled = base.rx_enabled;
    memcpy(__vsf_test_btstack_ble.peer_addr, base.peer_addr, sizeof(base.peer_addr));
    snprintf(__vsf_test_btstack_ble.adv_name, sizeof(__vsf_test_btstack_ble.adv_name), "%s",
             (adv_name != NULL) ? adv_name : "VSF-BLE-PERF");

    vsf_test_btstack_perf_start_eda(&__vsf_test_btstack_ble.perf, &__vsf_test_btstack_ble_eda);
#endif
}

static void __vsf_test_btstack_ble_teardown(vsf_test_ctx_t *tc, const void *inst)
{
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)
    btstack_run_loop_remove_timer(&__vsf_test_btstack_ble.step_timer);
    if (__vsf_test_btstack_ble.perf.hci_inited) {
        gatt_client_stop_listening_for_characteristic_value_updates(&__vsf_test_btstack_ble.notif_reg);
        gap_advertisements_enable(0);
        gap_stop_scan();
        hci_remove_event_handler(&__vsf_test_btstack_ble.perf.hci_evt_reg);
        hci_close();
        if (__vsf_test_btstack_ble.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
            att_server_deinit();
        }
        sm_deinit();
        l2cap_deinit();
        __vsf_test_btstack_ble.perf.hci_inited = false;
    }
    __vsf_test_btstack_ble.perf.done = true;
#endif
}

#endif
