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

#include "vsf_test_btstack_bredr_perf.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_BTSTACK_BREDR_PSM             0x1001u
#define VSF_TEST_BTSTACK_BREDR_RFCOMM_CH       1u
#define VSF_TEST_BTSTACK_BREDR_DEFAULT_PKT_LEN 672u
#define VSF_TEST_BTSTACK_BREDR_MIN_PKT_LEN     16u
#define VSF_TEST_BTSTACK_BREDR_MAX_PKT_LEN     1000u
#define VSF_TEST_BTSTACK_BREDR_SETTLE_MS       120u
#define VSF_TEST_BTSTACK_BREDR_TIMEOUT_MS      90000u
#define VSF_TEST_BTSTACK_BREDR_TX_BURST        16u

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_bredr_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_btstack_bredr_teardown(vsf_test_ctx_t *tc, const void *inst);

#ifdef ENABLE_CLASSIC
static void __vsf_test_btstack_bredr_eda(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_btstack_bredr_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                    uint16_t size);
static void __vsf_test_btstack_bredr_on_tx_yield_timer(btstack_timer_source_t *ts);
#endif

/*============================ LOCAL & GLOBAL VARIABLES ======================*/

#ifdef ENABLE_CLASSIC
static vsf_test_btstack_bredr_state_t __vsf_test_btstack_bredr;
#endif

const vsf_test_suite_t vsf_test_btstack_bredr_perf_suite = {
    .name = "btstack_bredr_perf",
    .tags = "bt,bredr,perf,l2,hil_2board",
    .cap_req = "btstack.hci",
    .exec_mode = VSF_TEST_EXEC_EDA,
    .case_count = 1u,
    .timeout_ms = VSF_TEST_BTSTACK_BREDR_TIMEOUT_MS,
    .run_fn = __vsf_test_btstack_bredr_run,
    .teardown = __vsf_test_btstack_bredr_teardown,
};

VSF_TEST_SUITE_REGISTER(vsf_test_btstack_bredr_perf_suite);

/*============================ IMPLEMENTATION ================================*/

#ifdef ENABLE_CLASSIC

static bool __vsf_test_btstack_bredr_is_l2cap(void)
{
    return __vsf_test_btstack_bredr.proto == VSF_TEST_BTSTACK_BREDR_PROTO_L2CAP;
}

static void __vsf_test_btstack_bredr_remove_timers(void)
{
    for (uint8_t i = 0u; i < VSF_TEST_BTSTACK_BREDR_MAX_LINKS; i++) {
        btstack_run_loop_remove_timer(&__vsf_test_btstack_bredr.links[i].phase_timer);
        btstack_run_loop_remove_timer(&__vsf_test_btstack_bredr.links[i].tx_yield_timer);
    }
}

vsf_test_btstack_bredr_state_t *vsf_test_btstack_bredr_get_state(void)
{
    return &__vsf_test_btstack_bredr;
}

void vsf_test_btstack_bredr_abort(const char *file, uint32_t line, const char *func, const char *expr, const char *expect,
                                  const char *actual)
{
    __vsf_test_btstack_bredr_remove_timers();
    vsf_test_btstack_perf_abort(&__vsf_test_btstack_bredr.perf, file, line, func, expr, expect, actual);
}

static vsf_test_btstack_bredr_link_t *__vsf_test_btstack_bredr_find_link(bool by_cid, uint16_t key)
{
    for (uint8_t i = 0u; i < VSF_TEST_BTSTACK_BREDR_MAX_LINKS; i++) {
        vsf_test_btstack_bredr_link_t *link = &__vsf_test_btstack_bredr.links[i];
        if (link->in_use && ((by_cid ? link->cid : (uint16_t)link->con_handle) == key)) {
            return link;
        }
    }
    return NULL;
}

