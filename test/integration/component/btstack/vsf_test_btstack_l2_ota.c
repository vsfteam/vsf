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

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)

#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "btstack_run_loop_vsf.h"
#include "vsf_test_btstack_common.h"

#if defined(ENABLE_BLE)
#   include "ble/att_db.h"
#   include "ble/att_db_util.h"
#   include "ble/att_server.h"
#   include "ble/gatt_client.h"
#   include "ble/sm.h"
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_BTSTACK_CFG_PRIORITY
#   define VSF_BTSTACK_CFG_PRIORITY             vsf_prio_0
#endif

#define VSF_TEST_BTSTACK_L2_SVC_UUID16          0xFFF0u
#define VSF_TEST_BTSTACK_L2_RW_UUID16           0xFFF1u
#define VSF_TEST_BTSTACK_L2_NOTIFY_UUID16       0xFFF2u
#define VSF_TEST_BTSTACK_L2_DEFAULT_NTF_CNT     20u
#define VSF_TEST_BTSTACK_L2_NOTIFY_PKT_LEN      20u
#define VSF_TEST_BTSTACK_L2_TIMEOUT_MS          30000u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_test_btstack_l2_role_t {
    VSF_TEST_BTSTACK_L2_ROLE_NONE = 0,
    VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL,
    VSF_TEST_BTSTACK_L2_ROLE_CENTRAL,
} vsf_test_btstack_l2_role_t;

typedef enum vsf_test_btstack_l2_cstage_t {
    VSF_TEST_BTSTACK_L2_C_IDLE = 0,
    VSF_TEST_BTSTACK_L2_C_SCANNING,
    VSF_TEST_BTSTACK_L2_C_CONNECTING,
    VSF_TEST_BTSTACK_L2_C_DISC_SVC,
    VSF_TEST_BTSTACK_L2_C_DISC_CHAR,
    VSF_TEST_BTSTACK_L2_C_WRITE_ECHO,
    VSF_TEST_BTSTACK_L2_C_READ_ECHO,
    VSF_TEST_BTSTACK_L2_C_ENABLE_NOTIFY,
    VSF_TEST_BTSTACK_L2_C_WAIT_NOTIFY,
    VSF_TEST_BTSTACK_L2_C_DISCONNECTING,
} vsf_test_btstack_l2_cstage_t;

typedef struct vsf_test_btstack_l2_state_t {
    vsf_eda_t eda;
    vsf_test_ctx_t *tc;
    const hci_transport_t *transport;
    btstack_packet_callback_registration_t hci_evt_reg;

    vsf_test_btstack_l2_role_t role;
    uint16_t notify_target;
    char adv_name[24];
    bd_addr_t peer_addr;
    bd_addr_t local_addr;
    hci_con_handle_t con_handle;
    bool halting;
    bool done;
    bool hci_inited;

    /* Peripheral state */
    uint8_t adv_data[31];
    uint8_t adv_data_len;
    uint16_t rw_val_handle;
    uint16_t notify_val_handle;
    uint16_t notify_cccd_handle;
    uint8_t echo_buf[64];
    uint16_t echo_len;
    uint16_t write_rx_count;
    uint16_t notify_tx_count;
    bool notify_enabled;
    uint16_t att_mtu;
    btstack_context_callback_registration_t send_req;

    /* Central state */
    vsf_test_btstack_l2_cstage_t cstage;
    gatt_client_service_t svc;
    bool svc_found;
    gatt_client_characteristic_t rw_char;
    bool rw_found;
    gatt_client_characteristic_t notify_char;
    bool notify_found;
    gatt_client_notification_t notif_reg;
    uint8_t write_pattern[20];
    uint16_t write_pattern_len;
    uint64_t write_t0_us;
    uint64_t notify_t0_us;
    uint16_t notify_rx_count;
    uint32_t notify_rx_bytes;
    int8_t scan_rssi;
} vsf_test_btstack_l2_state_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_l2_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_btstack_l2_teardown(vsf_test_ctx_t *tc, const void *inst);

#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)
static void __vsf_test_btstack_l2_eda(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_btstack_l2_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                 uint16_t size);
static uint16_t __vsf_test_btstack_l2_att_read(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset,
                                               uint8_t *buffer, uint16_t buffer_size);
static int __vsf_test_btstack_l2_att_write(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode,
                                           uint16_t offset, uint8_t *buffer, uint16_t buffer_size);
