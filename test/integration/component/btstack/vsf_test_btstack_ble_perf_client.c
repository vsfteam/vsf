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

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED) && \
    defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)

#include <stdio.h>
#include <string.h>

/*============================ TYPES =========================================*/

typedef struct vsf_test_btstack_ble_cstage_cfg_t {
    uint32_t timeout_ms;
    vsf_test_btstack_ble_cstage_t next_on_timeout;
    bool need_hci_cmd;
} vsf_test_btstack_ble_cstage_cfg_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_ble_client_advance(vsf_test_btstack_ble_state_t *s,
                                                  vsf_test_btstack_ble_cstage_t next_stage);
static void __vsf_test_btstack_ble_gatt_cb(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void __vsf_test_btstack_ble_on_wwr_can_send(void *context);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_test_btstack_ble_cstage_cfg_t __vsf_test_btstack_ble_cstage_tbl[] = {
    [VSF_TEST_BTSTACK_BLE_C_SET_DLE] = { 600u, VSF_TEST_BTSTACK_BLE_C_SET_PHY, true },
    [VSF_TEST_BTSTACK_BLE_C_SET_PHY] = { 600u, VSF_TEST_BTSTACK_BLE_C_SET_CI, true },
    [VSF_TEST_BTSTACK_BLE_C_SET_CI] = { 1500u, VSF_TEST_BTSTACK_BLE_C_SEND_START, false },
    [VSF_TEST_BTSTACK_BLE_C_ACTIVE] = { 0u, VSF_TEST_BTSTACK_BLE_C_DRAIN, false },
    [VSF_TEST_BTSTACK_BLE_C_DRAIN] = { VSF_TEST_BTSTACK_BLE_DRAIN_MS, VSF_TEST_BTSTACK_BLE_C_SEND_STOP, false },
    [VSF_TEST_BTSTACK_BLE_C_SEND_STOP] = { 1500u, VSF_TEST_BTSTACK_BLE_C_DISCONNECTING, false },
};

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_btstack_ble_on_wwr_can_send(void *context)
{
    vsf_test_btstack_ble_state_t *s = (vsf_test_btstack_ble_state_t *)context;
    if ((s == NULL) || s->perf.done || s->tx_stopped || !s->tx_enabled || (s->con_handle == HCI_CON_HANDLE_INVALID) ||
        (s->cstage != VSF_TEST_BTSTACK_BLE_C_ACTIVE)) {
        return;
    }

    vsf_test_btstack_perf_fill_pkt(s->tx_pkt_buf, s->eff_pkt_len, s->stats.tx_seq);
    if (gatt_client_write_value_of_characteristic_without_response(
            s->con_handle, s->wwr_char.value_handle, s->eff_pkt_len, s->tx_pkt_buf) == ERROR_CODE_SUCCESS) {
        vsf_test_btstack_perf_on_tx_sent(&s->stats, s->eff_pkt_len);
    }
    if (!s->tx_stopped) {
        (void)gatt_client_request_to_write_without_response(&s->wwr_req, s->con_handle);
    }
}

static void __vsf_test_btstack_ble_pump_client_cmd(vsf_test_btstack_ble_state_t *s)
{
    if (s->perf.done || !s->cmd_pending || (s->con_handle == HCI_CON_HANDLE_INVALID) ||
        !hci_can_send_command_packet_now()) {
        return;
    }

    uint8_t err = ERROR_CODE_UNKNOWN_HCI_COMMAND;
    if (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_DLE) {
        uint16_t octets = s->req_dle;
        err = hci_send_cmd(&hci_le_set_data_length, s->con_handle, octets, (octets <= 27u) ? 328u : 2120u);
    } else if (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_PHY) {
        err = hci_send_cmd(&hci_le_set_phy, s->con_handle, 0u, s->req_phy, s->req_phy, 0u);
    }
    if (err == ERROR_CODE_SUCCESS) {
        s->cmd_pending = false;
    }
}

static void __vsf_test_btstack_ble_send_ctrl(vsf_test_btstack_ble_state_t *s, uint8_t cmd)
{
    s->ctrl_tx_buf[0] = cmd;
    (void)gatt_client_write_value_of_characteristic(&__vsf_test_btstack_ble_gatt_cb, s->con_handle,
                                                    s->ctrl_char.value_handle, 1u, s->ctrl_tx_buf);
}

static void __vsf_test_btstack_ble_client_advance(vsf_test_btstack_ble_state_t *s,
                                                  vsf_test_btstack_ble_cstage_t next_stage)
{
    if (s->perf.done || (s->role != VSF_TEST_BTSTACK_PERF_ROLE_CLIENT)) {
        return;
    }
    btstack_run_loop_remove_timer(&s->step_timer);
    s->cmd_pending = false;
    s->cstage = next_stage;

    const vsf_test_btstack_ble_cstage_cfg_t *cfg =
        ((unsigned)next_stage < (unsigned)(sizeof(__vsf_test_btstack_ble_cstage_tbl) /
                                           sizeof(__vsf_test_btstack_ble_cstage_tbl[0])))
            ? &__vsf_test_btstack_ble_cstage_tbl[next_stage]
            : NULL;
    if ((cfg != NULL) && ((cfg->timeout_ms > 0u) || (next_stage == VSF_TEST_BTSTACK_BLE_C_ACTIVE))) {
        vsf_test_btstack_ble_arm_timer((next_stage == VSF_TEST_BTSTACK_BLE_C_ACTIVE) ? s->dur_ms : cfg->timeout_ms);
        s->cmd_pending = cfg->need_hci_cmd;
    }

    switch (next_stage) {
    case VSF_TEST_BTSTACK_BLE_C_SET_DLE:
    case VSF_TEST_BTSTACK_BLE_C_SET_PHY:
        __vsf_test_btstack_ble_pump_client_cmd(s);
        break;

    case VSF_TEST_BTSTACK_BLE_C_SET_CI:
        s->ci_status = 0xFFu;
        (void)gap_update_connection_parameters(s->con_handle, s->req_ci_units, s->req_ci_units, 0u, 200u);
        break;

    case VSF_TEST_BTSTACK_BLE_C_SEND_START: {
        uint16_t mtu = 0u;
        if (gatt_client_get_mtu(s->con_handle, &mtu) == ERROR_CODE_SUCCESS) {
            s->neg_mtu = mtu;
        }
        s->eff_pkt_len = vsf_test_btstack_ble_calc_eff_pkt_len(s, s->neg_mtu);
        __vsf_test_btstack_ble_send_ctrl(s, VSF_TEST_BTSTACK_BLE_CTRL_START);
        break;
    }

    case VSF_TEST_BTSTACK_BLE_C_ACTIVE:
        s->tx_stopped = false;
        s->stats.tx_start_us = vsf_test_uptime_us();
        s->stats.tx_end_us = 0ULL;
        vsf_test_step("measure_start", "role=client req_ci=%lu neg_ci=%lu ci_st=0x%02x phy=%uM mtu=%u eff_len=%u",
                      (unsigned long)s->req_ci_us, (unsigned long)s->neg_ci_us, (unsigned)s->ci_status,
                      (unsigned)s->neg_phy, (unsigned)s->neg_mtu, (unsigned)s->eff_pkt_len);
        if (s->tx_enabled) {
            s->wwr_req.callback = &__vsf_test_btstack_ble_on_wwr_can_send;
            s->wwr_req.context = s;
            (void)gatt_client_request_to_write_without_response(&s->wwr_req, s->con_handle);
        }
        break;

    case VSF_TEST_BTSTACK_BLE_C_DRAIN:
        s->tx_stopped = true;
        if (s->stats.tx_end_us == 0ULL) {
            s->stats.tx_end_us = vsf_test_uptime_us();
        }
        break;

    case VSF_TEST_BTSTACK_BLE_C_SEND_STOP:
        __vsf_test_btstack_ble_send_ctrl(s, VSF_TEST_BTSTACK_BLE_CTRL_STOP);
        break;

    case VSF_TEST_BTSTACK_BLE_C_DISCONNECTING:
        gatt_client_stop_listening_for_characteristic_value_updates(&s->notif_reg);
        if (s->con_handle != HCI_CON_HANDLE_INVALID) {
            (void)gap_disconnect(s->con_handle);
        }
        break;

    default:
        break;
    }
}

static void __vsf_test_btstack_ble_gatt_cb(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(size);
    vsf_test_btstack_ble_state_t *s = vsf_test_btstack_ble_get_state();
    if ((packet_type != HCI_EVENT_PACKET) || (packet == NULL) || s->perf.done) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
    case GATT_EVENT_SERVICE_QUERY_RESULT:
        gatt_event_service_query_result_get_service(packet, &s->svc);
        s->svc_found = true;
        break;

    case GATT_EVENT_CHARACTERISTIC_QUERY_RESULT: {
        gatt_client_characteristic_t ch;
        gatt_event_characteristic_query_result_get_characteristic(packet, &ch);
        struct {
            uint16_t uuid;
            gatt_client_characteristic_t *dst;
            bool *found;
        } map[] = {
            { VSF_TEST_BTSTACK_BLE_WWR_UUID16, &s->wwr_char, &s->wwr_found },
            { VSF_TEST_BTSTACK_BLE_NOTIFY_UUID16, &s->notify_char, &s->notify_found },
            { VSF_TEST_BTSTACK_BLE_CTRL_UUID16, &s->ctrl_char, &s->ctrl_found },
        };
        for (uint8_t i = 0u; i < 3u; i++) {
            if (ch.uuid16 == map[i].uuid) {
                *map[i].dst = ch;
                *map[i].found = true;
                break;
            }
        }
        break;
    }

    case GATT_EVENT_NOTIFICATION:
        if (s->rx_enabled &&
            ((s->cstage == VSF_TEST_BTSTACK_BLE_C_ACTIVE) || (s->cstage == VSF_TEST_BTSTACK_BLE_C_DRAIN))) {
            vsf_test_btstack_perf_validate_frame(&s->stats, gatt_event_notification_get_value(packet),
                                                 gatt_event_notification_get_value_length(packet));
        }
        break;

    case GATT_EVENT_QUERY_COMPLETE: {
        uint8_t status = gatt_event_query_complete_get_att_status(packet);
        if (status != ATT_ERROR_SUCCESS) {
            char act[12];
            snprintf(act, sizeof(act), "0x%02x", (unsigned)status);
            vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "att_status == 0", "0", act);
            return;
        }
        switch (s->cstage) {
        case VSF_TEST_BTSTACK_BLE_C_DISC_SVC:
            if (!s->svc_found) {
                vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "svc_found", "true", "false");
                return;
            }
            s->cstage = VSF_TEST_BTSTACK_BLE_C_DISC_CHAR;
            (void)gatt_client_discover_characteristics_for_service(&__vsf_test_btstack_ble_gatt_cb, s->con_handle,
                                                                   &s->svc);
            break;
        case VSF_TEST_BTSTACK_BLE_C_DISC_CHAR:
            if (!s->wwr_found || !s->notify_found || !s->ctrl_found) {
                vsf_test_btstack_ble_abort(__FILE__, (uint32_t)__LINE__, __func__, "chars_found", "true", "false");
                return;
            }
            if (s->rx_enabled) {
                s->cstage = VSF_TEST_BTSTACK_BLE_C_ENABLE_NOTIFY;
                gatt_client_listen_for_characteristic_value_updates(&s->notif_reg, &__vsf_test_btstack_ble_gatt_cb,
                                                                   s->con_handle, &s->notify_char);
                (void)gatt_client_write_client_characteristic_configuration(
                    &__vsf_test_btstack_ble_gatt_cb, s->con_handle, &s->notify_char,
                    GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
            } else {
                __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SET_DLE);
            }
            break;
        case VSF_TEST_BTSTACK_BLE_C_ENABLE_NOTIFY:
            __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SET_DLE);
            break;
        case VSF_TEST_BTSTACK_BLE_C_SEND_START:
            __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_ACTIVE);
            break;
        case VSF_TEST_BTSTACK_BLE_C_SEND_STOP:
            __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_DISCONNECTING);
            break;
        default:
            break;
        }
        break;
    }

    default:
        break;
    }
}

