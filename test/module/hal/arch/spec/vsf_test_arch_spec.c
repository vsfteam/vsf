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

#include "./vsf_test_arch_spec.h"

#include "component/test/vsf_test/vsf_test_internal.h"
#include "hal/arch/vsf_arch.h"

#if VSF_USE_KERNEL == ENABLED
#include "vsf.h"
#endif

#if !defined(__RTOS__) && ((defined(__ARM_ARCH_PROFILE) && (__ARM_ARCH_PROFILE == 'M')) || \
                           (defined(__TARGET_PROFILE_M) && __TARGET_PROFILE_M))
#include "hal/driver/vendor_driver.h"
#endif

#include <string.h>

/*============================ MACROS ========================================*/

#ifdef __VSF_OS_SWI_NUM
#define __VSF_ARCH_SPEC_SWI_BASE_RAW (__VSF_OS_SWI_NUM)
#elif defined(VSF_ARCH_SWI_NUM)
#define __VSF_ARCH_SPEC_SWI_BASE_RAW (VSF_ARCH_SWI_NUM)
#else
#define __VSF_ARCH_SPEC_SWI_BASE_RAW 0
#endif

#ifdef __VSF_HAL_SWI_NUM
#define __VSF_ARCH_SPEC_TOTAL_SWI_NUM (__VSF_HAL_SWI_NUM)
#elif defined(VSF_SWI_NUM)
#define __VSF_ARCH_SPEC_TOTAL_SWI_NUM (VSF_SWI_NUM)
#else
#define __VSF_ARCH_SPEC_TOTAL_SWI_NUM 0
#endif

#if !defined(__RTOS__) &&                                            \
    ((defined(__ARM_ARCH_PROFILE) && (__ARM_ARCH_PROFILE == 'M')) || \
     (defined(__TARGET_PROFILE_M) && __TARGET_PROFILE_M)) &&         \
    (__VSF_ARCH_SPEC_TOTAL_SWI_NUM >= (__VSF_ARCH_SPEC_SWI_BASE_RAW + 3))
#define __VSF_ARCH_SPEC_HAS_CM_SWI 1
#else
#define __VSF_ARCH_SPEC_HAS_CM_SWI 0
#endif

#if (VSF_USE_KERNEL == ENABLED) ||                                                          \
    (!defined(__RTOS__) && ((defined(__ARM_ARCH_PROFILE) && (__ARM_ARCH_PROFILE == 'M')) || \
                            (defined(__TARGET_PROFILE_M) && __TARGET_PROFILE_M)))
#if !defined(VSF_SYSTIMER_CFG_IMPL_MODE) || (VSF_SYSTIMER_CFG_IMPL_MODE != VSF_SYSTIMER_IMPL_NONE)
#define __VSF_ARCH_SPEC_HAS_SYSTIMER 1
#else
#define __VSF_ARCH_SPEC_HAS_SYSTIMER 0
#endif
#else
#define __VSF_ARCH_SPEC_HAS_SYSTIMER 0
#endif

#if (VSF_USE_KERNEL == ENABLED) && (VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED) && \
    (VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED)
#define __VSF_ARCH_SPEC_HAS_EDA_TIMER 1
#else
#define __VSF_ARCH_SPEC_HAS_EDA_TIMER 0
#endif

#define __VSF_ARCH_SPEC_SWI_BASE         ((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE_RAW))

#define __VSF_ARCH_SPEC_SWI_COUNT        3u
#define __VSF_ARCH_SPEC_WRAP_TIMER_COUNT 4u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_arch_spec_env_t vsf_arch_spec_env_t;

#if __VSF_ARCH_SPEC_HAS_EDA_TIMER
typedef struct vsf_arch_spec_wrap_timer_t {
    vsf_callback_timer_t timer;
    vsf_arch_spec_env_t *env;
    uint8_t slot;
} vsf_arch_spec_wrap_timer_t;
#endif

struct vsf_arch_spec_env_t {
    vsf_arch_spec_trace_evt_t evts[VSF_ARCH_SPEC_TRACE_CAP];
    volatile uint32_t evt_count;
    volatile uint32_t cur_depth;
    volatile uint32_t swi_trig_mask;
    volatile uint32_t ran_count[__VSF_ARCH_SPEC_SWI_COUNT];
    volatile uint8_t swi_armed[__VSF_ARCH_SPEC_SWI_COUNT];
    volatile uint8_t ctx_corrupted;
    volatile uint8_t basepri_active;
    volatile uint8_t prot_active;
    vsf_arch_prio_t saved_basepri;
    vsf_protect_t saved_prot;
#if __VSF_ARCH_SPEC_HAS_EDA_TIMER
    vsf_callback_timer_t cb_timer;
    volatile uint32_t timer_stage;
    volatile uint8_t timer_armed;
    volatile uint8_t timer_err;
    vsf_arch_spec_wrap_timer_t wrap_timers[__VSF_ARCH_SPEC_WRAP_TIMER_COUNT];
    volatile uint32_t wrap_fire_count;
    volatile uint32_t wrap_slot_count[__VSF_ARCH_SPEC_WRAP_TIMER_COUNT];
    volatile uint8_t wrap_order[__VSF_ARCH_SPEC_WRAP_TIMER_COUNT];
    volatile uint8_t wrap_armed[__VSF_ARCH_SPEC_WRAP_TIMER_COUNT];
#endif
};

typedef struct vsf_arch_spec_swi_slot_t {
    vsf_arch_spec_env_t *env;
    uint8_t id;
    uint8_t prio;
    uint8_t next_swi_id;
    uint8_t trigger_next;
} vsf_arch_spec_swi_slot_t;

typedef struct boot_reset_mock_persist_t {
    vsf_test_persist_record_t slot;
    bool load_ok;
    bool save_ok;
    vsf_test_reset_reason_t reason;
    uint32_t save_calls;
    uint32_t clear_calls;
    uint32_t reboot_calls;
    jmp_buf reboot_jmp;
    bool reboot_jmp_armed;
    char out_buf[512];
    size_t out_len;
} boot_reset_mock_persist_t;

typedef struct boot_reset_handover_t {
    uintptr_t sp;
    uint32_t vtor;
    uint32_t primask;
    uint32_t systick_ctrl;
    uint32_t nvic_iser_mask;
    uint32_t nvic_ispr_mask;
    uint32_t vectactive;
} boot_reset_handover_t;

typedef struct boot_reset_mock_dev_t {
    uint8_t inited;
    uint8_t enabled;
    uint8_t xfer_active;
    uint8_t stale_pending;
    uint32_t irq_mask;
    uint32_t init_calls;
    uint32_t fini_calls;
    uint32_t enable_calls;
    uint32_t disable_calls;
    uint32_t cancel_calls;
    uint32_t irq_dis_calls;
    uint32_t xfer_calls;
    uint8_t rx_shadow[64];
    vsf_spec_state_t *last_state;
} boot_reset_mock_dev_t;

typedef struct boot_reset_mid_xfer_ctx_t {
    vsf_spec_runner_t *spec_runner;
    const vsf_spec_ops_t *ops;
    const vsf_spec_case_t *active_case;
    boot_reset_mock_dev_t *dev;
} boot_reset_mid_xfer_ctx_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_arch_spec_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);
static vsf_err_t __vsf_arch_spec_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                      const char **skip_reason);
static bool __vsf_arch_spec_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms);

/*============================ LOCAL VARIABLES ===============================*/

static vsf_arch_spec_env_t __vsf_arch_spec_env;
static volatile uint32_t __boot_spec_data_word = 0x5A3C96E1u;
static volatile uint8_t __boot_spec_data_byte = 0xA5u;
static volatile uint32_t __boot_spec_bss_words[4];
static volatile uint8_t __boot_spec_bss_byte;

#if __VSF_ARCH_SPEC_HAS_CM_SWI
static vsf_arch_spec_swi_slot_t __vsf_arch_spec_slots[__VSF_ARCH_SPEC_SWI_COUNT];
#endif

static const vsf_spec_step_t __steps_irq_preempt_order[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_CAP_PRIGROUP, 8u),
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_SWI_PREEMPT_SWEEP, 0u),
};

static const vsf_spec_step_t __steps_irq_non_preempt_reverse_same[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_CAP_PRIGROUP, 8u),
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_SWI_NON_PREEMPT, 0u),
};

static const vsf_spec_step_t __steps_irq_nesting_3level_ctx[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_CAP_PRIGROUP, 8u),
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_SWI_NESTING_3LVL, 0u),
};

static const vsf_spec_step_t __steps_irq_basepri_levels[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_CAP_PRIGROUP, 8u),
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_BASEPRI_SWEEP, 0u),
};

