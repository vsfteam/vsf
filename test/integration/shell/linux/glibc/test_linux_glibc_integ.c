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
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <pthread.h>
#include <semaphore.h>
#include <simple_libc/stdio.h>
#include <simple_libc/stdlib.h>
#include <simple_libc/string.h>
#include <simple_libc/time.h>
#include <errno.h>
#include <limits.h>
#include <math.h>

/*============================ PROTOTYPES ====================================*/

extern int linux_glibc_integ_run_vsf_test(void);

static void __vsf_test_linux_glibc_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static uint8_t __s_sample_content[] = "ABCDE\nFG";

static vk_memfs_file_t __s_memfs_files[] = {
    {
        .name = "sample.txt",
        .size = sizeof(__s_sample_content) - 1u,
        .attr = VSF_FILE_ATTR_READ,
        .f.buff = __s_sample_content,
    },
};

static vk_memfs_info_t __s_memfs_info = {
    .root = {
        .d.child      = __s_memfs_files,
        .d.child_num  = dimof(__s_memfs_files),
        .d.child_size = sizeof(__s_memfs_files[0]),
    },
};

typedef struct __mtx_holder_arg_t {
    pthread_mutex_t *mtx;
    sem_t           *locked_sem;
    sem_t           *release_sem;
} __mtx_holder_arg_t;

typedef struct __rw_worker_arg_t {
    pthread_rwlock_t *rw;
    sem_t            *ready_sem;
    int               timed_rd_past_rc;
    int               timed_rd_future_rc;
    int               timed_wr_past_rc;
    int               timed_wr_future_rc;
    int               wrlock_rc;
    int               rdlock_rc;
    bool              wr_owner_ok;
    bool              rd_owner_ok;
} __rw_worker_arg_t;

static int __s_once_calls = 0;
static pthread_once_t __s_once = PTHREAD_ONCE_INIT;
static bool __s_cancel_disabled_survived = false;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_shell_linux_glibc_integ = {
    .name          = "shell.linux.glibc.integ",
    .tags          = "integration,shell,linux,glibc",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 5u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_linux_glibc_integ_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_shell_linux_glibc_integ);

/*============================ HELPER FUNCTIONS ==============================*/

static struct timespec __make_abstime_ms(int delta_ms)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    int64_t total_ns = (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec
                     + (int64_t)delta_ms * 1000000LL;
    if (total_ns < 0) {
        total_ns = 0;
    }
    ts.tv_sec = (time_t)(total_ns / 1000000000LL);
    ts.tv_nsec = (long)(total_ns % 1000000000LL);
    return ts;
}

static void * __mtx_holder_thread(void *arg)
{
    __mtx_holder_arg_t *a = (__mtx_holder_arg_t *)arg;
    pthread_mutex_lock(a->mtx);
    sem_post(a->locked_sem);
    sem_wait(a->release_sem);
    pthread_mutex_unlock(a->mtx);
    return NULL;
}

static void __once_cancel_routine(void)
{
    __s_once_calls++;
    pthread_cancel(pthread_self());
    pthread_testcancel();
}

static void __once_ok_routine(void)
{
    __s_once_calls++;
}

static void * __once_cancel_thread(void *arg)
{
    (void)arg;
    int oldstate = -1;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldstate);
    pthread_cancel(pthread_self());
    pthread_testcancel();
    __s_cancel_disabled_survived = true;

    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, &oldstate);
    pthread_once(&__s_once, __once_cancel_routine);
    return (void *)1;
}

static void * __once_ok_thread(void *arg)
{
    (void)arg;
    pthread_once(&__s_once, __once_ok_routine);
    return (void *)2;
}

static void * __rw_worker_thread(void *arg)
{
    __rw_worker_arg_t *a = (__rw_worker_arg_t *)arg;
    struct timespec past = __make_abstime_ms(-50);
    struct timespec soon = __make_abstime_ms(20);
    a->timed_rd_past_rc = pthread_rwlock_timedrdlock(a->rw, &past);
    a->timed_rd_future_rc = pthread_rwlock_timedrdlock(a->rw, &soon);
    past = __make_abstime_ms(-50);
    soon = __make_abstime_ms(20);
    a->timed_wr_past_rc = pthread_rwlock_timedwrlock(a->rw, &past);
    a->timed_wr_future_rc = pthread_rwlock_timedwrlock(a->rw, &soon);

    sem_post(a->ready_sem);
    a->wrlock_rc = pthread_rwlock_wrlock(a->rw);
    vsf_eda_t *self_eda = vsf_eda_get_cur();
    a->wr_owner_ok = (a->wrlock_rc == 0)
                  && vsf_dlist_is_in(vsf_eda_t, pending_node, &a->rw->wrlist, self_eda);
    if (a->wrlock_rc == 0) {
        pthread_rwlock_unlock(a->rw);
    }

    sem_wait(a->ready_sem);
    a->rdlock_rc = pthread_rwlock_rdlock(a->rw);
    a->rd_owner_ok = (a->rdlock_rc == 0)
                  && vsf_dlist_is_in(vsf_eda_t, pending_node, &a->rw->rdlist, self_eda);
    if (a->rdlock_rc == 0) {
        pthread_rwlock_unlock(a->rw);
    }
    return NULL;
}

