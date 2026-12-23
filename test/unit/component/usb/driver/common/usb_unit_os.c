#include "usb_unit_os.h"

#include <stdlib.h>

#ifdef _WIN32
#include <Windows.h>

struct usb_unit_mutex_t {
    CRITICAL_SECTION cs;
};

struct usb_unit_event_t {
    HANDLE handle;
};

struct usb_unit_thread_t {
    HANDLE handle;
    void (*fn)(void *);
    void *arg;
};

static DWORD WINAPI __usb_unit_thread_entry(LPVOID param)
{
    usb_unit_thread_t *th = (usb_unit_thread_t *)param;
    th->fn(th->arg);
    return 0;
}

usb_unit_mutex_t *usb_unit_mutex_create(void)
{
    usb_unit_mutex_t *mtx = (usb_unit_mutex_t *)calloc(1, sizeof(*mtx));
    if (mtx != NULL) {
        InitializeCriticalSection(&mtx->cs);
    }
    return mtx;
}

void usb_unit_mutex_destroy(usb_unit_mutex_t *mtx)
{
    if (mtx != NULL) {
        DeleteCriticalSection(&mtx->cs);
        free(mtx);
    }
}

void usb_unit_mutex_lock(usb_unit_mutex_t *mtx)
{
    EnterCriticalSection(&mtx->cs);
}

void usb_unit_mutex_unlock(usb_unit_mutex_t *mtx)
{
    LeaveCriticalSection(&mtx->cs);
}

usb_unit_event_t *usb_unit_event_create(bool manual_reset, bool initial_state)
{
    usb_unit_event_t *evt = (usb_unit_event_t *)calloc(1, sizeof(*evt));
    if (evt != NULL) {
        evt->handle = CreateEventA(NULL, manual_reset ? TRUE : FALSE, initial_state ? TRUE : FALSE, NULL);
        if (NULL == evt->handle) {
            free(evt);
            return NULL;
        }
    }
    return evt;
}

void usb_unit_event_destroy(usb_unit_event_t *evt)
{
    if (evt != NULL) {
        if (evt->handle != NULL) {
            CloseHandle(evt->handle);
        }
        free(evt);
    }
}

void usb_unit_event_set(usb_unit_event_t *evt)
{
    if (evt != NULL) {
        SetEvent(evt->handle);
    }
}

void usb_unit_event_reset(usb_unit_event_t *evt)
{
    if (evt != NULL) {
        ResetEvent(evt->handle);
    }
}

bool usb_unit_event_wait(usb_unit_event_t *evt, uint32_t timeout_ms)
{
    if (NULL == evt) {
        return false;
    }
    DWORD w = (timeout_ms == 0xFFFFFFFFu) ? INFINITE : (DWORD)timeout_ms;
    return WaitForSingleObject(evt->handle, w) == WAIT_OBJECT_0;
}

usb_unit_thread_t *usb_unit_thread_create(void (*fn)(void *), void *arg)
{
    usb_unit_thread_t *th = (usb_unit_thread_t *)calloc(1, sizeof(*th));
    if (NULL == th) {
        return NULL;
    }
    th->fn = fn;
    th->arg = arg;
    th->handle = CreateThread(NULL, 0, __usb_unit_thread_entry, th, 0, NULL);
    if (NULL == th->handle) {
        free(th);
        return NULL;
    }
    return th;
}

void usb_unit_thread_join_and_destroy(usb_unit_thread_t *th)
{
    if (th != NULL) {
        WaitForSingleObject(th->handle, INFINITE);
        CloseHandle(th->handle);
        free(th);
    }
}

void usb_unit_sleep_ms(uint32_t ms)
{
    Sleep(ms);
}

#else
#ifndef _POSIX_C_SOURCE
#   define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>

struct usb_unit_mutex_t {
    pthread_mutex_t mtx;
};

struct usb_unit_event_t {
    pthread_mutex_t mtx;
    pthread_cond_t cond;
    bool manual_reset;
    bool signaled;
};

struct usb_unit_thread_t {
    pthread_t tid;
    void (*fn)(void *);
    void *arg;
};