static void __vsf_test_btstack_l2_gatt_cb(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void __vsf_test_btstack_l2_send_next_notify(void *context);
#endif

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_btstack_l2_state_t __vsf_test_btstack_l2;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_btstack_l2_ota_suite = {
    .name       = "btstack.l2.ble_ota",
    .tags       = "bt,l2,hil_2board",
    .cap_req    = "btstack.hci",
    .exec_mode  = VSF_TEST_EXEC_EDA,
    .case_count = 1u,
    .timeout_ms = VSF_TEST_BTSTACK_L2_TIMEOUT_MS,
    .run_fn     = __vsf_test_btstack_l2_run,
    .teardown   = __vsf_test_btstack_l2_teardown,
};

VSF_TEST_SUITE_REGISTER(vsf_test_btstack_l2_ota_suite);

/*============================ IMPLEMENTATION ================================*/

#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)

static void __vsf_test_btstack_l2_finish(vsf_test_result_t result)
{
    if (__vsf_test_btstack_l2.done) {
        return;
    }
    __vsf_test_btstack_l2.done = true;
    if (__vsf_test_btstack_l2.tc != NULL) {
        vsf_test_finish(__vsf_test_btstack_l2.tc, result);
    }
}

static void __vsf_test_btstack_l2_abort(const char *file, uint32_t line, const char *func, const char *expr,
                                        const char *expect, const char *actual)
{
    vsf_test_assert_fail(file, line, func, expr, expect, actual);
    if (!__vsf_test_btstack_l2.halting) {
        __vsf_test_btstack_l2.halting = true;
        hci_power_control(HCI_POWER_OFF);
    }
    __vsf_test_btstack_l2_finish(VSF_TEST_RESULT_FAIL);
}

static uint8_t __vsf_test_btstack_l2_build_adv(uint8_t *buf, const char *name)
{
    uint8_t pos = 0u;
    buf[pos++] = 2u;
    buf[pos++] = BLUETOOTH_DATA_TYPE_FLAGS;
    buf[pos++] = 0x06u;

    buf[pos++] = 3u;
    buf[pos++] = BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS;
    little_endian_store_16(buf, pos, VSF_TEST_BTSTACK_L2_SVC_UUID16);
    pos += 2u;

    size_t name_len = strlen(name);
    if (pos + 2u + name_len > 31u) {
        name_len = 31u - pos - 2u;
    }
    buf[pos++] = (uint8_t)(1u + name_len);
    buf[pos++] = BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME;
    memcpy(&buf[pos], name, name_len);
    pos += (uint8_t)name_len;
    return pos;
}

static uint16_t __vsf_test_btstack_l2_att_read(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset,
                                               uint8_t *buffer, uint16_t buffer_size)
{
    VSF_UNUSED_PARAM(con_handle);
    if (att_handle == __vsf_test_btstack_l2.rw_val_handle) {
        return att_read_callback_handle_blob(__vsf_test_btstack_l2.echo_buf, __vsf_test_btstack_l2.echo_len,
                                             offset, buffer, buffer_size);
    }
    return 0u;
}

static int __vsf_test_btstack_l2_att_write(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode,
                                           uint16_t offset, uint8_t *buffer, uint16_t buffer_size)
{
    VSF_UNUSED_PARAM(transaction_mode);
    VSF_UNUSED_PARAM(offset);

    if (att_handle == __vsf_test_btstack_l2.rw_val_handle) {
        if (buffer_size > sizeof(__vsf_test_btstack_l2.echo_buf)) {
            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        }
        memcpy(__vsf_test_btstack_l2.echo_buf, buffer, buffer_size);
        __vsf_test_btstack_l2.echo_len = buffer_size;
        __vsf_test_btstack_l2.write_rx_count++;
        vsf_test_step("write_rx", "state=ok len=%u", (unsigned)buffer_size);
        return 0;
    }

    if (att_handle == __vsf_test_btstack_l2.notify_cccd_handle) {
        uint16_t cccd = (buffer_size >= 2u) ? little_endian_read_16(buffer, 0) : 0u;
        __vsf_test_btstack_l2.notify_enabled =
            ((cccd & GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION) != 0u);
        if (__vsf_test_btstack_l2.notify_enabled) {
            __vsf_test_btstack_l2.notify_tx_count = 0u;
            __vsf_test_btstack_l2.send_req.callback = &__vsf_test_btstack_l2_send_next_notify;
            __vsf_test_btstack_l2.send_req.context = &__vsf_test_btstack_l2;
            (void)att_server_request_to_send_notification(&__vsf_test_btstack_l2.send_req, con_handle);
        }
        return 0;
    }

    return ATT_ERROR_ATTRIBUTE_NOT_FOUND;
}

static void __vsf_test_btstack_l2_send_next_notify(void *context)
{
    VSF_UNUSED_PARAM(context);
    if (__vsf_test_btstack_l2.done || (__vsf_test_btstack_l2.con_handle == HCI_CON_HANDLE_INVALID) ||
        !__vsf_test_btstack_l2.notify_enabled) {
        return;
    }
    if (__vsf_test_btstack_l2.notify_tx_count >= __vsf_test_btstack_l2.notify_target) {
        return;
    }

    uint8_t pkt[VSF_TEST_BTSTACK_L2_NOTIFY_PKT_LEN];
    memset(pkt, (int)(0xA0u + (__vsf_test_btstack_l2.notify_tx_count & 0x3Fu)), sizeof(pkt));
    pkt[0] = 0x5Au;
    pkt[1] = 0xA5u;
    little_endian_store_16(pkt, 2, __vsf_test_btstack_l2.notify_tx_count);

    uint8_t err = att_server_notify(__vsf_test_btstack_l2.con_handle, __vsf_test_btstack_l2.notify_val_handle,
                                    pkt, (uint16_t)sizeof(pkt));
    if (err == ERROR_CODE_SUCCESS) {
        __vsf_test_btstack_l2.notify_tx_count++;
    }
    if (__vsf_test_btstack_l2.notify_tx_count < __vsf_test_btstack_l2.notify_target) {
        (void)att_server_request_to_send_notification(&__vsf_test_btstack_l2.send_req,
                                                      __vsf_test_btstack_l2.con_handle);
    } else {
        vsf_test_step("notify_tx_done", "state=ok count=%u", (unsigned)__vsf_test_btstack_l2.notify_tx_count);
    }
}

static void __vsf_test_btstack_l2_gatt_cb(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(size);

    if ((packet_type != HCI_EVENT_PACKET) || (packet == NULL) || __vsf_test_btstack_l2.done) {
        return;
    }

    uint8_t ev = hci_event_packet_get_type(packet);
    switch (ev) {
    case GATT_EVENT_SERVICE_QUERY_RESULT:
        gatt_event_service_query_result_get_service(packet, &__vsf_test_btstack_l2.svc);
        __vsf_test_btstack_l2.svc_found = true;
        break;

    case GATT_EVENT_CHARACTERISTIC_QUERY_RESULT: {
        gatt_client_characteristic_t ch;
        gatt_event_characteristic_query_result_get_characteristic(packet, &ch);
        if (ch.uuid16 == VSF_TEST_BTSTACK_L2_RW_UUID16) {
            __vsf_test_btstack_l2.rw_char = ch;
            __vsf_test_btstack_l2.rw_found = true;
        } else if (ch.uuid16 == VSF_TEST_BTSTACK_L2_NOTIFY_UUID16) {
            __vsf_test_btstack_l2.notify_char = ch;
            __vsf_test_btstack_l2.notify_found = true;
        }
        break;
    }

    case GATT_EVENT_CHARACTERISTIC_VALUE_QUERY_RESULT: {
        uint16_t vlen = gatt_event_characteristic_value_query_result_get_value_length(packet);
        const uint8_t *val = gatt_event_characteristic_value_query_result_get_value(packet);
        if ((vlen != __vsf_test_btstack_l2.write_pattern_len) ||
            (memcmp(val, __vsf_test_btstack_l2.write_pattern, vlen) != 0)) {
            __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "echo_mismatch", "write_pattern",
                                        "mismatch");
            return;
        }
        uint64_t rtt_us = vsf_test_uptime_us() - __vsf_test_btstack_l2.write_t0_us;
        uint32_t rtt_ms_x100 = (uint32_t)(rtt_us / 10ULL);
        vsf_test_metric("gatt_rtt_ms", "%lu.%02lu unit=ms", (unsigned long)(rtt_ms_x100 / 100u),
                        (unsigned long)(rtt_ms_x100 % 100u));
        vsf_test_step("echo_verified", "state=ok");
        break;
    }

    case GATT_EVENT_NOTIFICATION: {
        uint16_t vlen = gatt_event_notification_get_value_length(packet);
        const uint8_t *val = gatt_event_notification_get_value(packet);
        if ((vlen < 4u) || (val[0] != 0x5Au) || (val[1] != 0xA5u)) {
            __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "notify_magic", "0x5AA5", "bad_pkt");
            return;
        }
        uint16_t seq = little_endian_read_16(val, 2);
        if (seq != __vsf_test_btstack_l2.notify_rx_count) {
            __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "notify_seq", "in_order", "out_of_order");
            return;
        }
        __vsf_test_btstack_l2.notify_rx_count++;
        __vsf_test_btstack_l2.notify_rx_bytes += vlen;

        if (__vsf_test_btstack_l2.notify_rx_count >= __vsf_test_btstack_l2.notify_target) {
            uint64_t dt_us = vsf_test_uptime_us() - __vsf_test_btstack_l2.notify_t0_us;
            if (dt_us == 0ULL) {
                dt_us = 1ULL;
            }
            uint64_t kbps_x10 = ((uint64_t)__vsf_test_btstack_l2.notify_rx_bytes * 80000ULL) / dt_us;
            vsf_test_metric("gatt_notify_rx", "%u", (unsigned)__vsf_test_btstack_l2.notify_rx_count);
            vsf_test_metric("gatt_throughput", "%llu.%llu unit=kbps", (unsigned long long)(kbps_x10 / 10ULL),
                            (unsigned long long)(kbps_x10 % 10ULL));
            gatt_client_stop_listening_for_characteristic_value_updates(&__vsf_test_btstack_l2.notif_reg);
            __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_DISCONNECTING;
            (void)gap_disconnect(__vsf_test_btstack_l2.con_handle);
        }
        break;
    }

    case GATT_EVENT_QUERY_COMPLETE: {
        uint8_t status = gatt_event_query_complete_get_att_status(packet);
        if (status != ATT_ERROR_SUCCESS) {
            __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "att_status == 0", "0", "err");
            return;
        }
        if (__vsf_test_btstack_l2.cstage == VSF_TEST_BTSTACK_L2_C_DISC_SVC) {
            if (!__vsf_test_btstack_l2.svc_found) {
                __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "svc_found", "true", "false");
                return;
            }
            __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_DISC_CHAR;
            (void)gatt_client_discover_characteristics_for_service(&__vsf_test_btstack_l2_gatt_cb,
                                                                   __vsf_test_btstack_l2.con_handle,
                                                                   &__vsf_test_btstack_l2.svc);
        } else if (__vsf_test_btstack_l2.cstage == VSF_TEST_BTSTACK_L2_C_DISC_CHAR) {
            if (!__vsf_test_btstack_l2.rw_found || !__vsf_test_btstack_l2.notify_found) {
                __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "chars_found", "true", "false");
                return;
            }
            __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_WRITE_ECHO;
            __vsf_test_btstack_l2.write_t0_us = vsf_test_uptime_us();
            (void)gatt_client_write_value_of_characteristic(
                &__vsf_test_btstack_l2_gatt_cb, __vsf_test_btstack_l2.con_handle,
                __vsf_test_btstack_l2.rw_char.value_handle, __vsf_test_btstack_l2.write_pattern_len,
                __vsf_test_btstack_l2.write_pattern);
        } else if (__vsf_test_btstack_l2.cstage == VSF_TEST_BTSTACK_L2_C_WRITE_ECHO) {
            __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_READ_ECHO;
            (void)gatt_client_read_value_of_characteristic(
                &__vsf_test_btstack_l2_gatt_cb, __vsf_test_btstack_l2.con_handle, &__vsf_test_btstack_l2.rw_char);
        } else if (__vsf_test_btstack_l2.cstage == VSF_TEST_BTSTACK_L2_C_READ_ECHO) {
            __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_ENABLE_NOTIFY;
            __vsf_test_btstack_l2.notify_rx_count = 0u;
            __vsf_test_btstack_l2.notify_rx_bytes = 0u;
            __vsf_test_btstack_l2.notify_t0_us = vsf_test_uptime_us();
            gatt_client_listen_for_characteristic_value_updates(&__vsf_test_btstack_l2.notif_reg,
                                                                 &__vsf_test_btstack_l2_gatt_cb,
                                                                 __vsf_test_btstack_l2.con_handle,
                                                                 &__vsf_test_btstack_l2.notify_char);
            (void)gatt_client_write_client_characteristic_configuration(
                &__vsf_test_btstack_l2_gatt_cb, __vsf_test_btstack_l2.con_handle,
                &__vsf_test_btstack_l2.notify_char, GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
        } else if (__vsf_test_btstack_l2.cstage == VSF_TEST_BTSTACK_L2_C_ENABLE_NOTIFY) {
            __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_WAIT_NOTIFY;
            vsf_test_step("notify_subscribed", "state=ok");
        }
        break;
    }

    default:
        break;
    }
}