static void * __sem_poster_thread(void *arg)
{
    sem_t *sem = (sem_t *)arg;
    usleep(15000);
    sem_post(sem);
    return NULL;
}

/*============================ TEST CASES ====================================*/

static void __test_integ_pthread_timedlock_once_cancel(vsf_test_ctx_t *ctx)
{
    pthread_mutex_t mtx;
    sem_t locked_sem, release_sem;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_init(&mtx, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_init(&locked_sem, 0, 0), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_init(&release_sem, 0, 0), 0);

    __mtx_holder_arg_t harg = {
        .mtx         = &mtx,
        .locked_sem  = &locked_sem,
        .release_sem = &release_sem,
    };
    pthread_t holder;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&holder, NULL, __mtx_holder_thread, &harg), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_wait(&locked_sem), 0);

    struct timespec past = __make_abstime_ms(-50);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_timedlock(&mtx, &past), ETIMEDOUT);
    struct timespec soon = __make_abstime_ms(20);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_timedlock(&mtx, &soon), ETIMEDOUT);

    sem_post(&release_sem);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_join(holder, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_lock(&mtx), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_unlock(&mtx), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_mutex_destroy(&mtx), 0);
    sem_destroy(&locked_sem);
    sem_destroy(&release_sem);

    /* pthread_once cancellation cleanup + PTHREAD_CANCEL_DISABLE */
    __s_once_calls = 0;
    __s_cancel_disabled_survived = false;
    __s_once = (pthread_once_t)PTHREAD_ONCE_INIT;

    pthread_t t_cancel, t_ok;
    void *ret_cancel = NULL;
    void *ret_ok = NULL;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&t_cancel, NULL, __once_cancel_thread, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_join(t_cancel, &ret_cancel), 0);
    VSF_TEST_ASSERT_CTX(ctx, __s_cancel_disabled_survived);
    VSF_TEST_ASSERT_CTX(ctx, ret_cancel != (void *)1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_once_calls, 1);
    VSF_TEST_ASSERT_CTX(ctx, !__s_once.is_inited);

    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&t_ok, NULL, __once_ok_thread, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_join(t_ok, &ret_ok), 0);
    VSF_TEST_ASSERT_CTX(ctx, ret_ok == (void *)2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_once_calls, 2);
    VSF_TEST_ASSERT_CTX(ctx, __s_once.is_inited);
}

static void __test_integ_pthread_rwlock_real(vsf_test_ctx_t *ctx)
{
    pthread_rwlock_t rw;
    sem_t ready_sem;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_init(&rw, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_init(&ready_sem, 0, 0), 0);

    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_wrlock(&rw), 0);

    __rw_worker_arg_t warg;
    memset(&warg, 0, sizeof(warg));
    warg.rw = &rw;
    warg.ready_sem = &ready_sem;

    pthread_t worker;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&worker, NULL, __rw_worker_thread, &warg), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_wait(&ready_sem), 0);

    /* Let worker enter blocking wrlock, then unlock so handoff enqueues worker */
    usleep(15000);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.rdpend, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_unlock(&rw), 0);

    /* Re-acquire wrlock, signal worker to enter blocking rdlock, then unlock */
    usleep(15000);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_wrlock(&rw), 0);
    sem_post(&ready_sem);
    usleep(15000);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_unlock(&rw), 0);

    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_join(worker, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, warg.timed_rd_past_rc, ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, warg.timed_rd_future_rc, ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, warg.timed_wr_past_rc, ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, warg.timed_wr_future_rc, ETIMEDOUT);
    VSF_TEST_ASSERT_EQ_CTX(ctx, warg.wrlock_rc, 0);
    VSF_TEST_ASSERT_CTX(ctx, warg.wr_owner_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, warg.rdlock_rc, 0);
    VSF_TEST_ASSERT_CTX(ctx, warg.rd_owner_ok);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.wrref, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rw.rdref, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_rwlock_destroy(&rw), 0);
    sem_destroy(&ready_sem);
}

static void __test_integ_sem_timedwait_real(vsf_test_ctx_t *ctx)
{
    sem_t sem;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_init(&sem, 0, 0), 0);

    struct timespec past = __make_abstime_ms(-50);
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_timedwait(&sem, &past), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ETIMEDOUT);

    struct timespec soon = __make_abstime_ms(20);
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_timedwait(&sem, &soon), -1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ETIMEDOUT);

    pthread_t poster;
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_create(&poster, NULL, __sem_poster_thread, &sem), 0);
    struct timespec later = __make_abstime_ms(500);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_timedwait(&sem, &later), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, pthread_join(poster, NULL), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, sem_destroy(&sem), 0);
}