static void __vsf_test_btstack_bredr_on_rx_data(vsf_test_btstack_bredr_link_t *link, const uint8_t *data, uint16_t size)
{
    if (!link->rx_enabled || (data == NULL) || (size == 0u)) {
        return;
    }
    if (__vsf_test_btstack_bredr_is_l2cap()) {
        vsf_test_btstack_perf_validate_frame(&link->stats, data, size);
        return;
    }
    /* RFCOMM is a byte stream; reassemble logical eff_pkt_len frames. */
    uint16_t frame_len = link->eff_pkt_len;
    if ((frame_len < 4u) || (frame_len > sizeof(link->rx_accum))) {
        return;
    }
    for (uint16_t offset = 0u; offset < size;) {
        uint16_t need = (uint16_t)(frame_len - link->rx_accum_len);
        uint16_t take = ((uint16_t)(size - offset) < need) ? (uint16_t)(size - offset) : need;
        memcpy(&link->rx_accum[link->rx_accum_len], &data[offset], take);
        link->rx_accum_len = (uint16_t)(link->rx_accum_len + take);
        offset = (uint16_t)(offset + take);
        if (link->rx_accum_len == frame_len) {
            vsf_test_btstack_perf_validate_frame(&link->stats, link->rx_accum, frame_len);
            link->rx_accum_len = 0u;
        }
    }
}

void vsf_test_btstack_bredr_disconnect_link(vsf_test_btstack_bredr_link_t *link)
{
    if (!link->closing && !link->closed && (link->cid != 0u)) {
        link->closing = true;
        (void)(__vsf_test_btstack_bredr_is_l2cap() ? l2cap_disconnect(link->cid) : rfcomm_disconnect(link->cid));
    }
}

void vsf_test_btstack_bredr_schedule_tx(vsf_test_btstack_bredr_link_t *link)
{
    if (link->tx_enabled && !link->tx_stopped && !link->closing && !link->closed &&
        (link->stage == VSF_TEST_BTSTACK_BREDR_STAGE_ACTIVE)) {
        (void)(__vsf_test_btstack_bredr_is_l2cap() ? l2cap_request_can_send_now_event(link->cid)
                                                   : rfcomm_request_can_send_now_event(link->cid));
    }
}

static void __vsf_test_btstack_bredr_try_send_burst(vsf_test_btstack_bredr_link_t *link)
{
    if (!link->tx_enabled || link->tx_stopped || link->closing || link->closed ||
        (link->stage != VSF_TEST_BTSTACK_BREDR_STAGE_ACTIVE) || link->in_tx_cb) {
        return;
    }

    bool is_l2cap = __vsf_test_btstack_bredr_is_l2cap();
    link->in_tx_cb = true;
    for (uint8_t n = 0u;
         !link->tx_stopped && (n < __vsf_test_btstack_bredr.tx_burst) &&
         (is_l2cap ? l2cap_can_send_packet_now(link->cid) : rfcomm_can_send_packet_now(link->cid));
         n++) {
        vsf_test_btstack_perf_fill_pkt(__vsf_test_btstack_bredr.tx_pkt_buf, link->eff_pkt_len, link->stats.tx_seq);
        uint8_t err = is_l2cap ? l2cap_send(link->cid, __vsf_test_btstack_bredr.tx_pkt_buf, link->eff_pkt_len)
                               : rfcomm_send(link->cid, __vsf_test_btstack_bredr.tx_pkt_buf, link->eff_pkt_len);
        if (err != ERROR_CODE_SUCCESS) {
            break;
        }
        vsf_test_btstack_perf_on_tx_sent(&link->stats, link->eff_pkt_len);
    }
    link->in_tx_cb = false;

    if (!link->tx_stopped) {
        if (!(is_l2cap ? l2cap_can_send_packet_now(link->cid) : rfcomm_can_send_packet_now(link->cid))) {
            (void)(is_l2cap ? l2cap_request_can_send_now_event(link->cid)
                            : rfcomm_request_can_send_now_event(link->cid));
        } else {
            vsf_test_btstack_arm_timer(&link->tx_yield_timer, &__vsf_test_btstack_bredr_on_tx_yield_timer, link, 0u);
        }
    }
}

