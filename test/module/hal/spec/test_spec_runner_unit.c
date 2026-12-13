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

#include "component/test/vsf_test/vsf_test.h"
#include "hal/driver/driver.h"
#include "hal_spec_mock_driver.h"
#include "component/test/vsf_test/vsf_spec_runner.h"
#include "component/test/vsf_test/vsf_spec_seq.h"
#include "vsf_test_arch_spec.h"
#include "vsf_test_hal_spec_flash.h"
#include "vsf_test_hal_spec_sync.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct unit_dev_t {
    uint8_t inited;
    uint8_t enabled;
    uint32_t init_mode;
    uint32_t cap_arg;
    uint32_t irq_mask;
    uint32_t last_custom_arg0;
    uint32_t last_custom_arg1;
    uint8_t xfer_active;
    uint8_t stuck_busy;
    uint8_t inject_rx_zero;
    uint8_t rx_pat_mode;
    uint32_t init_calls;
    uint32_t fini_calls;
    uint32_t enable_calls;
    uint32_t disable_calls;
    uint32_t cancel_calls;
    uint32_t irq_en_calls;
    uint32_t irq_dis_calls;
    char trace_log[256];
    vsf_spec_state_t *last_state;
} unit_dev_t;

/*============================ PROTOTYPES ====================================*/

static int __unit_port_write(void *target, const void *buf, uint32_t len);
static int __unit_port_read_byte(void *target, uint8_t *ch_out);
static uint64_t __unit_port_uptime_us(void *target);
static void __unit_port_delay_ms(void *target, uint32_t ms);
static void __unit_port_wdt_feed(void *target);

/*============================ LOCAL VARIABLES ===============================*/

static char s_out_buf[8192];
static size_t s_out_len = 0u;
static const char *s_in_script = NULL;
static size_t s_in_pos = 0u;
static uint64_t s_uptime_us = 1000u;
static uint32_t s_wdt_feeds = 0u;

typedef struct unit_sync_evt_t {
    uint64_t at_us;
    uint8_t level;
    uint8_t fire_isr;
    uint8_t fired;
} unit_sync_evt_t;

typedef struct unit_sync_wire_t {
    uint8_t enabled;
    uint8_t peer_level;
    uint8_t self_is_output;
    uint8_t self_out_level;
    uint8_t exti_armed;
    uint8_t auto_reply_on_self_release;
    uint32_t set_output_calls;
    uint32_t set_input_calls;
    uint32_t disarm_calls;
    vsf_spec_sync_ctx_t *armed_sync_ctx;
    unit_sync_evt_t evts[16];
    uint16_t evt_count;
} unit_sync_wire_t;

static unit_sync_wire_t s_sync_wire;

static const vsf_test_port_t s_unit_port = {
    .target = NULL,
    .write = __unit_port_write,
    .read_byte = __unit_port_read_byte,
    .uptime_us = __unit_port_uptime_us,
    .delay_ms = __unit_port_delay_ms,
    .wdt_feed = __unit_port_wdt_feed,
    .board_profile = "board=spec-unit",
};

static unit_dev_t s_dev;
static vsf_test_t s_engine;
static vsf_spec_runner_t s_spec_runner;
static vsf_spec_state_t s_spec_state;
static vsf_spec_seq_t s_spec_seq;
static vsf_spec_flash_ctx_t s_flash_ctx;
static vsf_spec_sync_ctx_t s_sync_ctx;
static const vsf_spec_ops_t s_unit_ops;
static const vsf_spec_case_t *s_active_case = NULL;
static const vsf_spec_ops_t *s_active_ops = NULL;
static void *s_active_inst = NULL;

/*============================ IMPLEMENTATION ================================*/

static int __unit_port_write(void *target, const void *buf, uint32_t len)
{
    VSF_UNUSED_PARAM(target);
    if ((buf == NULL) || (len == 0u)) {
        return 0;
    }
    size_t avail = sizeof(s_out_buf) - 1u - s_out_len;
    size_t copy_len = ((size_t)len < avail) ? (size_t)len : avail;
    if (copy_len > 0u) {
        memcpy(s_out_buf + s_out_len, buf, copy_len);
        s_out_len += copy_len;
        s_out_buf[s_out_len] = '\0';
    }
    return (int)len;
}

static int __unit_port_read_byte(void *target, uint8_t *ch_out)
{
    VSF_UNUSED_PARAM(target);
    if ((s_in_script == NULL) || (s_in_script[s_in_pos] == '\0')) {
        return -1;
    }
    if (ch_out != NULL) {
        *ch_out = (uint8_t)s_in_script[s_in_pos++];
    }
    return 1;
}

static uint64_t __unit_port_uptime_us(void *target)
{
    VSF_UNUSED_PARAM(target);
    return s_uptime_us;
}

static uint8_t __unit_sync_wire_level(void)
{
    if (s_sync_wire.self_is_output != 0u) {
        return s_sync_wire.self_out_level;
    }
    return s_sync_wire.peer_level;
}

static void __unit_sync_schedule(uint64_t delay_ms, uint8_t level, uint8_t fire_isr)
{
    if (s_sync_wire.evt_count < dimof(s_sync_wire.evts)) {
        s_sync_wire.evts[s_sync_wire.evt_count++] = (unit_sync_evt_t){
            .at_us = s_uptime_us + (delay_ms * 1000ULL),
            .level = level,
            .fire_isr = fire_isr,
            .fired = 0u,
        };
    }
}

static void __unit_sync_pump_events(void)
{
    if (s_sync_wire.enabled == 0u) {
        return;
    }
    for (uint16_t i = 0u; i < s_sync_wire.evt_count; i++) {
        unit_sync_evt_t *ev = &s_sync_wire.evts[i];
        if ((ev->fired == 0u) && (s_uptime_us >= ev->at_us)) {
            ev->fired = 1u;
            s_sync_wire.peer_level = ev->level;
            if ((ev->fire_isr != 0u) && (s_sync_wire.exti_armed != 0u) && (s_sync_wire.armed_sync_ctx != NULL)) {
                vsf_spec_sync_on_exti_isr(s_sync_wire.armed_sync_ctx);
            }
        }
    }
}

static void __unit_port_delay_ms(void *target, uint32_t ms)
{
    VSF_UNUSED_PARAM(target);
    for (uint32_t i = 0u; i < ms; i++) {
        s_uptime_us += 1000ULL;
        __unit_sync_pump_events();
    }
}

static void __unit_port_wdt_feed(void *target)
{
    VSF_UNUSED_PARAM(target);
    s_wdt_feeds++;
}

static void __unit_reset(void)
{
    memset(&s_dev, 0, sizeof(s_dev));
    memset(&s_sync_wire, 0, sizeof(s_sync_wire));
    s_out_len = 0u;
    s_out_buf[0] = '\0';
    s_in_script = NULL;
    s_in_pos = 0u;
    s_uptime_us = 1000u;
    s_wdt_feeds = 0u;
    s_active_case = NULL;
    s_active_ops = &s_unit_ops;
    s_active_inst = &s_dev;
    vsf_test_init(&s_engine, &s_unit_port);
    vsf_spec_runner_init(&s_spec_runner, &s_spec_state);
    vsf_spec_runner_attach(&s_spec_runner, &s_engine);
    vsf_spec_flash_init(&s_flash_ctx);
    vsf_spec_flash_attach(&s_flash_ctx, &s_spec_runner);
    vsf_spec_sync_init(&s_sync_ctx, &s_engine);
    vsf_spec_sync_attach(&s_sync_ctx, &s_spec_runner);
}

static void __append_trace(unit_dev_t *dev, const char *tok)
{
    size_t cur = strlen(dev->trace_log);
    if (cur + strlen(tok) + 2u < sizeof(dev->trace_log)) {
        if (cur > 0u) {
            strcat(dev->trace_log, ",");
        }
        strcat(dev->trace_log, tok);
    }
}

static void __unit_sim_hook(const char *periph_name, void *inst_ptr, uint32_t event_type)
{
    VSF_UNUSED_PARAM(periph_name);
    unit_dev_t *dev = (unit_dev_t *)inst_ptr;
    if (dev->last_state == NULL) {
        return;
    }
    if (event_type == (uint32_t)VSF_SPEC_SIM_CPL) {
        uint32_t off = (dev->last_state->buf_offset < 4u) ? (uint32_t)dev->last_state->buf_offset : 0u;
        if (dev->rx_pat_mode == 1u) {
            vsf_spec_fill_pattern(&dev->last_state->rx_buf[off], dev->last_state->tx_len, "slave",
                                  (uint32_t)VSF_SPEC_PAT_SLAVE);
        } else {
            memcpy(&dev->last_state->rx_buf[off], &dev->last_state->tx_buf[off], dev->last_state->tx_len);
        }
        dev->last_state->actual_tx_cnt = dev->last_state->tx_len;
        dev->last_state->actual_rx_cnt = dev->inject_rx_zero ? 0u : dev->last_state->tx_len;
        dev->last_state->rx_len = dev->inject_rx_zero ? 0u : dev->last_state->tx_len;
        dev->xfer_active = 0u;
        vsf_spec_on_irq(dev->last_state, 0x01u, true);
    } else if (event_type == (uint32_t)VSF_SPEC_SIM_ERR) {
        dev->xfer_active = 0u;
        vsf_spec_on_irq(dev->last_state, 0x02u, true);
    }
}

