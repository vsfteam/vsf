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

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && \
    defined(ENABLE_CLASSIC)

#include <stdio.h>

/*============================ MACROS ========================================*/

#define VSF_TEST_BTSTACK_BREDR_DRAIN_MS        150u
#define VSF_TEST_BTSTACK_BREDR_DUPLEX_GRACE_MS 400u
/*
 * HCI_Change_Connection_Packet_Type (0x040F) uses active-low bits for EDR:
 * bit 1 (2-DH1), bit 2 (3-DH1), bit 8 (2-DH3), bit 9 (3-DH3),
 * bit 12 (2-DH5), bit 13 (3-DH5) => 0x3306 ("MAY NOT BE USED").
 */
#define VSF_TEST_BTSTACK_BREDR_EDR_INV_BITS    0x3306u

/*============================ PROTOTYPES ====================================*/

static bool __vsf_test_btstack_bredr_should_disconnect(const vsf_test_btstack_bredr_state_t *s);
static void __vsf_test_btstack_bredr_record_switch_phase(vsf_test_btstack_bredr_link_t *link, uint64_t now_us);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_test_btstack_bredr_rate_t __vsf_test_btstack_bredr_switch_seq[VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES] = {
    VSF_TEST_BTSTACK_BREDR_RATE_1M,
    VSF_TEST_BTSTACK_BREDR_RATE_2M,
    VSF_TEST_BTSTACK_BREDR_RATE_3M,
    VSF_TEST_BTSTACK_BREDR_RATE_1M,
};

/*============================ IMPLEMENTATION ================================*/

const char *vsf_test_btstack_bredr_rate_name(vsf_test_btstack_bredr_rate_t rate)
{
    static const char *const names[] = { "1m", "2m", "3m", "mix_auto", "mix_switch", "mix_multi" };
    return ((unsigned)rate < (unsigned)(sizeof(names) / sizeof(names[0]))) ? names[rate] : "unknown";
}

vsf_test_btstack_bredr_rate_t vsf_test_btstack_bredr_switch_rate(uint8_t phase_idx)
{
    return __vsf_test_btstack_bredr_switch_seq[phase_idx % VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES];
}

uint16_t vsf_test_btstack_bredr_rate_to_hci_mask(vsf_test_btstack_bredr_rate_t rate)
{
    uint16_t usable_active = (uint16_t)(hci_usable_acl_packet_types() ^ VSF_TEST_BTSTACK_BREDR_EDR_INV_BITS);
    if (usable_active == 0u) {
        usable_active = ACL_PACKET_TYPES_ALL;
    }

    uint16_t wanted_active = ACL_PACKET_TYPES_ALL;
    if (rate == VSF_TEST_BTSTACK_BREDR_RATE_1M) {
        wanted_active = ACL_PACKET_TYPES_BR;
    } else if (rate == VSF_TEST_BTSTACK_BREDR_RATE_2M) {
        wanted_active = (uint16_t)(ACL_PACKET_TYPES_BR | ACL_PACKET_TYPES_EDR2);
    } else if (rate == VSF_TEST_BTSTACK_BREDR_RATE_3M) {
        wanted_active = (uint16_t)(ACL_PACKET_TYPES_BR | ACL_PACKET_TYPES_EDR3);
    }

    uint16_t active = (uint16_t)(wanted_active & usable_active);
    if (active == 0u) {
        active = (uint16_t)(ACL_PACKET_TYPES_DM1 & usable_active);
    }
    return (uint16_t)(active ^ VSF_TEST_BTSTACK_BREDR_EDR_INV_BITS);
}

void vsf_test_btstack_bredr_pump_hci_cmds(vsf_test_btstack_bredr_state_t *s)
{
    if (s->perf.done || s->perf.halting) {
        return;
    }

    for (uint8_t i = 0u; i < VSF_TEST_BTSTACK_BREDR_MAX_LINKS; i++) {
        vsf_test_btstack_bredr_link_t *link = &s->links[i];
        if (!link->in_use || link->closed || (link->con_handle == HCI_CON_HANDLE_INVALID)) {
            continue;
        }
        if (link->pkt_type_pending) {
            if (hci_can_send_command_packet_now() &&
                (hci_send_cmd(&hci_change_connection_packet_type, link->con_handle, link->requested_mask) ==
                 ERROR_CODE_SUCCESS)) {
                link->pkt_type_pending = false;
            }
            return;
        }
        if (link->rssi_pending) {
            if (hci_can_send_command_packet_now() && (gap_read_rssi(link->con_handle) == ERROR_CODE_SUCCESS)) {
                link->rssi_pending = false;
            }
            return;
        }
    }
}