static void __vsf_test_btstack_l2_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                 uint16_t size)
{
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(size);

    if ((packet_type != HCI_EVENT_PACKET) || (packet == NULL) || __vsf_test_btstack_l2.done) {
        return;
    }

    uint8_t event = hci_event_packet_get_type(packet);
    switch (event) {
    case BTSTACK_EVENT_STATE: {
        uint8_t st = btstack_event_state_get_state(packet);
        if (st == HCI_STATE_WORKING) {
            gap_local_bd_addr(__vsf_test_btstack_l2.local_addr);
            if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
                bd_addr_t null_addr = { 0 };
                gap_advertisements_set_params(0x0030u, 0x0060u, 0u, 0u, null_addr, 0x07u, 0u);
                __vsf_test_btstack_l2.adv_data_len =
                    __vsf_test_btstack_l2_build_adv(__vsf_test_btstack_l2.adv_data, __vsf_test_btstack_l2.adv_name);
                gap_advertisements_set_data(__vsf_test_btstack_l2.adv_data_len, __vsf_test_btstack_l2.adv_data);
                gap_advertisements_enable(1);
                vsf_test_step("adv_ready", "state=ok addr=%s", bd_addr_to_str(__vsf_test_btstack_l2.local_addr));
            } else if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_CENTRAL) {
                __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_SCANNING;
                gap_set_scan_parameters(1u, 0x0030u, 0x0030u);
                gap_start_scan();
                vsf_test_step("scan_started", "state=ok peer=%s", bd_addr_to_str(__vsf_test_btstack_l2.peer_addr));
            }
        } else if ((st == HCI_STATE_OFF) && __vsf_test_btstack_l2.halting) {
            bool ok = true;
            if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
                ok = (__vsf_test_btstack_l2.write_rx_count >= 1u) &&
                     (__vsf_test_btstack_l2.notify_tx_count >= __vsf_test_btstack_l2.notify_target);
            } else {
                ok = (__vsf_test_btstack_l2.notify_rx_count >= __vsf_test_btstack_l2.notify_target);
            }
            __vsf_test_btstack_l2_finish(ok ? VSF_TEST_RESULT_PASS : VSF_TEST_RESULT_FAIL);
        }
        break;
    }

    case GAP_EVENT_ADVERTISING_REPORT:
        if ((__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_CENTRAL) &&
            (__vsf_test_btstack_l2.cstage == VSF_TEST_BTSTACK_L2_C_SCANNING)) {
            bd_addr_t addr;
            gap_event_advertising_report_get_address(packet, addr);
            if (memcmp(addr, __vsf_test_btstack_l2.peer_addr, 6u) == 0) {
                uint8_t addr_type = gap_event_advertising_report_get_address_type(packet);
                __vsf_test_btstack_l2.scan_rssi = (int8_t)gap_event_advertising_report_get_rssi(packet);
                gap_stop_scan();
                vsf_test_metric("rssi", "%d unit=dBm", (int)__vsf_test_btstack_l2.scan_rssi);
                vsf_test_step("scan_hit", "state=ok addr=%s", bd_addr_to_str(addr));
                __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_CONNECTING;
                (void)gap_connect(addr, (bd_addr_type_t)addr_type);
            }
        }
        break;

    case HCI_EVENT_LE_META:
        if (hci_event_le_meta_get_subevent_code(packet) == HCI_SUBEVENT_LE_CONNECTION_COMPLETE) {
            if (__vsf_test_btstack_l2.con_handle != HCI_CON_HANDLE_INVALID) {
                break;
            }
            uint8_t status = hci_subevent_le_connection_complete_get_status(packet);
            if (status != ERROR_CODE_SUCCESS) {
                __vsf_test_btstack_l2_abort(__FILE__, (uint32_t)__LINE__, __func__, "le_conn_status == 0", "0", "err");
                return;
            }
            __vsf_test_btstack_l2.con_handle = hci_subevent_le_connection_complete_get_connection_handle(packet);
            vsf_test_step("connected", "state=ok handle=0x%04x", (unsigned)__vsf_test_btstack_l2.con_handle);
            if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
                __vsf_test_btstack_l2.att_mtu = att_server_get_mtu(__vsf_test_btstack_l2.con_handle);
            } else if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_CENTRAL) {
                __vsf_test_btstack_l2.cstage = VSF_TEST_BTSTACK_L2_C_DISC_SVC;
                (void)gatt_client_discover_primary_services_by_uuid16(
                    &__vsf_test_btstack_l2_gatt_cb, __vsf_test_btstack_l2.con_handle, VSF_TEST_BTSTACK_L2_SVC_UUID16);
            }
        }
        break;

    case ATT_EVENT_MTU_EXCHANGE_COMPLETE:
        if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
            __vsf_test_btstack_l2.att_mtu = att_event_mtu_exchange_complete_get_MTU(packet);
        }
        break;

    case HCI_EVENT_DISCONNECTION_COMPLETE:
        if (__vsf_test_btstack_l2.con_handle == HCI_CON_HANDLE_INVALID) {
            break;
        }
        __vsf_test_btstack_l2.con_handle = HCI_CON_HANDLE_INVALID;
        vsf_test_step("disconnected", "state=ok");
        if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
            gap_advertisements_enable(0);
            vsf_test_metric("gatt_write_rx", "%u", (unsigned)__vsf_test_btstack_l2.write_rx_count);
            vsf_test_metric("gatt_notify_tx", "%u", (unsigned)__vsf_test_btstack_l2.notify_tx_count);
            vsf_test_metric("att_mtu", "%u unit=bytes", (unsigned)__vsf_test_btstack_l2.att_mtu);
        }
        if (!__vsf_test_btstack_l2.halting) {
            __vsf_test_btstack_l2.halting = true;
            hci_power_control(HCI_POWER_OFF);
        }
        break;

    default:
        break;
    }
}

