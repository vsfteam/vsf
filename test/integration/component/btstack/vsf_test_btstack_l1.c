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

#include "ad_parser.h"
#include "bluetooth_data_types.h"
#include "btstack.h"
#include "btstack_run_loop_vsf.h"
#include "vsf_test_btstack_common.h"
#include "classic/sdp_server.h"
#include "classic/sdp_util.h"
#include "classic/spp_server.h"

#ifdef ENABLE_BLE
#   include "ble/att_db.h"
#   include "ble/att_db_util.h"
#endif

/*============================ MACROS ========================================*/

#define VSF_TEST_BTSTACK_L1_CASE_COUNT          4u
#define VSF_TEST_BTSTACK_L1_TEST_PSM            0x1001u
#define VSF_TEST_BTSTACK_L1_SVC_UUID16          0xFFF0u
#define VSF_TEST_BTSTACK_L1_RW_UUID16           0xFFF1u
#define VSF_TEST_BTSTACK_L1_NOTIFY_UUID16       0xFFF2u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_btstack_l1_att_state_t {
    uint8_t value[16];
    uint16_t value_len;
    uint16_t rw_handle;
    uint32_t read_hits;
    uint32_t write_hits;
} vsf_test_btstack_l1_att_state_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_l1_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_btstack_l1_l2cap_cb(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);
static void __vsf_test_btstack_l1_hci_nop_init(const void *config);
static int __vsf_test_btstack_l1_hci_nop_oc(void);
static void __vsf_test_btstack_l1_hci_nop_reg(void (*handler)(uint8_t packet_type, uint8_t *packet, uint16_t size));
static int __vsf_test_btstack_l1_hci_nop_can_send(uint8_t packet_type);
static int __vsf_test_btstack_l1_hci_nop_send(uint8_t packet_type, uint8_t *packet, int size);

#ifdef ENABLE_BLE
static uint16_t __vsf_test_btstack_l1_att_read(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset,
                                               uint8_t *buffer, uint16_t buffer_size);
static int __vsf_test_btstack_l1_att_write(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode,
                                           uint16_t offset, uint8_t *buffer, uint16_t buffer_size);
#endif

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_btstack_l1_att_state_t __vsf_test_btstack_l1_att;

