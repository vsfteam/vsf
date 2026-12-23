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

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#include "linux_socket_integ_ipc.h"

#ifdef __WIN__
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#else
#   include <pthread.h>
#   include <unistd.h>
#endif

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ LOCAL VARIABLES ===============================*/

typedef struct linux_socket_integ_host_t {
    bool booted;
    bool ready;
    bool init_exited;
    bool stop_requested;
    bool has_req;
    bool has_done;
    uint32_t req_case;
    linux_socket_integ_result_t result;
#ifdef __WIN__
    CRITICAL_SECTION lock;
    HANDLE ready_ev;
    HANDLE done_ev;
    HANDLE kernel_thread;
#else
    pthread_mutex_t lock;
    pthread_cond_t cv;
    pthread_t kernel_thread;
#endif
} linux_socket_integ_host_t;

static linux_socket_integ_host_t s_host;

/*============================ PROTOTYPES ====================================*/

extern void __vsf_kernel_os_start(void);
extern void __vsf_kernel_os_run_priority(vsf_prio_t priority);
static void __vsf_test_linux_socket_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);
static bool __linux_socket_integ_setup(vsf_test_ctx_t *ctx, const void *inst);
static void __linux_socket_integ_teardown(vsf_test_ctx_t *ctx, const void *inst);

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_socket_integ = {
    .name          = "shell.linux.socket.integ",
    .tags          = "integration,shell,linux,socket",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = LINUX_SOCKET_INTEG_CASE_COUNT,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = __linux_socket_integ_setup,
    .run_fn        = __vsf_test_linux_socket_integ_run,
    .teardown      = __linux_socket_integ_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_socket_integ);

/*============================ IMPLEMENTATION ================================*/

void linux_socket_integ_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

bool vsf_driver_init(void)
{
    return true;
}

#ifdef __WIN__
int __wrap_vsnprintf(char *str, size_t size, const char *format, va_list ap)
{
    return vsnprintf(str, size, format, ap);
}

int __wrap_snprintf(char *str, size_t size, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(str, size, format, ap);
    va_end(ap);
    return ret;
}
#endif

static void __host_lock(void)
{
#ifdef __WIN__
    EnterCriticalSection(&s_host.lock);
#else
    pthread_mutex_lock(&s_host.lock);
#endif
}

static void __host_unlock(void)
{
#ifdef __WIN__
    LeaveCriticalSection(&s_host.lock);
#else
    pthread_mutex_unlock(&s_host.lock);
#endif
}

void linux_socket_integ_host_notify_ready(void)
{
    __host_lock();
    s_host.ready = true;
#ifdef __WIN__
    SetEvent(s_host.ready_ev);
#else
    pthread_cond_broadcast(&s_host.cv);
#endif
    __host_unlock();
}

int linux_socket_integ_host_poll_req(uint32_t *case_idx_out)
{
    int cmd = 0;
    __host_lock();
    if (s_host.stop_requested) {
        cmd = -1;
    } else if (s_host.has_req) {
        *case_idx_out = s_host.req_case;
        s_host.has_req = false;
        cmd = 1;
    }
    __host_unlock();
    return cmd;
}

void linux_socket_integ_host_notify_done(const linux_socket_integ_result_t *res)
{
    __host_lock();
    s_host.result = *res;
    s_host.has_done = true;
#ifdef __WIN__
    SetEvent(s_host.done_ev);
#else
    pthread_cond_broadcast(&s_host.cv);
#endif
    __host_unlock();
}

void linux_socket_integ_host_notify_init_exit(void)
{
    __host_lock();
    s_host.init_exited = true;
    __host_unlock();
}

static void __run_kernel_loop(void)
{
    __vsf_kernel_os_start();
    bool ok = linux_socket_integ_boot_linux();
    VSF_ASSERT(ok);

    while (true) {
        __vsf_kernel_os_run_priority(vsf_prio_0);
        __host_lock();
        bool exited = s_host.init_exited;
        __host_unlock();
        if (exited) {
            __vsf_kernel_os_run_priority(vsf_prio_0);
            break;
        }
        vsf_arch_sleep(0);
    }
}

#ifdef __WIN__
static DWORD WINAPI __kernel_thread_entry(LPVOID param)
{
    (void)param;
    __run_kernel_loop();
    return 0;
}
#else
static void * __kernel_thread_entry(void *param)
{
    (void)param;
    __run_kernel_loop();
    return NULL;
}
#endif

