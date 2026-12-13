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

#include "./timer_to_systimer.h"
#include "hal/vsf_hal.h"

#if (VSF_SYSTIMER_CFG_IMPL_MODE == VSF_SYSTIMER_IMPL_WITH_COMP_TIMER) && \
    (VSF_SYSTIMER_CFG_USE_HAL_TIMER == ENABLED) && \
    (VSF_HAL_USE_TIMER == ENABLED)

#include "hal/arch/__vsf_arch_interface.h"

#ifndef VSF_SYSTIMER_CFG_HAL_TIMER
#   error "VSF_SYSTIMER_CFG_HAL_TIMER must be defined when VSF_SYSTIMER_CFG_USE_HAL_TIMER == ENABLED"
#endif

/*============================ MACROS ========================================*/

#define __VSF_TIMER_SYSTIMER_TYPE               VSF_MCONNECT(VSF_SYSTIMER_CFG_HAL_TIMER_PREFIX, _timer_t)
#define __VSF_TIMER_SYSTIMER_DEV                ((__VSF_TIMER_SYSTIMER_TYPE *)(VSF_SYSTIMER_CFG_HAL_TIMER))
#define __VSF_TIMER_SYSTIMER_FN(__NAME)         VSF_MCONNECT(VSF_SYSTIMER_CFG_HAL_TIMER_PREFIX, _timer_, __NAME)

/* Standard vsf_timer_init() takes uint32_t period; period = 0xFFFFFFFF wraps
 * modulo 0xFFFFFFFFULL without needing any driver-specific ctrl command.
 */
#define __VSF_COMP_TIMER_WRAP_MOD               (0xFFFFFFFFULL)
#define __VSF_COMP_TIMER_HALF_RANGE             (0x7FFFFFFFULL)

/*============================ TYPES =========================================*/

typedef struct __vsf_hal_timer_systimer_t {
    uint64_t            ovf_hi;
    vsf_systimer_tick_t armed_due;
    vsf_arch_prio_t     prio;
    bool                armed;
} __vsf_hal_timer_systimer_t;

/*============================ LOCAL VARIABLES ===============================*/

static __vsf_hal_timer_systimer_t __vsf_hal_systimer = {
    .ovf_hi     = 0ULL,
    .armed_due  = 0u,
    .prio       = VSF_SYSTIMER_CFG_HAL_TIMER_PRIO,
    .armed      = false,
};

/*============================ IMPLEMENTATION ================================*/

