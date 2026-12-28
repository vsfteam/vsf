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

#include "component/test/vsf_test/vsf_test.h"

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_INHERIT__
#include "shell/sys/linux/vsf_linux.h"
#include <pthread.h>
#include <semaphore.h>
#include <simple_libc/stdio.h>
#include <simple_libc/stdlib.h>
#include <simple_libc/time.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_linux_glibc_test_reset(void);
extern void vsf_linux_glibc_test_set_cur_eda(vsf_eda_t *eda);
extern void vsf_linux_glibc_test_set_cur_thread(vsf_linux_thread_t *thread);
extern vsf_linux_thread_t * vsf_linux_glibc_test_get_last_created_thread(void);
extern vsf_linux_process_t * vsf_linux_glibc_test_get_process(void);
extern void vsf_linux_glibc_test_set_sync_behavior(bool force_mutex_pend, vsf_sync_reason_t reason);
extern void vsf_linux_glibc_test_set_fail_next_alloc(bool fail);
extern void vsf_linux_glibc_test_reset_live_allocs(void);
extern size_t vsf_linux_glibc_test_get_live_allocs(void);
extern void vsf_linux_glibc_test_enable_trap(bool enable);
extern int vsf_linux_glibc_host_trap_run(void (*fn)(void *), void *arg);
extern int vsf_linux_glibc_test_was_exit_called(int *code_out);
extern FILE * vsf_linux_glibc_test_setup_mem_file(int fd, const void *data, size_t len);
extern void vsf_linux_glibc_test_set_lseek_fail(bool fail);

extern void __vsf_eda_sync_pend(vsf_sync_t *sync, vsf_eda_t *eda, vsf_timeout_tick_t timeout);
extern const vsf_linux_thread_op_t __vsf_linux_main_op;
extern int __clearenv_ex(vsf_linux_process_t *process);
extern int __setenv_ex(vsf_linux_process_t *process, const char *name, const char *value, int replace);

static void __vsf_test_linux_glibc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static int __s_once_calls = 0;
static pthread_once_t __s_once_cancel = PTHREAD_ONCE_INIT;

static void __once_cancel_init(void)
{
    __s_once_calls++;
    pthread_cancel(pthread_self());
    pthread_testcancel();
}

static void __once_ok_init(void)
{
    __s_once_calls++;
}

static void __run_once_cancel_cb(void *arg)
{
    (void)arg;
    pthread_once(&__s_once_cancel, __once_cancel_init);
}

static void __run_pthread_exit_cb(void *arg)
{
    (void)arg;
    pthread_exit(NULL);
}

static void * __dummy_pthread_entry(void *arg)
{
    return arg;
}

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_glibc = {
    .name          = "shell.linux.glibc",
    .tags          = "unit,shell,linux,glibc",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 5u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_glibc_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_glibc);

/*============================ IMPLEMENTATION ================================*/

static void __test_pthread_timedlock_once_cancel(vsf_test_ctx_t *ctx)
{
    vsf_linux_glibc_test_reset();

    /* 1. pthread_mutex_timedlock: expired abstime must return ETIMEDOUT (not tick=ETIMEDOUT) */
    pthread_mutex_t mtx;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_init(&mtx, NULL), 0);

    vsf_eda_t holder = { 0 };
    mtx.eda_owner = &holder;
    mtx.cur_union.bits.cur = 0;
    struct timespec past = { .tv_sec = 5, .tv_nsec = 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_timedlock(&mtx, &past), ETIMEDOUT);

    /* Future abstime timing out must return ETIMEDOUT instead of asserting */
    struct timespec future = { .tv_sec = 20, .tv_nsec = 0 };
    vsf_linux_glibc_test_set_sync_behavior(true, VSF_SYNC_TIMEOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_timedlock(&mtx, &future), ETIMEDOUT);
    mtx.eda_owner = NULL;
    mtx.cur_union.bits.cur = 1;
    vsf_linux_glibc_test_set_sync_behavior(false, VSF_SYNC_GET);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_destroy(&mtx), 0);

    /* 2. pthread_once + pthread_testcancel + cancel_state=DISABLE */
    pthread_t pt;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&pt, NULL, __dummy_pthread_entry, NULL), 0);
    vsf_linux_thread_t *pthread_obj = vsf_linux_glibc_test_get_last_created_thread();
    VSF_TEST_ASSERT_CTX(ctx, pthread_obj != NULL);
    vsf_linux_glibc_test_set_cur_thread(pthread_obj);

    /* Disabled cancel state must not fire pthread_testcancel */
    int oldstate = -1;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldstate), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_cancel(pt), 0);
    pthread_testcancel();

    /* Re-enable cancel state and verify pthread_once unlocks mutex and leaves is_inited == false */
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, &oldstate), 0);
    __s_once_calls = 0;
    __s_once_cancel = (pthread_once_t)PTHREAD_ONCE_INIT;
    vsf_linux_glibc_test_enable_trap(true);
    int trap_rc = vsf_linux_glibc_host_trap_run(__run_once_cancel_cb, NULL);
    vsf_linux_glibc_test_enable_trap(false);
    VSF_TEST_ASSERT_EQ_CTX(ctx, trap_rc, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_once_calls, 1);
    VSF_TEST_ASSERT_CTX(ctx, !__s_once_cancel.is_inited);
    VSF_TEST_ASSERT_CTX(ctx, __s_once_cancel.mutex.eda_owner == NULL);

    /* Re-running pthread_once with non-cancelling routine must succeed and set is_inited = true */
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_once(&__s_once_cancel, __once_ok_init), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_once_calls, 2);
    VSF_TEST_ASSERT_CTX(ctx, __s_once_cancel.is_inited);

    vsf_linux_process_heap_free(vsf_linux_glibc_test_get_process(), pthread_obj);
}