static void __vsf_test_btstack_bredr_on_tx_yield_timer(btstack_timer_source_t *ts)
{
    vsf_test_btstack_bredr_link_t *link = btstack_run_loop_get_timer_context(ts);
    if ((link == NULL) || __vsf_test_btstack_bredr.perf.done || link->closed || link->tx_stopped ||
        (link->stage != VSF_TEST_BTSTACK_BREDR_STAGE_ACTIVE)) {
        return;
    }
    if (__vsf_test_btstack_bredr_is_l2cap() ? l2cap_can_send_packet_now(link->cid)
                                            : rfcomm_can_send_packet_now(link->cid)) {
        __vsf_test_btstack_bredr_try_send_burst(link);
    } else {
        vsf_test_btstack_bredr_schedule_tx(link);
    }
}

static void __vsf_test_btstack_bredr_link_open(hci_con_handle_t con_handle, const bd_addr_t addr, uint16_t cid,
                                               uint16_t mtu)
{
    vsf_test_btstack_bredr_link_t *link = NULL;
    for (uint8_t i = 0u; i < __vsf_test_btstack_bredr.target_links; i++) {
        if (!__vsf_test_btstack_bredr.links[i].in_use) {
            link = &__vsf_test_btstack_bredr.links[i];
            memset(link, 0, sizeof(*link));
            vsf_test_btstack_perf_stats_reset(&link->stats);
            link->in_use = true;
            link->slot_idx = i;
            break;
        }
    }
    if (link == NULL) {
        vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "alloc_link", "slot", "full");
        return;
    }

    link->con_handle = con_handle;
    memcpy(link->remote_addr, addr, 6u);
    link->cid = cid;
    link->mtu = mtu;
    link->eff_pkt_len = (__vsf_test_btstack_bredr.req_pkt_len <= mtu) ? __vsf_test_btstack_bredr.req_pkt_len : mtu;
    if (link->eff_pkt_len < 4u) {
        link->eff_pkt_len = 4u;
    }
    link->base_rate = (__vsf_test_btstack_bredr.rate == VSF_TEST_BTSTACK_BREDR_RATE_MIX_MULTI)
                          ? ((link->slot_idx == 0u) ? VSF_TEST_BTSTACK_BREDR_RATE_1M : VSF_TEST_BTSTACK_BREDR_RATE_3M)
                          : __vsf_test_btstack_bredr.rate;
    vsf_test_btstack_perf_dir_flags(__vsf_test_btstack_bredr.role, __vsf_test_btstack_bredr.dir, &link->tx_enabled,
                                    &link->rx_enabled);

    vsf_test_btstack_bredr_rate_t init_rate = (link->base_rate == VSF_TEST_BTSTACK_BREDR_RATE_MIX_SWITCH)
                                                  ? vsf_test_btstack_bredr_switch_rate(0u)
                                                  : link->base_rate;
    link->requested_mask = vsf_test_btstack_bredr_rate_to_hci_mask(init_rate);
    link->actual_mask = link->requested_mask;
    link->pkt_type_pending = true;
    link->rssi_pending = true;
    link->stage = VSF_TEST_BTSTACK_BREDR_STAGE_SETTLE;
    __vsf_test_btstack_bredr.opened_count++;

    vsf_test_btstack_bredr_pump_hci_cmds(&__vsf_test_btstack_bredr);
    vsf_test_btstack_arm_timer(&link->phase_timer, &vsf_test_btstack_bredr_on_phase_timer, link,
                               __vsf_test_btstack_bredr.settle_ms);
    vsf_test_step("link_open", "slot=%u handle=0x%04x cid=0x%04x mtu=%u eff_len=%u peer=%s", (unsigned)link->slot_idx,
                  (unsigned)con_handle, (unsigned)cid, (unsigned)mtu, (unsigned)link->eff_pkt_len,
                  bd_addr_to_str(link->remote_addr));
}