static const vsf_spec_step_t __steps_crit_protect_int[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_CRIT_PROTECT_INT, 0u),
};

static const vsf_spec_step_t __steps_timer_eda_callback[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_EDA_CALLBACK_TIMER, 0u),
};

static const vsf_spec_step_t __steps_timer_systimer_freq_monotonic[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_SYSTIMER_MONOTONIC_FREQ, 0u),
};

static const vsf_spec_step_t __steps_timer_baremetal_systimer_set[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_BAREMETAL_SYSTIMER_SET, 0u),
};

static const vsf_spec_step_t __steps_systimer_wrap_and_expired_deadline[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_SYSTIMER_WRAP_EXPIRED, 0u),
};

static const vsf_spec_step_t __steps_boot_reset_persist_cold_vs_warm[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_BOOT_RESET_PERSIST, 0u),
};

static const vsf_spec_step_t __steps_boot_reset_handover_hygiene[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_BOOT_RESET_HANDOVER, 0u),
};

static const vsf_spec_step_t __steps_boot_reset_mid_xfer_recovery[] = {
    VSF_SPEC_STEP_CUSTOM(VSF_ARCH_SPEC_OP_BOOT_RESET_MID_XFER, 0u),
};

static const vsf_spec_case_t __vsf_arch_spec_cases[] = {
    { "irq_preempt_order", __steps_irq_preempt_order, (uint16_t)dimof(__steps_irq_preempt_order) },
    { "irq_non_preempt_reverse_same", __steps_irq_non_preempt_reverse_same,
      (uint16_t)dimof(__steps_irq_non_preempt_reverse_same) },
    { "irq_nesting_3level_ctx", __steps_irq_nesting_3level_ctx, (uint16_t)dimof(__steps_irq_nesting_3level_ctx) },
    { "irq_basepri_levels", __steps_irq_basepri_levels, (uint16_t)dimof(__steps_irq_basepri_levels) },
    { "crit_protect_int", __steps_crit_protect_int, (uint16_t)dimof(__steps_crit_protect_int) },
    { "timer_eda_callback", __steps_timer_eda_callback, (uint16_t)dimof(__steps_timer_eda_callback) },
    { "timer_systimer_freq_monotonic", __steps_timer_systimer_freq_monotonic,
      (uint16_t)dimof(__steps_timer_systimer_freq_monotonic) },
    { "timer_baremetal_systimer_set", __steps_timer_baremetal_systimer_set,
      (uint16_t)dimof(__steps_timer_baremetal_systimer_set) },
    { "systimer_wrap_and_expired_deadline", __steps_systimer_wrap_and_expired_deadline,
      (uint16_t)dimof(__steps_systimer_wrap_and_expired_deadline) },
    { "boot_reset_persist_cold_vs_warm", __steps_boot_reset_persist_cold_vs_warm,
      (uint16_t)dimof(__steps_boot_reset_persist_cold_vs_warm) },
    { "boot_reset_handover_hygiene", __steps_boot_reset_handover_hygiene,
      (uint16_t)dimof(__steps_boot_reset_handover_hygiene) },
    { "boot_reset_mid_xfer_recovery", __steps_boot_reset_mid_xfer_recovery,
      (uint16_t)dimof(__steps_boot_reset_mid_xfer_recovery) },
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_spec_ops_t vsf_test_arch_spec_ops = {
    .periph_name = "arch",
    .exec_step = __vsf_arch_spec_exec,
    .cleanup = __vsf_arch_spec_cleanup,
};

const vsf_test_suite_t vsf_test_arch_spec = {
    .name = "arch_spec",
    .tags = "module,hal,arch,spec",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = (uint16_t)dimof(__vsf_arch_spec_cases),
    .run_fn = __vsf_test_arch_spec_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_arch_spec);

/*============================ IMPLEMENTATION ================================*/

bool vsf_arch_spec_verify_preempt(const vsf_arch_spec_trace_evt_t *evts, size_t count, uint8_t low_id, uint8_t high_id)
{
    if ((evts == NULL) || (count != 4u)) {
        return false;
    }
    if ((evts[0].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[0].id != low_id)) {
        return false;
    }
    if ((evts[1].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[1].id != high_id) || (evts[1].depth <= evts[0].depth)) {
        return false;
    }
    if ((evts[2].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[2].id != high_id)) {
        return false;
    }
    if ((evts[3].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[3].id != low_id) || (evts[3].depth != evts[0].depth)) {
        return false;
    }
    return true;
}

bool vsf_arch_spec_verify_non_preempt(const vsf_arch_spec_trace_evt_t *evts, size_t count, uint8_t first_id,
                                      uint8_t second_id)
{
    if ((evts == NULL) || (count != 4u)) {
        return false;
    }
    if ((evts[0].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[0].id != first_id) || (evts[0].depth != 1u)) {
        return false;
    }
    if ((evts[1].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[1].id != first_id) || (evts[1].depth != 1u)) {
        return false;
    }
    if ((evts[2].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[2].id != second_id) || (evts[2].depth != 1u)) {
        return false;
    }
    if ((evts[3].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[3].id != second_id) || (evts[3].depth != 1u)) {
        return false;
    }
    return true;
}

bool vsf_arch_spec_verify_nesting_3level(const vsf_arch_spec_trace_evt_t *evts, size_t count, uint8_t id0, uint8_t id1,
                                         uint8_t id2)
{
    if ((evts == NULL) || (count != 6u)) {
        return false;
    }
    if ((evts[0].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[0].id != id0) || (evts[0].depth != 1u)) {
        return false;
    }
    if ((evts[1].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[1].id != id1) || (evts[1].depth != 2u)) {
        return false;
    }
    if ((evts[2].kind != VSF_ARCH_SPEC_TRACE_ENTER) || (evts[2].id != id2) || (evts[2].depth != 3u)) {
        return false;
    }
    if ((evts[3].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[3].id != id2) || (evts[3].depth != 3u)) {
        return false;
    }
    if ((evts[4].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[4].id != id1) || (evts[4].depth != 2u)) {
        return false;
    }
    if ((evts[5].kind != VSF_ARCH_SPEC_TRACE_EXIT) || (evts[5].id != id0) || (evts[5].depth != 1u)) {
        return false;
    }
    return true;
}

static void __arch_spec_wdt_feed(vsf_test_ctx_t *runner)
{
    if ((runner != NULL) && (runner->engine != NULL) && (runner->engine->port != NULL) &&
        (runner->engine->port->wdt_feed != NULL)) {
        runner->engine->port->wdt_feed(runner->engine->port->target);
    }
}

#if __VSF_ARCH_SPEC_HAS_CM_SWI

static void __arch_spec_record(vsf_arch_spec_env_t *env, uint8_t kind, uint8_t id, uint8_t prio, uint8_t depth)
{
    uint32_t idx = env->evt_count;
    if (idx < VSF_ARCH_SPEC_TRACE_CAP) {
        env->evts[idx].kind = kind;
        env->evts[idx].id = id;
        env->evts[idx].prio = prio;
        env->evts[idx].depth = depth;
        env->evt_count = idx + 1u;
    }
}

static vsf_arch_prio_t __arch_spec_prio_by_level(uint32_t level)
{
    return (vsf_arch_prio_t)((uint32_t)VSF_ARCH_PRI_NUM - 1u - level);
}

static uint32_t __arch_spec_preempt_level_count(void)
{
    uint32_t prigroup = NVIC_GetPriorityGrouping();
    uint32_t group_bits = (prigroup < 7u) ? (7u - prigroup) : 0u;
    uint32_t eff_bits = (group_bits < (uint32_t)VSF_ARCH_PRI_BIT) ? group_bits : (uint32_t)VSF_ARCH_PRI_BIT;
    uint32_t levels = (eff_bits < 16u) ? (1u << eff_bits) : 0x10000u;
    if (levels > (uint32_t)VSF_ARCH_PRI_NUM) {
        levels = (uint32_t)VSF_ARCH_PRI_NUM;
    }
    return levels;
}

static void __arch_spec_swi_reset_trace(vsf_arch_spec_env_t *env)
{
    env->evt_count = 0u;
    env->cur_depth = 0u;
    env->ctx_corrupted = 0u;
    for (uint32_t i = 0u; i < __VSF_ARCH_SPEC_SWI_COUNT; i++) {
        env->ran_count[i] = 0u;
    }
}

static void __arch_spec_swi_handler(void *param)
{
    vsf_arch_spec_swi_slot_t *slot = (vsf_arch_spec_swi_slot_t *)param;
    vsf_arch_spec_env_t *env = slot->env;

    /* Unique per-level frame state to verify register/stack context preservation across nesting. */
    uint32_t magic_a = 0x13572468u ^ ((uint32_t)slot->id * 0x01010101u);
    uint32_t magic_b = 0xCAFEBABEu + ((uint32_t)slot->prio * 0x10203040u);
    volatile uint32_t check_xor = magic_a ^ magic_b;

    uint32_t depth = env->cur_depth + 1u;
    env->cur_depth = depth;
    __arch_spec_record(env, VSF_ARCH_SPEC_TRACE_ENTER, slot->id, slot->prio, (uint8_t)depth);
    env->ran_count[slot->id]++;

    if (slot->trigger_next != 0u) {
        slot->trigger_next = 0u;
        vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + slot->next_swi_id));
        __DSB();
        __ISB();
    } else {
        /* Clobber temporary arithmetic inside leaf handler to exercise caller-saved preservation. */
        volatile uint32_t scratch = magic_a + magic_b;
        VSF_UNUSED_PARAM(scratch);
    }

    if ((magic_a ^ magic_b) != check_xor) {
        env->ctx_corrupted = 1u;
    }
    __arch_spec_record(env, VSF_ARCH_SPEC_TRACE_EXIT, slot->id, slot->prio, (uint8_t)depth);
    env->cur_depth = depth - 1u;
}