static void __test_pthread_rwlock_and_exit(vsf_test_ctx_t *ctx)
{
    vsf_linux_glibc_test_reset();

    pthread_rwlock_t rw;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_init(&rw, NULL), 0);

    vsf_eda_t eda1 = { 0 };
    vsf_eda_t eda2 = { 0 };
    vsf_linux_glibc_test_set_cur_eda(&eda1);

    /* Acquire write lock with eda1 */
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_wrlock(&rw), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.wrref, 1u);

    /* Contended timedrdlock & timedwrlock with expired abstime must return ETIMEDOUT */
    vsf_linux_glibc_test_set_cur_eda(&eda2);
    struct timespec past = { .tv_sec = 1, .tv_nsec = 0 };
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_timedrdlock(&rw, &past), ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_timedwrlock(&rw, &past), ETIMEDOUT);

    /* Contended timedrdlock & timedwrlock timing out must decrement rdpend/wrpend and return ETIMEDOUT */
    struct timespec future = { .tv_sec = 20, .tv_nsec = 0 };
    vsf_linux_glibc_test_set_sync_behavior(true, VSF_SYNC_TIMEOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_timedrdlock(&rw, &future), ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.rdpend, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_timedwrlock(&rw, &future), ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.wrpend, 0u);

    /* Simulate eda2 pending on wrsync, then eda1 unlocks: eda2 (NOT eda1) must be enqueued into wrlist */
    __vsf_eda_sync_pend(&rw.wrsync, &eda2, -1);
    rw.wrpend = 1;
    vsf_linux_glibc_test_set_cur_eda(&eda1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_unlock(&rw), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.wrpend, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.wrref, 1u);
    VSF_TEST_ASSERT_CTX(ctx, vsf_dlist_is_in(vsf_eda_t, pending_node, &rw.wrlist, &eda2));
    VSF_TEST_ASSERT_CTX(ctx, !vsf_dlist_is_in(vsf_eda_t, pending_node, &rw.wrlist, &eda1));

    vsf_linux_glibc_test_set_cur_eda(&eda2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_unlock(&rw), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.wrref, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_destroy(&rw), 0);

    /* pthread_exit on main thread with invalid tid (< 0) in thread_list must break and exit(0) */
    vsf_linux_process_t *proc = vsf_linux_glibc_test_get_process();
    vsf_linux_thread_t invalid_child = { .tid = -1 };
    vsf_dlist_add_to_tail(vsf_linux_thread_t, thread_node, &proc->thread_list, &invalid_child);
    vsf_linux_thread_t main_thread = { .op = &__vsf_linux_main_op };
    vsf_linux_glibc_test_set_cur_thread(&main_thread);

    vsf_linux_glibc_test_enable_trap(true);
    int trap_rc = vsf_linux_glibc_host_trap_run(__run_pthread_exit_cb, NULL);
    vsf_linux_glibc_test_enable_trap(false);
    VSF_TEST_ASSERT_EQ_CTX(ctx, trap_rc, 2);
    int code = -1;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_glibc_test_was_exit_called(&code), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, code, 0);
}

static void __test_sem_timedwait_errno(vsf_test_ctx_t *ctx)
{
    vsf_linux_glibc_test_reset();

    sem_t sem;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_init(&sem, 0, 0), 0);

    /* Expired abs_timeout must return -1 with errno == ETIMEDOUT */
    struct timespec past = { .tv_sec = 5, .tv_nsec = 0 };
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_timedwait(&sem, &past), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ETIMEDOUT);

    /* Future abs_timeout timing out must return -1 with errno == ETIMEDOUT */
    struct timespec future = { .tv_sec = 20, .tv_nsec = 0 };
    vsf_linux_glibc_test_set_sync_behavior(true, VSF_SYNC_TIMEOUT);
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_timedwait(&sem, &future), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ETIMEDOUT);

    /* sem_wait cancelled must return -1 with errno == EAGAIN */
    vsf_linux_glibc_test_set_sync_behavior(true, VSF_SYNC_CANCEL);
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_wait(&sem), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, EAGAIN);

    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_destroy(&sem), 0);
}

