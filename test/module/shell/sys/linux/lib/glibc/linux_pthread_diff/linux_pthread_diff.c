#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <setjmp.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_CLASS_INHERIT__
#include "shell/sys/linux/vsf_linux_cfg.h"
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/include/simple_libc/string.h"
#include "shell/sys/linux/include/simple_libc/time.h"
#include "shell/sys/linux/include/pthread.h"
#include "shell/sys/linux/include/semaphore.h"
#include "shell/sys/linux/include/errno.h"

#include "linux_pthread_diff_runtime.h"

#define printf host_printf

static int g_fails = 0;
static int g_defects_repro = 0;
static int g_cleanup_calls = 0;
static int g_tls_dtor_calls = 0;
static uint32_t g_rng = 0x13579BDFU;

static uint32_t xorshift32(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

static void check_eq(const char *tag, int got, int expect)
{
    if (got != expect) {
        printf("FAIL [%s] got=%d expect=%d\n", tag, got, expect);
        g_fails++;
    }
}

static void *dummy_entry(void *arg)
{
    return arg;
}

static void test_cleanup_fn(void *arg)
{
    (void)arg;
    g_cleanup_calls++;
}

static void test_tls_dtor(void *data)
{
    (void)data;
    g_tls_dtor_calls++;
}

static void run_clean_diff(void)
{
    rt_reset();

    pthread_t t1_id = 0, t2_id = 0;
    pthread_attr_t attr;
    check_eq("attr_init", pthread_attr_init(&attr), 0);
    check_eq("attr_setdetach", pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE), 0);
    check_eq("create_t1", pthread_create(&t1_id, &attr, dummy_entry, (void *)(uintptr_t)11), 0);
    check_eq("create_t2", pthread_create(&t2_id, &attr, dummy_entry, (void *)(uintptr_t)22), 0);

    vsf_linux_thread_t *t1 = vsf_linux_get_thread(-1, t1_id);
    vsf_linux_thread_t *t2 = vsf_linux_get_thread(-1, t2_id);
    check_eq("t1_nonnull", t1 != NULL, 1);
    check_eq("t2_nonnull", t2 != NULL, 1);

    rt_set_cur_thread(t1);
    check_eq("pthread_self_t1", (int)pthread_self(), (int)t1_id);
    check_eq("pthread_equal_same", pthread_equal(t1_id, t1_id) != 0, 1);
    check_eq("pthread_equal_diff", pthread_equal(t1_id, t2_id) == 0, 1);

    g_cleanup_calls = 0;
    pthread_cleanup_push(test_cleanup_fn, NULL);
    pthread_cleanup_push(test_cleanup_fn, NULL);
    pthread_cleanup_pop(1);
    pthread_cleanup_pop(0);
    check_eq("cleanup_pop_exec_count", g_cleanup_calls, 1);

    pthread_key_t k0 = -1;
    g_tls_dtor_calls = 0;
    check_eq("key_create", pthread_key_create(&k0, test_tls_dtor), 0);
    check_eq("setspecific_t1", pthread_setspecific(k0, (void *)(uintptr_t)0xABCD), 0);
    check_eq("getspecific_t1", pthread_getspecific(k0) == (void *)(uintptr_t)0xABCD, 1);
    rt_set_cur_thread(t2);
    check_eq("getspecific_t2_null", pthread_getspecific(k0) == NULL, 1);
    check_eq("setspecific_t2", pthread_setspecific(k0, (void *)(uintptr_t)0x1234), 0);

    pthread_mutex_t mtx;
    pthread_mutexattr_t mattr;
    check_eq("mattr_init", pthread_mutexattr_init(&mattr), 0);
    check_eq("mattr_settype_rec", pthread_mutexattr_settype(&mattr, PTHREAD_MUTEX_RECURSIVE), 0);
    check_eq("mtx_init", pthread_mutex_init(&mtx, &mattr), 0);

    int ref_owner = 0;
    int ref_rec = 0;
    for (int step = 0; step < 400; step++) {
        int who = (int)(xorshift32() & 1U) + 1;
        rt_set_cur_thread(who == 1 ? t1 : t2);
        uint32_t op = xorshift32() % 3U;
        if (op == 0) {
            int ret = pthread_mutex_trylock(&mtx);
            int expect = 0;
            if (ref_owner == 0) {
                ref_owner = who;
                ref_rec = 1;
            } else if (ref_owner == who) {
                ref_rec++;
            } else {
                expect = EBUSY;
            }
            check_eq("mtx_trylock_diff", ret, expect);
        } else if (op == 1 && (ref_owner == 0 || ref_owner == who)) {
            int ret = pthread_mutex_lock(&mtx);
            if (ref_owner == 0) {
                ref_owner = who;
                ref_rec = 1;
            } else {
                ref_rec++;
            }
            check_eq("mtx_lock_diff", ret, 0);
        } else if (ref_owner == who) {
            int ret = pthread_mutex_unlock(&mtx);
            ref_rec--;
            if (ref_rec == 0) {
                ref_owner = 0;
            }
            check_eq("mtx_unlock_diff", ret, 0);
        }
        check_eq("mtx_rec_match", (int)mtx.recursive_cnt, ref_rec);
    }
    if (ref_owner != 0) {
        rt_set_cur_thread(ref_owner == 1 ? t1 : t2);
        while (ref_rec-- > 0) {
            check_eq("mtx_drain_unlock", pthread_mutex_unlock(&mtx), 0);
        }
    }
    check_eq("mtx_destroy", pthread_mutex_destroy(&mtx), 0);

    pthread_rwlock_t rw;
    check_eq("rw_init", pthread_rwlock_init(&rw, NULL), 0);
    int ref_rd1 = 0, ref_rd2 = 0, ref_wr = 0;
    for (int step = 0; step < 400; step++) {
        int who = (int)(xorshift32() & 1U) + 1;
        rt_set_cur_thread(who == 1 ? t1 : t2);
        uint32_t op = xorshift32() % 3U;
        if (op == 0 && ref_wr == 0 && ((who == 1 && !ref_rd1) || (who == 2 && !ref_rd2))) {
            check_eq("rw_rdlock", pthread_rwlock_rdlock(&rw), 0);
            if (who == 1) ref_rd1 = 1; else ref_rd2 = 1;
        } else if (op == 1 && ref_wr == 0 && !ref_rd1 && !ref_rd2) {
            check_eq("rw_wrlock", pthread_rwlock_wrlock(&rw), 0);
            ref_wr = who;
        } else if ((who == 1 && ref_rd1) || (who == 2 && ref_rd2) || ref_wr == who) {
            check_eq("rw_unlock", pthread_rwlock_unlock(&rw), 0);
            if (ref_wr == who) ref_wr = 0;
            else if (who == 1) ref_rd1 = 0;
            else ref_rd2 = 0;
        }
        check_eq("rw_rdref_match", (int)rw.rdref, ref_rd1 + ref_rd2);
        check_eq("rw_wrref_match", (int)rw.wrref, ref_wr ? 1 : 0);
    }
    if (ref_wr) {
        rt_set_cur_thread(ref_wr == 1 ? t1 : t2);
        check_eq("rw_drain_wr", pthread_rwlock_unlock(&rw), 0);
    }
    if (ref_rd1) {
        rt_set_cur_thread(t1);
        check_eq("rw_drain_rd1", pthread_rwlock_unlock(&rw), 0);
    }
    if (ref_rd2) {
        rt_set_cur_thread(t2);
        check_eq("rw_drain_rd2", pthread_rwlock_unlock(&rw), 0);
    }
    check_eq("rw_destroy", pthread_rwlock_destroy(&rw), 0);

    sem_t sem;
    check_eq("sem_init", sem_init(&sem, 0, 1), 0);
    int ref_sem = 1;
    for (int step = 0; step < 400; step++) {
        uint32_t op = xorshift32() % 3U;
        if (op == 0) {
            int ret = sem_trywait(&sem);
            if (ref_sem > 0) {
                ref_sem--;
                check_eq("sem_trywait_ok", ret, 0);
            } else {
                check_eq("sem_trywait_eagain", ret, -1);
                check_eq("sem_trywait_errno", errno, EAGAIN);
            }
        } else if (op == 1 && ref_sem < 8) {
            check_eq("sem_post", sem_post(&sem), 0);
            ref_sem++;
        } else {
            int sval = -1;
            check_eq("sem_getvalue", sem_getvalue(&sem, &sval), 0);
            check_eq("sem_val_match", sval, ref_sem);
        }
    }
    check_eq("sem_destroy", sem_destroy(&sem), 0);

    rt_set_cur_thread(t1);
    t2->retval = 77;
    void *jret = NULL;
    check_eq("join_t2", pthread_join(t2_id, &jret), 0);
    check_eq("join_t2_retval", (int)(uintptr_t)jret, 77);
    check_eq("tls_dtor_on_t2_term", g_tls_dtor_calls, 1);

    check_eq("key_delete", pthread_key_delete(k0), 0);
    check_eq("attr_destroy", pthread_attr_destroy(&attr), 0);
    rt_free_all_threads();
}

