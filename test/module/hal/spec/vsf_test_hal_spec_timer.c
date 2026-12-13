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

#include "vsf_test_hal_spec_timer.h"

#if VSF_HAL_USE_TIMER == ENABLED

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static void __vsf_test_hal_spec_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static const vsf_spec_step_t __steps_lifecycle_init_enable_disable_fini[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_overflow_irq_and_mask_isolation[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_warm_reinit_no_stale_irq[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
    /* Second lifecycle: must start clean with no stale pending IRQ before next event */
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(2),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_oneshot_single_fire_no_repeat[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_CUSTOM(1, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_CUSTOM(3, 5),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_CUSTOM(2, 0),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_bitlen_msb_truth[] = {
    VSF_SPEC_STEP_CUSTOM(4, 0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_live_period_shrink_no_wrap[] = {
    VSF_SPEC_STEP_INIT(20000),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_CUSTOM(3, 2),
    VSF_SPEC_STEP_CUSTOM(5, 1000),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_EXPECT_CPL_EVENT(1),
    VSF_SPEC_STEP_WAIT_CB(50, 0u),
    VSF_SPEC_STEP_EXPECT_CB(1),
    VSF_SPEC_STEP_IRQ_DISABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_step_t __steps_idle_irq_clear_and_direct_reinit[] = {
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(6, VSF_TIMER_IRQ_MASK_OVERFLOW),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_IRQ_ENABLE(VSF_TIMER_IRQ_MASK_OVERFLOW),
    /* Direct warm re-init without fini(): must clear irq_mask so enable() fires 0 callbacks */
    VSF_SPEC_STEP_INIT(0),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_ENABLE(),
    VSF_SPEC_STEP_EXPECT_ERR(0),
    VSF_SPEC_STEP_CUSTOM(3, 3),
    VSF_SPEC_STEP_EXPECT_CB(0),
    VSF_SPEC_STEP_DISABLE(),
    VSF_SPEC_STEP_FINI(),
};

static const vsf_spec_case_t __vsf_hal_spec_timer_cases[] = {
    { "lifecycle_init_enable_disable_fini", __steps_lifecycle_init_enable_disable_fini, (uint16_t)dimof(__steps_lifecycle_init_enable_disable_fini) },
    { "overflow_irq_and_mask_isolation", __steps_overflow_irq_and_mask_isolation, (uint16_t)dimof(__steps_overflow_irq_and_mask_isolation) },
    { "warm_reinit_no_stale_irq", __steps_warm_reinit_no_stale_irq, (uint16_t)dimof(__steps_warm_reinit_no_stale_irq) },
    { "oneshot_single_fire_no_repeat", __steps_oneshot_single_fire_no_repeat, (uint16_t)dimof(__steps_oneshot_single_fire_no_repeat) },
    { "bitlen_msb_truth", __steps_bitlen_msb_truth, (uint16_t)dimof(__steps_bitlen_msb_truth) },
    { "live_period_shrink_no_wrap", __steps_live_period_shrink_no_wrap, (uint16_t)dimof(__steps_live_period_shrink_no_wrap) },
    { "idle_irq_clear_and_direct_reinit", __steps_idle_irq_clear_and_direct_reinit, (uint16_t)dimof(__steps_idle_irq_clear_and_direct_reinit) },
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_hal_spec_timer_isr(void *target_ptr, vsf_timer_t *dev_ptr, vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(dev_ptr);
    vsf_spec_state_t *state = (vsf_spec_state_t *)target_ptr;
    vsf_spec_on_irq(state, (uint32_t)irq_mask, false);
}

static vsf_err_t __vsf_hal_spec_timer_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step, const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    vsf_timer_t *dev = (vsf_timer_t *)inst_ptr;
    switch (step->op) {
    case VSF_SPEC_OP_INIT: {
        uint32_t per = (step->arg1 > 0u) ? step->arg1 : 1000u;
        vsf_timer_cfg_t cfg = { .period = per, .freq = 1000000u, .isr = { __vsf_hal_spec_timer_isr, state, vsf_arch_prio_0 } };
        return vsf_timer_init(dev, &cfg);
    }
    case VSF_SPEC_OP_FINI: vsf_timer_fini(dev); return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE: return vsf_spec_map_fsm_rt((int32_t)vsf_timer_enable(dev));
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE: return vsf_spec_map_fsm_rt((int32_t)vsf_timer_disable(dev));
    case VSF_SPEC_OP_IRQ_ENABLE: vsf_timer_irq_enable(dev, (vsf_timer_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE: vsf_timer_irq_disable(dev, (vsf_timer_irq_mask_t)step->arg1); return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        if (step->arg0 == 1u) {
            vsf_timer_channel_cfg_t ch_cfg = {
                .mode  = VSF_TIMER_CHANNEL_MODE_BASE | VSF_TIMER_BASE_ONESHOT,
                .pulse = 1000u,
            };
            vsf_err_t err = vsf_timer_channel_config(dev, 0u, &ch_cfg);
            if (err == VSF_ERR_NOT_SUPPORT) {
                *skip_reason = "no_oneshot_channel";
                return VSF_ERR_NONE;
            }
            if (err != VSF_ERR_NONE) {
                return err;
            }
            return vsf_timer_channel_start(dev, 0u);
        } else if (step->arg0 == 2u) {
            return vsf_timer_channel_stop(dev, 0u);
        } else if (step->arg0 == 3u) {
            vsf_test_delay_ms(step->arg1);
            return VSF_ERR_NONE;
        } else if (step->arg0 == 4u) {
#ifdef VSF_TIMER_SET_COUNTER_IMMEDIATE
            vsf_timer_capability_t cap = vsf_timer_capability(dev);
            if ((cap.timer_bitlen < 2u) || (cap.timer_bitlen > 32u)) {
                return VSF_ERR_INVALID_RANGE;
            }
            uint32_t max_val      = (cap.timer_bitlen >= 32u) ? 0xFFFFFFFFu : ((1u << cap.timer_bitlen) - 1u);
            uint32_t probe_start  = 1u << (cap.timer_bitlen - 1u);
            uint32_t probe_period = max_val - 1u;
            vsf_timer_cfg_t cfg = { .period = probe_period, .freq = 1000000u };
            vsf_err_t err = vsf_timer_init(dev, &cfg);
            if (err != VSF_ERR_NONE) {
                return err;
            }
            err = vsf_timer_set_counter(dev, probe_start, VSF_TIMER_SET_COUNTER_IMMEDIATE);
            if (err != VSF_ERR_NONE) {
                return err;
            }
            uint32_t probe_cnt = vsf_timer_get_counter(dev);
            if ((probe_cnt < probe_start) || (probe_cnt > probe_period)) {
                return VSF_ERR_FAIL;
            }
#endif
            return VSF_ERR_NONE;
        } else if (step->arg0 == 5u) {
            return vsf_timer_set_period(dev, step->arg1);
        } else if (step->arg0 == 6u) {
            return (vsf_timer_irq_clear(dev, (vsf_timer_irq_mask_t)step->arg1) == 0u) ? VSF_ERR_NONE : VSF_ERR_FAIL;
        }
        return VSF_ERR_NONE;
    default: return VSF_ERR_NONE;
    }
}

const vsf_spec_ops_t vsf_test_hal_spec_timer_ops = {
    .periph_name   = "timer",
    .exec_step     = __vsf_hal_spec_timer_exec,
};

const vsf_test_suite_t vsf_test_hal_spec_timer = {
    .name       = "hal_spec_timer",
    .tags       = "module,hal,spec,timer",
    .cap_req    = "hal.timer",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_hal_spec_timer_cases),
    .run_fn     = __vsf_test_hal_spec_timer_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_spec_timer);

static void __vsf_test_hal_spec_timer_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *vt_inst = (const vsf_test_inst_t *)inst_arg;
    void *dev = ((vt_inst != NULL) && (vt_inst->handle != NULL))
                    ? vt_inst->handle
                    : vsf_spec_find_inst(runner, "hal.timer", 0u);
    if (dev == NULL) {
        return;
    }
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_hal_spec_timer_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_hal_spec_timer_ops, dev, &__vsf_hal_spec_timer_cases[case_idx]);
}

#endif /* VSF_HAL_USE_TIMER == ENABLED */