static void __arch_spec_release_swis(vsf_arch_spec_env_t *env)
{
    for (uint_fast8_t i = 0u; i < __VSF_ARCH_SPEC_SWI_COUNT; i++) {
        if (env->swi_armed[i] != 0u) {
            (void)vsf_swi_init((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + i), vsf_arch_prio_0, NULL, NULL);
            env->swi_armed[i] = 0u;
        }
    }
}

static void __arch_spec_arm_swi(vsf_arch_spec_env_t *env, uint8_t id, uint32_t level, uint8_t trigger_next,
                                uint8_t next_swi_id)
{
    vsf_arch_spec_swi_slot_t *slot = &__vsf_arch_spec_slots[id];
    slot->env = env;
    slot->id = id;
    slot->prio = (uint8_t)level;
    slot->trigger_next = trigger_next;
    slot->next_swi_id = next_swi_id;

    vsf_err_t err = vsf_swi_init((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + id), __arch_spec_prio_by_level(level),
                                 __arch_spec_swi_handler, slot);
    VSF_TEST_ASSERT_ERR_NONE(err);
    env->swi_armed[id] = 1u;
}

#endif /* __VSF_ARCH_SPEC_HAS_CM_SWI */

#if __VSF_ARCH_SPEC_HAS_EDA_TIMER

static void __arch_spec_on_cb_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    vsf_arch_spec_env_t *env = &__vsf_arch_spec_env;
    if (env->timer_stage == 0u) {
        env->timer_stage = 1u;
        if (vsf_callback_timer_add_ms(&env->cb_timer, 10u) != VSF_ERR_NONE) {
            env->timer_err = 1u;
        }
    } else if (env->timer_stage == 1u) {
        env->timer_stage = 2u;
        env->timer_armed = 0u;
    }
}

static void __arch_spec_on_wrap_timer(vsf_callback_timer_t *timer)
{
    vsf_arch_spec_wrap_timer_t *wt = (vsf_arch_spec_wrap_timer_t *)timer;
    vsf_arch_spec_env_t *env = wt->env;
    uint32_t idx = env->wrap_fire_count;
    if (idx < __VSF_ARCH_SPEC_WRAP_TIMER_COUNT) {
        env->wrap_order[idx] = wt->slot;
    }
    env->wrap_fire_count = idx + 1u;
    if (wt->slot < __VSF_ARCH_SPEC_WRAP_TIMER_COUNT) {
        env->wrap_slot_count[wt->slot]++;
        env->wrap_armed[wt->slot] = 0u;
    }
}

static void __arch_spec_wrap_reset(vsf_arch_spec_env_t *env)
{
    env->wrap_fire_count = 0u;
    for (uint8_t i = 0u; i < __VSF_ARCH_SPEC_WRAP_TIMER_COUNT; i++) {
        env->wrap_timers[i].env = env;
        env->wrap_timers[i].slot = i;
        env->wrap_timers[i].timer.on_timer = __arch_spec_on_wrap_timer;
        vsf_callback_timer_init(&env->wrap_timers[i].timer);
        env->wrap_slot_count[i] = 0u;
        env->wrap_order[i] = 0xFFu;
        env->wrap_armed[i] = 0u;
    }
}

static vsf_systimer_tick_t __arch_spec_non_zero_due(vsf_systimer_tick_t due)
{
    return (due == (vsf_systimer_tick_t)0u) ? (vsf_systimer_tick_t)1u : due;
}

#endif /* __VSF_ARCH_SPEC_HAS_EDA_TIMER */

static void __arch_spec_check_prigroup(const char **skip_reason, uint32_t min_levels)
{
#if defined(__RTOS__)
    VSF_UNUSED_PARAM(min_levels);
    *skip_reason = "rtos_hosted_arch";
#elif !__VSF_ARCH_SPEC_HAS_CM_SWI
    VSF_UNUSED_PARAM(min_levels);
#if (defined(__ARM_ARCH_PROFILE) && (__ARM_ARCH_PROFILE == 'M')) || (defined(__TARGET_PROFILE_M) && __TARGET_PROFILE_M)
    *skip_reason = "extra_swi_unavailable";
#else
    *skip_reason = "sim_host_no_nvic";
#endif
#else
    uint32_t levels = __arch_spec_preempt_level_count();
    VSF_TEST_METRIC("nvic_preempt_levels", "%lu", (unsigned long)levels);
    VSF_TEST_METRIC("test_swi_base", "%lu", (unsigned long)__VSF_ARCH_SPEC_SWI_BASE);
    VSF_TEST_ASSERT(levels >= min_levels);
#endif
}