static void *__usb_unit_thread_entry(void *param)
{
    usb_unit_thread_t *th = (usb_unit_thread_t *)param;
    th->fn(th->arg);
    return NULL;
}

usb_unit_mutex_t *usb_unit_mutex_create(void)
{
    usb_unit_mutex_t *mtx = (usb_unit_mutex_t *)calloc(1, sizeof(*mtx));
    if (mtx != NULL) {
        pthread_mutex_init(&mtx->mtx, NULL);
    }
    return mtx;
}

void usb_unit_mutex_destroy(usb_unit_mutex_t *mtx)
{
    if (mtx != NULL) {
        pthread_mutex_destroy(&mtx->mtx);
        free(mtx);
    }
}

void usb_unit_mutex_lock(usb_unit_mutex_t *mtx)
{
    pthread_mutex_lock(&mtx->mtx);
}

void usb_unit_mutex_unlock(usb_unit_mutex_t *mtx)
{
    pthread_mutex_unlock(&mtx->mtx);
}

usb_unit_event_t *usb_unit_event_create(bool manual_reset, bool initial_state)
{
    usb_unit_event_t *evt = (usb_unit_event_t *)calloc(1, sizeof(*evt));
    if (evt != NULL) {
        pthread_mutex_init(&evt->mtx, NULL);
        pthread_cond_init(&evt->cond, NULL);
        evt->manual_reset = manual_reset;
        evt->signaled = initial_state;
    }
    return evt;
}

void usb_unit_event_destroy(usb_unit_event_t *evt)
{
    if (evt != NULL) {
        pthread_cond_destroy(&evt->cond);
        pthread_mutex_destroy(&evt->mtx);
        free(evt);
    }
}

void usb_unit_event_set(usb_unit_event_t *evt)
{
    if (NULL == evt) {
        return;
    }
    pthread_mutex_lock(&evt->mtx);
    evt->signaled = true;
    if (evt->manual_reset) {
        pthread_cond_broadcast(&evt->cond);
    } else {
        pthread_cond_signal(&evt->cond);
    }
    pthread_mutex_unlock(&evt->mtx);
}

void usb_unit_event_reset(usb_unit_event_t *evt)
{
    if (NULL == evt) {
        return;
    }
    pthread_mutex_lock(&evt->mtx);
    evt->signaled = false;
    pthread_mutex_unlock(&evt->mtx);
}

bool usb_unit_event_wait(usb_unit_event_t *evt, uint32_t timeout_ms)
{
    if (NULL == evt) {
        return false;
    }
    pthread_mutex_lock(&evt->mtx);
    if (timeout_ms == 0xFFFFFFFFu) {
        while (!evt->signaled) {
            pthread_cond_wait(&evt->cond, &evt->mtx);
        }
        if (!evt->manual_reset) {
            evt->signaled = false;
        }
        pthread_mutex_unlock(&evt->mtx);
        return true;
    }

    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += timeout_ms / 1000u;
    ts.tv_nsec += (long)(timeout_ms % 1000u) * 1000000L;
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000L;
    }
    while (!evt->signaled) {
        int rc = pthread_cond_timedwait(&evt->cond, &evt->mtx, &ts);
        if (rc == ETIMEDOUT) {
            break;
        }
    }
    bool ok = evt->signaled;
    if (ok && !evt->manual_reset) {
        evt->signaled = false;
    }
    pthread_mutex_unlock(&evt->mtx);
    return ok;
}

usb_unit_thread_t *usb_unit_thread_create(void (*fn)(void *), void *arg)
{
    usb_unit_thread_t *th = (usb_unit_thread_t *)calloc(1, sizeof(*th));
    if (NULL == th) {
        return NULL;
    }
    th->fn = fn;
    th->arg = arg;
    if (pthread_create(&th->tid, NULL, __usb_unit_thread_entry, th) != 0) {
        free(th);
        return NULL;
    }
    return th;
}

void usb_unit_thread_join_and_destroy(usb_unit_thread_t *th)
{
    if (th != NULL) {
        pthread_join(th->tid, NULL);
        free(th);
    }
}

void usb_unit_sleep_ms(uint32_t ms)
{
    usleep((useconds_t)ms * 1000u);
}
#endif