static void __vsf_test_btstack_l2_eda(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    if (evt != VSF_EVT_INIT) {
        return;
    }

    btstack_memory_init();
    vsf_test_btstack_ensure_run_loop();
    hci_init(__vsf_test_btstack_l2.transport, NULL);
    __vsf_test_btstack_l2.hci_inited = true;
    l2cap_init();
    sm_init();

    if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
        att_db_util_init();
        uint16_t svc_h = att_db_util_add_service_uuid16(VSF_TEST_BTSTACK_L2_SVC_UUID16);
        uint8_t init_rw[4] = { 0u };
        __vsf_test_btstack_l2.rw_val_handle = att_db_util_add_characteristic_uuid16(
            VSF_TEST_BTSTACK_L2_RW_UUID16,
            ATT_PROPERTY_READ | ATT_PROPERTY_WRITE | ATT_PROPERTY_WRITE_WITHOUT_RESPONSE | ATT_PROPERTY_DYNAMIC,
            ATT_SECURITY_NONE, ATT_SECURITY_NONE,
            init_rw, sizeof(init_rw));
        uint8_t init_ntf[4] = { 0u };
        __vsf_test_btstack_l2.notify_val_handle = att_db_util_add_characteristic_uuid16(
            VSF_TEST_BTSTACK_L2_NOTIFY_UUID16,
            ATT_PROPERTY_READ | ATT_PROPERTY_NOTIFY | ATT_PROPERTY_DYNAMIC,
            ATT_SECURITY_NONE, ATT_SECURITY_NONE,
            init_ntf, sizeof(init_ntf));

        att_server_init(att_db_util_get_address(), &__vsf_test_btstack_l2_att_read, &__vsf_test_btstack_l2_att_write);
        __vsf_test_btstack_l2.notify_cccd_handle =
            gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(
                svc_h, 0xFFFFu, VSF_TEST_BTSTACK_L2_NOTIFY_UUID16);
        att_server_register_packet_handler(&__vsf_test_btstack_l2_packet_handler);
    } else {
        gatt_client_init();
    }

    __vsf_test_btstack_l2.hci_evt_reg.callback = &__vsf_test_btstack_l2_packet_handler;
    hci_add_event_handler(&__vsf_test_btstack_l2.hci_evt_reg);
    hci_power_control(HCI_POWER_ON);
    vsf_eda_return();
}