static int g_once_cancel_runs = 0;
static int g_once_complete_runs = 0;
static pthread_t g_once_cancel_tid = 0;

static void once_cancel_init(void)
{
    g_once_cancel_runs++;
    if (g_once_cancel_runs == 1) {
        pthread_cancel(g_once_cancel_tid);
        pthread_testcancel();
    }
    g_once_complete_runs++;
}

static void run_defect_repros(void)
{
    rt_reset();
    pthread_t t1_id = 0, t2_id = 0;
    check_eq("repro_create_t1", pthread_create(&t1_id, NULL, dummy_entry, NULL), 0);
    check_eq("repro_create_t2", pthread_create(&t2_id, NULL, dummy_entry, NULL), 0);
    vsf_linux_thread_t *t1 = vsf_linux_get_thread(-1, t1_id);
    vsf_linux_thread_t *t2 = vsf_linux_get_thread(-1, t2_id);

    /* D1 + D2: __vsf_linux_abstimespec_to_timeout returns 0 for past time;
       pthread_mutex_timedlock returns ETIMEDOUT on timeout */
    pthread_mutex_t mtx;
    pthread_mutex_init(&mtx, NULL);
    rt_set_cur_thread(t1);
    pthread_mutex_lock(&mtx);

    rt_set_cur_thread(t2);
    rt_set_mock_now(20, 0);
    rt_set_next_sync_reason(VSF_SYNC_TIMEOUT);
    rt_set_assert_trap(true);
    struct timespec past = { 10, 0 };
    int mret = pthread_mutex_timedlock(&mtx, &past);
    int m_asserts = rt_get_assert_hits();
    vsf_timeout_tick_t passed_timeout = rt_get_last_pend_timeout();
    rt_set_assert_trap(false);

    check_eq("D1_past_timeout_is_0", (int)passed_timeout, 0);
    g_defects_repro++;

    check_eq("D2_timedlock_ret_etimedout", mret, ETIMEDOUT);
    check_eq("D2_timedlock_no_assert", m_asserts, 0);

    rt_set_next_sync_reason(VSF_SYNC_TIMEOUT);
    rt_set_assert_trap(true);
    struct timespec future = { 25, 0 };
    int mret_fut = pthread_mutex_timedlock(&mtx, &future);
    int m_asserts_fut = rt_get_assert_hits();
    rt_set_assert_trap(false);
    check_eq("D2_timedlock_future_ret_etimedout", mret_fut, ETIMEDOUT);
    check_eq("D2_timedlock_future_no_assert", m_asserts_fut, 0);
    g_defects_repro++;

    rt_set_cur_thread(t1);
    pthread_mutex_unlock(&mtx);
    pthread_mutex_destroy(&mtx);

    /* D3: pthread_testcancel respects PTHREAD_CANCEL_DISABLE */
    rt_set_cur_thread(t2);
    int oldstate = -1;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &oldstate);
    pthread_cancel(t2_id);
    rt_reset_thread_exit_called();
    jmp_buf cancel_env;
    if (setjmp(cancel_env) == 0) {
        rt_arm_thread_exit_jmp(&cancel_env);
        pthread_testcancel();
        rt_disarm_thread_exit_jmp();
    }
    int cancel_exited = rt_get_thread_exit_called();
    check_eq("D3_testcancel_respects_disable", cancel_exited, 0);
    g_defects_repro++;

    /* D4: pthread_rwlock_unlock enqueues woken waiter */
    pthread_rwlock_t rw;
    pthread_rwlock_init(&rw, NULL);
    rt_set_cur_thread(t1);
    check_eq("D4_t1_rdlock", pthread_rwlock_rdlock(&rw), 0);
    rt_set_cur_thread(t2);
    rt_set_next_sync_reason(VSF_SYNC_GET);
    check_eq("D4_t2_wrlock", pthread_rwlock_wrlock(&rw), 0);
    rt_set_cur_thread(t1);
    check_eq("D4_t1_unlock_handoff", pthread_rwlock_unlock(&rw), 0);
    rt_set_cur_thread(t2);
    rt_set_assert_trap(true);
    int rw_uret = pthread_rwlock_unlock(&rw);
    int rw_asserts = rt_get_assert_hits();
    rt_set_assert_trap(false);
    check_eq("D4_t2_unlock_ok", rw_uret, 0);
    check_eq("D4_t2_unlock_no_assert", rw_asserts, 0);
    check_eq("D4_wrref_zero", (int)rw.wrref, 0);
    g_defects_repro++;

    /* D5: pthread_rwlock_trywrlock/tryrdlock do not leak wrpend/rdpend on busy rwlock */
    pthread_rwlock_t rw2;
    pthread_rwlock_init(&rw2, NULL);
    rt_set_cur_thread(t1);
    check_eq("D5_t1_wrlock", pthread_rwlock_wrlock(&rw2), 0);
    rt_set_cur_thread(t2);
    int try_ret = pthread_rwlock_trywrlock(&rw2);
    check_eq("D5_trywrlock_ebusy", try_ret, EBUSY);
    check_eq("D5_wrpend_zero", (int)rw2.wrpend, 0);
    int try_rd = pthread_rwlock_tryrdlock(&rw2);
    check_eq("D5_tryrdlock_ebusy", try_rd, EBUSY);
    check_eq("D5_rdpend_zero", (int)rw2.rdpend, 0);
    rt_set_cur_thread(t1);
    check_eq("D5_t1_unlock", pthread_rwlock_unlock(&rw2), 0);
    g_defects_repro++;

    /* D6: sem_timedwait returns -1 with errno=ETIMEDOUT */
    sem_t sem;
    sem_init(&sem, 0, 0);
    rt_set_mock_now(20, 0);
    struct timespec past_sem = { 10, 0 };
    errno = 0;
    int sret = sem_timedwait(&sem, &past_sem);
    check_eq("D6_sem_timedwait_ret_neg1", sret, -1);
    check_eq("D6_sem_timedwait_errno_etimedout", errno, ETIMEDOUT);
    g_defects_repro++;
    sem_destroy(&sem);

    /* D7: pthread_once unlocks mutex and allows retry when cancelled */
    pthread_once_t once_ctrl = PTHREAD_ONCE_INIT;
    g_once_cancel_runs = 0;
    g_once_complete_runs = 0;
    g_once_cancel_tid = t1_id;
    rt_set_cur_thread(t1);
    pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, NULL);
    rt_reset_thread_exit_called();
    jmp_buf once_env;
    if (setjmp(once_env) == 0) {
        rt_arm_thread_exit_jmp(&once_env);
        pthread_once(&once_ctrl, once_cancel_init);
        rt_disarm_thread_exit_jmp();
    }
    check_eq("D7_once_cancelled_exited", rt_get_thread_exit_called(), 1);
    check_eq("D7_once_not_inited_after_cancel", once_ctrl.is_inited ? 1 : 0, 0);
    rt_set_cur_thread(t2);
    check_eq("D7_once_mutex_unlocked_after_cancel", pthread_mutex_trylock(&once_ctrl.mutex), 0);
    check_eq("D7_once_mutex_reunlock", pthread_mutex_unlock(&once_ctrl.mutex), 0);
    check_eq("D7_once_retry_t2", pthread_once(&once_ctrl, once_cancel_init), 0);
    check_eq("D7_once_inited_after_retry", once_ctrl.is_inited ? 1 : 0, 1);
    check_eq("D7_once_complete_runs", g_once_complete_runs, 1);
    g_defects_repro++;

    rt_free_all_threads();
}

int main(void)
{
    run_clean_diff();
    run_defect_repros();
    if (g_fails != 0) {
        printf("linux_pthread_diff FAILED (%d failures)\n", g_fails);
        return 1;
    }
    printf("linux_pthread_diff PASS (0 failures, %d defect fixes verified)\n", g_defects_repro);
    return 0;
}
