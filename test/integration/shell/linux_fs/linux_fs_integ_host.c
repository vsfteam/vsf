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

#define __VSF_EDA_CLASS_INHERIT__
#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#include "linux_fs_integ_priv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __WIN__
#   include <windows.h>
#   include <setjmp.h>
void LongJumpUser(jmp_buf env, int val)
{
    longjmp(env, val);
}
#else
#   include <pthread.h>
#   include <unistd.h>
#endif

extern void __vsf_kernel_os_start(void);
extern void __vsf_kernel_os_run_priority(vsf_prio_t priority);

typedef struct host_bridge_t {
#ifdef __WIN__
    CRITICAL_SECTION lock;
    HANDLE thread;
#else
    pthread_mutex_t lock;
    pthread_t thread;
#endif
    bool started;
    bool init_ready;
    bool init_exited;
    bool quit_req;
    bool stopped;
    bool cmd_pending;
    bool cmd_done;
    uint16_t cmd_case_idx;
    linux_fs_integ_result_t cmd_result;
    vsf_teda_t boot_eda;
} host_bridge_t;

static host_bridge_t g_host;

void linux_fs_integ_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "LINUX_FS_INTEG ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

bool vsf_driver_init(void)
{
    return true;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    (void)level;
    (void)format;
    return 0;
}

static void host_lock(void)
{
#ifdef __WIN__
    EnterCriticalSection(&g_host.lock);
#else
    pthread_mutex_lock(&g_host.lock);
#endif
}

static void host_unlock(void)
{
#ifdef __WIN__
    LeaveCriticalSection(&g_host.lock);
#else
    pthread_mutex_unlock(&g_host.lock);
#endif
}

static void host_sleep_ms(uint32_t ms)
{
#ifdef __WIN__
    Sleep(ms);
#else
    usleep((useconds_t)ms * 1000u);
#endif
}

static void boot_eda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        linux_fs_integ_boot_linux();
        vsf_teda_set_timer_ms(2u);
        return;
    }
    if (evt == VSF_EVT_TIMER) {
        bool done = false;
        host_lock();
        if (g_host.init_exited) {
            g_host.stopped = true;
            done = true;
        }
        host_unlock();
        if (!done) {
            vsf_teda_set_timer_ms(2u);
        }
    }
}

static void host_kernel_loop(void)
{
    __vsf_kernel_os_start();
    g_host.boot_eda.fn.evthandler = boot_eda_evthandler;
    vsf_err_t err = vsf_teda_init(&g_host.boot_eda, vsf_prio_0);
    VSF_ASSERT(err == VSF_ERR_NONE);

    for (;;) {
        host_lock();
        bool stopped = g_host.stopped;
        host_unlock();
        if (stopped) {
            break;
        }
        __vsf_kernel_os_run_priority(vsf_prio_0);
        host_lock();
        stopped = g_host.stopped;
        host_unlock();
        if (stopped) {
            break;
        }
        vsf_arch_sleep(0);
    }
}

#ifdef __WIN__
static DWORD WINAPI host_kernel_thread(LPVOID param)
{
    (void)param;
    host_kernel_loop();
    return 0;
}
#else
static void *host_kernel_thread(void *param)
{
    (void)param;
    host_kernel_loop();
    return NULL;
}
#endif

static void ensure_kernel_booted(void)
{
    if (g_host.started) {
        return;
    }
    memset(&g_host, 0, sizeof(g_host));
#ifdef __WIN__
    InitializeCriticalSection(&g_host.lock);
    g_host.thread = CreateThread(NULL, 0, host_kernel_thread, NULL, 0, NULL);
    VSF_ASSERT(g_host.thread != NULL);
#else
    VSF_ASSERT(pthread_mutex_init(&g_host.lock, NULL) == 0);
    VSF_ASSERT(pthread_create(&g_host.thread, NULL, host_kernel_thread, NULL) == 0);
#endif
    g_host.started = true;

    for (uint32_t i = 0u; i < 500u; i++) {
        host_lock();
        bool ready = g_host.init_ready;
        host_unlock();
        if (ready) {
            return;
        }
        host_sleep_ms(10u);
    }
    fprintf(stderr, "LINUX_FS_INTEG timeout waiting for /bin/init boot\n");
    abort();
}

void linux_fs_integ_notify_init_ready(void)
{
    host_lock();
    g_host.init_ready = true;
    host_unlock();
}

void linux_fs_integ_notify_init_exited(void)
{
    host_lock();
    g_host.init_exited = true;
    host_unlock();
}

int linux_fs_integ_poll_cmd(uint16_t *case_idx_out)
{
    int action = 0;
    host_lock();
    if (g_host.quit_req) {
        action = -1;
    } else if (g_host.cmd_pending) {
        *case_idx_out = g_host.cmd_case_idx;
        g_host.cmd_pending = false;
        action = 1;
    }
    host_unlock();
    return action;
}

void linux_fs_integ_complete_cmd(const linux_fs_integ_result_t *res)
{
    host_lock();
    g_host.cmd_result = *res;
    g_host.cmd_done = true;
    host_unlock();
}

void linux_fs_integ_shutdown(void)
{
    if (!g_host.started) {
        return;
    }
    host_lock();
    g_host.quit_req = true;
    host_unlock();

#ifdef __WIN__
    WaitForSingleObject(g_host.thread, 5000u);
    CloseHandle(g_host.thread);
    DeleteCriticalSection(&g_host.lock);
#else
    pthread_join(g_host.thread, NULL);
    pthread_mutex_destroy(&g_host.lock);
#endif
    g_host.started = false;
}

static void linux_fs_integ_run_case(vsf_test_ctx_t *ctx, uint16_t case_idx,
                                    const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    ensure_kernel_booted();

    host_lock();
    g_host.cmd_case_idx = case_idx;
    g_host.cmd_done = false;
    g_host.cmd_pending = true;
    host_unlock();

    bool completed = false;
    linux_fs_integ_result_t res;
    memset(&res, 0, sizeof(res));

    for (uint32_t i = 0u; i < 1000u; i++) {
        host_lock();
        if (g_host.cmd_done) {
            res = g_host.cmd_result;
            completed = true;
        }
        host_unlock();
        if (completed) {
            break;
        }
        host_sleep_ms(10u);
    }

    VSF_TEST_ASSERT_CTX(ctx, completed);
    if (!res.passed) {
        fprintf(stderr, "LINUX_FS_INTEG case %u failed at line %d: %s\n",
                (unsigned)case_idx, res.fail_line, res.fail_msg);
        fflush(stderr);
    }
    VSF_TEST_ASSERT_CTX(ctx, res.passed);
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}

const vsf_test_suite_t vsf_test_shell_linux_fs_integ = {
    .name          = "shell.linux.fs.integ",
    .tags          = "integration,shell,linux,fs",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = LINUX_FS_INTEG_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = linux_fs_integ_run_case,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_fs_integ);