static void __vsf_test_btstack_bredr_emit_metrics_and_check(void)
{
    uint64_t agg_tx_pkts = 0ULL, agg_rx_pkts = 0ULL, agg_seq_err = 0ULL, agg_payload_err = 0ULL;
    vsf_test_btstack_perf_rates_t agg_rates = { 0 };
    vsf_test_btstack_iat_hist_t agg_iat;
    vsf_test_btstack_iat_reset(&agg_iat);
    uint16_t rep_mask = 0u, rep_mtu = 0u;
    int8_t rep_rssi = 0;

    for (uint8_t i = 0u; i < __vsf_test_btstack_bredr.target_links; i++) {
        const vsf_test_btstack_bredr_link_t *link = &__vsf_test_btstack_bredr.links[i];
        if (!link->in_use) {
            continue;
        }
        vsf_test_btstack_perf_rates_t rates;
        vsf_test_btstack_perf_calc_rates(&link->stats, __vsf_test_btstack_bredr.dur_ms, &rates);
        uint16_t mask = link->pkt_type_confirmed ? link->actual_mask : link->requested_mask;

        agg_tx_pkts += link->stats.tx_pkts;
        agg_rx_pkts += link->stats.rx_pkts;
        agg_seq_err += link->stats.seq_err;
        agg_payload_err += link->stats.payload_err;
        agg_rates.tx_kbps_x10 += rates.tx_kbps_x10;
        agg_rates.rx_kbps_x10 += rates.rx_kbps_x10;
        agg_rates.tx_hz_x10 += rates.tx_hz_x10;
        agg_rates.rx_hz_x10 += rates.rx_hz_x10;
        vsf_test_btstack_iat_merge(&agg_iat, &link->stats.rx_iat);
        rep_mask = mask;
        rep_mtu = link->mtu;
        if (link->rssi_valid) {
            rep_rssi = link->rssi;
        }

        if (__vsf_test_btstack_bredr.target_links > 1u) {
            char k[32];
            snprintf(k, sizeof(k), "link%u_tx_kbps", (unsigned)i);
            vsf_test_btstack_perf_emit_fixed10(k, rates.tx_kbps_x10, "kbps");
            snprintf(k, sizeof(k), "link%u_rx_kbps", (unsigned)i);
            vsf_test_btstack_perf_emit_fixed10(k, rates.rx_kbps_x10, "kbps");
            snprintf(k, sizeof(k), "link%u_mask", (unsigned)i);
            vsf_test_metric(k, "0x%04x", (unsigned)mask);
        }
        if (link->base_rate == VSF_TEST_BTSTACK_BREDR_RATE_MIX_SWITCH) {
            for (uint8_t p = 0u; p < VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES; p++) {
                char k[40];
                const char *rname = vsf_test_btstack_bredr_rate_name(vsf_test_btstack_bredr_switch_rate(p));
                snprintf(k, sizeof(k), "phase%u_%s_tx_kbps", (unsigned)p, rname);
                vsf_test_btstack_perf_emit_fixed10(
                    k, vsf_test_btstack_calc_kbps_x10(link->phase_tx_bytes[p], link->phase_dur_us[p]), "kbps");
                snprintf(k, sizeof(k), "phase%u_%s_rx_kbps", (unsigned)p, rname);
                vsf_test_btstack_perf_emit_fixed10(
                    k, vsf_test_btstack_calc_kbps_x10(link->phase_rx_bytes[p], link->phase_dur_us[p]), "kbps");
                snprintf(k, sizeof(k), "phase%u_%s_mask", (unsigned)p, rname);
                vsf_test_metric(k, "0x%04x", (unsigned)link->phase_mask[p]);
            }
        }
    }

    vsf_test_btstack_perf_emit_metrics(&agg_rates, &agg_iat, agg_tx_pkts, agg_rx_pkts, agg_seq_err, agg_payload_err);
    vsf_test_metric("pkt_type_mask", "0x%04x", (unsigned)rep_mask);
    vsf_test_metric("rssi", "%d unit=dBm", (int)rep_rssi);
    vsf_test_metric("mtu", "%u unit=bytes", (unsigned)rep_mtu);

    if ((agg_seq_err + agg_payload_err) != 0ULL) {
        vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "seq_err == 0", "0", "non_zero");
    } else if ((__vsf_test_btstack_bredr.role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) &&
               (__vsf_test_btstack_bredr.dir != VSF_TEST_BTSTACK_PERF_DIR_RX) && (agg_tx_pkts == 0ULL)) {
        vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "tx_pkts > 0", ">0", "0");
    } else if ((__vsf_test_btstack_bredr.role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) &&
               (__vsf_test_btstack_bredr.dir != VSF_TEST_BTSTACK_PERF_DIR_TX) && (agg_rx_pkts == 0ULL)) {
        vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "rx_pkts > 0", ">0", "0");
    } else if ((__vsf_test_btstack_bredr.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) &&
               (__vsf_test_btstack_bredr.dir != VSF_TEST_BTSTACK_PERF_DIR_RX) && (agg_rx_pkts == 0ULL)) {
        vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "server rx_pkts > 0", ">0", "0");
    }
}

