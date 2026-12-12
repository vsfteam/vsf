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

#include <string.h>

#include "btstack.h"
#include "btstack_run_loop_vsf.h"
#include "vsf_test_btstack_common.h"

/*============================ MACROS ========================================*/

#ifndef VSF_BTSTACK_CFG_PRIORITY
#   define VSF_BTSTACK_CFG_PRIORITY             vsf_prio_0
#endif

#define VSF_TEST_BTSTACK_L0_TIMER_MS            20u
#define VSF_TEST_BTSTACK_L0_TIMEOUT_MS          10000u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_btstack_l0_state_t {
    vsf_eda_t eda;
    vsf_test_ctx_t *tc;
    const hci_transport_t *transport;
    btstack_packet_callback_registration_t hci_evt_reg;
    btstack_timer_source_t timer;
    uint32_t timer_start_ms;
    uint32_t timer_elapsed_ms;
    bool timer_fired;
    bool working_seen;
    bool halting;
    bool done;
    bool hci_inited;
    bd_addr_t local_addr;
} vsf_test_btstack_l0_state_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_btstack_l0_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv);
static void __vsf_test_btstack_l0_teardown(vsf_test_ctx_t *tc, const void *inst);
static void __vsf_test_btstack_l0_eda(vsf_eda_t *eda, vsf_evt_t evt);
static void __vsf_test_btstack_l0_on_timer(btstack_timer_source_t *ts);
static void __vsf_test_btstack_l0_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                 uint16_t size);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_test_btstack_l0_state_t __vsf_test_btstack_l0_state;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_btstack_l0_suite = {
    .name       = "btstack.l0.vhci",
    .tags       = "bt,l0,vhci",
    .cap_req    = "btstack.hci",
    .exec_mode  = VSF_TEST_EXEC_EDA,
    .case_count = 1u,
    .timeout_ms = VSF_TEST_BTSTACK_L0_TIMEOUT_MS,
    .run_fn     = __vsf_test_btstack_l0_run,
    .teardown   = __vsf_test_btstack_l0_teardown,
};

VSF_TEST_SUITE_REGISTER(vsf_test_btstack_l0_suite);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_test_btstack_l0_finish(vsf_test_result_t result)
{
    if (__vsf_test_btstack_l0_state.done) {
        return;
    }
    __vsf_test_btstack_l0_state.done = true;
    btstack_run_loop_remove_timer(&__vsf_test_btstack_l0_state.timer);
    if (__vsf_test_btstack_l0_state.tc != NULL) {
        vsf_test_finish(__vsf_test_btstack_l0_state.tc, result);
    }
}

static bool __vsf_test_btstack_l0_bda_nonzero(const bd_addr_t addr)
{
    for (size_t i = 0u; i < 6u; i++) {
        if (addr[i] != 0u) {
            return true;
        }
    }
    return false;
}

static void __vsf_test_btstack_l0_try_halt(void)
{
    if (!__vsf_test_btstack_l0_state.working_seen || !__vsf_test_btstack_l0_state.timer_fired ||
        __vsf_test_btstack_l0_state.halting || __vsf_test_btstack_l0_state.done) {
        return;
    }

    if (!__vsf_test_btstack_l0_bda_nonzero(__vsf_test_btstack_l0_state.local_addr)) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "bda_nonzero", "non-zero bd_addr",
                             "00:00:00:00:00:00");
        __vsf_test_btstack_l0_finish(VSF_TEST_RESULT_FAIL);
        return;
    }

    const char *bda_str = bd_addr_to_str(__vsf_test_btstack_l0_state.local_addr);
    vsf_test_metric("bda", "%s", bda_str);
    vsf_test_metric("run_loop_timer_ms", "%lu", (unsigned long)__vsf_test_btstack_l0_state.timer_elapsed_ms);
    vsf_test_step("working", "state=ok bda=%s", bda_str);
    vsf_test_printf("BTSTACK: HCI_STATE_WORKING BDA=%s\n", bda_str);
    vsf_test_printf("PASS: BTSTACK_VHCI_WORKING\n");

    __vsf_test_btstack_l0_state.halting = true;
    hci_power_control(HCI_POWER_OFF);
}