static vsf_err_t __unit_exec_step(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                  const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    unit_dev_t *dev = (unit_dev_t *)inst_ptr;
    dev->last_state = state;

    /* Verify static pool 16-byte alignment on buffers. */
    assert((((uintptr_t)state->tx_buf) % 16u) == 0u);
    assert((((uintptr_t)state->rx_buf) % 16u) == 0u);
    assert((((uintptr_t)state->rx_expect_buf) % 16u) == 0u);

    switch (step->op) {
    case VSF_SPEC_OP_INIT:
        dev->inited = 1u;
        dev->init_mode = step->arg1;
        dev->init_calls++;
        __append_trace(dev, "INIT");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_FINI:
        dev->inited = 0u;
        dev->fini_calls++;
        __append_trace(dev, "FINI");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE:
        dev->enabled = 1u;
        dev->enable_calls++;
        __append_trace(dev, "EN");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_DISABLE:
        if (dev->stuck_busy != 0u) {
            return VSF_ERR_BUSY;
        }
        dev->enabled = 0u;
        dev->disable_calls++;
        __append_trace(dev, "DIS");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_DISABLE_ONCE:
        if (dev->xfer_active != 0u) {
            return vsf_spec_map_fsm_rt(-1); /* fsm_rt_err -> VSF_ERR_BUSY */
        }
        dev->enabled = 0u;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_ENABLE:
        dev->irq_mask |= step->arg1;
        dev->irq_en_calls++;
        __append_trace(dev, "IRQ_EN");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE:
        dev->irq_mask &= ~step->arg1;
        dev->irq_dis_calls++;
        __append_trace(dev, "IRQ_DIS");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CAP_CHECK:
        dev->cap_arg = step->arg1;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER:
        state->tx_len = step->arg0;
        dev->last_custom_arg0 = step->arg0;
        dev->last_custom_arg1 = step->arg1;
        dev->xfer_active = 1u;
        __append_trace(dev, "XFER");
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        dev->last_custom_arg0 = step->arg0;
        dev->last_custom_arg1 = step->arg1;
        if (step->arg0 == 98u) {
            return (vsf_err_t)step->arg1;
        }
        if ((step->arg0 == 99u) && (dev->enable_calls == step->arg1)) {
            return VSF_ERR_BUSY;
        }
        if (step->arg0 == 10u) {
            state->buf_offset = (uint8_t)(step->arg1 & 3u);
        } else if (step->arg0 == 11u) {
            /* Inject 1-byte trailing overrun right past rx_buf[off + len] */
            uint32_t idx = (uint32_t)state->buf_offset + step->arg1;
            if (idx < (uint32_t)VSF_SPEC_BUF_SIZE) {
                state->rx_buf[idx] ^= 0xFFu;
            }
        } else if (step->arg0 == 12u) {
            /* Inject 1-byte leading underrun at rx_buf[0] */
            state->rx_buf[0] ^= 0xFFu;
        }
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CANCEL:
        dev->cancel_calls++;
        __append_trace(dev, "CANCEL");
        if (dev->stuck_busy == 0u) {
            dev->xfer_active = 0u;
        }
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_EXPECT_BUSY:
        state->busy = (dev->stuck_busy != 0u) ? 1u : dev->xfer_active;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NONE;
    }
}

static void __unit_sync_cnt(void *inst_ptr, vsf_spec_state_t *state)
{
    unit_dev_t *dev = (unit_dev_t *)inst_ptr;
    if (dev->inject_rx_zero != 0u) {
        state->rx_len = 0u;
        state->actual_rx_cnt = 0u;
    }
}

static const vsf_spec_ops_t s_unit_ops = {
    .periph_name = "unit_periph",
    .exec_step = __unit_exec_step,
    .sync_xfer_cnt = __unit_sync_cnt,
};

static void __suite_runner(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);
    assert(s_active_case != NULL);
    assert(s_active_ops != NULL);
    vsf_spec_run_case(&s_spec_runner, runner, s_active_ops, s_active_inst, s_active_case);
}

static const vsf_test_suite_t s_unit_suite = {
    .name = "spec_unit_suite",
    .tags = "unit,spec",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn = __suite_runner,
};

static void __test_double_wait_cb_and_rx_expect_pat(void)
{
    static const vsf_spec_step_t steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
        VSF_SPEC_STEP_START_XFER(16u, 0u),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, 0x01u),
        VSF_SPEC_STEP_EXPECT_CB(1u),
        VSF_SPEC_STEP_EXPECT_DATA(16u),
        VSF_SPEC_STEP_START_XFER(16u, 0u),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, 0x01u),
        VSF_SPEC_STEP_EXPECT_CB(2u),
        VSF_SPEC_STEP_EXPECT_DATA(16u),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t test_case = { "double_wait_cb", steps, (uint16_t)dimof(steps) };

    __unit_reset();
    vsf_spec_register_sim_hook(&s_spec_runner, __unit_sim_hook);
    s_dev.rx_pat_mode = 1u;
    s_active_case = &test_case;

    vsf_test_result_t r = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL,
                                                  "tx_pat=master,rx_expect_pat=slave");
    assert(r == VSF_TEST_RESULT_PASS);
    assert(s_dev.init_calls == 1u);
    /* Normal FINI already cleaned up -> cleanup must NOT double-fini or double-disable. */
    assert(s_dev.fini_calls == 1u);
    assert(s_dev.disable_calls == 1u);
}

static void __test_wait_cb_timeout_fails(void)
{
    static const vsf_spec_step_t steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
        VSF_SPEC_STEP_START_XFER(16u, 0u),
        VSF_SPEC_STEP_WAIT_CB(15u, 0x01u),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t test_case = { "wait_cb_timeout", steps, (uint16_t)dimof(steps) };

    __unit_reset();
    s_active_case = &test_case;
    vsf_test_result_t r = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL);
    assert(r == VSF_TEST_RESULT_FAIL);
    assert(s_wdt_feeds > 0u);
    assert(strstr(s_out_buf, "op=WAIT_CB timeout_ms=15") != NULL);
    /* Cleanup via longjmp must have run Quint sequence cleanly. */
    assert(strcmp(s_dev.trace_log, "INIT,EN,IRQ_EN,XFER,CANCEL,IRQ_DIS,DIS,FINI") == 0);
}

static void __test_expect_data_rx_zero_fails(void)
{
    static const vsf_spec_step_t steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
        VSF_SPEC_STEP_START_XFER(16u, 0u),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, 0x01u),
        VSF_SPEC_STEP_EXPECT_DATA(16u),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t test_case = { "rx_len_zero", steps, (uint16_t)dimof(steps) };

    __unit_reset();
    vsf_spec_register_sim_hook(&s_spec_runner, __unit_sim_hook);
    s_dev.inject_rx_zero = 1u;
    s_active_case = &test_case;

    vsf_test_result_t r = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL);
    assert(r == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "op=EXPECT_DATA rx_len=0") != NULL);
    assert(strcmp(s_dev.trace_log, "INIT,EN,IRQ_EN,XFER,IRQ_DIS,DIS,FINI") == 0);
}

static void __test_disable_once_busy(void)
{
    static const vsf_spec_step_t steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
        VSF_SPEC_STEP_START_XFER(16u, 0u),
        VSF_SPEC_STEP_DISABLE_ONCE(),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_BUSY),
        VSF_SPEC_STEP_CANCEL(),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t test_case = { "disable_once", steps, (uint16_t)dimof(steps) };

    __unit_reset();
    s_active_case = &test_case;
    vsf_test_result_t r = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL);
    assert(r == VSF_TEST_RESULT_PASS);
}

static void __test_cleanup_timeout_locks_pool_and_faults(void)
{
    static const vsf_spec_step_t steps_hang[] = {
        VSF_SPEC_STEP_INIT(0),           VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u), VSF_SPEC_STEP_START_XFER(16u, 0u),
        VSF_SPEC_STEP_EXPECT_BUSY(0u), /* longjmp out with stuck_busy=1 */
    };
    static const vsf_spec_step_t steps_next[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t hang_case = { "hang_cleanup", steps_hang, (uint16_t)dimof(steps_hang) };
    static const vsf_spec_case_t next_case = { "next_after_lock", steps_next, (uint16_t)dimof(steps_next) };

    __unit_reset();
    assert(vsf_test_register_suite(&s_engine, &s_unit_suite));
    s_dev.stuck_busy = 1u;
    s_active_case = &hang_case;
    vsf_test_run_summary_t sum1 = { 0 };
    vsf_test_run_filter(&s_engine, "spec_unit_suite", NULL, &sum1);
    assert((sum1.total == 1u) && (sum1.fault == 1u));
    assert(vsf_spec_is_pool_locked(&s_spec_runner));
    assert(strstr(s_out_buf, "reason=cleanup_timeout") != NULL);
    assert(strstr(s_out_buf, "@VT DONE total=1 pass=0 fail=0 skip=0 fault=1") != NULL);

    /* Subsequent case on same board must be refused with FAULT while pool is locked. */
    s_dev.stuck_busy = 0u;
    s_active_case = &next_case;
    vsf_test_result_t r2 = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL);
    assert(r2 == VSF_TEST_RESULT_FAULT);
    assert(strstr(s_out_buf, "reason=cleanup_pool_locked") != NULL);
}