static void __arch_spec_run_preempt_sweep(vsf_spec_state_t *state)
{
#if __VSF_ARCH_SPEC_HAS_CM_SWI
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;
    uint32_t prio_num = (uint32_t)VSF_ARCH_PRI_NUM;

    for (uint32_t k = 0u; (k + 1u) < prio_num; k++) {
        __arch_spec_wdt_feed(state->runner);
        __arch_spec_swi_reset_trace(env);
        __arch_spec_arm_swi(env, 0u, k, 1u, 1u);
        __arch_spec_arm_swi(env, 1u, k + 1u, 0u, 0u);
        vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
        __DSB();
        __ISB();
        VSF_TEST_ASSERT(env->ctx_corrupted == 0u);
        VSF_TEST_ASSERT(vsf_arch_spec_verify_preempt(env->evts, env->evt_count, 0u, 1u));
        __arch_spec_release_swis(env);
    }

    __arch_spec_swi_reset_trace(env);
    __arch_spec_arm_swi(env, 0u, 0u, 1u, 1u);
    __arch_spec_arm_swi(env, 1u, prio_num - 1u, 0u, 0u);
    vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
    __DSB();
    __ISB();
    VSF_TEST_ASSERT(env->ctx_corrupted == 0u);
    VSF_TEST_ASSERT(vsf_arch_spec_verify_preempt(env->evts, env->evt_count, 0u, 1u));
    __arch_spec_release_swis(env);
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __arch_spec_run_non_preempt(vsf_spec_state_t *state)
{
#if __VSF_ARCH_SPEC_HAS_CM_SWI
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;
    uint32_t prio_num = (uint32_t)VSF_ARCH_PRI_NUM;

    /* Reverse priority pairs: high -> low must not preempt. */
    __arch_spec_swi_reset_trace(env);
    __arch_spec_arm_swi(env, 0u, prio_num - 1u, 1u, 1u);
    __arch_spec_arm_swi(env, 1u, 0u, 0u, 0u);
    vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
    __DSB();
    __ISB();
    VSF_TEST_ASSERT(env->ctx_corrupted == 0u);
    VSF_TEST_ASSERT(vsf_arch_spec_verify_non_preempt(env->evts, env->evt_count, 0u, 1u));
    __arch_spec_release_swis(env);

    /* Same-level pairs across representative priority bands must not preempt. */
    uint32_t same_levels[3] = { 0u, prio_num / 2u, prio_num - 1u };
    for (size_t i = 0u; i < dimof(same_levels); i++) {
        __arch_spec_wdt_feed(state->runner);
        __arch_spec_swi_reset_trace(env);
        __arch_spec_arm_swi(env, 0u, same_levels[i], 1u, 1u);
        __arch_spec_arm_swi(env, 1u, same_levels[i], 0u, 0u);
        vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
        __DSB();
        __ISB();
        VSF_TEST_ASSERT(env->ctx_corrupted == 0u);
        VSF_TEST_ASSERT(vsf_arch_spec_verify_non_preempt(env->evts, env->evt_count, 0u, 1u));
        __arch_spec_release_swis(env);
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __arch_spec_run_nesting_3level(vsf_spec_state_t *state)
{
#if __VSF_ARCH_SPEC_HAS_CM_SWI
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;
    uint32_t prio_num = (uint32_t)VSF_ARCH_PRI_NUM;

    __arch_spec_swi_reset_trace(env);
    __arch_spec_arm_swi(env, 0u, 0u, 1u, 1u);
    __arch_spec_arm_swi(env, 1u, prio_num / 2u, 1u, 2u);
    __arch_spec_arm_swi(env, 2u, prio_num - 1u, 0u, 0u);
    vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
    __DSB();
    __ISB();
    VSF_TEST_ASSERT(env->ctx_corrupted == 0u);
    VSF_TEST_ASSERT(vsf_arch_spec_verify_nesting_3level(env->evts, env->evt_count, 0u, 1u, 2u));
    __arch_spec_release_swis(env);
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __arch_spec_run_basepri_sweep(vsf_spec_state_t *state)
{
#if __VSF_ARCH_SPEC_HAS_CM_SWI
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;
    uint32_t prio_num = (uint32_t)VSF_ARCH_PRI_NUM;

    for (uint32_t k = 0u; (k + 1u) < prio_num; k++) {
        __arch_spec_wdt_feed(state->runner);
        __arch_spec_swi_reset_trace(env);
        __arch_spec_arm_swi(env, 0u, k, 0u, 0u);
        __arch_spec_arm_swi(env, 1u, k + 1u, 0u, 0u);

        vsf_arch_prio_t orig = vsf_set_base_priority(__arch_spec_prio_by_level(k));
        env->saved_basepri = orig;
        env->basepri_active = 1u;

        vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
        __DSB();
        __ISB();
        uint32_t blocked_during = env->ran_count[0];

        vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 1u));
        __DSB();
        __ISB();
        uint32_t allowed_during = env->ran_count[1];

        (void)vsf_set_base_priority(orig);
        env->basepri_active = 0u;
        __DSB();
        __ISB();

        VSF_TEST_ASSERT_EQ(blocked_during, 0u);
        VSF_TEST_ASSERT_EQ(allowed_during, 1u);
        VSF_TEST_ASSERT_EQ(env->ran_count[0], 1u);
        __arch_spec_release_swis(env);
    }
#else
    VSF_UNUSED_PARAM(state);
#endif
}

static void __arch_spec_run_crit_protect_int(vsf_spec_state_t *state)
{
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;

    vsf_protect_t p1 = vsf_protect_int();
    env->saved_prot = p1;
    env->prot_active = 1u;
    vsf_protect_t p2 = vsf_protect_int();
    vsf_unprotect_int(p2);
    vsf_unprotect_int(p1);
    env->prot_active = 0u;

#if __VSF_ARCH_SPEC_HAS_CM_SWI
    __arch_spec_swi_reset_trace(env);
    __arch_spec_arm_swi(env, 0u, (uint32_t)VSF_ARCH_PRI_NUM - 1u, 0u, 0u);

    p1 = vsf_protect_int();
    env->saved_prot = p1;
    env->prot_active = 1u;

    vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
    __DSB();
    __ISB();
    uint32_t ran_during = env->ran_count[0];

    vsf_unprotect_int(p1);
    env->prot_active = 0u;
    __DSB();
    __ISB();

    VSF_TEST_ASSERT_EQ(ran_during, 0u);
    VSF_TEST_ASSERT_EQ(env->ran_count[0], 1u);
    __arch_spec_release_swis(env);

    /* Nested critical section mid-IRQ check: trigger SWI after inner unprotect
     * while outer protect is still held; handler must remain masked until outer
     * unprotect executes. */
    __arch_spec_swi_reset_trace(env);
    __arch_spec_arm_swi(env, 0u, (uint32_t)VSF_ARCH_PRI_NUM - 1u, 0u, 0u);

    p1 = vsf_protect_int();
    env->saved_prot = p1;
    env->prot_active = 1u;
    vsf_protect_t p2_inner = vsf_protect_int();
    vsf_unprotect_int(p2_inner);
    __DSB();
    __ISB();

    vsf_swi_trigger((uint_fast8_t)(__VSF_ARCH_SPEC_SWI_BASE + 0u));
    __DSB();
    __ISB();
    uint32_t ran_after_inner = env->ran_count[0];

    vsf_unprotect_int(p1);
    env->prot_active = 0u;
    __DSB();
    __ISB();

    VSF_TEST_ASSERT_EQ(ran_after_inner, 0u);
    VSF_TEST_ASSERT_EQ(env->ran_count[0], 1u);
    __arch_spec_release_swis(env);
#endif
}

#if __VSF_ARCH_SPEC_HAS_EDA_TIMER || __VSF_ARCH_SPEC_HAS_SYSTIMER
static int64_t __arch_spec_tick_diff(vsf_systimer_tick_t a, vsf_systimer_tick_t b)
{
    if (sizeof(vsf_systimer_tick_t) == sizeof(uint32_t)) {
        return (int64_t)(int32_t)((uint32_t)a - (uint32_t)b);
    }
    return (int64_t)((uint64_t)a - (uint64_t)b);
}
#endif

static void __arch_spec_run_eda_callback_timer(vsf_spec_state_t *state, const char **skip_reason)
{
#if __VSF_ARCH_SPEC_HAS_EDA_TIMER
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;
    env->timer_stage = 0u;
    env->timer_err = 0u;
    env->cb_timer.on_timer = __arch_spec_on_cb_timer;
    vsf_callback_timer_init(&env->cb_timer);

    vsf_systimer_tick_t t0 = vsf_systimer_get();
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add_ms(&env->cb_timer, 10u));
    env->timer_armed = 1u;

    uint32_t polls = 0u;
    while ((env->timer_stage < 2u) && (polls < 500u)) {
        vsf_test_delay_ms(1u);
        __arch_spec_wdt_feed(state->runner);
        polls++;
    }

    VSF_TEST_ASSERT_EQ(env->timer_err, 0u);
    VSF_TEST_ASSERT_EQ(env->timer_stage, 2u);
    vsf_systimer_tick_t t1 = vsf_systimer_get();
    VSF_TEST_ASSERT(__arch_spec_tick_diff(t1, t0) > 0);
    VSF_UNUSED_PARAM(skip_reason);
#else
    VSF_UNUSED_PARAM(state);
    *skip_reason = "kernel_timer_required";
#endif
}

static void __arch_spec_run_systimer_monotonic_freq(vsf_spec_state_t *state, const char **skip_reason)
{
#if __VSF_ARCH_SPEC_HAS_SYSTIMER
    uint32_t freq = vsf_systimer_get_freq();
    VSF_TEST_ASSERT(freq > 0u);

    long wait_ms_cfg = vsf_test_param_get_int("wait_ms", 500L);
    if (wait_ms_cfg < 20L) {
        wait_ms_cfg = 20L;
    } else if (wait_ms_cfg > 1500L) {
        wait_ms_cfg = 1500L;
    }
    uint32_t wait_ms = (uint32_t)wait_ms_cfg;
    vsf_systimer_tick_t wait_ticks = vsf_systimer_ms_to_tick(wait_ms);
    VSF_TEST_ASSERT(wait_ticks > 0u);

    VSF_TEST_METRIC("reported_freq_hz", "%lu", (unsigned long)freq);
    VSF_TEST_METRIC("wait_ticks", "%llu", (unsigned long long)wait_ticks);
    VSF_TEST_STEP("pulse_start", "wait_ms=%lu wait_ticks=%llu", (unsigned long)wait_ms, (unsigned long long)wait_ticks);

    vsf_systimer_tick_t start = vsf_systimer_get();
    vsf_systimer_tick_t prev = start;
    vsf_systimer_tick_t feed_step = (wait_ticks >= 20u) ? (wait_ticks / 20u) : 1u;
    vsf_systimer_tick_t next_feed = feed_step;

    while (true) {
        vsf_systimer_tick_t cur = vsf_systimer_get();
        VSF_TEST_ASSERT(__arch_spec_tick_diff(cur, prev) >= 0);
        prev = cur;

        vsf_systimer_tick_t elapsed = (vsf_systimer_tick_t)(cur - start);
        if (elapsed >= wait_ticks) {
            VSF_TEST_STEP("pulse_end", "elapsed_ticks=%llu", (unsigned long long)elapsed);
            break;
        }
        if (elapsed >= next_feed) {
            __arch_spec_wdt_feed(state->runner);
            next_feed += feed_step;
        }
#if defined(__RTOS__)
        if ((wait_ticks - elapsed) > vsf_systimer_ms_to_tick(2u)) {
            vsf_test_delay_ms(1u);
        }
#endif
    }

    VSF_UNUSED_PARAM(skip_reason);
#else
    VSF_UNUSED_PARAM(state);
    *skip_reason = "sim_host_no_systimer";
#endif
}

static void __arch_spec_run_baremetal_systimer_set(vsf_spec_state_t *state, const char **skip_reason)
{
#if VSF_USE_KERNEL == ENABLED
    VSF_UNUSED_PARAM(state);
    *skip_reason = "kernel_owns_systimer";
#elif __VSF_ARCH_SPEC_HAS_SYSTIMER
    vsf_systimer_tick_t start = vsf_systimer_get();
    vsf_systimer_tick_t delta = vsf_systimer_ms_to_tick(2u);
    VSF_TEST_ASSERT(vsf_systimer_set(start + delta));
    while ((vsf_systimer_tick_t)(vsf_systimer_get() - start) < delta) {
        __arch_spec_wdt_feed(state->runner);
    }
    VSF_UNUSED_PARAM(skip_reason);
#else
    VSF_UNUSED_PARAM(state);
    *skip_reason = "sim_host_no_systimer";
#endif
}

static void __arch_spec_run_systimer_wrap_and_expired_deadline(vsf_spec_state_t *state, const char **skip_reason)
{
#if !__VSF_ARCH_SPEC_HAS_SYSTIMER
    VSF_UNUSED_PARAM(state);
    *skip_reason = "sim_host_no_systimer";
#else
    VSF_UNUSED_PARAM(skip_reason);

    uint32_t u32_before = 0xFFFFFFF0u;
    uint32_t u32_after = 0x00000010u;
    VSF_TEST_ASSERT_EQ((int32_t)(u32_after - u32_before), 32);
    VSF_TEST_ASSERT_EQ((int32_t)(u32_before - u32_after), -32);
    VSF_TEST_ASSERT_EQ((uint32_t)(u32_after - u32_before), 32u);

    vsf_systimer_tick_t tick_max = (vsf_systimer_tick_t)(~(vsf_systimer_tick_t)0);
    vsf_systimer_tick_t wrap_start = tick_max - (vsf_systimer_tick_t)0x0Fu;
    vsf_systimer_tick_t wrap_end = (vsf_systimer_tick_t)0x10u;
    VSF_TEST_ASSERT_EQ(__arch_spec_tick_diff(wrap_end, wrap_start), 32);
    VSF_TEST_ASSERT_EQ(__arch_spec_tick_diff(wrap_start, wrap_end), -32);
    VSF_TEST_ASSERT((vsf_systimer_tick_t)(wrap_end - wrap_start) == (vsf_systimer_tick_t)32u);

#if __VSF_ARCH_SPEC_HAS_EDA_TIMER
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;
    VSF_TEST_ASSERT(vsf_systimer_get_duration(wrap_start, wrap_end) == (vsf_systimer_tick_t)32u);

    vsf_systimer_tick_t elapsed_t0 = vsf_systimer_get();
    vsf_test_delay_ms(2u);
    VSF_TEST_ASSERT(vsf_systimer_get_elapsed(elapsed_t0) > (vsf_systimer_tick_t)0u);

    for (uint32_t wait = 0u; (vsf_systimer_get() <= (vsf_systimer_tick_t)2u) && (wait < 50u); wait++) {
        vsf_test_delay_ms(1u);
        __arch_spec_wdt_feed(state->runner);
    }

    __arch_spec_wrap_reset(env);
    env->wrap_armed[0] = 1u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add(&env->wrap_timers[0].timer, (vsf_systimer_tick_t)0u));
    for (uint32_t polls = 0u; (env->wrap_fire_count < 1u) && (polls < 100u); polls++) {
        vsf_test_delay_ms(1u);
        __arch_spec_wdt_feed(state->runner);
    }
    vsf_test_delay_ms(2u);
    VSF_TEST_ASSERT_EQ(env->wrap_fire_count, 1u);
    VSF_TEST_ASSERT_EQ(env->wrap_slot_count[0], 1u);

    vsf_systimer_tick_t cur = vsf_systimer_get();
    vsf_systimer_tick_t back = vsf_systimer_ms_to_tick(2u);
    if (back >= cur) {
        back = (cur > (vsf_systimer_tick_t)1u) ? (cur - (vsf_systimer_tick_t)1u) : (vsf_systimer_tick_t)0u;
    }
    vsf_systimer_tick_t expired_due = __arch_spec_non_zero_due(cur - back);

    __arch_spec_wrap_reset(env);
    env->wrap_armed[0] = 1u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add_due(&env->wrap_timers[0].timer, expired_due));
    for (uint32_t polls = 0u; (env->wrap_fire_count < 1u) && (polls < 100u); polls++) {
        vsf_test_delay_ms(1u);
        __arch_spec_wdt_feed(state->runner);
    }
    vsf_test_delay_ms(2u);
    VSF_TEST_ASSERT_EQ(env->wrap_fire_count, 1u);
    VSF_TEST_ASSERT_EQ(env->wrap_slot_count[0], 1u);

    __arch_spec_wrap_reset(env);
    vsf_systimer_tick_t base = vsf_systimer_get();
    vsf_systimer_tick_t d_near = __arch_spec_non_zero_due(base + vsf_systimer_ms_to_tick(5u));
    vsf_systimer_tick_t d_mid = __arch_spec_non_zero_due(base + vsf_systimer_ms_to_tick(10u));
    vsf_systimer_tick_t d_far = __arch_spec_non_zero_due(base + vsf_systimer_ms_to_tick(15u));

    env->wrap_armed[3] = 1u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add_due(&env->wrap_timers[3].timer, d_far));
    env->wrap_armed[1] = 1u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add_due(&env->wrap_timers[1].timer, d_mid));
    env->wrap_armed[2] = 1u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add_due(&env->wrap_timers[2].timer, d_mid));
    env->wrap_armed[0] = 1u;
    VSF_TEST_ASSERT_ERR_NONE(vsf_callback_timer_add_due(&env->wrap_timers[0].timer, d_near));

    for (uint32_t polls = 0u; (env->wrap_fire_count < __VSF_ARCH_SPEC_WRAP_TIMER_COUNT) && (polls < 300u); polls++) {
        vsf_test_delay_ms(1u);
        __arch_spec_wdt_feed(state->runner);
    }
    vsf_test_delay_ms(5u);

    VSF_TEST_ASSERT_EQ(env->wrap_fire_count, __VSF_ARCH_SPEC_WRAP_TIMER_COUNT);
    for (uint8_t i = 0u; i < __VSF_ARCH_SPEC_WRAP_TIMER_COUNT; i++) {
        VSF_TEST_ASSERT_EQ(env->wrap_slot_count[i], 1u);
    }
    VSF_TEST_ASSERT_EQ(env->wrap_order[0], 0u);
    VSF_TEST_ASSERT_EQ(env->wrap_order[3], 3u);
    VSF_TEST_ASSERT(((env->wrap_order[1] == 1u) && (env->wrap_order[2] == 2u)) ||
                    ((env->wrap_order[1] == 2u) && (env->wrap_order[2] == 1u)));
