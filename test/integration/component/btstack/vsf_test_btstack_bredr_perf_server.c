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

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

void vsf_test_btstack_bredr_server_init(vsf_test_btstack_bredr_state_t *s, btstack_packet_handler_t handler)
{
    gap_discoverable_control(1u);
    gap_connectable_control(1u);
    if (s->proto == VSF_TEST_BTSTACK_BREDR_PROTO_L2CAP) {
        (void)l2cap_register_service(handler, s->psm, VSF_TEST_BTSTACK_BREDR_L2CAP_MTU, LEVEL_0);
        return;
    }

    (void)rfcomm_register_service(handler, s->rfcomm_ch, 0xffffu);
    memset(s->sdp_service_buf, 0, sizeof(s->sdp_service_buf));
    spp_create_sdp_record(s->sdp_service_buf, sdp_create_service_record_handle(), s->rfcomm_ch, "VSF-BREDR-PERF");
    (void)sdp_register_service(s->sdp_service_buf);
}

void vsf_test_btstack_bredr_server_on_ready(const vsf_test_btstack_bredr_state_t *s)
{
    vsf_test_step("ready", "addr=%s proto=%s links=%u", bd_addr_to_str(s->local_addr),
                  (s->proto == VSF_TEST_BTSTACK_BREDR_PROTO_L2CAP) ? "l2cap" : "rfcomm", (unsigned)s->target_links);
}

bool vsf_test_btstack_bredr_server_handle_incoming(const vsf_test_btstack_bredr_state_t *s, uint8_t event,
                                                   uint8_t *packet)
{
    if ((event != L2CAP_EVENT_INCOMING_CONNECTION) && (event != RFCOMM_EVENT_INCOMING_CONNECTION)) {
        return false;
    }

    bool accept = (s->role == VSF_TEST_BTSTACK_PERF_ROLE_SERVER) && (s->opened_count < s->target_links);
    if (event == L2CAP_EVENT_INCOMING_CONNECTION) {
        uint16_t local_cid = l2cap_event_incoming_connection_get_local_cid(packet);
        if (accept) {
            l2cap_accept_connection(local_cid);
        } else {
            l2cap_decline_connection(local_cid);
        }
    } else {
        uint16_t rfcomm_cid = rfcomm_event_incoming_connection_get_rfcomm_cid(packet);
        if (accept) {
            (void)rfcomm_accept_connection(rfcomm_cid);
        } else {
            (void)rfcomm_decline_connection(rfcomm_cid);
        }
    }
    return true;
}

#else
typedef int __vsf_test_btstack_bredr_server_unused_t;
#endif