static void __test_flash_region_and_align_guards(void)
{
    __unit_reset();
    /* Weak/default unconfigured region must be zero size -> rejected. */
    const vsf_board_flash_test_region_t *def_reg = vsf_spec_flash_get_region(&s_flash_ctx);
    assert((def_reg != NULL) && (def_reg->offset == 0u) && (def_reg->size == 0u));
    assert(!vsf_spec_flash_validate_region(0u, 256u, def_reg->offset, def_reg->size, 256u, 256u));

    static const vsf_board_flash_test_region_t custom_reg = { 0x3EF000u, 0x1000u };
    vsf_spec_flash_set_test_region(&s_flash_ctx, &custom_reg);
    const vsf_board_flash_test_region_t *got = vsf_spec_flash_get_region(&s_flash_ctx);
    assert((got->offset == 0x3EF000u) && (got->size == 0x1000u));

    /* Valid aligned access at start and end of 4 KiB region. */
    assert(vsf_spec_flash_validate_region(0x3EF000u, 256u, got->offset, got->size, 256u, 256u));
    assert(vsf_spec_flash_validate_region(0x3EFF00u, 256u, got->offset, got->size, 256u, 256u));

    /* Subtraction-based overflow / wraparound must be rejected. */
    assert(!vsf_spec_flash_validate_region(0xFFFFFF00u, 0x200u, got->offset, got->size, 256u, 256u));
    assert(!vsf_spec_flash_validate_region(0x3EFFFF00u, 0x200u, got->offset, got->size, 256u, 256u));
    /* Out of bounds below/above region. */
    assert(!vsf_spec_flash_validate_region(0x3EEF00u, 256u, got->offset, got->size, 256u, 256u));
    assert(!vsf_spec_flash_validate_region(0x3F0000u, 256u, got->offset, got->size, 256u, 256u));
    assert(!vsf_spec_flash_validate_region(0x3EFF00u, 512u, got->offset, got->size, 256u, 512u));
    /* Unaligned offset / len. */
    assert(!vsf_spec_flash_validate_region(0x3EF004u, 256u, got->offset, got->size, 256u, 256u));
    assert(!vsf_spec_flash_validate_region(0x3EF000u, 128u, got->offset, got->size, 256u, 256u));
    /* Exceeding buffer capacity. */
    assert(!vsf_spec_flash_validate_region(0x3EF000u, 512u, got->offset, got->size, 256u, 256u));
}

static void __test_arch_trajectory_validators(void)
{
    static const vsf_arch_spec_trace_evt_t ok_preempt[] = {
        { VSF_ARCH_SPEC_TRACE_ENTER, 0u, 1u, 1u },
        { VSF_ARCH_SPEC_TRACE_ENTER, 1u, 2u, 2u },
        { VSF_ARCH_SPEC_TRACE_EXIT, 1u, 2u, 2u },
        { VSF_ARCH_SPEC_TRACE_EXIT, 0u, 1u, 1u },
    };
    static const vsf_arch_spec_trace_evt_t ok_non_preempt[] = {
        { VSF_ARCH_SPEC_TRACE_ENTER, 0u, 3u, 1u },
        { VSF_ARCH_SPEC_TRACE_EXIT, 0u, 3u, 1u },
        { VSF_ARCH_SPEC_TRACE_ENTER, 1u, 1u, 1u },
        { VSF_ARCH_SPEC_TRACE_EXIT, 1u, 1u, 1u },
    };
    static const vsf_arch_spec_trace_evt_t ok_nest3[] = {
        { VSF_ARCH_SPEC_TRACE_ENTER, 0u, 0u, 1u }, { VSF_ARCH_SPEC_TRACE_ENTER, 1u, 4u, 2u },
        { VSF_ARCH_SPEC_TRACE_ENTER, 2u, 7u, 3u }, { VSF_ARCH_SPEC_TRACE_EXIT, 2u, 7u, 3u },
        { VSF_ARCH_SPEC_TRACE_EXIT, 1u, 4u, 2u },  { VSF_ARCH_SPEC_TRACE_EXIT, 0u, 0u, 1u },
    };

    assert(vsf_arch_spec_verify_preempt(ok_preempt, dimof(ok_preempt), 0u, 1u));
    assert(!vsf_arch_spec_verify_preempt(ok_non_preempt, dimof(ok_non_preempt), 0u, 1u));

    assert(vsf_arch_spec_verify_non_preempt(ok_non_preempt, dimof(ok_non_preempt), 0u, 1u));
    assert(!vsf_arch_spec_verify_non_preempt(ok_preempt, dimof(ok_preempt), 0u, 1u));

    assert(vsf_arch_spec_verify_nesting_3level(ok_nest3, dimof(ok_nest3), 0u, 1u, 2u));
    assert(!vsf_arch_spec_verify_nesting_3level(ok_preempt, dimof(ok_preempt), 0u, 1u, 2u));
}

static void __test_8b_step_and_resolved_decoupling(void)
{
    assert(sizeof(vsf_spec_step_t) == 8u);
    assert(sizeof(vsf_spec_resolved_step_t) == 12u);

    /* Immediate 4 vs $LEN_MAX must stay distinct via flags & bit1. */
    assert(vsf_spec_resolve_sym_len(4u, 0u, 64u, 1u, 256u) == 4u);
    assert(vsf_spec_resolve_sym_len((uint32_t)VSF_SPEC_LEN_MAX, VSF_SPEC_FLAG_ARG0_SYM_LEN, 64u, 1u, 256u) == 256u);
    assert(vsf_spec_resolve_sym_len((uint32_t)VSF_SPEC_LEN_1, VSF_SPEC_FLAG_ARG0_SYM_LEN, 64u, 4u, 256u) == 4u);
    assert(vsf_spec_resolve_sym_len((uint32_t)VSF_SPEC_LEN_FIFO, VSF_SPEC_FLAG_ARG0_SYM_LEN, 64u, 4u, 256u) == 64u);
    assert(vsf_spec_resolve_sym_len((uint32_t)VSF_SPEC_LEN_FIFO_PLUS1, VSF_SPEC_FLAG_ARG0_SYM_LEN, 64u, 4u, 256u) ==
           68u);

    static const vsf_spec_step_t steps[] = {
        VSF_SPEC_STEP_INIT(0x12345678u),      VSF_SPEC_STEP_IRQ_ENABLE(0x89ABCDEFu),
        VSF_SPEC_STEP_CAP_CHECK(0xCAFEBABEu), VSF_SPEC_STEP_IRQ_DISABLE(0x000F0001u),
        VSF_SPEC_STEP_EXPECT_ERR(0),          VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t test_case = {
        .name = "32bit_arg1_migration",
        .steps = steps,
        .step_count = (uint16_t)dimof(steps),
    };

    __unit_reset();
    s_active_case = &test_case;
    vsf_test_result_t r = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL);
    assert(r == VSF_TEST_RESULT_PASS);
    assert(s_dev.init_mode == 0x12345678u);
    assert(s_dev.cap_arg == 0xCAFEBABEu);
    assert(s_dev.irq_mask == (0x89ABCDEFu & ~0x000F0001u));
}

static void __test_pool_flags_and_validation_guards(void)
{
    static const uint32_t pool_words[] = { 0x00010203u, 0xDEADBEEFu, 4u, 100u, 4u };
    static const vsf_spec_step_t dbl_pool_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_POOL | VSF_SPEC_FLAG_ARG1_POOL, 0u, 1u),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t dbl_case = {
        .name = "double_32bit_pool",
        .steps = dbl_pool_steps,
        .step_count = (uint16_t)dimof(dbl_pool_steps),
        .pool_count = (uint16_t)dimof(pool_words),
        .pool = pool_words,
    };

    __unit_reset();
    s_active_case = &dbl_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert(s_dev.last_custom_arg0 == 0x00010203u);
    assert(s_dev.last_custom_arg1 == 0xDEADBEEFu);

    /* Conflicting flags, reserved bits, invalid sym_len, invalid reg, pool OOB. */
    const char *reason = NULL;
    vsf_spec_step_t bad_conflict_a0 = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0x02u | 0x04u, 1u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_conflict_a0, 1u, pool_words, 5u, &reason));
    assert(strcmp(reason, "conflicting_arg0_flags") == 0);

    vsf_spec_step_t bad_conflict_a0_reg = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0x04u | 0x08u, 1u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_conflict_a0_reg, 1u, pool_words, 5u, &reason));
    assert(strcmp(reason, "conflicting_arg0_flags") == 0);

    vsf_spec_step_t bad_conflict_a1 = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0x01u | 0x10u, 0u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_conflict_a1, 1u, pool_words, 5u, &reason));
    assert(strcmp(reason, "conflicting_arg1_flags") == 0);

    vsf_spec_step_t bad_reserved = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_INIT, 0x20u, 0u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_reserved, 1u, pool_words, 5u, &reason));
    assert(strcmp(reason, "reserved_flags") == 0);

    vsf_spec_step_t bad_sym_0 = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, VSF_SPEC_FLAG_ARG0_SYM_LEN, 0u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_sym_0, 1u, NULL, 0u, &reason));
    assert(strcmp(reason, "invalid_sym_len") == 0);

    vsf_spec_step_t bad_sym_5 = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, VSF_SPEC_FLAG_ARG0_SYM_LEN, 5u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_sym_5, 1u, NULL, 0u, &reason));
    assert(strcmp(reason, "invalid_sym_len") == 0);

    vsf_spec_step_t bad_reg_a0 = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_REG, 4u, 0u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_reg_a0, 1u, NULL, 0u, &reason));
    assert(strcmp(reason, "invalid_arg0_reg") == 0);

    vsf_spec_step_t bad_reg_a1 = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG1_REG, 0u, 4u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_reg_a1, 1u, NULL, 0u, &reason));
    assert(strcmp(reason, "invalid_arg1_reg") == 0);

    vsf_spec_step_t bad_pool_oob = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG1_POOL, 0u, 5u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_pool_oob, 1u, pool_words, 5u, &reason));
    assert(strcmp(reason, "arg1_pool_oob") == 0);

    vsf_spec_step_t bad_rr_oob = VSF_SPEC_STEP_RAND_RANGE(0u, 3u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &bad_rr_oob, 1u, pool_words, 5u, &reason));
    assert(strcmp(reason, "rand_range_pool_oob") == 0);

    /* Flash wrap rejection near UINT32_MAX. */
    assert(!vsf_spec_flash_validate_rel_region(0xFFFFFF00u, 0x200u, 0x1000u, 0x1000u, 4u, 256u));
    assert(!vsf_spec_flash_validate_rel_region(0u, 256u, 0xFFFFFF80u, 0x1000u, 4u, 256u));
}