void vsf_test_btstack_ble_client_init(void)
{
    gap_set_connection_parameters(0x0060u, 0x0060u, 6u, 12u, 0u, 200u, 0u, 0x0010u);
    gatt_client_init();
}

void vsf_test_btstack_ble_client_on_ready(vsf_test_btstack_ble_state_t *s)
{
    s->cstage = VSF_TEST_BTSTACK_BLE_C_SCANNING;
    gap_set_scan_parameters(1u, 0x0030u, 0x0030u);
    gap_start_scan();
    vsf_test_step("scanning", "addr=%s peer=%s", bd_addr_to_str(s->local_addr), bd_addr_to_str(s->peer_addr));
}

void vsf_test_btstack_ble_client_on_connected(vsf_test_btstack_ble_state_t *s)
{
    s->cstage = VSF_TEST_BTSTACK_BLE_C_DISC_SVC;
    (void)gatt_client_discover_primary_services_by_uuid16(&__vsf_test_btstack_ble_gatt_cb, s->con_handle,
                                                          VSF_TEST_BTSTACK_BLE_SVC_UUID16);
}

void vsf_test_btstack_ble_client_on_timer(vsf_test_btstack_ble_state_t *s)
{
    if ((s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_CI) && (s->ci_status == 0xFFu)) {
        s->ci_status = (s->neg_ci_units == s->req_ci_units) ? 0x00u : 0xFEu;
    }
    if ((unsigned)s->cstage <
        (unsigned)(sizeof(__vsf_test_btstack_ble_cstage_tbl) / sizeof(__vsf_test_btstack_ble_cstage_tbl[0]))) {
        vsf_test_btstack_ble_cstage_t next = __vsf_test_btstack_ble_cstage_tbl[s->cstage].next_on_timeout;
        if (next != VSF_TEST_BTSTACK_BLE_C_IDLE) {
            __vsf_test_btstack_ble_client_advance(s, next);
        }
    }
}

