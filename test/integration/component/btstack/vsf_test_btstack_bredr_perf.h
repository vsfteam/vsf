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

#ifndef __VSF_TEST_BTSTACK_BREDR_PERF_H__
#define __VSF_TEST_BTSTACK_BREDR_PERF_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_USE_BTSTACK == ENABLED) && (VSF_TEST_CFG_USE_EDA == ENABLED)

#include "btstack.h"
#include "btstack_run_loop_vsf.h"
#include "vsf_test_btstack_common.h"

#ifdef ENABLE_CLASSIC
#include "classic/btstack_link_key_db_memory.h"
#include "classic/rfcomm.h"
#include "classic/sdp_server.h"
#include "classic/sdp_util.h"
#include "classic/spp_server.h"

/*============================ MACROS ========================================*/

#define VSF_TEST_BTSTACK_BREDR_MAX_LINKS       2u
#define VSF_TEST_BTSTACK_BREDR_L2CAP_MTU       1021u
#define VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES   4u

/*============================ TYPES =========================================*/

typedef enum vsf_test_btstack_bredr_proto_t {
    VSF_TEST_BTSTACK_BREDR_PROTO_L2CAP = 0,
    VSF_TEST_BTSTACK_BREDR_PROTO_RFCOMM,
} vsf_test_btstack_bredr_proto_t;

typedef enum vsf_test_btstack_bredr_rate_t {
    VSF_TEST_BTSTACK_BREDR_RATE_1M = 0,
    VSF_TEST_BTSTACK_BREDR_RATE_2M,
    VSF_TEST_BTSTACK_BREDR_RATE_3M,
    VSF_TEST_BTSTACK_BREDR_RATE_MIX_AUTO,
    VSF_TEST_BTSTACK_BREDR_RATE_MIX_SWITCH,
    VSF_TEST_BTSTACK_BREDR_RATE_MIX_MULTI,
} vsf_test_btstack_bredr_rate_t;

typedef enum vsf_test_btstack_bredr_stage_t {
    VSF_TEST_BTSTACK_BREDR_STAGE_IDLE = 0,
    VSF_TEST_BTSTACK_BREDR_STAGE_SETTLE,
    VSF_TEST_BTSTACK_BREDR_STAGE_ACTIVE,
    VSF_TEST_BTSTACK_BREDR_STAGE_DRAIN,
    VSF_TEST_BTSTACK_BREDR_STAGE_CLOSED,
} vsf_test_btstack_bredr_stage_t;

typedef struct vsf_test_btstack_bredr_link_t {
    bool in_use;
    uint8_t slot_idx;
    hci_con_handle_t con_handle;
    bd_addr_t remote_addr;
    uint16_t cid;
    uint16_t mtu;
    uint16_t eff_pkt_len;
    vsf_test_btstack_bredr_rate_t base_rate;
    vsf_test_btstack_bredr_stage_t stage;

    uint16_t requested_mask;
    uint16_t actual_mask;
    bool pkt_type_pending;
    bool pkt_type_confirmed;
    bool rssi_pending;
    bool rssi_valid;
    int8_t rssi;

    bool tx_enabled;
    bool rx_enabled;
    bool tx_stopped;
    bool in_tx_cb;
    bool closing;
    bool closed;

    vsf_test_btstack_perf_stats_t stats;
    uint16_t rx_accum_len;
    uint8_t rx_accum[1024];

    uint8_t phase_idx;
    uint64_t phase_start_us;
    uint64_t phase_tx_bytes_base;
    uint64_t phase_rx_bytes_base;
    uint64_t phase_tx_bytes[VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES];
    uint64_t phase_rx_bytes[VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES];
    uint64_t phase_dur_us[VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES];
    uint16_t phase_mask[VSF_TEST_BTSTACK_BREDR_SWITCH_PHASES];

    btstack_timer_source_t phase_timer;
    btstack_timer_source_t tx_yield_timer;
} vsf_test_btstack_bredr_link_t;

typedef struct vsf_test_btstack_bredr_state_t {
    vsf_test_btstack_perf_ctx_t perf;
    vsf_test_btstack_perf_role_t role;
    vsf_test_btstack_bredr_proto_t proto;
    vsf_test_btstack_bredr_rate_t rate;
    vsf_test_btstack_perf_dir_t dir;
    uint16_t psm;
    uint8_t rfcomm_ch;
    uint16_t req_pkt_len;
    uint32_t dur_ms;
    uint32_t settle_ms;
    uint8_t target_links;
    uint8_t tx_burst;
    bd_addr_t peer_addr;
    bd_addr_t local_addr;
    uint8_t opened_count;
    uint8_t closed_count;
    uint8_t sdp_service_buf[180];
    uint8_t tx_pkt_buf[1024];
    vsf_test_btstack_bredr_link_t links[VSF_TEST_BTSTACK_BREDR_MAX_LINKS];
} vsf_test_btstack_bredr_state_t;

/*============================ PROTOTYPES ====================================*/

extern vsf_test_btstack_bredr_state_t *vsf_test_btstack_bredr_get_state(void);
extern void vsf_test_btstack_bredr_abort(const char *file, uint32_t line, const char *func, const char *expr,
                                         const char *expect, const char *actual);
extern void vsf_test_btstack_bredr_schedule_tx(vsf_test_btstack_bredr_link_t *link);
extern void vsf_test_btstack_bredr_disconnect_link(vsf_test_btstack_bredr_link_t *link);

extern void vsf_test_btstack_bredr_server_init(vsf_test_btstack_bredr_state_t *s, btstack_packet_handler_t handler);
extern void vsf_test_btstack_bredr_server_on_ready(const vsf_test_btstack_bredr_state_t *s);
extern bool vsf_test_btstack_bredr_server_handle_incoming(const vsf_test_btstack_bredr_state_t *s, uint8_t event,
                                                          uint8_t *packet);

extern void vsf_test_btstack_bredr_client_init(void);
extern void vsf_test_btstack_bredr_client_on_ready(vsf_test_btstack_bredr_state_t *s, btstack_packet_handler_t handler);
extern const char *vsf_test_btstack_bredr_rate_name(vsf_test_btstack_bredr_rate_t rate);
extern vsf_test_btstack_bredr_rate_t vsf_test_btstack_bredr_switch_rate(uint8_t phase_idx);
extern uint16_t vsf_test_btstack_bredr_rate_to_hci_mask(vsf_test_btstack_bredr_rate_t rate);
extern void vsf_test_btstack_bredr_pump_hci_cmds(vsf_test_btstack_bredr_state_t *s);
extern void vsf_test_btstack_bredr_on_phase_timer(btstack_timer_source_t *ts);

#endif /* ENABLE_CLASSIC */
#endif /* VSF_USE_TEST && VSF_USE_BTSTACK && VSF_TEST_CFG_USE_EDA */
#endif /* __VSF_TEST_BTSTACK_BREDR_PERF_H__ */
/* EOF */