static void __test_prng_xorshift32_and_rand_range(void)
{
    /* Golden Marsaglia xorshift32(0xA5A55A5A) sequence:
     * iter 1: 0xD32DB88D, iter 2: 0xE3B978F3, iter 3: 0x5848AAA0, iter 4: 0xEE8D09EE. */
    static const uint32_t pool_full[] = {
        0u, 0xFFFFFFFFu, 1u, /* idx 0: full 32-bit range, align 1 */
        1u, 100u,        4u, /* idx 3: [1, 100] align 4 -> [4..100] */
    };
    static const vsf_spec_step_t steps_seed0[] = {
        VSF_SPEC_STEP_SET_SEED(0u), /* 0 maps to 0xA5A55A5Au */
        VSF_SPEC_STEP_RAND_RANGE(0u, 0u),
        VSF_SPEC_STEP_RAND_RANGE(1u, 0u),
        VSF_SPEC_STEP_RAND_RANGE(2u, 3u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_REG | VSF_SPEC_FLAG_ARG1_REG, 0u, 1u),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t case_seed0 = {
        .name = "prng_golden_and_range",
        .steps = steps_seed0,
        .step_count = (uint16_t)dimof(steps_seed0),
        .pool_count = (uint16_t)dimof(pool_full),
        .pool = pool_full,
    };

    __unit_reset();
    s_active_case = &case_seed0;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert(s_dev.last_custom_arg0 == 0xD32DB88Du);
    assert(s_dev.last_custom_arg1 == 0xE3B978F3u);

    static const vsf_spec_step_t steps_read_r2[] = {
        VSF_SPEC_STEP_SET_SEED(0xA5A55A5Au),
        VSF_SPEC_STEP_RAND_RANGE(0u, 0u),
        VSF_SPEC_STEP_RAND_RANGE(1u, 0u),
        VSF_SPEC_STEP_RAND_RANGE(2u, 3u),
        VSF_SPEC_STEP_RAND_RANGE(3u, 3u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_REG | VSF_SPEC_FLAG_ARG1_REG, 2u, 3u),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t case_r23 = {
        .name = "prng_align4_bounds",
        .steps = steps_read_r2,
        .step_count = (uint16_t)dimof(steps_read_r2),
        .pool_count = (uint16_t)dimof(pool_full),
        .pool = pool_full,
    };
    __unit_reset();
    s_active_case = &case_r23;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert((s_dev.last_custom_arg0 >= 4u) && (s_dev.last_custom_arg0 <= 100u) && ((s_dev.last_custom_arg0 % 4u) == 0u));
    assert((s_dev.last_custom_arg1 >= 4u) && (s_dev.last_custom_arg1 <= 100u) && ((s_dev.last_custom_arg1 % 4u) == 0u));

    /* Descriptor rejections: {1,3,4}, {0xFFFFFFFD,0xFFFFFFFF,4}, {0,10,0}, {10,5,1}. */
    const char *reason = NULL;
    static const uint32_t bad_empty_1_3_4[] = { 1u, 3u, 4u };
    static const uint32_t bad_empty_hi[] = { 0xFFFFFFFDu, 0xFFFFFFFFu, 4u };
    static const uint32_t bad_align0[] = { 0u, 10u, 0u };
    static const uint32_t bad_minmax[] = { 10u, 5u, 1u };
    vsf_spec_step_t rr_step = VSF_SPEC_STEP_RAND_RANGE(0u, 0u);

    assert(!vsf_spec_validate_steps(&s_spec_runner, &rr_step, 1u, bad_empty_1_3_4, 3u, &reason));
    assert(strcmp(reason, "rand_range_empty") == 0);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &rr_step, 1u, bad_empty_hi, 3u, &reason));
    assert(strcmp(reason, "rand_range_empty") == 0);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &rr_step, 1u, bad_align0, 3u, &reason));
    assert(strcmp(reason, "rand_range_desc") == 0);
    assert(!vsf_spec_validate_steps(&s_spec_runner, &rr_step, 1u, bad_minmax, 3u, &reason));
    assert(strcmp(reason, "rand_range_desc") == 0);
}

static void __test_prng_failure_emits_vt_note(void)
{
    static const uint32_t pool_desc[] = { 0u, 255u, 4u };
    static const vsf_spec_step_t fail_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_SET_SEED(0x13572468u),
        VSF_SPEC_STEP_RAND_RANGE(0u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_BUSY), /* fails because last_err == VSF_ERR_NONE */
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t fail_case = {
        .name = "prng_fail_note",
        .steps = fail_steps,
        .step_count = (uint16_t)dimof(fail_steps),
        .pool_count = (uint16_t)dimof(pool_desc),
        .pool = pool_desc,
    };

    __unit_reset();
    s_active_case = &fail_case;
    vsf_test_result_t r = vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL);
    assert(r == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "@VT NOTE seed=0x13572468 iter=1 r0=0x") != NULL);
}

static void __test_seq_crc_and_wire_encoding(void)
{
    static const uint8_t vec[] = "123456789";
    assert(vsf_spec_seq_crc16_calc(vec, 9u) == 0x29B1u);

    /* 21 B cross-check vector:
     * hdr: version=2, step_count=2, pool_count=0 -> 02 02 00 00 00
     * step0: op=13(DELAY_MS), flags=0, arg0=1, arg1=0 -> 0D 00 01 00 00 00 00 00
     * step1: op=13(DELAY_MS), flags=0, arg0=2, arg1=0 -> 0D 00 02 00 00 00 00 00
     */
    static const uint8_t vec21[21] = {
        0x02u, 0x02u, 0x00u, 0x00u, 0x00u, 0x0Du, 0x00u, 0x01u, 0x00u, 0x00u, 0x00u,
        0x00u, 0x00u, 0x0Du, 0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
    };
    assert(vsf_spec_seq_crc16_calc(vec21, sizeof(vec21)) == 0x7844u);

    static const vsf_spec_step_t steps21[] = {
        VSF_SPEC_STEP_DELAY_MS(1u),
        VSF_SPEC_STEP_DELAY_MS(2u),
    };
    assert(vsf_spec_seq_calc_payload_crc16(steps21, 2u, NULL, 0u) == 0x7844u);

    vsf_spec_step_t step = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, 0x06u, 0x1234u, 0x9ABCDEF0u);
    uint8_t wire[VSF_SPEC_SEQ_STEP_WIRE_BYTES];
    vsf_spec_seq_encode_step_le(&step, wire);
    static const uint8_t expected[VSF_SPEC_SEQ_STEP_WIRE_BYTES] = {
        0x08u, 0x06u, 0x34u, 0x12u, 0xF0u, 0xDEu, 0xBCu, 0x9Au,
    };
    assert(memcmp(wire, expected, sizeof(expected)) == 0);
}

static void __test_seq_stream_normal_and_rejections(void)
{
    static const vsf_test_inst_t unit_inst = {
        .cap_tag = "hal.unit_periph",
        .name = "unit0",
        .handle = &s_dev,
    };
    static const vsf_spec_step_t good_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t good_crc = vsf_spec_seq_calc_payload_crc16(good_steps, (uint16_t)dimof(good_steps), NULL, 0u);

    /* 1. Normal begin -> add -> run -> DONE -> reset to IDLE. */
    static char script_ok[512];
    snprintf(script_ok, sizeof(script_ok),
             "vt seq begin unit_periph unit0 4 0x%04X\n"
             "vt seq add INIT:0:0 ENABLE:0:0\n"
             "vt seq add DISABLE:0:0 FINI:0:0\n"
             "vt seq run\n",
             (unsigned)good_crc);

    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_ok;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, "@VT SEQ_BEGIN domain=unit_periph inst=unit0 steps=4") != NULL);
    assert(strstr(s_out_buf, "@VT SEQ_ADD count=4 total=4") != NULL);
    assert(strstr(s_out_buf, "@VT CASE suite=seq case=0") != NULL);
    assert(strstr(s_out_buf, "@VT PASS suite=seq case=0") != NULL);
    assert(strstr(s_out_buf, "@VT DONE total=1 pass=1 fail=0 skip=0 fault=0") != NULL);
    assert(strcmp(s_dev.trace_log, "INIT,EN,DIS,FINI") == 0);

    /* 2. Empty table run, bad CRC, step count mismatch, >128 cap rejection. */
    static const vsf_spec_step_t two_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t two_crc = vsf_spec_seq_calc_payload_crc16(two_steps, (uint16_t)dimof(two_steps), NULL, 0u);
    uint16_t bad_crc = (uint16_t)(two_crc ^ 0x0001u);
    static char script_rejects[1024];
    snprintf(script_rejects, sizeof(script_rejects),
             "vt seq run\n"
             "vt seq begin unit_periph unit0 129 0x0000\n"
             "vt seq begin unit_periph unit0 2 0x%04X\n"
             "vt seq run\n"
             "vt seq add INIT:0:0\n"
             "vt seq run\n"
             "vt seq add FINI:0:0\n"
             "vt seq run\n"
             "vt seq abort\n"
             "vt seq begin unit_periph unit0 2 0x%04X\n"
             "vt seq add INIT:0:0 FINI:0:0 CANCEL:0:0\n"
             "vt seq run\n",
             (unsigned)bad_crc, (unsigned)two_crc);

    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_rejects;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, "ERROR: seq empty or not started") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq total_steps out of range (1..128)") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq step count mismatch") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq crc mismatch") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq step count exceeds total_steps") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq locked (overflow/error)") != NULL);
    assert(s_dev.init_calls == 0u);
}