static const hci_transport_t __vsf_test_btstack_l1_dummy_transport = {
    .name                    = "vsf_test_dummy",
    .init                    = __vsf_test_btstack_l1_hci_nop_init,
    .open                    = __vsf_test_btstack_l1_hci_nop_oc,
    .close                   = __vsf_test_btstack_l1_hci_nop_oc,
    .register_packet_handler = __vsf_test_btstack_l1_hci_nop_reg,
    .can_send_packet_now     = __vsf_test_btstack_l1_hci_nop_can_send,
    .send_packet             = __vsf_test_btstack_l1_hci_nop_send,
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_btstack_l1_suite = {
    .name       = "btstack.l1.local",
    .tags       = "bt,l1,local,fast",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = VSF_TEST_BTSTACK_L1_CASE_COUNT,
    .timeout_ms = 5000u,
    .run_fn     = __vsf_test_btstack_l1_run,
};

VSF_TEST_SUITE_REGISTER(vsf_test_btstack_l1_suite);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_btstack_l1_hci_nop_init(const void *config)
{
    VSF_UNUSED_PARAM(config);
}

static int __vsf_test_btstack_l1_hci_nop_oc(void)
{
    return 0;
}

static void __vsf_test_btstack_l1_hci_nop_reg(void (*handler)(uint8_t packet_type, uint8_t *packet, uint16_t size))
{
    VSF_UNUSED_PARAM(handler);
}

static int __vsf_test_btstack_l1_hci_nop_can_send(uint8_t packet_type)
{
    VSF_UNUSED_PARAM(packet_type);
    return 1;
}

static int __vsf_test_btstack_l1_hci_nop_send(uint8_t packet_type, uint8_t *packet, int size)
{
    VSF_UNUSED_PARAM(packet_type);
    VSF_UNUSED_PARAM(packet);
    VSF_UNUSED_PARAM(size);
    return 0;
}

static void __vsf_test_btstack_l1_l2cap_cb(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size)
{
    VSF_UNUSED_PARAM(packet_type);
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(packet);
    VSF_UNUSED_PARAM(size);
}

static void __vsf_test_btstack_l1_case_ad_parser(void)
{
    static const uint8_t adv_pkt[] = {
        0x02u, BLUETOOTH_DATA_TYPE_FLAGS, 0x06u,
        0x0Au, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'V', 'S', 'F', '-', 'B', 'T', '-', 'L', '1',
        0x03u, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS, 0xF0u, 0xFFu,
    };

    ad_context_t iter;
    ad_iterator_init(&iter, (uint8_t)sizeof(adv_pkt), adv_pkt);

    uint8_t types[4] = { 0 };
    uint8_t lens[4] = { 0 };
    uint8_t count = 0u;
    const uint8_t *name_ptr = NULL;
    uint16_t parsed_uuid16 = 0u;

    while (ad_iterator_has_more(&iter) && (count < 4u)) {
        uint8_t dtype = ad_iterator_get_data_type(&iter);
        uint8_t dlen = ad_iterator_get_data_len(&iter);
        const uint8_t *dptr = ad_iterator_get_data(&iter);
        types[count] = dtype;
        lens[count] = dlen;
        if (dtype == BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME) {
            name_ptr = dptr;
        } else if ((dtype == BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS) && (dlen == 2u)) {
            parsed_uuid16 = little_endian_read_16(dptr, 0);
        }
        count++;
        ad_iterator_next(&iter);
    }

    VSF_TEST_ASSERT_EQ(count, 3u);
    VSF_TEST_ASSERT_EQ(types[0], BLUETOOTH_DATA_TYPE_FLAGS);
    VSF_TEST_ASSERT_EQ(lens[0], 1u);
    VSF_TEST_ASSERT_EQ(types[1], BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME);
    VSF_TEST_ASSERT_EQ(lens[1], 9u);
    VSF_TEST_ASSERT(name_ptr != NULL);
    VSF_TEST_ASSERT_MEM_EQ(name_ptr, "VSF-BT-L1", 9u);
    VSF_TEST_ASSERT_HEX_EQ(parsed_uuid16, VSF_TEST_BTSTACK_L1_SVC_UUID16);
    VSF_TEST_ASSERT(ad_data_contains_uuid16((uint8_t)sizeof(adv_pkt), adv_pkt, VSF_TEST_BTSTACK_L1_SVC_UUID16));
    VSF_TEST_ASSERT(!ad_data_contains_uuid16((uint8_t)sizeof(adv_pkt), adv_pkt, 0x180Fu));

    /* Negative boundary: truncated AD TLV must terminate cleanly without overrun */
    static const uint8_t bad_adv[] = { 0x05u, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME, 'A', 'B' };
    ad_iterator_init(&iter, (uint8_t)sizeof(bad_adv), bad_adv);
    VSF_TEST_ASSERT(!ad_iterator_has_more(&iter));
}

#ifdef ENABLE_BLE
static uint16_t __vsf_test_btstack_l1_att_read(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t offset,
                                               uint8_t *buffer, uint16_t buffer_size)
{
    VSF_UNUSED_PARAM(con_handle);
    if (att_handle != __vsf_test_btstack_l1_att.rw_handle) {
        return 0u;
    }
    if (buffer != NULL) {
        __vsf_test_btstack_l1_att.read_hits++;
    }
    return att_read_callback_handle_blob(__vsf_test_btstack_l1_att.value, __vsf_test_btstack_l1_att.value_len,
                                         offset, buffer, buffer_size);
}

static int __vsf_test_btstack_l1_att_write(hci_con_handle_t con_handle, uint16_t att_handle, uint16_t transaction_mode,
                                           uint16_t offset, uint8_t *buffer, uint16_t buffer_size)
{
    VSF_UNUSED_PARAM(con_handle);
    VSF_UNUSED_PARAM(transaction_mode);
    VSF_UNUSED_PARAM(offset);
    if (att_handle != __vsf_test_btstack_l1_att.rw_handle) {
        return ATT_ERROR_ATTRIBUTE_NOT_FOUND;
    }
    if (buffer_size > sizeof(__vsf_test_btstack_l1_att.value)) {
        return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
    }
    memcpy(__vsf_test_btstack_l1_att.value, buffer, buffer_size);
    __vsf_test_btstack_l1_att.value_len = buffer_size;
    __vsf_test_btstack_l1_att.write_hits++;
    return 0;
}

static void __vsf_test_btstack_l1_case_att_db(void)
{
    memset(&__vsf_test_btstack_l1_att, 0, sizeof(__vsf_test_btstack_l1_att));
    att_db_util_init();

    uint16_t svc_h = att_db_util_add_service_uuid16(VSF_TEST_BTSTACK_L1_SVC_UUID16);
    uint8_t init_rw[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    uint16_t rw_h = att_db_util_add_characteristic_uuid16(
        VSF_TEST_BTSTACK_L1_RW_UUID16,
        ATT_PROPERTY_READ | ATT_PROPERTY_WRITE | ATT_PROPERTY_DYNAMIC,
        ATT_SECURITY_NONE, ATT_SECURITY_NONE,
        init_rw, sizeof(init_rw));
    uint8_t init_ntf[4] = { 0u };
    uint16_t ntf_h = att_db_util_add_characteristic_uuid16(
        VSF_TEST_BTSTACK_L1_NOTIFY_UUID16,
        ATT_PROPERTY_READ | ATT_PROPERTY_NOTIFY | ATT_PROPERTY_DYNAMIC,
        ATT_SECURITY_NONE, ATT_SECURITY_NONE,
        init_ntf, sizeof(init_ntf));

    VSF_TEST_ASSERT_NE(svc_h, 0u);
    VSF_TEST_ASSERT_NE(rw_h, 0u);
    VSF_TEST_ASSERT_NE(ntf_h, 0u);
    VSF_TEST_ASSERT(att_db_util_get_size() > 16u);

    __vsf_test_btstack_l1_att.rw_handle = rw_h;
    att_set_db(att_db_util_get_address());
    att_set_read_callback(&__vsf_test_btstack_l1_att_read);
    att_set_write_callback(&__vsf_test_btstack_l1_att_write);

    uint16_t start_h = 0u;
    uint16_t end_h = 0xFFFFu;
    int found = gatt_server_get_handle_range_for_service_with_uuid16(VSF_TEST_BTSTACK_L1_SVC_UUID16, &start_h, &end_h);
    VSF_TEST_ASSERT_EQ(found, 1);
    VSF_TEST_ASSERT_EQ(start_h, svc_h);
    VSF_TEST_ASSERT_EQ(gatt_server_get_value_handle_for_characteristic_with_uuid16(
                           start_h, end_h, VSF_TEST_BTSTACK_L1_RW_UUID16),
                       rw_h);
    VSF_TEST_ASSERT_NE(gatt_server_get_client_configuration_handle_for_characteristic_with_uuid16(
                           start_h, end_h, VSF_TEST_BTSTACK_L1_NOTIFY_UUID16),
                       0u);

    att_connection_t conn;
    memset(&conn, 0, sizeof(conn));
    conn.con_handle = 0x0040u;
    conn.mtu = 64u;
    conn.max_mtu = 64u;

    /* ATT Write Request -> Write Response loopback */
    uint8_t write_req[8] = { ATT_WRITE_REQUEST, 0u, 0u, 0xA5u, 0x5Au, 0xDEu, 0xADu, 0x01u };
    little_endian_store_16(write_req, 1, rw_h);
    uint8_t rsp_buf[64] = { 0 };
    uint16_t rsp_len = att_handle_request(&conn, write_req, sizeof(write_req), rsp_buf);
    VSF_TEST_ASSERT_EQ(rsp_len, 1u);
    VSF_TEST_ASSERT_HEX_EQ(rsp_buf[0], ATT_WRITE_RESPONSE);
    VSF_TEST_ASSERT_EQ(__vsf_test_btstack_l1_att.write_hits, 1u);
    VSF_TEST_ASSERT_EQ(__vsf_test_btstack_l1_att.value_len, 5u);

    /* ATT Read Request -> Read Response loopback */
    uint8_t read_req[3] = { ATT_READ_REQUEST, 0u, 0u };
    little_endian_store_16(read_req, 1, rw_h);
    memset(rsp_buf, 0, sizeof(rsp_buf));
    rsp_len = att_handle_request(&conn, read_req, sizeof(read_req), rsp_buf);
    VSF_TEST_ASSERT_EQ(rsp_len, 6u);
    VSF_TEST_ASSERT_HEX_EQ(rsp_buf[0], ATT_READ_RESPONSE);
    VSF_TEST_ASSERT_MEM_EQ(&rsp_buf[1], &write_req[3], 5u);
    VSF_TEST_ASSERT_EQ(__vsf_test_btstack_l1_att.read_hits, 1u);
}
#endif

static void __vsf_test_btstack_l1_case_l2cap_and_util(void)
{
    btstack_memory_init();
    vsf_test_btstack_ensure_run_loop();

    /* BD_ADDR string / reverse round-trip */
    bd_addr_t parsed = { 0 };
    bd_addr_t reversed = { 0 };
    VSF_TEST_ASSERT_EQ(sscanf_bd_addr("C0:49:EF:EB:15:84", parsed), 1);
    reverse_bd_addr(parsed, reversed);
    VSF_TEST_ASSERT_HEX_EQ(reversed[0], 0x84u);
    VSF_TEST_ASSERT_HEX_EQ(reversed[5], 0xC0u);
    VSF_TEST_ASSERT(strcmp(bd_addr_to_str(parsed), "C0:49:EF:EB:15:84") == 0);

    /* L2CAP service registration / duplicate guard / unregistration */
    hci_init(&__vsf_test_btstack_l1_dummy_transport, NULL);
    l2cap_init();
    uint8_t st = l2cap_register_service(&__vsf_test_btstack_l1_l2cap_cb, VSF_TEST_BTSTACK_L1_TEST_PSM, 256u, LEVEL_0);
    VSF_TEST_ASSERT_EQ(st, ERROR_CODE_SUCCESS);
    st = l2cap_register_service(&__vsf_test_btstack_l1_l2cap_cb, VSF_TEST_BTSTACK_L1_TEST_PSM, 256u, LEVEL_0);
    VSF_TEST_ASSERT_EQ(st, L2CAP_SERVICE_ALREADY_REGISTERED);
    st = l2cap_unregister_service(VSF_TEST_BTSTACK_L1_TEST_PSM);
    VSF_TEST_ASSERT_EQ(st, ERROR_CODE_SUCCESS);
    st = l2cap_register_service(&__vsf_test_btstack_l1_l2cap_cb, VSF_TEST_BTSTACK_L1_TEST_PSM, 256u, LEVEL_0);
    VSF_TEST_ASSERT_EQ(st, ERROR_CODE_SUCCESS);
    (void)l2cap_unregister_service(VSF_TEST_BTSTACK_L1_TEST_PSM);
    l2cap_deinit();
    hci_close();
}

static void __vsf_test_btstack_l1_case_sdp_record(void)
{
    uint8_t spp_record[160];
    memset(spp_record, 0, sizeof(spp_record));
    spp_create_sdp_record(spp_record, 0x10001u, 1, "VSF-L1-SPP");

    uint32_t rec_len = de_get_len(spp_record);
    VSF_TEST_ASSERT_RANGE((int64_t)rec_len, 24, (int64_t)sizeof(spp_record));
    VSF_TEST_ASSERT_EQ(de_get_element_type(spp_record), DE_DES);

    des_iterator_t it;
    uint16_t attr_count = 0u;
    bool saw_handle_attr = false;
    bool saw_proto_list = false;
    for (des_iterator_init(&it, spp_record); des_iterator_has_more(&it); des_iterator_next(&it)) {
        if ((attr_count & 1u) == 0u) {
            uint32_t attr_id = 0u;
            if (de_element_get_uint16(des_iterator_get_element(&it), (uint16_t *)&attr_id)) {
                if (attr_id == BLUETOOTH_ATTRIBUTE_SERVICE_RECORD_HANDLE) {
                    saw_handle_attr = true;
                } else if (attr_id == BLUETOOTH_ATTRIBUTE_PROTOCOL_DESCRIPTOR_LIST) {
                    saw_proto_list = true;
                }
            }
        }
        attr_count++;
    }
    VSF_TEST_ASSERT(saw_handle_attr);
    VSF_TEST_ASSERT(saw_proto_list);
    VSF_TEST_ASSERT((attr_count & 1u) == 0u);
    VSF_TEST_ASSERT(attr_count >= 6u);

    btstack_memory_init();
    vsf_test_btstack_ensure_run_loop();
    hci_init(&__vsf_test_btstack_l1_dummy_transport, NULL);
    l2cap_init();
    sdp_init();
    VSF_TEST_ASSERT_EQ(sdp_register_service(spp_record), 0u);
    sdp_unregister_service(0x10001u);
    sdp_deinit();
    (void)l2cap_unregister_service(BLUETOOTH_PSM_SDP);
    l2cap_deinit();
    hci_close();
}

static void __vsf_test_btstack_l1_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __vsf_test_btstack_l1_case_ad_parser();
        break;
    case 1u:
#ifdef ENABLE_BLE
        __vsf_test_btstack_l1_case_att_db();
#else
        VSF_TEST_SKIP("ble_not_enabled");
#endif
        break;
    case 2u:
        __vsf_test_btstack_l1_case_l2cap_and_util();
        break;
    case 3u:
        __vsf_test_btstack_l1_case_sdp_record();
        break;
    default:
        VSF_TEST_SKIP("unknown_case");
        break;
    }
}

#endif