static inline vsf_systimer_tick_t __vsf_hal_systimer_read_unlocked(void)
{
    uint32_t cnt = __VSF_TIMER_SYSTIMER_FN(get_counter)(__VSF_TIMER_SYSTIMER_DEV);
    /* Standard vsf_timer_irq_clear() atomically detects & clears OVFIF under
     * PRIMASK so we commit the wrap immediately (ISR will not double-count).
     */
    if ((__VSF_TIMER_SYSTIMER_FN(irq_clear)(__VSF_TIMER_SYSTIMER_DEV, VSF_TIMER_IRQ_MASK_OVERFLOW)
         & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
        cnt = __VSF_TIMER_SYSTIMER_FN(get_counter)(__VSF_TIMER_SYSTIMER_DEV);
        __vsf_hal_systimer.ovf_hi += __VSF_COMP_TIMER_WRAP_MOD;
    }
    return (vsf_systimer_tick_t)(__vsf_hal_systimer.ovf_hi + (uint64_t)cnt);
}

static bool __vsf_hal_systimer_program_cc_unlocked(vsf_systimer_tick_t now,
                                                   vsf_systimer_tick_t due)
{
    vsf_systimer_tick_t target = due;
    if (due > (now + __VSF_COMP_TIMER_HALF_RANGE)) {
        target = now + __VSF_COMP_TIMER_HALF_RANGE;
    }

    /* Reduce target modulo WRAP_MOD with zero 64-bit division:
     * target is guaranteed within [ovf_hi, ovf_hi + WRAP_MOD + HALF_RANGE].
     */
    uint64_t rel = (uint64_t)target - __vsf_hal_systimer.ovf_hi;
    if (rel >= __VSF_COMP_TIMER_WRAP_MOD) {
        rel -= __VSF_COMP_TIMER_WRAP_MOD;
    }
    vsf_timer_channel_cfg_t ch_cfg = {
        .mode  = VSF_TIMER_CHANNEL_MODE_OUTPUT_COMPARE,
        .pulse = (uint32_t)rel,
    };
    (void)__VSF_TIMER_SYSTIMER_FN(channel_config)(__VSF_TIMER_SYSTIMER_DEV, 0u, &ch_cfg);
    __VSF_TIMER_SYSTIMER_FN(irq_enable)(__VSF_TIMER_SYSTIMER_DEV,
                                        VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE);

    /* Compare-in-the-past guard (proven in comp_timer_systimer.qnt):
     * If free-running CNT already reached or passed `target` during programming,
     * return false so the caller handles immediate expiration instead of waiting
     * a full 32-bit wrap.
     */
    vsf_systimer_tick_t after = __vsf_hal_systimer_read_unlocked();
    if (after >= target) {
        __VSF_TIMER_SYSTIMER_FN(irq_disable)(__VSF_TIMER_SYSTIMER_DEV,
                                             VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE);
        return false;
    }
    return true;
}

static void __vsf_hal_systimer_isr_handler(void *target_ptr,
                                           vsf_timer_t *timer_ptr,
                                           vsf_timer_irq_mask_t irq_mask)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(timer_ptr);
    bool fire_match = false;

    vsf_gint_state_t orig = vsf_disable_interrupt();
        if ((irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
            __vsf_hal_systimer.ovf_hi += __VSF_COMP_TIMER_WRAP_MOD;
        }
        if ((irq_mask & VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE) != 0) {
            if (__vsf_hal_systimer.armed) {
                vsf_systimer_tick_t now = __vsf_hal_systimer_read_unlocked();
                if ((now >= __vsf_hal_systimer.armed_due)
                    || !__vsf_hal_systimer_program_cc_unlocked(now, __vsf_hal_systimer.armed_due)) {
                    __vsf_hal_systimer.armed = false;
                    __VSF_TIMER_SYSTIMER_FN(irq_disable)(__VSF_TIMER_SYSTIMER_DEV,
                                                         VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE);
                    fire_match = true;
                }
            } else {
                __VSF_TIMER_SYSTIMER_FN(irq_disable)(__VSF_TIMER_SYSTIMER_DEV,
                                                     VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE);
            }
        }
    vsf_set_interrupt(orig);

    if (fire_match) {
        vsf_systimer_match_evthandler();
    }
}

vsf_err_t vsf_systimer_low_level_init(void)
{
    uint32_t freq = vsf_arch_req___systimer_freq___from_usr();
    vsf_timer_cfg_t cfg = {
        .period = (uint32_t)__VSF_COMP_TIMER_WRAP_MOD,
        .freq   = freq,
        .isr    = {
            .handler_fn = __vsf_hal_systimer_isr_handler,
            .target_ptr = NULL,
            .prio       = __vsf_hal_systimer.prio,
        },
    };

    vsf_gint_state_t orig = vsf_disable_interrupt();
        __vsf_hal_systimer.ovf_hi = 0ULL;
        __vsf_hal_systimer.armed = false;
        __vsf_hal_systimer.armed_due = 0u;
    vsf_set_interrupt(orig);

    vsf_err_t err = __VSF_TIMER_SYSTIMER_FN(init)(__VSF_TIMER_SYSTIMER_DEV, &cfg);
    if (err != VSF_ERR_NONE) {
        return err;
    }

    __VSF_TIMER_SYSTIMER_FN(irq_enable)(__VSF_TIMER_SYSTIMER_DEV, VSF_TIMER_IRQ_MASK_OVERFLOW);
    return VSF_ERR_NONE;
}

void vsf_systimer_low_level_enable(void)
{
    (void)__VSF_TIMER_SYSTIMER_FN(enable)(__VSF_TIMER_SYSTIMER_DEV);
}

vsf_systimer_tick_t vsf_systimer_low_level_get_current(void)
{
    vsf_gint_state_t orig = vsf_disable_interrupt();
        vsf_systimer_tick_t now = __vsf_hal_systimer_read_unlocked();
    vsf_set_interrupt(orig);
    return now;
}

void vsf_systimer_low_level_set_match(vsf_systimer_tick_t match)
{
    (void)vsf_systimer_set(match);
}

bool vsf_systimer_set(vsf_systimer_tick_t due)
{
    bool armed_ok;
    vsf_gint_state_t orig = vsf_disable_interrupt();
        vsf_systimer_tick_t now = __vsf_hal_systimer_read_unlocked();
        if (due <= now) {
            __vsf_hal_systimer.armed = false;
            __VSF_TIMER_SYSTIMER_FN(irq_disable)(__VSF_TIMER_SYSTIMER_DEV,
                                                 VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE);
            armed_ok = false;
        } else {
            __vsf_hal_systimer.armed_due = due;
            __vsf_hal_systimer.armed = true;
            armed_ok = __vsf_hal_systimer_program_cc_unlocked(now, due);
            if (!armed_ok) {
                __vsf_hal_systimer.armed = false;
            }
        }
    vsf_set_interrupt(orig);
    return armed_ok;
}

void vsf_systimer_prio_set(vsf_arch_prio_t priority)
{
    __vsf_hal_systimer.prio = priority;
}

void vsf_systimer_set_idle(void)
{
    vsf_gint_state_t orig = vsf_disable_interrupt();
        __vsf_hal_systimer.armed = false;
        __VSF_TIMER_SYSTIMER_FN(irq_disable)(__VSF_TIMER_SYSTIMER_DEV,
                                             VSF_TIMER_IRQ_MASK_CHANNEL_0_OUTPUT_COMPARE);
    vsf_set_interrupt(orig);
}

#endif