static void __test_seq_overflow_lockout_and_abort_recovery(void)
{
    static const vsf_test_inst_t unit_inst = {
        .cap_tag = "hal.unit_periph",
        .name = "unit0",
        .handle = &s_dev,
    };
    static const vsf_spec_step_t two_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t two_crc = vsf_spec_seq_calc_payload_crc16(two_steps, (uint16_t)dimof(two_steps), NULL, 0u);

    static char overlong_pad[280];
    memset(overlong_pad, 'a', 270u);
    overlong_pad[270] = '\0';

    /* Valid begin + valid add (all 2 steps loaded!) -> overlong add (>255 B) ->
     * run with original valid steps & CRC MUST be rejected until abort ->
     * abort unlocks -> fresh begin/add/run succeeds. */
    static char script_overflow[1024];
    snprintf(script_overflow, sizeof(script_overflow),
             "vt seq begin unit_periph unit0 2 0x%04X\n"
             "vt seq add INIT:0:0 FINI:0:0\n"
             "vt seq add %s\n"
             "vt seq add INIT:0:0\n"
             "vt seq run\n"
             "vt seq abort\n"
             "vt seq begin unit_periph unit0 2 0x%04X\n"
             "vt seq add INIT:0:0 FINI:0:0\n"
             "vt seq run\n",
             (unsigned)two_crc, overlong_pad, (unsigned)two_crc);

    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_overflow;
    vsf_test_start(&s_engine);

    assert(strstr(s_out_buf, "ERROR: line overflow") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq locked (overflow/error)") != NULL);
    assert(strstr(s_out_buf, "@VT SEQ_ABORT") != NULL);
    assert(strstr(s_out_buf, "@VT PASS suite=seq case=0") != NULL);
    /* Only the post-abort session ran (1 init + 1 fini). */
    assert(s_dev.init_calls == 1u);
    assert(s_dev.fini_calls == 1u);
}

static void __test_seq_pool_and_flag_syntax_stream(void)
{
    static const vsf_test_inst_t unit_inst = {
        .cap_tag = "hal.unit_periph",
        .name = "unit0",
        .handle = &s_dev,
    };
    static const uint32_t pool_words[] = { 0x11223344u, 0x55667788u, 4u, 64u, 4u };
    static const vsf_spec_step_t stream_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_POOL | VSF_SPEC_FLAG_ARG1_POOL, 0u, 1u),
        VSF_SPEC_STEP_SET_SEED(0x2468ACE0u),
        VSF_SPEC_STEP_RAND_RANGE(1u, 2u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_SYM_LEN | VSF_SPEC_FLAG_ARG1_REG,
                          (uint16_t)VSF_SPEC_LEN_MAX, 1u),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t crc = vsf_spec_seq_calc_payload_crc16(stream_steps, (uint16_t)dimof(stream_steps), pool_words,
                                                   (uint16_t)dimof(pool_words));

    static char script[1024];
    snprintf(script, sizeof(script),
             "vt seq begin unit_periph unit0 6 0x%04X\n"
             "vt seq pool 0x11223344 0x55667788 4 64 4\n"
             "vt seq add INIT:0:0 CUSTOM:@p0:@p1\n"
             "vt seq pool 99\n"
             "vt seq add SET_SEED:0:0x2468ACE0 RAND_RANGE:1:@p2\n"
             "vt seq add CUSTOM:$LEN_MAX:@r1 FINI:0:0\n"
             "vt seq pool 100\n"
             "vt seq run\n",
             (unsigned)crc);

    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script;
    vsf_test_start(&s_engine);

    assert(strstr(s_out_buf, "@VT SEQ_POOL count=5") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq pool must precede add") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq pool read-only in READY state") != NULL);
    assert(strstr(s_out_buf, "@VT PASS suite=seq case=0") != NULL);
    assert(s_dev.last_custom_arg0 == (uint32_t)VSF_SPEC_LEN_MAX);
    assert((s_dev.last_custom_arg1 >= 4u) && (s_dev.last_custom_arg1 <= 64u) && ((s_dev.last_custom_arg1 % 4u) == 0u));

    /* Load-time flash erase budget exceedance check via vt seq. */
    static const vsf_spec_step_t erase2[] = {
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
    };
    uint16_t erase_crc = vsf_spec_seq_calc_payload_crc16(erase2, 2u, NULL, 0u);
    static char script_budget[512];
    snprintf(script_budget, sizeof(script_budget),
             "vt seq begin unit_periph unit0 2 0x%04X\n"
             "vt seq add FLASH_ERASE_SECTOR:0:0 FLASH_ERASE_SECTOR:0:0\n",
             (unsigned)erase_crc);

    __unit_reset();
    vsf_spec_flash_set_erase_budget(&s_flash_ctx, 1u, 10u);
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_budget;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, "ERROR: seq flash erase budget exceeded") != NULL);
}

static void __test_flash_mock_esp32_and_at32_rw_and_safety(void)
{
    static const vsf_board_flash_test_region_t flash_reg = { 0u, 4096u };

    /* 1. ESP32 profile (write_sector_size=4, unaligned write/read=1):
     *    - PRNG random offset in [0, 128] align 4, random len in [8, 64] align 4 (> 4 B -> *_multi_sector)
     *    - plus 4-byte one-sector write/read (<= 4 B -> *_one_sector)
     */
    static const uint32_t esp32_pool[] = {
        0u, 128u, 4u, /* idx 0: r0 = offset */
        8u, 64u,  4u, /* idx 3: r1 = len > 4 */
    };
    static const vsf_spec_step_t esp32_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK | VSF_FLASH_IRQ_READ_MASK),
        VSF_SPEC_STEP_SET_SEED(0x20261212u),
        VSF_SPEC_STEP_RAND_RANGE(0u, 0u),
        VSF_SPEC_STEP_RAND_RANGE(1u, 3u),
        VSF_SPEC_STEP_SET_PATTERN(0xA55A0123u),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_ERASE_MASK),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_WRITE, VSF_SPEC_FLAG_ARG0_REG | VSF_SPEC_FLAG_ARG1_REG, 1u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_READ, VSF_SPEC_FLAG_ARG0_REG | VSF_SPEC_FLAG_ARG1_REG, 1u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_READ_MASK),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_DATA, VSF_SPEC_FLAG_ARG0_REG, 1u, 0u),
        /* Also exercise single-sector 4-byte write/read at offset 256. */
        VSF_SPEC_STEP_SET_PATTERN(0x11223344u),
        VSF_SPEC_STEP_FLASH_WRITE(4u, 256u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_FLASH_READ(4u, 256u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_READ_MASK),
        VSF_SPEC_STEP_EXPECT_DATA(4u),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t esp32_case = {
        .name = "flash_esp32_rw",
        .steps = esp32_steps,
        .step_count = (uint16_t)dimof(esp32_steps),
        .pool_count = (uint16_t)dimof(esp32_pool),
        .pool = esp32_pool,
    };

    void *esp_flash = hal_spec_mock_flash_get_inst(HAL_SPEC_MOCK_FLASH_ESP32);
    __unit_reset();
    hal_spec_mock_flash_reset(esp_flash);
    hal_spec_mock_register_all(&s_engine, &s_spec_runner, &s_flash_ctx);
    vsf_spec_flash_set_test_region(&s_flash_ctx, &flash_reg);
    s_active_ops = &vsf_test_hal_spec_flash_ops;
    s_active_inst = esp_flash;
    s_active_case = &esp32_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);

    hal_spec_mock_flash_stats_t esp_stats = { 0 };
    hal_spec_mock_flash_get_stats(esp_flash, &esp_stats);
    assert(esp_stats.erase_calls == 1u);
    assert(esp_stats.write_multi_calls == 1u);
    assert(esp_stats.read_multi_calls == 1u);
    assert(esp_stats.write_one_calls == 1u);
    assert(esp_stats.read_one_calls == 1u);

    /* 2. AT32 profile (write_sector_size=256, unaligned write=0, read=1):
     *    - LEN_MAX resolves to 256 (one_sector write), 128-byte read also uses one_sector.
     */
    static const vsf_spec_step_t at32_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK | VSF_FLASH_IRQ_READ_MASK),
        VSF_SPEC_STEP_SET_PATTERN(0x778899AAu),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_ERASE_MASK),
        VSF_SPEC_STEP_FLASH_WRITE_SYM(VSF_SPEC_LEN_MAX, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_FLASH_READ(128u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_READ_MASK),
        VSF_SPEC_STEP_EXPECT_DATA(128u),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t at32_case = {
        .name = "flash_at32_rw",
        .steps = at32_steps,
        .step_count = (uint16_t)dimof(at32_steps),
    };

    void *at32_flash = hal_spec_mock_flash_get_inst(HAL_SPEC_MOCK_FLASH_AT32);
    __unit_reset();
    hal_spec_mock_flash_reset(at32_flash);
    hal_spec_mock_register_all(&s_engine, &s_spec_runner, &s_flash_ctx);
    vsf_spec_flash_set_test_region(&s_flash_ctx, &flash_reg);
    s_active_ops = &vsf_test_hal_spec_flash_ops;
    s_active_inst = at32_flash;
    s_active_case = &at32_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);

    hal_spec_mock_flash_stats_t at32_stats = { 0 };
    hal_spec_mock_flash_get_stats(at32_flash, &at32_stats);
    assert(at32_stats.erase_calls == 1u);
    assert(at32_stats.write_one_calls == 1u);
    assert(at32_stats.write_multi_calls == 0u);
    assert(at32_stats.read_one_calls == 1u);
    assert(at32_stats.read_multi_calls == 0u);

    /* 3. Un-erased overwrite rejection (both initial dirty bitmap & double-write without re-erase). */
    static const vsf_spec_step_t dirty_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_FLASH_WRITE(4u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_FAIL), /* initially dirty at case start */
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_ERASE_MASK),
        VSF_SPEC_STEP_FLASH_WRITE(4u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(100u, VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_FLASH_WRITE(4u, 0u),
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_FAIL), /* second write to written granule rejected */
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t dirty_case = {
        .name = "flash_dirty_reject",
        .steps = dirty_steps,
        .step_count = (uint16_t)dimof(dirty_steps),
    };

    __unit_reset();
    hal_spec_mock_flash_reset(esp_flash);
    hal_spec_mock_register_all(&s_engine, &s_spec_runner, &s_flash_ctx);
    vsf_spec_flash_set_test_region(&s_flash_ctx, &flash_reg);
    s_active_ops = &vsf_test_hal_spec_flash_ops;
    s_active_inst = esp_flash;
    s_active_case = &dirty_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);

    /* 4. Over-erase-budget rejection (load-time & exec-time). */
    static const vsf_spec_step_t two_erase_steps[] = {
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
    };
    const char *budget_err = NULL;
    vsf_spec_flash_reset_erase_budget(&s_flash_ctx);
    vsf_spec_flash_set_erase_budget(&s_flash_ctx, 1u, 10u);
    assert(!vsf_spec_validate_steps(&s_spec_runner, two_erase_steps, 2u, NULL, 0u, &budget_err));
    assert(strcmp(budget_err, "flash_erase_budget") == 0);

    vsf_spec_flash_ctx_t tmp_flash;
    vsf_spec_flash_init(&tmp_flash);
    vsf_spec_flash_set_erase_budget(&tmp_flash, 1u, 2u);
    assert(vsf_spec_flash_consume_erase(&tmp_flash));
    assert(!vsf_spec_flash_consume_erase(&tmp_flash)); /* exceeds per-case limit 1 */

    /* 5. Async event isolation: ERASE fires ERASE_MASK, WAIT_CB(WRITE_MASK) must timeout/fail. */
    static const vsf_spec_step_t evt_iso_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(VSF_FLASH_IRQ_ERASE_MASK | VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(10u, VSF_FLASH_IRQ_WRITE_MASK),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t evt_iso_case = {
        .name = "flash_evt_isolation",
        .steps = evt_iso_steps,
        .step_count = (uint16_t)dimof(evt_iso_steps),
    };

    __unit_reset();
    hal_spec_mock_flash_reset(esp_flash);
    hal_spec_mock_register_all(&s_engine, &s_spec_runner, &s_flash_ctx);
    vsf_spec_flash_set_test_region(&s_flash_ctx, &flash_reg);
    s_active_ops = &vsf_test_hal_spec_flash_ops;
    s_active_inst = esp_flash;
    s_active_case = &evt_iso_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "op=WAIT_CB timeout_ms=10") != NULL);

    /* 6. Flash busy timeout cleanup locks pool -> subsequent case faults. */
    static const vsf_spec_step_t busy_hang_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(VSF_FLASH_IRQ_ERASE_MASK),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        /* Omit EXPECT_CPL_EVENT so mock flash remains busy=1 when WAIT_CB fails. */
        VSF_SPEC_STEP_WAIT_CB(5u, VSF_FLASH_IRQ_ERASE_MASK),
    };
    static const vsf_spec_case_t busy_hang_case = {
        .name = "flash_busy_hang",
        .steps = busy_hang_steps,
        .step_count = (uint16_t)dimof(busy_hang_steps),
    };
    static const vsf_spec_step_t trivial_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t trivial_case = {
        .name = "after_flash_lock",
        .steps = trivial_steps,
        .step_count = (uint16_t)dimof(trivial_steps),
    };

    __unit_reset();
    hal_spec_mock_flash_reset(esp_flash);
    hal_spec_mock_register_all(&s_engine, &s_spec_runner, &s_flash_ctx);
    vsf_spec_flash_set_test_region(&s_flash_ctx, &flash_reg);
    s_active_ops = &vsf_test_hal_spec_flash_ops;
    s_active_inst = esp_flash;
    s_active_case = &busy_hang_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAULT);
    assert(vsf_spec_is_pool_locked(&s_spec_runner));
    assert(strstr(s_out_buf, "reason=cleanup_timeout") != NULL);

    s_active_ops = &s_unit_ops;
    s_active_inst = &s_dev;
    s_active_case = &trivial_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAULT);
    assert(strstr(s_out_buf, "reason=cleanup_pool_locked") != NULL);
}