static void __vsf_test_btstack_bredr_link_closed(vsf_test_btstack_bredr_link_t *link)
{
    if ((link == NULL) || link->closed) {
        return;
    }
    btstack_run_loop_remove_timer(&link->phase_timer);
    btstack_run_loop_remove_timer(&link->tx_yield_timer);
    link->tx_stopped = true;
    if (link->stats.tx_end_us == 0ULL) {
        link->stats.tx_end_us = vsf_test_uptime_us();
    }
    link->stage = VSF_TEST_BTSTACK_BREDR_STAGE_CLOSED;
    link->closed = true;
    __vsf_test_btstack_bredr.closed_count++;

    vsf_test_step("link_closed", "slot=%u tx_pkts=%llu rx_pkts=%llu seq_err=%llu", (unsigned)link->slot_idx,
                  (unsigned long long)link->stats.tx_pkts, (unsigned long long)link->stats.rx_pkts,
                  (unsigned long long)(link->stats.seq_err + link->stats.payload_err));

    if ((__vsf_test_btstack_bredr.closed_count >= __vsf_test_btstack_bredr.target_links) &&
        !__vsf_test_btstack_bredr.perf.halting && !__vsf_test_btstack_bredr.perf.done) {
        __vsf_test_btstack_bredr_emit_metrics_and_check();
        vsf_test_btstack_perf_halt(&__vsf_test_btstack_bredr.perf);
    }
}