static void __vsf_test_btstack_l0_on_timer(btstack_timer_source_t *ts)
{
    VSF_UNUSED_PARAM(ts);
    if (__vsf_test_btstack_l0_state.done) {
        return;
    }
    uint32_t now_ms = btstack_run_loop_get_time_ms();
    __vsf_test_btstack_l0_state.timer_elapsed_ms = (now_ms >= __vsf_test_btstack_l0_state.timer_start_ms)
                                                       ? (now_ms - __vsf_test_btstack_l0_state.timer_start_ms)
                                                       : 0u;
    __vsf_test_btstack_l0_state.timer_fired = true;
    __vsf_test_btstack_l0_try_halt();
}

static void __vsf_test_btstack_l0_packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet,
                                                 uint16_t size)
{
    VSF_UNUSED_PARAM(channel);
    VSF_UNUSED_PARAM(size);

    if ((packet_type != HCI_EVENT_PACKET) || (packet == NULL) || __vsf_test_btstack_l0_state.done) {
        return;
    }
    if (hci_event_packet_get_type(packet) != BTSTACK_EVENT_STATE) {
        return;
    }

    uint8_t state = btstack_event_state_get_state(packet);
    if ((state == HCI_STATE_WORKING) && !__vsf_test_btstack_l0_state.working_seen) {
        gap_local_bd_addr(__vsf_test_btstack_l0_state.local_addr);
        __vsf_test_btstack_l0_state.working_seen = true;
        __vsf_test_btstack_l0_try_halt();
    } else if ((state == HCI_STATE_OFF) && __vsf_test_btstack_l0_state.halting) {
        vsf_test_step("power_off", "state=ok");
        __vsf_test_btstack_l0_finish(VSF_TEST_RESULT_PASS);
    }
}

static void __vsf_test_btstack_l0_eda(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    if (evt != VSF_EVT_INIT) {
        return;
    }

    btstack_memory_init();
    vsf_test_btstack_ensure_run_loop();

    __vsf_test_btstack_l0_state.timer_start_ms = btstack_run_loop_get_time_ms();
    btstack_run_loop_set_timer_handler(&__vsf_test_btstack_l0_state.timer, __vsf_test_btstack_l0_on_timer);
    btstack_run_loop_set_timer(&__vsf_test_btstack_l0_state.timer, VSF_TEST_BTSTACK_L0_TIMER_MS);
    btstack_run_loop_add_timer(&__vsf_test_btstack_l0_state.timer);

    hci_init(__vsf_test_btstack_l0_state.transport, NULL);
    __vsf_test_btstack_l0_state.hci_inited = true;
    __vsf_test_btstack_l0_state.hci_evt_reg.callback = &__vsf_test_btstack_l0_packet_handler;
    hci_add_event_handler(&__vsf_test_btstack_l0_state.hci_evt_reg);
    hci_power_control(HCI_POWER_ON);
    vsf_eda_return();
}

static void __vsf_test_btstack_l0_run(vsf_test_ctx_t *tc, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);

    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst;
    const hci_transport_t *transport = (vt_inst != NULL) ? (const hci_transport_t *)vt_inst->handle : NULL;
    if (transport == NULL) {
        vsf_test_skip(__FILE__, (uint32_t)__LINE__, __func__, "no_hci_transport");
        return;
    }

    memset(&__vsf_test_btstack_l0_state, 0, sizeof(__vsf_test_btstack_l0_state));
    __vsf_test_btstack_l0_state.tc = tc;
    __vsf_test_btstack_l0_state.transport = transport;

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = __vsf_test_btstack_l0_eda,
        .priority      = VSF_BTSTACK_CFG_PRIORITY,
    };
    if (vsf_eda_start(&__vsf_test_btstack_l0_state.eda, &cfg) != VSF_ERR_NONE) {
        vsf_test_assert_fail(__FILE__, (uint32_t)__LINE__, __func__, "vsf_eda_start", "VSF_ERR_NONE", "err");
        __vsf_test_btstack_l0_finish(VSF_TEST_RESULT_FAIL);
    }
}

static void __vsf_test_btstack_l0_teardown(vsf_test_ctx_t *tc, const void *inst)
{
    VSF_UNUSED_PARAM(tc);
    VSF_UNUSED_PARAM(inst);
    btstack_run_loop_remove_timer(&__vsf_test_btstack_l0_state.timer);
    if (__vsf_test_btstack_l0_state.hci_inited) {
        hci_remove_event_handler(&__vsf_test_btstack_l0_state.hci_evt_reg);
        hci_close();
        __vsf_test_btstack_l0_state.hci_inited = false;
    }
    __vsf_test_btstack_l0_state.done = true;
}

#endif