static void __test_loop_execution_and_wdt_and_vt_note(void)
{
    /* 1. Normal loop executes 5 iterations and feeds WDT on each iteration. */
    static const vsf_spec_step_t loop_ok_steps[] = {
        VSF_SPEC_STEP_INIT(0u),   VSF_SPEC_STEP_LOOP_BEGIN(5u), VSF_SPEC_STEP_CUSTOM(1u, 7u),
        VSF_SPEC_STEP_LOOP_END(), VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t loop_ok_case = {
        .name = "loop_ok",
        .steps = loop_ok_steps,
        .step_count = (uint16_t)dimof(loop_ok_steps),
    };

    __unit_reset();
    s_active_case = &loop_ok_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert(s_dev.last_custom_arg0 == 1u);
    assert(s_dev.last_custom_arg1 == 7u);
    assert(s_wdt_feeds >= 10u);

    /* 2. Failure on loop iteration 3 emits @VT NOTE with iter=3. */
    static const vsf_spec_step_t loop_note_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_SET_SEED(0xCAFE1234u),
        VSF_SPEC_STEP_LOOP_BEGIN(4u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_CUSTOM(99u, 3u), /* fails on iteration 3 */
        VSF_SPEC_STEP_EXPECT_ERR(VSF_ERR_NONE),
        VSF_SPEC_STEP_LOOP_END(),
    };
    static const vsf_spec_case_t loop_note_case = {
        .name = "loop_fail_note",
        .steps = loop_note_steps,
        .step_count = (uint16_t)dimof(loop_note_steps),
    };
    __unit_reset();
    s_active_case = &loop_note_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "@VT NOTE seed=0xcafe1234 iter=3 ") != NULL);

    /* 3. Streaming vt seq with LOOP_BEGIN / LOOP_END. */
    static const vsf_test_inst_t unit_inst = {
        .cap_tag = "hal.unit_periph",
        .name = "unit0",
        .handle = &s_dev,
    };
    static const vsf_spec_step_t seq_loop_steps[] = {
        VSF_SPEC_STEP_INIT(0u),  VSF_SPEC_STEP_LOOP_BEGIN(4u), VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_DISABLE(), VSF_SPEC_STEP_LOOP_END(),     VSF_SPEC_STEP_FINI(),
    };
    uint16_t crc = vsf_spec_seq_calc_payload_crc16(seq_loop_steps, (uint16_t)dimof(seq_loop_steps), NULL, 0u);
    static char script[512];
    snprintf(script, sizeof(script),
             "vt seq begin unit_periph unit0 6 0x%04X\n"
             "vt seq add INIT:0:0 LOOP_BEGIN:4:0 ENABLE:0:0\n"
             "vt seq add DISABLE:0:0 LOOP_END:0:0 FINI:0:0\n"
             "vt seq run\n",
             (unsigned)crc);
    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, "@VT PASS suite=seq case=0") != NULL);
    assert(s_dev.enable_calls == 4u);
    assert(s_dev.disable_calls == 4u);
}

static void __test_loop_validation_rejections(void)
{
    const char *reason = NULL;
    __unit_reset();

    /* 1. Nested loop rejection. */
    static const vsf_spec_step_t nested[] = {
        VSF_SPEC_STEP_LOOP_BEGIN(2u),
        VSF_SPEC_STEP_LOOP_BEGIN(2u),
        VSF_SPEC_STEP_LOOP_END(),
        VSF_SPEC_STEP_LOOP_END(),
    };
    assert(!vsf_spec_validate_steps(&s_spec_runner, nested, (uint16_t)dimof(nested), NULL, 0u, &reason));
    assert(strcmp(reason, "nested_loop") == 0);

    /* 2. Unpaired BEGIN and unpaired END rejection. */
    static const vsf_spec_step_t unpaired_begin[] = {
        VSF_SPEC_STEP_LOOP_BEGIN(3u),
        VSF_SPEC_STEP_DELAY_MS(1u),
    };
    assert(
        !vsf_spec_validate_steps(&s_spec_runner, unpaired_begin, (uint16_t)dimof(unpaired_begin), NULL, 0u, &reason));
    assert(strcmp(reason, "unpaired_loop_begin") == 0);

    static const vsf_spec_step_t unpaired_end[] = {
        VSF_SPEC_STEP_DELAY_MS(1u),
        VSF_SPEC_STEP_LOOP_END(),
    };
    assert(!vsf_spec_validate_steps(&s_spec_runner, unpaired_end, (uint16_t)dimof(unpaired_end), NULL, 0u, &reason));
    assert(strcmp(reason, "unpaired_loop_end") == 0);

    /* 3. count == 0 and count > 1000 rejection. */
    static const vsf_spec_step_t count0[] = {
        VSF_SPEC_STEP_LOOP_BEGIN(0u),
        VSF_SPEC_STEP_LOOP_END(),
    };
    assert(!vsf_spec_validate_steps(&s_spec_runner, count0, (uint16_t)dimof(count0), NULL, 0u, &reason));
    assert(strcmp(reason, "loop_count") == 0);

    static const vsf_spec_step_t count1001[] = {
        VSF_SPEC_STEP_LOOP_BEGIN(1001u),
        VSF_SPEC_STEP_LOOP_END(),
    };
    assert(!vsf_spec_validate_steps(&s_spec_runner, count1001, (uint16_t)dimof(count1001), NULL, 0u, &reason));
    assert(strcmp(reason, "loop_count") == 0);

    /* 4. Non-immediate (@r / @p) loop count rejection. */
    static const uint32_t pool1[] = { 4u };
    vsf_spec_step_t loop_reg = VSF_SPEC_STEP_RAW(VSF_SPEC_OP_LOOP_BEGIN, VSF_SPEC_FLAG_ARG0_REG, 0u, 0u);
    assert(!vsf_spec_validate_step(&loop_reg, pool1, 1u, &reason));
    assert(strcmp(reason, "loop_flags") == 0);

    /* 5. Expanded wait-time budget rejection (400 * 100 ms = 40000 ms > 30000 ms). */
    static const vsf_spec_step_t wait_over[] = {
        VSF_SPEC_STEP_LOOP_BEGIN(400u),
        VSF_SPEC_STEP_DELAY_MS(100u),
        VSF_SPEC_STEP_LOOP_END(),
    };
    assert(!vsf_spec_validate_steps(&s_spec_runner, wait_over, (uint16_t)dimof(wait_over), NULL, 0u, &reason));
    assert(strcmp(reason, "wait_budget") == 0);

    /* 6. Expanded Flash erase budget rejection (17 * 1 = 17 > 16). */
    static const vsf_spec_step_t erase_over[] = {
        VSF_SPEC_STEP_LOOP_BEGIN(17u),
        VSF_SPEC_STEP_FLASH_ERASE_SECTOR(0u),
        VSF_SPEC_STEP_LOOP_END(),
    };
    assert(!vsf_spec_validate_steps(&s_spec_runner, erase_over, (uint16_t)dimof(erase_over), NULL, 0u, &reason));
    assert(strcmp(reason, "flash_erase_budget") == 0);

    /* 7. Streaming vt seq rejects expanded erase budget, wait budget, and nested loops. */
    static const vsf_test_inst_t unit_inst = {
        .cap_tag = "hal.unit_periph",
        .name = "unit0",
        .handle = &s_dev,
    };
    uint16_t crc_wait = vsf_spec_seq_calc_payload_crc16(wait_over, (uint16_t)dimof(wait_over), NULL, 0u);
    uint16_t crc_nested = vsf_spec_seq_calc_payload_crc16(nested, (uint16_t)dimof(nested), NULL, 0u);
    static char script_rej[1024];
    snprintf(script_rej, sizeof(script_rej),
             "vt seq begin unit_periph unit0 3 0x%04X\n"
             "vt seq add LOOP_BEGIN:400:0 DELAY_MS:100:0 LOOP_END:0:0\n"
             "vt seq abort\n"
             "vt seq begin unit_periph unit0 4 0x%04X\n"
             "vt seq add LOOP_BEGIN:2:0 LOOP_BEGIN:2:0 LOOP_END:0:0 LOOP_END:0:0\n",
             (unsigned)crc_wait, (unsigned)crc_nested);
    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_rej;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, "ERROR: seq wait budget exceeded") != NULL);
    assert(strstr(s_out_buf, "ERROR: seq validation failed (nested_loop)") != NULL);
}

