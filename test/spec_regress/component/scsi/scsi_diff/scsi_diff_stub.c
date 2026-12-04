#define __VSF_EDA_CLASS_INHERIT__
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCSI_DIFF_FRAME_POOL_MAX    32
#define SCSI_DIFF_FRAME_SLOT_BYTES  256

static uint8_t diff_frame_mem[SCSI_DIFF_FRAME_POOL_MAX][SCSI_DIFF_FRAME_SLOT_BYTES]
    __attribute__((aligned(16)));
static bool diff_frame_used[SCSI_DIFF_FRAME_POOL_MAX];
static size_t diff_frame_local_size[SCSI_DIFF_FRAME_POOL_MAX];
static int diff_frame_in_use = 0;

static bool diff_catch_assert = false;
static jmp_buf diff_assert_jmp;
static const char *diff_assert_file = NULL;
static int diff_assert_line = 0;

static int diff_heap_live = 0;

void scsi_diff_assert_arm(bool enable)
{
    diff_catch_assert = enable;
    diff_assert_file = NULL;
    diff_assert_line = 0;
}

jmp_buf *scsi_diff_assert_jmpbuf(void)
{
    return &diff_assert_jmp;
}

const char *scsi_diff_assert_last_file(void)
{
    return diff_assert_file;
}

int scsi_diff_assert_last_line(void)
{
    return diff_assert_line;
}

void scsi_diff_assert_hook(int expr, const char *file, int line)
{
    if (expr) {
        return;
    }
    diff_assert_file = file;
    diff_assert_line = line;
    if (diff_catch_assert) {
        diff_catch_assert = false;
        longjmp(diff_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT failure at %s:%d\n", file, line);
    abort();
}

void scsi_diff_frame_pool_reset(void)
{
    memset(diff_frame_mem, 0, sizeof(diff_frame_mem));
    memset(diff_frame_used, 0, sizeof(diff_frame_used));
    diff_frame_in_use = 0;
}

int scsi_diff_frame_pool_in_use(void)
{
    return diff_frame_in_use;
}

int scsi_diff_heap_live(void)
{
    return diff_heap_live;
}

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    void *p = malloc(size ? size : 1);
    if (p != NULL) {
        diff_heap_live++;
    }
    return p;
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        diff_heap_live--;
        free(buffer);
    }
}

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    local_size = (local_size + sizeof(uintalu_t) - 1) & ~(sizeof(uintalu_t) - 1);
    size_t need = sizeof(__vsf_eda_frame_t) + local_size + sizeof(uintalu_t);
    if (need > SCSI_DIFF_FRAME_SLOT_BYTES) {
        return NULL;
    }
    for (int i = 0; i < SCSI_DIFF_FRAME_POOL_MAX; i++) {
        if (!diff_frame_used[i]) {
            diff_frame_used[i] = true;
            diff_frame_in_use++;
            __vsf_eda_frame_t *frame = (__vsf_eda_frame_t *)diff_frame_mem[i];
            memset(frame, 0, need);
            *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size) = 0xDEADBEEF;
            diff_frame_local_size[i] = local_size;
            return frame;
        }
    }
    return NULL;
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    if (frame == NULL) {
        abort();
    }
    for (int i = 0; i < SCSI_DIFF_FRAME_POOL_MAX; i++) {
        if ((void *)frame == (void *)diff_frame_mem[i]) {
            if (!diff_frame_used[i]) {
                abort();
            }
            size_t local_size = diff_frame_local_size[i];
            uintalu_t canary = *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size);
            if (canary != (uintalu_t)0xDEADBEEF) {
                abort();
            }
            diff_frame_used[i] = false;
            diff_frame_in_use--;
            return;
        }
    }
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

bool vsf_systimer_set(vsf_systimer_tick_t due)
{
    (void)due;
    return true;
}

void vsf_systimer_set_idle(void)
{
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    (void)due;
    return false;
}

uint_fast16_t get_unaligned_be16(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast16_t)b[0] << 8) | (uint_fast16_t)b[1];
}

uint_fast32_t get_unaligned_be32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast32_t)b[0] << 24) | ((uint_fast32_t)b[1] << 16) |
           ((uint_fast32_t)b[2] << 8) | (uint_fast32_t)b[3];
}

uint_fast64_t get_unaligned_be64(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast64_t)get_unaligned_be32(b) << 32) | (uint_fast64_t)get_unaligned_be32(b + 4);
}

void put_unaligned_be16(uint_fast16_t val, void *p)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(val >> 8);
    b[1] = (uint8_t)(val);
}

void put_unaligned_be32(uint_fast32_t val, void *p)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(val >> 24);
    b[1] = (uint8_t)(val >> 16);
    b[2] = (uint8_t)(val >> 8);
    b[3] = (uint8_t)(val);
}

void put_unaligned_be64(uint_fast64_t val, void *p)
{
    uint8_t *b = (uint8_t *)p;
    put_unaligned_be32((uint_fast32_t)(val >> 32), b);
    put_unaligned_be32((uint_fast32_t)(val), b + 4);
}