#endif

static void __vsf_test_btstack_l2_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);

#if !defined(ENABLE_BLE) || !defined(ENABLE_LE_PERIPHERAL) || !defined(ENABLE_LE_CENTRAL)
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
    vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "ble_roles_disabled");
#else
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst;
    const hci_transport_t *transport = (vt_inst != NULL) ? (const hci_transport_t *)vt_inst->handle : NULL;
    if (transport == NULL) {
        vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "no_hci_transport");
        return;
    }

    const char *role_str = vsf_test_param_get("role", NULL);
    if ((role_str == NULL) || (role_str[0] == '\0')) {
        vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "requires_role_param");
        return;
    }

    vsf_test_btstack_l2_role_t role = VSF_TEST_BTSTACK_L2_ROLE_NONE;
    if (strcmp(role_str, "peripheral") == 0) {
        role = VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL;
    } else if (strcmp(role_str, "central") == 0) {
        role = VSF_TEST_BTSTACK_L2_ROLE_CENTRAL;
    } else {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "role", "peripheral|central", role_str);
        return;
    }

    bd_addr_t peer_addr = { 0 };
    if (role == VSF_TEST_BTSTACK_L2_ROLE_CENTRAL) {
        const char *peer_str = vsf_test_param_get("peer_addr", NULL);
        if ((peer_str == NULL) || (sscanf_bd_addr(peer_str, peer_addr) != 1)) {
            vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "peer_addr", "XX:XX:XX:XX:XX:XX",
                                 (peer_str != NULL) ? peer_str : "NULL");
            return;
        }
    }

    long notify_cnt = vsf_test_param_get_int("notify_count", VSF_TEST_BTSTACK_L2_DEFAULT_NTF_CNT);
    if (notify_cnt <= 0) {
        notify_cnt = VSF_TEST_BTSTACK_L2_DEFAULT_NTF_CNT;
    }
    const char *adv_name = vsf_test_param_get("name", "VSF-BLE-OTA");

    memset(&__vsf_test_btstack_l2, 0, sizeof(__vsf_test_btstack_l2));
    __vsf_test_btstack_l2.tc = tc;
    __vsf_test_btstack_l2.transport = transport;
    __vsf_test_btstack_l2.role = role;
    __vsf_test_btstack_l2.notify_target = (uint16_t)notify_cnt;
    __vsf_test_btstack_l2.con_handle = HCI_CON_HANDLE_INVALID;
    memcpy(__vsf_test_btstack_l2.peer_addr, peer_addr, sizeof(peer_addr));
    snprintf(__vsf_test_btstack_l2.adv_name, sizeof(__vsf_test_btstack_l2.adv_name), "%s",
             (adv_name != NULL) ? adv_name : "VSF-BLE-OTA");
    memcpy(__vsf_test_btstack_l2.write_pattern, "VSF_L2_ECHO_01234567", 20u);
    __vsf_test_btstack_l2.write_pattern_len = 20u;

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = __vsf_test_btstack_l2_eda,
        .priority      = VSF_BTSTACK_CFG_PRIORITY,
    };
    if (vsf_eda_start(&__vsf_test_btstack_l2.eda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start", "VSF_ERR_NONE", "err");
        __vsf_test_btstack_l2_finish(VSF_TEST_RESULT_FAIL);
    }
#endif
}

static void __vsf_test_btstack_l2_teardown(vsf_test_ctx_t *tc, const void *inst)
{
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)
    if (__vsf_test_btstack_l2.hci_inited) {
        gatt_client_stop_listening_for_characteristic_value_updates(&__vsf_test_btstack_l2.notif_reg);
        gap_advertisements_enable(0);
        gap_stop_scan();
        hci_remove_event_handler(&__vsf_test_btstack_l2.hci_evt_reg);
        hci_close();
        if (__vsf_test_btstack_l2.role == VSF_TEST_BTSTACK_L2_ROLE_PERIPHERAL) {
            att_server_deinit();
        }
        sm_deinit();
        l2cap_deinit();
        __vsf_test_btstack_l2.hci_inited = false;
    }
    __vsf_test_btstack_l2.done = true;
#endif
}

#endif