static bool __unit_sync_hw_arm(const vsf_board_sync_line_t *line, vsf_spec_sync_ctx_t *sync_ctx)
{
    VSF_UNUSED_PARAM(line);
    s_sync_wire.exti_armed = 1u;
    s_sync_wire.self_is_output = 0u;
    s_sync_wire.armed_sync_ctx = sync_ctx;
    return true;
}

static void __unit_sync_hw_disarm(const vsf_board_sync_line_t *line)
{
    VSF_UNUSED_PARAM(line);
    s_sync_wire.exti_armed = 0u;
    s_sync_wire.self_is_output = 0u;
    s_sync_wire.armed_sync_ctx = NULL;
    s_sync_wire.disarm_calls++;
}

static bool __unit_sync_hw_set_output(const vsf_board_sync_line_t *line, uint8_t level)
{
    VSF_UNUSED_PARAM(line);
    s_sync_wire.self_is_output = 1u;
    s_sync_wire.self_out_level = (level != 0u) ? 1u : 0u;
    s_sync_wire.set_output_calls++;
    return true;
}

static void __unit_sync_hw_set_input(const vsf_board_sync_line_t *line)
{
    VSF_UNUSED_PARAM(line);
    s_sync_wire.self_is_output = 0u;
    s_sync_wire.set_input_calls++;
    if (s_sync_wire.auto_reply_on_self_release != 0u) {
        __unit_sync_schedule(3u, 1u, 1u);
        __unit_sync_schedule(12u, 0u, 1u);
    }
}

static uint8_t __unit_sync_hw_read_level(const vsf_board_sync_line_t *line)
{
    VSF_UNUSED_PARAM(line);
    return __unit_sync_wire_level();
}

static void __unit_sync_hw_irq_clear(const vsf_board_sync_line_t *line)
{
    VSF_UNUSED_PARAM(line);
}

static const vsf_spec_sync_hw_ops_t s_unit_sync_hw_ops = {
    .arm = __unit_sync_hw_arm,
    .disarm = __unit_sync_hw_disarm,
    .set_output = __unit_sync_hw_set_output,
    .set_input = __unit_sync_hw_set_input,
    .read_level = __unit_sync_hw_read_level,
    .irq_clear = __unit_sync_hw_irq_clear,
};

static const vsf_board_sync_line_t s_unit_sync_lines[] = {
    { .line_id = 0u,
      .idle_level = 0u,
      .port_idx = 0u,
      .gpio = &s_dev,
      .pin_mask = 1ULL,
      .exti = &s_dev,
      .exti_mask = 1ULL },
};

static void __unit_setup_sync(void)
{
    __unit_reset();
    s_sync_wire.enabled = 1u;
    vsf_spec_sync_set_lines(&s_sync_ctx, s_unit_sync_lines, (uint16_t)dimof(s_unit_sync_lines));
    vsf_spec_sync_set_hw_ops(&s_sync_ctx, &s_unit_sync_hw_ops);
}

static void __test_sync_all_6_boundary_cases_and_cleanup(void)
{
    /* Boundary 1: SIGNAL_PEER occurs BEFORE WAIT_PEER arm -> still PASS. */
    static const vsf_spec_step_t b1_steps[] = {
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
    };
    static const vsf_spec_case_t b1_case = { "sync_b1_pre_arm", b1_steps, (uint16_t)dimof(b1_steps) };
    __unit_setup_sync();
    s_sync_wire.peer_level = 1u; /* Peer already asserting active level before arm */
    __unit_sync_schedule(10u, 0u, 1u);
    s_active_case = &b1_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert((s_sync_wire.self_is_output == 0u) && (s_sync_wire.exti_armed == 0u) && (s_sync_wire.disarm_calls == 1u));

    /* Boundary 2: Bidirectional turnaround (2 rounds) both PASS. */
    static const vsf_spec_step_t b2_steps[] = {
        VSF_SPEC_STEP_SIGNAL_PEER(0u, 10u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 50u),
        VSF_SPEC_STEP_SIGNAL_PEER(0u, 10u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 50u),
    };
    static const vsf_spec_case_t b2_case = { "sync_b2_turnaround", b2_steps, (uint16_t)dimof(b2_steps) };
    __unit_setup_sync();
    s_sync_wire.auto_reply_on_self_release = 1u;
    s_active_case = &b2_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert(s_sync_wire.set_output_calls == 2u);
    assert((s_sync_wire.self_is_output == 0u) && (s_sync_wire.exti_armed == 0u) && (s_sync_wire.disarm_calls == 1u));

    /* Boundary 3: Same-direction 2 rounds where Round 2 sender does NOT signal -> Round 2 MUST timeout FAIL. */
    static const vsf_spec_step_t b3_steps[] = {
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
    };
    static const vsf_spec_case_t b3_case = { "sync_b3_no_r2", b3_steps, (uint16_t)dimof(b3_steps) };
    __unit_setup_sync();
    __unit_sync_schedule(2u, 1u, 1u);
    __unit_sync_schedule(8u, 0u, 1u);
    s_active_case = &b3_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "op=WAIT_PEER line=0 timeout_ms=30") != NULL);
    assert((s_sync_wire.self_is_output == 0u) && (s_sync_wire.exti_armed == 0u) && (s_sync_wire.disarm_calls == 1u));

    /* Boundary 4: Receiver enters WAIT_PEER after sender hold window already ended -> timeout FAIL. */
    static const vsf_spec_step_t b4_steps[] = {
        VSF_SPEC_STEP_DELAY_MS(15u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 20u),
    };
    static const vsf_spec_case_t b4_case = { "sync_b4_expired_hold", b4_steps, (uint16_t)dimof(b4_steps) };
    __unit_setup_sync();
    __unit_sync_schedule(2u, 1u, 1u);
    __unit_sync_schedule(8u, 0u, 1u); /* Ended before WAIT_PEER arms at t=15ms */
    s_active_case = &b4_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "op=WAIT_PEER line=0 timeout_ms=20") != NULL);
    assert((s_sync_wire.self_is_output == 0u) && (s_sync_wire.exti_armed == 0u));

    /* Boundary 5a: Receiver misses entire idle interval between 2 rounds -> still PASS via idle_edge_seq. */
    static const vsf_spec_step_t b5a_steps[] = {
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
        VSF_SPEC_STEP_DELAY_MS(20u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
    };
    static const vsf_spec_case_t b5a_case = { "sync_b5a_missed_idle_pass", b5a_steps, (uint16_t)dimof(b5a_steps) };
    __unit_setup_sync();
    __unit_sync_schedule(2u, 1u, 1u);  /* R1 active */
    __unit_sync_schedule(8u, 0u, 1u);  /* Idle edge during DELAY_MS */
    __unit_sync_schedule(12u, 1u, 1u); /* R2 active BEFORE DELAY_MS ends! */
    __unit_sync_schedule(30u, 0u, 1u);
    s_active_case = &b5a_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert((s_sync_wire.self_is_output == 0u) && (s_sync_wire.exti_armed == 0u));

    /* Boundary 5b: Release edge (1->0) during WAIT_PEER MUST NEVER trigger active_edge_seq. */
    static const vsf_spec_step_t b5b_steps[] = {
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
    };
    static const vsf_spec_case_t b5b_case = { "sync_b5b_release_not_active", b5b_steps, (uint16_t)dimof(b5b_steps) };
    __unit_setup_sync();
    __unit_sync_schedule(2u, 1u, 1u);  /* R1 active, held across R2 start */
    __unit_sync_schedule(10u, 0u, 1u); /* R1 release edge happens inside R2 WAIT_PEER */
    s_active_case = &b5b_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "op=WAIT_PEER line=0 timeout_ms=30") != NULL);

    /* Boundary 6: Poll beats ISR consuming active level, then delayed ISR fires, then R2 sender silent -> R2 MUST FAIL.
     */
    static const vsf_spec_step_t b6_steps[] = {
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
        VSF_SPEC_STEP_DELAY_MS(10u),
        VSF_SPEC_STEP_WAIT_PEER(0u, 30u),
    };
    static const vsf_spec_case_t b6_case = { "sync_b6_poll_beats_isr", b6_steps, (uint16_t)dimof(b6_steps) };
    __unit_setup_sync();
    __unit_sync_schedule(2u, 1u, 0u); /* Poll consumes 1 at t=2ms (fire_isr=0!) */
    __unit_sync_schedule(5u, 1u, 1u); /* Delayed active ISR fires while still 1 */
    __unit_sync_schedule(8u, 0u, 1u); /* Release to 0, no R2 active signal */
    s_active_case = &b6_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "op=WAIT_PEER line=0 timeout_ms=30") != NULL);
    assert((s_sync_wire.self_is_output == 0u) && (s_sync_wire.exti_armed == 0u) && (s_sync_wire.disarm_calls == 1u));
}