#else
    VSF_UNUSED_PARAM(state);
#endif
#endif
}

static int __boot_persist_write(void *target, const void *buf, uint32_t len)
{
    boot_reset_mock_persist_t *m = (boot_reset_mock_persist_t *)target;
    if ((m == NULL) || (buf == NULL) || (len == 0u)) {
        return 0;
    }
    size_t avail = sizeof(m->out_buf) - 1u - m->out_len;
    size_t copy_len = ((size_t)len < avail) ? (size_t)len : avail;
    if (copy_len > 0u) {
        memcpy(m->out_buf + m->out_len, buf, copy_len);
        m->out_len += copy_len;
        m->out_buf[m->out_len] = '\0';
    }
    return (int)len;
}

static vsf_test_reset_reason_t __boot_persist_reset_reason(void *target)
{
    const boot_reset_mock_persist_t *m = (const boot_reset_mock_persist_t *)target;
    return (m != NULL) ? m->reason : VSF_TEST_RESET_COLD;
}

static bool __boot_persist_load(void *target, vsf_test_persist_record_t *out)
{
    const boot_reset_mock_persist_t *m = (const boot_reset_mock_persist_t *)target;
    if ((m == NULL) || (out == NULL) || !m->load_ok) {
        return false;
    }
    *out = m->slot;
    return true;
}

static bool __boot_persist_save(void *target, const vsf_test_persist_record_t *rec)
{
    boot_reset_mock_persist_t *m = (boot_reset_mock_persist_t *)target;
    if ((m == NULL) || (rec == NULL) || !m->save_ok) {
        return false;
    }
    m->save_calls++;
    m->slot = *rec;
    return true;
}