static void __vsf_test_btstack_bredr_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                    uint16_t size)
{
    if ((packet == NULL) || __vsf_test_btstack_bredr.perf.done) {
        return;
    }
    if ((packet_type == L2CAP_DATA_PACKET) || (packet_type == RFCOMM_DATA_PACKET)) {
        vsf_test_btstack_bredr_link_t *link = __vsf_test_btstack_bredr_find_link(true, channel);
        if (link != NULL) {
            __vsf_test_btstack_bredr_on_rx_data(link, packet, size);
        }
        return;
    }
    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }

    uint8_t event = hci_event_packet_get_type(packet);
    if (vsf_test_btstack_bredr_server_handle_incoming(&__vsf_test_btstack_bredr, event, packet)) {
        return;
    }

    switch (event) {
    case BTSTACK_EVENT_STATE: {
        uint8_t st = btstack_event_state_get_state(packet);
        if (st == HCI_STATE_WORKING) {
            gap_local_bd_addr(__vsf_test_btstack_bredr.local_addr);
            if (__vsf_test_btstack_bredr.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
                vsf_test_btstack_bredr_server_on_ready(&__vsf_test_btstack_bredr);
            } else {
                vsf_test_btstack_bredr_client_on_ready(&__vsf_test_btstack_bredr,
                                                       &__vsf_test_btstack_bredr_packet_handler);
            }
        } else if ((st == HCI_STATE_OFF) && __vsf_test_btstack_bredr.perf.halting) {
            __vsf_test_btstack_bredr_remove_timers();
            vsf_test_btstack_perf_finish(&__vsf_test_btstack_bredr.perf, __vsf_test_btstack_bredr.perf.aborted
                                                                              ? VSF_TEST_RESULT_FAIL
                                                                              : VSF_TEST_RESULT_PASS);
        }
        break;
    }

    case HCI_EVENT_PIN_CODE_REQUEST: {
        bd_addr_t addr;
        hci_event_pin_code_request_get_bd_addr(packet, addr);
        (void)gap_pin_code_response(addr, "0000");
        break;
    }

    case HCI_EVENT_USER_CONFIRMATION_REQUEST: {
        bd_addr_t addr;
        hci_event_user_confirmation_request_get_bd_addr(packet, addr);
        (void)gap_ssp_confirmation_response(addr);
        break;
    }

    case HCI_EVENT_COMMAND_COMPLETE:
    case HCI_EVENT_COMMAND_STATUS:
        vsf_test_btstack_bredr_pump_hci_cmds(&__vsf_test_btstack_bredr);
        break;

    case HCI_EVENT_CONNECTION_PACKET_TYPE_CHANGED: {
        uint8_t status = hci_event_connection_packet_type_changed_get_status(packet);
        hci_con_handle_t handle = hci_event_connection_packet_type_changed_get_handle(packet);
        uint16_t pt = hci_event_connection_packet_type_changed_get_packet_types(packet);
        vsf_test_btstack_bredr_link_t *link = __vsf_test_btstack_bredr_find_link(false, (uint16_t)handle);
        if (link != NULL) {
            if (status == ERROR_CODE_SUCCESS) {
                link->actual_mask = pt;
                link->pkt_type_confirmed = true;
            }
            vsf_test_step("pkt_type_changed", "slot=%u handle=0x%04x status=0x%02x mask=0x%04x",
                          (unsigned)link->slot_idx, (unsigned)handle, (unsigned)status, (unsigned)pt);
        }
        break;
    }

    case GAP_EVENT_RSSI_MEASUREMENT: {
        hci_con_handle_t handle = gap_event_rssi_measurement_get_con_handle(packet);
        vsf_test_btstack_bredr_link_t *link = __vsf_test_btstack_bredr_find_link(false, (uint16_t)handle);
        if (link != NULL) {
            link->rssi = (int8_t)gap_event_rssi_measurement_get_rssi(packet);
            link->rssi_valid = true;
        }
        break;
    }

    case L2CAP_EVENT_CHANNEL_OPENED:
    case RFCOMM_EVENT_CHANNEL_OPENED: {
        bool is_l2cap = (event == L2CAP_EVENT_CHANNEL_OPENED);
        uint8_t status = is_l2cap ? l2cap_event_channel_opened_get_status(packet)
                                  : rfcomm_event_channel_opened_get_status(packet);
        if (status != ERROR_CODE_SUCCESS) {
            char act[12];
            snprintf(act, sizeof(act), "0x%02x", (unsigned)status);
            vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__,
                                         is_l2cap ? "l2cap_open == 0" : "rfcomm_open == 0", "0", act);
            return;
        }
        bd_addr_t addr;
        hci_con_handle_t handle = is_l2cap ? l2cap_event_channel_opened_get_handle(packet)
                                           : rfcomm_event_channel_opened_get_con_handle(packet);
        uint16_t cid = is_l2cap ? l2cap_event_channel_opened_get_local_cid(packet)
                                : rfcomm_event_channel_opened_get_rfcomm_cid(packet);
        uint16_t eff_mtu;
        if (is_l2cap) {
            l2cap_event_channel_opened_get_address(packet, addr);
            uint16_t lm = l2cap_event_channel_opened_get_local_mtu(packet);
            uint16_t rm = l2cap_event_channel_opened_get_remote_mtu(packet);
            eff_mtu = (lm < rm) ? lm : rm;
        } else {
            rfcomm_event_channel_opened_get_bd_addr(packet, addr);
            eff_mtu = rfcomm_event_channel_opened_get_max_frame_size(packet);
        }
        if (eff_mtu == 0u) {
            eff_mtu = is_l2cap ? VSF_TEST_BTSTACK_BREDR_L2CAP_MTU : 672u;
        }
        __vsf_test_btstack_bredr_link_open(handle, addr, cid, eff_mtu);
        break;
    }

    case L2CAP_EVENT_CAN_SEND_NOW:
    case RFCOMM_EVENT_CAN_SEND_NOW: {
        uint16_t cid = (event == L2CAP_EVENT_CAN_SEND_NOW) ? l2cap_event_can_send_now_get_local_cid(packet)
                                                           : rfcomm_event_can_send_now_get_rfcomm_cid(packet);
        vsf_test_btstack_bredr_link_t *link = __vsf_test_btstack_bredr_find_link(true, cid);
        if (link != NULL) {
            __vsf_test_btstack_bredr_try_send_burst(link);
        }
        break;
    }

    case L2CAP_EVENT_CHANNEL_CLOSED:
    case RFCOMM_EVENT_CHANNEL_CLOSED:
        __vsf_test_btstack_bredr_link_closed(__vsf_test_btstack_bredr_find_link(
            true, (event == L2CAP_EVENT_CHANNEL_CLOSED) ? l2cap_event_channel_closed_get_local_cid(packet)
                                                        : rfcomm_event_channel_closed_get_rfcomm_cid(packet)));
        break;

    default:
        break;
    }
}

