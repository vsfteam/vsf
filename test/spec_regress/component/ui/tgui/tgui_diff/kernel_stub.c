#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdbool.h>
#include <stdint.h>

static uint64_t diff_tick_value = 0;

void diff_tick_set(uint64_t tick)
{
    diff_tick_value = tick;
}

uint64_t diff_tick_get(void)
{
    return diff_tick_value;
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
    return (vsf_systimer_tick_t)diff_tick_value;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return (int64_t)(diff_tick_value - due) >= 0;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

#include <stdlib.h>

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    return (__vsf_eda_frame_t *)calloc(1, sizeof(__vsf_eda_frame_t) + local_size);
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    free(frame);
}
