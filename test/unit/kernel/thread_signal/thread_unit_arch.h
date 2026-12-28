#ifndef __THREAD_UNIT_ARCH_H__
#define __THREAD_UNIT_ARCH_H__

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __WIN__
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#else
#   include <pthread.h>
#endif

#ifndef __BYTE_ORDER
#   define __BYTE_ORDER                    __LITTLE_ENDIAN
#endif

#define VSF_ARCH_PRI_NUM                   2
#define VSF_ARCH_SWI_NUM                   0
#define VSF_ARCH_LIMIT_NO_SET_STACK
#define VSF_ARCH_STACK_PAGE_SIZE           4096
#define VSF_ARCH_STACK_GUARDIAN_SIZE       0
#define VSF_SYSTIMER_CFG_IMPL_MODE         VSF_SYSTIMER_IMPL_TICK_MODE

typedef uint64_t vsf_systimer_tick_t;
typedef uint32_t vsf_gint_state_t;

enum vsf_arch_prio_t {
    __VSF_ARCH_PRIO_LEAST_MAX = INT16_MAX,
    __VSF_ARCH_PRIO_LEAST_MIN = INT16_MIN,
    VSF_ARCH_PRIO_INVALID     = -1,
    vsf_arch_prio_invalid     = -1,
    VSF_ARCH_PRIO_0           = 0,
    vsf_arch_prio_0           = 0,
    VSF_ARCH_PRIO_1           = 1,
    vsf_arch_prio_1           = 1,
};
typedef enum vsf_arch_prio_t vsf_arch_prio_t;

#ifdef __WIN__
typedef struct vsf_arch_irq_request_t {
    HANDLE handle;
} vsf_arch_irq_request_t;

typedef struct vsf_arch_irq_thread_t {
    HANDLE handle;
    void (*entry)(void *);
} vsf_arch_irq_thread_t;

static inline DWORD WINAPI __vsf_unit_win_thread_trampoline(LPVOID arg)
{
    vsf_arch_irq_thread_t *thr = (vsf_arch_irq_thread_t *)arg;
    thr->entry(thr);
    return 0;
}

static inline void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *req)
{
    req->handle = CreateEventA(NULL, FALSE, FALSE, NULL);
    assert(req->handle != NULL);
}

static inline void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *req)
{
    if (req->handle != NULL) {
        CloseHandle(req->handle);
        req->handle = NULL;
    }
}

static inline void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *req)
{
    BOOL ok = SetEvent(req->handle);
    assert(ok);
}

static inline void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *req)
{
    DWORD rc = WaitForSingleObject(req->handle, INFINITE);
    assert(rc == WAIT_OBJECT_0);
}

static inline void __vsf_arch_irq_init(vsf_arch_irq_thread_t *thr, const char *name,
                                       void (*entry)(void *), int prio)
{
    (void)name;
    (void)prio;
    thr->entry = entry;
    thr->handle = CreateThread(NULL, 0, __vsf_unit_win_thread_trampoline, thr, 0, NULL);
    assert(thr->handle != NULL);
}

static inline _Noreturn void __vsf_arch_irq_exit(vsf_arch_irq_thread_t *thr)
{
    (void)thr;
    ExitThread(0);
}

static inline void __vsf_arch_irq_restart(vsf_arch_irq_thread_t *thr, vsf_arch_irq_request_t *req)
{
    (void)thr;
    (void)req;
    assert(false);
}

static inline void __vsf_unit_thread_join(vsf_arch_irq_thread_t *thr)
{
    if (thr->handle != NULL) {
        WaitForSingleObject(thr->handle, INFINITE);
        CloseHandle(thr->handle);
        thr->handle = NULL;
    }
}
#else
typedef struct vsf_arch_irq_request_t {
    pthread_mutex_t mtx;
    pthread_cond_t cond;
    bool signaled;
} vsf_arch_irq_request_t;

typedef struct vsf_arch_irq_thread_t {
    pthread_t tid;
    bool started;
    void (*entry)(void *);
} vsf_arch_irq_thread_t;

static inline void *__vsf_unit_pthread_trampoline(void *arg)
{
    vsf_arch_irq_thread_t *thr = (vsf_arch_irq_thread_t *)arg;
    thr->entry(thr);
    return NULL;
}

static inline void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *req)
{
    pthread_mutex_init(&req->mtx, NULL);
    pthread_cond_init(&req->cond, NULL);
    req->signaled = false;
}

static inline void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *req)
{
    pthread_cond_destroy(&req->cond);
    pthread_mutex_destroy(&req->mtx);
}

static inline void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *req)
{
    pthread_mutex_lock(&req->mtx);
    req->signaled = true;
    pthread_cond_signal(&req->cond);
    pthread_mutex_unlock(&req->mtx);
}

static inline void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *req)
{
    pthread_mutex_lock(&req->mtx);
    while (!req->signaled) {
        pthread_cond_wait(&req->cond, &req->mtx);
    }
    req->signaled = false;
    pthread_mutex_unlock(&req->mtx);
}

static inline void __vsf_arch_irq_init(vsf_arch_irq_thread_t *thr, const char *name,
                                       void (*entry)(void *), int prio)
{
    (void)name;
    (void)prio;
    thr->entry = entry;
    thr->started = true;
    int rc = pthread_create(&thr->tid, NULL, __vsf_unit_pthread_trampoline, thr);
    assert(rc == 0);
}

static inline _Noreturn void __vsf_arch_irq_exit(vsf_arch_irq_thread_t *thr)
{
    (void)thr;
    pthread_exit(NULL);
}

static inline void __vsf_arch_irq_restart(vsf_arch_irq_thread_t *thr, vsf_arch_irq_request_t *req)
{
    (void)thr;
    (void)req;
    assert(false);
}

static inline void __vsf_unit_thread_join(vsf_arch_irq_thread_t *thr)
{
    if (thr->started) {
        pthread_join(thr->tid, NULL);
        thr->started = false;
    }
}
#endif

#endif