static void __vsf_test_btstack_bredr_eda(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    if (evt != VSF_EVT_INIT) {
        return;
    }
    vsf_test_btstack_perf_hci_init(&__vsf_test_btstack_bredr.perf);
    hci_set_link_key_db(btstack_link_key_db_memory_instance());
    gap_set_local_name("VSF-BREDR-PERF");
    gap_set_security_level(LEVEL_0);
    gap_ssp_set_enable(1);
    gap_ssp_set_io_capability(SSP_IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    gap_ssp_set_authentication_requirement(SSP_IO_AUTHREQ_MITM_PROTECTION_NOT_REQUIRED_NO_BONDING);
    gap_ssp_set_auto_accept(1);
    l2cap_init();
#ifdef ENABLE_BLE
    sm_init();
#endif
    rfcomm_init();
    sdp_init();

    if (__vsf_test_btstack_bredr.role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) {
        vsf_test_btstack_bredr_server_init(&__vsf_test_btstack_bredr, &__vsf_test_btstack_bredr_packet_handler);
    } else {
        vsf_test_btstack_bredr_client_init();
    }
    __vsf_test_btstack_bredr.perf.hci_evt_reg.callback = &__vsf_test_btstack_bredr_packet_handler;
    hci_add_event_handler(&__vsf_test_btstack_bredr.perf.hci_evt_reg);
    hci_power_control(HCI_POWER_ON);
    vsf_eda_return();
}

#endif /* ENABLE_CLASSIC */

static void __vsf_test_btstack_bredr_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);

#ifndef ENABLE_CLASSIC
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
    vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "classic_disabled");
