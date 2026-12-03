/* kernel-regression host stubs: arch/systimer/os-glue replaced by a
 * deterministic single-threaded model, driven from the regression main */
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdbool.h>
#include <stdint.h>

static uint64_t reg_tick_value = 0;

void reg_tick_set(uint64_t tick)
{
    reg_tick_value = tick;
}

uint64_t reg_tick_get(void)
{
    return reg_tick_value;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return 0;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig)
{
    (void)orig;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (vsf_systimer_tick_t)reg_tick_value;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return (int64_t)(reg_tick_value - due) >= 0;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}
