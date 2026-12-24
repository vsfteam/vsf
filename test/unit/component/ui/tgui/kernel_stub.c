#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

static uint64_t tgui_unit_tick_value = 0;

#define TGUI_UNIT_MAX_FRAMES 8

static void *tgui_unit_frames[TGUI_UNIT_MAX_FRAMES];

void tgui_unit_tick_set(uint64_t tick)
{
    tgui_unit_tick_value = tick;
}

uint64_t tgui_unit_tick_get(void)
{
    return tgui_unit_tick_value;
}

void tgui_unit_frames_reset(void)
{
    for (size_t i = 0; i < TGUI_UNIT_MAX_FRAMES; i++) {
        if (tgui_unit_frames[i] != NULL) {
            free(tgui_unit_frames[i]);
            tgui_unit_frames[i] = NULL;
        }
    }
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
    return (vsf_systimer_tick_t)tgui_unit_tick_value;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return (int64_t)(tgui_unit_tick_value - due) >= 0;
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

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    __vsf_eda_frame_t *frame = (__vsf_eda_frame_t *)calloc(1, sizeof(__vsf_eda_frame_t) + local_size);
    if (frame != NULL) {
        for (size_t i = 0; i < TGUI_UNIT_MAX_FRAMES; i++) {
            if (tgui_unit_frames[i] == NULL) {
                tgui_unit_frames[i] = frame;
                return frame;
            }
        }
    }
    return frame;
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    if (frame == NULL) {
        return;
    }
    for (size_t i = 0; i < TGUI_UNIT_MAX_FRAMES; i++) {
        if (tgui_unit_frames[i] == frame) {
            tgui_unit_frames[i] = NULL;
            break;
        }
    }
    free(frame);
}