void vsf_test_btstack_bredr_client_init(void)
{
    gap_discoverable_control(0u);
    gap_connectable_control(1u);
}

void vsf_test_btstack_bredr_client_on_ready(vsf_test_btstack_bredr_state_t *s, btstack_packet_handler_t handler)
{
    char local_str[20];
    snprintf(local_str, sizeof(local_str), "%s", bd_addr_to_str(s->local_addr));
    vsf_test_step("connecting", "addr=%s peer=%s proto=%s", local_str, bd_addr_to_str(s->peer_addr),
                  (s->proto == VSF_TEST_BTSTACK_BREDR_PROTO_L2CAP) ? "l2cap" : "rfcomm");

    uint16_t out_cid = 0u;
    if (s->proto == VSF_TEST_BTSTACK_BREDR_PROTO_L2CAP) {
        if (l2cap_create_channel(handler, s->peer_addr, s->psm, VSF_TEST_BTSTACK_BREDR_L2CAP_MTU, &out_cid) !=
            ERROR_CODE_SUCCESS) {
            vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "l2cap_create_channel == 0", "0",
                                         "err");
        }
    } else if (rfcomm_create_channel(handler, s->peer_addr, s->rfcomm_ch, &out_cid) != ERROR_CODE_SUCCESS) {
        vsf_test_btstack_bredr_abort(__FILE__, (uint32_t)__LINE__, __func__, "rfcomm_create_channel == 0", "0", "err");
    }
}

static bool __vsf_test_btstack_bredr_should_disconnect(const vsf_test_btstack_bredr_state_t *s)
{
    return (s->role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT)
               ? ((s->dir == VSF_TEST_BTSTACK_PERF_DIR_TX) || (s->dir == VSF_TEST_BTSTACK_PERF_DIR_DUPLEX))
               : (s->dir == VSF_TEST_BTSTACK_PERF_DIR_RX);
}

static uint32_t __vsf_test_btstack_bredr_switch_slice_ms(const vsf_test_btstack_bredr_state_t *s)
{
    uint32_t slice_ms = s->dur_ms / VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES;
    return (slice_ms < 100u) ? 100u : slice_ms;
}

static void __vsf_test_btstack_bredr_record_switch_phase(vsf_test_btstack_bredr_link_t *link, uint64_t now_us)
{
    uint8_t p = link->phase_idx;
    if (p >= VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES) {
        return;
    }
    uint64_t dt_us = (now_us > link->phase_start_us) ? (now_us - link->phase_start_us) : 1ULL;
    uint64_t tx_b = link->stats.tx_bytes - link->phase_tx_bytes_base;
    uint64_t rx_b = link->stats.rx_bytes - link->phase_rx_bytes_base;
    link->phase_tx_bytes[p] = tx_b;
    link->phase_rx_bytes[p] = rx_b;
    link->phase_dur_us[p] = dt_us;
    link->phase_mask[p] = link->pkt_type_confirmed ? link->actual_mask : link->requested_mask;

    uint64_t tx_kbps_x10 = vsf_test_btstack_calc_kbps_x10(tx_b, dt_us);
    uint64_t rx_kbps_x10 = vsf_test_btstack_calc_kbps_x10(rx_b, dt_us);
    vsf_test_step("switch_phase", "slot=%u phase=%u rate=%s tx_kbps=%llu.%llu rx_kbps=%llu.%llu mask=0x%04x",
                  (unsigned)link->slot_idx, (unsigned)p,
                  vsf_test_btstack_bredr_rate_name(__vsf_test_btstack_bredr_switch_seq[p]),
                  (unsigned long long)(tx_kbps_x10 / 10ULL), (unsigned long long)(tx_kbps_x10 % 10ULL),
                  (unsigned long long)(rx_kbps_x10 / 10ULL), (unsigned long long)(rx_kbps_x10 % 10ULL),
                  (unsigned)link->phase_mask[p]);
}

