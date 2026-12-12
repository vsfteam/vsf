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

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static uint8_t __vsf_test_btstack_ble_build_adv(uint8_t *buf, const char *name);
static void __vsf_test_btstack_ble_on_notify_can_send(void *context);
static uint16_t __vsf_test_btstack_ble_att_read(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset,
                                                uint8_t *buffer, uint16_t buffer_size);
static int __vsf_test_btstack_ble_att_write(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode,
                                            uint16_t offset, uint8_t *buffer, uint16_t buffer_size);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static uint8_t __vsf_test_btstack_ble_build_adv(uint8_t *buf, const char *name)
{
    uint8_t pos = 0u;
    buf[pos++] = 2u;
    buf[pos++] = BLUETOOTH_DATA_TYPE_FLAGS;
    buf[pos++] = 0x06u;

    buf[pos++] = 3u;
    buf[pos++] = BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS;
    little_endian_store_16(buf, pos, VSF_TEST_BTSTACK_BLE_SVC_UUID16);
    pos += 2u;

    size_t name_len = strlen(name);
    if (pos + 2u + name_len > 31u) {
        name_len = 31u - pos - 2u;
    }
    buf[pos++] = (uint8_t)(1u + name_len);
    buf[pos++] = BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME;
    memcpy(&buf[pos], name, name_len);
    return (uint8_t)(pos + name_len);
}

static void __vsf_test_btstack_ble_on_notify_can_send(void *context)
{
    vsf_test_btstack_ble_state_t *s = (vsf_test_btstack_ble_state_t *)context;
    if ((s == NULL) || s->perf.done || s->tx_stopped || !s->tx_enabled || (s->con_handle == HCI_CON_HANDLE_INVALID) ||
        !s->notify_enabled || (s->sstage != VSF_TEST_BTSTACK_BLE_S_ACTIVE)) {
        return;
    }

    vsf_test_btstack_perf_fill_pkt(s->tx_pkt_buf, s->eff_pkt_len, s->stats.tx_seq);
    if (att_server_notify(s->con_handle, s->notify_val_handle, s->tx_pkt_buf, s->eff_pkt_len) == ERROR_CODE_SUCCESS) {
        vsf_test_btstack_perf_on_tx_sent(&s->stats, s->eff_pkt_len);
    }
    if (!s->tx_stopped) {
        (void)att_server_request_to_send_notification(&s->notify_req, s->con_handle);
    }
}

static uint16_t __vsf_test_btstack_ble_att_read(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset,
                                                uint8_t *buffer, uint16_t buffer_size)
{
    VSF_UNUSED_PARAM(con_handle);
    vsf_test_btstack_ble_state_t *s = vsf_test_btstack_ble_get_state();
    if (att_handle == s->ctrl_val_handle) {
        return att_read_callback_handle_blob(&s->ctrl_val, 1u, offset, buffer, buffer_size);
    }
    return 0u;
}

static int __vsf_test_btstack_ble_att_write(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode,
                                            uint16_t offset, uint8_t *buffer, uint16_t buffer_size)
{
    VSF_UNUSED_PARAM(transaction_mode);
    VSF_UNUSED_PARAM(offset);

    vsf_test_btstack_ble_state_t *s = vsf_test_btstack_ble_get_state();
    if (att_handle == s->wwr_val_handle) {
        if (s->rx_enabled &&
            ((s->sstage == VSF_TEST_BTSTACK_BLE_S_ACTIVE) || (s->sstage == VSF_TEST_BTSTACK_BLE_S_DRAIN))) {
            vsf_test_btstack_perf_validate_frame(&s->stats, buffer, buffer_size);
        }
        return 0;
    }

    if (att_handle == s->notify_cccd_handle) {
        uint16_t cccd = (buffer_size >= 2u) ? little_endian_read_16(buffer, 0) : 0u;
        s->notify_enabled = ((cccd & GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION) != 0u);
        return 0;
    }

    if (att_handle == s->ctrl_val_handle) {
        uint8_t cmd = (buffer_size >= 1u) ? buffer[0] : 0u;
        s->ctrl_val = cmd;
        if (cmd == VSF_TEST_BTSTACK_BLE_CTRL_START) {
            uint16_t mtu = att_server_get_mtu(con_handle);
            if (mtu > 0u) {
                s->neg_mtu = mtu;
            }
            s->eff_pkt_len = vsf_test_btstack_ble_calc_eff_pkt_len(s, s->neg_mtu);
            s->sstage = VSF_TEST_BTSTACK_BLE_S_ACTIVE;
            s->tx_stopped = false;
            s->stats.tx_start_us = vsf_test_uptime_us();
            s->stats.tx_end_us = 0ULL;
            vsf_test_btstack_ble_arm_timer(s->dur_ms + 8000u);
            vsf_test_step("measure_start", "role=server ci_us=%lu phy=%uM mtu=%u eff_len=%u",
                          (unsigned long)s->neg_ci_us, (unsigned)s->neg_phy, (unsigned)s->neg_mtu,
                          (unsigned)s->eff_pkt_len);
            if (s->tx_enabled && s->notify_enabled) {
                s->notify_req.callback = &__vsf_test_btstack_ble_on_notify_can_send;
                s->notify_req.context = s;
                (void)att_server_request_to_send_notification(&s->notify_req, con_handle);
            }
        } else if (cmd == VSF_TEST_BTSTACK_BLE_CTRL_STOP) {
            s->tx_stopped = true;
            if (s->stats.tx_end_us == 0ULL) {
                s->stats.tx_end_us = vsf_test_uptime_us();
            }
            s->sstage = VSF_TEST_BTSTACK_BLE_S_DRAIN;
            vsf_test_btstack_ble_arm_timer(2000u);
        }
        return 0;
    }

    return ATT_ERROR_ATTRIBUTE_NOT_FOUND;
}