static void __test_guard_canary_detects_overrun_and_underrun(void)
{
    /* 1) Clean unaligned 15B transfer at buf_offset=2 must PASS */
    static const vsf_spec_step_t clean_steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_CUSTOM(10, 2),
        VSF_SPEC_STEP_START_XFER(15, 0),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
        VSF_SPEC_STEP_WAIT_CB(50, 0u),
        VSF_SPEC_STEP_EXPECT_DATA(15),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t clean_case = { "canary_clean_unaligned", clean_steps, (uint16_t)dimof(clean_steps) };
    __unit_reset();
    vsf_spec_register_sim_hook(&s_spec_runner, __unit_sim_hook);
    s_active_case = &clean_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);

    /* 2) 1-byte trailing overrun past 15B transfer must FAIL with trailing canary diagnostic */
    static const vsf_spec_step_t trail_steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_CUSTOM(10, 1),
        VSF_SPEC_STEP_START_XFER(15, 0),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
        VSF_SPEC_STEP_WAIT_CB(50, 0u),
        VSF_SPEC_STEP_CUSTOM(11, 15),
        VSF_SPEC_STEP_EXPECT_DATA(15),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t trail_case = { "canary_trailing_overrun", trail_steps, (uint16_t)dimof(trail_steps) };
    __unit_reset();
    vsf_spec_register_sim_hook(&s_spec_runner, __unit_sim_hook);
    s_active_case = &trail_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "trailing canary clobbered") != NULL);

    /* 3) 1-byte leading underrun before buf_offset=2 must FAIL with leading canary diagnostic */
    static const vsf_spec_step_t lead_steps[] = {
        VSF_SPEC_STEP_INIT(0),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_CUSTOM(10, 2),
        VSF_SPEC_STEP_START_XFER(7, 0),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
        VSF_SPEC_STEP_WAIT_CB(50, 0u),
        VSF_SPEC_STEP_CUSTOM(12, 0),
        VSF_SPEC_STEP_EXPECT_DATA(7),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t lead_case = { "canary_leading_underrun", lead_steps, (uint16_t)dimof(lead_steps) };
    __unit_reset();
    vsf_spec_register_sim_hook(&s_spec_runner, __unit_sim_hook);
    s_active_case = &lead_case;
    assert(vsf_test_run_suite_case(&s_engine, &s_unit_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "leading canary clobbered") != NULL);
}

static void __unit_expect_assert_suite_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    if (case_idx == 0u) {
        /* Case 0: expected assert fires -> must be trapped cleanly and PASS */
        VSF_TEST_EXPECT_ASSERT_CTX(ctx, {
            vsf_test_on_assert_fail(__FILE__, (uint32_t)__LINE__, "ptr != NULL");
        });
    } else {
        /* Case 1: expected assert does NOT fire -> must FAIL */
        VSF_TEST_EXPECT_ASSERT_CTX(ctx, {
            volatile int ok = 1;
            (void)ok;
        });
    }
}

static void __test_expect_assert_trap_captures_and_fails_on_miss(void)
{
    static const vsf_test_suite_t trap_suite = {
        .name = "unit_expect_assert",
        .tags = "unit",
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 2u,
        .run_fn = __unit_expect_assert_suite_run,
    };
    __unit_reset();
    assert(vsf_test_run_suite_case(&s_engine, &trap_suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert((s_engine.assert_trap_expr != NULL) && (strcmp(s_engine.assert_trap_expr, "ptr != NULL") == 0));

    __unit_reset();
    assert(vsf_test_run_suite_case(&s_engine, &trap_suite, 1u, NULL, NULL) == VSF_TEST_RESULT_FAIL);
    assert(strstr(s_out_buf, "no_assert") != NULL);
}

static void __test_seq_caps_and_signed_expect_err(void)
{
    static const vsf_test_inst_t unit_inst = {
        .cap_tag = "hal.unit_periph",
        .name = "unit0",
        .handle = &s_dev,
    };

    /* 1. Verify vt seq caps output and signed negative arg0/arg1 + EXPECT_ERR:-13:0 execution. */
    static const vsf_spec_step_t pass_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0u, 0x12u, 34u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0u, 98u, (uint32_t)(int32_t)-13),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_ERR, 0u, (uint16_t)(int16_t)-13, 0u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0u, (uint16_t)(int16_t)-5, (uint32_t)(int32_t)-13),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t pass_crc = vsf_spec_seq_calc_payload_crc16(pass_steps, (uint16_t)dimof(pass_steps), NULL, 0u);
    static char expected_caps[96];
    unsigned exp_trap = 0u;
#ifdef VSF_TEST_CFG_ASSERT_TRAP
    exp_trap = (VSF_TEST_CFG_ASSERT_TRAP == ENABLED) ? 1u : 0u;
#endif
    snprintf(expected_caps, sizeof(expected_caps), "@VT SEQ_CAPS buf_size=%u max_steps=%u assert_trap=%u",
             (unsigned)VSF_SPEC_BUF_SIZE, (unsigned)VSF_SPEC_SEQ_MAX_STEPS, exp_trap);

    static char script_pass[1024];
    snprintf(script_pass, sizeof(script_pass),
             "vt seq caps\n"
             "vt seq begin unit_periph unit0 6 0x%04X\n"
             "vt seq add INIT:0:0 CUSTOM:0x12:34 CUSTOM:98:-13\n"
             "vt seq add EXPECT_ERR:-13:0 CUSTOM:-5:-13 FINI:0:0\n"
             "vt seq run\n",
             (unsigned)pass_crc);

    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_pass;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, expected_caps) != NULL);
    assert(strstr(s_out_buf, "ERROR:") == NULL);
    assert(strstr(s_out_buf, "@VT PASS suite=seq case=0") != NULL);
    assert(s_dev.last_custom_arg0 == (uint32_t)(uint16_t)(int16_t)-5);
    assert(s_dev.last_custom_arg1 == (uint32_t)(int32_t)-13);

    /* 2. Verify EXPECT_ERR:-13:0 fails when actual last_err is 0, and out-of-range int16 arg0 is rejected. */
    static const vsf_spec_step_t fail_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_ERR, 0u, (uint16_t)(int16_t)-13, 0u),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t fail_crc = vsf_spec_seq_calc_payload_crc16(fail_steps, (uint16_t)dimof(fail_steps), NULL, 0u);
    static char script_fail[512];
    snprintf(script_fail, sizeof(script_fail),
             "vt seq begin unit_periph unit0 3 0x%04X\n"
             "vt seq add CUSTOM:-32769:0\n"
             "vt seq add INIT:0:0 EXPECT_ERR:-13:0 FINI:0:0\n"
             "vt seq run\n",
             (unsigned)fail_crc);

    __unit_reset();
    assert(vsf_test_register_inst(&s_engine, &unit_inst));
    assert(vsf_spec_register_ops(&s_spec_runner, &s_unit_ops));
    vsf_spec_seq_mount(&s_spec_seq, &s_engine, &s_spec_runner);
    s_in_script = script_fail;
    vsf_test_start(&s_engine);
    assert(strstr(s_out_buf, "ERROR: seq invalid step token") != NULL);
    assert(strstr(s_out_buf, "expect=-13 actual=0") != NULL);
    assert(strstr(s_out_buf, "@VT FAIL suite=seq case=0") != NULL);
}

int main(void)
{
    __test_double_wait_cb_and_rx_expect_pat();
    __test_wait_cb_timeout_fails();
    __test_expect_data_rx_zero_fails();
    __test_disable_once_busy();
    __test_cleanup_timeout_locks_pool_and_faults();
    __test_flash_region_and_align_guards();
    __test_arch_trajectory_validators();
    __test_8b_step_and_resolved_decoupling();
    __test_pool_flags_and_validation_guards();
    __test_prng_xorshift32_and_rand_range();
    __test_prng_failure_emits_vt_note();
    __test_seq_crc_and_wire_encoding();
    __test_seq_stream_normal_and_rejections();
    __test_seq_overflow_lockout_and_abort_recovery();
    __test_seq_pool_and_flag_syntax_stream();
    __test_flash_mock_esp32_and_at32_rw_and_safety();
    __test_loop_execution_and_wdt_and_vt_note();
    __test_loop_validation_rejections();
    __test_sync_all_6_boundary_cases_and_cleanup();
    __test_guard_canary_detects_overrun_and_underrun();
    __test_expect_assert_trap_captures_and_fails_on_miss();
    __test_seq_caps_and_signed_expect_err();
    return 0;
}