static void __test_stdio_ungetc_seek_tell_fgets(vsf_test_ctx_t *ctx)
{
    vsf_linux_glibc_test_reset();

    FILE *f = vsf_linux_glibc_test_setup_mem_file(3, "ABCDE\nFG", 8);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'A');
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'B');
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 2);

    /* ungetc must reduce ftell/ftello/ftello64 by 1 */
    VSF_TEST_ASSERT_EQ_CTX(ctx, ungetc('X', f), 'X');
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (long)ftello(f), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (long long)ftello64(f), 1LL);

    /* SEEK_CUR from logical offset 1 by +1 must land at 'C' (offset 2) and clear unget_buff */
    VSF_TEST_ASSERT_EQ_CTX(ctx, fseek(f, 1, SEEK_CUR), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'C');

    /* Failed fseek must keep unget_buff and return -1; fgets must read unget_buff first */
    VSF_TEST_ASSERT_EQ_CTX(ctx, ungetc('Z', f), 'Z');
    vsf_linux_glibc_test_set_lseek_fail(true);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fseeko(f, 0, SEEK_CUR), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fseeko64(f, 0, SEEK_CUR), -1);
    vsf_linux_glibc_test_set_lseek_fail(false);

    char line[16] = { 0 };
    VSF_TEST_ASSERT_CTX(ctx, fgets(line, sizeof(line), f) == line);
    VSF_TEST_ASSERT_CTX(ctx, strcmp(line, "ZDE\n") == 0);

    /* rewind must clear unget_buff and seek to 0 */
    VSF_TEST_ASSERT_EQ_CTX(ctx, ungetc('Q', f), 'Q');
    rewind(f);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'A');
}

static void __test_stdlib_realloc_strtol_strtod_clearenv(vsf_test_ctx_t *ctx)
{
    vsf_linux_glibc_test_reset();
    vsf_linux_glibc_test_reset_live_allocs();

    /* 1. realloc OOM must NOT free original pointer */
    uint8_t *p = (uint8_t *)malloc(16);
    VSF_TEST_ASSERT_CTX(ctx, p != NULL);
    memset(p, 0xA5, 16);
    size_t live_before = vsf_linux_glibc_test_get_live_allocs();
    vsf_linux_glibc_test_set_fail_next_alloc(true);
    void *p2 = realloc(p, 128);
    VSF_TEST_ASSERT_CTX(ctx, p2 == NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_glibc_test_get_live_allocs(), live_before);
    VSF_TEST_ASSERT_EQ_CTX(ctx, p[0], 0xA5);
    VSF_TEST_ASSERT_EQ_CTX(ctx, p[15], 0xA5);
    free(p);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_glibc_test_get_live_allocs(), 0u);

    /* 2. strtol / strtoll overflow, digit consumption, and MIN boundary */
    char *end = NULL;
    errno = 0;
    long lv = strtol("99999999999999999999999abc", &end, 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, lv, LONG_MAX);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ERANGE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, 'a');

    errno = 0;
    long long llv = strtoll("-99999999999999999999999xyz", &end, 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, llv, LLONG_MIN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ERANGE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, 'x');

    errno = 0;
    llv = strtoll("-9223372036854775808", &end, 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, llv, LLONG_MIN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, '\0');

    /* 3. strtod: leading dot, long fraction, invalid exponent backtrack, ERANGE */
    errno = 0;
    double d = strtod(".5", &end);
    VSF_TEST_ASSERT_CTX(ctx, fabs(d - 0.5) < 1e-12);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, '\0');
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, 0);

    d = strtod("1.234567890123456789012345", &end);
    VSF_TEST_ASSERT_CTX(ctx, fabs(d - 1.2345678901234567) < 1e-12);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, '\0');

    errno = 0;
    d = strtod("1.5e+xyz", &end);
    VSF_TEST_ASSERT_CTX(ctx, fabs(d - 1.5) < 1e-12);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, 'e');
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, 0);

    errno = 0;
    d = strtod("1e500", &end);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ERANGE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, '\0');

    errno = 0;
    d = strtod("1e-500", &end);
    VSF_TEST_ASSERT_CTX(ctx, d == 0.0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ERANGE);

    /* 4. __clearenv_ex frees process->__environ cleanly */
    vsf_linux_process_t *proc = vsf_linux_glibc_test_get_process();
    VSF_TEST_ASSERT_EQ_CTX(ctx, __setenv_ex(proc, "KEY1", "VAL1", 1), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __setenv_ex(proc, "KEY2", "VAL2", 1), 0);
    VSF_TEST_ASSERT_CTX(ctx, proc->__environ != NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __clearenv_ex(proc), 0);
    VSF_TEST_ASSERT_CTX(ctx, proc->__environ == NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_linux_glibc_test_get_live_allocs(), 0u);
}

static void __vsf_test_linux_glibc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_pthread_timedlock_once_cancel(ctx); break;
    case 1: __test_pthread_rwlock_and_exit(ctx); break;
    case 2: __test_sem_timedwait_errno(ctx); break;
    case 3: __test_stdio_ungetc_seek_tell_fgets(ctx); break;
    case 4: __test_stdlib_realloc_strtol_strtod_clearenv(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}