static void __test_integ_stdio_memfs_ungetc_seek(vsf_test_ctx_t *ctx)
{
    FILE *f = fopen("/memfs/sample.txt", "r");
    VSF_TEST_ASSERT_CTX(ctx, f != NULL);

    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'A');
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'B');
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 2);

    VSF_TEST_ASSERT_EQ_CTX(ctx, ungetc('X', f), 'X');
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (long)ftello(f), 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, (long long)ftello64(f), 1LL);

    VSF_TEST_ASSERT_EQ_CTX(ctx, fseek(f, 1, SEEK_CUR), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 2);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'C');

    VSF_TEST_ASSERT_EQ_CTX(ctx, ungetc('Z', f), 'Z');
    char line[16] = { 0 };
    VSF_TEST_ASSERT_CTX(ctx, fgets(line, sizeof(line), f) == line);
    VSF_TEST_ASSERT_CTX(ctx, strcmp(line, "ZDE\n") == 0);

    VSF_TEST_ASSERT_EQ_CTX(ctx, ungetc('Q', f), 'Q');
    rewind(f);
    VSF_TEST_ASSERT_EQ_CTX(ctx, ftell(f), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, fgetc(f), 'A');
    VSF_TEST_ASSERT_EQ_CTX(ctx, fclose(f), 0);
}

static void __test_integ_stdlib_real_heap(vsf_test_ctx_t *ctx)
{
    uint8_t *p = (uint8_t *)malloc(32);
    VSF_TEST_ASSERT_CTX(ctx, p != NULL);
    memset(p, 0xA5, 32);

    /* Exceed 2MB real vsf_heap -> OOM realloc must preserve original pointer */
    void *p2 = realloc(p, 16u * 1024u * 1024u);
    VSF_TEST_ASSERT_CTX(ctx, p2 == NULL);
    VSF_TEST_ASSERT_EQ_CTX(ctx, p[0], 0xA5);
    VSF_TEST_ASSERT_EQ_CTX(ctx, p[31], 0xA5);
    free(p);

    char *end = NULL;
    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, strtol("99999999999999999999999abc", &end, 10), LONG_MAX);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ERANGE);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, 'a');

    errno = 0;
    VSF_TEST_ASSERT_EQ_CTX(ctx, strtoll("-9223372036854775808", &end, 10), LLONG_MIN);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, '\0');

    errno = 0;
    double d = strtod("1.5e+xyz", &end);
    VSF_TEST_ASSERT_CTX(ctx, fabs(d - 1.5) < 1e-12);
    VSF_TEST_ASSERT_EQ_CTX(ctx, *end, 'e');
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, 0);

    errno = 0;
    d = strtod("1e500", &end);
    VSF_TEST_ASSERT_EQ_CTX(ctx, errno, ERANGE);

    VSF_TEST_ASSERT_EQ_CTX(ctx, setenv("INTEG_K1", "V1", 1), 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, setenv("INTEG_K2", "V2", 1), 0);
    VSF_TEST_ASSERT_CTX(ctx, strcmp(getenv("INTEG_K1"), "V1") == 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, clearenv(), 0);
    VSF_TEST_ASSERT_CTX(ctx, getenv("INTEG_K1") == NULL);
}

static void __vsf_test_linux_glibc_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0: __test_integ_pthread_timedlock_once_cancel(ctx); break;
    case 1: __test_integ_pthread_rwlock_real(ctx); break;
    case 2: __test_integ_sem_timedwait_real(ctx); break;
    case 3: __test_integ_stdio_memfs_ungetc_seek(ctx); break;
    case 4: __test_integ_stdlib_real_heap(ctx); break;
    default: VSF_TEST_ASSERT_CTX(ctx, false); break;
    }
    vsf_test_finish(ctx, VSF_TEST_RESULT_PASS);
}

vsf_err_t linux_glibc_integ_start_linux(vsf_stream_t *in, vsf_stream_t *out)
{
    vsf_linux_stdio_stream_t stream = {
        .in  = in,
        .out = out,
        .err = out,
    };
    return vsf_linux_init(&stream);
}

static int __integ_init_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    return linux_glibc_integ_run_vsf_test();
}

int vsf_linux_create_fhs_user(void)
{
    if (mkdir("/memfs", 0) < 0) {
        return -1;
    }
    int fd = open("/memfs", 0);
    if (fd >= 0) {
        close(fd);
        if (mount(NULL, "/memfs", &vk_memfs_op, 0, &__s_memfs_info) < 0) {
            return -1;
        }
    }
    if (mkdirs(VSF_LINUX_CFG_BIN_PATH, 0) < 0) {
        return -1;
    }
    return (vsf_linux_fs_bind_executable(VSF_LINUX_CFG_BIN_PATH "/init", __integ_init_main) < 0) ? -1 : 0;
}
