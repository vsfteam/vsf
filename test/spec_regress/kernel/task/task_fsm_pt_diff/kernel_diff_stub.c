#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DIFF_FRAME_POOL_MAX     16
#define DIFF_FRAME_SLOT_BYTES   128

static uint8_t diff_frame_mem[DIFF_FRAME_POOL_MAX][DIFF_FRAME_SLOT_BYTES]
    __attribute__((aligned(16)));
static bool diff_frame_used[DIFF_FRAME_POOL_MAX];
static int diff_frame_cap = DIFF_FRAME_POOL_MAX;
static int diff_frame_in_use = 0;
static int diff_frame_alloc_ok = 0;
static int diff_frame_alloc_fail = 0;
static int diff_frame_free_cnt = 0;
static void *diff_last_freed_frame = NULL;

static bool diff_allow_oor_assert = false;
static int diff_oor_assert_hits = 0;
static int diff_oor_auto_release_after = 0;
static int diff_oor_auto_release_cap = 0;

void diff_assert_hook(int expr, const char *file, int line)
{
    if (expr) {
        return;
    }
    if (diff_allow_oor_assert) {
        diff_oor_assert_hits++;
        return;
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT failure at %s:%d\n", file, line);
    abort();
}

void diff_set_allow_oor_assert(bool allow)
{
    diff_allow_oor_assert = allow;
}

int diff_get_oor_assert_hits(void)
{
    return diff_oor_assert_hits;
}

void diff_frame_pool_set_auto_release(int after_fails, int new_cap)
{
    diff_oor_auto_release_after = after_fails;
    diff_oor_auto_release_cap = new_cap;
}

void diff_frame_pool_reset(int cap)
{
    if (cap < 0) {
        cap = 0;
    }
    if (cap > DIFF_FRAME_POOL_MAX) {
        cap = DIFF_FRAME_POOL_MAX;
    }
    memset(diff_frame_mem, 0, sizeof(diff_frame_mem));
    memset(diff_frame_used, 0, sizeof(diff_frame_used));
    diff_frame_cap = cap;
    diff_frame_in_use = 0;
    diff_frame_alloc_ok = 0;
    diff_frame_alloc_fail = 0;
    diff_frame_free_cnt = 0;
    diff_last_freed_frame = NULL;
    diff_oor_auto_release_after = 0;
    diff_oor_auto_release_cap = 0;
}

void diff_frame_pool_set_cap(int cap)
{
    if (cap < 0) {
        cap = 0;
    }
    if (cap > DIFF_FRAME_POOL_MAX) {
        cap = DIFF_FRAME_POOL_MAX;
    }
    diff_frame_cap = cap;
}

int diff_frame_pool_in_use(void)
{
    return diff_frame_in_use;
}

int diff_frame_pool_alloc_fail_cnt(void)
{
    return diff_frame_alloc_fail;
}

void *diff_frame_pool_last_freed(void)
{
    return diff_last_freed_frame;
}

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    local_size = (local_size + sizeof(uintalu_t) - 1) & ~(sizeof(uintalu_t) - 1);
    size_t need = sizeof(__vsf_eda_frame_t) + local_size + sizeof(uintalu_t);
    if (need > DIFF_FRAME_SLOT_BYTES) {
        diff_frame_alloc_fail++;
        return NULL;
    }
    if (diff_frame_in_use >= diff_frame_cap) {
        diff_frame_alloc_fail++;
        if ((diff_oor_auto_release_after > 0) &&
            (diff_frame_alloc_fail >= diff_oor_auto_release_after)) {
            diff_frame_cap = diff_oor_auto_release_cap;
            diff_oor_auto_release_after = 0;
        }
        return NULL;
    }
    for (int i = 0; i < DIFF_FRAME_POOL_MAX; i++) {
        if (!diff_frame_used[i]) {
            diff_frame_used[i] = true;
            diff_frame_in_use++;
            diff_frame_alloc_ok++;
            __vsf_eda_frame_t *frame = (__vsf_eda_frame_t *)diff_frame_mem[i];
            memset(frame, 0, need);
            *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size) = 0xDEADBEEF;
            frame->state.local_size = (uint16_t)local_size;
            return frame;
        }
    }
    diff_frame_alloc_fail++;
    return NULL;
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    if (frame == NULL) {
        fprintf(stderr, "FATAL: vsf_eda_free_frame(NULL)\n");
        abort();
    }
    for (int i = 0; i < DIFF_FRAME_POOL_MAX; i++) {
        if ((void *)frame == (void *)diff_frame_mem[i]) {
            if (!diff_frame_used[i]) {
                fprintf(stderr, "FATAL: double free of frame slot %d\n", i);
                abort();
            }
            size_t local_size = frame->state.local_size;
            uintalu_t canary = *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size);
            if (canary != (uintalu_t)0xDEADBEEF) {
                fprintf(stderr, "FATAL: frame canary corrupted slot %d (got 0x%lx)\n",
                        i, (unsigned long)canary);
                abort();
            }
            diff_frame_used[i] = false;
            diff_frame_in_use--;
            diff_frame_free_cnt++;
            diff_last_freed_frame = (void *)frame;
            return;
        }
    }
    fprintf(stderr, "FATAL: free of unknown frame pointer %p\n", (void *)frame);
    abort();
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
    return 0;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    (void)due;
    return false;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}