static bool __linux_socket_integ_setup(vsf_test_ctx_t *ctx, const void *inst)
{
    (void)inst;
    if (s_host.booted) {
        return true;
    }
    memset(&s_host, 0, sizeof(s_host));
#ifdef __WIN__
    InitializeCriticalSection(&s_host.lock);
    s_host.ready_ev = CreateEventA(NULL, TRUE, FALSE, NULL);
    s_host.done_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    VSF_TEST_ASSERT_CTX(ctx, (s_host.ready_ev != NULL) && (s_host.done_ev != NULL));
    s_host.kernel_thread = CreateThread(NULL, 0, __kernel_thread_entry, NULL, 0, NULL);
    VSF_TEST_ASSERT_CTX(ctx, s_host.kernel_thread != NULL);
    DWORD wait_rc = WaitForSingleObject(s_host.ready_ev, 5000u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, wait_rc, WAIT_OBJECT_0);
#else
    pthread_mutex_init(&s_host.lock, NULL);
    pthread_cond_init(&s_host.cv, NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&s_host.kernel_thread, NULL, __kernel_thread_entry, NULL), 0);
    __host_lock();
    while (!s_host.ready) {
        pthread_cond_wait(&s_host.cv, &s_host.lock);
    }
    __host_unlock();
#endif
    s_host.booted = true;
    return true;
}

static void __linux_socket_integ_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    (void)ctx;
    (void)inst;
    if (!s_host.booted) {
        return;
    }
    __host_lock();
    s_host.stop_requested = true;
    __host_unlock();
#ifdef __WIN__
    if (s_host.kernel_thread != NULL) {
        WaitForSingleObject(s_host.kernel_thread, 5000u);
        CloseHandle(s_host.kernel_thread);
        s_host.kernel_thread = NULL;
    }
    CloseHandle(s_host.ready_ev);
    CloseHandle(s_host.done_ev);
    DeleteCriticalSection(&s_host.lock);
#else
    pthread_join(s_host.kernel_thread, NULL);
    pthread_cond_destroy(&s_host.cv);
    pthread_mutex_destroy(&s_host.lock);
#endif
    s_host.booted = false;
}

static linux_socket_integ_result_t __exec_case_on_linux(vsf_test_ctx_t *ctx, uint16_t case_idx)
{
    __host_lock();
    s_host.req_case = case_idx;
    s_host.has_done = false;
    s_host.has_req = true;
#ifdef __WIN__
    __host_unlock();
    DWORD wait_rc = WaitForSingleObject(s_host.done_ev, 5000u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, wait_rc, WAIT_OBJECT_0);
    __host_lock();
#else
    while (!s_host.has_done) {
        pthread_cond_wait(&s_host.cv, &s_host.lock);
    }
#endif
    linux_socket_integ_result_t res = s_host.result;
    __host_unlock();
    VSF_TEST_ASSERT_CTX(ctx, res.ok);
    return res;
}

static void __verify_unix_cases(vsf_test_ctx_t *ctx, uint16_t case_idx, const linux_socket_integ_result_t *r)
{
    if (case_idx == 0u) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[0], -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[1], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[2], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[3], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[4], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[5], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[6], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[7], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[8], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[9], 1);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, r->text, "PONGPING", 8u);
    } else if (case_idx == 1u) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[0], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[1], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[2], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[3], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[4], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[5], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[6], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[7], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[8], 2);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[9], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[10], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[11], 2);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, r->text, "HI!!OKAY", 8u);
    } else {
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[0], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[1], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[2], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[3], 1);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, r->text, "ABCD", 4u);
    }
}

static void __verify_lwip_cases(vsf_test_ctx_t *ctx, uint16_t case_idx, const linux_socket_integ_result_t *r)
{
    if (case_idx == 3u) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[0], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[1], 2);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[2], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[3], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[4], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[5], 4);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[6], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[7], 1);
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, r->text, "AB", 2u);
    } else if (case_idx == 4u) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[0], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[1], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[2], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[3], 2);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[4], -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[5], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[6], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[7], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[8], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[9], 2); /* AF_INET */
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[10], 3);
    } else {
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[0], 12);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[1], -2); /* EAI_NONAME */
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[2], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[3], 0);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[4], 1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, r->val[5], 2); /* AF_INET */
        VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, r->text, "Hello World!", 12u);
    }
}

static void __vsf_test_linux_socket_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    linux_socket_integ_result_t r = __exec_case_on_linux(ctx, case_idx);
    if (case_idx < 3u) {
        __verify_unix_cases(ctx, case_idx, &r);
    } else {
        __verify_lwip_cases(ctx, case_idx, &r);
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}