static void __boot_persist_clear(void *target)
{
    boot_reset_mock_persist_t *m = (boot_reset_mock_persist_t *)target;
    if (m != NULL) {
        m->clear_calls++;
        memset(&m->slot, 0, sizeof(m->slot));
    }
}

static void __boot_persist_reboot(void *target)
{
    boot_reset_mock_persist_t *m = (boot_reset_mock_persist_t *)target;
    if (m != NULL) {
        m->reboot_calls++;
        if (m->reboot_jmp_armed) {
            m->reboot_jmp_armed = false;
            longjmp(m->reboot_jmp, 1);
        }
    }
}

static void __boot_persist_invoke_reboot(boot_reset_mock_persist_t *m, vsf_test_ctx_t *fake_ctx, uint8_t fault_code,
                                         const char *detail)
{
    m->reboot_jmp_armed = true;
    if (setjmp(m->reboot_jmp) == 0) {
        vsf_test_reboot_ctx(fake_ctx, fault_code, __FILE__, (uint32_t)__LINE__, __func__, detail);
    }
}

static void __boot_persist_dummy_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
}

static void __arch_spec_run_boot_reset_persist(vsf_spec_state_t *state)
{
    vsf_test_ctx_t *ctx = state->runner;
    static const vsf_test_suite_t mock_suite = {
        .name = "boot_mock_suite",
        .tags = "unit,boot",
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 6u,
        .run_fn = __boot_persist_dummy_run,
    };

    boot_reset_mock_persist_t m;
    memset(&m, 0, sizeof(m));
    m.load_ok = true;
    m.save_ok = true;

    const vsf_test_port_t mock_port = {
        .target = &m,
        .write = __boot_persist_write,
        .reset_reason = __boot_persist_reset_reason,
        .reboot = __boot_persist_reboot,
        .persist_load = __boot_persist_load,
        .persist_save = __boot_persist_save,
        .persist_clear = __boot_persist_clear,
    };

    vsf_test_t eng;

    /* 1. Cold POR with uninitialized SRAM garbage must be rejected cleanly. */
    memset(&m.slot, 0xA5, sizeof(m.slot));
    m.reason = VSF_TEST_RESET_COLD;
    memset(&eng, 0, sizeof(eng));
    eng.port = &mock_port;
    eng.initialized = true;
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng));
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng.fault_count, 0u);
    VSF_TEST_ASSERT_CTX(ctx, !eng.has_last_fault);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.out_len, 0u);

    /* 2. Valid magic/version with corrupted CRC32 must be rejected cleanly. */
    memset(&m.slot, 0, sizeof(m.slot));
    vsf_test_persist_mark_start(&eng, &mock_suite, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.magic, VSF_TEST_PERSIST_MAGIC);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.in_progress, 1u);
    m.slot.crc32 ^= 0x00010001u;
    memset(&eng, 0, sizeof(eng));
    eng.port = &mock_port;
    eng.initialized = true;
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng));
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng.fault_count, 0u);
    VSF_TEST_ASSERT_CTX(ctx, !eng.has_last_fault);

    /* 3. Corrupted magic or unsupported version must be rejected cleanly. */
    memset(&m.slot, 0, sizeof(m.slot));
    vsf_test_persist_mark_start(&eng, &mock_suite, 2u);
    m.slot.magic ^= 1u;
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng));
    m.slot.magic = VSF_TEST_PERSIST_MAGIC;
    m.slot.version = VSF_TEST_PERSIST_VERSION + 1u;
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng));

    /* 4. Warm WDT reset survival and consume-once clearing (prevents infinite boot loop). */
    m.out_len = 0u;
    m.out_buf[0] = '\0';
    m.save_calls = 0u;
    memset(&eng, 0, sizeof(eng));
    eng.port = &mock_port;
    eng.initialized = true;
    vsf_test_persist_mark_start(&eng, &mock_suite, 3u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.in_progress, 1u);

    vsf_test_t eng_warm;
    memset(&eng_warm, 0, sizeof(eng_warm));
    eng_warm.port = &mock_port;
    eng_warm.initialized = true;
    m.reason = VSF_TEST_RESET_WDT;
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_fault_check(&eng_warm));
    VSF_TEST_ASSERT_CTX(ctx, eng_warm.has_last_fault);
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng_warm.last_fault.case_idx, 3u);
    VSF_TEST_ASSERT_CTX(ctx, strcmp(eng_warm.last_fault.suite_name, "boot_mock_suite") == 0);
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_is_faulted(&eng_warm, "boot_mock_suite", 3u));
    VSF_TEST_ASSERT_CTX(ctx, strstr(m.out_buf, "@VT FAULT") != NULL);
    VSF_TEST_ASSERT_CTX(ctx, strstr(m.out_buf, "reason=wdt") != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.in_progress, 0u);

    m.out_len = 0u;
    m.out_buf[0] = '\0';
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng_warm));

    vsf_test_t eng_next;
    memset(&eng_next, 0, sizeof(eng_next));
    eng_next.port = &mock_port;
    eng_next.initialized = true;
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng_next));
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng_next.fault_count, 0u);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_is_faulted(&eng_next, "boot_mock_suite", 3u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.out_len, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng_next.persist_seq, eng_warm.persist_seq);
    VSF_TEST_ASSERT_CTX(ctx, eng_next.persist_seq >= 1u);

    /* 5. Warm SW fault survival via vsf_test_reboot_ctx, consume-once, and fault_clear. */
    m.out_len = 0u;
    m.out_buf[0] = '\0';
    m.reboot_calls = 0u;
    vsf_test_ctx_t fake_ctx;
    memset(&fake_ctx, 0, sizeof(fake_ctx));
    fake_ctx.engine = &eng_next;
    fake_ctx.suite = &mock_suite;
    fake_ctx.case_idx = 5u;
    __boot_persist_invoke_reboot(&m, &fake_ctx, 0x42u, "sw_fault_sim");
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.reboot_calls, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.in_progress, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.fault_code, 0x42u);

    vsf_test_t eng_sw;
    memset(&eng_sw, 0, sizeof(eng_sw));
    eng_sw.port = &mock_port;
    eng_sw.initialized = true;
    m.reason = VSF_TEST_RESET_FAULT;
    VSF_TEST_ASSERT_CTX(ctx, vsf_test_fault_check(&eng_sw));
    VSF_TEST_ASSERT_CTX(ctx, eng_sw.has_last_fault);
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng_sw.last_fault.case_idx, 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng_sw.last_fault.fault_code, 0x42u);
    VSF_TEST_ASSERT_CTX(ctx, strcmp(eng_sw.last_fault.detail, "sw_fault_sim") == 0);
    VSF_TEST_ASSERT_CTX(ctx, strstr(m.out_buf, "reason=fault") != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, m.slot.in_progress, 0u);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_fault_check(&eng_sw));

    vsf_test_fault_clear(&eng_sw);
    VSF_TEST_ASSERT_EQ_CTX(ctx, eng_sw.fault_count, 0u);
    VSF_TEST_ASSERT_CTX(ctx, !eng_sw.has_last_fault);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_test_is_faulted(&eng_sw, "boot_mock_suite", 5u));
}

static bool __boot_reset_verify_handover(const boot_reset_handover_t *h)
{
    if (h == NULL) {
        return false;
    }
    if ((h->sp == 0u) || ((h->sp & 7u) != 0u)) {
        return false;
    }
    if ((h->vtor & 0x7Fu) != 0u) {
        return false;
    }
    if ((h->primask != 0u) || (h->systick_ctrl != 0u) || (h->nvic_iser_mask != 0u) || (h->nvic_ispr_mask != 0u) ||
        (h->vectactive != 0u)) {
        return false;
    }
    return true;
}