#else
    static const char *const proto_names[] = { "l2cap", "rfcomm" };
    static const char *const rate_names[] = { "1m", "2m", "3m", "mix_auto", "mix_switch", "mix_multi" };

    vsf_test_btstack_perf_base_cfg_t base;
    if (!vsf_test_btstack_perf_parse_base(inst, &base)) {
        return;
    }
    int proto_idx = vsf_test_btstack_param_enum("proto", "l2cap", proto_names, 2u, "l2cap|rfcomm");
    int rate_idx = (proto_idx >= 0) ? vsf_test_btstack_param_enum("rate", "mix_auto", rate_names, 6u,
                                                                  "1m|2m|3m|mix_auto|mix_switch|mix_multi")
                                    : -1;
    if (rate_idx < 0) {
        return;
    }

    vsf_test_btstack_bredr_rate_t rate = (vsf_test_btstack_bredr_rate_t)rate_idx;
    long links = (base.role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT)
                     ? 1L
                     : vsf_test_btstack_param_clamp("links", (rate == VSF_TEST_BTSTACK_BREDR_RATE_MIX_MULTI) ? 2L : 1L,
                                                    1L, (long)VSF_TEST_BTSTACK_BREDR_MAX_LINKS);

    memset(&__vsf_test_btstack_bredr, 0, sizeof(__vsf_test_btstack_bredr));
    __vsf_test_btstack_bredr.perf.tc = tc;
    __vsf_test_btstack_bredr.perf.vt_inst = base.vt_inst;
    __vsf_test_btstack_bredr.perf.transport = base.transport;
    __vsf_test_btstack_bredr.role = base.role;
    __vsf_test_btstack_bredr.proto = (vsf_test_btstack_bredr_proto_t)proto_idx;
    __vsf_test_btstack_bredr.rate = rate;
    __vsf_test_btstack_bredr.dir = base.dir;
    __vsf_test_btstack_bredr.psm = (uint16_t)vsf_test_param_get_int("psm", (long)VSF_TEST_BTSTACK_BREDR_PSM);
    __vsf_test_btstack_bredr.rfcomm_ch =
        (uint8_t)vsf_test_param_get_int("rfcomm_ch", (long)VSF_TEST_BTSTACK_BREDR_RFCOMM_CH);
    __vsf_test_btstack_bredr.req_pkt_len = (uint16_t)vsf_test_btstack_param_clamp(
        "pkt_len", (long)VSF_TEST_BTSTACK_BREDR_DEFAULT_PKT_LEN, (long)VSF_TEST_BTSTACK_BREDR_MIN_PKT_LEN,
        (long)VSF_TEST_BTSTACK_BREDR_MAX_PKT_LEN);
    __vsf_test_btstack_bredr.dur_ms = base.dur_ms;
    __vsf_test_btstack_bredr.settle_ms =
        (uint32_t)vsf_test_btstack_param_clamp("settle_ms", (long)VSF_TEST_BTSTACK_BREDR_SETTLE_MS, 20L, 60000L);
    __vsf_test_btstack_bredr.target_links = (uint8_t)links;
    __vsf_test_btstack_bredr.tx_burst =
        (uint8_t)vsf_test_btstack_param_clamp("tx_burst", (long)VSF_TEST_BTSTACK_BREDR_TX_BURST, 1L, 16L);
    memcpy(__vsf_test_btstack_bredr.peer_addr, base.peer_addr, sizeof(base.peer_addr));

    vsf_test_btstack_perf_start_eda(&__vsf_test_btstack_bredr.perf, &__vsf_test_btstack_bredr_eda);
#endif
}

static void __vsf_test_btstack_bredr_teardown(vsf_test_ctx_t *tc, const void *inst)
{
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
#ifdef ENABLE_CLASSIC
    __vsf_test_btstack_bredr_remove_timers();
    if (__vsf_test_btstack_bredr.perf.hci_inited) {
        hci_remove_event_handler(&__vsf_test_btstack_bredr.perf.hci_evt_reg);
        hci_close();
        sdp_deinit();
        rfcomm_deinit();
#ifdef ENABLE_BLE
        sm_deinit();
#endif
        l2cap_deinit();
        __vsf_test_btstack_bredr.perf.hci_inited = false;
    }
    __vsf_test_btstack_bredr.perf.done = true;
#endif
}

#endif