void vsf_test_btstack_ble_server_init(vsf_test_btstack_ble_state_t *s, btstack_packet_handler_t handler)
{
    att_db_util_init();
    uint16_t svc_h = att_db_util_add_service_uuid16(VSF_TEST_BTSTACK_BLE_SVC_UUID16);
    uint8_t init_val[4] = { 0u };
    s->wwr_val_handle = att_db_util_add_characteristic_uuid16(
        VSF_TEST_BTSTACK_BLE_WWR_UUID16, ATT_PROPERTY_WRITE_WITHOUT_RESPONSE | ATT_PROPERTY_DYNAMIC, ATT_SECURITY_NONE,
        ATT_SECURITY_NONE, init_val, sizeof(init_val));
    s->notify_val_handle = att_db_util_add_characteristic_uuid16(
        VSF_TEST_BTSTACK_BLE_NOTIFY_UUID16, ATT_PROPERTY_READ | ATT_PROPERTY_NOTIFY | ATT_PROPERTY_DYNAMIC,
        ATT_SECURITY_NONE, ATT_SECURITY_NONE, init_val, sizeof(init_val));
    s->ctrl_val_handle = att_db_util_add_characteristic_uuid16(
        VSF_TEST_BTSTACK_BLE_CTRL_UUID16, ATT_PROPERTY_READ | ATT_PROPERTY_WRITE | ATT_PROPERTY_DYNAMIC,
        ATT_SECURITY_NONE, ATT_SECURITY_NONE, init_val, sizeof(init_val));

    att_server_init(att_db_util_get_address(), &__vsf_test_btstack_ble_att_read, &__vsf_test_btstack_ble_att_write);
    s->notify_cccd_handle = gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(
        svc_h, 0xFFFFu, VSF_TEST_BTSTACK_BLE_NOTIFY_UUID16);
    att_server_register_packet_handler(handler);
}

void vsf_test_btstack_ble_server_on_ready(vsf_test_btstack_ble_state_t *s)
{
    bd_addr_t null_addr = { 0 };
    gap_advertisements_set_params(0x0030u, 0x0060u, 0u, 0u, null_addr, 0x07u, 0u);
    s->adv_data_len = __vsf_test_btstack_ble_build_adv(s->adv_data, s->adv_name);
    gap_advertisements_set_data(s->adv_data_len, s->adv_data);
    gap_advertisements_enable(1);
    vsf_test_step("ready", "addr=%s", bd_addr_to_str(s->local_addr));
}

void vsf_test_btstack_ble_server_on_connected(vsf_test_btstack_ble_state_t *s)
{
    uint16_t mtu = att_server_get_mtu(s->con_handle);
    if (mtu > 0u) {
        s->neg_mtu = mtu;
    }
}

void vsf_test_btstack_ble_server_on_timer(vsf_test_btstack_ble_state_t *s)
{
    if (s->sstage == VSF_TEST_BTSTACK_BLE_S_ACTIVE) {
        s->tx_stopped = true;
        if (s->stats.tx_end_us == 0ULL) {
            s->stats.tx_end_us = vsf_test_uptime_us();
        }
        s->sstage = VSF_TEST_BTSTACK_BLE_S_DRAIN;
    }
    if (s->con_handle != HCI_CON_HANDLE_INVALID) {
        (void)gap_disconnect(s->con_handle);
    }
}

#else
typedef int __vsf_test_btstack_ble_server_unused_t;
#endif