static void __arch_spec_run_boot_reset_handover(vsf_spec_state_t *state)
{
    vsf_test_ctx_t *ctx = state->runner;

    /* 1. Startup 8-byte stack alignment invariant. */
    volatile uint64_t stack_probe = 0u;
    VSF_TEST_ASSERT_EQ_CTX(ctx, ((uintptr_t)&stack_probe) & 7u, 0u);

    /* 2. .data non-zero initialization and writability. */
    VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_data_word, 0x5A3C96E1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_data_byte, 0xA5u);
    __boot_spec_data_word = 0xA5C3691Eu;
    VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_data_word, 0xA5C3691Eu);
    __boot_spec_data_word = 0x5A3C96E1u;

    /* 3. .bss zero-initialization and writability. */
    for (size_t i = 0u; i < dimof(__boot_spec_bss_words); i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_bss_words[i], 0u);
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_bss_byte, 0u);
    __boot_spec_bss_words[0] = 0x12345678u;
    __boot_spec_bss_byte = 0x5Au;
    VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_bss_words[0], 0x12345678u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __boot_spec_bss_byte, 0x5Au);
    __boot_spec_bss_words[0] = 0u;
    __boot_spec_bss_byte = 0u;

    /* 4. Portable handover state contract validation (clean accepted, dirty/misaligned rejected). */
    boot_reset_handover_t clean = {
        .sp = (uintptr_t)&stack_probe,
        .vtor = 0x08000000u,
        .primask = 0u,
        .systick_ctrl = 0u,
        .nvic_iser_mask = 0u,
        .nvic_ispr_mask = 0u,
        .vectactive = 0u,
    };
    VSF_TEST_ASSERT_CTX(ctx, __boot_reset_verify_handover(&clean));

    boot_reset_handover_t bad_sp = clean;
    bad_sp.sp += 4u;
    VSF_TEST_ASSERT_CTX(ctx, !__boot_reset_verify_handover(&bad_sp));

    boot_reset_handover_t bad_vtor = clean;
    bad_vtor.vtor = 0x08000040u;
    VSF_TEST_ASSERT_CTX(ctx, !__boot_reset_verify_handover(&bad_vtor));

    boot_reset_handover_t bad_systick = clean;
    bad_systick.systick_ctrl = 0x07u;
    VSF_TEST_ASSERT_CTX(ctx, !__boot_reset_verify_handover(&bad_systick));

    boot_reset_handover_t bad_nvic_pending = clean;
    bad_nvic_pending.nvic_ispr_mask = 0x01u;
    VSF_TEST_ASSERT_CTX(ctx, !__boot_reset_verify_handover(&bad_nvic_pending));

    boot_reset_handover_t bad_primask = clean;
    bad_primask.primask = 1u;
    VSF_TEST_ASSERT_CTX(ctx, !__boot_reset_verify_handover(&bad_primask));

#if !defined(__RTOS__) && ((defined(__ARM_ARCH_PROFILE) && (__ARM_ARCH_PROFILE == 'M')) || \
                           (defined(__TARGET_PROFILE_M) && __TARGET_PROFILE_M))
    uint32_t hw_sp = ((__get_CONTROL() & 2u) != 0u) ? __get_PSP() : __get_MSP();
    VSF_TEST_ASSERT_EQ_CTX(ctx, hw_sp & 7u, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __get_PRIMASK(), 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, SCB->ICSR & SCB_ICSR_VECTACTIVE_Msk, 0u);
#if defined(__VTOR_PRESENT) && (__VTOR_PRESENT == 1)
    uint32_t hw_vtor = SCB->VTOR;
    VSF_TEST_ASSERT_EQ_CTX(ctx, hw_vtor & 0x7Fu, 0u);
    const uint32_t *vec = (const uint32_t *)(uintptr_t)hw_vtor;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vec[0] & 7u, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vec[1] & 1u, 1u);
#endif
    if ((SysTick->CTRL & SysTick_CTRL_ENABLE_Msk) != 0u) {
        VSF_TEST_ASSERT_CTX(ctx, SysTick->LOAD > 0u);
    }
    VSF_TEST_METRIC_CTX(ctx, "handover_mode", "%s", "cortex_m_hw");
#else
    VSF_TEST_METRIC_CTX(ctx, "handover_mode", "%s", "host_portable_mock");
#endif
}

static int __boot_mid_xfer_write(void *target, const void *buf, uint32_t len)
{
    VSF_UNUSED_PARAM(target);
    VSF_UNUSED_PARAM(buf);
    return (int)len;
}

static void __boot_mid_xfer_sim_hook(const char *periph_name, void *inst_ptr, uint32_t event_type)
{
    VSF_UNUSED_PARAM(periph_name);
    boot_reset_mock_dev_t *dev = (boot_reset_mock_dev_t *)inst_ptr;
    if ((dev == NULL) || (dev->last_state == NULL)) {
        return;
    }
    if (event_type == (uint32_t)VSF_SPEC_SIM_CPL) {
        vsf_spec_state_t *st = dev->last_state;
        uint32_t off = (st->buf_offset < 4u) ? (uint32_t)st->buf_offset : 0u;
        memcpy(&st->rx_buf[off], &st->tx_buf[off], st->tx_len);
        st->actual_tx_cnt = st->tx_len;
        st->actual_rx_cnt = st->tx_len;
        st->rx_len = st->tx_len;
        dev->xfer_active = 0u;
        vsf_spec_on_irq(st, 0x01u, true);
    }
}

static vsf_err_t __boot_mid_xfer_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                      const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    boot_reset_mock_dev_t *dev = (boot_reset_mock_dev_t *)inst_ptr;
    dev->last_state = state;

    switch (step->op) {
    case VSF_SPEC_OP_INIT:
        dev->inited = 1u;
        dev->enabled = 0u;
        dev->xfer_active = 0u;
        dev->stale_pending = 0u;
        dev->irq_mask = 0u;
        memset(dev->rx_shadow, 0, sizeof(dev->rx_shadow));
        dev->init_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_FINI:
        dev->inited = 0u;
        dev->enabled = 0u;
        dev->xfer_active = 0u;
        dev->irq_mask = 0u;
        dev->fini_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE:
        if (dev->inited == 0u) {
            return VSF_ERR_FAIL;
        }
        dev->enabled = 1u;
        dev->enable_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_DISABLE:
        if (dev->xfer_active != 0u) {
            return VSF_ERR_BUSY;
        }
        dev->enabled = 0u;
        dev->disable_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_ENABLE:
        dev->irq_mask |= step->arg1;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_IRQ_DISABLE:
        dev->irq_mask &= ~step->arg1;
        dev->irq_dis_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_START_XFER:
        if ((dev->inited == 0u) || (dev->enabled == 0u) || (dev->stale_pending != 0u)) {
            return VSF_ERR_FAIL;
        }
        state->tx_len = step->arg0;
        dev->xfer_active = 1u;
        dev->xfer_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CANCEL:
        dev->cancel_calls++;
        dev->xfer_active = 0u;
        dev->stale_pending = 0u;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_EXPECT_BUSY:
        state->busy = dev->xfer_active;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NONE;
    }
}

static bool __boot_mid_xfer_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)
{
    VSF_UNUSED_PARAM(timeout_ms);
    boot_reset_mock_dev_t *dev = (boot_reset_mock_dev_t *)inst_ptr;
    if (dev == NULL) {
        return false;
    }
    if ((dev->xfer_active != 0u) || ((state != NULL) && (state->xfer_active != 0u))) {
        dev->cancel_calls++;
        dev->xfer_active = 0u;
        dev->stale_pending = 0u;
        if (state != NULL) {
            state->xfer_active = 0u;
            state->busy = 0u;
        }
    }
    if ((dev->irq_mask != 0u) || ((state != NULL) && (state->irq_mask_enabled != 0u))) {
        dev->irq_dis_calls++;
        dev->irq_mask = 0u;
        if (state != NULL) {
            state->irq_mask_enabled = 0u;
        }
    }
    if ((dev->enabled != 0u) || ((state != NULL) && (state->enabled != 0u))) {
        dev->disable_calls++;
        dev->enabled = 0u;
        if (state != NULL) {
            state->enabled = 0u;
        }
    }
    if ((dev->inited != 0u) || ((state != NULL) && (state->inited != 0u))) {
        dev->fini_calls++;
        dev->inited = 0u;
        if (state != NULL) {
            state->inited = 0u;
        }
    }
    return true;
}

static void __boot_mid_xfer_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);
    const vsf_test_inst_t *inst = (const vsf_test_inst_t *)inst_arg;
    const boot_reset_mid_xfer_ctx_t *mctx = (const boot_reset_mid_xfer_ctx_t *)inst->handle;
    vsf_spec_run_case(mctx->spec_runner, runner, mctx->ops, mctx->dev, mctx->active_case);
}

