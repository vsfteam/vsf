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

#ifndef __VSF_TEST_BTSTACK_BLE_PERF_H__
#define __VSF_TEST_BTSTACK_BLE_PERF_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)

#include "btstack.h"
#include "btstack_run_loop_vsf.h"
#include "vsf_test_btstack_common.h"

#if defined(ENABLE_BLE)
#include "ble/att_db.h"
#include "ble/att_db_util.h"
#include "ble/att_server.h"
#include "ble/gatt_client.h"
#include "ble/sm.h"
#endif

/*============================ MACROS ========================================*/

#define VSF_TEST_BTSTACK_BLE_SVC_UUID16       0xFFE0u
#define VSF_TEST_BTSTACK_BLE_WWR_UUID16       0xFFE1u
#define VSF_TEST_BTSTACK_BLE_NOTIFY_UUID16    0xFFE2u
#define VSF_TEST_BTSTACK_BLE_CTRL_UUID16      0xFFE3u
#define VSF_TEST_BTSTACK_BLE_CTRL_START       0x01u
#define VSF_TEST_BTSTACK_BLE_CTRL_STOP        0x02u
#define VSF_TEST_BTSTACK_BLE_DEFAULT_CI_UNITS 6u
#define VSF_TEST_BTSTACK_BLE_DEFAULT_DLE      251u
#define VSF_TEST_BTSTACK_BLE_DEFAULT_PKT_LEN  64u
#define VSF_TEST_BTSTACK_BLE_MIN_PKT_LEN      4u
#define VSF_TEST_BTSTACK_BLE_MAX_PKT_LEN      244u
#define VSF_TEST_BTSTACK_BLE_DRAIN_MS         350u
#define VSF_TEST_BTSTACK_BLE_TIMEOUT_MS       90000u

/*============================ TYPES =========================================*/

#if defined(ENABLE_BLE) && defined(ENABLE_LE_PERIPHERAL) && defined(ENABLE_LE_CENTRAL)

typedef enum vsf_test_btstack_ble_cstage_t {
    VSF_TEST_BTSTACK_BLE_C_IDLE = 0,
    VSF_TEST_BTSTACK_BLE_C_SCANNING,
    VSF_TEST_BTSTACK_BLE_C_CONNECTING,
    VSF_TEST_BTSTACK_BLE_C_DISC_SVC,
    VSF_TEST_BTSTACK_BLE_C_DISC_CHAR,
    VSF_TEST_BTSTACK_BLE_C_ENABLE_NOTIFY,
    VSF_TEST_BTSTACK_BLE_C_SET_DLE,
    VSF_TEST_BTSTACK_BLE_C_SET_PHY,
    VSF_TEST_BTSTACK_BLE_C_SET_CI,
    VSF_TEST_BTSTACK_BLE_C_SEND_START,
    VSF_TEST_BTSTACK_BLE_C_ACTIVE,
    VSF_TEST_BTSTACK_BLE_C_DRAIN,
    VSF_TEST_BTSTACK_BLE_C_SEND_STOP,
    VSF_TEST_BTSTACK_BLE_C_DISCONNECTING,
} vsf_test_btstack_ble_cstage_t;

typedef enum vsf_test_btstack_ble_sstage_t {
    VSF_TEST_BTSTACK_BLE_S_IDLE = 0,
    VSF_TEST_BTSTACK_BLE_S_ACTIVE,
    VSF_TEST_BTSTACK_BLE_S_DRAIN,
} vsf_test_btstack_ble_sstage_t;

typedef struct vsf_test_btstack_ble_state_t {
    vsf_test_btstack_perf_ctx_t perf;
    vsf_test_btstack_perf_role_t role;
    vsf_test_btstack_perf_dir_t dir;
    uint16_t req_ci_units;
    uint32_t req_ci_us;
    uint8_t req_phy;
    uint16_t req_dle;
    uint16_t req_pkt_len;
    uint16_t eff_pkt_len;
    uint32_t dur_ms;
    char adv_name[24];
    bd_addr_t peer_addr;
    bd_addr_t local_addr;
    hci_con_handle_t con_handle;

    uint16_t neg_ci_units;
    uint32_t neg_ci_us;
    uint8_t ci_status;
    uint8_t neg_phy;
    uint16_t neg_mtu;
    uint16_t neg_dle_tx;
    uint16_t neg_dle_rx;
    int8_t scan_rssi;

    bool metrics_emitted;
    bool tx_enabled;
    bool rx_enabled;
    bool tx_stopped;
    bool cmd_pending;

    vsf_test_btstack_perf_stats_t stats;
    uint8_t tx_pkt_buf[256];
    btstack_timer_source_t step_timer;

    /* Server state */
    vsf_test_btstack_ble_sstage_t sstage;
    uint8_t adv_data[31];
    uint8_t adv_data_len;
    uint16_t wwr_val_handle;
    uint16_t notify_val_handle;
    uint16_t notify_cccd_handle;
    uint16_t ctrl_val_handle;
    bool notify_enabled;
    uint8_t ctrl_val;
    btstack_context_callback_registration_t notify_req;

    /* Client state */
    vsf_test_btstack_ble_cstage_t cstage;
    gatt_client_service_t svc;
    bool svc_found;
    gatt_client_characteristic_t wwr_char;
    bool wwr_found;
    gatt_client_characteristic_t notify_char;
    bool notify_found;
    gatt_client_characteristic_t ctrl_char;
    bool ctrl_found;
    gatt_client_notification_t notif_reg;
    btstack_context_callback_registration_t wwr_req;
    uint8_t ctrl_tx_buf[4];
} vsf_test_btstack_ble_state_t;

/*============================ PROTOTYPES ====================================*/

extern vsf_test_btstack_ble_state_t *vsf_test_btstack_ble_get_state(void);
extern void vsf_test_btstack_ble_abort(const char *file, uint32_t line, const char *func, const char *expr,
                                       const char *expect, const char *actual);
extern uint16_t vsf_test_btstack_ble_calc_eff_pkt_len(const vsf_test_btstack_ble_state_t *s, uint16_t mtu);
extern void vsf_test_btstack_ble_arm_timer(uint32_t delay_ms);

extern void vsf_test_btstack_ble_server_init(vsf_test_btstack_ble_state_t *s, btstack_packet_handler_t handler);
extern void vsf_test_btstack_ble_server_on_ready(vsf_test_btstack_ble_state_t *s);
extern void vsf_test_btstack_ble_server_on_connected(vsf_test_btstack_ble_state_t *s);
extern void vsf_test_btstack_ble_server_on_timer(vsf_test_btstack_ble_state_t *s);

extern void vsf_test_btstack_ble_client_init(void);
extern void vsf_test_btstack_ble_client_on_ready(vsf_test_btstack_ble_state_t *s);
extern void vsf_test_btstack_ble_client_on_connected(vsf_test_btstack_ble_state_t *s);
extern void vsf_test_btstack_ble_client_on_timer(vsf_test_btstack_ble_state_t *s);
extern void vsf_test_btstack_ble_client_handle_event(vsf_test_btstack_ble_state_t *s, uint8_t event, uint8_t *packet);

#endif /* ENABLE_BLE && ENABLE_LE_PERIPHERAL && ENABLE_LE_CENTRAL */
#endif /* VSF_USE_TEST && VSF_USE_BTSTACK && VSF_TEST_CFG_USE_EDA */
#endif /* __VSF_TEST_BTSTACK_BLE_PERF_H__ */
/* EOF */
