#include "hal/arch/vsf_arch.h"
#include <stdio.h>
#include <stdlib.h>

#if defined(_WIN32)
#include <windows.h>
static CRITICAL_SECTION s_irq_lock;
static INIT_ONCE s_irq_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK init_lock_cb(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    (void)once; (void)param; (void)ctx;
    InitializeCriticalSection(&s_irq_lock);
    return TRUE;
}
static void ensure_lock(void) { InitOnceExecuteOnce(&s_irq_once, init_lock_cb, NULL, NULL); }
static _Thread_local int s_lock_depth = 0;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    ensure_lock();
    vsf_gint_state_t prev = (s_lock_depth == 0) ? 1 : 0;
    EnterCriticalSection(&s_irq_lock);
    s_lock_depth++;
    return prev;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    ensure_lock();
    vsf_gint_state_t prev = (s_lock_depth == 0) ? 1 : 0;
    if (level && s_lock_depth > 0) {
        s_lock_depth--;
        LeaveCriticalSection(&s_irq_lock);
    } else if (!level) {
        EnterCriticalSection(&s_irq_lock);
        s_lock_depth++;
    }
    return prev;
}
#else
#include <pthread.h>
static pthread_mutex_t s_irq_lock;
static pthread_once_t s_irq_once = PTHREAD_ONCE_INIT;
static void init_lock_cb(void)
{
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&s_irq_lock, &attr);
    pthread_mutexattr_destroy(&attr);
}
static void ensure_lock(void) { pthread_once(&s_irq_once, init_lock_cb); }
static _Thread_local int s_lock_depth = 0;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    ensure_lock();
    vsf_gint_state_t prev = (s_lock_depth == 0) ? 1 : 0;
    pthread_mutex_lock(&s_irq_lock);
    s_lock_depth++;
    return prev;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    ensure_lock();
    vsf_gint_state_t prev = (s_lock_depth == 0) ? 1 : 0;
    if (level && s_lock_depth > 0) {
        s_lock_depth--;
        pthread_mutex_unlock(&s_irq_lock);
    } else if (!level) {
        pthread_mutex_lock(&s_irq_lock);
        s_lock_depth++;
    }
    return prev;
}
#endif

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    fflush(stderr);
    exit(99);
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) == 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8); i++) {
        if ((a & ((uintalu_t)1 << i)) != 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}