void vsf_test_btstack_bredr_on_phase_timer(btstack_timer_source_t *ts)
{
    vsf_test_btstack_bredr_state_t *s = vsf_test_btstack_bredr_get_state();
    vsf_test_btstack_bredr_link_t *link = btstack_run_loop_get_timer_context(ts);
    if ((link == NULL) || s->perf.done || link->closed) {
        return;
    }

    vsf_test_btstack_bredr_pump_hci_cmds(s);
    uint64_t now_us = vsf_test_uptime_us();

    if (link->stage == VSF_TEST_BTSTACK_BREDR_STAGE_SETTLE) {
        link->stage = VSF_TEST_BTSTACK_BREDR_STAGE_ACTIVE;
        link->stats.tx_start_us = now_us;
        link->phase_idx = 0u;
        link->phase_start_us = now_us;
        link->phase_tx_bytes_base = link->stats.tx_bytes;
        link->phase_rx_bytes_base = link->stats.rx_bytes;

        vsf_test_step("measure_start", "slot=%u rate=%s mask=0x%04x eff_len=%u", (unsigned)link->slot_idx,
                      vsf_test_btstack_bredr_rate_name(link->base_rate),
                      (unsigned)(link->pkt_type_confirmed ? link->actual_mask : link->requested_mask),
                      (unsigned)link->eff_pkt_len);

        uint32_t next_ms = (link->base_rate == VSF_TEST_BTSTACK_BREDR_RATE_MIX_SWITCH)
                               ? __vsf_test_btstack_bredr_switch_slice_ms(s)
                               : s->dur_ms;
        vsf_test_btstack_arm_timer(&link->phase_timer, &vsf_test_btstack_bredr_on_phase_timer, link, next_ms);
        if (link->tx_enabled) {
            vsf_test_btstack_bredr_schedule_tx(link);
        }
        return;
    }

    if (link->stage == VSF_TEST_BTSTACK_BREDR_STAGE_ACTIVE) {
        if (link->base_rate == VSF_TEST_BTSTACK_BREDR_RATE_MIX_SWITCH) {
            __vsf_test_btstack_bredr_record_switch_phase(link, now_us);
            if ((link->phase_idx + 1u) < VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES) {
                link->phase_idx++;
                link->phase_start_us = now_us;
                link->phase_tx_bytes_base = link->stats.tx_bytes;
                link->phase_rx_bytes_base = link->stats.rx_bytes;
                link->requested_mask = vsf_test_btstack_bredr_rate_to_hci_mask(
                    __vsf_test_btstack_bredr_switch_seq[link->phase_idx]);
                link->pkt_type_confirmed = false;
                link->pkt_type_pending = true;
                vsf_test_btstack_bredr_pump_hci_cmds(s);
                vsf_test_btstack_arm_timer(&link->phase_timer, &vsf_test_btstack_bredr_on_phase_timer, link,
                                           __vsf_test_btstack_bredr_switch_slice_ms(s));
                return;
            }
        }

        link->tx_stopped = true;
        link->stats.tx_end_us = now_us;
        link->stage = VSF_TEST_BTSTACK_BREDR_STAGE_DRAIN;
        link->rssi_pending = true;
        vsf_test_btstack_bredr_pump_hci_cmds(s);

        if (__vsf_test_btstack_bredr_should_disconnect(s)) {
            uint32_t wait_ms = ((s->role == VSF_TEST_BTSTACK_PERF_ROLE_CLIENT) &&
                                (s->dir == VSF_TEST_BTSTACK_PERF_DIR_DUPLEX))
                                   ? VSF_TEST_BTSTACK_BREDR_DUPLEX_GRACE_MS
                                   : VSF_TEST_BTSTACK_BREDR_DRAIN_MS;
            vsf_test_btstack_arm_timer(&link->phase_timer, &vsf_test_btstack_bredr_on_phase_timer, link, wait_ms);
        }
        return;
    }

    if ((link->stage == VSF_TEST_BTSTACK_BREDR_STAGE_DRAIN) && __vsf_test_btstack_bredr_should_disconnect(s)) {
        vsf_test_btstack_bredr_disconnect_link(link);
    }
}

#else
typedef int __vsf_test_btstack_bredr_client_unused_t;
#endif