void vsf_test_btstack_ble_client_handle_event(vsf_test_btstack_ble_state_t *s, uint8_t event, uint8_t *packet)
{
    switch (event) {
    case GAP_EVENT_ADVERTISING_REPORT:
        if (s->cstage == VSF_TEST_BTSTACK_BLE_C_SCANNING) {
            bd_addr_t addr;
            gap_event_advertising_report_get_address(packet, addr);
            if (memcmp(addr, s->peer_addr, 6u) == 0) {
                uint8_t addr_type = gap_event_advertising_report_get_address_type(packet);
                s->scan_rssi = (int8_t)gap_event_advertising_report_get_rssi(packet);
                gap_stop_scan();
                vsf_test_step("scan_hit", "addr=%s rssi=%d", bd_addr_to_str(addr), (int)s->scan_rssi);
                s->cstage = VSF_TEST_BTSTACK_BLE_C_CONNECTING;
                (void)gap_connect(addr, (bd_addr_type_t)addr_type);
            }
        }
        break;

    case HCI_EVENT_COMMAND_COMPLETE: {
        uint16_t opcode = hci_event_command_complete_get_command_opcode(packet);
        uint8_t status = hci_event_command_complete_get_return_parameters(packet)[0];
        if ((s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_DLE) && (opcode == hci_le_set_data_length.opcode)) {
            if (status != ERROR_CODE_SUCCESS) {
                __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SET_PHY);
            } else {
                vsf_test_btstack_ble_arm_timer(250u);
            }
        } else {
            __vsf_test_btstack_ble_pump_client_cmd(s);
        }
        break;
    }

    case HCI_EVENT_COMMAND_STATUS: {
        uint16_t opcode = hci_event_command_status_get_command_opcode(packet);
        uint8_t status = hci_event_command_status_get_status(packet);
        if ((status != ERROR_CODE_SUCCESS) && (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_PHY) &&
            (opcode == hci_le_set_phy.opcode)) {
            vsf_test_step("phy_rejected", "status=0x%02x", (unsigned)status);
            __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SET_CI);
        } else if ((status != ERROR_CODE_SUCCESS) && (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_CI) &&
                   (opcode == hci_le_connection_update.opcode)) {
            s->ci_status = status;
            vsf_test_step("ci_cmd_rejected", "status=0x%02x req_ci_us=%lu", (unsigned)status,
                          (unsigned long)s->req_ci_us);
            __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SEND_START);
        } else {
            __vsf_test_btstack_ble_pump_client_cmd(s);
        }
        break;
    }

    case HCI_EVENT_LE_META: {
        uint8_t sub = hci_event_le_meta_get_subevent_code(packet);
        if ((sub == HCI_SUBEVENT_LE_DATA_LENGTH_CHANGE) &&
            (hci_subevent_le_data_length_change_get_connection_handle(packet) == s->con_handle)) {
            s->neg_dle_tx = hci_subevent_le_data_length_change_get_max_tx_octets(packet);
            s->neg_dle_rx = hci_subevent_le_data_length_change_get_max_rx_octets(packet);
            vsf_test_step("dle_updated", "tx=%u rx=%u", (unsigned)s->neg_dle_tx, (unsigned)s->neg_dle_rx);
            if (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_DLE) {
                __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SET_PHY);
            }
        } else if ((sub == HCI_SUBEVENT_LE_PHY_UPDATE_COMPLETE) &&
                   (hci_subevent_le_phy_update_complete_get_connection_handle(packet) == s->con_handle)) {
            uint8_t status = hci_subevent_le_phy_update_complete_get_status(packet);
            if (status == ERROR_CODE_SUCCESS) {
                s->neg_phy = hci_subevent_le_phy_update_complete_get_tx_phy(packet);
            }
            vsf_test_step("phy_updated", "status=0x%02x phy=%uM", (unsigned)status, (unsigned)s->neg_phy);
            if (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_PHY) {
                __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SET_CI);
            }
        } else if ((sub == HCI_SUBEVENT_LE_CONNECTION_UPDATE_COMPLETE) &&
                   (hci_subevent_le_connection_update_complete_get_connection_handle(packet) == s->con_handle)) {
            uint8_t status = hci_subevent_le_connection_update_complete_get_status(packet);
            uint16_t ci = hci_subevent_le_connection_update_complete_get_conn_interval(packet);
            s->ci_status = status;
            if (status == ERROR_CODE_SUCCESS) {
                s->neg_ci_units = ci;
                s->neg_ci_us = (uint32_t)ci * 1250u;
            }
            vsf_test_step("ci_updated", "status=0x%02x req_ci_us=%lu neg_ci_us=%lu", (unsigned)status,
                          (unsigned long)s->req_ci_us, (unsigned long)s->neg_ci_us);
            if (s->cstage == VSF_TEST_BTSTACK_BLE_C_SET_CI) {
                __vsf_test_btstack_ble_client_advance(s, VSF_TEST_BTSTACK_BLE_C_SEND_START);
            }
        }
        break;
    }

    default:
        break;
    }
}

#else
typedef int __vsf_test_btstack_ble_client_unused_t;
#endif