static void __arch_spec_run_boot_reset_mid_xfer(vsf_spec_state_t *state)
{
    vsf_test_ctx_t *ctx = state->runner;

    static const vsf_spec_step_t abort_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
        VSF_SPEC_STEP_START_XFER(32u, 0u),
        VSF_SPEC_STEP_EXPECT_BUSY(0u), /* fails mid-transfer without DISABLE/FINI */
    };
    static const vsf_spec_step_t followup_steps[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_ENABLE(),
        VSF_SPEC_STEP_IRQ_ENABLE(0x01u),
        VSF_SPEC_STEP_START_XFER(24u, 0u),
        VSF_SPEC_STEP_EXPECT_CPL_EVENT(1u),
        VSF_SPEC_STEP_WAIT_CB(50u, 0x01u),
        VSF_SPEC_STEP_EXPECT_CB(1u),
        VSF_SPEC_STEP_EXPECT_TX_CNT(24u),
        VSF_SPEC_STEP_EXPECT_DATA(24u),
        VSF_SPEC_STEP_DISABLE(),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t abort_case = { "mid_xfer_abort", abort_steps, (uint16_t)dimof(abort_steps) };
    static const vsf_spec_case_t followup_case = { "mid_xfer_followup", followup_steps,
                                                   (uint16_t)dimof(followup_steps) };

    static const vsf_spec_ops_t boot_ops = {
        .periph_name = "boot_mock",
        .exec_step = __boot_mid_xfer_exec,
        .cleanup = __boot_mid_xfer_cleanup,
    };
    static const vsf_test_port_t silent_port = {
        .write = __boot_mid_xfer_write,
    };
    static const vsf_test_suite_t local_suite = {
        .name = "boot_mid_xfer_suite",
        .tags = "unit,boot",
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 1u,
        .run_fn = __boot_mid_xfer_suite_run,
    };

    static vsf_test_t local_eng;
    static vsf_spec_runner_t local_runner;
    static vsf_spec_state_t local_state;
    boot_reset_mock_dev_t dev;
    boot_reset_mid_xfer_ctx_t mctx;

    memset(&dev, 0, sizeof(dev));
    memset(&local_eng, 0, sizeof(local_eng));
    local_eng.port = &silent_port;
    local_eng.initialized = true;
    vsf_spec_runner_init(&local_runner, &local_state);
    vsf_spec_register_sim_hook(&local_runner, __boot_mid_xfer_sim_hook);

    mctx.spec_runner = &local_runner;
    mctx.ops = &boot_ops;
    mctx.dev = &dev;
    const vsf_test_inst_t local_inst = {
        .cap_tag = "hal.boot_mock",
        .name = "boot_mock0",
        .handle = &mctx,
    };

    /* Phase 1: Mid-transfer abort without DISABLE/FINI triggers automatic teardown. */
    mctx.active_case = &abort_case;
    vsf_test_result_t r1 = vsf_test_run_suite_case(&local_eng, &local_suite, 0u, &local_inst, NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, r1, VSF_TEST_RESULT_FAIL);
    VSF_TEST_ASSERT_CTX(ctx, !vsf_spec_is_pool_locked(&local_runner));
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.cancel_calls, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.irq_dis_calls, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.disable_calls, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.fini_calls, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.inited, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.enabled, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.xfer_active, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.irq_mask, 0u);

    /* Phase 2: Raw non-graceful reset leaving active transfer state without disable/fini,
     * followed by teardown recovery and an immediate follow-up transfer. */
    dev.inited = 1u;
    dev.enabled = 1u;
    dev.xfer_active = 1u;
    dev.stale_pending = 1u;
    dev.irq_mask = 0x0Fu;
    memset(dev.rx_shadow, 0xDE, sizeof(dev.rx_shadow));
    local_state.inited = 1u;
    local_state.enabled = 1u;
    local_state.xfer_active = 1u;
    local_state.irq_mask_enabled = 0x0Fu;
    local_state.cb_cnt = 7u;
    local_state.evt_count = 3u;
    local_state.evt_overflow = 1u;
    memset(local_state.rx_buf, 0xAD, 64u);

    VSF_TEST_ASSERT_CTX(ctx, boot_ops.cleanup(&dev, &local_state, VSF_SPEC_CLEANUP_TIMEOUT_MS));
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.inited, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.enabled, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.xfer_active, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.stale_pending, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.irq_mask, 0u);

    mctx.active_case = &followup_case;
    vsf_test_result_t r2 = vsf_test_run_suite_case(&local_eng, &local_suite, 0u, &local_inst, NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, r2, VSF_TEST_RESULT_PASS);
    VSF_TEST_ASSERT_EQ_CTX(ctx, local_state.cb_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, local_state.evt_count, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, local_state.evt_overflow, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, local_state.actual_tx_cnt, 24u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, local_state.actual_rx_cnt, 24u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.inited, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.enabled, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.xfer_active, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, dev.irq_mask, 0u);
}

static vsf_err_t __vsf_arch_spec_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                      const char **skip_reason)
{
    VSF_UNUSED_PARAM(inst_ptr);
    if (state->user_ptr == NULL) {
        memset(&__vsf_arch_spec_env, 0, sizeof(__vsf_arch_spec_env));
        state->user_ptr = &__vsf_arch_spec_env;
    }

    if (step->op != VSF_SPEC_OP_CUSTOM) {
        return VSF_ERR_NONE;
    }

    switch ((vsf_arch_spec_custom_op_t)step->arg0) {
    case VSF_ARCH_SPEC_OP_CAP_PRIGROUP:
        __arch_spec_check_prigroup(skip_reason, step->arg1);
        break;
    case VSF_ARCH_SPEC_OP_SWI_PREEMPT_SWEEP:
        __arch_spec_run_preempt_sweep(state);
        break;
    case VSF_ARCH_SPEC_OP_SWI_NON_PREEMPT:
        __arch_spec_run_non_preempt(state);
        break;
    case VSF_ARCH_SPEC_OP_SWI_NESTING_3LVL:
        __arch_spec_run_nesting_3level(state);
        break;
    case VSF_ARCH_SPEC_OP_BASEPRI_SWEEP:
        __arch_spec_run_basepri_sweep(state);
        break;
    case VSF_ARCH_SPEC_OP_CRIT_PROTECT_INT:
        __arch_spec_run_crit_protect_int(state);
        break;
    case VSF_ARCH_SPEC_OP_EDA_CALLBACK_TIMER:
        __arch_spec_run_eda_callback_timer(state, skip_reason);
        break;
    case VSF_ARCH_SPEC_OP_SYSTIMER_MONOTONIC_FREQ:
        __arch_spec_run_systimer_monotonic_freq(state, skip_reason);
        break;
    case VSF_ARCH_SPEC_OP_BAREMETAL_SYSTIMER_SET:
        __arch_spec_run_baremetal_systimer_set(state, skip_reason);
        break;
    case VSF_ARCH_SPEC_OP_SYSTIMER_WRAP_EXPIRED:
        __arch_spec_run_systimer_wrap_and_expired_deadline(state, skip_reason);
        break;
    case VSF_ARCH_SPEC_OP_BOOT_RESET_PERSIST:
        __arch_spec_run_boot_reset_persist(state);
        break;
    case VSF_ARCH_SPEC_OP_BOOT_RESET_HANDOVER:
        __arch_spec_run_boot_reset_handover(state);
        break;
    case VSF_ARCH_SPEC_OP_BOOT_RESET_MID_XFER:
        __arch_spec_run_boot_reset_mid_xfer(state);
        break;
    default:
        return VSF_ERR_INVALID_PARAMETER;
    }
    return VSF_ERR_NONE;
}

static bool __vsf_arch_spec_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)
{
    VSF_UNUSED_PARAM(inst_ptr);
    VSF_UNUSED_PARAM(timeout_ms);
    if ((state == NULL) || (state->user_ptr == NULL)) {
        return true;
    }
    vsf_arch_spec_env_t *env = (vsf_arch_spec_env_t *)state->user_ptr;

#if __VSF_ARCH_SPEC_HAS_CM_SWI
    if (env->basepri_active != 0u) {
        (void)vsf_set_base_priority(env->saved_basepri);
        env->basepri_active = 0u;
    }
#endif
    if (env->prot_active != 0u) {
        vsf_unprotect_int(env->saved_prot);
        env->prot_active = 0u;
    }
#if __VSF_ARCH_SPEC_HAS_CM_SWI
    __arch_spec_release_swis(env);
#endif
#if __VSF_ARCH_SPEC_HAS_EDA_TIMER
    if (env->timer_armed != 0u) {
        (void)vsf_callback_timer_remove(&env->cb_timer);
        env->timer_armed = 0u;
    }
    for (uint8_t i = 0u; i < __VSF_ARCH_SPEC_WRAP_TIMER_COUNT; i++) {
        if (env->wrap_armed[i] != 0u) {
            (void)vsf_callback_timer_remove(&env->wrap_timers[i].timer);
            env->wrap_armed[i] = 0u;
        }
    }
#endif
    return true;
}

static void __vsf_test_arch_spec_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv)
{
    VSF_UNUSED_PARAM(inst_arg);
    VSF_UNUSED_PARAM(kv);
    VSF_TEST_ASSERT(case_idx < dimof(__vsf_arch_spec_cases));
    vsf_spec_run_case(vsf_spec_runner_from_ctx(runner), runner, &vsf_test_arch_spec_ops, NULL,
                      &__vsf_arch_spec_cases[case_idx]);
}
