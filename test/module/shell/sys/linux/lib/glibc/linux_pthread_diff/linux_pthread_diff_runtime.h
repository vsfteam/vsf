#ifndef __LINUX_PTHREAD_DIFF_RUNTIME_H__
#define __LINUX_PTHREAD_DIFF_RUNTIME_H__

#include <stdbool.h>
#include <stddef.h>
#include <setjmp.h>

void *host_malloc(size_t sz);
void *host_calloc(size_t n, size_t sz);
void host_free(void *p);
int host_printf(const char *fmt, ...);
_Noreturn void host_abort(const char *file, int line);

void rt_reset(void);
void rt_set_assert_trap(bool enable);
int rt_get_assert_hits(void);
void rt_set_cur_thread(vsf_linux_thread_t *t);
vsf_linux_thread_t *rt_get_cur_thread(void);
void rt_set_next_sync_reason(vsf_sync_reason_t reason);
vsf_timeout_tick_t rt_get_last_pend_timeout(void);
void rt_set_mock_now(long sec, long nsec);
int rt_get_thread_exit_called(void);
void rt_reset_thread_exit_called(void);
void rt_arm_thread_exit_jmp(jmp_buf *env);
void rt_disarm_thread_exit_jmp(void);
vsf_linux_thread_t *rt_alloc_thread(const vsf_linux_thread_op_t *op);
void rt_free_all_threads(void);

#endif
